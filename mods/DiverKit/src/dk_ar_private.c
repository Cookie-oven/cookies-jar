/* PrivateTransmog (original lines 487-633): private build only. Present catalog membership instead of account
 * ownership while a DiverKit Transmog operation/session is executing. Never write unlock flags, change a native
 * function, or leave the shared catalog widened at idle.
 *
 * Differences forced by C: `sessions` was a weak-keyed table; here a plain table (bindings are removed by restore()).
 * rawget(result, key) reads with tm_get (Transmog's catalog results have no __index). */
#include "dk_ar.h"

#include <math.h>
#include <string.h>

static tv latest;   /* One catalog view; rebuilding catalogs cannot accumulate caches. */
static tv sessions; /* session -> binding */

/* ---- view(context, result) ------------------------------------------------------------------------------------------ */
static tv Managed(tv result, tv id)
{
    tv registered = tm_gets(result, "registered"), donors = tm_gets(result, "thumbnail_donors");
    tv m = tm_truthy(registered) ? tm_get(registered, id) : registered;
    if (!tm_truthy(m)) m = tm_truthy(donors) ? tm_get(donors, id) : donors;
    return m;
}

static int ArmorRecord(tv id, tv record)
{
    return tm_truthy(record) && tm_numeq(tm_gets(record, "category"), 0) && tm_isnum(tm_gets(record, "item_id")) &&
           tm_eq(id, TM_FORMAT("armor:%08x", tm_gets(record, "item_id")));
}

/* known(id, native_only): accepted, detail */
static int Known(tv context, tv result, tv id, int native_only, tv* detail)
{
    *detail = NIL;
    if (!tm_isstr(id)) return 0;
    tv lc = tm_gets(result, "logical_clothing");
    tv logical = tm_truthy(lc) ? tm_get(lc, id) : lc;
    if (tm_truthy(logical))
    {
        if (native_only || !tm_truthy(tm_get(tm_gets(result, "catalog"), id)) || !tm_isfn(tm_gets(result, "logical_target"))) return 0;
        tv target = TM_CALL(tm_gets(result, "logical_target"), id);
        tv ignored;
        return !tm_isnil(target) && Known(context, result, target, 0, &ignored);
    }
    tv record = tm_get(tm_gets(result, "records"), id);
    if (!ArmorRecord(id, record)) return 0;
    if (tm_truthy(Managed(result, id)))
        return !native_only && tm_isfn(tm_gets(result, "verify_registered")) && tm_istrue(TM_CALL(tm_gets(result, "verify_registered"), id));
    if (!tm_truthy(tm_get(tm_gets(result, "catalog"), id))) return 0;
    tv at = tm_gets(record, "slot_address"), slot_bytes = tm_gets(record, "slot_bytes");
    if (!tm_isnil(at) || !tm_isnil(slot_bytes))
    {
        if (!tm_isnum(at) || at.n != at.n || fmod(at.n, 1) != 0 || at.n < 0x10000 || at.n > 0x800000000000 - 8 || !tm_isstr(slot_bytes) ||
            tm_slen(slot_bytes) != 8)
        {
            *detail = CAT(S("invalid catalog slot: "), id);
            return 0;
        }
        /* Transmog stores numeric addresses; DiverKit's reader passes a pointer to Win32. */
        tv bytes, status;
        double count, code;
        dk_read4(at, 8, &bytes, &status, &count, &code);
        if (!tm_eq(bytes, slot_bytes))
        {
            *detail = CAT(S("catalog slot "), S(tm_truthy(bytes) ? "changed" : "unreadable"), S(": "), id,
                          tm_truthy(bytes) ? S("") : CAT(S(" ("), tm_tostring(status), S(", "), tm_tostring(N(code)), S(")")));
            return 0;
        }
    }
    return 1;
}

/* the verifier closures: env V = {context, result, native_only, cells} (cells.last_failure is shared by both) */
static int VerifyBody(tv V, int argc, const tv* argv, tv* rets)
{
    tv ids = ARG(0), context = tm_gets(V, "context"), result = tm_gets(V, "result");
    int native_only = tm_truthy(tm_gets(V, "native_only"));
    if (!tm_istab(ids)) RET2(B(0), S("invalid donor list"));
    if (!tm_truthy(TM_CALL0(tm_gets(result, "verify_session")))) RET2(B(0), S("catalog session changed"));
    int count = 0;
    TM_PAIRS(ids, key, value)
    {
        tv id = tm_isnum(key) ? value : (tm_istrue(value) ? key : B(0));
        count++;
        if (count > 16) RET2(B(0), S("too many donor records"));
        tv detail;
        if (!Known(context, result, id, native_only, &detail)) RET2(B(0), tm_or(detail, CAT(S("invalid donor record: "), tm_tostring(id))));
    }
    if (count == 0) RET2(B(0), S("empty donor list"));
    if (!tm_istrue(TM_CALL0(tm_gets(result, "verify_session")))) RET2(B(0), S("catalog session changed"));
    RET1(B(1));
}

