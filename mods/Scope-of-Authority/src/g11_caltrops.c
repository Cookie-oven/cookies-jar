/* G-11 Caltrops: the throwable is in HellForge's build (its entity, unit, effects and loadout id 0xE2E872C1), but not in
 * the item list the local backend gives the game, so the armory never shows it. As the Cut Content Adder does for its
 * items (cca_core.c cca_core_weapon), this adds it to the game's own item registry once the registry is built: a copy
 * of the G-6 Frag's row (the same kind of item, base equipment) under the caltrops' loadout id, available (status 2).
 * The Cut Content Adder's own caltrops entry does not get this far in this build ("model missing": it looks for the
 * id in a classification table that is empty there); the id is the loadout id in the session's arsenal.tsv.
 *
 * The registry (game.dll +0x136FDF0: mov rax, [rip+...], the Cut Content Adder's item root):
 *   +0x1CE0  count (u32)
 *   +0x1CE4  rows, 184 bytes each: index, key, key, type (1 base equipment), ..., +20 status (0/1 locked, 2/4 available)
 *   +0xB9CE4 maps, 24 bytes each: index, key, key, ...
 *   +0xDDCF8 12 once the registry is ready
 * Checked every 2 s on the game thread; a rebuilt registry gets the entry again. Every write is logged. */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hf_state_moves.h"
int soa_on_game_thread(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user);

#define CAL_KEY 0xE2E872C1u      /* G-11 Caltrops (arsenal.tsv) */
#define FRAG_KEY 0xC4736993u     /* G-6 Frag: the row copied */
#define ROOT_RVA 0x136FDF0u
/* 2.24.1: where the game reads them now. HellForge 0.5 (nightly 2026-11-09 on) moves the catalogue out of the game state
 * and closes the old pages, so reads at the vanilla offsets failed and the caltrops were never added (and nothing was
 * logged); hfsm_cat (hf_state_moves.h) gives each one's place, unchanged without the move. */
#define R_COUNT hfsm_cat(0x1CE0u)
#define R_ROWS hfsm_cat(0x1CE4u)
#define R_MAPS hfsm_cat(0xB9CE4u)
#define R_GATE hfsm_cat(0xDDCF8u)
#define ROW 184u
#define MAP 24u
#define CAP (g_hfsmState == 2 ? g_hfsmItems : 4096u)

static uintptr_t g_slot;
static float g_wait;
static uintptr_t g_doneRoot;
static uint32_t g_doneCount;
static int g_failLogged;

static int Read32(const HfApi* hf, uintptr_t at, uint32_t* v) { return hf->read(at, v, 4) == 0; }

static void Fail(HfMod* mod, const char* why)
{
    if (g_failLogged++ < 3) HF_API(mod)->log(mod, "G-11 Caltrops: %s", why);
}

/* 2.26.0: the warbond's G-11 tile. HellForge's warbonds sell only its catalogue's items and mods' weapons, and the
 * caltrops are neither, so the warbond sells a token: a weapon (a copy of the G-6 Frag) under the caltrops' model and
 * name, whose LoadoutPackage record is the caltrops' own (their materials load with it on the tile). It is left out of
 * the armory's list (BuildArmoryList, below), so it is never equipped; holding it is what adds the real caltrops to the
 * item registry (Check). */
#define TOKEN_UNIT "giblett/soa/g11_caltrops"
#define CAL_ENTITY 0x2968DEBA6D6C2F09ull   /* content/fac_helldivers/equipment/throwables/caltrops_grenade/caltrops_grenade */
static uint32_t g_token;
static HfMod* g_tokenMod;
/* 2.27.4: TokenOwned and the armory hook (2.26.x) are gone: the token is the caltrops and stays in the armory, so this
 * builds against HellForge 0.4's SDK (16) too. */
