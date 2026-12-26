/* Group fl (Randomize, Cosmetics, Screen, MinistryOverride, LastPlayed): shared helpers of its files. */
#ifndef DK_FL_H
#define DK_FL_H
#include "dk.h"
#include <string.h>

#define FL_FN(name) static int name(tv env, int argc, const tv* argv, tv* rets)
/* the original's CURRENT anchors (top level, line 1935) used by Screen */
#define FL_CURRENT_MANAGER 0x3326e68
#define FL_CURRENT_SESSION 0x347cef0
/* context.game + Compat.address(context, rva) */
static inline tv fl_global(tv context, double rva)
{
    return N(tm_num(tm_gets(context, "game")) + tm_num(X1(DK_Compat_address, context, N(rva))));
}
static inline tv fl_add(tv a, double off) { return N(tm_num(a) + off); }
/* string.rep('\0', 8) */
static inline int fl_zero8(tv s) { return tm_isstr(s) && tm_slen(s) == 8 && !memcmp(tm_cstr(s), "\0\0\0\0\0\0\0\0", 8); }
/* the f32 at offset (tonumber of an ffi float) */
static inline double fl_f32(tv s, size_t o) { float f; memcpy(&f, tm_cstr(s) + o, 4); return (double)f; }
/* tostring(why):gsub('^.-:%d+: ','') */
static inline tv fl_strip(tv why) { return tm_gsub(tm_tostring(why), S("^.-:%d+: "), S(""), -1, NULL); }
/* Cosmetics' VirtualQuery of the localizer function: Windows on _WIN32; tests set the hook (state, protect). */
extern int (*dk_fl_query_hook)(double address, uint32_t* state, uint32_t* protect);
/* all results of t[name](...) (a module table's function, as the original's Module.name(...)) */
#define FL_CALLT_N(table, name, r, ...) tm_call(tm_gets((table), (name)), NARGS(__VA_ARGS__), A(__VA_ARGS__), (r))
static inline int fl_in(const char* const* set, tv key)
{
    for (int i = 0; set[i]; i++)
        if (tm_eqs(key, set[i])) return 1;
    return 0;
}
#endif
