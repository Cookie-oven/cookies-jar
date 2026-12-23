/* The Apex's and Nova's preview videos (2.25.2). The stratagems are copies of the Recoilless (130) and the Quasar (149),
 * whose records name their bases' preview videos, so the warbond, the armory and the stratagem picker played the
 * Recoilless's and Quasar's. The live game's Apex and Nova videos are the two of its 98 (archive e4d793e60c63aa56) that
 * HellForge's build has not got; data/e4d793e60c63aa56.patch_0 carries them. Each copy's record (stratagem_row, 400
 * bytes) is searched for a word naming one of this build's 96 videos (soa_videos.h: a 64-bit id, or its upper or lower
 * half), and that word takes the new video's id. Every match is logged; nothing is written when none is found. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_videos.h"

#define ROW_BYTES 400u

static int Known(uint64_t v)
{
    for (size_t i = 0; i < sizeof kSoaOldVideos / sizeof kSoaOldVideos[0]; i++) if (kSoaOldVideos[i] == v) return 1;
    return 0;
}
static int KnownHalf(uint32_t v, int high)
{
    if (!v) return 0;
    for (size_t i = 0; i < sizeof kSoaOldVideos / sizeof kSoaOldVideos[0]; i++)
        if ((uint32_t)(high ? kSoaOldVideos[i] >> 32 : kSoaOldVideos[i]) == v) return 1;
    return 0;
}

/* Points stratagem `type`'s record at `video`; `who` names it in the log. */
void soa_video_swap(HfMod* mod, uint32_t type, uint64_t video, const char* who)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t row = hf->size > offsetof(HfApi, stratagem_row) && hf->stratagem_row ? hf->stratagem_row(type) : 0;
    uint8_t b[ROW_BYTES];
    if (!row || hf->read(row, b, sizeof b) != 0) { hf->log(mod, "%s video: its stratagem row is not readable: left", who); return; }
    int found = 0, done = 0;
    for (uint32_t o = 0; o + 8 <= ROW_BYTES; o += 4)
    {
        uint64_t q;
        memcpy(&q, b + o, 8);
        if (q == video) { hf->log(mod, "%s video: +0x%03X already names %016llx", who, o, (unsigned long long)video); done++; continue; }
        if (o % 8 == 0 && Known(q))
        {
            found++;
            int ok = hf->write(row + o, &video, 8) == 0;
            hf->log(mod, "%s video: +0x%03X named this build's %016llx: now %016llx (%s)", who, o, (unsigned long long)q,
                (unsigned long long)video, ok ? "written" : "refused");
            done += ok;
            o += 4;
        }
    }
    for (uint32_t o = 0; !found && !done && o + 4 <= ROW_BYTES; o += 4)
    {
        uint32_t d;
        memcpy(&d, b + o, 4);
        if (KnownHalf(d, 1) || KnownHalf(d, 0))
            hf->log(mod, "%s video: +0x%03X holds %08x, half of a known video id (not changed: a 32-bit reference is not reviewed)", who, o, d);
    }
    if (!found && !done) hf->log(mod, "%s video: its stratagem row names none of this build's 96 preview videos: left", who);
}

/* 2.25.6: the Apex's and Nova's own preview videos. A stratagem's record names its preview by its own 32-bit id
 * (+0x008), the low half of a row's key in a static table in game.dll (SOA_VIDEO_TABLE_RVA, 96 rows {4, video, package,
 * 0, 0, key}), which the game reads where it is (2.25.3-2.25.5: no copy, no pointer to it). The copies kept their bases'
 * ids, so they showed the Recoilless's and Quasar's. On its own thread in the ship: every stratagem record in memory is
 * found by that id (a record: +0 type under 1024, +4 a stable id, +8 a row's id), the rows no record names are this
 * build's videos of stratagems it has not got, and the first two of them become the Apex's and Nova's: each row's video
 * is the live one (data/e4d793e60c63aa56.patch_0) and the stratagem's +0x008 is that row's id. Everything is logged;
 * with fewer than two such rows, or video = off in amw20-apex.ini's [preview] section, nothing is written. */
