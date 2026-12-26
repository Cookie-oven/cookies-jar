/* Transmog (original lines 5676-5906): DiverKit's side of the HD2 Transmog compatibility. It registers with the
 * legacy 0.1.3 registry or lets the 0.1.5+ capability adapter attach, and it is the "gate" the rest of DiverKit asks:
 * attached() / ready() (may a preset be captured/applied now), armory_host() (the attached adapter's services for the
 * Armory variant flow), private_scope() (the private build's ownership policy). Only Lua interface registration: no
 * copied Transmog implementation or native writes.
 *
 * HD2 Transmog reads this object's closures' upvalues (debug.getupvalue on `attached` and `step` for the shared
 * `registered` cell, and it writes that cell); so the methods are closures over one table of cells (tm_uvfn) and
 * Transmog's adapter exposes its own (`host`, `M`) the same way (both mods run on one shared runtime). */
#include "dk.h"

#include <stdio.h>
#include <string.h>

#define FN(name) static int name(tv env, int argc, const tv* argv, tv* rets)
#define CHECKS(cond, cmsg) do { if (!(cond)) tm_error("%s", cmsg); } while (0)
#define L(k) tm_uv(env, (k))
#define LS(k, v) tm_uv_set(env, (k), (v))

/* upvalue(fn, key): a missing optional capability is one nil value */
static tv Upvalue(tv fn, const char* key)
{
    if (!tm_isfn(fn)) return NIL;
    for (int i = 1; i <= 64; i++)
    {
        tv name, value;
        if (!tm_getupvalue(fn, i, &name, &value)) break;
        if (tm_eqs(name, key)) return value;
    }
    return NIL;
}

static const char* const kModelHashes[6] = {"validate", "new", "compose", "mask", "copy_snapshot", "validate_snapshot"};
static const char* const kApplyHashes[7] = {"preflight", "new", "bind", "ownership", "profile_differences", "differences", "session"};

static void Report(tv env, const char* key, tv value) { TM_CALL(L("report"), S(key), value); }

/* ---- private hosts (the private build's ownership policy around host.prepare) ------------------------------------ */
static tv PrepareSource(tv env, tv host)
{
    tv saved = tm_get(L("private_hosts"), host);
    return tm_truthy(saved) && tm_eq(tm_gets(host, "prepare"), tm_gets(saved, "wrapper")) ? tm_gets(saved, "original") : tm_gets(host, "prepare");
}

static void BindPrivateSession(tv env, tv context, tv result, tv st)
{
    if (tm_truthy(tm_gets(context, "private_override")) && tm_truthy(st) && tm_truthy(tm_gets(st, "session")))
    {
        tv r[TM_MAXRET];
        XN(DK_PrivateTransmog_session, r, context, result, tm_gets(st, "session"));
        tv restore = r[0], previous = r[1];
        if (tm_truthy(previous)) tm_set(L("private_sessions"), previous, NIL);
        tm_set(L("private_sessions"), restore, B(1));
    }
}

/* the wrapper's own state: {cells (the module's), original, catalog, st, modern, legacy, update} */
#define W(k) tm_gets(wenv, (k))
static tv ResultOf(tv wenv)
{
    if (tm_truthy(W("modern"))) return tm_gets(W("catalog"), "result");
    return Upvalue(W("original"), "catalog_result");
}
static tv SessionOf(tv wenv)
{
    if (tm_truthy(W("modern"))) return W("st");
    return T("session", Upvalue(W("original"), "variant_session"));
}

