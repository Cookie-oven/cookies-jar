/* The process side of the runtime: one state shared by every mod DLL built with it, the shared globals (_G), the
 * frame driver that runs the original's `update` hook chain, and the few things the original took from Lua itself
 * (metatable markers, function __index, function arity, named upvalues).
 *
 * SHARING. HD2 Transmog and DiverKit were Lua addons in one Lua state: they found each other through _G and handed each
 * other tables and closures. As HellForge DLLs each has its own copy of this runtime's code, but they must share its
 * data for those values to cross: the first DLL to attach creates the state (allocator, collector, error and coroutine
 * bookkeeping, globals) in memory of its own and publishes its address in a process environment variable named after
 * the runtime's ABI; a later DLL with the same ABI adopts it. Both run on the game thread only, so no locking is needed.
 * A DLL with a different ABI (an older or newer runtime) gets a state of its own: it then works alone, as each mod did
 * when the other was not installed. HellForge never unloads a mod that stayed loaded, so code and data of every DLL
 * remain valid for the session. Each DLL registers its writable data as collector roots. */
#include "tm_modopts.h"
#include "tm_internal.h"
#include "tm_mod.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

#define TMI_MAGIC 0x32544d5254324448ull /* "HD2TRMT2" */

tmi_state* tmi_S;
static int sharedFromOther;

/* ---- process heap (bookkeeping shared by every DLL: any of them may grow or free it) -------------------------------- */
void* tmi_sys_calloc(size_t n, size_t size)
{
#ifdef _WIN32
    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * size);
#else
    return calloc(n, size);
#endif
}
void* tmi_sys_realloc(void* p, size_t size)
{
#ifdef _WIN32
    if (!p) return HeapAlloc(GetProcessHeap(), 0, size);
    return HeapReAlloc(GetProcessHeap(), 0, p, size);
#else
    return realloc(p, size);
#endif
}
void tmi_sys_free(void* p)
{
#ifdef _WIN32
    if (p) HeapFree(GetProcessHeap(), 0, p);
#else
    free(p);
#endif
}

/* ---- attaching ------------------------------------------------------------------------------------------------------ */
static const char kEnvName[] = "HD2_TM_RUNTIME_" TMI_ABI;

static unsigned ProcessId(void)
{
#ifdef _WIN32
    return (unsigned)GetCurrentProcessId();
#else
    return (unsigned)getpid();
#endif
}

static int ReadEnv(char* out, size_t cap)
{
#ifdef _WIN32
    DWORD n = GetEnvironmentVariableA(kEnvName, out, (DWORD)cap);
    return n > 0 && n < cap;
#else
    const char* v = getenv(kEnvName);
    if (!v || strlen(v) >= cap) return 0;
    strcpy(out, v);
    return 1;
#endif
}

static void WriteEnv(const char* value)
{
#ifdef _WIN32
    SetEnvironmentVariableA(kEnvName, value);
#else
    setenv(kEnvName, value, 1);
#endif
}

static int Plausible(tmi_state* s)
{
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery(s, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT || !(mbi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)))
        return 0;
    if ((uintptr_t)mbi.BaseAddress + mbi.RegionSize < (uintptr_t)s + sizeof *s) return 0;
#endif
    return s->magic == TMI_MAGIC && !strcmp(s->abi, TMI_ABI) && s->size == sizeof *s && s->pid == ProcessId();
}

static tmi_state* Adopt(void)
{
    char v[96];
    if (!ReadEnv(v, sizeof v)) return NULL;
    unsigned pid = 0, size = 0;
    unsigned long long at = 0;
    if (sscanf(v, "%u:%llx:%u", &pid, &at, &size) != 3) return NULL;
    if (pid != ProcessId() || size != sizeof(tmi_state) || !at) return NULL;
    tmi_state* s = (tmi_state*)(uintptr_t)at;
    return Plausible(s) ? s : NULL;
}

static int Max(int a, int b) { return a > b ? a : b; }

static int BaseUpdate(tv env, int argc, const tv* argv, tv* rets);

