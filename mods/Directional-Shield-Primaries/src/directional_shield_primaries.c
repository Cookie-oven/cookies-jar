/* Directional Shield with all primaries (cookie.directional-shield-primaries) 0.2.0, HellForge SDK 16. 2026-11-17;
 * 0.2.0 2026-11-18.
 *
 * codex/directional_shield_all_primaries 0.1.0 (a Lua memory scan of the EquipmentComponentData table), rebuilt natively.
 * 0.1.0 asked HellForge's component_record, which only knows the components in HellForge's plan: EquipmentComponentData
 * is not one, so it answered 0 for all 49 primaries in game (session ccc42ed1) and nothing changed.
 * 0.2.0 reads the table the game reads now, as HellForge's registry does (_reference/HellForge-src registry.c):
 *   [game.dll + 0x346BF98] entity state; +0xF12478 + 8 * 233: EquipmentComponentData's table (component 233, build
 *   25480438's table_growth_sites.h: 688 index slots, 345 records of 232 bytes). The table: slots rows {u64 entity,
 *   u32 record, u32 0}, open addressing from entity % slots, then the records. Once HellForge's registry copies a table,
 *   the pointer names its copy, and the original in the loaded data is stale (the Lua's LDLD scan found that one).
 *   The slot count is 688 unless HellForge grew the table: then the first count from 688 up that finds every primary
 *   by open addressing, with every grip as expected, is taken.
 * Per record, the Lua's guards: the grip enum at +192 must be the one expected for that weapon (else refused, nothing
 * written); the one-handed flag at +196 reads 0 or 1; 0 -> 1, read back, else restored. A record other entities share
 * changes for them too (as the Lua's did). Applied at HF_EVENT_ENTITIES_READY and checked again every 30 s on the game
 * thread (the game reloading its data drops it). */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

typedef struct { uint64_t res; uint32_t grip; const char* label; } Target;
#include "targets.h"
#define NTARGETS (int)(sizeof TARGETS / sizeof TARGETS[0])
#define VERSION "0.2.0"
#define BUILD "25480438"
#define STATE_GLOBAL 0x346BF98u
#define TABLES 0xF12478u
#define COMPONENT 233u
#define SLOTS 688u
#define MAX_SLOTS 8192u
#define STRIDE 232u
#define GRIP_OFFSET 192u
#define ONE_HANDED_OFFSET 196u
#define RECHECK_SECONDS 30.0f

static const HfApi* hf;
static HfMod* g_mod;
static uintptr_t g_game;
static float g_clock;
static int g_ready;
static char g_lastStatus[160];
static uintptr_t g_table;   /* the table and slot count last found */
static uint32_t g_slots;

static void Status(const char* text)
{
    if (strcmp(g_lastStatus, text) == 0) return;
    snprintf(g_lastStatus, sizeof g_lastStatus, "%s", text);
    hf->set_status(g_mod, text);
    hf->log(g_mod, "status: %s", text);
}

static int Rd(uintptr_t a, void* out, size_t n) { return a != 0 && hf->read(a, out, n) == 0; }

/* The record index the table's open-addressing index gives the entity, or -1. */
static int64_t Find(uintptr_t table, uint32_t slots, uint64_t entity)
{
    for (uint32_t probe = 0, row = (uint32_t)(entity % slots); probe < slots; probe++, row = (row + 1) % slots)
    {
        uint8_t e[16];
        if (!Rd(table + (uintptr_t)row * 16u, e, 16)) return -1;
        uint64_t id; uint32_t record, flags;
        memcpy(&id, e, 8); memcpy(&record, e + 8, 4); memcpy(&flags, e + 12, 4);
        if (flags != 0) return -1;
        if (id == entity) return record;
        if (id == 0) return -1;
    }
    return -1;
}

/* Every primary's record found with the expected grip: the slot count, or 0. */
static uint32_t Slots(uintptr_t table)
{
    for (uint32_t slots = SLOTS; slots <= MAX_SLOTS; slots++)
    {
        int ok = 1;
        for (int i = 0; i < NTARGETS && ok; i++)
        {
            int64_t r = Find(table, slots, TARGETS[i].res);
            uint32_t grip = 0;
            ok = r >= 0 && r < 65536 && Rd(table + (uintptr_t)slots * 16u + (uintptr_t)r * STRIDE + GRIP_OFFSET, &grip, 4) &&
                 grip == TARGETS[i].grip;
        }
        if (ok) return slots;
    }
    return 0;
}

