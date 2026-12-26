/* Lightning Pacifier (cookie.lightning-pacifier) 0.5.0, HellForge SDK 17. 2026-12-26.
 *   - an ammo switch in the reload menu (WeaponData.weapon_function_left = 8, ProgrammableAmmo):
 *       STANDARD  our copy of the Pacifier round 98 (label STANDARD, single-fire glyph)
 *       ARC       our copy of 98 whose hits set off our zap: a small blast, and bolts that jump from enemy to enemy
 *   - 275 rpm and 66/12 bullets: ../hellforge-stats.json.
 * 0.5.0: the zap, its arc and both damages are HellForge's own new types (add_explosion, add_arc, add_damage), so the
 * lightning is back at our own numbers (config.h) and Explosives Library is no longer needed. The De-Escalator's rows are
 * only copied, never written. An arc's hits do not pass HF_ON_DAMAGE_PRE (0.4.0's log), so what they do to a Helldiver is the
 * arc's own small damage: hence LP_ARMING_METERS > LP_ARC_RANGE.
 * Raw writes go only into this mod's OWN rows, each checked first to be the row we expect. */
#include <stddef.h>
#include <string.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "config.h"
#include "teammates.h"

#define LP_VERSION "0.5.0"
#define EXPLOSION_DEESCALATOR_IMPACT 41u
#define ARC_DEESCALATOR 15u
#define ARC_BURST 0x60u        /* ArcSettings: how many arcs one burst lets off (our Lua mod's verified layout; stock 15: 10) */
#define DAMAGE_DEESCALATOR_ARC 201u                      /* the De-Escalator's arc row: electric, stun status 37 */
#define FUNCTION_PROGRAMMABLE_AMMO 8u
#define PS_NAME_TEXT 0x04u
#define PS_DESC_TEXT 0x08u
#define PS_LABEL_TEXT 0x0Cu
#define PS_ICON 0x10u
#define PS_ARMING 0xA0u
#define TXT_ARC 0x6CFC320Cu
#define TXT_STUN_DESC 0x7F7C1334u
#define TXT_STANDARD 0xB8FCB55Eu
#define ICON_AMMO_STUN 0x2D9268907FB9420Eull
#define ICON_FIREMODE_SINGLE 0x3EFFF09CD12FB89Aull
#define NONE 0xFFFFFFFFu
#define NO_NETWORK 0x7FFFu
#define KIND_PROJECTILE 0u
#define KIND_RICOCHET 1u
#define KIND_EXPLOSION 4u
#define MAX_BLASTS 32

static uint32_t g_normal, g_lightning, g_zapDamage, g_arcDamage, g_arc, g_explosion;
static HfSet g_set[4];
static HfEditDef g_edit;
static struct { float pos[3]; float t; uint32_t source, owner; } blasts[MAX_BLASTS];
static int blastNext;
static float now;
static int diagLeft, stat[4]; /* zaps, zap hits, arc hits seen, hits on Helldivers cut */

static void PutU32(uint8_t* r, uint32_t o, uint32_t v) { memcpy(r + o, &v, 4); }
static void PutU64(uint8_t* r, uint32_t o, uint64_t v) { memcpy(r + o, &v, 8); }
static void PutF32(uint8_t* r, uint32_t o, float v) { memcpy(r + o, &v, 4); }

/* One of our damage rows: the copy of row 201 add_damage made, set to config.h's numbers (status 1 = stun stays). */
static int ConfigureDamage(const HfApi* hf, uint32_t id, int standard, int durable, int ap)
{
    HfDamageInfo* z = (HfDamageInfo*)hf->damage_row(id);
    if (z == NULL || z->id != id) return 0;
    z->standard_damage = standard;
    z->durable_damage = durable;
    for (int i = 0; i < 3; i++) z->armor_penetration[i] = ap;
    z->armor_penetration[3] = 0;
    z->demolition = LP_DEMOLITION;
    z->stagger = LP_STAGGER;
    z->push_force = LP_PUSH;
    if (z->status_1_type != 0) z->status_1_strength = LP_STUN;
    return 1;
}
/* Our arc's row, written only when it still looks like the De-Escalator's arc we copied. Otherwise the zap gets no arcs at
 * all: a whole De-Escalator burst on every bullet is far too strong. */
