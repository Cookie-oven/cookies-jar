/* Lua Crash Guard, the part that does not know HellForge (the test bench runs the same code).
 *
 * The game's engine calls some Lua functions outside any lua_pcall: its clean-up step every frame, and the look-ups it
 * makes when a world or level starts. An error there finds nobody to catch it and ends the game: 0xe24c4a02. Two ways:
 *   - this LuaJIT (2.1.0-alpha) throws the error of a failed __gc function into whatever runs the clean-up;
 *   - lua_getfield / lua_setfield on something that is no table (a global a loader replaced);
 *   - lua_next: the engine reads the table a flow callback gives back (helldivers2.exe+0x2d4d50) by asking for each key's
 *     text. That turns a number key into text inside the walk, and the next step cannot find it: "invalid key to 'next'".
 *     The wrapper puts the number back, so the walk goes on to the end;
 *   - lua_next on a text: after a script error the engine caught, it reads the error as a table (c0000005, not 0xe24c4a02);
 *   - lua_gettable / lua_settable the same way, and lua_rawset with an empty key ("table index is nil").
 * Loading a script and turning a number into text run the clean-up too, so they are wrapped for that reason alone.
 * Each wrapper below only acts when nothing would catch an error (the thread's cframe is empty). Then the clean-up runs
 * inside lua_cpcall and the look-up or walk inside lua_pcall: an error is written down and the game goes on. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

typedef struct lua_State lua_State;
typedef int (*lua_CFunction)(lua_State*);
enum { GLOBALS = -10002, T_TABLE = 5, T_STRING = 4, T_NUMBER = 3, GCSTEP = 5 };

typedef struct Lua {
    int (*gc)(lua_State*, int, int);
    void (*getfield)(lua_State*, int, const char*);
    void (*setfield)(lua_State*, int, const char*);
    void (*pushstring)(lua_State*, const char*);
    void (*pushlstring)(lua_State*, const char*, size_t);
    void (*pushcclosure)(lua_State*, lua_CFunction, int);
    void (*createtable)(lua_State*, int, int);
    void* (*newuserdata)(lua_State*, size_t);
    int (*next)(lua_State*, int);
    void (*gettable)(lua_State*, int);
    void (*settable)(lua_State*, int);
    void (*rawset)(lua_State*, int);
    const char* (*tolstring)(lua_State*, int, size_t*);
    const char* (*pushfstring)(lua_State*, const char*, ...);
    int (*loadstring)(lua_State*, const char*);
    int (*loadbuffer)(lua_State*, const char*, size_t, const char*);
    /* called only, never wrapped */
    int (*cpcall)(lua_State*, lua_CFunction, void*);
    int (*pcall)(lua_State*, int, int, int);
    void (*settop)(lua_State*, int);
    int (*type)(lua_State*, int);
    int (*getmetatable)(lua_State*, int);
    void (*pushvalue)(lua_State*, int);
    void (*insert)(lua_State*, int);
    const char* (*pushvfstring)(lua_State*, const char*, va_list);
    void (*pushnil)(lua_State*);
    const void* (*touserdata)(lua_State*, int);
    void (*rawget)(lua_State*, int);
    int (*isnumber)(lua_State*, int);
    double (*tonumber)(lua_State*, int);
    void (*pushnumber)(lua_State*, double);
    int (*gettop)(lua_State*);
    const void* (*topointer)(lua_State*, int);
} Lua;

static Lua lua;                                            /* for a wrapped function: the original */
static void (*guard_note)(const char* what, const char* why); /* writes one caught error down */

/* lua_State of this lua51.dll (checked by the caller against the DLL's own bytes) */
static int unprotected(lua_State* L) { return *(void**)((char*)L + 0x30) == NULL; }
static uint32_t* in_use(lua_State* L) { return (uint32_t*)((char*)(uintptr_t)*(uint32_t*)((char*)L + 8) + 0x20); }
static uint32_t* clean_up_limit(lua_State* L) { return in_use(L) + 1; } /* the clean-up is due from here on */
static int clean_up_due(lua_State* L) { return *in_use(L) >= *clean_up_limit(L); }

static void note(lua_State* L, const char* what)
{
    const char* why = lua.type(L, -1) == T_STRING ? lua.tolstring(L, -1, NULL) : NULL;
    guard_note(what, why ? why : "(the error has no text)");
}