static int TokenOwned(HfMod* mod) { (void)mod; return 1; }
/* 2.27.0: the token is the caltrops. Its every record is its own (own_all) and, once the entities are ready, takes the
 * caltrops' record of the same component byte for byte: what it throws, how many, its model, its loadout package.
 * Only its LoadoutEntry record (its own loadout id) stays. Each component is logged; one the caltrops have and the
 * G-12 has not cannot be copied and is named. */
static const char* const kAllComponents[] = {"AbilityWeaponComponentData","AiEnemyComponentData","AiSpawnerComponentData",
    "ArcWeaponComponentData","AttachableComponentData","AvatarComponentData","BeamWeaponComponentData","BehaviorComponentData",
    "BombardmentComponentData","BugholeComponentData","DepositComponentData","DisplacementComponentData","EagleComponentData",
    "EquipmentComponentData","ExplosiveComponentData","GoreComponentData","HealthComponentData","HellpodPayloadComponentData",
    "HellpodRackComponentData","HiveMindComponentData","InventoryComponentData","JumppackComponentData",
    "LoadoutPackageComponentData","LocomotionComponentData","MeleeWeaponComponentData","MountComponentData",
    "OrbitalAbilityComponentData","ProjectileWeaponComponentData","RechargeComponentData","RotationComponentData",
    "SeekingMissileComponentData","SensorEyeComponentData","ShieldComponentData","SprayWeaponComponentData",
    "SquadTransportComponentData","SquadTransportFormationComponentData","StatusEffectReceiverComponentData",
    "StratagemBlockerComponentData","TagComponentData","ThrowableComponentData","ThrowerComponentData","TurretComponentData",
    "UnitComponentData","VehicleMotionComponentData","WeaponChargeComponentData","WeaponCustomizationComponentData",
    "WeaponDataComponentData","WeaponHeatComponentData","WeaponMagazineComponentData","WeaponReloadComponentData",
    "WeaponRoundsComponentData","WeaponWindUpComponentData","WieldableComponentData"};
static void TokenEntities(HfMod* mod, HfEvent event, void* user)
{
    (void)event, (void)user;
    const HfApi* hf = HF_API(mod);
    uint64_t mine = hf->weapon_entity(g_token);
    int copied = 0, missing = 0;
    for (unsigned c = 0; c < sizeof kAllComponents / sizeof kAllComponents[0]; c++)
    {
        uint32_t sa = 0, sb = 0;
        uintptr_t to = hf->component_record(kAllComponents[c], mine, &sa);
        uintptr_t from = hf->component_record(kAllComponents[c], CAL_ENTITY, &sb);
        if (!from) continue;
        if (!to || sa != sb || sa == 0 || sa > 65536)
        { missing++; hf->log(mod, "G-11 Caltrops: the caltrops' %s (%u bytes) has no record of the token's to go in (%p, %u bytes)", kAllComponents[c], sb, (void*)to, sa); continue; }
        static uint8_t buf[65536];
        if (hf->read(from, buf, sa) != 0 || hf->write(to, buf, sa) != 0) { missing++; hf->log(mod, "G-11 Caltrops: %s could not be copied", kAllComponents[c]); continue; }
        copied++;
        hf->log(mod, "G-11 Caltrops: the token's %s is the caltrops' (%u bytes)", kAllComponents[c], sa);
    }
    hf->log(mod, "G-11 Caltrops: the token took %d of the caltrops' records, %d could not be copied", copied, missing);
}
static void TokenInit(const HfApi* hf, HfMod* mod)
{
    static const char* const own[] = {"LoadoutPackageComponentData", NULL};
    HfWeapon w = {sizeof w};
    w.base = 0xBE376EA8u;   /* 2.26.1: the G-12 High Explosive, which no requisition price comes with (the Frag's catalogue entry has one) */
    w.unit = TOKEN_UNIT;
    w.designation = "G-11";
    w.name = "Caltrops";
    w.description = "Scatters a field of spikes that slows and wounds anything that walks through it.";
    w.own_components = own;
    w.own_all = 1;   /* 2.27.0: a record of its own in every component, each the caltrops' (TokenEntities) */
    g_token = hf->add_weapon(mod, &w);
    g_tokenMod = mod;
    if (!g_token) { hf->log(mod, "G-11 Caltrops: the warbond's token was refused: the caltrops come with the warbond, as before"); return; }
    hf->on(mod, HF_EVENT_ENTITIES_READY, TokenEntities, NULL);
    /* 2.27.0: the token stays in the armory: it is the caltrops, and the catalogue's check (game.dll+0x136E6F0) sets an
     * equipment item the armory does not list to type 0, which the warbond drew as a dot (2.26.x) */
    hf->log(mod, "G-11 Caltrops: the warbond's token is item %08x", g_token);
}

