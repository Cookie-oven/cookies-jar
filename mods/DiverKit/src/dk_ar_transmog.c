/* ArmoryTransmog (original lines 5110-5446): equipment-only Armory coordinator. Transmog owns composition,
 * release/re-equip, passive verification and persistence; this bridge owns only the proven native Armory
 * candidate/commit path. No deployment card or booster operations here.
 *
 * Differences forced by C: the bridge's `observations` was a weak-keyed table; here a plain table (an observation
 * lives as long as the bridge). pairs() order: the `profile_request.*` checks go helmet_id, cape_id, body_type (the
 * order the original wrote; LuaJIT's hash order differs between processes); the donor search walks the catalog in
 * the runtime's pairs order (array part, then insertion order), as the original walked it in LuaJIT's. */
#include "dk_ar.h"

#include <string.h>

static int SameRecipe(tv a, tv b)
{
    if (!tm_truthy(a) || !tm_truthy(b)) return !tm_truthy(a) && !tm_truthy(b);
    static const char* keys[6] = {"version", "label", "appearance_id", "stats_id", "passive_variant_id", "variant_id"};
    for (int i = 0; i < 6; i++)
        if (!tm_eq(tm_gets(a, keys[i]), tm_gets(b, keys[i]))) return 0;
    return 1;
}

static void Functions(tv value, const char* const* names, int n, const char* label)
{
    if (!tm_istab(value)) tm_error("%s unavailable", label);
    for (int i = 0; i < n; i++)
        if (!tm_isfn(tm_gets(value, names[i]))) tm_error("%s.%s unavailable", label, names[i]);
}

static tv Read1(tv at, double n) { return tm_assert(dk_read(at, n), NIL); } /* assert(context.api.read(at, n)) */

/* ==== M.bridge ====================================================================================================== */
/* env Bv = {context, player, catalog, guard, report, token, initial, native, observations} */
static tv Current(tv Bv)
{
    tv context = tm_gets(Bv, "context");
    if (!tm_istrue(TM_CALL0(tm_gets(Bv, "guard")))) tm_error("Transmog Armory context changed");
    if (!dk_ar_compat_ok(context)) tm_error("Game compatibility evidence changed");
    tv r[TM_MAXRET];
    XN(DK_Armory_identity, r, context);
    tv live = r[0], info = r[1];
    if (!(tm_eq(live, tm_gets(Bv, "token")) && tm_eq(tm_gets(info, "player"), tm_gets(tm_gets(Bv, "initial"), "player"))))
        tm_error("Armory closed or player changed");
    if (!tm_eq(dk_read(N(tm_num(tm_gets(info, "owner")) + 0x34), 1), SL("\0", 1))) tm_error("Close the equipment selector first");
    return info;
}

static tv Str(tv v) { return tm_tostring(v); }

static int Sample(tv Bv, int argc, const tv* argv, tv* rets)
{
    tv context = tm_gets(Bv, "context");
    tv info = Current(Bv);
    tv spans = tm_tab();
    double owner = tm_num(tm_gets(info, "owner")), profile = tm_num(tm_gets(info, "profile"));
    double at[5] = {owner + 0x38, owner + 0x64, owner + 0x90, profile + 0x14c, profile + 0x40}, n[5] = {44, 44, 12, 44, 12};
    for (int i = 0; i < 5; i++) tm_push(spans, T("at", N(at[i]), "n", N(n[i]), "bytes", Read1(N(at[i]), n[i])));
    tv captured = X1(DK_Armory_capture, context);
    tv r[TM_MAXRET];
    tm_method(tm_gets(Bv, "player"), "sample", 0, NULL, r);
    tv actor = r[0], why = r[1];
    tm_assert(actor, tm_or(why, S("Transmog player unavailable")));
    if (!(tm_eq(tm_gets(actor, "local_player_id"), tm_gets(info, "player")) && tm_isfn(tm_gets(actor, "verify")))) tm_error("Transmog player changed");
    tv other = tm_tab();
    static const char* keys[10] = {"primary", "pistol", "grenade", "helmet", "cape", "body_type", "voice_pack", "victory_pose", "title", "player_card"};
    for (int i = 0; i < 10; i++) tm_push(other, CAT(S(keys[i]), S("="), Str(tm_gets(captured, keys[i]))));
    tm_push(other, dk_json_encode(tm_gets(captured, "vehicle_skins")));
    tv body_enum = X1(DK_Character_body_enum, context, tm_gets(captured, "body_type"));
    tv pending_fields = dk_json_array(NIL);
    tv request = tm_assert(tm_gets(actor, "request"), NIL), current = tm_assert(tm_gets(actor, "current"), NIL);
    static const char* acc[3] = {"body_type", "helmet_id", "cape_id"};
    tv values[2] = {request, current};
    for (int v = 0; v < 2; v++)
        for (int k = 0; k < 3; k++) tm_push(other, Str(tm_gets(values[v], acc[k])));
    for (int k = 0; k < 3; k++)
        if (!tm_eq(tm_gets(request, acc[k]), tm_gets(current, acc[k]))) tm_push(pending_fields, CAT(S("request_cache."), S(acc[k])));
    /* A profile with different accessories may re-dress the actor at commit. */
    const char* pk[3] = {"helmet_id", "cape_id", "body_type"};
    tv pv[3] = {dk_ar_ident(tm_gets(captured, "helmet")), dk_ar_ident(tm_gets(captured, "cape")), body_enum};
    for (int k = 0; k < 3; k++)
        if (!tm_isnil(pv[k]) && !tm_eq(tm_gets(request, pk[k]), pv[k])) tm_push(pending_fields, CAT(S("profile_request."), S(pk[k])));
    if (tm_isnil(tm_gets(actor, "session_key"))) tm_error("Transmog player session unavailable");
    tv token = tm_gets(Bv, "token");
    tv armor_id = dk_ar_ident(tm_gets(captured, "armor"));
    tv state = T("session", CAT(token, S(":"), Str(tm_gets(actor, "session_key"))), "other_key", tm_tconcat(other, "|", 1, -1), "pending_nonarmor",
                 B(tm_len(pending_fields) > 0), "controller_armor_id", armor_id, "profile_armor_id", armor_id, "request_armor_id",
                 tm_gets(actor, "request_armor_id"), "cache_armor_id", tm_gets(actor, "cache_armor_id"), "cache_passive", tm_gets(actor, "cache_passive_enum"));
    if (!tm_istrue(TM_CALL0(tm_gets(actor, "verify")))) tm_error("Transmog player changed during observation");
    Current(Bv);
    TM_IPAIRS(spans, i, s)
    {
        if (!tm_eq(dk_read(tm_gets(s, "at"), tm_num(tm_gets(s, "n"))), tm_gets(s, "bytes"))) tm_error("Armory changed during observation");
    }
    RET2(state, T("info", info, "captured", captured, "actor", actor, "spans", spans, "body_enum", body_enum, "pending_fields", pending_fields));
}