FN(PrivateWrapper)
{
    tv wenv = env;
    tv cells_env = W("env");
    tv record = ARG(0), armor = ARG(1), driver = ARG(2);
    tv context = tm_truthy(driver) ? tm_gets(driver, "context") : NIL;
    tv original = W("original");
    if (!(tm_truthy(context) && tm_truthy(tm_gets(context, "private_override")))) return tm_call(original, 3, A(record, armor, driver), rets);
    if (!tm_truthy(ResultOf(wenv)))
    {
        if (tm_truthy(W("modern")) && tm_isfn(tm_gets(W("catalog"), "update"))) TM_CALL0(tm_gets(W("catalog"), "update"));
        else if (tm_truthy(W("legacy"))) TM_CALL0(W("update"));
    }
    tv result = ResultOf(wenv);
    if (!tm_truthy(result)) return tm_call(original, 3, A(record, armor, driver), rets);
    BindPrivateSession(cells_env, context, result, SessionOf(wenv));
    tv r[TM_MAXRET];
    XN(DK_PrivateTransmog_call, r, context, result, original, record, armor, driver);
    tv op = r[0], why = r[1];
    BindPrivateSession(cells_env, context, result, SessionOf(wenv));
    if (tm_truthy(op)) Report(cells_env, "test.transmog_ownership_checks", B(0));
    RET2(X1(DK_PrivateTransmog_operation, context, result, op), why);
}

static void PrivateHost(tv env, tv host)
{
    if (!tm_istab(host) || !tm_isfn(tm_gets(host, "prepare")) || tm_truthy(tm_get(L("private_hosts"), host))) return;
    tv original = tm_gets(host, "prepare");
    tv catalog = Upvalue(original, "catalog"), st = Upvalue(original, "st");
    int modern = tm_istab(catalog) && tm_istab(st);
    tv update = Upvalue(original, "update_catalog");
    tv saved_session = Upvalue(original, "saved_session");
    int legacy = tm_isfn(update) && tm_isfn(saved_session);
    /* 0.2.1 has update_catalog but no saved_session. Its native adapter remains usable without this optional
     * ownership-policy wrapper. */
    if (!modern && !legacy) return;
    tv wenv = T("env", env, "original", original, "catalog", catalog, "st", st, "modern", B(modern), "legacy", B(legacy), "update", update);
    tv wrapper = tm_fn_arity(tm_fn(PrivateWrapper, wenv), 3, 0);
    tm_set(L("private_hosts"), host, T("original", original, "wrapper", wrapper));
    tm_sets(host, "prepare", wrapper);
}
FN(PrivateHostFn) { PrivateHost(env, ARG(0)); RET0(); }

static void Status(tv env, const char* value, tv why)
{
    tm_sets(L("self"), "reason", why);
    tv key = CAT(S(value), S(":"), tm_tostring(why));
    if (!tm_eq(key, L("last_status")))
    {
        Report(env, "transmog.status", S(value));
        if (tm_truthy(why)) Report(env, "transmog.reason", why);
        LS("last_status", key);
    }
}
FN(StatusFn) { Status(env, tm_cstr(ARG(0)), ARG(1)); RET0(); }

/* ---- the gate ------------------------------------------------------------------------------------------------------ */
static int Attached(tv env)
{
    tv peer = tm_gets(tm_G(), "HD2Transmog");
    tv registered = L("registered");
    int attached = !tm_isnil(registered) && tm_eq(peer, tm_gets(registered, "peer")) && tm_eq(tm_gets(peer, "diverkit_compat"), tm_gets(registered, "adapter")) &&
                   tm_eqs(tm_gets(tm_gets(registered, "adapter"), "status"), "attached");
    if (attached) PrivateHost(env, Upvalue(tm_gets(tm_gets(registered, "adapter"), "step"), "host"));
    return attached;
}
FN(AttachedM) { RET1(B(Attached(env))); }
FN(ReadyM) { RET1(B(tm_isnil(tm_gets(tm_G(), "HD2Transmog")) || Attached(env))); }

FN(ArmoryActiveM)
{
    CHECKS(Attached(env), "Waiting for Transmog compatibility");
    tv host = Upvalue(tm_gets(tm_gets(L("registered"), "adapter"), "step"), "host");
    CHECKS(tm_istab(host) && tm_isfn(tm_gets(host, "active")), "Transmog activity interface unavailable");
    RET1(B(tm_istrue(TM_CALL0(tm_gets(host, "active")))));
}