static int Verifier(tv V, int argc, const tv* argv, tv* rets)
{
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(tm_fn(VerifyBody, V), argc, argv, r, &n);
    tv cells = tm_gets(V, "cells");
    if (ok && tm_istrue(r[0]))
    {
        tm_sets(cells, "last_failure", NIL);
        RET1(B(1));
    }
    tv detail = ok ? r[1] : CAT(S("catalog read failed: "), tm_tostring(r[0]));
    tv context = tm_gets(V, "context");
    if (!tm_eq(detail, tm_gets(cells, "last_failure")) && tm_truthy(tm_gets(context, "private_report")))
        tm_pcall(tm_gets(context, "private_report"), 2, A(S("test.transmog_catalog_error"), detail), NULL, NULL);
    tm_sets(cells, "last_failure", detail);
    RET2(B(0), detail);
}

static tv View(tv context, tv result)
{
    tv cached = tm_truthy(latest) && tm_eq(tm_gets(latest, "result"), result) ? latest : NIL;
    if (tm_truthy(cached) && tm_eq(tm_gets(cached, "context"), context) && tm_eq(tm_gets(cached, "catalog"), tm_gets(result, "catalog")) &&
        tm_eq(tm_gets(cached, "records"), tm_gets(result, "records")) && tm_eq(tm_gets(cached, "logical"), tm_gets(result, "logical_clothing")))
        return cached;
    tv caps = tm_gets(result, "capabilities");
    if (!(tm_istab(tm_gets(result, "catalog")) && tm_istab(tm_gets(result, "records")) && tm_isfn(tm_gets(result, "verify_session")) &&
          tm_truthy(caps) && tm_istrue(tm_gets(caps, "kit_records_verified"))))
        tm_error("Transmog catalog evidence unavailable");
    tv owned = tm_tab(), native = tm_tab();
    tv catalog = tm_gets(result, "catalog");
    TM_PAIRS(tm_gets(result, "records"), id, record)
    {
        if (tm_isstr(id) && ArmorRecord(id, record))
        {
            tv managed = Managed(result, id);
            if (tm_truthy(tm_get(catalog, id)) || tm_truthy(managed)) tm_set(owned, id, B(1));
            if (tm_truthy(tm_get(catalog, id)) && !tm_truthy(managed)) tm_set(native, id, B(1));
        }
    }
    tv lc = tm_gets(result, "logical_clothing");
    if (tm_truthy(lc))
        TM_PAIRS(lc, id, v)
        {
            (void)v;
            if (tm_truthy(tm_get(catalog, id))) tm_set(owned, id, B(1));
        }
    tv cells = tm_tab();
    tv verify = tm_fn(Verifier, T("context", context, "result", result, "native_only", B(0), "cells", cells));
    tv verify_native = tm_fn(Verifier, T("context", context, "result", result, "native_only", B(1), "cells", cells));
    cached = T("result", result, "context", context, "catalog", catalog, "records", tm_gets(result, "records"), "logical", lc, "owned", owned,
               "native", native, "verify", verify, "verify_native", verify_native);
    latest = cached;
    return cached;
}

