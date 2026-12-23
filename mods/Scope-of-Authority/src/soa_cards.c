/* 2.27.0: the warbond's two player cards as cards of their own, at the end of the armory's list.
 *
 * Build 25480438 keeps its player cards in one static table in game.dll's data: 90 records of 24 bytes from
 * +0x32C9960, {u32 item, u32 0, u64 material, u64 name texts}, searched by item in 30 inlined loops (`cmp reg, 0x5A`),
 * read by index in 4 more, and handed out with its count by one getter. Up to 2.26.3 SoA read the records 16 bytes
 * off (as {material, names, item}), so it wrote the Mimetic Mesh's look into the card before item 05EB2683 (record 31, a
 * card players own) and the Boundary Banner's into record 89, and its own items were never cards: the catalogue's check
 * (game.dll+0x136E6F0, type 9 looks the item up in this table) set the Boundary Banner's item type to 0, which the
 * warbond drew as a dot, and the page 1 tile showed record 32's original card.
 *
 * Here, as HellForge does for the warbond table (warbonds.c): the table is copied into memory near game.dll with two
 * records after the game's 90, and every reference and bound is pointed at the copy (each instruction checked byte for
 * byte first; one wrong and nothing is written). The cards' items are new ids (cos.c registers them as copies of a card). */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define CARD_TABLE 0x32C9960u
#define CARD_COUNT 90u
#define CARD_SIZE 24u
#define CARD_NEW 2u

/* rip-relative references: the instruction's rva, its length (the disp32 is its last 4 bytes, before nothing), the
 * offset into the table it addresses */
static const struct { uint32_t rva; uint8_t len; uint8_t off; } kRefs[] = {
    {0xB9E32D, 7, 0}, {0x103DA4B, 7, 0}, {0x11D8FC0, 7, 0}, {0x11D99F6, 7, 0}, {0x11D9A10, 7, 0}, {0x11D9A42, 7, 0},
    {0x11D9B40, 7, 0}, {0x11DA853, 7, 0}, {0x11DB376, 7, 0}, {0x1305701, 7, 0}, {0x135F0ED, 7, 0}, {0x1361033, 7, 0},
    {0x136271C, 7, 0}, {0x136E717, 7, 0}, {0x136E74D, 7, 0}, {0x136E837, 7, 0}, {0x1381294, 7, 0}, {0x13817BF, 7, 0},
    {0x1457E0C, 7, 0}, {0x1470323, 7, 0}, {0x14D1D74, 7, 0}, {0x1750B23, 7, 0}, {0x1750BA0, 6, 0}, {0x17524BE, 6, 0},
    {0x17526B6, 7, 0}, {0x175278F, 7, 0}, {0x1799EDD, 7, 0}, {0x179B4D0, 7, 0}, {0x179CD80, 7, 0}, {0x179DC1C, 7, 0},
    {0x189CB57, 7, 8}, {0x189CBFF, 7, 0}, {0x189CD88, 7, 8}, {0x18DB529, 7, 0}, {0x18DD87C, 7, 0}, {0x18E6B33, 7, 0},
    {0x191DA01, 7, 0}, {0x192AAA8, 7, 0}, {0x199033C, 7, 8}, {0x19904D1, 7, 8}};
/* the bounds: the instruction's rva and length; its immediate (0x5A, imm8 or imm32) ends it. 0x18E6BF5 (`mov r9d, 0x5A`,
 * the collection screen's card total, whose next instruction derives 5 from it) is left alone. */
static const struct { uint32_t rva; uint8_t len; uint8_t imm; } kBounds[] = {
    {0xB9E40A, 3, 1}, {0x103DA5C, 3, 1}, {0x11D8FC7, 6, 4}, {0x11D9A2A, 3, 1}, {0x11D9A5A, 3, 1}, {0x11D9B5A, 3, 1},
    {0x11DA86A, 3, 1}, {0x11DB3CC, 4, 1}, {0x130571A, 3, 1}, {0x135F11A, 3, 1}, {0x136105A, 3, 1}, {0x136274A, 3, 1},
    {0x136E85A, 3, 1}, {0x138138E, 3, 1}, {0x13817D3, 3, 1}, {0x1457E21, 3, 1}, {0x14D1D8A, 3, 1}, {0x1750B3A, 3, 1},
    {0x17527BE, 3, 1}, {0x1799EF1, 3, 1}, {0x179B4EF, 3, 1}, {0x179CD9E, 3, 1}, {0x179DC40, 3, 1}, {0x189CC30, 3, 1},
    {0x18DB53A, 5, 4}, {0x18DD89B, 4, 1}, {0x18E6B3E, 6, 4}, {0x191DA1C, 4, 1}, {0x192AACB, 3, 1}};