#define SOA_MAX_RECORD_TYPES 1024u
static HfMod* g_vm;
static uint32_t g_apexType, g_novaType;
static DWORD WINAPI PreviewVideos(void* arg)
{
    (void)arg;
    Sleep(20000);   /* every mod's stratagems registered and their records filled before the scan */
    HfMod* mod = g_vm;
    const HfApi* hf = HF_API(mod);
    uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll");
    int same = 0;
    for (int i = 0; game && i < 96; i++)
    {
        uint64_t row[6];
        if (hf->read(game + SOA_VIDEO_TABLE_RVA + 0x30u * (uint32_t)i, row, sizeof row) == 0 && row[0] == 4 && row[5] == kSoaVideoKeys[i]) same++;
    }
    if (same != 96) { hf->log(mod, "preview videos: the video table is not the reviewed one (%d of 96 rows): left", same); return 0; }
    static uint8_t used[96];
    unsigned records = 0;
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t p = 0x10000;
    while (VirtualQuery((void*)p, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress;
        size_t size = mbi.RegionSize;
        int rw = mbi.State == MEM_COMMIT && (mbi.Protect == PAGE_READWRITE || mbi.Protect == PAGE_WRITECOPY) && !(mbi.Protect & PAGE_GUARD);
        if (rw && (mbi.Type == MEM_PRIVATE || mbi.Type == MEM_IMAGE) && size <= (size_t)1 << 31)
        {
            static uint32_t buf[1 << 18];
            for (size_t off = 0; off < size; off += sizeof buf)
            {
                size_t len = size - off < sizeof buf ? size - off : sizeof buf;
                if (hf->read(base + off, buf, len) != 0) continue;
                for (size_t i = 0; i + 2 < len / 4; i += 2)   /* records are 8-byte aligned */
                {
                    uint32_t id = buf[i + 2];
                    if (buf[i] >= SOA_MAX_RECORD_TYPES || !buf[i + 1] || !id) continue;
                    for (int r = 0; r < 96; r++)
                        if (id == (uint32_t)kSoaVideoKeys[r])
                        {
                            if (buf[i] != g_apexType && buf[i] != g_novaType) { if (!used[r]) records++; used[r] = 1; }
                            break;
                        }
                }
            }
        }
        uintptr_t next = base + size;
        if (next <= p) break;
        p = next;
    }
    int freeRows[96], nfree = 0;
    for (int r = 0; r < 96; r++) if (!used[r]) freeRows[nfree++] = r;
    hf->log(mod, "preview videos: %u stratagem record(s) name %d of the 96 preview rows; %d row(s) no stratagem names", records, 96 - nfree, nfree);
    for (int k = 0; k < nfree && k < 12; k++)
        hf->log(mod, "preview videos: row %d (video %016llx, id %08x) is named by no stratagem", freeRows[k],
            (unsigned long long)kSoaVideoRowIds[freeRows[k]], (uint32_t)kSoaVideoKeys[freeRows[k]]);
    /* 2.25.7: the game had read the rows' videos before the 20 s, so 2.25.6's row writes showed rows 0 and 1's own
     * videos (a minefield, the AT emplacement). The live videos are now in data/e4d793e60c63aa56.patch_0 under those two
     * rows' video ids, so only the stratagems' ids change: the Apex takes row 0, the Nova row 1, if no stratagem names them. */
    const struct { uint32_t type; int row; const char* who; } kMine[2] = {{g_apexType, 0, "AMW-20 Apex"}, {g_novaType, 1, "LAS-44 Nova"}};
    for (int m = 0; m < 2; m++)
    {
        int r = kMine[m].row;
        if (used[r]) { hf->log(mod, "preview videos: %s: row %d is named by a stratagem of this build: left", kMine[m].who, r); continue; }
        uintptr_t rec = hf->size > offsetof(HfApi, stratagem_row) && hf->stratagem_row ? hf->stratagem_row(kMine[m].type) : 0;
        uint32_t id = (uint32_t)kSoaVideoKeys[r], was = 0;
        if (!rec || hf->read(rec + 8, &was, 4) != 0) { hf->log(mod, "preview videos: %s: its stratagem row is not readable: left", kMine[m].who); continue; }
        int b = hf->write(rec + 8, &id, 4) == 0;
        /* 2.25.8: a key belongs to the row after it ({key, 4, video, package, 0, 0}): the id of "row" r plays row r+1's video */
        hf->log(mod, "preview videos: %s: id %08x plays video %016llx (the live one in this mod's data), its id %08x -> %08x (%s)", kMine[m].who, id,
            (unsigned long long)kSoaVideoRowIds[r + 1], was, id, b ? "written" : "refused");
    }
    return 0;
}
void soa_video_probe(HfMod* mod, uint32_t apexType, uint32_t novaType)
{
    static int done;
    if (done++) return;
    char ini[MAX_PATH] = {0};
    const char* folder = HF_API(mod)->mod_folder ? HF_API(mod)->mod_folder(mod) : NULL;
    if (folder && folder[0])
    {
        snprintf(ini, sizeof ini, "%s\\amw20-apex.ini", folder);
        char v[16] = {0};
        GetPrivateProfileStringA("preview", "video", "on", v, sizeof v, ini);
        if (!_stricmp(v, "off")) { HF_API(mod)->log(mod, "preview videos: off in amw20-apex.ini: the Apex and Nova keep their bases' videos"); return; }
    }
    g_vm = mod; g_apexType = apexType; g_novaType = novaType;
    HANDLE t = CreateThread(NULL, 0, PreviewVideos, NULL, 0, NULL);
    if (t) CloseHandle(t);
}
