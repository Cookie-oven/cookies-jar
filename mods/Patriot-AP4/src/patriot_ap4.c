/* EXO-45 Patriot heavy minigun round (cookie.patriot-ap4): our SSEO Patriot values, rewritten for HellForge.
 *
 * The Patriot's minigun ("EXO-45 Patriot Exosuit / right_gun", entity 08F6089289C83D22) fires round 148 with damage
 * 125, which the MG-43, the MG-43 Sentry and the Gatling Sentry share, so neither row can change. Instead:
 *   damage   a copy of row 125 set to config.h's hit;
 *   round    a copy of round 148 (in HellForge's reference catalogue, with the Patriot's package) dealing it;
 *   minigun  its ProjectileWeapon.projectile (+0x00, record 52, the minigun's alone) points at the copy, through hf_set:
 *            a vanilla entity's records are read-only to code.
 * Checked against stats-schema.json / references.json for build 25480438 (2026-11-16). Exosuit copies other mods add
 * (Plasma Stratagems' exosuit, XS-1 Goliath) have weapons of their own and are not touched.
 * Co-op: a projectile reference set by field edit is this player's own swap (HellForge shows other players the stock
 * round); every player runs the mod anyway (it is code). */
#include "hellforge_mod.h"
#include "config.h"

#define PATRIOT_MINIGUN 0x08F6089289C83D22ull /* EXO-45 Patriot Exosuit / right_gun */
#define MINIGUN_ROUND 148u                    /* its stock round (shared with the MG-43 family) */
#define MINIGUN_DAMAGE 125u                   /* that round's damage row */

static uint32_t g_damage, g_round;

/* Our rows (again after each reload): ours, so writable. */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_round);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (p == NULL || d == NULL || p->type != g_round || d->id != g_damage)
    {
        hf->log(mod, "the round's rows are not readable (projectile %u, damage %u): the Patriot fires an unchanged copy", g_round, g_damage);
        return;
    }
    p->velocity = PAT_VELOCITY;
    p->mass = PAT_MASS;
    p->drag = PAT_DRAG;
    p->gravity = PAT_GRAVITY;
    p->penetration_slowdown = PAT_PEN_SLOWDOWN;
    d->standard_damage = PAT_DAMAGE;
    d->durable_damage = PAT_DURABLE;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = PAT_AP;
    d->armor_penetration[3] = PAT_AP_EXTREME;
    d->demolition = PAT_DEMOLITION;
    d->stagger = PAT_STAGGER;
    d->push_force = PAT_PUSH;
    hf->log(mod, "Patriot round %u: %d / %d durable, AP %u/%u/%u/%u, %.0f m/s, %.0f g; damage id %u", g_round, d->standard_damage,
        d->durable_damage, d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3],
        (double)p->velocity, (double)p->mass, g_damage);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;

    HfDamage damage = {sizeof damage};
    damage.base = MINIGUN_DAMAGE;
    damage.name = "patriot_heavy_damage";
    g_damage = hf->add_damage(mod, &damage);
    HfProjectile round = {sizeof round};
    round.base = MINIGUN_ROUND;
    round.name = "patriot_heavy_round";
    round.damage = g_damage;
    g_round = g_damage != 0 ? hf->add_projectile(mod, &round) : 0;
    if (g_round == 0)
    {
        hf->log(mod, "the Patriot's round was not added (damage %u): the minigun stays stock", g_damage);
        return 1;
    }

    int refused = hf_set(mod, PATRIOT_MINIGUN, ProjectileWeapon, projectile, HF_U32(g_round));
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->log(mod, "EXO-45 Patriot heavy round: type %u (a copy of %u), damage id %u (a copy of %u); the minigun's round %s",
        g_round, MINIGUN_ROUND, g_damage, MINIGUN_DAMAGE, refused ? "was REFUSED (it keeps the stock round)" : "points at it");
    return 0;
}