/* ---- M.call --------------------------------------------------------------------------------------------------------- */
TM_EXPORT(DK_PrivateTransmog_call)
{
    tv context = ARG(0), result = ARG(1), fn = ARG(2);
    int nargs = argc > 3 ? argc - 3 : 0;
    const tv* args = argv + 3;
    if (!tm_truthy(tm_gets(context, "private_override"))) return tm_call(fn, nargs, args, rets);
    tv v = View(context, result);
    tv restore = tm_tab();
#define FIELD(key, value)                                                                   \
    do                                                                                      \
    {                                                                                       \
        tm_push(restore, T("key", S(key), "value", tm_gets(result, key)));                  \
        tm_sets(result, key, (value));                                                      \
    } while (0)
    /* The logical-clothing adapter retains its native verifier as an upvalue. Replace only that exact observed cell
     * and restore it before returning; all binding, provider, composition and category checks still run. */
    int cell = 0;
    tv previous = NIL;
    tv lc = tm_gets(result, "logical_compatible");
    if (tm_isfn(lc) && tm_isfn(tm_gets(result, "verify_native_owned")))
        for (int i = 1; i <= 64; i++)
        {
            tv name, value;
            if (!tm_getupvalue(lc, i, &name, &value)) break;
            if (tm_eqs(name, "verify_native") && tm_eq(value, tm_gets(result, "verify_native_owned")))
            {
                cell = i;
                previous = value;
                break;
            }
        }
    if (cell) tm_setupvalue(lc, cell, tm_gets(v, "verify_native"));
    FIELD("owned", tm_gets(v, "owned"));
    FIELD("native_owned", tm_gets(v, "native"));
    FIELD("verify_owned", tm_gets(v, "verify"));
    FIELD("verify_native_owned", tm_gets(v, "verify_native"));
    tv caps = tm_tab();
    TM_PAIRS(tm_gets(result, "capabilities"), key, value) tm_set(caps, key, value);
    tm_sets(caps, "ownership_verified", B(1));
    FIELD("capabilities", caps);
#undef FIELD
    tv out[TM_MAXRET];
    int n;
    int ok = tm_pcall(fn, nargs, args, out, &n);
    for (double i = (double)tm_len(restore); i >= 1; i--)
    {
        tv old = tm_geti(restore, i);
        tm_set(result, tm_gets(old, "key"), tm_gets(old, "value"));
    }
    if (cell) tm_setupvalue(lc, cell, previous);
    if (!ok) tm_throw(out[0]);
    for (int i = 0; i < n; i++) rets[i] = out[i];
    return n;
}

/* ---- M.session ------------------------------------------------------------------------------------------------------ */
/* wrapper: env {context, result, fn} -> M.call(context, result, fn, ...) */
static int CallWrapper(tv W, int argc, const tv* argv, tv* rets)
{
    tv args[TM_MAXRET + 8];
    args[0] = tm_gets(W, "context"), args[1] = tm_gets(W, "result"), args[2] = tm_gets(W, "fn");
    if (argc > TM_MAXRET + 5) argc = TM_MAXRET + 5;
    for (int i = 0; i < argc; i++) args[3 + i] = argv[i];
    return DK_PrivateTransmog_call(argc + 3, args, rets);
}

/* binding.restore: env binding {context, result, session, originals, wrappers} */
static int Restore(tv binding, int argc, const tv* argv, tv* rets)
{
    tv session = tm_gets(binding, "session"), wrappers = tm_gets(binding, "wrappers");
    TM_PAIRS(tm_gets(binding, "originals"), key, fn)
    {
        if (tm_eq(tm_get(session, key), tm_get(wrappers, key))) tm_set(session, key, fn);
    }
    if (tm_istab(sessions) && tm_eq(tm_get(sessions, session), binding)) tm_set(sessions, session, NIL);
    return 0;
}

TM_EXPORT(DK_PrivateTransmog_session)
{
    tv context = ARG(0), result = ARG(1), session = ARG(2);
    if (!tm_truthy(tm_gets(context, "private_override"))) RET1(tm_noop_fn());
    if (!tm_istab(sessions)) sessions = tm_tab();
    tv existing = tm_get(sessions, session);
    if (tm_truthy(existing) && tm_eq(tm_gets(existing, "context"), context) && tm_eq(tm_gets(existing, "result"), result))
        RET1(tm_gets(existing, "restore"));
    if (tm_truthy(existing)) TM_CALL0(tm_gets(existing, "restore"));
    tv originals = tm_tab(), wrappers = tm_tab();
    TM_PAIRS(session, key, fn)
    {
        if (tm_isfn(fn))
        {
            tm_set(originals, key, fn);
            tv w = tm_fn(CallWrapper, T("context", context, "result", result, "fn", fn));
            tm_set(wrappers, key, w);
            tm_set(session, key, w);
        }
    }
    tv binding = T("context", context, "result", result, "session", session, "originals", originals, "wrappers", wrappers);
    tm_sets(binding, "restore", tm_fn(Restore, binding));
    tm_set(sessions, session, binding);
    RET2(tm_gets(binding, "restore"), tm_truthy(existing) ? tm_gets(existing, "restore") : existing);
}

/* ---- M.operation ---------------------------------------------------------------------------------------------------- */
TM_EXPORT(DK_PrivateTransmog_operation)
{
    tv context = ARG(0), result = ARG(1), op = ARG(2);
    if (!tm_truthy(tm_gets(context, "private_override")) || !tm_truthy(op)) RET1(op);
    tv out = tm_tab();
    TM_PAIRS(op, key, value)
    {
        tm_set(out, key, tm_isfn(value) ? tm_fn(CallWrapper, T("context", context, "result", result, "fn", value)) : value);
    }
    RET1(out);
}
