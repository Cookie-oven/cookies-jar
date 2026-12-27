#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "hellforge_mod.h"
#if HF_MOD_SDK_VERSION < 17
#error "TOX-14 Avenger needs HellForge mod SDK 17 or later (add_explosion): update HellForge."
#endif

/* cookie 1.0.0-cookie.2 (2026-11-22): the author's 1.0.0 as written for SDK 17, on our HellForge 0.5.0 nightly
 * (SDK 20). Its own blast (70 / 40 at 1.8 / 2.0 / 2.2 m, AP5, with the Bile Spewer burst's sound) and its self-damage
 * cancel are back as the author made them. One change, nothing else:
 *   - Its place: under our shared "New Stratagems" heading (cookie:new_stratagems, place 5 after Flak, Glaive,
 *     Thresher, Leadwall) instead of ListOrder, which renumbered every vanilla stratagem's list order.
 * 1.0.0-cookie.3 (2026-12-27), for Cookie's Jar with the author's yes: the code is the same. The manifest now names the
 * Chemical Agents warbond (premium: warbond:4150031036), because the gun is built on that warbond's TX-41 Sterilizer: HellForge
 * shows it to players who own the warbond, and friends with and without it still play together. */
#define COOKIE_HEADING_NAME "cookie:new_stratagems"
#define COOKIE_HEADING_TITLE "New Stratagems"
#define COOKIE_HEADING_ORDER 10
#define COOKIE_SELECTION_ORDER 5

/* TOX-14 Avenger, v1.0.0: an acid-spraying support weapon (stratagem Down Left Down Right Right, hellpod delivery).
 * Needs HellForge with SDK 17 or later and game build 25480438. Turn other sprayer mods off.
 *
 * A copy of the TX-41 Sterilizer with records of its own in every component, so no vanilla weapon changes:
 *   - Spray: its spray record takes the Bile Spewer's spray effect (+0x70; HellForge's catalogue names that enemy the
 *     Rupture Spewer), no spray damage of its own (+0xC8 = 0) and our projectile (+0xC4). The Sterilizer's flag and mode
 *     fields stay, so a can drains linearly. Never write the record's +0x10 (the Spewer's 1.0 there crashes the game).
 *   - Glob: a copy of projectile 140 (the Spewer's) with the look of 348 (the Bile Spitter's glob), gravity 2.2 and speed
 *     32 m/s for a short arc. A direct hit deals 80 standard / 50 durable, armour penetration 5/5/5/5, stagger 30, push 20.
 *   - Blast: each glob ends in an explosion type of its own (HellForge's add_explosion, a copy of 71, the Scavenger's
 *     splash; radii 1.2 / 1.5 / 2.0 m), set as the glob's impact explosion: 80 / 50 with falloff, armour penetration
 *     5/4/3/3, stagger 1, no push, demolition 10. If add_explosion refuses it, the glob ends in the game's own 71 instead
 *     (its own damage and radii, and no self-damage cancel then).
 *   - Statuses (glob and blast): the acid damage over time, a slow (67) and acid rain (55: armoured parts one level
 *     lower). Acid rain's length is raised to 10 s while an Avenger is out, and put back at mission end (its row is
 *     shared with the weather).
 *   - Self-safe: a HF_ON_DAMAGE_PRE listener cancels explosion damage (kind 4) within 30 game updates of one of our
 *     blasts (HF_ON_EXPLOSION), but only on the local player's own Helldiver and only for a blast that player fired:
 *     teammates take the blast's damage. The blast's statuses are not cancelled.
 *   - Handling: spread 350 mrad sideways and 40 vertically (a flat fan; the Sterilizer's is 10 / 10), ergonomics 30.
 *   - Ammo: 70 per can (the Sterilizer's 125), 5 cans at call-in, 8 from a supply, 6 at most; reload 2.8 s.
 *   - Bile on every mission: the spray, glob and splash effects are bug assets that only bug missions load. Its data
 *     (hellforge-data.json) adds them, with the materials, textures and models they use, to the Sterilizer's archive
 *     (750605cfc0173701, its loadout package), which loads wherever the Avenger is taken.
 *   - Sound: the Bile Spewer's sound bank (0x16D638B386491505), content/audio/bugs_scavenger (0x0572EA12D197F184, the Bile Spitter's) and
 *     content/audio/bugs_warrior (0x29277889C325DD8B), each with its wwise_dep, join the data spec, for the spray and glob sounds on every mission; also content/audio/bugs_scavenger (the Bile Spitter's, 0x0572EA12D197F184) and content/audio/bugs_warrior (0x29277889C325DD8B).
 *   - Glob sound: the Bile Spitter glob's sound fields (row +0x80, +0xCC to +0xD7, from a read-only copy of 348) replace 140's; the full row difference is logged once.
 *   - Splash sound (0.13.1): the mod's own sound bank (hellforge-data.json "sounds": sounds/splash.wav as the event
 *     jsonfiles1_tox14_splash, in the Sterilizer's archive) and the blast's explosion row +0x40 (the field that carries a
 *     blast's sound event: 71's splash had one that never played) set to that event. The row's words are logged once.
 *     0.13.2: the blast row field changed nothing in game, so the splash event also goes on the glob's own row at +0xD0
 *     and +0xD4: the Bile Launcher's mortar row carries its sounds there (its flight and impact sounds play), so one of the
 *     two is the impact sound. Which one is told by when the splash is heard (on firing, on impact, or both).
 *     0.13.3: neither changed anything, and the Bile Launcher's round holds a 64-bit value at +0xD0 (a resource hash, not a
 *     Wwise event id), so the glob's +0xD0 / +0xD4 are left empty again. A control instead: the reload's voice line
 *     (WeaponReload vo_normal) plays the splash event, which tells whether the mod's own sound bank loads at all.
 *     0.13.4: a data spec "sounds" bank posts but never plays (tested as the Bile Launcher's firing sound: silent), so the
 *     mod's bank and the reload control are gone. The blast's sound (row +0x40) is the Bile Spewer mortar blast's
 *     (explosion 276's event 1efa890c, which plays on the Bile Launcher), from the Spewer's bank the data spec already adds.
 *     Splash sound (0.13.9): explosion row +0x40 is a blast's sound (sound tests 0.13.6 / 0.13.7). It does not take a
 *     bank's Wwise event ids (none of 14 bug banks holds a vanilla explosion's value; data spec "sounds" banks and the
 *     foley_bugs events stayed silent), only values vanilla explosions carry. The blast takes the spore burst Hunter /
 *     Warrior explosion's (138 / 265: 9595a571), picked in the A-F sound test. 71's own (895ee448) never plays.
 *     0.14.0: the spore burst's is silent on bot missions; the blast takes the Bile Spewer burst's (275: 80313676) instead,
 *     which plays on bugs and bots (option M of the A-M sound test, the author's pick for every faction).
 *   - 0.14.1: spread 225 x 40, reload 3.0 s, blast radii 1.8 / 2.0 / 2.2 m, blast armour penetration 5/5/5/5.
 *   - 0.14.2: the slow is Slowed (status 8, 4 s) in place of FlamerSlowed (67, 0.5 s, built for a flamer's constant
 *     contact). Slowed is not normally on player weapons: test that it lands (enemies visibly slower for a few seconds).
 *   - 0.14.3: new stratagem icon and mod icon (the author's); its place in the loadout list is set right after the
 *     Sterilizer and before the FLAM-40 (StratagemInfo +0x188, the order number in its section; ties go by type).
 *   - 0.14.4: list order fixed: the Sterilizer and the FLAM-40 share an order number (see ListOrder).
 *   - 1.0.0 (16 Nov 2026): the first release; 0.14.5's stats, then 10 less damage on glob and splash (70 / 40) and one
 *     can fewer of each spare (4 at call-in, 7 from a supply, 5 at most) after playtesting.
 *   - No warbond lock of its own (0.13.0; cookie.3: the manifest asks for the warbond now): the stratagem is a copy of the FLAM-40 Flamethrower's (a spray support weapon with no
 *     warbond; a copy of the Sterilizer's is locked unless the account owns its warbond). Its mission package is set to
 *     the Sterilizer's (its LoadoutPackage record: model, sounds and the bile assets of hellforge-data.json), written into
 *     the stratagem row at ENTITIES_READY and mission start, and that package is held with load_package.
 *   - Presentation: its own texts, stratagem icon and tags (Support Weapon, Anti-Tank, hidden Hellpod), and its map and
 *     pickup icon set to its own stratagem icon (component 125 +0x38 of its own record).
 */

