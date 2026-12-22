/* Pod Pickup Fix (cookie.pod-pickup-fix) 0.1.0, HellForge SDK 16, game build 25480438. 2026-11-20.
 *
 * Makes the weapons and backpacks of mod stratagems pickable again after their hellpod was destroyed before it was
 * opened. The cause and the fix are described in armory_fix.h. The fix is applied when the entity data is ready, on
 * every change of the game's state (the armory list may be built after the entity data, and a live mod change rebuilds
 * it) and at mission start; it is idempotent and writes only armory entries that name no entity.
 *
 * Remove this mod once HellForge writes those entities itself (arsenal.tsv then shows no 0000000000000000 in types 2
 * and 6, and this mod's log says "nothing to fix"). */
#include <string.h>
#include "hellforge_mod.h"
#include "armory_fix.h"

#define PPF_VERSION "0.1.0"
#define PPF_BUILD "25480438"

static int g_runs, g_filled, g_lastStatus = -1, g_lastOpen = -1;

static void Apply(HfMod* mod, const char* when, int always)
{
    const HfApi* hf = HF_API(mod);
    AfResult r = AfFix(hf->read, hf->write, hf->module_base("game.dll", NULL));
    int open = r.unknown + r.ambiguous + r.failed;
    g_runs++;
    g_filled += r.filled;
    for (int i = 0; i < r.filled && i < 32; i++)
        hf->log(mod, "[%s] armory entry %08x now names its entity %016llx", when, (uint32_t)(r.entities[i] >> 32), (unsigned long long)r.entities[i]);
    if (!always && r.filled == 0 && r.status == g_lastStatus && open == g_lastOpen) return;
    g_lastStatus = r.status;
    g_lastOpen = open;
    if (r.status == 1) hf->log(mod, "[%s] no armory list yet", when);
    else if (r.status == 2) hf->log(mod, "[%s] no entity map yet", when);
    else if (r.status == 3) hf->log(mod, "[%s] the armory list is not HellForge's larger one (or not as expected): nothing changed", when);
    else if (r.empty == 0) hf->log(mod, "[%s] nothing to fix: every support weapon and backpack entry names its entity (%d filled this session)", when, g_filled);
    else hf->log(mod, "[%s] %d entries without an entity: %d filled, %d with no entity for their id, %d ambiguous, %d refused", when,
        r.empty, r.filled, r.unknown, r.ambiguous, r.failed);
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user) { (void)event; (void)user; Apply(mod, "entities ready", 1); }
static void ModsChanged(HfMod* mod, HfEvent event, void* user) { (void)event; (void)user; Apply(mod, "mods changed", 0); }
static void StateChanged(HfMod* mod, const HfEventInfo* e, void* user) { (void)e; (void)user; Apply(mod, "state", 0); }
static void MissionStart(HfMod* mod, const HfEventInfo* e, void* user) { (void)e; (void)user; Apply(mod, "mission start", 1); }

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    if (strcmp(hf->build_id(), PPF_BUILD) != 0)
    {
        hf->log(mod, "Pod Pickup Fix " PPF_VERSION ": game build %s is not " PPF_BUILD ": doing nothing", hf->build_id());
        return 0;
    }
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->on(mod, HF_EVENT_MODS_CHANGED, ModsChanged, NULL);
    hf->subscribe(mod, HF_ON_STATE, StateChanged, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->log(mod, "Pod Pickup Fix " PPF_VERSION ": fills the armory list's missing entities (mod weapons and backpacks from a destroyed hellpod)");
    return 0;
}
