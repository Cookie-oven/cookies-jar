/* Fire Mortar Sentry (cookie.fire-mortar) 2.1.0, HellForge SDK 16. 2026-11-17.
 *
 * Our Lua Fire Mortar 0.24 (the A/M-23 EMS Mortar Sentry lobbing napalm) as a NEW stratagem; the vanilla EMS Mortar stays
 * a stun mortar. Built like Beelzebub's Flame Mortar Sentry (read for the method, no code taken):
 *   shell      a copy of the EMS mortar's shell (154): FM_SHELLS per shot, bursting (at expiry, where the EMS field was)
 *              into the Eagle Napalm Airstrike's bomb blast (359, fire on the ground); its look is the A/M-12 Mortar
 *              Sentry's shell (346: the orange trail of 0.9), whose package is held so nobody needs a Mortar Sentry.
 *   sentry     a copy of the A/M-12 Mortar Sentry with records of its own (own_all), the EMS one's 16 volleys
 *              (FM_VOLLEYS): fires the shell, spread FM_SPREAD. Not a copy of the A/M-23 any more (2.0.0 was): the A/M-23's
 *              spawn ability (2458, a component HellForge cannot give a copy of its own) paints it with the EMS material
 *              whatever its unit says, and 0.9 showed the firing is the same without it. The A/M-12's package is the
 *              one its model is in, so nothing else is needed.
 *   paint      the 0.24 Hot Rod flames (FM_HOTROD): the unit cookie/fire_mortar/paint/mortar_turret that
 *              hellforge-data.json builds (the mortar's unit, its gun-body slot on a copy of the EMS material with the
 *              Hot Rod LUT and our flame mask, both shipped in data/).
 *   stratagem  a copy of the A/M-23's (hellpod, beacon, slot) delivering it, with the 0.2 icon and name.
 * Not here yet: the baked incendiary sound, the 0.24 blast tuning (100 damage, 1 / 12 / 14 m), the 7.3 s pause.
 *
 * 2.3.0 (playtest: "still shoots 4 times 3 rounds"): the firing rhythm is the sentry's BEHAVIOUR (its AI), not a weapon
 * field. Session a964f3f1 measured it: four shots a second apart, a 5 s pause, again; WeaponData.burst_rounds = 1
 * (2.2.0) changed nothing and is gone. The A/M-12 it copies runs the burst behaviour; the A/M-23 EMS Mortar runs the
 * one our Lua mod knew (324: one shot, then a 6 s wait). FM_EMS_RHYTHM gives our sentry the EMS mortar's behaviour id
 * (copied from its record when the data loads): one 3-shell salvo, then the wait.
 *
 * 2.4.0 (the user: "should leave a puddle of fire if its destroyed"): when one of our sentries is killed within
 * FM_PUDDLE_RECENT seconds of a hit that got through, the mod asks the game for one fire burst (2.4.1: FM_PUDDLE_BLAST,
 * the G-10 Incendiary grenade's; 2.4.0 asked for the shell's private napalm copy, which HellForge's spawn_explosion
 * refuses: not an explosion its catalogue knows) where the sentry was last hit. The SDK has no
 * "where is this entity", so the place is the position of the hits it took (a sentry does not move). Host only
 * (spawn_explosion); the burst is credited to this machine's player, as the shells' are to the sentry's owner. */
#include <stddef.h>
#include <string.h>
#include "hellforge_mod.h"
#include "explosives_library.h"
#include "config.h"

#define MORTAR_ENTITY HF_ENTITY_AM12_MORTAR_SENTRY    /* mortar_turret: no spawn ability */
#define EMS_SHELL HF_PROJECTILE_AM23_EMS_MORTAR_SENTRY   /* 154 */
#define MORTAR_SHELL HF_PROJECTILE_AM12_MORTAR_SENTRY    /* 346: orange trail */
#define PACKAGE_MORTAR 0x8C5A99A9A40D5B8Dull             /* packages/generated/loadout/mortar_turret */
#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull            /* the hellpod sentries come in (payload[1]) */
#define NAME "cookie/fire_mortar/"

static const char kDescription[] =
    "A mortar sentry that fires napalm, three shells at a time, and leaves the ground burning. It does not check who "
    "is standing there. Keep your distance, or keep moving.";