static void Check(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t root = 0;
    uint32_t gate = 0, count = 0;
    if (hf->read(g_slot, &root, 8) != 0 || root < 0x10000) return;                 /* not built yet */
    {
        size_t size = 0;
        if (hfsm_init(hf->module_base("game.dll", &size)) < 1) { Fail(mod, "the item registry is neither where the game keeps it nor where HellForge moves it: not added"); return; }
    }
    if (!Read32(hf, root + R_GATE, &gate) || gate != 12) return;                    /* not ready yet */
    if (!Read32(hf, root + R_COUNT, &count) || count < 1 || count > CAP) return;
    if (root == g_doneRoot && count == g_doneCount) return;                         /* nothing changed since */
    {   /* 2.26.1: what the game's item registry holds for the warbond's items (their tiles: a dot for some) */
        static uint32_t loggedCount;
        if (count != loggedCount)
        {
            loggedCount = count;
            static const struct { uint32_t key; const char* name; } kWatch[] = {{0, "G-11 token"}, {0x05EB2683u, "Mimetic Mesh card"},
                {0x0AFF63E4u, "Boundary Banner card"}, {0x5BDC31E8u, "card template"}, {0x027DEC44u, "P-44 Mist"}, {0x41F2DEF4u, "R-40 Sightliner"},
                {0xBE376EA8u, "G-12"}, {FRAG_KEY, "G-6 Frag"}, {CAL_KEY, "G-11 Caltrops"}, {0x8773C781u, "Mimetic Mesh cape"}, {0x983C1AC3u, "SS-33 armour"}};
            for (unsigned w = 0; w < sizeof kWatch / sizeof kWatch[0]; w++)
            {
                uint32_t want = w == 0 ? g_token : kWatch[w].key, found = 0xFFFFFFFFu;
                if (want == 0) continue;   /* 2.27.15: no token */
                for (uint32_t i = 0; i < count && want; i++)
                {
                    uint32_t k[3];
                    if (hf->read(root + R_MAPS + (uintptr_t)i * MAP, k, 12) != 0) break;
                    if (k[1] == want && k[2] == want) { found = k[0]; break; }
                }
                uint32_t row[8] = {0};
                if (found != 0xFFFFFFFFu) hf->read(root + R_ROWS + (uintptr_t)found * ROW, row, sizeof row);
                if (found == 0xFFFFFFFFu) hf->log(mod, "registry: %s (%08x) is not in the game's item registry (%u items)", kWatch[w].name, want, count);
                else hf->log(mod, "registry: %s (%08x) row %u: %08x %08x %08x type %u %08x status %u %08x %08x", kWatch[w].name, want, found,
                    row[0], row[1], row[2], row[3], row[4], row[5], row[6], row[7]);
            }
        }
    }
    {   /* 2.26.2: a row with type (+12) 0 is a dot on the warbond, with no price and no details (2.26.1's registry lines:
         * the G-11 token and the Boundary Banner card had 0; the Mist 1, the Mimetic Mesh card 9, the kits 3). Each gets its
         * template's type and the field after it (+16); nothing else of the template's row (its +0xB0 is what it holds). */
        static const struct { uint32_t item, from; const char* name; } kFix[] = {{0, 0xBE376EA8u, "G-11 token"}, {0x0AFF63E4u, 0x5BDC31E8u, "Boundary Banner card"},
            {0x05EB2683u, 0x5BDC31E8u, "Mimetic Mesh card"}};
        for (unsigned f = 0; f < sizeof kFix / sizeof kFix[0]; f++)
        {
            uint32_t item = f == 0 ? g_token : kFix[f].item, at = 0xFFFFFFFFu, tat = 0xFFFFFFFFu;
            for (uint32_t i = 0; i < count && item; i++)
            {
                uint32_t k[3];
                if (hf->read(root + R_MAPS + (uintptr_t)i * MAP, k, 12) != 0) break;
                if (k[1] == item && k[2] == item) at = k[0];
                if (k[1] == kFix[f].from && k[2] == kFix[f].from) tat = k[0];
            }
            if (at >= count || tat >= count) continue;
            uint32_t mine[2], theirs[2];
            if (hf->read(root + R_ROWS + (uintptr_t)at * ROW + 12, mine, 8) != 0 || hf->read(root + R_ROWS + (uintptr_t)tat * ROW + 12, theirs, 8) != 0) continue;
            if (mine[0] != 0 || theirs[0] == 0) continue;
            int ok = hf->write(root + R_ROWS + (uintptr_t)at * ROW + 12, theirs, 8) == 0;
            hf->log(mod, "registry: %s (%08x) row %u had type 0: now %u %08x, its template's (%s)", kFix[f].name, item, at, theirs[0], theirs[1], ok ? "written" : "refused");
        }
    }
    if (!TokenOwned(mod)) return;                                                   /* 2.26.0: not bought on the warbond yet */
    int frag = -1, cal = -1;
    uint8_t m[MAP];
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t k1, k2;
        if (hf->read(root + R_MAPS + (uintptr_t)i * MAP, m, MAP) != 0) return;
        memcpy(&k1, m + 4, 4), memcpy(&k2, m + 8, 4);
        if (k1 != k2) continue;
        if (k1 == FRAG_KEY) frag = (int)i;
        if (k1 == CAL_KEY) cal = (int)i;
    }
    if (cal >= 0)
    {
        uint32_t idx, status;
        if (hf->read(root + R_MAPS + (uintptr_t)cal * MAP, m, MAP) != 0) return;
        memcpy(&idx, m, 4);
        uintptr_t row = root + R_ROWS + (uintptr_t)idx * ROW;
        if (idx >= count || !Read32(hf, row + 20, &status)) { Fail(mod, "its registry entry is out of range: left alone"); return; }
        if (status == 0 || status == 1)
        {
            uint32_t two = 2;
            if (hf->write(row + 20, &two, 4) == 0) hf->log(mod, "G-11 Caltrops: its registry entry %u was locked (%u): now available", idx, status);
        }
        else if (status != 2 && status != 4) { Fail(mod, "its registry entry has an unknown status: left alone"); return; }
        g_doneRoot = root, g_doneCount = count;
        return;
    }
    if (frag < 0) { Fail(mod, "the G-6 Frag is not in the item registry: nothing to copy"); return; }
    if (count >= CAP) { Fail(mod, "the item registry is full"); return; }
    uint8_t fm[MAP], fr[ROW], zero[ROW] = {0}, now[ROW];
    uint32_t fidx, type;
    if (hf->read(root + R_MAPS + (uintptr_t)frag * MAP, fm, MAP) != 0) return;
    memcpy(&fidx, fm, 4);
    if (fidx >= count || hf->read(root + R_ROWS + (uintptr_t)fidx * ROW, fr, ROW) != 0) return;
    uint32_t r0, r1, r2;
    memcpy(&r0, fr, 4), memcpy(&r1, fr + 4, 4), memcpy(&r2, fr + 8, 4), memcpy(&type, fr + 12, 4);
    if (r0 != fidx || r1 != FRAG_KEY || r2 != FRAG_KEY || type != 1) { Fail(mod, "the G-6 Frag's row is not what was expected: nothing written"); return; }
    uintptr_t ra = root + R_ROWS + (uintptr_t)count * ROW, ma = root + R_MAPS + (uintptr_t)count * MAP;
    if (hf->read(ra, now, ROW) != 0 || memcmp(now, zero, ROW) != 0 || hf->read(ma, now, MAP) != 0 || memcmp(now, zero, MAP) != 0)
    { Fail(mod, "the registry's next slot is in use: nothing written"); return; }
    uint32_t key = CAL_KEY, two = 2, next = count + 1;
    memcpy(fr, &count, 4), memcpy(fr + 4, &key, 4), memcpy(fr + 8, &key, 4), memcpy(fr + 20, &two, 4);
    memcpy(fm, &count, 4), memcpy(fm + 4, &key, 4), memcpy(fm + 8, &key, 4);
    if (hf->write(ra, fr, ROW) != 0 || hf->write(ma, fm, MAP) != 0) { Fail(mod, "writing its entry failed"); return; }
    if (hf->write(root + R_COUNT, &next, 4) != 0) { Fail(mod, "writing the registry count failed"); return; }
    hf->log(mod, "G-11 Caltrops: added to the item registry as entry %u (a copy of the G-6 Frag's row %u), available", count, fidx);
    g_doneRoot = root, g_doneCount = next;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    g_wait -= dt;
    if (g_wait > 0) return;
    g_wait = 2.0f;
    if (!g_slot)
    {
        const HfApi* hf = HF_API(mod);
        size_t size = 0;
        uintptr_t base = hf->module_base("game.dll", &size);
        uint8_t op[7];
        if (!base || hf->read(base + ROOT_RVA, op, 7) != 0) return;
        if (op[0] != 0x48 || op[1] != 0x8B || op[2] != 0x05) { Fail(mod, "game.dll is not the build this was made for (no mov rax, [rip] at +0x136FDF0)"); g_wait = 1e9f; return; }
        int32_t d;
        memcpy(&d, op + 3, 4);
        g_slot = base + ROOT_RVA + 7 + (intptr_t)d;
        hf->log(mod, "G-11 Caltrops: item registry root at game.dll+0x%llX", (unsigned long long)(g_slot - base));
    }
    Check(mod);
}

