/* HD2 Transmog Foundation for HellForge: the runtime every module is written against.
 *
 * The original mod is ~13,500 lines of LuaJIT whose modules hand each other plain tables, strings and closures. HellForge
 * runs C, not Lua, so this port keeps the original's shape: every module is translated statement by statement into C
 * that works on the same kind of values. This header is that value model and the small standard library the translation
 * needs (string, table, math, os, bit, coroutine, pcall/error, Lua 5.1 patterns). There is no interpreter: only C.
 *
 * VALUES
 *   tv is a 16-byte value: nil, boolean, number (double, as Lua), string (immutable bytes), table, function (a C function
 *   with an environment value, i.e. a closure) or coroutine. Strings and tables are garbage collected.
 *
 * MEMORY (garbage collection)
 *   A conservative mark-and-sweep collector frees what is unreachable. It runs only from tm_gc_step(), called at the top
 *   of each game frame, and finds live values by scanning: this DLL's writable data (static variables), the game
 *   thread's stack, every suspended coroutine's stack, and every object reachable from those. So a tv may be kept in a
 *   static variable, a local, a table, a closure environment, or a C struct allocated with tm_raw_new() (scanned
 *   conservatively). NEVER keep a tv (or a pointer to a string's bytes) only in memory from malloc/HeapAlloc/VirtualAlloc:
 *   the collector cannot see it there.
 *
 * ERRORS
 *   tm_error()/TM_ASSERT() raise an error (a string message) that unwinds to the nearest tm_pcall() (as Lua's error/pcall).
 *   Unwinding skips C frames (longjmp); with the collector nothing leaks. Do not raise across a Win32 callback or a game
 *   function: only from our own C frames. A coroutine's errors stop at its resume.
 *
 * TRANSLATION CONVENTIONS (for the ported modules)
 *   - Lua `local t = {}`            ->  tv t = tm_tab();
 *   - `t.x = v` / `t.x`             ->  tm_sets(t, "x", v) / tm_gets(t, "x")
 *   - `t[i]` (1-based arrays)       ->  tm_geti(t, i) / tm_seti(t, i, v); #t -> tm_len(t); t[#t+1]=v -> tm_push(t, v)
 *   - `obj:method(a, b)`            ->  tm_method(obj, "method", 2, A(a, b), rets)   (see TM_CALLM helpers)
 *   - `fn(a, b)` for a value fn     ->  tm_call(fn, 2, A(a, b), rets)
 *   - closures                      ->  tm_fn(cfunction, env) where env is any tv (often a table of upvalues, or a raw
 *                                       struct made with tm_raw_new). The C function receives (env, argc, argv, rets).
 *   - multiple returns              ->  the C function writes up to TM_MAXRET values into rets and returns the count.
 *   - `pcall(f, ...)`               ->  tm_pcall(f, argc, argv, rets, &nret) returns 1 ok / 0 error (rets[0] = message)
 *   - nil checks                    ->  tm_isnil(v), truthiness tm_truthy(v) (nil and false are falsy, as Lua)
 *   - string literals as values     ->  S("text") (interned literal), numbers N(3), booleans B(1), nil NIL
 *
 * THREADS
 *   Values, the collector and errors belong to the game thread (HellForge's on_game_thread) and the coroutines it
 *   resumes. Other threads (the overlay window) must never touch a tv.
 */
#ifndef TM_H
#define TM_H

#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- values -------------------------------------------------------------------------------------------------------- */
enum { TV_NIL = 0, TV_BOOL, TV_NUM, TV_STR, TV_TAB, TV_FN, TV_CO, TV_RAW };

typedef struct tm_strobj tm_strobj;
typedef struct tm_tabobj tm_tabobj;
typedef struct tm_fnobj tm_fnobj;
typedef struct tm_coobj tm_coobj;

typedef struct tv
{
    uint32_t t;
    uint32_t _pad;
    union
    {
        int b;
        double n;
        tm_strobj* s;
        tm_tabobj* tab;
        tm_fnobj* fn;
        tm_coobj* co;
        void* raw; /* a tm_raw_new() block */
    };
} tv;

