/* TX-41 Sterilizer acid storm (cookie.sterilizer-acid), HellForge SDK 16. 2026-11-17.
 *
 * The vanilla Sterilizer gets Acid Storm (status 55, the acid rain weather's: every armoured part of what it hits one
 * armour level lower), the way the old Lua mod (jdawg/sterilizer_with_acid_rain) meant it to. That mod and our first
 * SSEO try used status 56, which is not Acid Storm; Beelzebub's B/TX-80 Sanitiser names 55 (StatusEffectSettings row).
 *
 * 0.2.0 2026-11-18: in game (session 23ce5de7) the per-target linger did nothing: HellForge's apply_status refuses 55 (it
 * applies only its HF_STATUS_ rows), 933 re-applies refused; and the per-hit status was at strength 1.0 where the Lua had
 * 2. Now ACID_MODE 2 (Acid Storm's own duration lengthened live while a Sterilizer is in the mission, as the Lua did for
 * good) and strength 2.0.
 *
 *   per hit   ../hellforge-stats.json: the Sterilizer's primary damage gets status_3 = 55 at strength 2.0 (its free
 *             third slot; slots 1-2 are its gas and gas confusion). Stats layer, so no code is needed for it.
 *   linger    Acid Storm lasts 1 s, so it drops the moment the spray moves on. ACID_MODE 1 (default) keeps it on each
 *             enemy the Sterilizer hit: re-applied every ACID_REFRESH s until ACID_LINGER s after its last hit. The status
 *             row stays the game's, so the acid rain weather is unchanged (Beelzebub's way, ACID_MODE 2, lengthens every
 *             Acid Storm for the mission). Helldivers get no linger (friendly gas still applies the 1 s per hit).
 *
 * 0.5.0 2026-11-20: ACID_MODE 3. The linger is per target again, for the Sterilizer and the Re-Educator, through the
 * game's own status function (gas_mark.h, GaApply), so Acid Storm's row is no longer lengthened and the acid rain is the
 * game's own again. The mode 1 and 2 code below stays for reference and is not run.
 *
 * 0.6.0 2026-11-20: the stats file no longer makes gas status 43 last 15 s (a shared row: the Dog Breath's gas too). Our
 * guns' gas still lasts 15 s, per target: gas_rework.h re-applies 43 after a direct hit (config.h, GAS_KEEP).
 *
 * 0.6.1 2026-11-20, bug check: a Helldiver that is gone is no longer passed to the game as the instigator of the Acid
 * Storm and the mark (gas_mark.h, GmCheckAvatar); targets that are gone are dropped at once and other refusals hold the
 * requests for 5 s, instead of one log line per target per round (gas_rework.h, GrTick).
 *
 * 0.7.0 2026-11-20: friends caught in the gas (sentries, exosuits, SEAF) are no longer treated as gassed enemies
 * (faction.h): a hit of our guns on one is left exactly as the game sent it.
 *
 * 0.8.0 2026-11-21, a first try ("lingering gas clouds for the sterilizer"): where the Sterilizer's spray keeps hitting
 * enemies it leaves one of the game's own gas clouds (gas_cloud.h; config.h, GAS_CLOUD). Host only.
 * 0.8.1 2026-11-21: played, no cloud: the spray only ever arrives as gas ticks, which 0.8.0 did not count. Now it does.
 * 0.9.0 2026-11-21: 0.8.1 worked (9 clouds) but each came as a gas grenade going off: "isnt what i asked". Now a haze
 * trailing the spray: smaller, more frequent puffs, without the blast (gas_cloud.h, the quiet puff).
 * 0.9.1 2026-11-21: played, the haze worked but "sounds play on gas spawn which i dont want at all": the puff's copy now has
 * no sound either (EL_NO_SOUND, Explosives Library 0.3.0-cookie.7).
 * 0.9.2 2026-11-21: the user had the F9 mark experiment removed: GAS_MARK 0 (no key, no marks). Nothing else changes.
 * 0.10.0 2026-11-21: "a full bug faction prototype": every bug our guns weaken shows red veins + burn while weakened
 * (gas_look.h, bug_bodies.h from the game files; Veins Proof's proven calls). Stalkers skipped. Played: works.
 * 0.11.0 2026-11-21: the look on every faction, colours apart from each one's own: Illuminate orange veins + burn,
 *        Automatons acid-green lights (gas_look.h, _tools\enemy_bodies.py); the Re-Educator shows them too.
 * 0.12.0 2026-11-21: Stalkers get the bug look too (GAS_LOOK_STALKER 1): their cloak is the material's opacity, 1.0 in
 *        the files, so the look can at worst leave a weakened one uncloaked for a while, never invisible.
 * 0.13.0 2026-11-21: the Re-Educator's hits give a STRONG look ("should be bigger"): brighter colours, heavier burn,
 *        blood_subsurface 1.0 (a 4th value in bug_bodies.h). The Sterilizer's look is unchanged.
 * 0.14.0 2026-11-21: "bigger re-educator effect please": the strong look pushed: colours 4, full burn 1.0, and for bugs
 *        sss_intensity 2.0 (a 5th value).
 * 0.16.0 2026-11-22: the look on vanilla AND pack models (the user: "work on both vanilla and terminiddies textures and
 *        meshes"): bug_bodies.h adds the body slots of installed packs' replacement models (Terminiddies: Brood Commander,
 *        Alpha Commander, Larva Container, 9 slots each), and the preparation sets only the slots the loaded model has
 *        (the engine's own slot lookup, gas_look.h). 22 of the 25 Terminiddies models already had the vanilla slot.
 * 0.15.1 2026-11-22: Stalkers are left alone again (GAS_LOOK_STALKER 0), the user's call: their look is the game's
 *        own. Nothing else changed. Why Stalkers went invisible: STALKER-INVISIBLE.md (not this mod).
 * 0.15.0 2026-11-21: bug fix ("re-educator mark stopped working after 2 or 3 marks"): a reused entity number starts a
 *        fresh bug (it could inherit `failed` and never show the look), and "no unit" is tried again (40 x 0.5 s) instead
 *        of giving the bug up at once; the log says why a hit showed no look.
 *
 * Hit matching: Sterilizer entities come from HF_ON_SPAWN (every machine's) and HF_ON_WEAPON (the local one held); a
 * damage event's dealer network id is resolved with entity_of_network and compared. apply_status is the host's, so the
 * linger runs on the host (solo: always). ACID_DIAG logs the first damage events so a miss can be seen in the log. */