#define NAME "jsonfiles1/tox14_avenger/"
#define STERILIZER_DAMAGE 28u
#define STERILIZER_RACK 0xBBD57DF3E5B15ED8ull
#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define SPRAY_COMPONENT "SprayWeaponComponentData"
#define SPRAY_SIZE 224u
#define SPRAY_EFFECT 112u
#define SPRAY_PROJECTILE 196u
#define SPRAY_DAMAGE 200u
#define SPREAD_SIDEWAYS 225.0f
#define SPREAD_VERTICAL 40.0f
#define PROJECTILE_GRAVITY 2.2f
#define PROJECTILE_SPEED 32.0f
#define BLAST_DONOR HF_EXPLOSION_SCAVENGER_SPITTER_BEHAVIOR   /* 71: the Scavenger's splash. 19: the Breaching Hammer's rocks and debris (it gives the same area damage) */
#define IMPACT_EXPLOSION_AT 0x90u   /* ProjectileSettings +0x90: the explosion of a hit */
#define SELF_SAFE 1       /* 1: the blast's damage never lands on the local player */
#define BLAST_DAMAGE_BASE 291u
#define BLAST_STANDARD 70
#define BLAST_DURABLE 40
#define BLAST_STAGGER 1u
#define BLAST_PUSH 0u
#define BLAST_DEMOLITION 10u
static const uint32_t kBlastAp[4] = {5u, 5u, 5u, 5u};
#define GLOB_STANDARD 70
#define GLOB_DURABLE 40
#define GLOB_STAGGER 30u
#define GLOB_PUSH 20u
#define GLOB_DEMOLITION 10u
static const uint32_t kGlobAp[4] = {5u, 5u, 5u, 5u};
#define ACID_RAIN_SECONDS 10.0f     /* how long the acid rain status lasts after the last hit (the game's is 1 s); it is one row shared with the weather, so the weather's rain lingers too; 0: off */
#define ACID_RAIN_GAME_SECONDS 1.0f
#define ERGONOMICS 30.0f
#define STATUS_SLOW 8u             /* Slowed (4 s); 0.14.1 and before: 67, HF_STATUS_FLAMER_SLOWED (0.5 s) */
#define STATUS_SLOW_STRENGTH 1.0f
#define STATUS_ACID_RAIN 55u       /* the acid rain weather's: armoured parts one armour level lower */
#define STATUS_ACID_RAIN_STRENGTH 1.0f
#define STATUS_STRENGTH 100.0f
#define GLOB_DAMAGE_BASE 1u
#define WEAPON_CAPACITY 70u
#define STARTING_MAGAZINES 4u   /* the Sterilizer's 3, plus 1 */
#define MAGAZINES_FROM_SUPPLY 7u /* the Sterilizer's 6, plus 1 */
#define MAX_MAGAZINES 5u        /* the Sterilizer's 4, plus 1 (it must stay at or above the starting count) */
#define RELOAD_DURATION 3.0f
#define BLAST_INNER 1.8f
#define BLAST_OUTER 2.0f
#define BLAST_SHOCK 2.2f

