/* How a translated module is shaped, and how modules call each other.
 *
 * A Lua module `local Foo = (function() local M = {} ... return M end)()` becomes foo.c (+ its prototypes in a header):
 *
 *   - Each module function `function M.bar(a, b) ... return x, y end` is a C function with the uniform signature
 *         TM_EXPORT(Foo_bar) { tv a = ARG(0), b = ARG(1); ... RET2(x, y); }
 *     declared in the module's header as  TM_DECL(Foo_bar);
 *     Callers:  tv x = X1(Foo_bar, a, b);           first result (missing results are nil)
 *               tv r[TM_MAXRET]; XN(Foo_bar, r, a, b);   all results in r (nil-filled), returns the count
 *               X1_0(Foo_bar) / XN_0(Foo_bar, r)     with no arguments
 *   - Constants of the module (M.SCHEMA_VERSION = 1) become C constants or TM_EXPORT getters, as convenient.
 *   - Objects made by `M.new(...)` that the original drives with `obj:method(...)` stay tables of closures, so callers
 *     use tm_method / TM_M exactly where the Lua used ':'. Fields read with '.' (obj.phase) stay table fields.
 *     Build them with tm_fn(Method, env) where env is the object table itself or a raw block of upvalues.
 *   - Option/host tables passed in (VariantSession.new{catalog=function() ... end}) stay tables of function values;
 *     call them with tm_call / TM_CALL.
 *   - A module that another receives as a parameter for testability (UiWorkflow.new(State, VariantWizard, ...)) may
 *     call the C functions directly instead.
 *   - pcall(fn, ...) on a local closure: write the body as a static TM_EXPORT/tm_cfunction and use tm_pcall, or
 *     tm_pcallc for a plain C callback.
 *   - coroutine.create(run) -> tm_co_new(tm_fn(Run, env)); coroutine.yield() -> tm_yield().
 *
 * Exactness rules: keep the original's checks, order, messages (report keys and error strings are used in logs and
 * compared by other modules) and arithmetic (Lua numbers are doubles; math.floor, %, //). Where the original relies on
 * pairs() order, iterate in the runtime's order (array part, then insertion order) and keep any explicit table.sort. */
#ifndef TM_MOD_H
#define TM_MOD_H
#include <string.h>
#include "tm.h"

#define TM_EXPORT(name) int name(int argc, const tv* argv, tv* rets)
#define TM_DECL(name) int name(int argc, const tv* argv, tv* rets)
typedef int (*tm_export)(int argc, const tv* argv, tv* rets);

static inline tv tm_x1(tm_export f, int argc, const tv* argv)
{
    tv r[TM_MAXRET];
    for (int i = 0; i < TM_MAXRET; i++) r[i] = NIL;
    f(argc, argv, r);
    return r[0];
}
static inline int tm_xn(tm_export f, tv* r, int argc, const tv* argv)
{
    for (int i = 0; i < TM_MAXRET; i++) r[i] = NIL;
    int n = f(argc, argv, r);
    return n < 0 ? 0 : n > TM_MAXRET ? TM_MAXRET : n;
}
#define X1(f, ...) tm_x1((f), NARGS(__VA_ARGS__), A(__VA_ARGS__))
#define X1_0(f) tm_x1((f), 0, NULL)
#define XN(f, r, ...) tm_xn((f), (r), NARGS(__VA_ARGS__), A(__VA_ARGS__))
#define XN_0(f, r) tm_xn((f), (r), 0, NULL)

/* A C export as a function value (for tables the original passes around): */
tv tm_export_fn(tm_export f);

/* HD2 Transmog's report(key, value) callback, as a function value and in C (its tm_platform.c) */
void tm_report(const char* key, tv value);
tv tm_report_fn(void);       /* function(key, value) */
tv tm_noop_fn(void);         /* function() end */

/* small Lua idioms */
static inline tv tm_or(tv a, tv b) { return tm_truthy(a) ? a : b; }       /* a or b */
static inline tv tm_and(tv a, tv b) { return tm_truthy(a) ? b : a; }      /* a and b */
static inline tv tm_not(tv a) { return B(!tm_truthy(a)); }               /* not a */
static inline int tm_ne(tv a, tv b) { return !tm_eq(a, b); }             /* a ~= b */
#define CAT(...) tm_concatn(NARGS(__VA_ARGS__), A(__VA_ARGS__))           /* a .. b .. c */
static inline tv tm_tostr_or(tv v) { return tm_tostring(v); }             /* tostring(v) */
static inline int tm_numeq(tv v, double n) { return v.t == TV_NUM && v.n == n; } /* v == n */

#endif
