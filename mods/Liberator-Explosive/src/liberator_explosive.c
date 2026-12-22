/* AR-23E Liberator Explosive (cookie.liberator-explosive) 0.2.0, HellForge SDK 16. 2026-11-18.
 *
 * Our Lua mod Liberator Explosive 0.6.3's ammo switch, rebuilt. In the reload menu (WeaponData.weapon_function_left = 8,
 * ProgrammableAmmo, as on the Autocannon):
 *   HE    our copy of the Concussive's round 310: explodes where it hits
 *   FLAK  our copy of 310 that also explodes LE_FLAK_FUSE m from an enemy (proximity fuse, as the Autocannon's flak)
 * Both: LE_SPEED m/s, armed after LE_ARMING m, the Recoilless HE / Autocannon flak labels and the game's ammo_he /
 * ammo_flak icons (Lua 0.6 ids). Bullet damage stays row 107 (SSEO-Tuning: 90/22). The name AR-23E is SHODAN-Extras'.
 *
 * 0.2.0 (playtest: "too much smoke and dirt, too bright and flashy"): the rounds no longer use the shared explosion
 * 167 (the P-34 Breacher's impact blast and its look). They use a private explosion from Explosives Library
 * (hade.explosives-library, ABI 1): a copy of a smaller vanilla blast (config.h LE_LOOK_DONOR) for its effect and
 * sound, with our own copy of 167's damage row 69 (SSEO-Tuning's 60/30 AP3 written in) and 167's SSEO radii
 * 0.5 / 1.5 / 2. Explosion 167, damage 69 and the Breacher are not touched. Without the library: 0.1.0's blast 167.
 * Still not ported: Lua 0.6.3's knockback off (push stays SSEO-Tuning's 5).
 *
 * Raw writes go only into this mod's own projectile and damage rows (SDK: "the rest may be changed"); projectile
 * offsets are our Lua mod's verified ProjectileSettings layout for the same game.dll (build 25480438). HellForge's
 * set_field / set_live refuse explosion ids outside its catalogue, so the private blast is written raw, as the
 * library's own example does, and checked again every second. */
#include <string.h>
#include "hellforge_mod.h"
#include "explosives_library.h"
#include "config.h"
#include "teammates.h"

#define LE_VERSION "0.2.5"
#define CONCUSSIVE HF_ENTITY_AR23C_LIBERATOR_CONCUSSIVE
#define CONCUSSIVE_ROUND 310u
#define FUNCTION_PROGRAMMABLE_AMMO 8u
#define PS_NAME 0x04u
#define PS_DESC 0x08u
#define PS_LABEL 0x0Cu
#define PS_ICON 0x10u
#define PS_PROXIMITY 0x94u   /* +148 f32: explode this close to an enemy (Autocannon flak 3 m) */
#define PS_ARMING 0xA0u      /* +160 f32 */

typedef struct { uint32_t name, desc, label; uint64_t icon; const char* tag; } Look;
static const Look HE = {0xD5A3729Fu, 0xCB119C6Du, 0x4920EB9Fu, 0x081DCAF42DC2ECBBull, "HE"};
static const Look FLAK = {0xD41D8F1Au, 0x74AD0033u, 0x54A8332Eu, 0x9DCC0312A14E11E6ull, "FLAK"};

enum { BLAST_WAITING, BLAST_LIBRARY, BLAST_FALLBACK };

static uint32_t g_he, g_flak, g_damage;
static HfSet g_set[4];
static HfEditDef g_edit;
static int g_ready, g_damageSet, g_mode, g_waitLogged, g_rewrites;
static uint32_t g_blast;
static float g_waited, g_retry;
static const ElApi* g_lib;

/* 0.2.2: the shooter takes no damage from their own HE / FLAK blasts (config.h LE_NO_SELF_DAMAGE). Our blasts of the
 * last LE_SELF_WINDOW s are kept with where they went off and whose they were; a blast hit on that owner near one of
 * them is cancelled before it applies (HF_ON_DAMAGE_PRE). 0.2.3: other Helldivers (teammates.h) take LE_TEAMMATE_SHARE
 * of it. The push may still nudge either. */
