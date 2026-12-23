/* One HellForge game-thread slot for all of the author's mod DLLs (tm_tick.h). Plain C: no tm runtime. */
#include "tm_tick.h"
#ifdef TM_TICK_AVAILABLE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif

/* ---- the hub (used only in the DLL that created it) ------------------------------------------------------------- */
static tm_tick_hub hubOwn;
static tm_tick_client* volatile hubClients[TM_TICK_HUB_MAXCLIENTS];
static volatile int32_t hubCount;
static long long hubRuns;
static int hubRunning;

static int HubAdd(tm_tick_client* c)
{
    if (!c || c->size < offsetof(tm_tick_client, reserved) || !c->fn) return -1;
    for (int i = 0; i < hubCount; i++) if (hubClients[i] == c) return i;
    if (hubCount >= TM_TICK_HUB_MAXCLIENTS) return -1;
    c->index = hubCount;
    hubClients[hubCount] = c;
    hubCount = hubCount + 1; /* (published after the entry: a dispatcher running on the game thread sees it whole) */
    return c->index;
}

static void HubRun(HfMod* mod, float dt, void* user)
{
    (void)mod, (void)user;
    if (hubRunning) return;
    hubRunning = 1;
    hubRuns++;
    int n = hubCount;
    for (int i = 0; i < n; i++)
    {
        tm_tick_client* c = hubClients[i];
        if (!c || (c->flags & TM_TICK_CLIENT_OFF)) continue;
        c->fn(c->mod, dt, c->user);
    }
    hubRunning = 0;
}

static long long HubQuery(int what)
{
    switch (what)
    {
    case TM_TICK_Q_CLIENTS: return hubCount;
    case TM_TICK_Q_RUNS: return hubRuns;
    case TM_TICK_Q_OWNED: return hubOwn.owner != NULL;
    default: return 0;
    }
}

/* ---- finding / creating the hub (the process environment) ------------------------------------------------------- */
static unsigned Pid(void)
{
#ifdef _WIN32
    return (unsigned)GetCurrentProcessId();
#else
    return (unsigned)getpid();
#endif
}