#define TM_MAXRET 8
/* A C function as a Lua function value: env is the closure's environment, argv/argc the arguments, rets receives up to
 * TM_MAXRET results; it returns how many it wrote (missing results read as nil). */
typedef int (*tm_cfunction)(tv env, int argc, const tv* argv, tv* rets);

extern const tv NIL;
static inline tv B(int b) { tv v; v.t = TV_BOOL; v._pad = 0; v.b = b ? 1 : 0; return v; }
static inline tv N(double n) { tv v; v.t = TV_NUM; v._pad = 0; v.n = n; return v; }
tv S(const char* cstring);                         /* a string value from a NUL-terminated C string (copied) */
tv SL(const void* bytes, size_t len);              /* a string value from bytes (copied; may contain NULs) */
tv SF(const char* format, ...);                    /* C printf into a string value (use tm_format for Lua's) */

static inline int tm_isnil(tv v) { return v.t == TV_NIL; }
static inline int tm_isstr(tv v) { return v.t == TV_STR; }
static inline int tm_isnum(tv v) { return v.t == TV_NUM; }
static inline int tm_istab(tv v) { return v.t == TV_TAB; }
static inline int tm_isfn(tv v) { return v.t == TV_FN; }
static inline int tm_isbool(tv v) { return v.t == TV_BOOL; }
static inline int tm_truthy(tv v) { return !(v.t == TV_NIL || (v.t == TV_BOOL && !v.b)); }
static inline int tm_istrue(tv v) { return v.t == TV_BOOL && v.b; }   /* Lua `v == true` */
static inline int tm_isfalse(tv v) { return v.t == TV_BOOL && !v.b; } /* Lua `v == false` */
const char* tm_typename(tv v);                     /* "nil", "boolean", "number", "string", "table", "function", "thread", "userdata" */

/* Lua `a == b`: same type and value; strings by content; tables/functions by identity. */
int tm_eq(tv a, tv b);
int tm_eqs(tv a, const char* cstring);             /* a is a string equal to cstring */
/* Lua `a < b` for numbers or strings (byte order); raises an error otherwise. */
int tm_lt(tv a, tv b);
int tm_le(tv a, tv b);

/* ---- numbers ------------------------------------------------------------------------------------------------------- */
double tm_num(tv v);                               /* the number (raises for a non-number) */
double tm_numor(tv v, double fallback);            /* the number, or fallback when v is not a number */
int tm_isint(tv v);                                /* a number with no fraction (Lua v%1==0) */
/* Lua tonumber(v) / tonumber(v, base): nil when not convertible. */
tv tm_tonumber(tv v);
tv tm_tonumber_base(tv v, int base);
/* Lua tostring(v): numbers as "%.14g", booleans, nil, "table: 0x..". */
tv tm_tostring(tv v);
double tm_floor(double x);                         /* math.floor */
double tm_fmod_lua(double a, double b);            /* Lua's a % b (floored) */

/* ---- strings ------------------------------------------------------------------------------------------------------- */
const char* tm_cstr(tv s);                         /* the bytes, NUL-terminated (raises for a non-string) */
size_t tm_slen(tv s);                              /* #s (raises for a non-string) */
const char* tm_cstror(tv s, const char* fallback); /* the bytes, or fallback for a non-string */
uint32_t tm_strhash(tv s);
tv tm_concat2(tv a, tv b);                         /* a .. b (numbers converted as Lua) */
tv tm_concatn(int n, const tv* parts);             /* a .. b .. c ... */
/* string.sub(s, i, j) with Lua's index rules (negative from the end, j defaults to -1 via tm_sub1). */
tv tm_sub(tv s, double i, double j);
static inline tv tm_sub1(tv s, double i) { return tm_sub(s, i, -1); }
/* string.byte(s, i): the byte (0..255) at 1-based i, or -1 when out of range. */
int tm_byte(tv s, double i);
/* string.byte(s, i, j) into out (returns the count). */
int tm_bytes(tv s, double i, double j, int* out, int max);
tv tm_char(int n, const int* bytes);               /* string.char */
tv tm_rep(tv s, int n);                            /* string.rep */
tv tm_lower(tv s);
tv tm_upper(tv s);
tv tm_reverse(tv s);
/* string.format with Lua 5.1 semantics for %d %i %u %c %x %X %o %e %E %f %g %G %q %s %%, flags, width, precision.
 * %d/%x on a number truncate as Lua does; %s uses tostring. */