/* Named like the MG-43: the loadout screen prints the weapon's designation and then the stratagem's title ("TOX-14 Avenger"); in the mission (the call-in) and in hand only the title shows ("Avenger"). */
static const char kTitle[] = "Avenger";
static const char kDesignation[] = "TOX-14";
static const char kStratagemTitle[] = "Avenger";
static const char kDescription[] = "Nicknamed \342\200\234Bugspray\342\200\235 by veterans of the First Galactic War, the TOX-13 Avenger returns in its newest iteration. Its acid corrodes the toughest armors, and the most defiant sentiments.";
/* The Bile Spewer's spray effect (the catalogue's Rupture Spewer) (+0x70) and damage id (+0xC8), from the spewer-records probe, game build 25480438. */
static const uint8_t kSpewerEffect[8] = {0x7a, 0xd6, 0x76, 0x1c, 0xdc, 0x57, 0xc9, 0x55};

static HfSet weaponSet[5];
static HfSet rackSet[3];
static uint64_t payload[2];
static HfEditorEntity editors[3];
static HfEntityDef weaponDef, rackDef;
static HfRef weaponRef;
static uint32_t stratagemType;
static uint32_t projectileType;
static uint32_t spitterCopy;  /* a read-only copy of 348 (the Bile Spitter's glob), only so its row can be read */
static uint32_t globDamage, blastDamage, blastExplosion, impactExplosion;
static int selfLogged, acidHeld;
static int haveBlast;
static uint64_t lastBlastUpdate;
#define BLAST_WINDOW_UPDATES 30u

static void Patch(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    uintptr_t at = hf->component_record(SPRAY_COMPONENT, weaponRef, &stride);
    if (at == 0 || stride != SPRAY_SIZE) { hf->log(mod, "tox14: no spray record of its own"); return; }
    uint8_t cur[SPRAY_SIZE], want[SPRAY_SIZE], back[SPRAY_SIZE];
    if (hf->read(at, cur, sizeof cur) != 0) { hf->log(mod, "tox14: its spray record is unreadable"); return; }
    uint32_t dmg;
    memcpy(&dmg, cur + SPRAY_DAMAGE, 4);
    if (dmg != STERILIZER_DAMAGE && dmg != 0) { hf->log(mod, "tox14: its spray deals damage %u, not the Sterilizer's: nothing written", (unsigned)dmg); return; }
    memcpy(want, cur, sizeof want);
    memcpy(want + SPRAY_EFFECT, kSpewerEffect, sizeof kSpewerEffect);
    uint32_t zero = 0;
    memcpy(want + SPRAY_DAMAGE, &zero, 4);
    memcpy(want + SPRAY_PROJECTILE, &projectileType, 4);
    if (memcmp(cur, want, sizeof cur) != 0)
    {
        if (hf->write(at, want, sizeof want) != 0 || hf->read(at, back, sizeof back) != 0 || memcmp(back, want, sizeof back) != 0)
        { hf->log(mod, "tox14: the spray record write did not hold"); return; }
        hf->log(mod, "tox14: spray record patched (projectile %u)", (unsigned)projectileType);
    }

    uintptr_t wd = hf->component_record("WeaponDataComponentData", weaponRef, &stride);
    if (wd == 0 || stride != 1232u) { hf->log(mod, "tox14: no WeaponData record of its own (stride %u)", (unsigned)stride); return; }
    float spread[2] = {SPREAD_SIDEWAYS, SPREAD_VERTICAL}, check[2];
    if (hf->write(wd + 0x54, spread, sizeof spread) != 0 || hf->read(wd + 0x54, check, sizeof check) != 0 || memcmp(check, spread, sizeof check) != 0)
    { hf->log(mod, "tox14: the spread write did not hold"); return; }
    hf->log(mod, "tox14: spread %.0f sideways, %.0f up and down", (double)spread[0], (double)spread[1]);
    float ergoBefore = 0.0f, ergoWant = ERGONOMICS, ergoBack = 0.0f;
    if (hf->read(wd + 0x164, &ergoBefore, 4) != 0) { hf->log(mod, "tox14: the ergonomics field is unreadable"); return; }
    if (hf->write(wd + 0x164, &ergoWant, 4) != 0 || hf->read(wd + 0x164, &ergoBack, 4) != 0 || memcmp(&ergoBack, &ergoWant, 4) != 0)
    { hf->log(mod, "tox14: the ergonomics write did not hold"); return; }
    hf->log(mod, "tox14: ergonomics %.2f -> %.2f", (double)ergoBefore, (double)ergoBack);
}

/* Logs the magazine record: rounds per magazine, magazines at the start, from a supply drop and carried at most (the Sterilizer's, apart from the capacity). */
static void LogMagazine(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0, v[4];
    uintptr_t at = hf->component_record("WeaponMagazineComponentData", weaponRef, &stride);
    if (at == 0 || stride != 160u || hf->read(at + 0x88, v, sizeof v) != 0) { hf->log(mod, "tox14: its magazine record is not readable"); return; }
    hf->log(mod, "tox14: magazine: capacity %u, starting magazines %u, from a supply %u, at most %u", (unsigned)v[0], (unsigned)v[1], (unsigned)v[2], (unsigned)v[3]);
}