static int ConfigureArc(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* r = (uint8_t*)hf->arc_row(g_arc);
    HfArcSettings* a = (HfArcSettings*)r;
    uint32_t type = 0, burst = 0;
    if (r == NULL) { hf->log(mod, "arc %u has no row", g_arc); return 0; }
    memcpy(&type, r, 4); memcpy(&burst, r + ARC_BURST, 4);
    hf->log(mod, "arc %u as copied: range %.1f m, chain %u, split %u, %u a burst, damage %u", type, (double)a->range, a->chain_count, a->max_split, burst, a->damage);
    if (type != g_arc || a->damage != g_arcDamage || burst == 0 || burst > 64 || !(a->range > 0.5f && a->range < 200.0f) || a->chain_count > 64) return 0;
    burst = LP_ARCS;
    a->range = LP_ARC_RANGE;
    a->chain_count = LP_ARC_CHAIN;
    memcpy(r + ARC_BURST, &burst, 4);
    return 1;
}

static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* lp = (HfProjectileSettings*)hf->projectile_row(g_lightning);
    if (lp == NULL || lp->type != g_lightning) { hf->log(mod, "ARC round %u has no row: nothing written", g_lightning); return; }
    uint8_t* l = (uint8_t*)lp;
    PutU32(l, PS_NAME_TEXT, TXT_ARC);
    PutU32(l, PS_DESC_TEXT, TXT_STUN_DESC);
    PutU32(l, PS_LABEL_TEXT, TXT_ARC);
    /* 0.4.0: our own icon, a bullet with a lightning bolt (hellforge-data.json, images/ammo_arc.png); 0: ammo_stun */
    uint64_t icon = LP_ARC_ICON_OWN ? hf->resource_hash(LP_ARC_ICON) : ICON_AMMO_STUN;
    PutU64(l, PS_ICON, icon != 0 ? icon : ICON_AMMO_STUN);
    PutF32(l, PS_ARMING, LP_ARMING_METERS);
    hf->log(mod, "ARC round %u: label ARC, icon %016llx (%s), arming %.1f m", g_lightning, (unsigned long long)(icon != 0 ? icon : ICON_AMMO_STUN),
        LP_ARC_ICON_OWN ? LP_ARC_ICON : "ammo_stun", (double)LP_ARMING_METERS);
    int zap = g_explosion != 0 && hf->explosion_row(g_explosion) != 0 && ConfigureDamage(hf, g_zapDamage, LP_ZAP_STANDARD, LP_ZAP_DURABLE, LP_ZAP_AP);
    int arc = zap && ConfigureDamage(hf, g_arcDamage, LP_ARC_STANDARD, LP_ARC_DURABLE, LP_ARC_AP) && ConfigureArc(mod);
    if (!arc) g_explosion = 0;
    lp->impact_explosion = g_explosion;
    if (arc) hf->log(mod, "ARC zap: explosion %u, %d/%d within %.1f m; arc %u: %d bolts, %d enemies each, %.1f m a jump, %d/%d", g_explosion, LP_ZAP_STANDARD, LP_ZAP_DURABLE,
        (double)LP_ZAP_OUTER, g_arc, LP_ARCS, LP_ARC_CHAIN, (double)LP_ARC_RANGE, LP_ARC_STANDARD, LP_ARC_DURABLE);
    else hf->log(mod, "the zap or its arc is not as expected: ARC rounds fire plain bullets");
    if (g_normal != 0)
    {
        HfProjectileSettings* np = (HfProjectileSettings*)hf->projectile_row(g_normal);
        if (np == NULL || np->type != g_normal) hf->log(mod, "STANDARD round %u has no row: it keeps the stock text", g_normal);
        else
        {
            PutU32((uint8_t*)np, PS_NAME_TEXT, TXT_STANDARD);
            PutU32((uint8_t*)np, PS_LABEL_TEXT, TXT_STANDARD);
            PutU64((uint8_t*)np, PS_ICON, ICON_FIREMODE_SINGLE);
            hf->log(mod, "STANDARD round %u: label STANDARD, icon firemode_single", g_normal);
        }
    }
}

static void Tick(HfMod* mod, float dt, void* user) { (void)mod; (void)user; now += dt; }

static void Explosion(HfMod* mod, const HfEventInfo* e, void* u)
{
    const HfExplosionEvent* x = (const HfExplosionEvent*)e; (void)mod; (void)u;
    if (g_explosion == 0 || x->type != g_explosion) return;
    int i = blastNext++ % MAX_BLASTS;
    memcpy(blasts[i].pos, x->position, sizeof blasts[i].pos);
    blasts[i].t = now > 0 ? now : 1e-6f;
    blasts[i].source = x->source;
    blasts[i].owner = x->owner;
    stat[0]++;
}

/* Who dealt a hit: its dealer and owner as entities (NONE: not known here). */
static void HitShooter(HfMod* mod, const HfDamageEvent* d, uint32_t* dealer, uint32_t* owner)
{
    const HfApi* hf = HF_API(mod);
    *dealer = d->dealer != NO_NETWORK ? hf->entity_of_network(mod, d->dealer) : NONE;
    *owner = d->owner != NO_NETWORK ? hf->entity_of_network(mod, d->owner) : NONE;
}

