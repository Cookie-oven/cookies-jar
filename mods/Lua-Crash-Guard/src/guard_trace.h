/* Lua Crash Guard, the recorder (no HellForge in here: the test bench runs the same code).
 *
 * LuaJIT on 64-bit Windows throws every Lua error as a Windows exception, also the thousands a pcall catches. So the
 * recorder walks the stack the way Windows is about to: a frame of lua51.dll that has a handler catches the error.
 * Without one the game ends with 0xe24c4a02, and every caller is written down with its module. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static HMODULE trace_lua;
static void (*trace_line)(const char* text);

static int trace_step(CONTEXT* c, int* catcher)
{
    DWORD64 base = 0, frame = 0, before = c->Rsp;
    void* data = NULL;
    ULONG_PTR low, high;
    RUNTIME_FUNCTION* f = RtlLookupFunctionEntry(c->Rip, &base, NULL);
    *catcher = 0;
    GetCurrentThreadStackLimits(&low, &high);
    if (c->Rsp < low || c->Rsp + 8 > high) return 0;
    if (!f) { c->Rip = *(DWORD64*)c->Rsp; c->Rsp += 8; return c->Rip != 0; }
    if (RtlVirtualUnwind(UNW_FLAG_EHANDLER, base, c->Rip, f, c, &data, &frame, NULL) && (HMODULE)base == trace_lua) *catcher = 1;
    return c->Rip != 0 && c->Rsp > before && c->Rsp <= high;
}

/* 1: a Lua catcher is on the stack, the error is an ordinary one */
static int trace_caught(const CONTEXT* at)
{
    CONTEXT c = *at;
    int i, catcher;
    for (i = 0; i < 200; i++) {
        int more = trace_step(&c, &catcher);
        if (catcher) return 1;
        if (!more) return 0;
    }
    return 0;
}

/* The lua_State an error was thrown in: LuaJIT's throw function (lua51.dll+0x26450) holds it in rbx when it raises the
 * exception. A mod can have a Lua of its own beside the game's, so the game's state says nothing about such an error.
 * NULL when this lua51.dll has other code there. */
static void* trace_thrower(const CONTEXT* at)
{
    static const unsigned char code[] = { 0x48, 0x8B, 0xD9, 0x41, 0x8D, 0x51, 0x01, 0x41, 0x8B, 0xCA, 0x45, 0x33, 0xC0, 0xFF, 0x15 };
    CONTEXT c = *at;
    int i, catcher;
    if (memcmp((const char*)trace_lua + 0x2647B, code, sizeof code) != 0) return NULL;
    for (i = 0; i < 4; i++) {
        if (c.Rip == (DWORD64)trace_lua + 0x2648E) return (void*)c.Rbx;
        if (!trace_step(&c, &catcher)) break;
    }
    return NULL;
}

/* 1: this state has a pcall (or cpcall, or a coroutine's resume) that will catch its error. The same walk over its call
 * frames as LuaJIT's own search (lua51.dll+0x25d20 has the layout): a plain lua_call on the way does not catch. */
static int will_catch(const char* L)
{
    const char* stack = (const char*)(ULONG_PTR)*(const DWORD*)(L + 0x24);
    const char* frame = *(const char* const*)(L + 0x10) - 8;
    const char* cf = *(const char* const*)(L + 0x30);
    while (cf) {
        const char* raw = (const char*)((ULONG_PTR)cf & ~(ULONG_PTR)3);
        int results = *(const int*)(raw + 0x58);
        DWORD link;
        if (results < 0 && frame < stack - (LONG_PTR)results) return 1; /* lua_cpcall */
        if (frame <= stack) return 0;
        link = *(const DWORD*)(frame + 4);
        switch (link & 7) {
        case 0: case 4: frame -= 8 * (1 + (LONG_PTR)((const unsigned char*)(ULONG_PTR)link)[-3]); continue; /* a Lua function */
        case 1: cf = *(const char* const*)(raw + 0x68); break;                                             /* lua_call */
        case 2: if (*(const DWORD*)(frame - 8) == 1) cf = *(const char* const*)(raw + 0x68); break;
        case 3: break;
        default: return 1;                                                                                 /* a pcall or a resume */
        }
        frame -= link & ~7u;
    }
    return 0;
}

static void trace_write(const CONTEXT* at)
{
    CONTEXT c = *at;
    int i, catcher, more = 1;
    for (i = 0; i < 48 && more; i++) {
        HMODULE m = NULL;
        char path[MAX_PATH] = "", line[MAX_PATH + 64];
        const char* name;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (const char*)c.Rip, &m) && m)
            GetModuleFileNameA(m, path, MAX_PATH);
        name = strrchr(path, '\\');
        if (m) snprintf(line, sizeof line, "  %2d %s+0x%llx", i, name ? name + 1 : path, (unsigned long long)(c.Rip - (DWORD64)m));
        else snprintf(line, sizeof line, "  %2d (no module) 0x%llx", i, (unsigned long long)c.Rip);
        trace_line(line);
        more = trace_step(&c, &catcher);
    }
}
