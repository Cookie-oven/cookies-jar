/* MLS-4L Expendable Leadwall (cookie.expendable-leadwall): our SHODAN "Commando-Flak" as a stratagem of its own, so the
 * MLS-4X Commando stays stock beside it.
 *
 *   weapon   an own_all copy of the MLS-4X Commando (its model, hold and animations). Its records take SHODAN's edits:
 *            the Breakthrough's flak round (projectile 68, written directly once its package is resident, as the Flak
 *            Cannon does: a field edit of a projectile is shown to other players as the old round), no fired entity,
 *            the flak fire nodes, its fire modes and handling (the raw lines SSEO-Tuning used to write on the vanilla
 *            Commando, plus its 10 weapon stats).
 *   rack     an own_all copy of the Commando's hellpod rack, its slots holding the copy.
 *   stratagem a copy of the Commando's under our "New Stratagems" heading, with its own code and icon.
 * Own unit since 1.4.0 (cookie/leadwall/gun, the remodel; was: the Commando's look): the pod-break pickup bug hunt (Flak test 2) may show own units cause it.
 * Needs a model of its own: REMODEL-TODO.md.
 *
 * 1.1.0 (playtest: "blowback too much, clutters view; laser off, removed entirely"):
 *   - recoil cut (config.h), per-shot camera shake (world + local) 0 instead of SHODAN's heavier one;
 *   - backblast off: 1.0.0 never had it off (PW +68 is the fire-node scale-down, not the backblast). The Commando's
 *     BackblastComponentData and LaserDesignatorComponentData are not in HellForge's SDK mappings (component_record
 *     returns 0), but own_all copies them: HellForge's copy of each table is found as Scope of Authority does, and
 *     the Leadwall's own record there is edited (never a vanilla record);
 *   - laser: designator range 750 -> 0 (the Lua 0.30 "laser off" fix) and no LaserGuide weapon function (WD +184),
 *     so there is nothing to toggle.
 *
 * 1.2.0 (playtest: "too much muzzle smoke, make the smoke exit out the back"):
 *   - muzzle: the Commando's own flash and shockwave again (config.h LW_BREAKTHROUGH_MUZZLE 0). 1.0-1.1 gave it the
 *     EXO-55 Breakthrough cannon's, which is the smoke in front;
 *   - backblast: its smoke is back, behind the launcher, with NO damage: a private copy of the Commando's backblast
 *     explosion 264 from Explosives Library (hade.explosives-library) dealing a damage row of our own that is all
 *     zeroes, and without its camera shake. The Commando's own backblast (264, damage 318) is not touched. Until the
 *     library has it, or without the library: no backblast at all, as 1.1.
 *
 * 1.3.0 (playtest: "still has a lot of blowback and smoke, remove"): every smoke source is off by default now
 * (config.h): no muzzle flash at all (LW_MUZZLE 0), no backblast (LW_BACKBLAST_SMOKE 0), and the round is a copy of
 * the Breakthrough's flak of the Leadwall's own with its trail effect taken off (LW_ROUND_TRAIL 0; the vanilla round
 * 68 and the exosuit are not touched). Recoil stays as 1.1 (1.3.0 cut it; put back in 1.3.1: the user has no problem with it).
 *
 * 1.3.5 (the user: "could have more vertical climb when firing to make it feel heavier"): both upward recoil values
 * 40 -> 80 (config.h). Only the Leadwall's own WeaponData record is written, as before.
 *
 * 1.4.7 (after a co-op mission: "expandable leadwall makes rocket noises"): the copy kept the Commando's launch sound
 * (event 25EC21EB). It now posts the Breakthrough flak gun's own shot, from the bank in the round's package (FlakSound). */
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "explosives_library.h"
#include "config.h"
#include "hd2_ground_icon.h"   /* 1.4.4-icon.2: our own icon over the dropped Leadwall (was the Commando's) */

#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define COMMANDO_RACK 0xA0E691598F32932Full    /* MLS-4X Commando pod (references.json podRacks) */
#define FLAK_ROUND 68u                          /* EXO-55 Breakthrough / right_gun's flak */
#define FLAK_PACKAGE 0x7DE417DB7552D9FCull      /* its package (references.json projectiles) */

/* 1.4.7: the shot sound. FNV-1 of "wep_combat_walker_breacher_flak_cannon_fire", in the banks content/audio/
 * wep_combat_walker_breacher_flak_cannon and vehicle_combat_walker_breacher: both are in FLAK_PACKAGE, which every
 * machine loads for the round anyway. */
