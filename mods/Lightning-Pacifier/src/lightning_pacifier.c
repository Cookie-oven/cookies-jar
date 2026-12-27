/* Lightning Pacifier (cookie.lightning-pacifier) 0.6.3, HellForge SDK 17. 2026-12-27.
 *   - an ammo switch in the reload menu (WeaponData.weapon_function_left = 8, ProgrammableAmmo):
 *       STANDARD  our copy of the Pacifier round 98
 *       ARC       our copy of 98; where it hits, three bolts of lightning leave for the enemies around
 *   - both rounds deal our own bullet damage; BULLET fires at the stock 700 rpm, ARC at 275 (lp_rate.h).
 * 0.6.0 (user: "no explosion effects on the bullet impact, just 3 lightning arcs", "separate from anything else"):
 *   - the game only lets off arcs from an explosion, so there still is one, but bare: no flash, shake, sound, dust, scorch or damage.
 *   - lp_arcs.h: the bolts start at the hit (they were drawn from the gun's muzzle) and each goes to an enemy of its own.
 *   - they never pick their shooter (ArcSettings +100 bit 0), and the round arms after 2 m.
 * 0.6.1: the gun is named Arc Pacifier (lp_text.h), and both rounds have a picture of the size the menu has room for.
 *   - every row is our own and every number is ours; no vanilla row is written.
 * Raw writes go only into this mod's OWN rows, each checked first to be the row we expect. */
#include <stddef.h>
#include <string.h>
#include <math.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_components.h"
#include "hellforge_globals.h"
#include "hellforge_functions.h"
#include "config.h"
#include "lp_arcs.h"
#include "lp_text.h"
#include "lp_rate.h"

#define LP_VERSION "0.6.3"
#define EXPLOSION_DEESCALATOR_IMPACT 41u
#define ARC_DEESCALATOR 15u
#define DAMAGE_DEESCALATOR_ARC 201u                      /* electric, stun status 37 */
#define DAMAGE_PACIFIER_BULLET 116u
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
#define ES_ARC 0x78u            /* ExplosionSettings: the arc it lets off */

static uint32_t g_normal, g_lightning, g_bulletDamage, g_blastDamage, g_arcDamage, g_explosion;
static HfSet g_set[6];
static HfEditDef g_edit;
static int g_hits;              /* lightning hits this mission */

static void PutU32(uint8_t* r, uint32_t o, uint32_t v) { memcpy(r + o, &v, 4); }
static void PutU64(uint8_t* r, uint32_t o, uint64_t v) { memcpy(r + o, &v, 8); }
static void PutF32(uint8_t* r, uint32_t o, float v) { memcpy(r + o, &v, 4); }
static uint32_t GetU32(const uint8_t* r, uint32_t o) { uint32_t v; memcpy(&v, r + o, 4); return v; }

