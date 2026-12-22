/* Lingering gas clouds (cookie.sterilizer-acid 0.8.0, 2026-11-21). The user: "lingering gas clouds for the sterilizer".
 *
 * A first try, to be judged in game. Where the Sterilizer's spray keeps hitting enemies, the mod asks the game for one
 * of its own gas bursts (config.h, GAS_CLOUD_EXPLOSION: 177, the G-4 Gas grenade's, a row HellForge's catalogue marks as
 * leaving a lingering status field). The cloud itself is the game's: its look, its size, how long it stays and what it
 * does to whoever stands in it (Helldivers too, like a thrown G-4). No row is written or copied, so the grenade, the Dog
 * Breath and every other gas source stay exactly as they are.
 *
 *   where     the place where the Sterilizer's spray lands on an enemy, its gas ticks included (0.8.1; HfDamageEvent.position: the SDK's only position; there is
 *             no "where does the Helldiver aim", so spray that lands on bare ground leaves nothing). Hits on friends and
 *             Helldivers never count. The Re-Educator's darts only with GAS_CLOUD_REEDUCATOR.
 *   when      after GAS_CLOUD_HITS such hits, each within GAS_CLOUD_WINDOW s of the one before, that landed farther than
 *             GAS_CLOUD_SPACING m from every cloud of ours still counted as live (GAS_CLOUD_SECONDS); at least
 *             GAS_CLOUD_GAP s after the last cloud; at most GAS_CLOUD_MAX live at once.
 *   how       hf->spawn_explosion, from the game-thread tick: host only, credited to this machine's Helldiver. It loads
 *             the row's package first (HF_ACT_WAITING): asked again for GAS_CLOUD_TRIES s, then given up.
 *
 * Why the game's own row and not a private copy with our slow instead of gas confusion: HellForge's spawn_explosion only
 * takes explosions its catalogue knows the packages of (actions.c, RefCheck), and an Explosives Library copy is not one.
 * So enemies in a cloud get the grenade's gas, confusion included (expected, unplayed). The Sterilizer's own rules (60 a
 * second, x2, the slow, Acid Storm) still only reach what the guns hit directly; gas_rework.h is unchanged.
 *
 * 0.9.0 (played: "gas cloud spawn like the gas grenade with explosion which isnt what i asked"; the user then picked a
 * haze trailing the spray, and gas that still hurts them): smaller, more frequent puffs, and no blast: a private copy of
 * 177 without its particle effect and shake (config.h, GAS_CLOUD_QUIET_BURST), carried by a dart of ours fired straight
 * down onto the spot (spawn_explosion refuses private rows; spawn_projectile takes our dart, a copy of a catalogued one).
 * Not known until played: whether the lingering gas survives without the particle effect, and whether a sound is left.
 *
 * Included by sterilizer_acid.c after gas_rework.h. */
#pragma once
#include <math.h>
#include <stddef.h>
#include "explosives_library.h"   /* 0.9.0: the quiet puff */

#define GC_SLOTS 8
#if GAS_CLOUD_MAX > GC_SLOTS
#error GAS_CLOUD_MAX is larger than GC_SLOTS
#endif
typedef struct { float pos[3], until, tries; int made; } GcCloud;   /* made 0: still to be asked for */
static GcCloud gcC[GC_SLOTS];
static int gcCount, gcHits, gcSaid, gcDiag, gcGunDiag;
static float gcLastHit, gcLastCloud, gcQuietUntil, gcSince;
/* 0.9.0: the quiet puff's parts: our damage row, our carrier dart, the private explosion; rows ready; the library */
static uint32_t gcDamage, gcShot, gcPrivate;
static int gcRows, gcLibSaid;
static float gcRetry, gcWaited;
static const ElApi* gcLib;
static int gcStats[7];   /* clouds left, refused, given up while the package loaded, hits counted towards one,
                          * hits inside a live cloud, hits at the limit, hits with no position */

static void GcReset(void)
{
    gcCount = gcHits = gcSaid = gcGunDiag = 0;
    gcDiag = GAS_CLOUD_DIAG;
    gcLastHit = gcLastCloud = -1000.0f;
    gcQuietUntil = gcSince = 0;
    memset(gcStats, 0, sizeof gcStats);
}