void tmi_attach(void)
{
    if (tmi_S) return;
    tmi_state* s = Adopt();
    if (s) sharedFromOther = 1;
    else
    {
#ifdef _WIN32
        s = (tmi_state*)VirtualAlloc(NULL, sizeof *s, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
#else
        s = (tmi_state*)mmap(NULL, sizeof *s, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (s == MAP_FAILED) s = NULL;
#endif
        if (!s) abort();
        memset(s, 0, sizeof *s);
        s->magic = TMI_MAGIC;
        snprintf(s->abi, sizeof s->abi, "%s", TMI_ABI);
        s->size = sizeof *s;
        s->pid = ProcessId();
        s->heapLo = UINTPTR_MAX;
        s->driver = -1;
        char v[96];
        snprintf(v, sizeof v, "%u:%llx:%u", s->pid, (unsigned long long)(uintptr_t)s, (unsigned)sizeof *s);
        WriteEnv(v);
    }
    tmi_S = s;
    uintptr_t image = tmi_this_image();
    int known = 0;
    for (int i = 0; i < s->nImages; i++) known |= s->images[i] == image;
    if (!known && s->nImages < TMI_MAXIMAGES) s->images[s->nImages++] = image;
    if (s->globals.t != TV_TAB)
    {
        s->globals = tm_tab();
        s->base_update = tm_fn(BaseUpdate, NIL);
        tm_sets(s->globals, "update", s->base_update);
    }
    (void)Max;
}

int tm_rt_attach(const char* name)
{
    tmi_attach();
    tmi_state* s = tmi_S;
    for (int i = 0; i < s->nMods; i++)
        if (!strcmp(s->modNames[i], name)) return i;
    if (s->nMods >= TMI_MAXMODS) return -1;
    snprintf(s->modNames[s->nMods], sizeof s->modNames[0], "%s", name);
    return s->nMods++;
}

int tm_rt_shared(void) { return sharedFromOther; }

tv tm_G(void)
{
    if (!tmi_S) tmi_attach();
    return tmi_S->globals;
}

int tm_rt_mods(char names[][48], int max)
{
    if (!tmi_S) return 0;
    int n = tmi_S->nMods < max ? tmi_S->nMods : max;
    for (int i = 0; i < n; i++) memcpy(names[i], tmi_S->modNames[i], 48);
    return n;
}

/* ---- the frame driver ----------------------------------------------------------------------------------------------- */
/* The bottom of the update chain: the game's own update. It suspends the updater until the next frame. */
static int BaseUpdate(tv env, int argc, const tv* argv, tv* rets)
{
    (void)env, (void)argc, (void)argv, (void)rets;
    tmi_S->reachedBase = 1;
    if (tm_co_running()) tm_yield();
    return 0;
}

static int UpdaterBody(tv env, int argc, const tv* argv, tv* rets)
{
    (void)env, (void)argc, (void)argv, (void)rets;
    for (;;)
    {
        tmi_S->reachedBase = 0;
        tv f = tm_gets(tmi_S->globals, "update");
        if (f.t == TV_FN)
        {
            tv r[TM_MAXRET];
            int n;
            if (!tm_pcall(f, 1, A(N(tmi_S->dt)), r, &n))
                tm_log("update hook error: %s", tm_isstr(r[0]) ? tm_cstr(r[0]) : tm_typename(r[0]));
        }
        /* a hook that failed before reaching the game's update: still one call per frame */
        if (!tmi_S->reachedBase) tm_yield();
    }
    return 0;
}

void tm_rt_frame(int slot, double dt)
{
    if (!tmi_S) tmi_attach();
    tmi_state* s = tmi_S;
    if (slot < 0 || slot >= TMI_MAXMODS) return;
    int run = 0;
    if (s->driver < 0 || s->driver >= s->nMods) s->driver = slot;
    if (s->driver == slot) run = 1;
    else if (s->seen[slot] == s->runs)
    {
        /* the driving mod did not run since this mod's last frame: its callback stopped; take over */
        if (++s->stale[slot] >= 3) { s->driver = slot; run = 1; }
    }
    else s->stale[slot] = 0, s->seen[slot] = s->runs;
    if (!run) return;
    s->runs++;
    s->seen[slot] = s->runs;
    s->stale[slot] = 0;
    tm_gc_step();
    tm_modopts_poll(); /* Mod Options Menu over Vanilla Plus Native's MODS tab, once it is there */
    s->dt = dt;
    if (s->updater.t != TV_CO || !strcmp(tm_co_status(s->updater), "dead")) s->updater = tm_co_new(tm_fn(UpdaterBody, NIL));
    tv r[TM_MAXRET];
    int n;
    if (!tm_co_resume(s->updater, 0, NULL, r, &n))
        tm_log("update chain stopped: %s", tm_isstr(r[0]) ? tm_cstr(r[0]) : tm_typename(r[0]));
}

/* ---- tables: flags and __index ---------------------------------------------------------------------------------------- */
static tm_tabobj* TabOf(tv t, const char* what)
{
    if (t.t != TV_TAB) tm_error("bad argument to %s (table expected, got %s)", what, tm_typename(t));
    return t.tab;
}
void tm_tab_setflags(tv t, uint32_t f) { TabOf(t, "setmetatable")->flags |= f; }
void tm_tab_clearflags(tv t, uint32_t f) { TabOf(t, "setmetatable")->flags &= ~f; }
uint32_t tm_tab_flags(tv t) { return t.t == TV_TAB ? t.tab->flags : 0; }
int tm_tab_hasmeta(tv t) { return t.t == TV_TAB && ((t.tab->flags & TM_TF_ARRAY) || t.tab->index_fn.t == TV_FN); }
void tm_tab_setindex(tv t, tv fn)
{
    if (fn.t != TV_NIL && fn.t != TV_FN) tm_error("__index must be a function here");
    TabOf(t, "setmetatable")->index_fn = fn;
}
tv tm_tab_getindex(tv t) { return t.t == TV_TAB ? t.tab->index_fn : NIL; }

/* ---- functions: declared arity -------------------------------------------------------------------------------------- */
tv tm_fn_arity(tv fn, int params, int vararg)
{
    if (fn.t != TV_FN) tm_error("tm_fn_arity: function expected");
    fn.fn->params = params + 1;
    fn.fn->vararg = vararg ? 1 : 0;
    return fn;
}
int tm_fn_info(tv fn, int* params, int* vararg)
{
    if (fn.t != TV_FN || fn.fn->params == 0) return 0;
    if (params) *params = fn.fn->params - 1;
    if (vararg) *vararg = fn.fn->vararg;
    return 1;
}
int tm_fn_same_code(tv a, tv b) { return a.t == TV_FN && b.t == TV_FN && a.fn->f == b.fn->f; }

/* ---- named upvalues ------------------------------------------------------------------------------------------------- */
tv tm_uvenv(tv cells, const char* names)
{
    if (cells.t != TV_TAB) tm_error("tm_uvenv: cells table expected");
    tv env = tm_tab();
    tm_tab_setflags(env, TM_TF_UVENV);
    int i = 0;
    for (const char* p = names; p && *p;)
    {
        const char* e = strchr(p, ',');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        while (n && *p == ' ') p++, n--;
        if (n) tm_seti(env, ++i, SL(p, n));
        if (!e) break;
        p = e + 1;
    }
    tm_sets(env, "cells", cells);
    return env;
}
tv tm_uvfn(tm_cfunction f, tv cells, const char* names) { return tm_fn(f, tm_uvenv(cells, names)); }
tv tm_uv_cells(tv env)
{
    if (!(tm_tab_flags(env) & TM_TF_UVENV)) tm_error("not an upvalue environment");
    return tm_gets(env, "cells");
}
tv tm_uv(tv env, const char* name) { return tm_gets(tm_uv_cells(env), name); }
void tm_uv_set(tv env, const char* name, tv v) { tm_sets(tm_uv_cells(env), name, v); }

static int UvAt(tv fn, int i, tv* env, tv* name)
{
    if (fn.t != TV_FN || i < 1) return 0;
    tv e = fn.fn->env;
    if (!(tm_tab_flags(e) & TM_TF_UVENV)) return 0;
    tv n = tm_geti(e, i);
    if (n.t != TV_STR) return 0;
    *env = e, *name = n;
    return 1;
}
int tm_getupvalue(tv fn, int i, tv* name, tv* value)
{
    tv env, n;
    if (!UvAt(fn, i, &env, &n)) return 0;
    if (name) *name = n;
    if (value) *value = tm_get(tm_gets(env, "cells"), n);
    return 1;
}
tv tm_setupvalue(tv fn, int i, tv value)
{
    tv env, n;
    if (!UvAt(fn, i, &env, &n)) return NIL;
    tm_set(tm_gets(env, "cells"), n, value);
    return n;
}
int tm_upvalue_same(tv f1, int i1, tv f2, int i2)
{
    tv e1, n1, e2, n2;
    if (!UvAt(f1, i1, &e1, &n1) || !UvAt(f2, i2, &e2, &n2)) return 0;
    return tm_eq(tm_gets(e1, "cells"), tm_gets(e2, "cells")) && tm_eq(n1, n2);
}

/* ---- small function values (tm_mod.h) -------------------------------------------------------------------------------- */
static int ExportThunk(tv env, int argc, const tv* argv, tv* rets)
{
    tm_export f = *(tm_export*)tm_rawp(env);
    return f(argc, argv, rets);
}
tv tm_export_fn(tm_export f)
{
    tm_export* box = (tm_export*)tm_raw_new(sizeof(tm_export));
    *box = f;
    return tm_fn(ExportThunk, tm_rawv(box));
}
static int Noop(tv env, int argc, const tv* argv, tv* rets) { (void)env, (void)argc, (void)argv, (void)rets; return 0; }
tv tm_noop_fn(void) { return tm_fn(Noop, NIL); }