/* The bullet's: a copy of the Pacifier's own, with our damage. */
static int ConfigureBullet(const HfApi* hf)
{
    HfDamageInfo* z = (HfDamageInfo*)hf->damage_row(g_bulletDamage);
    if (z == NULL || z->id != g_bulletDamage) return 0;
    z->standard_damage = LP_BULLET_STANDARD;
    z->durable_damage = LP_BULLET_DURABLE;
    return 1;
}
/* An electric row: a copy of 201, every number written. stun 0: no status at all. */
static int ConfigureShock(const HfApi* hf, uint32_t id, int standard, int durable, uint32_t demolition, uint32_t stagger, uint32_t push, float stun)
{
    HfDamageInfo* z = (HfDamageInfo*)hf->damage_row(id);
    if (z == NULL || z->id != id) return 0;
    z->standard_damage = standard;
    z->durable_damage = durable;
    for (int i = 0; i < 3; i++) z->armor_penetration[i] = LP_ARC_AP;   /* the blast's too: a hit's sound goes by it, damage or not */
    z->armor_penetration[3] = 0;
    z->demolition = demolition;
    z->stagger = stagger;
    z->push_force = push;
    z->status_1_strength = z->status_1_type != 0 ? stun : 0.0f;
    z->status_2_strength = z->status_3_strength = z->status_4_strength = 0.0f;
    return 1;
}
/* The blast: only its arc is left. Each field is one the game skips at 0 (game.dll+0x13C0D10, read 2026-12-27). */
static int ConfigureBlast(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* r = (uint8_t*)hf->explosion_row(g_explosion);
    HfExplosionSettings* x = (HfExplosionSettings*)r;
    if (r == NULL || GetU32(r, 0) != g_explosion || x->damage != g_blastDamage || GetU32(r, ES_ARC) != g_arc) return 0;
    hf->log(mod, "blast %u as copied: %u shakes, particle %08x%08x, sound %08x, crater %u, surface effect %u, shrapnel %u, +5C %u, ground fire %u, +64 %u, +90 %u", g_explosion,
        GetU32(r, 0x30), GetU32(r, 0x3C), GetU32(r, 0x38), GetU32(r, 0x40), r[0x44], GetU32(r, 0x48), x->shrapnel_count, r[0x5C], GetU32(r, 0x60), GetU32(r, 0x64), GetU32(r, 0x90));
    PutF32(r, 0x20, 0.0f);      /* shake radius */
    PutU32(r, 0x30, 0);         /* camera shakes: how many (the list itself stays: it is the De-Escalator's) */
    PutU64(r, 0x38, 0);         /* particle */
    PutU32(r, 0x40, 0);         /* sound */
    r[0x44] = 0;                /* crater */
    PutU32(r, 0x48, 0);         /* dust and scorch, by surface */
    x->shrapnel_count = 0;
    r[0x5C] = 0;
    PutU32(r, 0x60, 0);         /* ground fire */
    PutU32(r, 0x64, 0);
    PutU32(r, 0x90, 0);
    return 1;
}
/* Our arc, written only when it still looks like the De-Escalator's arc we copied. Otherwise there is no lightning at all: a whole
 * De-Escalator burst on every bullet is far too strong. */
static int ConfigureArc(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* r = (uint8_t*)hf->arc_row(g_arc);
    HfArcSettings* a = (HfArcSettings*)r;
    if (r == NULL) { hf->log(mod, "arc %u has no row", g_arc); return 0; }
    uint32_t type = GetU32(r, 0), burst = GetU32(r, AS_BURST);
    hf->log(mod, "arc %u as copied: %.0f m/s, range %.1f m, at spread %.1f / %.1f m, spread %.0f / %.0f, chain %u, split %u, %u a burst, owner bit %u, damage %u", type, (double)a->velocity, (double)a->range,
        (double)a->distance_at_max_spread, (double)a->distance_at_max_spread_first_shot, (double)a->max_angle_spread, (double)a->max_angle_spread_first_shot, a->chain_count, a->max_split, burst, GetU32(r, AS_SPARE_OWNER), a->damage);
    if (type != g_arc || a->damage != g_arcDamage || !(a->range > 0.5f && a->range < 200.0f) || a->chain_count > 64 || burst > 64) return 0;
    a->range = LP_ARC_RANGE;
    a->distance_at_max_spread_first_shot = LP_ARC_RANGE;
    a->chain_count = LP_ARC_CHAIN;
    a->max_split = LP_ARC_SPLIT;
    PutU32(r, AS_BURST, LP_ARCS);
    if (LP_SPARE_SHOOTER) r[AS_SPARE_OWNER] |= 1;
    LpCone(mod, LP_CONE_LOOSE);
    return 1;
}