static int BSnapshot(tv Bv, int argc, const tv* argv, tv* rets)
{
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(Sample, Bv), 0, NULL, r, &n))
    {
        /* return nil, reason(state): reason is a gsub, so its count is the third result */
        int count;
        tv why = tm_gsub(tm_tostring(r[0]), S("^.-:%d+: "), S(""), -1, &count);
        RET3(NIL, why, N(count));
    }
    tv state = r[0], proof = r[1];
    tv expected = tm_tab();
    TM_PAIRS(state, k, v) tm_set(expected, k, v);
    tm_sets(proof, "expected", expected);
    tm_set(tm_gets(Bv, "observations"), state, proof);
    RET1(state);
}

static int Verify(tv Bv, tv state)
{
    tv proof = tm_istab(state) ? tm_get(tm_gets(Bv, "observations"), state) : NIL;
    if (!tm_truthy(proof)) return 0;
    tv expected = tm_gets(proof, "expected");
    TM_PAIRS(expected, k, v) if (!tm_eq(tm_get(state, k), v)) return 0;
    TM_PAIRS(state, k, v) if (!tm_eq(tm_get(expected, k), v)) return 0;
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(Sample, Bv), 0, NULL, r, &n)) return 0;
    tv live = r[0];
    TM_PAIRS(expected, k, v) if (!tm_eq(tm_get(live, k), v)) return 0;
    TM_IPAIRS(tm_gets(proof, "spans"), i, s)
    {
        if (!tm_eq(dk_read(tm_gets(s, "at"), tm_num(tm_gets(s, "n"))), tm_gets(s, "bytes"))) return 0;
    }
    return tm_istrue(TM_CALL0(tm_gets(tm_gets(proof, "actor"), "verify")));
}
static int BVerify(tv Bv, int argc, const tv* argv, tv* rets) { RET1(B(Verify(Bv, ARG(0)))); }

static int BDiagnostics(tv Bv, int argc, const tv* argv, tv* rets)
{
    tv state = ARG(0);
    tv proof = tm_assert(tm_istab(state) ? tm_get(tm_gets(Bv, "observations"), state) : NIL, S("Unrecognized Transmog observation"));
    tv captured = tm_gets(proof, "captured"), actor = tm_gets(proof, "actor");
    tv profile = T("body_type_id", tm_gets(captured, "body_type"), "body_type", tm_gets(proof, "body_enum"), "helmet_id",
                   dk_ar_ident(tm_gets(captured, "helmet")), "cape_id", dk_ar_ident(tm_gets(captured, "cape")), "armor_id",
                   dk_ar_ident(tm_gets(captured, "armor")));
    RET1(T("pending_nonarmor", tm_gets(tm_gets(proof, "expected"), "pending_nonarmor"), "pending_fields", tm_gets(proof, "pending_fields"), "profile",
           profile, "request", tm_gets(actor, "request"), "cache", tm_gets(actor, "current"), "armor_pending",
           B(!tm_eq(tm_gets(actor, "request_armor_id"), tm_gets(actor, "cache_armor_id")))));
}

static int VerifyOwned(tv Bv, tv ids)
{
    if (!tm_istrue(TM_CALL0(tm_gets(Bv, "guard")))) return 0;
    return tm_istrue(TM_CALL(tm_gets(tm_gets(Bv, "catalog"), "verify_owned"), ids));
}
static int BVerifyOwned(tv Bv, int argc, const tv* argv, tv* rets) { RET1(B(VerifyOwned(Bv, ARG(0)))); }

