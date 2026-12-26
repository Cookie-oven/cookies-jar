/* PLAS-3 Cerberus (cookie.cerberus): a three-barrel plasma minigun fed from a cell pack, by stratagem. Base build 0.1.0.
 *
 *   gun     an own_all copy of the M-1000 Maxigun: its hold, its wind-up (the barrels' spin) and its ammunition drawn from
 *           the pack are the Maxigun's own. It fires our own bolt at 600 rounds a minute, no brass, and you may walk.
 *   pack    an own_all copy of the Maxigun Backpack holding 600 rounds (900 before 0.5.1); rack: a copy of the Maxigun's hellpod rack carrying
 *           both, so one hellpod brings the gun and its pack (the route of our Thresher, Optical-Arms-Fix thresher.c).
 *   bolt    a copy of the PLAS-1 Scorcher's projectile (its look, speed and impact) with a damage row and an impact blast
 *           of our own: 90 / 40 durable, heavy penetration; blast 40, medium penetration, 1.5 m.
 *   heat    the game's heat cannot sit on a Maxigun copy (no vanilla entity has WeaponHeat with the wind-up or the pack
 *           link), so the heat is this mod's own count (cerb_logic.h): 1 a shot, read off the worn pack's live count on the
 *           game thread. At 90 the gun LOCKS for 7 s: the pack's rounds are taken out, so the gun finds no ammunition
 *           (the HUD shows the pack empty), and given back when the count is cool. Below the lock it cools from 0.5 s
 *           after the last shot. Each machine does this for its own player only.
 *   modes   0.5.0 (cerb_modes.h): Fusion, White Heat, the Cerberus Barks.
 *   HUD     a heat bar under the crosshair while the gun is in your hands (HellForge's overlay screen).
 *
 *   Game-build facts used raw (build 25480438 only; the Impaler's PackWorn and pack-count mirror): the inventory record's
 *   backpack (+0x0C), the DepositManager's live counts. On another build the gun works, without heat or lock. */
#include <math.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "config.h"
#include "cerb_logic.h"
#if CERB_OWN_CABLE
#include "cerb_cable.h"          /* our own cable between pack and gun: the one gated record search */
#endif
#if CERB_OWN_ICON
#include "hd2_ground_icon.h"     /* the icon session's drop-marker and HUD-strip route (icons/shared) */
#endif

#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define MAXIGUN_RACK 0x73B63D637973C7A4ull        /* the Maxigun's hellpod rack (the Thresher's rack base) */
#define SCORCHER_BOLT 142u                        /* ProjectileSettings row of the PLAS-1 Scorcher (mappings: projectile.velocity) */
#define SCORCHER_PACKAGE 0xC51F160470B34AE3ull    /* packages/generated/loadout/plasma_rifle: the bolt's effects and the Scorcher's sound bank */
#define SCORCHER_SHOT 0x9057F42Au                 /* its firing event (bank content/audio/wep_plas1_single) */
#define OWN_SHOT_NAME "cerberus_shot"             /* our bank's per-round event (CERB_OWN_SOUND 1) */
#define OWN_TAIL_NAME "cerberus_tail"             /* ... and the release tail */
#define RAW_VISUAL_HEAT_VAR 552u                  /* ProjectileWeapon +552, u32: the material variable the visual heat is written to */
#define VISUAL_HEAT_VAR 0xC9709900u               /* the heat-gauge shader's fill (the laser guns') */
/* ProjectileWeapon +72 / +80 / +88, three u64 camera shakes (game.dll+0x6150F3..0x61518D, build 25480438): one is played
 * per shot: +88 in the holder's state 6, else +80 (on the shooter), else +72 (in the world, radii +96 / +100). 0 = none:
 * each is tested before it is played, and so is the held-fire one, +0x120 (game.dll+0x617142) */
#define RAW_SHOT_SHAKES 72u
#define RAW_BLAST_SHAKES 40u                      /* ExplosionSettings +40 pointer, +48 count: the blast's camera shakes (22 of the game's 422 rows have none) */
#define RAW_WINDUP_RATE 12u                       /* WeaponWindUp +12, f32: rate of fire x this = the barrels' turn (the Maxigun: 1/6) */

static const char kDescription[] =
    "Three barrels, 600 rounds of plasma and no patience. Steady hits set off a fusion blast. Run it hot and the "
    "bolts burn. Overheat it and it lets out a nova that spares Helldivers, then locks for 7 seconds. Will not fire "
    "without its pack.";
static const char kPackDescription[] =
    "Three plasma cells and an armoured feed cable for the PLAS-3 Cerberus, which will not fire without them. Warm to "
    "the touch. Do not touch.";