static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    const HfApi* hf = HF_API(mod);
    if (g_bulletDamage != 0 && !ConfigureBullet(hf)) hf->log(mod, "our bullet damage %u has no row: the bullets deal the stock damage", g_bulletDamage);
    HfProjectileSettings* lp = (HfProjectileSettings*)hf->projectile_row(g_lightning);
    if (lp == NULL || lp->type != g_lightning) { hf->log(mod, "ARC round %u has no row: nothing written", g_lightning); return; }
    uint8_t* l = (uint8_t*)lp;
    PutU32(l, PS_NAME_TEXT, TXT_ARC);
    PutU32(l, PS_DESC_TEXT, TXT_STUN_DESC);
    PutU32(l, PS_LABEL_TEXT, TXT_ARC);
    uint64_t icon = hf->resource_hash(LP_ARC_ICON);      /* our own: hellforge-data.json, images/ammo_arc.png */
    PutU64(l, PS_ICON, icon != 0 ? icon : ICON_AMMO_STUN);
    PutF32(l, PS_ARMING, LP_ARMING_METERS);
    int ok = g_explosion != 0 && ConfigureShock(hf, g_blastDamage, 0, 0, 0, 0, 0, 0.0f) &&
        ConfigureShock(hf, g_arcDamage, LP_ARC_STANDARD, LP_ARC_DURABLE, LP_ARC_DEMOLITION, LP_ARC_STAGGER, LP_ARC_PUSH, LP_ARC_STUN) && ConfigureArc(mod) && ConfigureBlast(mod);
    if (!ok) g_explosion = 0;
    lp->impact_explosion = g_explosion;
    if (ok) hf->log(mod, "ARC round %u, armed after %.1f m: %d bolts, %d enemies each, %.1f m a jump, %d/%d; the shooter is %s", g_lightning, (double)LP_ARMING_METERS, LP_ARCS, LP_ARC_CHAIN,
        (double)LP_ARC_RANGE, LP_ARC_STANDARD, LP_ARC_DURABLE, LP_SPARE_SHOOTER ? "never a target" : "a target like any other");
    else hf->log(mod, "the blast or its arc is not as expected: ARC rounds fire plain bullets");
    if (ok) LpHook(mod);
    if (g_normal != 0)
    {
        HfProjectileSettings* np = (HfProjectileSettings*)hf->projectile_row(g_normal);
        if (np == NULL || np->type != g_normal) hf->log(mod, "STANDARD round %u has no row: it keeps the stock text", g_normal);
        else
        {
            PutU32((uint8_t*)np, PS_NAME_TEXT, TXT_STANDARD);
            PutU32((uint8_t*)np, PS_LABEL_TEXT, TXT_STANDARD);
            uint64_t plain = hf->resource_hash(LP_BULLET_ICON);
            PutU64((uint8_t*)np, PS_ICON, plain != 0 ? plain : ICON_FIREMODE_SINGLE);
        }
    }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    g_gameThread = GetCurrentThreadId();
    LpRateTick(mod, dt);
    static int labelled;
    if (labelled || !LpTextTick(mod, dt)) return;
    HfProjectileSettings* np = g_normal != 0 ? (HfProjectileSettings*)HF_API(mod)->projectile_row(g_normal) : NULL;
    if (np == NULL || np->type != g_normal) return;      /* the rows come later than the text */
    PutU32((uint8_t*)np, PS_LABEL_TEXT, g_bulletText);
    labelled = 1;
}

static void Explosion(HfMod* mod, const HfEventInfo* e, void* u)
{
    (void)mod; (void)u;
    if (g_explosion != 0 && ((const HfExplosionEvent*)e)->type == g_explosion) g_hits++;
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* u)
{
    (void)e; (void)u;
    g_hits = 0;
    if (g_explosion != 0) LpHook(mod);
    LpMissionStart();
    g_lpRateLines = 12;
    HF_API(mod)->log(mod, "mission: lightning %s, %s", g_explosion ? "ready" : "NOT ready: plain bullets", g_fire ? "aimed" : "not aimed");
}