tv tm_format(const char* fmt, int argc, const tv* argv);
#define TM_FORMAT(fmt, ...) tm_format((fmt), (int)(sizeof((tv[]){__VA_ARGS__}) / sizeof(tv)), (tv[]){__VA_ARGS__})

/* Lua 5.1 patterns (string.find/match/gmatch/gsub), the reference implementation. Captures go into caps (position
 * captures as numbers). init is 1-based (negative from the end). Returns the match count semantics below. */
/* string.find(s, pattern, init, plain): on a match returns 1 with start and end (1-based, inclusive) and captures. */
int tm_find(tv s, tv pattern, double init, int plain, double* start, double* end, tv* caps, int* ncaps);
/* string.match(s, pattern, init): returns the number of values written to caps (the whole match when no captures),
 * 0 when there is no match. */
int tm_match(tv s, tv pattern, double init, tv* caps);
/* convenience: string.match with a C pattern; caps receives up to 16 values. */
int tm_matchc(tv s, const char* pattern, tv* caps);
/* string.gmatch: iterate with an index state. */
typedef struct tm_gmatch { tv s, p; size_t pos; int done; } tm_gmatch;
void tm_gmatch_init(tm_gmatch* g, tv s, tv pattern);
int tm_gmatch_next(tm_gmatch* g, tv* caps); /* number of captures written (>=1) or 0 at the end */
/* string.gsub(s, pattern, repl, max_n): repl is a string (with %0-%9), a table (lookup) or a function (called with the
 * captures; a false/nil result keeps the match). *count receives the number of matches (may be NULL). */
tv tm_gsub(tv s, tv pattern, tv repl, int max_n, int* count);
static inline tv tm_gsubc(tv s, const char* pattern, const char* repl) { return tm_gsub(s, S(pattern), S(repl), -1, NULL); }

/* Binary helpers used by the memory readers (Lua's u32(s,o) etc.); offsets are 0-based byte offsets into the string.
 * They return 0 / NAN style failures as documented: */
int tm_has(tv s, size_t offset, size_t n);           /* s is a string with at least offset+n bytes */
uint32_t tm_su8(tv s, size_t offset);                /* raises when out of range */
uint32_t tm_su16(tv s, size_t offset);
uint32_t tm_su32(tv s, size_t offset);
uint64_t tm_su64(tv s, size_t offset);
int32_t tm_si32(tv s, size_t offset);
/* Lua's float decoder: the f32 at offset as a double, or NaN when the exponent is 255 (non-finite) or out of range. */
double tm_sf32(tv s, size_t offset);
/* Lua's pointer(s, o): the u64 at o when its high u32 < 32768 and the value >= 65536, else 0. */
uint64_t tm_sptr(tv s, size_t offset);
tv tm_hex(tv bytes);                                 /* lowercase hex of the bytes */
tv tm_unhex(tv hex);                                 /* bytes from hex pairs (Lua gsub('%x%x',...)) */
tv tm_le_u32(uint32_t v);                            /* 4 little-endian bytes */
tv tm_le_u64(uint64_t v);
tv tm_le_f32(float v);

/* ---- tables -------------------------------------------------------------------------------------------------------- */
tv tm_tab(void);
tv tm_tabn(int narray, int nhash);
tv tm_get(tv t, tv key);                           /* t[key]; nil for a missing key; raises if t is not a table */
void tm_set(tv t, tv key, tv value);               /* t[key] = value (nil deletes); raises for a nil/NaN key */
tv tm_gets(tv t, const char* key);                 /* t.key */
void tm_sets(tv t, const char* key, tv value);     /* t.key = value */
tv tm_geti(tv t, double i);                        /* t[i] */
void tm_seti(tv t, double i, tv value);            /* t[i] = value */
size_t tm_len(tv t);                               /* #t (the array border, as Lua for sequences) */
void tm_push(tv t, tv value);                      /* t[#t+1] = value */
void tm_insert(tv t, double pos, tv value);        /* table.insert(t, pos, value) */
tv tm_remove(tv t, double pos);                    /* table.remove(t, pos) (pos 0 = last) */
tv tm_tget(tv t, const char* key);                 /* t.key when t is a table, else nil (Lua `t and t.key`) */
/* Chained field reads that stop at the first non-table: tm_path(t, "a", "b", NULL) is Lua `t.a and t.a.b`. */
tv tm_path(tv t, ...);
/* next(t, key): writes the following key/value and returns 1, or 0 at the end. Order: the array part (1..n), then the
 * other keys in insertion order. Setting existing fields during a traversal is allowed; adding new keys is not. */
