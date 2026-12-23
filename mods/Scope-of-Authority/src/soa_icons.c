/* 2.27.8: the Apex's and Nova's stratagem icons kept. Each sets its stratagem row's icon (+0xB0) with set_live once its
 * row exists; players saw the Apex fall back to the Recoilless's icon later on. Every 5 s on the game thread each row
 * is read: an icon that is not ours (the row rebuilt, an editor's edit above ours, its base's put back) is logged with
 * what it holds, set again with set_live and, if that leaves it, written directly. */
#include <stddef.h>
#include <string.h>
#include "hellforge_mod.h"
int soa_on_game_thread(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user);

typedef struct { uint32_t type; uint64_t icon; const char* who; int fixes; } Watched;
static Watched g_watch[4];
static int g_count, g_started;
static float g_wait;

static void IconTick(HfMod* mod, float dt, void* user)
{
    (void)user;
    g_wait -= dt;
    if (g_wait > 0) return;
    g_wait = 5.0f;
    const HfApi* hf = HF_API(mod);
    if (hf->size <= offsetof(HfApi, stratagem_row) || !hf->stratagem_row) return;
    for (int i = 0; i < g_count; i++)
    {
        Watched* w = &g_watch[i];
        uintptr_t row = hf->stratagem_row(w->type);
        uint64_t now = 0;
        if (!row || hf->read(row + 0xB0, &now, 8) != 0 || now == w->icon) continue;
        HfField f = HF_FIELD(StratagemSettings, icon);
        HfValue v = HF_U64(w->icon);
        hf->set_live(mod, (HfRef)w->type, &f, &v, 0);
        uint64_t after = 0;
        hf->read(row + 0xB0, &after, 8);
        int direct = 0;
        if (after != w->icon) direct = hf->write(row + 0xB0, &w->icon, 8) == 0;
        if (w->fixes++ < 5)
            hf->log(mod, "%s icon: its stratagem row held %016llx, not its own %016llx: set again (%s)", w->who, (unsigned long long)now,
                (unsigned long long)w->icon, after == w->icon ? "set_live" : direct ? "written directly: set_live left it" : "refused");
    }
}

void soa_icon_watch(const HfApi* hf, HfMod* mod, uint32_t type, uint64_t icon, const char* who)
{
    if (g_count < 4) g_watch[g_count++] = (Watched){type, icon, who, 0};
    if (!g_started++) soa_on_game_thread(hf, mod, IconTick, NULL);
}