static uint8_t* NearAlloc(uintptr_t game, size_t size)
{
    MEMORY_BASIC_INFORMATION mbi;
    /* past the module, then before it: every reference must reach the copy with a 32-bit displacement */
    for (int dir = 0; dir < 2; dir++)
        for (uintptr_t p = dir == 0 ? game + 0x5000000 : game - 0x10000; dir == 0 ? p < game + 0x70000000 : p > game - 0x70000000;
             p = dir == 0 ? p + 0x10000 : p - 0x10000)
        {
            if (VirtualQuery((void*)p, &mbi, sizeof mbi) != sizeof mbi || mbi.State != MEM_FREE) continue;
            void* m = VirtualAlloc((void*)(p & ~(uintptr_t)0xFFFF), size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
            if (m) return (uint8_t*)m;
        }
    return NULL;
}

/* the new cards: item, material, name texts (cos.c's CosText answers their texts) */
typedef struct { uint32_t item; uint64_t mat, names; } SoaCard;

int soa_cards_install(const HfApi* hf, HfMod* mod, const SoaCard* cards, unsigned count)
{
    static int done;
    if (done) return done > 0;
    uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll");
    if (!game || count != CARD_NEW) { done = -1; return 0; }
    /* every reference and bound as the reviewed build has it */
    for (unsigned i = 0; i < sizeof kRefs / sizeof kRefs[0]; i++)
    {
        int32_t d;
        uintptr_t at = game + kRefs[i].rva;
        if (hf->read(at + kRefs[i].len - 4, &d, 4) != 0 || at + kRefs[i].len + (intptr_t)d != game + CARD_TABLE + kRefs[i].off)
        { hf->log(mod, "player cards: game.dll+0x%X does not address the card table: the cards stay as they were", kRefs[i].rva); done = -1; return 0; }
    }
    for (unsigned i = 0; i < sizeof kBounds / sizeof kBounds[0]; i++)
    {
        uint8_t b[8] = {0};
        uintptr_t at = game + kBounds[i].rva;
        if (hf->read(at, b, kBounds[i].len) != 0 || b[kBounds[i].len - kBounds[i].imm] != CARD_COUNT ||
            (kBounds[i].imm == 4 && (b[kBounds[i].len - 3] | b[kBounds[i].len - 2] | b[kBounds[i].len - 1])))
        { hf->log(mod, "player cards: game.dll+0x%X is not the table's bound: the cards stay as they were", kBounds[i].rva); done = -1; return 0; }
    }
    size_t size = (CARD_COUNT + CARD_NEW) * CARD_SIZE + 64;
    uint8_t* table = NearAlloc(game, 0x10000);
    if (!table) { hf->log(mod, "player cards: no memory near game.dll for the card table"); done = -1; return 0; }
    if (hf->read(game + CARD_TABLE, table, CARD_COUNT * CARD_SIZE) != 0) { done = -1; return 0; }
    for (unsigned i = 0; i < CARD_COUNT; i++)
    {
        uint32_t item;
        memcpy(&item, table + i * CARD_SIZE, 4);
        for (unsigned k = 0; k < count; k++)
            if (item == cards[k].item) { hf->log(mod, "player cards: item %08x is the game's card %u: not added", item, i); done = -1; return 0; }
    }
    for (unsigned k = 0; k < count; k++)
    {
        uint8_t* r = table + (CARD_COUNT + k) * CARD_SIZE;
        memset(r, 0, CARD_SIZE);
        memcpy(r, &cards[k].item, 4);
        memcpy(r + 8, &cards[k].mat, 8);
        memcpy(r + 16, &cards[k].names, 8);
    }
    (void)size;
    int refused = 0;
    for (unsigned i = 0; i < sizeof kRefs / sizeof kRefs[0]; i++)
    {
        uintptr_t at = game + kRefs[i].rva, to = (uintptr_t)table + kRefs[i].off;
        intptr_t d = (intptr_t)to - (intptr_t)(at + kRefs[i].len);
        if (d > INT32_MAX || d < INT32_MIN) { refused++; continue; }
        int32_t d32 = (int32_t)d;
        if (hf->write(at + kRefs[i].len - 4, &d32, 4) != 0) refused++;
    }
    uint8_t n = (uint8_t)(CARD_COUNT + CARD_NEW);
    for (unsigned i = 0; i < sizeof kBounds / sizeof kBounds[0]; i++)
        if (hf->write(game + kBounds[i].rva + kBounds[i].len - kBounds[i].imm, &n, 1) != 0) refused++;
    hf->log(mod, "player cards: the card table moved to %p with %u cards after the game's %u (%u references, %u bounds; %d refused)",
        (void*)table, count, CARD_COUNT, (unsigned)(sizeof kRefs / sizeof kRefs[0]), (unsigned)(sizeof kBounds / sizeof kBounds[0]), refused);
    for (unsigned k = 0; k < count; k++) hf->log(mod, "player cards: card %u is item %08x", CARD_COUNT + k, cards[k].item);
    done = refused ? -1 : 1;
    return done > 0;
}