static HfRef g_weapon, g_pack, g_rack;
static uint32_t g_stratagem, g_dmgBolt, g_dmgSplash, g_splash, g_bolt;
static uint64_t g_payload[2];
static HfEditorEntity g_editorEntities[3];
static HfEntityDef g_weaponDef, g_packDef, g_rackDef;
static volatile LONG g_roundOk, g_heldGun, g_avatar;
static int g_dataIn, g_shared, g_buildOk;
#if CERB_OWN_ICON
/* the markers over the dropped gun and pack, and the gun's strip in the HUD's weapon panel (icons made by the icons session) */
static HgiSlot g_iconGun = HGI_SLOT("cookie/cerberus/icons/ground_gun", HF_ENTITY_M1000_MAXIGUN);
static HgiSlot g_iconPack = HGI_SLOT("cookie/cerberus/icons/ground_pack", HF_ENTITY_MAXIGUN_BACKPACK);
static HgiSlot g_iconHud = HGI_SLOT("cookie/cerberus/icons/hud_gun", HF_ENTITY_M1000_MAXIGUN);
#endif

/* ---- the heat count's state (game thread) and what the HUD shows (render thread) ------------------------------------- */
static CerbHeat g_heat;
static const CerbRules kRules = {CERB_HEAT_CAP, CERB_LOCK_SECONDS, CERB_COOL_PAUSE, CERB_COOL_SECONDS, CERB_PACK_ROUNDS};
static volatile LONG g_hudWhite;                           /* 0.5.0: white heat */
static volatile LONG g_hudHeat, g_hudLocked, g_hudShow;    /* heat x 1000; locked; 1 while the gun is in the hands */
static volatile LONG g_hudAt;                              /* GetTickCount of the last game update */
static int g_screen;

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
/* The backpack on the avatar's back when it is a Cerberus pack (its entity), else 0. */
static uint32_t WornPack(HfMod* mod, uint32_t avatar)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(mod);
    uint64_t records = 0, resource = 0;
    uint32_t index, pack = 0, check = 0;
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod);
    if (!inv || record == NULL || avatar == 0 || !Map(mod, inv + 0x28u, avatar, &index) || index >= 0x10000u || !Rd(mod, inv + 0x50u, &records, 8) ||
        records < 0x10000 || !Rd(mod, (uintptr_t)records + (uintptr_t)index * 0x30u + 0x0Cu, &pack, 4)) return 0;
    if (pack == 0 || pack == 0xFFFFFFFFu) return 0;
    const uint8_t* d = record(pack);
    if (d == NULL || !Rd(mod, (uintptr_t)d + 8, &check, 4) || check != pack || !Rd(mod, (uintptr_t)d, &resource, 8)) return 0;
    return resource == (uint64_t)g_pack ? pack : 0;
}
/* 1 while the entity is still one of our packs (its id may be another object's after a mission ends). */
static int OurPack(HfMod* mod, uint32_t entity)
{
    uint64_t resource = 0; uint32_t check = 0;
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod);
    const uint8_t* d = record != NULL && entity != 0 && entity != 0xFFFFFFFFu ? record(entity) : NULL;
    return d != NULL && Rd(mod, (uintptr_t)d + 8, &check, 4) && check == entity && Rd(mod, (uintptr_t)d, &resource, 8) && resource == (uint64_t)g_pack;
}
/* Where a pack's live count is (the DepositManager's amounts), or 0. */
static uintptr_t CountAt(HfMod* mod, uint32_t pack)
{
    uintptr_t dep = (uintptr_t)hf_global_DepositManager(mod);
    uint64_t amounts = 0; uint32_t di = 0;
    if (!dep || pack == 0 || !Map(mod, dep + 0x20u, pack, &di) || di >= 0x10000u || !Rd(mod, dep + 0x50u, &amounts, 8) || amounts < 0x10000) return 0;
    return (uintptr_t)amounts + (uintptr_t)di * 8u;
}
/* Rounds parked out of a pack that is no longer the worn one go back into it, if it still exists. */
static void GiveBack(HfMod* mod, const char* why)
{
    static int lines;
    uint32_t pack = 0, n = CerbLeft(&g_heat, &pack), have = 0;
    if (n == 0 || pack == 0) return;
    uintptr_t at = OurPack(mod, pack) ? CountAt(mod, pack) : 0;    /* never into an object that took over the id */
    if (at != 0 && Rd(mod, at, &have, 4) && have <= CERB_PACK_ROUNDS)
    {
        uint32_t back = have + n > CERB_PACK_ROUNDS ? CERB_PACK_ROUNDS : have + n;
        HF_API(mod)->write(at, &back, 4);
        if (lines++ < 40) HF_API(mod)->log(mod, "lock: %u round(s) given back to pack %08x (%s): it holds %u", n, pack, why, back);
    }
    else if (lines++ < 40) HF_API(mod)->log(mod, "lock: pack %08x is gone (%s); its %u parked round(s) went with it", pack, why, n);
}

#if CERB_OWN_CABLE
#include "cerb_draw.h"           /* 0.4.0: our own cable code (uses Rd, Map, WornPack above) */
#include "cerb_net.h"            /* 0.7.5: co-op, the lock told to the others */
#include "cerb_sound.h"
#include "cerb_fumes.h"          /* 0.4.0: steam from the vents while locked */
#endif
#include "cerb_sound.h"          /* 0.7.0: the overheat's build-up and explosion */
#include "cerb_modes.h"          /* 0.5.0: Fusion, White Heat, the Barks */
#if CERB_OWN_CABLE
#include "cerb_mate.h"           /* 0.8.0: a joined player's nova, dealt by the host */
#endif