int tm_next(tv t, tv* key, tv* value);
/* pairs/ipairs loops:  TM_PAIRS(t, k, v) { ... }   TM_IPAIRS(t, i, v) { ... } (i is a double 1..n, stops at nil) */
#define TM_PAIRS(t, k, v) for (tv k = NIL, v = NIL; tm_next((t), &k, &v);)
#define TM_IPAIRS(t, i, v) for (double i = 1, _tm_go_##i = 1; _tm_go_##i; _tm_go_##i = 0) for (tv v; !tm_isnil(v = tm_geti((t), i)); i++)
int tm_count(tv t);                                /* the number of keys (pairs) */
int tm_empty(tv t);                                /* next(t) == nil */
/* table.sort(t, comp): comp is NULL (Lua `<`) or a C comparator returning a<b. */
typedef int (*tm_less)(tv a, tv b, void* user);
void tm_sort(tv t, tm_less less, void* user);
void tm_sortv(tv t, tv comparator);                /* with a function value */
tv tm_tconcat(tv t, const char* sep, double i, double j); /* table.concat (j < 0 = #t) */
tv tm_keys(tv t);                                  /* an array of t's keys (pairs order) */
tv tm_sorted_keys(tv t);                           /* the keys sorted with Lua `<` (strings or numbers) */
tv tm_copy(tv t);                                  /* a shallow copy */
/* Literal table construction: T("a", N(1), "b", S("x"), NULL) makes {a=1, b="x"}; A(...) makes an argv array. */
tv tm_tlit(const char* key, ...);
#define T(...) tm_tlit(__VA_ARGS__, (const char*)0)
tv tm_alit(int n, const tv* items);
#define ARR(...) tm_alit((int)(sizeof((tv[]){__VA_ARGS__}) / sizeof(tv)), (tv[]){__VA_ARGS__})
#define ARR0() tm_tab()
#define A(...) ((const tv[]){__VA_ARGS__})
#define NARGS(...) ((int)(sizeof((tv[]){__VA_ARGS__}) / sizeof(tv)))

/* ---- functions ----------------------------------------------------------------------------------------------------- */
tv tm_fn(tm_cfunction f, tv env);
/* Calls a function value (raises when fn is not a function). Returns the number of results; rets may be NULL. */
int tm_call(tv fn, int argc, const tv* argv, tv* rets);
tv tm_call1(tv fn, int argc, const tv* argv);      /* the first result */
/* obj:method(...): calls obj[name] with obj as the first argument. */
int tm_method(tv obj, const char* name, int argc, const tv* argv, tv* rets);
tv tm_method1(tv obj, const char* name, int argc, const tv* argv);
#define TM_CALL(fn, ...) tm_call1((fn), NARGS(__VA_ARGS__), A(__VA_ARGS__))
#define TM_CALL0(fn) tm_call1((fn), 0, NULL)
#define TM_M(obj, name, ...) tm_method1((obj), (name), NARGS(__VA_ARGS__), A(__VA_ARGS__))
#define TM_M0(obj, name) tm_method1((obj), (name), 0, NULL)
/* argument helpers inside a tm_cfunction */
static inline tv tm_arg(int argc, const tv* argv, int i) { return i < argc ? argv[i] : NIL; }
#define ARG(i) tm_arg(argc, argv, (i))
#define RET1(a) do { rets[0] = (a); return 1; } while (0)
#define RET2(a, b) do { rets[0] = (a); rets[1] = (b); return 2; } while (0)
#define RET3(a, b, c) do { rets[0] = (a); rets[1] = (b); rets[2] = (c); return 3; } while (0)
#define RET4(a, b, c, d) do { rets[0] = (a); rets[1] = (b); rets[2] = (c); rets[3] = (d); return 4; } while (0)
#define RET0() return 0

