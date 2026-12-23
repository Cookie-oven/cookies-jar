/* Scope of Authority cosmetics (personal use): the SS-33 Mimetic Marshal, SS-15 Focal Point and SS-500 Pale Prosecutor
 * (Superstore, 2.10.0: its resources come from the data spec into archive 1308bf1fbd277eb2) armours and helmets, the
 * Arctic Decree cape (the Pale Prosecutor's, 2.10.1),
 * the Mimetic Mesh and Boundary Banner capes, and the Stationary Shroud passive (an approximation), added as new items.
 *
 *   kits      the game keeps its armour kit table as the loaded table file with every offset made a pointer, and the
 *             customization manager ([game.dll + 0x33264F8]) points at a list of its rows (+0, count +8; HellForge's
 *             passives.c reads the same). The new kits (cos_data.h, from the newer build's table in this build's layout:
 *             no camouflage lists) are put in memory of their own and the manager's list is replaced by a longer copy.
 *             Their models, materials and textures load from an armour archive this build has (COS_HOST_ARCHIVE), whose
 *             data patch carries the newer build's (hellforge-data.json).
 *   passive   a passive table of 32 rows (+0x20, count +0x28) indexed by passive id (+0x30, 42 ids): id 22 is unused,
 *             so the armours' Stationary Shroud becomes id 22 (2.11.0, nearer the newer game's): its own description,
 *             35% smaller detection range only while still and crouched or prone (ShroudTick switches the value), 15%
 *             less noise when moving (its own), and +15 ergonomics for its 35% less sway (no sway modifier here).
 *   text      the kits' names and descriptions and the passive's name: the engine's text function (the slot HellForge
 *             hooks for its weapons) gets a detour of its own in front of HellForge's.
 *   items     the backend lists HellForge's registered items (<session>/registered-items.json) in the catalogue and the
 *             inventory as copies of a base item: each kit is listed as a copy of a parentless kit of its type, and the
 *             list is kept holding them (HellForge rewrites the file as weapons and stratagems register). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */
int soa_on_game_thread(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user);
int soa_install_root(const HfApi* hf, HfMod* mod, char* out, size_t size);
#include "cos_data.h"
#include "planet_camo.h"

#define COS_MANAGER 0x33264F8u
#define COS_ENGINE_API 0x3326308u
#define COS_VANILLA_KITS 411u
#define COS_VANILLA_PASSIVES 32u

static HfMod* g_mod;
static uintptr_t g_game;
/* soa-cosmetics.ini: each set's camouflage (auto, default, forest, desert, arctic, crimson). auto (-1) follows the
 * mission's planet as the newer build's adaptive camouflage does: the backend's mission reports (<session>\backend\
 * mission-bodies: Operation_Create has the planet index) say where the operation is, kPlanetCamo maps the planet to a
 * colour set, and the kits' pieces get that set's colour LUTs from the operation's creation until its mission ends
 * (default aboard the ship). The pieces are in the mod's own memory, read when a Helldiver is dressed. */
static int g_camoMarshal = -1, g_camoFocal = -1, g_camoPale = -1;
static uint8_t* g_blob;
static const char* const kCamoNames[5] = {"default", "forest", "desert", "arctic", "crimson"};
static int CamoOf(const char* v)
{
    for (int i = 4; i >= 0; i--) if (strstr(v, kCamoNames[i])) return i;
    return strstr(v, "auto") ? -1 : -2;
}
static unsigned g_emote;
static int g_kitsOff;         /* soa-cosmetics.ini armour_kits = off (2.23.6, a test): the armour kits are not added */
static int g_shroudCounted;   /* soa-cosmetics.ini shroud_row = counted: the passive table's count includes the Shroud's row */
static void ReadIni(void)
{
    char path[MAX_PATH], line[256];
    snprintf(path, sizeof path, "%s\\soa-cosmetics.ini", HF_API(g_mod)->mod_folder(g_mod));
    FILE* f = fopen(path, "r");
    while (f && fgets(line, sizeof line, f))
    {
        char* eq = strchr(line, '=');
        if (!eq || line[0] == ';') continue;
        if (strncmp(line, "armour_kits", 11) == 0) { g_kitsOff = strstr(eq, "off") != NULL; continue; }
        if (strncmp(line, "shroud_row", 10) == 0) { g_shroudCounted = strstr(eq, "counted") != NULL; continue; }
        if (strncmp(line, "emote_test", 10) == 0) { long n = strtol(eq + 1, NULL, 10); if (n >= 1 && n <= 17) g_emote = (unsigned)n - 1; continue; }
        int c = CamoOf(eq);
        if (c < -1) continue;
        if (strncmp(line, "mimetic_marshal", 15) == 0) g_camoMarshal = c;
        else if (strncmp(line, "focal_point", 11) == 0) g_camoFocal = c;
        else if (strncmp(line, "pale_prosecutor", 15) == 0) g_camoPale = c;
    }
    if (f) fclose(f);
    HF_API(g_mod)->log(g_mod, "SoA cosmetics: camouflage Mimetic Marshal %s, Focal Point %s", g_camoMarshal < 0 ? "auto (the planet's)" : kCamoNames[g_camoMarshal],
        g_camoFocal < 0 ? "auto (the planet's)" : kCamoNames[g_camoFocal]);
}
static int IsMarshal(uint32_t kit) { return kit == 0x983C1AC3u || kit == 0xA0350465u || kit == 0x8773C781u; }
static int IsPale(uint32_t kit) { return kit == 0x0B2045C7u || kit == 0x7462879Au || kit == 0x6BCFE4D1u; }

/* the pieces' colour LUTs for a planet colour set (0 default .. 4 crimson); a set fixed in the ini keeps its own */
static int g_applied = -9;
/* The camouflage is changed only during a loading screen (HF_STATE_PREPARE_MISSION / _PREPARE_SHIP, on the game thread):
 * a piece's LUT that changes while a Helldiver or a preview wears it is released as the other one, and the game then
 * frees textures still in use (2.13.6: crashes scrolling helmets in the hellpod after an operation set the planet's
 * camouflage). Until then the wanted one waits in g_want. */
static volatile LONG g_want = 0, g_dirty, g_live;
static void DoCamo(int planet);
static void ApplyCamo(int planet)
{
    InterlockedExchange(&g_want, planet);
    if (!g_live) DoCamo(planet);
}
static void DoCamo(int planet)
{
    if (!g_blob || (planet == g_applied && !g_dirty)) return;
    InterlockedExchange(&g_dirty, 0);
    for (unsigned i = 0; i < sizeof kCosCamo / sizeof kCosCamo[0]; i++)
    {
        int fixed = IsMarshal(kCosCamo[i].kit) ? g_camoMarshal : IsPale(kCosCamo[i].kit) ? g_camoPale : g_camoFocal;
        uint64_t lut = kCosCamo[i].lut[fixed >= 0 ? fixed : planet];
        if (!lut) lut = kCosCamo[i].lut[0];
        if (lut) memcpy(g_blob + kCosCamo[i].at, &lut, 8);
    }
    g_applied = planet;
    HF_API(g_mod)->log(g_mod, "SoA cosmetics: camouflage %s (Mimetic Marshal %s, Focal Point %s)", kCamoNames[planet],
        kCamoNames[g_camoMarshal >= 0 ? g_camoMarshal : planet], kCamoNames[g_camoFocal >= 0 ? g_camoFocal : planet]);
}

