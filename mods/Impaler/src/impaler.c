/* IMP-45 Impaler (cookie.impaler): a heavy shoulder-fired railgun as a support-weapon stratagem of its own.
 *
 *   weapon   an own_all copy of the PLAS-45 Epoch: its over-the-shoulder hold, rear loader, charge and animations. Its
 *            charge record takes our scaling and fires our dart at every charge level; its magazine is one rod with no
 *            spares of its own.
 *   pack     an own_all copy of the Recoilless Rifle's backpack: it holds the spare rods and is told to feed our gun
 *            (Deposit.assisted_reload_weapon), so the rods live in the pack.
 *   rack     an own_all copy of the Recoilless Rifle's hellpod rack (slot 0 the gun, slot 1 the pack).
 *   dart     a copy of the RS-422 Railgun's round dealing a damage row of its own (full-charge numbers + a burn), so no
 *            vanilla weapon changes. Written into the records directly once the Railgun's package is resident, never
 *            through a field edit (the Flak Cannon's EnsureRound reason and method).
 *   boom     a copy of the GP-20 Ultimatum's explosion, set as the charge record's overcharge explosion.
 *
 *   no pack  "without the pack the gun cannot fire at all" (user, 2026-12-01): while this machine's Helldiver holds the
 *            Impaler with no Impaler pack on its back, the rod in the gun is taken out (the magazine set to 0, so the
 *            game itself refuses the shot and, with no spares and no pack, the reload) and put back the moment the pack
 *            is worn again. No fire hook: a swallowed shot freezes the game (Dual-Wield 0.8.8). Never run in a mission
 *            yet: the "no pack" log lines tell. Whether the Epoch copy takes the Recoilless Rifle's backpack feed at all
 *            is unproven too.
 * Models: IMP_OWN_UNITS (config.h). */
#include <string.h>
#include <stddef.h>
#include <math.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_rpcs.h"   /* 0.1.63: rpc_do_explosion, the game's own word for "a blast went off here" */
#include "hellforge_functions.h"
#include "hellforge_globals.h"
#include "config.h"
#include "imp_logic.h"
#include "imp_coop.h"
#include "imp_reach.h"   /* 0.1.32: the plug-in reach (its clip: imp_reach_data.h) */
static uint32_t g_txtId[6];                 /* 0.1.22: our ammo names' text ids (ImpTextIds, further down) */
static void ImpTextIds(const HfApi* hf);
#include "imp_sound.h"   /* 0.1.10: our own sounds */
/* 0.1.61: the speaker recorder of the fire sound check (0.1.33) is not part of a release: its file stays out of the mod
 * (port/impaler-model/game/dev/imp_ear.h) and the calls below are nothing */
#if IMP_EAR_SHOTS > 0
#include "imp_ear.h"
#else
#define EarStart(hf, mod) ((void)0)
#define EarMark(hf, mod, what) ((void)0)
#define EarRelease() ((void)0)
#define EarReport(hf, mod) ((void)0)
#endif

#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull   /* the hellpod support weapons come in (payload[1]) */
#define RR_RACK 0xDDEE9646723E09D3ull           /* GR-8 Recoilless Rifle pod: slot 0 the gun, slot 1 its backpack (references.json) */
#define RR_PACK_PACKAGE 0x15EB7241C3616351ull   /* the Recoilless Rifle Backpack's package */
#define DART_BASE 186u                          /* RS-422 Railgun's projectile type */
#define DART_PACKAGE 0x7F37DB9B767844C2ull      /* the Railgun's loadout package */

static const char kDescription[] =
    "A shoulder-fired railgun that throws a 45 cm tungsten dart. Press reload to plug it into its backpack, then hold "
    "fire to charge: the longer you hold, the harder it hits. Hold too long and it goes off with you attached. No "
    "pack, no shot.";

static HfRef g_weapon, g_pack, g_rack;
static uint32_t g_damage, g_dart, g_boom, g_stratagem;
static uint32_t g_arcBoom;     /* 0.1.33: the dart's impact, a copy of the GL-52 De-Escalator's arc blast (0: none) */
static uint32_t g_stuckBoom, g_stuckDamage;   /* 0.1.43: the plain dart's hit marker (no damage) and its damage row */
static uint32_t g_dartFull;    /* 0.1.34 (user: the arc "only in the last 15% of the charge, so a fully charged shot"): the dart fired from full
                               * charge on (charge levels 2 and 3), the same dart with the arc blast where it lands; g_dart (level 1) has none */
static uint32_t DartFull(void) { return g_dartFull != 0 ? g_dartFull : g_dart; }
static uint32_t g_overMode;   /* 0.1.17: the fire mode that is the overload (0: none) */
static uint32_t g_overRound;  /* 0.1.18: the reload menu's second round, OVERLOAD (a copy of the dart; never meant to leave) */
static uint64_t g_payload[2];
static HfEditorEntity g_editorEntities[3]; /* weapon, pack, then {0} */
static HfEntityDef g_weaponDef, g_packDef, g_rackDef;
static volatile LONG g_dartOk;
static int g_dataIn;
static ULONGLONG g_lastLook;

/* 0.1.13: our overcharge blast is a copy of the GP-20 Ultimatum's, and an explosion's sound (and look) comes with its weapon's
 * package (HellForge docs, content.md). The gun's blast is not a round, so nothing loaded it when nobody brought an Ultimatum:
 * its package (read off the Ultimatum's LoadoutPackage record) is loaded and held for the session. */
static void BoomPackage(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static uint64_t pkg; static int last = -1, lines;
    if (!IMP_OVERCHARGE_BOOM || g_boom == 0) return;
    if (pkg == 0)
    {
        const HfLoadoutPackage* lp = hf_record(mod, HF_ENTITY_GP20_ULTIMATUM, HfLoadoutPackage);
        pkg = lp != NULL ? lp->package : 0;
        if (pkg == 0) { if (lines++ < 3) hf->log(mod, "%s: the Ultimatum's package does not read: the blast's sound may be missing", when); return; }
    }
    int state = hf->load_package(mod, pkg);
    if (state != last && lines++ < 8) hf->log(mod, "%s: the Ultimatum's package %016llx (the blast's sound and look): state %d (%s)", when, (unsigned long long)pkg, state,
        state == HF_PACKAGE_RESIDENT ? "in" : state == HF_PACKAGE_LOADING ? "loading" : "refused");
    last = state;
}

/* 0.1.33 (user 12-06: "an arc explosion like the de-escalator where the nail lands"): the dart's impact is a copy of the GL-52
 * De-Escalator's blast; like the Ultimatum's, its look and sound come with its weapon's package, loaded and held for the session */
static void ArcPackage(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static uint64_t pkg; static int last = -1, lines;
    if (!IMP_ARC_IMPACT || g_arcBoom == 0) return;
    if (pkg == 0)
    {
        const HfLoadoutPackage* lp = hf_record(mod, HF_ENTITY_GL52_DEESCALATOR, HfLoadoutPackage);
        pkg = lp != NULL ? lp->package : 0;
        if (pkg == 0) { if (lines++ < 3) hf->log(mod, "%s: the De-Escalator's package does not read: the arc blast's look and sound may be missing", when); return; }
    }
    int state = hf->load_package(mod, pkg);
    if (state != last && lines++ < 8) hf->log(mod, "%s: the De-Escalator's package %016llx (the arc blast's look and sound): state %d (%s)", when, (unsigned long long)pkg, state,
        state == HF_PACKAGE_RESIDENT ? "in" : state == HF_PACKAGE_LOADING ? "loading" : "refused");
    last = state;
}

/* 0.1.33: a row in hex, 32 bytes a line (the stuck-nail study: what the Stim Pistol's dart row has that ours has not) */
static void RowDump(HfMod* mod, const char* what, uintptr_t row, size_t n)
{
    const HfApi* hf = HF_API(mod);
    uint8_t b[272];
    if (row == 0 || n > sizeof b || hf->read(row, b, n) != 0) { hf->log(mod, "probe: %s: its row does not read", what); return; }
    for (size_t o = 0; o < n; o += 32)
    {
        char line[3 * 32 + 1]; size_t k = 0;
        for (size_t i = o; i < o + 32 && i < n; i++) k += (size_t)_snprintf(line + k, sizeof line - k, "%02x ", b[i]);
        line[sizeof line - 1] = 0;
        hf->log(mod, "probe: %s +%03x: %s", what, (unsigned)o, line);
    }
}

/* 0.1.64 (player report 12-26, form J1aBENY: "a purple question mark that can't be picked up"): the pack's model is a patch in the
 * Recoilless Rifle Backpack's package. Until 0.1.63 only this load_package brought it, and HellForge may refuse one (it holds 64 at most,
 * and gives up after 90 s). Now the stratagem's row names that package, so the game itself loads it with the call-in; the request here is
 * the second way in (it has the model ready early), asked until HellForge refuses. look: the pack is on its way or spawning, so the log
 * says whether the model is loaded. */
#define UNIT_TYPE 0xE0A48D0BE9A7453Full         /* the resource type "unit" */
static struct { int state, lines, here, missing, row; } g_pm = {.state = -1, .here = -1};
static void PackModel(HfMod* mod, const char* when, int look)
{
    const HfApi* hf = HF_API(mod);
    if (!IMP_OWN_UNITS || g_pack == 0) return;
    if (g_pm.state != 0)
    {
        int state = hf->load_package(mod, RR_PACK_PACKAGE);
        if (state != g_pm.state && g_pm.lines++ < 8) hf->log(mod, "%s: the pack's package %016llx: state %d (%s)", when, (unsigned long long)RR_PACK_PACKAGE, state,
            state == HF_PACKAGE_RESIDENT ? "in" : state == HF_PACKAGE_LOADING ? "loading" : "HellForge refused it, see the line above; the stratagem brings it on its own");
        g_pm.state = state;
    }
    if (!look) return;
    uintptr_t row = !g_pm.row && hf->stratagem_row != NULL && g_stratagem ? hf->stratagem_row(g_stratagem) : 0; uint64_t pkg = 0; uint32_t item = 0;
    if (row && hf->read(row + 0xA8, &pkg, 8) == 0 && hf->read(row + 0xF8, &item, 4) == 0)
    {
        g_pm.row = 1;
        hf->log(mod, "%s: the stratagem loads package %016llx (the pack's: %s) and item %08x's (the Epoch's, for the gun: %s)", when, (unsigned long long)pkg,
            pkg == RR_PACK_PACKAGE ? "yes" : "NO", item, item == HF_ITEM_PLAS45_EPOCH ? "yes" : "NO");
    }
    HfFn_CanGetResource has = hf_fn_CanGetResource(mod);
    if (has == NULL) return;
    int here = has(UNIT_TYPE, hf->resource_hash("cookie/impaler/pack")) != 0;
    if (!here && g_pm.missing++ < 12) hf->log(mod, "%s: the pack's model is NOT loaded: it would show as a purple question mark (HellForge's answer for its package: %d)", when, g_pm.state);
    else if (here && g_pm.here != 1) hf->log(mod, "%s: the pack's model is loaded", when);
    g_pm.here = here;
}

static int g_flashLevels;   /* 0.1.48: 1 once our charge record's level flashes are written (the shot photos' rail / arc tags hold only then) */
/* The flashes our gun fires with. 0.1.64: written only once the Railgun's package is in (EnsureDart calls this with the dart in place): both
 * are the Railgun's effect or a copy of it, and the stratagem no longer brings that package. Until then the Epoch's own flashes stay. */
static void GunFlashes(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    /* 0.1.18 (user: "polish the particles" / "so build it"): the concept's arc burst at the muzzle = our copy of the RS-422 Railgun's
     * muzzle flash, tinted electric blue-white (hellforge-data.json, in the gun's archive patch so it loads with the gun) */
    HfProjectileWeapon* fxw = hf_record(mod, g_weapon, HfProjectileWeapon);
    const HfProjectileWeapon* epw = hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfProjectileWeapon);
    if (IMP_FX_ARC && fxw != NULL && fxw != epw)
    {
        uint64_t was = fxw->muzzle_flash, arc = hf->resource_hash("cookie/impaler/fx/arc_burst"), first = 0;
        const HfWeaponCharge* in = hf_record(mod, g_weapon, HfWeaponCharge);
        if (in != NULL) memcpy(&first, (const uint8_t*)in + IMP_FX_LEVEL_FX, 8);
        if (first != 0 && first == (IMP_FX_FLASH_SPLIT ? IMP_FX_FLASH_RAIL : arc)) return;   /* written already */
        /* muzzle_flash only has to be non-zero for a charged gun (the fire function, game.dll 0x615214, skips the flash when it is 0) */
        fxw->muzzle_flash = IMP_FX_FLASH_SPLIT ? IMP_FX_FLASH_RAIL : arc;
        hf->log(mod, "fx: muzzle flash %016llx -> %016llx (our arc burst is %016llx)", (unsigned long long)was, (unsigned long long)fxw->muzzle_flash, (unsigned long long)arc);
        /* 0.1.48 (found reading the game's code before the 0.1.47 play): a CHARGED release never fires the record's muzzle_flash.
         * The charge release (game.dll 0x7627B0) picks the level reached (0x762920: the highest whose time the hold has passed)
         * and hands that level's effect to the fire function (0x6128B0, its 7th argument, by way of 0x741DF0); the fire function
         * uses it whenever it is not 0 (0x615229) and muzzle_flash only then. A level is 24 bytes of the WeaponCharge record:
         * +0 seconds, +4 projectile, +8 the effect. So since 0.1.18 every shot fired the Epoch's level effects (8b8a.. / 7102..),
         * never our arc burst, and 0.1.47's writes to muzzle_flash changed nothing. The split is written where the game reads
         * it: level 1 (below full charge) the Railgun's own flash, levels 2 and 3 (full charge on) our arc burst copy. Our own
         * record only (never the Epoch's). */
        HfWeaponCharge* fc = hf_record(mod, g_weapon, HfWeaponCharge);
        const HfWeaponCharge* ec = hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfWeaponCharge);
        if (fc != NULL && (const void*)fc != (const void*)ec && arc != 0)
        {
            _Static_assert(sizeof(HfWeaponCharge) >= 2 * IMP_FX_LEVEL_STEP + IMP_FX_LEVEL_FX + 8, "three charge levels fit the record");
            for (int n = 0; n < 3; n++)
            {
                uint64_t lw = 0, want = IMP_FX_FLASH_SPLIT && n == 0 ? IMP_FX_FLASH_RAIL : arc;
                uint8_t* at = (uint8_t*)fc + n * IMP_FX_LEVEL_STEP + IMP_FX_LEVEL_FX;
                memcpy(&lw, at, 8); memcpy(at, &want, 8);
                hf->log(mod, "fx: charge level %d (+0x%02X) flash %016llx -> %016llx (%s)", n + 1, n * IMP_FX_LEVEL_STEP + IMP_FX_LEVEL_FX, (unsigned long long)lw, (unsigned long long)want,
                    want == arc ? "our arc burst" : "the Railgun's own flash");
            }
            g_flashLevels = 1;
        }
        else hf->log(mod, "fx: the charge levels' flashes are NOT written (our charge record %d, the Epoch's own %d, arc burst %016llx): shots fire the Epoch's level effects",
            fc != NULL, fc != NULL && (const void*)fc == (const void*)ec, (unsigned long long)arc);
    }
}

/* Writes our dart into the gun's records once the Railgun's package is resident. 1 when the records name it. */
static int g_arcStudyPkg = -99;   /* 0.1.55 test: the Arc Thrower's package state (HF_PACKAGE_...), as EnsureDart last asked */
static int EnsureDart(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static int noted;
    if (!g_dataIn || g_weapon == 0 || g_dart == 0) return 0;
    PackModel(mod, when, 0);   /* first: a gun without its pack does not fire at all */
    BoomPackage(mod, when);
    ArcPackage(mod, when);
    if (IMP_ARC_STUDY)
    {
        /* 0.1.55 test: the Arc Thrower's package, for its effects (config.h IMP_ARC_STUDY_FX) */
        static int was = -99, said;
        int st = hf->load_package(mod, IMP_ARC_STUDY_PKG);
        g_arcStudyPkg = st;   /* review 0.1.55: ArcStudy makes nothing before this is resident */
        if (st != was && said++ < 6) hf->log(mod, "arc study: the Arc Thrower's package %016llx: state %d (%s)", (unsigned long long)IMP_ARC_STUDY_PKG, st,
            st == HF_PACKAGE_RESIDENT ? "in" : st == HF_PACKAGE_LOADING ? "loading" : "refused");
        was = st;
    }
    HfWeaponCharge* charge = hf_record(mod, g_weapon, HfWeaponCharge);
    if (charge == NULL) return 0;
    if (charge->level_1_projectile == g_dart && charge->level_2_projectile == DartFull() && charge->level_3_projectile == DartFull())
    {
        InterlockedExchange(&g_dartOk, 1);
        GunFlashes(mod);
        return 1;
    }
    int state = hf->load_package(mod, DART_PACKAGE);
    if (state == HF_PACKAGE_RESIDENT)
    {
        hf->log(mod, "%s: charge levels fired projectiles %u / %u / %u; now our darts %u / %u / %u (the full-charge one lands with the arc blast)", when,
            charge->level_1_projectile, charge->level_2_projectile, charge->level_3_projectile, g_dart, DartFull(), DartFull());
        charge->level_1_projectile = g_dart;
        charge->level_2_projectile = charge->level_3_projectile = DartFull();
        HfProjectileWeapon* gun = hf_record(mod, g_weapon, HfProjectileWeapon);
        if (gun != NULL) gun->projectile = g_dart;
        HfWeaponMagazine* mag = hf_record(mod, g_weapon, HfWeaponMagazine);
        if (mag != NULL) mag->first_projectile = g_dart;
        InterlockedExchange(&g_dartOk, 1);
        GunFlashes(mod);
        return 1;
    }
    if (noted++ < 8) hf->log(mod, "%s: the dart's package is not resident yet (state %d); the gun still fires the Epoch's rounds", when, state);
    return 0;
}

/* 0.1.7: the icons of the gun and the pack lying on the ground / in the pod (first play: they showed the Epoch's and the
 * Recoilless Rifle backpack's; "backpack icon on the ground should have spear icon"). Equipment.drop_icon (0.1.1..0.1.6)
 * was a dead end: neither entity nor its base has an Equipment record. The HUD's pickup marker reads a per-entity marker
 * table first (EXO-K MarkerFix route): the shared icon-session helper hd2_ground_icon.h writes our white silhouettes
 * (images/ground_gun.png, ground_pack.png = icon resources, each a texture + GUI material) into OUR records only, never
 * into a record shared with the Epoch / the Recoilless pack. Re-checked every 2 s from PackTick (the tables are rebuilt
 * per mission). IMP_GROUND_ICONS 0 leaves them stock. */
#include "hd2_ground_icon.h"
static HgiSlot g_groundGun = HGI_SLOT("cookie/impaler/icons/ground_gun", HF_ENTITY_PLAS45_EPOCH);
static HgiSlot g_groundPack = HGI_SLOT("cookie/impaler/icons/ground_pack", HF_ENTITY_RECOILLESS_RIFLE_BACKPACK);
/* 0.1.13 (icon session, 12-03: the HUD weapon panel still showed the Epoch; user picked E2): our own HUD silhouette
 * (images/hud_gun.png = icon resource cookie/impaler/icons/hud_gun) in the gun's OWN encyclopedia record +0x30, the route
 * Optical Arms uses for its weapons (hgi_hud_set refuses a record or text shared with the Epoch). A custom resource in that
 * slot is unproven: read the 'hud icon' lines. IMP_HUD_ICON 0 leaves it stock. The backpack slot does not follow this. */
static HgiSlot g_hudGun = HGI_SLOT("cookie/impaler/icons/hud_gun", HF_ENTITY_PLAS45_EPOCH);
static double g_groundClock;
static void GroundIcons(HfMod* mod)
{
    g_groundGun.next = g_groundPack.next = g_hudGun.next = 0.0;   /* entities (re)loaded: look again at once */
    HF_API(mod)->log(mod, "ground icons: %s (gun %016llx -> %s, pack %016llx -> %s)", IMP_GROUND_ICONS ? "marker route" : "IMP_GROUND_ICONS 0: stock",
        (unsigned long long)g_weapon, g_groundGun.icon, (unsigned long long)g_pack, g_groundPack.icon);
}
static void GroundIconTick(HfMod* mod, float dt)
{
    g_groundClock += dt;
    if (IMP_HUD_ICON) hgi_hud_set(mod, &g_hudGun, g_weapon, g_groundClock);
    if (!IMP_GROUND_ICONS) return;
    hgi_set(mod, &g_groundGun, g_weapon, g_groundClock);
    hgi_set(mod, &g_groundPack, g_pack, g_groundClock);
}

/* 0.1.6 ("particles at the front of gun like the epochs still there, remove"): the Epoch's package holds eight particle
 * effects; nothing but game tables names them, so our weapon's own records are searched for their ids. The four only the
 * Epoch has (its charge glow and discharge) are taken out of OUR records (0 = none); the four it shares with other plasma
 * guns are logged and kept. Every find is logged with its record and offset; IMP_NO_CHARGE_FX 0 only logs. */
static int Rd0(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }
static void ChargeFx(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    static const char* const comps[] = {
    "AbilityWeaponComponentData",
    "AiEnemyComponentData",
    "AiSpawnerComponentData",
    "ArcWeaponComponentData",
    "AttachableComponentData",
    "AvatarComponentData",
    "BeamWeaponComponentData",
    "BehaviorComponentData",
    "BombardmentComponentData",
    "BugholeComponentData",
    "DepositComponentData",
    "DisplacementComponentData",
    "EagleComponentData",
    "EquipmentComponentData",
    "ExplosiveComponentData",
    "GoreComponentData",
    "HealthComponentData",
    "HellpodPayloadComponentData",
    "HellpodRackComponentData",
    "HiveMindComponentData",
    "InventoryComponentData",
    "JumppackComponentData",
    "LoadoutEntryComponentData",
    "LoadoutPackageComponentData",
    "LocomotionComponentData",
    "MeleeWeaponComponentData",
    "MountComponentData",
    "OrbitalAbilityComponentData",
    "ProjectileWeaponComponentData",
    "RechargeComponentData",
    "RotationComponentData",
    "SeekingMissileComponentData",
    "SensorEyeComponentData",
    "ShieldComponentData",
    "SprayWeaponComponentData",
    "SquadTransportComponentData",
    "SquadTransportFormationComponentData",
    "StatusEffectReceiverComponentData",
    "StratagemBlockerComponentData",
    "TagComponentData",
    "ThrowableComponentData",
    "ThrowerComponentData",
    "TurretComponentData",
    "UnitComponentData",
    "VehicleMotionComponentData",
    "WeaponChargeComponentData",
    "WeaponCustomizationComponentData",
    "WeaponDataComponentData",
    "WeaponHeatComponentData",
    "WeaponMagazineComponentData",
    "WeaponReloadComponentData",
    "WeaponRoundsComponentData",
    "WeaponWindUpComponentData",
    "WieldableComponentData"};
    static const uint64_t fx[8] = {0x0A62BAD690BACCF1ull, 0x386423966E9FF9A2ull, 0x5F6C8B4E28F8A7A3ull, 0xFFF0816707863852ull,   /* the Epoch's alone (the first: the "shark" too) */
        0x7102700ADF8BA782ull, 0x8B8AD61A63419B6Full, 0xA424C1FF90103592ull, 0xDA9DD0C6816257F4ull};                       /* shared with other weapons */
    int found = 0, cleared = 0, owned = 0;
    if (hf->component_record == NULL || g_weapon == 0) return;
    for (size_t k = 0; k < sizeof comps / sizeof comps[0]; k++)
    {
        uint32_t stride = 0; uintptr_t at = hf->component_record(comps[k], g_weapon, &stride);
        if (at == 0 || stride < 8 || stride > 16384u) continue;
        owned++;
        for (uint32_t o = 0; o + 8 <= stride; o += 4)
        {
            uint64_t v = 0;
            if (!Rd0(mod, at + o, &v, 8) || v == 0) continue;
            for (int j = 0; j < 8; j++)
            {
                if (v != fx[j]) continue;
                int take = IMP_NO_CHARGE_FX && j < 4; uint64_t zero = 0;
                if (take && hf->write(at + o, &zero, 8) == 0) cleared++; else take = 0;
                found++;
                hf->log(mod, "charge fx: %s +0x%X names particle effect %016llx (%s): %s", comps[k], o, (unsigned long long)v, j < 4 ? "the Epoch's own" : "shared",
                    take ? "taken out" : "left");
            }
        }
    }
    hf->log(mod, "charge fx: %d of our weapon's own records searched, %d particle name(s) found, %d taken out", owned, found, cleared);
}

/* 0.1.2: the Epoch's own sight (first play: "its not our scope?"). The game spawns an optic unit at attach_optic, on top
 * of the sight our model carries: WeaponCustomization.optics_unit when the weapon has no optic attachment, or a default
 * attachment in slot 2. Both are taken off OUR record (own_all); everything is logged first. IMP_STOCK_SIGHT 1 keeps them. */
static void StockSight(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfWeaponCustomization* c = hf_record(mod, g_weapon, HfWeaponCustomization);
    if (c == NULL) { hf->log(mod, "sight: no customization record of its own; the Epoch's sight stays"); return; }
    hf->log(mod, "sight: optic unit %016llx, crosshair %.3f %.3f, magazine unit %016llx / %016llx, muzzle unit %016llx, underbarrel %016llx",
        (unsigned long long)c->optics_unit, (double)c->optics_crosshair[0], (double)c->optics_crosshair[1], (unsigned long long)c->magazine_unit,
        (unsigned long long)c->magazine_secondary_unit, (unsigned long long)c->muzzle_unit, (unsigned long long)c->underbarrel_entity);
    hf->log(mod, "sight: default attachments {slot item}: {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u}",
        c->defaults[0], c->defaults[1], c->defaults[2], c->defaults[3], c->defaults[4], c->defaults[5], c->defaults[6], c->defaults[7], c->defaults[8],
        c->defaults[9], c->defaults[10], c->defaults[11], c->defaults[12], c->defaults[13], c->defaults[14], c->defaults[15], c->defaults[16],
        c->defaults[17], c->defaults[18], c->defaults[19]);
    if (IMP_STOCK_SIGHT) return;
    if (IMP_OWN_OPTIC == 2)
    {
        /* 0.1.4: the optics_unit field drew nothing (third play: "scope isnt in"). The Epoch's optic attachment stays, so the
         * game aims and draws its reticle as on the Epoch; SpawnUnitHook below hands it OUR optic unit (the glass alone)
         * when it spawns the Epoch's for an Impaler. */
        if (IMP_ROD_MAG && c->magazine_unit != 0)
        {
            uint64_t was = c->magazine_unit; c->magazine_unit = hf->resource_hash("cookie/impaler/rod");
            hf->log(mod, "reload: magazine unit %016llx -> %016llx (our rod)", (unsigned long long)was, (unsigned long long)c->magazine_unit);
        }
        hf->log(mod, "sight: the Epoch's optic attachment stays; its unit is swapped for our glass when it spawns on an Impaler");
        return;
    }
    int out = 0, taken = 0;
    for (int k = 0; k < 10; k++)   /* drop slot 2 (optics), keep the order of the rest */
    {
        uint32_t slot = c->defaults[2 * k], item = c->defaults[2 * k + 1];
        if (slot == 2) { taken++; continue; }
        c->defaults[2 * out] = slot; c->defaults[2 * out + 1] = item; out++;
    }
    for (; out < 10; out++) c->defaults[2 * out] = c->defaults[2 * out + 1] = 0;
    for (int k = 0; k < 10; k++) if (c->slots[k] == 2) c->slots[k] = 0;   /* no optic to change in the armory either */
    /* 0.1.3: with no optic at all the aim left our sight (second play: the camera sat inside the gun, no reticle). Our own
     * optic unit: the stock one's reticle glass alone, at attach_optic, which our gun unit lifts into our sight's window.
     * This field is marked unverified in the SDK: IMP_OWN_OPTIC 0 leaves the gun without an optic again. */
    c->optics_unit = IMP_OWN_OPTIC ? hf->resource_hash("cookie/impaler/optic") : 0;
    hf->log(mod, "sight: optic unit now %016llx (our reticle glass)", (unsigned long long)c->optics_unit);
    /* 0.1.3: the reload showed the Epoch's battery (magazine_unit, drawn at attach_mag). Our rod unit takes its place. */
    if (IMP_ROD_MAG && c->magazine_unit != 0)
    {
        uint64_t was = c->magazine_unit; c->magazine_unit = hf->resource_hash("cookie/impaler/rod");
        hf->log(mod, "reload: magazine unit %016llx -> %016llx (our rod)", (unsigned long long)was, (unsigned long long)c->magazine_unit);
    }
    hf->log(mod, "sight: the Epoch's optic is off the Impaler (optic unit cleared, %d default optic attachment(s) taken out); our own sight shows", taken);
}

/* The entity data is in (again after each reload): our records take our numbers. Every record is logged as it was first. */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (g_weapon == 0) return;
    g_dataIn = 1;
    InterlockedExchange(&g_dartOk, 0);

    HfWeaponCharge* c = hf_record(mod, g_weapon, HfWeaponCharge);
    if (c != NULL)
    {
        hf->log(mod, "EPOCH charge: levels %.2f / %.2f / %.2f s, projectiles %u / %u / %u, speed x%.2f..%.2f, damage x%.2f..%.2f, pen x%.2f..%.2f, "
            "auto fire %u, explodes %u, overcharge explosion %u, hold limit %.2f s",
            (double)c->level_1, (double)c->level_2, (double)c->level_3, c->level_1_projectile, c->level_2_projectile, c->level_3_projectile,
            (double)c->minimum_seconds, (double)c->maximum_seconds, (double)c->damage_multiplier_min, (double)c->damage_multiplier_overcharge,
            (double)c->penetration_multiplier_min, (double)c->penetration_multiplier_overcharge, c->auto_fire_at_full, c->explode_at_overcharge,
            c->overcharge_explosion, (double)c->overcharge_limit_seconds);
        if (IMP_CHARGE_MIN_S > 0.0f) c->level_1 = IMP_CHARGE_MIN_S;
        if (IMP_CHARGE_FULL_S > 0.0f) c->level_2 = IMP_CHARGE_FULL_S;
        if (IMP_CHARGE_OVER_S > 0.0f) c->level_3 = IMP_CHARGE_OVER_S;
        c->damage_multiplier_min = IMP_DAMAGE_MULT_MIN;
        c->damage_multiplier_overcharge = IMP_DAMAGE_MULT_FULL;
        if (IMP_PEN_MULT_MIN > 0.0f) c->penetration_multiplier_min = IMP_PEN_MULT_MIN;
        if (IMP_PEN_MULT_FULL > 0.0f) c->penetration_multiplier_overcharge = IMP_PEN_MULT_FULL;
        /* 0.1.5 (fourth play: "charging is too short and gun explodes prematurely after 1st stage"): with this flag on, the gun
         * blew up the moment level 3 was reached (2.6 s, 0.1 s after level 2). The Epoch has it off and still blows up when
         * held past its hold limit: that limit is ours to set, and the flag is the Epoch's again unless IMP_BOOM_AT_LEVEL3. */
        if (IMP_BOOM_AT_LEVEL3) c->explode_at_overcharge = 1;
        if (IMP_CHARGE_LIMIT_S > 0.0f) c->overcharge_limit_seconds = IMP_CHARGE_LIMIT_S;
        {
            /* what the record holds beside the fields we know: the Epoch's charge particles and sounds are named somewhere
             * here ("particles at the front of gun like the epochs still there, remove"); read for the next build */
            const uint64_t* w = (const uint64_t*)(const void*)c;
            hf->log(mod, "charge record words: +08 %016llx %016llx | +20 %016llx %016llx | +38 %016llx %016llx", (unsigned long long)w[1], (unsigned long long)w[2],
                (unsigned long long)w[4], (unsigned long long)w[5], (unsigned long long)w[7], (unsigned long long)w[8]);
            hf->log(mod, "charge record words: +68 %016llx %016llx %016llx %016llx %016llx | +90 %016llx %016llx %016llx %016llx %016llx", (unsigned long long)w[13],
                (unsigned long long)w[14], (unsigned long long)w[15], (unsigned long long)w[16], (unsigned long long)w[17], (unsigned long long)w[18],
                (unsigned long long)w[19], (unsigned long long)w[20], (unsigned long long)w[21], (unsigned long long)w[22]);
        }
        hf->log(mod, "charge now: stages at %.2f / %.2f / %.2f s, blows up when held %.2f s, damage x%.2f..%.2f, explode-at-level-3 flag %u", (double)c->level_1,
            (double)c->level_2, (double)c->level_3, (double)c->overcharge_limit_seconds, (double)c->damage_multiplier_min, (double)c->damage_multiplier_overcharge,
            c->explode_at_overcharge);
        if (IMP_OVERCHARGE_BOOM && g_boom != 0) c->overcharge_explosion = g_boom;
    }
    else hf->log(mod, "no charge record of its own: the charge stays the Epoch's and the dart is never set");

    HfWeaponMagazine* mag = hf_record(mod, g_weapon, HfWeaponMagazine);
    if (mag != NULL)
    {
        hf->log(mod, "EPOCH magazine: type %u, first projectile %u, capacity %u, spare %u, from supply %u, max %u", mag->magazine_type,
            mag->first_projectile, mag->capacity, mag->starting_magazines, mag->magazines_from_supply, mag->max_magazines);
        mag->capacity = 1;           /* one rod in the gun */
        if (IMP_GAME_FEED)
        {
            mag->starting_magazines = 0; /* the spares are in the pack */
            mag->magazines_from_supply = 0;
            mag->max_magazines = 0;
        }
        else
        {
            /* 0.1.1: the Recoilless Rifle backpack's feed did not reach the Epoch copy (first play, 2026-12-01: the loaded
             * rod fired, no reload). The spare rods are the gun's own magazines; ReloadGate below lets them in only while
             * the Impaler pack is worn, so the rods are "in the pack" all the same. */
            mag->starting_magazines = IMP_HUD_ONE ? 1 : IMP_PACK_START;
            mag->magazines_from_supply = IMP_HUD_ONE ? 1 : IMP_PACK_RESUPPLY;
            /* 0.1.10: one mag on the HUD, the rods are counted in the pack. 0.1.18: record max 0 (HUD TEST 2 and 4 in 0.1.17,
             * user: "make the hud good on the ammo side"); the live spare magazine is still written 1 / 0 below */
            mag->max_magazines = IMP_HUD_ONE ? 0 : IMP_PACK_RODS;
        }
    }
    else hf->log(mod, "no magazine record of its own: the gun keeps the Epoch's canisters");

    /* 0.1.10 (user: "it also mimics the epoch sound instead of our ready made sound"): our gun's own records lose the
     * Epoch's sound events (never the Epoch's records: these are the copies of our entity); our WAVs play instead
     * (imp_sound.h). The firing events are known fields. The charge hum is not a known field: the charge record's
     * unnamed words that hold a name (not a number) are logged, and with IMP_MUTE_CHARGE_GUESS zeroed. */
    if (IMP_OWN_SOUNDS && IMP_MUTE_EPOCH_SOUNDS)
    {
        HfProjectileWeapon* pw = hf_record(mod, g_weapon, HfProjectileWeapon);
        if (pw != NULL)
        {
            hf->log(mod, "sounds: the Epoch's firing events on our gun: loop start %08x, loop stop %08x, single %08x, +0x108 %08x, mode4 %08x, mode7 %08x: all zeroed",
                pw->fire_loop_start_audio_event, pw->fire_loop_stop_audio_event, pw->fire_single_audio_event, pw->audio_event_108,
                pw->fire_single_audio_event_mode4, pw->fire_single_audio_event_mode7);
            pw->fire_loop_start_audio_event = pw->fire_loop_stop_audio_event = pw->fire_single_audio_event = pw->audio_event_108 = 0;
            pw->fire_single_audio_event_mode4 = pw->fire_single_audio_event_mode7 = 0;
            pw->silenced_fire_loop_start_audio_event = pw->silenced_fire_loop_stop_audio_event = pw->silenced_fire_single_audio_event = 0;
        }
        HfWeaponCharge* wc = hf_record(mod, g_weapon, HfWeaponCharge);
        if (wc != NULL)
        {
            uint32_t w[54]; memcpy(w, wc, sizeof w); int zeroed = 0;
            for (int k = 0; k < 54; k += 9)
                hf->log(mod, "sounds: our charge record +0x%02x: %08x %08x %08x %08x %08x %08x %08x %08x %08x", k * 4, w[k], w[k + 1], w[k + 2], w[k + 3], w[k + 4], w[k + 5], w[k + 6], w[k + 7], w[k + 8]);
            for (int k = 0; k < IMP_CHARGE_MUTE_N; k++)            /* 0.1.67: by place (imp_logic.h), no longer by what the word looks like */
            {
                int off = kImpChargeMute[k]; uint32_t z = 0;
                if (w[off / 4] == 0) continue;
                hf->log(mod, "sounds: charge record +0x%02x = %08x%s", off, w[off / 4], IMP_MUTE_CHARGE_GUESS ? ": zeroed" : "");
                if (IMP_MUTE_CHARGE_GUESS) { memcpy((uint8_t*)wc + off, &z, 4); zeroed++; }
            }
            hf->log(mod, "sounds: %d charge record word(s) zeroed", zeroed);
        }
    }

    /* 0.1.13 (user: "3rd person crosshair should be the railguns scope"): our gun takes the RS-422 Railgun's crosshair type, on OUR
     * WeaponData record only (the Railgun's and the Epoch's stay as they are). The field is marked unverified in the SDK and acts on
     * respawn; the Railgun's, the Epoch's and ours (and the optics' crosshair numbers) are logged so the play shows what it is. */
    {
        HfWeaponData* wd = hf_record(mod, g_weapon, HfWeaponData);
        const HfWeaponData* rd = hf_record(mod, HF_ENTITY_RS422_RAILGUN, HfWeaponData);
        const HfWeaponData* ed = hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfWeaponData);
        const HfWeaponCustomization* rc = hf_record(mod, HF_ENTITY_RS422_RAILGUN, HfWeaponCustomization);
        const HfWeaponCustomization* oc = hf_record(mod, g_weapon, HfWeaponCustomization);
        hf->log(mod, "crosshair: Railgun type %d, Epoch type %d, ours %d; optics crosshair Railgun %.3f %.3f, ours %.3f %.3f",
            rd ? (int)rd->crosshair_type : -1, ed ? (int)ed->crosshair_type : -1, wd ? (int)wd->crosshair_type : -1,
            rc ? (double)rc->optics_crosshair[0] : -1.0, rc ? (double)rc->optics_crosshair[1] : -1.0,
            oc ? (double)oc->optics_crosshair[0] : -1.0, oc ? (double)oc->optics_crosshair[1] : -1.0);
        if (IMP_RAILGUN_CROSSHAIR && wd != NULL && rd != NULL && wd != rd && wd != ed)
        {
            wd->crosshair_type = rd->crosshair_type;
            hf->log(mod, "crosshair: ours now %u (the Railgun's)", wd->crosshair_type);
        }
        /* 0.1.17 OVERLOAD (user: "separate firing option where it just overloads the backpack and explodes, ~1 second hold, different
         * sound, meant for extreme needs" + "the normal firing key, just that it doesnt shoot any bullet and just explodes"): a second
         * fire mode in the weapon menu. IMP_OVERLOAD_MODES 1: the Railgun's own two modes (its Safe / Unsafe; Unsafe = overload) when it
         * has two; else (or 2) the Epoch's first mode + a second one (auto, or semi when the first is auto). Values: 1 auto, 2 semi,
         * 3 burst (Optical Arms' specs). WeaponData acts on respawn: written here, before any gun spawns. */
        if (IMP_OVERLOAD && wd != NULL && wd != rd && wd != ed)
        {
            hf->log(mod, "overload: fire modes: Railgun %u %u %u (functions %u %u), Epoch %u %u %u (functions %u %u), ours %u %u %u",
                rd ? rd->fire_modes[0] : 99u, rd ? rd->fire_modes[1] : 99u, rd ? rd->fire_modes[2] : 99u, rd ? rd->weapon_function_left : 99u, rd ? rd->weapon_function_right : 99u,
                ed ? ed->fire_modes[0] : 99u, ed ? ed->fire_modes[1] : 99u, ed ? ed->fire_modes[2] : 99u, ed ? ed->weapon_function_left : 99u, ed ? ed->weapon_function_right : 99u,
                wd->fire_modes[0], wd->fire_modes[1], wd->fire_modes[2]);
            if (IMP_OVERLOAD_MODES == 0)
            {
                /* 0.1.18: 0.1.17's Railgun modes (5 6) broke the Epoch charge (mode 5: the first shot left by itself at 1.5 s, full-charge
                 * holds ended with no shot, user: "holding down shooting freezes, bullet disappears") and the menu showed no second mode */
                hf->log(mod, "overload: fire modes left as the Epoch's (%u %u %u); the overload fire mode is off", wd->fire_modes[0], wd->fire_modes[1], wd->fire_modes[2]);
            }
            else if (IMP_OVERLOAD_MODES == 1 && rd != NULL && rd->fire_modes[0] != 0u && rd->fire_modes[1] != 0u && rd->fire_modes[0] != rd->fire_modes[1])
            {
                wd->fire_modes[0] = rd->fire_modes[0]; wd->fire_modes[1] = rd->fire_modes[1]; wd->fire_modes[2] = 0u;
                g_overMode = rd->fire_modes[1];
            }
            else
            {
                if (wd->fire_modes[0] == 0u) wd->fire_modes[0] = 2u;
                if (wd->fire_modes[1] == 0u || wd->fire_modes[1] == wd->fire_modes[0]) wd->fire_modes[1] = wd->fire_modes[0] == 1u ? 2u : 1u;
                wd->fire_modes[2] = 0u; g_overMode = wd->fire_modes[1];
            }
            /* 0.1.18 (0.1.17's fire mode broke the charge and never showed): OVERLOAD is the reload menu's second round instead, the
             * Lightning Pacifier way: WeaponData function 8 (programmable ammo) + ProjectileWeapon's function projectile = our overload round */
            HfProjectileWeapon* pw = hf_record(mod, g_weapon, HfProjectileWeapon);
            if (IMP_OVERLOAD_AMMO && g_overRound != 0 && pw != NULL && wd->weapon_function_left == 0u)
            {
                wd->weapon_function_left = 8u; pw->weapon_function_projectile_type = g_overRound;
                hf->log(mod, "overload: the reload menu's ammo switch: STANDARD dart / OVERLOAD round %u (weapon function 8); pick OVERLOAD, hold fire %.1f s and the pack blows",
                    g_overRound, (double)IMP_OVERLOAD_S);
            }
            else if (IMP_OVERLOAD_AMMO) hf->log(mod, "overload: NO ammo switch (round %u, record %d, left function %u already in use?)", g_overRound, pw != NULL, wd->weapon_function_left);
            if (IMP_OVERLOAD_MODES != 0) hf->log(mod, "overload: ours now %u %u %u; mode %u = OVERLOAD (switch in the weapon menu: hold fire %.1f s and the pack blows, no dart)",
                wd->fire_modes[0], wd->fire_modes[1], wd->fire_modes[2], g_overMode, (double)IMP_OVERLOAD_S);
        }
    }

    /* the reload: mirror how the Recoilless Rifle (a gun that reloads from its backpack) has its record set */
    /* 0.1.11 (0.1.10 played: the HUD "still shows 1x1 on the ammo"; the Maxigun shows only its mag, full or red): how the
     * backpack-fed guns are set up, read only, so ours can copy what makes the HUD drop the count */
    {
        /* 0.1.17 (user: "check the maxigun and the grenade launcher for what does and fix it properly"): + the GL-28 */
        static const struct { const char* name; uint64_t e; } refs[] = {{"Maxigun", HF_ENTITY_M1000_MAXIGUN}, {"AC-8", HF_ENTITY_AC8_AUTOCANNON},
            {"Recoilless", HF_ENTITY_GR8_RECOILLESS_RIFLE}, {"Epoch", HF_ENTITY_PLAS45_EPOCH}, {"GL-28", HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER}, {"ours", 0}};
        for (int k = 0; k < 6; k++)
        {
            uint64_t e = refs[k].e ? refs[k].e : g_weapon;
            const HfWeaponMagazine* m = hf_record(mod, e, HfWeaponMagazine);
            const HfWeaponRounds* r = hf_record(mod, e, HfWeaponRounds);
            const HfWeaponReload* l = hf_record(mod, e, HfWeaponReload);
            if (m != NULL) hf->log(mod, "HUD study: %s magazine: type %u, capacity %u, start %u, supply %u, max %u, threshold %u, chambered %u", refs[k].name,
                m->magazine_type, m->capacity, m->starting_magazines, m->magazines_from_supply, m->max_magazines, m->reload_threshold, m->chambered);
            else hf->log(mod, "HUD study: %s has no magazine record", refs[k].name);
            if (r != NULL) hf->log(mod, "HUD study: %s rounds: feed %.0f / %.0f, spare %u, supply %u, start %u, per reload %u", refs[k].name, (double)r->feed_capacity_1,
                (double)r->feed_capacity_2, r->spare_rounds, r->rounds_from_supply, r->starting_rounds, r->rounds_per_reload);
            else hf->log(mod, "HUD study: %s has no rounds record", refs[k].name);
            if (l != NULL)
            {
                uint32_t w[20]; memcpy(w, l, sizeof w);
                hf->log(mod, "HUD study: %s reload: shared deposit %u; words %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x | %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x", refs[k].name,
                    l->has_shared_deposit, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19]);
            }
        }
        const HfDeposit* md = hf_record(mod, HF_ENTITY_MAXIGUN_BACKPACK, HfDeposit);
        if (md != NULL) hf->log(mod, "HUD study: Maxigun backpack deposit: capacity %u, start %d, refill %u, feeds %016llx", md->capacity, md->start_amount, md->refill_amount,
            (unsigned long long)md->assisted_reload_weapon);
        /* 0.1.17 (user: "polish the particles and get them ready to implement": the accepted arc burst + molten spray): the particle
         * effects these weapons fire with, read only, to build ours from (our gun's muzzle_flash, our dart's spawn / flight effects) */
        static const struct { const char* name; uint64_t e; } fx[] = {{"Railgun", HF_ENTITY_RS422_RAILGUN}, {"Epoch", HF_ENTITY_PLAS45_EPOCH},
            {"Arc Thrower", HF_ENTITY_ARC3_ARC_THROWER}, {"Blitzer", HF_ENTITY_ARC12_BLITZER}, {"Quasar", HF_ENTITY_LAS99_QUASAR_CANNON},
            {"Laser Cannon", HF_ENTITY_LAS98_LASER_CANNON}, {"Eruptor", HF_ENTITY_R36_ERUPTOR}, {"Purifier", HF_ENTITY_PLAS101_PURIFIER},
            {"Spear", HF_ENTITY_FAF14_SPEAR}, {"Recoilless", HF_ENTITY_GR8_RECOILLESS_RIFLE}, {"ours", 0}};
        for (int k = 0; k < (int)(sizeof fx / sizeof fx[0]); k++)
        {
            const HfProjectileWeapon* d = hf_record(mod, fx[k].e ? fx[k].e : g_weapon, HfProjectileWeapon);
            if (d != NULL) hf->log(mod, "FX study: %s projectile %u, muzzle flash %016llx, shockwave %u, ejection %016llx, casing %016llx", fx[k].name, d->projectile,
                (unsigned long long)d->muzzle_flash, d->shockwave_type, (unsigned long long)d->ejection_effect, (unsigned long long)d->casing_effect);
            else hf->log(mod, "FX study: %s has no projectile weapon record", fx[k].name);
        }
    }
    HfWeaponReload* reload = hf_record(mod, g_weapon, HfWeaponReload);
    const HfWeaponReload* rr = hf_record(mod, HF_ENTITY_GR8_RECOILLESS_RIFLE, HfWeaponReload);
    if (reload != NULL)
    {
        hf->log(mod, "EPOCH reload: shared deposit %u, ability %u, duration %.2f; Recoilless Rifle: shared deposit %d", reload->has_shared_deposit,
            reload->ability, (double)reload->duration, rr != NULL ? (int)rr->has_shared_deposit : -1);
        if (rr != NULL) reload->has_shared_deposit = rr->has_shared_deposit;
    }

    if (g_pack != 0)
    {
        HfDeposit* rods = hf_record(mod, g_pack, HfDeposit);
        if (rods != NULL)
        {
            hf->log(mod, "RR pack deposit: capacity %u, start %d, refill %u, feeds %016llx", rods->capacity, rods->start_amount, rods->refill_amount,
                (unsigned long long)rods->assisted_reload_weapon);
            rods->capacity = IMP_PACK_RODS;
            rods->start_amount = IMP_GAME_FEED || IMP_PACK_MIRROR ? IMP_PACK_START : 0;   /* 0.1.1: the rods are counted on the gun */
            rods->refill_amount = IMP_GAME_FEED ? IMP_PACK_RESUPPLY : 0;
            rods->assisted_reload_weapon = g_weapon;                  /* never the Recoilless Rifle */
        }
        else hf->log(mod, "the pack has no deposit record of its own: it stays the Recoilless Rifle's and does not feed the gun");
    }
    if (g_rack != 0)
    {
        HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack);
        if (rack != NULL)
        {
            uint64_t was0 = rack->slot0_item, was1 = rack->slot1_item;
            rack->slot0_item = g_weapon;
            if (g_pack != 0) rack->slot1_item = g_pack;
            hf->log(mod, "rack: slot 0 %016llx -> %016llx, slot 1 %016llx -> %016llx", (unsigned long long)was0,
                (unsigned long long)rack->slot0_item, (unsigned long long)was1, (unsigned long long)rack->slot1_item);
        }
        else hf->log(mod, "the rack has no record of its own: it would deliver the Recoilless Rifle");
    }
    GroundIcons(mod);
    StockSight(mod);
    ChargeFx(mod);
    EnsureDart(mod, "entities ready");
}

/* 0.1.38 (12-07 play: "Spear itself doesnt stick into the ground or into the enemy i shoot"): no named field makes a round
 * stick, so it is in the projectile row's unknown bytes. The S-11 Speargun's harpoon (row 125) sticks and gasses later; the
 * P-11 Stim Pistol's dart (row 318) too. Their rows are read by TYPE (0.1.33's probe went through the weapon records, which had
 * not loaded: "no projectile row"). The words where they differ from ours are logged once; the stick test (Page Down) lays
 * one of theirs' unknown words over both our darts (mode 1 the Speargun's, 2 the Stim Pistol's, 0 ours). Word pairs that
 * look like resource hashes are never copied (a hash of a package not loaded could crash the game). */
static int g_stickMode = IMP_STICK_START;
static uint8_t g_stickOrig[2][sizeof(HfProjectileSettings)], g_stickLast[2][sizeof(HfProjectileSettings)]; static uint32_t g_stickOrigType[2]; static int g_stickHasLast[2];
static ULONGLONG g_stickShotAt;
static int g_stickFlash, g_stickNo;   /* 0.1.47: the photographed shot's flash (1 arc burst, 0 the Railgun's own, -1 not known) and its number */
static const struct { uint16_t at, n; } kUnknown[] = {{0x04, 24}, {0x30, 4}, {0x44, 4}, {0x50, 32}, {0x78, 24}, {0x94, 8}, {0xA4, 12}, {0xBC, 84}};
static int StickPlain(uint32_t x)   /* a small number or an ordinary float, not half a hash */
{
    if (x < 0x100000u) return 1;
    float f; memcpy(&f, &x, 4); f = fabsf(f);
    return f >= 1e-6f && f <= 1e7f;
}
static int StickHashy(const uint8_t* row, unsigned at)   /* the 8-byte slot holding word `at` looks like a resource hash */
{
    unsigned s = at & ~7u, nz = 0; uint32_t lo, hi;
    for (unsigned i = 0; i < 8; i++) nz += row[s + i] != 0;
    memcpy(&lo, row + s, 4); memcpy(&hi, row + s + 4, 4);
    if (hi >= 1u && hi <= 0x7FFFu && lo >= 0x100000u) return 1;   /* 0.1.39: looks like a user-space pointer: never copied */
    return nz >= 7 && !(StickPlain(lo) && StickPlain(hi));
}
/* 0.1.39 (0.1.38 played: "stick: the reference row 125 is not readable"): projectile_row only returns rows MODS added. The
 * game reads a list of row POINTERS by type; HellForge moved it into a block of its own (its source, native/mod-loader/
 * projectiles.c): (351 + 64) 8-byte slots, then the added rows, 272 bytes each, type 351 first. So the block starts at
 * our row - 3320 - (our type - 351) x 272. Taken only when the block's slots for BOTH our types point back at our rows;
 * the vanilla row is then the block's slot for its type, taken only when its first word reads back as that type.
 * get_live's velocity is logged beside it, once per type, as a second witness. */
#define STICK_VANILLA 351u
/* 0.1.41 (0.1.40 played: "slot 359 -> 0": the installed HellForge sizes its block otherwise than the source read): the block
 * is tried for several room sizes, taken only where its slots for our types point back at our rows; failing that, the
 * game's own list (game.dll + 0x37C7670, build 25480438), still filled from the first load. Every vanilla row is taken only
 * when its first word reads back as its type. Reads only. */
static uintptr_t StickBlock(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    static const uint32_t room[] = {64u, 32u, 128u, 16u, 256u, 48u, 96u, 0u};
    uintptr_t a = g_dart >= STICK_VANILLA ? hf->projectile_row(g_dart) : 0, b = g_dartFull >= STICK_VANILLA && g_dartFull != g_dart ? hf->projectile_row(g_dartFull) : 0;
    if (a == 0) return 0;
    for (size_t k = 0; k < sizeof room / sizeof room[0]; k++)
    {
        uintptr_t block = a - (uintptr_t)(STICK_VANILLA + room[k]) * 8u - (uintptr_t)(g_dart - STICK_VANILLA) * sizeof(HfProjectileSettings), pa = 0, pb = 0;
        if (hf->read(block + (uintptr_t)g_dart * 8u, &pa, 8) != 0 || pa != a) continue;
        if (b != 0 && (hf->read(block + (uintptr_t)g_dartFull * 8u, &pb, 8) != 0 || pb != b)) continue;
        return block;
    }
    return 0;
}
static uintptr_t StickRowAt(HfMod* mod, uint32_t type)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t r = hf->projectile_row(type);
    if (r != 0) return r;
    static int bad; static const char* how;
    if (type == 0 || type >= STICK_VANILLA) return 0;
    uintptr_t block = StickBlock(mod), c = 0; uint32_t t = 0;
    if (block != 0 && hf->read(block + (uintptr_t)type * 8u, &c, 8) == 0 && c != 0 && hf->read(c, &t, 4) == 0 && t == type) how = "HellForge's moved list";
    else
    {
        HMODULE game = GetModuleHandleA("game.dll");
        c = 0; t = 0;
        if (game == NULL || hf->read((uintptr_t)game + 0x37C7670u + (uintptr_t)type * 8u, &c, 8) != 0 || c == 0 || hf->read(c, &t, 4) != 0 || t != type)
        {
            if (bad++ < 4) hf->log(mod, "stick: vanilla row %u not found (HellForge's list %s; the game's own slot -> %p reads type %u)", type, block ? "found but its slot is wrong" : "not found", (void*)c, t);
            return 0;
        }
        how = "the game's own list";
    }
    static uint32_t told[4];
    int seen = 0;
    for (int i = 0; i < 4; i++) if (told[i] == type) seen = 1;
    if (!seen)
    {
        for (int i = 0; i < 4; i++) if (told[i] == 0) { told[i] = type; break; }
        float v = 0.0f; hf->read(c + offsetof(HfProjectileSettings, velocity), &v, 4);
        HfField fv = HF_FIELD(ProjectileSettings, velocity); HfLiveValue lv; memset(&lv, 0, sizeof lv);
        int got = hf->size >= offsetof(HfApi, get_live) + sizeof(void*) && hf->get_live ? hf->get_live(mod, (HfRef)type, &fv, &lv) : 0;
        hf->log(mod, "stick: vanilla row %u found through %s: velocity %.1f m/s; the API reads %.1f%s", type, how, (double)v,
            got ? lv.now.number : 0.0, got ? "" : " (nothing: get_live refused)");
    }
    return c;
}
static int StickRef(HfMod* mod, uint32_t type, uint8_t* out)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t r = StickRowAt(mod, type);
    if (r == 0 || hf->read(r, out, sizeof(HfProjectileSettings)) != 0) return 0;
    uint32_t t; memcpy(&t, out, 4); return t == type;
}
/* capture 1: our rows as they are now (after ProjectilesReady's own writes) become "ours"; then the mode is laid over them */
static void StickApply(HfMod* mod, int capture, const char* why)
{
    const HfApi* hf = HF_API(mod);
    if (!IMP_STICK_TEST) return;
    uint8_t ref[sizeof(HfProjectileSettings)];
    uint32_t refType = g_stickMode == 1 ? IMP_STICK_SPEARGUN_ROW : IMP_STICK_STIM_ROW;
    int haveRef = g_stickMode != 0 && StickRef(mod, refType, ref);
    for (int k = 0; k < 2; k++)
    {
        uint32_t type = k == 0 ? g_dart : g_dartFull;
        if (type == 0 || (k == 1 && type == g_dart)) continue;
        HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(type);
        if (p == NULL || p->type != type) { hf->log(mod, "stick: our row %u is not readable", type); continue; }
        if (g_stickOrigType[k] != type) { memcpy(g_stickOrig[k], p, sizeof g_stickOrig[k]); g_stickOrigType[k] = type; g_stickHasLast[k] = 0; }
        else if (capture)
        {
            /* review 0.1.38: a reload may leave our last write in the row; a word still holding what we wrote keeps the old
             * "ours", any other word (reset or rewritten by ProjectilesReady) becomes the new "ours" */
            const uint8_t* now = (const uint8_t*)p;
            for (unsigned at = 4; at < sizeof g_stickOrig[k]; at += 4)
                if (!(g_stickHasLast[k] && memcmp(now + at, g_stickLast[k] + at, 4) == 0)) memcpy(g_stickOrig[k] + at, now + at, 4);
        }
        uint8_t row[sizeof(HfProjectileSettings)]; memcpy(row, g_stickOrig[k], sizeof row);
        int copied = 0, skipped = 0;
        if (haveRef)
            for (size_t u = 0; u < sizeof kUnknown / sizeof kUnknown[0]; u++)
                for (unsigned at = kUnknown[u].at; at < (unsigned)kUnknown[u].at + kUnknown[u].n; at += 4)
                {
                    if (memcmp(row + at, ref + at, 4) == 0) continue;
                    if (StickHashy(ref, at) || StickHashy(row, at)) { skipped++; continue; }
                    memcpy(row + at, ref + at, 4); copied++;
                }
        float life; memcpy(&life, row + offsetof(HfProjectileSettings, lifetime), 4);
        if (haveRef)
        {
            /* a stuck round lives out its lifetime where it sits: at least the reference's, at most IMP_STICK_LIFE_MAX */
            float rl; memcpy(&rl, ref + offsetof(HfProjectileSettings, lifetime), 4);
            if (rl > IMP_STICK_LIFE_MAX) rl = IMP_STICK_LIFE_MAX;   /* the cap holds the reference down, never ours */
            if (rl > life) life = rl;
            memcpy(row + offsetof(HfProjectileSettings, lifetime), &life, 4);
        }
        memcpy((uint8_t*)p + 4, row + 4, sizeof row - 4);   /* the type word stays */
        memcpy(g_stickLast[k], row, sizeof row); g_stickHasLast[k] = 1;
        hf->log(mod, "stick: mode %d (%s) on dart %u (%s): %d word(s) copied, %d hash-like skipped, lifetime %.2f s",
            g_stickMode, g_stickMode == 1 ? "the Speargun's" : g_stickMode == 2 ? "the Stim Pistol's" : "ours", type, why, copied, skipped, (double)life);
    }
    if (g_stickMode != 0 && !haveRef) hf->log(mod, "stick: the reference row %u is not readable: our darts left as they are", refType);
}
/* once: the reference rows' named fields, and every unknown word where ours / the Speargun's / the Stim Pistol's differ */
static void StickStudy(HfMod* mod)
{
    static int done;
    const HfApi* hf = HF_API(mod);
    if (done || !IMP_STICK_TEST) return;
    uint8_t a[sizeof(HfProjectileSettings)], b[sizeof(HfProjectileSettings)], o[sizeof(HfProjectileSettings)];
    int ha = StickRef(mod, IMP_STICK_SPEARGUN_ROW, a), hb = StickRef(mod, IMP_STICK_STIM_ROW, b), ho = StickRef(mod, DartFull(), o);
    if (!ho || (!ha && !hb)) { hf->log(mod, "stick study: rows not readable yet (ours %d, Speargun %d, Stim %d)", ho, ha, hb); return; }
    done = 1;
    const uint8_t* rows[3] = {o, a, b}; const char* names[3] = {"ours", "Speargun", "Stim Pistol"}; const int have[3] = {1, ha, hb};
    for (int i = 0; i < 3; i++)
    {
        if (!have[i]) { hf->log(mod, "stick study: %s: not readable", names[i]); continue; }
        const HfProjectileSettings* r = (const HfProjectileSettings*)rows[i];
        hf->log(mod, "stick study: %s row %u: %.0f m/s, mass %.2f, drag %.3f, gravity %.2f, lifetime %.2f s (+-%.2f), damage %u, slowdown %.2f, impact %u, expiry %u, arming %.2f m, ricochets %u (%.0f deg, %.0f m/s), effects %016llx / %016llx",
            names[i], r->type, (double)r->velocity, (double)r->mass, (double)r->drag, (double)r->gravity, (double)r->lifetime, (double)r->lifetime_variance, r->damage,
            (double)r->penetration_slowdown, r->impact_explosion, r->expiry_explosion, (double)r->arming_distance, r->ricochets, (double)r->ricochet_angle,
            (double)r->ricochet_min_speed, (unsigned long long)r->spawn_effect, (unsigned long long)r->flight_effect);
    }
    int lines = 0;
    for (size_t u = 0; u < sizeof kUnknown / sizeof kUnknown[0]; u++)
        for (unsigned at = kUnknown[u].at; at < (unsigned)kUnknown[u].at + kUnknown[u].n && lines < 80; at += 4)
        {
            uint32_t w[3] = {0, 0, 0}; float f[3];
            for (int i = 0; i < 3; i++) if (have[i]) { memcpy(&w[i], rows[i] + at, 4); memcpy(&f[i], &w[i], 4); }
            if ((!ha || w[1] == w[0]) && (!hb || w[2] == w[0])) continue;
            lines++;
            hf->log(mod, "stick study +0x%02x: ours %08x (%g)  Speargun %08x (%g)%s  Stim %08x (%g)%s", at, w[0], (double)f[0], w[1], (double)f[1],
                ha && StickHashy(a, at) ? " hash?" : "", w[2], (double)f[2], hb && StickHashy(b, at) ? " hash?" : "");
        }
    hf->log(mod, "stick study: %d unknown word(s) differ", lines);
}

/* Our rows (again after each reload): the dart's damage and burn. */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_dart);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (p == NULL || d == NULL || p->type != g_dart || d->id != g_damage)
    {
        hf->log(mod, "the dart's rows are not readable (projectile %u, damage %u)", g_dart, g_damage);
        return;
    }
    hf->log(mod, "RAILGUN round row: %d / %d durable, AP %u/%u/%u/%u, demolition %u, stagger %u, push %u, status [%u %.2f] [%u %.2f] [%u %.2f] [%u %.2f]",
        d->standard_damage, d->durable_damage, d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3],
        (unsigned)d->demolition, (unsigned)d->stagger, (unsigned)d->push_force, d->status_1_type, (double)d->status_1_strength, d->status_2_type,
        (double)d->status_2_strength, d->status_3_type, (double)d->status_3_strength, d->status_4_type, (double)d->status_4_strength);
    d->standard_damage = IMP_DAMAGE;
    d->durable_damage = IMP_DURABLE;
    if (IMP_AP > 0) for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = IMP_AP;
    if (IMP_DEMOLITION > 0) d->demolition = IMP_DEMOLITION;
    if (IMP_STAGGER > 0) d->stagger = IMP_STAGGER;
    if (IMP_PUSH > 0) d->push_force = IMP_PUSH;
    if (IMP_FIRE_STRENGTH > 0.0f)
    {
        if (d->status_1_type == 0 || d->status_1_type == IMP_FIRE_STATUS) { d->status_1_type = IMP_FIRE_STATUS; d->status_1_strength = IMP_FIRE_STRENGTH; }
        else if (d->status_2_type == 0 || d->status_2_type == IMP_FIRE_STATUS) { d->status_2_type = IMP_FIRE_STATUS; d->status_2_strength = IMP_FIRE_STRENGTH; }
        else if (d->status_3_type == 0 || d->status_3_type == IMP_FIRE_STATUS) { d->status_3_type = IMP_FIRE_STATUS; d->status_3_strength = IMP_FIRE_STRENGTH; }
        else if (d->status_4_type == 0 || d->status_4_type == IMP_FIRE_STATUS) { d->status_4_type = IMP_FIRE_STATUS; d->status_4_strength = IMP_FIRE_STRENGTH; }
        else hf->log(mod, "no free status slot on the dart's damage row: no burn");
    }
    hf->log(mod, "dart %u: %d / %d durable at full charge, AP %u, %.0f m/s; damage id %u; overcharge blast %u", g_dart, d->standard_damage,
        d->durable_damage, d->armor_penetration[0], (double)p->velocity, g_damage, g_boom);
    for (int k = 0; k < 2; k++)
    {   /* 0.1.67: what a round itself sounds like to someone it passes (row +0xC8 crack, ricochet, flight start / stop): only looked at */
        const uint8_t* r = (const uint8_t*)hf->projectile_row(k ? g_dartFull : g_dart); uint32_t v[4];
        if (r != NULL && (k == 0 || g_dartFull != 0)) { memcpy(v, r + 0xC8, 16); hf->log(mod, "sounds: dart %u in flight: crack %08x, ricochet %08x, flight start %08x, stop %08x (the Railgun round's own, kept)", k ? g_dartFull : g_dart, v[0], v[1], v[2], v[3]); }
    }
    HfProjectileSettings* pf = g_dartFull != 0 ? (HfProjectileSettings*)hf->projectile_row(g_dartFull) : NULL;
    if (pf != NULL && pf->type != g_dartFull) pf = NULL;
    if (IMP_ARC_IMPACT && g_arcBoom != 0 && pf == NULL) hf->log(mod, "arc impact: the full-charge dart's row (%u) is not readable: it still lands with the arc blast, but its arming distance and bounce are not set (it may arm at once and hurt you up close)", g_dartFull);
    if (IMP_ARC_IMPACT && g_arcBoom != 0 && pf != NULL)
    {
        HfProjectileSettings* p = pf;   /* 0.1.34: the full-charge dart only */
        /* 0.1.33: the arc blast on the dart's hits; a round with an impact payload is unarmed for its first metres and bounces
         * instead (the GL-52 4 m): the dart arms at once */
        uint32_t was = p->impact_explosion; float arm = p->arming_distance;
        p->impact_explosion = g_arcBoom;
        /* 0.1.41 (0.1.40 played: "arc damage kills user if shot too close"): the arc blast hurts within 3 m, so the dart arms at
         * IMP_ARC_ARM_M (5 m) and never bounces (an unarmed close hit just strikes, no arc) */
        p->arming_distance = IMP_ARC_ARM_M;
        if (IMP_ARC_NO_BOUNCE) p->ricochets = 0;
        const HfExplosionSettings* er = hf->size >= offsetof(HfApi, explosion_row) + sizeof(void*) && hf->explosion_row ? (const HfExplosionSettings*)hf->explosion_row(g_arcBoom) : NULL;
        hf->log(mod, "arc impact: the full-charge dart %u's hit explosion %u -> %u (the De-Escalator's copy); arming %.2f -> %.2f m; ricochets %u (flatter than %.0f deg, faster than %.0f m/s); blast damage id %d, radii %.2f / %.2f / %.2f m",
            g_dartFull, was, p->impact_explosion, (double)arm, (double)p->arming_distance, p->ricochets, (double)p->ricochet_angle, (double)p->ricochet_min_speed,
            er ? (int)er->damage : -1, er ? (double)er->inner_radius : -1.0, er ? (double)er->outer_radius : -1.0, er ? (double)er->shockwave_radius : -1.0);
    }
    /* 0.1.52 (play 12-09: "i want it to have no deflection on shallow angles either"): the plain dart's row allowed one bounce
     * off a flat hit (the log's "ricochets 1"); the full-charge dart has had none since 0.1.41. None for either now. */
    if (IMP_DART_NO_BOUNCE)
    {
        uint32_t bounces = p->ricochets;
        p->ricochets = 0;
        hf->log(mod, "dart %u: no bounce off flat hits: ricochets %u -> %u (it was let off hits flatter than %.0f deg at over %.0f m/s)", g_dart, bounces, p->ricochets, (double)p->ricochet_angle,
            (double)p->ricochet_min_speed);
    }
    if (IMP_STUCK && g_stuckBoom != 0)
    {
        /* 0.1.43: the plain dart marks every hit (armed at once: an unarmed round bounces instead); the marker does nothing */
        float arm = p->arming_distance;
        if (p->impact_explosion == g_stuckBoom) p->arming_distance = 0.0f;
        HfDamageInfo* nd = g_stuckDamage != 0 ? (HfDamageInfo*)hf->damage_row(g_stuckDamage) : NULL;
        if (nd != NULL && nd->id == g_stuckDamage)
        {
            nd->standard_damage = 0; nd->durable_damage = 0; nd->demolition = 0; nd->stagger = 0; nd->push_force = 0;
            nd->status_1_type = nd->status_2_type = nd->status_3_type = nd->status_4_type = 0;
            nd->status_1_strength = nd->status_2_strength = nd->status_3_strength = nd->status_4_strength = 0.0f;
        }
        HfExplosionSettings* mr = hf->size >= offsetof(HfApi, explosion_row) + sizeof(void*) && hf->explosion_row ? (HfExplosionSettings*)hf->explosion_row(g_stuckBoom) : NULL;
        if (mr != NULL) mr->shrapnel_count = 0;
        hf->log(mod, "stuck: plain dart %u hits with the marker %u (impact %u, arming %.2f -> %.2f m, ricochets %u); marker damage %d / %d (row %s), radii %.2f / %.2f / %.2f m",
            g_dart, g_stuckBoom, p->impact_explosion, (double)arm, (double)p->arming_distance, p->ricochets, nd ? nd->standard_damage : -1, nd ? nd->durable_damage : -1,
            nd ? "zeroed" : "NOT readable", mr ? (double)mr->inner_radius : -1.0, mr ? (double)mr->outer_radius : -1.0, mr ? (double)mr->shockwave_radius : -1.0);
    }
    if (IMP_STIM_PROBE)
    {
        /* 0.1.33 (user: "the nail visibly being stuck into the place it shot at, like the stim pistol with its darts"): how the
         * Stim Pistol's dart sticks is not known; its projectile row (and the De-Escalator's) against ours, once a session */
        static int probed, tries;
        if (!probed && tries++ < 4)
        {
            static const struct { const char* name; uint64_t entity; } refs[] = {{"P-11 Stim Pistol", HF_ENTITY_P11_STIM_PISTOL}, {"GL-52 De-Escalator", HF_ENTITY_GL52_DEESCALATOR}};
            for (int i = 0; i < 2; i++)
            {
                const HfProjectileWeapon* w = hf_record(mod, refs[i].entity, HfProjectileWeapon);
                uint32_t t = w != NULL ? w->projectile : 0;
                const HfProjectileSettings* r = t != 0 ? (const HfProjectileSettings*)hf->projectile_row(t) : NULL;
                if (r == NULL) { hf->log(mod, "probe: %s: no projectile row (record %d, type %u; try %d of 4)", refs[i].name, w != NULL, t, tries); continue; }
                probed = 1;
                hf->log(mod, "probe: %s fires projectile %u: %.0f m/s, gravity %.2f, lifetime %.2f s, damage %u, hit explosion %u, end explosion %u, arming %.2f m, ricochets %u (%.0f deg, %.0f m/s), penetration slowdown %.2f, effects %016llx / %016llx",
                    refs[i].name, t, (double)r->velocity, (double)r->gravity, (double)r->lifetime, r->damage, r->impact_explosion, r->expiry_explosion, (double)r->arming_distance,
                    r->ricochets, (double)r->ricochet_angle, (double)r->ricochet_min_speed, (double)r->penetration_slowdown, (unsigned long long)r->spawn_effect, (unsigned long long)r->flight_effect);
                RowDump(mod, refs[i].name, (uintptr_t)r, sizeof(HfProjectileSettings));
            }
            if (probed) RowDump(mod, "our full-charge dart", (uintptr_t)(pf != NULL ? pf : p), sizeof(HfProjectileSettings));
        }
    }
    StickStudy(mod);
    StickApply(mod, 1, "rows ready");   /* 0.1.38: after every write above, so "ours" is the finished dart */
    /* 0.1.18: the reload menu's two rounds (Lightning Pacifier / Speargun method; row +0x04 name, +0x08 description, +0x0C label,
     * +0x10 icon): the dart = STANDARD, the overload = the Recoilless HE shell's text. Icons: ours (icon session) or the game's. */
    if (IMP_OVERLOAD && IMP_OVERLOAD_AMMO && g_overRound != 0)
    {
        uint64_t dIcon = IMP_AMMO_ICONS_OWN ? hf->resource_hash("cookie/impaler/icons/ammo_dart") : 0x3EFFF09CD12FB89Aull;       /* firemode_single */
        uint64_t oIcon = IMP_AMMO_ICONS_OWN ? hf->resource_hash("cookie/impaler/icons/ammo_overload") : 0x081DCAF42DC2ECBBull;   /* ammo_he */
        uint32_t std = 0xB8FCB55Eu, he[3] = {0xD5A3729Fu, 0xCB119C6Du, 0x4920EB9Fu};
        uint32_t dt3[3] = {std, 0, std};                                  /* name, description (0: keep), label */
        if (IMP_OWN_AMMO_TEXT)
        {
            /* 0.1.22: our own names (ImpTextDetour serves them once HellForge's text hook is in) */
            ImpTextIds(hf);
            dt3[0] = g_txtId[0]; dt3[1] = g_txtId[1]; dt3[2] = g_txtId[2]; he[0] = g_txtId[3]; he[1] = g_txtId[4]; he[2] = g_txtId[5];
        }
        uint8_t* dr = (uint8_t*)p; HfProjectileSettings* o = (HfProjectileSettings*)hf->projectile_row(g_overRound);
        memcpy(dr + 0x04, &dt3[0], 4); if (dt3[1]) memcpy(dr + 0x08, &dt3[1], 4); memcpy(dr + 0x0C, &dt3[2], 4); memcpy(dr + 0x10, &dIcon, 8);
        if (pf != NULL) { uint8_t* fr = (uint8_t*)pf; memcpy(fr + 0x04, dr + 0x04, 0x14); }   /* 0.1.34: the full-charge dart, the same name and icon */
        if (o != NULL && o->type == g_overRound)
        {
            uint8_t* orw = (uint8_t*)o;
            memcpy(orw + 0x04, &he[0], 4); memcpy(orw + 0x08, &he[1], 4); memcpy(orw + 0x0C, &he[2], 4); memcpy(orw + 0x10, &oIcon, 8);
        }
        if (IMP_OWN_AMMO_TEXT) hf->log(mod, "ammo menu: dart = '%s' (ids %08x %08x %08x), overload = '%s' (ids %08x %08x %08x)", IMP_TXT_DART_LABEL,
            g_txtId[0], g_txtId[1], g_txtId[2], IMP_TXT_OVER_LABEL, g_txtId[3], g_txtId[4], g_txtId[5]);
        hf->log(mod, "ammo menu: dart %u = STANDARD (icon %016llx), overload round %u = HE text (icon %016llx%s)%s", g_dart, (unsigned long long)dIcon,
            g_overRound, (unsigned long long)oIcon, IMP_AMMO_ICONS_OWN ? ", ours" : ", the game's", o != NULL && o->type == g_overRound ? "" : ": its row is NOT readable");
    }
}

/* Re-checks, so the records are right before a gun spawns (the package may only become resident in the mission). */
static void MissionStarted(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureDart(mod, "mission start"); }
static void StateChanged(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureDart(mod, "state change"); }
static void PlayerSpawned(HfMod* mod, const HfPlayerEvent* e, void* user) { (void)e; (void)user; EnsureDart(mod, "a player dropped in"); }
static void StratagemCalled(HfMod* mod, const HfStratagemEvent* e, void* user)
{
    (void)user;
    if (e->type != g_stratagem) return;
    EnsureDart(mod, "stratagem called");
    PackModel(mod, "stratagem called", 1);
}
static void EntitySpawned(HfMod* mod, const HfSpawnEvent* e, void* user)
{
    (void)user;
    if (e->resource == g_pack) PackModel(mod, "a pack spawns", 1);
    if (e->resource == g_weapon && !g_dartOk) HF_API(mod)->log(mod, "an Impaler spawned before its dart was set: it fires the Epoch's rounds until the next one");
    if (g_dartOk) return;
    ULONGLONG now = GetTickCount64();
    if (now - g_lastLook < 1000) return;
    g_lastLook = now;
    EnsureDart(mod, "spawn");
}

/* ---- no pack, no shot ------------------------------------------------------------------------------------------------ */
static volatile LONG g_heldGun, g_heldAvatar; /* the Impaler in this machine's Helldiver's hands (0: something else) */
static struct { uint32_t gun; int32_t rods; } g_parked[4]; /* rods taken out of a gun held without its pack */
static int g_packLines;
static uint32_t g_ourUnits[2][8];          /* units seen spawning as ours: [0] Impaler packs, [1] Impaler guns (their references) */
static int g_ourUnitAt[2];
static uint64_t g_ourGunUnit;
static uint32_t g_wornPack, g_packUnit;   /* the pack entity on the back (PackWorn), the last Impaler pack unit spawned (its handle) */

/* ---- 0.1.4: units as they spawn (the Flak Cannon's belt route: SpawnEntity marks whose spawn runs, WorldSpawnUnit sees
 * every unit). The Epoch's optic unit spawned for an Impaler becomes our optic; an Epoch's own is never touched. The
 * Impaler pack's unit handle is kept for the rod counter. Nothing is refused or swallowed: every call goes through. */
#define STOCK_OPTIC 0x2457B559AA341CC1ull
static HfFn_SpawnEntity g_spawnEntity;
static HfFn_WorldSpawnUnit g_spawnUnit;
static HfMod* g_spawnMod;
static int g_inOurGun, g_spawnLogs;
static uint64_t g_lastEntity, g_ourOptic, g_ourPackUnit, g_ourRod, g_rodGone;
static int g_rodLogs;
static uint32_t g_rodCur, g_rodOld;        /* rod units: the gun's present one, the one a reload just replaced (thrown away) */
static ULONGLONG g_rodOldAt;
/* 0.1.50 (SpearTick): the world the game last spawned a rod of ours in (the resource is loaded there) and how it spawned it */
static volatile uintptr_t g_rodWorld; static uint32_t g_rodS5; static uint8_t g_rodS7, g_rodNameNull, g_rodS6, g_rodS8;
/* 0.1.9 (0.1.8 played: "arrow sticks out the back, arrow stays in gun after shooting"): a reload runs from its new rod's
 * spawn until the gun holds a round again (after it was seen empty), 6 s at most. The rod unit in the hand is drawn only
 * then; the rest of the time the gun's own dart (node IMP_FX_DART) shows the loaded round, and only while one is in. */
static ULONGLONG g_reloadAt;
/* 0.1.63 co-op (imp_coop.h): alone, hosting or joined; how many darts our held gun has (GunFx); teammates' reload rods, each drawn for as
 * long as a reload shows it, then as nothing for as long as it exists; when the Ultimatum's blast was seen here */
static volatile LONG g_role = HF_SESSION_SOLO, g_heldRounds = 1;
static struct { uint32_t ref; ULONGLONG until; int hid; } g_mateRods[8]; static int g_mateRodAt;
static ULONGLONG g_ultAt[8]; static unsigned g_ultN;
/* whose spear is drawn (g_cs slot; 0 yours), and each teammate's gun and Helldiver, to know his hits by */
static volatile LONG g_stuckSlot, g_mateIds[4][2];
static void MateRodAdd(uint32_t ref, ULONGLONG until) { int i = g_mateRodAt++ & 7; g_mateRods[i].ref = ref; g_mateRods[i].until = until; g_mateRods[i].hid = 0; }
static int g_reloadEmpty, g_reloadOver = 1;
static volatile LONG g_reloadSound;
/* 0.1.11 (user: "in the explosion, backpack should explode too, vfx of the ultimatum explosion"): our overcharge blast
 * (type g_boom) seen here sets this; the tick then sets off the GP-20 Ultimatum's own blast at the worn pack and empties it */
/* 0.1.13: where it came from is kept, so only OUR gun's blast blows OUR pack (0.1.11/12 took anyone's in co-op) */
static volatile LONG g_boomSeen;
static uint32_t g_boomSrc, g_boomOwner; static float g_boomPos[3];
/* 0.1.38: when OUR blast went off (GetTickCount64 ms; 0 never): the sound block's evidence for "that release was the blast" */
static volatile ULONGLONG g_boomAt;
/* 0.1.43 the stuck spear (play 12-07: "spear doesnt remain inplanted"): where our dart hit, from the explosion it sets off there
 * (the plain dart's marker g_stuckBoom, the full dart's arc blast); StuckDraw (render step) draws the pack's spare rod there */
static volatile LONG g_stuckLock;
static struct { LONG seq; float hit[3]; ULONGLONG at; uint32_t type; float heat; } g_stuck;   /* heat: the hold it was shot with (-1 not known yet) */
/* 0.1.44: the last shot's hold (game thread), for the stuck spear's heat; our last arc blast, for the arc safety */
static float g_shotHeat = -1.0f; static ULONGLONG g_shotHeatAt;   /* both under g_stuckLock; g_shotHeatAt 0 once a hit took it */
static volatile ULONGLONG g_arcAt; static float g_arcPos[3]; static volatile LONG g_arcAvatar;
static uint32_t g_ourGun;   /* declared again below (0.1.x): the last Impaler held here */
static volatile LONG g_lastAvatar;
/* 0.1.45: the last hits this machine applied (HF_ON_DAMAGE kinds 0, 1, 3-6: projectile .. ability), under g_stuckLock: which unit the spear rides */
#define IMP_HITS 32
static struct { uint32_t target, kind; float pos[3]; ULONGLONG at; } g_hits[IMP_HITS]; static int g_hitNext;   /* review 0.1.44: our Helldiver when last holding the Impaler (a dart still flies after a swap) */
#define IMP_STUCK_PAIR_MS 3000         /* review 0.1.44: a shot and its hit are paired up to this far apart (a long flight) */
static int StuckNear(ULONGLONG a, ULONGLONG b) { long long d = (long long)a - (long long)b; return a != 0 && b != 0 && d <= IMP_STUCK_PAIR_MS && d >= -IMP_STUCK_PAIR_MS; }
static void StuckHit(HfMod* mod, uint32_t type, const float* at)
{
    static int lines;
    ULONGLONG t = GetTickCount64();
    while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
    g_stuck.hit[0] = at[0]; g_stuck.hit[1] = at[1]; g_stuck.hit[2] = at[2]; g_stuck.at = t != 0 ? t : 1; g_stuck.type = type; g_stuck.seq++;
    g_stuck.heat = -1.0f;   /* a shot played late (0.1.38) tells it after */
    if (StuckNear(t, g_shotHeatAt)) { g_stuck.heat = g_shotHeat; g_shotHeatAt = 0; }
    InterlockedExchange(&g_stuckLock, 0);
    if (lines++ < 60) HF_API(mod)->log(mod, "stuck: our dart hit at %.2f %.2f %.2f (%s): the spear is drawn there for %.1f s", (double)at[0], (double)at[1], (double)at[2],
        type == g_stuckBoom ? "the plain dart's marker" : "the full dart's arc blast", (double)IMP_STUCK_S);
}
/* 0.1.44: a shot left the gun after `held` s: the stuck spear's heat (a hit within IMP_STUCK_PAIR_MS without one takes it) */
static void StuckShotHeat(float held)
{
    ULONGLONG t = GetTickCount64();
    while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
    if (g_stuck.heat < 0.0f && StuckNear(t, g_stuck.at)) { g_stuck.heat = held; g_shotHeatAt = 0; }   /* the hit came first */
    else { g_shotHeat = held; g_shotHeatAt = t != 0 ? t : 1; }
    InterlockedExchange(&g_stuckLock, 0);
}
/* 0.1.45: every direct hit (not damage over time, flat, drowning, bleeding out) kept a moment (not on our own Helldiver): StuckRide pairs one with the spear */
static void OnDamage(HfMod* mod, const HfDamageEvent* e, void* user)
{
    (void)mod; (void)user;
    if (!IMP_STUCK || !IMP_STUCK_RIDE || e == NULL || e->target == 0 || e->target == 0xFFFFFFFFu || e->kind == 2u || e->kind >= 7u) return;   /* not damage over time, flat, drowning, bleeding out */
    uint32_t me = (uint32_t)g_heldAvatar; if (me == 0) me = (uint32_t)g_lastAvatar;
    if (e->target == me) return;
    ULONGLONG t = GetTickCount64();
    while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
    int i = g_hitNext; g_hitNext = (g_hitNext + 1) % IMP_HITS;
    g_hits[i].target = e->target; g_hits[i].kind = e->kind; g_hits[i].pos[0] = e->position[0]; g_hits[i].pos[1] = e->position[1]; g_hits[i].pos[2] = e->position[2]; g_hits[i].at = t != 0 ? t : 1;
    InterlockedExchange(&g_stuckLock, 0);
}
/* 0.1.44: our arc blast's hits on our own Helldiver are cancelled (imp_logic.h ImpArcSafe) */
static void OnDamagePre(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    static int lines, linesNot;
    (void)user;
    ULONGLONG at = g_arcAt; uint32_t me = (uint32_t)g_arcAvatar;
    if (!IMP_ARC_SAFE || e == NULL || at == 0 || me == 0 || e->damage.target != me) return;
    float dx = e->damage.position[0] - g_arcPos[0], dy = e->damage.position[1] - g_arcPos[1], dz = e->damage.position[2] - g_arcPos[2], d = sqrtf(dx * dx + dy * dy + dz * dz);
    ULONGLONG now = GetTickCount64();
    if (!ImpArcSafe(now, at, d, IMP_ARC_SAFE_MS, IMP_ARC_SAFE_M, e->damage.kind))
    {
        if (now - at < 4000u && linesNot++ < 60) HF_API(mod)->log(mod, "arc safety: %d damage on you NOT cancelled (kind %u, element %u, %.1f m from our arc blast, %llu ms after)",
            e->damage.amount, e->damage.kind, e->damage.element, (double)d, (unsigned long long)(now - at));
        return;
    }
    e->cancel = 1;
    if (lines++ < 60) HF_API(mod)->log(mod, "arc safety: cancelled %d damage on you (kind %u, element %u, %.1f m from our arc blast, %llu ms after)",
        e->damage.amount, e->damage.kind, e->damage.element, (double)d, (unsigned long long)(now - at));
}
static void OnExplosion(HfMod* mod, const HfExplosionEvent* e, void* user)
{
    (void)user;
    if (e == NULL) return;
    if (e->type == HF_EXPLOSION_GP20_ULTIMATUM_IMPACT) g_ultAt[g_ultN++ & 7] = GetTickCount64();   /* 0.1.63 */
    {
        /* 0.1.16 (0.1.15 played: "firing explosion and effect we set aren't there"; its log: never a blast 423, shots at 5.8-6.2 s):
         * every explosion our gun or we cause is named once, whatever its type, to learn what the hold limit really sets off */
        static int seen;
        uint32_t gun = (uint32_t)g_heldGun, us = (uint32_t)g_heldAvatar;
        if (seen < 40 && e->type != g_boom && ((gun != 0 && e->source == gun) || (us != 0 && e->owner == us)))
        { seen++; HF_API(mod)->log(mod, "explosion: type %u (ours %u) from source %08x owner %08x at %.2f %.2f %.2f", e->type, g_boom, e->source, e->owner, (double)e->position[0], (double)e->position[1], (double)e->position[2]); }
    }
    if (e->type != 0 && ((IMP_STUCK && e->type == g_stuckBoom) || e->type == g_arcBoom))
    {
        /* review 0.1.44: the gun or Helldiver last holding it, so a dart still flying after a swap counts */
        uint32_t gun = (uint32_t)g_heldGun, us = (uint32_t)g_heldAvatar;
        if (gun == 0) gun = g_ourGun;
        if (us == 0) us = (uint32_t)g_lastAvatar;
        if ((gun != 0 && e->source == gun) || (us != 0 && e->owner == us))
        {
            if (e->type == g_arcBoom && us != 0)
            {
                g_arcPos[0] = e->position[0]; g_arcPos[1] = e->position[1]; g_arcPos[2] = e->position[2];
                InterlockedExchange(&g_arcAvatar, (LONG)us); ULONGLONG t = GetTickCount64(); g_arcAt = t != 0 ? t : 1;
            }
            if (IMP_STUCK) { InterlockedExchange(&g_stuckSlot, 0); StuckHit(mod, e->type, e->position); }
        }
        else if (IMP_STUCK && g_role != HF_SESSION_SOLO && g_heldGun == 0)   /* 0.1.63: a teammate's dart, while no Impaler of yours is in hand (one spear is drawn at a time) */
            for (int i = 1; i < 4; i++)
                if ((g_mateIds[i][0] != 0 && e->source == (uint32_t)g_mateIds[i][0]) || (g_mateIds[i][1] != 0 && e->owner == (uint32_t)g_mateIds[i][1]))
                { InterlockedExchange(&g_stuckSlot, i); StuckHit(mod, e->type, e->position); break; }
    }
    if (g_boom == 0 || e->type != g_boom) return;
    g_boomSrc = e->source; g_boomOwner = e->owner; g_boomPos[0] = e->position[0]; g_boomPos[1] = e->position[1]; g_boomPos[2] = e->position[2];
    {
        uint32_t gun = (uint32_t)g_heldGun, us = (uint32_t)g_heldAvatar;
        int ours = (gun != 0 && e->source == gun) || (us != 0 && e->owner == us) || (e->source == 0 && e->owner == 0);
        if (ours) { ULONGLONG t = GetTickCount64(); g_boomAt = t != 0 ? t : 1; }
    }
    InterlockedExchange(&g_boomSeen, 1);
}   /* 0.1.10: a reload began: its sound is due */
static int Reloading(void) { return !g_reloadOver && g_reloadAt != 0 && GetTickCount64() - g_reloadAt < ImpReloadCap(g_role != HF_SESSION_SOLO); }
static ULONGLONG g_lastEntityAt;
static uint64_t SpawnEntityHook(void* manager, uint32_t entity, uint64_t resource, const uint8_t* info, uint64_t s5, uint64_t s6)
{
    int ours = resource != 0 && resource == g_weapon;
    g_lastEntity = resource; g_lastEntityAt = GetTickCount64();
    if (ours) g_inOurGun++;
    uint64_t r = g_spawnEntity(manager, entity, resource, info, s5, s6);
    if (ours) g_inOurGun--;
    return r;
}
static void* SpawnUnitHook(void* world, const uint64_t* resource, const uint64_t* name, const float* pose, uint32_t s5, uint64_t s6, uint8_t s7, uint64_t s8)
{
    if (resource != NULL && *resource == STOCK_OPTIC)
    {
        /* inside an Impaler's spawn, or the last entity spawned was an Impaler less than 2 s ago (attachments may follow the spawn) */
        int swap = g_ourOptic != 0 && (g_inOurGun > 0 || (g_lastEntity == g_weapon && GetTickCount64() - g_lastEntityAt < 2000));
        if (g_spawnLogs++ < 16)
            HF_API(g_spawnMod)->log(g_spawnMod, "sight spawn: the Epoch's optic unit is spawning %s (in our gun's spawn: %d; entity spawned last: %016llx, %llu ms ago)",
                swap ? "for an Impaler -> OUR optic" : "not for an Impaler: left alone", g_inOurGun, (unsigned long long)g_lastEntity,
                (unsigned long long)(GetTickCount64() - g_lastEntityAt));
        if (swap) return g_spawnUnit(world, &g_ourOptic, name, pose, s5, s6, s7, s8);
    }
    if (resource != NULL && g_ourRod != 0 && *resource == g_ourRod)
    {
        /* 0.1.5 ("the reload ejects the fired spear, it shouldnt exist at all"): the rod the gun is built with (inside its
         * spawn) is the one the hand loads; any rod spawned later is the old one thrown away: that one draws nothing. */
        /* 0.1.7 (0.1.6 played: "spear isnt in hand while reloading"): one rod spawns per reload and it is the NEW one, the
         * rod the hand brings. The one thrown away is the rod the gun carried until then: that unit is shrunk to nothing
         * from the tick (RodTick), the new one is left alone. */
        void* ru = g_spawnUnit(world, resource, name, pose, s5, s6, s7, s8);
        uint32_t h = 0; int mine = 1;
        if (ru != NULL) { g_rodS5 = s5; g_rodS7 = s7; g_rodNameNull = name == NULL; g_rodS6 = s6 != 0; g_rodS8 = s8 != 0; g_rodWorld = (uintptr_t)world; }   /* 0.1.50 */
        if (ru != NULL && HF_API(g_spawnMod)->read((uintptr_t)ru + 8, &h, 4) == 0 && h != 0)
        {
            /* 0.1.63 (play 12-26: "reload leaves the rod sticking out"): a teammate's reload is not ours: it neither hides our rod nor
             * plays our sound, and its rod is drawn only as long as a reload shows one */
            int together = g_role != HF_SESSION_SOLO;
            mine = g_inOurGun > 0 || ImpRodMine(together, g_heldGun != 0, (int)g_heldRounds);
            if (!mine) MateRodAdd(h, GetTickCount64() + IMP_MATE_ROD_MS);
            else if (together && g_inOurGun > 0) MateRodAdd(h, 0);   /* any gun's first rod: never drawn, whoever carries the gun */
            if (mine && g_inOurGun == 0 && g_rodCur != 0 && g_rodCur != h) { g_rodOld = g_rodCur; g_rodOldAt = GetTickCount64(); }
            if (mine && g_inOurGun == 0) { g_reloadAt = GetTickCount64(); g_reloadEmpty = 0; g_reloadOver = 0; InterlockedExchange(&g_reloadSound, 1); }
            if (mine && !(together && g_inOurGun > 0 && Reloading())) g_rodCur = h;
        }
        if (g_rodLogs++ < 24)
            HF_API(g_spawnMod)->log(g_spawnMod, "rod spawn %d: unit %08x, %s (in our gun's spawn: %d; the rod before it: %08x)", g_rodLogs, h,
                g_inOurGun ? "the gun's first rod" : !mine ? "a teammate's reload" : "a reload's new rod: the one before it is the thrown one", g_inOurGun, g_rodOld);
        return ru;
    }
    void* u = g_spawnUnit(world, resource, name, pose, s5, s6, s7, s8);
    if (u != NULL && resource != NULL && g_ourPackUnit != 0 && *resource == g_ourPackUnit)
    {
        uint32_t h = 0;
        if (HF_API(g_spawnMod)->read((uintptr_t)u + 8, &h, 4) == 0) { g_packUnit = h; g_ourUnits[0][g_ourUnitAt[0]++ & 7] = h; }
        if (g_spawnLogs++ < 16) HF_API(g_spawnMod)->log(g_spawnMod, "pack spawn: an Impaler pack unit, handle %08x", h);
    }
    if (u != NULL && resource != NULL && g_ourGunUnit != 0 && *resource == g_ourGunUnit)
    {
        uint32_t h = 0;
        if (HF_API(g_spawnMod)->read((uintptr_t)u + 8, &h, 4) == 0) g_ourUnits[1][g_ourUnitAt[1]++ & 7] = h;
        if (g_spawnLogs++ < 24) HF_API(g_spawnMod)->log(g_spawnMod, "gun spawn: an Impaler gun unit, handle %08x", h);
    }
    return u;
}
static HfMod* g_packMod;

static int Rd(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }
/* The game's u32 hash maps: {u64 buckets, u32 capacity, u32 empty key, u32 multiplier}, buckets {u32 key, u32 value}. */
static int Map(HfMod* mod, uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20];
    uint64_t buckets; uint32_t capacity, empty, multiplier;
    if (key == 0 || !Rd(mod, header, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 1048576u) return 0;
    uint32_t start = key * multiplier, probes = capacity < 4096u ? capacity : 4096u;
    for (uint32_t i = 0; i < probes; i++)
    {
        uint32_t pair[2];
        if (!Rd(mod, (uintptr_t)(buckets + (uint64_t)((start + i) % capacity) * 8), pair, 8)) return 0;
        if (pair[0] == key) { if (pair[1] == 0xFFFFFFFFu) return 0; *value = pair[1]; return 1; }
        if (pair[0] == empty) return 0;
    }
    return 0;
}
/* 0.1.10 (user: "the maxigun simply shows the red empty mag when not connected to the backpack and a full mag when
 * connected"): the rods are counted in the pack (its deposit: the pack's HUD bar); the gun carries one spare magazine,
 * 1 while the pack is worn and holds a rod, 0 without it. A reload that takes that magazine takes a rod from the pack.
 * A supply box gives the pack its rods (the gun's own magazine refill tops up its one magazine only). */
static uint32_t g_ourGun;          /* the last Impaler held here */
static volatile LONG g_packRefill;
static volatile LONG g_limitShot;   /* 0.1.57: a shot left at the hold limit with no blast: ours goes off instead */
static volatile LONG g_packBlown;  /* 0.1.11: the pack blew up: its rods are gone. 0.1.31: the entity of the pack that blew (0: none), so
                                   * a pack worn after the death keeps its rods (imp_logic.h ImpBlownHits) */
/* 0.1.18: when PackTick last took the dart out of the gun (plug gate / no pack) or put it back. 0.1.17's play: right after
 * the plug gate took the dart out, (1) the shot sound played (the dart leaving looked like a shot) and (2) the game called
 * its magazine refill on our gun, which counted as a supply box: +1 rod in the pack at every re-draw. */
static volatile ULONGLONG g_parkAt;
static volatile LONG g_refillSkipped;
static HfFn_MagazineRefill g_magRefill;
static void MagRefillHook(uint64_t unused, uint32_t weapon, float scale)
{
    if (IMP_HUD_ONE && weapon != 0 && weapon == g_ourGun && GetTickCount64() - g_parkAt < 600u)
        InterlockedIncrement(&g_refillSkipped);   /* our own park / restore set it off: not a supply box */
    else if (IMP_HUD_ONE && weapon != 0 && weapon == g_ourGun)
    {
        int n = ImpRefillRods(scale, IMP_PACK_RESUPPLY, IMP_PACK_RODS);   /* 0.1.31: capped (a scale-9999 refill gave +49995) */
        if (n > 0) InterlockedExchangeAdd(&g_packRefill, n);
    }
    if (g_magRefill != NULL) g_magRefill(unused, weapon, scale);
}
/* 1 the Impaler's pack is on that Helldiver's back, 0 it is not, -1 unreadable (then nothing is touched). The inventory
 * record's backpack entity, as the EXO-K reads it (InventoryManager +0x28 map, +0x50 records of 0x30, +0xC backpack). */
static int PackWorn(HfMod* mod, uint32_t avatar)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(mod);
    uint64_t records = 0, resource = 0;
    uint32_t index, pack = 0, check = 0;
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod);
    if (!inv || record == NULL || !Map(mod, inv + 0x28u, avatar, &index) || index >= 0x10000u || !Rd(mod, inv + 0x50u, &records, 8) ||
        records < 0x10000 || !Rd(mod, (uintptr_t)records + (uintptr_t)index * 0x30u + 0x0Cu, &pack, 4)) return -1;
    if (pack == 0 || pack == 0xFFFFFFFFu) return 0;
    const uint8_t* d = record(pack);
    if (d == NULL || !Rd(mod, (uintptr_t)d + 8, &check, 4) || check != pack || !Rd(mod, (uintptr_t)d, &resource, 8)) return 0;
    if (resource == g_pack) g_wornPack = pack;
    return resource == g_pack;
}
/* 0.1.39 (user 12-07: "When gun is dropped it doesnt remember the cable is unplugged and needs to be plugged in again"): the
 * support weapon in the avatar's inventory record (+0x08; selection 3 picks it: sdk-reference InventoryManager). 1 read. */
static int SupportSlot(HfMod* mod, uint32_t avatar, uint32_t* out)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(mod);
    uint64_t records = 0; uint32_t index;
    if (!inv || !Map(mod, inv + 0x28u, avatar, &index) || index >= 0x10000u || !Rd(mod, inv + 0x50u, &records, 8) || records < 0x10000) return 0;
    return Rd(mod, (uintptr_t)records + (uintptr_t)index * 0x30u + 0x08u, out, 4);
}
/* 0.1.18 (user: "cable shouldnt automatically connect, just like the maxigun and any belt fed option, needs R input with the gun
 * in hand to connect"): PackTick's plug state. g_plugWant: the cable is to go in (R pressed); g_plugOkGun: the gun that is
 * plugged in (0: none), read by ReloadGate: an unplugged gun is not reloaded (R plugs it in instead). */
static volatile LONG g_plugWant, g_plugOkGun;
static volatile LONG g_plugBreak = 1;    /* 0.1.21: the gun was stowed or the pack off since the plug's last tick: start unplugged */
static ImpPlug g_plug;                   /* 0.1.21: the plug's state (imp_logic.h) */
static ImpCount g_count = {0, IMP_COUNT_UNKNOWN};   /* 0.1.21: the pack-count mirror's last write (imp_logic.h) */
static int g_plugRefused, g_plugKeyFallback = 1;   /* 1: read IMP_PLUG_KEY (0.1.21: always; the hook alone never fired) */
/* 0.1.1: no reload without the pack (a gate only: it answers "no", it never swallows anything). */
static HfFn_CanReload g_canReload;
static uint8_t ReloadGate(void* reloads, uint32_t weapon, uint8_t r8, uint8_t r9)
{
    uint32_t gun = (uint32_t)g_heldGun, avatar = (uint32_t)g_heldAvatar;
    if (IMP_CABLE && IMP_CABLE_GATE && IMP_PLUG_ON_R && IMP_NEEDS_PACK && gun != 0 && weapon == gun && (uint32_t)g_plugOkGun != gun &&
        avatar != 0 && g_packMod != NULL && PackWorn(g_packMod, avatar) == 1)
    {
        if (g_plugRefused++ < 6) HF_API(g_packMod)->log(g_packMod, "plug: reload of gun %u refused: not plugged in (R plugs it in)", gun);
        return 0;
    }
    if (IMP_NEEDS_PACK && gun != 0 && weapon == gun && avatar != 0 && g_packMod != NULL && PackWorn(g_packMod, avatar) == 0)
    {
        if (g_packLines++ < 40) HF_API(g_packMod)->log(g_packMod, "no pack: reload of gun %u refused (no Impaler pack on your back)", gun);
        return 0;
    }
    return g_canReload != NULL ? g_canReload(reloads, weapon, r8, r9) : 1;
}
/* 0.1.18 (user: "then use the RELOAD KEY, not R"): the Helldiver's input handler (game.dll+0xA7D700, 13 KB) calls StartReload
 * only when the reload ACTION is down (its three calls are gated on the input table's reload flags), so whatever key or pad
 * button reload is bound to. With our gun unplugged (pack on), that call is the plug request: it plugs in instead of reloading
 * (CanReload would refuse the reload anyway). Calls from anywhere else pass. */
#define X_AVATAR_INPUT 0xA7D700u
#define X_AVATAR_INPUT_SIZE 13395u
static HfFn_StartReload g_startReload;
static uintptr_t g_inputLo, g_inputHi;    /* 0: the build differs; then any unforced StartReload of ours counts */
static volatile LONG g_plugAsk;
static void StartReloadHook(void* reloads, uint32_t weapon, uint8_t force)
{
    uint32_t gun = (uint32_t)g_heldGun;
    if (IMP_CABLE && IMP_CABLE_GATE && IMP_PLUG_ON_R && !force && gun != 0 && weapon == gun && (uint32_t)g_plugOkGun != gun && g_plugWant == 0)
    {
        uintptr_t ra = (uintptr_t)__builtin_return_address(0);
        if (g_inputLo == 0 || (ra >= g_inputLo && ra < g_inputHi))
        {
            static int lines;
            if (InterlockedExchange(&g_plugAsk, 1) == 0 && lines++ < 20 && g_packMod != NULL)
                HF_API(g_packMod)->log(g_packMod, "plug: the reload action with gun %u unplugged: plugging in (call from game.dll+%llx)", gun,
                    (unsigned long long)(g_inputLo ? ra - (g_inputLo - X_AVATAR_INPUT) : 0));
            return;
        }
    }
    if (g_startReload != NULL) g_startReload(reloads, weapon, force);
}
#include "imp_key.h"      /* 0.1.65: the reload action itself, on any key or button */
static void HeldChanged(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    (void)user;
    int ours = g_weapon != 0 && e->resource == g_weapon && e->entity != 0 && e->avatar != 0;
    InterlockedExchange(&g_heldAvatar, ours ? (LONG)e->avatar : 0);
    if (ours) InterlockedExchange(&g_lastAvatar, (LONG)e->avatar);
    if (ours && (uint32_t)g_heldGun != e->entity)
        HF_API(mod)->log(mod, "held: Impaler %u in the hands of Helldiver %u (pack worn: %d)", e->entity, e->avatar, PackWorn(mod, e->avatar));
    InterlockedExchange(&g_heldGun, ours ? (LONG)e->entity : 0);
    if (ours) g_ourGun = e->entity;
}
/* ---- 0.1.6: pieces of our own two units switched on and off, and turned ("rods should disappear from the backpack as we
 * reload"; "heat meter isnt on the sight"; "visually the projectile charges up, heats up, spins faster").
 * The model builds put every pack rod, every meter segment, every stage's lamps, the capacitor lamps and the dart with
 * its ring on a node of their own (imp_rod_nodes.h, imp_fx_nodes.h). A node scaled to a thousandth draws nothing; the
 * spin node is turned about the bore. The game's set-local-pose is HellForge's when it maps it, else the code the EXO-K
 * frames drive theirs with (helldivers2.exe, compared byte for byte first); so is the unit update after it.
 * Only a unit that was SEEN spawning from our own unit resource is ever posed (its node count is ours: 50 / 51). */
#include "imp_rod_nodes.h"
#if IMP_STUCK && (IMP_STUCK_ROD >= IMP_ROD_NODES || IMP_PACK_RODS > IMP_STUCK_ROD)
#error "IMP_STUCK_ROD must be a pack rod that is never shown (IMP_PACK_RODS <= IMP_STUCK_ROD < IMP_ROD_NODES)"
#endif
#include "imp_fx_nodes.h"
#if defined(IMP_SEAM_A) && !(IMP_HEAT_SEAMS && IMP_HEAT_LEVELS == 3)
#error "the gun model was built with the seam ridges (imp_fx_nodes.h has IMP_SEAM_A): 0.1.22's sweeps would pose all three at once and z-fight; set IMP_HEAT_SEAMS 1 or rebuild with IMP_HEAT_SEAMS=0"
#endif
#if defined(IMP_SEAM_A) && defined(IMP_FX_HEATL0)
#define IMP_SEAMS_ON 1
#include "imp_seams.h"      /* 0.1.35: the K3 glowing seams' drive */
#else
#define IMP_SEAMS_ON 0
#endif
#if IMP_SEAMS_ON && defined(IMP_FX_HEATS)
#define IMP_SOAK_ON 1               /* 0.1.36: the model has the soak skin (it is posed hidden when IMP_HEAT_SOAK is 0) */
#else
#define IMP_SOAK_ON 0
#endif
#if IMP_SOAK_ON && defined(IMP_FX_HEATC0)
#error "the gun model has both the soak skin and the soak shells: build_gun.py builds one (IMP_HEAT_SOAK / IMP_HEAT_SHELLS)"
#endif
#if IMP_SEAMS_ON && defined(IMP_FX_HEATC0)
#define IMP_SHELLS_ON 1             /* 0.1.42: the model has the three soak shells instead (imp_seams.h ImpSoakShells) */
#else
#define IMP_SHELLS_ON 0
#endif
#ifndef IMP_SOAK_COLOR
#define IMP_SOAK_COLOR 0x50832115u  /* the heat shader's charge_color (a vector) */
#endif
#define IMP_SHOTS_ON (IMP_SOAK_SHOTS > 0 || IMP_STICK_SHOTS > 0)   /* 0.1.61: the automatic photos are not compiled into a release */
#if IMP_SHOTS_ON
#include "cookie_overlay.h"         /* port/impaler-model/game/dev */
#endif
#define IMP_GAME_BUILD "25480438"
#define X_SET_POSE 0x1FCAD0u
#define X_SET_POSE_PIN "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8 D6 0D EA FF 48 8B C8 48 8B F0"
#define X_UPDATE 0x1B2DC0u
#define X_UPDATE_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8D AC 24 30 F8 FF FF"
#define X_WORLD 0x317DE0u
#define X_WORLD_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 12 84 6F 01 33 C9 0F 57 C0 8B D1 8B D9 44"
#define G_DESCRIPTOR 0xFD9D40u
#define G_DESCRIPTOR_PIN "48 83 EC 08 3B 0D 02 9F 4A 02 0F 84 9B 00 00 00 4C 8B 15 41 22 49 02 45 33 C0 48 89 5C 24 10 48"
#define NODE_GONE 0.001f
#define ROD_NAME0 0x39A141D4u               /* "imp_rod_00": the pack's node 39 */
#define FX_NAME0 0x4295761Cu                /* "imp_seg_0": the gun's node 37 */
typedef void (*NdSetPoseFn)(uint32_t unit, int32_t node, const float* pose);
typedef void (*NdUpdateFn)(uintptr_t world, uintptr_t unit);
typedef uintptr_t (*NdWorldFn)(void);
typedef uint8_t* (*NdDescFn)(uint32_t entity);
static NdSetPoseFn g_ndSetPose;
static NdUpdateFn g_ndUpdate;
static NdWorldFn g_ndWorld;
static NdDescFn g_ndDesc;
static HfFn_UnitFromHandle g_ndUnitOf;
static HfFn_UnitHasNode g_ndHasNode;
static HfFn_UnitNode g_ndNode;
static int g_ndState;                      /* 0: not looked at yet, 1: usable, -1: off for this session */

static int NodesReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (g_ndState) return g_ndState > 0;
    g_ndState = -1;
    int pins = hf->size >= offsetof(HfApi, code_matches) + sizeof(void*) && hf->code_matches != NULL && hf->build_id != NULL && hf->module_base != NULL &&
               strcmp(hf->build_id(), IMP_GAME_BUILD) == 0;
    uintptr_t exe = pins ? hf->module_base("helldivers2.exe", NULL) : 0, game = pins ? hf->module_base("game.dll", NULL) : 0;
    const char* poseBy = "HellForge"; const char* descBy = "HellForge";
    g_ndSetPose = (NdSetPoseFn)hf_fn_UnitSetLocalPose(mod);
    if (g_ndSetPose == NULL) { poseBy = "none"; if (exe && hf->code_matches(exe + X_SET_POSE, X_SET_POSE_PIN)) { g_ndSetPose = (NdSetPoseFn)(exe + X_SET_POSE); poseBy = "helldivers2.exe (bytes compared)"; } }
    g_ndUpdate = (NdUpdateFn)hf_fn_UpdateUnit(mod); g_ndWorld = (NdWorldFn)hf_fn_MainWorld(mod);
    if (g_ndUpdate == NULL || g_ndWorld == NULL)
    {
        g_ndUpdate = NULL; g_ndWorld = NULL;
        if (exe && hf->code_matches(exe + X_UPDATE, X_UPDATE_PIN) && hf->code_matches(exe + X_WORLD, X_WORLD_PIN)) { g_ndUpdate = (NdUpdateFn)(exe + X_UPDATE); g_ndWorld = (NdWorldFn)(exe + X_WORLD); }
    }
    g_ndHasNode = hf_fn_UnitHasNode(mod); g_ndNode = hf_fn_UnitNode(mod);
    if (g_ndHasNode == NULL || g_ndNode == NULL) { g_ndHasNode = NULL; g_ndNode = NULL; }
    g_ndDesc = (NdDescFn)hf_fn_EntityDescriptor(mod);
    if (g_ndDesc == NULL) { descBy = "none"; if (game && hf->code_matches(game + G_DESCRIPTOR, G_DESCRIPTOR_PIN)) { g_ndDesc = (NdDescFn)(game + G_DESCRIPTOR); descBy = "game.dll (bytes compared)"; } }
    g_ndUnitOf = hf_fn_UnitFromHandle(mod);
    if (g_ndSetPose != NULL && g_ndDesc != NULL && g_ndUnitOf != NULL) g_ndState = 1;
    hf->log(mod, "nodes: set-local-pose by %s, unit update %s, entity record by %s, unit lookup %s, node names %s (game build %s): %s", poseBy, g_ndUpdate != NULL ? "found" : "NOT found",
        descBy, g_ndUnitOf != NULL ? "found" : "NOT found", g_ndHasNode != NULL ? "checked on the unit" : "not readable (a unit seen spawning as ours is trusted)",
        hf->build_id != NULL ? hf->build_id() : "?",
        g_ndState > 0 ? "the pack's rods and the gun's charge pieces are driven" : "OFF for this session: rods stay in the pack, the gun's lamps stay lit");
    return g_ndState > 0;
}

/* The unit of one of our entities: its reference and address, or 0. kind 0: a pack, 1: a gun. */
static uint32_t OurUnit(HfMod* mod, uint32_t entity, int kind, uintptr_t* at)
{
    static int lines;
    uint8_t* d = entity ? g_ndDesc(entity) : NULL;
    uint32_t e = 0, ref = 0, back = 0;
    if (d == NULL || !Rd(mod, (uintptr_t)d + 0x8u, &e, 4) || e != entity || !Rd(mod, (uintptr_t)d + 0xCu, &ref, 4) || ref == 0 || ref == 0xFFFFFFFFu) return 0;
    void* u = g_ndUnitOf(ref);
    if (u == NULL || !Rd(mod, (uintptr_t)u + 0x8u, &back, 4) || back != ref) return 0;
    /* ours: the unit itself has our first added node where our build put it; without that reading, it was seen spawning as ours */
    int seen = 0, named = -1;
    for (int i = 0; i < 8; i++) seen |= g_ourUnits[kind][i] == ref;
    if (g_ndHasNode != NULL)
    {
        uint32_t name = kind ? FX_NAME0 : ROD_NAME0, want = kind ? (uint32_t)IMP_FX_NODE0 : (uint32_t)IMP_ROD_NODE0;
        named = g_ndHasNode(ref, name) && g_ndNode(ref, name) == want;
    }
    if (named == 0 || (named < 0 && !seen))
    {
        if (lines++ < 6)
            HF_API(mod)->log(mod, "nodes: the %s (entity %u) has unit %08x: %s (seen spawning as ours: %08x %08x %08x %08x): left alone", kind ? "gun" : "pack", entity, ref,
                named == 0 ? "our first node is not on it" : "not seen spawning as ours", g_ourUnits[kind][0], g_ourUnits[kind][1], g_ourUnits[kind][2], g_ourUnits[kind][3]);
        return 0;
    }
    if (!seen && lines++ < 6) HF_API(mod)->log(mod, "nodes: the %s's unit %08x carries our nodes but was not seen spawning (the spawn hook's handle differs): driven", kind ? "gun" : "pack", ref);
    *at = (uintptr_t)u;
    return ref;
}
static void NodesDone(uintptr_t unit)
{
    if (g_ndUpdate != NULL && g_ndWorld != NULL) { uintptr_t w = g_ndWorld(); if (w) g_ndUpdate(w, unit); }
}
/* 0.1.16 (0.1.15 played: "while moving the scope's heat bar moves away from the model"): a pose set on the game thread is a
 * frame behind the gun the hands move (the EXO-K frames' 0.1.0 lesson). Once the render step is hooked (CableTick), every
 * pose of our own pieces (the gun's lamps, bars, dart, ring; the pack's rods and cells) is kept here and set again in
 * each render step, with the unit update after it; until then (or if it cannot be hooked) they are set at once, as before. */
static int g_cabHook;                       /* 0 not tried, 1 the render step is hooked, -1 driven on the game thread */
static volatile LONG g_cabBusy;             /* the render step's lock (the game thread holds it while it changes what the render step reads) */
#define POSEQ_MAX 512                       /* 0.1.63: four players' guns and packs (about 45 pieces each); was 160 */
static struct { uint32_t ref; int32_t node; float pose[16]; } g_poseQ[POSEQ_MAX];
static int g_poseQn, g_poseQLines;
static void PoseLock(void) { while (InterlockedCompareExchange(&g_cabBusy, 1, 0) != 0) Sleep(0); }
static void PoseUnlock(void) { InterlockedExchange(&g_cabBusy, 0); }
static void SetPoseQ(uint32_t ref, int node, const float* pose)
{
    if (g_cabHook <= 0) { g_ndSetPose(ref, node, pose); return; }
    PoseLock();
    int i = 0;
    while (i < g_poseQn && !(g_poseQ[i].ref == ref && g_poseQ[i].node == node)) i++;
    if (i == g_poseQn)
    {
        if (g_poseQn == POSEQ_MAX)
        {
            /* full: forget the other units' poses (a gun or pack left lying somewhere) */
            int k = 0;
            for (int j = 0; j < g_poseQn; j++) if (g_poseQ[j].ref == ref) g_poseQ[k++] = g_poseQ[j];
            g_poseQn = k; i = k;
        }
        if (i < POSEQ_MAX) { g_poseQ[i].ref = ref; g_poseQ[i].node = node; g_poseQn++; }
    }
    if (i < POSEQ_MAX) memcpy(g_poseQ[i].pose, pose, sizeof g_poseQ[i].pose);
    PoseUnlock();
}
static void NodesDoneQ(uintptr_t unit) { if (g_cabHook <= 0) NodesDone(unit); }
/* the render step (lock held): every kept pose again, one unit update per unit; a unit that is gone is forgotten */
static void PoseQApply(HfMod* mod)
{
    enum { MAXU = 16 };
    uint32_t refs[MAXU]; void* units[MAXU]; int nu = 0;
    for (int i = 0; i < g_poseQn; i++)
    {
        int d = 0;
        while (d < nu && refs[d] != g_poseQ[i].ref) d++;
        if (d < nu || nu == MAXU) continue;
        uint32_t back = 0; void* u = g_ndUnitOf(g_poseQ[i].ref);
        refs[nu] = g_poseQ[i].ref; units[nu] = u != NULL && Rd(mod, (uintptr_t)u + 0x8u, &back, 4) && back == g_poseQ[i].ref ? u : NULL;
        if (units[nu] == NULL && g_poseQLines++ < 10) HF_API(mod)->log(mod, "render step: unit %08x is gone; its kept poses are dropped", refs[nu]);
        nu++;
    }
    int k = 0;
    for (int i = 0; i < g_poseQn; i++)
    {
        int d = 0;
        while (d < nu && refs[d] != g_poseQ[i].ref) d++;
        if (d < nu && units[d] == NULL) continue;                        /* the unit is gone: forgotten */
        if (d < nu) g_ndSetPose(g_poseQ[i].ref, g_poseQ[i].node, g_poseQ[i].pose);   /* past the first 16 units: kept, set next time */
        if (k != i) g_poseQ[k] = g_poseQ[i];
        k++;
    }
    g_poseQn = k;
    for (int d = 0; d < nu; d++) if (units[d] != NULL) NodesDone((uintptr_t)units[d]);
}

/* The pack: rod j shows while more than j spare rods are left (the rod nearest your back leaves last). */
static void RodsShow(HfMod* mod, uint32_t spare)
{
    static uint32_t lastRef, lastSpare = 0xFFFFFFFFu; static int calls, lines;
    uintptr_t unit = 0;
    if (!IMP_RODS_LEAVE || !NodesReady(mod)) return;
    uint32_t ref = OurUnit(mod, g_wornPack, 0, &unit);
    if (!ref) return;
    if (ref == lastRef && spare == lastSpare && (++calls & 3)) return;      /* again every 2 s, should the game put a node back */
    for (int j = 0; j < IMP_ROD_NODES; j++)
    {
        if (IMP_STUCK && IMP_CABLE && j == IMP_STUCK_ROD && g_cabHook > 0) continue;   /* 0.1.43: StuckDraw's (render step; it runs for your pack only with the cable on) */
        float pose[16]; float sc = spare > (uint32_t)j ? 1.0f : NODE_GONE;
        memcpy(pose, kRodPose[j], sizeof pose); pose[12] = pose[13] = pose[14] = sc;
        SetPoseQ(ref, IMP_ROD_NODE0 + j, pose);
    }
    NodesDoneQ(unit);
    if ((ref != lastRef || spare != lastSpare) && lines++ < 40)
        HF_API(mod)->log(mod, "pack rods: %u spare -> %u of the pack's 11 rods drawn (pack entity %u, unit %08x)", spare, spare > 11u ? 11u : spare, g_wornPack, ref);
    lastRef = ref; lastSpare = spare;
}

/* The gun: the charge on the sight's meter, the barrel's stage lamps, the capacitor lamps, and the dart's spin.
 * The charge time is the game's own (the WeaponCharge manager's live row of this gun: +0x40 the rows, 40 bytes each, +8
 * the seconds the LAST shot was held, +4 the seconds being held now: 0.1.6 read +8 and showed nothing; the game's charge
 * update 0x73C8F0 raises +4 and zeroes it at the shot). gun 0: the gun left the hands: its lamps go back to rest. */
/* 0.1.12: the same, moved `dy` along the bore and stretched `sy` along it (the dart sliding forward, the hot sleeve) */
static void FxPoseEx(uint32_t ref, int node, float sc, float angle, float dy, float sy)
{
    const float* c = kFxPivot[node - IMP_FX_NODE0]; float cs = cosf(angle), sn = sinf(angle);
    float pose[16] = {cs, 0.0f, -sn, 0.0f, 1.0f, 0.0f, sn, 0.0f, cs, c[0], c[1] + dy, c[2], sc, sc * sy, sc, IMP_FX_F15};
    SetPoseQ(ref, node, pose);
}
static void FxPose(uint32_t ref, int node, float sc, float angle)
{
    const float* c = kFxPivot[node - IMP_FX_NODE0]; float cs = cosf(angle), sn = sinf(angle);
    float pose[16] = {cs, 0.0f, -sn, 0.0f, 1.0f, 0.0f, sn, 0.0f, cs, c[0], c[1], c[2], sc, sc, sc, IMP_FX_F15};
    SetPoseQ(ref, node, pose);
}
/* The rod a reload throws away draws nothing: its five mesh nodes (4, 5, 9, 10, 11: turned a quarter, at the origin) are
 * shrunk, again every tick for 6 s (the throw may write its poses), then it is forgotten. */
static void RodTick(HfMod* mod)
{
    static const float gone[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, NODE_GONE, NODE_GONE, NODE_GONE, 0.0f};
    static const int nodes[5] = {4, 5, 9, 10, 11};
    static uint32_t logged;
    uint32_t ref = g_rodOld, back = 0;
    for (int k = 0; k < 8; k++)   /* 0.1.63: teammates' rods */
    {
        uint32_t r = g_mateRods[k].ref, rb = 0;
        if (r == 0 || GetTickCount64() < g_mateRods[k].until || !NodesReady(mod)) continue;
        void* ru = g_ndUnitOf(r);
        if (ru == NULL || !Rd(mod, (uintptr_t)ru + 0x8u, &rb, 4) || rb != r) { g_mateRods[k].ref = 0; continue; }
        for (int i = 0; i < 5; i++) g_ndSetPose(r, nodes[i], gone);
        NodesDone((uintptr_t)ru);
        if (!g_mateRods[k].hid) { static int said; g_mateRods[k].hid = 1; if (g_mateRods[k].until != 0 && said++ < 20) HF_API(mod)->log(mod, "co-op: a teammate's rod %08x is in his gun: drawn as nothing", r); }
    }
    {
        /* the rod in the hand: drawn only while a reload runs (seated, its tail stood out of the gun's back) */
        static uint32_t hidLog; uint32_t cur = g_rodCur, cb = 0;
        if (cur != 0 && !Reloading() && NodesReady(mod))
        {
            void* cu = g_ndUnitOf(cur);
            if (cu != NULL && Rd(mod, (uintptr_t)cu + 0x8u, &cb, 4) && cb == cur)
            {
                for (int i = 0; i < 5; i++) g_ndSetPose(cur, nodes[i], gone);
                NodesDone((uintptr_t)cu);
                if (hidLog != cur) { hidLog = cur; HF_API(mod)->log(mod, "rod %08x: seated in the gun, drawn as nothing (the gun's own dart shows the round)", cur); }
            }
        }
    }
    if (!IMP_NO_EJECT || ref == 0) return;
    if (GetTickCount64() - g_rodOldAt > 6000u || ref == g_rodCur) { g_rodOld = 0; return; }
    if (!NodesReady(mod)) return;
    void* u = g_ndUnitOf(ref);
    if (u == NULL || !Rd(mod, (uintptr_t)u + 0x8u, &back, 4) || back != ref) { g_rodOld = 0; return; }
    for (int i = 0; i < 5; i++) g_ndSetPose(ref, nodes[i], gone);
    NodesDone((uintptr_t)u);
    if (logged != ref) { logged = ref; HF_API(mod)->log(mod, "reload: the old rod (unit %08x) is thrown away: drawn as nothing", ref); }
}

/* 0.1.11 (user: "progress bars dont work as they should i want solid bars like the railgun and las weapons have"): a
 * meter is one solid bar that grows with the charge: its first cell's node is stretched along the bar from its start
 * (scale `frac x full` on one axis, moved by (scale - 1) x half so the start stays put); the other cells stay hidden.
 * frac 0: nothing drawn. */
static void BarPose(uint32_t ref, int node, const float c[3], int axis, float half, float full, float frac, float f15)
{
    float pose[16] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, c[0], c[1], c[2], 1.0f, 1.0f, 1.0f, f15};
    if (!(frac > 0.01f)) pose[12] = pose[13] = pose[14] = NODE_GONE;
    else { float k = (frac < 1.0f ? frac : 1.0f) * full; pose[12 + axis] = k; pose[9 + axis] += (k - 1.0f) * half; }
    SetPoseQ(ref, node, pose);
}
/* 0.1.9 (user: "same charge meter should be on the backpack as well"): the pack's cells (nodes IMP_CELL_NODE0..: 4 orange
 * cells bottom to top, the red one on top) show the gun's meter. 0.1.11: the orange cells are one solid bar (the
 * first cell stretched up over the four: 41 mm cells, 181 mm in all); `top`: the red cell lit. */
#define IMP_PACKBAR_HALF 0.0205f
#define IMP_PACKBAR_FULL 4.41f
/* 0.1.68: the red over the pack's whole screen, on or off (the red cell, imp_logic.h ImpRedPose) */
static void RedCell(uint32_t ref, int on)
{
    float pose[16];
    if (on) ImpRedPose(kCellPose[IMP_CELL_NODES - 1], pose);
    else { memcpy(pose, kCellPose[IMP_CELL_NODES - 1], sizeof pose); pose[12] = pose[13] = pose[14] = NODE_GONE; }
    SetPoseQ(ref, IMP_CELL_NODE0 + IMP_CELL_NODES - 1, pose);
}
static uint32_t g_packRed;                  /* the pack unit our red is on, or 0 */
static void PackCells(HfMod* mod, float frac, int top, int red, float dt)
{
    static uint32_t lastRef; static float lastFrac = -1.0f, refresh; static int lastTop = -1, lastRed;
    uintptr_t unit = 0;
    if (!IMP_RODS_LEAVE || !NodesReady(mod)) return;
    uint32_t ref = g_wornPack != 0 ? OurUnit(mod, g_wornPack, 0, &unit) : 0;
    if (g_packRed != 0 && g_packRed != ref)
    {   /* the pack came off, or is another one: it does not go on warning */
        void* u = g_ndUnitOf(g_packRed);
        if (u != NULL) { RedCell(g_packRed, 0); NodesDoneQ((uintptr_t)u); }
        g_packRed = 0; lastRef = 0;
    }
    if (!ref) return;
    refresh += dt;
    if (ref == lastRef && frac == lastFrac && top == lastTop && red == lastRed && refresh < 2.0f) return;
    BarPose(ref, IMP_CELL_NODE0, &kCellPose[0][9], 2, IMP_PACKBAR_HALF, IMP_PACKBAR_FULL, frac, kCellPose[0][15]);
    for (int j = 1; j < IMP_CELL_NODES; j++)
    {
        float pose[16]; float sc = j == IMP_CELL_NODES - 1 && top ? 1.0f : NODE_GONE;
        memcpy(pose, kCellPose[j], sizeof pose); pose[12] = pose[13] = pose[14] = sc;
        SetPoseQ(ref, IMP_CELL_NODE0 + j, pose);
    }
    if (red) RedCell(ref, 1);
    g_packRed = red ? ref : 0;
    NodesDoneQ(unit);
    lastRef = ref; lastFrac = frac; lastTop = top; lastRed = red; refresh = 0.0f;
}

/* ---- 0.1.14 the cable (user 12-03: "the backpack to weapon cable connection animation and mechanic, look at how other belt
 * fed options do it"; the GL-28 / Maxigun name a belt unit in a backpack record our Recoilless-copy pack does not have, so
 * the user chose "Our own cable"). The pack carries the locked flat band (60 x 9 mm, rib duty pattern, yellow line) as
 * IMP_CAB_SEGS pieces on nodes of their own, and the Z3 rail-cassette plug on its own node (imp_rod_nodes.h). With our gun
 * in your hands and our pack on your back, the plug leaves its park at the pack's port, arcs over to the gun's socket and
 * seats square (the last stretch straight in along its nose); the band pays out of the port behind it along a sagging
 * curve and turns flat into the plug. Gun down or pack off: it all goes back. Posed in the render step (the EXO-K frames'
 * lesson: the game-thread tick lags the bones by a frame, which would shake a plug sitting in a socket); if that cannot be
 * hooked, on the game thread. Only this machine's own Helldiver: other players' packs keep the plug parked. */
#define CAB_OUT_S 0.7f                      /* seconds from parked to seated */
#define CAB_IN_S 0.5f                       /* and back */
#define CAB_LIFT 0.10f                      /* metres the plug's flight arcs up */
#define CAB_SAG 0.05f                       /* metres the band sags at full reach */
#define CAB_REACH 1.2f                      /* port to socket further than this (a first-person gun far from the body?): not connected */
#define X_RENDER_STEP 0x689BC0u
#define X_RENDER_STEP_PIN "48 83 EC 58 33 C0 4C 8D 05 EB 71 00 01 48 89 44 24 30 48 8D 54 24 40 89 44 24 38 48 81 C1 90 01"
typedef void (*CabStepFn)(void* app);
typedef struct { float x, y, z; } CV;
static CabStepFn g_cabStep;
static HfMod* g_cabMod;

static int g_cabWorn;                       /* PackTick: our pack is on this Helldiver's back (PackWorn 1) */
/* 0.1.19 (user: "co-op ... fix that"): one cable per Helldiver. Slot 0 is yours; 1..3 other players', whose plugging in
 * comes over HellForge's mod channel (their Impaler tells ours, as the EXO-K's squat does) and whose pack and gun are read
 * from their inventory and hands here. */
#define CAB_SLOTS 4
typedef struct
{
    volatile LONG want, packRef, gunRef;    /* the game thread writes these */
    float c;                                /* 0 parked .. 1 seated */
    float seat[12];                         /* the last seated plug frame in the pack's node 13: x, y, z axes, position */
    int haveSeat;
    uint32_t drawnRef;                      /* the pack unit last posed, and whether it was left parked */
    int drawnParked, tooFar;
    float reachPeak;                        /* 0.1.49: the furthest the socket went past CAB_REACH while the cable stayed on */
    int reachOn;                            /* 0.1.49 (review): the cable is on (it lets go past IMP_CAB_REACH_OUT only); 0 again when it is unplugged */
    /* other players' slots: whose, and what their machine said */
    volatile uint32_t avatar;
    volatile LONG plugged;                  /* 1: plugged in (or plugging in) on their machine */
    ULONGLONG heard;                        /* when their last message came (GetTickCount64) */
    /* 0.1.24 the hand connect (your slot only): 0 waiting for a hand at the port, 1 carried, 2 sliding in, 3 given up (flies) */
    int handPhase, handWhich; LONG handRun;
    float handT, handPhaseT, handD0, handLogT, handK0;
    float handFrom[3], handAt[3], handPrev[2], handMin[2];
    /* 0.1.32 the reach (your slot only): which run the plug follows, its last state, where it was when it left the hand */
    LONG reachRun; int reachState, reachHandLost;
    float reachFrom[3], reachFromQ[4];
    float stowW;                            /* 0.1.59: how much of the band runs the holstered way (0 the way round the arm) */
} CabSlot;
static CabSlot g_cs[CAB_SLOTS];
static LARGE_INTEGER g_cabQpf, g_cabLastQpc;
static int g_cabLines;
static volatile LONG g_cabWrapped;          /* 0.1.18: band points pushed out of the body (logged from the game thread) */
static volatile LONG g_cabArmPushed;        /* 0.1.26: band points pushed round the outside of your right arm */
static volatile LONG g_cabRouteMin = 1000;  /* 0.1.26: the least the R route was kept (x1000) since the game thread last looked */
static volatile LONG g_cabSeatOff;          /* 0.1.26: the socket's distance from its carry spot (mm), the largest since last looked */

static CV cv(float x, float y, float z) { CV r = {x, y, z}; return r; }
static CV cvp(const float* p) { return cv(p[0], p[1], p[2]); }
static CV cadd(CV a, CV b) { return cv(a.x + b.x, a.y + b.y, a.z + b.z); }
static CV csub(CV a, CV b) { return cv(a.x - b.x, a.y - b.y, a.z - b.z); }
static CV cmul(CV a, float k) { return cv(a.x * k, a.y * k, a.z * k); }
static float cdot(CV a, CV b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static CV ccross(CV a, CV b) { return cv(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static float clen(CV a) { return sqrtf(cdot(a, a)); }
static CV cnorm(CV a, CV fallback) { float l = clen(a); return l > 1e-6f ? cmul(a, 1.0f / l) : fallback; }
static CV clerp(CV a, CV b, float t) { return cadd(a, cmul(csub(b, a), t)); }
/* a world point / direction into a node's frame (its world pose: rows 0..2 the axes, row 3 the position) */
static CV cin(const float* W, CV p, int point)
{
    CV d = point ? csub(p, cvp(W + 12)) : p, X = cvp(W), Y = cvp(W + 4), Z = cvp(W + 8);
    float xx = cdot(X, X), yy = cdot(Y, Y), zz = cdot(Z, Z);
    if (xx < 1e-12f || yy < 1e-12f || zz < 1e-12f) return p;
    return cv(cdot(d, X) / xx, cdot(d, Y) / yy, cdot(d, Z) / zz);
}
static CV cout(const float* W, CV p, int point)
{
    CV r = cadd(cadd(cmul(cvp(W), p.x), cmul(cvp(W + 4), p.y)), cmul(cvp(W + 8), p.z));
    return point ? cadd(r, cvp(W + 12)) : r;
}
/* 0.1.16 (0.1.15 played, its log: "function UnitWorldPose: not a mapped function" every frame, the plug never left): a node's
 * world pose straight from the unit's scene graph, as the EXO-K frames read theirs (proven on this build): the unit's table
 * +0xE8 gives the graph, its +0x28 the world matrices, 64 bytes a node (rows 0..2 the axes, row 3 the position). HellForge's
 * UnitWorldPose is asked for once, and used if it ever is mapped. Only on the build these offsets were read on. */
typedef uintptr_t (*CabGraphFn)(uintptr_t unit);
static int g_cabBuildOk, g_cabQuiet;
static int CabWorld(HfMod* mod, uint32_t ref, int node, float out[16])
{
    static int asked; static HfFn_UnitWorldPose wpose; static int lines;
    if (!asked) { asked = 1; wpose = hf_fn_UnitWorldPose(mod); HF_API(mod)->log(mod, "cable: world poses %s", wpose != NULL ? "from HellForge's UnitWorldPose" : g_cabBuildOk ? "read from the unit's scene graph (UnitWorldPose is not mapped)" : "NOT readable (no UnitWorldPose, other game build): the plug stays parked"); }
    if (wpose != NULL) { const float* w = wpose(ref, node); if (w == NULL) return 0; memcpy(out, w, 64); }
    else
    {
        if (!g_cabBuildOk) return 0;
        uintptr_t u = (uintptr_t)g_ndUnitOf(ref), table = 0, graph = 0, sg = 0, worlds = 0; uint32_t back = 0;
        if (!u || !Rd(mod, u + 0x8u, &back, 4) || back != ref || !Rd(mod, u, &table, 8) || table < 0x10000 || !Rd(mod, table + 0xE8u, &graph, 8) || graph < 0x10000) return 0;
        if ((sg = ((CabGraphFn)graph)(u)) == 0 || !Rd(mod, sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !Rd(mod, worlds + (uintptr_t)node * 64u, out, 64)) return 0;
    }
    for (int k = 0; k < 3; k++)
    {
        float l = sqrtf(out[4 * k] * out[4 * k] + out[4 * k + 1] * out[4 * k + 1] + out[4 * k + 2] * out[4 * k + 2]);
        if (!(l > 0.5f && l < 2.0f)) { if (!g_cabQuiet && lines++ < 5) HF_API(mod)->log(mod, "cable: unit %08x node %d world pose does not look like one (axis %d length %.3f)", ref, node, k, (double)l); return 0; }
    }
    return 1;
}
static void CabPose(uint32_t ref, int node, CV x, CV y, CV z, CV at, float sy, float sc)
{
    float pose[16] = {x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z, at.x, at.y, at.z, sc, sc * sy, sc, kCabRest[15]};
    g_ndSetPose(ref, node, pose);
}

/* ---- 0.1.24 the hand connect (user picked "Helldiver's hand does it"). The engine's unit API, [[game+0x3326308]+0x18], as
 * EXO-K uses it on this build: +0x350 event(unit, name) -> has it, +0x370 trigger(unit, name) (its landing squat), +0x6D0
 * has_node(unit, name), +0x6D8 node_index(unit, name) (its frames). Your Helldiver's body unit = its entity record +0xC
 * (+0x14 bit 0 set). The reload animations are the reach-to-the-backpack ones of the game's backpack weapons; their event
 * names hash (Murmur64A >> 32, checked on land_medium = 47F619C5) to the wielder events in those weapons' reload records. */
#define HAND_R 0x248004F5u                  /* r_hand (EXO-K's bone table) */
#define HAND_L 0x5C0C68D3u                  /* l_hand */
static const struct { uint32_t name; const char* label; } kHandAnims[4] = {
    {0xBB64FCB9u, "reload_recoilless"}, {0x633F7174u, "reload_autocannon"}, {0xEF137CB7u, "reload_autocannon_fast"}, {0x25EE10D7u, "reload_mg"}};
typedef uintptr_t (*HandEventFn)(uintptr_t unit, uintptr_t name, uintptr_t c, uintptr_t d, uintptr_t a5, uintptr_t a6);
typedef uint8_t (*HandHasNodeFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*HandNodeIndexFn)(uint32_t unit, uint32_t name);
static volatile LONG g_handAnim = IMP_HAND_ANIM;   /* the animation (the test key cycles it) */
static volatile LONG g_handRef;                    /* your Helldiver's body unit (game thread) */
static volatile LONG g_handIdx[2] = {-1, -1};      /* its r_hand, l_hand node indices */
static volatile LONG g_handGo;                     /* 1: a hand connect runs (PackTick starts it, CabDraw ends it) */
static volatile LONG g_handSeated;                 /* CabDraw: the plug reached its socket (PackTick takes it) */
static volatile LONG g_handLog;                    /* connects whose hand path is logged */
#define ARM_SHOULDER 0x1620B2CEu            /* r_shoulder (Dual-Wield's bone table): the upper arm's start */
#define ARM_ELBOW 0x31E34DACu               /* r_elbow */
static volatile LONG g_armIdx[2] = {-1, -1};       /* 0.1.26: your Helldiver's r_shoulder, r_elbow node indices (the cable keeps outside the arm) */

static int HandCode(uintptr_t p)
{
    static uintptr_t exe; static size_t exeSize;
    if (!exe) { exe = (uintptr_t)GetModuleHandleA(NULL); IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew); exeSize = nt->OptionalHeader.SizeOfImage; }
    return p > exe && p - exe < exeSize;
}
static uintptr_t HandUnits(HfMod* mod)
{
    uintptr_t game = HF_API(mod)->module_base != NULL ? HF_API(mod)->module_base("game.dll", NULL) : 0; uint64_t engine = 0, units = 0;
    if (!game || !Rd(mod, game + 0x3326308u, &engine, 8) || engine < 0x10000 || !Rd(mod, (uintptr_t)engine + 0x18u, &units, 8) || units < 0x10000) return 0;
    return (uintptr_t)units;
}
static uintptr_t HandSlot(HfMod* mod, uintptr_t units, uint32_t off)
{
    uint64_t f = 0;
    return units && Rd(mod, units + off, &f, 8) && HandCode((uintptr_t)f) ? (uintptr_t)f : 0;
}
/* Your Helldiver's body unit and its two hands' node indices (looked up again when the unit changes). 1: both hands known. */
static int HandResolve(HfMod* mod, uint32_t avatar)
{
    static int lines;
    uint8_t* d = avatar && g_ndDesc ? g_ndDesc(avatar) : NULL; uint32_t e = 0, flags = 0, ref = 0;
    if (d == NULL || !Rd(mod, (uintptr_t)d + 0x8u, &e, 4) || e != avatar || !Rd(mod, (uintptr_t)d + 0x14u, &flags, 4) || !(flags & 1u) ||
        !Rd(mod, (uintptr_t)d + 0xCu, &ref, 4) || ref == 0 || ref == 0xFFFFFFFFu) return 0;
    if ((uint32_t)g_handRef == ref && g_handIdx[0] >= 0 && g_handIdx[1] >= 0 && g_armIdx[0] >= 0 && g_armIdx[1] >= 0) return 1;
    if ((uint32_t)g_handRef == ref && g_handIdx[0] >= 0 && g_handIdx[1] >= 0) { static uint32_t triedRef; if (triedRef == ref) return 1; triedRef = ref; }
    uintptr_t units = HandUnits(mod), has = HandSlot(mod, units, 0x6D0u), idx = HandSlot(mod, units, 0x6D8u);
    int32_t r = -1, l = -1, sh = -1, el = -1;
    if (has && idx)
    {
        if (((HandHasNodeFn)has)(ref, ARM_SHOULDER)) sh = (int32_t)((HandNodeIndexFn)idx)(ref, ARM_SHOULDER);
        if (((HandHasNodeFn)has)(ref, ARM_ELBOW)) el = (int32_t)((HandNodeIndexFn)idx)(ref, ARM_ELBOW);
        if (sh > 1024) sh = -1;
        if (el > 1024) el = -1;
        if (((HandHasNodeFn)has)(ref, HAND_R)) r = (int32_t)((HandNodeIndexFn)idx)(ref, HAND_R);
        if (((HandHasNodeFn)has)(ref, HAND_L)) l = (int32_t)((HandNodeIndexFn)idx)(ref, HAND_L);
        if (r > 1024) r = -1;
        if (l > 1024) l = -1;
    }
    InterlockedExchange(&g_handIdx[0], r); InterlockedExchange(&g_handIdx[1], l); InterlockedExchange(&g_armIdx[0], sh); InterlockedExchange(&g_armIdx[1], el);
    InterlockedExchange(&g_handRef, (LONG)ref);
    if (lines++ < 6) HF_API(mod)->log(mod, "hand: your Helldiver %u, body unit %08x: r_hand node %d, l_hand node %d, r_shoulder %d, r_elbow %d%s", avatar, ref, r, l, sh, el,
        !has || !idx ? " (the engine's node calls do not read)" : r < 0 || l < 0 ? " (a hand is missing: the plug flies over by itself)" : "");
    return r >= 0 && l >= 0;
}
/* The animation on your Helldiver: 1 fired, 0 no such event, -1 the engine's calls do not read. */
static int HandFire(HfMod* mod, uint32_t ref, uint32_t name)
{
    uintptr_t units = HandUnits(mod), has = HandSlot(mod, units, 0x350u), trig = HandSlot(mod, units, 0x370u);
    if (!ref || !has || !trig) return -1;
    uint32_t answer = (uint32_t)((HandEventFn)has)(ref, name, 0, 0, 0, 0);
    if (answer == 0 || answer == 0xFFFFFFFFu) return 0;
    ((HandEventFn)trig)(ref, name, 0, 0, 0, 0);
    return 1;
}
static DWORD WINAPI HandBeeps(LPVOID n) { for (int i = 0; i < (int)(INT_PTR)n; i++) { Beep(1200, 90); Sleep(70); } return 0; }
static void HandTestKey(HfMod* mod)
{
    static int was;
    if (!IMP_HAND_PLUG || !IMP_HAND_TEST) return;
    DWORD id = 0; GetWindowThreadProcessId(GetForegroundWindow(), &id);
    int down = id == GetCurrentProcessId() && (GetAsyncKeyState(IMP_HAND_TEST_KEY) & 0x8000) != 0;
    if (down && !was)
    {
        LONG a = (g_handAnim + 1) % 4; InterlockedExchange(&g_handAnim, a); InterlockedExchange(&g_handLog, 0);
        HF_API(mod)->log(mod, "hand TEST %ld: the connect now plays %s (%08x)", (long)a + 1, kHandAnims[a].label, kHandAnims[a].name);
        HANDLE t = CreateThread(NULL, 0, HandBeeps, (LPVOID)(INT_PTR)(a + 1), 0, NULL);
        if (t) CloseHandle(t);
    }
    was = down;
}

/* 0.1.27: your right arm's r_shoulder, r_elbow, r_hand positions in the pack's frame (Pc: the pack node's world pose) */
static int CabArmBones(HfMod* mod, const float* Pc, CV bp[3])
{
    uint32_t bref = (uint32_t)g_handRef; int bi[3] = {(int)g_armIdx[0], (int)g_armIdx[1], (int)g_handIdx[0]};
    if (bref == 0) return 0;
    for (int b = 0; b < 3; b++) { float W[16]; if (bi[b] < 0 || !CabWorld(mod, bref, bi[b], W)) return 0; bp[b] = cin(Pc, cvp(W + 12), 1); }
    return 1;
}
/* the side of the arm segment a -> b away from the torso's axis (a little up), for a point there */
static CV CabArmOut(CV a, CV b)
{
    CV axis = cnorm(csub(b, a), cv(0, -1, 0)), m = clerp(a, b, 0.5f), o = csub(m, cv(IMP_BODY_X, IMP_BODY_Y, m.z));
    o = cnorm(csub(o, cmul(axis, cdot(o, axis))), cv(-1, 0, 0));
    CV u = cv(0, 0, 1); u = csub(u, cmul(axis, cdot(u, axis)));
    return cnorm(cadd(o, cmul(u, IMP_ARM_UP)), o);
}

/* 0.1.28 the pose capture (for the reach-back animation, user: "bringing the hand back to plug it", "make the animation look
 * natural"): your Helldiver's skeleton (every node's local and world pose, the body unit's scene graph +0x20 / +0x28) with
 * the pack's node 13 and the gun's node 9 world poses, written to the log three times: plugged in and still for 3 s, and
 * 0.4 s / 1.0 s into a reload. The mock-up builds the animation on exactly this pose. 'pose cap' lines. */
static volatile LONG g_capRel;              /* the game thread: a reload runs */
static void CapLine(HfMod* mod, int cap, const char* what, int n, const float* m)
{
    HF_API(mod)->log(mod, "pose cap %d %s %d: %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f", cap, what, n,
        (double)m[0], (double)m[1], (double)m[2], (double)m[3], (double)m[4], (double)m[5], (double)m[6], (double)m[7],
        (double)m[8], (double)m[9], (double)m[10], (double)m[11], (double)m[12], (double)m[13], (double)m[14], (double)m[15]);
}
static void CapTick(HfMod* mod, CabSlot* S, float dt, uint32_t pref, uint32_t gref)
{
    static int done[3]; static float idleT, relT;
    if (!IMP_POSE_CAP || S->c < 1.0f || gref == 0) { idleT = relT = 0.0f; return; }
    int which = -1;
    if (!g_capRel) { relT = 0.0f; idleT += dt; if (idleT > 3.0f && !done[0]) which = 0; }
    else
    {
        float was = relT; idleT = 0.0f; relT += dt;
        if (was < 0.4f && relT >= 0.4f && !done[1]) which = 1; else if (was < 1.0f && relT >= 1.0f && !done[2]) which = 2;
    }
    if (which < 0) return;
    done[which] = 1;
    uint32_t bref = (uint32_t)g_handRef, back = 0;
    uintptr_t u = bref ? (uintptr_t)g_ndUnitOf(bref) : 0, table = 0, graph = 0, sg = 0, locals = 0, worlds = 0;
    if (!u || !Rd(mod, u + 0x8u, &back, 4) || back != bref || !Rd(mod, u, &table, 8) || table < 0x10000 || !Rd(mod, table + 0xE8u, &graph, 8) || !HandCode(graph) ||
        (sg = ((CabGraphFn)graph)(u)) == 0 || !Rd(mod, sg + 0x20u, &locals, 8) || !Rd(mod, sg + 0x28u, &worlds, 8) || locals < 0x10000 || worlds < 0x10000)
    { HF_API(mod)->log(mod, "pose cap %d: your Helldiver's scene graph does not read (body unit %08x)", which, bref); return; }
    float P[16], G[16];
    HF_API(mod)->log(mod, "pose cap %d BEGIN (%s): body unit %08x, r_hand %ld l_hand %ld r_shoulder %ld r_elbow %ld", which, which == 0 ? "plugged in, still" : which == 1 ? "0.4 s into a reload" : "1.0 s into a reload",
        bref, (long)g_handIdx[0], (long)g_handIdx[1], (long)g_armIdx[0], (long)g_armIdx[1]);
    if (CabWorld(mod, pref, IMP_CAB_PARENT, P)) CapLine(mod, which, "packW", IMP_CAB_PARENT, P);
    if (CabWorld(mod, gref, 9, G)) CapLine(mod, which, "gunW", 9, G);
    if (CabWorld(mod, gref, 0, G)) CapLine(mod, which, "gunW", 0, G);
    for (int n = 0; n < IMP_POSE_CAP_NODES; n++)
    {
        float L[16], W[16];
        if (!Rd(mod, locals + (uintptr_t)n * 64u, L, 64) || !Rd(mod, worlds + (uintptr_t)n * 64u, W, 64)) break;
        CapLine(mod, which, "L", n, L); CapLine(mod, which, "W", n, W);
    }
    HF_API(mod)->log(mod, "pose cap %d END", which);
}

/* ---- 0.1.32 the plug-in reach (imp_reach.h; user approved the mock-up 12-05, "Build it in") ----------------------------------
 * The clip goes into the engine's own transform solve of your Helldiver, as Dual-Wield's pose does (proven on this build): the
 * scene update solves each unit's locals into worlds with exe+0x596600 (the job solve: your Helldiver in a mission) or
 * exe+0x596F80 (the serial list, UpdateUnit), arguments (hdr, locals, types, worlds, p5), node count at [hdr], changed-node
 * bits at [hdr+0x40]. The game's animation has written the locals just before, so the clip rides on this frame's pose.
 * Both are hooked through HellForge's chain (Dual-Wield hooks the same two: each calls the next). Only your Helldiver (its
 * worlds pointer) is touched, only while a reach runs. The game thread starts it (the R press), CabDraw runs the plug on the
 * same clock, and a stow, the pack coming off or another gun stops it (faded out). */
#define X_SOLVE 0x596F80u
#define X_SOLVE_PIN "48 8B C4 4C 89 48 20 4C 89 40 18 55 41 57 48 8D A8 D8 FD FF FF 48 81 EC 18 03 00 00"
#define X_JOB_SOLVE 0x596600u
#define X_JOB_SOLVE_PIN "48 8B C4 4C 89 48 20 55 41 54 48 8D A8 A8 FE FF FF 48 81 EC 48 02 00 00"
typedef void (*ReachSolveFn)(uintptr_t hdr, uintptr_t locals, uintptr_t types, uintptr_t worlds, uintptr_t p5);
static ReachSolveFn g_reachSolveOrig, g_reachJobOrig;
static int g_reachHooks;                    /* bit 0 the serial solve, bit 1 the job solve; -1 tried, none */
static ImpReachState g_reach;               /* node[] and the bases (under g_reachBusy) */
static volatile LONG64 g_reachStart;        /* QueryPerformanceCounter of the R press; 0: no reach */
static volatile LONG64 g_reachStop;         /* ... of a stop (fading out); 0: none */
static volatile LONG64 g_reachWorlds;       /* your Helldiver's world poses (its scene graph +0x28): the solve's 4th argument */
static volatile LONG g_reachRun, g_reachGun, g_reachPack, g_reachBusy, g_reachSolves, g_reachEnds;
static uint32_t g_reachRef;                 /* the body unit the nodes were looked up on */
static int g_reachNodes;                    /* how many of the clip's bones it has */
static LARGE_INTEGER g_reachQpf;
static int g_reachLines;
static float ReachSeconds(LONG64 now, LONG64 at) { return g_reachQpf.QuadPart ? (float)((double)(now - at) / (double)g_reachQpf.QuadPart) : 0.0f; }
static void ReachLock(void) { while (InterlockedCompareExchange(&g_reachBusy, 1, 0) != 0) Sleep(0); }
static void ReachUnlock(void) { InterlockedExchange(&g_reachBusy, 0); }
static void ReachApply(uintptr_t hdr, uintptr_t locals, uintptr_t worlds)   /* any solve thread */
{
    LONG64 start = g_reachStart;
    if (start == 0 || worlds == 0 || worlds != (uintptr_t)g_reachWorlds || hdr < 0x10000 || locals < 0x10000) return;
    if (InterlockedCompareExchange(&g_reachBusy, 1, 0) != 0) return;   /* the game thread is setting a run up: this frame as the game has it */
    if (g_reachStart == start)
    {
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        LONG64 stop = g_reachStop;
        float t = ReachSeconds(now.QuadPart, start), sa = stop ? ReachSeconds(now.QuadPart, stop) : -1.0f, w = ImpReachWeight(t, sa);
        uint32_t count = *(const uint32_t*)hdr;
        uint32_t* bits = *(uint32_t* const*)(hdr + 0x40u);
        if (count > 0 && count < 4096u && ImpReachApply(&g_reach, (float*)locals, count, (uintptr_t)bits >= 0x10000 ? bits : NULL, t, w) > 0) InterlockedIncrement(&g_reachSolves);
        if (w <= 0.0f && (t >= IMP_REACH_T_END || (stop && sa >= IMP_REACH_ABORT_S))) { InterlockedCompareExchange64(&g_reachStart, 0, start); InterlockedIncrement(&g_reachEnds); }
    }
    InterlockedExchange(&g_reachBusy, 0);
}
static void ReachSolveDetour(uintptr_t hdr, uintptr_t locals, uintptr_t types, uintptr_t worlds, uintptr_t p5)
{
    ReachApply(hdr, locals, worlds);
    g_reachSolveOrig(hdr, locals, types, worlds, p5);
}
static void ReachJobDetour(uintptr_t hdr, uintptr_t locals, uintptr_t types, uintptr_t worlds, uintptr_t p5)
{
    ReachApply(hdr, locals, worlds);
    g_reachJobOrig(hdr, locals, types, worlds, p5);
}
/* the game thread, once (from CableTick, the build checked): both solves hooked if their bytes are the ones read on 11-28 */
static void ReachHook(HfMod* mod, uintptr_t exe)
{
    const HfApi* hf = HF_API(mod);
    if (g_reachHooks != 0 || !IMP_REACH) return;
    g_reachHooks = -1; QueryPerformanceFrequency(&g_reachQpf);
    if (!exe || hf->size < offsetof(HfApi, hook_ex) + sizeof(void*) || hf->hook_ex == NULL) { hf->log(mod, "reach: the engine's solve cannot be hooked here (other build or HellForge): the plug flies over by itself"); return; }
    int h = 0;
    if (hf->code_matches(exe + X_JOB_SOLVE, X_JOB_SOLVE_PIN) && hf->hook_ex(mod, exe + X_JOB_SOLVE, (void*)ReachJobDetour, (void**)&g_reachJobOrig, 0) == 0 && g_reachJobOrig) h |= 2;
    if (hf->code_matches(exe + X_SOLVE, X_SOLVE_PIN) && hf->hook_ex(mod, exe + X_SOLVE, (void*)ReachSolveDetour, (void**)&g_reachSolveOrig, 0) == 0 && g_reachSolveOrig) h |= 1;
    g_reachHooks = h ? h : -1;
    hf->log(mod, "reach: the engine's transform solve: job solve exe+0x%X %s, serial solve exe+0x%X %s%s", X_JOB_SOLVE, h & 2 ? "hooked" : "NOT hooked", X_SOLVE, h & 1 ? "hooked" : "NOT hooked",
        h ? " (shared through HellForge's chain: Dual-Wield's hook on them still runs)" : ": the plug flies over by itself");
}
/* your Helldiver's world poses pointer (the solve's 4th argument), from its scene graph as CapTick reads it; 0 not readable */
static uintptr_t ReachWorlds(HfMod* mod, uint32_t bref)
{
    uint32_t back = 0;
    uintptr_t u = bref ? (uintptr_t)g_ndUnitOf(bref) : 0, table = 0, graph = 0, sg = 0, worlds = 0;
    if (!u || !Rd(mod, u + 0x8u, &back, 4) || back != bref || !Rd(mod, u, &table, 8) || table < 0x10000 || !Rd(mod, table + 0xE8u, &graph, 8) || !HandCode(graph) ||
        (sg = ((CabGraphFn)graph)(u)) == 0 || !Rd(mod, sg + 0x28u, &worlds, 8) || worlds < 0x10000) return 0;
    return worlds;
}
/* The game thread, at the R press: the clip starts on your Helldiver (1), or it cannot (0: the plug flies over as before). */
static int ReachBegin(HfMod* mod, uint32_t avatar, uint32_t gref, uint32_t pref)
{
    const HfApi* hf = HF_API(mod);
    if (!IMP_REACH || g_reachHooks <= 0 || gref == 0 || pref == 0) return 0;
    if (!HandResolve(mod, avatar)) { if (g_reachLines++ < 20) hf->log(mod, "reach: your Helldiver's hands are not found: the plug flies over"); return 0; }
    uint32_t bref = (uint32_t)g_handRef;
    if (bref != g_reachRef)
    {
        uintptr_t units = HandUnits(mod), has = HandSlot(mod, units, 0x6D0u), idx = HandSlot(mod, units, 0x6D8u);
        int16_t nd[IMP_REACH_BONES]; int found = 0, arms = 1;
        for (int b = 0; b < IMP_REACH_BONES; b++)
        {
            uint32_t id = (uint32_t)(hgi_name_id(kReachName[b]) >> 32), n = 0xFFFFFFFFu;
            if (has && idx && ((HandHasNodeFn)has)(bref, id)) n = ((HandNodeIndexFn)idx)(bref, id);
            nd[b] = n < 1024u ? (int16_t)n : (int16_t)-1;
            found += nd[b] >= 0;
            if (b >= 5 && b <= 16 && nd[b] < 0) arms = 0;   /* r_clavicle .. attach_hand_r: the reach itself */
        }
        if (g_reachLines++ < 20) hf->log(mod, "reach: your Helldiver (body unit %08x): %d of %d bones found (r_hand node %d, attach_hand_r node %d)%s", bref, found, IMP_REACH_BONES,
            (int)nd[10], (int)nd[16], arms ? "" : ": an arm bone is missing, the plug flies over");
        if (!arms) return 0;
        ReachLock(); memcpy(g_reach.node, nd, sizeof nd); ImpReachReset(&g_reach); ReachUnlock();
        g_reachRef = bref; g_reachNodes = found;
    }
    uintptr_t worlds = ReachWorlds(mod, bref);
    if (!worlds) { if (g_reachLines++ < 20) hf->log(mod, "reach: your Helldiver's scene graph does not read: the plug flies over"); return 0; }
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    ReachLock();
    InterlockedExchange64(&g_reachWorlds, (LONG64)worlds); InterlockedExchange(&g_reachGun, (LONG)gref); InterlockedExchange(&g_reachPack, (LONG)pref);
    InterlockedExchange64(&g_reachStop, 0); InterlockedExchange(&g_reachSolves, 0);
    LONG run = InterlockedIncrement(&g_reachRun); if (run == 0) run = InterlockedIncrement(&g_reachRun);   /* before the start (CabDraw reads unlocked) */
    InterlockedExchange64(&g_reachStart, now.QuadPart == 0 ? 1 : now.QuadPart);
    ReachUnlock();
    if (IMP_REACH_LOG && g_reachLines++ < 60) hf->log(mod, "reach %ld: the right hand goes back for the plug (%.2f s; plug in the hand at %.2f s, in the socket at %.2f s)", (long)run,
        (double)IMP_REACH_T_END, (double)(IMP_REACH_T_OUT + IMP_REACH_SLIDE), (double)(IMP_REACH_T_IN + IMP_REACH_SLIDE_IN));
    return 1;
}
/* any thread: the running reach fades out (IMP_REACH_ABORT_S) */
static void ReachStop(HfMod* mod, const char* why)
{
    if (g_reachStart == 0 || g_reachStop != 0) return;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    if (InterlockedCompareExchange64(&g_reachStop, now.QuadPart == 0 ? 1 : now.QuadPart, 0) == 0 && IMP_REACH_LOG && g_reachLines++ < 60)
        HF_API(mod)->log(mod, "reach %ld: stopped (%s), %.2f s in: fading back to the game's pose", (long)g_reachRun, why, (double)ReachSeconds(now.QuadPart, g_reachStart));
}
/* the game thread, every tick: the worlds pointer kept current while a reach runs; the end logged; a reach the solve never
 * sees (your Helldiver solved elsewhere) given up */
static void ReachTick(HfMod* mod)
{
    static LONG ends; static int quiet;
    if (!IMP_REACH || g_reachHooks <= 0) return;
    LONG64 start = g_reachStart;
    if (start != 0 && g_reachRef != 0)
    {
        uintptr_t w = ReachWorlds(mod, g_reachRef);
        if (w && w != (uintptr_t)g_reachWorlds) InterlockedExchange64(&g_reachWorlds, (LONG64)w);
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        float el = ReachSeconds(now.QuadPart, start);
        /* 0.1.32 review: past the end, first a stop, so a solve that still comes fades our bones back (fingers and attach_hand_r
         * are not re-written by the game); the hard give-up (bones left as they are) only when no solve came for 2 s more */
        if (el > IMP_REACH_T_END + 2.0f && g_reachStop == 0) ReachStop(mod, "the clip ran past its end");
        if (el > IMP_REACH_T_END + 4.0f && InterlockedCompareExchange64(&g_reachStart, 0, start) == start && quiet++ < 10)
            HF_API(mod)->log(mod, "reach %ld: the engine's solve never showed your Helldiver (%ld solves played): given up", (long)g_reachRun, (long)g_reachSolves);
    }
    LONG e = g_reachEnds;
    if (e != ends) { ends = e; if (IMP_REACH_LOG && g_reachLines++ < 60) HF_API(mod)->log(mod, "reach %ld: done, played in %ld solves of your Helldiver (%d of %d bones)", (long)g_reachRun, (long)g_reachSolves, g_reachNodes, IMP_REACH_BONES); }
}
/* plug frames as quaternions (rows x y z), for the blends */
static void CabQuat(CV x, CV y, CV z, float q[4]) { float R[9] = {x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z}; ImpReachQuatOf(R, q); }
static void CabRows(const float q[4], CV* x, CV* y, CV* z) { float R[9]; ImpReachRot(q, R); *x = cvp(R); *y = cvp(R + 3); *z = cvp(R + 6); }
static void CabQMix(const float a[4], const float b[4], float w, float out[4])
{
    float d = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3], s = d < 0.0f ? -1.0f : 1.0f;
    for (int k = 0; k < 4; k++) out[k] = a[k] * (1.0f - w) + b[k] * s * w;
    ImpReachQNorm(out);
}

/* One pass: the plug and the band where `c` puts them. P: the pack's node 13 world pose, G: the gun's node 9 (NULL: from
 * the last seated frame). */
static void CabDraw(HfMod* mod, CabSlot* S, float dt)
{
    const HfApi* hf = HF_API(mod);
    uint32_t pref = (uint32_t)S->packRef, gref = (uint32_t)S->gunRef, back = 0;
    int want = (int)S->want, havePc = 0;
    float Pc[16];
    if (pref == 0 || g_ndSetPose == NULL) return;
    void* pu = g_ndUnitOf(pref);
    if (pu == NULL || !Rd(mod, (uintptr_t)pu + 0x8u, &back, 4) || back != pref) return;
    if (!want || gref == 0) { S->reachOn = 0; S->reachPeak = 0.0f; }   /* review 0.1.49: unplugged: the next plug-in needs the near limit again */
    if (want && gref != 0)
    {
        float Gc[16];
        if ((havePc = CabWorld(mod, pref, IMP_CAB_PARENT, Pc)) != 0 && CabWorld(mod, gref, 9, Gc))
        {
            CV s[4];
            for (int k = 0; k < 3; k++) s[k] = cnorm(cin(Pc, cout(Gc, cvp(kPlugInGun + 3 * k), 0), 0), cv(k == 0, k == 1, k == 2));
            s[3] = cin(Pc, cout(Gc, cvp(kPlugInGun + 9), 1), 1);
            float reach = clen(csub(s[3], cvp(kCabPort)));
            /* 0.1.49 (play 12-08: every melee swing took the socket 1.21-1.28 m out and the cable dropped to its park and came
             * back): on below CAB_REACH, off only past IMP_CAB_REACH_OUT (imp_logic.h ImpCabReachOk) */
            if (ImpCabReachOk(reach, !S->reachOn, CAB_REACH, IMP_CAB_REACH_OUT))
            {
                for (int k = 0; k < 4; k++) memcpy(S->seat + 3 * k, &s[k], 12);
                S->haveSeat = 1; S->reachOn = 1;
                if (S->tooFar) { S->tooFar = 0; if (g_cabLines++ < 20) hf->log(mod, "cable: the socket is %.2f m from the port: connecting", (double)reach); }
                if (reach >= CAB_REACH) { if (reach > S->reachPeak) S->reachPeak = reach; }
                else if (S->reachPeak > 0.0f)
                {
                    static int peakLines;
                    if (S == &g_cs[0] && peakLines++ < 16)
                        hf->log(mod, "cable: the socket went out to %.2f m from the port (a melee swing?) and the cable stayed on (it lets go past %.1f m)", (double)S->reachPeak, (double)IMP_CAB_REACH_OUT);
                    S->reachPeak = 0.0f;
                }
            }
            else
            {
                float lim = S->reachOn ? IMP_CAB_REACH_OUT : CAB_REACH;
                want = 0; S->reachPeak = 0.0f; S->reachOn = 0;
                if (!S->tooFar) { S->tooFar = 1; if (g_cabLines++ < 20) hf->log(mod, "cable: the gun's socket is %.2f m from the pack's port (over %.1f): left parked", (double)reach, (double)lim); }
            }
        }
    }
    if (!S->haveSeat) want = 0;
    CV up = cvp(kCabUp);
    CV pX = cvp(kPlugPark), pZ = cvp(kPlugPark + 6), pO = cvp(kPlugPark + 9);          /* y follows: z x x */
    CV sX = cvp(S->seat), sZ = cvp(S->seat + 6), sO = cvp(S->seat + 9);
    if (!S->haveSeat) { sX = pX; sZ = pZ; sO = pO; }
    /* ---- 0.1.24 the hand connect (your slot): PackTick starts a run (g_handGo) with a reach-back animation. Phase 0: the plug
     * waits in its park until a hand comes to it (within IMP_HAND_GRAB_R, or its closest pass within IMP_HAND_GRAB_FAR); 1: it
     * rides that hand, turning from its park's way to the socket's as the hand nears the socket; 2: from where the hand let it
     * go (at the socket, its closest pass there, or IMP_HAND_MAX_S) it slides home; 4 done. 3: no hand came in IMP_HAND_GRAB_S:
     * it flies over as before. Hands: your Helldiver's r_hand / l_hand world positions, into the pack's frame. */
    int hand = 0; float hk = 0.0f, hc = 0.0f; CV hat = pO;
    if (IMP_HAND_PLUG && S == &g_cs[0])
    {
        LONG run = g_handGo;
        if (run != 0 && run != S->handRun)
        {
            S->handRun = run; S->handPhase = S->c > 0.5f ? 3 : 0; S->handWhich = -1; S->handT = S->handPhaseT = S->handLogT = 0.0f;
            S->handPrev[0] = S->handPrev[1] = S->handMin[0] = S->handMin[1] = 99.0f;
            if (S->handPhase == 3 && g_cabLines++ < 60) hf->log(mod, "hand: the plug is already out of its park: it flies in");
        }
        if (run != 0 && run == S->handRun && S->handPhase < 3 && want && S->haveSeat)
        {
            CV hp[2]; int ok[2]; float dP[2] = {99.0f, 99.0f}, dS[2] = {99.0f, 99.0f};
            uint32_t bref = (uint32_t)g_handRef;
            for (int k = 0; k < 2; k++)
            {
                float W[16]; int ix = (int)g_handIdx[k];
                ok[k] = havePc && bref != 0 && ix >= 0 && CabWorld(mod, bref, ix, W);
                hp[k] = ok[k] ? cin(Pc, cvp(W + 12), 1) : pO;
                if (ok[k]) { dP[k] = clen(csub(hp[k], pO)); dS[k] = clen(csub(hp[k], sO)); if (dP[k] < S->handMin[k]) S->handMin[k] = dP[k]; }
            }
            S->handT += dt; S->handPhaseT += dt; S->handLogT += dt;
            if (g_handLog < 3 && S->handLogT >= 0.1f)
            {
                S->handLogT = 0.0f;
                hf->log(mod, "hand path %.2f s phase %d: r (%.2f %.2f %.2f) port %.2f seat %.2f | l (%.2f %.2f %.2f) port %.2f seat %.2f%s", (double)S->handT, S->handPhase,
                    (double)hp[0].x, (double)hp[0].y, (double)hp[0].z, (double)dP[0], (double)dS[0], (double)hp[1].x, (double)hp[1].y, (double)hp[1].z, (double)dP[1], (double)dS[1],
                    ok[0] && ok[1] ? "" : " (a hand's pose does not read)");
            }
            if (S->handPhase == 0)
            {
                for (int k = 0; k < 2 && S->handWhich < 0; k++)
                    if (ok[k] && (dP[k] < IMP_HAND_GRAB_R || (dP[k] < IMP_HAND_GRAB_FAR && dP[k] > S->handPrev[k] + 0.002f))) S->handWhich = k;
                for (int k = 0; k < 2; k++) S->handPrev[k] = dP[k];
                if (S->handWhich >= 0)
                {
                    int k = S->handWhich;
                    S->handPhase = 1; S->handPhaseT = 0.0f; S->handD0 = dS[k] > 0.05f ? dS[k] : 0.05f; S->handPrev[0] = dS[k];
                    memcpy(S->handAt, &hp[k], 12);
                    if (g_cabLines++ < 60) hf->log(mod, "hand: the %s hand took the plug %.2f m from its park, %.2f s in (%.2f m from the socket)", k ? "left" : "right", (double)dP[k], (double)S->handT, (double)dS[k]);
                }
                else if (S->handT > IMP_HAND_GRAB_S)
                {
                    S->handPhase = 3; InterlockedIncrement(&g_handLog);
                    if (g_cabLines++ < 60) hf->log(mod, "hand: no hand came to the plug in %.1f s (closest: right %.2f m, left %.2f m): it flies in by itself", (double)IMP_HAND_GRAB_S, (double)S->handMin[0], (double)S->handMin[1]);
                }
            }
            if (S->handPhase == 1)
            {
                int k = S->handWhich;
                if (ok[k]) memcpy(S->handAt, &hp[k], 12);
                CV h = cvp(S->handAt);
                float d = clen(csub(h, sO)), take = S->handPhaseT / IMP_HAND_TAKE_S;
                take = take > 1.0f ? 1.0f : take; take = take * take * (3.0f - 2.0f * take);
                hk = 1.0f - d / S->handD0; hk = hk < 0.0f ? 0.0f : hk > 1.0f ? 1.0f : hk;
                hat = clerp(pO, h, take);
                int let = d < IMP_HAND_SEAT_R ? 1 : (d < IMP_HAND_GRAB_FAR && d > S->handPrev[0] + 0.002f && S->handPhaseT > 0.25f) ? 2 : S->handT > IMP_HAND_MAX_S ? 3 : 0;
                S->handPrev[0] = d;
                if (let)
                {
                    S->handPhase = 2; S->handPhaseT = 0.0f; S->handK0 = hk; memcpy(S->handFrom, &hat, 12);
                    if (g_cabLines++ < 60) hf->log(mod, "hand: the plug leaves the hand %.2f m from the socket, %.2f s in (%s)", (double)d, (double)S->handT,
                        let == 1 ? "at the socket" : let == 2 ? "its closest pass" : "time is up");
                }
                hc = 0.05f + 0.85f * hk;
            }
            if (S->handPhase == 2)
            {
                float v = S->handPhaseT / IMP_HAND_SLIDE_S; v = v > 1.0f ? 1.0f : v; v = v * v * (3.0f - 2.0f * v);
                hat = clerp(cvp(S->handFrom), sO, v); hk = S->handK0 + (1.0f - S->handK0) * v; hc = 0.9f + 0.1f * v;
                if (S->handPhaseT >= IMP_HAND_SLIDE_S)
                {
                    S->handPhase = 4; hc = 1.0f; hk = 1.0f; hat = sO;
                    InterlockedExchange(&g_handSeated, 1); InterlockedIncrement(&g_handLog);
                    if (g_cabLines++ < 60) hf->log(mod, "hand: the plug is in its socket %.2f s after the reload began", (double)S->handT);
                }
            }
            hand = S->handPhase < 3;                   /* 3 gave up: the plain flight; 4 seated: the plain path keeps it there */
            if (S->handPhase == 4) S->c = 1.0f;
        }
    }
    /* ---- 0.1.32 the reach (your slot): the plug on the clip's clock. 0 parked; 1 out of the park sideways, then down its cable
     * into your open right hand (imp_reach.h's timeline), then held in the fist (its insertion axis kReachPax in r_hand's frame);
     * 2 from where it left the hand into the socket; 3 seated (the plain path keeps it there). Hand not readable: the plain
     * flight takes over. A gun or pack change, or no socket, stops the reach. */
    int reachPlug = 0; CV rX = pX, rY = ccross(pZ, pX), rZ = pZ, rAt = pO; float rC = 0.0f;
    if (IMP_REACH && S == &g_cs[0] && g_reachStart != 0 && g_reachStop == 0 && g_reachRun != 0)
    {
        LONG run = g_reachRun; LONG64 st0 = g_reachStart;
        if (run != S->reachRun) { S->reachRun = run; S->reachState = 0; S->reachHandLost = 0; }
        /* not wanted yet (the game thread's want trails the R press by a tick), no socket this frame, or not the gun / pack the
         * reach began with: the plain path this frame (the game thread stops a reach that has really lost them) */
        if (want && S->haveSeat && gref == (uint32_t)g_reachGun && pref == (uint32_t)g_reachPack && S->reachState < 3 && !S->reachHandLost)
        {
            LARGE_INTEGER now; QueryPerformanceCounter(&now);
            ImpReachPlugAt pa = ImpReachPlug(ReachSeconds(now.QuadPart, st0));
            uint32_t bref = (uint32_t)g_handRef; float Wh[16], W29[16];
            if (!havePc) havePc = CabWorld(mod, pref, IMP_CAB_PARENT, Pc);
            int okH = havePc && bref != 0 && g_handIdx[0] >= 0 && CabWorld(mod, bref, (int)g_handIdx[0], Wh);
            int ok29 = okH && CabWorld(mod, bref, 29, W29);
            CV sY = ccross(sZ, sX);
            float qPark[4], qSeat[4], q[4]; CabQuat(pX, ccross(pZ, pX), pZ, qPark); CabQuat(sX, sY, sZ, qSeat);
            if (pa.state == 1 && !okH)
            {
                S->reachHandLost = 1; ReachStop(mod, "the right hand's pose does not read");   /* 0.1.32 review: no reach to an empty plug */
                if (g_cabLines++ < 60) hf->log(mod, "reach: your right hand's pose does not read: the plug flies over by itself");
            }
            else if (pa.state == 1)
            {
                CV palm = cin(Pc, cout(Wh, cv(IMP_REACH_PALM, 0, 0), 1), 1);
                CV ctl = ok29 ? cadd(pO, cin(Pc, cout(W29, cvp(kReachCtl), 0), 0)) : clerp(pO, palm, 0.3f);
                CV yH = cnorm(cin(Pc, cout(Wh, cvp(kReachPax), 0), 0), sY), zH = cnorm(csub(sZ, cmul(yH, cdot(sZ, yH))), pZ), xH = ccross(yH, zH);
                float qH[4]; CabQuat(xH, yH, zH, qH); CabQMix(qPark, qH, pa.w, q);
                rAt = clerp(clerp(pO, ctl, pa.w), clerp(ctl, palm, pa.w), pa.w);
                CabRows(q, &rX, &rY, &rZ); rC = 0.05f + 0.40f * pa.w; reachPlug = 1;
                memcpy(S->reachFrom, &rAt, 12); memcpy(S->reachFromQ, q, 16);
                if (S->reachState < 1) { S->reachState = 1; if (g_cabLines++ < 60) hf->log(mod, "reach: the plug slides out along its cable into your hand"); }
            }
            else if (pa.state == 2)
            {
                if (S->reachState < 1) { memcpy(S->reachFrom, &pO, 12); memcpy(S->reachFromQ, qPark, 16); }
                CabQMix(S->reachFromQ, qSeat, pa.w, q); CabRows(q, &rX, &rY, &rZ);
                rAt = clerp(cvp(S->reachFrom), sO, pa.w); rC = 0.45f + 0.5f * pa.w; reachPlug = 1;
                if (S->reachState < 2) { S->reachState = 2; if (g_cabLines++ < 60) hf->log(mod, "reach: the hand pushes the plug into the socket (%.2f m away)", (double)clen(csub(cvp(S->reachFrom), sO))); }
            }
            else if (pa.state == 3)
            {
                S->reachState = 3; S->c = 1.0f;   /* the plain path below keeps it seated (want 1, c 1) */
                InterlockedExchange(&g_handSeated, 1);
                if (g_cabLines++ < 60) hf->log(mod, "reach: the plug is in its socket: the gun fires");
            }
            else { rC = 0.0f; reachPlug = 1; }   /* 0: still parked, the arm on its way */
        }
    }
    float c, s, ou; CV at;
    if (reachPlug)
    {
        c = rC; s = rC; ou = rC; at = rAt;
    }
    else if (hand)
    {
        c = hc; s = hk; ou = hk; at = hat;
    }
    else
    {
        c = S->c + (want ? dt / CAB_OUT_S : -dt / CAB_IN_S);
        c = c < 0.0f ? 0.0f : c > 1.0f ? 1.0f : c;
        s = c * c * (3.0f - 2.0f * c);
        /* the plug: park -> a point 5 cm out along its nose (arcing up), then straight in */
        CV A = csub(sO, cmul(sZ, 0.05f));
        ou = s < 0.8f ? s / 0.8f : 1.0f;
        at = s < 0.8f ? cadd(clerp(pO, A, ou), cmul(up, CAB_LIFT * 4.0f * ou * (1.0f - ou))) : clerp(A, sO, (s - 0.8f) / 0.2f);
        if (S == &g_cs[0] && want && g_plugWant && c >= 1.0f && S->c < 1.0f) InterlockedExchange(&g_handSeated, 1);   /* 0.1.24: the flown plug is in */
    }
    int parked = c <= 0.0f;
    if (parked && S->c <= 0.0f && S->drawnRef == pref && S->drawnParked) return;   /* parked and already posed so */
    if (parked != (S->c <= 0.0f) && g_cabLines++ < 40) hf->log(mod, "cable: %s (pack unit %08x, gun unit %08x)", parked ? "back in its park" : "leaving the port for the gun", pref, gref);
    S->c = c;
    CV z = cnorm(clerp(pZ, sZ, ou), sZ), x = cnorm(csub(clerp(pX, sX, ou), cmul(z, cdot(clerp(pX, sX, ou), z))), sX), y = ccross(z, x);
    if (reachPlug) { x = rX; y = rY; z = rZ; }   /* 0.1.32 */
    CabPose(pref, IMP_PLUG_NODE, x, y, z, at, 1.0f, 1.0f);
    /* the band: from inside the port, out along the port's way, to where it meets the plug, going in along the plug's y */
    if (c < 0.03f)
    {
        CV rx = cvp(kCabRest), ry = cvp(kCabRest + 3), rz = cvp(kCabRest + 6), ro = cvp(kCabRest + 9);
        for (int j = 0; j < IMP_CAB_SEGS; j++) CabPose(pref, IMP_CAB_NODE0 + j, rx, ry, rz, ro, 1.0f, NODE_GONE);
    }
    else
    {
        CV d0 = cvp(kCabPortDir), P0 = csub(cvp(kCabPort), cmul(d0, 0.03f));
        CV P1 = cadd(at, cadd(cadd(cmul(x, kPlugEntry[0]), cmul(y, kPlugEntry[1])), cmul(z, kPlugEntry[2])));
        /* 0.1.24 (user picked R2, then 0.1.25 O1 "around the outside of the arm"): the band runs through waypoints out the pack side, round the shoulder and up (in the pack's
         * frame, cable_routes.py's R2); each eases from the straight line toward its waypoint as the plug goes out (s). Hermite
         * through them: out along the port's way, in along the plug's y, Catmull-Rom between. */
        static const float kRoute[IMP_CAB_ROUTE_N][3] = IMP_CAB_ROUTE_PTS;
        /* 0.1.27 (0.1.26 played: "completely wrong"; its log: the socket sits 0.60 m from where the fixed route was drawn for, so
         * none of it was kept): with your arm's bones readable the band follows THE ARM, live, on its outside (user: "should go
         * around the outside of the arm"): port -> beside the shoulder -> beside the elbow -> the socket. Carry, aim and reload
         * alike. No bones (another player's cable, a missing bone): the fixed route, kept by how near the socket is to its spot. */
        CV bp[3]; int arm = 0;
        if (IMP_CAB_ARM && S == &g_cs[0]) { if (!havePc) havePc = CabWorld(mod, pref, IMP_CAB_PARENT, Pc); arm = havePc && CabArmBones(mod, Pc, bp); }
        int NK; CV KP[IMP_CAB_ROUTE_N + 4], KT[IMP_CAB_ROUTE_N + 4];
        float wR;
        static const float kHome[3] = IMP_CAB_SEAT_HOME;
        float off = clen(csub(sO, cvp(kHome)));
        if (arm)
        {
            /* 0.1.29 (0.1.27/28 played: "cable sticks to the arm which is not what i want"): no more elbow point; ONE point well
             * clear of the outside of the shoulder (and a little below it), so the cable swings loose past the arm's outside up to
             * the socket on top of the shoulder; the arm push only keeps it from cutting through */
            NK = 3; wR = s;
            CV so = cadd(cadd(bp[0], cmul(CabArmOut(bp[0], bp[1]), IMP_ARM_OFF_UPPER)), cmul(up, -IMP_ARM_DROP));
            KP[0] = P0; KP[2] = P1;
            KP[1] = clerp(clerp(P0, P1, 0.5f), so, wR);
        }
        else
        {
            NK = (IMP_CAB_ROUTE ? IMP_CAB_ROUTE_N : 0) + 2;
            float keep = 1.0f - (off - IMP_CAB_ROUTE_NEAR) / (IMP_CAB_ROUTE_FAR - IMP_CAB_ROUTE_NEAR);
            keep = keep < 0.0f ? 0.0f : keep > 1.0f ? 1.0f : keep;
            if (S == &g_cs[0]) { LONG km = (LONG)(keep * 1000.0f); if (km < g_cabRouteMin) InterlockedExchange(&g_cabRouteMin, km); }
            wR = s * keep;
            KP[0] = P0; KP[NK - 1] = P1;
            for (int i = 1; i < NK - 1; i++) KP[i] = clerp(clerp(P0, P1, (float)i / (NK - 1)), cvp(kRoute[i - 1]), wR);
        }
        if (S == &g_cs[0])
        {
            LONG om = (LONG)(off * 1000.0f); if (om > g_cabSeatOff) InterlockedExchange(&g_cabSeatOff, om);
            static float geoT = 99.0f; static int geoLines;
            geoT += dt;
            if (geoLines < 40 && geoT >= 1.0f)
            {
                geoT = 0.0f; geoLines++;
                if (arm) hf->log(mod, "cable geo: socket (%.2f %.2f %.2f) | shoulder (%.2f %.2f %.2f) elbow (%.2f %.2f %.2f) hand (%.2f %.2f %.2f) | plug out %.2f",
                    (double)sO.x, (double)sO.y, (double)sO.z, (double)bp[0].x, (double)bp[0].y, (double)bp[0].z, (double)bp[1].x, (double)bp[1].y, (double)bp[1].z,
                    (double)bp[2].x, (double)bp[2].y, (double)bp[2].z, (double)c);
                else hf->log(mod, "cable geo: socket (%.2f %.2f %.2f), your arm's bones do not read: the fixed route", (double)sO.x, (double)sO.y, (double)sO.z);
            }
        }
        for (int i = 0; i < NK; i++)
            KT[i] = NK == 2 ? cmul(i ? y : d0, clen(csub(P1, P0)) * 0.8f) :
                    i == 0 ? cmul(d0, 0.6f * clen(csub(KP[1], KP[0]))) : i == NK - 1 ? cmul(y, 0.6f * clen(csub(KP[NK - 1], KP[NK - 2]))) :
                    cmul(csub(KP[i + 1], KP[i - 1]), 0.5f);
        {
            /* 0.1.46: a band that would loop (melee: the socket turned away) has its tangents cut (imp_logic.h ImpCabTangentScale) */
            static int loopLines; _Static_assert(sizeof(CV) == 3 * sizeof(float), "CV is three floats");
            float ts = ImpCabTangentScale(NK, (const float (*)[3])KP, (const float (*)[3])KT, IMP_CAB_LOOSE);
            if (ts < 1.0f)
            {
                if (S == &g_cs[0] && loopLines++ < 12) hf->log(mod, "cable: the band would loop (%.2f m long with its full tangents): tangents x %.3f -> %.2f m",
                    (double)ImpHermLen(NK, (const float (*)[3])KP, (const float (*)[3])KT, 1.0f, 48), (double)ts, (double)ImpHermLen(NK, (const float (*)[3])KP, (const float (*)[3])KT, ts, 48));
                for (int i = 0; i < NK; i++) KT[i] = cmul(KT[i], ts);
            }
        }
        enum { NS = 64 };
        CV q[NS + 1]; float acc[NS + 1]; acc[0] = 0.0f;
        for (int i = 0; i <= NS; i++)
        {
            float t = (float)i / NS, g = t * (NK - 1); int sg = (int)g; if (sg > NK - 2) sg = NK - 2;
            float lt = g - (float)sg, t2 = lt * lt, t3 = t2 * lt;
            CV h = cadd(cadd(cmul(KP[sg], 2 * t3 - 3 * t2 + 1), cmul(KT[sg], t3 - 2 * t2 + lt)), cadd(cmul(KP[sg + 1], -2 * t3 + 3 * t2), cmul(KT[sg + 1], t3 - t2)));
            q[i] = csub(h, cmul(up, (arm ? IMP_CAB_SLACK : CAB_SAG * (IMP_CAB_ROUTE ? 1.0f - wR : 1.0f)) * s * 4.0f * t * (1.0f - t)));   /* 0.1.29: some slack hangs */
            if (IMP_CAB_WRAP && q[i].z > IMP_BODY_ZLO && q[i].z < IMP_BODY_ZHI)
            {
                /* 0.1.18 (user: "make the cable stretch around the helldiver for the reload"): the torso as an oval column in the
                 * pack's frame (z up, -y toward the chest); a band point inside it goes out to its skin (+ a margin), radially, so the
                 * band bends round the body. The last fifth eases off, so the plug end still meets the socket. */
                float w = t < 0.8f ? 1.0f : (1.0f - t) / 0.2f;
                float ex = (q[i].x - IMP_BODY_X) / IMP_BODY_A, ey = (q[i].y - IMP_BODY_Y) / IMP_BODY_B, d = sqrtf(ex * ex + ey * ey);
                if (w > 0.0f && d < 1.0f)
                {
                    if (d < 0.05f) { ex = (kCabPort[0] < IMP_BODY_X ? -1.0f : 1.0f) * 0.05f; ey = 0.0f; d = 0.05f; }   /* dead centre: out on the port's side */
                    CV out = cv(IMP_BODY_X + ex / d * IMP_BODY_A, IMP_BODY_Y + ey / d * IMP_BODY_B, q[i].z);
                    q[i] = clerp(q[i], out, w);
                    InterlockedIncrement(&g_cabWrapped);
                }
            }
            if (i) acc[i] = acc[i - 1] + clen(csub(q[i], q[i - 1]));
        }
        /* 0.1.26 (user: the cable "should go around the outside of the arm" when reloading): your right arm, live, as two capsules
         * (r_shoulder -> r_elbow, r_elbow -> r_hand) in the pack's frame; band points inside one go out to its skin, leaning to the
         * arm's outside (away from the torso's axis), then the band is smoothed and pushed again. Ends stay put (port, plug). */
        if (arm)
        {
            {
                const float rad[2] = {IMP_ARM_R_UPPER, IMP_ARM_R_LOWER};
                int moved = 0;
                for (int pass = 0; pass < 3; pass++)
                {
                    int was = moved;
                    for (int i = 1; i < NS; i++)
                    {
                        float t = (float)i / NS, w = t < 0.85f ? 1.0f : (1.0f - t) / 0.15f;
                        for (int a = 0; a < 2; a++)
                        {
                            CV A0 = bp[a], ab = csub(bp[a + 1], bp[a]); float ll = cdot(ab, ab);
                            float tt = ll > 1e-8f ? cdot(csub(q[i], A0), ab) / ll : 0.0f; tt = tt < 0.0f ? 0.0f : tt > 1.0f ? 1.0f : tt;
                            CV cp = cadd(A0, cmul(ab, tt)), r = csub(q[i], cp); float d = clen(r);
                            if (d >= rad[a]) continue;
                            CV axis = cnorm(ab, cv(0, 0, 1)), o = csub(cp, cv(IMP_BODY_X, IMP_BODY_Y, cp.z));
                            o = cnorm(csub(o, cmul(axis, cdot(o, axis))), cv(-1, 0, 0));                 /* the arm's outside */
                            CV rr = csub(r, cmul(axis, cdot(r, axis)));
                            CV dir = cnorm(cadd(cnorm(rr, o), cmul(o, 0.8f)), o);
                            q[i] = clerp(q[i], cadd(cp, cmul(dir, rad[a])), w); moved++;
                        }
                    }
                    if (moved == was) break;                   /* clear of the arm: nothing to smooth */
                    if (pass < 2) { CV pr = q[0]; for (int i = 1; i < NS; i++) { CV cur = q[i]; q[i] = cmul(cadd(cadd(pr, cmul(cur, 2.0f)), q[i + 1]), 0.25f); pr = cur; } }
                }
                if (moved) { InterlockedExchangeAdd(&g_cabArmPushed, moved); for (int i = 1; i <= NS; i++) acc[i] = acc[i - 1] + clen(csub(q[i], q[i - 1])); }
            }
        }
        if (IMP_CABLE_STOWED)
        {
            /* 0.1.59: the gun hangs holstered behind the pack's edge (told by where its socket is, so every machine agrees): the band
             * goes round the pack's lower corner and in from behind, not round the arm (imp_logic.h ImpCabStowCurve) */
            float aim = S->haveSeat ? ImpCabStowW(S->seat + 9) : 0.0f, by = dt / IMP_CAB_STOW_S, sw;
            S->stowW = aim > S->stowW + by ? S->stowW + by : aim < S->stowW - by ? S->stowW - by : aim;
            sw = S->stowW * s;
            if (sw > 0.0f)
            {
                static float st[CAB_SLOTS][NS + 1][3]; float (*so)[3] = st[S - g_cs];
                ImpCabStowCurve(&P0.x, &d0.x, &P1.x, &y.x, &z.x, NS, so);
                for (int i = 0; i <= NS; i++) { q[i] = clerp(q[i], cvp(so[i]), sw); if (i) acc[i] = acc[i - 1] + clen(csub(q[i], q[i - 1])); }
            }
        }
        CV Q[IMP_CAB_SEGS + 1]; int k = 0;
        for (int j = 0; j <= IMP_CAB_SEGS; j++)
        {
            float want_ = acc[NS] * (float)j / IMP_CAB_SEGS;
            while (k < NS - 1 && acc[k + 1] < want_) k++;
            float span = acc[k + 1] - acc[k]; Q[j] = clerp(q[k], q[k + 1], span > 1e-7f ? (want_ - acc[k]) / span : 0.0f);
        }
        CV w0 = cvp(kCabPortW), prevX = w0;
        for (int j = 0; j < IMP_CAB_SEGS; j++)
        {
            CV dv = csub(Q[j + 1], Q[j]); float len = clen(dv);
            CV by = cnorm(dv, d0), wl = clerp(w0, x, ((float)j + 0.5f) / IMP_CAB_SEGS);
            CV bx = cnorm(csub(wl, cmul(by, cdot(wl, by))), prevX);
            if (cdot(bx, prevX) < 0.0f) bx = cmul(bx, -1.0f);
            prevX = bx;
            float sy = len * 1.04f / IMP_CAB_SEG_L; if (sy > 6.0f) sy = 6.0f;
            CabPose(pref, IMP_CAB_NODE0 + j, bx, by, ccross(bx, by), Q[j], sy < 0.01f ? 0.01f : sy, 1.0f);
        }
    }
    NodesDone((uintptr_t)pu);
    S->drawnRef = pref; S->drawnParked = parked;
    if (S == &g_cs[0]) CapTick(mod, S, dt, pref, gref);   /* 0.1.28 */
}
/* 0.1.43 the stuck spear, in the render step (lock held): the pack's rod IMP_STUCK_ROD put in the world where your dart hit, its
 * tip IMP_STUCK_DEPTH past the hit along the dart's way (from the gun's node 9, read at the first frame after the hit), for
 * IMP_STUCK_S s; hidden otherwise (set again every 2 s). Your pack only. Set again every frame: the pack moves, the spear not. */
/* 0.1.44: the stuck spear's three glow sleeves (build_backpack.py HEATR, same frame as the rod) posed like the rod with the
 * radial scale sc[i] (0 or base hidden: gone) */
static void StuckSleeves(uint32_t ref, const float base[16], const float sc[3])
{
#ifdef IMP_HEATR_NODE0
    for (int i = 0; i < IMP_HEATR_N; i++)
    {
        float q[16]; memcpy(q, base, sizeof q);
        if (sc == NULL || !(sc[i] > 0.0f) || !(base[14] > NODE_GONE)) q[12] = q[13] = q[14] = NODE_GONE;
        else { q[12] = q[13] = sc[i]; q[14] = 1.0f; }
        g_ndSetPose(ref, IMP_HEATR_NODE0 + i, q);
    }
#else
    (void)ref; (void)base; (void)sc;
#endif
}
/* 0.1.45: the unit our dart hit and the spear's place on its nearest node (render step). 1 found, 0 not (yet), -1 the hit's unit
 * does not read. */
static int StuckRideFind(HfMod* mod, const float hit[3], ULONGLONG hitAt, float F[12], const float* from, uint32_t* ref, int* node, float L[12], uint32_t* who)
{
    unsigned long long at[IMP_HITS]; float pos[IMP_HITS][3]; uint32_t tg[IMP_HITS], kd[IMP_HITS];
    while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
    for (int i = 0; i < IMP_HITS; i++) { at[i] = g_hits[i].at; memcpy(pos[i], g_hits[i].pos, sizeof pos[i]); tg[i] = g_hits[i].target; kd[i] = g_hits[i].kind; }
    InterlockedExchange(&g_stuckLock, 0);
    /* review 0.1.45: the dart's own hit only (projectile, ricochet): its blast hits every enemy round it */
    int k = ImpRidePick(IMP_HITS, at, (const float (*)[3])pos, kd, 3u, hitAt, hit, IMP_STUCK_RIDE_MS, IMP_STUCK_RIDE_M);
    if (k < 0)
    {
        int o = ImpRidePick(IMP_HITS, at, (const float (*)[3])pos, kd, 0xFFFFFFFFu, hitAt, hit, IMP_STUCK_RIDE_MS, IMP_STUCK_RIDE_M);
        *who = o >= 0 ? tg[o] : 0; *node = o >= 0 ? (int)kd[o] : -1;   /* for the caller's "stays" line */
        return 0;
    }
    uint32_t ent = tg[k], e = 0, r = 0; *who = ent;
    {
        /* 0.1.46: how far the blast point is from the dart's own hit on the unit, along its way (-F's z) and beside it: IMP_STUCK_PUSH's measure */
        static int cal;
        float vx = pos[k][0] - hit[0], vy = pos[k][1] - hit[1], vz = pos[k][2] - hit[2], along = -(F[6] * vx + F[7] * vy + F[8] * vz), b2 = vx * vx + vy * vy + vz * vz - along * along;
        if (cal++ < 40) HF_API(mod)->log(mod, "stuck: calibration: the dart's hit on entity %u (kind %u) is %.2f m further along its way than the blast point, %.2f m beside it, %lld ms apart (push now %.2f m)",
            ent, kd[k], (double)along, (double)sqrtf(b2 > 0.0f ? b2 : 0.0f), (long long)at[k] - (long long)hitAt, (double)IMP_STUCK_PUSH);
        /* 0.1.49: the dart's own hit is the surface: the spear's frame is made again from it, without the push (config.h IMP_STUCK_SURFACE) */
        float nf[12];
        if (IMP_STUCK_SURFACE && from != NULL && ImpStuckSurfaceOk(along, sqrtf(b2 > 0.0f ? b2 : 0.0f), 0.5f, 1.5f, 0.6f) &&
            ImpStuckFrame(from, pos[k], IMP_STUCK_DEPTH, IMP_STUCK_TIP, nf))
        {
            static int surf;
            memcpy(F, nf, sizeof nf);
            if (surf++ < 40) HF_API(mod)->log(mod, "stuck: the spear's place is taken from the dart's own hit on entity %u (tip %.2f m past it), not from the blast point + the %.2f m push", ent, (double)IMP_STUCK_DEPTH, (double)IMP_STUCK_PUSH);
        }
    }
    uint8_t* d = g_ndDesc != NULL ? g_ndDesc(ent) : NULL;
    /* 0.1.63: +0x14 bit 0 is no longer asked for: it says this machine is in charge of the entity, not that it has a unit, so on a joined
     * machine no spear ever rode an enemy (they are the host's) */
    if (d == NULL || !Rd(mod, (uintptr_t)d + 0x8u, &e, 4) || e != ent || !Rd(mod, (uintptr_t)d + 0xCu, &r, 4) || r == 0 || r == 0xFFFFFFFFu) return -1;
    uintptr_t cnt = HandSlot(mod, HandUnits(mod), 0x4F8u);   /* Unit.num_scene_graph_items (Dual-Wield's NodeCount) */
    uint32_t n = cnt ? ((uint32_t (*)(uint32_t))cnt)(r) : 0;
    if (n == 0 || n > 1024u) n = 1;
    int best = -1; float bd = 1e30f, W[16], B[16];
    g_cabQuiet = 1;   /* review 0.1.45: an enemy's odd nodes do not use up the cable's log lines */
    for (uint32_t i = 0; i < n; i++)
    {
        if (!CabWorld(mod, r, (int)i, W)) continue;
        float dx = W[12] - hit[0], dy = W[13] - hit[1], dz = W[14] - hit[2], dd = dx * dx + dy * dy + dz * dz;
        if (dd < bd) { bd = dd; best = (int)i; memcpy(B, W, sizeof B); }
    }
    g_cabQuiet = 0;
    if (best < 0 || !ImpRideLocal(B, F, L)) return -1;
    *ref = r; *node = best;
    HF_API(mod)->log(mod, "stuck: the spear rides what it hit: entity %u (damage kind %u), unit %08x (%u nodes), node %d %.2f m from the hit", ent, kd[k], r, n, best, (double)sqrtf(bd));
    return 1;
}
static float g_stuckPre[3]; static int g_stuckPreOk;   /* 0.1.49 StuckProbe */
/* The stuck rod's local pose in the pack's node P (world) for the spear's world frame FF (x, y, z axes, position) */
static void StuckPose(const float P[16], const float FF[12], float pose[16])
{
    CV x = cnorm(cin(P, cvp(FF), 0), cv(1, 0, 0)), y = cnorm(cin(P, cvp(FF + 3), 0), cv(0, 1, 0)), z = cnorm(cin(P, cvp(FF + 6), 0), cv(0, 0, 1)), o = cin(P, cvp(FF + 9), 1);
    float q[16] = {x.x, x.y, x.z, y.x, y.y, y.z, z.x, z.y, z.z, o.x, o.y, o.z, 1.0f, 1.0f, 1.0f, kRodPose[IMP_STUCK_ROD][15]};
    memcpy(pose, q, sizeof q);
}
/* ---- 0.1.50 the stuck spear as a unit of its own (config.h IMP_STUCK_OWN). The game thread (SpearTick) spawns one rod unit
 * per world, when a spear first shows, through the call under our own spawn hook (so RodTick never takes it for a reload's
 * rod), in the world and from the resource the game itself spawned our rods in; nothing is ever destroyed (it goes with its
 * world). The render step (StuckOwn) sets its root where the spear is and shows or hides its five mesh nodes (RodTick's way). */
static volatile LONG g_spearRef;            /* the unit's handle, 0 none (the game thread writes it with the render step's lock held) */
static float g_spearF[12]; static volatile LONG g_spearNeed;   /* the render step: a spear shows and has no unit: its frame */
static const char* volatile g_spearWhy = "not asked for yet";
/* 0.1.51 (play 12-09: "rod still jitter in the ground"; the log: all three spawned units "do not read as a rod of ours", the
 * spear stayed on the pack's spare rod): 0.1.50 told the unit by UnitResourceName or UnitHasNode / UnitNode, and this HellForge
 * has none of the three (its function table holds 512 of the 559; "not a mapped function"), so no unit could ever pass. The
 * unit is now told by the spawn itself: the object our own call returned and the world we spawned it in, kept with its handle
 * (the same lock). It is that unit as long as its handle still leads to that very object and the object still reads that
 * handle; a unit that went with its world fails both. NULL if not. */
static void* volatile g_spearObj; static volatile uintptr_t g_spearWorld;
static volatile uintptr_t g_spearW18; static volatile LONG g_spearW18Read;   /* review 0.1.51: the unit's +0x18 as it read at the spawn: it has to read the same later */
static void* SpearUnit(HfMod* mod, uint32_t ref, uintptr_t* world)
{
    uint32_t back = 0; void* obj = g_spearObj; uintptr_t w = g_spearWorld;
    if (ref == 0 || ref == 0xFFFFFFFFu || g_ndUnitOf == NULL || obj == NULL || w < 0x10000) return NULL;
    void* u = g_ndUnitOf(ref);
    if (u == NULL || u != obj || !Rd(mod, (uintptr_t)u + 0x8u, &back, 4) || back != ref) return NULL;
    if (g_spearW18Read) { uintptr_t w18 = 0; if (!Rd(mod, (uintptr_t)u + 0x18u, &w18, 8) || w18 != g_spearW18) return NULL; }
    if (world != NULL) *world = w;
    return u;
}
/* The render step (lock held). pu: your pack's unit (NULL: none). FF: the spear's frame when it shows (NULL: it does not).
 * 1: the spear was drawn as its own unit in this frame (the pack's spare rod is then drawn as nothing). */
static int StuckOwn(HfMod* mod, void* pu, const float* FF, LONG s, ULONGLONG now, ULONGLONG at)
{
    static const int mesh[5] = {4, 5, 9, 10, 11};
    static const float on[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f};
    static const float gone[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, NODE_GONE, NODE_GONE, NODE_GONE, 0.0f};
    static uint32_t hidRef, lastRef; static ULONGLONG hidAt;
    static LONG mSeq, mTold; static int mN, haveLast, lines; static float mLeft, mOff, last[3];
    if (!IMP_STUCK_OWN || g_ndSetPose == NULL) return 0;
    uint32_t ref = (uint32_t)g_spearRef; uintptr_t sw = 0, pw = 0; float local[16], W[16];
    void* su = SpearUnit(mod, ref, &sw);
    int draw = FF != NULL && ImpSpearRoot(FF, IMP_STUCK_OWN_BACK, IMP_STUCK_OWN_DROP, local, NULL);
    if (su != NULL && draw && (pu == NULL || !Rd(mod, (uintptr_t)pu + 0x18u, &pw, 8) || pw != sw)) draw = 0;   /* not in your pack's world: not drawn */
    if (mSeq != s) { mSeq = s; mTold = 0; mN = 0; mLeft = mOff = 0.0f; haveLast = 0; }
    if (FF == NULL) g_spearNeed = 0;   /* review 0.1.50: no spear shows (any more): nothing is made for it */
    /* review 0.1.50: the unit update below is the main world's (NodesDone): a unit of any other world is not touched */
    if (su != NULL && (g_ndWorld == NULL || sw != g_ndWorld()))
    {
        haveLast = 0;
        if (draw) { memcpy(g_spearF, FF, sizeof g_spearF); g_spearNeed = 1; }   /* SpearTick lets it go and makes one here */
        return 0;
    }
    if (su == NULL)
    {
        if (draw) { memcpy(g_spearF, FF, sizeof g_spearF); g_spearNeed = 1; }   /* SpearTick makes one */
        haveLast = 0;
        return 0;
    }
    if (!draw)
    {
        haveLast = 0;
        if (FF != NULL && pw != 0 && pw != sw) { memcpy(g_spearF, FF, sizeof g_spearF); g_spearNeed = 1; }   /* your pack is in another world: SpearTick lets it go and makes one there */
        if (hidRef == ref && now - hidAt < 2000u) return 0;   /* hidden already */
        for (int i = 0; i < 5; i++) g_ndSetPose(ref, mesh[i], gone);
        NodesDone((uintptr_t)su);
        hidRef = ref; hidAt = now;
        return 0;
    }
    g_cabQuiet = 1;
    /* how far the game moved it since our last frame (its own physics, if that is awake): read before this frame's set */
    if (haveLast && lastRef == ref && CabWorld(mod, ref, 0, W)) { float d = clen(csub(cvp(W + 12), cvp(last))); if (d > mLeft) mLeft = d; }
    for (int i = 0; i < 5; i++) g_ndSetPose(ref, mesh[i], on);
    g_ndSetPose(ref, 0, local);
    NodesDone((uintptr_t)su);
    hidRef = 0; haveLast = 0;
    if (CabWorld(mod, ref, 0, W))
    {
        float d = clen(csub(cvp(W + 12), cvp(local + 9)));
        if (d > mOff) mOff = d;
        memcpy(last, W + 12, sizeof last); haveLast = 1; lastRef = ref;
    }
    g_cabQuiet = 0;
    mN++;
    if (!mTold && now - at > 3000u)
    {
        mTold = 1;
        if (lines++ < 30)
            HF_API(mod)->log(mod, "stuck: hit %ld is a unit of its own (%08x): over %d frames the game moved it up to %.4f m between our frames (0: nothing else moves it), and read back after "
                "each set it was within %.4f m of its place; the pack's spare rod is drawn as nothing, the heat sleeves are still the pack's nodes", (long)s, ref, mN, (double)mLeft, (double)mOff);
    }
    return 1;
}
/* ---- 0.1.59 the surface our dart hit, from the game's own raycast (Hydra 0.6.0's find, 4757 casts in play, no crash; the how and the
 * addresses: port/smart-rocket-launcher-model/RAYCAST.md). game.dll keeps the engine's physics query table at +0x3326328, its slot
 * +0x68 is the raycast (helldivers2.exe+0x77DEC0); the query handles are game.dll's own: Game+0x793A5F0 closest hit, static bodies,
 * damage_query (terrain, rocks, buildings), Game+0x793A588 closest hit, everything, damage_los_query (crates, vehicles). All build
 * 25480438's: the bytes are checked once, and a handle's record before every use (a mission's end frees the records but leaves the
 * numbers; a cast with a freed one crashes inside the game). Game thread only (PackTick), once per hit. */
typedef struct SurfHit { float pos[3], normal[3], distance; uint32_t unit, actor, material, flags; } SurfHit;   /* 0x2C bytes */
_Static_assert(sizeof(SurfHit) == 0x2C, "the game writes 0x2C-byte hit records");
typedef uint32_t (*SurfCastFn)(uint32_t query, const float* from, const float* dir, float length, uint32_t extra, SurfHit* hits, uint32_t max);
#define SURF_HITS 5u
static SurfCastFn g_surfCast; static uintptr_t g_surfDll, g_surfExe; static int g_surfState;   /* 0 not set up yet, 1 ready, -1 off (another build) */
static int SurfSetUp(HfMod* mod)
{
    static const uint8_t fetchPin[20] = {0x48, 0x8B, 0x45, 0x08, 0x33, 0xD2, 0xB9, 0x2B, 0xB8, 0x26, 0x4C, 0xFF, 0xD0, 0x48, 0x89, 0x05, 0x4B, 0x87, 0xE3, 0x02};
    static const uint8_t headPin[16] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70};
    const HfApi* hf = HF_API(mod);
    if (g_surfState != 0) return g_surfState;
    uint8_t fetch[20], head[16]; uint64_t api = 0, cast = 0;
    uintptr_t dll = 0, exe = 0;
    if (!IMP_SURF || hf->size < offsetof(HfApi, module_base) + sizeof(void*) || hf->module_base == NULL || hf->build_id == NULL || strcmp(hf->build_id(), IMP_GAME_BUILD) != 0) goto off;
    dll = hf->module_base("game.dll", NULL); exe = hf->module_base("helldivers2.exe", NULL);
    if (dll == 0 || exe == 0) return 0;
    if (!Rd(mod, dll + 0x4EDBC9u, fetch, sizeof fetch) || memcmp(fetch, fetchPin, sizeof fetch) != 0) goto off;
    if (!Rd(mod, dll + 0x3326328u, &api, 8) || api < 0x10000) return 0;            /* the game has not fetched its table yet */
    if (!Rd(mod, (uintptr_t)api + 0x68u, &cast, 8) || cast != exe + 0x77DEC0u || !Rd(mod, (uintptr_t)cast, head, sizeof head) || memcmp(head, headPin, sizeof head) != 0) goto off;
    g_surfDll = dll; g_surfExe = exe; g_surfCast = (SurfCastFn)(uintptr_t)cast; g_surfState = 1;
    hf->log(mod, "surface: the game's raycast found (helldivers2.exe+0x77DEC0): the stuck spear goes into the surface itself");
    return 1;
off:
    g_surfState = -1; hf->log(mod, "surface: no raycast (%s): the stuck spear is placed from the blast point, as before", IMP_SURF ? "not game build 25480438's bytes" : "IMP_SURF 0");
    return -1;
}
/* a query handle of game.dll's that is safe to cast with now, or 0 */
static uint32_t SurfQuery(HfMod* mod, uint32_t at, uint32_t types, uint32_t filter)
{
    const HfApi* hf = HF_API(mod);
    uint64_t game = 0, world = 0, scene = 0; uint32_t h = 0, rec[5];
    if (SurfSetUp(mod) != 1 || hf->size < offsetof(HfApi, game_state) + sizeof(void*) || hf->game_state == NULL || hf->game_state(mod) != HF_STATE_MISSION) return 0;
    if (!Rd(mod, g_surfDll + 0x3326340u, &game, 8) || game < 0x10000 || !Rd(mod, (uintptr_t)game + 0x10E8u, &world, 8) || world == 0 ||
        !Rd(mod, (uintptr_t)game + at, &h, 4) || !(h & 0x80000000u) || (h & 0x7FFFFFFFu) >= 4096u) return 0;
    if (!Rd(mod, g_surfExe + 0x27B9440u + (uintptr_t)(h & 0x7FFFFFFFu) * 20u, rec, sizeof rec) || rec[0] >= 4u || rec[1] != 1u || rec[2] != types || rec[3] != filter || rec[4] != 0x80000009u ||
        !Rd(mod, g_surfExe + 0x27BA870u + (uintptr_t)rec[0] * 0xB0u + 0x20u, &scene, 8) || scene < 0x10000) return 0;
    return h;
}
static int SurfCast(uint32_t h, const float from[3], const float dir[3], float length, SurfHit* out)
{
    SurfHit hits[SURF_HITS]; memset(hits, 0, sizeof hits);
    for (int k = 0; k < 3; k++) if (!isfinite(from[k]) || !isfinite(dir[k])) return 0;
    if (h == 0 || g_surfCast == NULL || !(length > 0.01f) || !(length < 500.0f)) return 0;
    if (g_surfCast(h, from, dir, length, 0, hits, SURF_HITS) == 0) return 0;
    *out = hits[0];
    for (int k = 0; k < 3; k++) if (!isfinite(out->pos[k]) || !isfinite(out->normal[k])) return 0;
    return isfinite(out->distance) && out->distance >= 0.0f && out->distance <= length + 0.01f;
}
/* what the raycast said about hit `seq` (under g_stuckLock): 1 the surface it hit (s, n); 2 none near, the next one along its way;
 * 3 none at all; -1 no raycast */
static struct { LONG seq; int state; float s[3], n[3]; } g_surf;
static void SurfTick(HfMod* mod)
{
    static LONG done; static int lines;
    if (!IMP_STUCK || !IMP_SURF) return;
    float hit[3], d[3] = {0}, G[16], s[3] = {0}, n[3] = {0}; LONG seq;
    while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
    seq = g_stuck.seq; memcpy(hit, g_stuck.hit, sizeof hit);
    InterlockedExchange(&g_stuckLock, 0);
    if (seq == done) return;
    done = seq;
    int state = -1, casts = 0, which = 0; float off = 0.0f;
    uint32_t q[2] = {SurfQuery(mod, 0x793A5F0u, 3u, 0x393D9518u), SurfQuery(mod, 0x793A588u, 5u, 0x2315515Du)};
    uint32_t gref = (uint32_t)g_cs[0].gunRef, pref = (uint32_t)g_cs[0].packRef; float l = 0.0f;
    if (q[0] != 0 && ((gref != 0 && CabWorld(mod, gref, 9, G)) || (pref != 0 && CabWorld(mod, pref, IMP_STUCK_PARENT, G))))
    {
        for (int k = 0; k < 3; k++) { d[k] = hit[k] - G[12 + k]; l += d[k] * d[k]; }
        l = sqrtf(l);
    }
    if (l > 0.01f && l < 5000.0f)
    {
        for (int k = 0; k < 3; k++) d[k] /= l;
        state = 3;
        float best = 1e9f;
        for (int w = 0; w < 2; w++)          /* the ground, rocks and buildings; then anything: the likeliest face of all */
        {
            for (int i = 0; q[w] != 0 && i < IMP_SURF_DIRS; i++)
            {
                float v[3], off1 = 0.0f, score; SurfHit h; ImpSurfDir(i, d, v); casts++;
                if (!SurfCast(q[w], hit, v, IMP_SURF_REACH, &h) || (h.unit != 0 && h.unit == (uint32_t)g_spearRef)) continue;   /* not the last spear */
                score = ImpSurfScore(d, v, h.normal, h.distance, IMP_SURF_OFF, &off1);
                if (score < best - 0.005f) { best = score; off = off1; which = w; state = 1; memcpy(s, h.pos, sizeof s); memcpy(n, h.normal, sizeof n); }
            }
        }
        if (state == 1)
        {
            /* straight at that face: the point of it nearest the blast */
            float v[3] = {-n[0], -n[1], -n[2]}; SurfHit h; casts++;
            if (SurfCast(q[which], hit, v, off + 0.15f, &h) && h.distance > 0.0f && (h.unit == 0 || h.unit != (uint32_t)g_spearRef)) { memcpy(s, h.pos, sizeof s); memcpy(n, h.normal, sizeof n); off = h.distance; }
        }
        if (state == 3)
        {
            SurfHit h; casts++;
            if (SurfCast(q[0], hit, d, IMP_SURF_FAR, &h)) { state = 2; off = h.distance; memcpy(s, h.pos, sizeof s); memcpy(n, h.normal, sizeof n); }
        }
    }
    while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
    g_surf.seq = seq; g_surf.state = state; memcpy(g_surf.s, s, sizeof s); memcpy(g_surf.n, n, sizeof n);
    InterlockedExchange(&g_stuckLock, 0);
    if (lines++ < 60) HF_API(mod)->log(mod, "surface: hit %ld: %s%s, %.2f m from the blast point, faces (%.2f %.2f %.2f); %d cast(s)", (long)seq,
        state == 1 ? "found" : state == 2 ? "nothing there any more; the next thing along the shot" : state == 3 ? "nothing there and nothing behind it" : "no raycast now (the old way)",
        state == 1 ? which ? " (a crate, vehicle or body)" : " (ground, rock or building)" : "", (double)off, (double)n[0], (double)n[1], (double)n[2], casts);
}
/* The game thread: the spear's own unit, made when a spear shows and there is none (or the one there was is gone). */
static void SpearTick(HfMod* mod)
{
    static uintptr_t triedWorld; static uint32_t triedPack; static int tries, lines, made; static ULONGLONG nextAt; static const char* told;
    const HfApi* hf = HF_API(mod);
    if (!IMP_STUCK || !IMP_STUCK_OWN || g_ndState <= 0) return;
    float F[12]; LONG need; uint32_t ref, pref, back = 0; uintptr_t sw = 0, pw = 0;
    PoseLock();
    need = g_spearNeed; memcpy(F, g_spearF, sizeof F); ref = (uint32_t)g_spearRef; pref = (uint32_t)g_cs[g_stuckSlot].packRef;
    PoseUnlock();
    if (ref == 0 && !need) return;
    void* pu = pref != 0 ? g_ndUnitOf(pref) : NULL;
    if (pu != NULL && (!Rd(mod, (uintptr_t)pu + 0x8u, &back, 4) || back != pref || !Rd(mod, (uintptr_t)pu + 0x18u, &pw, 8) || pw < 0x10000)) { pu = NULL; pw = 0; }
    if (ref != 0)
    {
        void* su = SpearUnit(mod, ref, &sw);
        if (su != NULL && (pw == 0 || sw == pw))
        {
            if (need) { PoseLock(); g_spearNeed = 0; PoseUnlock(); }
            return;   /* it is there (no pack just now: it waits) */
        }
        PoseLock(); if ((uint32_t)g_spearRef == ref) { g_spearRef = 0; g_spearObj = NULL; g_spearWorld = 0; g_spearW18 = 0; g_spearW18Read = 0; } PoseUnlock();
        if (lines++ < 20) hf->log(mod, "stuck: the spear's own unit %08x %s: forgotten (the next spear that shows gets a new one)", ref, su == NULL ? "is gone (its world ended, or the game took it away)" : "lives in another world than your pack");
    }
    if (!need) return;
    const char* why = NULL; ULONGLONG now = GetTickCount64();
    float M[16] __attribute__((aligned(16)));
    if (pw == 0) why = "your pack's unit does not read";
    else if (g_ndWorld == NULL || g_ndWorld() != pw) why = "your pack is not in the main world";   /* review 0.1.50: NodesDone updates units of that world only */
    else if (g_spawnUnit == NULL) why = "the engine's unit spawn is not hooked (see 'spawn hooks' at the start of this log)";
    else if (g_ourRod == 0 || g_rodWorld != pw) why = "the game was not seen spawning a rod of ours in your pack's world (the rod's package may not be loaded there)";
    else if (!ImpSpearRoot(F, IMP_STUCK_OWN_BACK, IMP_STUCK_OWN_DROP, NULL, M)) why = "the spear's frame is no number";
    if (why == NULL)
    {
        if (triedWorld != pw || triedPack != pref) { triedWorld = pw; triedPack = pref; tries = 0; nextAt = 0; }   /* review 0.1.50: a new pack counts anew (a new world may sit at the old one's address) */
        if (tries >= IMP_STUCK_OWN_TRIES) why = "the spawns for this world are used up";
        else if (now < nextAt) return;   /* the last try was a moment ago */
    }
    if (why != NULL)
    {
        g_spearWhy = why;
        if (told != why && lines++ < 20) { told = why; hf->log(mod, "stuck: no unit of its own for the spear (%s): it is drawn on the pack's spare rod, as before", why); }
        PoseLock(); g_spearNeed = 0; PoseUnlock();   /* asked again by the next frame a spear shows */
        return;
    }
    tries++; nextAt = now + 2000u;
    uint64_t res = g_ourRod, none = 0; uint32_t h = 0;
    void* obj = g_spawnUnit((void*)pw, &res, &none, M, 0, 0, 1, 0);
    if (obj == NULL || !Rd(mod, (uintptr_t)obj + 0x8u, &h, 4) || h == 0 || h == 0xFFFFFFFFu)
    {
        g_spearWhy = "the engine spawned nothing";
        if (lines++ < 20) hf->log(mod, "stuck: the engine spawned nothing for the spear's own unit (try %d of %d): it is drawn on the pack's spare rod, as before", tries, IMP_STUCK_OWN_TRIES);
        return;
    }
    /* 0.1.51: it is ours because our own call just returned it; all that is asked is that its handle leads back to it */
    uintptr_t w18 = 0; int w18Read = Rd(mod, (uintptr_t)obj + 0x18u, &w18, 8);
    void* byHandle = g_ndUnitOf(h);
    if (byHandle != obj)
    {
        g_spearWhy = "the spawned unit is not found by its handle";
        if (lines++ < 20) hf->log(mod, "stuck: the unit the engine spawned for the spear (%08x, object %p) is not found by its handle (that gives %p): left as it is (try %d of %d)", h, obj, byHandle,
            tries, IMP_STUCK_OWN_TRIES);
        return;
    }
    PoseLock(); g_spearObj = obj; g_spearWorld = pw; g_spearW18 = w18; g_spearW18Read = w18Read ? 1 : 0; g_spearRef = (LONG)h; g_spearNeed = 0; PoseUnlock();
    g_spearWhy = "there is one";
    if (made++ < 20)
        hf->log(mod, "stuck: the spear is a unit of its own from now on: unit %08x of cookie/impaler/rod (%016llx) in world %p, spawned as World.spawn_unit does (no name, 0, 0, 1, 0; "
            "the game spawned its last rod with %s, s5 %u, s6 %s, s7 %u, s8 %s), spawn %d of %d for this world; told by the spawn itself (object %p; its +0x18 reads %p: %s)",
            h, (unsigned long long)res, (void*)pw, g_rodNameNull ? "no name" : "a name", g_rodS5, g_rodS6 ? "set" : "0", (unsigned)g_rodS7, g_rodS8 ? "set" : "0", tries, IMP_STUCK_OWN_TRIES,
            obj, (void*)w18, !w18Read ? "not readable" : w18 == pw ? "that world" : "NOT that world");
}
static void StuckDraw(HfMod* mod)
{
    static LONG seq; static float F[12]; static int have, shown, lines; static uint32_t hidRef, shownRef; static ULONGLONG hidAt;
    static uint32_t rideRef; static int rideNode, rideDone; static float rideL[12], rideF[12]; static ULONGLONG rideGoneAt;   /* 0.1.45 */
    static float from0[3]; static int haveFrom;   /* 0.1.49: where the shot came from, for the frame made again from the dart's own hit */
    static int surfWait, hold; static float Fnext[12];   /* 0.1.59: the surface is not known yet; nothing was there: kept back until no enemy was hit either (hold 2: Fnext, the next thing along the shot) */
    static float F0[12];   /* 0.1.53: the frame along the shot's own line, for a hit on an enemy (F is tipped down, for ground and walls) */
    if (!IMP_STUCK || g_ndSetPose == NULL) return;
    uint32_t pref = (uint32_t)g_cs[g_stuckSlot].packRef, back = 0;
    if (shown && shownRef != 0 && shownRef != pref)
    {
        /* review 0.1.43: the pack changed (dropped, swapped) while the spear showed: hidden on the old one, if it still exists */
        void* ou = g_ndUnitOf(shownRef); uint32_t ob = 0;
        if (ou != NULL && Rd(mod, (uintptr_t)ou + 0x8u, &ob, 4) && ob == shownRef)
        {
            float h[16]; memcpy(h, kRodPose[IMP_STUCK_ROD], sizeof h); h[12] = h[13] = h[14] = NODE_GONE;
            g_ndSetPose(shownRef, IMP_ROD_NODE0 + IMP_STUCK_ROD, h); StuckSleeves(shownRef, h, NULL); NodesDone((uintptr_t)ou);
        }
        shown = 0; shownRef = 0; hidRef = 0;
    }
    void* pu = pref != 0 ? g_ndUnitOf(pref) : NULL;
    if (pu == NULL || !Rd(mod, (uintptr_t)pu + 0x8u, &back, 4) || back != pref)
    {
        StuckOwn(mod, NULL, NULL, seq, GetTickCount64(), 0);   /* 0.1.50: no pack: no spear, its own unit is hidden too */
        return;
    }
    float hit[3], heat, ss[3], sn[3]; ULONGLONG at; LONG s, sseq; int sstate;
    while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
    memcpy(hit, g_stuck.hit, sizeof hit); at = g_stuck.at; s = g_stuck.seq; heat = g_stuck.heat;
    sseq = g_surf.seq; sstate = g_surf.state; memcpy(ss, g_surf.s, sizeof ss); memcpy(sn, g_surf.n, sizeof sn);   /* 0.1.59 */
    InterlockedExchange(&g_stuckLock, 0);
    ULONGLONG now = GetTickCount64();
    if (s != seq)
    {
        float G[16], from[3] = {0.0f, 0.0f, 0.0f}; uint32_t gref = (uint32_t)g_cs[g_stuckSlot].gunRef; const char* by = NULL;
        seq = s; have = 0; rideRef = 0; rideDone = 0; rideGoneAt = 0;
        if (gref != 0 && CabWorld(mod, gref, 9, G)) { memcpy(from, G + 12, sizeof from); by = "the gun"; }
        else if (CabWorld(mod, pref, IMP_STUCK_PARENT, G)) { memcpy(from, G + 12, sizeof from); by = "the pack (the gun's pose did not read)"; }
        float dipWas = 0.0f;
        if (by != NULL) have = ImpStuckFrame(from, hit, IMP_STUCK_DEPTH + IMP_STUCK_PUSH, IMP_STUCK_TIP, F0);   /* 0.1.46: + the push */
        /* 0.1.53 (play 12-09: a near-level shot laid the spear flat on the grass): tipped down to IMP_STUCK_MIN_DIP below level about
         * where it went in (imp_logic.h ImpStuckFrameDip); an enemy hit takes the shot's own line again below (F0) */
        if (have) have = ImpStuckFrameDip(from, hit, IMP_STUCK_PUSH, IMP_STUCK_DEPTH, IMP_STUCK_TIP, IMP_STUCK_MIN_DIP, F, &dipWas);
        haveFrom = by != NULL; memcpy(from0, from, sizeof from0);
        surfWait = IMP_SURF && have; hold = 0;   /* 0.1.59 */
        float dx = hit[0] - from[0], dy = hit[1] - from[1], dz = hit[2] - from[2];
        if (lines++ < 60) HF_API(mod)->log(mod, "stuck: hit %ld %.1f m from %s: %s", (long)s, (double)sqrtf(dx * dx + dy * dy + dz * dz), by ? by : "nothing (no pose reads)",
            have ? "drawn" : "NOT drawn (no direction)");
        if (have && dipWas < IMP_STUCK_MIN_DIP && lines++ < 60) HF_API(mod)->log(mod, "stuck: hit %ld came in %.1f deg below level: the spear is tipped to %.0f deg about where it went in (an enemy hit keeps its own line)",
            (long)s, (double)dipWas, (double)IMP_STUCK_MIN_DIP);
    }
    if (surfWait && (sseq == s || now - at > IMP_SURF_WAIT_MS))
    {
        /* 0.1.59: the surface it hit is known (SurfTick, the game thread): in there, head first, instead of the blast point + the push */
        float d[3] = {hit[0] - from0[0], hit[1] - from0[1], hit[2] - from0[2]}, nf[12], was = 0.0f; static int told;
        surfWait = 0;
        if (sseq != s) { if (lines++ < 60) HF_API(mod)->log(mod, "stuck: hit %ld: the surface was not told in time: the old way", (long)s); }
        else if ((sstate == 1 || sstate == 2) && ImpStuckFrameSurf(d, ss, sn, IMP_SURF_DEPTH, IMP_STUCK_TIP, IMP_SURF_MIN_DEG, nf, &was))
        {
            if (sstate == 1) memcpy(F, nf, sizeof F); else { memcpy(Fnext, nf, sizeof Fnext); hold = 2; }
            if (told++ < 40) HF_API(mod)->log(mod, "stuck: hit %ld goes into the surface at %.2f %.2f %.2f, %.0f cm deep; the shot met it at %.0f deg%s", (long)s,
                (double)ss[0], (double)ss[1], (double)ss[2], (double)(100.0f * IMP_SURF_DEPTH), (double)was, was < IMP_SURF_MIN_DEG ? " (turned in)" : "");
        }
        else if (sstate == 3) hold = 1;
    }
    int show = have && !surfWait && ImpStuckShows(now, at, (unsigned)(IMP_STUCK_S * 1000.0f));
    const float* FF = F;
    if (IMP_STUCK_RIDE && show && !rideDone)
    {
        /* 0.1.53: what it hit is looked for with the shot's own line (F0); an enemy found (or one whose unit does not read): that line
         * is the spear's frame again, no dip in an enemy */
        uint32_t who = 0; float Ft[12]; memcpy(Ft, F0, sizeof Ft);
        int got = StuckRideFind(mod, hit, at, Ft, haveFrom ? from0 : NULL, &rideRef, &rideNode, rideL, &who);
        if (got != 0) { memcpy(F, Ft, sizeof F); hold = 0; }
        if (got != 0 || now - at > IMP_STUCK_RIDE_MS)
        {
            rideDone = 1;
            if (got <= 0)
            {
                rideRef = 0;
                if (lines++ < 60 && got < 0) HF_API(mod)->log(mod, "stuck: hit %ld stays where it hit (entity %u, which the dart hit, has no unit that reads)", (long)s, who);
                else if (lines <= 60 && who != 0) HF_API(mod)->log(mod, "stuck: hit %ld stays where it hit (no hit by the dart itself; a kind %d hit on entity %u near it was not taken)", (long)s, rideNode, who);
                else if (lines <= 60) HF_API(mod)->log(mod, "stuck: hit %ld stays where it hit (no hit on a unit near it)", (long)s);
            }
            else memcpy(rideF, F, sizeof rideF);
        }
    }
    if (show && hold)
    {
        /* 0.1.59: what it hit is gone (a snapped tree) and it was no enemy: in the next thing along its way, or nowhere */
        if (IMP_STUCK_RIDE && !rideDone) show = 0;
        else if (hold == 2) { memcpy(F, Fnext, sizeof F); hold = 0; }
        else { have = 0; show = 0; hold = 0; if (lines++ < 60) HF_API(mod)->log(mod, "stuck: hit %ld: nothing is left to stick in: no spear", (long)s); }
    }
    if (IMP_STUCK_RIDE && show && rideRef != 0)
    {
        float W[16];
        if (CabWorld(mod, rideRef, rideNode, W) && ImpRideWorld(W, rideL, rideF)) rideGoneAt = 0;
        else if (rideGoneAt == 0) rideGoneAt = now != 0 ? now : 1;
        else if (now - rideGoneAt > IMP_STUCK_RIDE_GONE_MS)
        {
            if (lines++ < 60) HF_API(mod)->log(mod, "stuck: hit %ld: the unit it rode (or that part of it) is gone: the spear goes with it", (long)s);
            rideRef = 0; have = 0; show = 0;
        }
        FF = rideF;
    }
    /* 0.1.50: the spear itself is a unit of its own when there is one; the pack's spare rod keeps its place (the heat sleeves
     * ride it, and the steadiness is still measured on it) but is drawn as nothing */
    int own = StuckOwn(mod, pu, show ? FF : NULL, s, now, at);
    {
        static LONG toldSeq; static int ownLines;
        if (IMP_STUCK_OWN && show && !own && toldSeq != s && now - at > 3000u)
        {
            toldSeq = s;
            if (ownLines++ < 30) HF_API(mod)->log(mod, "stuck: hit %ld is drawn on the pack's spare rod, not as a unit of its own (%s)", (long)s, g_spearWhy);
        }
    }
    float P[16], P0[16], pose[16], rod[16], sc[3] = {0.0f, 0.0f, 0.0f};
    /* 0.1.49 the steady spear (config.h IMP_STUCK_STEADY). What is measured, per hit: (a) "left": how far the rod's node is from
     * where the last step put it, read before this step touches the pack (StuckProbe): the game moved the pack after our step;
     * (b) "behind": how far the pack's pose moves when its unit is updated before it is read: it was a frame old;
     * (c) how far the rod's node is from its place after the pose is set, and after it is set again. */
    static LONG stSeq, stTold; static int stN, stAgain; static float stLeft, stBehind, stFrame, stMove, stTurn, stOff1, stOff2, lastO[3], prevP[16]; static int haveLast, havePrev;
    int haveP0 = 0;
    if (stSeq != s) { stSeq = s; stTold = 0; stN = stAgain = 0; stLeft = stBehind = stFrame = stMove = stTurn = stOff1 = stOff2 = 0.0f; haveLast = havePrev = 0; }
    if (IMP_STUCK_STEADY && show)
    {
        /* review 0.1.49: a spear that rides moves with what it rides, so "left" is measured on a spear that stays only */
        if (haveLast && g_stuckPreOk && rideRef == 0) { float d = clen(csub(cvp(g_stuckPre), cvp(lastO))); if (d > stLeft) stLeft = d; }
        haveP0 = CabWorld(mod, pref, IMP_STUCK_PARENT, P0);
        NodesDone((uintptr_t)pu);
    }
    haveLast = 0;
    if (show && CabWorld(mod, pref, IMP_STUCK_PARENT, P))
    {
        StuckPose(P, FF, pose); shown = 1; shownRef = pref;
        if (IMP_STUCK_STEADY)
        {
            /* where the spear's point would be drawn had its place been worked out in another pose of the pack than the one it is drawn in */
            CV o = cvp(FF + 9);
            if (haveP0)
            {
                float mv = 0.0f, tn = 0.0f, d = clen(csub(cout(P, cin(P0, o, 1), 1), o));
                ImpPoseShake(P0, P, 0.0f, &mv, &tn);
                if (d > stBehind) stBehind = d;
                if (mv > stMove) stMove = mv;
                if (tn > stTurn) stTurn = tn;
            }
            if (havePrev) { float d = clen(csub(cout(P, cin(prevP, o, 1), 1), o)); if (d > stFrame) stFrame = d; }
            memcpy(prevP, P, sizeof prevP); havePrev = 1;
        }
        /* 0.1.44: the heat it was shot with, cooling over IMP_STUCK_COOL_S (the gun's sleeves' look at that heat) */
        static const float e[3] = {IMP_SHELL_E0, IMP_SHELL_E1, IMP_SHELL_E2}; float f[3];
        float hv = ImpStuckHeat(heat, (float)(now - at) / 1000.0f, IMP_CHARGE_FULL_S, IMP_CHARGE_LIMIT_S, IMP_STUCK_COOL_S);
        ImpSoakShells(hv, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S, IMP_CHARGE_LIMIT_S, IMP_SOAK_SPREAD_S, IMP_SHELL_M, e, sc, f);
        static LONG heatSeq; static int heatLines;
        if (heatSeq != s && now - at > 300u && heatLines++ < 40)
        {
            heatSeq = s; HF_API(mod)->log(mod, "stuck: hit %ld heat %.2f s held (%s), now %.2f: sleeves %.2f %.2f %.2f", (long)s, (double)heat,
                heat < 0.0f ? "not known: cold" : "from the shot", (double)hv, (double)sc[0], (double)sc[1], (double)sc[2]);
        }
    }
    else
    {
        if (!shown && hidRef == pref && now - hidAt < 2000u) return;   /* hidden already */
        memcpy(pose, kRodPose[IMP_STUCK_ROD], sizeof pose); pose[12] = pose[13] = pose[14] = NODE_GONE;
        shown = 0; shownRef = 0; hidRef = pref; hidAt = now; havePrev = 0;
    }
    memcpy(rod, pose, sizeof rod); if (own) rod[12] = rod[13] = rod[14] = NODE_GONE;
    g_ndSetPose(pref, IMP_ROD_NODE0 + IMP_STUCK_ROD, rod);
    StuckSleeves(pref, pose, sc);
    NodesDone((uintptr_t)pu);
    if (IMP_STUCK_STEADY && shown)
    {
        float R[16], P2[16], lever = clen(csub(cvp(FF + 9), cvp(P + 12)));
        if (!own && CabWorld(mod, pref, IMP_ROD_NODE0 + IMP_STUCK_ROD, R))   /* review 0.1.50: drawn as nothing (scale 0.001) its world pose does not read */
        {
            float e1 = clen(csub(cvp(R + 12), cvp(FF + 9))), e2 = e1; int okR = 1;
            if (e1 > IMP_STUCK_STEADY_M && CabWorld(mod, pref, IMP_STUCK_PARENT, P2))
            {
                /* the pack's pose was not the one its unit was updated with: once more, from the pose as it is now */
                StuckPose(P2, FF, pose);
                memcpy(rod, pose, sizeof rod); if (own) rod[12] = rod[13] = rod[14] = NODE_GONE;
                g_ndSetPose(pref, IMP_ROD_NODE0 + IMP_STUCK_ROD, rod);
                StuckSleeves(pref, pose, sc);
                NodesDone((uintptr_t)pu);
                stAgain++;
                okR = CabWorld(mod, pref, IMP_ROD_NODE0 + IMP_STUCK_ROD, R);   /* review 0.1.49: a read that fails leaves no place behind */
                if (okR) e2 = clen(csub(cvp(R + 12), cvp(FF + 9)));
            }
            if (e1 > stOff1) stOff1 = e1;
            if (okR && e2 > stOff2) stOff2 = e2;
            if (okR) { memcpy(lastO, R + 12, sizeof lastO); haveLast = 1; }
        }
        stN++;
        static int stLines;
        if (!stTold && now - at > 3000u)
        {
            stTold = 1;
            if (stLines++ < 30)
                HF_API(mod)->log(mod, "stuck: hit %ld steady over %d frames, %.1f m from the pack%s: [a] the pack's pose moved up to %.1f mm / %.3f deg when its unit was updated before the read (worked out in the old one the spear's point would be %.3f m off); "
                    "[b] one frame of the pack's own motion is up to %.3f m at the spear; [c] read back after the set the point was up to %.4f m off, set again in %d frame(s), then within %.4f m; "
                    "[d] by the next frame the game had it up to %.3f m from there (a spear that stays only)",
                    (long)s, stN, (double)lever, own ? (rideRef != 0 ? " (riding; the rod is a unit of its own: [a] and [b] are what the heat sleeves still ride, [c] and [d] are not measured)" : " (the rod is a unit of its own: [a] and [b] are what the heat sleeves still ride, [c] and [d] are not measured)") : rideRef != 0 ? " (riding)" : "", (double)(stMove * 1000.0f), (double)(stTurn * 57.29578f), (double)stBehind,
                    (double)stFrame, (double)stOff1, stAgain, (double)stOff2, (double)stLeft);
        }
    }
}
/* 0.1.49: the stuck rod's node as the game left it, read before this render step touches the pack (StuckDraw's "left" measure) */
static void StuckProbe(HfMod* mod)
{
    float R[16]; uint32_t pref = (uint32_t)g_cs[g_stuckSlot].packRef;
    g_stuckPreOk = 0;
    if (!IMP_STUCK || !IMP_STUCK_STEADY || pref == 0 || !g_cabBuildOk) return;
    g_cabQuiet = 1;
    if (CabWorld(mod, pref, IMP_ROD_NODE0 + IMP_STUCK_ROD, R)) { memcpy(g_stuckPre, R + 12, sizeof g_stuckPre); g_stuckPreOk = 1; }
    g_cabQuiet = 0;
}
static void CabStepDetour(void* app)
{
    if (g_cabMod != NULL && InterlockedCompareExchange(&g_cabBusy, 1, 0) == 0)
    {
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        float dt = g_cabLastQpc.QuadPart ? (float)((double)(now.QuadPart - g_cabLastQpc.QuadPart) / (double)g_cabQpf.QuadPart) : 0.0f;
        g_cabLastQpc = now;
        StuckProbe(g_cabMod);   /* 0.1.49: before anything here touches the pack */
        PoseQApply(g_cabMod);   /* 0.1.16: our pieces' poses, again in step with the gun */
        for (int i = 0; i < CAB_SLOTS; i++) if (g_cs[i].packRef != 0) CabDraw(g_cabMod, &g_cs[i], dt < 0.0f ? 0.0f : dt > 0.1f ? 0.1f : dt);
        StuckDraw(g_cabMod);   /* 0.1.43 */
        InterlockedExchange(&g_cabBusy, 0);
    }
    g_cabStep(app);
}
/* The game thread: one slot's pack and gun units and whether to connect. Another pack (or none): the old one parked first. */
static void CabSlotSet(HfMod* mod, CabSlot* S, uint32_t pref, uint32_t gref, int want, const char* whose)
{
    if (pref != (uint32_t)S->packRef)
    {
        while (InterlockedCompareExchange(&g_cabBusy, 1, 0) != 0) Sleep(0);
        uint32_t old = (uint32_t)S->packRef;
        if (old != 0 && S->c > 0.0f) { InterlockedExchange(&S->want, 0); S->c = 1e-6f; CabDraw(mod, S, 1.0f); }
        InterlockedExchange(&S->packRef, (LONG)pref); S->c = 0.0f; S->haveSeat = 0; S->drawnRef = 0; S->reachOn = 0; S->reachPeak = 0.0f;
        InterlockedExchange(&g_cabBusy, 0);
        if (g_cabLines++ < 60) HF_API(mod)->log(mod, "cable: %s pack unit %08x -> %08x", whose, old, pref);
    }
    InterlockedExchange(&S->gunRef, (LONG)gref); InterlockedExchange(&S->want, want);
}

/* ---- 0.1.19 co-op: the other players' cables ---------------------------------------------------------------------------
 * Your Impaler tells the others (HellForge's mod channel: send / HF_ON_MESSAGE, the EXO-K's way) when you plug in and out,
 * again every 3 s while plugged in (a late joiner, a lost message). Theirs draws your cable on your pack and gun there; ours
 * draws theirs here. Their pack: their inventory record's backpack; their gun: their hand (the wielder's slot 0, as
 * HellForge's own weapon poll reads it). Both must be the Impaler's. No word for 10 s: theirs is taken as unplugged. */
/* 0.1.63: the messages are imp_coop.h's (version 2); this is what we know of each teammate, in step with g_cs (0 is you). */
#ifdef IMP_FX_BOLTN
typedef struct { ImpBolt b[IMP_FX_BOLTN]; uint32_t rng, lastRef; ULONGLONG refreshAt; int lines, holdOn; unsigned shows; } BoltSet;
#endif
typedef struct
{
    uint64_t peer; ULONGLONG heard; ImpMsg said;                            /* whose, and his last word */
    uint32_t pack, gunRef; ULONGLONG packAt;                                /* the pack he wore last (and when), the unit of his gun */
    ImpHostBlast host; uint32_t hostPack;                                   /* we host: the blast he asked for */
    ImpMateLook look; uint32_t gunWas, packWas, mask; int loadedWas, rodsWas, redWas; float redT, gunRefresh, packRefresh, scopeWas, packGauge;
#ifdef IMP_FX_BOLTN
    BoltSet bolts;
#endif
} ImpMate;
static ImpMate g_mates[CAB_SLOTS];
_Static_assert(CAB_SLOTS == 4, "g_mateIds, imp_coop.h");
static ImpAsk g_ask;                        /* we joined: the blast we asked the host for */
static uint32_t g_blownRef; static ULONGLONG g_ultCheck;    /* a teammate's pack that blew (its unit): not drawn; when to say whether the blast showed here */
static float g_myHeld; static int g_myLoaded; static uint32_t g_myRods = IMP_RODS_UNKNOWN;    /* GunFx / PackTick: ours, for the others */
static int g_cabNet, g_cabNetLines;
static int g_myPick;                        /* 0.1.68 GunFx: OVERLOAD is picked on the gun in our hands */
static int g_myOver; static float g_myOverS;    /* 0.1.67 GunFx: OVERLOAD held (1), held to its end (2), and how long */
/* 0.1.67: what is heard of each teammate, in step with g_mates; kept apart from it, so a player who left can still be silenced */
static struct { uint64_t peer; ImpMateSnd s; uint32_t say; ULONGLONG sayAt; } g_mateSnd[CAB_SLOTS];
static uint64_t EntityResource(HfMod* mod, uint32_t entity)
{
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod);
    uint32_t check = 0; uint64_t resource = 0;
    if (entity == 0 || entity == 0xFFFFFFFFu || record == NULL) return 0;
    const uint8_t* d = record(entity);
    if (d == NULL || !Rd(mod, (uintptr_t)d + 8, &check, 4) || check != entity || !Rd(mod, (uintptr_t)d, &resource, 8)) return 0;
    return resource;
}
/* the Impaler pack on that Helldiver's back, or 0 (no side effects: PackWorn keeps g_wornPack for yours) */
static uint32_t PackOn(HfMod* mod, uint32_t avatar)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(mod); uint64_t records = 0; uint32_t index = 0, pack = 0;
    if (!inv || !Map(mod, inv + 0x28u, avatar, &index) || index >= 0x10000u || !Rd(mod, inv + 0x50u, &records, 8) || records < 0x10000 ||
        !Rd(mod, (uintptr_t)records + (uintptr_t)index * 0x30u + 0x0Cu, &pack, 4)) return 0;
    return EntityResource(mod, pack) == (uint64_t)g_pack ? pack : 0;
}
/* the Impaler in that Helldiver's hands, or 0 */
static uint32_t GunIn(HfMod* mod, uint32_t avatar)
{
    uintptr_t w = (uintptr_t)hf_global_WielderManager(mod); uint64_t slots = 0; uint32_t inst = 0, held = 0;
    if (!w || !Map(mod, w + 0x30u, avatar, &inst) || inst >= 0x10000u || !Rd(mod, w + 0x60u, &slots, 8) || slots < 0x10000 ||
        !Rd(mod, (uintptr_t)slots + (uintptr_t)inst * 0x1D0u, &held, 4) || held == avatar) return 0;
    return EntityResource(mod, held) == (uint64_t)g_weapon ? held : 0;
}
/* the Helldiver of the player a peer id names (a message's sender), or 0 (the EXO-K's AvatarOfPeer) */
static uint32_t AvatarOfPeer(HfMod* mod, uint64_t peerId)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod); uint32_t count = 99;
    if (!pm || peerId == 0 || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*) || hf->entity_of_network == NULL ||
        !Rd(mod, pm + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t peer = 0; uint32_t state = 0, network = 0x7FFF;
        if (!Rd(mod, pm + 0x2C8u + 0x38u * i, &peer, 8) || peer != peerId) continue;
        if (!Rd(mod, pm + 0x2E0u + 0x38u * i, &state, 4) || state != 3 || !Rd(mod, pm + 0x3A8u + 0x20u * i, &network, 4) || network == 0x7FFF) return 0;
        uint32_t entity = hf->entity_of_network(mod, network);
        return entity != 0xFFFFFFFFu ? entity : 0;
    }
    return 0;
}
/* This machine's own peer id (Backhand reads it the same way), or 0 */
static uint64_t LocalPeer(HfMod* mod) { uintptr_t u = (uintptr_t)hf_global_LocalUser(mod); uint64_t p = 0; return u && Rd(mod, u + 0xB398u, &p, 8) ? p : 0; }
/* An entity's network id, the same on every machine (its record's +0x10), or IMP_NO_NET */
static uint16_t NetOf(HfMod* mod, uint32_t entity)
{
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod); uint32_t check = 0, net = IMP_NO_NET;
    if (entity == 0 || entity == 0xFFFFFFFFu || record == NULL) return IMP_NO_NET;
    const uint8_t* d = record(entity);
    return d != NULL && Rd(mod, (uintptr_t)d + 8, &check, 4) && check == entity && Rd(mod, (uintptr_t)d + 0x10, &net, 4) && net < IMP_NO_NET ? (uint16_t)net : IMP_NO_NET;
}
static int CoSend(HfMod* mod, uint64_t to, ImpMsg* m) { m->magic = IMP_MSG_MAGIC; m->version = IMP_MSG_VERSION; return HF_API(mod)->send(mod, to, m, sizeof *m) == 0; }
/* 0.1.67: our gun just did that (IMP_SAY_*): the others play it. Our own machine plays it itself and drops its own word (CabOnMessage) */
static void CoSay(HfMod* mod, int what)
{
    static uint16_t n;
    if (g_role == HF_SESSION_SOLO || g_cabNet <= 0) return;
    ImpMsg m; memset(&m, 0, sizeof m); m.kind = IMP_MSG_SOUND; m.flags = (uint8_t)what; m.seq = ++n; m.pack = IMP_NO_NET; m.rods = IMP_RODS_UNKNOWN;
    int ok = CoSend(mod, HF_TO_ALL, &m);
    if (!ok && g_cabNetLines++ < 80) HF_API(mod)->log(mod, "co-op: a sound of ours (%d) was NOT sent", what);
}
static int CoAnswer(HfMod* mod, uint64_t to, int kind, uint16_t seq, uint16_t pack)
{
    ImpMsg m; memset(&m, 0, sizeof m); m.kind = (uint8_t)kind; m.seq = seq; m.pack = pack; m.rods = IMP_RODS_UNKNOWN;
    int ok = CoSend(mod, to, &m);
    if (g_cabNetLines++ < 80) HF_API(mod)->log(mod, "co-op: %s (question %u, pack net %u): %s", kind == IMP_MSG_BLAST_DONE ? "told the others the pack blew" : "told a teammate: no blast, keep the pack", seq, pack, ok ? "sent" : "NOT sent");
    return ok;
}
/* The Ultimatum's blast at a place, made by this machine (alone or hosting; the loader refuses it to a machine that joined). The loader's
 * blast is in this machine's world only: the game's own callers send rpc_do_explosion after theirs (its overcharge, game.dll 0x73DFB4 then
 * 0x73DFFE), so a host does too, and every machine draws it and hurts what is its own. The answer is spawn_explosion's. */
static int BlastHere(HfMod* mod, const float pos[3], uint64_t credit)
{
    const HfApi* hf = HF_API(mod); int r = hf->spawn_explosion(mod, HF_EXPLOSION_GP20_ULTIMATUM_IMPACT, pos);
    if (r == 0 || r == (int)HF_ACT_WAITING || g_role != HF_SESSION_HOST) return r;
    if (hf->size < offsetof(HfApi, rpc_send) + sizeof(void*) || hf->rpc_send == NULL) return r;
    HfRpc_do_explosion x; memset(&x, 0, sizeof x); memcpy(x.vector3, pos, 12);
    x.unsigned_value = (int32_t)HF_EXPLOSION_GP20_ULTIMATUM_IMPACT; x.entity = x.entity_2 = x.entity_3 = (int32_t)IMP_NO_NET; x.peer_id = credit;
    int no = hf_rpc_do_explosion_send(mod, HF_TO_ALL, &x);
    if (g_cabNetLines++ < 80) hf->log(mod, "co-op: blast at %.2f %.2f %.2f sent to the other machines: %s", (double)pos[0], (double)pos[1], (double)pos[2], no ? "REFUSED (they do not see it)" : "yes");
    return r;
}
/* Your pack goes up: here, or by asking the host (HF_ACT_WAITING until he answers). 0: there is no blast, so nothing may be taken. */
static int PackBlast(HfMod* mod, uint32_t pack, const float pos[3], int gunToo)
{
    const HfApi* hf = HF_API(mod); uint16_t net = NetOf(mod, pack);
    if (g_role != HF_SESSION_JOINER)
    {
        int r = BlastHere(mod, pos, LocalPeer(mod));
        if (r != 0 && r != (int)HF_ACT_WAITING && g_role == HF_SESSION_HOST && net != IMP_NO_NET) CoAnswer(mod, HF_TO_ALL, IMP_MSG_BLAST_DONE, 0, net);   /* question 0 is nobody's: the others stop drawing the pack */
        return r;
    }
    int send = 0;
    if (net == IMP_NO_NET) { if (g_cabNetLines++ < 80) hf->log(mod, "co-op: pack %u has no network id: the host cannot be asked for its blast", pack); return 0; }
    int r = ImpAskStep(&g_ask, net, GetTickCount64(), &send);
    if (send)
    {
        ImpMsg m; memset(&m, 0, sizeof m); m.kind = IMP_MSG_BLAST_ASK; m.flags = gunToo ? IMP_F_GUN_TOO : 0; m.seq = g_ask.seq; m.pack = net; m.rods = IMP_RODS_UNKNOWN;
        int ok = CoSend(mod, HF_TO_HOST, &m);
        if (g_cabNetLines++ < 80) hf->log(mod, "co-op: asked the host for the blast of pack %u (question %u, net %u): %s", pack, g_ask.seq, net, ok ? "sent" : "NOT sent");
    }
    return r == IMP_BLAST_WAIT ? (int)HF_ACT_WAITING : r == IMP_BLAST_YES ? (int)HF_ACT_DONE : 0;
}
/* this machine's copy of a teammate's pack: as many rods as he says */
static void MateRods(HfMod* mod, uint32_t pack, uint32_t rods)
{
    uintptr_t dep = (uintptr_t)hf_global_DepositManager(mod); uint64_t amounts = 0; uint32_t di = 0, have = 0;
    if (pack == 0 || rods > IMP_PACK_RODS || !dep || !Map(mod, dep + 0x20u, pack, &di) || di >= 0x10000u || !Rd(mod, dep + 0x50u, &amounts, 8) || amounts < 0x10000 ||
        !Rd(mod, (uintptr_t)amounts + (uintptr_t)di * 8u, &have, 4) || have > 64u || have == rods) return;
    HF_API(mod)->write((uintptr_t)amounts + (uintptr_t)di * 8u, &rods, 4);
}
/* every message not acted on, and why */
static void Ignored(HfMod* mod, uint64_t from, const ImpMsg* q, const char* why)
{
    static int n;
    if (n++ < 40) HF_API(mod)->log(mod, "co-op: message (kind %u, question %u, pack net %u) from %016llx ignored: %s", q->kind, q->seq, q->pack, (unsigned long long)from, why);
}
/* seat i's sounds are this player's from now on: a hold of the one before him is ended */
static void MateSndSlot(HfMod* mod, int i)
{
    if (g_mateSnd[i].peer == g_mates[i].peer) return;
    if (g_mateSnd[i].s.on) ImpSoundOf(HF_API(mod), mod, g_mateSnd[i].s.on == IMP_HOLD_OVERLOAD ? IMP_SND_OVERLOAD : IMP_SND_CHARGE, 0.0f, 1, i, 0.0f);
    memset(&g_mateSnd[i], 0, sizeof g_mateSnd[i]); g_mateSnd[i].peer = g_mates[i].peer;
}
static void CabOnMessage(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfApi* hf = HF_API(mod); const HfMessageEvent* m = (const HfMessageEvent*)event; ImpMsg q;
    if (event == NULL || event->kind != HF_ON_MESSAGE) return;
    int ok = ImpMsgCheck(m->data, m->bytes, IMP_PACK_RODS, &q);
    if (ok <= 0) { static int bad; if (bad++ < 10) hf->log(mod, "co-op: a message of %u bytes from %016llx %s: ignored", m->bytes, (unsigned long long)m->from, ok < 0 ? "is another Impaler version's" : "is not a good one"); return; }
    ULONGLONG now = GetTickCount64(); uint64_t me = LocalPeer(mod);
    if (m->from == 0 || m->from == me) { Ignored(mod, m->from, &q, m->from == 0 ? "it names no sender" : "it is our own"); return; }
    if (q.kind == IMP_MSG_BLAST_DONE || q.kind == IMP_MSG_BLAST_NO)
    {
        int ours = ImpAskAnswer(&g_ask, &q);
        if (!ours && q.kind == IMP_MSG_BLAST_NO) Ignored(mod, m->from, &q, "an answer to nothing we still ask");
        if ((ours || q.kind == IMP_MSG_BLAST_DONE) && g_cabNetLines++ < 80) hf->log(mod, "co-op: heard: pack net %u %s%s", q.pack, q.kind == IMP_MSG_BLAST_DONE ? "blew" : "did not blow", ours ? " (the host's answer to us)" : "");
        if (q.kind != IMP_MSG_BLAST_DONE) return;
        uint32_t pack = hf->entity_of_network(mod, q.pack); uintptr_t u = 0;
        if (!ours && NodesReady(mod) && EntityResource(mod, pack) == (uint64_t)g_pack) g_blownRef = OurUnit(mod, pack, 0, &u);
        g_ultCheck = now + 1500u;
        return;
    }
    uint32_t av = AvatarOfPeer(mod, m->from);
    if (me == 0 && av != 0 && (av == (uint32_t)g_heldAvatar || av == (uint32_t)g_lastAvatar)) { Ignored(mod, m->from, &q, "its Helldiver is ours (our own peer id does not read)"); return; }   /* our own word, should the id not read */
    int at = 0;
    for (int i = 1; i < CAB_SLOTS && !at; i++) if (g_mates[i].peer == m->from) at = i;
    for (int i = 1; i < CAB_SLOTS && !at; i++) if (g_mates[i].peer == 0) { at = i; memset(&g_mates[i], 0, sizeof g_mates[i]); g_mates[i].peer = m->from; g_mates[i].rodsWas = -1; }
    if (!at) { Ignored(mod, m->from, &q, "three other players are known already"); return; }
    ImpMate* M = &g_mates[at]; CabSlot* S = &g_cs[at];
    if (av != 0) S->avatar = av;
    if (q.kind == IMP_MSG_SOUND) { MateSndSlot(mod, at); g_mateSnd[at].say |= 1u << q.flags; g_mateSnd[at].sayAt = now; return; }   /* MatesSound plays it */
    if (q.kind == IMP_MSG_STATE)
    {
        LONG plugged = (q.flags & IMP_F_PLUGGED) != 0;
        if ((M->heard == 0 || plugged != S->plugged) && g_cabNetLines++ < 80) hf->log(mod, "cable co-op: Helldiver %u (another player) %s%s", av, plugged ? "plugged in: drawn here" : "unplugged", av == 0 ? " (no living Helldiver of his here: dead, or not in yet)" : "");
        if (((q.flags ^ M->said.flags) & IMP_F_CHARGING) != 0) { static int lines; if (lines++ < 40) hf->log(mod, "co-op: Helldiver %u %s", av, q.flags & IMP_F_CHARGING ? "holds a charge: his gun and pack show it" : "let go or fired"); }
        if ((M->said.flags & IMP_F_CHARGING) && !(q.flags & (IMP_F_CHARGING | IMP_F_LOADED)) && g_heldGun == 0)
            StuckShotHeat(ImpMateHeld(M->said.flags, M->said.held, now - M->heard, IMP_CHARGE_LIMIT_S));   /* he fired: how hot his spear is */
        M->said = q; M->heard = S->heard = now; InterlockedExchange(&S->plugged, plugged);
        if (q.rods != IMP_RODS_UNKNOWN && av != 0) MateRods(mod, PackOn(mod, av), q.rods);
        return;
    }
    if (g_role != HF_SESSION_HOST) { Ignored(mod, m->from, &q, "a blast is the host's to make, and we do not host"); return; }
    uint32_t pack = hf->entity_of_network(mod, q.pack);
    int his = pack != 0 && pack != 0xFFFFFFFFu && EntityResource(mod, pack) == (uint64_t)g_pack && ((av != 0 && PackOn(mod, av) == pack) || (M->pack == pack && now - M->packAt < 5000u));
    int what = ImpHostAsked(&M->host, &q, his, now);
    if (what == IMP_HOST_OPEN) M->hostPack = pack;
    if (g_cabNetLines++ < 80) hf->log(mod, "co-op: Helldiver %u asks for the blast of pack %u (question %u%s): %s", av, pack, q.seq, q.flags & IMP_F_GUN_TOO ? ", the gun too" : "",
        what == IMP_HOST_OPEN ? "yes" : what == IMP_HOST_IGNORE ? "being made" : what == IMP_HOST_SAY_DONE ? "made already" : his ? "no, he had one just now" : "no, that is not a pack he wears");
    if (what == IMP_HOST_SAY_DONE || what == IMP_HOST_SAY_NO) CoAnswer(mod, m->from, what == IMP_HOST_SAY_DONE ? IMP_MSG_BLAST_DONE : IMP_MSG_BLAST_NO, q.seq, q.pack);
}
/* We host: the blasts teammates asked for, at their pack (and gun) as this machine sees them */
static void HostBlasts(HfMod* mod)
{
    ULONGLONG now = GetTickCount64(); HfFn_UnitNodeWorldPosition wp = hf_fn_UnitNodeWorldPosition(mod);
    for (int i = 1; i < CAB_SLOTS; i++)
    {
        ImpMate* M = &g_mates[i]; ImpHostBlast* b = &M->host; uintptr_t u = 0; int r = 0, tried = 0;
        if (!b->open) continue;
        uint32_t ref = NodesReady(mod) && wp != NULL && g_role == HF_SESSION_HOST && EntityResource(mod, M->hostPack) == (uint64_t)g_pack ? OurUnit(mod, M->hostPack, 0, &u) : 0;
        const float* at = ref ? wp(ref, 14) : NULL;
        if (at != NULL && isfinite(at[0]) && isfinite(at[1]) && isfinite(at[2])) { float p[3] = {at[0], at[1], at[2]}; r = BlastHere(mod, p, M->peer); tried = 1; }
        if (r != 0 && r != (int)HF_ACT_WAITING)
        {
            uint32_t gun = GunIn(mod, g_cs[i].avatar), gr = (b->flags & IMP_F_GUN_TOO) ? (gun ? OurUnit(mod, gun, 1, &u) : M->gunRef) : 0; const float* ga = gr && g_ndUnitOf(gr) != NULL ? wp(gr, 9) : NULL;
            if (ga != NULL && isfinite(ga[0]) && isfinite(ga[1]) && isfinite(ga[2])) { float p[3] = {ga[0], ga[1], ga[2]}; BlastHere(mod, p, M->peer); }
            g_blownRef = ref; ImpHostEnd(b, 1, now); CoAnswer(mod, HF_TO_ALL, IMP_MSG_BLAST_DONE, b->seq, b->pack);
        }
        else if (now > b->until || (tried && r == 0))
        {
            if (g_cabNetLines++ < 80) HF_API(mod)->log(mod, "co-op: a teammate's blast was not made: %s", !tried ? "his pack's place does not read" : r == 0 ? "the game refused it" : "its files did not load in time");
            ImpHostEnd(b, 0, now); CoAnswer(mod, M->peer, IMP_MSG_BLAST_NO, b->seq, b->pack);
        }
    }
}
static void CabPeersTick(HfMod* mod, int mine)
{
    const HfApi* hf = HF_API(mod);
    if (g_cabNet == 0)
    {
        g_cabNet = -1;
        if (hf->size >= offsetof(HfApi, send) + sizeof(void*) && hf->send != NULL && hf->size >= offsetof(HfApi, subscribe) + sizeof(void*) && hf->subscribe != NULL &&
            hf->subscribe(mod, HF_ON_MESSAGE, CabOnMessage, NULL, 0) != 0) g_cabNet = 1;
        hf->log(mod, "cable co-op: %s", g_cabNet > 0 ? "every player's cable, charge and rods are drawn on every machine, blasts are the host's (HellForge's mod channel)" : "no mod channel here: other players' cables stay parked");
    }
    if (g_cabNet < 0) return;
    ULONGLONG now = GetTickCount64();
    static ULONGLONG roleAt; static ImpMsg sent; static ULONGLONG at;
    if (now - roleAt >= 250u)
    {
        static const char* const name[3] = {"alone", "hosting", "joined: the host makes our blasts"};
        HfSession s; memset(&s, 0, sizeof s); hf->session(mod, &s); roleAt = now;
        LONG role = s.role <= HF_SESSION_JOINER ? (LONG)s.role : HF_SESSION_SOLO;
        if (role != g_role) { if (g_cabNetLines++ < 80) hf->log(mod, "co-op: %s", name[role]); InterlockedExchange(&g_role, role); memset(&sent, 0xFF, sizeof sent); memset(&g_ask, 0, sizeof g_ask); }
        for (int i = 1; i < CAB_SLOTS; i++) if (g_mates[i].peer != 0) { uint32_t av = AvatarOfPeer(mod, g_mates[i].peer); if (av != 0) g_cs[i].avatar = av; }
    }
    /* yours, told to the others: a change at once, a held charge four times a second, else every 3 s (imp_coop.h ImpStateDue) */
    if (g_role != HF_SESSION_SOLO)
    {
        uint32_t me = g_heldAvatar != 0 ? (uint32_t)g_heldAvatar : (uint32_t)g_lastAvatar;
        int pack = me != 0 && g_wornPack != 0 && PackOn(mod, me) == g_wornPack, gun = g_heldGun != 0;
        ImpMsg m; memset(&m, 0, sizeof m);
        m.kind = IMP_MSG_STATE; m.pack = IMP_NO_NET; m.rods = pack ? (uint8_t)g_myRods : IMP_RODS_UNKNOWN;
        m.flags = (uint8_t)((mine ? IMP_F_PLUGGED : 0) | (g_myLoaded ? IMP_F_LOADED : 0) | (gun && g_myHeld > 0.0f ? IMP_F_CHARGING : 0) | (gun && g_myOver ? IMP_F_OVERLOAD : 0) | (gun && g_myOver == 2 ? IMP_F_BLOWING : 0) | (gun && g_myPick ? IMP_F_PICKED : 0));
        float hs = m.flags & IMP_F_CHARGING ? g_myHeld : m.flags & IMP_F_OVERLOAD ? g_myOverS : 0.0f;   /* 0.1.67: OVERLOAD may be held with no charge running */
        if (hs > 0.0f) m.held = (uint16_t)(hs < 0.01f * IMP_HELD_MAX_CS ? hs * 100.0f : IMP_HELD_MAX_CS);
        static ULONGLONG notBefore;
        if (now >= notBefore && ImpStateDue(&sent, &m, now - at, pack || gun || mine))
        {
            int ok = CoSend(mod, HF_TO_ALL, &m);
            if (((m.flags ^ sent.flags) & IMP_F_PLUGGED) && g_cabNetLines++ < 80) hf->log(mod, "cable co-op: told the others you %s%s", mine ? "plugged in" : "unplugged", ok ? "" : " (NOT sent)");
            if (ok) sent = m; else notBefore = now + 1000u;   /* refused (nobody there yet?): not again at once */
            at = now;
        }
    }
    if (g_ultCheck != 0 && now >= g_ultCheck)
    {
        int n = 0; for (int k = 0; k < 8; k++) n += g_ultAt[k] != 0 && now - g_ultAt[k] < 3000u;
        g_ultCheck = 0; if (g_cabNetLines++ < 80) hf->log(mod, "co-op: that blast on this machine: %d Ultimatum blast(s) seen in 3 s%s", n, n ? "" : " (NOT drawn here)");
    }
    HostBlasts(mod);
    /* theirs */
    for (int i = 1; i < CAB_SLOTS; i++)
    {
        CabSlot* S = &g_cs[i]; ImpMate* M = &g_mates[i];
        uint32_t av = S->avatar;
        if (M->peer == 0) continue;
        if (now - S->heard > 10000u) InterlockedExchange(&S->plugged, 0);
        uintptr_t u = 0;
        uint32_t pack = av ? PackOn(mod, av) : 0, gun = av ? GunIn(mod, av) : 0, sup = 0;
        if (IMP_CABLE_STOWED && av && gun == 0 && SupportSlot(mod, av, &sup) && EntityResource(mod, sup) == (uint64_t)g_weapon) gun = sup;   /* 0.1.59: holstered */
        if (pack != 0) { M->pack = pack; M->packAt = now; }
        /* 0.1.63 (play 12-26: you dropped gun and pack, your friend took them): the pack you wore last is on his back now, so it is his:
         * your cable lets go of it first, his is drawn from the next tick on */
        if (gun != 0 && gun == g_ourGun && g_heldGun == 0) { g_ourGun = 0; InterlockedExchange(&g_packRefill, 0); }
        if (pack != 0 && pack == g_wornPack)
        {
            if (g_cabNetLines++ < 80) hf->log(mod, "co-op: Helldiver %u wears pack %u, the one you had: it is his now", av, pack);
            g_wornPack = 0; continue;
        }
        uint32_t pref = pack ? OurUnit(mod, pack, 0, &u) : 0, gref = gun ? OurUnit(mod, gun, 1, &u) : 0;
        M->gunRef = gref; InterlockedExchange(&g_mateIds[i][0], (LONG)gun); InterlockedExchange(&g_mateIds[i][1], (LONG)av);
        CabSlotSet(mod, S, pref, pref ? gref : 0, S->plugged && pref != 0 && gref != 0, "another player's");
        if (pref == 0 && gref == 0 && !M->host.open && now - S->heard > 30000u) { S->avatar = 0; M->peer = 0; InterlockedExchange(&g_mateIds[i][0], 0); InterlockedExchange(&g_mateIds[i][1], 0); }   /* gone: the slot is free again */
    }
}

/* The game thread: which pack and gun units, and whether to connect; hooks the render step once. */
static void CableTick(HfMod* mod, uint32_t gun, float dt)
{
    const HfApi* hf = HF_API(mod);
    if (!NodesReady(mod)) return;
    if (g_cabHook == 0)
    {
        g_cabMod = mod; QueryPerformanceFrequency(&g_cabQpf); g_cabHook = -1;
        uintptr_t exe = hf->size >= offsetof(HfApi, code_matches) + sizeof(void*) && hf->code_matches != NULL && hf->build_id != NULL && hf->module_base != NULL &&
                        strcmp(hf->build_id(), IMP_GAME_BUILD) == 0 ? hf->module_base("helldivers2.exe", NULL) : 0;
        g_cabBuildOk = exe != 0;
        if (exe && hf->size >= offsetof(HfApi, hook_ex) + sizeof(void*) && hf->code_matches(exe + X_RENDER_STEP, X_RENDER_STEP_PIN) &&
            hf->hook_ex(mod, exe + X_RENDER_STEP, (void*)CabStepDetour, (void**)&g_cabStep, 0) == 0) g_cabHook = 1;
        ReachHook(mod, exe);   /* 0.1.32 */
        hf->log(mod, "cable: %s; %d band pieces on nodes %d..%d, the plug on node %d", g_cabHook > 0 ? "posed in the render step (hooked, shared with any other mod's hook)" :
            "posed on the game thread (the render step could not be hooked: the plug may trail the gun by a frame)", IMP_CAB_SEGS, IMP_CAB_NODE0, IMP_CAB_NODE0 + IMP_CAB_SEGS - 1, IMP_PLUG_NODE);
        hf->log(mod, "render step: %s", g_cabHook > 0 ? "the gun's lamps, bars and dart and the pack's rods and cells are set again every frame there (0.1.16)" : "not hooked: the pieces are set on the game thread as before");
    }
    if (!IMP_CABLE) return;
    uintptr_t u = 0;
    CabSlot* S = &g_cs[0];
    /* 0.1.59 (play 12-12: "cable doesnt stay connected when hostering the weapon"; its log: "back in its park" at every stow): holstered
     * while plugged in, the gun on your back keeps the cable. A drop, the pack off or another pack end it (g_plug.state / g_plugBreak,
     * PackTick's checks while stowed) */
    /* (review 0.1.59: and in the first tick it is drawn again, before the plug's own tick has said so) */
    int stowed = IMP_CABLE_STOWED && (gun == 0 || (gun == g_plug.gun && g_plugWant == 0)) && g_plug.gun != 0 && g_plug.state == IMP_PLUG_IN && g_plug.pack == g_wornPack && g_plugBreak == 0;
    uint32_t cgun = stowed ? g_plug.gun : gun;
    uint32_t pref = g_wornPack ? OurUnit(mod, g_wornPack, 0, &u) : 0, gref = cgun && pref ? OurUnit(mod, cgun, 1, &u) : 0;
    int want = pref != 0 && gref != 0 && g_cabWorn && (!IMP_CABLE_GATE || g_plugWant || stowed);
    {
        static int was, stowLines; static ULONGLONG since;
        int on = stowed && want;
        if (on != was) { was = on; since = GetTickCount64(); }
        else if (on && since != 0 && GetTickCount64() - since > 1500u)
        {
            const float* p = S->seat + 9; since = 0;
            if (stowLines++ < 12) hf->log(mod, "cable: gun %u holstered, the cable stays in: the socket hangs at (%.2f %.2f %.2f) in the pack's frame, the holstered way %.0f%%, plug out %.2f%s", g_plug.gun,
                (double)p[0], (double)p[1], (double)p[2], (double)(100.0f * S->stowW), (double)S->c, S->tooFar ? " (too far: parked)" : "");
        }
    }
    /* 0.1.18: the plug stays in through a reload (user: "dont do it like that, make the cable stretch around the helldiver"):
     * CabDraw bends the band round the body; logged once per reload how much it had to */
    {
        static int wasRel; int rel = want && Reloading();
        InterlockedExchange(&g_capRel, rel);   /* 0.1.28 the pose capture */
        LONG pushed = InterlockedExchange(&g_cabWrapped, 0);
        static LONG relPushed;
        if (rel) relPushed += pushed;
        LONG arm = InterlockedExchange(&g_cabArmPushed, 0), keep = InterlockedExchange(&g_cabRouteMin, 1000), off = InterlockedExchange(&g_cabSeatOff, 0);
        static LONG relArm, relKeep = 1000, relOff;
        if (rel) { relArm += arm; if (keep < relKeep) relKeep = keep; if (off > relOff) relOff = off; }
        if (!rel && wasRel && g_cabLines++ < 40) hf->log(mod, "cable: reload over: %ld band point(s) went round the body, %ld round the outside of your arm; the socket went up to %.2f m from its carry spot (route kept down to %.0f%%)",
            (long)relPushed, (long)relArm, (double)relOff / 1000.0, (double)relKeep / 10.0);
        if (!rel) { relPushed = 0; relArm = 0; relKeep = 1000; relOff = 0; }
        static int carryLines;
        if (want && !rel && off > 0 && carryLines < 3 && GetTickCount64() % 4000u < 40u) { carryLines++; hf->log(mod, "cable: carrying: the socket is %.2f m from its carry spot (route kept %.0f%%), %ld arm push(es)", (double)off / 1000.0, (double)keep / 10.0, (long)arm); }
        wasRel = rel;
    }
    if (IMP_CAB_ARM && want && gun != 0) HandResolve(mod, (uint32_t)g_heldAvatar);   /* 0.1.26: the arm's bones (cached per body unit) */
    CabSlotSet(mod, S, pref, gref, want, "your");
    if (IMP_CABLE_COOP) CabPeersTick(mod, want);
    if (g_cabHook < 0 && InterlockedCompareExchange(&g_cabBusy, 1, 0) == 0)
    {
        for (int i = 0; i < CAB_SLOTS; i++) if (g_cs[i].packRef != 0) CabDraw(mod, &g_cs[i], dt);
        InterlockedExchange(&g_cabBusy, 0);
    }
}

/* 0.1.17: 1 our gun is in the overload fire mode. The current mode: the WeaponData manager ([game + 0x3326CE0]) map +0x30, rows +0x60
 * of 12 bytes, the mode at +0 (SetCurrentFireMode 0x755F90 writes it there; the weapon menu's cycle 0x7552D0 calls it). */
/* 0.1.46: fire held with the game in front and no mouse cursor showing (a menu, the map) */
static int OverloadKeyHeld(HfMod* mod)
{
    static int lines;
    DWORD id = 0; GetWindowThreadProcessId(GetForegroundWindow(), &id);
    int vk = IMP_OVERLOAD_KEY == 0x01 && GetSystemMetrics(SM_SWAPBUTTON) ? 0x02 : IMP_OVERLOAD_KEY;   /* review: a left-handed mouse */
    if (id != GetCurrentProcessId() || !(GetAsyncKeyState(vk) & 0x8000)) return 0;
    CURSORINFO ci; memset(&ci, 0, sizeof ci); ci.cbSize = sizeof ci;
    if (GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) && ci.hCursor != NULL)
    {
        if (lines++ < 3) HF_API(mod)->log(mod, "overload: fire is held but the mouse cursor shows (a menu, the map?): not counted");
        return 0;
    }
    return 1;
}
static int g_overTook; static uint32_t g_overGun;
static volatile LONG g_overloadGo;   /* set by GunFx when the overload hold is complete; PackTick blows the pack */
static int OverloadNow(HfMod* mod, uint32_t gun)
{
    static uint32_t lastMode = 0xFFFFFFFFu; static int lines;
    if (IMP_OVERLOAD && IMP_OVERLOAD_AMMO && g_overRound != 0 && gun != 0u)
    {
        /* 0.1.18: the reload menu's ammo switch: weapon function 0's value (programmable ammo: 0 the dart, 1 the overload round).
         * 0.1.20 CRASH FIX (0.1.19 crashed the game the moment the gun was drawn): 0.1.18 called WeaponFunctionValue (0x755BA0)
         * with the WRONG manager (WeaponManager 0x3326660; its +0x30 is no map: read 0x400). The game passes WeaponDatas
         * (0x3326CE0, its callers 0x7D5EF4 / 0x11B98BF), and an unknown gun indexes with 0xFFFFFFFF there. So no call: its read,
         * with checked reads: map +0x30 -> index; type = [+0x58] + index * 0x3F0 + 0x350 (input 0) must be 8 (programmable
         * ammo); value = ([+0x60] + index * 12 + 4 >> 2) & 3 (its type-8 case 0x755EF8). */
        uintptr_t wm = (uintptr_t)hf_global_WeaponDatas(mod); uint32_t i = 0, type = 0, bits = 0; uint64_t recs = 0, rows = 0;
        if (!wm || !Map(mod, wm + 0x30u, gun, &i) || i >= 0x10000u || !Rd(mod, wm + 0x58u, &recs, 8) || recs < 0x10000 ||
            !Rd(mod, (uintptr_t)recs + (uintptr_t)i * 0x3F0u + 0x350u, &type, 4) || !Rd(mod, wm + 0x60u, &rows, 8) || rows < 0x10000 ||
            !Rd(mod, (uintptr_t)rows + (uintptr_t)i * 12u + 4u, &bits, 4))
        {
            if (lines++ < 3) HF_API(mod)->log(mod, "overload: gun %u's ammo switch does not read (manager %d, row %u)", gun, wm != 0, i);
            return 0;
        }
        if (type != 8u) { if (lines++ < 3) HF_API(mod)->log(mod, "overload: gun %u's weapon function 0 is type %u, not the ammo switch (8): no overload", gun, type); return 0; }
        uint32_t v = (bits >> 2) & 3u;
        if (v != lastMode && lines < 40) { lines++; HF_API(mod)->log(mod, "overload: gun %u ammo switch %u%s", gun, v, v == IMP_OVERLOAD_AMMO_VALUE ? " = OVERLOAD (hold fire to blow the pack)" : " = STANDARD"); }
        lastMode = v;
        return v == IMP_OVERLOAD_AMMO_VALUE;
    }
    if (!IMP_OVERLOAD || g_overMode == 0u || gun == 0u) return 0;
    uintptr_t wm = (uintptr_t)hf_global_WeaponDatas(mod); uint32_t i = 0, mode = 0; uint64_t rows = 0;
    if (!wm || !Map(mod, wm + 0x30u, gun, &i) || i >= 0x10000u || !Rd(mod, wm + 0x60u, &rows, 8) || !Rd(mod, (uintptr_t)rows + (uintptr_t)i * 12u, &mode, 4))
    {
        if (lines++ < 3) HF_API(mod)->log(mod, "overload: gun %u's fire mode does not read (manager %d, row %u)", gun, wm != 0, i);
        return 0;
    }
    if (mode != lastMode && lines < 40) { lines++; HF_API(mod)->log(mod, "overload: gun %u fire mode %u%s", gun, mode, mode == g_overMode ? " = OVERLOAD (hold fire to blow the pack)" : ""); }
    lastMode = mode;
    return mode == g_overMode;
}

/* ---- 0.1.30 the charge gauges the laser way (user: "look for how the laser weapons do it and go from there"; picked L1 for the
 * pack, N1 for the scope). The laser / plasma guns' heat gauges are one screen on the heat shader: the game writes one number
 * into its material (the fill) and the shader fills a picture smoothly; a second number swaps in the OVERHEAT screen. Our
 * scope and pack carry such a screen (the Epoch's own gauge material); this writes the numbers with the engine's own calls,
 * as EXO-K's LightFill does on this build: [[game+0x3326308]] +0x18 units (+0x1A8 mesh count, +0x1B8 mesh), +0xE8 meshes
 * (+0x8 material count, +0x18 material), +0x28 materials (+0 set_scalar). Every material of the unit gets the numbers; only
 * the gauge's has such variables. */
typedef uint32_t (*GgUnitCountFn)(uint32_t unit);
typedef void* (*GgUnitMeshFn)(uint32_t unit, uint32_t index);
typedef uint32_t (*GgMeshCountFn)(void* mesh);
typedef void* (*GgMeshMaterialFn)(void* mesh, uint32_t index);
typedef void (*GgScalarFn)(void* material, uint32_t name, float value);
static int g_gaugeOff, g_gaugeTest;
static int GaugeStop(HfMod* mod, const char* why)
{
    if (!g_gaugeOff) HF_API(mod)->log(mod, "gauge: OFF for this session: %s", why);
    g_gaugeOff = 1;
    return 0;
}
/* 0.1.36: the gun's soak skin is a copy of the same heat shader, so it would take the scope's fill too. It is the last
 * material of each mesh that has it (the visible gun meshes: >= 4 materials), or the second-to-last in soak test 2 (if the
 * engine orders a mesh's materials otherwise). */
static int g_soakSlot = 1, g_soakTest = IMP_SOAK_TEST && IMP_SOAK_TEST_START >= 0 && IMP_SOAK_TEST_START <= 3 ? IMP_SOAK_TEST_START : 0;   /* 0.1.39: starts in test 3 (fill x100): does the whole rod light? */
typedef void (*GgVector3Fn)(void* material, uint32_t name, const float* value);
/* The fill (and, over >= 0, the OVERHEAT screen) on every material of unit `ref`. 1 set.
 * soak 0: every material (the pack); 1: all but the soak skin's (the gun's scope); 2: only the soak skin's, with the colour
 * vector rgb when it is not NULL. */
static int GaugeSetEx(HfMod* mod, uint32_t ref, float fill, float over, const char* who, int soak, const float* rgb)
{
    static int lines, soakLines, countLines;
    if (g_gaugeOff || !ref) return 0;
    uintptr_t game = HF_API(mod)->module_base != NULL ? HF_API(mod)->module_base("game.dll", NULL) : 0; uint64_t engine = 0, t[3] = {0}, f[5] = {0};
    if (!game || !Rd(mod, game + 0x3326308u, &engine, 8) || engine < 0x10000 || !Rd(mod, (uintptr_t)engine + 0x18u, &t[0], 8) ||
        !Rd(mod, (uintptr_t)engine + 0xE8u, &t[1], 8) || !Rd(mod, (uintptr_t)engine + 0x28u, &t[2], 8) || t[0] < 0x10000 || t[1] < 0x10000 || t[2] < 0x10000)
        return GaugeStop(mod, "the engine's tables do not read");
    if (!Rd(mod, (uintptr_t)t[0] + 0x1A8u, &f[0], 8) || !Rd(mod, (uintptr_t)t[0] + 0x1B8u, &f[1], 8) || !Rd(mod, (uintptr_t)t[1] + 0x8u, &f[2], 8) ||
        !Rd(mod, (uintptr_t)t[1] + 0x18u, &f[3], 8) || !Rd(mod, (uintptr_t)t[2], &f[4], 8))
        return GaugeStop(mod, "the engine's mesh / material calls do not read");
    for (int i = 0; i < 5; i++) if (!HandCode((uintptr_t)f[i])) return GaugeStop(mod, "an engine call is not in the game's code");
    GgVector3Fn vec3 = soak == 2 && rgb != NULL ? (GgVector3Fn)(void*)hf_fn_MaterialSetVector3(mod) : NULL;
    uint32_t count = ((GgUnitCountFn)(uintptr_t)f[0])(ref), set = 0;
    if (count > 64) return GaugeStop(mod, "a unit reports more than 64 meshes");
    char counts[160]; int cl = 0; counts[0] = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        void* mesh = ((GgUnitMeshFn)(uintptr_t)f[1])(ref, i);
        if (mesh == NULL) continue;
        uint32_t n = ((GgMeshCountFn)(uintptr_t)f[2])(mesh);
        if (n > 64) return GaugeStop(mod, "a mesh reports more than 64 materials");
        if (cl < (int)sizeof counts - 8) cl += snprintf(counts + cl, sizeof counts - (size_t)cl, " %u", n);
        uint32_t sk = soak && n >= 4 ? n - (uint32_t)g_soakSlot : 0xFFFFFFFFu;   /* the soak skin's slot in this mesh */
        for (uint32_t k = 0; k < n; k++)
        {
            if (soak == 1 && k == sk) continue;
            if (soak == 2 && k != sk) continue;
            void* m = ((GgMeshMaterialFn)(uintptr_t)f[3])(mesh, k);
            if (m == NULL) continue;
            ((GgScalarFn)(uintptr_t)f[4])(m, IMP_GAUGE_FILL, fill);
            if (over >= 0.0f) ((GgScalarFn)(uintptr_t)f[4])(m, IMP_GAUGE_OVER, over);
            if (vec3 != NULL) vec3(m, IMP_SOAK_COLOR, rgb);
            set++;
        }
    }
    if (soak && countLines < 2) { countLines++; HF_API(mod)->log(mod, "soak: %s unit %08x has %u mesh(es), materials per mesh:%s; the skin is slot n-%d of meshes with 4+", who, ref, count, counts, g_soakSlot); }
    if (soak == 2)
    {
        if (soakLines < 8) { soakLines++; HF_API(mod)->log(mod, "soak: fill %.3f colour %s (%.2f %.2f %.2f) on %u material(s)", (double)fill,
            rgb == NULL ? "not written" : vec3 != NULL ? "written" : "NOT written (no MaterialSetVector3)", rgb ? (double)rgb[0] : 0.0, rgb ? (double)rgb[1] : 0.0, rgb ? (double)rgb[2] : 0.0, set); }
        return set > 0;
    }
    if (lines < 6) { lines++; HF_API(mod)->log(mod, "gauge: %s unit %08x: fill %.3f, overheat %.0f on %u material(s) of %u mesh(es)", who, ref, (double)fill, (double)over, set, count); }
    return set > 0;
}
static int GaugeSet(HfMod* mod, uint32_t ref, float fill, float over, const char* who) { return GaugeSetEx(mod, ref, fill, over, who, 0, NULL); }
static DWORD WINAPI HudBeeps(LPVOID n);
/* Home (IMP_GAUGE_TEST): 1 live, 2 sweep 0..1 every 3 s, 3 the OVERHEAT screen on (fill full), 4 sweep 0..100. */
static void GaugeTestKey(HfMod* mod)
{
    static int was;
    if (!IMP_GAUGE || !IMP_GAUGE_TEST) return;
    DWORD id = 0; GetWindowThreadProcessId(GetForegroundWindow(), &id);
    int down = id == GetCurrentProcessId() && (GetAsyncKeyState(IMP_GAUGE_TEST_KEY) & 0x8000) != 0;
    if (down && !was)
    {
        static const char* const what[4] = {"live (the charge)", "sweep 0..1 every 3 s", "OVERHEAT screen on, fill full", "sweep 0..100 every 3 s"};
        g_gaugeTest = (g_gaugeTest + 1) % 4;
        HF_API(mod)->log(mod, "gauge TEST %d: %s", g_gaugeTest + 1, what[g_gaugeTest]);
        HANDLE t = CreateThread(NULL, 0, HudBeeps, (LPVOID)(INT_PTR)(g_gaugeTest + 1), 0, NULL);   /* off the game thread: Beep blocks */
        if (t) CloseHandle(t);
    }
    was = down;
}
/* 0.1.36 End (IMP_SOAK_TEST): 1 live, 2 the soak skin is the second-to-last material, 3 fill x100, 4 neutral colour 1 1 1 (the picture as painted, if the colour multiplies). */
static void SoakTestKey(HfMod* mod)
{
    static int was;
    if (!IMP_SOAK_ON || !IMP_HEAT_SOAK || !IMP_SOAK_TEST) return;
    DWORD id = 0; GetWindowThreadProcessId(GetForegroundWindow(), &id);
    int down = id == GetCurrentProcessId() && (GetAsyncKeyState(IMP_SOAK_TEST_KEY) & 0x8000) != 0;
    if (down && !was)
    {
        static const char* const what[4] = {"live", "the skin is the second-to-last material", "fill x100", "neutral colour (1 1 1)"};
        g_soakTest = (g_soakTest + 1) % 4;
        g_soakSlot = g_soakTest == 1 ? 2 : 1;
        HF_API(mod)->log(mod, "soak TEST %d: %s", g_soakTest + 1, what[g_soakTest]);
        HANDLE t = CreateThread(NULL, 0, HudBeeps, (LPVOID)(INT_PTR)(g_soakTest + 1), 0, NULL);   /* off the game thread: Beep blocks */
        if (t) CloseHandle(t);
    }
    was = down;
}
/* 0.1.38: the stick test key cycles ours -> the Speargun's -> the Stim Pistol's unknown words on our darts (beeps: mode + 1) */
static void StickTestKey(HfMod* mod)
{
    static int was;
    if (!IMP_STICK_TEST) return;
    DWORD id = 0; GetWindowThreadProcessId(GetForegroundWindow(), &id);
    int down = id == GetCurrentProcessId() && (GetAsyncKeyState(IMP_STICK_TEST_KEY) & 0x8000) != 0;
    if (down && !was)
    {
        g_stickMode = (g_stickMode + 1) % 3;
        StickApply(mod, 0, "Page Down");
        HANDLE t = CreateThread(NULL, 0, HudBeeps, (LPVOID)(INT_PTR)(g_stickMode + 1), 0, NULL);
        if (t) CloseHandle(t);
    }
    was = down;
}
#if IMP_SHOTS_ON
/* 0.1.36: photos of what you see (Cookie Overlay 1.1 capture: shot-NNN-<tag>.jpg in the session's logs folder), so the
 * soak's look can be checked from the logs. */
static const CoApi* ImpCo(HfMod* mod)
{
    static const CoApi* co; static int tried;
    if (!tried)
    {
        tried = 1;
        HMODULE m = GetModuleHandleA("cookie_overlay.dll");
        CoGetApi get = m ? (CoGetApi)(void*)GetProcAddress(m, "cookie_overlay_api") : NULL;
        const CoApi* c = get ? get() : NULL;
        if (c && c->version >= 2 && c->size >= offsetof(CoApi, captures) + sizeof(void*) && c->capture) co = c;
        HF_API(mod)->log(mod, co ? "SHOTS: Cookie Overlay 1.1 found: photos of the dart go into this session's logs folder (shot-NNN-imp...jpg)"
                                 : "SHOTS: no Cookie Overlay 1.1 (off or older): no photos");
    }
    return co;
}
#endif
/* 0.1.38: two photos after each shot (0.4 s and 2.5 s): is the dart stuck where it hit? Tagged with the stick mode. */
static int g_stickStage;
#if IMP_STICK_SHOTS > 0
static int g_stickShots;
static void StickPhotoTick(HfMod* mod)
{
    enum { NS = 4 };
    static const unsigned at[NS] = {0u, 80u, 400u, 2500u};   /* 0.1.46: + the shot's own moment (play 12-07: "missing particles when shooting"); 0.1.47: two of them */
    if ((!IMP_STICK_TEST && !IMP_STUCK) || IMP_STICK_SHOTS <= 0 || g_stickShotAt == 0) return;
    ULONGLONG el = GetTickCount64() - g_stickShotAt;
    if (g_stickShots >= NS * IMP_STICK_SHOTS || g_stickStage >= NS || el > 6000u) { g_stickShotAt = 0; return; }
    if (el < at[g_stickStage]) return;
    const CoApi* co = ImpCo(mod);
    if (co == NULL) { g_stickShotAt = 0; return; }
    char tag[48];
    if (IMP_STICK_TEST) snprintf(tag, sizeof tag, "imp-stick%02d-m%d-%.2fs", g_stickNo % 100, g_stickMode, (double)at[g_stickStage] / 1000.0);
    else snprintf(tag, sizeof tag, "imp-stuck%02d-%.2fs-%s", g_stickNo % 100, (double)at[g_stickStage] / 1000.0,   /* 0.1.43: the stuck spear; review 0.1.47: the shot's own number */
        g_stickFlash == 1 ? "arc" : g_stickFlash == 0 ? "rail" : "unk");                                           /* 0.1.47: + the flash this shot fired */
    if (co->capture(tag) != 0) return;   /* one in flight: asked again next pass */
    g_stickShots++; g_stickStage++;
    HF_API(mod)->log(mod, "SHOT stick = %s: %llu ms after the shot, stick mode %d", tag, (unsigned long long)el, g_stickMode);
}
#else
#define StickPhotoTick(mod) ((void)0)
#endif
#if IMP_SOAK_ON
/* Every GunFx pass while the gun is drawn: the soak skin's fill and colour from the heat hv; photos at three moments of each
 * charge. Returns 1 when the skin should show. */
static int SoakTick(HfMod* mod, uint32_t ref, float hv, float tt, float dt)
{
    static float was = -1.0f, wasRgb, refresh, held; static uint32_t wasRef; static int shots, mark, wasTest = -1;
    int on = 0; float fill = 0.0f, rgb[3] = {0.0f, 0.0f, 0.0f};
    if (!IMP_SOAK_ON || !IMP_HEAT_SOAK || !ref) return 0;
    ImpSoak(hv, IMP_CHARGE_FULL_S, IMP_CHARGE_LIMIT_S, IMP_SOAK_SPREAD_S, &on, &fill, rgb);
    refresh += dt;
    if (on && (refresh > 1.0f || ref != wasRef || fabsf(fill - was) > 0.002f || fabsf(rgb[0] - wasRgb) > 0.004f || g_soakTest != wasTest))
    {
        static const float white[3] = {1.0f, 1.0f, 1.0f};
        GaugeSetEx(mod, ref, fill * (g_soakTest == 2 ? 100.0f : IMP_GAUGE_SCALE), -1.0f, "soak", 2, g_soakTest == 3 ? white : rgb);
        was = fill; wasRgb = rgb[0]; wasRef = ref; refresh = 0.0f; wasTest = g_soakTest;
    }
    if (!on) was = -1.0f;
    /* photos: FULL + 0.6 s, the overcharge, 0.4 s before the blast; once each per charge */
    if (tt <= 0.0f) { mark = 0; held = 0.0f; }
    else held = tt;
    static const float at[3] = {IMP_CHARGE_FULL_S + 0.6f, IMP_CHARGE_OVER_S, IMP_CHARGE_LIMIT_S - 0.4f};
#if IMP_SOAK_SHOTS > 0
    for (int i = 0; i < 3 && IMP_SOAK_SHOTS > 0; i++)
    {
        if ((mark >> i) & 1 || held < at[i] || shots >= IMP_SOAK_SHOTS) continue;
        const CoApi* co = ImpCo(mod);
        if (co == NULL) { mark = 7; break; }
        char tag[48]; snprintf(tag, sizeof tag, "imp%02d-soak-t%d-%.1fs", shots + 1, g_soakTest + 1, (double)held);
        if (co->capture(tag) != 0) break;   /* one in flight: asked again next pass */
        mark |= 1 << i; shots++;
        HF_API(mod)->log(mod, "SHOT %d = %s: held %.2f s, heat %.2f, soak %s fill %.3f colour %.2f %.2f %.2f, test %d (slot n-%d)", shots, tag, (double)held, (double)hv,
            on ? "on" : "off", (double)fill, (double)rgb[0], (double)rgb[1], (double)rgb[2], g_soakTest + 1, g_soakSlot);
    }
#else
    (void)at; (void)shots; (void)mark; (void)held;   /* the photos' own */
#endif
    return on;
}
#endif
#if IMP_SHELLS_ON
/* 0.1.42 (12-07 play: "heat up still inconsistent"; the heat shader lit only the tip of the soak skin; user picked "Own glow
 * shells"): every GunFx pass, the three soak shells' radial scales from the heat hv (0 = hidden), and photos at three moments
 * of each charge: cherry spreading, orange spreading, yellow-white before the blast. Returns 1 while any shell shows. */
static int ShellTick(HfMod* mod, float hv, float tt, float out[3])
{
    static const float e[3] = {IMP_SHELL_E0, IMP_SHELL_E1, IMP_SHELL_E2};
    static const float at[3] = {IMP_CHARGE_FULL_S + 0.5f, IMP_CHARGE_OVER_S + 0.5f, IMP_CHARGE_LIMIT_S - 0.3f};
    static int shots, mark; static float held;
    float f[3] = {0.0f, 0.0f, 0.0f};
    out[0] = out[1] = out[2] = 0.0f;
    if (!IMP_HEAT_SOAK) return 0;
    ImpSoakShells(hv, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S, IMP_CHARGE_LIMIT_S, IMP_SOAK_SPREAD_S, IMP_SHELL_M, e, out, f);
    if (tt <= 0.0f) { mark = 0; held = 0.0f; }
    else held = tt;
#if IMP_SOAK_SHOTS > 0
    for (int i = 0; i < 3 && IMP_SOAK_SHOTS > 0; i++)
    {
        if ((mark >> i) & 1 || held < at[i] || shots >= IMP_SOAK_SHOTS) continue;
        const CoApi* co = ImpCo(mod);
        if (co == NULL) { mark = 7; break; }
        char tag[48]; snprintf(tag, sizeof tag, "imp%02d-shell-%.1fs", shots + 1, (double)held);
        if (co->capture(tag) != 0) break;   /* one in flight: asked again next pass */
        mark |= 1 << i; shots++;
        HF_API(mod)->log(mod, "SHOT %d = %s: held %.2f s, heat %.2f, shells (scale, spread): cherry %.4f %.2f, orange %.4f %.2f, yellow-white %.4f %.2f", shots, tag,
            (double)held, (double)hv, (double)out[0], (double)f[0], (double)out[1], (double)f[1], (double)out[2], (double)f[2]);
    }
#else
    (void)at; (void)shots; (void)mark; (void)held;   /* the photos' own */
#endif
    return out[0] > 0.0f || out[1] > 0.0f || out[2] > 0.0f;
}
#endif
/* Every GunFx pass: the screens' numbers from the hold `tt` (0: not charging). Returns the fill 0..1 the old bars follow. */
static float GaugeTick(HfMod* mod, uint32_t gunRef, float tt, int danger, int fast, int last, float dt)
{
    static float g, clock, refresh, was[2] = {-1.0f, -1.0f}, wasOver = -1.0f; static uint32_t wasRef[2];
    if (tt > 0.0f) g = tt < IMP_CHARGE_FULL_S ? tt / IMP_CHARGE_FULL_S : 1.0f;
    else { g -= dt / IMP_GAUGE_DRAIN_S; if (g < 0.0f) g = 0.0f; }
    if (last) g = 0.0f;                                     /* the gun goes away: empty */
    float scope = danger ? (fast ? 1.0f : IMP_GAUGE_BLINK) : g, pack = g, over = danger ? 1.0f : 0.0f, k = IMP_GAUGE_SCALE;
    clock += dt; if (clock > 1000.0f) clock = 0.0f;
    if (g_gaugeTest == 1 || g_gaugeTest == 3) { float s = fmodf(clock, 3.0f) / 3.0f; scope = pack = s; over = 0.0f; k = g_gaugeTest == 3 ? 100.0f : 1.0f; }
    else if (g_gaugeTest == 2) { scope = pack = 1.0f; over = 1.0f; k = 1.0f; }
    uintptr_t pu = 0; uint32_t packRef = g_wornPack ? OurUnit(mod, g_wornPack, 0, &pu) : 0;
    refresh += dt;
    int again = refresh > 1.0f;   /* once a second anyway: a unit may get its materials anew */
    if (gunRef && (again || gunRef != wasRef[0] || fabsf(scope - was[0]) > 0.002f)) { GaugeSetEx(mod, gunRef, scope * k, -1.0f, "scope", IMP_SOAK_ON, NULL); was[0] = scope; wasRef[0] = gunRef; }
    if (packRef && (again || packRef != wasRef[1] || fabsf(pack - was[1]) > 0.002f || over != wasOver)) { GaugeSet(mod, packRef, pack * k, over, "pack"); was[1] = pack; wasRef[1] = packRef; wasOver = over; }
    if (again) refresh = 0.0f;
    return g_gaugeTest ? 0.0f : (danger ? (fast ? 1.0f : IMP_GAUGE_BLINK) : g);
}

/* ---- 0.1.49 our own trail and muzzle burst (config.h IMP_TRAIL). The game makes a muzzle flash like this (read in its fire
 * function, game.dll 0x61520D-0x615470, and its pool, 0x1302600): the engine's world calls [[game+0x3326308]+0x8]:
 * +0x300 has(world, effect, event) -> the effect answers to the event; +0x280 make(world, effect, pose) -> id (the pool makes
 * it at the unit pose game+0x263CC50); +0x2B8 alive(world, id); +0x330 place(world, id, pose: rows x, y, z, position);
 * +0x2F8 fire(world, id, event F5EACFD8, 0, a vector: the shooter's speed). world = [game+0x346BFA0]. Dual-Wield's second gun
 * has had its flash this way since its 0.12.2. Here: IMP_TRAIL_N instances of each of our two effects, kept and used again,
 * placed along the line from the muzzle to the dart's hit and fired in bursts; the same at the muzzle. The game thread only.
 * Every read spot is compared first (this game build only); anything not as read: no trail, said once. */
typedef uint32_t (*TrMakeFn)(uintptr_t world, uint64_t effect, uintptr_t pose);
typedef int (*TrAliveFn)(uintptr_t world, uint32_t id);
typedef uint8_t (*TrHasFn)(uintptr_t world, uint64_t effect, uint32_t event);
typedef void (*TrPlaceFn)(uintptr_t world, uint32_t id, const float* pose);
typedef uintptr_t (*TrFireFn)(uintptr_t world, uint32_t id, uint32_t event, uintptr_t zero, const float* speed);
static TrMakeFn g_trMake; static TrAliveFn g_trAlive; static TrHasFn g_trHas; static TrPlaceFn g_trPlace; static TrFireFn g_trFire;
static int g_trState;                       /* 0 not looked at, 1 usable, -1 off for this session */
static uintptr_t g_trGame, g_trWorld;
static uint64_t g_trFx[2];                  /* 0 the hot one (a normal shot), 1 the arc */
static int g_trHasEv[2];                    /* -1 not asked in this world yet, 0 no, 1 yes */
static uint32_t g_trId[2][IMP_TRAIL_N + 2 + IMP_CHARGE_ARC_N]; /* + 2: the muzzle's own; 0.1.53: + the charge arcs' */
static struct
{
    int line;                               /* 0 none, 1 waiting for the hit, 2 bursting */
    int kind, n, done, no, haveFrom, node, muzzleLeft; LONG seq0; ULONGLONG at, lineAt, muzzleUntil, muzzleNext;
    uint32_t gun; float from[3], to[3]; long made, fired, refused;
} g_tr;
static LONG g_trSeqTaken;                   /* the last hit a line was drawn to (review 0.1.49: a hit can come before its shot is seen) */
static uint32_t g_trRand = 0x1234567u;
static float TrRand(void) { g_trRand = g_trRand * 1664525u + 1013904223u; return (float)(g_trRand >> 8) / 16777216.0f; }
static int TrailReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (g_trState) return g_trState > 0;
    g_trState = -1;
    if (!IMP_TRAIL) return 0;
    int pins = hf->size >= offsetof(HfApi, code_matches) + sizeof(void*) && hf->code_matches != NULL && hf->build_id != NULL && hf->module_base != NULL &&
               strcmp(hf->build_id(), IMP_GAME_BUILD) == 0;
    uintptr_t game = pins ? hf->module_base("game.dll", NULL) : 0; uint64_t engine = 0, worlds = 0, f[5] = {0};
    if (!game) { hf->log(mod, "trail: off (another game build, or this HellForge cannot compare code)"); return 0; }
    if (!hf->code_matches(game + 0x6153E4u, "48 8B 0D B5 6B E5 02") ||                                          /* rcx = [game+0x346BFA0]: the world */
        !hf->code_matches(game + 0x61542Du, "48 8B 05 D4 0E D1 02 4C 8B 48 08 41 FF 91 30 03 00 00") ||          /* the engine's world calls, place +0x330 */
        !hf->code_matches(game + 0x615450u, "41 B8 D8 CF EA F5") ||                                             /* the event */
        !hf->code_matches(game + 0x615469u, "41 FF 92 F8 02 00 00") ||                                          /* fire +0x2F8 */
        !hf->code_matches(game + 0x1302687u, "48 8B 81 B8 02 00 00") ||                                         /* alive +0x2B8 */
        !hf->code_matches(game + 0x13026BFu, "48 8B 81 00 03 00 00") ||                                         /* has +0x300 */
        !hf->code_matches(game + 0x13026FAu, "4C 8D 05 4F A5 33 01 48 8B 0D 98 98 16 02 48 8B 82 80 02 00 00")) /* make +0x280 at the unit pose */
    { hf->log(mod, "trail: off (the game's muzzle flash code is not as read)"); return 0; }
    static const float unit[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; float u[16];
    if (!Rd(mod, game + 0x263CC50u, u, sizeof u) || memcmp(u, unit, sizeof u) != 0) { hf->log(mod, "trail: off (the unit pose the game makes effects at is not where read)"); return 0; }
    if (!Rd(mod, game + 0x3326308u, &engine, 8) || engine < 0x10000 || !Rd(mod, (uintptr_t)engine + 0x8u, &worlds, 8) || worlds < 0x10000 ||
        !Rd(mod, (uintptr_t)worlds + 0x280u, &f[0], 8) || !Rd(mod, (uintptr_t)worlds + 0x2B8u, &f[1], 8) || !Rd(mod, (uintptr_t)worlds + 0x300u, &f[2], 8) ||
        !Rd(mod, (uintptr_t)worlds + 0x330u, &f[3], 8) || !Rd(mod, (uintptr_t)worlds + 0x2F8u, &f[4], 8))
    { g_trState = 0; return 0; }   /* the engine is not up yet: asked again */
    for (int i = 0; i < 5; i++) if (!HandCode((uintptr_t)f[i])) { hf->log(mod, "trail: off (an engine call is not in the game's code)"); return 0; }
    g_trMake = (TrMakeFn)(uintptr_t)f[0]; g_trAlive = (TrAliveFn)(uintptr_t)f[1]; g_trHas = (TrHasFn)(uintptr_t)f[2]; g_trPlace = (TrPlaceFn)(uintptr_t)f[3]; g_trFire = (TrFireFn)(uintptr_t)f[4];
    g_trFx[0] = hf->resource_hash("cookie/impaler/fx/molten_spray"); g_trFx[1] = hf->resource_hash("cookie/impaler/fx/arc_burst");
    g_trHasEv[0] = g_trHasEv[1] = -1; g_trGame = game; g_trState = 1;
    hf->log(mod, "trail: on: our own effect instances (normal shot %016llx molten spray, full charge %016llx arc burst), up to %d on the line muzzle -> hit, %d bursts", (unsigned long long)g_trFx[0],
        (unsigned long long)g_trFx[1], IMP_TRAIL_N, IMP_TRAIL_BURSTS);
    return 1;
}
/* The world, and whether effect `kind` answers to the flash event in it (asked once a world). 0: nothing can be made now. */
static uintptr_t TrailWorld(HfMod* mod, int kind)
{
    uint64_t w = 0;
    if (!TrailReady(mod)) return 0;
    if (!Rd(mod, g_trGame + 0x346BFA0u, &w, 8) || w < 0x10000) { g_trWorld = 0; return 0; }   /* review 0.1.49: no world: the next one starts fresh */
    if ((uintptr_t)w != g_trWorld) { g_trWorld = (uintptr_t)w; memset(g_trId, 0, sizeof g_trId); g_trHasEv[0] = g_trHasEv[1] = -1; }
    if (g_trHasEv[kind] < 0)
    {
        static int lines;
        g_trHasEv[kind] = g_trFx[kind] != 0 && g_trHas(g_trWorld, g_trFx[kind], IMP_TRAIL_EVENT) != 0;
        if (lines++ < 8) HF_API(mod)->log(mod, "trail: the %s effect %016llx %s the flash event in this world", kind ? "arc" : "hot", (unsigned long long)g_trFx[kind],
            g_trHasEv[kind] ? "answers to" : "does NOT answer to (not loaded, or no such event): none made of it");
    }
    return g_trHasEv[kind] > 0 ? g_trWorld : 0;
}
static int TrailFire(uintptr_t world, int kind, int slot, const float pose[16])
{
    static const float still[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
    uint32_t id = g_trId[kind][slot];
    if (id == 0 || !g_trAlive(world, id))
    {
        id = g_trMake(world, g_trFx[kind], g_trGame + 0x263CC50u);
        g_trId[kind][slot] = id;
        if (id == 0) { g_tr.refused++; return 0; }
        g_tr.made++;
    }
    g_trPlace(world, id, pose);
    g_trFire(world, id, IMP_TRAIL_EVENT, 0, still);
    g_tr.fired++;
    return 1;
}
/* The shot (the game thread, GunFx): the muzzle burst starts now; the line waits for the dart's hit. level: ImpChargeLevel. */
static void TrailShot(HfMod* mod, uint32_t gunRef, int level)
{
    if (!IMP_TRAIL || level < 0 || gunRef == 0 || !g_dartOk || !TrailReady(mod)) return;   /* 0.1.64: no dart in the gun, no trail of one */
    ULONGLONG now = GetTickCount64();
    while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
    LONG seq = g_stuck.seq; ULONGLONG hitAt = g_stuck.at;
    InterlockedExchange(&g_stuckLock, 0);
    /* review 0.1.49: at 2000 m/s the dart's hit can be there before this shot is seen (StuckHit's own "the hit came first"):
     * a hit of the last 250 ms that no line was drawn to yet is this shot's */
    if (hitAt != 0 && now >= hitAt && now - hitAt <= 250u && seq != g_trSeqTaken) seq--;
    /* review 0.1.49: the muzzle's node is looked up here, where the unit's handle has just been checked (OurUnit) */
    g_tr.node = g_ndHasNode != NULL && g_ndNode != NULL && g_ndHasNode(gunRef, IMP_MUZZLE_NAME) ? (int)g_ndNode(gunRef, IMP_MUZZLE_NAME) : IMP_MUZZLE_NODE;
    if (g_trHasEv[level >= 1] == 0) g_trHasEv[level >= 1] = -1;   /* review 0.1.49: an effect not loaded at the first asking is asked again each shot */
    g_tr.line = 1; g_tr.kind = level >= 1; g_tr.seq0 = seq; g_tr.at = now; g_tr.gun = gunRef; g_tr.done = 0; g_tr.n = 0; g_tr.no++; g_tr.haveFrom = 0;
    g_tr.made = g_tr.fired = g_tr.refused = 0;
    g_tr.muzzleUntil = now + IMP_TRAIL_MUZZLE_MS; g_tr.muzzleNext = now;
    g_tr.muzzleLeft = level >= 1 ? IMP_TRAIL_MUZZLE_ARC : IMP_TRAIL_MUZZLE_HOT;   /* 0.1.51: how many of ours burst at the muzzle */
}
static int TrailMuzzle(HfMod* mod, float M[16])
{
    return CabWorld(mod, g_tr.gun, g_tr.node, M);   /* CabWorld checks the unit is still there */
}
static void TrailTick(HfMod* mod)
{
    static const unsigned hotMs[] = IMP_TRAIL_HOT_MS, arcMs[] = IMP_TRAIL_ARC_MS;
    _Static_assert(sizeof hotMs / sizeof hotMs[0] == IMP_TRAIL_BURSTS && sizeof arcMs / sizeof arcMs[0] == IMP_TRAIL_BURSTS, "each burst list has IMP_TRAIL_BURSTS times");
    static int lines;
    if (!IMP_TRAIL || g_trState <= 0 || (g_tr.line == 0 && g_tr.muzzleUntil == 0)) return;
    const HfApi* hf = HF_API(mod);
    ULONGLONG now = GetTickCount64(); float M[16] __attribute__((aligned(16)));   /* review 0.1.49: the engine may read a pose with aligned moves */
    uintptr_t world = TrailWorld(mod, g_tr.kind);
    if (world == 0) { g_tr.line = 0; g_tr.muzzleUntil = 0; return; }
    if (g_tr.muzzleUntil != 0)
    {
        if (now >= g_tr.muzzleNext && TrailMuzzle(mod, M))
        {
            /* the muzzle node's own pose, as the game's flash has it. 0.1.51 ("too much, blinding in fact"): IMP_TRAIL_MUZZLE_HOT /
             * _ARC of them a shot (0.1.49: two every 50 ms for 200 ms); the muzzle is still read each time, for the line's start */
            M[3] = M[7] = M[11] = 0.0f; M[15] = 1.0f;
            if (g_tr.muzzleLeft > 0) { g_tr.muzzleLeft--; TrailFire(world, g_tr.kind, IMP_TRAIL_N, M); }
            g_tr.muzzleNext = now + IMP_TRAIL_MUZZLE_EVERY_MS;
            if (!g_tr.haveFrom) { memcpy(g_tr.from, M + 12, sizeof g_tr.from); g_tr.haveFrom = 1; }   /* where the line starts */
        }
        if (now >= g_tr.muzzleUntil) g_tr.muzzleUntil = 0;
    }
    if (g_tr.line == 1)
    {
        float hit[3]; LONG seq;
        while (InterlockedCompareExchange(&g_stuckLock, 1, 0) != 0) Sleep(0);
        seq = g_stuck.seq; memcpy(hit, g_stuck.hit, sizeof hit);
        InterlockedExchange(&g_stuckLock, 0);
        if (seq != g_tr.seq0 && g_tr.haveFrom)
        {
            float d[3] = {hit[0] - g_tr.from[0], hit[1] - g_tr.from[1], hit[2] - g_tr.from[2]}, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), left = 0.0f;
            memcpy(g_tr.to, hit, sizeof g_tr.to); g_trSeqTaken = seq;
            /* 0.1.51: the line starts IMP_TRAIL_SKIP_M in front of the muzzle; a hit closer than that + 1 m gets none */
            g_tr.n = ImpTrailStart(g_tr.from, hit, IMP_TRAIL_SKIP_M, g_tr.from, &left) ? ImpTrailCount(left, IMP_TRAIL_MAX_M, IMP_TRAIL_STEP_M, IMP_TRAIL_N) : 0;
            g_tr.line = g_tr.n > 0 ? 2 : 0; g_tr.lineAt = now; g_tr.done = 0;
            if (lines < 40) { lines++; hf->log(mod, "trail: shot %d (%s): muzzle -> hit is %.1f m, the line is its last %.1f m (it starts %.1f m out), %d instance(s), %d burst(s), found %llu ms after the shot", g_tr.no, g_tr.kind ? "arc" : "hot",
                (double)len, (double)left, (double)IMP_TRAIL_SKIP_M, g_tr.n, IMP_TRAIL_BURSTS, (unsigned long long)(now - g_tr.at)); }
        }
        else if (now - g_tr.at > IMP_TRAIL_WAIT_MS)
        {
            g_tr.line = 0;
            if (lines < 40) { lines++; hf->log(mod, "trail: shot %d (%s): no hit of the dart within %u ms (%s): the muzzle burst only", g_tr.no, g_tr.kind ? "arc" : "hot", IMP_TRAIL_WAIT_MS,
                g_tr.haveFrom ? "a shot into the sky, or a full dart closer than its blast arms" : "the gun's muzzle did not read"); }
        }
    }
    if (g_tr.line == 2)
    {
        const unsigned* ms = g_tr.kind ? arcMs : hotMs;
        while (g_tr.done < IMP_TRAIL_BURSTS && now - g_tr.lineAt >= ms[g_tr.done])
        {
            float share = ImpTrailShare(g_tr.done, IMP_TRAIL_BURSTS), P[16] __attribute__((aligned(16)));
            for (int i = 0; i < g_tr.n; i++)
                if (TrRand() <= share && ImpTrailPose(g_tr.from, g_tr.to, i, g_tr.n, TrRand(), IMP_TRAIL_MAX_M, TrRand() * 6.2831853f, P)) TrailFire(world, g_tr.kind, i, P);
            g_tr.done++;
        }
        if (g_tr.done >= IMP_TRAIL_BURSTS)
        {
            g_tr.line = 0;
            if (lines < 40) { lines++; hf->log(mod, "trail: shot %d done: %ld effect(s) fired, %ld instance(s) made new, %ld refused by the engine", g_tr.no, g_tr.fired, g_tr.made, g_tr.refused); }
        }
    }
}
/* ---- 0.1.53 (play 12-09: "i would love some charge particles between the rails to really emphasize it being a dangerous thing";
 * user picked arcs rail to rail): while a charge is held with a dart in, our arc burst (TrailFire, kind 1) bursts at a random spot
 * of the gap between the rails (IMP_CHARGE_ARC_A..B of the line from the gun's dart to its muzzle), more often as the charge
 * climbs (imp_logic.h ImpChargeArcGap), IMP_CHARGE_ARC_N instances used in turn. The pose's axes are scaled by
 * IMP_CHARGE_ARC_SCALE: whether the engine honours that for an effect is NOT known (the 'shell' photos at 3.5 / 5.0 / 6.2 s
 * show it). The game thread (GunFx). */
static void ChargeArcs(HfMod* mod, uint32_t gunRef, float tt, int loaded)
{
    static ULONGLONG next; static float holdWas; static int holds, lines, fired, slot, said;
    if (!IMP_CHARGE_ARCS) return;
    const HfApi* hf = HF_API(mod);
    ULONGLONG now = GetTickCount64();
    unsigned gap = loaded && gunRef != 0 ? ImpChargeArcGap(tt, IMP_CHARGE_ARC_FROM_S, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S, IMP_CHARGE_ARC_SLOW_MS, IMP_CHARGE_ARC_FAST_MS, IMP_CHARGE_ARC_WILD_MS) : 0u;
    if (gap == 0u)
    {
        if (holdWas > 0.0f && lines < 40) { lines++; hf->log(mod, "charge arcs: hold %d over (last read %.2f s held): %d arc(s) burst between the rails", holds, (double)holdWas, fired); }
        holdWas = 0.0f; next = 0; return;
    }
    if (holdWas <= 0.0f) { holds++; fired = 0; if (g_trHasEv[1] == 0) g_trHasEv[1] = -1; }   /* review 0.1.53: an effect not loaded at the first asking is asked again each hold (as TrailShot does) */
    holdWas = tt;
    if (next != 0 && now < next) return;
    next = now + gap;
    uintptr_t world = TrailWorld(mod, 1);
    int mn = g_ndHasNode != NULL && g_ndNode != NULL && g_ndHasNode(gunRef, IMP_MUZZLE_NAME) ? (int)g_ndNode(gunRef, IMP_MUZZLE_NAME) : IMP_MUZZLE_NODE;
    float D[16], M[16], P[16] __attribute__((aligned(16)));   /* review 0.1.49: the engine may read a pose with aligned moves */
    if (world == 0 || !CabWorld(mod, gunRef, IMP_FX_DART, D) || !CabWorld(mod, gunRef, mn, M))
    {
        if (said < 3) { said++; hf->log(mod, "charge arcs: none this time (%s)", world == 0 ? "the arc effect cannot be made in this world" : "the gun's dart or muzzle does not read"); }
        return;
    }
    float j = IMP_CHARGE_ARC_A + TrRand() * (IMP_CHARGE_ARC_B - IMP_CHARGE_ARC_A);
    if (!ImpTrailPose(D + 12, M + 12, 0, 1, j, 5.0f, TrRand() * 6.2831853f, P)) return;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) P[4 * r + c] *= IMP_CHARGE_ARC_SCALE;
    if (TrailFire(world, 1, IMP_TRAIL_N + 2 + slot, P)) fired++;
    if (said < 4 && fired == 1 && holds == 1)
    {
        said = 4;
        hf->log(mod, "charge arcs: first arc at %.2f s held, %.2f m from the dart's pivot toward the muzzle (%.2f m away), scale %.2f; every %u ms at first, %u at full charge, %u past the overcharge",
            (double)tt, (double)(j * sqrtf((M[12] - D[12]) * (M[12] - D[12]) + (M[13] - D[13]) * (M[13] - D[13]) + (M[14] - D[14]) * (M[14] - D[14]))),
            (double)sqrtf((M[12] - D[12]) * (M[12] - D[12]) + (M[13] - D[13]) * (M[13] - D[13]) + (M[14] - D[14]) * (M[14] - D[14])), (double)IMP_CHARGE_ARC_SCALE,
            IMP_CHARGE_ARC_SLOW_MS, IMP_CHARGE_ARC_FAST_MS, IMP_CHARGE_ARC_WILD_MS);
    }
    slot = (slot + 1) % IMP_CHARGE_ARC_N;
}
/* ---- 0.1.56 (user 12-11: "custom effect, just some visual blue lightning arcs, no flashes", picked R3 "busy ladder", ice
 * blue): the gun model carries 14 glowing bolts from the upper rail's lip to the lower one, in four sets on the old
 * meter-cell nodes (imp_fx_nodes.h IMP_FX_BOLTN; they rest shrunk to a point, so a gun nobody poses shows none). While a
 * charge is held each set flickers: shown for a moment at a new place along the slit (or on the far side, or upside down),
 * then dark; quicker as the charge builds, wild past the overcharge (imp_logic.h ImpBoltStep). Glow only: no light, no
 * particles, no flash. Every set is written again once a second and for a new gun, so a lost pose cannot stay lit. */
#ifdef IMP_FX_BOLTN
static BoltSet g_myBolts = {.rng = 0x20261211u};
static void ChargeBolts(HfMod* mod, BoltSet* B, uint32_t gunRef, float tt, int loaded)   /* 0.1.63: B, one set per gun */
{
    ImpBolt* b = B->b;
    ULONGLONG now = GetTickCount64();
    float t = IMP_BOLTS && loaded && isfinite(tt) ? tt : 0.0f;
    unsigned gap = ImpChargeArcGap(t, IMP_BOLT_FROM_S, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S, IMP_BOLT_SLOW_MS, IMP_BOLT_FAST_MS, IMP_BOLT_WILD_MS);
    if (gunRef == 0) { B->lastRef = 0; B->holdOn = 0; return; }
    int all = gunRef != B->lastRef || now >= B->refreshAt;
    if (gunRef != B->lastRef) { memset(b, 0, sizeof B->b); B->lastRef = gunRef; }
    if (all) B->refreshAt = now + 1000u;
    if (gap != 0u && !B->holdOn) { B->holdOn = 1; B->shows = 0; }
    for (int i = 0; i < IMP_FX_BOLTN; i++)
    {
        int ch = ImpBoltStep(&b[i], (uint64_t)now, gap, &B->rng, IMP_BOLT_DY, IMP_BOLT_ON_MIN_MS, IMP_BOLT_ON_SPAN_MS, IMP_BOLT_FAR);
        if (!ch && !all) continue;
        int n = IMP_FX_SEG0 + i; const float* c = kFxPivot[n - IMP_FX_NODE0];
        /* the far side = half a turn round the bore (x and z flip); upside down = half a turn round the gun's x axis (y and z) */
        float sx = (b[i].rot & 1) ? -1.0f : 1.0f, sy = (b[i].rot & 2) ? -1.0f : 1.0f, sc = b[i].on ? 1.0f : NODE_GONE;
        float pose[16] = {sx, 0.0f, 0.0f, 0.0f, sy, 0.0f, 0.0f, 0.0f, sx * sy, c[0], c[1] + (b[i].on ? b[i].dy : 0.0f), c[2], sc, sc, sc, IMP_FX_F15};
        SetPoseQ(gunRef, n, pose);
        if (ch && b[i].on) B->shows++;
    }
    if (gap == 0u && B->holdOn)
    {
        B->holdOn = 0;
        if (B->lines < 12) { B->lines++; HF_API(mod)->log(mod, "charge bolts: hold over: a bolt set lit %u times", B->shows); }
    }
}
#endif

/* ---- 0.1.55 TEST (config.h IMP_ARC_STUDY): one candidate effect a hold at the gap between the rails; what each does is logged.
 * The game thread (GunFx). */
static void ArcStudy(HfMod* mod, uint32_t gunRef, float tt, int loaded)
{
    static const uint64_t fx[IMP_ARC_STUDY_N] = IMP_ARC_STUDY_FX;
    static uint32_t ids[IMP_ARC_STUDY_SLOTS]; static ULONGLONG madeAt[IMP_ARC_STUDY_SLOTS], next;
    static uintptr_t world; static int holds, on, cand, has = -1, tries, made, refused, fired, moved, waits, lines, lifeN; static long lifeMin, lifeMax;
    if (!IMP_ARC_STUDY) return;
    const HfApi* hf = HF_API(mod);
    ULONGLONG now = GetTickCount64();
    uint64_t w = 0;
    if (!TrailReady(mod) || !Rd(mod, g_trGame + 0x346BFA0u, &w, 8) || w < 0x10000) w = 0;
    if ((uintptr_t)w != world) { world = (uintptr_t)w; memset(ids, 0, sizeof ids); memset(madeAt, 0, sizeof madeAt); has = -1; }
    /* how long each made instance lives (alive turns 0) */
    for (int s = 0; world != 0 && s < IMP_ARC_STUDY_SLOTS; s++)
        if (madeAt[s] != 0 && ids[s] != 0 && !g_trAlive(world, ids[s]))
        {
            long l = (long)(now - madeAt[s]); madeAt[s] = 0; ids[s] = 0;
            if (lifeN++ == 0 || l < lifeMin) lifeMin = l;
            if (l > lifeMax) lifeMax = l;
        }
    int charging = loaded && gunRef != 0 && isfinite(tt) && tt >= IMP_CHARGE_ARC_FROM_S;
    if (!charging)
    {
        if (on)
        {
            /* let go: whatever still lives is moved far below the world, then the hold is told */
            static const float away[16] __attribute__((aligned(16))) = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, -10000.0f, 1};
            int alive = 0;
            for (int s = 0; world != 0 && s < IMP_ARC_STUDY_SLOTS; s++)
                if (ids[s] != 0 && g_trAlive(world, ids[s])) { g_trPlace(world, ids[s], away); alive++; }
            if (lines < 60)
            {
                lines++;
                hf->log(mod, "arc study: hold %d over: candidate %d of %d (%016llx) %s the flash event; %d tries, %d made, %d refused, %d fired by the event, %d moved while alive, %d waited for the package (state %d); lives %s %ld..%ld ms (%d ended), %d still alive at the end (moved away)",
                    holds, cand + 1, IMP_ARC_STUDY_N, (unsigned long long)fx[cand], has > 0 ? "ANSWERS" : has == 0 ? "does NOT answer" : "(never asked: no world or no package)", tries, made, refused, fired, moved, waits, g_arcStudyPkg,
                    lifeN ? "" : "(none ended)", lifeN ? lifeMin : 0L, lifeN ? lifeMax : 0L, lifeN, alive);
            }
            on = 0;
        }
        next = 0; return;
    }
    if (!on)
    {
        on = 1; holds++; cand = (holds - 1) % IMP_ARC_STUDY_N; has = -1; tries = made = refused = fired = moved = waits = lifeN = 0; lifeMin = lifeMax = 0;
        memset(ids, 0, sizeof ids); memset(madeAt, 0, sizeof madeAt);   /* a new candidate: the last one's instances are not used again */
    }
    if (world == 0 || (next != 0 && now < next)) return;
    next = now + IMP_ARC_STUDY_MS;
    /* review 0.1.55: nothing is made of an effect whose package is not in yet (the trail never makes an unloaded effect either) */
    if (g_arcStudyPkg != HF_PACKAGE_RESIDENT) { waits++; return; }
    has = g_trHas(world, fx[cand], IMP_TRAIL_EVENT) != 0;   /* review 0.1.55: asked each try, never a stale answer */
    int mn = g_ndHasNode != NULL && g_ndNode != NULL && g_ndHasNode(gunRef, IMP_MUZZLE_NAME) ? (int)g_ndNode(gunRef, IMP_MUZZLE_NAME) : IMP_MUZZLE_NODE;
    float D[16], M[16], P[16] __attribute__((aligned(16)));
    if (!CabWorld(mod, gunRef, IMP_FX_DART, D) || !CabWorld(mod, gunRef, mn, M)) return;
    float j = IMP_CHARGE_ARC_A + TrRand() * (IMP_CHARGE_ARC_B - IMP_CHARGE_ARC_A);
    if (!ImpTrailPose(D + 12, M + 12, 0, 1, j, 5.0f, TrRand() * 6.2831853f, P)) return;
    int s = tries++ % IMP_ARC_STUDY_SLOTS;
    if (ids[s] == 0 || !g_trAlive(world, ids[s]))
    {
        ids[s] = g_trMake(world, fx[cand], g_trGame + 0x263CC50u);
        if (ids[s] == 0) { refused++; madeAt[s] = 0; }
        else { made++; madeAt[s] = now; }
    }
    else moved++;
    if (ids[s] != 0)
    {
        static const float still[4] __attribute__((aligned(16))) = {0.0f, 0.0f, 0.0f, 0.0f};
        g_trPlace(world, ids[s], P);
        if (has > 0) { g_trFire(world, ids[s], IMP_TRAIL_EVENT, 0, still); fired++; }
    }
    if (tries == 1 && lines < 60)
    {
        lines++;
        hf->log(mod, "arc study: hold %d: candidate %d of %d (%016llx) %s the flash event; first try %s (instance %u)", holds, cand + 1, IMP_ARC_STUDY_N, (unsigned long long)fx[cand],
            has ? "ANSWERS" : "does NOT answer", ids[s] != 0 ? "made" : "REFUSED by the engine", ids[s]);
    }
}
static void GunFx(HfMod* mod, uint32_t gun, float dt)
{
    const HfApi* hf = HF_API(mod);
    static uint32_t fxGun, lastRef, lastMask = 0xFFFFFFFFu; static float clock, angle, speed, prevT, still, refresh; static int lines, bucket = -1, bad;
    uintptr_t unit = 0;
    if (!IMP_CHARGE_SHOW) return;
    if (gun == 0) { g_myHeld = 0.0f; g_myOver = 0; g_myPick = 0; if (g_packRed != 0) PackCells(mod, 0.0f, 0, 0, dt); if (fxGun == 0) return; gun = fxGun; fxGun = 0; prevT = 0.0f; still = 9.0f; speed = 0.0f; }   /* one last pass: back to rest */
    else fxGun = gun;
    if (!NodesReady(mod)) return;
    uint32_t ref = OurUnit(mod, gun, 1, &unit);
    if (!ref) return;
    float t = 0.0f; int have = 0;
    if (fxGun != 0)
    {
        uintptr_t ch = (uintptr_t)hf_global_WeaponCharges(mod); uint32_t ci = 0; uint64_t rows = 0;
        have = ch && Map(mod, ch + 0x20u, gun, &ci) && ci < 0x10000u && Rd(mod, ch + 0x40u, &rows, 8) && Rd(mod, (uintptr_t)rows + (uintptr_t)ci * 40u + 4u, &t, 4) && t >= 0.0f && t < 60.0f;
        if (!have)
        {
            t = 0.0f;
            if (bad++ < 2)
            {
                uint64_t w[12] = {0};
                if (ch) Rd(mod, ch, w, sizeof w);
                hf->log(mod, "charge show: this gun's live charge row does not read (manager %d, row %u, rows %p); the manager's first words: %llx %llx %llx %llx | %llx %llx %llx %llx | %llx %llx %llx %llx",
                    ch != 0, ci, (void*)(uintptr_t)rows, (unsigned long long)w[0], (unsigned long long)w[1], (unsigned long long)w[2], (unsigned long long)w[3], (unsigned long long)w[4],
                    (unsigned long long)w[5], (unsigned long long)w[6], (unsigned long long)w[7], (unsigned long long)w[8], (unsigned long long)w[9], (unsigned long long)w[10], (unsigned long long)w[11]);
            }
        }
        /* a time that stands still is not a charge being held (the row may keep its last value after the shot) */
        if (t != prevT || t <= 0.0f) still = 0.0f; else if (still < 9.0f) still += dt;
        prevT = t;
        if (have && lines < 80 && (int)(t / 0.75f) != bucket)
        {
            HfFn_ChargeMultiplier cm = hf_fn_ChargeMultiplier(mod);
            bucket = (int)(t / 0.75f); lines++;
            hf->log(mod, "charge show: held %.2f s (row %u; the game's own multiplier 0..1..2 reads %.3f)", (double)t, ci, cm != NULL && ch ? (double)cm((void*)ch, gun, 0.0f, 2.0f) : -1.0);
        }
    }
    float tt = have && still < 0.25f ? t : 0.0f;
    /* the loaded round: the gun's own dart shows while a round is in and no reload runs */
    int loaded = 0;
    {
        HfFn_MagazineRounds rounds = hf_fn_MagazineRounds(mod); void* weapons = (void*)hf_global_WeaponManager(mod);
        int32_t in = rounds != NULL && weapons != NULL ? rounds(weapons, gun) : 1;
        static int32_t lastIn = -99;
        if (in <= 0) g_reloadEmpty = 1;
        if (!g_reloadOver && g_reloadEmpty && in > 0) { g_reloadOver = 1; hf->log(mod, "reload: done (%d round(s) in, %.2f s after the new rod)", in, (double)(GetTickCount64() - g_reloadAt) / 1000.0); }
        loaded = in > 0 && !Reloading();
        g_myHeld = tt; g_myLoaded = loaded; if (fxGun != 0) InterlockedExchange(&g_heldRounds, in);   /* 0.1.63: for the others (CabPeersTick) and the rod hook */
        if (in != lastIn && lines < 120) { lines++; hf->log(mod, "dart: %d round(s) in gun %u, reloading %d -> the gun's dart %s", in, gun, Reloading(), loaded ? "drawn" : "hidden"); }
        lastIn = in;
        /* 0.1.10: our sounds: the charge rising from the first moment, the full charge's layer at full, the warning beep
         * again and again near the end; let go, they fade; the shot (a round leaves the gun) is the full shot's sound from
         * full charge on; a reload's new rod is the reload's sound */
        static float held, warnIn, lastHeld; static int stage, reportIn = 100, ovrHold, ovrDone; static int32_t fireIn = -99;
        if (--reportIn <= 0) { reportIn = 30; ImpSoundReport(hf, mod); EarReport(hf, mod); }   /* 0.1.29: looked at again and again (it was once, before any sound had started the mixer) */
        static ULONGLONG blastAt; static float blastHeld; int shot = 0; float shotHeld = 0.0f;   /* 0.1.38: a release judged by evidence */
        static ULONGLONG fireCheckAt;   /* 0.1.33: the shot's sound, as the worker saw it, 6 s later (both fire sounds over) */
        if (fireCheckAt != 0 && GetTickCount64() >= fireCheckAt) { char fr[260]; ImpFireReport(fr, sizeof fr); fireCheckAt = 0; hf->log(mod, "sound check: the shot's sound: %s", fr); }
        /* 0.1.17 OVERLOAD: in the overload fire mode the hold plays the overload surge instead of the charge; held IMP_OVERLOAD_S the
         * loaded dart is taken out (no shot can leave) and PackTick blows the pack; let go sooner and nothing happens (no shot fires
         * before the 1.5 s first stage anyway) */
        int ovr = fxGun != 0 && OverloadNow(mod, gun); g_myPick = ovr;
        /* 0.1.46: OVERLOAD needs no rod in the gun and no plug: with no charge running, fire held is the hold (ot) */
        static float keyT; static int keyArmed; float ot = tt;
        /* review 0.1.46: a fresh press only (imp_logic.h ImpOverKey); a frame's hitch counts 0.1 s at most */
        if (IMP_OVERLOAD_KEY_HOLD && ImpOverKey(&keyArmed, ovr, ovr && OverloadKeyHeld(mod), tt > 0.0f, ovrDone && held > 0.0f)) { keyT += dt > 0.1f ? 0.1f : dt; ot = keyT; } else keyT = 0.0f;
        if (held <= 0.0f) ovrHold = ovr;   /* review 0.1.46: also while idle, so a mode switched back never leaves it set */
        if (ot > 0.0f && ovrHold && !ovrDone && ot >= IMP_OVERLOAD_S)
        {
            ovrDone = 1;
            HfFn_AddMagazineRounds add = hf_fn_AddMagazineRounds(mod); HfFn_SpendRound spend = hf_fn_SpendRound(mod);
            if (add != NULL && in > 0) add(NULL, gun, -in);
            int32_t left = rounds != NULL && weapons != NULL ? rounds(weapons, gun) : -1;
            for (int k = 0; spend != NULL && left > 0 && k < 8; k++) { spend(weapons, gun); left = rounds(weapons, gun); }
            g_overTook = g_role != HF_SESSION_SOLO ? in : 0; g_overGun = gun;   /* 0.1.63: given back should there be no blast */
            InterlockedExchange(&g_overloadGo, 1);
            hf->log(mod, "overload: held %.2f s in the overload mode (%s): the dart is taken out (%d -> %d round(s)), the pack blows", (double)ot, tt > 0.0f ? "the charge" : "fire held, no charge running", in, left);
            in = left > 0 ? left : 0; fireIn = in;
        }
        if (ot > 0.0f)
        {
            if (held <= 0.0f) { ImpSound(hf, mod, ovrHold ? IMP_SND_OVERLOAD : IMP_SND_CHARGE, 1.0f, 0); stage = 1; warnIn = 0.0f; ovrDone = 0; if (!ovrHold) EarStart(hf, mod); }
            if (ovrHold && !ovrDone && (warnIn -= dt) <= 0.0f) { ImpSound(hf, mod, IMP_SND_WARNING, 1.0f, 0); warnIn = IMP_OVERLOAD_BEEP_S; }   /* 0.1.46: the alarm */
            /* 0.1.13: IMP_CHARGE_ONE_TAKE = one continuous charge clip (take A: stages at 1.5 / 3.0 s, beeps from full, faster
             * and faster to the blast at 6.5 s), so no gap and no restart at full; 0 = the 0.1.10 layers */
            if (!IMP_CHARGE_ONE_TAKE && tt >= IMP_CHARGE_FULL_S && stage < 2) { ImpSound(hf, mod, IMP_SND_CHARGE_MAX, 1.0f, 0); stage = 2; }
            if (!IMP_CHARGE_ONE_TAKE && tt >= IMP_CHARGE_FULL_S + 3.1f && (warnIn -= dt) <= 0.0f) { ImpSound(hf, mod, IMP_SND_WARNING, 1.0f, 0); warnIn = 1.35f; }
            held = ot;
        }
        else if (held > 0.0f)
        {
            ImpSound(hf, mod, IMP_SND_CHARGE, 0.0f, 1); ImpSound(hf, mod, IMP_SND_CHARGE_MAX, 0.0f, 1); ImpSound(hf, mod, IMP_SND_WARNING, 0.0f, 1);
            if (!ovrDone) ImpSound(hf, mod, IMP_SND_OVERLOAD, 0.0f, 1);
            if (ovrHold && !ovrDone && lines < 120) { lines++; hf->log(mod, "overload: let go after %.2f s: called off", (double)held); }
            lastHeld = held; held = 0.0f; stage = 0;
            EarRelease();   /* 0.1.33: no shot follows within 1 s: that recording ends */
        }
        g_myOver = held > 0.0f && ovrHold ? 1 + (ovrDone != 0) : 0; g_myOverS = held;   /* 0.1.67: for the others (CabPeersTick) */
        /* 0.1.67 (logs 12-26, host and friend: "shot after 0.00 s held" as an empty Impaler was picked up): rounds are compared only while
         * the same gun stays in the hands; else its count against the last gun's was a shot, heard by all from now on */
        { static uint32_t fireGun; if (fxGun == 0 || fxGun != fireGun) fireIn = -99; fireGun = fxGun; }
        /* 0.1.31: what the round leaving was (imp_logic.h ImpShotKind; the plug gate before the blast: a stale 6.5 s hold called a
         * held-back dart "the overcharge blast"); the hold is taken once */
        int kind = fireIn > 0 && in < fireIn && fxGun != 0 ? ImpShotKind(ovrHold, lastHeld, IMP_CHARGE_LIMIT_S, GetTickCount64() - g_parkAt < 500u) : -1;
        if (kind == IMP_SHOT_OVERLOAD_LEAK)
        {
            /* a round left during an overload hold that we did not take: the mode fires on its own (logged, no shot sound) */
            if (lines < 120) { lines++; hf->log(mod, "overload: WARNING a round left the gun during the overload hold (%d -> %d) at %.2f s: this fire mode shoots", fireIn, in, (double)tt); }
        }
        else if (kind == IMP_SHOT_HELD_BACK)
        {
            /* 0.1.18: PackTick held the dart back (plug not in yet / no pack): not a shot, no sound */
            if (lines < 120) { lines++; hf->log(mod, "sound: the dart was held back (plug / no pack), not a shot: no sound"); }
        }
        else if (kind == IMP_SHOT_BLAST)
        {
            /* 0.1.13: held to the limit the gun blew up: the blast's own sound plays (PackTick), not a shot.
             * 0.1.38 (play 12-07: "firing sound sometimes doesnt go off"): the hold alone called darts let go at 6.41 / 6.47 s
             * blasts; they were shots. Now it is a blast only if our blast explosion is seen (imp_logic.h ImpBlastVerdict) */
            blastAt = GetTickCount64(); if (blastAt == 0) blastAt = 1; blastHeld = lastHeld;
        }
        else if (kind == IMP_SHOT_FIRED) { shot = 1; shotHeld = lastHeld; }
        if (blastAt != 0)
        {
            ULONGLONG now = GetTickCount64(); int v = ImpBlastVerdict(blastAt, g_boomAt, now, IMP_BLAST_WAIT_MS);
            if (v == 1)
            {
                if (lines < 120) { lines++; hf->log(mod, "sound: the round went in the overcharge blast after %.2f s held (blast seen) -> no shot sound", (double)blastHeld); }
                EarMark(hf, mod, "the overcharge blast"); blastAt = 0;
            }
            else if (v == 0 && now - blastAt > 600u)
            {
                if (lines < 120) { lines++; hf->log(mod, "sound: a %.2f s release went unjudged for %llu ms (gun away?): no sound", (double)blastHeld, (unsigned long long)(now - blastAt)); }
                blastAt = 0;
            }
            else if (v == 0)
            {
                shot = 2; shotHeld = blastHeld; blastAt = 0;
                if (IMP_LIMIT_BLOWS && ImpLimitShot(shotHeld, IMP_CHARGE_LIMIT_S)) InterlockedExchange(&g_limitShot, 1);   /* 0.1.57 */
            }
        }
        if (shot)
        {
            int big = shotHeld >= IMP_CHARGE_FULL_S;
            g_stickShotAt = GetTickCount64(); g_stickStage = 0; g_stickNo++;   /* 0.1.38: the stick photos */
            {
                /* 0.1.48: the flash this shot fired = the effect of the charge level its hold reached (imp_logic.h ImpChargeLevel:
                 * the game's own pick): level 1 the Railgun's own, levels 2 and 3 our arc burst */
                int lv = ImpChargeLevel(shotHeld, IMP_CHARGE_MIN_S, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S);
                g_stickFlash = lv < 0 || !g_flashLevels ? -1 : !IMP_FX_FLASH_SPLIT || lv >= 1;   /* review: not known when the levels were not written */
                TrailShot(mod, ref, lv);   /* 0.1.49: our own muzzle burst and, once the dart's hit is known, its trail */
            }
            if (IMP_STUCK) StuckShotHeat(shotHeld);              /* 0.1.44: the stuck spear's heat */
            ImpSound(hf, mod, big ? IMP_SND_FIRE_MAX : IMP_SND_FIRE, 1.0f, 0); CoSay(mod, big ? IMP_SAY_FIRE_MAX : IMP_SAY_FIRE);
            fireCheckAt = GetTickCount64() + 6000u;
            EarMark(hf, mod, big ? "the shot (fire_max queued)" : "the shot (fire_normal queued)");
            if (lines < 120)
            {
                /* 0.1.29 (user: "firing sound + particles" gone): the mixer's state, and the muzzle flash our record names now */
                char mix[160]; ImpSoundState(mix, sizeof mix);
                const HfProjectileWeapon* pw = hf_record(mod, g_weapon, HfProjectileWeapon);
                lines++; hf->log(mod, "sound: shot after %.2f s held%s -> %s (%s); muzzle flash in our record %016llx (arc burst %016llx; this shot's: %s)", (double)shotHeld,
                    shot == 2 ? " (near the limit, no blast came: a shot, played late)" : "", big ? "fire_max" : "fire_normal", mix,
                    pw ? (unsigned long long)pw->muzzle_flash : 0ull, (unsigned long long)hf->resource_hash("cookie/impaler/fx/arc_burst"),
                    g_stickFlash == 1 ? "the arc burst" : g_stickFlash == 0 ? "the Railgun's own" : "not known");
            }
        }
        if (kind >= 0) lastHeld = 0.0f;   /* 0.1.31: a hold counts for one round leaving only */
        fireIn = in;
        if (InterlockedExchange(&g_reloadSound, 0)) { ImpSound(hf, mod, IMP_SND_RELOAD, 1.0f, 0); CoSay(mod, IMP_SAY_RELOAD); }
    }
    int over = tt >= IMP_CHARGE_FULL_S, danger = tt >= IMP_CHARGE_OVER_S;
    clock += dt; if (clock > 1000.0f) clock = 0.0f;
    int fast = fmodf(clock, 0.24f) < 0.12f, slow = fmodf(clock, 0.6f) < 0.3f;
    uint32_t mask = 0;                       /* bit per lamp node: lit */
    int segs = (int)(tt / (IMP_CHARGE_FULL_S / (float)IMP_FX_SEGS)); if (segs > IMP_FX_SEGS) segs = IMP_FX_SEGS;
    for (int i = 0; i < IMP_FX_SEGS; i++) if (i < segs && (!danger || fast)) mask |= 1u << (IMP_FX_SEG0 - IMP_FX_NODE0 + i);
    if (danger ? fast : over ? slow : 1) mask |= 1u << (IMP_FX_LIMIT - IMP_FX_NODE0);
    for (int k = 0; k < IMP_FX_STAGES; k++)
        if (tt <= 0.0f || (danger ? fast : tt * (float)IMP_FX_STAGES / IMP_CHARGE_FULL_S >= (float)(k + 1))) mask |= 1u << (IMP_FX_STAGE0 - IMP_FX_NODE0 + k);
    if (tt <= 0.0f || (danger ? fast : over)) mask |= 1u << (IMP_FX_CAPLED - IMP_FX_NODE0);
    {
        /* inside the sight, seen while aiming: the near line at stage 1, the far line at full charge, the lamp at the overcharge */
        const float at[3] = {IMP_CHARGE_MIN_S, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S};
        for (int i = 0; i < IMP_FX_ADSN && i < 3; i++) if (tt <= 0.0f || (danger ? fast : tt >= at[i])) mask |= 1u << (IMP_FX_ADS0 - IMP_FX_NODE0 + i);
    }
    if (loaded) mask |= 1u << (IMP_FX_DART - IMP_FX_NODE0);
    /* 0.1.11: the bars: full at rest, filling from empty over the charge to full, blinking from the overcharge on */
    float frac = tt <= 0.0f ? 1.0f : (danger && !fast) ? 0.0f : tt / IMP_CHARGE_FULL_S;
    int top = tt <= 0.0f ? 1 : danger ? fast : over ? slow : 1;
    if (IMP_GAUGE)
    {
        /* 0.1.30: the screens show the charge; the sight's inner slot follows the same fill (to full, no blinking empty);
         * the scope meter's cells are not built any more and the pack's cells stay hidden behind its screen */
        frac = GaugeTick(mod, ref, tt, danger, fast, fxGun == 0, dt); top = 0;
        static float redT;                                                 /* 0.1.68: since OVERLOAD was picked */
        PackCells(mod, 0.0f, 0, ImpOverRed(g_myPick, g_myOver != 0, redT, IMP_OVER_BLINK_S), dt);
        redT = g_myPick ? fmodf(redT + dt, IMP_OVER_BLINK_S) : 0.0f;
    }
    else PackCells(mod, frac, top, 0, dt);
    int set = 0;
    refresh += dt;
    if (mask != lastMask || ref != lastRef || refresh > 2.0f)
    {
        for (int n = IMP_FX_NODE0; n < IMP_FX_NODE0 + IMP_FX_NODES; n++)
            if (n != IMP_FX_SPIN && n != IMP_FX_DART && n != IMP_FX_HEAT && n != IMP_FX_ADSBAR && !(n >= IMP_FX_SEG0 && n < IMP_FX_SEG0 + IMP_FX_SEGS)
#ifdef IMP_FX_HEATL0
                && n < IMP_FX_HEATL0
#endif
               ) FxPose(ref, n, (mask >> (n - IMP_FX_NODE0)) & 1u ? 1.0f : NODE_GONE, 0.0f);
        lastMask = mask; lastRef = ref; refresh = 0.0f; set = 1;
    }
    /* the dart and its ring: 1.5 turns a second as the charge starts, 7.5 at the overcharge; they run down after the shot */
    float want = tt > 0.0f ? 6.2831853f * (1.5f + 6.0f * (tt < IMP_CHARGE_OVER_S ? tt / IMP_CHARGE_OVER_S : 1.0f)) : 0.0f;
    float rate = want > speed ? 8.0f : 1.5f, step = dt < 0.1f ? dt : 0.1f;
    speed += (want - speed) * (rate * step < 1.0f ? rate * step : 1.0f);
    {
        /* 0.1.11: the sight's meter (its first cell stretched over the four: 4.3 mm cells, 20.3 mm track) and the slot
         * inside the sight (18 mm) are solid bars; written every frame while they move */
        static float barWas = -1.0f;
        if (frac != barWas || set)
        {
#ifndef IMP_FX_BOLTN   /* 0.1.56: the meter-cell nodes carry the charge bolts now (ChargeBolts) */
            BarPose(ref, IMP_FX_SEG0, kFxPivot[IMP_FX_SEG0 - IMP_FX_NODE0], 0, 0.00215f, 4.72f, frac, IMP_FX_F15);
            for (int i = 1; i < IMP_FX_SEGS; i++) FxPose(ref, IMP_FX_SEG0 + i, NODE_GONE, 0.0f);
#endif
            BarPose(ref, IMP_FX_ADSBAR, kFxPivot[IMP_FX_ADSBAR - IMP_FX_NODE0], 0, 0.009f, 1.0f, frac, IMP_FX_F15);
            barWas = frac; set = 1;
        }
    }
    ChargeArcs(mod, ref, fxGun != 0 ? tt : 0.0f, loaded);   /* 0.1.53 */
    ArcStudy(mod, ref, fxGun != 0 ? tt : 0.0f, loaded);     /* 0.1.55 test */
#ifdef IMP_FX_BOLTN
    ChargeBolts(mod, &g_myBolts, ref, fxGun != 0 ? tt : 0.0f, loaded);  /* 0.1.56 */
#endif
    /* 0.1.12 (user: "cant see the projectile from first person so nudge it forward when its charging, still dont know if
     * it spins or heats up"): while charging, the dart with its collar and glowing ring slides forward into the coils
     * (12 cm in the first 0.4 s, 6 cm more by full charge), and the ring stretches along the dart into a hot sleeve
     * (3 mm to about 29 cm by full charge, flickering past the overcharge); let go, all goes back */
    float cf = tt > 0.0f ? (tt < IMP_CHARGE_FULL_S ? tt / IMP_CHARGE_FULL_S : 1.0f) : 0.0f;
    float slide = tt > 0.0f ? IMP_DART_SLIDE * (tt < 0.4f ? tt / 0.4f : 1.0f) + IMP_DART_CREEP * cf : 0.0f;
    float heat = tt > 0.0f && IMP_HEAT_SLEEVE ? 1.0f + 96.0f * cf * sqrtf(cf) : 1.0f;
    if (danger && fast && IMP_HEAT_SLEEVE) heat *= 0.8f;
    /* 0.1.17 (user picked R2 "eddy"): the helical lands round the dart glow first: dull red from 0.4 s, orange from the
     * first stage, white hot from full charge, when the dart's body glows dark red too. Steady, no blinking. */
    int eddy = -1, hotBody = 0;
    /* 0.1.22 (user: "heat up animation of the rod can be done smoother and nicer"): no more hard switches. A heat value follows
     * the hold; each colour sweeps in from the dart's rear to its tip over IMP_HEAT_SWEEP_S and pushes the colour before it
     * forward and out (the two meet, never overlap: identical lands overlapping would z-fight); let go without firing and the
     * heat runs back down at IMP_HEAT_COOL (white -> orange -> red -> dark), the sweeps in reverse. */
    static float hv;                              /* heat, in seconds of hold */
    float span[IMP_HEAT_LEVELS + 1][2];           /* per level and the body: covered part of the dart, 0 rear .. 1 tip */
    for (int i = 0; i <= IMP_HEAT_LEVELS; i++) { span[i][0] = 0.0f; span[i][1] = 0.0f; }
#if IMP_SEAMS_ON
    float seam[3][2] = {{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};   /* 0.1.35: per level {radial scale, squeeze}; 0 = dark */
#endif
#ifdef IMP_FX_HEATL0
    if (!(IMP_HEAT_EDDY && loaded) || fxGun == 0) hv = 0.0f;   /* 0.1.36 review: the last pass (gun put away) goes dark at once: no later pass would cool it */
    else if (tt > 0.0f) hv = tt;
    else if (hv > 0.0f) { hv -= dt * IMP_HEAT_COOL; if (hv < 0.0f) hv = 0.0f; }
    if (IMP_HEAT_SMOOTH)
    {
        static const float at[IMP_HEAT_LEVELS] = {0.4f, IMP_CHARGE_MIN_S, IMP_CHARGE_FULL_S};
        float p[IMP_HEAT_LEVELS + 1];
        for (int i = 0; i < IMP_HEAT_LEVELS; i++) { float f = (hv - at[i]) / IMP_HEAT_SWEEP_S; p[i] = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f; p[i] = p[i] * p[i] * (3.0f - 2.0f * p[i]); }
        p[IMP_HEAT_LEVELS] = 0.0f;
        for (int i = 0; i < IMP_HEAT_LEVELS; i++) { span[i][0] = p[i + 1]; span[i][1] = p[i]; }      /* level i: what it swept, minus what the next swept */
        { float f = (hv - IMP_CHARGE_FULL_S) / IMP_HEAT_BODY_S; f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f; span[IMP_HEAT_LEVELS][1] = f * f * (3.0f - 2.0f * f); }
        for (int i = IMP_HEAT_LEVELS - 1; i >= 0; i--) if (span[i][1] > span[i][0]) { eddy = i; break; }
        hotBody = span[IMP_HEAT_LEVELS][1] > 0.0f;
    }
    else if (IMP_HEAT_EDDY && loaded && hv >= 0.4f)
    {
        eddy = hv < IMP_CHARGE_MIN_S ? 0 : hv < IMP_CHARGE_FULL_S ? 1 : 2; hotBody = hv >= IMP_CHARGE_FULL_S;
        span[eddy][1] = 1.0f; if (hotBody) span[IMP_HEAT_LEVELS][1] = 1.0f;
    }
#if IMP_SEAMS_ON
    {
        static const float kSeamE[3] = {IMP_SEAM_E0, IMP_SEAM_E1, IMP_SEAM_E2};
        ImpSeamScales(hv, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S, IMP_CHARGE_LIMIT_S, IMP_SEAM_A, kSeamE, seam);
        eddy = -1;
        for (int i = IMP_HEAT_LEVELS - 1; i >= 0; i--) if (seam[i][0] > 0.0f && seam[i][1] > 0.004f) { eddy = i; break; }
    }
#endif
    if (eddy >= IMP_FX_HEATLN) eddy = IMP_FX_HEATLN - 1;
#endif
#if IMP_SOAK_ON
    int soakOn = SoakTick(mod, ref, hv, tt, dt);
    static int soakWas = -1;
#elif IMP_SHELLS_ON
    float shell[3]; int soakOn = ShellTick(mod, hv, tt, shell);   /* 0.1.42 the soak shells */
    static int soakWas = -1;
#else
    const int soakOn = 0, soakWas = 0;
#endif
    static float slideWas, heatWas = 1.0f, hvWas = -1.0f; static int eddyWas = -2, eddyLines;
    if (speed > 0.05f || set || slide != slideWas || heat != heatWas || eddy != eddyWas || hv != hvWas || soakOn != soakWas)
    {
        angle = fmodf(angle + speed * step, 6.2831853f);
        float a = IMP_CHARGE_SPIN ? angle : 0.0f;
        FxPoseEx(ref, IMP_FX_SPIN, 1.0f, a, slide, 1.0f);
        FxPoseEx(ref, IMP_FX_DART, loaded ? 1.0f : NODE_GONE, a, slide, 1.0f);
        FxPoseEx(ref, IMP_FX_HEAT, 1.0f, a, slide, heat);
#if IMP_SOAK_ON
        FxPoseEx(ref, IMP_FX_HEATS, soakOn && loaded ? 1.0f : NODE_GONE, a, slide, 1.0f);   /* 0.1.36 the soak skin */
#endif
#if IMP_SHELLS_ON
        /* 0.1.42 the soak shells: scaled out from the bore axis by their scale, not along it (y kept at 1) */
        for (int i = 0; i < IMP_FX_HEATCN && i < 3; i++)
        {
            int lit = shell[i] > 0.0f && loaded;
            FxPoseEx(ref, IMP_FX_HEATC0 + i, lit ? shell[i] : NODE_GONE, a, slide, lit ? 1.0f / shell[i] : 1.0f);
        }
#endif
#ifdef IMP_FX_HEATL0
        /* a level covering [lo, hi] of the dart: squeezed along the bore to (hi - lo) and moved so its rear lands at lo
         * (the lands run IMP_HEAT_REAR .. IMP_HEAT_TIP from the dart's pivot, along the bore) */
        for (int i = 0; i <= IMP_HEAT_LEVELS && i <= IMP_FX_HEATLN; i++)
        {
            int node = i < IMP_FX_HEATLN ? IMP_FX_HEATL0 + i : IMP_FX_HEATB;
            if (i == IMP_HEAT_LEVELS) node = IMP_FX_HEATB;
            float lo = span[i][0], hi = span[i][1], sy = hi - lo, len = IMP_HEAT_TIP - IMP_HEAT_REAR;
#if IMP_SEAMS_ON
            if (i < IMP_HEAT_LEVELS)
            {
                /* 0.1.35 K3 seams: the level's radial scale widens its strip; red's squeeze runs it in from the lands' rear */
                float sc = seam[i][0]; sy = seam[i][1];
                int lit = sc > 0.0f && sy > 0.004f;
                FxPoseEx(ref, node, lit ? sc : NODE_GONE, a, slide + (lit ? IMP_HEAT_REAR * (1.0f - sy) : 0.0f), lit ? sy / sc : 1.0f);
                continue;
            }
#endif
            int on = sy > 0.004f && (i < IMP_HEAT_LEVELS || IMP_HEAT_BODY);
            /* 0.1.38 (12-07 play: "heating up animation on the rod is inconsistent"; photos: the soak only on the tip, the body the
             * flat red of this glow drawn over it): while the soak skin is on, the body glow steps aside */
            if (i == IMP_HEAT_LEVELS && IMP_SOAK_HIDES_BODY && soakOn && loaded) on = 0;
            float dy = on ? IMP_HEAT_REAR * (1.0f - sy) + lo * len : 0.0f;
            FxPoseEx(ref, node, on ? 1.0f : NODE_GONE, a, slide + dy, on ? sy : 1.0f);
        }
#endif
        if (eddy != eddyWas && eddyLines < 60) { eddyLines++; hf->log(mod, "heat eddy: level %d (body %d) at %.2f s held (heat %.2f)", eddy, hotBody, (double)tt, (double)hv); }
        slideWas = slide; heatWas = heat; eddyWas = eddy; hvWas = hv; set = 1;
#if IMP_SOAK_ON || IMP_SHELLS_ON
        if (soakOn != soakWas) hf->log(mod, "soak: %s %s at %.2f s held (heat %.2f)", IMP_SHELLS_ON ? "shells" : "skin", soakOn ? "ON" : "off", (double)tt, (double)hv);
        soakWas = soakOn;
#endif
    }
    if (set) NodesDoneQ(unit);
}

/* ---- 0.1.63 the teammates' guns and packs (play 12-26: "Backpack charge bar doesnt", "Tungsten dart animation doesnt play in
 * multiplayer at all"): the same pieces GunFx poses on yours, from what his machine says (imp_coop.h). No sounds. */
static void MateGun(HfMod* mod, ImpMate* M, uint32_t ref, float tt, int loaded, int all)
{
    void* unit = g_ndUnitOf(ref); ImpMateLook* L = &M->look;
    if (unit == NULL) return;
    int over = tt >= IMP_CHARGE_FULL_S, danger = tt >= IMP_CHARGE_OVER_S, fast = fmodf(L->clock, 0.24f) < 0.12f, slow = fmodf(L->clock, 0.6f) < 0.3f, set = 0;
    uint32_t mask = 0;
    if (danger ? fast : over ? slow : 1) mask |= 1u << (IMP_FX_LIMIT - IMP_FX_NODE0);
    for (int k = 0; k < IMP_FX_STAGES; k++) if (tt <= 0.0f || (danger ? fast : tt * (float)IMP_FX_STAGES / IMP_CHARGE_FULL_S >= (float)(k + 1))) mask |= 1u << (IMP_FX_STAGE0 - IMP_FX_NODE0 + k);
    if (tt <= 0.0f || (danger ? fast : over)) mask |= 1u << (IMP_FX_CAPLED - IMP_FX_NODE0);
    if (all || mask != M->mask)
    {
        FxPose(ref, IMP_FX_LIMIT, (mask >> (IMP_FX_LIMIT - IMP_FX_NODE0)) & 1u ? 1.0f : NODE_GONE, 0.0f);
        FxPose(ref, IMP_FX_CAPLED, (mask >> (IMP_FX_CAPLED - IMP_FX_NODE0)) & 1u ? 1.0f : NODE_GONE, 0.0f);
        for (int k = 0; k < IMP_FX_STAGES; k++) FxPose(ref, IMP_FX_STAGE0 + k, (mask >> (IMP_FX_STAGE0 - IMP_FX_NODE0 + k)) & 1u ? 1.0f : NODE_GONE, 0.0f);
        M->mask = mask; set = 1;
    }
    float scope = danger ? (fast ? 1.0f : IMP_GAUGE_BLINK) : L->gauge;
    if (IMP_GAUGE && (all || fabsf(scope - M->scopeWas) > 0.01f)) { GaugeSetEx(mod, ref, scope * IMP_GAUGE_SCALE, -1.0f, "a teammate's scope", IMP_SOAK_ON, NULL); M->scopeWas = scope; }
#ifdef IMP_FX_BOLTN
    ChargeBolts(mod, &M->bolts, ref, tt, loaded);
#endif
    if (all || tt > 0.0f || L->hv > 0.0f || L->speed > 0.05f || loaded != M->loadedWas)
    {
        float cf = tt > 0.0f ? (tt < IMP_CHARGE_FULL_S ? tt / IMP_CHARGE_FULL_S : 1.0f) : 0.0f, a = IMP_CHARGE_SPIN ? L->angle : 0.0f;
        float slide = tt > 0.0f ? IMP_DART_SLIDE * (tt < 0.4f ? tt / 0.4f : 1.0f) + IMP_DART_CREEP * cf : 0.0f;
        FxPoseEx(ref, IMP_FX_SPIN, 1.0f, a, slide, 1.0f);
        FxPoseEx(ref, IMP_FX_DART, loaded ? 1.0f : NODE_GONE, a, slide, 1.0f);
        FxPoseEx(ref, IMP_FX_HEAT, 1.0f, a, slide, 1.0f);
#if IMP_SHELLS_ON
        static const float e[3] = {IMP_SHELL_E0, IMP_SHELL_E1, IMP_SHELL_E2}; float shell[3] = {0.0f, 0.0f, 0.0f}, f[3];
        if (IMP_HEAT_SOAK) ImpSoakShells(L->hv, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S, IMP_CHARGE_LIMIT_S, IMP_SOAK_SPREAD_S, IMP_SHELL_M, e, shell, f);
        for (int i = 0; i < IMP_FX_HEATCN && i < 3; i++) { int lit = shell[i] > 0.0f && loaded; FxPoseEx(ref, IMP_FX_HEATC0 + i, lit ? shell[i] : NODE_GONE, a, slide, lit ? 1.0f / shell[i] : 1.0f); }
#endif
#if IMP_SEAMS_ON
        static const float kE[3] = {IMP_SEAM_E0, IMP_SEAM_E1, IMP_SEAM_E2}; float seam[3][2] = {{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}};
        ImpSeamScales(L->hv, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S, IMP_CHARGE_LIMIT_S, IMP_SEAM_A, kE, seam);
        for (int i = 0; i < IMP_FX_HEATLN && i < 3; i++)
        {
            float sc = seam[i][0], sy = seam[i][1]; int lit = loaded && sc > 0.0f && sy > 0.004f;
            FxPoseEx(ref, IMP_FX_HEATL0 + i, lit ? sc : NODE_GONE, a, slide + (lit ? IMP_HEAT_REAR * (1.0f - sy) : 0.0f), lit ? sy / sc : 1.0f);
        }
        FxPoseEx(ref, IMP_FX_HEATB, NODE_GONE, a, slide, 1.0f);   /* the flat body glow: the shells are drawn in its place */
#endif
        M->loadedWas = loaded; set = 1;
    }
    if (set) NodesDoneQ((uintptr_t)unit);
}
/* 0.1.67: how loud a teammate's gun is here: metres between his Helldiver's body and yours */
static int BodyAt(HfMod* mod, uint32_t avatar, float at[3])
{
    HfFn_UnitNodeWorldPosition wp = hf_fn_UnitNodeWorldPosition(mod); const uint8_t* d = avatar && g_ndDesc ? g_ndDesc(avatar) : NULL; uint32_t e = 0, ref = 0;
    if (wp == NULL || d == NULL || !Rd(mod, (uintptr_t)d + 0x8u, &e, 4) || e != avatar || !Rd(mod, (uintptr_t)d + 0xCu, &ref, 4) || ref == 0 || ref == 0xFFFFFFFFu || g_ndUnitOf(ref) == NULL) return 0;
    const float* p = wp(ref, 0);
    if (p == NULL || !isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2])) return 0;
    memcpy(at, p, 12); return 1;
}
static float MateGain(HfMod* mod, int i)
{
    float me[3], he[3];
    if (!NodesReady(mod) || !BodyAt(mod, AvatarOfPeer(mod, LocalPeer(mod)), me) || !BodyAt(mod, AvatarOfPeer(mod, g_mates[i].peer), he)) return IMP_MATE_GAIN_LOST;
    float x = he[0] - me[0], y = he[1] - me[1], z = he[2] - me[2];
    return ImpFarGain(sqrtf(x * x + y * y + z * z));
}
/* 0.1.67 (play 12-27: "impaler release sounds bugged for clients when i as the host shoot"): the teammates' guns are heard. Runs every tick,
 * whatever else is ready, alone too: a hold that is heard must always be able to end. */
static void MatesSound(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod); ULONGLONG now = GetTickCount64(); static int lines;
    for (int i = 1; i < CAB_SLOTS; i++)
    {
        ImpMate* M = &g_mates[i]; MateSndSlot(mod, i);
        if (M->peer == 0) continue;
        int on = g_role != HF_SESSION_SOLO && M->heard != 0;
        ImpMateDo o = ImpMateSndStep(&g_mateSnd[i].s, on ? M->said.flags : 0, on ? M->said.held : 0, on ? now - M->heard : 0, on && M->gunRef != 0, now, dt, IMP_OVERLOAD_BEEP_S);
        uint32_t say = g_mateSnd[i].say; g_mateSnd[i].say = 0;
        if (!on || now - g_mateSnd[i].sayAt > 1000u) say = 0;                                    /* it came while nothing ran here */
        if (o.stop) ImpSoundOf(hf, mod, o.stop == IMP_HOLD_OVERLOAD ? IMP_SND_OVERLOAD : IMP_SND_CHARGE, 0.0f, 1, i, 0.0f);
        if (o.stop == IMP_HOLD_OVERLOAD) ImpSoundOf(hf, mod, IMP_SND_WARNING, 0.0f, 1, i, 0.0f);
        if (!o.start && !o.beep && !say) continue;
        float g = MateGain(mod, i);
        if (o.start) ImpSoundOf(hf, mod, o.start == IMP_HOLD_OVERLOAD ? IMP_SND_OVERLOAD : IMP_SND_CHARGE, g, 0, i, o.at);
        if (o.beep) ImpSoundOf(hf, mod, IMP_SND_WARNING, g, 0, i, 0.0f);
        if (say & (1u << IMP_SAY_FIRE)) ImpSoundOf(hf, mod, IMP_SND_FIRE, g, 0, i, 0.0f);
        if (say & (1u << IMP_SAY_FIRE_MAX)) ImpSoundOf(hf, mod, IMP_SND_FIRE_MAX, g, 0, i, 0.0f);
        if (say & (1u << IMP_SAY_RELOAD)) ImpSoundOf(hf, mod, IMP_SND_RELOAD, g, 0, i, 0.0f);
        if ((o.start || say) && lines < 60) { lines++; hf->log(mod, "co-op sound: seat %d:%s%s%s%s, %.0f%% loud", i, o.start == IMP_HOLD_CHARGE ? " his charge" : o.start ? " his overload" : "",
            say & (1u << IMP_SAY_FIRE) ? " his shot" : "", say & (1u << IMP_SAY_FIRE_MAX) ? " his full shot" : "", say & (1u << IMP_SAY_RELOAD) ? " his reload" : "", 100.0 * (double)g); }
    }
}
static void MatesShow(HfMod* mod, float dt)
{
    if (!IMP_CHARGE_SHOW || g_role == HF_SESSION_SOLO || !NodesReady(mod)) return;
    ULONGLONG now = GetTickCount64();
    for (int i = 1; i < CAB_SLOTS; i++)
    {
        ImpMate* M = &g_mates[i]; uint32_t gref = M->gunRef, pref = (uint32_t)g_cs[i].packRef;
        if (M->peer == 0 || M->heard == 0) continue;
        float tt = ImpMateHeld(M->said.flags, M->said.held, now - M->heard, IMP_CHARGE_LIMIT_S); int loaded = (M->said.flags & IMP_F_LOADED) != 0;
        if (gref != M->gunWas)
        {
            if (M->gunWas != 0) { memset(&M->look, 0, sizeof M->look); MateGun(mod, M, M->gunWas, 0.0f, M->loadedWas, 1); }   /* the gun he let go of: at rest */
            M->gunWas = gref; M->gunRefresh = 9.0f;
        }
        ImpMateStep(&M->look, gref ? tt : 0.0f, loaded, dt, IMP_CHARGE_FULL_S, IMP_CHARGE_OVER_S, IMP_HEAT_COOL, IMP_GAUGE_DRAIN_S);
        M->gunRefresh += dt; M->packRefresh += dt;
        if (gref != 0) { int all = M->gunRefresh > 1.0f; if (all) M->gunRefresh = 0.0f; MateGun(mod, M, gref, tt, loaded, all); }
        if (pref != M->packWas)
        {
            void* old = M->redWas && M->packWas ? g_ndUnitOf(M->packWas) : NULL;
            if (old != NULL) { RedCell(M->packWas, 0); NodesDoneQ((uintptr_t)old); }   /* 0.1.68: the pack he took off stops warning */
            M->packWas = pref; M->packRefresh = 9.0f; M->redWas = 0;
        }
        if (pref == 0) continue;
        void* pu = g_ndUnitOf(pref);
        if (pu == NULL) continue;
        int all = M->packRefresh > 1.0f, danger = tt >= IMP_CHARGE_OVER_S, set = 0; float bar = M->look.gauge + (danger ? 2.0f : 0.0f);   /* past 2: the OVERHEAT screen is on */
        if (all) M->packRefresh = 0.0f;
        if (IMP_GAUGE && (all || fabsf(bar - M->packGauge) > 0.01f)) { GaugeSet(mod, pref, M->look.gauge * IMP_GAUGE_SCALE, danger ? 1.0f : 0.0f, "a teammate's pack"); M->packGauge = bar; }
        if (IMP_RODS_LEAVE && M->said.rods != IMP_RODS_UNKNOWN && (all || (int)M->said.rods != M->rodsWas))
        {
            for (int j = 0; j < IMP_ROD_NODES; j++) { float pose[16]; memcpy(pose, kRodPose[j], sizeof pose); pose[12] = pose[13] = pose[14] = (int)M->said.rods > j ? 1.0f : NODE_GONE; SetPoseQ(pref, IMP_ROD_NODE0 + j, pose); }
            if (IMP_GAUGE) for (int j = 0; j < IMP_CELL_NODES; j++) { float pose[16]; memcpy(pose, kCellPose[j], sizeof pose); pose[12] = pose[13] = pose[14] = NODE_GONE; SetPoseQ(pref, IMP_CELL_NODE0 + j, pose); }
            M->rodsWas = M->said.rods; set = 1;
        }
        {   /* 0.1.68: OVERLOAD picked: his bar blinks red; fire held: solid red. No word of him for a while: off */
            ULONGLONG age = now - M->heard; int pick = gref != 0 && (M->said.flags & IMP_F_PICKED) && age < 5000u;
            int red = ImpOverRed(pick, gref != 0 && (M->said.flags & IMP_F_OVERLOAD) && age <= 1500u, M->redT, IMP_OVER_BLINK_S);
            M->redT = pick ? fmodf(M->redT + dt, IMP_OVER_BLINK_S) : 0.0f;
            if (IMP_GAUGE && IMP_RODS_LEAVE && (all || red != M->redWas)) { RedCell(pref, red); M->redWas = red; set = 1; }
        }
        if (IMP_PACK_VANISH && pref == g_blownRef)
        {
            static const float none[16] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, NODE_GONE, NODE_GONE, NODE_GONE, 0.0f};
            SetPoseQ(pref, IMP_PACK_HIDE_NODE, none); set = 1;
        }
        if (set) NodesDoneQ((uintptr_t)pu);
    }
}

/* 0.1.17 HUD TEST (user: "x1/1 still shows, please fix"; the Maxigun has no magazine record, so nothing to copy, and the
 * weapon panel is drawn by the engine's own GUI: no script to read). IMP_HUD_TEST_KEY cycles four ways of keeping the one
 * spare magazine, beeping 1..4 times; the user reports which one hides the "x1/1":
 *   1 as 0.1.16 (record max 1, spare 1 while the pack holds rods)   2 record max 0
 *   3 spare 1 only while the gun is empty (0 while loaded)           4 both */
static int g_hudVar;
static DWORD WINAPI HudBeeps(LPVOID n) { for (INT_PTR i = 0; i < (INT_PTR)n; i++) { Beep(880, 90); Sleep(110); } return 0; }
static void HudTestKey(HfMod* mod)
{
    static int was;
    if (!IMP_HUD_TEST || !IMP_HUD_ONE) return;
    DWORD id = 0; GetWindowThreadProcessId(GetForegroundWindow(), &id);
    int down = id == GetCurrentProcessId() && (GetAsyncKeyState(IMP_HUD_TEST_KEY) & 0x8000) != 0;
    if (down && !was)
    {
        g_hudVar = (g_hudVar + 1) % 4;
        HfWeaponMagazine* mag = g_weapon ? hf_record(mod, g_weapon, HfWeaponMagazine) : NULL;
        if (mag != NULL) mag->max_magazines = (g_hudVar & 1) ? 0 : 1;
        HF_API(mod)->log(mod, "HUD TEST %d: record max magazines %d, spare %s (record %s)", g_hudVar + 1, (g_hudVar & 1) ? 0 : 1,
            (g_hudVar & 2) ? "1 only while the gun is empty" : "1 while the pack holds rods", mag != NULL ? "written" : "NOT found");
        HANDLE t = CreateThread(NULL, 0, HudBeeps, (LPVOID)(INT_PTR)(g_hudVar + 1), 0, NULL);   /* off the game thread: Beep blocks */
        if (t) CloseHandle(t);
    }
    was = down;
}

/* ---- 0.1.22 (user: "i want proper names for the firing modes"): the reload menu's two rounds get text of their own.
 * The SDK has no text call for a projectile row, so this does what HellForge's registry does for titles (registry.c
 * HookText): the engine API's text slot (game.dll+0x3326308 -> +0x10 -> +1000) answers our ids and passes every other id
 * on. It goes in only AFTER HellForge's own detour (the slot no longer points into helldivers2.exe): HellForge refuses to
 * hook a slot that is not the exe's, so hooking first would hide every mod's text, stratagem names too. */
#define IMP_TXT_N 6
static uint32_t g_txtId[IMP_TXT_N];
static const char* const g_txtText[IMP_TXT_N] = {IMP_TXT_DART_NAME, IMP_TXT_DART_DESC, IMP_TXT_DART_LABEL, IMP_TXT_OVER_NAME, IMP_TXT_OVER_DESC, IMP_TXT_OVER_LABEL};
typedef const char* (*ImpTextFn)(uint32_t id, void* a, void* b, void* c);
static ImpTextFn g_txtNext;
static const char* ImpTextDetour(uint32_t id, void* a, void* b, void* c)
{
    for (int i = 0; id != 0 && i < IMP_TXT_N; i++) if (g_txtId[i] == id) return g_txtText[i];
    return g_txtNext != NULL ? g_txtNext(id, a, b, c) : "";
}
static void ImpTextIds(const HfApi* hf)
{
    static const char* const keys[IMP_TXT_N] = {"cookie/impaler/text/dart_name", "cookie/impaler/text/dart_desc", "cookie/impaler/text/dart_label",
        "cookie/impaler/text/over_name", "cookie/impaler/text/over_desc", "cookie/impaler/text/over_label"};
    for (int i = 0; i < IMP_TXT_N; i++) { g_txtId[i] = (uint32_t)(hf->resource_hash(keys[i]) >> 32); if (g_txtId[i] == 0) g_txtId[i] = 0x1D0u + (uint32_t)i; }
}
static void ImpTextTick(HfMod* mod, float dt)
{
    static int done, lines; static float wait; static ULONGLONG since;
    if (done || !IMP_OWN_AMMO_TEXT || g_txtId[0] == 0 || (wait -= dt) > 0.0f) return;
    wait = 1.0f;
    const HfApi* hf = HF_API(mod);
    if (since == 0) since = GetTickCount64();
    uintptr_t game = hf->module_base != NULL ? hf->module_base("game.dll", NULL) : 0;
    uint64_t api = 0, table = 0, current = 0;
    if (!game || !Rd(mod, game + 0x3326308u, &api, 8) || api < 0x10000 || !Rd(mod, (uintptr_t)api + 0x10u, &table, 8) || table < 0x10000 ||
        !Rd(mod, (uintptr_t)table + 1000u, &current, 8) || current == 0) return;
    if (current == (uint64_t)(uintptr_t)ImpTextDetour) { done = 1; return; }
    uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if (current >= exe && current < exe + nt->OptionalHeader.SizeOfImage)
    {
        /* HellForge's own text detour is not in yet: wait for it (after 60 s, say so once and keep waiting) */
        if (GetTickCount64() - since > 60000u && lines++ == 0) hf->log(mod, "ammo text: HellForge's text hook is not in after 60 s; the reload menu shows no names for our rounds yet");
        return;
    }
    g_txtNext = (ImpTextFn)(uintptr_t)current;
    void* detour = (void*)ImpTextDetour;
    if (hf->write((uintptr_t)table + 1000u, &detour, 8) != 0) { if (lines++ < 3) hf->log(mod, "ammo text: the text slot could not be written; retrying"); return; }
    done = 1;
    hf->log(mod, "ammo text: our round names are served ('%s' / '%s'), chained after the text hook already there (%016llx)", IMP_TXT_DART_LABEL, IMP_TXT_OVER_LABEL, (unsigned long long)current);
}
static void PackTick(HfMod* mod, float dt, void* user)
{
    const HfApi* hf = HF_API(mod);
    static float wait;
    (void)user;
    uint32_t gun = (uint32_t)g_heldGun, avatar = (uint32_t)g_heldAvatar;
    ImpTextTick(mod, dt);   /* 0.1.22 */
    if (IMP_CABLE && IMP_CABLE_GATE && IMP_PLUG_ON_R) KeyTick(mod);   /* 0.1.65 */
    HudTestKey(mod);   /* 0.1.17 */
    HandTestKey(mod);   /* 0.1.24 */
    GaugeTestKey(mod);  /* 0.1.30 */
    SoakTestKey(mod); StickTestKey(mod); StickPhotoTick(mod);   /* 0.1.36 */
    GroundIconTick(mod, dt);   /* 0.1.7 */
    GunFx(mod, gun, dt);
    TrailTick(mod);   /* 0.1.49 */
    SurfTick(mod);   /* 0.1.59 */
    SpearTick(mod);   /* 0.1.50 */
    RodTick(mod);
    CableTick(mod, gun, dt);   /* 0.1.14 */
    MatesSound(mod, dt);       /* 0.1.67 */
    MatesShow(mod, dt);        /* 0.1.63 */
    ReachTick(mod);            /* 0.1.32 */
    {   /* 0.1.32 review: a unit lookup that misses for a tick (ref 0) is not a change; 3 ticks of another gun / pack are */
        static int odd;
        uint32_t cg = (uint32_t)g_cs[0].gunRef, cp = (uint32_t)g_cs[0].packRef;
        int other = g_reachStart != 0 && ((cg != 0 && cg != (uint32_t)g_reachGun) || (cp != 0 && cp != (uint32_t)g_reachPack));
        odd = other ? odd + 1 : 0;
        if (odd >= 3) { ReachStop(mod, "another gun or pack"); odd = 0; }
    }
    {
        static float boomWait; static int boomLines, boomById, boomSounded; static uint32_t lastGun, lastAvatar;
        static uint32_t wrPack, wrGun, wrAvatar; static float wrT; static int wrLines; static ULONGLONG wrAt;   /* 0.1.51: what blew, to be taken out of the game (0.1.57: by the overcharge too) */
        static uint32_t hidPack, hidUnit, hidAvatar; static float hidOff; static int hidMiss, hidLines; static ULONGLONG hidAt;          /* 0.1.57: the pack that blew, not drawn */
        if (gun != 0) lastGun = gun;
        if (avatar != 0) lastAvatar = avatar;
        if (InterlockedExchange(&g_boomSeen, 0))
        {
            /* ours when it names our gun or us; with no names, decided by distance from the pack below */
            boomById = (g_boomSrc != 0 && g_boomSrc == lastGun) || (g_boomOwner != 0 && g_boomOwner == lastAvatar);
            boomWait = g_role == HF_SESSION_JOINER ? 6.0f : 4.0f; boomSounded = 0;
            if (boomLines++ < 10) hf->log(mod, "overcharge: blast %u seen at %.2f %.2f %.2f, source %08x owner %08x (our gun %08x, us %08x): %s", g_boom,
                (double)g_boomPos[0], (double)g_boomPos[1], (double)g_boomPos[2], g_boomSrc, g_boomOwner, lastGun, lastAvatar,
                boomById ? "ours" : "not named as ours: checked by distance");
            if (boomById && IMP_OWN_SOUNDS) { ImpSound(hf, mod, IMP_SND_BLAST, 1.0f, 0); boomSounded = 1; }
        }
        /* 0.1.63: the pack that goes up. Joined, the host's blast can kill you (the pack drops) before his "it blew" is heard here: then it
         * is still the one he was asked about */
        static uint32_t askPack; static float overWait;
        if (g_wornPack != 0 && g_ask.state == IMP_ASK_IDLE) askPack = g_wornPack;
        const uint32_t upPack = g_ask.state != IMP_ASK_IDLE ? askPack : g_wornPack;
        {
            /* 0.1.17 OVERLOAD: the hold in the overload mode is complete: the worn pack goes up with the Ultimatum's blast (its rods with it) */
            static int overLines;
            const float askS = 0.001f * (float)IMP_ASK_GIVE_UP_MS + 1.0f;   /* 0.1.63: joined, the host is asked and answers */
            if (InterlockedExchange(&g_overloadGo, 0)) overWait = g_role == HF_SESSION_JOINER ? askS : 2.0f;
            if (InterlockedExchange(&g_limitShot, 0) && IMP_PACK_BLOWS && wrPack == 0 && boomWait <= 0.0f)
            {
                overWait = g_role == HF_SESSION_JOINER ? askS : 2.0f;
                if (overLines++ < 10) hf->log(mod, "overcharge: the game fired at the hold limit instead of blowing up: the pack and the gun blow all the same");
            }
            if (overWait > 0.0f && (overWait -= dt) > 0.0f && upPack != 0 && NodesReady(mod))
            {
                uintptr_t pu = 0; uint32_t pref = OurUnit(mod, upPack, 0, &pu);
                HfFn_UnitNodeWorldPosition wp = hf_fn_UnitNodeWorldPosition(mod);
                const float* at = pref && wp != NULL ? wp(pref, 14) : NULL;
                if (at != NULL)
                {
                    float pos[3] = {at[0], at[1], at[2]};
                    int r = PackBlast(mod, upPack, pos, 1);
                    if (r == 0 && g_role != HF_SESSION_SOLO)
                    {
                        /* 0.1.63 (play 12-26: "Overload doesnt explode , just eats the backpack in multiplayer"): no blast, nothing taken */
                        overWait = 0.0f;
                        if (overLines++ < 10) hf->log(mod, "overload: NO blast (refused or no answer): the pack and the gun stay");
                    }
                    else if (r != (int)HF_ACT_WAITING)
                    {
                        g_overTook = 0;
                        overWait = 0.0f; InterlockedExchange(&g_packBlown, (LONG)upPack);
                        if (IMP_OWN_SOUNDS) ImpSound(hf, mod, IMP_SND_BLAST, 1.0f, 0);
                        if (overLines++ < 10) hf->log(mod, "overload: the pack (unit %08x) blows, Ultimatum blast at %.2f %.2f %.2f (result %d)", pref, (double)pos[0], (double)pos[1], (double)pos[2], r);
                        /* user: "gun and backpack blow up?": the gun in the hands goes up with it (a second Ultimatum blast at the gun) */
                        uintptr_t gu = 0; uint32_t gref = lastGun ? OurUnit(mod, lastGun, 1, &gu) : 0;
                        const float* ga = gref ? wp(gref, 9) : NULL;
                        if (ga != NULL)
                        {
                            float gp[3] = {ga[0], ga[1], ga[2]};
                            int r2 = g_role == HF_SESSION_JOINER ? r : BlastHere(mod, gp, LocalPeer(mod));   /* joined: the host made both */
                            if (overLines++ < 10) hf->log(mod, "overload: the gun (unit %08x) blows too at %.2f %.2f %.2f (result %d)", gref, (double)gp[0], (double)gp[1], (double)gp[2], r2);
                        }
                        else if (overLines++ < 10) hf->log(mod, "overload: the gun's position does not read (unit %08x): the pack's blast only", gref);
                        /* review 0.1.51: only a gun that did blow (its place read) is taken; a gun that did not stays */
                        if (IMP_OVERLOAD_WRECKS) { wrPack = upPack; wrGun = ga != NULL ? lastGun : 0; wrAvatar = lastAvatar; wrT = 0.0f; wrAt = GetTickCount64(); }
                        if (IMP_PACK_VANISH) { hidPack = upPack; hidUnit = pref; hidAvatar = lastAvatar; hidOff = 0.0f; hidMiss = 0; hidAt = GetTickCount64(); }
                    }
                }
                else if (overLines++ < 10) hf->log(mod, "overload: the pack's position does not read (unit %08x); retrying", pref);
            }
            else if (overWait > 0.0f && upPack == 0) { overWait = 0.0f; if (overLines++ < 10) hf->log(mod, "overload: no pack worn: nothing to blow"); }
            if (overWait <= 0.0f && g_overTook > 0)
            {
                /* 0.1.63: it did not blow: the dart taken out for it goes back */
                HfFn_AddMagazineRounds add = hf_fn_AddMagazineRounds(mod); HfFn_MagazineRounds rounds = hf_fn_MagazineRounds(mod); void* wm = (void*)hf_global_WeaponManager(mod);
                if (add != NULL && rounds != NULL && wm != NULL && (uint32_t)g_heldGun == g_overGun && rounds(wm, g_overGun) <= 0) { g_parkAt = GetTickCount64(); add(NULL, g_overGun, 1); }
                g_overTook = 0;
            }
            /* 0.1.51 (play 12-09: "in overload, explosion happens, backpack and gun stay intact which isnt the case after they
             * explode"): the pack and the gun that blew are taken out of the game with the engine's own RemoveEntity (deferred: its
             * removal pass destroys them), each once it is no longer carried (the blast drops them; ImpWreckStep). Still carried
             * IMP_OVERLOAD_WRECK_QUIT_S after the blast (you lived through it): left alone, nothing is pulled out of your hands. */
            if (IMP_OVERLOAD_WRECKS && (wrPack != 0 || wrGun != 0))
            {
                HfFn_RemoveEntity removeEntity = hf_fn_RemoveEntity(mod); void* em = (void*)hf_global_EntityManager(mod);
                wrT += dt > 0.1f ? 0.1f : dt;
                /* review 0.1.51: this tick can stop with a wreck waiting (the mission ends); what is older than the wait and the
                 * end by the clock, with room, is forgotten, so nothing of a later mission is ever taken for it */
                if (GetTickCount64() - wrAt > (ULONGLONG)((IMP_OVERLOAD_WRECK_QUIT_S + 4.0f) * 1000.0f))
                {
                    if (wrLines++ < 20) hf->log(mod, "blast: what blew (pack %u, gun %u) was not dealt with in time (the mission ended?): forgotten, nothing is taken", wrPack, wrGun);
                    wrPack = wrGun = 0;
                }
                if ((wrPack != 0 || wrGun != 0) && (removeEntity == NULL || em == NULL))
                {
                    if (wrLines++ < 4) hf->log(mod, "blast: the gun and the pack stay as they are (HellForge's RemoveEntity %s, the entity manager %s)", removeEntity != NULL ? "found" : "NOT found", em != NULL ? "found" : "NOT found");
                    wrPack = wrGun = 0;
                }
                for (int k = 0; k < 2 && (wrPack != 0 || wrGun != 0); k++)
                {
                    uint32_t* thing = k ? &wrGun : &wrPack; uint32_t sup = 0;
                    if (*thing == 0) continue;
                    int carried = k ? (wrAvatar != 0 && ((SupportSlot(mod, wrAvatar, &sup) && sup == *thing) || GunIn(mod, wrAvatar) == *thing)) : (wrAvatar != 0 && PackOn(mod, wrAvatar) == *thing);
                    int step = ImpWreckStep(wrT, carried, IMP_OVERLOAD_WRECK_WAIT_S, IMP_OVERLOAD_WRECK_QUIT_S);
                    if (step == 0) continue;
                    int ours = EntityResource(mod, *thing) == (uint64_t)(k ? g_weapon : g_pack);   /* still there, and still that gun / pack */
                    if (step > 0 && ours) removeEntity(em, *thing);
                    if (wrLines++ < 20)
                        hf->log(mod, "blast: the %s that blew (entity %u) %s, %.2f s after the blast", k ? "gun" : "pack", *thing,
                            step < 0 ? "is still carried (you lived through it): left there" : ours ? "is taken out of the game (RemoveEntity)" : "is no longer there: nothing to take out", (double)wrT);
                    if (step > 0 && !k && hidPack == *thing) hidPack = 0;   /* 0.1.57: gone already: not hidden, not taken twice */
                    if (step > 0 && ours && !k && g_wornPack == *thing) g_wornPack = 0;   /* it is no pack on a back any more */
                    *thing = 0;
                }
            }
        }
        /* 0.1.57 the pack that blew is not drawn: the node all its parts hang under is shrunk to a point (written every tick, kept by
         * the render step). Still on your back after the wreck wait (you lived): it stays so until it comes off, then it is taken out
         * of the game. It is that very unit or nothing: another unit under the entity's number is never touched. */
        if (hidPack != 0 && ((avatar != 0 && avatar != hidAvatar) || GetTickCount64() - hidAt > 3000u)) hidPack = 0;   /* a new body, or no ticks for a while (menu, loading): numbers are used again */
        if (hidPack != 0)
        {
            hidAt = GetTickCount64();
            uintptr_t hu = 0; uint32_t r = NodesReady(mod) ? OurUnit(mod, hidPack, 0, &hu) : 0;
            if (r != hidUnit) { if (++hidMiss > 60) hidPack = 0; }
            else
            {
                static const float none[16] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, NODE_GONE, NODE_GONE, NODE_GONE, 0.0f};
                hidMiss = 0; SetPoseQ(r, IMP_PACK_HIDE_NODE, none);
                if (wrPack == 0 && ImpOffBack(&hidOff, hidAvatar != 0 && PackOn(mod, hidAvatar) == hidPack, dt, IMP_PACK_VANISH_OFF_S))
                {
                    HfFn_RemoveEntity removeEntity = hf_fn_RemoveEntity(mod); void* em = (void*)hf_global_EntityManager(mod);
                    int take = IMP_OVERLOAD_WRECKS && removeEntity != NULL && em != NULL && EntityResource(mod, hidPack) == (uint64_t)g_pack;
                    if (take) removeEntity(em, hidPack);
                    if (hidLines++ < 10) hf->log(mod, "blast: the burnt-out pack (entity %u) came off your back: %s", hidPack, take ? "taken out of the game" : "left (not drawn)");
                    if (g_wornPack == hidPack) g_wornPack = 0;
                    hidPack = 0;
                }
            }
        }
        if (!(overWait > 0.0f) && !(boomWait > 0.0f)) g_ask.state = IMP_ASK_IDLE;   /* nothing waits for an answer */
        if (!IMP_PACK_BLOWS || (g_wornPack != 0 && ((uint32_t)g_wornPack == hidPack || (uint32_t)g_wornPack == wrPack))) boomWait = 0.0f;   /* 0.1.57: this pack blew already (the game's blast came late) */
        if (boomWait > 0.0f && (boomWait -= dt) > 0.0f && upPack != 0 && NodesReady(mod))
        {
            uintptr_t pu = 0; uint32_t pref = OurUnit(mod, upPack, 0, &pu);
            HfFn_UnitNodeWorldPosition wp = hf_fn_UnitNodeWorldPosition(mod);
            const float* at = pref && wp != NULL ? wp(pref, 14) : NULL;
            if (at != NULL && !boomById && g_ask.state == IMP_ASK_IDLE)   /* 0.1.63: once the host is asked, it is ours */
            {
                float dx = at[0] - g_boomPos[0], dy = at[1] - g_boomPos[1], dz = at[2] - g_boomPos[2], d = sqrtf(dx * dx + dy * dy + dz * dz);
                float reach = (g_boomSrc != 0 || g_boomOwner != 0) ? 1.5f : 3.0f;   /* named as someone else's: only right at our pack */
                if (d > reach)
                {
                    boomWait = 0.0f;
                    if (boomLines++ < 10) hf->log(mod, "overcharge: that blast was %.1f m from our pack: not ours, the pack stays", (double)d);
                    at = NULL;
                }
                else if (!boomSounded && IMP_OWN_SOUNDS) { ImpSound(hf, mod, IMP_SND_BLAST, 1.0f, 0); boomSounded = 1; }
            }
            if (at != NULL)
            {
                float pos[3] = {at[0], at[1], at[2]};
                int r = PackBlast(mod, upPack, pos, 0);
                if (r == 0 && g_role != HF_SESSION_SOLO)
                {
                    boomWait = 0.0f;   /* 0.1.63: as in overload */
                    if (boomLines++ < 10) hf->log(mod, "overcharge: NO blast of the pack (refused or no answer): it stays");
                }
                else if (r != (int)HF_ACT_WAITING)
                {
                    boomWait = 0.0f; InterlockedExchange(&g_packBlown, (LONG)upPack);
                    if (boomLines++ < 10) hf->log(mod, "overcharge: the pack (unit %08x) blows too, Ultimatum blast at %.2f %.2f %.2f (result %d); its rods are gone", pref, (double)pos[0], (double)pos[1], (double)pos[2], r);
                    /* 0.1.57 (play 12-12: "backpack doesnt explode properly"): as after OVERLOAD, the pack and the gun that blew go; the
                     * gun only when the blast named our gun or us */
                    if (IMP_OVERLOAD_WRECKS) { wrPack = upPack; wrGun = boomById ? lastGun : 0; wrAvatar = lastAvatar; wrT = 0.0f; wrAt = GetTickCount64(); }
                    if (IMP_PACK_VANISH) { hidPack = upPack; hidUnit = pref; hidAvatar = lastAvatar; hidOff = 0.0f; hidMiss = 0; hidAt = GetTickCount64(); }
                }
            }
            else if (boomWait > 0.0f && boomLines++ < 10) hf->log(mod, "overcharge: the pack's position does not read (unit %08x); retrying", pref);
        }
    }
    /* 0.1.18: stowed: the cable parks. 0.1.31 (play 12-05, "cable disconnects": every grenade / stratagem throw stowed the gun and
     * pulled the plug, R again on every draw): a stow keeps the plug in (drawn again, the cable goes back by itself and the gun
     * fires at once). Only the pack coming off (checked here while stowed, below while held), another pack or another gun pull it. */
    static uint32_t plugAvatar; static float stowCheck; static int stowedSeen;
    if (avatar != 0) plugAvatar = avatar;
    /* 0.1.39: the gun dropped (no longer the inventory's support weapon) pulls the plug: picked up again, it starts unplugged.
     * Only once the slot has been seen holding the gun in hand (so a wrong guess at the record never pulls a plug) */
    static int slotKnown, slotLines, dropLines, missed; static float slotCheck;
    if (gun != 0 && !slotKnown && plugAvatar != 0 && (slotCheck -= dt) <= 0.0f)
    {
        uint32_t sup = 0; slotCheck = 1.0f;
        if (SupportSlot(mod, avatar != 0 ? avatar : plugAvatar, &sup))
        {
            if (sup == gun) { slotKnown = 1; slotCheck = 0.25f; }
            if (slotLines++ < 4) hf->log(mod, "plug: the inventory's support slot holds %u, the gun in hand is %u: %s", sup, gun, sup == gun ? "a drop can be seen" : "not the same (drops not watched yet)");
        }
    }
    if (gun == 0 && slotKnown && g_plug.gun != 0 && g_plug.state != IMP_PLUG_OUT && plugAvatar != 0 && (slotCheck -= dt) <= 0.0f)
    {
        uint32_t sup = 0; slotCheck = 0.25f;
        /* review 0.1.39: two reads in a row (0.25 s apart), so one odd read in a weapon switch never pulls the plug */
        if (!(SupportSlot(mod, plugAvatar, &sup) && sup != g_plug.gun)) missed = 0;
        else if (++missed >= 2)
        {
            missed = 0; InterlockedExchange(&g_plugBreak, 1); g_plug.state = IMP_PLUG_OUT;
            if (dropLines++ < 20) hf->log(mod, "plug: gun %u is no longer in the inventory (support slot %u: dropped): the cable is unplugged, R plugs it in again", g_plug.gun, sup);
        }
    }
    if (gun == 0)
    {
        stowedSeen = 1;
        ReachStop(mod, "the gun was put away");   /* 0.1.32 */
        InterlockedExchange(&g_plugWant, 0); InterlockedExchange(&g_plugOkGun, 0);
        InterlockedExchange(&g_plugAsk, 0);   /* 0.1.65: a press not taken yet does not wait for the next draw */
        if (IMP_NEEDS_PACK && plugAvatar != 0 && g_pack != 0 && (stowCheck -= dt) <= 0.0f)
        {
            stowCheck = 0.25f;
            /* review 0.1.59: that body's inventory not readable for 2 s (dead and gone): unplugged too */
            static int gone; int pw = PackWorn(mod, plugAvatar);
            gone = pw < 0 ? gone + 1 : 0;
            if (pw == 0 || gone >= 8) { InterlockedExchange(&g_plugBreak, 1); gone = 0; }
        }
    }
    /* 0.1.21: the R key is sampled every game tick and a press is latched, so a tap shorter than the 50 ms plug tick below is
     * not missed; the plug tick takes the latched press (stowed: dropped) */
    static int plugKeyDown, plugKeyHit;
    if (IMP_CABLE && IMP_CABLE_GATE && IMP_PLUG_ON_R && g_plugKeyFallback && gun != 0)
    {
        DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        int down = pid == GetCurrentProcessId() && (GetAsyncKeyState(IMP_PLUG_KEY) & 0x8000) != 0;
        if (down && !plugKeyDown) plugKeyHit = 1;
        plugKeyDown = down;
    }
    else { plugKeyDown = 0; plugKeyHit = 0; }
    if (!IMP_NEEDS_PACK || gun == 0 || avatar == 0 || g_pack == 0) return;
    if ((wait -= dt) > 0.0f) return;
    wait = 0.05f;
    int worn = PackWorn(mod, avatar);
    g_cabWorn = worn == 1;
    if (worn == 1 && IMP_PACK_MIRROR)
    {
        /* 0.1.4: "ammo is in the gun, not on the backpack". The rods are counted on the gun (its spare magazines); the
         * pack's own count (its deposit: the backpack's HUD bar) is written to match. Also, a few times, where the game
         * holds the pack's shell tray and shells, for the rods that are to leave the pack (0.1.5). */
        static int tick, lines; static uint32_t shown = 0xFFFFFFFFu;
        if (++tick % (IMP_HUD_ONE ? 2 : 10) == 0 && g_wornPack != 0)
        {
            uintptr_t mags = (uintptr_t)hf_global_WeaponMagazines(mod), dep = (uintptr_t)hf_global_DepositManager(mod);
            uint64_t live = 0, amounts = 0; uint32_t mi = 0, di = 0, spare = 0, have = 0;
            if (mags && dep && Map(mod, mags + 0x20u, gun, &mi) && mi < 0x10000u && Rd(mod, mags + 0x50u, &live, 8) && Rd(mod, (uintptr_t)live + (uintptr_t)mi * 12u, &spare, 4) &&
                spare <= 64u && Map(mod, dep + 0x20u, g_wornPack, &di) && di < 0x10000u && Rd(mod, dep + 0x50u, &amounts, 8) &&
                Rd(mod, (uintptr_t)amounts + (uintptr_t)di * 8u, &have, 4) && have <= 64u)
            {
                uintptr_t depAt = (uintptr_t)amounts + (uintptr_t)di * 8u, spareAt = (uintptr_t)live + (uintptr_t)mi * 12u;
                if (IMP_HUD_ONE)
                {
                    uint32_t was = have; LONG got = InterlockedExchange(&g_packRefill, 0), skipped = InterlockedExchange(&g_refillSkipped, 0);
                    if (skipped > 0 && lines++ < 60) hf->log(mod, "pack count: %d game refill(s) right after the plug / no-pack park ignored (not a supply box)", (int)skipped);
                    uint32_t blownPack = (uint32_t)InterlockedExchange(&g_packBlown, 0);
                    int blown = ImpBlownHits(blownPack, g_wornPack);   /* 0.1.31: only the pack that blew; a later pack keeps its rods */
                    if (blownPack != 0 && !blown && lines++ < 60) hf->log(mod, "pack count: pack %u blew earlier; this is pack %u: its rods are kept", blownPack, g_wornPack);
                    uint32_t want = 0;
                    have = ImpCountStep(&g_count, gun, have, spare, got > 0 ? (uint32_t)got : 0u, blown, IMP_PACK_RODS, &want);
                    if (IMP_HUD_TEST && (g_hudVar & 2) && want)
                    {
                        /* HUD test 3/4: the spare magazine only while the gun is empty (a reload still finds it) */
                        HfFn_MagazineRounds rr = hf_fn_MagazineRounds(mod); void* wm = (void*)hf_global_WeaponManager(mod);
                        if (rr != NULL && wm != NULL && rr(wm, gun) > 0 && !Reloading()) want = 0;
                    }
                    if (have != was) hf->write(depAt, &have, 4);
                    if (spare != want) hf->write(spareAt, &want, 4);
                    if ((have != was || spare != want || got > 0) && lines++ < 60)
                        hf->log(mod, "pack count: %u rod(s) in the pack (was %u, supply +%d); the gun's magazine %u -> %u", have, was, (int)got, spare, want);
                    g_count.lastSet = want; spare = have;
                }
                else
                {
                    if (have != spare) hf->write(depAt, &spare, 4);
                    if (shown != spare && lines++ < 30) hf->log(mod, "pack count: the gun has %u spare rod(s); the pack's own count %u -> %u", spare, have, spare);
                }
                shown = spare; g_myRods = spare <= IMP_PACK_RODS ? spare : IMP_PACK_RODS;
                RodsShow(mod, spare);
            }
            else if (lines++ < 6) hf->log(mod, "pack count: not readable (magazines %d, deposits %d, spare %u, pack %u)", mags != 0, dep != 0, spare, g_wornPack);
        }
        static int poses;
        if (tick % 200 == 100 && poses < 4 && g_packUnit != 0)
        {
            /* 0.1.5: UnitLocalPosition / UnitLocalRotation are not mapped in this HellForge (0.1.4's log); world positions of
             * the body (13), the harness (25) and every tray and shell node give the same answer. */
            HfFn_UnitFromHandle alive = hf_fn_UnitFromHandle(mod); HfFn_UnitNodeWorldPosition wp = hf_fn_UnitNodeWorldPosition(mod);
            if (alive != NULL && wp != NULL && alive(g_packUnit) != NULL)
            {
                poses++;
                for (int node = 12; node <= 25; node++)
                {
                    const float* p = wp(g_packUnit, node);
                    if (p != NULL) hf->log(mod, "pack pose %d: node %d world position %.4f %.4f %.4f", poses, node, (double)p[0], (double)p[1], (double)p[2]);
                }
            }
            else if (poses++ < 2) hf->log(mod, "pack pose: not readable (unit %08x)", g_packUnit);
        }
    }
    if (worn < 0)
    {
        if (g_packLines < 40 && !(g_packLines++ % 8)) hf->log(mod, "no pack: the inventory record is not readable; the gun is left as it is");
        return;
    }
    HfFn_MagazineRounds rounds = hf_fn_MagazineRounds(mod);
    HfFn_AddMagazineRounds add = hf_fn_AddMagazineRounds(mod);
    void* weapons = (void*)hf_global_WeaponManager(mod);
    if (rounds == NULL || add == NULL || weapons == NULL) return;
    int slot = -1, spare = -1;
    for (int k = 0; k < 4; k++) { if (g_parked[k].gun == gun) slot = k; else if (g_parked[k].gun == 0 && spare < 0) spare = k; }
    /* 0.1.17 (user: "need to connect the cable so the gun can fire"): with the pack on, the gun fires only once the plug has had its
     * time to travel from the pack's port into the gun's socket (CAB_OUT_S after the gun came into the hands); until then the dart
     * is held back like without the pack (the HUD stays as it is). Timed, not read from the drawn plug, so a plug left parked by
     * the reach guard (first-person gun far from the pack?) never locks the gun. */
    int plugged = 1;
    if (IMP_CABLE && IMP_CABLE_GATE && worn == 1)
    {
        /* 0.1.18: state 0 unplugged (drawn: waits for R), 1 plugging in (the plug's CAB_OUT_S travel), 2 plugged (fires, reloads).
         * Drawn again, or the pack off, it starts unplugged. IMP_PLUG_ON_R 0: plugs in by itself on drawing (0.1.17). */
        static int plugLines;
        ULONGLONG now = GetTickCount64();
        int key = plugKeyHit; plugKeyHit = 0;   /* one tick of "down" per press (ImpPlugStep starts on its rising edge) */
        int brk = InterlockedExchange(&g_plugBreak, 0) != 0, ask = InterlockedExchange(&g_plugAsk, 0) != 0;
        /* 0.1.24: the drawn plug says when it sits in the socket (the hand carries it: no fixed time); IMP_HAND_MAX_S + a margin
         * is the most the travel may take, so a plug that never arrives still lets the gun fire */
        int seated = InterlockedExchange(&g_handSeated, 0) != 0;
        uint64_t travelMs = IMP_HAND_PLUG ? (uint64_t)((IMP_HAND_GRAB_S + IMP_HAND_MAX_S + CAB_OUT_S + 0.3f) * 1000.0f) :
                            IMP_REACH ? (uint64_t)((IMP_REACH_T_IN + IMP_REACH_SLIDE_IN + CAB_OUT_S + 0.5f) * 1000.0f) : (uint64_t)(CAB_OUT_S * 1000.0f);   /* 0.1.32: the reach seats it (or the flight, if it cannot run) */
        int ev = ImpPlugStep(&g_plug, gun, g_wornPack, brk, now, key, ask, IMP_PLUG_ON_R, travelMs, seated);   /* 0.1.31: + the pack */
        if (stowedSeen && !(ev & IMP_PLUG_EV_RESET) && plugLines++ < 40)
            hf->log(mod, "plug: gun %u drawn again with pack %u: %s (0.1.31: a stow keeps the plug)", gun, g_wornPack, g_plug.state == IMP_PLUG_IN ? "still plugged in, fires at once" : g_plug.state == IMP_PLUG_GOING ? "still plugging in" : "still unplugged (R plugs it in)");
        stowedSeen = 0;
        if (ev & IMP_PLUG_EV_RESET)
        {
            InterlockedExchange(&g_handGo, 0); InterlockedExchange(&g_handSeated, 0);
            ReachStop(mod, "the gun was drawn again or the pack changed");   /* 0.1.32 */
            g_plugRefused = 0;
            if (plugLines++ < 20) hf->log(mod, IMP_PLUG_ON_R ? "plug: gun %u in hand with the pack on: unplugged, R (or the reload action) plugs it in" : "plug: gun %u in hand with the pack on: plugging in", gun);
        }
        if ((ev & IMP_PLUG_EV_START) && plugLines++ < 40) hf->log(mod, "plug: %s with gun %u in hand: plugging in", ask ? "the reload action" : "the R key", gun);
        if ((ev & IMP_PLUG_EV_START) && IMP_REACH)
        {
            /* 0.1.32: your right hand goes back for the plug (the clip); it cannot run: the plug flies over as before */
            uintptr_t ru = 0; uint32_t rp = g_wornPack ? OurUnit(mod, g_wornPack, 0, &ru) : 0, rg = rp ? OurUnit(mod, gun, 1, &ru) : 0;
            if (!ReachBegin(mod, avatar, rg, rp) && g_reachLines++ < 30) hf->log(mod, "reach: not played (%s): the plug flies over by itself",
                g_reachHooks <= 0 ? "the engine's solve is not hooked" : rp == 0 || rg == 0 ? "our pack or gun unit not found" : "see above");
        }
        if ((ev & IMP_PLUG_EV_START) && IMP_HAND_PLUG)
        {
            /* 0.1.24 (user picked "Helldiver's hand does it"): a backpack weapon's reach-back reload animation on your Helldiver;
             * CabDraw puts the plug in the hand that comes to the port and carries it to the socket. No hands: it flies over. */
            static LONG run; static int handLines;
            int r = HandResolve(mod, avatar) ? HandFire(mod, (uint32_t)g_handRef, kHandAnims[g_handAnim].name) : -2;
            if (handLines++ < 30) hf->log(mod, "hand: %s %s", kHandAnims[g_handAnim].label,
                r == 1 ? "playing: the plug waits for a hand" : r == 0 ? "is no event on your Helldiver: the plug waits for a hand anyway" :
                r == -1 ? "not fired (the engine's event calls do not read): the plug waits for a hand anyway" : "not fired (your hands are not found): the plug flies over");
            if (r != -2) { if (++run == 0) run = 1; InterlockedExchange(&g_handGo, run); } else InterlockedExchange(&g_handGo, 0);
        }
        if ((ev & IMP_PLUG_EV_IN) && plugLines++ < 40) hf->log(mod, "plug: gun %u plugged in: it fires and reloads", gun);
        plugged = g_plug.state == IMP_PLUG_IN;
        InterlockedExchange(&g_plugWant, g_plug.state >= IMP_PLUG_GOING);
        InterlockedExchange(&g_plugOkGun, plugged ? (LONG)gun : 0);
    }
    else { InterlockedExchange(&g_plugWant, 1); InterlockedExchange(&g_plugOkGun, (LONG)gun); InterlockedExchange(&g_plugBreak, 1); plugKeyHit = 0; ReachStop(mod, "no pack on"); }
    if (!worn || !plugged)
    {
        if (IMP_HUD_ONE && !worn)
        {
            ImpCountForget(&g_count);   /* 0.1.21: the zero we write here is not a reload (a pack off / on cost the pack a rod) */
            /* the HUD's magazine goes red: no pack, no magazine (the rods stay counted in the pack) */
            uintptr_t mags = (uintptr_t)hf_global_WeaponMagazines(mod); uint64_t live = 0; uint32_t mi = 0, sp = 0, zero = 0;
            if (mags && Map(mod, mags + 0x20u, gun, &mi) && mi < 0x10000u && Rd(mod, mags + 0x50u, &live, 8) && Rd(mod, (uintptr_t)live + (uintptr_t)mi * 12u, &sp, 4) && sp != 0 && sp <= 64u)
            {
                hf->write((uintptr_t)live + (uintptr_t)mi * 12u, &zero, 4);
                if (g_packLines++ < 40) hf->log(mod, "no pack: the gun's magazine %u -> 0 (red on the HUD)", sp);
            }
        }
        int32_t in = rounds(weapons, gun);
        if (in <= 0 || in > 8) return;
        if (slot < 0) slot = spare >= 0 ? spare : 0;
        if (g_parked[slot].gun != gun) { g_parked[slot].gun = gun; g_parked[slot].rods = 0; }
        /* 0.1.3: adding -1 left the rod in (0.1.2's log: "taken out (now 1)" every tick, the count running away). Spend
         * it as a shot would (rounds only, nothing fires), and count only what really left. */
        static uint32_t stuck;
        if (stuck == gun) return;
        HfFn_SpendRound spend = hf_fn_SpendRound(mod);
        g_parkAt = GetTickCount64();
        add(NULL, gun, -in);
        int32_t left = rounds(weapons, gun);
        for (int k = 0; spend != NULL && left > 0 && k < 8; k++) { spend(weapons, gun); left = rounds(weapons, gun); }
        if (left < 0) left = 0;
        g_parked[slot].rods += in - left;
        if (left > 0) stuck = gun;
        if (!worn && g_packLines++ < 40) hf->log(mod, left > 0 ? "no pack: gun %u is held without the Impaler pack, but its %d rod(s) could not be taken out (%d left): it can fire them; not tried again"
            : "no pack: gun %u is held without the Impaler pack; %d rod(s) taken out (now %d), back when the pack is worn", gun, in, left);
        else if (worn && g_packLines++ < 40) hf->log(mod, "plug: not plugged in yet: gun %u's %d rod(s) held back (now %d)", gun, in, left);
    }
    else if (slot >= 0 && g_parked[slot].rods > 0)
    {
        int32_t in = rounds(weapons, gun), give = g_parked[slot].rods;
        if (in + give > 1) give = 1 - in; /* the gun holds one rod */
        if (give > 0) { g_parkAt = GetTickCount64(); add(NULL, gun, give); }
        if (g_packLines++ < 40) hf->log(mod, "no pack: the pack is on and plugged in; %d rod(s) back in gun %u (now %d)", give > 0 ? give : 0, gun, rounds(weapons, gun));
        g_parked[slot].gun = 0; g_parked[slot].rods = 0;
    }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17) return 1; /* add_explosion */

    HfDamage damage = {sizeof damage};
    damage.base = HF_DAMAGE_RS422_RAILGUN;
    damage.name = "cookie_impaler_dart_damage";
    g_damage = hf->add_damage(mod, &damage);
    if (IMP_ARC_IMPACT)
    {
        /* 0.1.33: where the dart lands, the GL-52 De-Escalator's arc blast (its own damage, radii and arc; our own type) */
        HfExplosion arc = {sizeof arc};
        arc.base = HF_EXPLOSION_GL52_DEESCALATOR_IMPACT;
        arc.name = "cookie_impaler_arc_impact";
        g_arcBoom = hf->add_explosion(mod, &arc);
        if (g_arcBoom == 0) hf->log(mod, "arc impact: the De-Escalator copy was not added (%s): the dart lands without a blast", hf->last_log(mod));
    }
    if (IMP_STUCK)
    {
        /* 0.1.43: the plain dart's hit marker (the stuck spear's "where"): a Dummy blast with no damage and a 5 cm radius */
        HfDamage none = {sizeof none};
        none.base = HF_DAMAGE_RS422_RAILGUN;
        none.name = "cookie_impaler_stuck_mark_damage";
        none.scale = 0.0001f;
        g_stuckDamage = hf->add_damage(mod, &none);
        HfExplosion mark = {sizeof mark};
        mark.base = IMP_STUCK_MARK_BASE;
        mark.name = "cookie_impaler_stuck_mark";
        mark.damage = g_stuckDamage;
        mark.inner_radius = mark.outer_radius = mark.shockwave_radius = IMP_STUCK_MARK_R;
        g_stuckBoom = g_stuckDamage != 0 ? hf->add_explosion(mod, &mark) : 0;
        if (g_stuckBoom == 0) hf->log(mod, "stuck: the marker blast was not added (%s): only full-charge hits (the arc blast) leave a stuck spear", hf->last_log(mod));
    }
    HfProjectile dart = {sizeof dart};
    dart.base = DART_BASE;
    dart.name = "cookie_impaler_dart";
    dart.damage = g_damage;
    dart.impact_explosion = g_stuckBoom;   /* 0.1.43 (0: none, as before); the full dart's copy below takes the arc blast */
    /* 0.1.18: the concept's molten spray = the dart's second effect (light and trail; row +0x70): our copy of the Eruptor's muzzle
     * flash, tinted molten orange, loaded with the gun (its archive's patch). 0: the Railgun round's own */
    dart.flight_effect = IMP_FX_MOLTEN ? hf->resource_hash("cookie/impaler/fx/molten_spray") : 0;
    g_dart = g_damage != 0 ? hf->add_projectile(mod, &dart) : 0;
    if (g_dart != 0 && g_arcBoom != 0)
    {
        /* 0.1.34: the full-charge dart = the same dart with the arc blast where it lands (charge levels 2 and 3) */
        HfProjectile full = dart;
        full.name = "cookie_impaler_dart_full";
        full.impact_explosion = g_arcBoom;
        g_dartFull = hf->add_projectile(mod, &full);
        if (g_dartFull == 0) hf->log(mod, "arc impact: the full-charge dart was not added (%s): no arc blast", hf->last_log(mod));
    }
    if (IMP_FX_MOLTEN) hf->log(mod, "fx: the dart's trail = molten spray %016llx (the Eruptor's flash, orange)", (unsigned long long)dart.flight_effect);
    else hf->log(mod, "fx: the dart's trail = the Railgun round's own (its row's flight effect is kept)");
    if (g_dart == 0)
    {
        hf->log(mod, "the dart was not added (damage %u); nothing else is", g_damage);
        return 1;
    }
    if (IMP_OVERLOAD && IMP_OVERLOAD_AMMO)
    {
        HfProjectile over = {sizeof over};
        over.base = DART_BASE;
        over.name = "cookie_impaler_overload_round";
        over.damage = g_damage;
        g_overRound = hf->add_projectile(mod, &over);
        if (g_overRound == 0) hf->log(mod, "overload: its round was not added (%s): no OVERLOAD in the reload menu", hf->last_log(mod));
    }
    if (IMP_OVERCHARGE_BOOM)
    {
        HfExplosion boom = {sizeof boom};
        boom.base = HF_EXPLOSION_GP20_ULTIMATUM_IMPACT;
        boom.name = "cookie_impaler_overcharge";
        boom.inner_radius = IMP_BOOM_INNER;
        boom.outer_radius = IMP_BOOM_OUTER;
        boom.shockwave_radius = IMP_BOOM_SHOCK;
        g_boom = hf->add_explosion(mod, &boom);
        if (g_boom == 0) hf->log(mod, "the overcharge blast was not added: an overcharge keeps the Epoch's own explosion");
    }

    g_weaponDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/impaler/weapon", .base = HF_ENTITY_PLAS45_EPOCH,
        .unit = IMP_OWN_UNITS ? "cookie/impaler/gun" : NULL, .own_all = 1, .title = "Impaler", .designation = IMP_DESIGNATION,
        .description = kDescription};
    g_weapon = hf->register_entity(mod, &g_weaponDef);
    if (g_weapon != 0)
    {
        g_packDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/impaler/backpack", .base = HF_ENTITY_RECOILLESS_RIFLE_BACKPACK,
            .unit = IMP_OWN_UNITS ? "cookie/impaler/pack" : NULL, .own_all = 1, .title = "Impaler Power Pack", .designation = IMP_DESIGNATION,
            .description = kDescription};
        g_pack = hf->register_entity(mod, &g_packDef);
        if (g_pack == 0) hf->log(mod, "the power pack was not registered: the hellpod brings the Recoilless Rifle's backpack");
        g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/impaler/rack", .base = RR_RACK, .own_all = 1, .title = "Impaler",
            .designation = IMP_DESIGNATION, .description = kDescription};
        g_rack = hf->register_entity(mod, &g_rackDef);
    }
    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (section == 0) hf->log(mod, "the \"%s\" heading was refused: the Impaler stays under the support weapons", NEW_HEADING_TITLE);
    if (g_rack != 0)
    {
        g_payload[0] = g_rack;
        g_payload[1] = SUPPORT_HELLPOD;
        HfStratagem s = {sizeof s};
        s.base = HF_STRATAGEM_PLAS45_EPOCH;
        s.name = "cookie/impaler/stratagem";
        s.title = IMP_TITLE;
        s.description = kDescription;
        s.code = IMP_CODE;
        s.icon = "cookie/impaler/icons/impaler"; /* images/impaler.png (hellforge-data.json; red = category colour, green = white) */
        s.cooldown = IMP_COOLDOWN;
        s.payload = g_payload;
        s.payload_count = 2;
        /* 0.1.64: a row loads two packages: its own (+0xA8) and its item's (+0xF8). They are the pack's and the gun's now; the dart's (the
         * Railgun's) is asked for by EnsureDart, which waited for that answer before too. Not HF_ITEM_GR8_RECOILLESS_RIFLE: the game's
         * console log shows it brings the launcher's package (6CA87637EAEB5923), never its backpack's. */
        s.package = RR_PACK_PACKAGE;            /* the pack's model */
        s.loads_item = HF_ITEM_PLAS45_EPOCH;    /* the gun's model and animations */
        s.selection_category = section;
        s.selection_order = 2;
        s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK | HF_TRAIT_ANTI_TANK | HF_TRAIT_CHARGE;
        g_editorEntities[0].entity = g_weapon;
        g_editorEntities[0].like = HF_ENTITY_PLAS45_EPOCH;
        g_editorEntities[1].entity = g_pack;
        g_editorEntities[1].like = HF_ENTITY_RECOILLESS_RIFLE_BACKPACK;
        s.editor_like = HF_STRATAGEM_PLAS45_EPOCH;
        s.editor_entities = g_editorEntities;
        g_stratagem = hf->add_stratagem(mod, &s);
    }
    hf->log(mod, "IMP-45 Impaler: weapon %016llx, pack %016llx, rack %016llx, stratagem type %u (0: not added), dart %u, damage %u, blast %u",
        (unsigned long long)g_weapon, (unsigned long long)g_pack, (unsigned long long)g_rack, g_stratagem, g_dart, g_damage, g_boom);
    if (g_stratagem == 0) return 1;

    int refused = hf_on_mission_start(mod, MissionStarted, NULL, 0) + hf_on_state(mod, StateChanged, NULL, 0)
        + hf_on_player_spawn(mod, PlayerSpawned, NULL, 0) + hf_on_stratagem(mod, StratagemCalled, NULL, 0)
        + hf_on_spawn(mod, EntitySpawned, NULL, 0);
    if (refused) hf->log(mod, "%d of the 5 dart re-checks could not be subscribed", refused);
    if (IMP_NEEDS_PACK)
    {
        g_packMod = mod;
        g_spawnMod = mod; g_ourOptic = IMP_OWN_OPTIC == 2 ? hf->resource_hash("cookie/impaler/optic") : 0; g_ourPackUnit = hf->resource_hash("cookie/impaler/pack");
        g_ourGunUnit = hf->resource_hash("cookie/impaler/gun");
        g_ourRod = hf->resource_hash("cookie/impaler/rod"); g_rodGone = hf->resource_hash("cookie/impaler/rod_gone");
        {
            int a = hf_hook_SpawnEntity(mod, SpawnEntityHook, &g_spawnEntity, 0), b = hf_hook_WorldSpawnUnit(mod, SpawnUnitHook, &g_spawnUnit, 0);
            hf->log(mod, "spawn hooks: SpawnEntity %d, WorldSpawnUnit %d (0 = in place); our optic unit %016llx, our pack unit %016llx", a, b,
                (unsigned long long)g_ourOptic, (unsigned long long)g_ourPackUnit);
            if (IMP_STUCK && IMP_STUCK_OWN) hf->log(mod, "stuck: the spear is a unit of its own (our rod unit %016llx, spawned when the first spear shows): %s", (unsigned long long)g_ourRod,
                b == 0 ? "on" : "NOT on (the unit spawn was not hooked: it is drawn on the pack's spare rod, as before)");
        }
        int off = hf_on_weapon(mod, HeldChanged, NULL, 0) + hf_on_game_thread(mod, PackTick, NULL);
        if (IMP_PACK_BLOWS) hf->log(mod, "overcharge: the pack blows with the gun: %s", hf_on_explosion(mod, OnExplosion, NULL, 0) == 0 ? "on" : "NOT on (the explosion event was refused)");
    if (IMP_ARC_SAFE && IMP_ARC_IMPACT) hf->log(mod, "arc safety: our arc blast spares you (%u ms, %.0f m): %s", IMP_ARC_SAFE_MS, (double)IMP_ARC_SAFE_M,
        hf_on_damage_pre(mod, OnDamagePre, NULL, 0) == 0 ? "on" : "NOT on (the damage-before event was refused)");
    if (IMP_STUCK && IMP_STUCK_RIDE) hf->log(mod, "stuck: the spear rides the enemy it hits: %s", hf_on_damage(mod, OnDamage, NULL, 0) == 0 ? "on" : "NOT on (the damage event was refused: it stays where it hit)");
        if (IMP_HUD_ONE) hf->log(mod, "supply: the pack's rods from a supply box %s", hf_hook_MagazineRefill(mod, MagRefillHook, &g_magRefill, 0) == 0 ? "on" : "NOT hooked (a supply box tops up the gun's one magazine only)");
        if (IMP_CABLE && IMP_CABLE_GATE && IMP_PLUG_ON_R)
        {
            int same = hf->size >= offsetof(HfApi, module_base) + sizeof(void*) && hf->build_id != NULL && hf->module_base != NULL && strcmp(hf->build_id(), IMP_GAME_BUILD) == 0;
            uintptr_t game = same ? hf->module_base("game.dll", NULL) : 0;
            if (game) { g_inputLo = game + X_AVATAR_INPUT; g_inputHi = g_inputLo + X_AVATAR_INPUT_SIZE; }
            int ok = hf_hook_StartReload(mod, StartReloadHook, &g_startReload, 0) == 0;
            hf->log(mod, "plug: the reload action plugs the cable in: %s%s", ok ? "on" : "NOT hooked (the R key is read instead)",
                ok && !game ? " (other game build: any reload start of an unplugged Impaler counts)" : "");
            /* 0.1.21 (0.1.20 played: "cant connect backpack to gun"): the game asks CanReload (our ReloadGate, which refuses an
             * unplugged gun) BEFORE it calls StartReload (game.dll+0xA7BFE0 -> 0xA7C870 -> StartReload), so the reload action
             * never reached the hook and nothing plugged in. The R key is now read always, beside the hook. 0.1.65: and the action
             * itself (imp_key.h), so a controller button or another key plugs in too; R stays as it was. */
            g_plugKeyFallback = 1;
            hf->log(mod, "plug: the R key (vk %02x) plugs the cable in too", (unsigned)IMP_PLUG_KEY);
        }
        if (!IMP_GAME_FEED && (hf_hook_CanReload(mod, ReloadGate, &g_canReload, 0) != 0))
            hf->log(mod, "no pack: the reload gate was not hooked: without the pack the gun can still reload its own rods (and loses them to the rule)");
        else if (!IMP_GAME_FEED) hf->log(mod, "no pack: the reload gate is asked for (it goes in once the game code is decoded)");
        hf->log(mod, "no pack, no shot: %s", off ? "OFF (the held-weapon event or the game-thread call was refused): the loaded rod fires without the pack"
                                                 : "on (held without the Impaler pack, the gun is emptied; the rod returns with the pack)");
    }
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    return 0;
}
