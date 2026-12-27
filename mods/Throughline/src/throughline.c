/* PLAS-60 Throughline (cookie.throughline): a plasma lance launcher as a support-weapon stratagem of its own.
 *
 *   weapon   an own_all copy of the PLAS-45 Epoch wearing our model (cookie/throughline/gun, port\plasma-lance-model\game\build_tl.py):
 *            its hold, rear loader, charge and animations. One battery = one shot; 1 in the gun + 3 spare, a supply box gives 2.
 *            Charge 3 s; letting go sooner fires nothing and keeps the battery; holding is safe (no overcharge blast; 0.1.5).
 *   rack     an own_all copy of the Epoch's hellpod rack (slot 0 the gun).
 *   round    copies of the RS-422 Railgun's round with damage rows of their own (3000 a hit, armour penetration "everything"),
 *            with the Epoch's full-charge plasma as their look. Written into our records once the Railgun's package is resident
 *            (the Impaler's EnsureDart route). Piercing is UNPROVEN: four rounds that differ only in penetration_slowdown take
 *            turns (TL_PIERCE_STUDY) and the log counts the enemies every shot hit ("SHOT n").
 *   look     the sight's 27-step arc + RDY, the charge strips and the back end's burn are screens on copies of the Epoch's
 *            heat-gauge material: the gun's last three materials, filled every frame with the game's own calls (the Impaler's
 *            0.1.30 GaugeSet). The burn skin rests shrunk on node tl_burn and is shown after the gun's first shot, for good.
 *            The battery rides node tl_batt, a child of attach_mag, so the stock reload carries it; the Epoch's own battery
 *            (the magazine unit) is swapped for one that draws nothing.
 * Nothing here writes to a stock row or record: own_all copies, add_damage, add_projectile only. */
#include <string.h>
#include <stddef.h>
#include <stdio.h>
#include <math.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include "hellforge_globals.h"
#include "config.h"
#include "tl_logic.h"
#include "tl_coop.h"           /* 0.1.37 co-op: seats, messages, whose shot */
static HfWeaponReload* g_ourReload;   /* 0.1.16: our gun's reload record (StartReloadHook sets its duration per stage) */
#include "tl_reload_data.h"   /* TL_RL_T_END: the reload record lasts as long as our clip */
#include "hd2_ground_icon.h"     /* the icon session's drop-marker and HUD-strip route (icons/shared) */
#include "tl_nodes.h"
static int g_who;                /* 0.1.37: the seat the game thread works for (0 you, 1..3 teammates; tl_coop.h). Never read on another thread */
#include "tl_sound.h"
#include "tl_beep.h"     /* 0.1.28 the warning-beep hunt, round 2 */

#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull   /* the hellpod support weapons come in (payload[1]) */
#define EPOCH_RACK 0x46B9E3BE0AE9972Eull        /* PLAS-45 Epoch pod rack (references.json podRacks[38]) */
#define ROUND_BASE 186u                         /* RS-422 Railgun's projectile type */
#define ROUND_LOOK 193u                         /* the Epoch's full-charge plasma: our round's look (its package comes with the stratagem) */
#define ROUND_PACKAGE 0x7F37DB9B767844C2ull     /* the Railgun's loadout package */
#define STOCK_OPTIC 0x2457B559AA341CC1ull
#define TL_GAME_BUILD "25480438"
#define X_SET_POSE 0x1FCAD0u
#define X_SET_POSE_PIN "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8 D6 0D EA FF 48 8B C8 48 8B F0"
#define X_UPDATE 0x1B2DC0u
#define X_UPDATE_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8D AC 24 30 F8 FF FF"
#define X_WORLD 0x317DE0u
#define X_WORLD_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 12 84 6F 01 33 C9 0F 57 C0 8B D1 8B D9 44"
#define G_DESCRIPTOR 0xFD9D40u
#define G_DESCRIPTOR_PIN "48 83 EC 08 3B 0D 02 9F 4A 02 0F 84 9B 00 00 00 4C 8B 15 41 22 49 02 45 33 C0 48 89 5C 24 10 48"
#define NODE_GONE 0.001f

static const char kDescription[] =
    "A twin-rail plasma launcher. Hold fire for 3 seconds, let go, and one lance goes through every enemy in its "
    "line. One battery, one shot. Let go early and you keep the battery. The enemy is asked to form an orderly queue.";

static uint64_t g_weapon, g_rack;
static uint32_t g_stratagem, g_round[TL_VARIANTS], g_damage[TL_VARIANTS];
static HgiSlot g_iconGround = HGI_SLOT("cookie/throughline/icons/ground_gun", HF_ENTITY_PLAS45_EPOCH);   /* drop marker */
static HgiSlot g_iconHud = HGI_SLOT("cookie/throughline/icons/hud_strip", HF_ENTITY_PLAS45_EPOCH);      /* weapon panel (user 12-16: "no hud icon") */
static uint32_t g_wide[TL_VARIANTS], g_wideDamage[TL_VARIANTS];   /* the 2.1 m hit's parallel rounds (tl_fx.h) */
static float g_pen[TL_VARIANTS];               /* each round's penetration_slowdown as written */
static volatile LONG g_variant;                /* the round the gun fires next */
static int g_dataIn, g_roundOk;
static uint64_t g_payload[2];
static HfEditorEntity g_editorEntities[2];
static HfEntityDef g_weaponDef, g_rackDef;
static HfMod* g_mod;

static int Rd(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }
static int SameBuild(const HfApi* hf)
{
    return hf->size >= offsetof(HfApi, code_matches) + sizeof(void*) && hf->code_matches != NULL && hf->build_id != NULL && hf->module_base != NULL &&
           strcmp(hf->build_id(), TL_GAME_BUILD) == 0;
}

/* ---- our records take our rounds once the Railgun's package is in (never a field edit of a projectile) ---------------- */
static void PointAt(HfMod* mod, int v, const char* why)
{
    const HfApi* hf = HF_API(mod);
    HfWeaponCharge* c = hf_record(mod, g_weapon, HfWeaponCharge);
    HfProjectileWeapon* pw = hf_record(mod, g_weapon, HfProjectileWeapon);
    HfWeaponMagazine* mag = hf_record(mod, g_weapon, HfWeaponMagazine);
    uint32_t r = g_round[v];
    if (c != NULL) c->level_1_projectile = c->level_2_projectile = c->level_3_projectile = r;
    if (pw != NULL) pw->projectile = r;
    if (mag != NULL) mag->first_projectile = r;
    InterlockedExchange(&g_variant, v);
    hf->log(mod, "%s: the gun fires round V%d (projectile %u, penetration_slowdown %.3f, deals %d)", why, v + 1, r, (double)g_pen[v], TL_SIG_FIRST + v);
}
static int EnsureRound(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static int noted;
    if (!g_dataIn || g_weapon == 0 || g_round[0] == 0) return 0;
    HfWeaponCharge* c = hf_record(mod, g_weapon, HfWeaponCharge);
    if (c == NULL) return 0;
    int v = (int)g_variant;
    if (c->level_1_projectile == g_round[v] && c->level_3_projectile == g_round[v]) { g_roundOk = 1; return 1; }
    int state = hf->load_package(mod, ROUND_PACKAGE);
    if (state == HF_PACKAGE_RESIDENT) { PointAt(mod, v, when); g_roundOk = 1; return 1; }
    if (noted++ < 8) hf->log(mod, "%s: the round's package is not resident yet (state %d); the gun still fires the Epoch's rounds", when, state);
    return 0;
}