/* Whether a hit was dealt by zap b's shooter: its dealer or owner is the explosion's source (the Pacifier) or owner.
 * A blast with neither known, or a hit whose dealer and owner are both unknown here, counts (logged in diag). */
static int SameShooter(uint32_t dealer, uint32_t owner, int b)
{
    uint32_t s = blasts[b].source, o = blasts[b].owner;
    if (s == 0 && o == 0) return 1;
    if (dealer == NONE && owner == NONE) return 1;
    for (int k = 0; k < 2; k++)
    {
        uint32_t who = k == 0 ? dealer : owner;
        if (who != NONE && who != 0 && (who == s || who == o)) return 1;
    }
    return 0;
}

/* The nearest recent zap to a hit fired by the hit's own shooter (*mine 1), else the nearest of anyone's (*mine 0),
 * else -1. Two ARC Pacifiers close together: each arc is matched to its own shooter's zap, not just the closest. */
static int NearestBlast(const float p[3], uint32_t dealer, uint32_t owner, int* mine)
{
    int best = -1, bestMine = -1;
    float bestD = LP_BLAST_RADIUS * LP_BLAST_RADIUS, bestMineD = bestD;
    for (int i = 0; i < MAX_BLASTS; i++)
    {
        if (blasts[i].t <= 0 || now - blasts[i].t > LP_BLAST_WINDOW) continue;
        float dx = p[0] - blasts[i].pos[0], dy = p[1] - blasts[i].pos[1], dz = p[2] - blasts[i].pos[2];
        float d = dx * dx + dy * dy + dz * dz;
        if (d <= bestD) { bestD = d; best = i; }
        if (d <= bestMineD && SameShooter(dealer, owner, i)) { bestMineD = d; bestMine = i; }
    }
    *mine = bestMine >= 0;
    return bestMine >= 0 ? bestMine : best;
}

static void DamagePre(HfMod* mod, const HfEventInfo* e, void* u)
{
    HfDamagePreEvent* pre = (HfDamagePreEvent*)e; (void)u;
    HfDamageEvent* d = &pre->damage;
    if (g_explosion == 0 || d->kind == KIND_PROJECTILE || d->kind == KIND_RICOCHET || d->amount <= 0) return;
    uint32_t dealer, owner;
    HitShooter(mod, d, &dealer, &owner);
    int mine;
    int b = NearestBlast(d->position, dealer, owner, &mine);
    if (b < 0) return;
    /* our zap's own blast: kind 4 and no more than its row deals. Arcs are not expected here (see the top); if they ever come, they
     * already deal our own numbers. "Its own shooter" is also a hit whose owner is the Helldiver it lands on (teammates.h). */
    int zap = d->kind == KIND_EXPLOSION && d->amount <= LP_ZAP_STANDARD, arc = d->element == LP_ARC_ELEMENT && d->amount <= LP_ARC_STANDARD;
    int ownHit = owner != NONE && owner == d->target && TmIs(d->target);
    int self = LP_NO_SELF_DAMAGE && (zap || arc) && ((mine && blasts[b].owner != 0 && d->target == blasts[b].owner) || (mine && ownHit));
    int mate = LP_NO_SELF_DAMAGE && mine && !self && (zap || arc) && TmIs(d->target);
    const char* verdict = self ? "hit its own shooter: CANCELLED" : mate ? "hit a teammate: SHARE" : !mine ? "not ours (left)" : zap ? "zap" : arc ? "arc" : "something else (left)";
    if (diagLeft > 0)
    {
        diagLeft--;
        HF_API(mod)->log(mod, "diag damage: target %u (Helldiver %d) kind %u element %u amount %d dealer %u->%u owner %u->%u; zap %d from %u/%u (Helldiver %d), %d known -> %s",
            d->target, TmIs(d->target), d->kind, d->element, d->amount, d->dealer, dealer, d->owner, owner, b, blasts[b].source,
            blasts[b].owner, TmIs(blasts[b].owner), TmCount(), verdict);
    }
    if (self) { pre->cancel = 1; stat[3]++; return; }
    if (mate)
    {
        int32_t share = TmShare(d->amount, LP_TEAMMATE_SHARE);
        if (share == 0) pre->cancel = 1; else d->amount = share;
        stat[3]++;
        return;
    }
    if (mine && zap) stat[1]++; else if (mine && arc) stat[2]++;
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* u)
{
    (void)e; (void)u;
    memset(blasts, 0, sizeof blasts);
    memset(stat, 0, sizeof stat);
    diagLeft = LP_DIAG ? 24 : 0;
    HF_API(mod)->log(mod, "mission: ARC zap explosion %u (%s)", g_explosion, g_explosion ? "ready" : "NOT ready: plain bullets");
}