#define FLAK_SHOT 0x3B1A92BEu
#define BREAKTHROUGH_FLAK_GUN 0xDF51FE8D62F294BEull   /* the exosuit's right arm: only read, for the log */

static const char kDescription[] =
    "Twelve shots of flak in a launcher built to be thrown away. Each one puts a wall of heavy fragments where the "
    "enemy used to be. No backblast, no guidance, no refills. Fire it dry, then drop it.";

typedef struct Edit { uint8_t comp; uint16_t offset; uint8_t isFloat; uint32_t expect; uint32_t value; float f; } Edit;
enum { C_FIRE, C_DATA, C_MAG };
/* SSEO-Tuning's raw lines for 0x5990123D142B16CB (expect = the Commando's own value) */
static const Edit kEdits[] = {
    {C_FIRE, 40, 0, 3589452743u, 0, 0},            /* fired entity: none (the missile) */
    {C_FIRE, 44, 0, 1383362761u, 0, 0},
    {C_FIRE, 68, 0, 1, 0, 0},                      /* scale_down_used_fire_node off */
    /* per-shot camera shake, world (+72) and local (+80), u64 0xD6B2BC087EDE95C3: 0, none (1.0.0 took SHODAN's
     * 0xA080528BF7ED726D; 0 as the MGX-42 Overhaul, confirmed in game) */
    {C_FIRE, 72, 0, 2128516547u, 0, 0},
    {C_FIRE, 76, 0, 3602037768u, 0, 0},
    {C_FIRE, 80, 0, 2128516547u, 0, 0},
    {C_FIRE, 84, 0, 3602037768u, 0, 0},
#if LW_MUZZLE == 2
    {C_FIRE, 224, 0, 4153566441u, 374721241u, 0},  /* muzzle flash: the Breakthrough's (a lot of smoke in front) */
    {C_FIRE, 228, 0, 1930756302u, 2247804087u, 0},
    {C_FIRE, 232, 0, 39, 38, 0},                   /* muzzle shockwave type */
#elif LW_MUZZLE == 0
    {C_FIRE, 224, 0, 4153566441u, 0, 0},           /* muzzle flash: none (1.3.0) */
    {C_FIRE, 228, 0, 1930756302u, 0, 0},
#endif
    {C_DATA, 128, 1, 0, 0, 0.5f},                  /* scope sway (was 1.0) */
    {C_DATA, 144, 0, 2, 1, 0},                     /* fire modes: Auto, then Single */
    {C_DATA, 148, 0, 0, 2, 0},
    {C_DATA, 184, 0, 6, 0, 0},                     /* left weapon function: LaserGuide -> none (no laser to toggle) */
    {C_DATA, 188, 0, 0, 3, 0},                     /* right weapon function: the fire-mode selector */
    {C_DATA, 220, 0, 0, 747556395u, 0},            /* fire nodes 5-12 */
    {C_DATA, 224, 0, 0, 810899879u, 0},
    {C_DATA, 228, 0, 0, 527219247u, 0},
    {C_DATA, 232, 0, 0, 4198785103u, 0},
    {C_DATA, 236, 0, 0, 747556395u, 0},
    {C_DATA, 240, 0, 0, 810899879u, 0},
    {C_DATA, 244, 0, 0, 527219247u, 0},
    {C_DATA, 248, 0, 0, 4198785103u, 0},
    /* the weapon stats (stats-schema offsets) */
    {C_FIRE, 8, 1, 0, 0, LW_RPM},
    {C_DATA, 84, 1, 0, 0, LW_SPREAD},
    {C_DATA, 88, 1, 0, 0, LW_SPREAD},
    {C_DATA, 356, 1, 0, 0, LW_ERGONOMICS},
    {C_DATA, 104, 1, 0, 0, LW_SWAY},
    {C_DATA, 0, 1, 0, 0, LW_RECOIL_DRIFT_H},
    {C_DATA, 28, 1, 0, 0, LW_RECOIL_CLIMB_H},
    {C_DATA, 4, 1, 0, 0, LW_RECOIL_DRIFT_V},
    {C_DATA, 32, 1, 0, 0, LW_RECOIL_CLIMB_V},
    {C_MAG, 136, 0, 0, LW_CAPACITY, 0},
};