#define SELF_BLASTS 16
#define NO_NETWORK 0x7FFFu
#define NONE 0xFFFFFFFFu
#define KIND_EXPLOSION 4u
typedef struct { float pos[3], t; uint32_t owner, source; } Recent;
static Recent g_recent[SELF_BLASTS];
static unsigned g_recentNext;
static float g_now;
static int g_selfSaved, g_mateLogged, g_diagLeft;

static int Dress(HfMod* mod, uint32_t type, const Look* look, float proximity)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(type);
    if (p == NULL || p->type != type) { hf->log(mod, "%s round %u has no row: nothing written", look->tag, type); return 1; }
    uint8_t* r = (uint8_t*)p;
    p->velocity = LE_SPEED;
    memcpy(r + PS_NAME, &look->name, 4);
    memcpy(r + PS_DESC, &look->desc, 4);
    memcpy(r + PS_LABEL, &look->label, 4);
    memcpy(r + PS_ICON, &look->icon, 8);
    float arming = LE_ARMING;
    memcpy(r + PS_ARMING, &arming, 4);
    memcpy(r + PS_PROXIMITY, &proximity, 4);
    hf->log(mod, "%s round %u: %.0f m/s, damage %u, armed %.1f m, proximity %.1f m (blast set once the library is ready)",
        look->tag, type, (double)p->velocity, p->damage, (double)LE_ARMING, (double)proximity);
    return 0;
}

/* Our copy of row 69 gets SSEO-Tuning's values for 69 (config.h); the fields SSEO-Tuning leaves stay 69's. */
static int SetDamage(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (d == NULL || d->id != g_damage) return 0;
    d->standard_damage = LE_BLAST_STANDARD;
    d->durable_damage = LE_BLAST_DURABLE;
    for (int i = 0; i < 3; i++) d->armor_penetration[i] = LE_BLAST_AP;
    d->demolition = LE_BLAST_DEMOLITION;
    d->stagger = LE_BLAST_STAGGER;
    d->push_force = LE_BLAST_PUSH;
    d->status_1_strength = d->status_2_strength = d->status_3_strength = d->status_4_strength = LE_BLAST_STATUS_STRENGTH;
    hf->log(mod, "blast damage %u (copy of %u): %d/%d AP %u/%u/%u/%u, demolition %u, stagger %u, push %u", g_damage,
        LE_BLAST_DAMAGE_BASE, d->standard_damage, d->durable_damage, d->armor_penetration[0], d->armor_penetration[1],
        d->armor_penetration[2], d->armor_penetration[3], d->demolition, d->stagger, d->push_force);
    return 1;
}

/* Diagnostic only: says when SSEO-Tuning's row 69 and config.h no longer agree. */
static void CompareWithSseo(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfField standard = HF_FIELD(DamageInfo, standard_damage), durable = HF_FIELD(DamageInfo, durable_damage);
    HfLiveValue s, u;
    memset(&s, 0, sizeof s);
    memset(&u, 0, sizeof u);
    if (!hf->get_live(mod, LE_BLAST_DAMAGE_BASE, &standard, &s) || !hf->get_live(mod, LE_BLAST_DAMAGE_BASE, &durable, &u))
    {
        hf->log(mod, "damage %u not readable: not compared with config.h", LE_BLAST_DAMAGE_BASE);
        return;
    }
    if ((int)s.now.number != LE_BLAST_STANDARD || (int)u.now.number != LE_BLAST_DURABLE)
        hf->log(mod, "NOTE: damage %u (SSEO-Tuning's blast) is now %d/%d, our blast %d/%d: update config.h if that is wanted",
            LE_BLAST_DAMAGE_BASE, (int)s.now.number, (int)u.now.number, LE_BLAST_STANDARD, LE_BLAST_DURABLE);
    else
        hf->log(mod, "damage %u reads %d/%d, same as our blast", LE_BLAST_DAMAGE_BASE, LE_BLAST_STANDARD, LE_BLAST_DURABLE);
}

