/* The eq group's shared pieces: the modules' readers(context) closures as C (dk_eq.h). */
#include "dk_eq.h"

#include <string.h>

tv dk_eq_read(dk_eq_rd* r, double at, double n)
{
    tv b = dk_read(N(at), n);
    if (!tm_truthy(b)) tm_error("%s", r->unavailable);
    if (r->partial && tm_slen(b) != (size_t)n) tm_error("%s", r->partial);
    if (tm_istab(r->spans)) tm_push(r->spans, ARR(N(at), N(n), b));
    return b;
}

double dk_eq_u32(dk_eq_rd* r, double at)
{
    tv v = dk_u32(dk_eq_read(r, at, 4), 0);
    if (!tm_truthy(v)) tm_error("%s", r->invalid);
    return v.n;
}

double dk_eq_ptr(dk_eq_rd* r, double at)
{
    tv v = dk_pointer(dk_eq_read(r, at, 8), 0);
    if (!tm_truthy(v)) tm_error("%s", r->pointer);
    return v.n;
}

void dk_eq_check(dk_eq_rd* r)
{
    if (!tm_istab(r->spans)) return;
    TM_IPAIRS(r->spans, i, span)
    {
        if (!tm_eq(dk_read(tm_geti(span, 1), tm_num(tm_geti(span, 2))), tm_geti(span, 3))) tm_error("%s", r->changed);
    }
}

tv dk_eq_id(double n) { return TM_FORMAT("0x%08X", N(n)); }

double dk_eq_global(tv context, double rva) { return tm_num(tm_gets(context, "game")) + tm_num(X1(DK_Compat_address, context, N(rva))); }

tv dk_eq_zero(int n)
{
    char z[16] = {0};
    return SL(z, (size_t)n);
}

tv dk_eq_hexnum(tv value) { return tm_tonumber_base(tm_sub1(value, 3), 16); }

tv dk_eq_native(tv native, const char* name, int argc, const tv* argv)
{
    return tm_call1(tm_gets(native, name), argc, argv);
}