#include <string.h>
#include "hellforge_mod.h"
#include "config.h"

#define VERSION "0.16.0"
#define STERILIZER HF_ENTITY_TX41_STERILIZER
#define REEDUCATOR HF_ENTITY_P35_REEDUCATOR   /* 0.3.0: the same effects as the Sterilizer */
#define STATUS_ACID_STORM 55u
#define ACID_STORM_SECONDS 1.0f
#define MAX_GUNS 16
#define MAX_TARGETS 256
#define MAX_PLAYERS 16
#define NONE 0xFFFFFFFFu

static uint32_t guns[MAX_GUNS];
static int gunCount;
static uint32_t sterilizers[MAX_GUNS];   /* 0.8.0: the guns that leave clouds */
static int sterilizerCount;
static uint32_t players[MAX_PLAYERS];
static int playerCount;
static struct { uint32_t entity; float until; } targets[MAX_TARGETS];
static int targetCount;
static float now, sinceRefresh;
static int reDiag, strayDiag;   /* 0.15.0: Re-Educator hit lines, gas hits from a gun not ours (per mission) */
static int inMission, globalHeld, refusedLogged, diagLeft, matchedLogged, stats[4]; /* matched, refreshed, refused, full */
static int keptDiag;   /* 0.6.0: how many more ticks on a target with re-applied gas the log describes */

#include "gas_mark.h"     /* 0.4.0: before gas_rework.h, which calls GmApply */
#include "gas_rework.h"
#include "faction.h"      /* 0.7.0: after gas_rework.h (GrFind, GrForget) */
#include "gas_cloud.h"    /* 0.8.0: after gas_mark.h (gmAvatar) */
#include "gas_look.h"     /* 0.10.0: the weakened look on every bug; 0.11.0 every faction */

static int Has(const uint32_t* list, int count, uint32_t entity)
{
    for (int i = 0; i < count; i++) if (list[i] == entity) return 1;
    return 0;
}
static void Add(uint32_t* list, int* count, int max, uint32_t entity)
{
    if (entity == 0 || entity == NONE || Has(list, *count, entity)) return;
    if (*count < max) list[(*count)++] = entity;
}