static tm_tick_hub* FindHub(void)
{
    char v[96];
#ifdef _WIN32
    DWORD n = GetEnvironmentVariableA(TM_TICK_HUB_ENV, v, (DWORD)sizeof v);
    if (!n || n >= sizeof v) return NULL;
#else
    const char* e = getenv(TM_TICK_HUB_ENV);
    if (!e || strlen(e) >= sizeof v) return NULL;
    strcpy(v, e);
#endif
    unsigned pid = 0;
    unsigned long long at = 0;
    if (sscanf(v, "%u:%llx", &pid, &at) != 2 || pid != Pid() || !at) return NULL;
    tm_tick_hub* h = (tm_tick_hub*)(uintptr_t)at;
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(h, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return NULL;
#endif
    if (h->magic != TM_TICK_HUB_MAGIC || h->pid != Pid() || h->version < 1 ||
        h->size < offsetof(tm_tick_hub, query) + sizeof h->query || !h->add || !h->run || !h->query)
        return NULL;
    return h;
}

static void PublishHub(void)
{
    char v[96];
    snprintf(v, sizeof v, "%u:%llx", Pid(), (unsigned long long)(uintptr_t)&hubOwn);
#ifdef _WIN32
    SetEnvironmentVariableA(TM_TICK_HUB_ENV, v);
#else
    setenv(TM_TICK_HUB_ENV, v, 1);
#endif
}

static tm_tick_hub* hub;

const tm_tick_hub* tm_tick_hub_get(void)
{
    if (hub) return hub;
    hub = FindHub();
    if (!hub)
    {
        hubOwn.magic = TM_TICK_HUB_MAGIC, hubOwn.version = TM_TICK_HUB_VERSION, hubOwn.size = sizeof hubOwn;
        hubOwn.pid = Pid();
        hubOwn.add = HubAdd, hubOwn.run = HubRun, hubOwn.query = HubQuery, hubOwn.owner = NULL;
        PublishHub();
        hub = &hubOwn;
    }
    return hub;
}

/* ---- this DLL's side ------------------------------------------------------------------------------------------- */
enum { MAXMINE = 4 };
static tm_tick_client mine[MAXMINE];
static int nMine;
static int ownSlot; /* the fallback: some callback of this DLL on its own on_game_thread */

/* the fallback's trampoline (so tm_tick_leave works there too) */
static void OwnTick(HfMod* mod, float dt, void* user)
{
    tm_tick_client* c = (tm_tick_client*)user;
    if (!(c->flags & TM_TICK_CLIENT_OFF)) c->fn(c->mod, dt, c->user);
}

static int Mine(const tm_tick_client* c) { return c >= mine && c < mine + MAXMINE; }

/* ---- the last resort: the game's per-frame update hooked by this DLL (2026-11-02) ------------------------------------
 * When HellForge's 16 on_game_thread callbacks are all taken and no DLL holds the shared slot, the joining DLL hooks the
 * function HellForge's own game-thread callbacks run from (game.dll 0x13270B0, the menu sound manager's update: void(void*
 * manager, float dt), once its first 32 bytes read as HellForge's reviewed ones) and becomes the slot's owner: the hub
 * runs every registered callback once per frame (2.19.13: see UpdateDetour), before the game's code (a
 * shared hook: HellForge's joins the same chain). Up to then the callbacks waited for ever (DiverKit and Armored Overhaul
 * 3.7.5 never started on a long mod list). */
#ifdef _WIN32
#define TM_TICK_UPDATE_RVA 0x13270B0u
#define TM_TICK_UPDATE_PIN "40 53 48 83 EC 40 48 83 B9 58 46 00 00 00 48 8B D9 0F 29 7C 24 20 0F 28 F9 0F 84 0D 02 00 00 48"
typedef void (*TmUpdateFn)(void* manager, float dt);
static TmUpdateFn hookOriginal;
static tm_tick_client* volatile hookClient;
static const HfApi* hookHf;
static volatile LONG hookState; /* 0 none, 1 trying, 2 hooked, 3 given up */
static int hookRole;            /* this DLL's callbacks run from its own hook */

/* 2.19.13: once per frame. The game calls the function from two places: the frame update (0xAB4BE7) and a second
 * caller (0x13F8938), and on some setups only the second reaches it. The hub runs from the frame update's call, and from
 * the second caller when the frame update has not called for 250 ms. Before, it ran on every call: twice a frame where
 * both reach it, so timers ran at double speed. Which call this is: the caller's return address, searched for in this
 * thread's stack memory (HellForge's hook chain sits between the game and this detour, and stack walking stops there).
 * If neither call can be found where this build has it, every call runs the hub, as before. */
#define TM_TICK_CALL_RVA 0xAB4BE7u
#define TM_TICK_CALL2_RVA 0x13F8938u
static uintptr_t hookFrom, hookFrom2;
static ULONGLONG hookFirstAt;
static unsigned hookCalls, hookRuns;
static int hookTold;

static uintptr_t CallReturn(uintptr_t game, uint32_t rva)
{
    const uint8_t* call = (const uint8_t*)(game + rva);
    int32_t rel;
    memcpy(&rel, call + 1, 4);
    return call[0] == 0xE8 && (uintptr_t)(call + 5 + rel) == game + TM_TICK_UPDATE_RVA ? (uintptr_t)(call + 5) : 0;
}

static int OnStack(uintptr_t from, uintptr_t want)
{
    if (!want) return 0;
    if (from == want) return 1;
    volatile uintptr_t here = 0;
    uintptr_t at = ((uintptr_t)&here + 7) & ~(uintptr_t)7;
    uintptr_t top = (uintptr_t)((NT_TIB*)NtCurrentTeb())->StackBase, end = at + 0x2000;
    if (!top || top < at) return 0;
    if (end > top) end = top;
    for (; at + sizeof(uintptr_t) <= end; at += sizeof(uintptr_t))
        if (*(const uintptr_t*)at == want) return 1;
    return 0;
}

static int ThisFrame(uintptr_t from)
{
    if (!hookFrom && !hookFrom2) return 1;
    ULONGLONG now = GetTickCount64();
    if (OnStack(from, hookFrom)) { hookFirstAt = now; return 1; }
    return now - hookFirstAt > 250 && OnStack(from, hookFrom2);
}

static void UpdateDetour(void* manager, float dt)
{
    uintptr_t from = (uintptr_t)__builtin_return_address(0);
    tm_tick_hub* h = hub;
    tm_tick_client* c = hookClient;
    if (h && c && h->owner == c)
    {
        hookCalls++;
        if (ThisFrame(from)) { hookRuns++; h->run(c->mod, dt, (void*)h); }
        if (!hookTold && hookCalls >= 600)
        {
            hookTold = 1;
            hookHf->log(c->mod, "game-thread tick: the own hook runs the callbacks once per frame (%u of %u calls)%s", hookRuns, hookCalls,
                        hookRuns ? "" : ": none ran (neither of the game's calls was found). Please send this log");
        }
    }
    hookOriginal(manager, dt);
}

/* 1 hooked (now or before), 0 not yet (the code is not decoded yet: try again), -1 never */
static int HookUpdate(const HfApi* hf, tm_tick_client* c)
{
    uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll");
    if (!game || !hub) return -1;
    if (hub->owner) return 1;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof hf->code_matches || !hf->code_matches) return -1;
    if (!hf->code_matches(game + TM_TICK_UPDATE_RVA, TM_TICK_UPDATE_PIN)) return 0;
    hookClient = c;
    hookHf = hf;
    hookFrom = CallReturn(game, TM_TICK_CALL_RVA);
    hookFrom2 = CallReturn(game, TM_TICK_CALL2_RVA);
    if (hf->hook(c->mod, game + TM_TICK_UPDATE_RVA, (void*)UpdateDetour, (void**)&hookOriginal) != 0 || !hookOriginal)
    {
        hookClient = NULL;
        hf->log(c->mod, "game-thread tick: game.dll+0x%X could not be hooked (modloader.log says why); the callbacks keep waiting", TM_TICK_UPDATE_RVA);
        return -1;
    }
    hub->owner = c;
    hookRole = 1;
    long long n = hub->query(TM_TICK_Q_CLIENTS);
    hf->log(c->mod, "game-thread tick: shared (owner, from its own hook on the game's per-frame update game.dll+0x%X: HellForge's "
                    "16 slots are taken; %lld callback(s); once per frame: %s)", TM_TICK_UPDATE_RVA, n,
            hookFrom || hookFrom2 ? "the game's calls known" : "the game's calls not found, every call runs them");
    return 1;
}