static int BOwnedArmors(tv Bv, int argc, const tv* argv, tv* rets)
{
    tv catalog = tm_gets(Bv, "catalog");
    tv ids = tm_tab();
    tv native_owned = tm_gets(catalog, "native_owned");
    tv source = tm_truthy(native_owned) ? native_owned : tm_gets(catalog, "owned");
    tv records = tm_gets(catalog, "records"), registered = tm_gets(catalog, "registered"), donors = tm_gets(catalog, "thumbnail_donors");
    TM_PAIRS(source, id, owned)
    {
        tv record = tm_get(records, id);
        tv managed = tm_truthy(registered) ? tm_get(registered, id) : registered;
        if (!tm_truthy(managed)) managed = tm_truthy(donors) ? tm_get(donors, id) : donors;
        tv caps[1];
        if (tm_istrue(owned) && tm_isstr(id) && tm_matchc(id, "^armor:%x%x%x%x%x%x%x%x$", caps) && tm_truthy(record) &&
            tm_numeq(tm_gets(record, "category"), 0) &&
            (!tm_truthy(managed) || (tm_truthy(native_owned) && tm_istrue(tm_get(native_owned, id)))))
            tm_push(ids, id);
    }
    tm_sort(ids, NULL, NULL);
    RET1(ids);
}

/* commit_owned's state: Cs = {Bv, id, state, proof, record, at, before, value, attempted, wrote, info} */
static int CommitBody(tv Cs, int argc, const tv* argv, tv* rets)
{
    tv Bv = tm_gets(Cs, "Bv");
    tv context = tm_gets(Bv, "context"), native = tm_gets(Bv, "native");
    tv id = tm_gets(Cs, "id"), proof = tm_gets(Cs, "proof"), record = tm_gets(Cs, "record");
    tv at = tm_gets(Cs, "at"), info = tm_gets(Cs, "info");
    if (!tm_eq(tm_gets(Cs, "value"), tm_gets(record, "item_id")))
    {
        tm_sets(Cs, "wrote", B(1));
        TM_CALL(tm_gets(native, "write_gear"), at, tm_gets(Cs, "before"), tm_gets(record, "item_id"));
    }
    Current(Bv);
    if (!VerifyOwned(Bv, ARR(id))) tm_error("Transmog ownership changed before commit");
    tv desired = Read1(at, 4);
    if (!tm_eq(dk_u32(desired, 0), tm_gets(record, "item_id"))) tm_error("Armory candidate armor changed");
    double owner = tm_num(tm_gets(info, "owner"));
    TM_IPAIRS(tm_gets(proof, "spans"), i, s)
    {
        tv expected = tm_gets(s, "bytes");
        if (tm_num(tm_gets(s, "at")) == owner + 0x64) expected = CAT(tm_sub(expected, 1, 12), desired, tm_sub1(expected, 17));
        if (!tm_eq(dk_read(tm_gets(s, "at"), tm_num(tm_gets(s, "n"))), expected)) tm_error("Armory inputs changed before Transmog commit");
    }
    /* This is the same commit already used by ordinary Armory presets. Transmog may intentionally re-equip a carrier
     * after recomposition. */
    tm_sets(Cs, "attempted", B(1));
    TM_CALL(tm_gets(native, "armory_commit"), tm_gets(info, "owner"), B(0));
    tv after = X1(DK_Armory_capture, context);
    if (!tm_eq(dk_ar_ident(tm_gets(after, "armor")), id)) tm_error("Armory Transmog commit was not confirmed");
    tv mask = AR_MODEL("mask", NIL, S("apply"));
    tm_sets(mask, "armor", B(0));
    tm_sets(mask, "primary", B(0));
    tv captured = tm_gets(proof, "captured");
    if (!(tm_len(AR_APPLY("differences", captured, after, mask)) == 0 && tm_eq(tm_gets(after, "primary"), tm_gets(captured, "primary")) &&
          tm_truthy(X1(DK_VehicleSkins_same, tm_gets(after, "vehicle_skins"), tm_gets(captured, "vehicle_skins")))))
        tm_error("Transmog commit changed other equipment");
    Current(Bv);
    TM_CALL(tm_gets(Bv, "report"), S("armory.transmog.commit"), id);
    return 0;
}