/* ACID_MODE 2: Acid Storm's own duration, live, only while it holds the game's 1 s. */
static void GlobalLinger(HfMod* mod, int on)
{
    const HfApi* hf = HF_API(mod);
    HfField field = HF_FIELD(StatusEffectSettings, duration);
    if (on && !globalHeld)
    {
        HfLiveValue v;
        if (!hf->get_live(mod, STATUS_ACID_STORM, &field, &v)) { hf->log(mod, "global: Acid Storm's row is not readable: it keeps 1 s"); return; }
        if (v.now.number != ACID_STORM_SECONDS) { hf->log(mod, "global: Acid Storm lasts %.2f s (%s), not 1 s: left alone", v.now.number, v.mod ? v.mod : "game"); return; }
        HfValue value = HF_F32(ACID_LINGER);
        if (!hf->set_live(mod, STATUS_ACID_STORM, &field, &value, HF_LIVE_SHARED)) { hf->log(mod, "global: refused: %s", hf->last_log(mod)); return; }
        globalHeld = 1;
        hf->log(mod, "global: every Acid Storm lasts %.0f s this mission", (double)ACID_LINGER);
    }
    else if (!on && globalHeld)
    {
        /* 0.2.1: held stays set when the undo is refused, so the next mission end tries again */
        int undone = hf->set_live(mod, STATUS_ACID_STORM, &field, NULL, HF_LIVE_SHARED);
        if (undone) globalHeld = 0;
        hf->log(mod, undone ? "global: Acid Storm back to 1 s" : "global: could not undo (tried again at the next mission end)");
    }
}

/* The tracked guns and players are cleared only when a mission ends (Reset): a gun can spawn while the mission is still
 * loading, before HF_ON_MISSION_START, and must not be forgotten then. A start clears the rest (ResetRun). */
static void ResetRun(void)
{
    targetCount = 0;
    sinceRefresh = 0;
    refusedLogged = matchedLogged = 0;
    diagLeft = ACID_DIAG ? 12 : 0;
    keptDiag = 10;
    memset(stats, 0, sizeof stats);
    GrReset();
    GmResetRun();
    FcReset();
    GcReset();
    LkReset();
    reDiag = strayDiag = 0;
}
static void Reset(void) { gunCount = playerCount = sterilizerCount = 0; ResetRun(); }

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* u)
{
    (void)e; (void)u;
    ResetRun();
    GrGasRow(mod);
    inMission = 1;
    HF_API(mod)->log(mod, "mission: Sterilizer acid on (mode %d, linger %.0f s%s)", ACID_MODE, (double)ACID_LINGER, ACID_MODE == 3 ? ", per target, both guns" : "");
    if (GcCan(mod))
        HF_API(mod)->log(mod, "clouds: on (%s): a puff after %d Sterilizer hits on enemies within %.0f s of each other, one per %.0f m per %.0f s, at most %d",
            GcQuiet(mod) ? "quiet puff ready" : GAS_CLOUD_QUIET_BURST ? "quiet puff not ready yet" : "the grenade's burst 177", GAS_CLOUD_HITS, (double)GAS_CLOUD_WINDOW, (double)GAS_CLOUD_SPACING, (double)GAS_CLOUD_SECONDS, GAS_CLOUD_MAX);
    else HF_API(mod)->log(mod, "clouds: off (%s)", GAS_CLOUD ? "this HellForge cannot make an explosion" : "GAS_CLOUD is 0");
}