static DWORD WINAPI HookLater(LPVOID arg)
{
    tm_tick_client* c = (tm_tick_client*)arg;
    for (int i = 0; i < 180; i++) /* 90 s */
    {
        Sleep(500);
        if (hub && hub->owner) { InterlockedExchange(&hookState, 2); return 0; }
        int r = HookUpdate(hookHf, c);
        if (r != 0) { InterlockedExchange(&hookState, r > 0 ? 2 : 3); return 0; }
    }
    hookHf->log(c->mod, "game-thread tick: the game's per-frame update did not read as reviewed within 90 s; the callbacks keep waiting");
    InterlockedExchange(&hookState, 3);
    return 0;
}

/* 1 when the callbacks run from now on (hooked here, or another DLL already owns the slot) */
static int TryHook(const HfApi* hf, tm_tick_client* c)
{
    if (InterlockedCompareExchange(&hookState, 1, 0) != 0) return hookState == 2;
    hookHf = hf;
    int r = HookUpdate(hf, c);
    if (r > 0) { InterlockedExchange(&hookState, 2); return 1; }
    if (r < 0) { InterlockedExchange(&hookState, 3); return 0; }
    HANDLE t = CreateThread(NULL, 0, HookLater, c, 0, NULL);
    if (t) CloseHandle(t); else InterlockedExchange(&hookState, 3);
    hf->log(c->mod, "game-thread tick: HellForge's slots are taken; hooking the game's per-frame update as soon as its code reads as reviewed");
    return 0;
}
#endif

