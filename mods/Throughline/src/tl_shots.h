/* PLAS-60 Throughline 0.1.6: photos for Claude (user 12-16: "cant you pull pictures out?"). Cookie Overlay 1.1's capture()
 * writes a real screen JPEG (game HUD in, overlay out) as shot-NNN-tl..jpg into this session's logs folder; a "PHOTO" log line
 * says what each one shows. Three per reload (battery out, hand at the bay, battery in; standing / kneeling in the name), the
 * lance just after a shot, the back of the gun a moment later. At most TL_SHOTS_MAX a session; nothing without the overlay.
 * Game thread only. Included once by throughline.c before its Tick. */
#pragma once
#include "cookie_overlay.h"

#define TL_SHOTS 0        /* 0.1.32 (stable, user: "Yes, photos off"): no photos, the overlay is never asked; 1 = on again for a test build */
#define TL_SHOTS_MAX 28   /* 0.1.13: 20 -> 28 (five per reload now) */
#define TL_SHOT_Q 8

static const CoApi* g_co;
static int g_coTried, g_shotsTaken;
static struct { ULONGLONG due; char tag[40]; char why[96]; } g_shotQ[TL_SHOT_Q];

static const CoApi* ShotApi(HfMod* mod)
{
    if (!g_coTried)
    {
        g_coTried = 1;
        HMODULE m = GetModuleHandleA("cookie_overlay.dll");
        CoGetApi get = m ? (CoGetApi)(void*)GetProcAddress(m, "cookie_overlay_api") : NULL;
        const CoApi* c = get ? get() : NULL;
        if (c && c->version >= 2 && c->size >= offsetof(CoApi, captures) + sizeof(void*) && c->capture) g_co = c;
        HF_API(mod)->log(mod, g_co ? "photos: Cookie Overlay 1.1 found: up to %d photos this session (shot-NNN-tl...jpg in the logs folder)"
                                   : "photos: no Cookie Overlay 1.1 (off or older): no photos", TL_SHOTS_MAX);
    }
    return g_co;
}

/* ask for a photo `delay_ms` from now; tag goes into the file name, why into the PHOTO log line */
static void ShotAsk(HfMod* mod, int delay_ms, const char* tag, const char* why)
{
    if (!TL_SHOTS || !ShotApi(mod)) return;
    int queued = 0;
    for (int i = 0; i < TL_SHOT_Q; i++) queued += g_shotQ[i].due != 0;
    if (g_shotsTaken + queued >= TL_SHOTS_MAX) return;
    for (int i = 0; i < TL_SHOT_Q; i++)
        if (g_shotQ[i].due == 0)
        {
            g_shotQ[i].due = GetTickCount64() + (ULONGLONG)(delay_ms > 0 ? delay_ms : 1);
            snprintf(g_shotQ[i].tag, sizeof g_shotQ[i].tag, "%s", tag); snprintf(g_shotQ[i].why, sizeof g_shotQ[i].why, "%s", why);
            return;
        }
}

/* every tick: due photos go out (one at a time: a busy overlay is asked again next tick) */
static void ShotTick(HfMod* mod)
{
    if (!g_co) return;
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < TL_SHOT_Q; i++)
    {
        if (g_shotQ[i].due == 0 || now < g_shotQ[i].due) continue;
        if (now > g_shotQ[i].due + 1500) { g_shotQ[i].due = 0; continue; }          /* too late to show what it was for */
        char tag[48]; snprintf(tag, sizeof tag, "tl%02d-%s", g_shotsTaken + 1, g_shotQ[i].tag);
        if (g_co->capture(tag) != 0) return;                                        /* one in flight */
        g_shotsTaken++;
        HF_API(mod)->log(mod, "PHOTO %d = shot-...-%s.jpg: %s", g_shotsTaken, tag, g_shotQ[i].why);
        g_shotQ[i].due = 0;
        return;
    }
}