static tv ArmoryHost(tv env)
{
    /* Read the attached adapter's original services, before the private ownership policy wrapper. Native
     * layout/commit paths are unchanged. */
    CHECKS(Attached(env), "Waiting for Transmog compatibility");
    tv registered = L("registered");
    tv host = Upvalue(tm_gets(tm_gets(registered, "adapter"), "step"), "host");
    CHECKS(tm_istab(host) && tm_isfn(tm_gets(host, "prepare")) && tm_isfn(tm_gets(host, "capture")) && tm_isfn(tm_gets(host, "active")),
           "Transmog Armory interface unavailable; update HD2 Transmog");
    tv parts = T("host", host, "peer", tm_gets(registered, "peer"), "adapter", tm_gets(registered, "adapter"));
    static const char* keys[9] = {"store", "catalog", "st", "startup", "armor_tab", "actor", "mods", "EquippedState", "patch_active"};
    for (int i = 0; i < 9; i++)
    {
        tv v = Upvalue(PrepareSource(env, host), keys[i]);
        if (!tm_truthy(v)) tm_error("Transmog Armory capability unavailable: %s", keys[i]);
        tm_sets(parts, keys[i], v);
    }
    return parts;
}
FN(ArmoryHostM) { RET1(ArmoryHost(env)); }

FN(PrivateScopeM)
{
    tv context = ARG(1), fn = ARG(2);
    if (!tm_truthy(tm_gets(context, "private_override"))) return tm_call(fn, argc > 3 ? argc - 3 : 0, argv + 3, rets);
    tv p = ArmoryHost(env);
    tv catalog = tm_gets(p, "catalog");
    if (!tm_truthy(tm_gets(catalog, "result")) && tm_isfn(tm_gets(catalog, "update"))) TM_CALL0(tm_gets(catalog, "update"));
    tv result = tm_gets(catalog, "result");
    CHECKS(tm_truthy(result), "Open Armor once to finish catalog verification, then retry");
    BindPrivateSession(env, context, result, tm_gets(p, "st"));
    tv args[TM_MAXRET + 3];
    int n = 0;
    args[n++] = context, args[n++] = result, args[n++] = fn;
    for (int i = 3; i < argc && n < TM_MAXRET + 3; i++) args[n++] = argv[i];
    tv r[TM_MAXRET];
    int nr = DK_PrivateTransmog_call(n, args, r);
    (void)nr;
    tv op = r[0];
    BindPrivateSession(env, context, result, tm_gets(p, "st"));
    Report(env, "test.transmog_ownership_checks", B(0));
    RET1(X1(DK_PrivateTransmog_operation, context, result, op));
}

FN(ShutdownM)
{
    tv r = L("registered");
    /* Restore the adapter's normal hooks before our runtime disappears. */
    if (tm_truthy(r))
    {
        TM_M0(tm_gets(r, "adapter"), "shutdown");
        /* Modern Transmog owns a smaller acknowledgement record. */
        tv api = tm_gets(r, "api");
        if (tm_truthy(api))
        {
            if (tm_eq(tm_gets(api, "find"), tm_gets(r, "find"))) tm_sets(api, "find", tm_gets(r, "original_find"));
            tv profiles = tm_gets(r, "profiles");
            for (size_t i = tm_len(profiles); i >= 1; i--)
                if (tm_eq(tm_geti(profiles, (double)i), tm_gets(r, "profile"))) { tm_remove(profiles, (double)i); break; }
        }
    }
    tv discovery = L("discovery");
    if (tm_truthy(discovery) && tm_eq(tm_gets(tm_gets(discovery, "api"), "find"), tm_gets(discovery, "find")))
        tm_sets(tm_gets(discovery, "api"), "find", tm_gets(discovery, "original_find"));
    TM_PAIRS(L("private_hosts"), host, saved)
        if (tm_eq(tm_gets(host, "prepare"), tm_gets(saved, "wrapper"))) tm_sets(host, "prepare", tm_gets(saved, "original"));
    tv restores = tm_keys(L("private_sessions"));
    TM_IPAIRS(restores, i, restore) TM_CALL0(restore);
    LS("private_hosts", tm_tab()), LS("private_sessions", tm_tab());
    LS("discovery", NIL);
    LS("registered", NIL);
    RET0();
}