/* ---- the gun fires our bolt once the Scorcher's package (the bolt's effects, its sound) is in ------------------------------ */
static int EnsureRound(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static int noted;
    if (!g_dataIn || g_shared || g_weapon == 0 || g_bolt == 0) return 0;
    HfProjectileWeapon* gun = hf_record(mod, g_weapon, HfProjectileWeapon);
    if (gun == NULL) return 0;
    int state = hf->load_package(mod, SCORCHER_PACKAGE);       /* asked for every time: held for the session once resident */
    if (OurRound(gun->projectile)) { InterlockedExchange(&g_roundOk, 1); if (state == HF_PACKAGE_RESIDENT) PutRounds(gun); return 1; }
    if (state == HF_PACKAGE_RESIDENT)
    {
        uint32_t was = gun->projectile;
        PutRounds(gun);
        InterlockedExchange(&g_roundOk, 1);
        hf->log(mod, "%s: the gun's record fired projectile %u (the Maxigun's is %u); now our bolt %u", when, was, HF_PROJECTILE_M1000_MAXIGUN, g_bolt);
        return 1;
    }
    if (noted++ < 8) hf->log(mod, "%s: the Scorcher's package is not resident yet (state %d): the gun still fires the Maxigun's round", when, state);
    return 0;
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (g_weapon == 0) return;
    g_dataIn = 1;
    InterlockedExchange(&g_roundOk, 0);
#if CERB_OWN_CABLE
    CableReload();      /* a reload: the found record is checked again; no new walk */
#endif
#if CERB_OWN_ICON
    g_iconGun.next = g_iconPack.next = g_iconHud.next = 0.0;      /* the tables are rebuilt: check again at once */
#endif
    HfProjectileWeapon* fire = hf_record(mod, g_weapon, HfProjectileWeapon);
    HfWeaponData* data = hf_record(mod, g_weapon, HfWeaponData);
    HfWeaponWindUp* wind = hf_record(mod, g_weapon, HfWeaponWindUp);
    {
        /* the copy's records must be its own (own_all): were they the stock Maxigun's, every write below would change the
         * Maxigun itself, and the Thresher with it */
        void* sFire = hf_record(mod, HF_ENTITY_M1000_MAXIGUN, HfProjectileWeapon); void* sData = hf_record(mod, HF_ENTITY_M1000_MAXIGUN, HfWeaponData);
        void* sWind = hf_record(mod, HF_ENTITY_M1000_MAXIGUN, HfWeaponWindUp);
        g_shared = fire == NULL || (void*)fire == sFire || (data != NULL && (void*)data == sData) || (wind != NULL && (void*)wind == sWind);
        if (g_shared) { hf->log(mod, "gun: no firing record of its own, or its records are the stock Maxigun's (the copy did not take): nothing is written, the Cerberus stays a plain Maxigun"); return; }
    }
    const HfProjectileWeapon* sc = hf_record(mod, HF_ENTITY_PLAS1_SCORCHER, HfProjectileWeapon);
    if (sc != NULL)
        hf->log(mod, "Scorcher: fires projectile %u (expected %u), %.0f rpm, flash %016llx, shot event %08x (expected %08x), MIDI %u, loop %08x / %08x",
            sc->projectile, SCORCHER_BOLT, (double)sc->fire_rate[1], (unsigned long long)sc->muzzle_flash, sc->fire_single_audio_event, SCORCHER_SHOT,
            sc->use_midi_event_system, sc->fire_loop_start_audio_event, sc->fire_loop_stop_audio_event);
    else hf->log(mod, "Scorcher: its firing record does not read: the flash stays the Maxigun's");
    if (sc != NULL && sc->projectile != SCORCHER_BOLT)
        hf->log(mod, "WARNING: the Scorcher fires projectile %u in this game, not %u: our bolt is a copy of row %u, which may be another weapon's round", sc->projectile, SCORCHER_BOLT, SCORCHER_BOLT);

    hf->log(mod, "gun: the Maxigun copy fired %u at %.0f / %.0f / %.0f rpm; shot event %08x, MIDI %u, loop %08x / %08x; heat %.4f a shot, most %.2f, bleed %.3f /s after %.2f s",
        fire->projectile, (double)fire->fire_rate[0], (double)fire->fire_rate[1], (double)fire->fire_rate[2], fire->fire_single_audio_event, fire->use_midi_event_system,
        fire->fire_loop_start_audio_event, fire->fire_loop_stop_audio_event, (double)fire->heat_buildup, (double)fire->maximum_heat, (double)fire->heat_bleed_speed, (double)fire->heat_bleed_delay);
    for (int k = 0; k < 3; k++) fire->fire_rate[k] = CERB_RPM;
    fire->casing_effect = 0; fire->link_effect = 0; fire->casing_audio_event = 0;      /* plasma: no brass, no belt links */
    if (sc != NULL && sc->muzzle_flash != 0) fire->muzzle_flash = sc->muzzle_flash;
    /* the shot: posted every round with MIDI off, the Maxigun's firing loop emptied (its motor is the wind-up record's
     * spin-up / spin-down), as our Thresher does */
    fire->fire_single_audio_event = CERB_OWN_SOUND ? hf_wwise_id(OWN_SHOT_NAME) : SCORCHER_SHOT;
    fire->use_midi_event_system = 0;
    fire->fire_loop_start_audio_event = 0;
    fire->fire_loop_stop_audio_event = CERB_OWN_SOUND ? hf_wwise_id(OWN_TAIL_NAME) : 0;
    /* the firing record's own visual heat (drawn on every machine by a material that reads the variable): the count's numbers */
    fire->heat_buildup = 1.0f / CERB_HEAT_CAP; fire->maximum_heat = 1.0f;
    fire->heat_bleed_speed = 1.0f / CERB_LOCK_SECONDS; fire->heat_bleed_delay = CERB_COOL_PAUSE;
    if (sizeof(HfProjectileWeapon) >= RAW_VISUAL_HEAT_VAR + 4u) { uint32_t var = VISUAL_HEAT_VAR; memcpy((uint8_t*)fire + RAW_VISUAL_HEAT_VAR, &var, 4); }
    if (CERB_STEADY && sizeof(HfProjectileWeapon) >= RAW_SHOT_SHAKES + 24u)
    {
        uint64_t s[3]; memcpy(s, (const uint8_t*)fire + RAW_SHOT_SHAKES, sizeof s);
        hf->log(mod, "steady: the camera shakes were %016llx / %016llx / %016llx a shot, %016llx in held fire; now none (muzzle shockwave %u, faint %u, stay)",
            (unsigned long long)s[0], (unsigned long long)s[1], (unsigned long long)s[2], (unsigned long long)fire->fire_loop_camera_shake, fire->shockwave_type, fire->use_faint_shockwave);
        memset((uint8_t*)fire + RAW_SHOT_SHAKES, 0, sizeof s); fire->fire_loop_camera_shake = 0;
    }
    if (data != NULL)
    {
        hf->log(mod, "steady: recoil drift %.1f / %.1f, climb %.1f / %.1f, x%.2f / x%.2f; now x%.2f; sway %.2f, fire ability %u / %u",
            (double)data->recoil_drift_horizontal, (double)data->recoil_drift_vertical, (double)data->recoil_climb_horizontal, (double)data->recoil_climb_vertical,
            (double)data->recoil_multiplier_horizontal, (double)data->recoil_multiplier_vertical, (double)CERB_RECOIL, (double)data->sway, data->fire_ability, data->fire_ability_2);
        data->recoil_multiplier_horizontal = data->recoil_multiplier_vertical = CERB_RECOIL;
        hf->log(mod, "gun: stationary while firing was %u; now %u", data->stationary_while_firing, CERB_WALK ? 0u : 1u);
        data->stationary_while_firing = CERB_WALK ? 0 : 1;
    }
    else hf->log(mod, "gun: no WeaponData record of its own: it roots you while firing, as the Maxigun");
    if (wind != NULL)
    {
        float rate; memcpy(&rate, (uint8_t*)wind + RAW_WINDUP_RATE, 4);
        if (rate > 0.16f && rate < 0.18f)       /* the Maxigun's 1/6 (six barrels) */
        {
            float want = 1.0f / (float)CERB_BARRELS; memcpy((uint8_t*)wind + RAW_WINDUP_RATE, &want, 4);
            hf->log(mod, "gun: wind-up %.2f s up, %.2f s down; the barrels' turn was %.4f of the rate of fire, now %.4f (%d barrels: %.0f turns a minute)",
                (double)wind->wind_up_seconds, (double)wind->wind_down_seconds, (double)rate, (double)want, CERB_BARRELS, (double)(CERB_RPM * want));
        }
        else hf->log(mod, "gun: the wind-up record's barrel rate reads %.4f, not the Maxigun's 0.1667: left as it is", (double)rate);
    }
    if (g_pack != 0)
    {
        HfDeposit* cells = hf_record(mod, g_pack, HfDeposit);
        const HfDeposit* stock = hf_record(mod, HF_ENTITY_MAXIGUN_BACKPACK, HfDeposit);
        if (cells != NULL && (const HfDeposit*)cells != stock)
        {
            uint32_t refill = cells->capacity != 0 ? (uint32_t)((uint64_t)cells->refill_amount * CERB_PACK_ROUNDS / cells->capacity) : CERB_PACK_ROUNDS / 2u;
            if (refill == 0 || refill > CERB_PACK_ROUNDS) refill = CERB_PACK_ROUNDS / 2u;
            hf->log(mod, "pack: the Maxigun pack holds %u (start %d, a supply box adds %u); ours %u, a supply box adds %u", cells->capacity, cells->start_amount, cells->refill_amount, CERB_PACK_ROUNDS, refill);
            cells->capacity = CERB_PACK_ROUNDS; cells->start_amount = (int32_t)CERB_PACK_ROUNDS; cells->refill_amount = refill;
        }
        else hf->log(mod, "pack: no deposit record of its own: it stays the Maxigun pack's count");
    }
    if (g_rack != 0)
    {
        HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack);
        const HfHellpodRack* stock = hf_record(mod, MAXIGUN_RACK, HfHellpodRack);
        if (rack != NULL && (const HfHellpodRack*)rack != stock)
        {
            hf->log(mod, "rack: its slots held %016llx and %016llx (the Maxigun %016llx, its pack %016llx); now our gun and our pack",
                (unsigned long long)rack->slot0_item, (unsigned long long)rack->slot1_item, (unsigned long long)HF_ENTITY_M1000_MAXIGUN, (unsigned long long)HF_ENTITY_MAXIGUN_BACKPACK);
            rack->slot0_item = g_weapon; rack->slot1_item = g_pack != 0 ? g_pack : rack->slot1_item;
        }
        else hf->log(mod, "the rack has no record of its own: it would deliver the Maxigun");
    }
    EnsureRound(mod, "entities ready");
}