/* Slots 2 and 3 of a damage row (slot 1 keeps the acid damage over time): a slow, and the acid rain status. Only empty slots are filled. */
static void AddStatuses(HfMod* mod, HfDamageInfo* d, const char* what)
{
    if (d->status_2_type == 0) { d->status_2_type = STATUS_SLOW; d->status_2_strength = STATUS_SLOW_STRENGTH; }
    else HF_API(mod)->log(mod, "tox14: %s: slot 2 is taken (status %u), the slow was not added", what, (unsigned)d->status_2_type);
    if (d->status_3_type == 0) { d->status_3_type = STATUS_ACID_RAIN; d->status_3_strength = STATUS_ACID_RAIN_STRENGTH; }
    else HF_API(mod)->log(mod, "tox14: %s: slot 3 is taken (status %u), the acid rain was not added", what, (unsigned)d->status_3_type);
    HF_API(mod)->log(mod, "tox14: %s statuses: %u at %.2f, %u at %.2f, %u at %.2f, %u at %.2f", what, (unsigned)d->status_1_type, (double)d->status_1_strength,
        (unsigned)d->status_2_type, (double)d->status_2_strength, (unsigned)d->status_3_type, (double)d->status_3_strength, (unsigned)d->status_4_type, (double)d->status_4_strength);
}

static void PatchReload(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    uintptr_t at = hf->component_record("WeaponReloadComponentData", weaponRef, &stride);
    if (at == 0 || stride != 80u) { hf->log(mod, "tox14: no reload record of its own (stride %u): the reload is unchanged", (unsigned)stride); return; }
    uint8_t cur[80];
    if (hf->read(at, cur, sizeof cur) != 0) { hf->log(mod, "tox14: its reload record is unreadable"); return; }
    float before, want = RELOAD_DURATION, back = 0.0f;
    memcpy(&before, cur + 0x38, 4);
    if (hf->write(at + 0x38, &want, 4) != 0 || hf->read(at + 0x38, &back, 4) != 0 || memcmp(&back, &want, 4) != 0)
    { hf->log(mod, "tox14: the reload duration write did not hold"); return; }
    hf->log(mod, "tox14: reload duration override %.2f -> %.2f (0 means the native length)", (double)before, (double)back);
}

static void SetFloat(HfMod* mod, uintptr_t row, uint32_t off, const char* what, float value)
{
    const HfApi* hf = HF_API(mod);
    float cur = 0.0f, back = 0.0f;
    if (hf->read(row + off, &cur, 4) != 0) { hf->log(mod, "tox14: the projectile %s is unreadable", what); return; }
    if (hf->write(row + off, &value, 4) != 0 || hf->read(row + off, &back, 4) != 0 || memcmp(&back, &value, 4) != 0)
    { hf->log(mod, "tox14: the projectile %s write did not hold", what); return; }
    hf->log(mod, "tox14: projectile %s %.2f -> %.2f", what, (double)cur, (double)back);
}

static int ConfigureBlastDamage(HfMod* mod);
static void SplashSound(HfMod* mod, const char* when);

/* Logs the glob's impact explosion (HellForge writes it from HfProjectile.impact_explosion once the round's package is in). */
static void CheckImpact(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t row = hf->projectile_row(projectileType);
    uint32_t type = 0, impact = 0;
    if (row == 0 || hf->read(row, &type, 4) != 0 || type != projectileType || hf->read(row + IMPACT_EXPLOSION_AT, &impact, 4) != 0)
    { hf->log(mod, "tox14 [%s]: the glob's row is not readable", when); return; }
    if (impact == impactExplosion) hf->log(mod, "tox14 [%s]: projectile %u ends in explosion %u%s", when, (unsigned)projectileType, (unsigned)impact,
        blastExplosion ? " (its own)" : " (the game's: FALLBACK)");
    else hf->log(mod, "tox14 [%s]: projectile %u ends in explosion %u, not %u", when, (unsigned)projectileType, (unsigned)impact, (unsigned)impactExplosion);
}

/* The glob's sound: its row is a copy of 140 (the Spewer's) with 348's look, so its sound fields are 140's. Every word of
 * 348's row that differs is logged once (to learn which fields are sound), and the words in kSoundWords are copied over:
 * +0x80 and +0xCC to +0xD7, the fields that carried the Bile Launcher's mortar sound. */
static const unsigned kSoundWords[] = {0x80u, 0x84u}; /* +0xCC to +0xD7: the splash (SplashSound) */
static void GlobSound(HfMod* mod, const char* when)
{
    static int logged;
    const HfApi* hf = HF_API(mod);
    uintptr_t ours = hf->projectile_row(projectileType), from = spitterCopy ? hf->projectile_row(spitterCopy) : 0;
    uint8_t a[272], b[272];
    if (!ours || !from || hf->read(ours, a, sizeof a) != 0 || hf->read(from, b, sizeof b) != 0)
    { hf->log(mod, "tox14 [%s]: glob sound: rows not readable", when); return; }
    if (!logged)
    {
        for (unsigned off = 4; off < sizeof a; off += 4)
            if (memcmp(a + off, b + off, 4) != 0)
            {
                uint32_t x, y;
                memcpy(&x, a + off, 4); memcpy(&y, b + off, 4);
                hf->log(mod, "tox14 [%s]: glob row +0x%02X: ours %08x, Bile Spitter's %08x", when, off, (unsigned)x, (unsigned)y);
            }
        logged = 1;
    }
    int n = 0;
    for (size_t i = 0; i < sizeof kSoundWords / sizeof kSoundWords[0]; i++)
        if (memcmp(a + kSoundWords[i], b + kSoundWords[i], 4) != 0 && hf->write(ours + kSoundWords[i], b + kSoundWords[i], 4) == 0) n++;
    if (n) hf->log(mod, "tox14 [%s]: glob sound: %d word(s) copied from the Bile Spitter's glob", when, n);
}