static int BCommitOwned(tv Bv, int argc, const tv* argv, tv* rets)
{
    tv id = ARG(0), state = ARG(1);
    tv context = tm_gets(Bv, "context"), catalog = tm_gets(Bv, "catalog");
    tv proof = tm_assert(tm_istab(state) ? tm_get(tm_gets(Bv, "observations"), state) : NIL, S("Unrecognized Transmog observation"));
    if (!(Verify(Bv, state) && !tm_truthy(tm_gets(state, "pending_nonarmor")))) tm_error("Armory equipment changed before Transmog apply");
    tv record = tm_get(tm_gets(catalog, "records"), id);
    if (!(tm_truthy(record) && tm_numeq(tm_gets(record, "category"), 0) && tm_isnum(tm_gets(record, "item_id")) &&
          tm_eq(id, TM_FORMAT("armor:%08x", tm_gets(record, "item_id")))))
        tm_error("Invalid Transmog armor record");
    if (!(tm_istrue(tm_get(tm_gets(catalog, "owned"), id)) && VerifyOwned(Bv, ARR(id)))) tm_error("Transmog armor ownership changed");
    tv info = Current(Bv);
    tv at = N(tm_num(tm_gets(info, "owner")) + 0x70);
    tv before = Read1(at, 4);
    tv value = dk_u32(before, 0);
    tv captured = tm_gets(proof, "captured");
    if (!(tm_eq(dk_ar_ident(tm_gets(captured, "armor")), tm_gets(state, "controller_armor_id")) &&
          tm_eq(value, tm_tonumber_base(tm_sub1(tm_gets(captured, "armor"), 3), 16))))
        tm_error("Armory armor changed before commit");
    tv Cs = T("Bv", Bv, "id", id, "state", state, "proof", proof, "record", record, "at", at, "before", before, "value", value, "attempted",
              B(0), "wrote", B(0), "info", info);
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(CommitBody, Cs), 0, NULL, r, &n))
    {
        tv why = r[0];
        if (tm_truthy(tm_gets(Cs, "wrote")) && !tm_truthy(tm_gets(Cs, "attempted")) && tm_eq(X1(DK_Armory_identity, context), tm_gets(Bv, "token")))
        {
            tv bytes = dk_read(at, 4);
            if (tm_truthy(bytes) && tm_eq(dk_u32(bytes, 0), tm_gets(record, "item_id")))
            {
                tv rr[TM_MAXRET];
                int nn;
                if (!tm_pcall(tm_gets(tm_gets(Bv, "native"), "write_gear"), 3, A(at, bytes, value), rr, &nn))
                    TM_CALL(tm_gets(Bv, "report"), S("armory.transmog.restore_error"), rr[0]);
            }
        }
        tm_throw(why);
    }
    RET1(B(1));
}

TM_EXPORT(DK_ArmoryTransmog_bridge)
{
    tv context = ARG(0), player = ARG(1), catalog = ARG(2), guard = ARG(3), report = ARG(4);
    static const char* sample[1] = {"sample"}, *verify[1] = {"verify_owned"}, *write[1] = {"write_gear"};
    Functions(player, sample, 1, "Transmog player");
    Functions(catalog, verify, 1, "Transmog catalog");
    if (!(tm_istab(tm_gets(catalog, "records")) && tm_istab(tm_gets(catalog, "owned")))) tm_error("Transmog armor records unavailable");
    tv r[TM_MAXRET];
    XN(DK_Armory_identity, r, context);
    tv token = r[0], initial = r[1];
    if (!tm_truthy(token)) tm_error("Open the Armory first");
    tv native = AR_APPLY("bind", context);
    Functions(native, write, 1, "Armory commit");
    if (!tm_isfn(tm_gets(native, "armory_commit"))) tm_error("Armory commit unavailable");
    tv Bv = T("context", context, "player", player, "catalog", catalog, "guard", guard, "report", report, "token", token, "initial", initial,
              "native", native, "observations", tm_tab());
    tv out = T("capabilities", T("commit_verified", B(1), "cache_layout_verified", B(1)));
    tm_sets(out, "snapshot", tm_fn(BSnapshot, Bv));
    tm_sets(out, "verify", tm_fn(BVerify, Bv));
    tm_sets(out, "diagnostics", tm_fn(BDiagnostics, Bv));
    tm_sets(out, "verify_owned", tm_fn(BVerifyOwned, Bv));
    tm_sets(out, "owned_armors", tm_fn(BOwnedArmors, Bv));
    tm_sets(out, "commit_owned", tm_fn(BCommitOwned, Bv));
    RET1(out);
}

/* ==== prepare ======================================================================================================= */
/* env P = {context, gate, target, report, p, token, result, record, request, intent, id, logical, session, begun, bridge} */
static int Identity(tv P)
{
    tv context = tm_gets(P, "context"), p = tm_gets(P, "p"), peer = tm_gets(p, "peer");
    return tm_truthy(TM_M0(tm_gets(P, "gate"), "attached")) && tm_eq(tm_gets(tm_G(), "HD2Transmog"), peer) &&
           tm_eq(tm_gets(peer, "diverkit_compat"), tm_gets(p, "adapter")) && tm_eq(X1(DK_Armory_identity, context), tm_gets(P, "token"));
}

static void Idle(tv P)
{
    if (!Identity(P)) tm_error("Transmog Armory context changed");
    tv p = tm_gets(P, "p");
    tv st = tm_gets(p, "st");
    tv session = tm_gets(st, "session"), flow = tm_gets(st, "flow");
    int busy = tm_truthy(tm_gets(tm_gets(p, "store"), "locked")) || tm_truthy(TM_CALL0(tm_gets(p, "patch_active"))) ||
               tm_truthy(tm_gets(tm_gets(p, "startup"), "active")) || (tm_truthy(session) && tm_truthy(TM_M0(session, "busy"))) ||
               (tm_truthy(flow) && tm_truthy(TM_M0(flow, "is_open")));
    if (busy) tm_error("Finish the current Transmog operation first");
}

