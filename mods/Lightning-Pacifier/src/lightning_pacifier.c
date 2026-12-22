/* Lightning Pacifier (cookie.lightning-pacifier) 0.3.0, HellForge SDK 16. 2026-11-18.
 *
 * Our Lua mod Lightning Pacifier 0.20 "Shock rounds", rebuilt:
 *   - an ammo switch in the reload menu (WeaponData.weapon_function_left = 8, ProgrammableAmmo, proven live in Lua 0.17):
 *       STANDARD  our copy of the Pacifier round 98 (label STANDARD, single-fire glyph)
 *       ARC       our copy of 98 whose hits set off OUR zap explosion, armed from LP_ARMING_METERS (label ARC, ammo_stun)
 *   - 275 rpm and 66/12 bullets: ../hellforge-stats.json.
 *
 * 0.3.0: the ARC round no longer sets off the De-Escalator's explosion 41 itself (0.2.x did: full De-Escalator arcs
 * whenever the live cut missed them, which the playtest logs show it mostly did). It sets off a private copy of 41 made
 * through Explosives Library (hade.explosives-library, ElFind/register_explosion): own row, own damage row (a weak copy
 * of the arc row 201), smaller radii; see config.h. Row 41 and the De-Escalator's damage rows stay stock.
 * The copy keeps 41's arc type 15 (an explosion's arc type, the arc's damage row and its arc count are fields neither
 * the SDK nor EL can set), so the arcs of OUR explosion are still cut down live (HF_ON_DAMAGE_PRE): its first LP_ARCS arc
 * hits deal LP_ARC_SCALE, the rest none. They are now found by our explosion's own type and its owner, not by guessing
 * from De-Escalator/Pacifier entity lists, and enemy hits (melee near a blast) are no longer touched.
 *
 * Raw writes go only into this mod's OWN rows (projectile_row, damage_row; the SDK allows it). Offsets/ids: our Lua
 * mod's verified layout for the same game.dll (SHA-256 2E2C3B7C..., = build 25480438). */
#include <math.h>
#include <string.h>
#include "hellforge_mod.h"
#include "explosives_library.h"
#include "config.h"
#include "teammates.h"

#define LP_VERSION "0.4.0"
#define EXPLOSION_DEESCALATOR_IMPACT 41u
#define PACKAGE_DEESCALATOR_IMPACT 0x4FEE9CC13C0B4CECull /* explosion 41's package (mappings/references.json) */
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

static uint32_t g_normal, g_lightning, g_zapDamage, g_explosion;
static int g_rowsReady, g_zapReady, g_elMissingSaid, g_stopped;
static float g_retry, g_waited;
static HfSet g_set[4];
static HfEditDef g_edit;
static struct { float pos[3]; float t; uint32_t source, owner; int hits; } blasts[MAX_BLASTS];
static int blastNext;
static float now;
static float g_arcScale = LP_ARC_SCALE;
static int diagLeft, stat[5]; /* arcs scaled, arcs cancelled, zap hits, small hits left alone, blasts */

static void PutU32(uint8_t* r, uint32_t o, uint32_t v) { memcpy(r + o, &v, 4); }
static void PutU64(uint8_t* r, uint32_t o, uint64_t v) { memcpy(r + o, &v, 8); }
static void PutF32(uint8_t* r, uint32_t o, float v) { memcpy(r + o, &v, 4); }

/* Our zap's damage row: the copy of row 201 add_damage made, set to config.h's numbers (status 1 = stun stays). */
static int ConfigureZap(const HfApi* hf)
{
    HfDamageInfo* z = (HfDamageInfo*)hf->damage_row(g_zapDamage);
    if (z == NULL || z->id != g_zapDamage) return 0;
    z->standard_damage = LP_ZAP_STANDARD;
    z->durable_damage = LP_ZAP_DURABLE;
    for (int i = 0; i < 3; i++) z->armor_penetration[i] = LP_ZAP_AP;
    z->armor_penetration[3] = 0;
    z->demolition = LP_ZAP_DEMOLITION;
    z->stagger = LP_ZAP_STAGGER;
    z->push_force = LP_ZAP_PUSH;
    if (z->status_1_type != 0) z->status_1_strength = LP_ZAP_STUN;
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
    lp->impact_explosion = g_explosion; /* 0 until Explosives Library gives us our zap (a reload keeps ours) */
    hf->log(mod, "ARC round %u: label ARC, icon %016llx (%s), arming %.1f m", g_lightning, (unsigned long long)(icon != 0 ? icon : ICON_AMMO_STUN),
        LP_ARC_ICON_OWN ? LP_ARC_ICON : "ammo_stun", (double)LP_ARMING_METERS);
    g_zapReady = ConfigureZap(hf);
    if (g_zapReady)
        hf->log(mod, "zap damage %u (copy of %u): %d/%d, AP %d, demolition %d, stagger %d, push %d, stun %.2f", g_zapDamage,
            DAMAGE_DEESCALATOR_ARC, LP_ZAP_STANDARD, LP_ZAP_DURABLE, LP_ZAP_AP, LP_ZAP_DEMOLITION, LP_ZAP_STAGGER, LP_ZAP_PUSH,
            (double)LP_ZAP_STUN);
    else hf->log(mod, "zap damage %u has no row: the ARC round gets no zap", g_zapDamage);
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
    g_rowsReady = 1;
    g_retry = 0;
}