static int CanTick(const HfApi* hf)
{
    return hf && hf->version >= 6 && hf->size >= offsetof(HfApi, on_game_thread) + sizeof hf->on_game_thread &&
           hf->on_game_thread;
}

int tm_tick_join(const HfApi* hf, HfMod* mod, HfTickCallback fn, void* user, const char* name)
{
    if (!hf || !fn) return 0;
    if (!CanTick(hf)) { hf->log(mod, "game-thread tick: this HellForge has no on_game_thread"); return 0; }
    tm_tick_client* c = NULL;
    for (int i = 0; i < nMine; i++) if (mine[i].fn == fn && mine[i].user == user) c = &mine[i];
    int fresh = !c;
    if (!c)
    {
        if (nMine >= MAXMINE) return 0;
        c = &mine[nMine++];
        memset(c, 0, sizeof *c);
        c->size = sizeof *c, c->fn = fn, c->mod = mod, c->user = user, c->name = name ? name : "mod", c->index = -1;
    }
    c->flags &= ~(uint32_t)TM_TICK_CLIENT_OFF;
    if (c->index == -2) return 1; /* (on this DLL's own slot already) */
    tm_tick_hub* h = (tm_tick_hub*)tm_tick_hub_get();
    if (!h || h->add(c) < 0)
    {
        /* no shared hub (full, or unusable): this callback takes a slot of its own */
        if (!hf->on_game_thread(mod, OwnTick, c)) { hf->log(mod, "game-thread tick: the shared tick is full and HellForge refused a slot of its own"); return 0; }
        c->index = -2, ownSlot = 1;
        hf->log(mod, "game-thread tick: own HellForge slot (the shared tick is full)");
        return 1;
    }
    if (h->owner)
    {
        if (fresh || c->reserved) /* (reserved: this DLL's own note that the callback was waiting) */
        {
            if (Mine(h->owner)) hf->log(mod, "game-thread tick: shared (owner)");
            else hf->log(mod, "game-thread tick: shared (joined; %s holds the HellForge slot, %lld callbacks on it)",
                         h->owner->name ? h->owner->name : "another mod", h->query(TM_TICK_Q_CLIENTS));
        }
        c->reserved = 0;
        return 1;
    }
    if (hf->on_game_thread(mod, h->run, h))
    {
        h->owner = c;
        c->reserved = 0;
        long long waiting = h->query(TM_TICK_Q_CLIENTS) - 1;
        if (waiting > 0) hf->log(mod, "game-thread tick: shared (owner; %lld waiting callbacks start too)", waiting);
        else hf->log(mod, "game-thread tick: shared (owner)");
        return 1;
    }
#ifdef _WIN32
    if (TryHook(hf, c)) { c->reserved = 0; return 1; }
#endif
    c->reserved = 1;
    hf->log(mod, "game-thread tick: HellForge refused the shared slot (modloader.log says why); waiting: it starts as soon as "
                 "one of the author's other mods gets it");
    return 0;
}

int tm_tick_leave(HfTickCallback fn, void* user)
{
    for (int i = 0; i < nMine; i++)
        if (mine[i].fn == fn && mine[i].user == user) { mine[i].flags |= TM_TICK_CLIENT_OFF; return 1; }
    return 0;
}

const char* tm_tick_role(void)
{
    int inHub = 0;
    for (int i = 0; i < nMine; i++) inHub |= mine[i].index >= 0;
    if (!inHub) return ownSlot ? "own" : "";
    if (!hub || !hub->owner) return "waiting";
#ifdef _WIN32
    if (hookRole && hub->owner == hookClient) return "owner";
#endif
    return Mine(hub->owner) ? "owner" : "joined";
}
#endif