/* the mod menu's camouflage choice for each set: -1 auto (the planet's), 0 default, 1 forest, 2 desert, 3 arctic; -2 leaves
 * that set as it is. Applied again at once, for the planet now in use; a Helldiver dressed after it wears it. */
void cos_set_camo(int marshal, int focal, int pale)
{
    if (pale >= -1 && pale <= 4) g_camoPale = pale;
    if (marshal >= -1 && marshal <= 4) g_camoMarshal = marshal;
    if (focal >= -1 && focal <= 4) g_camoFocal = focal;
    InterlockedExchange(&g_dirty, 1);   /* shown from the next loading screen (a change now could crash a preview) */
    if (!g_live) DoCamo(g_want);
}

static int Rd(uintptr_t at, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, out, n, &got) && got == n;
}

/* ---- text ---------------------------------------------------------------------------------------------------- */
typedef const char* (*TextFn)(uint32_t id, void* a, void* b, void* c);
static TextFn g_prevText;
/* the LONGSHOT title and the two player cards. This build keeps its titles and player cards in fixed tables in game.dll's
 * data (found 2.0.3/2.0.4): titles are 0x68-byte records {item, index, name text, ...} at +0x32AF3E0 (60), player cards
 * 24-byte records {material, name texts (upper, cased), item} from +0x32C9968 (90). A few of their items are in no
 * catalogue of this build (unobtainable), so their records are reused: the item is listed (registered items, a copy of
 * an obtainable one) and the record shows the new title or card. Each record is checked byte for byte before it is
 * changed. */
#define COS_TITLE_LONGSHOT 0xF12F575Eu
#define COS_TITLE_TEMPLATE 436363760u            /* SPACE CADET */
#define COS_CARD_TEMPLATE 1541157352u            /* a player card of the catalogue */
static const struct { uint32_t rva, item, index, text_old, text_new; uint64_t symbol_old, symbol_new, large_old, large_new; } kTitle = {
    0x32B0BD8u, 0x5592927Du, 59u, 0x498AE374u, COS_TITLE_LONGSHOT, 0x61EE2BA736750CADull, 0xA48BD4C012C54CD1ull,
    0x092B196230D6A54Full, 0xB03031AA11FAB904ull};   /* symbol +16 (128 x 160), large symbol +24 (336 x 336) */
static const struct { uint32_t rva, item; uint64_t mat_old, names_old, mat_new, names_new; const char* name; } kCards[2] = {
    /* Vector of Victory's record (+0x32CA118, item 0AC2166D) is never listed (2.0.5, 2.0.6): Executioner's Canopy's instead */
    /* 2.27.0: new items (the top 32 bits of their unit names' hashes), cards 90 and 91 of the moved table (soa_cards.c);
     * rva and the _old values are 2.26's misread records, kept for reference only */
    {0x32C9C50u, 0x31623A53u, 0x8615AE358639A12Dull, 0xFC964EADFC964EADull, 0x58F72CB6487AB3E4ull, 0xCB86D5B4D32EFEEFull, "Mimetic Mesh"},
    {0x32CA1C0u, 0xC843C0CEu, 0x62762DC31B50E08Full, 0x3B74E90148D89577ull, 0x5BC7BA96C07A9245ull, 0x01D8113BBE213012ull, "Boundary Banner"}};
typedef struct { uint32_t item; uint64_t mat, names; } SoaCard;
int soa_cards_install(const HfApi* hf, HfMod* mod, const SoaCard* cards, unsigned count);
/* the Manual Ballistic Projection Protocol emote (test 2.2.0): emotes are 128-byte records at +0x32FDF40 (28) {item,
 * 0, ability, response ability, +16 the avatar state machine event it sends, ..., +60/+64 name texts}. Trucker's
 * Triumph's (record 26) is in no catalogue, so it is listed (a copy of an emote) and sends one of the 16 emote events
 * the newer avatar state machine (its data patch) adds. Which one is MBPP is not known yet: F8 moves to the next one (2.2.5: through its ability's code, below). */
#define COS_EMOTE_RVA (0x32FDF40u + 26u * 128u)
#define COS_EMOTE_ITEM 0x92A4B14Eu
#define COS_EMOTE_ABILITY 0x450u
#define COS_EMOTE_TEMPLATE 198334139u            /* an emote of the catalogue */
#define COS_EMOTE_TEXT1 0xA3E55941u
#define COS_EMOTE_TEXT2 0xED100A58u
static const uint32_t kEmoteEvents[17] = {0xE350ACE7u /* Manual Ballistic Projection Protocol: the newer game's emote record 28 (item and event E350ACE7, read from its game.dll's plain data) is avatar state machine layer 8 state 124, already in this build */, 0x3ECE8FE2u, 0x34C169DDu, 0xA94C5E7Fu, 0x7AA90E3Eu, 0xC122281Bu, 0xFEBA7E9Au, 0x53B8B092u,
    0x7BD2C8B0u, 0x5CBEF71Eu, 0x3C976868u, 0x39A0D63Du, 0x6BC9952Au, 0x1DCC375Eu, 0x24146408u, 0x7B96366Eu, 0x5AD99BE3u};
static char g_emoteName[64];
static const char* CosText(uint32_t id, void* a, void* b, void* c)
{
    if (id == COS_TITLE_LONGSHOT) return "LONGSHOT";
    if (id == COS_EMOTE_TEXT1) return "MANUAL BALLISTIC PROJECTION PROTOCOL";
    if (id == COS_EMOTE_TEXT2) return "Manual Ballistic Projection Protocol";
    for (unsigned i = 0; i < sizeof kCosText / sizeof kCosText[0]; i++) if (kCosText[i].id == id) return kCosText[i].text;
    return g_prevText ? g_prevText(id, a, b, c) : "";
}

static int HookText(void)
{
    const HfApi* hf = HF_API(g_mod);
    uintptr_t api = 0, table = 0, current = 0;
    if (!Rd(g_game + COS_ENGINE_API, &api, 8) || !api || !Rd(api + 0x10, &table, 8) || !table || !Rd(table + 1000, &current, 8) || !current) return 0;
    if (current == (uintptr_t)CosText) return 1;
    uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if (current >= exe && current < exe + nt->OptionalHeader.SizeOfImage) return 0;   /* HellForge's detour first */
    g_prevText = (TextFn)current;
    void* mine = (void*)CosText;
    if (hf->write(table + 1000, &mine, 8) != 0) return 0;
    hf->log(g_mod, "SoA cosmetics: text hooked in front of %p (%u text(s))", (void*)current, (unsigned)(sizeof kCosText / sizeof kCosText[0]));
    return 1;
}

/* ---- kits and passive ------------------------------------------------------------------------------------------ */
/* A block from the allocator of the engine array whose header is at `array` ({data, u32 count, u32 capacity, allocator}
 * here; HellForge's registry.c EngineAllocate, for {count, capacity, data, allocator}), or NULL when it is not the
 * reviewed allocator (vtable slot 7's code). */
