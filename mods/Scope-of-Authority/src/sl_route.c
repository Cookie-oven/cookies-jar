/* R-40 Sightliner: its own Helldiver reloads and bolt pull.
 *
 * The Sightliner borrows the R-63CS's reload ability and the R-2124 Constitution's firing ability (its own are newer than
 * this build), and at run time they send the Helldiver their weapons' character events. Two native dispatchers are
 * detoured, and only while the weapon involved is the Sightliner (resolved to its resource 41f2def484634b59) a donor
 * event becomes the Sightliner's own; every other weapon and every unknown event passes through:
 *
 *   game.dll+11C2E10 (context, event, blend)  the blended character event: context+8 is the wielder, whose held weapon
 *                                             the native helper at +786920 gives
 *   game.dll+11BA600 (context, event)         the bolt callback: context+8 is the weapon itself
 *
 *   reload_vigilance       8f8521ba -> dd495e5e  normal reload (first-person clip 30d5cac20523ed4d)
 *   reload_vigilance_fast  3ec7cdae -> 2918422d  partial reload (2.19.6: its own again; the full reload before)
 *   Constitution bolt      90f52047 -> 22827f89  bolt cycle (7e02146bbac19640)
 *   Constitution aimed     b3f6f99e -> bd52b798
 *
 * Ported from the Sightliner Animation Port Reference (src/animation_bridge.c, GPL-3.0-or-later). XMM0-5 are kept
 * across the lookups: the native callers keep values in them. */
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <psapi.h>
#include "hellforge_mod.h"

#define SR_RESOURCE 0x41F2DEF484634B59ull
#define SR_BLENDED 0x11C2E10u
#define SR_BOLT 0x11BA600u
#define SR_HELD 0x786920u
#define SR_INVENTORY 0x3326420u
#define SR_ENTITY_MAP 0x3326A70u

typedef void (*Blended)(void*, uint32_t, float);
typedef void (*Bolt)(void*, uint32_t);
typedef uint32_t* (*HeldLookup)(uintptr_t, uint32_t*, uint32_t, uint32_t, uint8_t);
static Blended g_blendedOrig;
static Bolt g_boltOrig;
static HeldLookup g_held;
static const HfApi* g_hf;
static HfMod* g_mod;
static uintptr_t g_game;
static volatile LONG g_logged;

#define SAVE_XMM(b) __asm__ volatile("movaps %%xmm0,0(%0)\n\tmovaps %%xmm1,16(%0)\n\tmovaps %%xmm2,32(%0)\n\t" \
    "movaps %%xmm3,48(%0)\n\tmovaps %%xmm4,64(%0)\n\tmovaps %%xmm5,80(%0)" : : "r"(b) : "memory")
#define LOAD_XMM(b) __asm__ volatile("movaps 0(%0),%%xmm0\n\tmovaps 16(%0),%%xmm1\n\tmovaps 32(%0),%%xmm2\n\t" \
    "movaps 48(%0),%%xmm3\n\tmovaps 64(%0),%%xmm4\n\tmovaps 80(%0),%%xmm5" : : "r"(b) \
    : "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory")