/* ---- the entity data is in (again after each reload): our records take our numbers; each is logged as it was first ----- */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    g_dataIn = 1; g_roundOk = 0;
    HfWeaponCharge* c = hf_record(mod, g_weapon, HfWeaponCharge);
    if (c != NULL && c == hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfWeaponCharge)) { hf->log(mod, "our charge record IS the Epoch's: left alone"); c = NULL; }
    if (c != NULL)
    {
        hf->log(mod, "EPOCH charge: levels %.2f / %.2f / %.2f s, projectiles %u / %u / %u, damage x%.2f..%.2f, pen x%.2f..%.2f, auto fire %u, explodes %u, "
            "overcharge explosion %u, hold limit %.2f s", (double)c->level_1, (double)c->level_2, (double)c->level_3, c->level_1_projectile, c->level_2_projectile,
            c->level_3_projectile, (double)c->damage_multiplier_min, (double)c->damage_multiplier_overcharge, (double)c->penetration_multiplier_min,
            (double)c->penetration_multiplier_overcharge, c->auto_fire_at_full, c->explode_at_overcharge, c->overcharge_explosion, (double)c->overcharge_limit_seconds);
        {   /* 0.1.26 the warning beep hunt (config.h TL_CHARGE_MUTE): dump the record, zero id-like words in the per-level blocks */
            uint32_t* w = (uint32_t*)c; char line[600]; int at = 0, zeroed = 0;
            for (int i = 0; i < (int)(sizeof *c / 4) && at < (int)sizeof line - 12; i++) at += snprintf(line + at, sizeof line - (size_t)at, "%08x ", w[i]);
            hf->log(mod, "charge record words: %s", line);
            static const int blocks[3] = {0x08, 0x20, 0x38};
            for (int b = 0; b < 3; b++)
                for (int k = 0; k < 4; k++)
                {
                    uint32_t* p = (uint32_t*)((uint8_t*)c + blocks[b] + 4 * k), v = *p; float f; memcpy(&f, &v, 4);
                    float af = fabsf(f); int sane = af == af && af >= 1e-3f && af <= 1e6f;
                    if (v >= 0x10000u && !sane)
                    {
                        hf->log(mod, "charge record +0x%02x = %08x: id-like%s", blocks[b] + 4 * k, v, TL_CHARGE_MUTE && TL_CHARGE_BLOCKS_ZERO ? ": ZEROED on our record (warning beep hunt)" : ": left (not a sound, 0.1.28)");
                        if (TL_CHARGE_MUTE && TL_CHARGE_BLOCKS_ZERO) { *p = 0; zeroed++; }
                    }
                }
            hf->log(mod, "charge record: %d id-like word(s) zeroed in the per-level blocks", zeroed);
        }
        /* 0.1.20 (played: "epoch warning sound still plays", "once charged cant swap to any other gun to cancel it"): level 3 is where
         * the Epoch OVERCHARGES (vanilla 2.6 s, warning until its 3.25 s blast); ours sat at 3 s, so a held charge overcharged for
         * good. Now full charge at TL_CHARGE_S and level 3 out of reach: never overcharging */
        c->level_1 = TL_CHARGE_S - 0.01f; c->level_2 = TL_CHARGE_S; c->level_3 = TL_HOLD_LIMIT_S - 1.0f;    /* nothing fires before TL_CHARGE_S */
        if (TL_FULL_OUT_OF_REACH) c->level_2 = TL_HOLD_LIMIT_S - 2.0f;   /* 0.1.30 beep test: the Epoch's warning beeps start at FULL charge (level 2); ours
                                                                          * fires at level 1 (= our round, x1, from TL_CHARGE_S) and never reaches "full" */
        if (TL_CHARGE_MUTE)
        {   /* 0.1.37 (co-op, user 12-26: "throughline beeps when overcharging, like the epoch warning sound but just for the people that arent
             * wielding it"). PROVEN offline: the charge update (game.dll+0x73C8F0) posts, for every machine's copy of the gun, the sounds named
             * here: +0x78 start, +0x7C stop, +0x80 level 1 reached, +0x84 level 2 reached: name hashes the game looks up (0x12556E0), all four
             * Epoch sounds. The older hunts missed them because the words are not the events themselves. 0 = nothing is posted. The two LEVEL
             * sounds go; start and stop stay as they were */
            uint32_t* w = (uint32_t*)((uint8_t*)c + 0x78);
            hf->log(mod, "charge sounds: start %08x, stop %08x (left), level 1 %08x, level 2 %08x: the level sounds are off on OUR gun", w[0], w[1], w[2], w[3]);
            w[2] = w[3] = 0;
        }
        c->damage_multiplier_min = c->damage_multiplier_overcharge = 1.0f;
        c->penetration_multiplier_min = c->penetration_multiplier_overcharge = 1.0f;
        c->auto_fire_at_full = 0; c->explode_at_overcharge = 0;
        c->overcharge_limit_seconds = TL_HOLD_LIMIT_S;
        hf->log(mod, "charge now: fires from %.2f s, hold limit %.0f s (safe: no blast), damage x1 at every hold, explode flag %u", (double)c->level_1,
            (double)c->overcharge_limit_seconds, c->explode_at_overcharge);
        hf->log(mod, "charge levels now: %.2f / %.0f / %.0f s (0.1.30: we fire at the first; full and overcharge out of reach)", (double)c->level_1, (double)c->level_2, (double)c->level_3);
    }
    else hf->log(mod, "no charge record of its own: the charge stays the Epoch's");
    HfWeaponMagazine* mag = hf_record(mod, g_weapon, HfWeaponMagazine);
    if (mag != NULL && mag == hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfWeaponMagazine)) { hf->log(mod, "our magazine record IS the Epoch's: left alone"); mag = NULL; }
    if (mag != NULL)
    {
        hf->log(mod, "EPOCH magazine: capacity %u, spare %u, from supply %u, max %u", mag->capacity, mag->starting_magazines, mag->magazines_from_supply, mag->max_magazines);
        mag->capacity = TL_CAPACITY; mag->starting_magazines = TL_START_SPARE; mag->magazines_from_supply = TL_SUPPLY; mag->max_magazines = TL_MAX_SPARE;
        hf->log(mod, "batteries now: %u shot each, %u spare at the start, %u from a supply box, %u spare at most", mag->capacity, mag->starting_magazines,
            mag->magazines_from_supply, mag->max_magazines);
    }
    HfWeaponCustomization* cu = hf_record(mod, g_weapon, HfWeaponCustomization);
    if (cu != NULL && cu == hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfWeaponCustomization)) { hf->log(mod, "our customization record IS the Epoch's: left alone"); cu = NULL; }
    if (cu != NULL)
    {
        uint64_t was = cu->magazine_unit; cu->magazine_unit = hf->resource_hash("cookie/throughline/battery_gone");
        hf->log(mod, "battery: the Epoch's magazine unit %016llx -> %016llx (draws nothing; ours rides the gun's tl_batt node); optic unit %016llx, "
            "the Epoch's optic is swapped for our reticle as it spawns", (unsigned long long)was, (unsigned long long)cu->magazine_unit, (unsigned long long)cu->optics_unit);
    }
    {   /* 0.1.11 (user 12-17: "crosshair still shows in first person"): the Epoch's type (14) is drawn through the sight too; most
         * guns' type 4 shows the normal circle in third person and nothing in the sight. Our record only. */
        HfWeaponData* wd = hf_record(mod, g_weapon, HfWeaponData);
        const HfWeaponData* ep = hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfWeaponData);
        if (wd != NULL && (const HfWeaponData*)wd != ep && TL_CROSSHAIR_TYPE >= 0)
        {
            uint32_t was = wd->crosshair_type; wd->crosshair_type = (uint32_t)TL_CROSSHAIR_TYPE;
            hf->log(mod, "crosshair: type %u -> %u (Epoch's %d; applies to guns that come down from now on)", was, wd->crosshair_type, ep ? (int)ep->crosshair_type : -1);
        }
        else hf->log(mod, "crosshair: %s: left as it is", wd == NULL ? "our weapon record does not read" : (const HfWeaponData*)wd == ep ? "our weapon record IS the Epoch's" : "TL_CROSSHAIR_TYPE -1");
    }
    HfHellpodRack* rack = g_rack ? hf_record(mod, g_rack, HfHellpodRack) : NULL;
    if (rack != NULL) { uint64_t was = rack->slot0_item; rack->slot0_item = g_weapon; hf->log(mod, "rack: slot 0 %016llx -> %016llx", (unsigned long long)was, (unsigned long long)g_weapon); }
    else hf->log(mod, "the rack has no record of its own: it would deliver the Epoch");
    if (TL_OWN_SOUNDS)
    {
        HfProjectileWeapon* pw = hf_record(mod, g_weapon, HfProjectileWeapon);
        const HfProjectileWeapon* epw = hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfProjectileWeapon);
        if (pw != NULL && pw != epw)
        {
            hf->log(mod, "sounds: the Epoch's firing events on OUR gun (loop %08x/%08x, single %08x, +0x108 %08x, modes %08x %08x): off; ours play instead",
                pw->fire_loop_start_audio_event, pw->fire_loop_stop_audio_event, pw->fire_single_audio_event, pw->audio_event_108, pw->fire_single_audio_event_mode4, pw->fire_single_audio_event_mode7);
            pw->fire_loop_start_audio_event = pw->fire_loop_stop_audio_event = pw->fire_single_audio_event = pw->audio_event_108 = 0;
            pw->fire_single_audio_event_mode4 = pw->fire_single_audio_event_mode7 = 0;
            pw->silenced_fire_loop_start_audio_event = pw->silenced_fire_loop_stop_audio_event = pw->silenced_fire_single_audio_event = 0;
        }
    }
    if (TL_CHARGE_MUTE) BeepSweep(mod, g_weapon);   /* 0.1.28: every Epoch sound event left in OUR records */
    if (TL_CHARGE_MUTE) BeepTables(mod, (uint64_t)g_weapon);   /* 0.1.29: and in the rule tables HellForge does not map */
    if (TL_NO_GUN_RELOAD)
    {
        /* 0.1.4 (user 12-16: "epoch reload plays with ours", its clacks too): the gun's own reload events off on OUR record */
        HfWeaponReload* rl = hf_record(mod, g_weapon, HfWeaponReload);
        const HfWeaponReload* erl = hf_record(mod, HF_ENTITY_PLAS45_EPOCH, HfWeaponReload);
        if (rl != NULL && rl != erl)
        {
            hf->log(mod, "reload record: ability %u, gun events %08x %08x %08x %08x, Helldiver events %08x %08x %08x %08x, duration %.2f -> gun events off, duration %.2f s (our clip)",
                rl->ability, rl->weapon_event_0, rl->weapon_event_1, rl->weapon_event_2, rl->weapon_event_3, rl->wielder_event_0, rl->wielder_event_1, rl->wielder_event_2, rl->wielder_event_3,
                (double)rl->duration, (double)TL_RL_T_END);
            rl->weapon_event_0 = rl->weapon_event_1 = rl->weapon_event_2 = rl->weapon_event_3 = 0;
            if (TL_NO_BODY_RELOAD) { rl->wielder_event_0 = rl->wielder_event_1 = rl->wielder_event_2 = rl->wielder_event_3 = 0; hf->log(mod, "reload record: the Helldiver's own reload events off too (only our arm clip moves him)"); }
            rl->duration = TL_RL_T_END; g_ourReload = rl;   /* 0.1.16: StartReloadHook sets the stage's own length at each start */
        }
        else hf->log(mod, "reload record: none of our own: the Epoch's reload stays as it is");
    }
    EnsureRound(mod, "entities ready");
}

/* ---- the rounds' rows ------------------------------------------------------------------------------------------------ */
static void LookRows(HfMod* mod);   /* tl_look.h */
#include "tl_quiet.h"           /* 0.1.38: what comes after the shot is silent */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    static int studied;
    if (!studied)
    {
        /* every vanilla round's penetration_slowdown, grouped, to read the result against */
        studied = 1;
        float val[24]; int cnt[24], ng = 0; char ex[24][64];
        for (uint32_t t = 1; t <= 400; t++)
        {
            const HfProjectileSettings* r = (const HfProjectileSettings*)hf->projectile_row(t);
            if (r == NULL || r->type != t) continue;
            int g = 0;
            while (g < ng && fabsf(val[g] - r->penetration_slowdown) > 1e-6f) g++;
            if (g == ng) { if (ng == 24) continue; val[ng] = r->penetration_slowdown; cnt[ng] = 0; ex[ng][0] = 0; ng++; }
            cnt[g]++;
            size_t l = strlen(ex[g]); if (l < 52) snprintf(ex[g] + l, sizeof ex[g] - l, " %u", t);
        }
        for (int g = 0; g < ng; g++) hf->log(mod, "pierce study: penetration_slowdown %.4f on %d vanilla rounds:%s%s", (double)val[g], cnt[g], ex[g], cnt[g] > 8 ? " ..." : "");
    }
    const HfProjectileSettings* amr = (const HfProjectileSettings*)hf->projectile_row(HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE);
    const float pens[TL_VARIANTS] = TL_PEN_VALUES;
    const HfDamageInfo* rr = (const HfDamageInfo*)hf->damage_row(HF_DAMAGE_GR8_RECOILLESS_RIFLE);
    for (int i = 0; i < (TL_PIERCE_STUDY ? TL_VARIANTS : 1); i++)
    {
        HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_round[i]);
        HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage[i]);
        if (p == NULL || d == NULL || p->type != g_round[i] || d->id != g_damage[i]) { hf->log(mod, "round V%d: its rows do not read (projectile %u, damage %u)", i + 1, g_round[i], g_damage[i]); continue; }
        if (i == 0)
            hf->log(mod, "RAILGUN round as copied: %d / %d durable, AP %u/%u/%u/%u, demolition %u, %.0f m/s, lifetime %.2f s, gravity %.2f, ricochets %u, slowdown %.3f",
                d->standard_damage, d->durable_damage, d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3],
                (unsigned)d->demolition, (double)p->velocity, (double)p->lifetime, (double)p->gravity, p->ricochets, (double)p->penetration_slowdown);
        d->standard_damage = d->durable_damage = TL_SIG_FIRST + i;
        for (int lane = 0; lane < 4; lane++) d->armor_penetration[lane] = TL_AP;
        if (rr != NULL && rr->demolition > d->demolition) d->demolition = rr->demolition;
        p->velocity = TL_SPEED; p->lifetime = TL_LIFETIME; p->gravity = 0.0f; p->ricochets = 0;
        if (TL_LANCE_FX && TL_ROUNDS_HIDDEN) { p->spawn_effect = 0; p->flight_effect = 0; }   /* 0.1.20: no white needles */
        float pen = pens[i];
        if (pen == TL_PEN_AMR) pen = amr != NULL ? amr->penetration_slowdown : 0.0f;
        if (pen != TL_PEN_KEEP) p->penetration_slowdown = pen;
        g_pen[i] = p->penetration_slowdown;
        hf->log(mod, "round V%d (projectile %u): deals %d (AP %u, demolition %u), %.0f m/s for %.2f s, penetration_slowdown %.4f", i + 1, g_round[i],
            d->standard_damage, d->armor_penetration[0], (unsigned)d->demolition, (double)p->velocity, (double)p->lifetime, (double)p->penetration_slowdown);
        HfProjectileSettings* wp = g_wide[i] ? (HfProjectileSettings*)hf->projectile_row(g_wide[i]) : NULL;
        HfDamageInfo* wd = g_wideDamage[i] ? (HfDamageInfo*)hf->damage_row(g_wideDamage[i]) : NULL;
        if (wp != NULL && wd != NULL && wp->type == g_wide[i] && wd->id == g_wideDamage[i])
        {
            wd->standard_damage = wd->durable_damage = TL_WIDE_SIG_FIRST + i;
            for (int lane = 0; lane < 4; lane++) wd->armor_penetration[lane] = TL_AP;
            wd->demolition = d->demolition;
            wp->velocity = TL_SPEED; wp->lifetime = TL_LIFETIME; wp->gravity = 0.0f; wp->ricochets = 0; wp->penetration_slowdown = p->penetration_slowdown;
            if (TL_LANCE_FX && TL_ROUNDS_HIDDEN) { wp->spawn_effect = 0; wp->flight_effect = 0; }
        }
        else if (TL_WIDE) hf->log(mod, "wide round V%d: its rows do not read: the shot hits along the lance's line only", i + 1);
    }
    QuietHooks(mod);
    LookRows(mod);   /* 0.1.12 look study (tl_look.h) */
}

