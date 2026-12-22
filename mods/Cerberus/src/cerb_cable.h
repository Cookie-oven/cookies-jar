/* PLAS-3 Cerberus: our own cable between pack and gun.
 *
 * The line the Maxigun hangs between its backpack and the gun is the unit named at +0 of the pack's
 * TwoPointChainComponentData record. SDK 20 has no name for that component, so component_record cannot hand out our
 * pack's own record. This is the Thresher's one gated search (Optical-Arms-Fix src\core\seoa_find.c, proven in game with
 * its hose; the user's decision of 2026-11-19, "One gated search, fallback"), carried over as it is, for our pack:
 *
 * HellForge keeps a copied entity's own record in its own copy of the component's table: a private read-write block that
 * starts with the game's 32 bytes before the table ({?, type hash, "LDLD", 1, type hash, the table's byte size, ...}),
 * then the game's index (a hash index of `slots` rows {u64 entity, u32 record, u32 ?}: a key's row is found from
 * key % slots onwards, an empty row ends the search), then the records (the game's, then HellForge's own copies).
 *
 * Once a session, on a thread of its own (never the game's or HellForge's callback thread), the process's memory blocks
 * are walked (their first 32 bytes), bounded in time, blocks and rows. In a block that starts with the table's header:
 *   layout   the byte size fits the block; OUR pack's row (once) and the Maxigun Backpack's row inside the index; an index
 *            size at which both rows are where the game's hash index puts them; the base's record among the game's; ours
 *            inside the block;
 *   content  the four known cells in both records (the chain's bones); the base's unit == the Maxigun's belt; ours the
 *            belt or our cable.
 * Exactly one such record in the whole walk, or nothing is written. Under the lock, right before the write, all of it is
 * read and checked again; then the one u64 (our cable's unit) is written through hf->write and read back. On any doubt
 * nothing is written and the pack keeps the Maxigun's belt. A data reload checks the found record again (no new walk).
 * All reads go through hf->read. This game build only (the caller's gate). */
#ifndef CERB_CABLE_H
#define CERB_CABLE_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define CABLE_TABLE 0xE2851174u            /* the dl hash of "TwoPointChainComponentData" */
#define CABLE_STRIDE 136u                  /* the record's size */
#define CABLE_BELT_UNIT 0x9BA9F700137C6325ull   /* what the Maxigun Backpack's record holds at +0: the belt */
#define CABLE_CHECKS 4u
static const uint32_t kCableCheckAt[CABLE_CHECKS] = {8u, 12u, 80u, 84u};
static const uint32_t kCableCheckIs[CABLE_CHECKS] = {1u, 0x68393F4Bu, 0xE783D2BDu, 0x24B082D7u};
/* 0.2.1: where the cable starts. The record names the pack's node at +12: stock hose_attach, but the pack's own
 * animation moves that node (every clip keys it: drawn it sits 4.5 cm behind our port, firing it shakes 6 cm out to the side,
 * holstered / dropped it swings round the drum axis). The node under it (6DCB5E4D) is in none of the pack's clips; our pack's
 * build hangs it on the pack body in our port, so the mod names it at +12 and the cable starts in our port in every state.
 * Our record only, read back; the base's record keeps hose_attach. If that write fails the cable is still ours, from hose_attach. */
#define CABLE_START_AT 12u
#define CABLE_START_STOCK 0x68393F4Bu
#define CABLE_START_OURS 0x6DCB5E4Du
#ifndef CERB_CABLE_START
#define CERB_CABLE_START 1
#endif
#define CABLE_LDLD 0x444C444Cu
#define CABLE_NONE 0xFFFFFFFFu
#define CABLE_MAX_MS 2000u                 /* the walk's time cap */
#define CABLE_MAX_REGIONS 131072u          /* memory blocks looked at */
#define CABLE_MAX_TABLES 8u                /* blocks that start as the table */
#define CABLE_MAX_ROWS 1024u               /* index rows read in one table */
#define CABLE_MAX_RECORD 4096u             /* the highest record number taken */