static HfRef g_weapon, g_rack;
static uint32_t g_stratagem;
static uint32_t g_round;   /* 1.3.0: our own copy of the flak round (0: not added, the vanilla round 68 is fired) */
#define PS_IMPACT_CLASS 0xACu    /* ProjectileSettings +0xAC: see ProjectilesReady (not in the SDK header) */
#define PS_SOUNDS 0xC8u          /* ProjectileSettings +0xC8..+0xDC, six u32: see ProjectilesReady (not in the SDK header) */
#define PS_FLIGHT_EFFECT 0x70u   /* ProjectileSettings +0x70: the round's second effect, its trail (SDK: HfProjectile.flight_effect) */
static uint64_t g_payload[2];
static HfEditorEntity g_editorEntities[2];
static HfEntityDef g_weaponDef, g_rackDef;
static volatile LONG g_roundOk;
static int g_dataIn;
static ULONGLONG g_lastLook;

static int EnsureRound(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static int noted;
    if (!g_dataIn || g_weapon == 0) return 0;
    HfProjectileWeapon* gun = hf_record(mod, g_weapon, HfProjectileWeapon);
    if (gun == NULL) return 0;
    const uint32_t round = g_round != 0 ? g_round : FLAK_ROUND;
    if (gun->projectile == round) { InterlockedExchange(&g_roundOk, 1); return 1; }
    int state = hf->load_package(mod, FLAK_PACKAGE);
    if (state == HF_PACKAGE_RESIDENT)
    {
        uint32_t was = gun->projectile;
        gun->projectile = round;
        InterlockedExchange(&g_roundOk, 1);
        hf->log(mod, "%s: the launcher fired projectile %u; now the flak (%u%s); its package is resident, the shot sound %08x's bank with it", when,
            was, round, g_round != 0 ? ", our own copy of 68" : "", gun->fire_single_audio_event);
        return 1;
    }
    if (noted++ < 8) hf->log(mod, "%s: the flak's package is not resident yet (state %d)", when, state);
    return 0;
}

/* Components own_all copies but HellForge's SDK does not map (component_record returns 0). HellForge copies such a table
 * once per data load into a VirtualAlloc'd block (registry.c OwnedCopy): the 32 bytes before the table (component index,
 * then type, "LDLD", 1, type, its size), the index rows (resource u64, record u32, u32), the vanilla records, then the
 * copies' records. Shapes from build 25480438 (the Lua 0.30 research; Backblast also Scope of Authority's). */
typedef struct TableShape { const char* name; uint32_t type, slots, records, stride; } TableShape;
static const TableShape kBackblast = {"BackblastComponentData", 0x58F77754u, 42, 22, 64};
static const TableShape kLaser = {"LaserDesignatorComponentData", 0x32528174u, 8, 4, 64};
typedef struct Word { uint16_t offset; uint8_t isFloat; uint32_t expect; uint32_t value; } Word;
#define F32_BITS_750 0x443B8000u
#define F32_BITS_0 0u
static const Word kBackblastWords[] = {
    {8, 0, 264u, 0u},                /* backblast explosion: the Commando's (264) -> none */
    {0, 1, 0u, F32_BITS_0},          /* backblast range -> 0 (expect 0: any sane range, logged) */
};
static const Word kLaserWords[] = {
    {0, 1, F32_BITS_750, F32_BITS_0}, /* designator range 750 -> 0: no beam, no dot */
};
#define MAX_COPIES 64   /* 1.1.1: one copy per data load stays behind; 4 could miss the live one after reloads */

/* The Leadwall's own records in HellForge's copies of table t (an older copy from an earlier load may remain). */
static int OwnUnmappedRecords(const HfApi* hf, const TableShape* t, uint64_t entity, uintptr_t* out, int max)
{
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000;
    const uint32_t vanillaBytes = t->slots * 16u + t->records * t->stride;
    int n = 0;
    while (n < max && VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress, end = base + mbi.RegionSize;
        uint32_t h[6];
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE &&
            mbi.AllocationBase == mbi.BaseAddress && mbi.RegionSize >= 32u + vanillaBytes + t->stride &&
            hf->read(base, h, sizeof h) == 0 && h[1] == t->type && memcmp(&h[2], "LDLD", 4) == 0 && h[3] == 1 &&
            h[4] == t->type && h[5] >= vanillaBytes && (h[5] - t->records * t->stride) % 16u == 0 &&
            (h[5] - t->records * t->stride) / 16u <= 8192u && mbi.RegionSize >= 32u + (uintptr_t)h[5] + t->stride)
        {
            /* the size gives the slot count: the build's own, or more where HellForge grew the index (1.1.1) */
            const uint32_t slots = (h[5] - t->records * t->stride) / 16u;
            uintptr_t index = base + 32;
            for (uint32_t s = 0; s < slots; s++)
            {
                uint8_t row[16];
                uint64_t key;
                uint32_t record;
                if (hf->read(index + (uintptr_t)s * 16, row, 16) != 0) break;
                memcpy(&key, row, 8);
                memcpy(&record, row + 8, 4);
                if (key != entity) continue;
                uintptr_t rec = index + (uintptr_t)slots * 16 + (uintptr_t)record * t->stride;
                if (record >= t->records && rec + t->stride <= end) out[n++] = rec;   /* its own, never a vanilla one */
                break;
            }
        }
        if (end <= at) break;
        at = end;
    }
    return n;
}