static HfSet g_set[48];
#define EMS_ENTITY HF_ENTITY_AM23_EMS_MORTAR_SENTRY
static const HfCopy g_copy[] = {
    {EMS_ENTITY, HF_FIELD(Behavior, behavior_id)},   /* 2.3.0: the EMS mortar's AI: one shot, then a wait */
    {0}
};
static HfEntityDef g_sentry = {
    .size = sizeof(HfEntityDef),
    .name = NAME "fire_mortar_sentry",
    .base = MORTAR_ENTITY,
#if FM_HOTROD
    .unit = NAME "paint/mortar_turret",
#endif
    .own_all = 1,
#if FM_EMS_RHYTHM
    .copy = g_copy,
#endif
    .set = g_set,
    .title = "Fire Mortar Sentry",
    .designation = "A/M-23F",
    .description = kDescription,
};
static HfRef g_ref;
static uint32_t g_shell, g_type;

/* 2.2.0 (playtest: "the visual mushroom cloud shouldn't be there at all"): the shell bursts as a PRIVATE copy of the
 * napalm blast 359 from Explosives Library, without its particle effect (the fireball and mushroom cloud) and without
 * its camera shake. Damage, radii and the fire it leaves on the ground are the copy's own (a damage row of ours, copied
 * from 390). The Eagle Napalm Airstrike itself is not touched. Until the library has it, or without it: blast 359.
 * 2.5.0 (playtest: "shell impact on ground needs to have the incendiary impact particles, it has none right now"): the
 * private copy now takes its look (particles and sound) from FM_BURST_LOOK, the G-13 Incendiary Impact grenade's
 * blast, instead of having none; the napalm damage row and the napalm blast's radii stay (EL_RADII). Neither the
 * grenade nor the airstrike is touched. */
#define FM_BLAST_DAMAGE 390u                    /* the damage row 359 deals (references.json) */
#define FM_BLAST_PACKAGE (FM_BURST_LOOK != 0 ? FM_BURST_PACKAGE : 0xDE456F55554ABB56ull)  /* the look's package; 359's: eagle_napalm */
#define FM_BLAST_KEY "cookie/fire_mortar/napalm" /* Explosives Library key: a fixed id in our fork's list */
static uint32_t g_fmDamage, g_fmBlast;
static const ElApi* g_fmLib;
static int g_fmRows, g_fmSaid, g_fmRewrites;
static float g_fmWaited, g_fmRetry;

static void FmPoint(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_shell);
    if (p == NULL || p->type != g_shell || g_fmBlast == 0 || p->expiry_explosion == g_fmBlast) return;
    uint32_t was = p->expiry_explosion;
    p->expiry_explosion = g_fmBlast;
    if (g_fmRewrites++ < 6) hf->log(mod, "shell %u: bursts as explosion %u now (was %u): napalm without the mushroom cloud", g_shell, g_fmBlast, was);
}

static void FmTick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (!g_fmRows || g_fmDamage == 0) return;
    if (g_fmBlast == 0) g_fmWaited += dt;
    g_fmRetry -= dt;
    if (g_fmRetry > 0) return;
    g_fmRetry = g_fmBlast != 0 || !g_fmSaid ? 1.0f : 5.0f;
    const HfApi* hf = HF_API(mod);
    if (g_fmBlast != 0) { FmPoint(mod); return; }
    if (g_fmLib == NULL) g_fmLib = ElFind();
    if (g_fmLib != NULL && hf->damage_row(g_fmDamage) != 0)
    {
        ElExplosion def;
        memset(&def, 0, sizeof def);
        def.size = sizeof def;
        def.base = FM_BURST_LOOK != 0 ? FM_BURST_LOOK : FM_BLAST;
        def.damage = g_fmDamage;
        def.flags = FM_BURST_LOOK != 0 ? EL_RADII | EL_NO_SHAKE : EL_NO_EFFECT | EL_NO_SHAKE;
        def.inner_radius = FM_BLAST_INNER; def.outer_radius = FM_BLAST_OUTER; def.shockwave_radius = FM_BLAST_SHOCKWAVE;
        def.name = FM_BLAST_KEY;
        def.package = FM_BLAST_PACKAGE;
        uint32_t id = g_fmLib->register_explosion(&def);
        if (id != 0)
        {
            g_fmBlast = id;
            hf->log(mod, "napalm burst: private explosion %u (the look of %u, no shake; napalm radii), own damage row %u, after %.0f s",
                id, FM_BURST_LOOK != 0 ? FM_BURST_LOOK : FM_BLAST, g_fmDamage, (double)g_fmWaited);
            FmPoint(mod);
            return;
        }
    }
    if (!g_fmSaid && g_fmWaited >= FM_LIBRARY_WAIT)
    {
        g_fmSaid = 1;
        hf->log(mod, "napalm burst: no private copy yet (%s); the shell keeps blast %u with its mushroom cloud; still trying",
            g_fmLib == NULL ? "Explosives Library not loaded" : g_fmLib->status(), FM_BLAST);
    }
}