/* Other addons/loader wrappers may exceed Transmog's global update traversal limits. Use our actual tick, preserving
 * its normal finder and all subsequent interface checks and adapter lifecycle. */
FN(DiscoveryFind)
{
    tv candidate = ARG(0), candidate_state = ARG(1);
    if (tm_eq(candidate_state, tm_gets(env, "state"))) return tm_call(tm_gets(env, "original_find"), 2, A(tm_gets(env, "root"), tm_gets(env, "state")), rets);
    return tm_call(tm_gets(env, "original_find"), 2, A(candidate, candidate_state), rets);
}

static tv StripPosition(tv message) { return tm_gsub(tm_tostring(message), S("^.-:%d+: "), S(""), -1, NULL); }

typedef struct StepArgs { tv env, peer, root, state; } StepArgs;
static void StepBody(void* u)
{
    StepArgs* a = (StepArgs*)u;
    tv env = a->env, peer = a->peer, root = a->root, state = a->state;
    CHECKS(tm_istab(peer), "Unsupported Transmog runtime");
    tv adapter = tm_gets(peer, "diverkit_compat");
    if (!tm_truthy(adapter))
    {
        if (!tm_eqs(tm_gets(peer, "version"), "0.1.3") && !tm_eqs(tm_gets(peer, "version"), "0.1.5"))
        {
            Status(env, "unsupported", S("Transmog compatibility interface unavailable"));
            return;
        }
        Status(env, "waiting", S("Transmog is initializing"));
        return;
    }
    tv discovery = L("discovery"), registered = L("registered");
    if (tm_truthy(discovery) && tm_eq(tm_gets(discovery, "peer"), peer) && tm_eq(tm_gets(discovery, "adapter"), adapter))
    {
        if (tm_eqs(tm_gets(adapter, "status"), "unsupported"))
            Status(env, "unsupported", tm_or(tm_gets(adapter, "detail"), tm_or(tm_gets(adapter, "reason"), S("Transmog rejected the preset interface"))));
        else Status(env, "waiting", CAT(S("Transmog adapter: "), tm_tostring(tm_gets(adapter, "status"))));
        return;
    }
    if (tm_truthy(registered) && tm_eq(tm_gets(registered, "peer"), peer) && tm_eq(tm_gets(registered, "adapter"), adapter))
    {
        if (tm_eqs(tm_gets(adapter, "status"), "unsupported"))
        {
            tv r[TM_MAXRET];
            tm_call(tm_gets(tm_gets(registered, "api"), "supported"), 2, A(dk_model_table(), dk_apply_table()), r);
            Status(env, "unsupported", CAT(S("Transmog rejected DiverKit interfaces: "), tm_tostring(tm_or(r[1], r[0]))));
            return;
        }
        Status(env, "waiting", CAT(S("Transmog adapter: "), tm_tostring(tm_gets(adapter, "status"))));
        return;
    }
    CHECKS(tm_istab(adapter) && !tm_eqs(tm_gets(adapter, "status"), "attached"), "Another Transmog adapter is already attached");
    tv api = Upvalue(tm_gets(adapter, "step"), "M");
    CHECKS(tm_istab(api) && tm_isfn(tm_gets(api, "find")) && tm_isfn(tm_gets(api, "supported")), "Transmog adapter interface unavailable");
    CHECKS(tm_isfn(root) && tm_istab(state), "DiverKit attachment target unavailable");
    if (tm_isfn(tm_gets(adapter, "after_update")) && tm_isnil(tm_gets(api, "fingerprint")))
    {
        /* 0.1.5 owns attachment and writes the shared `registered` cell after checking our acknowledgement and
         * data-only contracts. Do not pre-fill that cell or add a legacy fingerprint profile. */
        CHECKS(tm_isnil(registered), "Transmog acknowledgement already owned");
        CHECKS(tm_isfn(tm_gets(adapter, "shutdown")), "Transmog cleanup interface unavailable");
        if (tm_eqs(tm_gets(adapter, "status"), "unsupported")) TM_M0(adapter, "shutdown");
        tv binding = TM_CALL(tm_gets(api, "find"), root, state);
        CHECKS(tm_truthy(binding), "Transmog cannot recognize the DiverKit handler");
        CHECKS(tm_eq(tm_gets(binding, "tick"), root) && tm_eq(tm_gets(binding, "state"), state) && tm_eq(tm_gets(binding, "model"), dk_model_table()) &&
                   tm_eq(tm_gets(binding, "apply"), dk_apply_table()) && tm_isfn(tm_gets(binding, "raw_capture")),
               "Transmog discovery contract changed");
        tv r[TM_MAXRET];
        tm_call(tm_gets(api, "supported"), 2, A(dk_model_table(), dk_apply_table()), r);
        if (!tm_istrue(r[0])) tm_throw(CAT(S("Transmog preset contract: "), tm_tostring(r[1])));
        tv original_find = tm_gets(api, "find");
        tv find = tm_fn_arity(tm_fn(DiscoveryFind, T("state", state, "root", root, "original_find", original_find)), 2, 0);
        LS("discovery", T("peer", peer, "adapter", adapter, "api", api, "original_find", original_find, "find", find));
        tm_sets(api, "find", find);
        Report(env, "transmog.version", tm_gets(peer, "version"));
        Report(env, "transmog.build", tm_gets(peer, "build"));
        Status(env, "negotiating", NIL);
        return;
    }
    CHECKS(tm_eqs(tm_gets(peer, "version"), "0.1.3") && tm_eqs(tm_gets(peer, "build"), "fc6acbc4f740e237") && tm_isfn(tm_gets(api, "fingerprint")),
           "Unsupported legacy Transmog adapter");
    /* These are the adapter's actual embedded-LuaJIT prototypes in 0.1.3. */
    static const struct { const char* name; const char* hash; } expected[4] = {
        {"supported", "abcd1448"}, {"attach", "be5edc5d"}, {"new", "a82ab6fb"}, {"find", "b6962718"}};
    for (int i = 0; i < 4; i++)
        if (!tm_eqs(TM_CALL(tm_gets(api, "fingerprint"), tm_gets(api, expected[i].name)), expected[i].hash)) tm_error("Unrecognized Transmog adapter: %s", expected[i].name);
    tv profiles = Upvalue(tm_gets(api, "supported"), "supported");
    CHECKS(tm_istab(profiles) && tm_len(profiles) == 4, "Unexpected Transmog compatibility registry");
    tv profile = T("name", CAT(S("DiverKit "), S(DK_BUILD)), "interfaces", tm_tab());
    tv originals = L("originals");
    for (int g = 0; g < 2; g++)
    {
        const char* group = g == 0 ? "MODEL_HASHES" : "APPLY_HASHES";
        tv current = g == 0 ? dk_model_table() : dk_apply_table();
        tv list = tm_tab();
        tm_sets(tm_gets(profile, "interfaces"), group, list);
        const char* const* names = g == 0 ? kModelHashes : kApplyHashes;
        int n = g == 0 ? 6 : 7;
        for (int i = 0; i < n; i++)
        {
            tv orig = tm_gets(tm_gets(originals, group), names[i]);
            if (!tm_eq(tm_gets(current, names[i]), orig)) tm_error("DiverKit interface already modified: %s", names[i]);
            tv print = TM_CALL(tm_gets(api, "fingerprint"), orig);
            if (!tm_truthy(print)) tm_error("Cannot fingerprint %s", names[i]);
            tm_sets(list, names[i], print);
        }
    }
    CHECKS(tm_isfn(root) && tm_istab(state), "DiverKit attachment target unavailable");
    tv original_find = tm_gets(api, "find");
    tv find = tm_fn_arity(tm_fn(DiscoveryFind, T("state", state, "root", root, "original_find", original_find)), 2, 0);
    tm_push(profiles, profile);
    tm_sets(api, "find", find);
    LS("registered", T("peer", peer, "adapter", adapter, "api", api, "original_find", original_find, "find", find, "profiles", profiles, "profile", profile));
    /* Let Transmog perform its own normal inspection/attachment on its update. */
    if (tm_eqs(tm_gets(adapter, "status"), "unsupported")) tm_sets(adapter, "status", S("waiting"));
    Status(env, "registered", NIL);
}