static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    uintptr_t row = HF_API(mod)->projectile_row(projectileType);
    uint32_t type = 0;
    if (row == 0 || HF_API(mod)->read(row, &type, 4) != 0 || type != projectileType) { HF_API(mod)->log(mod, "tox14: no projectile row for type %u", (unsigned)projectileType); return; }
    SetFloat(mod, row, 0x2C, "gravity", PROJECTILE_GRAVITY);
    SetFloat(mod, row, 0x20, "speed", PROJECTILE_SPEED);
    HfDamageInfo* dmg = (HfDamageInfo*)HF_API(mod)->damage_row(globDamage);
    if (dmg && dmg->id == globDamage)
    {
        dmg->standard_damage = GLOB_STANDARD;
        dmg->durable_damage = GLOB_DURABLE;
        dmg->demolition = GLOB_DEMOLITION;
        dmg->stagger = GLOB_STAGGER;
        dmg->push_force = GLOB_PUSH;
        for (int i = 0; i < 4; i++) dmg->armor_penetration[i] = kGlobAp[i];
        if (dmg->status_1_type != 0) dmg->status_1_strength = STATUS_STRENGTH;
        AddStatuses(mod, dmg, "glob");
        HF_API(mod)->log(mod, "tox14: glob damage row %u deals %d standard / %d durable, AP %u / %u / %u / %u, stagger %u, push %u, demolition %u, status %u at %.0f", (unsigned)globDamage,
            (int)dmg->standard_damage, (int)dmg->durable_damage, (unsigned)dmg->armor_penetration[0], (unsigned)dmg->armor_penetration[1],
            (unsigned)dmg->armor_penetration[2], (unsigned)dmg->armor_penetration[3], (unsigned)dmg->stagger, (unsigned)dmg->push_force, (unsigned)dmg->demolition,
            (unsigned)dmg->status_1_type, (double)dmg->status_1_strength);
    }
    if (blastExplosion)
    {
        if (ConfigureBlastDamage(mod))
        {
            const HfDamageInfo* b = (const HfDamageInfo*)HF_API(mod)->damage_row(blastDamage);
            HF_API(mod)->log(mod, "tox14: blast damage row %u deals %d standard / %d durable, AP %u / %u / %u / %u, stagger %u, push %u, demolition %u, status %u at %.0f", (unsigned)blastDamage,
                (int)b->standard_damage, (int)b->durable_damage, (unsigned)b->armor_penetration[0], (unsigned)b->armor_penetration[1], (unsigned)b->armor_penetration[2],
                (unsigned)b->armor_penetration[3], (unsigned)b->stagger, (unsigned)b->push_force, (unsigned)b->demolition, (unsigned)b->status_1_type, (double)b->status_1_strength);
        }
        else HF_API(mod)->log(mod, "tox14: no blast damage row %u: the blast deals the Scavenger splash's damage", (unsigned)blastDamage);
    }
    SplashSound(mod, "projectiles ready");
    CheckImpact(mod, "projectiles ready");
    GlobSound(mod, "projectiles ready");
}

#define SPLASH_EVENT_ID 0x80313676u /* explosion 275 (the Bile Spewer burst) row +0x40: plays on bugs and bots */
#define EXPLOSION_SOUND_AT 0x40u
static void SplashSound(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    uint32_t type = blastExplosion ? blastExplosion : 0;
    uintptr_t row = type ? hf->explosion_row(type) : 0;
    uint32_t got = 0, before = 0, want = SPLASH_EVENT_ID, back = 0;
    if (!row || hf->read(row, &got, 4) || got != type || hf->read(row + EXPLOSION_SOUND_AT, &before, 4))
    { hf->log(mod, "tox14 [%s]: splash sound not set (no blast row of its own)", when); return; }
    static int dumped;
    if (!dumped++)
    {
        uint8_t r[152];
        if (!hf->read(row, r, sizeof r))
            for (unsigned off = 0; off < sizeof r; off += 8)
            {
                uint32_t a, b;
                memcpy(&a, r + off, 4); memcpy(&b, r + off + 4, 4);
                hf->log(mod, "tox14: blast row +0x%02X: %08x %08x", off, (unsigned)a, (unsigned)b);
            }
    }
    /* the glob's own row: the two words where the Bile Launcher's round carries its sounds */
    uintptr_t glob = hf->projectile_row(projectileType);
    uint32_t gtype = 0;
    if (glob && !hf->read(glob, &gtype, 4) && gtype == projectileType)
    {
        static const unsigned kGlobSound[] = {0xCCu}; /* 0.13.2 wrote +0xD0 / +0xD4: no sound */
        for (size_t i = 0; i < sizeof kGlobSound / sizeof kGlobSound[0]; i++)
        {
            uint32_t was = 0, now = 0;
            hf->read(glob + kGlobSound[i], &was, 4);
            if (kGlobSound[i] == 0xCCu) { static int ccTold; if (!ccTold++) hf->log(mod, "tox14 [%s]: glob row +0xCC is %08x (left as it is)", when, (unsigned)was); continue; }
            if (was == want) continue;
            if (hf->write(glob + kGlobSound[i], &want, 4) || hf->read(glob + kGlobSound[i], &now, 4) || now != want)
                hf->log(mod, "tox14 [%s]: glob row +0x%02X sound write did not hold", when, kGlobSound[i]);
            else hf->log(mod, "tox14 [%s]: glob row +0x%02X %08x -> %08x (the Bile Spewer burst's)", when, kGlobSound[i], (unsigned)was, (unsigned)now);
        }
    }
    else hf->log(mod, "tox14 [%s]: the glob's row is not readable: its sound not set", when);
    if (before == want) return;
    if (hf->write(row + EXPLOSION_SOUND_AT, &want, 4) || hf->read(row + EXPLOSION_SOUND_AT, &back, 4) || back != want)
    { hf->log(mod, "tox14 [%s]: the splash sound write did not hold", when); return; }
    hf->log(mod, "tox14 [%s]: blast %u sound %08x -> %08x (the Bile Spewer burst's)", when, (unsigned)type, (unsigned)before, (unsigned)back);
}