static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_shell);
    if (p == NULL || p->type != g_shell) { hf->log(mod, "shell %u has no row", g_shell); return; }
    p->pellet_count = FM_SHELLS;   /* its own row: the mod may write it */
    g_fmRows = 1;
    FmPoint(mod);                  /* a data reload puts the deferred 359 back: ours again */
    hf->log(mod, "shell %u: %u per shot, burst %u at expiry (impact %u), velocity %.0f", g_shell, p->pellet_count,
        p->expiry_explosion, p->impact_explosion, (double)p->velocity);
}

static void Hold(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    if (FM_ORANGE_TRAIL && !HF_API(mod)->load_package(mod, PACKAGE_MORTAR))
        HF_API(mod)->log(mod, "the Mortar Sentry package could not be held: %s", HF_API(mod)->last_log(mod));
}

/* 2.2.0 (playtest: "should be fully fire resistant"): no stats field makes an entity fireproof, so the fire is taken off
 * as it lands (HF_ON_DAMAGE_PRE), for the Fire Mortar's own sentries only (their entities come from HF_ON_SPAWN):
 *   - every damage-over-time tick (kind 2: burning, whoever lit it; gas and acid too);
 *   - the blast of a napalm burst of ours that went off nearby a moment ago (kind 4).
 * FM_DIAG logs the first hits a Fire Mortar takes each mission with their kind and element: what fire looks like here
 * is not documented, and a flame's direct hit may still get through. */
#define FM_SENTRIES 16
#define FM_BURSTS 16
#define FM_BURST_SECONDS 1.0f
#define FM_BURST_REACH 17.0f       /* m: the napalm blast's 15 m shockwave and a little */
#define KIND_DOT 2u
#define KIND_EXPLOSION 4u
static uint32_t g_sentries[FM_SENTRIES];
static unsigned g_sentryNext;
typedef struct { float pos[3], hit; int known; } FmSeen;   /* where a sentry was hit, and when a hit last got through */
static FmSeen g_seen[FM_SENTRIES];
#define FM_PUDDLES 4
typedef struct { float pos[3], left; uint32_t sentry; } FmPuddle;   /* a burst still to be asked for (left > 0) */
static FmPuddle g_puddles[FM_PUDDLES];
static int g_puddleStats[4];   /* made, sentries that went with no puddle, bursts refused, bursts given up on */
typedef struct { float pos[3], t; } FmBurst;
static FmBurst g_bursts[FM_BURSTS];
static unsigned g_burstNext;
static float g_fmNow;
static int g_fmDiag, g_fmSaved;