/* Game thread: registers our zap with Explosives Library (it may need a few tries) and points the ARC round at it. */
static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    now += dt;
    if (!g_rowsReady || !g_zapReady || g_explosion != 0 || g_stopped) return;
    g_retry -= dt;
    g_waited += dt;
    if (g_retry > 0) return;
    g_retry = 1.0f;
    const HfApi* hf = HF_API(mod);
    const ElApi* el = ElFind();
    if (el == NULL)
    {
        if (g_waited >= LP_EL_WAIT && !g_elMissingSaid)
        {
            g_elMissingSaid = 1;
            hf->log(mod, "Explosives Library (hade.explosives-library) not found: ARC rounds fire plain bullets until it loads");
        }
        return;
    }
    ElExplosion zap;
    memset(&zap, 0, sizeof zap);
    zap.size = sizeof zap;
    zap.base = EXPLOSION_DEESCALATOR_IMPACT;
    zap.damage = g_zapDamage;
    zap.flags = EL_RADII | (LP_ZAP_ARCS ? 0 : EL_NO_ARC);
    zap.name = "cookie/lightning_pacifier/arc_zap";
    zap.package = PACKAGE_DEESCALATOR_IMPACT;
    zap.inner_radius = LP_ZAP_INNER;
    zap.outer_radius = LP_ZAP_OUTER;
    zap.shockwave_radius = LP_ZAP_SHOCKWAVE;
    uint32_t id = el->register_explosion(&zap);
    if (id == 0)
    {
        if (g_waited >= LP_EL_WAIT && !g_elMissingSaid)
        {
            g_elMissingSaid = 1;
            hf->log(mod, "Explosives Library refuses our zap so far (status: %s); still trying, ARC rounds fire plain bullets",
                el->status ? el->status() : "?");
        }
        return;
    }
    HfProjectileSettings* lp = (HfProjectileSettings*)hf->projectile_row(g_lightning);
    if (lp == NULL || lp->type != g_lightning) { g_stopped = 1; hf->log(mod, "ARC round %u lost its row: no zap", g_lightning); return; }
    g_explosion = id;
    lp->impact_explosion = id;
    hf->log(mod, "ARC zap: explosion %u (private copy of %u), radii %.1f/%.1f/%.1f m, damage %u; arcs %d x %.2f", id,
        EXPLOSION_DEESCALATOR_IMPACT, (double)LP_ZAP_INNER, (double)LP_ZAP_OUTER, (double)LP_ZAP_SHOCKWAVE, g_zapDamage,
        LP_ARCS, (double)LP_ARC_SCALE);
}

static void Explosion(HfMod* mod, const HfEventInfo* e, void* u)
{
    const HfExplosionEvent* x = (const HfExplosionEvent*)e; (void)mod; (void)u;
    if (g_explosion == 0 || x->type != g_explosion) return;
    int i = blastNext++ % MAX_BLASTS;
    memcpy(blasts[i].pos, x->position, sizeof blasts[i].pos);
    blasts[i].t = now > 0 ? now : 1e-6f;
    blasts[i].source = x->source;
    blasts[i].owner = x->owner;
    blasts[i].hits = 0;
    stat[4]++;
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
    /* our zap's own blast: kind 4 and no more than its row deals. Anything else ours of arc size is an arc. */
    int zap = mine && d->kind == KIND_EXPLOSION && d->amount <= LP_ZAP_STANDARD;
    int arc = mine && !zap && d->element == LP_ARC_ELEMENT && d->amount >= LP_ARC_MIN_AMOUNT;
    /* the shooter caught in their own zap or its arcs: no damage (config.h LP_NO_SELF_DAMAGE) */
    /* 0.3.5, after a review: an explosion-kind hit only counts as the zap's when it is no bigger than the zap can deal
     * (a grenade or a barrel beside it is left alone); "its own shooter" is also a hit whose owner is the Helldiver
     * it lands on, so it does not hang on what kind of id an explosion's owner is; Helldivers come from teammates.h
     * (the avatar entity, not HF_ON_PLAYER_SPAWN's player entity). */
    int ourKind = (d->kind == KIND_EXPLOSION && d->amount <= LP_ZAP_STANDARD) || d->element == LP_ARC_ELEMENT;
    int ownHit = owner != NONE && owner == d->target && TmIs(d->target);
    int self = LP_NO_SELF_DAMAGE && ourKind && ((mine && blasts[b].owner != 0 && d->target == blasts[b].owner) || ownHit);
    /* 0.3.3: another Helldiver (teammates.h) caught in it takes LP_TEAMMATE_SHARE, using none of the zap's arcs */
    int mate = LP_NO_SELF_DAMAGE && mine && !self && ourKind && TmIs(d->target);
    const char* verdict = self ? "hit its own shooter: CANCELLED" : mate ? "hit a teammate: SHARE" : zap ? "zap (left)" : !mine ? "not ours (left)" : d->element != LP_ARC_ELEMENT ? "not an arc (left)" : !arc ? "small (left)"
        : blasts[b].hits >= LP_ARCS ? "arc CANCELLED" : "arc SCALED";
    if (diagLeft > 0)
    {
        diagLeft--;
        HF_API(mod)->log(mod, "diag damage: target %u (Helldiver %d) kind %u element %u amount %d dealer %u->%u owner %u->%u; zap %d from %u/%u (Helldiver %d), %d known -> %s",
            d->target, TmIs(d->target), d->kind, d->element, d->amount, d->dealer, dealer, d->owner, owner, b, blasts[b].source,
            blasts[b].owner, TmIs(blasts[b].owner), TmCount(), verdict);
    }
    if (self) { pre->cancel = 1; return; }
    if (mate)
    {
        int32_t share = TmShare(d->amount, LP_TEAMMATE_SHARE);
        if (share == 0) pre->cancel = 1; else d->amount = share;
        return;
    }
    if (!mine) return;
    if (zap) { stat[2]++; return; }
    if (!arc) { stat[3]++; return; }
    if (blasts[b].hits >= LP_ARCS) { pre->cancel = 1; stat[1]++; return; }
    blasts[b].hits++;
    int32_t amount = (int32_t)lroundf((float)d->amount * g_arcScale);
    d->amount = amount < 1 ? 1 : amount;
    stat[0]++;
}

