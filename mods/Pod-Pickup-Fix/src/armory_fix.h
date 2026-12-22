/* Pod Pickup Fix: the armory list's missing entities. Build 25480438 only (every offset below is that build's).
 *
 * THE BUG (found 2026-11-20 in the game's code, memory image of game.dll):
 *   When a hellpod rack is destroyed before it was opened, the game releases its items (game.dll 0x936640): each one is
 *   detached and gets the pickup interaction of its KIND. The kind comes from the armory list (0x11E7AE0: the item's
 *   entity is searched in types 1..6 of [game.dll + 0x33269E8]): 1 -> interaction 1, 2 (support weapons) -> 3,
 *   6 (backpacks) -> 29, 3..5 -> 31, and NOT FOUND -> 7, which a weapon or backpack does not have. No prompt: the item
 *   lies there and cannot be picked up.
 *   HellForge gives an entity copy of a weapon or backpack (register_entity / add_entity) a loadout record and an armory
 *   entry of its own, but writes the entry's entity as 0 (registry_load.c ArmoryFill -> LoadoutOwner skips entity
 *   copies), so the search by entity never finds it. arsenal.tsv shows them: "bf67ee57  2  0000000000000000".
 *
 * THE FIX: every armory entry of type 2 or 6 whose entity is 0 gets the entity it belongs to: the one in the game's
 *   entity map whose resource id starts with the entry's loadout id (HellForge gives a copy's record the top 32 bits of
 *   its entity as id) and that has a loadout record (component 29). Nothing else is written; entries that already name
 *   an entity are never touched, and types 1, 3, 4, 5 (the armory screen's lists) are left alone.
 *
 * Armory object: 32-byte entries {u32 loadout id, u32, u64 entity, u32 type, u32, ...}; per type (0..6) the first
 * entry's index at +0x1B24 and the count at +0x1B40. Entity map ([[game.dll + 0x346BF98] + 0xF12EA0]): 4096 rows of
 * {u64 entity, u16* components, u64 component count, u32 short id, u32 0}. */
#ifndef ARMORY_FIX_H
#define ARMORY_FIX_H
#include <stdint.h>
#include <stddef.h>

#define AF_ARMORY_GLOBAL 0x33269E8u
#define AF_STATE_GLOBAL 0x346BF98u
#define AF_MAP 0xF12EA0u
#define AF_MAP_ROWS 4096u
#define AF_STARTS 0x1B24u
#define AF_COUNTS 0x1B40u
#define AF_TYPES 7
#define AF_FIRST 219u         /* the first entry of HellForge's larger armory object (after the count fields) */
#define AF_MAX_ENTRIES 1024u  /* HellForge's object holds 219 + 193 + 512 + 8 entries: anything past this is not it */
#define AF_LOADOUT 29u
#define AF_MAX_COMPONENTS 512u

typedef int (*AfRead)(uintptr_t address, void* buffer, size_t size);
typedef int (*AfWrite)(uintptr_t address, const void* data, size_t size);

typedef struct AfResult
{
    int status;      /* 0 looked through; 1 no armory yet; 2 no entity map yet; 3 the armory does not look as expected */
    int empty;       /* type 2 / 6 entries with a loadout id and no entity, before the fix */
    int filled;      /* of those, given their entity now */
    int unknown;     /* of those, no entity found for the id (left as they were) */
    int ambiguous;   /* of those, more than one entity starts with the id (left as they were) */
    int failed;      /* of those, the write was refused */
    uint64_t entities[32]; /* the first 32 entities filled in */
} AfResult;

/* Whether the entity map row at `row` has a loadout record. */
static int AfHasLoadout(AfRead read, uintptr_t row)
{
    uintptr_t components = 0;
    uint64_t count = 0;
    if (read(row + 8, &components, 8) || read(row + 16, &count, 8) || components == 0 || count == 0 || count > AF_MAX_COMPONENTS) return 0;
    for (uint64_t i = 0; i < count; i++)
    {
        uint16_t c = 0;
        if (read(components + 2 * i, &c, 2)) return 0;
        if (c == AF_LOADOUT) return 1;
    }
    return 0;
}

/* The one entity whose resource id starts with `id` and that has a loadout record: 0 none, 1 found, 2 more than one. */
static int AfEntityOf(AfRead read, uintptr_t map, uint32_t id, uint64_t* entity)
{
    int found = 0;
    for (uint32_t r = 0; r < AF_MAP_ROWS; r++)
    {
        uint64_t e = 0;
        if (read(map + 32u * (uintptr_t)r, &e, 8)) return 0;
        if (e == 0 || (uint32_t)(e >> 32) != id || !AfHasLoadout(read, map + 32u * (uintptr_t)r)) continue;
        if (found && e != *entity) return 2;
        *entity = e;
        found = 1;
    }
    return found;
}

/* Looks through the armory list and fills in the missing entities of support weapons (type 2) and backpacks (type 6).
 * Safe to call any number of times: a filled entry is skipped the next time. */
static AfResult AfFix(AfRead read, AfWrite write, uintptr_t game)
{
    AfResult res = {0};
    uintptr_t armory = 0, state = 0, map = 0;
    if (game == 0 || read(game + AF_ARMORY_GLOBAL, &armory, 8) || armory == 0) { res.status = 1; return res; }
    if (read(game + AF_STATE_GLOBAL, &state, 8) || state == 0 || read(state + AF_MAP, &map, 8) || map == 0) { res.status = 2; return res; }
    uint32_t starts[AF_TYPES], counts[AF_TYPES];
    if (read(armory + AF_STARTS, starts, sizeof starts) || read(armory + AF_COUNTS, counts, sizeof counts)) { res.status = 1; return res; }
    /* The game's own 193-entry object (HellForge not replacing it) starts its entries at 0 and has no empty ones: only
     * HellForge's larger object is changed, and only if its ranges are sane. */
    for (int t = 0; t < AF_TYPES; t++)
        if (counts[t] != 0 && (starts[t] < AF_FIRST || starts[t] > AF_MAX_ENTRIES || counts[t] > AF_MAX_ENTRIES || starts[t] + counts[t] > AF_MAX_ENTRIES))
        { res.status = 3; return res; }
    static const int kinds[2] = {2, 6};
    for (int k = 0; k < 2; k++)
    {
        int t = kinds[k];
        for (uint32_t i = 0; i < counts[t]; i++)
        {
            uintptr_t entry = armory + 32u * (uintptr_t)(starts[t] + i);
            uint32_t id = 0, type = 0;
            uint64_t entity = 0;
            if (read(entry, &id, 4) || read(entry + 8, &entity, 8) || read(entry + 16, &type, 4)) { res.status = 3; return res; }
            if (entity != 0 || id == 0 || type != (uint32_t)t) continue;
            res.empty++;
            uint64_t owner = 0;
            int found = AfEntityOf(read, map, id, &owner);
            if (found == 0) { res.unknown++; continue; }
            if (found == 2) { res.ambiguous++; continue; }
            if (write(entry + 8, &owner, 8)) { res.failed++; continue; }
            if (res.filled < 32) res.entities[res.filled] = owner;
            res.filled++;
        }
    }
    return res;
}

#endif