/* A resource name's id, as the game hashes names (MurmurHash64A, seed 0). */
static inline uint64_t CableNameId(const char* name)
{
    const uint64_t m = 0xc6a4a7935bd1e995ull; const int r = 47;
    size_t len = strlen(name); uint64_t h = 0 ^ (len * m);
    const uint8_t* p = (const uint8_t*)name; const uint8_t* end = p + (len / 8) * 8;
    for (; p != end; p += 8) { uint64_t k; memcpy(&k, p, 8); k *= m; k ^= k >> r; k *= m; h ^= k; h *= m; }
    uint64_t tail = 0;
    for (size_t i = 0; i < (len & 7); i++) tail |= (uint64_t)p[i] << (8 * i);
    if (len & 7) { h ^= tail; h *= m; }
    h ^= h >> r; h *= m; h ^= h >> r;
    return h;
}

#define CABLE_NOT_ASKED (-2)
#define CABLE_FAILED (-1)                  /* not written (the log says why): the Maxigun's belt */
#define CABLE_PENDING 0
#define CABLE_WRITTEN 1
#define CABLE_ALREADY 2

typedef struct CableRow { uint64_t entity; uint32_t record, other; } CableRow;
typedef struct CableHit { uintptr_t block, record; uint32_t bytes, rows, index, our_row, base_row, base_record; } CableHit;
typedef struct CerbCable
{
    HfMod* mod;
    uint64_t entity, base_entity, value;   /* our pack, the Maxigun Backpack, our cable's unit */
    int asked;
    volatile LONG state;
    CableHit hit;
    uint32_t regions, tables, ms;
    char why[200], note[160];
    SRWLOCK lock;
} CerbCable;
static CerbCable g_cable = {.state = CABLE_NOT_ASKED, .lock = SRWLOCK_INIT};

static inline int CableRead(uintptr_t at, void* out, size_t size) { return at >= 0x10000 && HF_API(g_cable.mod)->read(at, out, size) == 0; }