/* 0.3.4: our arcs deal LP_ARC_STANDARD whatever the De-Escalator's arc row 201 says now (SSEO-Tuning buffs it; a
 * later change to it must not change the Pacifier). The row is read live at each mission start and the multiplier
 * worked out from it; standard and durable keep the row's own ratio. Not readable: LP_ARC_SCALE as before. */
static void SetArcScale(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfField standard = HF_FIELD(DamageInfo, standard_damage);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    if (hf->get_live == NULL || !hf->get_live(mod, DAMAGE_DEESCALATOR_ARC, &standard, &v) || v.now.number < 1.0)
    {
        g_arcScale = LP_ARC_SCALE;
        hf->log(mod, "arcs: row %u not readable, multiplier %.2f as configured", DAMAGE_DEESCALATOR_ARC, (double)g_arcScale);
        return;
    }
    g_arcScale = (float)LP_ARC_STANDARD / (float)v.now.number;
    hf->log(mod, "arcs: the De-Escalator's arc row %u deals %d now; ours deal %d (x%.3f)", DAMAGE_DEESCALATOR_ARC,
        (int)v.now.number, LP_ARC_STANDARD, (double)g_arcScale);
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* u)
{
    (void)e; (void)u;
    memset(blasts, 0, sizeof blasts);
    memset(stat, 0, sizeof stat);
    diagLeft = LP_DIAG ? 24 : 0;
    SetArcScale(mod);
    HF_API(mod)->log(mod, "mission: ARC zap explosion %u (%s); arcs %d per hit at %d damage", g_explosion,
        g_explosion ? "ready" : "NOT ready: plain bullets", LP_ARCS, LP_ARC_STANDARD);
}

static void MissionEnd(HfMod* mod, const HfEventInfo* e, void* u)
{
    TmClear();
    (void)e; (void)u;
    HF_API(mod)->log(mod, "mission end: zaps %d; arcs scaled %d, cancelled %d; zap hits %d; small hits left %d",
        stat[4], stat[0], stat[1], stat[2], stat[3]);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;

    HfDamage zapDamage = {sizeof zapDamage};
    zapDamage.base = DAMAGE_DEESCALATOR_ARC;
    zapDamage.name = "cookie/lightning_pacifier/arc_zap";
    g_zapDamage = hf->add_damage(mod, &zapDamage);
    if (g_zapDamage == 0) hf->log(mod, "the zap damage was not added: %s (ARC rounds fire plain bullets)", hf->last_log(mod));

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
        hf->log(mod, "no game-thread tick: the zap cannot be registered, ARC rounds fire plain bullets");
        g_stopped = 1;
    }
    hf->log(mod, "Lightning Pacifier " LP_VERSION ": STANDARD round %u, ARC round %u (armed %.0f m), zap damage %u; "
        "zap = private copy of explosion %u via Explosives Library (radii %.1f/%.1f/%.1f, %d/%d); arcs %d x %.2f",
        g_normal, g_lightning, (double)LP_ARMING_METERS, g_zapDamage, EXPLOSION_DEESCALATOR_IMPACT, (double)LP_ZAP_INNER,
        (double)LP_ZAP_OUTER, (double)LP_ZAP_SHOCKWAVE, LP_ZAP_STANDARD, LP_ZAP_DURABLE, LP_ARCS, (double)LP_ARC_SCALE);
    return 0;
}