static void Validate(tv P)
{
    tv context = tm_gets(P, "context"), p = tm_gets(P, "p"), result = tm_gets(P, "result");
    tv record = tm_gets(P, "record"), intent = tm_gets(P, "intent"), request = tm_gets(P, "request"), id = tm_gets(P, "id");
    tv EquippedState = tm_gets(p, "EquippedState");
    if (!(Identity(P) && tm_eq(tm_gets(tm_gets(p, "catalog"), "result"), result))) tm_error("Transmog catalog or Armory context changed");
    if (tm_truthy(record))
        if (!tm_truthy(TM_CALL(tm_gets(EquippedState, "matches"), intent, tm_gets(tm_gets(p, "store"), "domain"), id, tm_gets(result, "context"))))
            tm_error("Saved Transmog variant was removed or changed; save the DiverKit preset again");
    if (tm_truthy(tm_gets(P, "logical")))
        if (!tm_eq(TM_CALL(tm_gets(EquippedState, "resolve_target"), intent, tm_gets(result, "context")), id)) tm_error("Saved clothing binding changed");
    tv r[TM_MAXRET];
    tm_call(tm_gets(tm_gets(tm_gets(p, "mods"), "AppearancePatch"), "compatible"), 2, A(result, request), r);
    tm_assert(B(tm_istrue(r[0])), r[1]);
    tv donors = tm_tab();
    static const char* fields[3] = {"appearance_id", "stats_id", "passive_variant_id"};
    tv catalog = tm_gets(result, "catalog"), owned = tm_gets(result, "owned");
    for (int f = 0; f < 3; f++)
    {
        tv donor = NIL;
        TM_PAIRS(catalog, kit_id, kit)
        {
            tv caps[1];
            if (tm_truthy(tm_get(owned, kit_id)) && tm_eq(tm_gets(kit, fields[f]), tm_gets(request, fields[f])) &&
                (f == 0 || !tm_matchc(kit_id, "^clothing:", caps)))
            {
                donor = kit_id;
                break;
            }
        }
        if (!tm_truthy(donor)) tm_error("A saved armor component is no longer owned");
        tm_push(donors, donor);
    }
    tm_call(tm_gets(result, "verify_owned"), 1, A(donors), r);
    if (!tm_istrue(r[0]))
    {
        if (tm_truthy(tm_gets(context, "private_override")))
            tm_throw(CAT(S("Transmog catalog verification failed: "), tm_tostring(tm_or(r[1], S("see the private log")))));
        tm_error("Armor ownership changed");
    }
}

static int GuardFn(tv P, int argc, const tv* argv, tv* rets)
{
    RET1(B(Identity(P) && tm_eq(tm_gets(tm_gets(tm_gets(P, "p"), "catalog"), "result"), tm_gets(P, "result"))));
}

static int OpBegin(tv P, int argc, const tv* argv, tv* rets)
{
    tv now = ARG(0);
    if (tm_truthy(tm_gets(P, "begun"))) tm_error("Transmog operation already started");
    Idle(P);
    Validate(P);
    tv session = tm_gets(P, "session");
    if (!tm_eq(tm_gets(tm_gets(tm_gets(P, "p"), "st"), "session"), session)) tm_error("Transmog apply session changed");
    tv intent = tm_gets(P, "intent");
    tv r[TM_MAXRET];
    tm_method(session, "external_begin", 5,
              A(tm_truthy(intent) ? tm_or(tm_gets(intent, "label"), NIL) : NIL, tm_gets(P, "request"), now, tm_gets(P, "bridge"),
                B(!tm_truthy(tm_gets(P, "record")))),
              r);
    tm_sets(P, "begun", B(tm_istrue(r[0])));
    RET2(r[0], r[1]);
}

static int OpPoll(tv P, int argc, const tv* argv, tv* rets)
{
    tv now = ARG(0);
    if (!tm_truthy(tm_gets(P, "begun"))) tm_error("Transmog operation did not start");
    tv session = tm_gets(P, "session"), p = tm_gets(P, "p");
    if (!(Identity(P) && tm_eq(tm_gets(tm_gets(p, "st"), "session"), session))) tm_error("Transmog Armory context changed");
    TM_M(session, "step", now);
    if (tm_eqs(tm_gets(session, "external_status"), "complete"))
    {
        tv r[TM_MAXRET];
        tm_call(tm_gets(tm_gets(p, "host"), "capture"), 1, A(tm_gets(tm_gets(P, "target"), "armor")), r);
        tv saved = r[0], error = r[1];
        if (tm_isnil(saved)) RET2(S("failed"), tm_or(error, S("Transmog armor could not be verified")));
        if (!SameRecipe(tm_gets(P, "record"), tm_truthy(saved) ? saved : NIL)) RET2(S("failed"), S("Transmog armor recipe did not verify"));
    }
    RET2(tm_gets(session, "external_status"), tm_gets(session, "external_error"));
}

static int OpCancel(tv P, int argc, const tv* argv, tv* rets)
{
    if (tm_truthy(tm_gets(P, "begun"))) TM_M(tm_gets(P, "session"), "external_cancel", ARG(0));
    return 0;
}