/* Writes the words into the Leadwall's own records of an unmapped table; returns the records changed or already set. */
static int EditUnmapped(HfMod* mod, const TableShape* t, const Word* words, size_t count)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t recs[MAX_COPIES];
    int n = OwnUnmappedRecords(hf, t, g_weapon, recs, MAX_COPIES), good = 0;
    if (n == 0)
    {
        hf->log(mod, "%s: no record of its own found in HellForge's copy: left as the Commando's", t->name);
        return 0;
    }
    for (int r = 0; r < n; r++)
    {
        /* every word checked first: a record holding anything unexpected (another mod, a game update) is left whole */
        int ok = 1;
        uint32_t now[4] = {0};
        for (size_t i = 0; i < count && i < 4; i++)
        {
            const Word* w = &words[i];
            if (hf->read(recs[r] + w->offset, &now[i], 4) != 0) { ok = 0; break; }
            if (now[i] == w->value) continue;
            float f;
            memcpy(&f, &now[i], 4);
            if (w->isFloat && w->expect == 0 ? !(f >= 0.0f && f <= 100.0f) : now[i] != w->expect)
            {
                hf->log(mod, "%s +%u holds %08x, not the Commando's (%08x): the record is left alone", t->name, w->offset, now[i], w->expect);
                ok = 0;
                break;
            }
        }
        for (size_t i = 0; ok && i < count && i < 4; i++)
        {
            const Word* w = &words[i];
            if (now[i] == w->value) continue;
            if (hf->write(recs[r] + w->offset, &w->value, 4) != 0) ok = 0;
        }
        good += ok;
    }
    hf->log(mod, "%s: %d of %d own record(s) set", t->name, good, n);
    return good;
}

/* ---- 1.2.0: the backblast's smoke without its damage ----------------------------------------------------------------- */
#define BACKBLAST_COMMANDO 264u                  /* "MLS-4X Commando (backblast)" (references.json) */
#define BACKBLAST_DAMAGE 318u                    /* the damage row it deals */
#define BACKBLAST_PACKAGE 0xC0052E5B38E18C33ull  /* the Commando's package: the smoke lives there */
#define BACKBLAST_KEY "cookie/leadwall/backblast" /* Explosives Library key: a fixed id in our fork's list */
static uint32_t g_bbDamage, g_bbBlast;
static const ElApi* g_bbLib;
static float g_bbRetry, g_bbWaited;
static int g_bbSaid;

/* Our copy of row 318 deals nothing. 1: the row is there and holds zeroes. */
static int BackblastNoDamage(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_bbDamage);
    if (d == NULL || d->id != g_bbDamage) return 0;
    if (d->standard_damage == 0 && d->durable_damage == 0 && d->demolition == 0 && d->stagger == 0 && d->push_force == 0) return 1;
    hf->log(mod, "backblast damage %u (own copy of %u) was %d / %d, demolition %u, stagger %u, push %u: all 0 now", g_bbDamage,
        BACKBLAST_DAMAGE, d->standard_damage, d->durable_damage, d->demolition, d->stagger, d->push_force);
    d->standard_damage = d->durable_damage = 0;
    d->demolition = d->stagger = d->push_force = 0;
    d->status_1_strength = d->status_2_strength = d->status_3_strength = d->status_4_strength = 0.0f;
    return 1;
}

/* The Leadwall's own backblast records name `want` (our private explosion, or 0: none). The range is not touched. */
static int SetBackblast(HfMod* mod, uint32_t want)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t recs[MAX_COPIES];
    int n = OwnUnmappedRecords(hf, &kBackblast, g_weapon, recs, MAX_COPIES), good = 0;
    if (n == 0)
    {
        hf->log(mod, "%s: no record of its own found in HellForge's copy: left as the Commando's", kBackblast.name);
        return 0;
    }
    for (int r = 0; r < n; r++)
    {
        uint32_t now = 0;
        if (hf->read(recs[r] + 8, &now, 4) != 0) continue;
        if (now == want) { good++; continue; }
        if (now != BACKBLAST_COMMANDO && now != 0 && (g_bbBlast == 0 || now != g_bbBlast))
        {
            hf->log(mod, "%s +8 holds %u, not the Commando's (%u) or ours: the record is left alone", kBackblast.name, now, BACKBLAST_COMMANDO);
            continue;
        }
        if (hf->write(recs[r] + 8, &want, 4) == 0) good++;
    }
    hf->log(mod, "%s: %d of %d own record(s) name explosion %u (%s)", kBackblast.name, good, n, want,
        want ? "smoke behind, no damage" : "no backblast");
    return good;
}

