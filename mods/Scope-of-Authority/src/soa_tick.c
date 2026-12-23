/* One game-thread callback for the whole mod: HellForge takes at most 16 on_game_thread callbacks from all mods together,
 * and a large mod list (HD2 Transmog Foundation registers late) ran out with this mod's four. The parts register here
 * and one callback runs them in order.
 *
 * 2.19.10: that callback is on the tick shared with the author's other mods (tm_tick.h: DiverKit, Armored Overhaul, HD2
 * Transmog Foundation), one HellForge slot for all of them, and when HellForge's 16 are all taken the shared tick hooks
 * the game's per-frame update itself (where HellForge's own callbacks run) and runs every one there. Before, with no slot
 * left, the menu, the Sightliner's magazines, the camouflage and the Caltrops never ran. The parts register during
 * hellforge_mod_init; the tick is joined once at its end (soa_tick_start), when the mod is sure to stay loaded. */
#include <windows.h>
#include "hellforge_mod.h"
#include "tm_tick.h"

#define SOA_TICKS 8
static struct { HfTickCallback cb; void* user; } g_ticks[SOA_TICKS];
static volatile LONG g_count;
static int g_started;

static void Run(HfMod* mod, float dt, void* user)
{
    (void)user;
    LONG n = g_count;
    for (LONG i = 0; i < n; i++) g_ticks[i].cb(mod, dt, g_ticks[i].user);
}

int soa_on_game_thread(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user)
{
    (void)hf, (void)mod;
    if (!cb || g_count >= SOA_TICKS) return 0;
    g_ticks[g_count].cb = cb;
    g_ticks[g_count].user = user;
    InterlockedIncrement(&g_count);
    return 1;
}

void soa_tick_start(const HfApi* hf, HfMod* mod)
{
    if (g_started || !g_count) return;
    g_started = 1;
    if (!tm_tick_join(hf, mod, Run, NULL, "Scope of Authority"))
        hf->log(mod, "SoA: no game-thread tick yet (%ld part(s) waiting); they start when the shared tick runs", (long)g_count);
}