typedef void* (*EngineAllocateFn)(void* allocator, size_t size, uint32_t align);
static void* EngineAllocate(uintptr_t array, size_t size)
{
    static const uint8_t kPin[21] = {0x48, 0x83, 0xec, 0x38, 0x48, 0x8b, 0x01, 0x45, 0x8b, 0xc8, 0x4c, 0x8b, 0xc2, 0x48, 0x8d, 0x54, 0x24, 0x20, 0xff, 0x50, 0x30};
    uintptr_t allocator = 0, vtable = 0, allocate = 0;
    uint8_t code[sizeof kPin];
    if (!Rd(array + 0x10, &allocator, 8) || !allocator || !Rd(allocator, &vtable, 8) || !vtable || !Rd(vtable + 7 * 8, &allocate, 8) || !allocate ||
        !Rd(allocate, code, sizeof code) || memcmp(code, kPin, sizeof code) != 0)
        return NULL;
    void* block = ((EngineAllocateFn)allocate)((void*)allocator, size, 16);
    if (block) memset(block, 0, size);
    return block;
}

static int AddKits(void)
{
    const HfApi* hf = HF_API(g_mod);
    uintptr_t man = 0, table = 0, ptable = 0;
    uint32_t count = 0, pcount = 0;
    if (!Rd(g_game + COS_MANAGER, &man, 8) || !man || !Rd(man, &table, 8) || !Rd(man + 8, &count, 4) || !table) return 0;
    if (count != COS_VANILLA_KITS)
    {
        hf->log(g_mod, "SoA cosmetics: the kit table has %u rows, not %u: left alone", count, COS_VANILLA_KITS);
        return -1;
    }
    /* 2.27.16: an empty passive list is one the game has not filled yet (a player's log: 411 kits, 0 passives, and the
     * kits never added): looked at again for up to 3 minutes, then left alone as before */
    if (Rd(man + 0x20, &ptable, 8) && Rd(man + 0x28, &pcount, 4) && (!ptable || pcount == 0))
    {
        /* 2.27.17: the start is the clock itself (2.27.16 took it | 1, a millisecond ahead: the unsigned difference wrapped
         * and the wait ended at once) */
        static DWORD since;
        static int waiting;
        if (!waiting) { waiting = 1; since = GetTickCount(); hf->log(g_mod, "SoA cosmetics: the passive table is empty yet: the kits wait for it"); }
        if (GetTickCount() - since < 180000) return 0;
        hf->log(g_mod, "SoA cosmetics: the passive table stayed empty for 3 minutes");
    }
    else
    {
        static int told;
        if (pcount && !told++) hf->log(g_mod, "SoA cosmetics: the passive table has %u rows", pcount);
    }
    if (!Rd(man + 0x20, &ptable, 8) || !Rd(man + 0x28, &pcount, 4) || !ptable || pcount != COS_VANILLA_PASSIVES)
    {
        hf->log(g_mod, "SoA cosmetics: the passive table is not the reviewed one (%u rows)", pcount);
        return -1;
    }
    int32_t slot = 0;
    Rd(man + 0x30 + 4u * COS_PASSIVE, &slot, 4);
    if (slot != -1) { hf->log(g_mod, "SoA cosmetics: passive id %d is taken (%d): left alone", COS_PASSIVE, slot); return -1; }

    /* The two arrays are the engine's ({data, u32 count, u32 capacity, allocator} at man+0x00, {data, count, capacity}
     * at man+0x20): the new ones come from the kit array's own allocator (as HellForge's weapon registry allocates), so
     * when the game frees or grows them (2.13.7: allocator crashes, game.dll's free reading a VirtualAlloc'd block's
     * header, with Transmog) it frees its own memory; the capacity says how many rows the block holds. */
    uint32_t mhead[16] = {0};
    Rd(man, mhead, sizeof mhead);
    hf->log(g_mod, "SoA cosmetics: kit manager %08x%08x %u %u %08x%08x | %08x%08x %u %u %08x%08x", mhead[1], mhead[0], mhead[2], mhead[3],
        mhead[5], mhead[4], mhead[9], mhead[8], mhead[10], mhead[11], mhead[13], mhead[12]);
    uint8_t* blob = (uint8_t*)VirtualAlloc(NULL, sizeof kCosBlob, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    uint32_t kcap = COS_VANILLA_KITS + COS_KITS + 32u, pcap = COS_VANILLA_PASSIVES + 1u + 8u;
    uintptr_t* kits = (uintptr_t*)EngineAllocate(man, kcap * 8u);
    uintptr_t* pas = kits ? (uintptr_t*)EngineAllocate(man, pcap * 8u) : NULL;
    int engine = kits && pas;
    if (!engine)
    {
        kits = (uintptr_t*)VirtualAlloc(NULL, kcap * 8u, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        pas = (uintptr_t*)VirtualAlloc(NULL, pcap * 8u, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        hf->log(g_mod, "SoA cosmetics: the kit array's allocator is not the reviewed one: its own memory (the game must not free it)");
    }
    if (!blob || !kits || !pas) { hf->log(g_mod, "SoA cosmetics: no memory"); return -1; }
    memcpy(blob, kCosBlob, sizeof kCosBlob);
    for (unsigned i = 0; i < sizeof kCosFix / sizeof kCosFix[0]; i++)
    {
        int64_t v;
        memcpy(&v, blob + kCosFix[i], 8);
        v += (int64_t)(uintptr_t)blob;
        memcpy(blob + kCosFix[i], &v, 8);
    }
    g_blob = blob;
    ApplyCamo(0);
    if (!Rd(table, kits, COS_VANILLA_KITS * 8u) || !Rd(ptable, pas, COS_VANILLA_PASSIVES * 8u)) return 0;
    for (unsigned i = 0; i < COS_KITS; i++) kits[COS_VANILLA_KITS + i] = (uintptr_t)(blob + kCosRows[i]);
    pas[COS_VANILLA_PASSIVES] = (uintptr_t)(blob + kCosPassiveRow);

    uintptr_t kp = (uintptr_t)kits, pp = (uintptr_t)pas;
    /* The Stationary Shroud's row goes after the 32 vanilla ones, its id's index naming it, but the count stays 32 (2.14.16):
     * HellForge's armor perk values (the HellForge editor's Armor perks, stats mods) check the table holds exactly 32
     * rows, and refused every perk edit with 33. The game finds a passive by its id's index. soa-cosmetics.ini
     * shroud_row = counted counts it again (2.14.15 and before). */
    uint32_t kn = COS_VANILLA_KITS + COS_KITS, pn = COS_VANILLA_PASSIVES + (g_shroudCounted ? 1u : 0u);
    int32_t idx = COS_VANILLA_PASSIVES;
    /* capacities: only where the header holds one (at least the count, below 64K) */
    uint32_t kc = mhead[3] >= mhead[2] && mhead[3] < 65536u ? kcap : 0, pc = mhead[11] >= mhead[10] && mhead[11] < 65536u ? pcap : 0;
    int ok = hf->write(man + 0x20, &pp, 8) == 0 && hf->write(man + 0x28, &pn, 4) == 0 && (!pc || hf->write(man + 0x2C, &pc, 4) == 0) &&
             hf->write(man + 0x30 + 4u * COS_PASSIVE, &idx, 4) == 0 &&
             hf->write(man, &kp, 8) == 0 && hf->write(man + 8, &kn, 4) == 0 && (!kc || hf->write(man + 0xC, &kc, 4) == 0);
    hf->log(g_mod, "SoA cosmetics: arrays from the %s (kit capacity %u, passive capacity %u); passive count %u (the Shroud's row %s)",
        engine ? "game's allocator" : "mod's memory", kc, pc, pn, g_shroudCounted ? "counted" : "after the counted rows: HellForge's armor perk values stay editable");
    if (ok) InterlockedExchange(&g_live, 1);
    hf->log(g_mod, "SoA cosmetics: %s %u kits (table %p -> %p) and passive %d (Stationary Shroud) at %p", ok ? "added" : "FAILED to add",
        COS_KITS, (void*)table, (void*)kp, COS_PASSIVE, (void*)(blob + kCosPassiveRow));
    return ok ? 1 : -1;
}

/* ---- title and player cards ---------------------------------------------------------------------------------- */
/* Trucker's Triumph's record (game.dll's data: readable once the customization tables are, see Tables) */
static void EmoteRecord(void)
{
    const HfApi* hf = HF_API(g_mod);
    /* its icons (+72, +80): the newer game's (its data patches carry them) */
    uint64_t ic[2] = {0};
    static const uint64_t kOld[2] = {0x75181E06CF9FDED1ull, 0x0EFB72C39DF1E890ull}, kNew[2] = {0xD7B028804AB1913Eull, 0x3E8C3E7F763EA68Bull};
    uint32_t r0 = 0;
    if (Rd(g_game + COS_EMOTE_RVA, &r0, 4) && r0 == COS_EMOTE_ITEM && Rd(g_game + COS_EMOTE_RVA + 72, ic, sizeof ic) && ic[0] == kOld[0] && ic[1] == kOld[1])
        if (hf->write(g_game + COS_EMOTE_RVA + 72, kNew, sizeof kNew) == 0) hf->log(g_mod, "SoA cosmetics: Manual Ballistic Projection Protocol's icons");
    /* and the newer record's timing: +28 0.0 (Trucker's 1.0), +112 9070286F (94DC7A3F), +116 1, +120 10.0 (-1: a held emote, as
     * Lockstep's here; the newer game's MBPP holds its aim until fired) */
    struct { float f28; } a = {0};
    uint32_t t[3] = {0};
    if (Rd(g_game + COS_EMOTE_RVA, &r0, 4) && r0 == COS_EMOTE_ITEM && Rd(g_game + COS_EMOTE_RVA + 28, &a, 4) && Rd(g_game + COS_EMOTE_RVA + 112, t, sizeof t) &&
        a.f28 == 1.0f && t[0] == 0x94DC7A3Fu && t[1] == 1u && t[2] == 0xBF800000u)
    {
        static const float z = 0.0f;
        static const uint32_t nt[3] = {0x9070286Fu, 1u, 0x41200000u};
        if (hf->write(g_game + COS_EMOTE_RVA + 28, &z, 4) == 0 && hf->write(g_game + COS_EMOTE_RVA + 112, nt, sizeof nt) == 0)
            hf->log(g_mod, "SoA cosmetics: Manual Ballistic Projection Protocol held as the newer game's (10 s)");
    }
    else hf->log(g_mod, "SoA cosmetics: Trucker's Triumph's record timing is not the reviewed one (%08x %08x %08x)", t[0], t[1], t[2]);
    /* 2.24.5: the armory's preview plays the record's own event (+16), not the ability's: it was still Trucker's Triumph's
     * (the ability's code sends E350ACE7, SetEmote), so the armory showed Trucker's Triumph. The record, logged once whole. */
    uint32_t rec[32] = {0};
    if (Rd(g_game + COS_EMOTE_RVA, rec, sizeof rec) && rec[0] == COS_EMOTE_ITEM)
    {
        char hex[32 * 9 + 1];
        for (unsigned i = 0; i < 32; i++) snprintf(hex + i * 9, 10, "%08x ", rec[i]);
        hf->log(g_mod, "SoA cosmetics: emote record %s", hex);
        uint32_t ev = rec[4], want = kEmoteEvents[0];
        if (ev == want) hf->log(g_mod, "SoA cosmetics: the armory preview already plays Manual Ballistic Projection Protocol");
        else if (hf->write(g_game + COS_EMOTE_RVA + 16, &want, 4) == 0)
            hf->log(g_mod, "SoA cosmetics: the armory preview plays Manual Ballistic Projection Protocol (record event %08x -> %08x)", ev, want);
        else hf->log(g_mod, "SoA cosmetics: the armory preview's event (%08x) could not be written", ev);
    }
}
static int Tables(void)
{
    const HfApi* hf = HF_API(g_mod);
    uint32_t t[3] = {0};
    int done = 0;
    if (Rd(g_game + kTitle.rva, t, sizeof t) && t[0] == kTitle.item && t[1] == kTitle.index && (t[2] == kTitle.text_old || t[2] == kTitle.text_new))
    {
        uint32_t nt = kTitle.text_new;
        uint64_t sym = 0, large = 0;
        Rd(g_game + kTitle.rva + 16, &sym, 8);
        Rd(g_game + kTitle.rva + 24, &large, 8);
        if (large == kTitle.large_old) { large = kTitle.large_new; hf->write(g_game + kTitle.rva + 24, &large, 8); }
        /* the symbol's three colours (+32: {1, r, g, b} each; its mask's channels): the warbond's greens, not Scourge of
         * Tyranny's yellow and olive (the newer build's own values are not readable here) */
        static const float kGreens[12] = {1.0f, 0.66f, 0.76f, 0.22f, 1.0f, 0.34f, 0.40f, 0.33f, 1.0f, 0.02f, 0.02f, 0.02f};   /* rim and scope lime, camo and skull green, base black: matched to the newer game's icon (2.0.9) */
        float cur[12];
        if (Rd(g_game + kTitle.rva + 32, cur, sizeof cur) && cur[0] == 1.0f && cur[4] == 1.0f && cur[8] == 1.0f)
            hf->write(g_game + kTitle.rva + 32, kGreens, sizeof kGreens);
        if (t[2] == nt || hf->write(g_game + kTitle.rva + 8, &nt, 4) == 0) { done++; hf->log(g_mod, "SoA cosmetics: title LONGSHOT in record %u", kTitle.index); }
        if (sym == kTitle.symbol_old) { sym = kTitle.symbol_new; if (hf->write(g_game + kTitle.rva + 16, &sym, 8) == 0) hf->log(g_mod, "SoA cosmetics: title LONGSHOT's symbol"); }
    }
    else hf->log(g_mod, "SoA cosmetics: the title record is not the reviewed one (%08x %u %08x): no LONGSHOT", t[0], t[1], t[2]);
    {   /* 2.27.0: cards of their own after the game's 90 (soa_cards.c), not two of the game's records rewritten */
        SoaCard cards[2];
        for (unsigned i = 0; i < 2; i++) cards[i].item = kCards[i].item, cards[i].mat = kCards[i].mat_new, cards[i].names = kCards[i].names_new;
        if (soa_cards_install(hf, g_mod, cards, 2)) done++;
    }
    EmoteRecord();
    return done ? 1 : -1;
}

/* Trucker's Triumph's ability (0x450) is this build's code at game.dll+0x10DB1B0 (2.2.4's read-only dump): on its start
 * it sends the avatar state machine the event at +0x45 (mov edx, imm32). That immediate becomes the test's event; the
 * function is checked byte for byte (any of the 17 events allowed there) before each change. */
#define COS_EMOTE_FN 0x10DB1B0u
#define COS_EMOTE_IMM 0x45u
static const uint8_t kEmoteFn[120] = {0x40,0x53,0x48,0x83,0xEC,0x20,0x48,0x8B,0xD9,0x85,0xD2,0x75,0x4C,0xE8,0x2E,0x18,0x0E,0x00,0xBA,0x01,0x00,0x00,0x00,0x48,0x8B,0xCB,0xE8,0xE1,0xB5,0x0E,0x00,0x48,0x8B,0x05,0x6A,0xB1,0x24,0x02,0x83,0xB8,0x1C,0xC2,0x0A,0x00,0x03,0x74,0x08,0x48,0x8B,0xCB,0xE8,0x19,0xC6,0x0C,0x00,0xBA,0x02,0x00,0x00,0x00,0x48,0x8B,0xCB,0xE8,0xBC,0xB5,0x0E,0x00,0xBA,0x4E,0xB1,0xA4,0x92,0x48,0x8B,0xCB,0xE8,0xBF,0x4C,0x0C,0x00,0x32,0xC0,0x48,0x83,0xC4,0x20,0x5B,0xC3,0x83,0xFA,0x5F,0x75,0xF3,0xBA,0x02,0x00,0x00,0x00,0xE8,0x58,0xB6,0x0E,0x00,0x48,0x8B,0xCB,0xE8,0xE0,0x1B,0x0E,0x00,0xB0,0x01,0x48,0x83,0xC4,0x20,0x5B,0xC3};
/* The hold and the shot (2.5.0). This build's avatar state machine has the whole emote (layer 8: 124 raise, its end
 * event to 125 the held aim (a loop), B70F6441 from it to 126 the shot, 0F737E07 to 127 the lowering), but nothing in this
 * build sends those two events: the newer game's ability code does (encrypted there). Trucker's Triumph's ability function
 * (game.dll+0x10DB1B0, checked byte for byte in SetEmote) is called once per update with a running count, and ends the
 * ability at 0x5F (about 1.6 s). Its detour keeps the ability past 0x5F while the aim is held: a left click (the game's
 * window in front) sends B70F6441 through the function's own event call (game.dll+0x119FEC0, ctx, event), 10 s without
 * one sends 0F737E07; once that clip has played the ability ends as its own code would. */
typedef char (*AbilityFn)(void* ctx, int stage);
typedef void (*SendEventFn)(void* ctx, uint32_t event);
#define COS_SEND_EVENT 0x119FEC0u
#define COS_EV_FIRE 0xB70F6441u
#define COS_EV_LOWER 0x0F737E07u
static AbilityFn g_abilityOrig;
static int g_aimState;          /* 0 holding, 1 fired, 2 lowered */
static DWORD g_aimStart, g_aimDone;
static int g_lmbWas;
static char AbilityDetour(void* ctx, int stage)
{
    if (stage == 0) { g_aimState = 0; g_aimStart = GetTickCount(); g_lmbWas = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0; }
    if (stage < 0x5F) return g_abilityOrig(ctx, stage);
    DWORD now = GetTickCount();
    DWORD fg = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &fg);
    int lmb = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 && fg == GetCurrentProcessId();
    int click = lmb && !g_lmbWas;
    g_lmbWas = lmb;
    SendEventFn send = (SendEventFn)(g_game + COS_SEND_EVENT);
    if (g_aimState == 0)
    {
        if (click) { send(ctx, COS_EV_FIRE); g_aimState = 1; g_aimDone = now + 1450; }
        else if (now - g_aimStart > 11500) { send(ctx, COS_EV_LOWER); g_aimState = 2; g_aimDone = now + 700; }
        return 0;
    }
    if ((LONG)(now - g_aimDone) < 0) return 0;
    return g_abilityOrig(ctx, 0x5F);
}
static int SetEmote(unsigned k)
{
    const HfApi* hf = HF_API(g_mod);
    uint8_t cur[sizeof kEmoteFn];
    if (!Rd(g_game + COS_EMOTE_FN, cur, sizeof cur)) return 0;
    uint32_t imm;
    memcpy(&imm, cur + COS_EMOTE_IMM, 4);
    int known = imm == COS_EMOTE_ITEM;
    for (unsigned i = 0; i < 17; i++) known |= imm == kEmoteEvents[i];
    if (!known || memcmp(cur, kEmoteFn, COS_EMOTE_IMM) != 0 || memcmp(cur + COS_EMOTE_IMM + 4, kEmoteFn + COS_EMOTE_IMM + 4, sizeof cur - COS_EMOTE_IMM - 4) != 0)
        return 0;   /* not unpacked yet, or not the reviewed code */
    g_emote = k % 17;
    snprintf(g_emoteName, sizeof g_emoteName, "MBPP TEST %u", g_emote + 1);
    if (hf->write(g_game + COS_EMOTE_FN + COS_EMOTE_IMM, &kEmoteEvents[g_emote], 4) != 0) return -1;
    hf->log(g_mod, "SoA cosmetics: Trucker's Triumph's ability sends %08x (Manual Ballistic Projection Protocol)", kEmoteEvents[g_emote]);
    if (hf->hook(g_mod, g_game + COS_EMOTE_FN, (void*)AbilityDetour, (void**)&g_abilityOrig) == 0) hf->log(g_mod, "SoA cosmetics: Manual Ballistic Projection Protocol holds its aim (left click fires)");

    return 1;
}

/* ---- registered items ----------------------------------------------------------------------------------------- */
static char g_items[MAX_PATH], g_bodies[MAX_PATH], g_profiles[MAX_PATH];
/* a mission this machine did not create (another player hosts): no Operation_Create or Mission_Start report is posted
 * here, so the planet is the ship's, as the game reports it (POST /Account/ReportPosition, kept by the local backend as
 * the profile's progression "location"), read when the game enters the mission (HF_ON_MISSION_START, 2.2.13) */
static DWORD g_missionTick;
static volatile LONG g_missionEvent;   /* 1 entered a mission, 2 left it */
static void OnMission(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)mod;
    LONG e = (LONG)(uintptr_t)user;
    /* the mission's loading (before the Helldiver drops: a later change only shows from the next respawn) */
    if (e == 3) { if (((const HfStateEvent*)event)->to != HF_STATE_PREPARE_MISSION) return; e = 1; }
    g_missionTick = GetTickCount();
    InterlockedExchange(&g_missionEvent, e);
}
static long ShipPlanet(void)
{
    char pat[MAX_PATH], path[MAX_PATH], best[MAX_PATH] = "";
    FILETIME bt = {0, 0};
    WIN32_FIND_DATAA fd;
    snprintf(pat, sizeof pat, "%s\\*", g_profiles);
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return -1;
    do
    {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        WIN32_FILE_ATTRIBUTE_DATA a;
        snprintf(path, sizeof path, "%s\\%s\\profile.json", g_profiles, fd.cFileName);
        if (GetFileAttributesExA(path, GetFileExInfoStandard, &a) && CompareFileTime(&a.ftLastWriteTime, &bt) > 0) { bt = a.ftLastWriteTime; snprintf(best, sizeof best, "%s", path); }
    }
    while (FindNextFileA(h, &fd));
    FindClose(h);
    if (!best[0]) return -1;
    static char text[1 << 20];
    HANDLE f = CreateFileA(best, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return -1;
    DWORD n = 0;
    ReadFile(f, text, sizeof text - 1, &n, NULL);
    CloseHandle(f);
    text[n] = 0;
    char* p = strstr(text, "\"location\"");
    if (!p || !(p = strstr(p, "\"planetIndex\"")) || !(p = strchr(p, ':'))) return -1;
    return strtol(p + 1, NULL, 10);
}
static void ClientMissions(void)
{
    LONG e = g_missionEvent;
    if (e == 2) { InterlockedExchange(&g_missionEvent, 0); ApplyCamo(0); return; }
    if (e != 1) return;
    InterlockedExchange(&g_missionEvent, 0);
    /* host or not: the ship is over the mission's planet (a host's own Operation_Create says the same) */
    long planet = ShipPlanet();
    HF_API(g_mod)->log(g_mod, "SoA cosmetics: mission loading: the ship's planet %ld", planet);
    ApplyCamo(planet >= 0 && planet < COS_PLANETS ? kPlanetCamo[planet] : 0);
}

/* The session's folder: registered-items.json lies next to the mods' logs (HellForge's logs_folder: <session>, or
 * <session>\game in newer HellForge builds), the backend's mission reports in <session>\backend. A path the launcher
 * writes with %USERPROFILE% (newer builds, play-session.json) is expanded. */
static int IsDir(const char* p) { DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }
static void Bodies(const char* session)
{
    char up[MAX_PATH];
    snprintf(g_bodies, sizeof g_bodies, "%s\\backend\\mission-bodies", session);
    snprintf(up, sizeof up, "%s\\backend", session);
    if (IsDir(up)) return;
    snprintf(up, sizeof up, "%s", session);
    char* s = strrchr(up, '\\');
    if (s) { *s = 0; snprintf(g_bodies, sizeof g_bodies, "%s\\backend\\mission-bodies", up); }
}
static int FindItemsFile(void)
{
    const HfApi* hf = HF_API(g_mod);
    char root[MAX_PATH], path[MAX_PATH], text[4096], logs[MAX_PATH] = "";
    /* <install>\mods\.unpacked\<mod> or <install>\mods\<mod> -> <install> (soa_owner.c) */
    if (!soa_install_root(hf, g_mod, root, sizeof root)) return 0;
    snprintf(g_profiles, sizeof g_profiles, "%s\\profiles", root);
    if (hf->size > offsetof(HfApi, logs_folder) && hf->logs_folder && hf->logs_folder(g_mod))
        ExpandEnvironmentStringsA(hf->logs_folder(g_mod), logs, sizeof logs);
    if (logs[0] && IsDir(logs))
    {
        snprintf(g_items, sizeof g_items, "%s\\registered-items.json", logs);
        Bodies(logs);
        return 1;
    }
    /* older: <install>\logs\play-session.json {"run":"<session folder>"} */
    snprintf(path, sizeof path, "%s\\logs\\play-session.json", root);
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    char* r = strstr(text, "\"run\"");
    if (!r || !(r = strchr(r + 5, '"'))) return 0;
    r++;
    char run[MAX_PATH], full[MAX_PATH];
    size_t k = 0;
    for (; *r && *r != '"' && k + 1 < sizeof run; r++)
    {
        if (*r == '\\' && r[1] == '\\') r++;
        run[k++] = *r;
    }
    run[k] = 0;
    ExpandEnvironmentStringsA(run, full, sizeof full);
    snprintf(g_items, sizeof g_items, "%s\\registered-items.json", full);
    Bodies(full);
    return 1;
}

/* What the player may have in their armory and inventory (soa_owner.c): the Pale Prosecutor's pieces with that set, the
 * rest (the warbond's weapons and stratagems, HellForge lists them, and the other kits, title, cards and emote) with the
 * warbond. A locked item stays in the game's tables (others wearing it are drawn) but is not listed, and an entry for it
 * (HellForge writes the weapons' and stratagems') is taken out of the list again whenever it comes back. */
int soa_owns_warbond(void);
int soa_owns_pale(void);
static int IsPaleItem(uint32_t mix) { return mix == 0x0B2045C7u || mix == 0x7462879Au || mix == 0x6BCFE4D1u; }
static int Allowed(uint32_t mix) { return IsPaleItem(mix) ? soa_owns_pale() : soa_owns_warbond(); }

static void KeepItems(void)
{
    static char text[65536], out[72000];
    HANDLE h = CreateFileA(g_items, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    DWORD n = 0;
    if (h != INVALID_HANDLE_VALUE) { ReadFile(h, text, sizeof text - 1, &n, NULL); CloseHandle(h); }
    text[n] = 0;
    /* the list's objects, without this mod's locked ones */
    char* items = n ? strstr(text, "\"items\"") : NULL;
    char* open = items ? strchr(items, '[') : NULL;
    size_t m = 0;
    int dropped = 0, kept = 0;
    char* rest = NULL;
    if (open)
    {
        m = (size_t)snprintf(out, sizeof out, "%.*s", (int)(open + 1 - text), text);
        char* p = open + 1;
        for (;;)
        {
            while (*p && *p != '{' && *p != ']') p++;
            if (*p != '{') { rest = *p ? p : NULL; break; }
            char* q = p;
            int depth = 0;
            for (; *q; q++) { if (*q == '{') depth++; else if (*q == '}' && --depth == 0) break; }
            if (!*q) { rest = NULL; break; }
            size_t len = (size_t)(q + 1 - p);
            int ours = 0;
            uint32_t mix = 0;
            char obj[1024];
            snprintf(obj, sizeof obj, "%.*s", (int)(len < sizeof obj ? len : sizeof obj - 1), p);
            ours = strstr(obj, "\"giblett.scope-of-authority\"") != NULL;
            char* mx = strstr(obj, "\"mixId\"");
            if (mx) { mx += 7; while (*mx == ' ' || *mx == ':') mx++; mix = (uint32_t)strtoul(mx, NULL, 10); }
            if (ours && !Allowed(mix)) dropped++;
            else if (m + len + 2 < sizeof out) { m += (size_t)snprintf(out + m, sizeof out - m, "%s%.*s", kept++ ? "," : "", (int)len, p); }
            p = q + 1;
        }
    }
    if (open && !rest) return;   /* not a list as written: left alone */
    int added = 0;
    /* 2.25.0: each entry's "unit" is a name of its own, the name the mod's warbond (hellforge-warbonds.json) sells it by:
     * HellForge's backend matches a warbond's "weapon" against a registered item's "unit", and up to 2.24.x every kit was
     * "kit", every card "card". Nothing else reads the field (the backend keeps it as the item's name). */
    static const char* const kUnitNames[COS_KITS + 4] = {
        "giblett/soa/ss33_mimetic_marshal_armor", "giblett/soa/ss33_mimetic_marshal_helmet",
        "giblett/soa/ss15_focal_point_armor", "giblett/soa/ss15_focal_point_helmet",
        "giblett/soa/mimetic_mesh_cape", "giblett/soa/boundary_banner_cape",
        "giblett/soa/ss500_pale_prosecutor_armor", "giblett/soa/ss500_pale_prosecutor_helmet", "giblett/soa/arctic_decree_cape",
        "giblett/soa/longshot_title", "giblett/soa/mimetic_mesh_card", "giblett/soa/boundary_banner_card",
        "giblett/soa/manual_ballistic_projection_protocol"};
    if (!open) m = (size_t)snprintf(out, sizeof out, "{\"format\":1,\"items\":[");
    for (unsigned i = 0; i < COS_KITS + 4; i++)   /* + Trucker's Triumph's record: Manual Ballistic Projection Protocol */
    {
        uint32_t mix = i < COS_KITS ? kCosItems[i].kit : i == COS_KITS ? kTitle.item : i < COS_KITS + 3 ? kCards[i - COS_KITS - 1].item : COS_EMOTE_ITEM;
        uint32_t from = i < COS_KITS ? kCosItems[i].template_mix : i == COS_KITS ? COS_TITLE_TEMPLATE : i < COS_KITS + 3 ? COS_CARD_TEMPLATE : COS_EMOTE_TEMPLATE;
        if (!Allowed(mix)) continue;
        char key[48];
        snprintf(key, sizeof key, "\"mixId\":%u,", mix);
        if (open && strstr(text, key)) continue;
        m += (size_t)snprintf(out + m, sizeof out - m, "%s{\"mixId\":%u,\"copyOf\":%u,\"mod\":\"giblett.scope-of-authority\",\"unit\":\"%s\"}",
            kept + added ? "," : "", mix, from, kUnitNames[i]);
        added++;
    }
    if (!added && !dropped) return;
    m += (size_t)snprintf(out + m, sizeof out - m, "%s", open ? rest : "]}\n");
    if (m >= sizeof out - 1) return;
    /* 2.24.0: written whole, never in place. HellForge's mod loader writes this file too (each time mods register
     * items, without this mod's entries) and the local backend reads it for every progression reply; written in place
     * (CREATE_ALWAYS, then the text) the backend could read it empty or cut off, and a loader write between this read
     * and the write was lost. Now the text goes to a file beside it, the list is read again and must still be the one
     * this text was made from (else the next pass starts over), and the file is swapped in one step. */
    char tmp[MAX_PATH + 16];
    snprintf(tmp, sizeof tmp, "%s.soa-tmp", g_items);
    h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        static int failed;
        if (!failed++) HF_API(g_mod)->log(g_mod, "SoA cosmetics: %s could not be written (error %lu): the kits are not in the armory", tmp, GetLastError());
        return;
    }
    DWORD w = 0;
    BOOL wrote = WriteFile(h, out, (DWORD)m, &w, NULL) && w == (DWORD)m;
    CloseHandle(h);
    if (!wrote) { DeleteFileA(tmp); return; }
    {
        static char again[65536];
        DWORD k = 0;
        HANDLE r = CreateFileA(g_items, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (r != INVALID_HANDLE_VALUE) { ReadFile(r, again, sizeof again - 1, &k, NULL); CloseHandle(r); }
        if (k != n || memcmp(again, text, n) != 0) { DeleteFileA(tmp); return; }   /* changed meanwhile: next pass */
    }
    if (!MoveFileExA(tmp, g_items, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        static int busy;
        DWORD err = GetLastError();
        DeleteFileA(tmp);
        if (!busy++) HF_API(g_mod)->log(g_mod, "SoA cosmetics: %s was busy (error %lu): tried again", g_items, err);
        return;
    }
    static int logged;
    if (logged++ < 8) HF_API(g_mod)->log(g_mod, "SoA cosmetics: %s: %d item(s) listed, %d locked item(s) taken out", g_items, added, dropped);
}

/* ---- the mission's planet ------------------------------------------------------------------------------------- */
static char g_lastBody[MAX_PATH];
static int g_planetCamo;
static void WatchMissions(void)
{
    char pat[MAX_PATH], newest[MAX_PATH] = "";
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pat, sizeof pat, "%s\\*.json", g_bodies);
    /* the report names start with the UTC time (HHmmssfff), so they sort in order; each new one is read in turn */
    for (;;)
    {
        char next[MAX_PATH] = "";
        h = FindFirstFileA(pat, &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        do
            if (strcmp(fd.cFileName, g_lastBody) > 0 && (!next[0] || strcmp(fd.cFileName, next) < 0)) snprintf(next, sizeof next, "%s", fd.cFileName);
        while (FindNextFileA(h, &fd));
        FindClose(h);
        if (!next[0]) break;
        snprintf(newest, sizeof newest, "%s", g_lastBody);
        snprintf(g_lastBody, sizeof g_lastBody, "%s", next);
        if (strstr(next, "Operation_Create"))
        {
            char path[MAX_PATH], text[8192];
            snprintf(path, sizeof path, "%s\\%s", g_bodies, next);
            FILE* f = fopen(path, "rb");
            size_t n = f ? fread(text, 1, sizeof text - 1, f) : 0;
            if (f) fclose(f);
            text[n] = 0;
            char* p = strstr(text, "\"planetIndex\"");
            if (p && (p = strchr(p, ':')))
            {
                long planet = strtol(p + 1, NULL, 10);
                g_planetCamo = planet >= 0 && planet < COS_PLANETS ? kPlanetCamo[planet] : 0;
                HF_API(g_mod)->log(g_mod, "SoA cosmetics: operation on planet %ld", planet);
                ApplyCamo(g_planetCamo);
            }
            else { snprintf(g_lastBody, sizeof g_lastBody, "%s", newest); break; }   /* still being written: read it again */
        }
        else if (strstr(next, "Operation_Mission_Start")) ApplyCamo(g_planetCamo);
        else if (strstr(next, "Operation_Mission_end")) ApplyCamo(0);
        else if (strstr(next, "Operation_Abandon")) ApplyCamo(0);
    }
}

static DWORD WINAPI CosThread(LPVOID unused)
{
    (void)unused;
    int kits = 0, text = 0, tables = 0, emote = 0, f8 = 0, items = FindItemsFile();
    snprintf(g_emoteName, sizeof g_emoteName, "MBPP TEST %u", g_emote + 1);
    if (!items) HF_API(g_mod)->log(g_mod, "SoA cosmetics: the session's registered-items.json was not found: the kits are not in the armory");
    for (DWORD t0 = GetTickCount();; Sleep(kits && text ? 250 : 20))
    {
        if (!g_game) { g_game = (uintptr_t)GetModuleHandleA("game.dll"); continue; }
        if (items) KeepItems();
        if (items && kits > 0) WatchMissions();
        if (kits > 0) ClientMissions();
        if (!kits && g_kitsOff) { kits = -1; HF_API(g_mod)->log(g_mod, "SoA cosmetics: armour_kits = off: the armour kits and the Stationary Shroud are not added (the game's kit list is left alone)"); }
        if (!kits) kits = AddKits();
        if (kits > 0 && !tables) tables = Tables();
        if (!emote) emote = SetEmote(0);
        if (!emote && GetTickCount() - t0 > 180000) { HF_API(g_mod)->log(g_mod, "SoA cosmetics: Trucker's Triumph's code is not the reviewed one: no Manual Ballistic Projection Protocol"); emote = -1; }
        (void)f8;
        if (!text) text = HookText();
        if (!text && GetTickCount() - t0 > 180000) { HF_API(g_mod)->log(g_mod, "SoA cosmetics: the text function was never hooked by HellForge: kit names missing"); text = -1; }
    }
    return 0;
}

/* ---- the kits' packages held for the session ------------------------------------------------------------------- */
/* Our kits name two vanilla armour packages (COS_HOST_ARCHIVE, the Pale Prosecutor's 1308BF1FBD277EB2: the archives their
 * resources are patched into). Previews take and drop a reference on a kit's package as the hellpod and armoury list
 * scroll; with several kits (ours and the vanilla set's) on one package, a drop could unload resources another shown
 * piece still draws (2.13.x: render-thread crashes reading freed memory, scrolling hellpod helmets). So the mod takes
 * one reference of its own on each, never released, as HellForge's load_package does (RefcountedPackageSystem request,
 * game.dll +0x12FE350, system at [+0x347CEB0], on the game thread, only below 3/4 of its reference map), once the
 * engine's package list shows the package exists. */
#define PK_REQUEST 0x12FE350u
#define PK_SYSTEM 0x347CEB0u
static const char kPkPin[] = "45 85 C0 0F 84 75 01 00 00 41 56 41 57 48 83 EC 38 48 89 5C 24 50 4C 8B FA 48 89 6C 24 58 4C 8B F1 48 89 74 24 60 48 89 7C 24 30 4C 89 64 24 28";
static int PkKnown(uint64_t id)
{
    uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL), engine = 0, manager = 0, resources = 0, list = 0;
    uint32_t count = 0;
    if (!Rd(exe + 0x1A10208u, &engine, 8) || !engine || !Rd(engine + 0x400, &manager, 8) || !manager || !Rd(manager + 0x208, &resources, 8) ||
        !resources || !Rd(resources + 0x80, &count, 4) || count > 8192 || (count && (!Rd(resources + 0x88, &list, 8) || !list))) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uintptr_t pkg = 0;
        uint64_t pid = 0;
        if (Rd(list + i * 8u, &pkg, 8) && pkg && Rd(pkg + 0x10, &pid, 8) && pid == id) return 1;
    }
    return 0;
}
static void HoldPackages(HfMod* mod)
{
    static int state;                       /* 0 waiting, 1 held, -1 refused */
    static DWORD next;
    static int held[2];
    static const uint64_t ids[2] = {COS_HOST_ARCHIVE, 0x1308BF1FBD277EB2ull};
    DWORD now = GetTickCount();
    if (state || (LONG)(now - next) < 0) return;
    next = now + 1000;
    const HfApi* hf = HF_API(mod);
    if (!(hf->size > offsetof(HfApi, code_matches) && hf->code_matches ? hf->code_matches(g_game + PK_REQUEST, kPkPin) : 0))
    { state = -1; hf->log(mod, "SoA cosmetics: the package request is not the reviewed one: the kits' packages are not held"); return; }
    uintptr_t system = 0, entries = 0;
    uint32_t cap = 0;
    if (!Rd(g_game + PK_SYSTEM, &system, 8) || !system || !Rd(system, &entries, 8) || !Rd(system + 8, &cap, 4) || !entries || cap < 16 || cap > 65536) return;
    uint32_t used = 0;
    for (uint32_t i = 0; i < cap; i++) { uint64_t key = 0; if (Rd(entries + (uintptr_t)i * 16, &key, 8) && key) used++; }
    if (used * 4 >= cap * 3) { state = -1; hf->log(mod, "SoA cosmetics: the package reference map is %u/%u full: the kits' packages are not held", used, cap); return; }
    typedef void (*RequestFn)(uintptr_t system, const uint64_t* ids, uint32_t count);
    for (int k = 0; k < 2; k++)
        if (!held[k] && PkKnown(ids[k]))
        {
            ((RequestFn)(g_game + PK_REQUEST))(system, &ids[k], 1);
            held[k] = 1;
            hf->log(mod, "SoA cosmetics: package %016llx held for the session (the kits' resources)", (unsigned long long)ids[k]);
        }
    if (held[0] && held[1]) state = 1;
}

/* Stationary Shroud's condition: its detection modifier (COS_DETECT_MOD) is 0.65 only while the local Helldiver, wearing
 * it, stands still (under 0.15 m in 0.5 s) crouched or prone (head under 1.35 m over the feet); 1.0 otherwise, in a
 * mission. The game's attribute reader takes the passive's values live (HellForge: passives "follow fully"). Aboard the
 * ship, and when the local Helldiver does not wear it (another player's, as this machine simulates it), it stays 0.65. */
int soa_local_pose(float* feet, float* head);
static void ShroudTick(HfMod* mod, float dt, void* user)
{
    (void)dt; (void)user;
    static DWORD next, logged;
    static float last[3];
    static DWORD lastAt;
    static int lastActive = -1;
    DWORD now = GetTickCount();
    if (!g_blob || (LONG)(now - next) < 0) return;
    next = now + 100;
    const HfApi* hf = HF_API(mod);
    HoldPackages(mod);
    {   /* the camouflage: changed 1.5 s into a loading screen, when no Helldiver wears the kits */
        static uint32_t lastState;
        static DWORD since;
        uint32_t st = hf->game_state(mod);
        if (st != lastState) { lastState = st; since = now; }
        if ((st == HF_STATE_PREPARE_MISSION || st == HF_STATE_PREPARE_SHIP) && now - since >= 1500 && (g_want != g_applied || g_dirty))
            DoCamo((int)g_want);
    }
    uintptr_t mods = 0;
    memcpy(&mods, g_blob + kCosPassiveRow + 16, 8);
    if (mods < (uintptr_t)g_blob || mods >= (uintptr_t)g_blob + sizeof kCosBlob) return;
    float* value = (float*)(mods + 16u * COS_DETECT_MOD + 8);
    int active = 1, why = 0;
    if (hf->game_state(mod) == HF_STATE_MISSION)
    {
        HfPassives ps;
        memset(&ps, 0, sizeof ps);
        int wears = hf->get_passives(mod, &ps) && (ps.armor == COS_PASSIVE || ps.second == COS_PASSIVE);
        float feet[3], head[3];
        if (wears && soa_local_pose(feet, head))
        {
            if (!lastAt || now - lastAt >= 500)
            {
                float dx = feet[0] - last[0], dy = feet[1] - last[1], dz = feet[2] - last[2];
                int still = lastAt && dx * dx + dy * dy + dz * dz < 0.15f * 0.15f;
                int low = head[2] - feet[2] < 1.35f;
                active = still && low;
                why = still ? (low ? 1 : 2) : 3;
                memcpy(last, feet, sizeof last);
                lastAt = now;
            }
            else return;   /* keep the last choice until the next half-second sample */
        }
    }
    else lastAt = 0;
    float want = active ? 0.65f : 1.0f;
    if (*value != want) *value = want;
    if (active != lastActive && logged < 200)
    {
        logged++;
        hf->log(mod, "SoA cosmetics: Stationary Shroud %s", active ? (why == 1 ? "on (still and low)" : "on") : why == 2 ? "off (standing)" : "off (moving)");
    }
    lastActive = active;
}

void cos_init(const HfApi* hf, HfMod* mod)
{
    soa_on_game_thread(hf, mod, ShroudTick, NULL);
    g_mod = mod;
    g_game = (uintptr_t)GetModuleHandleA("game.dll");
    ReadIni();
    if (g_game)
    {   /* 2.27.0: before the game reads its cards (the catalogue's check runs at login) */
        SoaCard cards[2];
        for (unsigned i = 0; i < 2; i++) cards[i].item = kCards[i].item, cards[i].mat = kCards[i].mat_new, cards[i].names = kCards[i].names_new;
        soa_cards_install(hf, mod, cards, 2);
    }
    hf->subscribe(mod, HF_ON_STATE, OnMission, (void*)3, 0);
    hf->subscribe(mod, HF_ON_MISSION_START, OnMission, (void*)1, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, OnMission, (void*)2, 0);

    HANDLE t = CreateThread(NULL, 0, CosThread, NULL, 0, NULL);
    if (t) CloseHandle(t);
    hf->log(mod, "SoA cosmetics: %u kits waiting for the customization manager", COS_KITS);
}