static void MissionEnd(HfMod* mod, const HfEventInfo* e, void* u)
{
    TmClear();
    (void)e; (void)u;
    HF_API(mod)->log(mod, "mission end: zaps %d; zap hits %d; arc hits seen %d; hits on Helldivers cut %d", stat[0], stat[1], stat[2], stat[3]);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, arc_row) + sizeof hf->arc_row || hf->add_explosion == NULL || hf->add_arc == NULL)
    {
        hf->log(mod, "this HellForge cannot add explosions and arcs (it needs SDK 17): the Pacifier stays as it is");
        return 1;
    }

    HfDamage zapDamage = {sizeof zapDamage};
    zapDamage.base = DAMAGE_DEESCALATOR_ARC;
    zapDamage.name = "cookie/lightning_pacifier/arc_zap";
    g_zapDamage = hf->add_damage(mod, &zapDamage);
    HfDamage arcDamage = {sizeof arcDamage};
    arcDamage.base = DAMAGE_DEESCALATOR_ARC;
    arcDamage.name = "cookie/lightning_pacifier/arc_jump";
    g_arcDamage = hf->add_damage(mod, &arcDamage);
    HfArc arc = {sizeof arc};
    arc.base = ARC_DEESCALATOR;
    arc.name = "cookie/lightning_pacifier/arc";
    arc.damage = g_arcDamage;
    if (g_arcDamage != 0) g_arc = hf->add_arc(mod, &arc);
    HfExplosion blast = {sizeof blast};
    blast.base = EXPLOSION_DEESCALATOR_IMPACT;
    blast.name = "cookie/lightning_pacifier/zap";
    blast.damage = g_zapDamage;
    blast.inner_radius = LP_ZAP_INNER;
    blast.outer_radius = LP_ZAP_OUTER;
    blast.shockwave_radius = LP_ZAP_SHOCKWAVE;
    blast.arc = g_arc;
    if (g_zapDamage != 0 && g_arc != 0) g_explosion = hf->add_explosion(mod, &blast);
    if (g_explosion == 0) hf->log(mod, "the zap was not added: %s (ARC rounds fire plain bullets)", hf->last_log(mod));

    HfProjectile lightning = {sizeof lightning};
    lightning.base = HF_PROJECTILE_AR32_PACIFIER;
    lightning.name = "arc_round";
    g_lightning = hf->add_projectile(mod, &lightning);
    if (g_lightning == 0) { hf->log(mod, "the ARC round was not added: %s", hf->last_log(mod)); return 1; }
#if LP_OWN_NORMAL_ROUND
    HfProjectile normal = {sizeof normal};
    normal.base = HF_PROJECTILE_AR32_PACIFIER;
    normal.name = "standard_round";
    g_normal = hf->add_projectile(mod, &normal);
    if (g_normal == 0) hf->log(mod, "the STANDARD round was not added: the normal mode fires the stock round");
#endif

    int n = 0;
    if (g_normal != 0) g_set[n++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(g_normal)};
    g_set[n++] = (HfSet){HF_FIELD(ProjectileWeapon, weapon_function_projectile_type), HF_U32(g_lightning)};
    g_set[n++] = (HfSet){HF_FIELD(WeaponData, weapon_function_left), HF_U32(FUNCTION_PROGRAMMABLE_AMMO)};
    memset(&g_set[n], 0, sizeof g_set[n]);
    g_edit.size = sizeof g_edit;
    g_edit.entity = HF_ENTITY_AR32_PACIFIER;
    g_edit.set = g_set;
    if (hf->edit_entity(mod, &g_edit) != 0) { hf->log(mod, "the Pacifier edit was refused: %s", hf->last_log(mod)); return 1; }

    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->subscribe(mod, HF_ON_EXPLOSION, Explosion, NULL, 0);
    hf->subscribe(mod, HF_ON_DAMAGE_PRE, DamagePre, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, TmEntitySpawn, NULL, 0);
    hf->subscribe(mod, HF_ON_HEAL, TmHealed, NULL, 0);
    if (hf_on_game_thread(mod, Tick, NULL) != 0)
    {
        hf->log(mod, "no game-thread tick: zaps are not matched to their shooter");
    }
    hf->log(mod, "Lightning Pacifier " LP_VERSION ": STANDARD round %u, ARC round %u (armed %.1f m), zap damage %u, arc damage %u, arc %u, explosion %u",
        g_normal, g_lightning, (double)LP_ARMING_METERS, g_zapDamage, g_arcDamage, g_arc, g_explosion);
    return 0;
}