static int GcCan(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (!GAS_CLOUD) return 0;
    int boom = hf->size >= offsetof(HfApi, spawn_explosion) + sizeof(void*) && hf->spawn_explosion != NULL;
    int shot = hf->size >= offsetof(HfApi, spawn_projectile) + sizeof(void*) && hf->spawn_projectile != NULL;
    if (!GAS_CLOUD_QUIET_BURST) return boom;
    return gcShot != 0 && (shot || (GAS_CLOUD_BLAST_FALLBACK && boom));
}

/* 0.9.0, from hellforge_mod_init: our damage row and the carrier dart. The dart names 177 for now, so HellForge holds its
 * package; it bursts into the private copy once the library has made it (GcPoint). */
static void GcRows(HfMod* mod, HfEvent event, void* user);
static void GcInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (!GAS_CLOUD || !GAS_CLOUD_QUIET_BURST) return;
    HfDamage dmg = {sizeof dmg};
    dmg.base = GAS_CLOUD_DAMAGE;
    dmg.name = "cookie/sterilizer_acid/haze_damage";
    dmg.scale = GAS_CLOUD_DAMAGE_SCALE;
    gcDamage = hf->add_damage(mod, &dmg);
    if (gcDamage == 0) { hf->log(mod, "clouds: our damage row was refused (%s): no clouds", hf->last_log(mod)); return; }
    HfProjectile dart = {sizeof dart};
    dart.base = GAS_CLOUD_CARRIER;
    dart.name = "cookie/sterilizer_acid/haze_carrier";
    dart.damage = gcDamage;
    gcShot = hf->add_projectile(mod, &dart);
    if (gcShot == 0) { hf->log(mod, "clouds: the carrier dart was refused (%s): no clouds", hf->last_log(mod)); return; }
    if (hf_set(mod, gcShot, ProjectileSettings, impact_explosion, HF_U32(GAS_CLOUD_EXPLOSION)) != 0
        || hf_set(mod, gcShot, ProjectileSettings, expiry_explosion, HF_U32(GAS_CLOUD_EXPLOSION)) != 0)
    { hf->log(mod, "clouds: the carrier's burst was refused (%s): no clouds", hf->last_log(mod)); gcShot = 0; return; }
    hf->on(mod, HF_EVENT_PROJECTILES_READY, GcRows, NULL);
}

/* The carrier's row, when it bursts into the private copy: that is when a puff is quiet. */
static int GcQuiet(HfMod* mod)
{
    if (gcShot == 0 || gcPrivate == 0) return 0;
    const HfProjectileSettings* p = (const HfProjectileSettings*)HF_API(mod)->projectile_row(gcShot);
    return p != NULL && p->type == gcShot && p->impact_explosion == gcPrivate && p->expiry_explosion == gcPrivate;
}
static void GcPoint(HfMod* mod)
{
    if (gcShot == 0 || gcPrivate == 0) return;
    HfProjectileSettings* p = (HfProjectileSettings*)HF_API(mod)->projectile_row(gcShot);
    if (p == NULL || p->type != gcShot) return;
    p->impact_explosion = gcPrivate;   /* its own row: the mod may write it */
    p->expiry_explosion = gcPrivate;
}
static void GcRows(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    gcRows = 1;
    GcPoint(mod);   /* a data reload puts the 177 back: ours again */
}