/* ---- units as they spawn: the Epoch's optic becomes our reticle on our gun; our gun units are remembered ----------- */
static HfFn_SpawnEntity g_spawnEntity;
static HfFn_WorldSpawnUnit g_spawnUnit;
static volatile LONG g_inOurGun; static int g_spawnLogs;
static float g_reloadPos[3];                   /* where the reload's magazine unit spawned (a co-op player's reload is not yours) */
static uint64_t g_lastEntity, g_ourOptic, g_ourGunUnit, g_batteryGone;
static volatile LONG g_heldGunNow; static volatile LONG64 g_reloadAt;
/* 0.1.16 two-stage reload (user 12-19: "if i just get to kneel and eject the battery then have to run away, and 2nd part is just the
 * plugging in of the battery"). The game refills the gun ~1.5 s into its reload (played 12-16), long before our battery is in.
 * Now the refill (ReloadMagazine, which also spends the spare) is HELD while our clip runs and made when the new battery seats
 * (full-motion frame RL_REFILL_F); a reload cancelled before that (sprint, dive, gun away) drops it: the gun stays empty, the
 * spare stays in the pocket, and the next reload is stage B (fetch + seat only, 3.5 s). The first argument is a game manager
 * (game.dll callers pass [game+0x3326A70] or a manager in rbx), not stack memory, so holding it for seconds is safe.
 * StartReload sets our record's duration to the stage that will play (+0x38, read at each start). Game thread only. */
static HfFn_ReloadMagazine g_rmOrig; static HfFn_StartReload g_srOrig;
static struct { uint64_t rcx; uint32_t weapon, r8; uint8_t r9, on; } g_rmHeld;
static int g_rmHold, g_rmLines, g_batEmpty;    /* g_rmHold: our clip runs and the battery is not seated yet; g_batEmpty: the held gun has no battery */
static volatile DWORD g_tickThread;            /* the thread our Tick runs on (the game thread) */
static ULONGLONG g_rmHeldAt;                   /* when the held refill came (ms) */
static volatile LONG g_rmDrop, g_rmDropped;     /* 0.1.37: 1: the reload was begun lying down and left by getting up: its refill is dropped */
static volatile LONG g_rmPassed, g_rmHeldN, g_rmWhy;   /* refills of our gun let through / held; why the last one was let through */
/* 0.1.16 debug: a refill is HELD only when it is safe to make it ourselves later: our gun, our clip before the seat, called on
 * the same thread our Tick runs on, with the manager the game's own caller passes ([game+0x3326A70] on build 25480438). Anything
 * else goes straight on (the 0.1.15 way: the gun refills when the game says) and the next tick logs why. */
static int RmManagerOk(uint64_t rcx)
{
    HfMod* mod = g_mod; uint64_t m = 0;
    if (mod == NULL || !SameBuild(HF_API(mod))) return 0;
    uintptr_t game = HF_API(mod)->module_base("game.dll", NULL);
    return game && Rd(mod, game + 0x3326A70u, &m, 8) && m >= 0x10000 && m == rcx;
}
static void ReloadMagazineHook(uint64_t rcx, uint32_t weapon, uint32_t r8, uint8_t r9)
{
    if (weapon != 0 && weapon == (uint32_t)g_heldGunNow && g_rmOrig != NULL)
    {
        if (g_rmDrop) { InterlockedExchange(&g_rmDrop, 0); InterlockedIncrement(&g_rmDropped); return; }
        int why = !g_rmHold ? 1 : GetCurrentThreadId() != g_tickThread ? 2 : !RmManagerOk(rcx) ? 3 : 0;
        if (why == 0)
        {
            g_rmHeld.rcx = rcx; g_rmHeld.weapon = weapon; g_rmHeld.r8 = r8; g_rmHeld.r9 = r9; g_rmHeld.on = 1; g_rmHeldAt = GetTickCount64();
            InterlockedIncrement(&g_rmHeldN);
            return;
        }
        InterlockedExchange(&g_rmWhy, why); InterlockedIncrement(&g_rmPassed);
    }
    if (g_rmOrig) g_rmOrig(rcx, weapon, r8, r9);
}
static volatile ULONGLONG g_srAt;            /* 0.1.19: when the game started a reload of our held gun (ms) */
static volatile LONG g_spawnSkips;
static void StartReloadHook(void* reloads, uint32_t weapon, uint8_t force)
{
    int ours = weapon != 0 && weapon == (uint32_t)g_heldGunNow;
    if (g_ourReload != NULL && ours)
        g_ourReload->duration = kRlTEnd[g_batEmpty ? TL_RL_SLOT_B : TL_RL_SLOT_FULL];
    if (g_srOrig) g_srOrig(reloads, weapon, force);
    /* 0.1.19 (played 0.1.18: "i press R, helldiver crouches and flicks the weapon as if ejecting battery and nothing happens,
     * flicks the gun again once fully crouched to start the reload sequence we made"): our clip started at the stock canister's
     * spawn, partway into the game's own reload; it starts HERE now, as R is pressed. The canister spawn no longer starts it. */
    if (ours)
    {
        ULONGLONG now = GetTickCount64();
        g_reloadPos[0] = g_reloadPos[1] = g_reloadPos[2] = NAN;   /* no pose: it is our own gun, no "whose reload" check */
        g_srAt = now; InterlockedExchange64(&g_reloadAt, (LONG64)now);
    }
}
static ULONGLONG g_lastEntityAt;
static uint32_t g_ourUnits[64]; static int g_ourUnitAt;
static uint64_t SpawnEntityHook(void* manager, uint32_t entity, uint64_t resource, const uint8_t* info, uint64_t s5, uint64_t s6)
{
    int ours = resource != 0 && resource == g_weapon;
    g_lastEntity = resource; g_lastEntityAt = GetTickCount64();
    if (ours) InterlockedIncrement(&g_inOurGun);
    uint64_t r = g_spawnEntity(manager, entity, resource, info, s5, s6);
    if (ours) InterlockedDecrement(&g_inOurGun);
    return r;
}
static void* SpawnUnitHook(void* world, const uint64_t* resource, const uint64_t* name, const float* pose, uint32_t s5, uint64_t s6, uint8_t s7, uint64_t s8)
{
    if (resource != NULL && *resource == STOCK_OPTIC)
    {
        int swap = g_ourOptic != 0 && (g_inOurGun > 0 || (g_lastEntity == g_weapon && GetTickCount64() - g_lastEntityAt < 2000));
        if (g_spawnLogs++ < 16) HF_API(g_mod)->log(g_mod, "sight spawn: the Epoch's optic is spawning %s", swap ? "for a Throughline -> OUR reticle" : "not for a Throughline: left alone");
        if (swap) return g_spawnUnit(world, &g_ourOptic, name, pose, s5, s6, s7, s8);
    }
    void* u = g_spawnUnit(world, resource, name, pose, s5, s6, s7, s8);
    if (u != NULL && resource != NULL && g_batteryGone != 0 && *resource == g_batteryGone && g_inOurGun == 0 && g_heldGunNow != 0 && GetTickCount64() - g_srAt < 6000u)
        InterlockedIncrement(&g_spawnSkips);   /* 0.1.19: the reload began at StartReload already; the canister spawn changes nothing */
    else if (u != NULL && resource != NULL && g_batteryGone != 0 && *resource == g_batteryGone && g_inOurGun == 0 && g_heldGunNow != 0)
    {
        if (pose != NULL) { g_reloadPos[0] = pose[12]; g_reloadPos[1] = pose[13]; g_reloadPos[2] = pose[14]; } else g_reloadPos[0] = g_reloadPos[1] = g_reloadPos[2] = NAN;
        InterlockedExchange64(&g_reloadAt, (LONG64)GetTickCount64());
    }
    if (u != NULL && resource != NULL && g_ourGunUnit != 0 && *resource == g_ourGunUnit)
    {
        uint32_t h = 0;
        if (HF_API(g_mod)->read((uintptr_t)u + 8, &h, 4) == 0) g_ourUnits[g_ourUnitAt++ & 63] = h;
        if (g_spawnLogs++ < 24) HF_API(g_mod)->log(g_mod, "gun spawn: a Throughline gun unit, handle %08x", h);
    }
    return u;
}