static void MissionEnd(HfMod* mod, const HfEventInfo* e, void* u)
{
    (void)e; (void)u;
    if (inMission)
        HF_API(mod)->log(mod, "mission end, gas rework: %d gas ticks set to %d/s, %d hits doubled on stripped targets, %d slows applied (%d refused), %d targets dropped (table full); gas ticks with no dealer on a gassed target: %d ours by owner (60/s), %d left alone",
            grStats[0], GAS_DPS, grStats[1], grStats[2], grStats[3], grStats[4], grStats[5], grStats[6]);
    if (inMission)
        HF_API(mod)->log(mod, "mission end, requests: %d targets dropped as gone, %d times held for %.0f s after a refusal", grGone, grQuiets, (double)GR_QUIET_SECONDS);
    if (inMission && GAS_FRIENDS)
        HF_API(mod)->log(mod, "mission end, friends: Helldiver mask 0x%X (%d tries); %d hits left alone on friends, %d targets found to be enemies, %d hits on things with no faction (count as before), %d hits before the mask was known",
            fcDiver, fcDiverTries, fcStats[0], fcStats[3], fcStats[1], fcStats[2]);
    if (inMission && GAS_KEEP)
        HF_API(mod)->log(mod, "mission end, gas kept %.0f s per target: %d re-applies of status 43 (%d refused); %d ticks in the Helldiver's name set to %d/s",
            (double)GAS_SECONDS, grGas[0], grGas[1], grGas[2], GAS_DPS);
    if (inMission && ACID_MODE == 3)
        HF_API(mod)->log(mod, "mission end, acid per target: %d Acid Storms kept, %d row not loaded, %d queue busy, %d no function or Helldiver, %d other game build",
            gaStats[0], gaStats[1], gaStats[2], gaStats[3], gaStats[4]);
    if (inMission && GAS_MARK)
        HF_API(mod)->log(mod, "mission end, mark: choice %d of %d (%s); %d applied, %d row not loaded, %d queue busy, %d no function or Helldiver", gmChoice, GM_COUNT,
            gmChoice ? gmList[gmChoice - 1].name : "off", gmStats[0], gmStats[1], gmStats[2], gmStats[3]);
    if (inMission && GAS_CLOUD)
        HF_API(mod)->log(mod, "mission end, clouds: %d left (%d refused, %d given up while the package loaded); %d Sterilizer hits counted towards one, %d landed inside a live cloud, %d at the limit of %d, %d had no position",
            gcStats[0], gcStats[1], gcStats[2], gcStats[3], gcStats[4], gcStats[5], GAS_CLOUD_MAX, gcStats[6]);
    if (inMission && GAS_LOOK)
        HF_API(mod)->log(mod, "mission end, look: shown %d times, back %d, preparations %d, variable rounds %d; %d gone before a call, %d with no unit, %d not tracked (full); %d creature types with no body found; %d made strong; %d hits on bugs not tracked, %d given up, %d entity numbers reused; %d slots skipped (not in the loaded model), %d preparations found none of our slots%s",
            lkStats[0], lkStats[1], lkStats[2], lkStats[3], lkStats[4], lkStats[5], lkStats[6], lkStats[7], lkStats[8], lkStats[9], lkStats[10], lkStats[11], lkStats[12], lkStats[13], lkOff ? "; the look turned itself OFF" : "");
    TmClear();
    if (inMission)
        HF_API(mod)->log(mod, "mission end: %d Sterilizer(s); %d hits matched, %d re-applies, %d refused, %d dropped (table full)",
            gunCount, stats[0], stats[1], stats[2], stats[3]);
    if (ACID_MODE == 2) GlobalLinger(mod, 0);
    inMission = 0;
    Reset();
}

static void GunSeen(HfMod* mod, uint32_t entity, const char* how, int sterilizer)
{
    int before = gunCount;
    Add(guns, &gunCount, MAX_GUNS, entity);
    if (sterilizer) Add(sterilizers, &sterilizerCount, MAX_GUNS, entity);
    if (gunCount != before)
    {
        HF_API(mod)->log(mod, "gas gun %u (%s)", entity, how);
        if (ACID_MODE == 2) GlobalLinger(mod, 1);
    }
}

static void Spawned(HfMod* mod, const HfEventInfo* e, void* u)
{
    const HfSpawnEvent* s = (const HfSpawnEvent*)e; (void)u;
    TmEntitySpawn(mod, e, NULL);
    if (inMission) LkSpawn(mod, s->entity, s->resource);   /* 0.10.0: bugs with a known body */
    if (s->resource == STERILIZER) GunSeen(mod, s->entity, "Sterilizer spawned", 1);
    else if (s->resource == REEDUCATOR) GunSeen(mod, s->entity, "Re-Educator spawned", 0);
}

static void Weapon(HfMod* mod, const HfEventInfo* e, void* u)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)e; (void)u;
    Add(players, &playerCount, MAX_PLAYERS, w->avatar);
    GmLocalAvatar(w->avatar);   /* 0.4.0: the mark's instigator (0 when the Helldiver is gone) */
    if (w->resource == STERILIZER) GunSeen(mod, w->entity, "Sterilizer held", 1);
    else if (w->resource == REEDUCATOR) GunSeen(mod, w->entity, "Re-Educator held", 0);
}

static void PlayerSpawn(HfMod* mod, const HfEventInfo* e, void* u)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)e; (void)mod; (void)u;
    Add(players, &playerCount, MAX_PLAYERS, p->entity);
}

