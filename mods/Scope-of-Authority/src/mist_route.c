/* P-44 Mist: its own Helldiver reload, every time.
 *
 * The Mist borrows the P-19 Redeemer's reload ability (its own is newer than this build). When the game picks the
 * Helldiver's reload event for a weapon (game.dll+11C3030: out, runtime weapon, reload type 1-4), this build's
 * customization overlay can hand back the Redeemer's magazine events instead of the ones in the Mist's WeaponReload
 * record, so the Helldiver plays the Redeemer's reload while the gun plays the Mist's. This detour lets the native
 * selector run, and only for the Mist (its runtime weapon resolved to its resource, as the selector does) replaces a
 * known Redeemer or Mist event with the Mist's own for that reload type; reload state and timing stay native, and an
 * unknown event (another mod's) is left alone.
 *
 * Ported from the P-44 Mist for HellForge 0.1.12 share (src/reload_trace.h, GPL-3.0-or-later), with its event table
 * and selector checks. */
#include <string.h>
#include <windows.h>
#include <psapi.h>
#include "hellforge_mod.h"

uint64_t mist_entity(void);

#define MR_SELECTOR 0x11C3030u
#define MR_ENTITY_MAP 0x3326A70u
#define MR_PROLOGUE "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 55 41 56 41 57 48 83 EC 20"

typedef uint32_t* (*Selector)(uint32_t* out, uint32_t entity, uint32_t type);
static Selector g_orig;
static const HfApi* g_hf;
static HfMod* g_mod;
static uintptr_t g_game;
static volatile LONG g_logged, g_fixed;

static uint32_t R32(const void* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t R64(const void* p) { uint64_t v; memcpy(&v, p, 8); return v; }

/* runtime weapon id -> its resource (the selector's own lookup: an open-addressed map at [game+3326A70]+0x20) */
static uint64_t Resource(uint32_t entity)
{
    uintptr_t state = 0, desc = 0;
    uint8_t map[32], pair[8], again[8];
    uint64_t res = 0;
    if (g_hf->read(g_game + MR_ENTITY_MAP, &state, 8) || !state || state > UINTPTR_MAX - 0x40 || g_hf->read(state + 0x20, map, 32)) return 0;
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

/* reload types 1-4: reload, reload_onehand, reload_fast, reload_onehand_fast */
static uint32_t MistEvent(uint32_t type, uint32_t now)
{
    static const uint32_t mist[4] = {0x8A3C370Au, 0xB1690F45u, 0x3E362F85u, 0x84120D8Au};
    static const uint32_t redeemer[4] = {0x0EF36632u, 0xD395F8B9u, 0x4F371728u, 0xA9050225u};
    if (type < 1 || type > 4) return now;
    unsigned i = type - 1;
    if (now == mist[i] || now == redeemer[i] || (type == 1 && now == 0x7C79F64Bu) || (type == 3 && now == 0x0458E470u)) return mist[i];
    return now;
}

static uint32_t* Detour(uint32_t* out, uint32_t entity, uint32_t type)
{
    /* the caller keeps a blend time in XMM3 (and scratch in XMM0-5) across this call: keep them */
    _Alignas(16) unsigned char simd[96];
    __asm__ volatile("movaps %%xmm0, 0(%0)\n\tmovaps %%xmm1, 16(%0)\n\tmovaps %%xmm2, 32(%0)\n\t"
                     "movaps %%xmm3, 48(%0)\n\tmovaps %%xmm4, 64(%0)\n\tmovaps %%xmm5, 80(%0)" : : "r"(simd) : "memory");
    uint32_t* r = g_orig(out, entity, type);
    uint64_t mine = mist_entity();
    if (r == out && mine)
    {
        uint32_t ev = 0;
        if (!g_hf->read((uintptr_t)out, &ev, 4) && Resource(entity) == mine)
        {
            uint32_t want = MistEvent(type, ev);
            if (want != ev) { memcpy(out, &want, 4); InterlockedIncrement(&g_fixed); }
            if (InterlockedIncrement(&g_logged) <= 16)
                g_hf->log(g_mod, "P-44 reload route: type %u, game's event %08x, plays %08x", type, ev, want);
        }
    }
    __asm__ volatile("movaps 0(%0), %%xmm0\n\tmovaps 16(%0), %%xmm1\n\tmovaps 32(%0), %%xmm2\n\t"
                     "movaps 48(%0), %%xmm3\n\tmovaps 64(%0), %%xmm4\n\tmovaps 80(%0), %%xmm5" : : "r"(simd)
                     : "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory");
    return r;
}

int mist_route_init(const HfApi* hf, HfMod* mod)
{
    static int installed;
    if (installed) return 0;
    g_hf = hf;
    g_mod = mod;
    size_t size = 0;
    g_game = hf->module_base("game.dll", &size);
    if (!g_game)
    {
        HMODULE h = GetModuleHandleA("game.dll");
        MODULEINFO mi;
        if (h && GetModuleInformation(GetCurrentProcess(), h, &mi, sizeof mi)) { g_game = (uintptr_t)h; size = mi.SizeOfImage; }
    }
    if (!g_game || size < MR_SELECTOR + 32) { hf->log(mod, "P-44 reload route: game.dll not found"); return 1; }
    int same;
    if (hf->size > offsetof(HfApi, code_matches) && hf->code_matches) same = hf->code_matches(g_game + MR_SELECTOR, MR_PROLOGUE);
    else
    {
        static const uint8_t want[30] = {0x48,0x89,0x5C,0x24,0x08,0x48,0x89,0x6C,0x24,0x10,0x48,0x89,0x74,0x24,0x18,
                                         0x48,0x89,0x7C,0x24,0x20,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x83,0xEC,0x20};
        uint8_t got[30];
        same = hf->read(g_game + MR_SELECTOR, got, 30) == 0 && memcmp(got, want, 30) == 0;
    }
    if (!same) { hf->log(mod, "P-44 reload route: the selector's code differs from build 25480438: left alone"); return 1; }
    if (hf->hook(mod, g_game + MR_SELECTOR, (void*)Detour, (void**)&g_orig) != 0) { hf->log(mod, "P-44 reload route: hook refused"); return 1; }
    installed = 1;
    hf->log(mod, "P-44 reload route: the Helldiver plays the Mist's own reload events (game.dll+11C3030)");
    return 0;
}