/* The content checks on one record; *cell its u64 at +0 (the unit). `ours`: +12 may already name our start node. */
static inline int CableContent(uintptr_t record, uint64_t* cell, int ours)
{
    uint8_t r[CABLE_STRIDE];
    if (!CableRead(record, r, CABLE_STRIDE)) return 0;
    for (uint32_t k = 0; k < CABLE_CHECKS; k++)
    {
        uint32_t v;
        memcpy(&v, r + kCableCheckAt[k], 4);
        if (v != kCableCheckIs[k] && !(ours && kCableCheckAt[k] == CABLE_START_AT && v == CABLE_START_OURS)) return 0;
    }
    memcpy(cell, r, 8);
    return 1;
}
/* The table's header; *bytes its byte size (index and the game's records). */
static inline int CableHeader(uintptr_t block, uint32_t* bytes)
{
    uint32_t head[8];
    if (!CableRead(block, head, sizeof head) || head[1] != CABLE_TABLE || head[2] != CABLE_LDLD || head[3] != 1u || head[4] != CABLE_TABLE) return 0;
    *bytes = head[5];
    return 1;
}
/* Whether `key`'s row is at `row` in a hash index of `slots` rows: from key % slots on, no empty row before it. */
static inline int CableProbed(uintptr_t index, uint32_t slots, uint64_t key, uint32_t row)
{
    uint32_t at = (uint32_t)(key % slots);
    for (uint32_t i = 0; i < slots; i++)
    {
        if (at == row) return 1;
        uint64_t value;
        if (!CableRead(index + (uintptr_t)at * 16u, &value, 8) || value == 0 || value == key) return 0;
        at = at + 1u == slots ? 0 : at + 1u;
    }
    return 0;
}
/* The layout at index size `slots`, then the content. 1: *hit filled. */
static inline int CableAtSize(uintptr_t block, size_t size, uint32_t bytes, uint32_t slots, uint32_t mine_row, uint32_t mine, uint32_t base_row, uint32_t base, CableHit* hit)
{
    const CerbCable* f = &g_cable;
    const uintptr_t index = block + 32u;
    if ((uint64_t)slots * 16u > bytes) return 0;
    const uint64_t game_records = ((uint64_t)bytes - (uint64_t)slots * 16u) / CABLE_STRIDE;
    if (base >= game_records) return 0;
    const uintptr_t records = index + (uintptr_t)slots * 16u;
    if (records + ((uintptr_t)mine + 1u) * CABLE_STRIDE > block + size) return 0;
    if (!CableProbed(index, slots, f->entity, mine_row) || !CableProbed(index, slots, f->base_entity, base_row)) return 0;
    uint64_t base_cell = 0, mine_cell = 0;
    if (!CableContent(records + (uintptr_t)base * CABLE_STRIDE, &base_cell, 0) || base_cell != CABLE_BELT_UNIT) return 0;
    if (!CableContent(records + (uintptr_t)mine * CABLE_STRIDE, &mine_cell, 1) || (mine_cell != CABLE_BELT_UNIT && mine_cell != f->value)) return 0;
    hit->block = block; hit->record = records + (uintptr_t)mine * CABLE_STRIDE; hit->bytes = bytes; hit->rows = slots;
    hit->index = mine; hit->our_row = mine_row; hit->base_row = base_row; hit->base_record = base;
    return 1;
}
/* Layout and content in one block that starts with the table's header: 1 found (our record), 0 not here (why). */
static inline int CableInBlock(uintptr_t block, size_t size, CableHit* hit, const char** why)
{
    const CerbCable* f = &g_cable;
    const uintptr_t index = block + 32u;
    uint32_t bytes = 0;
    if (!CableHeader(block, &bytes)) return 0;
    if (bytes < 32u || 32u + (uint64_t)bytes > size) { *why = "the table's byte size does not fit its block"; return 0; }
    const uint32_t most = bytes / 16u < CABLE_MAX_ROWS ? bytes / 16u : CABLE_MAX_ROWS;
    uint32_t mine = CABLE_NONE, base = CABLE_NONE, mine_row = 0, base_row = 0;
    for (uint32_t i = 0; i < most; i++)
    {
        CableRow row;
        if (!CableRead(index + (uintptr_t)i * 16u, &row, sizeof row)) break;
        if (row.entity == f->entity)
        {
            if (mine != CABLE_NONE) { *why = "our pack's row twice"; return 0; }
            mine = row.record; mine_row = i;
        }
        else if (row.entity == f->base_entity && base == CABLE_NONE) { base = row.record; base_row = i; }
    }
    if (mine == CABLE_NONE) { *why = "no row of our pack"; return 0; }
    if (base == CABLE_NONE) { *why = "no row of the Maxigun Backpack"; return 0; }
    if (mine == base || mine >= CABLE_MAX_RECORD || base >= CABLE_MAX_RECORD) { *why = "the rows' record numbers do not fit"; return 0; }
    const uint32_t last_row = mine_row > base_row ? mine_row : base_row;
    for (uint32_t slots = last_row + 1u; slots <= most; slots++)
        if (CableAtSize(block, size, bytes, slots, mine_row, mine, base_row, base, hit)) return 1;
    *why = "no index size at which both rows sit where the game's index puts them and both records read as a chain's";
    return 0;
}
/* The found record still the one: header and byte size, both rows, both records' content. *cell: ours now. */
static inline int CableStillValid(uint64_t* cell)
{
    const CerbCable* f = &g_cable;
    const CableHit* h = &f->hit;
    const uintptr_t index = h->block + 32u;
    uint32_t bytes = 0;
    CableRow row;
    if (!CableHeader(h->block, &bytes) || bytes != h->bytes) return 0;
    if (!CableRead(index + (uintptr_t)h->our_row * 16u, &row, sizeof row) || row.entity != f->entity || row.record != h->index) return 0;
    if (!CableRead(index + (uintptr_t)h->base_row * 16u, &row, sizeof row) || row.entity != f->base_entity || row.record != h->base_record) return 0;
    if (!CableProbed(index, h->rows, f->entity, h->our_row) || !CableProbed(index, h->rows, f->base_entity, h->base_row)) return 0;
    const uintptr_t records = index + (uintptr_t)h->rows * 16u;
    uint64_t base_cell = 0;
    if (!CableContent(records + (uintptr_t)h->base_record * CABLE_STRIDE, &base_cell, 0) || base_cell != CABLE_BELT_UNIT) return 0;
    if (h->record != records + (uintptr_t)h->index * CABLE_STRIDE) return 0;
    return CableContent(h->record, cell, 1) && (*cell == CABLE_BELT_UNIT || *cell == f->value);
}
/* Under the lock: checked again, then the one write, then read back. 1 written, 2 already ours, 0 not (why). */
static inline int CableWriteFound(const char* when)
{
    CerbCable* f = &g_cable;
    uint64_t cell = 0;
    uint32_t start = 0;
    if (!CableStillValid(&cell) || !CableRead(f->hit.record + CABLE_START_AT, &start, 4)) { snprintf(f->why, sizeof f->why, "the found record did not validate again (%s): nothing written", when); return 0; }
    const uint32_t want = CERB_CABLE_START ? CABLE_START_OURS : start;
    if (cell == f->value && start == want) return 2;
    if (cell != f->value)
    {
        if (HF_API(f->mod)->write(f->hit.record, &f->value, 8) != 0) { snprintf(f->why, sizeof f->why, "HellForge refused the write (%s)", when); return 0; }
        if (!CableRead(f->hit.record, &cell, 8) || cell != f->value) { snprintf(f->why, sizeof f->why, "written but it does not read back (%s)", when); return 0; }
    }
    f->note[0] = 0;
    if (start != want)
    {
        uint32_t back = 0;
        if (HF_API(f->mod)->write(f->hit.record + CABLE_START_AT, &want, 4) != 0 || !CableRead(f->hit.record + CABLE_START_AT, &back, 4) || back != want)
            snprintf(f->note, sizeof f->note, "its start NOT moved (%s): it starts from the pack's animated hose node", when);
        else snprintf(f->note, sizeof f->note, "it starts from our port's still node %08X", want);
    }
    return 1;
}
/* The walk itself (the search's own thread). */
static inline void CableWalk(void)
{
    CerbCable* f = &g_cable;
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    const ULONGLONG start = GetTickCount64();
    uintptr_t at = (uintptr_t)info.lpMinimumApplicationAddress, end = (uintptr_t)info.lpMaximumApplicationAddress;
    uint32_t hits = 0, capped = 0;
    CableHit found;
    memset(&found, 0, sizeof found);
    const char* why = "no block starts as the table";
    while (at < end)
    {
        if (f->regions >= CABLE_MAX_REGIONS) { capped = 1; why = "the block cap was reached"; break; }
        if (GetTickCount64() - start > CABLE_MAX_MS) { capped = 1; why = "the time cap was reached"; break; }
        MEMORY_BASIC_INFORMATION region;
        if (VirtualQuery((LPCVOID)at, &region, sizeof region) != sizeof region || region.RegionSize == 0) break;
        uintptr_t block = (uintptr_t)region.BaseAddress;
        at = block + region.RegionSize;
        f->regions++;
        if (region.State != MEM_COMMIT || region.Type != MEM_PRIVATE || region.Protect != PAGE_READWRITE || region.AllocationBase != region.BaseAddress) continue;
        uint32_t bytes = 0;
        if (!CableHeader(block, &bytes)) continue;
        if (++f->tables > CABLE_MAX_TABLES) { capped = 1; why = "more blocks start as the table than the cap"; break; }
        CableHit hit;
        const char* here = NULL;
        if (!CableInBlock(block, region.RegionSize, &hit, &here)) { if (here != NULL && hits == 0) why = here; continue; }
        hits++;
        found = hit;
    }
    f->ms = (uint32_t)(GetTickCount64() - start);
    AcquireSRWLockExclusive(&f->lock);
    long state = CABLE_FAILED;
    if (capped || hits == 0) snprintf(f->why, sizeof f->why, "%s", why);
    else if (hits > 1) snprintf(f->why, sizeof f->why, "%u blocks hold a record that reads as ours: not sure which", hits);
    else
    {
        f->hit = found;
        int done = CableWriteFound("before the write");
        if (done == 1) state = CABLE_WRITTEN;
        else if (done == 2) state = CABLE_ALREADY;
    }
    if (state == CABLE_FAILED)
    {
        f->hit.record = 0;
        HF_API(f->mod)->log(f->mod, "cable: the pack's chain record searched for: %u memory blocks looked at in %u ms, %u start as the table, %u hold our record: "
            "NOT written (%s); the pack keeps the Maxigun's belt", f->regions, f->ms, f->tables, hits, f->why);
    }
    else
        HF_API(f->mod)->log(f->mod, "cable: the pack's chain record searched for: %u memory blocks looked at in %u ms, %u start as the table; our record at %p "
            "(block %p, %u rows, record %u) checked twice: %s", f->regions, f->ms, f->tables, (void*)f->hit.record, (void*)f->hit.block, f->hit.rows, f->hit.index,
            state == CABLE_WRITTEN ? "written: our cable hangs between pack and gun" : "already our cable");
    if (state != CABLE_FAILED)
    {
        uint32_t r[CABLE_STRIDE / 4];      /* the whole record once, to learn its other cells (where a dropped gun parks the cable's end) */
        char line[CABLE_STRIDE / 4 * 9 + 1];
        line[0] = 0;
        if (CableRead(f->hit.record, r, CABLE_STRIDE))
            for (uint32_t k = 0; k < CABLE_STRIDE / 4; k++) snprintf(line + k * 9, sizeof line - k * 9, "%08X ", r[k]);
        HF_API(f->mod)->log(f->mod, "cable: %s; the record now (u32 from +0): %s", f->note[0] ? f->note : "start as it was", line[0] ? line : "(unreadable)");
    }
    InterlockedExchange(&f->state, state);
    ReleaseSRWLockExclusive(&f->lock);
}
static DWORD WINAPI CableThread(void* parameter) { (void)parameter; CableWalk(); return 0; }