/* ---- the clean-up ------------------------------------------------------------------------------------------------ */
typedef struct Gc { int what, data, result; } Gc;
static int gc_inside(lua_State* L)
{
    Gc* a = (Gc*)lua.touserdata(L, 1);
    a->result = lua.gc(L, a->what, a->data);
    return 0;
}
static int gc_safely(lua_State* L, int what, int data)
{
    Gc a = { what, data, 0 };
    if (lua.cpcall(L, gc_inside, &a) != 0) {
        note(L, "a clean-up function (__gc) failed");
        lua.settop(L, -2);
    }
    return a.result;
}
static int guard_gc(lua_State* L, int what, int data)
{
    if ((what == 2 || what == GCSTEP) && unprotected(L)) return gc_safely(L, what, data);
    return lua.gc(L, what, data);
}
/* the functions that make something new run the clean-up first when it is due: run it safely before them */
static void before_new(lua_State* L)
{
    int i;
    if (!unprotected(L)) return;
    for (i = 0; i < 64 && clean_up_due(L); i++) gc_safely(L, GCSTEP, 0);
    /* each broken __gc ends its step early, so a long row of them is still due: the rest waits for the next call */
    if (clean_up_due(L)) *clean_up_limit(L) = *in_use(L) + 1024;
}
static void guard_pushstring(lua_State* L, const char* s) { before_new(L); lua.pushstring(L, s); }
static void guard_pushlstring(lua_State* L, const char* s, size_t n) { before_new(L); lua.pushlstring(L, s, n); }
static void guard_pushcclosure(lua_State* L, lua_CFunction f, int n) { before_new(L); lua.pushcclosure(L, f, n); }
static void guard_createtable(lua_State* L, int a, int h) { before_new(L); lua.createtable(L, a, h); }
static void* guard_newuserdata(lua_State* L, size_t n) { before_new(L); return lua.newuserdata(L, n); }
static const char* guard_tolstring(lua_State* L, int at, size_t* n)
{
    if (unprotected(L) && lua.type(L, at) == T_NUMBER) before_new(L); /* only a number is made into a new text */
    return lua.tolstring(L, at, n);
}
static const char* guard_pushfstring(lua_State* L, const char* format, ...)
{
    const char* text;
    va_list list;
    before_new(L);
    va_start(list, format);
    text = lua.pushvfstring(L, format, list);
    va_end(list);
    return text;
}
/* Loading a script runs the clean-up after it, when the script is on the stack already. So the clean-up is put off until
 * the load is over (its limit is set out of reach, as lua_gc's "stop" does), and the next call that makes something runs it. */
static uint32_t put_off(lua_State* L)
{
    uint32_t before = *clean_up_limit(L);
    *clean_up_limit(L) = 0x7fffff00u; /* LJ_MAX_MEM */
    return before;
}
static int guard_loadstring(lua_State* L, const char* script)
{
    uint32_t limit;
    int result;
    if (!unprotected(L)) return lua.loadstring(L, script);
    limit = put_off(L);
    result = lua.loadstring(L, script);
    *clean_up_limit(L) = limit;
    return result;
}
static int guard_loadbuffer(lua_State* L, const char* script, size_t size, const char* name)
{
    uint32_t limit;
    int result;
    if (!unprotected(L)) return lua.loadbuffer(L, script, size, name);
    limit = put_off(L);
    result = lua.loadbuffer(L, script, size, name);
    *clean_up_limit(L) = limit;
    return result;
}

/* ---- the look-ups ------------------------------------------------------------------------------------------------ */
static int plain_table(lua_State* L, int at)
{
    if (lua.type(L, at) != T_TABLE) return 0;
    if (!lua.getmetatable(L, at)) return 1;
    lua.settop(L, -2);
    return 0;
}
static int get_inside(lua_State* L) { lua.gettable(L, 1); return 1; }
static int set_inside(lua_State* L) { lua.settable(L, 1); return 0; }

static void guard_getfield(lua_State* L, int at, const char* name)
{
    if (!unprotected(L) || plain_table(L, at)) { lua.getfield(L, at, name); return; }
    lua.pushvalue(L, at);
    before_new(L);
    lua.pushcclosure(L, get_inside, 0);
    lua.insert(L, -2);
    lua.pushstring(L, name);
    if (lua.pcall(L, 2, 1, 0) != 0) {
        char what[160];
        int n = 0;
        const char* p;
        for (p = "the engine looked up "; *p; p++) what[n++] = *p;
        for (p = name ? name : "?"; *p && n < 150; p++) what[n++] = *p;
        what[n] = 0;
        note(L, what);
        lua.settop(L, -2);
        lua.pushnil(L); /* what a missing name gives; the engine asks for that itself */
    }
}
static void guard_setfield(lua_State* L, int at, const char* name)
{
    if (!unprotected(L) || plain_table(L, at)) { lua.setfield(L, at, name); return; }
    /* ... value  ->  ... value | set_inside table name value */
    lua.pushvalue(L, at);
    before_new(L);
    lua.pushcclosure(L, set_inside, 0);
    lua.insert(L, -2);
    lua.pushstring(L, name);
    lua.pushvalue(L, -4);
    if (lua.pcall(L, 3, 0, 0) != 0) {
        note(L, "the engine set a value");
        lua.settop(L, -2);
    }
    lua.settop(L, -2); /* the value, as lua_setfield takes it */
}

