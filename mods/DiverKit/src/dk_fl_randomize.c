/* Randomize (original lines 4318-4634): a random loadout from owned, selectable equipment, with the original's
 * private generator, stratagem slot reservations and exclusion lists. */
#include "dk_fl.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define GROUP_MASK 0x700000
/* Random-only reservations, separate from the game's three exclusion bits. Stable catalog keys, never build-dependent
 * enum numbers or localized names. */
#define SUPPORT_SLOT 0x800000
#define BACKPACK_SLOT 0x1000000
static const char* const support_only[] = {"LightMachinegun", "Machinegun", "Heavy_Mg", "Sniper", "Flamethrower", "GrenadeLauncher",
    "GrenadeLauncherTactical", "Cover_Grenade_Launcher", "Railgun", "LaserCannon", "LaserPulseCannon", "ArcThrower", "Chem_Gun",
    "Melee_Chainsaw_Greatsword", "Melee_Sledge_Hammer", "Melee_Flag", NULL};
/* Disposable weapons can accompany carried equipment and other expendables. Only waive our random-only reservations;
 * native exclusion flags still apply. */
static const char* const expendable[] = {"LaserGuidedMissileLauncher", "LATOneshot", "LATOneshot_Booster", "ExpendableMassiveRocketLauncher",
    "ExpendableNapalmLauncher", "Expendable_Machinegun", NULL};
static const char* const backpack_only[] = {"AmmoBackpack", "EnergyShieldBackpack", "JumppackBackpack", "HoverpackBackpack",
    "DisplacementBackpack", "MedicBackpack", "DarkFluidBackpack", "HellbombBackpack", "MissionHellbombBackpack", "BallisticShield",
    "DirectionalEnergyShield", "DroneMG", "Drone_Laser_Rifle", "Drone_Stun", "Drone_FLAMETHROWER", "Drone_GASPROJECTOR", NULL};
static const char* const both_slots[] = {"AutomaticCannon", "Recoilless", "FafMissileLauncher", "FafMissileLauncherHelghast",
    "Air_Burst_Rocket_Launcher", "Minigun", "BeltFedGrenadeLauncher", "heavy_flamethrower",
    /* Reserve both slots conservatively for less common equipment call-ins. */
    "PlasmaBlaster", "Energy_Weapon_Shark", "MiniMissile", "harpoon_gun", "C4", "RemoteExplosives", NULL};
static const char* const no_slots[] = {"EnergyShield", "AmmoRack", "HealthPackRack", "SEAF_Gun", "SOSBeacon", "ReinforcementBeacon",
    "ExtractionBeacon", "EmergencyExtractionBeacon", "ImmediateExtractionBeacon", "TankReloadHE", "TankReloadCanister", "TankReloadAT",
    "CarpetBomb", "Nuke", NULL};
/* Random eligibility is separate from slot reservations. Mission/service call-ins may have selectable flags and even an
 * icon; Unlock All may also make native.available return true for them. Never roll these into a kit. */
static const char* const service[] = {"AmmoRack", "HealthPackRack", "SEAF_Gun", "SOSBeacon", "ReinforcementBeacon", "ExtractionBeacon",
    "EmergencyExtractionBeacon", "ImmediateExtractionBeacon", "Extract", "EagleRearm", "Tutorial_Extract", "Tutorial_ReinforcementBeacon",
    "TankReloadHE", "TankReloadCanister", "TankReloadAT", "LATOneshot_Booster", "DarkFluidBackpack", "MissionHellbombBackpack",
    "DropoffHellbomb", "DropoffCargoContainer", "DropoffSpecialCargoContainer", "DropoffBugPlug", "DropoffPoisonDrill", "RaiseFlag",
    "RaiseFlag_no_clear_area", "BugThumper", "SeismicProbe", "OilRigExtract", "DataJack", "TCS03Thumper", "ProspectingDrill",
    "CyborgCarryData", "CarryData", "ShoulderMountedCamera", "JammedPinata", "MobileCommsRelay", "Scrambler", "SpireSterilizer",
    "CallInDestroyer", "UploadDiscovery", "DrillingCharge", "Nuke", NULL};