static uintptr_t Table(void)
{
    uint64_t state = 0, table = 0;
    if (!Rd(g_game + STATE_GLOBAL, &state, 8) || state < 0x10000 || !Rd((uintptr_t)state + TABLES + 8u * COMPONENT, &table, 8) || table < 0x10000) return 0;
    return (uintptr_t)table;
}

/* verbose: log each record (at the data load); else only what changed. */
static void Apply(int verbose)
{
    uintptr_t table = Table();
    uint32_t slots = table == g_table && g_slots ? g_slots : 0;
    if (!slots && table) slots = Slots(table);
    g_table = table; g_slots = slots;
    if (!slots)
    {
        if (verbose) hf->log(g_mod, "EquipmentComponentData table at 0x%llx: not every primary found with its expected grip; nothing written",
            (unsigned long long)table);
        Status("refused: the equipment table does not read as expected (nothing changed)");
        return;
    }
    if (verbose) hf->log(g_mod, "EquipmentComponentData table at 0x%llx, %u index slots%s", (unsigned long long)table, slots,
        slots == SLOTS ? "" : " (grown by HellForge)");
    int changed = 0, already = 0, refused = 0;
    uintptr_t records = table + (uintptr_t)slots * 16u;
    for (int i = 0; i < NTARGETS; i++)
    {
        const Target* t = &TARGETS[i];
        uintptr_t rec = records + (uintptr_t)Find(table, slots, t->res) * STRIDE;
        uint8_t before[STRIDE], after[STRIDE];
        if (!Rd(rec, before, STRIDE)) { refused++; continue; }
        uint32_t grip;
        memcpy(&grip, before + GRIP_OFFSET, 4);
        uint8_t one = before[ONE_HANDED_OFFSET];
        if (grip != t->grip || one > 1) { refused++; hf->log(g_mod, "%s: grip %u (expected %u), flag %u: left alone", t->label, grip, t->grip, one); continue; }
        if (one == 1) { already++; continue; }
        uint8_t v = 1;
        if (hf->write(rec + ONE_HANDED_OFFSET, &v, 1) != 0) { refused++; hf->log(g_mod, "%s: the record is not writable", t->label); continue; }
        before[ONE_HANDED_OFFSET] = 1;
        if (!Rd(rec, after, STRIDE) || memcmp(before, after, STRIDE) != 0)
        {
            v = 0; hf->write(rec + ONE_HANDED_OFFSET, &v, 1);
            refused++; hf->log(g_mod, "%s: read-back mismatch, restored", t->label); continue;
        }
        changed++;
        if (verbose) hf->log(g_mod, "%s: one-handed (record at 0x%llx)", t->label, (unsigned long long)rec);
    }
    if (verbose || changed || refused)
        hf->log(g_mod, "Directional Shield primaries: %d made one-handed, %d already, %d refused (of %d)", changed, already, refused, NTARGETS);
    char text[120];
    if (refused) snprintf(text, sizeof text, "%d of %d primaries usable with the Directional Shield (%d refused: see the log)", changed + already, NTARGETS, refused);
    else snprintf(text, sizeof text, "all %d two-handed primaries usable with the Directional Shield", NTARGETS);
    Status(text);
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    if (!g_game) { size_t size = 0; g_game = hf->module_base("game.dll", &size); }
    if (!g_game) { Status("off: game.dll not found"); return; }
    g_ready = 1;
    g_clock = 0;
    g_slots = 0;   /* the data loaded again: find the table anew */
    Apply(1);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    if (!g_ready || (g_clock += dt) < RECHECK_SECONDS) return;
    g_clock = 0;
    Apply(0);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    if (api->version < 16) return 1;
    hf = api;
    g_mod = mod;
    if (strcmp(hf->build_id(), BUILD) != 0) { hf->set_status(mod, "off: made for game build " BUILD); return 0; }
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    if (hf->size >= offsetof(HfApi, on_game_thread) + sizeof(void*)) hf->on_game_thread(mod, Tick, NULL);
    hf->log(mod, "Directional Shield with all primaries %s: %d primaries, set when the entities load, checked every %.0f s",
        VERSION, NTARGETS, (double)RECHECK_SECONDS);
    hf->set_status(mod, "waiting for the game's entities");
    return 0;
}