/* 1.4.4-icon.2 (the user: "dropped icon still uses the commando"): the marker over the Leadwall lying on the ground or in its
 * hellpod comes from the marker table, record +0x38 (icons\shared\hd2_ground_icon.h). Re-checked every 2 s, because the
 * tables are rebuilt per mission. */
static HgiSlot g_groundGun = HGI_SLOT("cookie/leadwall/icons/ground_gun", HF_ENTITY_MLS4X_COMMANDO);
static double g_groundClock;
static void GroundIconTick(HfMod* mod, float dt, void* user);

static void BackblastTick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (!g_dataIn || g_bbDamage == 0) return;
    if (g_bbBlast == 0) g_bbWaited += dt;
    g_bbRetry -= dt;
    if (g_bbRetry > 0) return;
    g_bbRetry = g_bbBlast != 0 || !g_bbSaid ? 1.0f : 5.0f;
    const HfApi* hf = HF_API(mod);
    if (g_bbBlast != 0) { BackblastNoDamage(mod); return; }   /* a data reload may rebuild our row from 318 */

    if (g_bbLib == NULL) g_bbLib = ElFind();
    if (g_bbLib != NULL && BackblastNoDamage(mod))
    {
        ElExplosion def;
        memset(&def, 0, sizeof def);
        def.size = sizeof def;
        def.base = BACKBLAST_COMMANDO;
        def.damage = g_bbDamage;
        def.flags = EL_NO_SHAKE;       /* its smoke, not its kick to the camera */
        def.name = BACKBLAST_KEY;
        def.package = BACKBLAST_PACKAGE;
        uint32_t id = g_bbLib->register_explosion(&def);
        if (id != 0)
        {
            g_bbBlast = id;
            hf->log(mod, "backblast: private explosion %u (the Commando's %u: its smoke, no shake) dealing damage row %u (nothing), after %.0f s",
                id, BACKBLAST_COMMANDO, g_bbDamage, (double)g_bbWaited);
            SetBackblast(mod, g_bbBlast);
            return;
        }
    }
    if (!g_bbSaid && g_bbWaited >= LW_LIBRARY_WAIT)
    {
        g_bbSaid = 1;
        hf->log(mod, "backblast: no smoke yet (%s); the Leadwall has no backblast at all until then; still trying",
            g_bbLib == NULL ? "Explosives Library not loaded" : g_bbLib->status());
    }
}

/* 1.4.1 (user after the first play: "sight is the normal commando sight, i want the new one we made"): the remodel
 * carries its own sight (the B3 box with the light cage). The Commando's optic is a unit of its own spawned at attach_optic
 * (WeaponCustomizationComponentData +0x78, or an optics default attachment): both go, in this weapon's own record only. */
static void NoStockSight(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfWeaponCustomization* wc = hf_record(mod, g_weapon, HfWeaponCustomization);
    if (wc == NULL) { hf->log(mod, "sight: no customization record of its own; the Commando's sight stays"); return; }
    uint64_t unitWas = wc->optics_unit;
    uint32_t kept[20] = {0};
    int n = 0, gone = 0, slotsGone = 0;
    for (int i = 0; i < 10; i++)
    {
        uint32_t slot = wc->defaults[2 * i], item = wc->defaults[2 * i + 1];
        if (slot == 0 && item == 0) continue;
        if (slot == 2) { hf->log(mod, "sight: default optic %08x removed", item); gone++; continue; }
        kept[2 * n] = slot; kept[2 * n + 1] = item; n++;
    }
    memcpy(wc->defaults, kept, sizeof kept);
    for (int i = 0; i < 10; i++)
        if (wc->slots[i] == 2) { wc->slots[i] = 0; slotsGone++; }
    wc->optics_unit = 0;
    hf->log(mod, "sight: optics unit %016llx -> none, %d default optic(s) and %d armory optics slot(s) removed (the remodel's own sight stays)",
        (unsigned long long)unitWas, gone, slotsGone);
}

/* 1.4.7: the Leadwall's firing sounds. The game posts +0x10C / +0x110 (fire modes 4 / 7), else +0x104, per shot, and in
 * automatic fire only while the loop start (+0xFC) is empty; +0x218 replaces it on a silenced gun; +0x108 goes along with
 * the round (game.dll+0x614A16, +0x615940). So: the flak shot in +0x104 and every other firing sound empty. Written at
 * once, before the bank is in: a shot in those first seconds would be silent, never a rocket. The round's own flight
 * sounds are in its row (ProjectilesReady). Casings and controller rumble are not touched. */