static const char* const nonfunctional[] = {"DropoffSEAFSquad", NULL};

static tv StripReward(tv key) { return tm_gsub(key, S("_PresidentReward$"), S(""), -1, NULL); }

TM_EXPORT(DK_Randomize_exclusion_reason)
{
    tv key = StripReward(ARG(0));
    if (fl_in(service, key)) RET1(S("mission_or_service"));
    if (fl_in(nonfunctional, key)) RET1(S("nonfunctional_callin"));
    RET0();
}

static int Starts(tv key, const char* p) { size_t n = strlen(p); return tm_slen(key) >= n && !memcmp(tm_cstr(key), p, n); }

TM_EXPORT(DK_Randomize_slot_mask)
{
    tv key = StripReward(ARG(0));
    if (fl_in(expendable, key)) RET1(N(0));
    if (fl_in(support_only, key)) RET1(N(SUPPORT_SLOT));
    if (fl_in(backpack_only, key)) RET1(N(BACKPACK_SLOT));
    if (fl_in(both_slots, key)) RET1(N(SUPPORT_SLOT + BACKPACK_SLOT));
    if (fl_in(no_slots, key) || Starts(key, "Orbital") || Starts(key, "Eagle") || Starts(key, "Turret") || Starts(key, "MineDeployer") ||
        Starts(key, "Dropoff"))
        RET1(N(0));
    /* Unknown equipment must not silently bypass these restrictions. This only excludes it from random rolls;
     * saving/manual application remains dynamic. */
    RET1(NIL);
}

static tv Id(double n) { char b[32]; snprintf(b, sizeof b, "0x%08X", (unsigned)(uint32_t)n); return S(b); }

/* Private generator: do not reseed the game's/shared Lua math.random stream. */
typedef struct Rng { double state; } Rng;
FL_FN(RngNext)
{
    Rng* r = (Rng*)tm_rawp(env);
    tv c = ARG(0);
    double count = tm_num(c);
    if (!(count >= 1 && tm_fmod_lua(count, 1) == 0)) tm_error("Empty random pool");
    r->state = tm_fmod_lua(r->state * 16807, 2147483647);
    RET1(N(floor((r->state - 1) / 2147483646 * count) + 1));
}
TM_EXPORT(DK_Randomize_rng)
{
    tv seed = ARG(0);
    Rng* r = (Rng*)tm_raw_new(sizeof(Rng));
    r->state = tm_fmod_lua(floor(tm_truthy(seed) ? tm_num(seed) : 1), 2147483646) + 1;
    RET1(tm_fn(RngNext, tm_rawv(r)));
}

static double Random(tv random, double count) { return tm_num(TM_CALL(random, N(count))); }