static int Prepare(tv env, int argc, const tv* argv, tv* rets)
{
    tv context = ARG(0), gate = ARG(1), target = ARG(2), report = ARG(3);
    tv p = TM_M0(gate, "armory_host");
    static const char* host[2] = {"capture", "active"}, *tab[1] = {"ensure_session"}, *actor[1] = {"new"}, *eq[2] = {"matches", "resolve_target"},
                      *patch[1] = {"compatible"};
    Functions(tm_gets(p, "host"), host, 2, "Transmog adapter");
    Functions(tm_gets(p, "armor_tab"), tab, 1, "Transmog Armory session");
    Functions(tm_gets(p, "actor"), actor, 1, "Transmog player factory");
    Functions(tm_gets(p, "EquippedState"), eq, 2, "Transmog saved variant");
    Functions(tm_gets(tm_gets(p, "mods"), "AppearancePatch"), patch, 1, "Transmog composition");
    if (!(tm_isfn(tm_gets(p, "patch_active")) && tm_istab(tm_gets(p, "startup")) && tm_istab(tm_gets(p, "st")) && tm_istab(tm_gets(p, "store")) &&
          tm_istab(tm_gets(p, "catalog"))))
        tm_error("Transmog Armory services unavailable");
    tv token = tm_assert(X1(DK_Armory_identity, context), S("Open the Armory first"));
    tv P = T("context", context, "gate", gate, "target", target, "report", report, "p", p, "token", token);
    Idle(P);
    tv catalog = tm_gets(p, "catalog");
    if (!tm_truthy(tm_gets(catalog, "result")) && tm_isfn(tm_gets(catalog, "update"))) TM_CALL0(tm_gets(catalog, "update"));
    tv result = tm_assert(tm_gets(catalog, "result"), S("Open Armor once to finish catalog verification, then retry"));
    tm_sets(P, "result", result);
    tv record = tm_gets(target, "transmog");
    tv id = dk_ar_ident(tm_gets(target, "armor"));
    tv request = tm_truthy(record) ? T("appearance_id", tm_gets(record, "appearance_id"), "stats_id", tm_gets(record, "stats_id"), "passive_variant_id",
                                       tm_gets(record, "passive_variant_id"), "id", tm_gets(record, "variant_id"))
                                   : tm_get(tm_gets(result, "catalog"), id);
    tm_assert(request, S("Original armor is unavailable"));
    tv caps[1];
    int logical = tm_matchc(tm_gets(request, "appearance_id"), "^clothing:", caps) != 0;
    tv intent = tm_truthy(record) ? T("label", tm_gets(record, "label"), "request", request, "target_id", id, "version", tm_gets(record, "version"),
                                      "logical_id", logical ? tm_gets(request, "appearance_id") : NIL)
                                  : record;
    tm_sets(P, "record", record), tm_sets(P, "request", request), tm_sets(P, "intent", intent), tm_sets(P, "logical", B(logical));
    if (logical)
    {
        id = tm_assert(TM_CALL(tm_gets(tm_gets(p, "EquippedState"), "resolve_target"), intent, tm_gets(result, "context")),
                       S("Saved clothing binding is unavailable"));
        if (!tm_matchc(id, "^armor:%x%x%x%x%x%x%x%x$", caps)) tm_error("Invalid clothing carrier");
        tm_sets(target, "armor", CAT(S("0x"), tm_upper(tm_sub1(id, 7))));
    }
    tm_sets(P, "id", id);
    Validate(P);
    if (tm_truthy(record) && !tm_eq(tm_gets(intent, "label"), tm_gets(record, "label")))
    {
        tv updated = tm_tab();
        TM_PAIRS(record, k, v) tm_set(updated, k, v);
        tm_sets(updated, "label", tm_gets(intent, "label"));
        record = updated;
        tm_sets(P, "record", record);
        tm_sets(target, "transmog", updated);
    }
    tv bridge = X1(DK_ArmoryTransmog_bridge, context, TM_CALL0(tm_gets(tm_gets(p, "actor"), "new")), result, tm_fn(GuardFn, P), report);
    tm_sets(P, "bridge", bridge);
    tv r[TM_MAXRET];
    tm_call(tm_gets(bridge, "snapshot"), 0, NULL, r);
    tv initial = tm_assert(r[0], r[1]);
    if (tm_truthy(tm_gets(initial, "pending_nonarmor")) || !tm_eq(tm_gets(initial, "request_armor_id"), tm_gets(initial, "cache_armor_id")))
    {
        TM_CALL(report, S("armory.transmog.wait"), TM_CALL(tm_gets(bridge, "diagnostics"), initial));
        tm_error("Wait for equipment to finish changing");
    }
    tv session = TM_M0(tm_gets(p, "armor_tab"), "ensure_session");
    static const char* sfns[4] = {"external_begin", "external_cancel", "step", "export_equipped"};
    Functions(session, sfns, 4, "Transmog apply session");
    tm_sets(P, "session", session);
    tm_sets(P, "begun", B(0));
    RET1(T("begin", tm_fn(OpBegin, P), "poll", tm_fn(OpPoll, P), "cancel", tm_fn(OpCancel, P)));
}

TM_EXPORT(DK_ArmoryTransmog_prepare)
{
    tv context = ARG(0), gate = ARG(1), target = ARG(2), report = ARG(3);
    tv prepare = tm_fn(Prepare, NIL);
    if (tm_truthy(tm_gets(context, "private_override")))
        return tm_method(gate, "private_scope", 6, A(context, prepare, context, gate, target, report), rets);
    return tm_call(prepare, 4, A(context, gate, target, report), rets);
}