static int SentryIndex(uint32_t entity)
{
    if (entity == 0) return -1;
    for (int i = 0; i < FM_SENTRIES; i++) if (g_sentries[i] == entity) return i;
    return -1;
}
static int IsOurSentry(uint32_t entity) { return SentryIndex(entity) >= 0; }
static void FmSpawned(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)mod; (void)user;
    const HfSpawnEvent* s = (const HfSpawnEvent*)e;
    if (g_ref == 0 || s->entity == 0) return;
    if (s->resource == g_ref)
    {
        if (IsOurSentry(s->entity)) return;
        unsigned at = g_sentryNext++ % FM_SENTRIES;
        g_sentries[at] = s->entity;
        memset(&g_seen[at], 0, sizeof g_seen[at]);
        return;
    }
    /* 2.3.1: an entity id handed out again to something else (a dead sentry's id reused) is no longer ours: without this
     * the new owner of the id would be fireproof until the next mission. */
    for (int i = 0; i < FM_SENTRIES; i++) if (g_sentries[i] == s->entity) g_sentries[i] = 0;
}
static void FmExploded(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)mod; (void)user;
    const HfExplosionEvent* x = (const HfExplosionEvent*)e;
    if (x->type != FM_BLAST && (g_fmBlast == 0 || x->type != g_fmBlast)) return;
    FmBurst* b = &g_bursts[g_burstNext++ % FM_BURSTS];
    memcpy(b->pos, x->position, sizeof b->pos);
    b->t = g_fmNow > 0 ? g_fmNow : 1e-6f;
}
/* The clock, and the bursts still owed to destroyed sentries (asked for here, on the game thread, not inside the kill). */
static void FmClock(HfMod* mod, float dt, void* user)
{
    (void)user;
    g_fmNow += dt;
    const HfApi* hf = HF_API(mod);
    for (int i = 0; i < FM_PUDDLES; i++)
    {
        FmPuddle* p = &g_puddles[i];
        if (p->left <= 0) continue;
        uint32_t type = FM_PUDDLE_BLAST;   /* 2.4.1: a row HellForge's spawn_explosion takes (config.h) */
        int did = hf->spawn_explosion(mod, type, p->pos);
        if (did == (int)HF_ACT_WAITING)
        {
            p->left -= dt;
            if (p->left <= 0) { g_puddleStats[3]++; hf->log(mod, "puddle: gave up on Fire Mortar %u's fire: explosion %u's package did not load in %.0f s", p->sentry, type, (double)FM_PUDDLE_TRIES); }
            continue;
        }
        p->left = 0;
        if (did == 0) { g_puddleStats[2]++; hf->log(mod, "puddle: Fire Mortar %u's fire was refused (%s)", p->sentry, hf->last_log(mod)); }
        else { g_puddleStats[0]++; hf->log(mod, "puddle: fire left where Fire Mortar %u stood: explosion %u at %.1f %.1f %.1f", p->sentry, type, (double)p->pos[0], (double)p->pos[1], (double)p->pos[2]); }
    }
}
static void FmKilled(HfMod* mod, const HfEventInfo* e, void* user)
{
    const HfKillEvent* k = (const HfKillEvent*)e; (void)user;
    const HfApi* hf = HF_API(mod);
    int at = SentryIndex(k->victim);
    if (at < 0) return;
    const FmSeen* s = &g_seen[at];
    float since = s->hit > 0 ? g_fmNow - s->hit : -1.0f;
    const char* why = NULL;
    if (!FM_PUDDLE) why = "FM_PUDDLE is 0";
    else if (hf->size < offsetof(HfApi, spawn_explosion) + sizeof(void*) || hf->spawn_explosion == NULL) why = "this HellForge cannot make an explosion";
    else if (!s->known) why = "it never took a hit, so where it stood is not known";
    else if (since < 0 || since > FM_PUDDLE_RECENT) why = "no hit got through just before: it ran out or was removed, not destroyed";
    FmPuddle* p = NULL;
    for (int i = 0; why == NULL && i < FM_PUDDLES && p == NULL; i++) if (g_puddles[i].left <= 0) p = &g_puddles[i];
    if (why == NULL && p == NULL) why = "too many at once";
    if (why == NULL)
    {
        memcpy(p->pos, s->pos, sizeof p->pos);
        p->left = FM_PUDDLE_TRIES;
        p->sentry = k->victim;
    }
    else g_puddleStats[1]++;
    hf->log(mod, "Fire Mortar %u went (dealer %u, kind %u, element %u; last hit through %.1f s ago): %s%s", k->victim, k->dealer, k->kind, k->element,
        (double)since, why == NULL ? "leaving fire" : "no fire: ", why == NULL ? "" : why);
    g_sentries[at] = 0;
    memset(&g_seen[at], 0, sizeof g_seen[at]);
}
static void FmDamagePre(HfMod* mod, const HfEventInfo* e, void* user)
{
    HfDamagePreEvent* pre = (HfDamagePreEvent*)e; (void)user;
    const HfDamageEvent* d = &pre->damage;
    int at = SentryIndex(d->target);
    if (at < 0 || d->amount == 0) return;
    /* where it stands: any hit's position (a blast's may be the blast's own centre: only until a better one comes) */
    if (FM_PUDDLE && (d->position[0] != 0 || d->position[1] != 0 || d->position[2] != 0) && (d->kind != KIND_EXPLOSION || !g_seen[at].known))
    {
        memcpy(g_seen[at].pos, d->position, sizeof g_seen[at].pos);
        g_seen[at].known = 1;
    }
    int fire = FM_FIREPROOF && d->amount > 0 && d->kind == KIND_DOT;
    if (FM_FIREPROOF && d->amount > 0 && !fire && d->kind == KIND_EXPLOSION)
        for (int i = 0; i < FM_BURSTS && !fire; i++)
        {
            const FmBurst* b = &g_bursts[i];
            if (b->t <= 0 || g_fmNow - b->t > FM_BURST_SECONDS) continue;
            float dx = d->position[0] - b->pos[0], dy = d->position[1] - b->pos[1], dz = d->position[2] - b->pos[2];
            fire = dx * dx + dy * dy + dz * dz <= FM_BURST_REACH * FM_BURST_REACH;
        }
    if (g_fmDiag > 0)
    {
        g_fmDiag--;
        HF_API(mod)->log(mod, "diag: Fire Mortar %u hit: kind %u element %u amount %d -> %s", d->target, d->kind, d->element, d->amount,
            fire ? "fire: CANCELLED" : "left");
    }
    if (!fire) { g_seen[at].hit = g_fmNow > 0 ? g_fmNow : 1e-6f; return; }   /* a hit that gets through (amount -1: a kill) */
    pre->cancel = 1;
    g_fmSaved++;
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* u)
{
    memset(g_sentries, 0, sizeof g_sentries);
    memset(g_seen, 0, sizeof g_seen);
    memset(g_puddles, 0, sizeof g_puddles);
    memset(g_puddleStats, 0, sizeof g_puddleStats);
    memset(g_bursts, 0, sizeof g_bursts);
    g_fmDiag = FM_DIAG ? 16 : 0;
    g_fmSaved = 0;
    (void)e; (void)u;
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    const HfProjectileWeapon* pw = (const HfProjectileWeapon*)hf->component_record("ProjectileWeaponComponentData", g_ref, &stride);
    const HfWeaponData* wd = (const HfWeaponData*)hf->component_record("WeaponDataComponentData", g_ref, &stride);
    const HfWeaponMagazine* wm = (const HfWeaponMagazine*)hf->component_record("WeaponMagazineComponentData", g_ref, &stride);
    if (pw && wd && wm) hf->log(mod, "mission: the Fire Mortar fires shell %u%s, spread %.0f / %.0f, %u volleys", pw->projectile,
        pw->projectile == g_shell ? "" : " (NOT its shell)", (double)wd->horizontal_spread, (double)wd->vertical_spread, wm->capacity);
    else hf->log(mod, "mission: the Fire Mortar's records were not found (%d %d %d)", pw != NULL, wd != NULL, wm != NULL);
    {
        /* 2.3.0: the rhythm is the behaviour: say which one each mortar runs */
        const HfBehavior* ours = (const HfBehavior*)hf->component_record("BehaviorComponentData", g_ref, &stride);
        const HfBehavior* am12 = (const HfBehavior*)hf->component_record("BehaviorComponentData", MORTAR_ENTITY, &stride);
        const HfBehavior* ems = (const HfBehavior*)hf->component_record("BehaviorComponentData", EMS_ENTITY, &stride);
        const HfWeaponData* w12 = (const HfWeaponData*)hf->component_record("WeaponDataComponentData", MORTAR_ENTITY, &stride);
        const HfWeaponData* wems = (const HfWeaponData*)hf->component_record("WeaponDataComponentData", EMS_ENTITY, &stride);
        hf->log(mod, "mission: behaviour: ours %d, A/M-12 %d (bursts of 4), EMS %d (single shots)%s; burst_rounds ours %d, A/M-12 %d, EMS %d",
            ours ? (int)ours->behavior_id : -1, am12 ? (int)am12->behavior_id : -1, ems ? (int)ems->behavior_id : -1,
            !FM_EMS_RHYTHM ? "" : ours && ems && ours->behavior_id == ems->behavior_id ? ": ours fires single salvos" : ": NOT the EMS one, the salvo fix is not in",
            wd ? (int)wd->burst_rounds : -1, w12 ? (int)w12->burst_rounds : -1, wems ? (int)wems->burst_rounds : -1);
    }
    /* 2.1.1: the napalm burst waits for the Eagle Napalm package; say whether it is in (as Gas Barrage does) */
    const HfProjectileSettings* shell = (const HfProjectileSettings*)hf->projectile_row(g_shell);
    if (shell != NULL) hf->log(mod, "mission: shell %u bursts as explosion %u (%s)", g_shell, shell->expiry_explosion,
        g_fmBlast != 0 && shell->expiry_explosion == g_fmBlast ? "napalm, no mushroom cloud" : shell->expiry_explosion == FM_BLAST ? "napalm with its mushroom cloud"
        : "NOT napalm yet: its package is not in");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    HfProjectile shell = {sizeof shell};
    shell.base = EMS_SHELL;
    shell.name = NAME "napalm_shell";
    if (FM_ORANGE_TRAIL) shell.visual_from = MORTAR_SHELL;
    g_shell = hf->add_projectile(mod, &shell);
    if (g_shell == 0) { hf->log(mod, "the shell was refused: %s", hf->last_log(mod)); return 1; }
    /* a reference: HellForge loads the Napalm Airstrike's package for it */
    if (hf_set(mod, g_shell, ProjectileSettings, expiry_explosion, HF_U32(FM_BLAST)) != 0)
    { hf->log(mod, "the napalm burst %u was refused: %s", FM_BLAST, hf->last_log(mod)); return 1; }
    if (FM_NO_MUSHROOM)
    {
        HfDamage burn = {sizeof burn};
        burn.base = FM_BLAST_DAMAGE;
        burn.name = NAME "napalm_damage";
        g_fmDamage = hf->add_damage(mod, &burn);
        if (g_fmDamage == 0) hf->log(mod, "napalm burst: its damage row was not added (%s): blast %u with its mushroom cloud", hf->last_log(mod), FM_BLAST);
        else if (hf->on_game_thread(mod, FmTick, NULL) == 0) { hf->log(mod, "napalm burst: no game-thread hook: blast %u with its mushroom cloud", FM_BLAST); g_fmDamage = 0; }
    }

    int n = 0;
    g_set[n++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(g_shell)};
    g_set[n++] = (HfSet){HF_FIELD(WeaponMagazine, first_projectile), HF_U32(g_shell)};
    for (int i = 0; i < 32; i++) g_set[n++] = (HfSet){HF_FIELD_AT(WeaponMagazine, pattern, i), HF_U32(g_shell)};
    g_set[n++] = (HfSet){HF_FIELD(WeaponData, horizontal_spread), HF_F32(FM_SPREAD)};
    g_set[n++] = (HfSet){HF_FIELD(WeaponData, vertical_spread), HF_F32(FM_SPREAD)};
    g_set[n++] = (HfSet){HF_FIELD(WeaponMagazine, capacity), HF_U32(FM_VOLLEYS)};
    g_set[n] = (HfSet){0};
    g_ref = hf->register_entity(mod, &g_sentry);
    if (!g_ref) { hf->log(mod, "the sentry was refused: %s", hf->last_log(mod)); return 1; }

    static uint64_t payload[2];
    payload[0] = g_ref;
    payload[1] = SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_AM23_EMS_MORTAR_SENTRY;
    s.name = NAME "fire_mortar_sentry";
    s.title = "Fire Mortar Sentry";
    s.description = kDescription;
    s.code = FM_CODE;
    s.icon = NAME "icons/fire_mortar";
    s.cooldown = FM_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.flags = HF_TRAIT_HELLPOD | HF_TRAIT_SENTRY | HF_TRAIT_EXPLOSIVE | HF_TRAIT_FIRE;
    g_type = hf->add_stratagem(mod, &s);
    if (g_type == 0) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }

    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->on(mod, HF_EVENT_ENTITIES_READY, Hold, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    if (FM_FIREPROOF || FM_PUDDLE)
    {
        hf->subscribe(mod, HF_ON_SPAWN, FmSpawned, NULL, 0);
        hf->subscribe(mod, HF_ON_EXPLOSION, FmExploded, NULL, 0);
        hf->subscribe(mod, HF_ON_DAMAGE_PRE, FmDamagePre, NULL, 0);
        if (FM_PUDDLE) hf->subscribe(mod, HF_ON_KILL, FmKilled, NULL, 0);
        hf->on_game_thread(mod, FmClock, NULL);
    }
    hf->log(mod, "Fire Mortar Sentry 2.5.1: stratagem %u (%s), shell %u (x%u, napalm %u%s), sentry %016llx (A/M-12 copy, %u volleys%s)",
        g_type, FM_CODE, g_shell, FM_SHELLS, FM_BLAST, FM_ORANGE_TRAIL ? ", orange trail" : "", (unsigned long long)g_ref, FM_VOLLEYS,
        FM_HOTROD ? ", Hot Rod paint" : "");
    return 0;
}