FN(StepM)
{
    double now = tm_num(ARG(1));
    tv root = ARG(2), state = ARG(3);
    if (now < tm_num(L("next_check"))) RET0();
    LS("next_check", N(now + 1000));
    tv peer = tm_gets(tm_G(), "HD2Transmog");
    if (tm_isnil(peer)) { Status(env, "absent", NIL); RET0(); }
    if (Attached(env))
    {
        PrivateHost(env, Upvalue(tm_gets(tm_gets(L("registered"), "adapter"), "step"), "host"));
        Status(env, "attached", NIL);
        RET0();
    }
    StepArgs a = {env, peer, root, state};
    tv why;
    if (!tm_pcallc(StepBody, &a, &why)) Status(env, "unsupported", StripPosition(why));
    RET0();
}

TM_EXPORT(DK_Transmog_new)
{
    tv report = ARG(0);
    tv self = tm_tab();
    tv originals = tm_tab();
    for (int g = 0; g < 2; g++)
    {
        tv api = g == 0 ? dk_model_table() : dk_apply_table();
        tv list = tm_tab();
        tm_sets(originals, g == 0 ? "MODEL_HASHES" : "APPLY_HASHES", list);
        const char* const* names = g == 0 ? kModelHashes : kApplyHashes;
        int n = g == 0 ? 6 : 7;
        for (int i = 0; i < n; i++) tm_sets(list, names[i], tm_gets(api, names[i]));
    }
    /* M.new's locals, shared by its closures */
    tv cells = T("self", self, "report", report, "originals", originals, "next_check", N(0), "private_hosts", tm_tab(), "private_sessions", tm_tab());
    tm_sets(cells, "private_host", tm_uvfn(PrivateHostFn, cells, "private_hosts,report"));
    tm_sets(cells, "status", tm_uvfn(StatusFn, cells, "self,last_status,report"));
    tm_sets(self, "attached", tm_fn_arity(tm_uvfn(AttachedM, cells, "registered,private_host"), 1, 0));
    tm_sets(self, "ready", tm_fn_arity(tm_uvfn(ReadyM, cells, "registered,private_host"), 1, 0));
    tm_sets(self, "armory_active", tm_fn_arity(tm_uvfn(ArmoryActiveM, cells, "registered"), 1, 0));
    tm_sets(self, "armory_host", tm_fn_arity(tm_uvfn(ArmoryHostM, cells, "registered,private_hosts"), 1, 0));
    tm_sets(self, "private_scope", tm_fn_arity(tm_uvfn(PrivateScopeM, cells, "report,private_sessions"), 3, 1));
    tm_sets(self, "shutdown", tm_fn_arity(tm_uvfn(ShutdownM, cells, "registered,discovery,private_hosts,private_sessions"), 1, 0));
    tm_sets(self, "step", tm_fn_arity(tm_uvfn(StepM, cells, "next_check,status,registered,private_host,discovery,report,originals"), 4, 0));
    RET1(self);
}