static uint32_t R32(const void* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t R64(const void* p) { uint64_t v; memcpy(&v, p, 8); return v; }

static uint64_t Resource(uint32_t entity)
{
    uintptr_t state = 0, desc = 0;
    uint8_t map[32], pair[8], again[8];
    uint64_t res = 0;
    if (g_hf->read(g_game + SR_ENTITY_MAP, &state, 8) || !state || state > UINTPTR_MAX - 0x40 || g_hf->read(state + 0x20, map, 32)) return 0;
    uintptr_t buckets = (uintptr_t)R64(map), items = (uintptr_t)R64(map + 24);
    uint32_t count = R32(map + 8), empty = R32(map + 12), mul = R32(map + 16);
    if (!buckets || !items || !count || count > (1u << 20) || (count & (count - 1)) || entity == empty) return 0;
    uint32_t first = entity * mul;
    for (uint32_t probe = 0; probe < count; probe++)
    {
        uintptr_t slot = buckets + (size_t)((first + probe) & (count - 1)) * 8;
        if (g_hf->read(slot, pair, 8)) return 0;
        uint32_t key = R32(pair), index = R32(pair + 4);
        if (key != entity) { if (key == empty) return 0; continue; }
        if (index >= count || g_hf->read(items + (size_t)index * 8, &desc, 8) || !desc || g_hf->read(desc, &res, 8) ||
            g_hf->read(slot, again, 8) || memcmp(pair, again, 8)) return 0;
        return res;
    }
    return 0;
}

static uint32_t Map(uint32_t ev)
{
    switch (ev)
    {
    case 0x8F8521BAu: return 0xDD495E5Eu;
    case 0x3EC7CDAEu: return 0x2918422Du;   /* partial reload: its own (2.19.6; the full one before) */
    case 0x90F52047u: return 0x22827F89u;
    case 0xB3F6F99Eu: return 0xBD52B798u;
    default: return ev;
    }
}

static void Note(const char* path, uint32_t from, uint32_t to)
{
    if (from != to && InterlockedIncrement(&g_logged) <= 24) g_hf->log(g_mod, "R-40 animation route (%s): %08x -> %08x", path, from, to);
}

static void BlendedDetour(void* ctx, uint32_t ev, float blend)
{
    _Alignas(16) unsigned char simd[96];
    SAVE_XMM(simd);
    uint32_t want = ev, owner = 0, held = UINT32_MAX;
    uintptr_t inventory = 0;
    if (ctx && !g_hf->read((uintptr_t)ctx + 8, &owner, 4) && owner && !g_hf->read(g_game + SR_INVENTORY, &inventory, 8) && inventory)
    {
        g_held(inventory, &held, owner, 0, 1);
        if (held != UINT32_MAX && Resource(held) == SR_RESOURCE) want = Map(ev);
    }
    Note("character", ev, want);
    LOAD_XMM(simd);
    g_blendedOrig(ctx, want, blend);
}

static void BoltDetour(void* ctx, uint32_t ev)
{
    _Alignas(16) unsigned char simd[96];
    SAVE_XMM(simd);
    uint32_t want = ev, weapon = UINT32_MAX;
    if (ctx && !g_hf->read((uintptr_t)ctx + 8, &weapon, 4) && Resource(weapon) == SR_RESOURCE) want = Map(ev);
    Note("bolt", ev, want);
    LOAD_XMM(simd);
    g_boltOrig(ctx, want);
}

static int Matches(uintptr_t at, const char* pattern)
{
    if (g_hf->size > offsetof(HfApi, code_matches) && g_hf->code_matches) return g_hf->code_matches(at, pattern);
    /* no code_matches: compare the bytes as they are (no other hook is expected here) */
    uint8_t want[64], got[64];
    size_t n = 0;
    for (const char* p = pattern; *p && n < sizeof want; )
    {
        while (*p == ' ') p++;
        if (!*p) break;
        char h[3] = {p[0], p[1], 0};
        want[n++] = (uint8_t)strtoul(h, NULL, 16);
        p += 2;
    }
    return n && g_hf->read(at, got, n) == 0 && memcmp(got, want, n) == 0;
}

int sl_route_init(const HfApi* hf, HfMod* mod)
{
    static int installed;
    if (installed == 3) return 0;
    g_hf = hf;
    g_mod = mod;
    if (!g_game)
    {
        size_t size = 0;
        uintptr_t game = hf->module_base("game.dll", &size);
        if (!game)
        {
            HMODULE h = GetModuleHandleA("game.dll");
            MODULEINFO mi;
            if (h && GetModuleInformation(GetCurrentProcess(), h, &mi, sizeof mi)) { game = (uintptr_t)h; size = mi.SizeOfImage; }
        }
        if (!game || size < SR_ENTITY_MAP + 8) { hf->log(mod, "R-40 animation route: game.dll not found"); return 1; }
        if (!Matches(game + SR_BLENDED, "48 89 5C 24 18 57 48 83 EC 50 8B FA 0F 29 74 24 40 8B 51 08 0F 28 F2 0F 29 7C 24 30") ||
            !Matches(game + SR_BOLT, "40 55 48 83 EC 40 8B 41 08 8B EA 8B 0D 0F 96 2C 02 3B C1 0F 84 ED 02 00 00") ||
            !Matches(game + SR_HELD, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 44 3B 05 E3 D2 CF 02"))
        {
            hf->log(mod, "R-40 animation route: the game's code differs from build 25480438: left alone");
            return 1;
        }
        g_game = game;
        g_held = (HeldLookup)(game + SR_HELD);
    }
    if (!(installed & 1) && hf->hook(mod, g_game + SR_BLENDED, (void*)BlendedDetour, (void**)&g_blendedOrig) == 0) installed |= 1;
    if (!(installed & 2) && hf->hook(mod, g_game + SR_BOLT, (void*)BoltDetour, (void**)&g_boltOrig) == 0) installed |= 2;
    hf->log(mod, "R-40 animation route: character events %s, bolt events %s", installed & 1 ? "routed" : "NOT routed", installed & 2 ? "routed" : "NOT routed");
    return installed == 3 ? 0 : 1;
}