TM_EXPORT(DK_Randomize_choose)
{
    tv pools = ARG(0), current = ARG(1), locked = ARG(2), random = ARG(3), fields = ARG(4);
    tv Model = dk_model_table();
    tv mask = DK_CALLT(Model, "mask", fields, S("random"));
    if (!tm_truthy(DK_CALLT(Model, "any", mask, current))) tm_error("Select at least one random category");
    tv target = DK_CALLT(Model, "copy_snapshot", current);
    if (tm_truthy(tm_gets(mask, "armor")) && !tm_isnil(tm_gets(target, "transmog"))) tm_sets(target, "transmog", B(0));
    TM_IPAIRS(tm_gets(Model, "fields"), fi, name)
    {
        (void)fi;
        if (tm_truthy(tm_get(mask, name)))
        {
            tv pool = tm_get(pools, name);
            if (!tm_truthy(pool)) tm_throw(CAT(S("Missing random pool: "), name));
            if (!(tm_len(pool) > 0)) tm_throw(CAT(S("No unlocked items: "), name));
            tm_set(target, name, tm_geti(pool, Random(random, (double)tm_len(pool))));
            tv un = tm_gets(target, "unavailable_fields");
            if (tm_truthy(un)) tm_set(un, name, NIL);
        }
    }
    if (tm_truthy(tm_gets(mask, "booster")))
    {
        if (!tm_numeq(tm_gets(current, "schema_version"), 4)) tm_error("Save current booster support first");
        tv b = tm_gets(pools, "booster");
        if (!(tm_truthy(b) && tm_len(b) > 0)) tm_error("No available unlocked boosters");
        tm_sets(target, "booster", tm_geti(b, Random(random, (double)tm_len(b))));
    }
    if (!tm_truthy(tm_gets(mask, "stratagems"))) RET1(DK_CALLT(Model, "validate_snapshot", target));
    tv candidates = tm_tab();
    TM_IPAIRS(tm_gets(pools, "stratagems"), ci, cv) tm_seti(candidates, ci, cv);
    for (double i = (double)tm_len(candidates); i >= 2; i--)
    {
        double j = Random(random, i);
        tv a = tm_geti(candidates, i), b = tm_geti(candidates, j);
        tm_seti(candidates, i, b);
        tm_seti(candidates, j, a);
    }
    tv used = tm_tab();
    uint32_t groups = 0;
    tv free_ = tm_tab();
    tv cur = tm_gets(current, "stratagems");
    tv pflags = tm_gets(pools, "flags");
    for (int slot = 1; slot <= 4; slot++)
    {
        tv existing = tm_geti(cur, slot);
        if (tm_truthy(tm_geti(locked, slot)))
        {
            tv e = tm_gets(existing, "enum");
            if (!tm_numeq(e, 0))
            {
                if (tm_truthy(tm_get(used, e))) tm_error("Duplicate locked stratagem");
                tv flags = tm_get(pflags, e);
                if (!tm_truthy(flags)) tm_error("Locked stratagem unavailable");
                if ((groups & (uint32_t)tm_num(flags)) != 0) tm_error("Conflicting locked stratagems");
                tm_set(used, e, B(1));
                groups |= (uint32_t)tm_num(flags);
            }
        }
        else tm_push(free_, N(slot));
    }
    /* 32 possible masks (three native groups plus support and backpack). Suffix capacities make selection linear in
     * catalog size, including impossible pools and large future catalogs. */
    size_t nc = tm_len(candidates);
    int* capacity = (int*)tm_raw_new((nc + 2) * 32 * sizeof(int)); /* capacity[i][mask], i = 1..nc+1 */
#define CAP(i, m) capacity[(size_t)(i) * 32 + (size_t)(m)]
    for (int m = 0; m <= 31; m++) CAP(nc + 1, m) = 0;
    for (size_t i = nc; i >= 1; i--)
    {
        tv v = tm_geti(candidates, (double)i);
        int flags = (int)(tm_num(tm_gets(v, "flags")) / 0x100000);
        int usedv = tm_truthy(tm_get(used, tm_gets(v, "enum")));
        for (int m = 0; m <= 31; m++)
        {
            int best = CAP(i + 1, m);
            if (!usedv && (m & flags) == 0)
            {
                int alt = 1 + CAP(i + 1, m | flags);
                if (alt > 4) alt = 4;
                if (alt > best) best = alt;
            }
            CAP(i, m) = best;
        }
    }
    int m = (int)(groups / 0x100000);
    int left = (int)tm_len(free_);
    tv chosen = tm_tab();
    if (!(CAP(1, m) >= left)) tm_error("Not enough compatible unlocked stratagems");
    for (size_t i = 1; i <= nc; i++)
    {
        if (left == 0) break;
        tv v = tm_geti(candidates, (double)i);
        int flags = (int)(tm_num(tm_gets(v, "flags")) / 0x100000);
        int next = m | flags;
        if (!tm_truthy(tm_get(used, tm_gets(v, "enum"))) && (m & flags) == 0 && CAP(i + 1, next) >= left - 1)
        {
            tm_push(chosen, v);
            left--;
            m = next;
        }
    }
#undef CAP
    /* Randomize positions as well as the selected combination. */
    for (double i = (double)tm_len(chosen); i >= 2; i--)
    {
        double j = Random(random, i);
        tv a = tm_geti(chosen, i), b = tm_geti(chosen, j);
        tm_seti(chosen, i, b);
        tm_seti(chosen, j, a);
    }
    tv ts = tm_gets(target, "stratagems");
    TM_IPAIRS(free_, i, slot)
    {
        tv v = tm_geti(chosen, i);
        tm_set(ts, slot, T("slot", slot, "enum", tm_gets(v, "enum"), "key", tm_gets(v, "key")));
    }
    RET1(DK_CALLT(Model, "validate_snapshot", target));
}