static void FlakSound(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileWeapon* gun = hf_record(mod, g_weapon, HfProjectileWeapon);
    if (gun == NULL) { hf->log(mod, "shot sound: no firing record of its own: the Commando's launch stays"); return; }
    const HfProjectileWeapon* donor = hf_record(mod, BREAKTHROUGH_FLAK_GUN, HfProjectileWeapon);
    const int state = hf->load_package(mod, FLAK_PACKAGE);
    hf->log(mod, "shot sound: was %08x (loop %08x / %08x, with the round %08x, modes %08x / %08x, silenced %08x / %08x / %08x, MIDI %u); now %08x "
        "(the Breakthrough's gun posts %08x, with the round %08x); its bank's package is %s", gun->fire_single_audio_event, gun->fire_loop_start_audio_event,
        gun->fire_loop_stop_audio_event, gun->audio_event_108, gun->fire_single_audio_event_mode4, gun->fire_single_audio_event_mode7,
        gun->silenced_fire_loop_start_audio_event, gun->silenced_fire_loop_stop_audio_event, gun->silenced_fire_single_audio_event, gun->use_midi_event_system,
        FLAK_SHOT, donor != NULL ? donor->fire_single_audio_event : 0u, donor != NULL ? donor->audio_event_108 : 0u,
        state == HF_PACKAGE_RESIDENT ? "resident" : state == HF_PACKAGE_LOADING ? "loading" : "REFUSED: the shot will be silent");
    gun->use_midi_event_system = 0;
    gun->fire_loop_start_audio_event = gun->fire_loop_stop_audio_event = gun->audio_event_108 = 0;
    gun->fire_single_audio_event_mode4 = gun->fire_single_audio_event_mode7 = 0;
    gun->silenced_fire_loop_start_audio_event = gun->silenced_fire_loop_stop_audio_event = gun->silenced_fire_single_audio_event = 0;
    gun->fire_single_audio_event = FLAK_SHOT;
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (g_weapon == 0) return;
    g_dataIn = 1;
    InterlockedExchange(&g_roundOk, 0);

    uint8_t* rec[3] = {(uint8_t*)hf_record(mod, g_weapon, HfProjectileWeapon), (uint8_t*)hf_record(mod, g_weapon, HfWeaponData),
        (uint8_t*)hf_record(mod, g_weapon, HfWeaponMagazine)};
    static const uint32_t size[3] = {sizeof(HfProjectileWeapon), sizeof(HfWeaponData), sizeof(HfWeaponMagazine)};
    int done = 0, odd = 0, missing = 0;
    for (size_t i = 0; i < sizeof kEdits / sizeof kEdits[0]; i++)
    {
        const Edit* e = &kEdits[i];
        uint8_t* r = rec[e->comp];
        if (r == NULL || e->offset + 4u > size[e->comp]) { missing++; continue; }
        if (e->isFloat) memcpy(r + e->offset, &e->f, 4);
        else
        {
            uint32_t now;
            memcpy(&now, r + e->offset, 4);
            if (e->expect != 0 && now != e->expect && now != e->value)
            {
                odd++;
                hf->log(mod, "record %d +%u holds %u (SHODAN's base was %u); written anyway", e->comp, e->offset, now, e->expect);
            }
            memcpy(r + e->offset, &e->value, 4);
        }
        done++;
    }
    hf->log(mod, "launcher: %d of %d edits written (%d unexpected bases, %d without a record of its own)", done,
        (int)(sizeof kEdits / sizeof kEdits[0]), odd, missing);
    FlakSound(mod);
    /* smoke wanted: our private explosion once it exists (0 until then: none), range as the Commando's; else as 1.1 */
    int bb = LW_BACKBLAST_SMOKE ? SetBackblast(mod, g_bbBlast)
        : EditUnmapped(mod, &kBackblast, kBackblastWords, sizeof kBackblastWords / sizeof kBackblastWords[0]);
    int laser = EditUnmapped(mod, &kLaser, kLaserWords, sizeof kLaserWords / sizeof kLaserWords[0]);
    hf->log(mod, "backblast %s, laser %s", !bb ? "NOT set" : LW_BACKBLAST_SMOKE && g_bbBlast ? "smoke only" : "off", laser ? "off" : "NOT off");
    NoStockSight(mod);

    if (g_rack != 0)
    {
        HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack);
        if (rack != NULL) { rack->slot0_item = g_weapon; rack->slot1_item = g_weapon; }
        else hf->log(mod, "the rack has no record of its own: it would deliver the Commando");
    }
    EnsureRound(mod, "entities ready");
    g_groundGun.next = 0.0;   /* entities (re)loaded: look for the marker record again at once */
}