static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    HfDamageInfo* bolt = (HfDamageInfo*)hf->damage_row(g_dmgBolt);
    HfDamageInfo* blast = (HfDamageInfo*)hf->damage_row(g_dmgSplash);
    const HfProjectileSettings* row = (const HfProjectileSettings*)hf->projectile_row(g_bolt);
    if (CERB_STEADY && g_splash != 0) QuietBlast(mod, g_splash, "our bolt's blast");      /* 600 a minute */
    int modes = ModesRows(mod);      /* 0.5.0: off, the one bolt has the 0.4.3 numbers */
    const int hit = modes ? CERB_FUSION_DAMAGE : CERB_BOLT_DAMAGE, hard = modes ? CERB_FUSION_DURABLE : CERB_BOLT_DURABLE, burst = modes ? CERB_FUSION_SPLASH : CERB_SPLASH_DAMAGE;
    if (bolt == NULL || blast == NULL || bolt->id != g_dmgBolt || blast->id != g_dmgSplash)
    { hf->log(mod, "rows: our damage rows do not read (bolt %p, blast %p): the bolt keeps the Scorcher's numbers", (void*)bolt, (void*)blast); return; }
    hf->log(mod, "rows: the Scorcher's bolt was %d / %d durable, penetration %u %u %u %u, demolition %u stagger %u push %u; ours %d / %d, penetration %u",
        bolt->standard_damage, bolt->durable_damage, bolt->armor_penetration[0], bolt->armor_penetration[1], bolt->armor_penetration[2], bolt->armor_penetration[3],
        bolt->demolition, bolt->stagger, bolt->push_force, hit, hard, CERB_BOLT_AP);
    bolt->standard_damage = hit; bolt->durable_damage = hard;
    for (int k = 0; k < 3; k++) bolt->armor_penetration[k] = CERB_BOLT_AP;
    int durable = blast->standard_damage > 0 ? (int)((long long)blast->durable_damage * burst / blast->standard_damage) : burst;
    hf->log(mod, "rows: the Scorcher's blast was %d / %d durable, penetration %u %u %u %u; ours %d / %d, penetration %u, %.1f m (full inside %.1f m)",
        blast->standard_damage, blast->durable_damage, blast->armor_penetration[0], blast->armor_penetration[1], blast->armor_penetration[2], blast->armor_penetration[3],
        burst, durable, CERB_SPLASH_AP, (double)CERB_SPLASH_OUTER, (double)CERB_SPLASH_INNER);
    blast->standard_damage = burst; blast->durable_damage = durable;
    for (int k = 0; k < 3; k++) blast->armor_penetration[k] = CERB_SPLASH_AP;
    if (row != NULL && row->type == g_bolt) hf->log(mod, "rows: our bolt %u, a copy of row %u: its hit blast is type %u (ours is %u)", g_bolt, SCORCHER_BOLT, row->impact_explosion, g_splash);
    else hf->log(mod, "rows: our bolt's row does not read");
}