/* ==== M.new ========================================================================================================= */
/* env Nv = {context, capture, report, gate, plain, others, self, op, stage, target, fields, token, started} */
static void R(tv Nv, const char* key, tv value) { TM_CALL(tm_gets(Nv, "report"), S(key), value); }

static tv Stop(tv Nv, tv message)
{
    tv op = tm_gets(Nv, "op");
    if (tm_truthy(op)) tm_pcall(tm_gets(op, "cancel"), 1, A(message), NULL, NULL);
    TM_M(tm_gets(Nv, "others"), "cancel", message);
    tm_sets(Nv, "op", NIL);
    tm_sets(Nv, "stage", NIL);
    tm_sets(tm_gets(Nv, "self"), "busy", B(0));
    R(Nv, "armory.transmog.result", S("failed"));
    R(Nv, "armory.apply.result", S("not_verified"));
    R(Nv, "armory.apply.error", message);
    return message;
}

static int OthersReport(tv Nv, int argc, const tv* argv, tv* rets)
{
    tv k = tm_gsub(ARG(0), S("^armory%.apply"), S("armory.equipment"), -1, NULL);
    TM_CALL(tm_gets(Nv, "report"), k, ARG(1));
    return 0;
}
static int OthersCapture(tv context, int argc, const tv* argv, tv* rets) { return DK_Armory_capture(1, &context, rets); }

static int NCancel(tv Nv, int argc, const tv* argv, tv* rets)
{
    tv message = ARG(1);
    if (tm_truthy(tm_gets(Nv, "op"))) RET1(Stop(Nv, CAT(S("Apply verification interrupted: "), message)));
    tv plain = tm_gets(Nv, "plain");
    tv value = TM_M(plain, "cancel", message);
    tm_sets(tm_gets(Nv, "self"), "busy", tm_gets(plain, "busy"));
    RET1(value);
}

static int StartBody(tv St, int argc, const tv* argv, tv* rets)
{
    tv Nv = tm_gets(St, "Nv");
    tv context = tm_gets(Nv, "context"), gate = tm_gets(Nv, "gate"), report = tm_gets(Nv, "report");
    tv snapshot = tm_gets(St, "snapshot"), now = tm_gets(St, "now"), mask = tm_gets(St, "mask");
    tv current = tm_assert(TM_CALL0(tm_gets(Nv, "capture")), S("Current equipment unavailable"));
    tv fields = X1(DK_ArmoryApply_fields, mask);
    tm_sets(Nv, "fields", fields);
    tv target = AR_MODEL("compose", snapshot, current, fields);
    tm_sets(Nv, "target", target);
    if (!tm_truthy(AR_MODEL("any", fields, target))) tm_error("Select at least one equipment or appearance category");
    tv custom = tm_or(tm_gets(target, "transmog"), tm_gets(current, "transmog"));
    if (!tm_truthy(custom) && tm_truthy(gate))
    {
        custom = TM_M0(gate, "attached");
        if (tm_truthy(custom)) custom = TM_M0(gate, "armory_active");
    }
    if (!tm_truthy(custom)) RET1(B(0));
    /* Validate every ordinary field before Transmog or equipment writes. */
    tv other_fields = X1(DK_ArmoryApply_fields, fields);
    tm_sets(other_fields, "armor", B(0));
    tv token = tm_assert(X1(DK_Armory_identity, context), S("Open the Armory first"));
    tm_sets(Nv, "token", token);
    int has_others = tm_truthy(AR_MODEL("any", other_fields, target));
    if (has_others) X1(DK_ArmoryApply_preflight, context, AR_APPLY("bind", context), target, X1(DK_Armory_capture, context), other_fields, report);
    tv prepared = X1(DK_ArmoryTransmog_prepare, context, gate, target, report);
    tm_sets(Nv, "op", prepared);
    tm_sets(Nv, "started", now);
    tm_sets(Nv, "stage", S(has_others ? "equipment" : "armor"));
    if (has_others)
    {
        tv r[TM_MAXRET];
        tm_method(tm_gets(Nv, "others"), "start", 3, A(target, now, other_fields), r);
        if (!tm_truthy(r[0])) tm_throw(r[1]);
    }
    tv tg = tm_gets(target, "transmog");
    R(Nv, "armory.transmog.requested", tm_truthy(tg) ? tm_gets(tg, "label") : S("original armor"));
    tm_sets(tm_gets(Nv, "self"), "busy", B(1));
    RET1(B(1));
}

static int NStart(tv Nv, int argc, const tv* argv, tv* rets)
{
    tv self = tm_gets(Nv, "self"), snapshot = ARG(1), now = ARG(2), mask = ARG(3);
    if (tm_truthy(tm_gets(self, "busy"))) RET2(B(0), S("A preset is already being applied"));
    tv St = T("Nv", Nv, "snapshot", snapshot, "now", now, "mask", mask);
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(tm_fn(StartBody, St), 0, NULL, r, &n);
    tv value = r[0];
    if (!ok)
    {
        tv message = CAT(S("Cannot apply: "), dk_ar_reason(value));
        if (tm_truthy(tm_gets(Nv, "op"))) message = Stop(Nv, CAT(S("Apply incomplete: "), dk_ar_reason(value)));
        else R(Nv, "armory.apply.error", value);
        RET2(B(0), message);
    }
    if (tm_truthy(value)) RET2(B(1), S("Applying preset..."));
    tv plain = tm_gets(Nv, "plain");
    tm_method(plain, "start", 3, A(snapshot, now, mask), r);
    tm_sets(self, "busy", tm_gets(plain, "busy"));
    RET2(r[0], r[1]);
}