/* ---- raw blocks (C structs the collector scans) -------------------------------------------------------------------- */
/* A zeroed block of `size` bytes, garbage collected; every aligned word in it is treated as a possible reference, so
 * it may hold tv fields and pointers to other blocks. Use it for C module state that keeps tv values. */
void* tm_raw_new(size_t size);
tv tm_rawv(void* block);                           /* the block as a value (TV_RAW), e.g. a closure environment */
void* tm_rawp(tv v);                               /* the block of a TV_RAW value (raises otherwise) */

/* ---- errors -------------------------------------------------------------------------------------------------------- */
/* Lua error(message): raises; the message is any value (normally a string). */
__attribute__((noreturn)) void tm_throw(tv message);
__attribute__((noreturn)) void tm_error(const char* format, ...);
/* Lua assert(v, message): returns v when truthy, else raises message (or "assertion failed!"). */
tv tm_assert(tv v, tv message);
#define TM_ASSERT(cond, msg) do { if (!(cond)) tm_error("%s", (msg)); } while (0)
/* pcall(f, ...): 1 with the results in rets and nret, or 0 with the error value in rets[0] (*nret = 1). */
int tm_pcall(tv fn, int argc, const tv* argv, tv* rets, int* nret);
/* pcall of a plain C callback: 1 ok, 0 error (the message in *err when err is not NULL). */
int tm_pcallc(void (*fn)(void* user), void* user, tv* err);

/* ---- coroutines (Windows fibers) ----------------------------------------------------------------------------------- */
tv tm_co_new(tv fn);
/* coroutine.resume: 1 ok with yielded/returned values in rets, or 0 with the error in rets[0]. */
int tm_co_resume(tv co, int argc, const tv* argv, tv* rets, int* nret);
/* coroutine.yield from inside a coroutine (raises outside one). Returns the values the next resume passes. */
int tm_co_yield(int argc, const tv* argv, tv* rets);
static inline void tm_yield(void) { tm_co_yield(0, NULL, NULL); }
const char* tm_co_status(tv co);                   /* "suspended", "running", "normal" or "dead" */
int tm_co_running(void);                           /* inside a coroutine */

/* ---- os / time ----------------------------------------------------------------------------------------------------- */
double tm_clock(void);                             /* os.clock(): seconds, high resolution (monotonic) */
double tm_time(void);                              /* os.time(): seconds since 1970 (UTC) */
tv tm_date_utc(const char* format);                /* os.date('!...') with strftime-style fields */
double tm_now_ms(void);                            /* GetTickCount64() */

/* ---- memory of the game process ------------------------------------------------------------------------------------ */
/* Lua bridge.read(at, n): the n bytes at address `at` as a string, or nil when any byte is unreadable (n 1..262144).
 * Addresses are numbers (doubles hold every user-mode address exactly). */
tv tm_mem_read(double at, double n);
int tm_mem_readc(uint64_t at, void* out, size_t n); /* C form: 1 ok, 0 unreadable */
/* VirtualQuery facts used by the original's guards. */
int tm_mem_writable_data(uint64_t at, size_t n);   /* committed, PAGE_READWRITE/WRITECOPY, never executable */
int tm_mem_executable_image(uint64_t at);          /* committed image page with execute protection, no guard */
/* Writes n bytes (4, 8 or 16 in the original) only into writable data pages; 1 ok, 0 refused/failed. */
int tm_mem_write(uint64_t at, const void* data, size_t n);
uint64_t tm_module_base(const char* name, size_t* size);

/* ---- collector ----------------------------------------------------------------------------------------------------- */
void tm_gc_step(void);                             /* collect when enough was allocated; call at a frame's top */
void tm_gc_full(void);
size_t tm_gc_bytes(void);

/* ---- what Lua had beyond plain values (tm_rt.c) --------------------------------------------------------------------- */
/* Table flags. TM_TF_ARRAY is the original's JSON array marker (setmetatable(t, array_mt)); tm_tab_hasmeta is Lua
 * getmetatable(t) ~= nil for the tables the port gives a metatable (an array marker or a function __index). */