int soa_owns_warbond(void);
int caltrops_init(const HfApi* hf, HfMod* mod)
{
    /* the Scope of Authority warbond's: in the armory only for a player whose synced account owns it (soa_owner.c); the
     * throwable itself is in the build, so an owner's caltrops still work on every machine */
    if (!soa_owns_warbond()) { hf->log(mod, "G-11 Caltrops: the Scope of Authority warbond is not owned: not added to the armory"); return 0; }
    /* 2.27.15: no token. 2.27.0-2.27.14 gave owners a token, a copy of the G-12 with the caltrops' records written over
     * its own (TokenEntities), but HellForge gives a mod weapon records only in its base's components, and the G-12 has
     * no ThrowerComponentData or WeaponDataComponentData: the token took 4 of the caltrops' records and not those 2, and
     * the game crashed (a read through null at game.dll+0x8169b9) about a second after a thrown one landed. A token
     * based on the caltrops themselves would have no backend item (the game's catalogue has no caltrops entry to copy),
     * so the G-11 is the game's own caltrops again (Check, as up to 2.26): the whole vanilla entity, with every record
     * and its own network type. It is not on the warbond: owning the warbond is what puts it in the armory. TokenInit
     * stays for reference and is no longer called. */
    (void)TokenInit;
    if (!soa_on_game_thread(hf, mod, Tick, NULL)) { hf->log(mod, "G-11 Caltrops: no game-thread update: not added"); return 1; }
    hf->log(mod, "G-11 Caltrops: will be added to the armory once the game's item registry is built");
    return 0;
}
