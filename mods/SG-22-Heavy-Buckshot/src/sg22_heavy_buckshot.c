/* SG-22 Bushwhacker buckshot (cookie.sg22-heavy-buckshot; the id is from its heavy days, up to 1.0.1).
 *
 * The Bushwhacker and the SG-8 Punisher fire the same stock pellet (260) and damage row (163), so the pellet itself
 * cannot change without changing the Punisher. Instead the Bushwhacker gets rows of its own:
 *   damage   a copy of row 163 (no statuses, demolition 10) with config.h's penetration; the rest stays the game's;
 *   pellet   a copy of the SG-225 Breaker's pellet (179) dealing that damage, flying like 260. Base 179, not 260:
 *            HellForge accepts a projectile reference only for types in its reference catalogue (references.json
 *            lists 179, with the Breaker's package, which HellForge then loads; 260 is fired through ammunition);
 *   weapon   the Bushwhacker's WeaponRounds.primary_projectile (+0x40, record 18, the Bushwhacker's alone) points at
 *            the new pellet, through hf_set: a vanilla entity's records are read-only to code (writing them crashes).
 * Checked against stats-schema.json / references.json for build 25480438 (2026-11-16).
 * Co-op: a projectile reference set by field edit is this player's own swap (HellForge shows other players the stock
 * round); every player runs the mod anyway (it is code, so the modlist makes everyone have it). */
#include <string.h>
#include "hellforge_mod.h"
#include "config.h"

#define BUCKSHOT_DAMAGE_10G 163u /* DamageInfo row of the stock 10g buckshot (SG-22 and SG-8) */

static uint32_t g_damage, g_pellet;

/* Our rows (again after each reload): ours, so writable. */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_pellet);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (p == NULL || d == NULL || p->type != g_pellet || d->id != g_damage)
    {
        hf->log(mod, "the buckshot's rows are not readable (projectile %u, damage %u): the Bushwhacker fires a Breaker pellet copy unchanged", g_pellet, g_damage);
        return;
    }
    p->pellet_count = BUCK_PELLETS;
    p->velocity = BUCK_VELOCITY;
    p->mass = BUCK_MASS;
    p->drag = BUCK_DRAG;
    p->gravity = BUCK_GRAVITY;
    p->penetration_slowdown = BUCK_PEN_SLOWDOWN;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = BUCK_AP;
    hf->log(mod, "buckshot %u: %u pellets x %d / %d durable, AP %u / %u / %u / %u, stagger %d, push %d, %.0f m/s, drag %.2f; damage id %u", g_pellet,
        p->pellet_count, d->standard_damage, d->durable_damage, (unsigned)d->armor_penetration[0], (unsigned)d->armor_penetration[1],
        (unsigned)d->armor_penetration[2], (unsigned)d->armor_penetration[3], (int)d->stagger, (int)d->push_force,
        (double)p->velocity, (double)p->drag, g_damage);
}

/* 1.0.1: the Bushwhacker's round waits for its package; say at each mission start whether it fires our pellet. */
static void MissionStart(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)e; (void)user;
    const HfApi* hf = HF_API(mod);
    HfField round = HF_FIELD(WeaponRounds, primary_projectile);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    if (!hf->get_live(mod, HF_ENTITY_SG22_BUSHWHACKER, &round, &v)) { hf->log(mod, "mission: the Bushwhacker's round is not readable"); return; }
    hf->log(mod, "mission: the Bushwhacker fires projectile %u (%s)", (uint32_t)v.now.number,
        (uint32_t)v.now.number == g_pellet ? "our buckshot" : "NOT our buckshot yet: its package is not in");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;

    HfDamage damage = {sizeof damage};
    damage.base = BUCKSHOT_DAMAGE_10G;
    damage.name = "heavy_buckshot_damage";
    g_damage = hf->add_damage(mod, &damage);
    HfProjectile pellet = {sizeof pellet};
    pellet.base = HF_PROJECTILE_SG225_BREAKER;
    pellet.name = "heavy_buckshot";
    pellet.damage = g_damage;
    g_pellet = g_damage != 0 ? hf->add_projectile(mod, &pellet) : 0;
    if (g_pellet == 0)
    {
        hf->log(mod, "the buckshot was not added (damage %u): the Bushwhacker stays stock", g_damage);
        return 1;
    }

    int refused = hf_set(mod, HF_ENTITY_SG22_BUSHWHACKER, WeaponRounds, primary_projectile, HF_U32(g_pellet));
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->log(mod, "SG-22 buckshot: pellet type %u (a copy of 179), damage id %u (a copy of 163); the Bushwhacker's round %s",
        g_pellet, g_damage, refused ? "was REFUSED (it keeps the stock pellet)" : "points at it");
    return 0;
}
