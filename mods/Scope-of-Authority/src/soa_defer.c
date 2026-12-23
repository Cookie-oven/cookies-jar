/* 2.24.0: the parts' entity-data work held until the game has logged in.
 *
 * HellForge hands mods HF_EVENT_ENTITIES_READY on its watch thread while the game is still logging in: in the same few
 * seconds the game asks the local backend for the player's items, progression packages and inventory and builds its
 * item lists and armory from them. Each part's handler then wrote the game's live tables for about five seconds (the
 * Apex's and Nova's rows, the Sightliner's and Mist's equipment, wieldable and customization copies) and hooked game
 * code. On HellForge's nightly of 16 Nov 2026 a player's game sometimes stopped there for good: its next backend
 * request never came (after GameClient in one session, after Progression/ItemPackages in another), every time inside
 * that window, and never with Scope of Authority off. None of what those handlers change is used before the ship (the
 * armory, the hellpod and missions are all reached from it), so the first delivery waits here until the game state is
 * the ship (or a mission) and two seconds more, then runs the handlers in the order they registered, on this mod's own
 * thread. Later deliveries (a data reload after the game has logged in) run at once, as before. After 180 s without
 * the ship the handlers run anyway, and the log says so. */
#include <stddef.h>
#include <stdint.h>
#include <windows.h>
#include "hellforge_mod.h"

typedef void (*EventFn)(HfMod* mod, HfEvent event, void* user);

#define DEFER_MAX 16
static struct { EventFn fn; HfMod* mod; HfEvent event; void* user; const char* name; } g_queue[DEFER_MAX];
static int g_count;
static volatile LONG g_loggedIn;   /* 1 once the game has reached the ship or a mission */
static volatile LONG g_started;
static CRITICAL_SECTION g_lock;
static INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK InitLock(PINIT_ONCE once, PVOID param, PVOID* ctx)
{
    (void)once; (void)param; (void)ctx;
    InitializeCriticalSection(&g_lock);
    return TRUE;
}

static int InGame(uint32_t s) { return s == HF_STATE_SHIP || s == HF_STATE_MISSION || s == HF_STATE_PREPARE_MISSION; }

static DWORD WINAPI Waiter(LPVOID param)
{
    HfMod* mod = (HfMod*)param;
    const HfApi* hf = HF_API(mod);
    DWORD t0 = GetTickCount(), seen = 0;
    for (;;)
    {
        Sleep(250);
        uint32_t s = hf->game_state ? hf->game_state(mod) : HF_STATE_SHIP;
        if (InGame(s) && !seen) seen = GetTickCount();
        if (seen && GetTickCount() - seen >= 2000) { hf->log(mod, "SoA: the game has logged in (state %u): the entity data work runs now", s); break; }
        if (GetTickCount() - t0 > 180000) { hf->log(mod, "SoA: no ship after 180 s (state %u): the entity data work runs anyway", s); break; }
    }
    for (;;)
    {
        EnterCriticalSection(&g_lock);
        if (g_count == 0) { InterlockedExchange(&g_loggedIn, 1); LeaveCriticalSection(&g_lock); break; }
        EventFn fn = g_queue[0].fn;
        HfMod* m = g_queue[0].mod;
        HfEvent e = g_queue[0].event;
        void* u = g_queue[0].user;
        const char* name = g_queue[0].name;
        for (int i = 1; i < g_count; i++) g_queue[i - 1] = g_queue[i];
        g_count--;
        LeaveCriticalSection(&g_lock);
        DWORD t = GetTickCount();
        fn(m, e, u);
        hf->log(mod, "SoA: %s's entity data work done (%lu ms)", name, GetTickCount() - t);
    }
    return 0;
}

/* Runs fn now if the game has logged in, else queues it for the waiter (started on the first call). */
void soa_defer(EventFn fn, HfMod* mod, HfEvent event, void* user, const char* name)
{
    InitOnceExecuteOnce(&g_once, InitLock, NULL, NULL);
    if (event != HF_EVENT_ENTITIES_READY || g_loggedIn) { fn(mod, event, user); return; }
    EnterCriticalSection(&g_lock);
    int queued = 0;
    if (!g_loggedIn && g_count < DEFER_MAX)
    {
        g_queue[g_count].fn = fn; g_queue[g_count].mod = mod; g_queue[g_count].event = event; g_queue[g_count].user = user;
        g_queue[g_count].name = name;
        g_count++;
        queued = 1;
    }
    LeaveCriticalSection(&g_lock);
    if (!queued) { fn(mod, event, user); return; }
    HF_API(mod)->log(mod, "SoA: %s's entity data work held until the game has logged in", name);
    if (InterlockedExchange(&g_started, 1) == 0)
    {
        HANDLE t = CreateThread(NULL, 0, Waiter, mod, 0, NULL);
        if (t) CloseHandle(t);
        else
        {
            /* no thread: run what is queued now, as before */
            InterlockedExchange(&g_loggedIn, 1);
            for (;;)
            {
                EnterCriticalSection(&g_lock);
                if (g_count == 0) { LeaveCriticalSection(&g_lock); break; }
                EventFn f = g_queue[0].fn; HfMod* m = g_queue[0].mod; HfEvent e = g_queue[0].event; void* u = g_queue[0].user;
                for (int i = 1; i < g_count; i++) g_queue[i - 1] = g_queue[i];
                g_count--;
                LeaveCriticalSection(&g_lock);
                f(m, e, u);
            }
        }
    }
}