/* ---- nodes and units (the Impaler's NodesReady / OurUnit) ------------------------------------------------------------ */
typedef void (*NdSetPoseFn)(uint32_t unit, int32_t node, const float* pose);
typedef void (*NdUpdateFn)(uintptr_t world, uintptr_t unit);
typedef uintptr_t (*NdWorldFn)(void);
typedef uint8_t* (*NdDescFn)(uint32_t entity);
static NdSetPoseFn g_ndSetPose; static NdUpdateFn g_ndUpdate; static NdWorldFn g_ndWorld; static NdDescFn g_ndDesc;
static HfFn_UnitFromHandle g_ndUnitOf; static int g_ndState;
static int NodesReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (g_ndState) return g_ndState > 0;
    g_ndState = -1;
    int pins = SameBuild(hf);
    uintptr_t exe = pins ? hf->module_base("helldivers2.exe", NULL) : 0, game = pins ? hf->module_base("game.dll", NULL) : 0;
    g_ndSetPose = (NdSetPoseFn)hf_fn_UnitSetLocalPose(mod);
    if (g_ndSetPose == NULL && exe && hf->code_matches(exe + X_SET_POSE, X_SET_POSE_PIN)) g_ndSetPose = (NdSetPoseFn)(exe + X_SET_POSE);
    g_ndUpdate = (NdUpdateFn)hf_fn_UpdateUnit(mod); g_ndWorld = (NdWorldFn)hf_fn_MainWorld(mod);
    if (g_ndUpdate == NULL || g_ndWorld == NULL)
    {
        g_ndUpdate = NULL; g_ndWorld = NULL;
        if (exe && hf->code_matches(exe + X_UPDATE, X_UPDATE_PIN) && hf->code_matches(exe + X_WORLD, X_WORLD_PIN)) { g_ndUpdate = (NdUpdateFn)(exe + X_UPDATE); g_ndWorld = (NdWorldFn)(exe + X_WORLD); }
    }
    g_ndDesc = (NdDescFn)hf_fn_EntityDescriptor(mod);
    if (g_ndDesc == NULL && game && hf->code_matches(game + G_DESCRIPTOR, G_DESCRIPTOR_PIN)) g_ndDesc = (NdDescFn)(game + G_DESCRIPTOR);
    g_ndUnitOf = hf_fn_UnitFromHandle(mod);
    if (g_ndSetPose != NULL && g_ndDesc != NULL && g_ndUnitOf != NULL) g_ndState = 1;
    hf->log(mod, "nodes: set-local-pose %s, unit update %s, entity record %s, unit lookup %s: %s", g_ndSetPose ? "found" : "NOT found", g_ndUpdate ? "found" : "NOT found",
        g_ndDesc ? "found" : "NOT found", g_ndUnitOf ? "found" : "NOT found", g_ndState > 0 ? "the burn and the gauges are driven" : "OFF for this session: no live sight, strips or burn");
    return g_ndState > 0;
}
/* the unit of our gun entity (seen spawning as ours), or 0 */
static uint32_t OurUnit(HfMod* mod, uint32_t entity, uintptr_t* at)
{
    static int lines;
    uint8_t* d = entity ? g_ndDesc(entity) : NULL;
    uint32_t e = 0, ref = 0, back = 0;
    if (d == NULL || !Rd(mod, (uintptr_t)d + 0x8u, &e, 4) || e != entity || !Rd(mod, (uintptr_t)d + 0xCu, &ref, 4) || ref == 0 || ref == 0xFFFFFFFFu) return 0;
    void* u = g_ndUnitOf(ref);
    if (u == NULL || !Rd(mod, (uintptr_t)u + 0x8u, &back, 4) || back != ref) return 0;
    int seen = 0;
    for (int i = 0; i < 64; i++) seen |= g_ourUnits[i] == ref;
    if (!seen) { if (lines++ < 6) HF_API(mod)->log(mod, "nodes: gun %u has unit %08x, not seen spawning as ours: left alone", entity, ref); return 0; }
    *at = (uintptr_t)u;
    return ref;
}

/* ---- the gauges: the fill on our gun's three gauge screens (its last three materials) ------------------------------ */
typedef uint32_t (*GgUnitCountFn)(uint32_t unit);
typedef void* (*GgUnitMeshFn)(uint32_t unit, uint32_t index);
typedef uint32_t (*GgMeshCountFn)(void* mesh);
typedef void* (*GgMeshMaterialFn)(void* mesh, uint32_t index);
typedef void (*GgScalarFn)(void* material, uint32_t name, float value);
static int g_gaugeOff;
static int GaugeStop(HfMod* mod, const char* why) { if (!g_gaugeOff) HF_API(mod)->log(mod, "gauges: OFF for this session: %s", why); g_gaugeOff = 1; return 0; }
static int HandCode(uintptr_t p)
{
    static uintptr_t exe; static size_t exeSize;
    if (!exe) { exe = (uintptr_t)GetModuleHandleA(NULL); IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew); exeSize = nt->OptionalHeader.SizeOfImage; }
    return p > exe && p - exe < exeSize;
}
/* fill[k] (< 0: leave) on gauge k of every visible mesh of unit ref; 1 when something was set */
static int GaugeSet(HfMod* mod, uint32_t ref, const float fill[TL_GAUGES])
{
    static int lines;
    const HfApi* hf = HF_API(mod);
    if (g_gaugeOff || !ref) return 0;
    if (!SameBuild(hf)) return GaugeStop(mod, "another game build (the engine's tables are read at fixed places)");
    uintptr_t game = hf->module_base("game.dll", NULL); uint64_t engine = 0, t[3] = {0}, f[5] = {0};
    if (!game || !Rd(mod, game + 0x3326308u, &engine, 8) || engine < 0x10000 || !Rd(mod, (uintptr_t)engine + 0x18u, &t[0], 8) ||
        !Rd(mod, (uintptr_t)engine + 0xE8u, &t[1], 8) || !Rd(mod, (uintptr_t)engine + 0x28u, &t[2], 8) || t[0] < 0x10000 || t[1] < 0x10000 || t[2] < 0x10000)
        return GaugeStop(mod, "the engine's tables do not read");
    if (!Rd(mod, (uintptr_t)t[0] + 0x1A8u, &f[0], 8) || !Rd(mod, (uintptr_t)t[0] + 0x1B8u, &f[1], 8) || !Rd(mod, (uintptr_t)t[1] + 0x8u, &f[2], 8) ||
        !Rd(mod, (uintptr_t)t[1] + 0x18u, &f[3], 8) || !Rd(mod, (uintptr_t)t[2], &f[4], 8))
        return GaugeStop(mod, "the engine's mesh / material calls do not read");
    for (int i = 0; i < 5; i++) if (!HandCode((uintptr_t)f[i])) return GaugeStop(mod, "an engine call is not in the game's code");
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
        if (n < 3u + TL_GAUGES) continue;                       /* shadow meshes, the untouched small one */
        for (int k = 0; k < TL_GAUGES; k++)
        {
            if (fill[k] < 0.0f) continue;
            void* m = ((GgMeshMaterialFn)(uintptr_t)f[3])(mesh, n - TL_GAUGES + (uint32_t)k);
            if (m == NULL) continue;
            ((GgScalarFn)(uintptr_t)f[4])(m, TL_GAUGE_FILL, fill[k] * TL_GAUGE_SCALE);
            set++;
        }
    }
    if (lines < 4) { lines++; hf->log(mod, "gauges: unit %08x: arc %.2f strip %.2f hot %.2f cool %.2f on %u material(s); materials per mesh:%s", ref, (double)fill[0], (double)fill[1], (double)fill[TL_GAUGE_HOT], (double)fill[TL_GAUGE_COOL], set, counts); }
    return set > 0;
}