/* ---- the heat count: every game update, for this machine's own player ---------------------------------------------------- */
static void HeatTick(HfMod* mod, float dt)
{
    static int lines, unread;
    const HfApi* hf = HF_API(mod);
    uint32_t avatar = (uint32_t)g_avatar, gun = (uint32_t)g_heldGun;
    if (gun == 0 && g_heat.heat <= 0.0f && g_heat.parkedPack == 0 && !g_heat.locked)      /* cold and not in the hands: nothing to read */
    { g_heat.prev = CERB_UNKNOWN; g_heat.prevPack = 0; InterlockedExchange(&g_hudShow, 0); SetHot(mod, 0); CsTick(mod, 0.0f, 1.0f, 0, 0, 0); return; }
    uint32_t pack = g_buildOk ? WornPack(mod, avatar) : 0, have = 0, worn = pack;
    uintptr_t at = 0;
    if (pack != 0)
    {
        at = CountAt(mod, pack);
        if (at == 0 || !Rd(mod, at, &have, 4) || have > CERB_PACK_ROUNDS)
        {
            if (unread++ < 6) hf->log(mod, "heat: pack %08x is worn but its count does not read (at %p, value %u): no heat, no lock", pack, (void*)at, have);
            pack = 0; at = 0;
        }
    }
    /* a worn pack whose count misses one read keeps its parked rounds (it is still on the back) */
    if (g_heat.parkedPack != 0 && g_heat.parkedPack != pack && g_heat.parkedPack != worn) GiveBack(mod, pack != 0 ? "another pack is worn" : "the pack is off");
    CerbStep s;
    CerbTick(&g_heat, &kRules, dt, pack, have, gun != 0, &s);
    if (s.write && at != 0) hf->write(at, &s.value, 4);
    if (s.locked && lines++ < 80) hf->log(mod, "heat: LOCKED at %u shots (lock %u); pack %08x held %u round(s), parked for %.1f s", g_heat.shots, g_heat.locks, pack, have, (double)CERB_LOCK_SECONDS);
    if (s.freed && lines++ < 80) hf->log(mod, "heat: cool again; pack %08x %s", pack, s.write ? "has its rounds back" : "was not worn (its rounds went back when it came off)");
    if (s.locked) Bark(mod);
    CsTick(mod, g_heat.heat, g_heat.sinceShot, g_heat.locked, gun != 0 && pack != 0, s.locked);
    SetHot(mod, !g_heat.locked && g_heat.heat >= CERB_WHITE_HEAT);
    InterlockedExchange(&g_hudHeat, (LONG)(g_heat.heat * 1000.0f));
    InterlockedExchange(&g_hudWhite, g_m.hot);
    InterlockedExchange(&g_hudLocked, g_heat.locked);
    InterlockedExchange(&g_hudShow, gun != 0 && pack != 0);
    InterlockedExchange(&g_hudAt, (LONG)GetTickCount());
}

