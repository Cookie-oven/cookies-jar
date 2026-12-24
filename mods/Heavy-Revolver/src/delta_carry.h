/* Other mods' attachment edits, carried over. As soon as any mod adds an attachment (our two sights), HellForge 0.5.0 gives the
 * game a grown COPY of its entity delta table (what attachments change), while its stats edits (a Breaker drum's ammunition,
 * heat sinks) still go to the ORIGINAL table, which the game no longer reads: those edits would be lost (HellForge#582).
 * This finds the original and copies each edited value into the copy. It only touches the fields HellForge's own editor knows
 * (delta_fields.h), only where the copy still holds the untouched value, and does nothing when no copy is in use or anything
 * looks different from build 25480438. */
#pragma once
#include <windows.h>
#include <string.h>
#include "delta_fields.h"
#define CA_BUILD "25480438"
#define CA_GLOBAL 0x346BF98u              /* game.dll: the entity manager ... */
#define CA_TABLE 0xF12E98u                /* ... and in it the pointer to the delta table's header */
#define CA_BLOCK 349570u                  /* the original's allocation */
#define CA_HASH 1748918351u
#define CA_LDLD 0x444C444Cu
#define CA_HEAD 28u
#define CA_DATA 110052u                   /* from the header to the data bytes */
#define CA_DATA_BYTES 239490u

typedef struct CaTable { uint64_t at, count; } CaTable;
static struct { int state; uint32_t tries, carried, shown; uintptr_t old, live; float wait, age; uint32_t last[CA_FIELDS]; uint8_t mine[CA_FIELDS]; } ca;      /* state: 0 looking, 1 carrying, -1 off */

static uintptr_t CaOriginal(const HfApi* hf)
{
    static const uint32_t want[7] = {CA_HASH, CA_LDLD, 1u, CA_HASH, CA_BLOCK - CA_HEAD, 1u, 0u};
    MEMORY_BASIC_INFORMATION m; uintptr_t a = 0x10000, found = 0;
    while (VirtualQuery((void*)a, &m, sizeof m) == sizeof m)
    {
        uintptr_t next = (uintptr_t)m.BaseAddress + m.RegionSize; uint32_t head[7];
        if (m.State == MEM_COMMIT && m.RegionSize >= CA_BLOCK && m.RegionSize <= CA_BLOCK + 65536u && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) &&
            hf->read((uintptr_t)m.BaseAddress, head, sizeof head) == 0 && memcmp(head, want, sizeof want) == 0)
        {
            if (found) return 0;                                                     /* two of them: which one is edited is not known */
            found = (uintptr_t)m.BaseAddress;
        }
        if (next <= a) break;
        a = next;
    }
    return found;
}

/* How many of the known fields hold their untouched value in the data at `d`; -1: not readable. */
static int CaUntouched(const HfApi* hf, uintptr_t d)
{
    int n = 0;
    for (uint32_t k = 0; k < CA_FIELDS; k++) { uint32_t v; if (hf->read(d + kCaField[k][0], &v, 4) != 0) return -1; n += v == kCaField[k][1]; }
    return n;
}

/* The data bytes of the table the game reads now. 0: not there; 1: the original itself is in use; 2: a grown copy, *data set. */
static int CaLive(const HfApi* hf, uintptr_t game, uintptr_t* data)
{
    uintptr_t manager = 0, header = 0; CaTable t[5];
    if (hf->read(game + CA_GLOBAL, &manager, 8) != 0 || manager == 0 || hf->read(manager + CA_TABLE, &header, 8) != 0 || header == 0 || hf->read(header, t, sizeof t) != 0) return 0;
    if (t[4].at == 0 || t[4].count < CA_DATA_BYTES || t[4].count > 64u * 1024u * 1024u) return 0;
    if (t[4].at == header + CA_DATA) return 1;
    *data = (uintptr_t)t[4].at; return 2;
}

static void CaStop(HfMod* mod, const char* why) { ca.state = -1; HF_API(mod)->log(mod, "attachment edits: %s; other mods' attachment edits may not reach the game while our sights are in", why); }

static void CaStep(HfMod* mod, uintptr_t game)
{
    const HfApi* hf = HF_API(mod); uintptr_t live = 0; int kind = CaLive(hf, game, &live);
    if (kind == 0) return;                                                            /* not loaded yet: looking costs three reads */
    if (kind == 1) { if (!ca.shown) { ca.shown = 1; hf->log(mod, "attachment edits: the game reads its own table, nothing to carry over"); } return; }
    if (ca.state == 0 || live != ca.live)
    {
        uintptr_t old = CaOriginal(hf);
        if (old == 0) { if (++ca.tries >= 20u) CaStop(mod, "the original table was not found, or found twice"); return; }
        int a = CaUntouched(hf, old + CA_HEAD + CA_DATA), b = CaUntouched(hf, live), most = CA_FIELDS * 3 / 4;
        if (a < most || b < most) { CaStop(mod, "the tables do not look like this game build's"); hf->log(mod, "attachment edits: %d and %d of %d fields known", a, b, CA_FIELDS); return; }
        ca.state = 1; ca.old = old + CA_HEAD + CA_DATA; ca.live = live; memset(ca.mine, 0, sizeof ca.mine);
        hf->log(mod, "attachment edits: grown table at %p, original at %p; %d of %d fields edited there", (void*)live, (void*)old, CA_FIELDS - a, CA_FIELDS);
    }
    uint32_t head[2]; if (hf->read(ca.old - CA_DATA - CA_HEAD, head, 8) != 0 || head[0] != CA_HASH || head[1] != CA_LDLD) { CaStop(mod, "the original table is gone"); return; }
    uint32_t n = 0;
    for (uint32_t k = 0; k < CA_FIELDS; k++)
    {
        uint32_t o, g, at = kCaField[k][0], base = kCaField[k][1];
        if (hf->read(ca.old + at, &o, 4) != 0 || hf->read(live + at, &g, 4) != 0) return;
        if (o == g) { if (o != base) { ca.last[k] = o; ca.mine[k] = 1; } continue; }      /* the same already (copied by the loader, or by us): later changes of it are followed */
        if (!(g == base || (ca.mine[k] && g == ca.last[k]))) continue;      /* somebody wrote the copy itself: theirs stays */
        if (o == base && !ca.mine[k]) continue;
        if (hf->write(live + at, &o, 4) != 0) { CaStop(mod, "the game's table could not be written"); return; }
        ca.last[k] = o; ca.mine[k] = o != base; n++;
    }
    if (n) { ca.carried += n; hf->log(mod, "attachment edits: %u carried over (%u so far)", n, ca.carried); }
}

/* Often in the first minute (edits arrive while the game loads), then now and then (live edits). */
static void CaTick(HfMod* mod, float dt, uintptr_t game)
{
    if (ca.state < 0 || game == 0) return;
    ca.age += dt; ca.wait -= dt; if (ca.wait > 0.0f) return;
    ca.wait = ca.age < 60.0f ? 0.5f : 5.0f; CaStep(mod, game);
}