/* The one game-thread tick (1.4.4-icon.2): the ground icon always, the backblast smoke when it is on; 1.4.7: and the round,
 * twice a second until its package is in, so that no Leadwall can spawn before it. */
static void GroundIconTick(HfMod* mod, float dt, void* user)
{
    static float roundRetry;
    g_groundClock += dt;
    if (g_dataIn && !g_roundOk && (roundRetry -= dt) <= 0.0f)
    {
        roundRetry = 0.5f;
        EnsureRound(mod, "tick");
    }
    if (LW_GROUND_ICON) hgi_set(mod, &g_groundGun, g_weapon, g_groundClock);
    if (g_bbDamage != 0) BackblastTick(mod, dt, user);
}

/* 1.3.0: our round's row (again after each data reload): its trail effect off. */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (g_round == 0) return;
    HfProjectileSettings* row = (HfProjectileSettings*)hf->projectile_row(g_round);
    if (row == NULL || row->type != g_round) { hf->log(mod, "our flak round %u has no row: its trail stays", g_round); return; }
    uint64_t trail;
    memcpy(&trail, (uint8_t*)row + PS_FLIGHT_EFFECT, sizeof trail);
    if (!LW_ROUND_TRAIL && trail != 0)
    {
        uint64_t none = 0;
        memcpy((uint8_t*)row + PS_FLIGHT_EFFECT, &none, sizeof none);
        hf->log(mod, "flak round %u: trail effect %016llx taken off", g_round, (unsigned long long)trail);
    }
    else hf->log(mod, "flak round %u: trail effect %016llx %s", g_round, (unsigned long long)trail, trail ? "kept" : "(none)");
    /* 1.4.7: the sounds a round makes itself, as sound keys (game.dll+0x13A9830, +0x13AC1F0): +0xC8 the crack as it passes,
     * +0xCC a ricochet, +0xD0 / +0xD4 its flight sound's start / stop, +0xDC another one +0xD8 seconds into the flight. No
     * whoosh on the Leadwall: the flight ones go, on our own row only. */
    uint32_t snd[6];
    memcpy(snd, (uint8_t*)row + PS_SOUNDS, sizeof snd);
    hf->log(mod, "flak round %u: sounds crack %08x, ricochet %08x, flight %08x / %08x, later %08x: %s", g_round, snd[0], snd[1], snd[2], snd[3], snd[5],
        !snd[2] && !snd[3] && !snd[5] ? "no flight sound" : LW_ROUND_FLIGHT_SOUND ? "kept (config)" : "flight sound taken off");
    if (!LW_ROUND_FLIGHT_SOUND)
    {
        snd[2] = snd[3] = snd[5] = 0;
        memcpy((uint8_t*)row + PS_SOUNDS, snd, sizeof snd);
    }
    /* 1.3.3 (playtest: smoke where the flak lands): round 68 has no explosion; the dust downrange is its 40 pellets'
     * impact puffs. Row +0xAC is 4 on this round, 1 on shotgun buckshot, 3 on rifle bullets, 7 on explosive rounds (a
     * row dump of every projectile): taken for the impact class. An experiment: our copy gets the buckshot's. Only when
     * the row holds the value this was written for; what else the number may drive is not known. */
    uint32_t impactClass;
    memcpy(&impactClass, (uint8_t*)row + PS_IMPACT_CLASS, sizeof impactClass);
    if (LW_IMPACT_CLASS != 0 && impactClass == LW_IMPACT_CLASS_STOCK)
    {
        uint32_t want = LW_IMPACT_CLASS;
        memcpy((uint8_t*)row + PS_IMPACT_CLASS, &want, sizeof want);
        hf->log(mod, "flak round %u: impact class %u -> %u (buckshot's, for smaller impact puffs)", g_round, impactClass, want);
    }
    else hf->log(mod, "flak round %u: impact class %u %s", g_round, impactClass, LW_IMPACT_CLASS == 0 ? "kept (config)" :
        impactClass == LW_IMPACT_CLASS ? "already ours" : "is not the value this was written for: left alone");
}