/* Puts g_blast into a round's impact_explosion if it is not there (the row is this mod's own). */
static void Point(HfMod* mod, uint32_t type, const char* tag)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(type);
    if (p == NULL || p->type != type || p->impact_explosion == g_blast) return;
    uint32_t was = p->impact_explosion;
    p->impact_explosion = g_blast;
    if (g_rewrites++ < 6) hf->log(mod, "%s round %u: blast %u (was %u)", tag, type, g_blast, was);
}

static void Fallback(HfMod* mod, const char* why)
{
    const HfApi* hf = HF_API(mod);
    g_mode = BLAST_FALLBACK;
    int he = hf_live(mod, g_he, ProjectileSettings, impact_explosion, HF_U32(LE_FALLBACK_BLAST), 0);
    int flak = hf_live(mod, g_flak, ProjectileSettings, impact_explosion, HF_U32(LE_FALLBACK_BLAST), 0);
    hf->log(mod, "no private blast (%s): the rounds use explosion %u with its big look (HE %s, FLAK %s)", why,
        LE_FALLBACK_BLAST, he ? "set" : "refused", flak ? "set" : "refused");
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    g_now += dt;
    if (!g_ready) return;
    if (g_mode == BLAST_WAITING) g_waited += dt;
    g_retry -= dt;
    if (g_retry > 0) return;
    g_retry = g_mode == BLAST_FALLBACK ? 5.0f : 1.0f;   /* 0.2.1: the fallback keeps trying, every 5 s */
    const HfApi* hf = HF_API(mod);

    if (g_mode == BLAST_LIBRARY)
    {
        HfDamageInfo* row = (HfDamageInfo*)hf->damage_row(g_damage);
        if (row != NULL && row->id == g_damage && (row->standard_damage != LE_BLAST_STANDARD || row->armor_penetration[0] != LE_BLAST_AP))
        {
            hf->log(mod, "blast damage %u lost its numbers (%d, AP %u): a data reload? written again", g_damage, row->standard_damage, row->armor_penetration[0]);
            SetDamage(mod);
        }
        Point(mod, g_he, "HE"); Point(mod, g_flak, "FLAK");
        return;
    }

    if (g_lib == NULL) g_lib = ElFind();
    if (g_lib != NULL && !g_damageSet) g_damageSet = SetDamage(mod);
    if (g_lib != NULL && g_damageSet)
    {
        ElExplosion def;
        memset(&def, 0, sizeof def);
        def.size = sizeof def;
        def.base = LE_LOOK_DONOR;
        def.damage = g_damage;
        def.flags = EL_RADII | (LE_BLAST_NO_EFFECT ? EL_NO_EFFECT : 0) | (LE_BLAST_NO_SHAKE ? EL_NO_SHAKE : 0);
        def.name = LE_LOOK_KEY;
        def.package = LE_LOOK_PACKAGE;
        def.inner_radius = LE_BLAST_INNER;
        def.outer_radius = LE_BLAST_OUTER;
        def.shockwave_radius = LE_BLAST_SHOCKWAVE;
        uint32_t id = g_lib->register_explosion(&def);
        if (id != 0)
        {
            if (g_mode == BLAST_FALLBACK)   /* the library came late: the fallback's live edits go, our blast comes in */
            {
                HfField impact = HF_FIELD(ProjectileSettings, impact_explosion);
                hf->set_live(mod, g_he, &impact, NULL, 0);
                hf->set_live(mod, g_flak, &impact, NULL, 0);
                hf->log(mod, "Explosives Library is ready after the fallback: switching to the private blast");
            }
            g_blast = id;
            g_mode = BLAST_LIBRARY;
            hf->log(mod, "private blast %u: look of explosion %u (%s, %s), damage %u, radii %.1f / %.1f / %.1f (after %.0f s)", id,
                LE_LOOK_DONOR, LE_BLAST_NO_EFFECT ? "no particle effect" : "its particle effect", LE_BLAST_NO_SHAKE ? "no camera shake" : "its camera shake",
                g_damage, (double)LE_BLAST_INNER, (double)LE_BLAST_OUTER, (double)LE_BLAST_SHOCKWAVE, (double)g_waited);
            CompareWithSseo(mod);
            Point(mod, g_he, "HE");
            Point(mod, g_flak, "FLAK");
            return;
        }
    }
    if (g_mode == BLAST_FALLBACK) return;
    if (!g_waitLogged)
    {
        g_waitLogged = 1;
        hf->log(mod, "waiting for Explosives Library (%s); the rounds have no blast until then",
            g_lib == NULL ? "not loaded" : !g_damageSet ? "damage row not ready" : "registration refused for now");
    }
    if (g_waited >= LE_LIBRARY_WAIT)
    {
        if (g_lib != NULL && g_damageSet) hf->log(mod, "Explosives Library refused the blast for %.0f s; its status: %s", (double)g_waited, g_lib->status());
        Fallback(mod, g_lib == NULL ? "Explosives Library not loaded" : !g_damageSet ? "damage row not ready" : "the library refused it");
    }
}