#include "tl_net.h"      /* 0.1.37 co-op: the wire */
#include "tl_fx.h"
#include "tl_arms.h"
#include "tl_hud.h"
#include "tl_view.h"
#include "tl_look.h"     /* 0.1.13 lance effects */
#include "tl_shots.h"
/* which gun's solve GpApply poses: the held one's (its worlds) while the solve is hooked; a new gun starts clean */
static void GpTarget(HfMod* mod, uint32_t ref)
{
    static int lines; int* ticks = &g_gpS[g_who].ticks;
    uintptr_t w = ref && g_armHooks > 0 && !g_gpOff ? ArmWorlds(mod, ref) : 0;
    if (g_who == 0 && w && w == (uintptr_t)g_gpWorlds && ++*ticks > 60 && g_gpHits == 0)   /* a teammate's gun out of sight is simply not solved */
    {
        g_gpOff = 1; w = 0;
        HF_API(mod)->log(mod, "gun parts: the engine's solve never came by this gun in 60 ticks: posed from the game thread again");
    }
    if (w != (uintptr_t)g_gpWorlds)
    {
        *ticks = 0; InterlockedExchange(&g_gpHits, 0);
        while (InterlockedCompareExchange(&g_gpBusy, 1, 0) != 0) Sleep(0);
        memset(g_gpSet, 0, sizeof g_gpSet); InterlockedExchange64(&g_gpWorlds, (LONG64)w);
        InterlockedExchange(&g_gpBusy, 0);
        if (ref && lines++ < 6) HF_API(mod)->log(mod, "gun parts: %s", w ? "posed in the engine's transform solve (no forced update)" : "posed from the game thread with a forced update (no solve hook)");
    }
    g_gpSolve = w != 0;
}
static void BurnShow(HfMod* mod, uint32_t ref, uintptr_t unit, float sc)
{
    (void)mod;
    static const float i9[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    GpPose(ref, GP_BURN, i9, v3(TL_BURN_PIVOT_X, TL_BURN_PIVOT_Y, TL_BURN_PIVOT_Z), v3(sc, sc, sc));
    if (!g_gpSolve && g_ndUpdate != NULL && g_ndWorld != NULL) { uintptr_t w = g_ndWorld(); if (w) g_ndUpdate(w, unit); }
}

/* ---- the shot counter (pierce study) ------------------------------------------------------------------------------------ */
static volatile LONG g_winBusy;
static TlWin g_win;
static volatile LONG g_shotNS[TL_SEATS], g_heldGun;      /* 0.1.37: shots per seat; your Helldiver: g_heldAvatar (tl_net.h) */
static volatile ULONGLONG g_shotAtS[TL_SEATS];
#define g_shotN (g_shotNS[0])
#define g_shotAt (g_shotAtS[0])
static int g_otherLines;
static void WinLock(void) { while (InterlockedCompareExchange(&g_winBusy, 1, 0) != 0) Sleep(0); }
static void WinUnlock(void) { InterlockedExchange(&g_winBusy, 0); }
static void WinLog(HfMod* mod, const TlWin* w)
{
    HF_API(mod)->log(mod, "SHOT %ld (round V%d, penetration_slowdown %.4f): hit %d different target(s) (%d hits%s) over %.1f m, dealer %u", (long)g_shotN, w->variant + 1,
        (double)g_pen[w->variant], w->targets, w->hits, w->helldivers ? ", one of them YOU" : "", (double)w->far_m, w->dealer);
}
static volatile LONG g_shotVariant;            /* the round the last shot fired */
static int ShotHit(int who, ULONGLONG now, const float p[3])   /* 1: a hit there and now is that seat's shot */
{
    LONG n = g_shotNS[who];
    return n > 0 && g_lineShotS[who] == n && now - g_shotAtS[who] < TL_DEDUP_MS && OnShotLine(who, p);
}
static int OurShotHit(ULONGLONG now, const float p[3]) { return ShotHit(0, now, p); }
static void OnDamage(HfMod* mod, const HfDamageEvent* e, void* user)
{
    (void)user;
    if (e->kind > 1u || (TL_LANCE_FX && e->amount == 0)) return;   /* 0.1.12: the look round's zero hits are not the shot's */
    ULONGLONG now = GetTickCount64();
    int v = OurShotHit(now, e->position) ? (int)g_shotVariant : -1;
    if (v < 0)
    {
        if (now - g_shotAt < 1000u && g_otherLines < 60) { g_otherLines++; HF_API(mod)->log(mod, "shot %ld: another hit in its second: target %u, amount %d, kind %u, dealer %u", (long)g_shotN, e->target, e->amount, e->kind, e->dealer); }
        return;
    }
    TlWin done; int close = 0;
    WinLock();
    if (g_win.open && (g_win.variant != v || tl_win_due(&g_win, now))) { done = g_win; close = 1; g_win.open = 0; }
    if (!g_win.open) tl_win_open(&g_win, v, now, e->position, e->dealer);
    tl_win_add(&g_win, e->target, e->position, g_heldAvatar != 0 && e->target == (uint32_t)g_heldAvatar);
    WinUnlock();
    if (close) WinLog(mod, &done);
}

static void OnDamagePre(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    static volatile LONG cancelled;
    (void)user;
    if (e->damage.kind > 1u || (TL_LANCE_FX && e->damage.amount == 0)) return;   /* 0.1.12: a look round's zero hit never takes a target's one hit */
    ULONGLONG now = GetTickCount64();
    /* 0.1.37 co-op: the host fires for teammates too, so it looks at every seat's line; a joined machine only at its own shot */
    const float* at = e->damage.position; uint32_t target = e->damage.target; int seats = NetHost() ? TL_SEATS : 1;
    /* 0.1.25: the side rounds start beside the shooter now: a shot's and its pulses' hits on its own shooter never land */
    for (int s = 0; s < seats; s++)
        if (g_avatarS[s] != 0 && target == (uint32_t)g_avatarS[s] && (ShotHit(s, now, at) || LingerHit(s, now)))
        {   static volatile LONG selfLines; e->cancel = 1; if (InterlockedIncrement(&selfLines) <= 10) HF_API(mod)->log(mod, "%s own round touched the shooter: cancelled", s ? "a teammate's" : "our"); return; }
    float off[TL_SEATS], poff[TL_SEATS], along[TL_SEATS] = {0}, t;
    for (int s = 0; s < TL_SEATS; s++)
    {
        off[s] = s < seats && ShotHit(s, now, at) ? ShotLineOff(s, at, &along[s]) : -1.0f;
        poff[s] = s < seats && LingerHit(s, now) && OnShotLine(s, at) ? ShotLineOff(s, at, &t) : -1.0f;
    }
    int who = tl_nearest_line(off), pw = tl_nearest_line(poff);
    if (who >= 0 && pw >= 0 && pw != who && e->damage.amount < 2000) who = -1;   /* two players' lines at once: a small hit is the other one's pulse */
    if (who < 0)
    {   /* 0.1.14: a lingering pulse's hit (after the shot's window, on its line): one hit per enemy per pulse */
        if (pw >= 0)
        {   /* 0.1.21: the second phase's pulse lets TL_P2_HITS hits per enemy through (soft parts take them, armour shrugs) */
            LONG pulse = g_lingerPulseS[pw]; int p2 = TL_P2 && pulse == g_p2PulseS[pw], nth = 0;
            if (DedupOver(pw, 0x40000000L + (long)pulse, target, p2 ? TL_P2_HITS : 1, &nth)) e->cancel = 1;
            else if (p2) { static volatile LONG p2lines; if (InterlockedIncrement(&p2lines) <= 40) HF_API(mod)->log(mod, "second phase: target %u hit %d of %d (amount %d)%s", target, nth, TL_P2_HITS, e->damage.amount, pw ? " for a teammate" : ""); }
        }
        return;
    }
    if (NetJoined() && g_hostTook)
    {   /* your centre round's hits are applied here, where the host's one-hit list cannot see them: the host's rounds give the main hit */
        static volatile LONG given; e->cancel = 1;
        if (InterlockedIncrement(&given) <= 60) HF_API(mod)->log(mod, "shot %ld: target %u: your centre round's hit (%d) is left to the host's rounds", (long)g_shotN, target, e->damage.amount);
        return;
    }
    /* 0.1.31: where the one hit that counts landed, and the ones it shut out (is the hit nearest the aim the one that counts?) */
    static volatile LONG counted; int ms = (int)(now - g_shotAtS[who]); const char* whose = who ? " for a teammate" : "";
    int pick = PickHit(who, target, off[who], at, now);
    if (pick == 2) { e->cancel = 1; return; }   /* 0.1.33: held: a nearer hit, or a round of its own, follows */
    if (pick == 1) { e->cancel = 1; if (InterlockedIncrement(&cancelled) <= 120) HF_API(mod)->log(mod, "target %u already hit by this shot: this hit is cancelled (one hit per enemy): %.2f m off the line, %.1f m out, %d ms%s", target, (double)off[who], (double)along[who], ms, whose); }
    else if (InterlockedIncrement(&counted) <= 120) HF_API(mod)->log(mod, "MAIN HIT shot %ld%s: target %u took it %.2f m off the line, %.1f m out, %d ms after the shot, amount %d", (long)g_shotNS[who], whose, target, (double)off[who], (double)along[who], ms, e->damage.amount);
}

/* 0.1.21 kills within 3 s of our shot, for the log (did the Chargers die? which hit did it?) */
static volatile LONG64 g_shotAtTick;
static void OnKill(HfMod* mod, const HfKillEvent* e, void* user)
{
    static volatile LONG lines;
    (void)user;
    LONG64 at = InterlockedCompareExchange64(&g_shotAtTick, 0, 0);
    if (at == 0 || (LONG64)GetTickCount64() - at > 3000) return;
    if (InterlockedIncrement(&lines) <= 60)
        HF_API(mod)->log(mod, "kill %.2f s after shot %ld: victim %u, dealer %u, kind %u", (double)((LONG64)GetTickCount64() - at) / 1000.0, (long)g_shotN, e->victim, e->dealer, e->kind);
}

/* ---- held weapon ------------------------------------------------------------------------------------------------------ */
static void HeldChanged(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    (void)user;
    int ours = g_weapon != 0 && e->resource == g_weapon && e->entity != 0 && e->avatar != 0;
    if (ours && (uint32_t)g_heldGun != e->entity) HF_API(mod)->log(mod, "held: Throughline %u in the hands of Helldiver %u", e->entity, e->avatar);
    InterlockedExchange(&g_heldAvatar, ours ? (LONG)e->avatar : 0);
    InterlockedExchange(&g_heldGun, ours ? (LONG)e->entity : 0);
    InterlockedExchange(&g_heldGunNow, ours ? (LONG)e->entity : 0);
}

/* ---- every frame: charge, shot, burn, gauges, the study's windows ------------------------------------------------------ */
static uint32_t g_burned[16]; static int g_burnedAt;
static uint32_t g_spentIn;      /* 0.1.11: the gun whose spent battery is still in it (kept across putting it away) */
static int Burned(uint32_t gun) { for (int i = 0; i < 16; i++) if (g_burned[i] == gun) return 1; return 0; }
static int Map(HfMod* mod, uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20]; uint64_t buckets; uint32_t capacity, empty, multiplier;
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
#include "tl_mates.h"     /* 0.1.37 co-op: teammates' guns and shots */
/* your own gun (and every shot's effects) */
static void GunTick(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod);
    static uint32_t lastGun; static int32_t lastIn = -99; static float holdMax, still, prevT, sinceShot = 99.0f; static int heldLogged, releasePending, charging, readyPlayed;
    static float releaseT, releaseWait, lastFill[TL_GAUGES] = {-1.0f, -1.0f, -1.0f}, burnRefresh, soundReport;
    static uint32_t lastRef; static int batState = BAT_FRESH, ejected, inserted, booped, thrown, rlStance = -1; static LONG64 reloadSeen;
    static int busySeen, busyWas = -2; static float busyFor;   /* 0.1.16: the game's reload seen busy this reload (cancel = it stops before our end) */
    static LONG canSeen; static int stalled, prone; static float proneUp, proneLook;   /* 0.1.37: the stock battery's spawns before this reload; a reload begun lying down */
    static LONG passedSeen, heldSeen; static float heldTc = -1.0f;   /* 0.1.18: when (clip s) the game's refill came this reload */
    g_tickThread = GetCurrentThreadId();
    if (g_rmPassed != passedSeen) { passedSeen = g_rmPassed; if (g_rmLines++ < 40) hf->log(mod, "reload: the game's refill of your gun went straight through (%s)", g_rmWhy == 1 ? "not during our clip, or after the seat" : g_rmWhy == 2 ? "it came on another thread than ours: not safe to hold" : "its manager is not the one we know: not safe to hold"); }
    { static LONG skipSeen; if (g_spawnSkips != skipSeen) { skipSeen = g_spawnSkips; if (g_rmLines++ < 40) hf->log(mod, "reload: the stock canister spawned (ignored: our clip began at the game's reload start)"); } }
    { static LONG dropSeen; if (g_rmDropped != dropSeen) { dropSeen = g_rmDropped; hf->log(mod, "reload: the refill of the reload you left by getting up came and was dropped"); } }
    if (g_rmHeldN != heldSeen) { heldSeen = g_rmHeldN; if (g_rmLines++ < 40) hf->log(mod, "reload: the game's refill came and is HELD until the battery seats"); }
    ULONGLONG now = GetTickCount64();
    if (dt > 0.1f) dt = 0.1f;
    ShotTick(mod); g_relayLeft = TL_RELAY_PER_TICK;
    for (g_who = 0; g_who < TL_SEATS; g_who++)        /* 0.1.37: yours, then the teammates' (nothing on: a few tests) */
    {
        RelayTick(mod);
        WideRetry(mod, dt);
        PickTick(mod);                                /* 0.1.33: held outer hits that nothing nearer replaced */
        LookWakeTick(mod, dt > 0.1f ? 0.1f : dt);
        LookLingerTick(mod, dt > 0.1f ? 0.1f : dt);   /* 0.1.14 lingering beam pulses */
    }
    g_who = 0;
    {
        TlWin done; int close = 0;
        WinLock();
        if (tl_win_due(&g_win, now)) { done = g_win; close = 1; g_win.open = 0; }
        WinUnlock();
        if (close) WinLog(mod, &done);
    }
    if (TL_OWN_SOUNDS && (soundReport += dt) > 0.5f) { soundReport = 0.0f; TlSoundReport(hf, mod); }
    LookWarm(mod, now);
    if (!g_roundOk && g_dataIn) { static ULONGLONG lastTry; if (now - lastTry > 1000u) { lastTry = now; EnsureRound(mod, "tick"); } }
    {
        static double clock;
        if (dt > 0.0f && dt < 5.0f) clock += dt;
        if (g_weapon != 0) { hgi_set(mod, &g_iconGround, (uint64_t)g_weapon, clock); hgi_hud_set(mod, &g_iconHud, (uint64_t)g_weapon, clock); }   /* cheap: each looks every 2 s */
    }
    if (NodesReady(mod)) { for (g_who = 0; g_who < TL_SEATS; g_who++) { LanceTick(mod, dt); ThrowTick(mod, dt); } g_who = 0; ArmHook(mod); }
    ArmTick(mod);
    uint32_t gun = (uint32_t)g_heldGun;
    {   /* 0.1.11 (user 12-17: "ditching the battery once when going down into crouch ... reload hitches"): the game's held-weapon
         * event can drop to nothing for a moment (stance changes): only an absence longer than TL_HELD_GRACE_S puts the gun away */
        static uint32_t steady; static float goneFor; static int flickLines;
        if (gun == 0 && steady != 0 && goneFor < TL_HELD_GRACE_S) { goneFor += dt; gun = steady; }
        else
        {
            if (gun != 0 && gun == steady && goneFor > 0.0f && flickLines++ < 20) hf->log(mod, "held: the gun left the hands for %.2f s and came back: nothing reset", (double)goneFor);
            if (gun != 0) goneFor = 0.0f;
            steady = gun;
        }
    }
    if (gun != lastGun)
    {
        if (charging && TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_CHARGE, 0.0f, 1);
        if (charging && lastGun != 0) hf->log(mod, "charge: the gun was put away while charging (held %.2f s): the charge is dropped", (double)holdMax);   /* 0.1.20: proves a swap cancels */
        ArmStop(mod, "the gun is put away"); rlStance = -1;
        lastGun = gun; lastIn = -99; holdMax = 0.0f; heldLogged = 0; releasePending = 0; lastRef = 0; charging = 0; readyPlayed = 0;
    }
    if (gun == 0) { GpTarget(mod, 0); RingSet(0.0f); return; }
    /* the charge: the game's own (the WeaponCharge manager's live row of this gun: +0x40 rows of 40 bytes, +4 the seconds held now) */
    float t = 0.0f;
    {
        uintptr_t ch = (uintptr_t)hf_global_WeaponCharges(mod); uint32_t ci = 0; uint64_t rows = 0;
        int have = ch && Map(mod, ch + 0x20u, gun, &ci) && ci < 0x10000u && Rd(mod, ch + 0x40u, &rows, 8) && Rd(mod, (uintptr_t)rows + (uintptr_t)ci * 40u + 4u, &t, 4) && t >= 0.0f && t < 7200.0f;
        if (!have) t = 0.0f;
        if (t != prevT || t <= 0.0f) still = 0.0f; else if (still < 9.0f) still += dt;
        prevT = t;
        if (still >= 0.25f) t = 0.0f;              /* a time that stands still is not a hold (the row keeps its last value) */
    }
    HfFn_MagazineRounds rounds = hf_fn_MagazineRounds(mod); void* weapons = (void*)hf_global_WeaponManager(mod);
    int32_t in = rounds != NULL && weapons != NULL ? rounds(weapons, gun) : -1;
    int shot = lastIn != -99 && tl_shot(lastIn, in) && (holdMax > 0.0f || releasePending);   /* a charge let go, not any drop */
    if (in != lastIn && lastIn != -99) hf->log(mod, "battery: %d shot(s) in the gun (was %d)%s", in, lastIn, shot ? ": a SHOT left" : in > lastIn ? ": a fresh battery is in" : "");
    /* the game puts the fresh battery in ~1.5 s after the reload starts (played 12-16): a running clip plays on to its end */
    if (lastIn != -99 && in > lastIn && in > 0 && g_reloadAt == 0) batState = BAT_FRESH;
    if (lastIn == -99 && in >= 0) { batState = in > 0 ? BAT_FRESH : (gun == g_spentIn ? BAT_BURNT : BAT_EMPTY); if (batState == BAT_BURNT) thrown = 0; }   /* picked up (or after a drop): as it is;
                                                                                    0.1.11: a gun put away with its spent battery still has it */
    g_spentIn = batState == BAT_BURNT && !thrown ? gun : (g_spentIn == gun ? 0u : g_spentIn);
    lastIn = in;
    /* sounds of the charge */
    if (t > 0.0f && in > 0)
    {
        if (!charging) { charging = 1; readyPlayed = 0; if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_CHARGE, 1.0f, 0); }
        if (t >= TL_CHARGE_S && !readyPlayed) { readyPlayed = 1; if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_READY, 1.0f, 0); }
    }
    if (t > 0.0f)
    {
        if (t > holdMax) holdMax = t;
        releasePending = 0;
        if (t >= 10.0f && !heldLogged) { heldLogged = 1; hf->log(mod, "held %.1f s at full: no blast (safe hold)", (double)t); }
    }
    else if (holdMax > 0.0f && !releasePending) { releasePending = 1; releaseT = holdMax; releaseWait = 0.0f; }
    uintptr_t unit = 0; uint32_t ref = NodesReady(mod) ? OurUnit(mod, gun, &unit) : 0;
    RingSet(t > 0.0f && in > 0 && !shot && !TlInSight(mod, ref) ? t / TL_CHARGE_S : 0.0f);   /* the crosshair ring (tl_hud.h); 0.1.11: not in the sight (tl_view.h) */
    GpTarget(mod, ref);                                      /* the solve poses this gun's parts (or none) */
    if (shot)
    {
        int v = (int)g_variant;
        InterlockedExchange(&g_shotVariant, v); InterlockedIncrement(&g_shotN); g_shotAt = now; g_otherLines = 0; sinceShot = 0.0f;
        if (g_reloadAt != 0) { InterlockedExchange64(&g_reloadAt, 0); ArmStop(mod, "a shot ends the reload clip"); rlStance = -1; }
        float held = holdMax > 0.0f ? holdMax : releaseT;   /* before the reset below: a blast is no shot */
        hf->log(mod, "shot %ld: held %.2f s, round V%d", (long)g_shotN, (double)held, v + 1);
        holdMax = 0.0f; releasePending = 0; heldLogged = 0; batState = BAT_BURNT; thrown = 0;
        if (TL_OWN_SOUNDS) { TlSound(hf, mod, TL_SND_CHARGE, 0.0f, 1); if (held < TL_HOLD_LIMIT_S - 0.08f) TlSound(hf, mod, TL_SND_FIRE, 1.0f, 0); }   /* a blast has its own sound */
        charging = 0;
        InterlockedExchange64(&g_shotAtTick, (LONG64)GetTickCount64());   /* 0.1.21 kill log */
        if (!Burned(gun)) { g_burned[g_burnedAt++ & 15] = gun; hf->log(mod, "burn: gun %u is burned from now on", gun); }
        float W[16];
        if (held >= TL_HOLD_LIMIT_S - 0.08f) hf->log(mod, "shot %ld: held %.2f s = the overcharge blast took the battery: no lance, no wide hit", (long)g_shotN, (double)held);
        else if (ref && FxWorld(mod, ref, TL_BOSS, W))
        {
            V3 muzzle = XPt(W, v3(TL_MUZZLE_X, TL_MUZZLE_Y, TL_MUZZLE_Z)), dir = vnorm(Row(W, 1)), up = vnorm(Row(W, 2));
            LanceStart(mod, muzzle, dir, up);                     /* sets the shot's line (the one-hit list needs it) and flies our lance */
            LookShot(mod, (long)g_shotN, muzzle, dir, up, g_lance.stop);   /* 0.1.13: effects round the lance (tl_look.h) */
            LookHaze(mod, W);                                      /* 0.1.13: heat haze off the back end */
            ShotAsk(mod, 120, "lance", "0.12 s after a shot: the lance in flight");
            ShotAsk(mod, 1300, "after-shot", "1.3 s after a shot: the lance fading, the gun's charred back");
            NetShot(mod, gun, muzzle, dir, up, g_shotN);          /* 0.1.37: the teammates are told; joined, the host fires what hurts */
            InterlockedExchange(&g_wideOut, 0); PickStart();      /* 0.1.33 */
            InterlockedExchange(&g_lineShot, g_shotN);            /* the one-hit list and the hit count follow this line */
            WideFire(mod, v, muzzle, dir, up);
            RelayStart(mod, v, muzzle, dir, up);
        }
        else hf->log(mod, "shot %ld: the gun's pose does not read: no lance, no wide hit this time", (long)g_shotN);
        if (TL_PIERCE_STUDY && g_roundOk) PointAt(mod, (v + 1) % TL_VARIANTS, "next shot");
    }
    else if (releasePending)
    {
        releaseWait += dt;
        if (releaseWait > 0.5f)
        {
            hf->log(mod, "let go at %.2f s: no shot, battery kept (%d shot(s) in the gun)", (double)releaseT, in);
            releasePending = 0; holdMax = 0.0f; heldLogged = 0;
            if (charging && TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_CHARGE, 0.0f, 1);
            charging = 0;
        }
    }
    if (sinceShot < 99.0f) sinceShot += dt;
    if (!ref) return;
    /* the reload: from the magazine unit's spawn (anim/reload.py's frames) */
    LONG64 ra = g_reloadAt; float f = -1.0f;
    if (ra != 0)
    {
        float Wr[16];
        if (ra != reloadSeen && isfinite(g_reloadPos[0]) && FxWorld(mod, ref, TL_BOSS, Wr))
        {
            /* the spawn's pose comes relative to the gun it attaches to (played 12-16: "202 m away" was the gun's distance from
             * the map's origin): such a pose cannot tell whose reload it is, so then OUR gun being empty decides */
            V3 p = v3(g_reloadPos[0], g_reloadPos[1], g_reloadPos[2]), d = vsub(p, Row(Wr, 3));
            int local = vdot(p, p) < 9.0f, mine = local ? in == 0 : vdot(d, d) <= 16.0f;
            static int poseLines; if (poseLines++ < 6) hf->log(mod, "reload: the battery unit's pose (%.2f %.2f %.2f) is %s; %d shot(s) in your gun: %s",
                (double)p.x, (double)p.y, (double)p.z, local ? "relative to its gun" : "a world place", in, mine ? "yours" : "not yours");
            if (!mine)
            {
                static int farLines; if (farLines++ < 6) hf->log(mod, "reload: a battery unit spawned %.1f m from your gun (another Helldiver's): not yours", (double)sqrtf(vdot(d, d)));
                reloadSeen = ra; InterlockedCompareExchange64(&g_reloadAt, 0, ra); ra = 0;
            }
        }
        if (ra != 0 && ra != reloadSeen)
        {
            reloadSeen = ra; ejected = inserted = booped = 0; busySeen = 0; busyFor = 0.0f; busyWas = -2; heldTc = -1.0f;
            canSeen = g_spawnSkips; stalled = 0; proneUp = proneLook = 0.0f; InterlockedExchange(&g_rmDrop, 0);   /* 0.1.37 */
            g_rmLines = 0;   /* 0.1.20: the reload lines count per reload (0.1.19's 40 for the whole mission hid a cut-short reload) */
            if (ArmTime() >= 0.0f)
            {   /* 0.1.20 (played 0.1.19: "bug during 2nd stage reload where animation does the eject battery and doesnt load the new
                 * battery"): a new reload while our clip still ran kept the OLD clip (ArmBegin lets a running one go on); the old
                 * one ends now and the new one plays its own clip (stage B when the battery is out) */
                HfFn_WeaponReloadBusy bf = hf_fn_WeaponReloadBusy(mod);
                hf->log(mod, "reload: a new reload while our clip of the last one runs (%.2f s in; the game busy: %d): the old clip ends", (double)ArmTime(), bf ? (int)(bf(0, gun) != 0) : -1);
                ArmStop(mod, "a new reload started");
            }
            if (g_rmHeld.on) { g_rmHeld.on = 0; if (g_rmLines++ < 40) hf->log(mod, "reload: an old held refill dropped at a new reload's start"); }
            hf->log(mod, "reload: started (battery %s): %s", batState == BAT_BURNT ? "burnt" : batState == BAT_EMPTY ? "gone" : "fresh",
                TL_TWO_STAGE && batState == BAT_EMPTY ? "STAGE B (the gun is empty: fetch + seat)" : "the full reload");
            rlStance = ArmBegin(mod, (uint32_t)g_heldAvatar, TL_TWO_STAGE && batState == BAT_EMPTY); prone = rlStance < 0 && g_armProne;
            {   /* photos: the clip's battery is out ~1.0 s, the hand at the bay ~2.4 s, the battery seated 3.4 s (frame 103) */
                const char* st = rlStance == TL_RL_SLOT_FULL ? "full" : rlStance == TL_RL_SLOT_B ? "stageB" : "game";   /* 0.1.18: slots are stages now */
                char t[40], w[96];
                snprintf(t, sizeof t, "reload-%s-kick", st); snprintf(w, sizeof w, "reload (%s clip) 0.5 s: the spent battery thrown (one only?)", st); ShotAsk(mod, 500, t, w);
                snprintf(t, sizeof t, "reload-%s-mid", st); snprintf(w, sizeof w, "reload (%s clip) 1.7 s: crouched, before the fresh battery (a second one?)", st); ShotAsk(mod, 1700, t, w);
                snprintf(t, sizeof t, "reload-%s-out", st); snprintf(w, sizeof w, "reload (%s clip) 1.0 s: the spent battery coming out", st); ShotAsk(mod, 1000, t, w);
                snprintf(t, sizeof t, "reload-%s-hand", st); snprintf(w, sizeof w, "reload (%s clip) 2.4 s: the fresh battery in the hand at the bay", st); ShotAsk(mod, 2400, t, w);
                snprintf(t, sizeof t, "reload-%s-in", st); snprintf(w, sizeof w, "reload (%s clip) 3.5 s: the battery seated", st); ShotAsk(mod, 3500, t, w);
            }
        }
        if (ra != 0) f = (float)((double)(now - (ULONGLONG)ra) / 1000.0) * RL_FPS;
        if (f >= 0.0f && prone && in == 0 && TL_TWO_STAGE && (proneLook += dt) >= 0.1f)
        {   /* 0.1.37 (user 12-26: "reload can be done walking if started prone and skipped"): the game roots you only as a reload starts. Begun
             * lying down it ran on when you got up; now getting up before the battery is in ends it, as sprinting ends a kneeling one */
            float h = ArmHeight(mod, (uint32_t)g_heldAvatar), step = proneLook; proneLook = 0.0f;
            if (tl_rise(&proneUp, h, TL_PRONE_BELOW, step))
            {
                hf->log(mod, "reload: begun lying down, you got up %.2f s in (shoulder %.2f m): cancelled, its refill will be dropped (gun empty, spare kept)", (double)(f / RL_FPS), (double)h);
                prone = 0; InterlockedExchange(&g_rmDrop, 1); InterlockedExchange64(&g_reloadAt, 0); f = -1.0f;
            }
        }
        if (f > RL_END + 30.0f) { f = -1.0f; InterlockedExchange64(&g_reloadAt, 0); if (in > 0) batState = BAT_FRESH; }
    }
    /* 0.1.16: ff = the full motion's frame the clip shows (stage B runs the fetch faster); events, clamps, slides read it */
    float tc = f >= 0.0f ? f / RL_FPS : -1.0f, ff = f >= 0.0f && rlStance >= 0 ? TlRlFullFrame(rlStance, tc) : f, gate = 0.0f;
    if (f >= 0.0f && rlStance >= 0 && TL_TWO_STAGE)
    {   /* cancel: the game's reload stops (sprint, dive) before our clip ends; the battery is not in: drop the held refill */
        HfFn_WeaponReloadBusy busyFn = hf_fn_WeaponReloadBusy(mod);
        int busy = busyFn != NULL ? busyFn(0, gun) != 0 : -1;
        if (busy == 1) { busySeen = 1; busyFor += dt; }
        if (g_rmHeld.on && heldTc < 0.0f) heldTc = tc;   /* 0.1.18: the clip time the game's refill came (this tick or the one before) */
        if (busy != busyWas) { if (g_rmLines++ < 40) hf->log(mod, "reload: the game says its reload is %s at %.2f s (full frame %.0f)", busy == 1 ? "BUSY" : busy == 0 ? "not busy" : "unreadable", (double)tc, (double)ff); busyWas = busy; }
        /* a "not busy" within 0.4 s of the game's refill is the game finishing its own reload there, not a sprint: then we cannot
         * tell a cancel any more, so the held refill is made at the seat as usual (logged) */
        int atRefill = g_rmHeld.on && GetTickCount64() - g_rmHeldAt < 400u;
        if (rlStance >= 0 && tl_rl_stalled(rlStance == TL_RL_SLOT_B, g_spawnSkips != canSeen, g_rmHeld.on || heldTc >= 0.0f, tc) && !stalled)
        {   /* 0.1.37: the game says it reloads, but nothing of its reload runs (12-26 19:16:23): our clip played on to its end while you could walk */
            stalled = 1;
            if (g_rmLines++ < 40) hf->log(mod, "reload: the game's own reload is not running (no battery of its own after %.2f s): our clip stops here; the old battery is %s", (double)tc, batState == BAT_EMPTY ? "out: press reload again for the new one" : "still in");
            ArmStop(mod, "the game's reload does not run"); InterlockedExchange64(&g_reloadAt, 0); f = ff = tc = -1.0f; rlStance = -1;
        }
        else if (tl_never_busy(busy, busySeen, busyFor, tc))
        {   /* 0.1.19: StartReload came but the game never reloaded (full gun, no spare): no clip */
            if (g_rmLines++ < 40) hf->log(mod, "reload: the game never became busy (%.2f s): no reload, clip stopped", (double)tc);
            g_rmHeld.on = 0; ArmStop(mod, "the game did not reload"); InterlockedExchange64(&g_reloadAt, 0); f = ff = tc = -1.0f; rlStance = -1;
        }
        else if (busy == 0 && busySeen && g_rmHeld.on && tl_rl_game_ended2(tc, heldTc, TlRlEnd(rlStance)) && busyFor < 99.0f)
        {   /* 0.1.18: the game finished its own (shorter) reload; ours goes on and the held refill is made at the seat */
            busyFor = 99.0f; busySeen = 0;
            if (g_rmLines++ < 40) hf->log(mod, "reload: the game finished its own reload at %.2f s (its refill came at %.2f s): ours goes on, refill at the seat", (double)tc, (double)heldTc);
        }
        if (busy == 0 && busySeen && atRefill && busyFor < 99.0f) { busyFor = 99.0f; busySeen = 0; if (g_rmLines++ < 40) hf->log(mod, "reload: the game ended its reload at its refill: no cancel watch for this reload"); }
        if (busy == 0 && busySeen && busyFor > 0.3f && tc < TlRlEnd(rlStance) - 0.3f && ff < RL_REFILL_F)
        {
            if (g_rmLines++ < 40) hf->log(mod, "reload: the game's reload stopped %.2f s in (full frame %.0f, battery %s): cancelled, %s", (double)tc, (double)ff,
                batState == BAT_EMPTY ? "out" : batState == BAT_BURNT ? "still in" : "fresh", g_rmHeld.on ? "its held refill dropped (gun empty, spare kept)" : "no refill had come");
            g_rmHeld.on = 0; ArmStop(mod, "the game's reload was cancelled"); InterlockedExchange64(&g_reloadAt, 0); f = ff = tc = -1.0f; rlStance = -1;
            if (in > 0) { batState = BAT_FRESH; if (g_rmLines++ < 40) hf->log(mod, "reload: ...but the gun has %d shot(s) in it: shown loaded", in); }
        }
        else if (busy == 0 && busySeen && busyFor > 0.3f && tc < TlRlEnd(rlStance) - 0.3f && ff >= RL_REFILL_F && !g_rmHeld.on && ArmTime() >= 0.0f)
        {   /* stopped after the seat (the refill is made): the arms let go, the battery stays in */
            if (g_rmLines++ < 40) hf->log(mod, "reload: the game's reload stopped %.2f s in (full frame %.0f), after the seat: arms let go, battery in", (double)tc, (double)ff);
            ArmStop(mod, "the game's reload stopped after the seat"); InterlockedExchange64(&g_reloadAt, 0); f = ff = tc = -1.0f; rlStance = -1; batState = BAT_FRESH;
        }
    }
    g_rmHold = TL_TWO_STAGE && f >= 0.0f && rlStance >= 0 && ff < RL_REFILL_F;
    if (g_rmHeld.on && !g_rmHold)
    {   /* the battery is seated (or the clip is not ours to wait for): the refill now */
        g_rmHeld.on = 0;
        if (g_rmLines++ < 40) hf->log(mod, "reload: battery seated at %.2f s (full frame %.0f): the held refill made now", (double)tc, (double)ff);
        if (g_rmOrig && g_rmHeld.weapon == gun) g_rmOrig(g_rmHeld.rcx, g_rmHeld.weapon, g_rmHeld.r8, g_rmHeld.r9);
    }
    if (f >= 0.0f && rlStance >= 0 && ArmTime() >= 0.0f) gate = TlRlGateAt(rlStance, tc);
    if (f >= 0.0f)
    {
        float f = ff;   /* the events below read the full motion */
        int sideLd = rlStance >= 0 && rlStance < TL_RL_STANCES && kRlSide[rlStance] && TL_SIDE_KICK;   /* 0.1.15 side kick; 0.1.16: off (back kick, user) */
        if (f >= (sideLd ? (float)TL_RL_SIDE_KICK - 2.0f : 11.0f) && !ejected) { ejected = 1; if (TL_OWN_SOUNDS && batState == BAT_BURNT) TlSound(hf, mod, TL_SND_EJECT, TL_SOUND_RELOAD_GAIN, 0); }
        if (f >= 98.0f && !inserted) { inserted = 1; if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_INSERT, TL_SOUND_RELOAD_GAIN, 0); }
        if (f >= 106.0f && !booped) { booped = 1; if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_READY, TL_SOUND_BOOP_GAIN, 0); }   /* 0.1.14: "boop of approval" once the latches close */
        if (batState == BAT_BURNT && !thrown && RlOldSlide(sideLd ? f - (float)(TL_RL_SIDE_KICK - RL_KICK) : f) > (sideLd ? TL_RL_SIDE_OUT : RL_OUT))
        {
            float W[16]; thrown = 1; batState = BAT_EMPTY;
            if (FxWorld(mod, ref, TL_BOSS, W)) ThrowStart(mod, W, sideLd);
        }
    }
    GunParts(mod, ref, ff, batState, rlStance, gate, Burned(gun));
    g_batEmpty = batState == BAT_EMPTY;
    if (f >= 0.0f && rlStance >= 0 && ArmTime() >= 0.0f)
    {
        /* the clip runs: the fresh battery follows the left hand (tl_reload_data.h), not the plain slide; its handle rides it */
        float o[12]; int vis = TlRlBattNode(rlStance, tc, kBattPivot, o);
        float s = vis ? 1.0f : 0.001f;
        GpPose(ref, GP_BATT, o, v3(o[9], o[10], o[11]), v3(s, s, s));
        GpHandle(ref, o, v3(o[9], o[10], o[11]), TlRlHdropAt(rlStance, tc), vis);
    }
    else if (f < 0.0f) rlStance = -1;
    if (ref != lastRef) { lastRef = ref; for (int k = 0; k < TL_GAUGES; k++) lastFill[k] = -1.0f; burnRefresh = 0.0f; }
    float cf = in > 0 ? tl_charge_fill(t, TL_CHARGE_S) : 0.0f;
    float fill[TL_GAUGES]; for (int k = 0; k < TL_GAUGES; k++) fill[k] = -1.0f;   /* 0.1.16: the label (no gauge) stays -1 */
    fill[0] = cf >= 1.0f ? 1.0f : cf * 0.985f; fill[1] = cf;   /* RDY lights only at full; the burn is no gauge (0.1.4) */
    {   /* the back end red-hot (node tl_heat) for TL_BURN_COOL_S after a shot, then cooling embers (tl_warm, 0.1.14) for TL_WARM_S, then
         * the soot alone. 0.1.14: both are smooth per-corner glow on the gun's own back-end faces, above the soot (build_tl.py) */
        static const float i9[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; static const float pv[3] = TL_PIVOT_HEAT, pw[3] = TL_PIVOT_WARM; static int wasStage = -1; static uint32_t heatRef;
        /* 0.1.20: both heat screens show while the gun cools (the hot one over the cooling one); their fills do the rest */
        int stage = sinceShot < TL_HEAT_COOL_S ? 1 : 0;
        fill[TL_GAUGE_HOT] = tl_burn_fill(sinceShot, TL_HEAT_HOT_S); fill[TL_GAUGE_COOL] = tl_heat_cool_fill(sinceShot, TL_HEAT_COOL_S);
        if (stage != wasStage || ref != heatRef)
        {
            float sh = stage ? 1.0f : 0.001f, sw = sh;
            GpPose(ref, GP_HEAT, i9, v3(pv[0], pv[1], pv[2]), v3(sh, sh, sh)); GpPose(ref, GP_WARM, i9, v3(pw[0], pw[1], pw[2]), v3(sw, sw, sw));
            wasStage = stage; heatRef = ref;
        }
    }
    for (int k = 0; k < TL_GAUGES; k++) if (fabsf(fill[k] - lastFill[k]) < 0.002f) fill[k] = -1.0f;
    int anyFill = 0; for (int k = 0; k < TL_GAUGES; k++) anyFill |= fill[k] >= 0.0f;   /* 0.1.20: the heat screens too */
    if (anyFill)
        if (GaugeSet(mod, ref, fill)) for (int k = 0; k < TL_GAUGES; k++) if (fill[k] >= 0.0f) lastFill[k] = fill[k];
    {   /* 0.1.37: how it stands, for the teammates (NetState sends it) */
        float into = f >= 0.0f ? (rlStance >= 0 ? tc : f / RL_FPS) : -1.0f;
        g_my.gun = NetTogether() ? NetIdOf(mod, gun) : TL_NO_NET; g_my.bat = (uint8_t)batState; g_my.flags = (uint8_t)((Burned(gun) ? TL_FLAG_BURNED : 0u) | (t > 0.0f && in > 0 ? TL_FLAG_CHARGING : 0u));
        g_my.charge = t > 0.0f && t < 7200.0f ? t : 0.0f; g_my.since = sinceShot < 99.0f ? sinceShot : 99.0f; g_my.reload = into > 12.0f ? 12.0f : into;
        g_my.stage = (uint8_t)(f < 0.0f ? TL_RLS_NONE : rlStance == TL_RL_SLOT_B ? TL_RLS_B : rlStance == TL_RL_SLOT_FULL ? TL_RLS_FULL : TL_RLS_GAME); g_my.shot = (uint16_t)g_shotN;
    }
    if (Burned(gun) && (burnRefresh -= dt) <= 0.0f) { burnRefresh = 2.0f; BurnShow(mod, ref, unit, 1.0f); }
    else if (!g_gpSolve && g_ndUpdate != NULL && g_ndWorld != NULL) { uintptr_t w = g_ndWorld(); if (w) g_ndUpdate(w, unit); }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user; float d = dt > 0.0f && dt < 1.0f ? dt : 0.0f;
    g_who = 0; NetClock(mod, d); MatesTick(mod, d);      /* 0.1.37 co-op; alone: only the look at the lobby four times a second */
    NetClearMine(); GunTick(mod, dt);
    if (g_net.on) NetState(mod, d);
}