static int ConfigureBlastDamage(HfMod* mod)
{
    HfDamageInfo* row = (HfDamageInfo*)HF_API(mod)->damage_row(blastDamage);
    if (!row || row->id != blastDamage) return 0;
    row->standard_damage = BLAST_STANDARD;
    row->durable_damage = BLAST_DURABLE;
    row->demolition = BLAST_DEMOLITION;
    row->stagger = BLAST_STAGGER;
    row->push_force = BLAST_PUSH;
    for (int i = 0; i < 4; i++) row->armor_penetration[i] = kBlastAp[i];
    if (row->status_1_type != 0) row->status_1_strength = STATUS_STRENGTH;
    AddStatuses(mod, row, "blast");
    memset((uint8_t*)row + 0x28, 0, 4);
    return 1;
}

/* The local player's Helldiver (HF_ON_WEAPON's avatar) and peer (HF_ON_PLAYER_SPAWN): only they are spared their own blast. */
static uint32_t localAvatar;
static uint64_t localPeer;

static void WeaponChanged(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)event;
    if (w->avatar) localAvatar = w->avatar;
}

static void PlayerSpawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfPlayerEvent* p = (const HfPlayerEvent*)event;
    if (p->local && p->peer) localPeer = p->peer;
}

/* One of this mod's blasts was requested: damage that arrives within BLAST_WINDOW_UPDATES game updates is taken to be its own. */
static void Exploded(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfExplosionEvent* e = (const HfExplosionEvent*)event;
    if (blastExplosion != 0 && e->type == blastExplosion) { haveBlast = 1; lastBlastUpdate = e->info.update; }
}

static void DamagePre(HfMod* mod, const HfEventInfo* event, void* user)
{
    HfDamagePreEvent* pre = (HfDamagePreEvent*)event;
    if (pre->damage.kind != 4 || !haveBlast) return;
    if (pre->damage.info.update < lastBlastUpdate || pre->damage.info.update - lastBlastUpdate > BLAST_WINDOW_UPDATES) return;
    if (!SELF_SAFE) return;
    /* Spared only when it is the local player's own Helldiver hit by a blast this player fired (when the game names who
     * is credited). Teammates, on this machine or their own, take the blast's damage. */
    int mine = localAvatar != 0 && pre->damage.target == localAvatar;
    int fired = localPeer == 0 || pre->damage.creditor == 0 || pre->damage.creditor == localPeer;
    if (!mine || !fired)
    {
        static int othersLogged;
        if (!othersLogged)
        {
            othersLogged = 1;
            HF_API(mod)->log(mod, "tox14: first blast hit on something other than this player's own Helldiver (an enemy, or a teammate): %d on %u (credited %016llx, this player %u / %016llx), not cancelled",
                (int)pre->damage.amount, (unsigned)pre->damage.target, (unsigned long long)pre->damage.creditor, (unsigned)localAvatar,
                (unsigned long long)localPeer);
        }
        return;
    }
    pre->cancel = 1;
    if (!selfLogged)
    {
        selfLogged = 1;
        HF_API(mod)->log(mod, "tox14: self-damage cancel is working (first: %d on Helldiver %u)", (int)pre->damage.amount, (unsigned)pre->damage.target);
    }
}

/* The acid rain status's linger: its duration row is shared with the weather and the Gas Sentry, so it is lengthened once one of our weapons is out in a mission and put back at mission end (the same as the Sanitiser mod's). */
static void AcidLinger(HfMod* mod, int on)
{
    const HfApi* hf = HF_API(mod);
    if (ACID_RAIN_SECONDS <= 0.0f) return;
    HfField field = HF_FIELD(StatusEffectSettings, duration);
    if (on && !acidHeld)
    {
        HfLiveValue v;
        if (!hf->get_live(mod, STATUS_ACID_RAIN, &field, &v)) { hf->log(mod, "tox14: acid rain: the status row is not readable: it keeps the game's length"); return; }
        if (v.now.number != ACID_RAIN_GAME_SECONDS)
        {
            hf->log(mod, "tox14: acid rain lasts %.2f s, not the game's %.0f s (%s): left as it is", v.now.number, (double)ACID_RAIN_GAME_SECONDS, v.mod ? v.mod : "the game");
            return;
        }
        HfValue value = HF_F32(ACID_RAIN_SECONDS);
        if (!hf->set_live(mod, STATUS_ACID_RAIN, &field, &value, HF_LIVE_SHARED)) { hf->log(mod, "tox14: acid rain: the longer duration was refused: %s", hf->last_log(mod)); return; }
        acidHeld = 1;
        hf->log(mod, "tox14: acid rain now lasts %.0f s after the last hit (every acid rain, for this mission)", (double)ACID_RAIN_SECONDS);
    }
    else if (!on && acidHeld)
    {
        acidHeld = 0;
        if (hf->set_live(mod, STATUS_ACID_RAIN, &field, NULL, HF_LIVE_SHARED)) hf->log(mod, "tox14: acid rain lasts the game's length again");
        else hf->log(mod, "tox14: the acid rain length could not be put back: %s", hf->last_log(mod));
    }
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfSpawnEvent* spawn = (const HfSpawnEvent*)event;
    if (spawn->resource != weaponRef) return;
    AcidLinger(mod, 1);
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    AcidLinger(mod, 0);
}

/* The map and pickup icon: component 125 (72-byte records, 1386 slots) +0x38 holds a support weapon's stratagem icon
 * (primaries have no record). The table is reached as HellForge's registry.c does (build 25480438):
 * [[game.dll + 0x346BF98] + 0xF12478 + 8 * component], rows {u64 entity, u32 record, u32 0} (open addressing from
 * entity % slots), then the records. Only the Avenger's own record is written. */
#define ENTITY_STATE_GLOBAL 0x346BF98u
#define COMPONENT_TABLES 0xF12478u
#define MARKER_COMPONENT 125u
#define MARKER_SLOTS 1386u
#define MARKER_STRIDE 72u
#define MARKER_ICON_AT 0x38u