/* The explosion row our rounds use right now (0: none yet). In the fallback it is the shared 167, so a blast of the
 * Breacher's that hits its own shooter is spared too. */
static uint32_t OurBlast(void) { return g_mode == BLAST_LIBRARY ? g_blast : g_mode == BLAST_FALLBACK ? LE_FALLBACK_BLAST : 0; }

static void Explosion(HfMod* mod, const HfEventInfo* e, void* user)
{
    const HfExplosionEvent* x = (const HfExplosionEvent*)e; (void)mod; (void)user;
    uint32_t ours = OurBlast();
    if (ours == 0 || x->type != ours || x->owner == 0) return;
    Recent* r = &g_recent[g_recentNext++ % SELF_BLASTS];
    memcpy(r->pos, x->position, sizeof r->pos);
    r->t = g_now > 0 ? g_now : 1e-6f;
    r->owner = x->owner;
    r->source = x->source;
}

/* 0.2.4, after a review:
 *  - who is a Helldiver comes from teammates.h (the avatar entity, not HF_ON_PLAYER_SPAWN's player entity);
 *  - a hit only counts as our blast's when it is no bigger than our blast can deal (LE_BLAST_STANDARD): a barrel, a
 *    mine or a grenade going off beside it is left alone;
 *  - "own blast on its shooter" is also a hit whose owner is the target itself, so it does not hang on what kind of
 *    id an explosion's owner is; another player's blast is told apart only when the blast's owner is a Helldiver we
 *    know. LE_DIAG logs the first hits near our blasts with every id, so a play test shows which of these hold. */
static void DamagePre(HfMod* mod, const HfEventInfo* e, void* user)
{
    HfDamagePreEvent* pre = (HfDamagePreEvent*)e; (void)user;
    const HfDamageEvent* d = &pre->damage;
    if (d->kind != KIND_EXPLOSION || d->amount <= 0 || OurBlast() == 0) return;
    const HfApi* hf = HF_API(mod);
    uint32_t owner = d->owner != NO_NETWORK ? hf->entity_of_network(mod, d->owner) : NONE;
    const float reach = (LE_BLAST_SHOCKWAVE + 1.0f) * (LE_BLAST_SHOCKWAVE + 1.0f);
    for (int i = 0; i < SELF_BLASTS; i++)
    {
        const Recent* r = &g_recent[i];
        if (r->t <= 0 || g_now - r->t > LE_SELF_WINDOW) continue;
        float dx = d->position[0] - r->pos[0], dy = d->position[1] - r->pos[1], dz = d->position[2] - r->pos[2];
        if (dx * dx + dy * dy + dz * dz > reach) continue;
        int ownHit = owner != NONE && owner == d->target;                 /* the hit's owner is who it lands on */
        int foreign = owner != NONE && owner != d->target && TmIs(owner);   /* credited to another Helldiver we know */
        int self = !foreign && (d->target == r->owner || (ownHit && TmIs(d->target)));
        int mate = !self && TmIs(d->target);
        int small = d->amount <= LE_BLAST_STANDARD;
        int others = !self && owner != NONE && owner != r->owner && TmIs(r->owner);   /* another player's blast */
        const char* verdict = !small ? "too big for our blast: left" : self ? "own shooter: CANCELLED" : !mate ? "not a Helldiver: left"
            : others ? "another player's blast: left" : "teammate: SHARE";
        if (g_diagLeft > 0)
        {
            g_diagLeft--;
            hf->log(mod, "diag blast hit: target %u (Helldiver %d) amount %d dealer %u owner %u->%u; blast of %u/%u (Helldiver %d), %d known -> %s",
                d->target, TmIs(d->target), d->amount, d->dealer, d->owner, owner, r->source, r->owner, TmIs(r->owner), TmCount(), verdict);
        }
        if (!small || (!self && (!mate || others))) continue;   /* not this blast's: another recent one may still claim it */
        if (self)
        {
            pre->cancel = 1;
            if (g_selfSaved++ < 6) hf->log(mod, "own blast on its shooter %u: %d damage cancelled", d->target, d->amount);
            return;
        }
        int32_t share = TmShare(d->amount, LE_TEAMMATE_SHARE);
        if (g_mateLogged++ < 6) hf->log(mod, "blast of %u on teammate %u: %d damage -> %d", r->owner, d->target, d->amount, share);
        if (share == 0) pre->cancel = 1; else pre->damage.amount = share;
        return;
    }
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)mod; (void)e; (void)user;
    memset(g_recent, 0, sizeof g_recent);
    g_selfSaved = g_mateLogged = 0;
    g_diagLeft = LE_DIAG ? 16 : 0;
}

