/* Lua Crash Guard: the HellForge side. What it does and why: guard_core.h. */
#include "hellforge_mod.h"
#include "guard_core.h"
#include "guard_trace.h"

static const HfApi* hf;
static HfMod* self;
static void* veh;
static lua_State* main_state;
static LONG caught, missed;
static volatile LONG expect_end; /* set by a NOT CAUGHT line: the next frame says that the game went on */

static void write_line(const char* text) { hf->log(self, "%s", text); }

/* the first errors in full (the first five with their callers), then every hundredth */
static void write_down(const char* what, const char* why)
{
    LONG n = InterlockedIncrement(&caught);
    if (n <= 40 || n % 100 == 0) hf->log(self, "CAUGHT %ld: %s: %.600s", n, what, why);
    if (n <= 5) { CONTEXT here; RtlCaptureContext(&here); trace_write(&here); }
    if (n == 40) hf->log(self, "from here on only every hundredth is written down");
}

/* An error nothing will catch: its text and every caller are written down before the game ends. */
static LONG CALLBACK on_exception(EXCEPTION_POINTERS* e)
{
    lua_State* thrower;
    const char* where = "";
    if ((e->ExceptionRecord->ExceptionCode & 0xffffff00u) != 0xe24c4a00u) return EXCEPTION_CONTINUE_SEARCH;
    thrower = (lua_State*)trace_thrower(e->ContextRecord);
    if (thrower ? will_catch((const char*)thrower) : trace_caught(e->ContextRecord)) return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedIncrement(&missed) > 5) return EXCEPTION_CONTINUE_SEARCH;
    if (thrower && main_state) where = in_use(thrower) == in_use(main_state) ? " (the game's Lua)" : " (a mod's own Lua)";
    hf->log(self, "NOT CAUGHT, the game should end here: code %08lx, thread %lu%s: %.600s", e->ExceptionRecord->ExceptionCode, GetCurrentThreadId(),
            where, thrower && lua.type(thrower, -1) == T_STRING ? lua.tolstring(thrower, -1, NULL) : "(no text)");
    InterlockedExchange(&expect_end, 1);
    trace_write(e->ContextRecord);
    return EXCEPTION_CONTINUE_SEARCH;
}

static int hook_gc(lua_State* L, int what, int data)
{
    if (!main_state) { main_state = L; hf->log(self, "the game's Lua runs, the guard is on"); }
    if (expect_end && L == main_state && InterlockedExchange(&expect_end, 0))
        hf->log(self, "the game went on after NOT CAUGHT: something did catch that error, it was no crash");
    return guard_gc(L, what, data);
}

typedef struct Fn { const char* name; void** slot; void* detour; const char* bytes; } Fn;
#define WRAP(n, bytes) { "lua_" #n, (void**)&lua.n, (void*)guard_##n, bytes }
#define USE(n) { "lua_" #n, (void**)&lua.n, NULL, NULL }
static Fn functions[] = {
    { "lua_gc", (void**)&lua.gc, (void*)hook_gc, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 8B 59 08" },
    WRAP(getfield, "48 89 5C 24 10 57 48 83 EC 20 4D 8B D0 48 8B D9 E8"),
    WRAP(setfield, "48 89 5C 24 08 57 48 83 EC 20 4D 8B D0 48 8B D9 E8"),
    WRAP(pushstring, "48 89 5C 24 08 57 48 83 EC 20 48 8B FA 48 8B D9 48 85"),
    WRAP(pushlstring, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 44 8B 49"),
    WRAP(pushcclosure, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B D9"),
    WRAP(createtable, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 44 8B 49"),
    WRAP(newuserdata, "48 89 5C 24 08 57 48 83 EC 20 44 8B 41 08 48 8B FA 48"),
    WRAP(next, "48 89 5C 24 08 57 48 83 EC 20 48 8B D9 E8"),
    WRAP(gettable, "40 53 48 83 EC 20 48 8B D9 E8"),
    WRAP(settable, "40 53 48 83 EC 20 48 8B D9 E8"),
    WRAP(rawset, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 48 8B D9 E8"),
    WRAP(tolstring, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B F8 8B DA"),
    WRAP(pushfstring, "48 89 54 24 10 4C 89 44 24 18 4C 89 4C 24 20 53 48 83 EC 20"),
    { "luaL_loadstring", (void**)&lua.loadstring, (void*)guard_loadstring, "48 83 EC 38 49 83 C8 FF 0F 1F 84 00 00 00 00 00 49 FF C0" },
    { "luaL_loadbuffer", (void**)&lua.loadbuffer, (void*)guard_loadbuffer, "48 83 EC 38 48 C7 44 24 20 00 00 00 00 E8" },
    USE(cpcall), USE(pcall), USE(settop), USE(type), USE(getmetatable), USE(pushvalue), USE(insert),
    USE(pushvfstring), USE(pushnil), USE(touserdata),
    USE(rawget), USE(isnumber), USE(tonumber), USE(pushnumber), USE(gettop), USE(topointer),
};
enum { COUNT = sizeof functions / sizeof functions[0] };

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    HMODULE dll = GetModuleHandleA("lua51.dll");
    int i, wrapped = 0, wanted = 0;
    hf = api;
    self = mod;
    guard_note = write_down;
    if (!dll) { hf->log(mod, "lua51.dll is not loaded: nothing to guard"); return 0; }
    /* everything is checked before anything is hooked: a lua51.dll other than the tested one is left alone */
    for (i = 0; i < COUNT; i++) {
        uintptr_t at = (uintptr_t)GetProcAddress(dll, functions[i].name);
        if (!at || (functions[i].bytes && !hf->code_matches(at, functions[i].bytes))) {
            hf->log(mod, "%s is not the one this was made for: the guard stays off", functions[i].name);
            return 0;
        }
        *functions[i].slot = (void*)at;
    }
    trace_lua = dll;
    trace_line = write_line;
    veh = AddVectoredExceptionHandler(0, on_exception);
    for (i = 0; i < COUNT; i++) {
        if (!functions[i].detour) continue;
        wanted++;
        if (hf->hook_ex(mod, (uintptr_t)*functions[i].slot, functions[i].detour, functions[i].slot, -100) == 0) wrapped++;
        else hf->log(mod, "%s could not be wrapped", functions[i].name);
    }
    hf->log(mod, "wrapped %d of %d Lua functions", wrapped, wanted);
    return 0;
}

HF_MOD_EXPORT int hellforge_mod_unload(const HfApi* api, HfMod* mod, uint32_t reason)
{
    (void)api; (void)mod; (void)reason;
    if (veh) RemoveVectoredExceptionHandler(veh);
    veh = NULL;
    return 0;
}