static int64_t TableRecord(HfMod* mod, const uint8_t* table, uint32_t slots, uint64_t entity)
{
    uint32_t at = (uint32_t)(entity % slots);
    for (uint32_t i = 0; i < slots; i++)
    {
        uint64_t key = 0;
        uint32_t record = 0;
        const uint8_t* row = table + (size_t)at * 16;
        if (HF_API(mod)->read((uintptr_t)row, &key, 8)) return -1;
        if (key == entity) return HF_API(mod)->read((uintptr_t)(row + 8), &record, 4) || record > 65535 ? -1 : (int64_t)record;
        if (key == 0) return -1;
        at = at + 1 == slots ? 0 : at + 1;
    }
    return -1;
}

static void MarkerIcon(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    const HfStratagemSettings* row = (const HfStratagemSettings*)hf->stratagem_row(stratagemType);
    size_t size = 0;
    uintptr_t game = hf->module_base("game.dll", &size), state = 0, table = 0;
    if (!row || !game || hf->read(game + ENTITY_STATE_GLOBAL, &state, 8) || !state ||
        hf->read(state + COMPONENT_TABLES + 8 * MARKER_COMPONENT, &table, 8) || !table)
    { hf->log(mod, "tox14 [%s]: map and pickup icon not set (no stratagem row or table)", when); return; }
    int64_t base = TableRecord(mod, (const uint8_t*)table, MARKER_SLOTS, HF_ENTITY_TX41_STERILIZER);
    int64_t mine = TableRecord(mod, (const uint8_t*)table, MARKER_SLOTS, weaponRef);
    if (mine < 0 || mine == base) { hf->log(mod, "tox14 [%s]: no map and pickup icon record of its own", when); return; }
    uintptr_t at = table + (size_t)MARKER_SLOTS * 16 + (size_t)mine * MARKER_STRIDE + MARKER_ICON_AT;
    uint64_t before = 0, icon = row->icon;
    if (hf->read(at, &before, 8)) return;
    if (before == icon) return;
    int ok = hf->write(at, &icon, 8) == 0;
    hf->log(mod, "tox14 [%s]: map and pickup icon %016llx -> %016llx (its stratagem icon) %s", when, (unsigned long long)before,
        (unsigned long long)icon, ok ? "(written)" : "(write FAILED)");
}

/* The stratagem's mission package: the Sterilizer's (its base, the FLAM-40's, would load the flamethrower's). */
static uint64_t sterilizerPackage;
static void Package(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    if (!sterilizerPackage)
    {
        const HfLoadoutPackage* lp = hf_record(mod, HF_ENTITY_TX41_STERILIZER, HfLoadoutPackage);
        if (lp) sterilizerPackage = lp->package;
        if (!sterilizerPackage) { hf->log(mod, "tox14 [%s]: the Sterilizer's package was not found: the stratagem keeps the FLAM-40's", when); return; }
        if (!hf->load_package(mod, sterilizerPackage))
            hf->log(mod, "tox14: load_package(Sterilizer %016llx) refused: %s", (unsigned long long)sterilizerPackage, hf->last_log(mod));
    }
    HfStratagemSettings* row = (HfStratagemSettings*)hf->stratagem_row(stratagemType);
    if (!row) { hf->log(mod, "tox14 [%s]: no stratagem row: package not set", when); return; }
    if (row->package != sterilizerPackage)
    {
        hf->log(mod, "tox14 [%s]: stratagem package %016llx -> %016llx (the Sterilizer's)", when, (unsigned long long)row->package,
            (unsigned long long)sterilizerPackage);
        row->package = sterilizerPackage;
    }
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    Package(mod, "mission start");
    MarkerIcon(mod, "mission start");
    SplashSound(mod, "mission start");
    CheckImpact(mod, "mission start");
    GlobSound(mod, "mission start");
}