/* Game thread, about once a second: the private copy, asked of the library until it has it; then kept on the carrier. */
static void GcRegister(HfMod* mod, float dt)
{
    if (gcShot == 0) return;
    if (gcPrivate == 0) gcWaited += dt;
    gcRetry -= dt;
    if (gcRetry > 0) return;
    gcRetry = gcPrivate != 0 || !gcLibSaid ? 1.0f : 5.0f;
    const HfApi* hf = HF_API(mod);
    if (gcPrivate != 0) { GcPoint(mod); return; }
    if (!gcRows) return;
    if (gcLib == NULL) gcLib = ElFind();
    if (gcLib != NULL && hf->damage_row(gcDamage) != 0)
    {
        ElExplosion def;
        memset(&def, 0, sizeof def);
        def.size = sizeof def;
        def.base = GAS_CLOUD_EXPLOSION;
        def.damage = gcDamage;
        def.flags = EL_NO_EFFECT | EL_NO_SHAKE | EL_NO_SOUND;   /* 0.9.1: no sound either (needs the library 0.3.0-cookie.7) */
        def.name = GAS_CLOUD_KEY;
        def.package = GAS_CLOUD_PACKAGE;
        uint32_t id = gcLib->register_explosion(&def);
        if (id != 0)
        {
            gcPrivate = id;
            GcPoint(mod);
            hf->log(mod, "clouds: quiet puff ready: private explosion %u (a copy of %u without its particle effect, shake and sound, damage row %u at x%.2f), carried by dart %u, after %.0f s",
                id, GAS_CLOUD_EXPLOSION, gcDamage, (double)GAS_CLOUD_DAMAGE_SCALE, gcShot, (double)gcWaited);
            return;
        }
    }
    if (!gcLibSaid && gcWaited >= GAS_CLOUD_LIBRARY_WAIT)
    {
        gcLibSaid = 1;
        hf->log(mod, "clouds: no quiet puff yet (%s): %s; still trying", gcLib == NULL ? "Explosives Library not loaded" : gcLib->status(),
            GAS_CLOUD_BLAST_FALLBACK ? "the grenade's own burst meanwhile" : "no puffs meanwhile");
    }
}

/* One puff at p: an answer as spawn_explosion's, or -1 while the quiet puff is not ready (asked again, like a package). */
static int GcSpawn(HfMod* mod, const float* p)
{
    const HfApi* hf = HF_API(mod);
    if (!GAS_CLOUD_QUIET_BURST) return hf->spawn_explosion(mod, GAS_CLOUD_EXPLOSION, p);
    if (GcQuiet(mod) && hf->size >= offsetof(HfApi, spawn_projectile) + sizeof(void*) && hf->spawn_projectile != NULL)
    {
        float from[3] = {p[0], p[1], p[2] + GAS_CLOUD_DROP}, down[3] = {0, 0, -1.0f};
        return hf->spawn_projectile(mod, gcShot, from, down);
    }
    if (GAS_CLOUD_BLAST_FALLBACK && hf->size >= offsetof(HfApi, spawn_explosion) + sizeof(void*) && hf->spawn_explosion != NULL)
        return hf->spawn_explosion(mod, GAS_CLOUD_EXPLOSION, p);
    return -1;
}

static float GcDistance(const float* a, const float* b)
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

/* The nearest cloud of ours still counted as live (asked for or made), and how far it is; NULL none. */
static GcCloud* GcNearest(const float* p, float t, float* distance)
{
    GcCloud* best = NULL;
    for (int i = 0; i < gcCount; i++)
    {
        if (gcC[i].until <= t) continue;
        float d = GcDistance(gcC[i].pos, p);
        if (best == NULL || d < *distance) { best = &gcC[i]; *distance = d; }
    }
    return best;
}

/* A direct hit of the Sterilizer on an enemy, at p. */
static void GcHit(HfMod* mod, const float* p, float t)
{
    float d = 0;
    if (!GcCan(mod) || t < gcQuietUntil) return;
    if (!isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2]) || (p[0] == 0 && p[1] == 0 && p[2] == 0)) { gcStats[6]++; return; }
    if (GcNearest(p, t, &d) != NULL && d < GAS_CLOUD_SPACING) { gcStats[4]++; return; }
    if (t - gcLastHit > GAS_CLOUD_WINDOW) gcHits = 0;
    gcLastHit = t;
    gcHits++;
    gcStats[3]++;
    if (gcHits < GAS_CLOUD_HITS || t - gcLastCloud < GAS_CLOUD_GAP) return;
    if (gcCount >= GAS_CLOUD_MAX) { gcStats[5]++; return; }
    GcCloud* c = &gcC[gcCount++];
    memcpy(c->pos, p, sizeof c->pos);
    c->until = t + GAS_CLOUD_SECONDS;
    c->tries = GAS_CLOUD_TRIES;
    c->made = 0;
    gcHits = 0;
    gcLastCloud = t;
}