static void Damage(HfMod* mod, const HfEventInfo* e, void* u)
{
    const HfDamageEvent* d = (const HfDamageEvent*)e; (void)u;
    const HfApi* hf = HF_API(mod);
    if (!inMission || gunCount == 0) return;
    uint32_t dealer = d->dealer != 0x7FFF ? hf->entity_of_network(mod, d->dealer) : NONE;
    int hit = dealer != NONE && Has(guns, gunCount, dealer);
    if (diagLeft > 0 && (hit || d->kind != 4))
    {
        diagLeft--;
        uint32_t owner = d->owner != 0x7FFF ? hf->entity_of_network(mod, d->owner) : NONE;
        hf->log(mod, "diag damage: target %u kind %u element %u amount %d dealer %u->%u owner %u->%u %s", d->target, d->kind,
            d->element, d->amount, d->dealer, dealer, d->owner, owner, hit ? "STERILIZER" : "-");
    }
    if (!hit || ACID_MODE != 1 || Has(players, playerCount, d->target)) return;
    stats[0]++;
    if (!matchedLogged) { matchedLogged = 1; hf->log(mod, "first Sterilizer hit matched (target %u, kind %u)", d->target, d->kind); }
    for (int i = 0; i < targetCount; i++)
        if (targets[i].entity == d->target) { targets[i].until = now + ACID_LINGER; return; }
    if (targetCount < MAX_TARGETS) { targets[targetCount].entity = d->target; targets[targetCount++].until = now + ACID_LINGER; }
    else stats[3]++;
}

/* 0.3.0: the gas rework's rules as a hit is about to land (gas_rework.h). */
static void DamagePre(HfMod* mod, const HfEventInfo* e, void* u)
{
    HfDamagePreEvent* pre = (HfDamagePreEvent*)e; (void)u;
    if (!inMission) return;
    const HfApi* hf = HF_API(mod);
    const HfDamageEvent* d = &pre->damage;
    uint32_t dealer = gunCount != 0 && d->dealer != 0x7FFF ? hf->entity_of_network(mod, d->dealer) : NONE;
    int gun = dealer != NONE && Has(guns, gunCount, dealer), self = 0, amount = d->amount;
    GrTarget* kept = NULL;
    if (gun)
    {
        /* 0.7.0: a friend in the spray is not a gassed enemy: its hit stays the game's own */
        int enemy = 0;
        if (FcFriendly(mod, d->target, now, &enemy)) return;
        int sterilizer = Has(sterilizers, sterilizerCount, dealer);
        GcGunDiag(mod, d, sterilizer);               /* 0.8.1: the first hits of our guns, as the game sends them */
        int marked = GrDamagePre(pre, 1, 0, now);   /* 0: nothing to hit, or a Helldiver */
        /* 0.8.0: the spray on an enemy counts towards a cloud there. 0.8.1: its gas ticks count too: in game (session
         * 8d49941679d1, 2026-11-21) every Sterilizer hit came as a gas tick (2860) and none as anything else, so 0.8.0
         * counted nothing and left no cloud. */
        if (marked && (sterilizer || GAS_CLOUD_REEDUCATOR)) GcHit(mod, d->position, now);
        if (marked && (sterilizer || GAS_LOOK_REEDUCATOR))   /* 0.10.0: the weakened look; 0.13.0: strong for the Re-Educator */
            LkTouch(mod, d->target, now + GAS_LOOK_SECONDS, sterilizer ? GAS_LOOK_STRONG_STERILIZER : GAS_LOOK_STRONG_REEDUCATOR);
        if (!sterilizer && reDiag < GAS_RE_DIAG)   /* 0.15.0: "re-educator mark stopped working after 2 or 3 marks" */
        {
            const LkBug* b = LkFind(d->target);
            reDiag++;
            hf->log(mod, "diag Re-Educator %u hit #%d: target %u kind %u amount %d, marked %d; look: %s", dealer, reDiag, d->target, d->kind, d->amount, marked,
                b == NULL ? "not a tracked bug" : b->failed ? "given up (no unit)" : b->shown ? (b->strong ? "on, strong" : "on, plain (strong at the next tick)") : "tracked, not on yet");
        }
        if (enemy && (kept = GrFind(d->target)) != NULL) kept->enemy = 1;
        return;
    }
    if (GAS_CLOUD && d->kind == GR_KIND_DOT && d->element == GR_ELEMENT_GAS) GcSeen(mod, d, dealer, now);   /* 0.8.0: a log line only */
    if (d->element == GR_ELEMENT_GAS && d->kind != GR_KIND_DOT && strayDiag < GAS_RE_DIAG)   /* 0.15.0: a gas hit (a dart?) from a gun not in our list */
    {
        uint32_t who = d->dealer != 0x7FFF ? hf->entity_of_network(mod, d->dealer) : NONE, owner = d->owner != 0x7FFF ? hf->entity_of_network(mod, d->owner) : NONE;
        strayDiag++;
        hf->log(mod, "diag gas hit not from a gun of ours: target %u kind %u amount %d, dealer %u->%u, owner %u->%u (our guns: %d)", d->target, d->kind, d->amount,
            d->dealer, who, d->owner, owner, gunCount);
    }
    if (GAS_KEEP && !gun && d->kind == GR_KIND_DOT && d->element == GR_ELEMENT_GAS && (kept = GrFind(d->target)) != NULL && kept->kept)
    {
        /* 0.6.0: a tick of the gas this machine re-applied names the local Helldiver, as dealer or as owner only */
        uint32_t owner = d->owner != 0x7FFF ? hf->entity_of_network(mod, d->owner) : NONE;
        self = GmWasLocal(dealer) || (d->dealer == 0x7FFF && GmWasLocal(owner));   /* 0.6.1: also a Helldiver of ours that died since */
        int did = GrDamagePre(pre, gun, self, now);
        if (keptDiag > 0)
        {
            keptDiag--;
            hf->log(mod, "diag kept gas: target %u tick %d -> %d, dealer %u->%u owner %u->%u, Helldiver %u: %s", d->target, amount, pre->cancel ? 0 : d->amount, d->dealer, dealer,
                d->owner, owner, gmAvatar, did == 2 ? "ours (re-applied gas)" : did == 3 ? "ours (same owner)" : did == 4 ? "left alone" : did == 5 ? "doubled as another hit" : "nothing");
        }
        return;
    }
    GrDamagePre(pre, gun, 0, now);
}