enum { TM_TF_ARRAY = 1, TM_TF_UVENV = 2 };
void tm_tab_setflags(tv t, uint32_t flags);        /* t.flags |= flags */
void tm_tab_clearflags(tv t, uint32_t flags);
uint32_t tm_tab_flags(tv t);                        /* 0 for a non-table */
int tm_tab_hasmeta(tv t);
/* setmetatable(t, {__index = fn}): a missing key k reads as fn(t, k). nil removes it. */
void tm_tab_setindex(tv t, tv fn);
tv tm_tab_getindex(tv t);

/* Declared parameters of a function value: what LuaJIT's jit.util.funcinfo(fn) reported for a Lua function (params,
 * isvararg). A function without a declaration answers like a C function (no bytecode). Returns fn. */
tv tm_fn_arity(tv fn, int params, int vararg);
int tm_fn_info(tv fn, int* params, int* vararg);  /* 1 with the declaration, 0 when there is none */
int tm_fn_same_code(tv a, tv b);                   /* the same C function (two closures of one Lua prototype) */

/* Named upvalues (debug.getupvalue / setupvalue / upvalueid). Lua code that other mods inspect keeps its locals in a
 * table of cells; each closure over them gets an "upvalue environment" listing the names it closes over (Lua's
 * order), all reading and writing the same cells, so a setupvalue through one closure is seen by every closure of
 * those locals, as with Lua's shared upvalues.
 *     tv L = tm_tab();                                      the locals of the enclosing Lua function
 *     tv tick = tm_uvfn(Tick, L, "state,Model,Apply,capture");
 *     inside Tick:  tv capture = tm_uv(env, "capture");   tm_uv_set(env, "current", x);
 * A cells table may compute a name with tm_tab_setindex (a getter for C state). */
tv tm_uvenv(tv cells, const char* names);          /* names: comma separated */
tv tm_uvfn(tm_cfunction f, tv cells, const char* names);
tv tm_uv(tv env, const char* name);                /* the cell's value */
void tm_uv_set(tv env, const char* name, tv value);
tv tm_uv_cells(tv env);
/* debug.getupvalue(fn, i) (1-based): 1 with *name and *value, 0 past the last (or for a function without names) */
int tm_getupvalue(tv fn, int i, tv* name, tv* value);
/* debug.setupvalue(fn, i, value): the name (a string) when fn has an i-th upvalue, else nil */
tv tm_setupvalue(tv fn, int i, tv value);
/* debug.upvalueid(f1, i1) == debug.upvalueid(f2, i2) */
int tm_upvalue_same(tv f1, int i1, tv f2, int i2);

/* ---- the process (mods sharing one runtime) ------------------------------------------------------------------------- */
/* Every mod DLL of the process that was built with this runtime shares one heap, one collector and one table of
 * globals, the original's _G (rawget(_G, 'HD2Transmog'), rawget(_G, 'update')). tm_rt_attach registers the calling
 * mod (call it first, from hellforge_mod_init) and returns its slot. */
int tm_rt_attach(const char* mod_name);
int tm_rt_shared(void);                            /* another mod started the runtime this mod uses */
tv tm_G(void);                                     /* the shared globals */
/* Once per game frame, from every mod's game-thread callback: the first caller of a frame collects garbage and runs
 * G.update(dt), the original's update chain: each mod that hooked `update` wrapped the previous value, and the bottom
 * of the chain is the game's own update. HellForge runs mods before the game's update, so the chain runs in a
 * coroutine whose bottom (the game's update) suspends it: each frame resumes it after the game's previous update,
 * finishing the hooks' "after" parts, then starts the next call down to the bottom: the same order as the original. */
void tm_rt_frame(int slot, double dt);
int tm_rt_mods(char names[][48], int max);         /* the attached mods, in attach order */

/* ---- the host (HellForge) ------------------------------------------------------------------------------------------ */
void tm_log(const char* format, ...);              /* the mod's HellForge log */
void tm_init_runtime(void);

#ifdef __cplusplus
}
#endif
#endif