static void MissionStarted(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "mission start"); }
static void StateChanged(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "state change"); }
static void PlayerSpawned(HfMod* mod, const HfPlayerEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "a player dropped in"); }
static void StratagemCalled(HfMod* mod, const HfStratagemEvent* e, void* user)
{
    (void)user;
    if (e->type == g_stratagem) EnsureRound(mod, "stratagem called");
}
static void EntitySpawned(HfMod* mod, const HfSpawnEvent* e, void* user)
{
    (void)user;
    if (e->resource == g_weapon && !g_roundOk) HF_API(mod)->log(mod, "a Leadwall spawned before its round was set: it fires the missile until the next one");
    if (g_roundOk) return;
    ULONGLONG now = GetTickCount64();
    if (now - g_lastLook < 1000) return;
    g_lastLook = now;
    EnsureRound(mod, "spawn");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;

    g_weaponDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/leadwall/weapon", .base = HF_ENTITY_MLS4X_COMMANDO,
        .unit = "cookie/leadwall/gun",                       /* the remodel (port\\leadwall-model, design U9) */
        .own_all = 1, .title = LW_TITLE, .designation = LW_DESIGNATION, .description = kDescription};
    g_weapon = hf->register_entity(mod, &g_weaponDef);
    if (g_weapon != 0)
    {
        g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/leadwall/rack", .base = COMMANDO_RACK,
            .own_all = 1, .title = LW_TITLE, .designation = LW_DESIGNATION, .description = kDescription};
        g_rack = hf->register_entity(mod, &g_rackDef);
    }
    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (section == 0) hf->log(mod, "the \"%s\" heading was refused: the Leadwall stays under the support weapons", NEW_HEADING_TITLE);
    if (g_rack != 0)
    {
        g_payload[0] = g_rack;
        g_payload[1] = SUPPORT_HELLPOD;
        HfStratagem s = {sizeof s};
        s.base = HF_STRATAGEM_MLS4X_COMMANDO;
        s.name = "cookie/leadwall/stratagem";
        s.title = LW_TITLE;
        s.description = kDescription;
        s.code = LW_CODE;
        s.icon = "cookie/leadwall/icons/leadwall";
        s.cooldown = LW_COOLDOWN;
        s.payload = g_payload;
        s.payload_count = 2;
        s.selection_category = section;
        s.selection_order = LW_ORDER;
        s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_EXPENDABLE | HF_TRAIT_ARMOR_PIERCING | HF_TRAIT_CROWD_CONTROL;
        g_editorEntities[0].entity = g_weapon;
        g_editorEntities[0].like = HF_ENTITY_MLS4X_COMMANDO;
        s.editor_like = HF_STRATAGEM_MLS4X_COMMANDO;
        s.editor_entities = g_editorEntities;
        g_stratagem = hf->add_stratagem(mod, &s);
    }
    hf->log(mod, "MLS-4L Expendable Leadwall: weapon %016llx, rack %016llx, stratagem type %u (0: not added)",
        (unsigned long long)g_weapon, (unsigned long long)g_rack, g_stratagem);
    if (g_stratagem == 0) return 1;

    int refused = hf_on_mission_start(mod, MissionStarted, NULL, 0) + hf_on_state(mod, StateChanged, NULL, 0)
        + hf_on_player_spawn(mod, PlayerSpawned, NULL, 0) + hf_on_stratagem(mod, StratagemCalled, NULL, 0)
        + hf_on_spawn(mod, EntitySpawned, NULL, 0);
    if (refused) hf->log(mod, "%d of the 5 round re-checks could not be subscribed", refused);
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    {
        /* 1.3.0: a flak round of our own (a copy of 68), so its trail can come off without touching the Breakthrough's */
        HfProjectile round = {sizeof round};
        round.base = FLAK_ROUND;
        round.name = "cookie/leadwall/flak_round";
        g_round = hf->add_projectile(mod, &round);
        if (g_round == 0) hf->log(mod, "our flak round was not added (%s): the launcher fires the vanilla round %u, trail and all", hf->last_log(mod), FLAK_ROUND);
        else hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    }
    if (LW_BACKBLAST_SMOKE)
    {
        HfDamage nothing = {sizeof nothing};
        nothing.base = BACKBLAST_DAMAGE;
        nothing.name = "cookie/leadwall/backblast_damage";
        g_bbDamage = hf->add_damage(mod, &nothing);
        if (g_bbDamage == 0) hf->log(mod, "backblast: its damage row was not added: the Leadwall has no backblast at all");
    }
    if (hf->on_game_thread(mod, GroundIconTick, NULL) == 0)
    {
        hf->log(mod, "no game-thread hook: the dropped Leadwall keeps the Commando's icon%s", g_bbDamage ? ", and no backblast at all" : "");
        g_bbDamage = 0;
    }
    return 0;
}