/* Game thread: the clouds owed are asked for; the ones that have run out are forgotten. */
static void GcTick(HfMod* mod, float dt, float t, int inMission)
{
    if (GAS_CLOUD && GAS_CLOUD_QUIET_BURST) GcRegister(mod, dt);
    if (!inMission || gcCount == 0) return;
    gcSince += dt;
    if (gcSince < GAS_CLOUD_POLL) return;
    float waited = gcSince;
    gcSince = 0;
    const HfApi* hf = HF_API(mod);
    for (int i = 0; i < gcCount; )
    {
        GcCloud* c = &gcC[i];
        int drop = c->until <= t;
        if (!drop && !c->made && (!GcCan(mod) || t < gcQuietUntil)) drop = 1;   /* a cloud that comes late is no use */
        if (!drop && !c->made)
        {
            int did = GcSpawn(mod, c->pos);
            if (did == (int)HF_ACT_WAITING || did < 0)
            {
                c->tries -= waited;
                if (c->tries <= 0)
                {
                    drop = 1; gcStats[2]++;
                    if (gcStats[2] <= 3) hf->log(mod, "cloud: gave up on one: %s in %.0f s", did < 0 ? "the quiet puff was not ready" : "its package did not load", (double)GAS_CLOUD_TRIES);
                }
            }
            else if (did == 0)
            {
                const char* why = hf->last_log(mod);
                int host = why != NULL && strstr(why, "only the host") != NULL;
                drop = 1; gcStats[1]++;
                gcQuietUntil = t + (host ? GAS_CLOUD_QUIET_HOST : GAS_CLOUD_QUIET);
                if (gcSaid < 3) { gcSaid++; hf->log(mod, "cloud: refused (%s): none for %.0f s", why != NULL ? why : "?", (double)(host ? GAS_CLOUD_QUIET_HOST : GAS_CLOUD_QUIET)); }
            }
            else
            {
                c->made = 1;
                c->until = t + GAS_CLOUD_SECONDS;
                gcStats[0]++;
                if (gcStats[0] <= 6) hf->log(mod, "cloud %d: %s at %.1f %.1f %.1f (answer %d)", gcStats[0], GcQuiet(mod) ? "quiet puff (carrier dart)" : "the grenade's burst 177",
                    (double)c->pos[0], (double)c->pos[1], (double)c->pos[2], did);
            }
        }
        if (drop) { gcC[i] = gcC[--gcCount]; continue; }
        i++;
    }
}

/* 0.8.1: the first GC_GUN_DIAG hits of our guns each mission, as the game sends them (kind, element, amount, place): the
 * clouds need the place, and gas ticks may come without one. */
#define GC_GUN_DIAG 8
static void GcGunDiag(HfMod* mod, const HfDamageEvent* d, int sterilizer)
{
    if (!GAS_CLOUD || gcGunDiag >= GC_GUN_DIAG) return;
    gcGunDiag++;
    HF_API(mod)->log(mod, "diag gun hit: %s on target %u, kind %u element %u amount %d, at %.1f %.1f %.1f", sterilizer ? "Sterilizer" : "Re-Educator", d->target, d->kind,
        d->element, d->amount, (double)d->position[0], (double)d->position[1], (double)d->position[2]);
}

/* The first gas ticks that land while a cloud of ours is out, not dealt by our guns: who the game says dealt them, and how
 * far from the cloud. Only a log line: it tells the next build how a cloud's ticks can be told apart. */
static void GcSeen(HfMod* mod, const HfDamageEvent* d, uint32_t dealer, float t)
{
    float away = 0;
    if (gcDiag <= 0 || gcCount == 0) return;
    const GcCloud* c = GcNearest(d->position, t, &away);
    if (c == NULL || !c->made) return;
    const HfApi* hf = HF_API(mod);
    uint32_t owner = d->owner != 0x7FFF ? hf->entity_of_network(mod, d->owner) : 0xFFFFFFFFu;
    gcDiag--;
    hf->log(mod, "diag cloud tick: target %u amount %d, dealer %u->%u owner %u->%u, Helldiver %u, at %.1f %.1f %.1f, %.1f m from the nearest cloud",
        d->target, d->amount, d->dealer, dealer, d->owner, owner, gmAvatar, (double)d->position[0], (double)d->position[1], (double)d->position[2], (double)away);
}