static void Ready(HfMod* mod, HfEvent event, void* user)
{
    Package(mod, "entities ready");
    MarkerIcon(mod, "entities ready");
    Patch(mod);
    PatchReload(mod);
    LogMagazine(mod);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, add_explosion) + sizeof(void*))
    { hf->log(mod, "tox14: needs HellForge mod SDK 17 or later (this HellForge has %u): update HellForge", (unsigned)hf->version); return 1; }
    if (strcmp(hf->build_id(), "25480438") != 0) { hf->log(mod, "tox14: made for game build 25480438, not %s: not loaded", hf->build_id()); return 1; }

    HfDamage glob = {.size = sizeof glob, .base = GLOB_DAMAGE_BASE, .name = NAME "glob_damage", .scale = 1.0f};
    globDamage = hf->add_damage(mod, &glob);
    if (!globDamage) { hf->log(mod, "tox14: the glob damage row was refused: %s", hf->last_log(mod)); return 1; }
    HfDamage blast = {.size = sizeof blast, .base = BLAST_DAMAGE_BASE, .name = NAME "blast_damage", .scale = 1.0f};
    blastDamage = hf->add_damage(mod, &blast);
    if (!blastDamage) { hf->log(mod, "tox14: the blast damage row was refused: %s", hf->last_log(mod)); return 1; }

    /* The blast: an explosion type of its own (added before the projectile that uses it). Refused, the glob ends in the game's own splash. */
    HfExplosion boom = {sizeof boom};
    boom.base = BLAST_DONOR;
    boom.name = NAME "blast";
    boom.damage = blastDamage;
    boom.inner_radius = BLAST_INNER;
    boom.outer_radius = BLAST_OUTER;
    boom.shockwave_radius = BLAST_SHOCK;
    blastExplosion = hf->add_explosion(mod, &boom);
    if (blastExplosion)
        hf->log(mod, "tox14: explosion %u cloned from %u, radii %.2f / %.2f / %.2f", (unsigned)blastExplosion, (unsigned)BLAST_DONOR,
            (double)BLAST_INNER, (double)BLAST_OUTER, (double)BLAST_SHOCK);
    else
        hf->log(mod, "tox14: FALLBACK: the blast explosion was refused (%s): the glob ends in the game's explosion %u, with its own damage and radii, and no self-damage cancel",
            hf->last_log(mod), (unsigned)BLAST_DONOR);
    impactExplosion = blastExplosion ? blastExplosion : BLAST_DONOR;

    HfProjectile proj = {sizeof proj};
    proj.base = 140;
    proj.name = NAME "glob";
    proj.damage = globDamage;
    proj.visual_from = 348;
    proj.flight_effect = 0x6CE6137D8243F796ull; /* the Bile Spitter glob's second effect (row +0x70: its light and trail), which visual_from does not copy */
    proj.impact_explosion = impactExplosion;
    projectileType = hf->add_projectile(mod, &proj);
    HfProjectile spitter = {sizeof spitter};
    spitter.base = 348;
    spitter.name = NAME "spitter_reference";
    spitterCopy = hf->add_projectile(mod, &spitter);
    if (!spitterCopy) hf->log(mod, "tox14: the read-only copy of 348 was refused (%s); the glob keeps 140's sound", hf->last_log(mod));
    if (projectileType == 0) { hf->log(mod, "tox14: the projectile was refused: %s", hf->last_log(mod)); return 1; }

    weaponSet[0] = (HfSet){HF_FIELD(WeaponMagazine, capacity), HF_U32(WEAPON_CAPACITY)};
    weaponSet[1] = (HfSet){HF_FIELD(WeaponMagazine, starting_magazines), HF_U32(STARTING_MAGAZINES)};
    weaponSet[2] = (HfSet){HF_FIELD(WeaponMagazine, magazines_from_supply), HF_U32(MAGAZINES_FROM_SUPPLY)};
    weaponSet[3] = (HfSet){HF_FIELD(WeaponMagazine, max_magazines), HF_U32(MAX_MAGAZINES)};
    weaponSet[4] = (HfSet){0};
    weaponDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = NAME "sprayer", .base = HF_ENTITY_TX41_STERILIZER, .own_all = 1,
        .set = weaponSet, .title = kTitle, .designation = kDesignation, .description = kDescription};
    weaponRef = hf->register_entity(mod, &weaponDef);
    if (!weaponRef) { hf->log(mod, "tox14: the weapon was refused: %s", hf->last_log(mod)); return 1; }

    rackSet[0] = (HfSet){HF_FIELD(HellpodRack, slot0_item), HF_U64(weaponRef)};
    rackSet[1] = (HfSet){HF_FIELD(HellpodRack, slot1_item), HF_U64(weaponRef)};
    rackSet[2] = (HfSet){0};
    rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = NAME "rack", .base = STERILIZER_RACK, .own_all = 1, .set = rackSet};
    HfRef rackRef = hf->register_entity(mod, &rackDef);
    if (!rackRef) { hf->log(mod, "tox14: the rack was refused: %s", hf->last_log(mod)); return 1; }

    payload[0] = rackRef;
    payload[1] = SUPPORT_HELLPOD;
    editors[0] = (HfEditorEntity){weaponRef, HF_ENTITY_TX41_STERILIZER};
    editors[1] = (HfEditorEntity){rackRef, STERILIZER_RACK};
    editors[2] = (HfEditorEntity){0};
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_FLAM40_FLAMETHROWER; /* no warbond (the Sterilizer's is locked behind one) */
    s.name = NAME "stratagem";
    s.title = kStratagemTitle;
    s.description = kDescription;
    s.code = "DLDRR";
    s.payload = payload;
    s.payload_count = 2;
    s.loads_item = HF_ITEM_TX41_STERILIZER;
    s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_ANTI_TANK; /* its tags: the Sterilizer's "Caustic" is the Gas trait, which this is not; the hellpod trait gives it the normal call-in time (without it the call-in was instant) */
    s.icon = NAME "icons/tox14_avenger";
    s.editor_entities = editors;
    /* cookie: our shared "New Stratagems" heading (the same definition as Optical-Arms-Fix, Flak-Cannon, Leadwall) */
    HfStratagemCategory heading = {sizeof heading, .name = COOKIE_HEADING_NAME, .title = COOKIE_HEADING_TITLE, .sort_order = COOKIE_HEADING_ORDER};
    s.selection_category = hf->add_stratagem_category(mod, &heading);
    s.selection_order = COOKIE_SELECTION_ORDER;
    if (!s.selection_category) hf->log(mod, "tox14: the \"%s\" heading was refused (%s): the Avenger stays under the support weapons", COOKIE_HEADING_TITLE, hf->last_log(mod));
    uint32_t stratagem = stratagemType = hf->add_stratagem(mod, &s);
    if (stratagem == 0) { hf->log(mod, "tox14: the stratagem was refused: %s", hf->last_log(mod)); return 1; }
    hf->log(mod, "tox14: %s: stratagem %u (input %s), projectile %u", kStratagemTitle, (unsigned)stratagem, s.code, (unsigned)projectileType);

    hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    int hookOk = hf->subscribe(mod, HF_ON_DAMAGE_PRE, DamagePre, NULL, 0);
    int boomOk = hf->subscribe(mod, HF_ON_EXPLOSION, Exploded, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_WEAPON, WeaponChanged, NULL, 0);
    hf->subscribe(mod, HF_ON_PLAYER_SPAWN, PlayerSpawned, NULL, 0);
    hf->log(mod, "tox14: damage hook subscribed: %d, explosion event subscribed: %d", hookOk, boomOk);
    return 0;
}