static void Tick(HfMod* mod, float dt, void* user)
{
    static float since;
    (void)user;
    since += dt;
#if CERB_OWN_ICON
    {
        static double clock;
        if (dt > 0.0f && dt < 5.0f) clock += dt;
        if (g_dataIn && g_weapon != 0)      /* cheap: each looks again every 2 s */
        {
            hgi_set(mod, &g_iconGun, (uint64_t)g_weapon, clock);
            if (g_pack != 0) hgi_set(mod, &g_iconPack, (uint64_t)g_pack, clock);
            hgi_hud_set(mod, &g_iconHud, (uint64_t)g_weapon, clock);
        }
    }
#endif
    if (since > 1.0f) { since = 0.0f; if (!g_roundOk) EnsureRound(mod, "tick"); }
    LARGE_INTEGER from, to; QueryPerformanceCounter(&from);
    if (CERB_HEAT && g_dataIn && !g_shared) { HeatTick(mod, dt); ModesTick(mod, dt); }
#if CERB_OWN_CABLE
    if (g_dataIn && !g_shared) DrawTick(mod, (uint32_t)g_avatar, (uint32_t)g_heldGun);
    if (CERB_FUMES && CERB_HEAT && g_dataIn && !g_shared) { CnTick(mod, dt, g_heat.locked, g_heat.locks); MateTick(mod, dt); MateFuses(mod, dt); SteamTick(mod, dt, (uint32_t)g_avatar, (uint32_t)g_heldGun, g_heat.locked); CnAfter(dt); }
    QueryPerformanceCounter(&to);
    if (g_draw.qpf.QuadPart) SpeedTick(mod, (double)(to.QuadPart - from.QuadPart) / (double)g_draw.qpf.QuadPart);
#else
    (void)from; (void)to;
#endif
}

/* The heat bar, on the overlay's render thread: only what HeatTick left. */
static int HudDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    (void)user; (void)dt;
    if (in != NULL && in->closing) return 0;
    if (d == NULL || d->size < offsetof(HfDraw, text_width) || d->rect == NULL || d->text == NULL) return 1;
    if (!g_hudShow || (DWORD)(GetTickCount() - (DWORD)g_hudAt) > 300u) return 1;      /* not in the hands, or the game stopped updating (a loading screen) */
    float heat = (float)g_hudHeat / 1000.0f / CERB_HEAT_CAP;
    int locked = g_hudLocked != 0;
    if (!locked && heat < 0.004f) return 1;
    if (heat > 1.0f) heat = 1.0f;
    const HfColour back = HF_RGBA(0, 0, 0, 120), amber = HF_RGBA(255, 190, 40, 235), red = HF_RGBA(255, 70, 40, 240), cyan = HF_RGBA(80, 220, 255, 240), white = HF_RGBA(255, 252, 244, 250);
    float cx = d->width * 0.5f, y = 540.0f + 92.0f, half = 90.0f;
    HfColour c = locked ? cyan : g_hudWhite ? white : heat >= 0.75f ? red : amber;
    d->rect(cx - half - 2.0f, y - 2.0f, cx + half + 2.0f, y + 8.0f, back, 0, 0.0f);
    d->rect(cx - half, y, cx - half + 2.0f * half * heat, y + 6.0f, c, 0, 0.0f);
    if (locked) d->text(cx, y + 12.0f, "COOLING", 18.0f, HF_FACE_TITLE, HF_ALIGN_CENTRE, cyan);
    return 1;
}
static void HudRegister(HfMod* mod)
{
    static HfScreen screen;
    const HfApi* hf = HF_API(mod);
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || hf->add_screen == NULL || hf->screen_show == NULL)
    { hf->log(mod, "heat bar: this loader has no overlay screens: the heat works, nothing is drawn"); return; }
    screen.size = sizeof screen; screen.name = "Cerberus heat"; screen.draw = HudDraw;
    g_screen = hf->add_screen(mod, &screen);
    if (g_screen <= 0) { hf->log(mod, "heat bar: the screen was refused (%s): the heat works, nothing is drawn", hf->last_log(mod)); return; }
    hf->screen_show(mod, g_screen, 1);
    hf->log(mod, "heat bar: screen %d, always open, drawn while the Cerberus is in your hands and warm", g_screen);
}