/* the same with the key on the stack */
static void guard_gettable(lua_State* L, int at)
{
    if (!unprotected(L) || plain_table(L, at)) { lua.gettable(L, at); return; }
    /* ... key  ->  ... get_inside table key */
    lua.pushvalue(L, at);
    before_new(L);
    lua.pushcclosure(L, get_inside, 0);
    lua.insert(L, -3);
    lua.insert(L, -2);
    if (lua.pcall(L, 2, 1, 0) != 0) {
        note(L, "the engine looked something up");
        lua.settop(L, -2);
        lua.pushnil(L);
    }
}
/* 1: a table takes this value as a key; an empty one or "not a number" is an error in Lua */
static int good_key(lua_State* L, int at)
{
    int type = lua.type(L, at);
    double n;
    if (type != T_NUMBER) return type != 0;
    n = lua.tonumber(L, at);
    return n == n;
}
static void guard_settable(lua_State* L, int at)
{
    if (!unprotected(L) || (plain_table(L, at) && good_key(L, -2))) { lua.settable(L, at); return; }
    /* ... key value  ->  ... set_inside table key value */
    lua.pushvalue(L, at);
    before_new(L);
    lua.pushcclosure(L, set_inside, 0);
    lua.insert(L, -4);
    lua.insert(L, -3);
    if (lua.pcall(L, 3, 0, 0) != 0) {
        note(L, "the engine set a value");
        lua.settop(L, -2);
    }
}
static void guard_rawset(lua_State* L, int at)
{
    if (!unprotected(L) || (good_key(L, -2) && lua.type(L, at) == T_TABLE)) { lua.rawset(L, at); return; }
    guard_note("the engine set a value under an empty key or in something that is no table", "it is left out");
    lua.settop(L, -3);
}

/* ---- walking a table --------------------------------------------------------------------------------------------- */
static int next_inside(lua_State* L) { return lua.next(L, 1) ? 2 : 0; }

/* 1: the table at `at` has an entry under the key on top of the stack, or under `number` instead when `as_number` is set */
static int has_key(lua_State* L, int at, int as_number, double number)
{
    int found;
    lua.pushvalue(L, at);
    if (as_number) lua.pushnumber(L, number);
    else lua.pushvalue(L, -2);
    lua.rawget(L, -2);
    found = lua.type(L, -1) != 0;
    lua.settop(L, -3);
    return found;
}
/* The last number key a walk gave out: the exact number, which its text may have lost (0.1 + 0.2 has 17 digits, the text 14),
 * and the only way to tell the number 1 from the text "1" in a table that holds both. */
static struct { lua_State* L; const void* table; double number; } last_key;

/* one step of the game's own walk, and the number key it gave, if it is one */
static int step(lua_State* L, int at)
{
    const void* table = lua.topointer(L, at);
    int more = lua.next(L, at);
    last_key.L = NULL;
    if (more && lua.type(L, -2) == T_NUMBER) {
        last_key.L = L;
        last_key.table = table;
        last_key.number = lua.tonumber(L, -2);
    }
    return more;
}
/* 1: the text on top of the stack is what became of the last number key of this walk */
static int was_number(lua_State* L, int at)
{
    const char *now, *then;
    int same;
    if (last_key.L != L || last_key.table != lua.topointer(L, at)) return 0;
    before_new(L); /* making a text of it may run the clean-up */
    lua.pushnumber(L, last_key.number);
    then = lua.tolstring(L, -1, NULL);
    now = lua.tolstring(L, -2, NULL);
    same = then == now; /* Lua keeps every text once */
    lua.settop(L, -2);
    return same;
}
static int put_back(lua_State* L, int at, double number)
{
    guard_note("the engine lost its place in a table with number keys (put right, nothing is missing); key", lua.tolstring(L, -1, NULL));
    lua.settop(L, -2);
    lua.pushnumber(L, number);
    return step(L, at);
}
static int guard_next(lua_State* L, int at)
{
    int below;
    if (!unprotected(L)) return lua.next(L, at);
    if (lua.type(L, at) != T_TABLE) {
        /* helldivers2.exe+0x689c50, the engine's answer to a script error, walks the error as a table of lines. A normal
         * error is a text: without this the game ends right there. The text names the script and the line. */
        const char* error = lua.type(L, at) == T_STRING ? lua.tolstring(L, at, NULL) : NULL;
        if (error) guard_note("a script failed and the engine took its error for a table", error);
        else guard_note("the engine walked something that is no table", "it is read as an empty one");
        lua.settop(L, -2);
        return 0;
    }
    if (lua.type(L, -1) != T_STRING) return step(L, at);
    if (was_number(L, at)) return put_back(L, at, last_key.number);
    if (has_key(L, at, 0, 0)) return step(L, at);
    if (lua.isnumber(L, -1)) {
        double number = lua.tonumber(L, -1);
        if (has_key(L, at, 1, number)) return put_back(L, at, number); /* a second walk in between: go by the text */
    }
    /* the entry was emptied during the walk (that is allowed), or the key is really lost */
    below = lua.gettop(L) - 1;
    lua.pushvalue(L, at);
    before_new(L);
    lua.pushcclosure(L, next_inside, 0);
    lua.insert(L, -3);
    lua.insert(L, -2);
    if (lua.pcall(L, 2, -1, 0) != 0) {
        note(L, "the engine walked a table");
        lua.settop(L, below);
        return 0;
    }
    return lua.gettop(L) > below;
}