static void MissionEnd(HfMod* mod, const HfEventInfo* e, void* u)
{
    (void)e; (void)u;
    HF_API(mod)->log(mod, "mission end: %d lightning hits; %d bolts, %d of them aimed at an enemy, %d with none near; %d kept off the muzzle", g_hits, g_lpStat[0], g_lpStat[1], g_lpStat[2], g_lpStat[3]);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, arc_row) + sizeof hf->arc_row || hf->add_explosion == NULL || hf->add_arc == NULL)
    {
        hf->log(mod, "this HellForge cannot add explosions and arcs (it needs SDK 17): the Pacifier stays as it is");
        return 1;
    }

    HfDamage d = {sizeof d};
    d.base = DAMAGE_PACIFIER_BULLET; d.name = "cookie/lightning_pacifier/bullet";
    g_bulletDamage = hf->add_damage(mod, &d);
    if (g_bulletDamage == 0) hf->log(mod, "our bullet damage was not added: %s (the bullets deal the stock damage)", hf->last_log(mod));
    d.base = DAMAGE_DEESCALATOR_ARC; d.name = "cookie/lightning_pacifier/arc_zap";
    g_blastDamage = hf->add_damage(mod, &d);
    d.name = "cookie/lightning_pacifier/arc_jump";
    g_arcDamage = hf->add_damage(mod, &d);
    HfArc arc = {sizeof arc};
    arc.base = ARC_DEESCALATOR;
    arc.name = "cookie/lightning_pacifier/arc";
    arc.damage = g_arcDamage;
    if (g_arcDamage != 0) g_arc = hf->add_arc(mod, &arc);
    HfExplosion blast = {sizeof blast};
    blast.base = EXPLOSION_DEESCALATOR_IMPACT;
    blast.name = "cookie/lightning_pacifier/zap";
    blast.damage = g_blastDamage;
    blast.inner_radius = blast.outer_radius = blast.shockwave_radius = 0.1f;
    blast.arc = g_arc;
    if (g_blastDamage != 0 && g_arc != 0) g_explosion = hf->add_explosion(mod, &blast);
    if (g_explosion == 0) hf->log(mod, "the lightning was not added: %s (ARC rounds fire plain bullets)", hf->last_log(mod));

    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_AR32_PACIFIER;
    round.name = "arc_round";
    round.damage = g_bulletDamage;
    g_lightning = hf->add_projectile(mod, &round);
    if (g_lightning == 0) { hf->log(mod, "the ARC round was not added: %s", hf->last_log(mod)); return 1; }
    round.name = "standard_round";
    g_normal = hf->add_projectile(mod, &round);
    if (g_normal == 0) hf->log(mod, "the STANDARD round was not added: the normal mode fires the stock round");

    int n = 0;
    if (g_normal != 0) g_set[n++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(g_normal)};
    g_set[n++] = (HfSet){HF_FIELD(ProjectileWeapon, weapon_function_projectile_type), HF_U32(g_lightning)};
    g_set[n++] = (HfSet){HF_FIELD(WeaponData, weapon_function_left), HF_U32(FUNCTION_PROGRAMMABLE_AMMO)};
    /* the rate slots around the stats file's 275; lp_rate.h moves the gun between the two */
    g_set[n++] = (HfSet){HF_FIELD_AT(ProjectileWeapon, fire_rate, 0), HF_F32(0)};
    g_set[n++] = (HfSet){HF_FIELD_AT(ProjectileWeapon, fire_rate, 2), HF_F32(LP_BULLET_RPM)};
    memset(&g_set[n], 0, sizeof g_set[n]);
    g_edit.size = sizeof g_edit;
    g_edit.entity = HF_ENTITY_AR32_PACIFIER;
    g_edit.set = g_set;
    if (hf->edit_entity(mod, &g_edit) != 0) { hf->log(mod, "the Pacifier edit was refused: %s", hf->last_log(mod)); return 1; }

    g_lpMod = mod;
    g_bulletText = (uint32_t)(hf->resource_hash("cookie/lightning_pacifier/text/bullet") >> 32);
    if (g_bulletText == 0) g_bulletText = TXT_STANDARD;
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->subscribe(mod, HF_ON_EXPLOSION, Explosion, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    if (hf_on_game_thread(mod, Tick, NULL) != 0) hf->log(mod, "no game-thread tick: the lightning is not aimed");
    hf->log(mod, "Lightning Pacifier " LP_VERSION ": STANDARD round %u, ARC round %u, damage %u (bullet) %u (blast: none) %u (lightning), arc %u, explosion %u",
        g_normal, g_lightning, g_bulletDamage, g_blastDamage, g_arcDamage, g_arc, g_explosion);
    return 0;
}