/* ---- generate ----------------------------------------------------------------------------------------------------- */
typedef struct Gen { tv watched; } Gen;

static tv GRead(Gen* g, double at, double n)
{
    tv b = dk_read(N(at), n);
    if (!tm_truthy(b)) tm_error("Randomizer catalog unreadable");
    tm_push(g->watched, ARR(N(at), N(n), b));
    return b;
}
static double GU32(Gen* g, double at)
{
    tv v = dk_u32(GRead(g, at, 4), 0);
    if (!tm_truthy(v)) tm_error("Invalid catalog integer");
    return tm_num(v);
}
static double GPointer(Gen* g, double at)
{
    tv v = dk_pointer(GRead(g, at, 8), 0);
    if (!tm_truthy(v)) tm_error("Randomizer catalog pointer unavailable");
    return tm_num(v);
}
FL_FN(GU32Fn) { RET1(N(GU32((Gen*)tm_rawp(env), tm_num(ARG(0))))); }

static int ByCatalogIndex(tv a, tv b, void* u) { (void)u; return tm_num(tm_gets(a, "catalog_index")) < tm_num(tm_gets(b, "catalog_index")); }

static void Report(tv report, const char* key, tv value) { TM_CALL(report, S(key), value); }

TM_EXPORT(DK_Randomize_generate)
{
    tv context = ARG(0), current = ARG(1), seed = ARG(2), report = ARG(3), fields = ARG(4);
    tv Model = dk_model_table(), Apply = dk_apply_table();
    DK_CALLT(Model, "validate_snapshot", current);
    if (!tm_truthy(report)) report = tm_noop_fn();
    tv mask = DK_CALLT(Model, "mask", fields, S("random"));
    if (!tm_truthy(DK_CALLT(Model, "any", mask, current))) tm_error("Select at least one random category");
    tv native = DK_CALLT(Apply, "bind", context);
    Report(report, "randomize.fields", dk_json_encode(mask));
    Report(report, "randomize.ownership_checks", B(1));
    tv sr[TM_MAXRET];
    FL_CALLT_N(Apply, "session", sr, context);
    tv token = sr[0], info = sr[1];
    double game = tm_num(tm_gets(context, "game"));
    Gen* g = (Gen*)tm_raw_new(sizeof(Gen));
    g->watched = tm_tab();
#define ADDR(rva) (game + tm_num(X1(DK_Compat_address, context, N(rva))))
    double progression = GPointer(g, ADDR(0x347cef8));
    /* Native progression lookup (0x136f880): 24-byte entries map item IDs to 184-byte states. States 2/4 are owned;
     * +0xb4 excludes disabled offers. These offsets and status constants are covered by progression_owned_layout. */
    double count = GU32(g, progression + dk_cat_count_at());
    if (!(count > 0 && count <= dk_cat_capacity())) tm_error("Progression catalog bounds rejected");
    tv owned = tm_tab(), stratagem_entries = tm_tab(), owned_offers = tm_tab(), offer_details = tm_tab();
    int mstrat = tm_truthy(tm_gets(mask, "stratagems")), mbooster = tm_truthy(tm_gets(mask, "booster"));
    if (mbooster)
    {
        double stage = GU32(g, progression + 0xddcf8);
        Report(report, "randomize.booster_progression_stage", N(stage));
        if (!(stage > 7)) tm_error("Booster progression is not ready");
    }
    for (double i = 0; i <= count - 1; i++)
    {
        double entry = progression + dk_cat_index_at() + i * 24;
        double index = GU32(g, entry), item = GU32(g, entry + 8);
        if (!(index < count)) tm_error("Progression state index out of bounds");
        double state = progression + dk_cat_records_at() + index * 184;
        double status = GU32(g, state + 0x14);
        double disabled = (double)tm_byte(GRead(g, state + 0xb4, 1), 1);
        if ((status == 2 || status == 4) && disabled == 0 && item != 0) tm_set(owned, N(item), B(1));
        /* Keep the matching row as well as its state: native stratagem availability also accepts ownership through
         * one parent purchase. */
        if (mstrat && item != 0 && !tm_truthy(tm_get(stratagem_entries, N(item))))
            tm_set(stratagem_entries, N(item), T("at", N(entry), "index", N(i), "status", N(status)));
        if (mbooster)
        {
            /* Native booster ownership uses offer +4 and status 2/4. Its predicate does not read the
             * purchase-availability flag at +0xb4. */
            double offer = GU32(g, entry + 4);
            if (offer != 0 && !tm_truthy(tm_get(offer_details, N(offer))))
            {
                tm_set(owned_offers, N(offer), B(status == 2 || status == 4));
                tm_set(offer_details, N(offer), T("entry", N(i), "state_index", N(index), "status", N(status), "auxiliary_flag_b4", N(disabled),
                                                  "allowed", tm_get(owned_offers, N(offer))));
            }
        }
    }
    tv pools = T("stratagems", tm_tab(), "flags", tm_tab());
    tv seen = tm_tab();
    tv mfields = tm_gets(Model, "fields");
    TM_IPAIRS(mfields, fi, name) { (void)fi; tm_set(pools, name, tm_tab()); tm_set(seen, name, tm_tab()); }
#define ADD(name, item)                                                                                                        \
    do {                                                                                                                       \
        /* Being currently equipped is not proof of ownership (e.g. a saved preset or another mod can equip an unowned     \
         * Combat Hatchet). */                                                                                             \
        double it_ = (item);                                                                                                   \
        tv nm_ = (name);                                                                                                       \
        if (it_ != 0 && tm_truthy(tm_get(owned, N(it_))) && !tm_truthy(tm_get(tm_get(seen, nm_), N(it_))))                     \
        {                                                                                                                      \
            tm_set(tm_get(seen, nm_), N(it_), B(1));                                                                           \
            tm_push(tm_get(pools, nm_), Id(it_));                                                                              \
        }                                                                                                                      \
    } while (0)
    if (tm_truthy(tm_gets(mask, "primary")) || tm_truthy(tm_gets(mask, "pistol")) || tm_truthy(tm_gets(mask, "grenade")))
    {
        double inventory = GPointer(g, ADDR(0x33269e8));
        /* the original iterates pairs({primary=1,pistol=3,grenade=4}) (hash order); here in this order */
        static const char* const wnames[3] = {"primary", "pistol", "grenade"};
        static const int wcats[3] = {1, 3, 4};
        for (int w = 0; w < 3; w++)
        {
            if (!tm_truthy(tm_gets(mask, wnames[w]))) continue;
            double n = GU32(g, inventory + 0x1b40 + wcats[w] * 4);
            double first = GU32(g, inventory + 0x1b24 + wcats[w] * 4);
            if (!(n > 0 && n <= 1024 && first + n <= 8192)) tm_error("Weapon catalog bounds rejected");
            for (double i = 0; i <= n - 1; i++) ADD(S(wnames[w]), GU32(g, inventory + (first + i) * 32));
        }
    }
    if (tm_truthy(tm_gets(mask, "armor")) || tm_truthy(tm_gets(mask, "helmet")) || tm_truthy(tm_gets(mask, "cape")))
    {
        double catalog = GPointer(g, ADDR(0x33264f8));
        double array = GPointer(g, catalog);
        double n = GU32(g, catalog + 8);
        if (!(n > 0 && n <= 2048)) tm_error("Armor catalog bounds rejected");
        for (double i = 0; i <= n - 1; i++)
        {
            double entry = GPointer(g, array + i * 8);
            double category = GU32(g, entry + 0x28);
            const char* name = category == 0 ? "armor" : category == 1 ? "helmet" : category == 2 ? "cape" : NULL;
            if (name && tm_truthy(tm_gets(mask, name))) ADD(S(name), GU32(g, entry));
        }
    }
    tv locked = tm_tab(), locked_enums = tm_tab();
    if (mstrat)
    {
        tv ownership = T("selectable", N(0), "direct", N(0), "parent", N(0), "missing", N(0), "unowned", N(0), "invalid_parent", N(0),
                         "native_unavailable", N(0));
        tv cs = tm_gets(current, "stratagems");
        double card = tm_num(tm_gets(info, "card"));
        for (int slot = 1; slot <= 4; slot++)
        {
            double widget = card + 0x5b78 + 0x8ec0 + (slot - 1) * 0x12a8;
            tv e = tm_gets(tm_geti(cs, slot), "enum");
            if (!tm_numeq(e, GU32(g, widget + 0x128c))) tm_error("Stratagems changed during randomization");
            tm_seti(locked, slot, B((tm_byte(GRead(g, widget + 0x1288, 1), 1) & 4) != 0));
            if (tm_truthy(tm_geti(locked, slot)) && !tm_numeq(e, 0)) tm_set(locked_enums, e, B(1));
        }
        double scount = tm_num(tm_gets(tm_gets(context, "compat"), "stratagem_count"));
        tv zero8 = SL("\0\0\0\0\0\0\0\0", 8);
        for (double en = 1; en <= scount - 1; en++)
        {
            double descriptor = GPointer(g, ADDR(0x37cb600) + en * 8);
            if (GU32(g, descriptor) != en) tm_error("Invalid stratagem catalog");
            uint32_t flags = (uint32_t)GU32(g, descriptor + 0x104) & GROUP_MASK;
            double item = GU32(g, descriptor + 4);
            tv available = B(0);
            if (((uint32_t)GU32(g, descriptor + 0x80) & 2) != 0 && ((uint32_t)GU32(g, descriptor + 0xc0) & 1) != 0 && item != 0)
            {
                tm_sets(ownership, "selectable", N(tm_num(tm_gets(ownership, "selectable")) + 1));
                /* stratagem_owned(item) */
                const char* reason;
                int has;
                tv row = tm_get(stratagem_entries, N(item));
                if (!tm_truthy(row)) has = 0, reason = "missing";
                else
                {
                    double rs = tm_num(tm_gets(row, "status"));
                    if (rs == 2 || rs == 4) has = 1, reason = "direct";
                    else
                    {
                        /* Verified native stratagem_owned_parent: +0x10 is a backward ROW distance, not a state index or
                         * an item ID. Follow exactly one link; neither this predicate nor the game uses the purchase
                         * flag +0xb4. */
                        double at = tm_num(tm_gets(row, "at"));
                        double distance = GU32(g, at + 0x10);
                        if (distance == 0) has = 0, reason = "unowned";
                        else if (distance > tm_num(tm_gets(row, "index"))) has = 0, reason = "invalid_parent";
                        else
                        {
                            double index = GU32(g, at - distance * 24);
                            if (!(index < count)) tm_error("Stratagem parent state index out of bounds");
                            double status = GU32(g, progression + dk_cat_records_at() + index * 184 + 0x14);
                            if (status == 2 || status == 4) has = 1, reason = "parent";
                            else has = 0, reason = "unowned";
                        }
                    }
                }
                tm_sets(ownership, reason, N(tm_num(tm_gets(ownership, reason)) + 1));
                if (has)
                {
                    available = TM_CALL(tm_gets(native, "available"), N(progression), N(en));
                    if (!tm_truthy(available))
                        tm_sets(ownership, "native_unavailable", N(tm_num(tm_gets(ownership, "native_unavailable")) + 1));
                }
            }
            if (tm_truthy(available) || tm_truthy(tm_get(locked_enums, N(en))))
            {
                double at = GPointer(g, ADDR(0x21d4dd0) + en * 8);
                if (!tm_truthy(X1(DK_Compat_readonly, context, N(at), N(128)))) tm_error("Invalid stratagem name address");
                tv caps[16];
                tv key = tm_matchc(GRead(g, at, 128), "^([^%z]+)%z", caps) ? caps[0] : NIL;
                key = dk_stratagem_key(context, en, key);
                tv kc[16];
                if (!(tm_truthy(key) && tm_slen(key) <= 96 && tm_matchc(key, "^[A-Za-z_][A-Za-z0-9_]*$", kc))) tm_error("Invalid stratagem name");
                tv excluded = X1(DK_Randomize_exclusion_reason, key);
                /* No icon in the descriptor is another sign of a placeholder. Catalog presence alone cannot establish
                 * that a call-in works. */
                if (tm_truthy(available) && !tm_truthy(excluded) && tm_eq(GRead(g, descriptor + 0xb0, 8), zero8)) excluded = S("missing_icon");
                if (tm_truthy(available) && tm_truthy(excluded))
                {
                    Report(report, "randomize.excluded_stratagem", dk_json_encode(T("enum", N(en), "key", key, "reason", excluded)));
                    available = B(0);
                }
                tv slots = X1(DK_Randomize_slot_mask, key);
                /* A mission-locked service slot is retained, never added to the candidate pool. It still contributes
                 * native exclusion flags. */
                if (tm_isnil(slots) && tm_truthy(excluded) && tm_truthy(tm_get(locked_enums, N(en)))) slots = N(0);
                if (!tm_isnil(slots))
                {
                    flags |= (uint32_t)tm_num(slots);
                    tm_set(tm_gets(pools, "flags"), N(en), N(flags));
                    if (tm_truthy(available)) tm_push(tm_gets(pools, "stratagems"), T("enum", N(en), "key", key, "flags", N(flags)));
                }
                else
                {
                    Report(report, "randomize.unclassified_stratagem", key);
                    if (tm_truthy(tm_get(locked_enums, N(en)))) tm_throw(CAT(S("Cannot classify locked stratagem: "), key));
                }
            }
        }
        Report(report, "randomize.stratagem_ownership", dk_json_encode(ownership));
    }
    if (mbooster)
    {
        if (!tm_numeq(tm_gets(current, "schema_version"), 4)) tm_error("Booster capture unavailable");
        tv pb = tm_tab();
        tm_sets(pools, "booster", pb);
        tv diagnostics = dk_json_array(NIL);
        tv entries = X1(DK_Extras_catalog, context, S("booster"), tm_fn(GU32Fn, tm_rawv(g)));
        TM_PAIRS(entries, ek, entry)
        {
            (void)ek;
            tv eid = tm_gets(entry, "id");
            tv od = tm_get(offer_details, eid);
            tm_push(diagnostics, T("id", Id(tm_num(eid)), "catalog_index", tm_gets(entry, "index"), "ownership",
                                   tm_truthy(od) ? od : T("result", S("missing"), "allowed", B(0))));
            if (tm_num(tm_gets(entry, "index")) > 0 && tm_truthy(tm_get(owned_offers, eid)) &&
                tm_truthy(X1(DK_Extras_booster_available, context, native, entry, report, S("randomize"))))
                tm_push(pb, Id(tm_num(eid)));
        }
        tm_sort(pb, NULL, NULL);
        tm_sort(diagnostics, ByCatalogIndex, NULL);
        Report(report, "randomize.booster_ownership", dk_json_encode(diagnostics));
        Report(report, "randomize.pool.booster", N((double)tm_len(pb)));
    }
    TM_IPAIRS(g->watched, wi, span)
    {
        (void)wi;
        if (!tm_eq(dk_read(tm_geti(span, 1), tm_num(tm_geti(span, 2))), tm_geti(span, 3))) tm_error("Inventory changed during randomization");
    }
    if (!tm_eq(DK_CALLT(Apply, "session", context), token)) tm_error("Loadout screen changed during randomization");
    TM_IPAIRS(mfields, fi2, name)
    {
        (void)fi2;
        Report(report, tm_cstr(CAT(S("randomize.pool."), name)), N((double)tm_len(tm_get(pools, name))));
    }
    Report(report, "randomize.pool.stratagems", N((double)tm_len(tm_gets(pools, "stratagems"))));
    if (mstrat) Report(report, "randomize.slot_rules", S("one_support_weapon_one_backpack_expendables_exempt"));
    tv target = X1(DK_Randomize_choose, pools, current, locked, X1(DK_Randomize_rng, seed), mask);
    /* Validate every destination before the caller starts the existing Apply path. */
    DK_CALLT(Apply, "preflight", context, native, target, current, mask, report);
    Report(report, "randomize.target", dk_json_encode(target));
    RET1(target);
#undef ADD
#undef ADDR
}