/* ---- events ------------------------------------------------------------------------------------------------------------- */
static void ResetHeat(HfMod* mod, const char* why)
{
    GiveBack(mod, why);
    memset(&g_heat, 0, sizeof g_heat); g_heat.prev = CERB_UNKNOWN;
    SetHot(mod, 0); ModesForget(); CsTick(mod, 0.0f, 1.0f, 0, 0, 0);
}
/* Our cable: asked for once a session, from a game event after the entities are made (not from ENTITIES_READY itself, where
 * HellForge may still be writing its copies of the tables). This game build only; else the pack keeps the Maxigun's belt. */
static void AskCable(HfMod* mod, const char* when)
{
#if CERB_OWN_CABLE
    static int noted;
    if (!g_dataIn || g_shared || g_pack == 0) return;
    if (!g_buildOk) { if (!noted++) HF_API(mod)->log(mod, "cable: not the game build its record's layout was read on: the pack keeps the Maxigun's belt"); return; }
    if (CableState() != CABLE_NOT_ASKED) return;
    /* our own code moves the cable on the pack: the game's chain is then the undrawn one. Else the visible one, as in 0.3.0. */
    CableAsk(mod, (uint64_t)g_pack, HF_ENTITY_MAXIGUN_BACKPACK, CableNameId(CERB_CABLE_CODE && DrawReady(mod) ? CERB_BELT_OFF_UNIT : CERB_BELT_UNIT), when, 0);
#else
    (void)mod; (void)when;
#endif
}
static void MissionStarted(HfMod* mod, const HfStateEvent* e, void* user)
{
    (void)e; (void)user;
    ResetHeat(mod, "mission start"); EnsureRound(mod, "mission start"); AskCable(mod, "mission start");
#if CERB_OWN_CABLE
    HF_API(mod)->log(mod, "cable this session: %s", CableState() == CABLE_WRITTEN || CableState() == CABLE_ALREADY ? "our own" : CableState() == CABLE_PENDING ? "still being searched for" : "the Maxigun's belt");
#endif
}
static void MissionEnded(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; ResetHeat(mod, "mission end");
#if CERB_OWN_CABLE
    DrawForget(); SteamForget(mod); CnForget();
#endif
}
static void StateChanged(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "state change"); AskCable(mod, "the first state change after the data load"); }
static void PlayerSpawned(HfMod* mod, const HfPlayerEvent* e, void* user) { (void)user; ModesPlayer(e); EnsureRound(mod, "a player dropped in"); AskCable(mod, "a player dropped in"); }
static void HeldChanged(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    static int lines;
    (void)user;
    if (e == NULL) return;
    InterlockedExchange(&g_avatar, (LONG)e->avatar);
    uint32_t gun = e->entity != 0 && e->resource == (uint64_t)g_weapon ? e->entity : 0;
    uint32_t before = (uint32_t)InterlockedExchange(&g_heldGun, (LONG)gun);
    if (before != gun && lines++ < 40)
    {
        if (gun) HF_API(mod)->log(mod, "in hand: Cerberus %08x (your Helldiver %08x)", gun, e->avatar);
        else HF_API(mod)->log(mod, "the Cerberus left your hands");
    }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, add_explosion) + sizeof(void*)) return 1;   /* add_explosion */
    g_buildOk = hf->build_id != NULL && strcmp(hf->build_id(), CERB_GAME_BUILD) == 0;
    g_heat.prev = CERB_UNKNOWN;

    /* damage -> explosion -> projectile -> entities -> stratagem */
    HfDamage dBolt = {sizeof dBolt}; dBolt.base = HF_DAMAGE_PLAS1_SCORCHER_AND_1_OTHER; dBolt.name = "cookie/cerberus/bolt_damage";
    HfDamage dSplash = {sizeof dSplash}; dSplash.base = HF_DAMAGE_PLAS1_SCORCHER_IMPACT; dSplash.name = "cookie/cerberus/splash_damage";
    g_dmgBolt = hf->add_damage(mod, &dBolt); g_dmgSplash = hf->add_damage(mod, &dSplash);
    HfExplosion xSplash = {sizeof xSplash}; xSplash.base = HF_EXPLOSION_PLAS1_SCORCHER_IMPACT; xSplash.name = "cookie/cerberus/splash"; xSplash.damage = g_dmgSplash;
    xSplash.inner_radius = CERB_SPLASH_INNER; xSplash.outer_radius = CERB_SPLASH_OUTER;
    g_splash = g_dmgSplash != 0 ? hf->add_explosion(mod, &xSplash) : 0;
    if (g_dmgBolt == 0 || g_dmgSplash == 0 || g_splash == 0)
    {
        hf->log(mod, "rows refused (damage %u %u, blast %u): %s. Nothing is added.", g_dmgBolt, g_dmgSplash, g_splash, hf->last_log(mod));
        return 1;
    }
    HfProjectile pBolt = {sizeof pBolt}; pBolt.base = SCORCHER_BOLT; pBolt.name = "cookie/cerberus/bolt"; pBolt.damage = g_dmgBolt; pBolt.impact_explosion = g_splash;
    g_bolt = hf->add_projectile(mod, &pBolt);
    if (g_bolt == 0) { hf->log(mod, "the bolt was refused: %s. Nothing is added.", hf->last_log(mod)); return 1; }

    ModesAdd(mod);

    g_weaponDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/cerberus/weapon", .base = HF_ENTITY_M1000_MAXIGUN, .own_all = 1,
        .unit = CERB_OWN_MODEL ? CERB_GUN_UNIT : NULL, .title = CERB_GUN_TITLE, .designation = CERB_DESIGNATION, .description = kDescription};
    g_weapon = hf->register_entity(mod, &g_weaponDef);
    if (g_weapon != 0)
    {
        g_packDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/cerberus/pack", .base = HF_ENTITY_MAXIGUN_BACKPACK, .own_all = 1,
            .unit = CERB_OWN_MODEL ? CERB_PACK_UNIT : NULL, .title = CERB_PACK_TITLE, .designation = CERB_DESIGNATION, .description = kPackDescription};
        g_pack = hf->register_entity(mod, &g_packDef);
        g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/cerberus/rack", .base = MAXIGUN_RACK, .own_all = 1,
            .title = CERB_TITLE, .designation = CERB_DESIGNATION, .description = kDescription};
        g_rack = g_pack != 0 ? hf->register_entity(mod, &g_rackDef) : 0;
    }
    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (section == 0) hf->log(mod, "the \"%s\" heading was refused: the Cerberus stays under the support weapons", NEW_HEADING_TITLE);
    if (g_rack != 0)
    {
        g_payload[0] = g_rack;
        g_payload[1] = SUPPORT_HELLPOD;
        HfStratagem s = {sizeof s};
        s.base = HF_STRATAGEM_M1000_MAXIGUN;
        s.name = "cookie/cerberus/stratagem";
        s.title = CERB_TITLE;
        s.description = kDescription;
        s.code = CERB_CODE;
        s.cooldown = CERB_COOLDOWN;
        s.payload = g_payload;
        s.payload_count = 2;
        /* loads_item stays the Maxigun's (0: the base's): its package holds the skeleton, the hold, the wind-up sounds and (as
         * patches) our model. The Scorcher's package is asked for by EnsureRound. */
        if (CERB_OWN_ICON) s.icon = "cookie/cerberus/icons/cerberus";
        s.selection_category = section;
        s.selection_order = CERB_ORDER;
        s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK | HF_TRAIT_ARMOR_PIERCING | HF_TRAIT_HEAT;
        g_editorEntities[0].entity = g_weapon; g_editorEntities[0].like = HF_ENTITY_M1000_MAXIGUN;
        g_editorEntities[1].entity = g_pack; g_editorEntities[1].like = HF_ENTITY_MAXIGUN_BACKPACK;
        s.editor_like = HF_STRATAGEM_M1000_MAXIGUN;
        s.editor_entities = g_editorEntities;
        g_stratagem = hf->add_stratagem(mod, &s);
    }
    hf->log(mod, "PLAS-3 Cerberus base build (model: %s): gun %016llx, pack %016llx, rack %016llx, stratagem type %u (0: not added), code %s; bolt %u, damage %u, blast %u (damage %u); game build %s",
        CERB_OWN_MODEL ? "our own units" : "the Maxigun's", (unsigned long long)g_weapon, (unsigned long long)g_pack, (unsigned long long)g_rack, g_stratagem, CERB_CODE,
        g_bolt, g_dmgBolt, g_splash, g_dmgSplash, g_buildOk ? "as expected: the heat count and the lock work" : "NOT " CERB_GAME_BUILD ": no heat, no lock");
    if (g_stratagem == 0) return 1;

    int refused = hf_on_mission_start(mod, MissionStarted, NULL, 0) + hf_on_state(mod, StateChanged, NULL, 0) + hf_on_player_spawn(mod, PlayerSpawned, NULL, 0);
    hf_on_mission_end(mod, MissionEnded, NULL, 0);                 /* parked rounds go back while the pack still exists */
    if (refused) hf->log(mod, "%d of the 3 round re-checks could not be subscribed", refused);
    ModesListen(mod);
#if CERB_OWN_CABLE
    if (CERB_FUMES && CERB_HEAT) CnStart(mod);
#endif
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->log(mod, "held weapon: %s", hf_on_weapon(mod, HeldChanged, NULL, 0) == 0 ? "watched" : "NOT watched: no heat, no lock");
    if (hf_on_game_thread(mod, Tick, NULL) != 0) hf->log(mod, "no game-thread hook: no heat, no lock");
    else if (CERB_HEAT && CERB_HUD) HudRegister(mod);
    return 0;
}