/* Asks for the search, once a session, after the entities are made. `sync` (the offline test) walks on the caller's thread. */
static inline int CableAsk(HfMod* mod, uint64_t pack, uint64_t base_pack, uint64_t cable_unit, const char* when, int sync)
{
    CerbCable* f = &g_cable;
    if (f->asked) return 1;
    if (mod == NULL || pack == 0 || base_pack == 0 || pack == base_pack || cable_unit == 0 || cable_unit == CABLE_BELT_UNIT) return 0;
    f->asked = 1; f->mod = mod; f->entity = pack; f->base_entity = base_pack; f->value = cable_unit;
    InterlockedExchange(&f->state, CABLE_PENDING);
    HF_API(mod)->log(mod, "cable: asked for (%s): pack %016llx, its unit to become %016llx", when, (unsigned long long)pack, (unsigned long long)cable_unit);
    if (sync) { CableWalk(); return 1; }
    HANDLE thread = CreateThread(NULL, 0, CableThread, NULL, 0, NULL);
    if (thread != NULL) { CloseHandle(thread); return 1; }
    InterlockedExchange(&f->state, CABLE_FAILED);
    HF_API(mod)->log(mod, "cable: no thread of its own (Windows error %lu): not searched, the pack keeps the Maxigun's belt", (unsigned long)GetLastError());
    return 0;
}
static inline int CableState(void) { MemoryBarrier(); return g_cable.asked ? (int)g_cable.state : CABLE_NOT_ASKED; }
/* A data reload (ENTITIES_READY again): the found record checked again, written again only if it still validates. */
static inline void CableReload(void)
{
    CerbCable* f = &g_cable;
    if (!f->asked) return;
    AcquireSRWLockExclusive(&f->lock);
    long state = f->state;
    if (f->hit.record != 0 && (state == CABLE_WRITTEN || state == CABLE_ALREADY))
    {
        f->why[0] = 0;
        int done = CableWriteFound("a data reload");
        if (done == 0)
        {
            f->hit.record = 0;
            InterlockedExchange(&f->state, CABLE_FAILED);
            HF_API(f->mod)->log(f->mod, "cable: the record after a data reload: %s; the Maxigun's belt until the next session", f->why);
        }
        else if (done == 1) HF_API(f->mod)->log(f->mod, "cable: the record after a data reload: checked twice, written again%s%s", f->note[0] ? "; " : "", f->note);
    }
    ReleaseSRWLockExclusive(&f->lock);
}
#endif