static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    Dress(mod, g_he, &HE, 0.0f);
    Dress(mod, g_flak, &FLAK, LE_FLAK_FUSE);
    g_ready = 1;
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    HfDamage blast = {sizeof blast};
    blast.base = LE_BLAST_DAMAGE_BASE;
    blast.name = "cookie/liberator_explosive/blast_damage";
    g_damage = hf->add_damage(mod, &blast);
    if (g_damage == 0) { hf->log(mod, "the blast damage was not added: %s", hf->last_log(mod)); return 1; }
    HfProjectile he = {sizeof he};
    he.base = CONCUSSIVE_ROUND;
    he.name = "he_round";
    g_he = hf->add_projectile(mod, &he);
    HfProjectile flak = {sizeof flak};
    flak.base = CONCUSSIVE_ROUND;
    flak.name = "flak_round";
    g_flak = g_he ? hf->add_projectile(mod, &flak) : 0;
    if (g_he == 0 || g_flak == 0) { hf->log(mod, "the rounds were not added (%u, %u): %s", g_he, g_flak, hf->last_log(mod)); return 1; }

    g_set[0] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(g_he)};
    g_set[1] = (HfSet){HF_FIELD(ProjectileWeapon, weapon_function_projectile_type), HF_U32(g_flak)};
    g_set[2] = (HfSet){HF_FIELD(WeaponData, weapon_function_left), HF_U32(FUNCTION_PROGRAMMABLE_AMMO)};
    memset(&g_set[3], 0, sizeof g_set[3]);
    g_edit.size = sizeof g_edit;
    g_edit.entity = CONCUSSIVE;
    g_edit.set = g_set;
    if (hf->edit_entity(mod, &g_edit) != 0) { hf->log(mod, "the Liberator edit was refused: %s", hf->last_log(mod)); return 1; }
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    if (LE_NO_SELF_DAMAGE)
    {
        hf->subscribe(mod, HF_ON_EXPLOSION, Explosion, NULL, 0);
        hf->subscribe(mod, HF_ON_DAMAGE_PRE, DamagePre, NULL, 0);
        hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
        hf->subscribe(mod, HF_ON_SPAWN, TmEntitySpawn, NULL, 0);
        hf->subscribe(mod, HF_ON_HEAL, TmHealed, NULL, 0);
        hf->subscribe(mod, HF_ON_MISSION_END, TmMissionEnd, NULL, 0);
    }
    if (!hf->on_game_thread(mod, Tick, NULL)) { hf->log(mod, "no game-thread hook: the rounds get no blast"); return 1; }
    hf->log(mod, "Liberator Explosive " LE_VERSION ": HE round %u, FLAK round %u (fuse %.1f m), blast damage %u, ammo switch on the"
        " Concussive; blast look of explosion %u via Explosives Library", g_he, g_flak, (double)LE_FLAK_FUSE, g_damage, LE_LOOK_DONOR);
    return 0;
}