static void Kill(HfMod* mod, const HfEventInfo* e, void* u)
{
    const HfKillEvent* k = (const HfKillEvent*)e; (void)mod; (void)u;
    GrForget(k->victim);
    LkForget(k->victim);   /* 0.10.0: a body killed with the look keeps it */
    for (int i = 0; i < targetCount; i++)
        if (targets[i].entity == k->victim) { targets[i] = targets[--targetCount]; return; }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    now += dt;
    GmPoll(mod, now);
    GrTick(mod, dt, now, inMission);
    GcTick(mod, dt, now, inMission);
    LkTick(mod, dt, now, inMission);
    if (!inMission || ACID_MODE != 1 || targetCount == 0) return;
    sinceRefresh += dt;
    if (sinceRefresh < ACID_REFRESH) return;
    sinceRefresh = 0;
    const HfApi* hf = HF_API(mod);
    for (int i = 0; i < targetCount; )
    {
        if (targets[i].until <= now) { targets[i] = targets[--targetCount]; continue; }
        if (hf->apply_status(mod, targets[i].entity, STATUS_ACID_STORM, ACID_BUILDUP)) stats[1]++;
        else
        {
            stats[2]++;
            if (!refusedLogged) { refusedLogged = 1; hf->log(mod, "re-apply refused (target %u): %s", targets[i].entity, hf->last_log(mod)); }
        }
        i++;
    }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    Reset();
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
    hf->subscribe(mod, HF_ON_WEAPON, Weapon, NULL, 0);
    hf->subscribe(mod, HF_ON_PLAYER_SPAWN, PlayerSpawn, NULL, 0);
    hf->subscribe(mod, HF_ON_DAMAGE, Damage, NULL, 0);
    hf->subscribe(mod, HF_ON_KILL, Kill, NULL, 0);
    hf->subscribe(mod, HF_ON_DAMAGE_PRE, DamagePre, NULL, 0);
    hf->subscribe(mod, HF_ON_HEAL, TmHealed, NULL, 0);
    GcInit(mod);   /* 0.9.0: the quiet puff's damage row and carrier dart (before READY) */
    if (hf_on_game_thread(mod, Tick, NULL) != 0) hf->log(mod, "no game-thread tick: the per-target linger is off");
    hf->log(mod, "TX-41 Sterilizer acid " VERSION ": Acid Storm (55) per hit from the stats file; linger mode %d, %.0f s", ACID_MODE, (double)ACID_LINGER);
    return 0;
}