static int PollBody(tv Nv, int argc, const tv* argv, tv* rets)
{
    double now = tm_num(ARG(0));
    tv context = tm_gets(Nv, "context"), op = tm_gets(Nv, "op");
    double started = tm_num(tm_gets(Nv, "started"));
    if (!(now >= started && now - started <= 20000)) tm_error("Transmog application timed out");
    if (!tm_eq(X1(DK_Armory_identity, context), tm_gets(Nv, "token"))) tm_error("Armory closed or player changed");
    if (!tm_truthy(TM_M0(tm_gets(Nv, "gate"), "attached"))) tm_error("Transmog adapter disconnected");
    tv r[TM_MAXRET];
    if (tm_eqs(tm_gets(Nv, "stage"), "equipment"))
    {
        tv others = tm_gets(Nv, "others");
        tv result = TM_M(others, "poll", N(now));
        if (tm_truthy(tm_gets(others, "busy"))) return 0;
        if (!tm_eqs(result, "Preset applied")) tm_throw(tm_or(result, S("Other equipment was not verified")));
        tm_sets(Nv, "stage", S("armor"));
    }
    if (tm_eqs(tm_gets(Nv, "stage"), "armor"))
    {
        tm_call(tm_gets(op, "begin"), 1, A(N(now)), r);
        tm_assert(r[0], r[1]);
        tm_sets(Nv, "stage", S("verify"));
    }
    tm_call(tm_gets(op, "poll"), 1, A(N(now)), r);
    tv phase = r[0], why = r[1];
    if (tm_eqs(phase, "failed")) tm_throw(tm_or(why, S("Transmog application failed")));
    if (!tm_eqs(phase, "complete")) return 0;
    tv current = tm_assert(TM_CALL0(tm_gets(Nv, "capture")), S("Current equipment unavailable"));
    tv target = tm_gets(Nv, "target"), fields = tm_gets(Nv, "fields");
    if (!(tm_len(AR_APPLY("differences", target, current, fields)) == 0 &&
          (!tm_truthy(tm_gets(fields, "vehicle_skins")) ||
           tm_truthy(X1(DK_VehicleSkins_same, tm_gets(target, "vehicle_skins"), tm_gets(current, "vehicle_skins"))))))
        tm_error("Equipment changed during Transmog application");
    tm_sets(Nv, "op", NIL);
    tm_sets(Nv, "stage", NIL);
    tm_sets(tm_gets(Nv, "self"), "busy", B(0));
    R(Nv, "armory.transmog.result", S("verified"));
    R(Nv, "armory.apply.result", S("verified"));
    R(Nv, "armory.apply.elapsed_ms", N(now - started));
    XN(DK_Armory_identity, r, context);
    tv info = r[1];
    tv plan = T("token", tm_gets(Nv, "token"), "info", info, "target", target, "fields", fields, "writes", ARR(T("key", S("armor"))));
    int n;
    int refreshed = tm_pcall(tm_export_fn(DK_ArmoryApply_refresh_preview), 3, A(context, AR_APPLY("bind", context), plan), r, &n);
    R(Nv, refreshed ? "armory.preview.result" : "armory.preview.error", r[0]);
    RET1(S("Preset applied"));
}

static int NPoll(tv Nv, int argc, const tv* argv, tv* rets)
{
    tv now = ARG(1);
    if (!tm_truthy(tm_gets(Nv, "op")))
    {
        tv plain = tm_gets(Nv, "plain");
        tv value = TM_M(plain, "poll", now);
        tm_sets(tm_gets(Nv, "self"), "busy", tm_gets(plain, "busy"));
        RET1(value);
    }
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(PollBody, Nv), 1, A(now), r, &n)) RET1(Stop(Nv, CAT(S("Apply incomplete: "), dk_ar_reason(r[0]))));
    RET1(r[0]);
}

TM_EXPORT(DK_ArmoryTransmog_new)
{
    tv context = ARG(0), capture = ARG(1), report = tm_truthy(ARG(2)) ? ARG(2) : tm_noop_fn(), gate = ARG(3);
    tv Nv = T("context", context, "capture", capture, "report", report, "gate", gate);
    tm_sets(Nv, "plain", X1(DK_ArmoryApply_new, context, capture, report));
    tm_sets(Nv, "others", X1(DK_ArmoryApply_new, context, tm_fn(OthersCapture, context), tm_fn(OthersReport, Nv), T("defer_preview", B(1))));
    tv self = T("busy", B(0));
    tm_sets(Nv, "self", self);
    tm_sets(self, "cancel", tm_fn_arity(tm_fn(NCancel, Nv), 2, 0));
    tm_sets(self, "start", tm_fn_arity(tm_fn(NStart, Nv), 4, 0));
    tm_sets(self, "poll", tm_fn_arity(tm_fn(NPoll, Nv), 2, 0));
    RET1(self);
}