/* ---- re-checks of the round ------------------------------------------------------------------------------------------- */
static void MissionStarted(HfMod* mod, const HfStateEvent* e, void* user)
{
    (void)e; (void)user;
    EnsureRound(mod, "mission start");
    memset(g_burned, 0, sizeof g_burned);
    TlViewReset();
    for (int k = 0; k < TL_SEATS; k++) { g_lanceS[k].on = 0; g_throwS[k].on = 0; g_lanceCopyS[k].ref = 0; g_throwCopyS[k].ref = 0; }   /* copies of the last mission's world are gone */
    if (TL_OWN_SOUNDS) { char s[160]; TlSoundState(s, sizeof s); HF_API(mod)->log(mod, "sounds: %s", s); }
}
static void PlayerSpawned(HfMod* mod, const HfPlayerEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "a player dropped in"); }

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17) return 1;
    g_mod = mod;
    const int nv = TL_PIERCE_STUDY ? TL_VARIANTS : 1;
    for (int i = 0; i < TL_VARIANTS; i++)
    {
        char dn[64], pn[64];
        snprintf(dn, sizeof dn, "cookie_throughline_damage_v%d", i + 1); snprintf(pn, sizeof pn, "cookie_throughline_round_v%d", i + 1);
        if (i >= nv) { g_damage[i] = g_damage[0]; g_round[i] = g_round[0]; g_wide[i] = g_wide[0]; g_wideDamage[i] = g_wideDamage[0]; continue; }
        HfDamage damage = {sizeof damage}; damage.base = HF_DAMAGE_RS422_RAILGUN; damage.name = dn;
        g_damage[i] = hf->add_damage(mod, &damage);
        HfProjectile r = {sizeof r}; r.base = ROUND_BASE; r.name = pn; r.damage = g_damage[i]; r.visual_from = TL_LANCE_FX ? TL_WIDE_LOOK : ROUND_LOOK;   /* 0.1.12: no Epoch burst (tl_look.h dresses the lance) */
        g_round[i] = g_damage[i] != 0 ? hf->add_projectile(mod, &r) : 0;
        if (g_round[i] == 0) { hf->log(mod, "round V%d was not added (damage %u): %s; nothing else is", i + 1, g_damage[i], hf->last_log(mod)); return 1; }
        if (TL_WIDE)
        {
            char wdn[64], wpn[64];
            snprintf(wdn, sizeof wdn, "cookie_throughline_wide_damage_v%d", i + 1); snprintf(wpn, sizeof wpn, "cookie_throughline_wide_round_v%d", i + 1);
            HfDamage wd = {sizeof wd}; wd.base = HF_DAMAGE_RS422_RAILGUN; wd.name = wdn;
            g_wideDamage[i] = hf->add_damage(mod, &wd);
            HfProjectile w = {sizeof w}; w.base = ROUND_BASE; w.name = wpn; w.damage = g_wideDamage[i]; w.visual_from = TL_WIDE_LOOK;
            g_wide[i] = g_wideDamage[i] != 0 ? hf->add_projectile(mod, &w) : 0;
            if (g_wide[i] == 0) hf->log(mod, "wide round V%d was not added: %s; the shot hits along the lance's line only", i + 1, hf->last_log(mod));
        }
    }
    LookAdd(mod);   /* 0.1.12 look study (tl_look.h) */
    NetInit(mod);
    g_weaponDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/throughline/weapon", .base = HF_ENTITY_PLAS45_EPOCH,
        .unit = "cookie/throughline/gun", .own_all = 1, .title = "Throughline", .designation = TL_DESIGNATION, .description = kDescription};
    g_weapon = hf->register_entity(mod, &g_weaponDef);
    if (g_weapon != 0)
    {
        g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/throughline/rack", .base = EPOCH_RACK, .own_all = 1, .title = "Throughline",
            .designation = TL_DESIGNATION, .description = kDescription};
        g_rack = hf->register_entity(mod, &g_rackDef);
    }
    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (section == 0) hf->log(mod, "the \"%s\" heading was refused: the Throughline stays under the support weapons", NEW_HEADING_TITLE);
    if (g_rack != 0)
    {
        g_payload[0] = g_rack; g_payload[1] = SUPPORT_HELLPOD;
        HfStratagem s = {sizeof s};
        s.base = HF_STRATAGEM_PLAS45_EPOCH;        /* its package loads too: the gun's unit, animations, the plasma look */
        s.name = "cookie/throughline/stratagem";
        s.title = TL_TITLE; s.description = kDescription; s.code = TL_CODE; s.icon = "cookie/throughline/icons/throughline"; s.cooldown = TL_COOLDOWN;   /* images/throughline.png (icon session, T2) */
        s.payload = g_payload; s.payload_count = 2;
        s.loads_item = HF_ITEM_RS422_RAILGUN;      /* the round's package for the mission */
        s.selection_category = section; s.selection_order = TL_ORDER;
        s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_ANTI_TANK | HF_TRAIT_CHARGE;
        g_editorEntities[0].entity = g_weapon; g_editorEntities[0].like = HF_ENTITY_PLAS45_EPOCH;
        s.editor_like = HF_STRATAGEM_PLAS45_EPOCH; s.editor_entities = g_editorEntities;
        g_stratagem = hf->add_stratagem(mod, &s);
    }
    hf->log(mod, "PLAS-60 Throughline: weapon %016llx, rack %016llx, stratagem type %u (0: not added), rounds %u %u %u %u, damage %u %u %u %u (pierce study %s)",
        (unsigned long long)g_weapon, (unsigned long long)g_rack, g_stratagem, g_round[0], g_round[1], g_round[2], g_round[3], g_damage[0], g_damage[1], g_damage[2], g_damage[3],
        TL_PIERCE_STUDY ? "on: the four rounds take turns" : "off");
    if (g_stratagem == 0) return 1;
    g_ourOptic = hf->resource_hash("cookie/throughline/optic"); g_batteryGone = hf->resource_hash("cookie/throughline/battery_gone"); g_ourGunUnit = hf->resource_hash("cookie/throughline/gun");
    int a = hf_hook_SpawnEntity(mod, SpawnEntityHook, &g_spawnEntity, 0), b = hf_hook_WorldSpawnUnit(mod, SpawnUnitHook, &g_spawnUnit, 0);
    hf->log(mod, "spawn hooks: SpawnEntity %d, WorldSpawnUnit %d (0 = in place)", a, b);
    if (TL_TWO_STAGE)
    {
        int c = hf_hook_ReloadMagazine(mod, ReloadMagazineHook, &g_rmOrig, 0), d = hf_hook_StartReload(mod, StartReloadHook, &g_srOrig, 0);
        hf->log(mod, "two-stage reload hooks: ReloadMagazine %d, StartReload %d (0 = in place)", c, d);
        if (c != 0) g_rmOrig = NULL;
    }
    int refused = hf_on_mission_start(mod, MissionStarted, NULL, 0) + hf_on_player_spawn(mod, PlayerSpawned, NULL, 0) + hf_on_weapon(mod, HeldChanged, NULL, 0)
        + hf_on_game_thread(mod, Tick, NULL) + hf_on_damage(mod, OnDamage, NULL, 0) + hf_on_kill(mod, OnKill, NULL, 0) + (TL_WIDE ? hf_on_damage_pre(mod, OnDamagePre, NULL, 0) : 0);
    if (refused) hf->log(mod, "%d of the 6 subscriptions were refused", refused);
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    RingRegister(mod);
    TlViewRegister(mod);
    return 0;
}
