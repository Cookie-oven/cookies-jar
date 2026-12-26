/* Extras (original lines 807-1052): character cosmetics (title, player card) and squad-unique boosters. Saved values
 * are catalog IDs, never session indices. Native layouts are covered by the compatibility scan.
 *
 * Difference forced by C: the original passed the local peer to native.booster_available as a uint64_t cdata (peer
 * ids exceed a double's exact range); here it is passed as its 8 little-endian bytes (a string). */
#include "dk_eq.h"

#include <string.h>

static tv fieldsT, specsT;

tv dk_extras_fields(void)
{
    if (!tm_istab(fieldsT)) fieldsT = ARR(S("title"), S("player_card"), S("booster"));
    return fieldsT;
}

tv dk_extras_specs(void)
{
    if (!tm_istab(specsT))
        specsT = T("title", T("base", N(0x32af3e0), "stride", N(104), "count", S("title_count"), "offset", N(0x144), "profile", N(0x170)),
                   "player_card", T("base", N(0x32c9960), "stride", N(24), "count", S("card_count"), "offset", N(0x13c), "profile", N(0x168)),
                   "booster", T("base", N(0x32fda90), "stride", N(56), "count", S("booster_count"), "offset", N(0x130), "profile", N(0x15c)));
    return specsT;
}

static dk_eq_rd Readers(tv context, tv watched)
{
    dk_eq_rd r = {context, watched, "Additional equipment unavailable", NULL, "Invalid equipment data", "Equipment pointer unavailable", NULL};
    return r;
}

/* M.catalog with a C reader */
typedef double (*Read32)(void* u, double at);
static double RdU32(void* u, double at) { return dk_eq_u32((dk_eq_rd*)u, at); }
static double FnU32(void* u, double at) { return tm_num(TM_CALL(*(tv*)u, N(at))); }

static tv Catalog(tv context, tv name, Read32 read32, void* u)
{
    tv spec = tm_isnil(name) ? NIL : tm_get(dk_extras_specs(), name);
    if (!tm_truthy(spec)) tm_error("assertion failed!");
    tv count = tm_get(tm_gets(context, "compat"), tm_gets(spec, "count"));
    if (!(tm_truthy(count) && tm_num(count) >= 1 && tm_num(count) <= 4096))
        tm_throw(CAT(S("Additional catalog size unavailable: "), name));
    double base = dk_eq_global(context, tm_num(tm_gets(spec, "base")));
    double stride = tm_num(tm_gets(spec, "stride"));
    tv result = tm_tab();
    for (double index = 0; index <= count.n - 1; index++)
    {
        double at = base + index * stride;
        double value = read32(u, at);
        tv key = dk_eq_id(value);
        if (tm_truthy(tm_get(result, key))) tm_throw(CAT(S("Ambiguous additional item: "), name));
        tm_set(result, key, T("id", N(value), "index", N(index), "at", N(at)));
    }
    return result;
}

TM_EXPORT(DK_Extras_catalog)
{
    tv read32 = ARG(2);
    RET1(Catalog(ARG(0), ARG(1), FnU32, &read32));
}

static int StableFn(tv env, int argc, const tv* argv, tv* rets)
{
    TM_IPAIRS(env, i, span)
    {
        if (!tm_eq(dk_read(tm_geti(span, 1), tm_num(tm_geti(span, 2))), tm_geti(span, 3))) RET1(B(0));
    }
    RET1(B(1));
}

TM_EXPORT(DK_Extras_capture)
{
    tv context = ARG(0);
    double payload = tm_num(ARG(1));
    tv watched = tm_tab();
    dk_eq_rd r = Readers(context, watched);
    tv result = tm_tab();
    tv specs = dk_extras_specs();
    TM_IPAIRS(dk_extras_fields(), i, name)
    {
        tv value = dk_eq_id(dk_eq_u32(&r, payload + tm_num(tm_gets(tm_get(specs, name), "offset"))));
        if (!tm_truthy(tm_get(Catalog(context, name, RdU32, &r), value))) tm_throw(CAT(S("Unknown selected item: "), name));
        tm_set(result, name, value);
    }
    RET2(result, tm_fn(StableFn, watched));
}

/* owned(context, item, u32, key_offset, report) */
static int Owned(tv context, double item, dk_eq_rd* u, double key_offset, int has_key_offset, tv report)
{
    if (tm_truthy(tm_gets(context, "private_override"))) return 1;
    dk_eq_rd plain = Readers(context, NIL);
    double inventory = dk_eq_ptr(&plain, dk_eq_global(context, 0x347cef8));
    int booster = has_key_offset && key_offset == 4;
    tv details = T("id", dk_eq_id(item), "lookup", S(booster ? "offer" : "equipment"), "result", S("missing"));
#define FINISH(allowed)                                                                                   \
    do {                                                                                                  \
        int a_ = (allowed);                                                                               \
        tm_sets(details, "allowed", B(a_));                                                               \
        if (booster && tm_truthy(report)) TM_CALL(report, S("apply.booster_ownership"), dk_json_encode(details)); \
        fin_ = a_;                                                                                        \
    } while (0)
    int fin_ = 0;
    if (booster)
    {
        /* Mirror the native ownership predicate at 0x136fd20. Its ready-state guard and offer/status layout are
         * checked by compatibility signatures. */
        double stage = dk_eq_u32(u, inventory + 0xddcf8);
        tm_sets(details, "progression_stage", N(stage));
        if (stage <= 7)
        {
            tm_sets(details, "result", S("progression_not_ready"));
            FINISH(0);
            tm_error("Booster progression is not ready");
        }
    }
    double count = dk_eq_u32(u, inventory + dk_cat_count_at());
    if (!(count >= 1 && count <= dk_cat_capacity())) tm_error("Progression catalog unavailable");
    for (double i = 0; i <= count - 1; i++)
    {
        double entry = inventory + dk_cat_index_at() + i * 24;
        if (dk_eq_u32(u, entry + (has_key_offset ? key_offset : 8)) == item)
        {
            double index = dk_eq_u32(u, entry);
            if (!(index < count)) tm_error("Invalid progression index");
            double state = inventory + dk_cat_records_at() + index * 184;
            double status = dk_eq_u32(u, state + 0x14);
            tv fb = dk_read(N(state + 0xb4), 1);
            if (!tm_truthy(fb)) tm_error("Progression unavailable");
            int flag = tm_byte(fb, 1);
            tm_sets(details, "entry", N(i));
            tm_sets(details, "state_index", N(index));
            tm_sets(details, "status", N(status));
            tm_sets(details, "auxiliary_flag_b4", N(flag));
            tm_sets(details, "result", S("matched"));
            /* The booster predicate tests ONLY status 2/4, not +0xb4. +0xb4 was copied from the separate
             * purchase-availability path. Retain that existing filter for cards; do not infer it for boosters. */
            FINISH((status == 2 || status == 4) && (booster || flag == 0));
            return fin_;
        }
    }
    FINISH(0);
    return fin_;
#undef FINISH
}

static int ByIndex(tv a, tv b, void* u) { (void)u; return tm_num(tm_gets(a, "index")) < tm_num(tm_gets(b, "index")); }

TM_EXPORT(DK_Extras_choices)
{
    tv context = ARG(0), native = ARG(1), name = ARG(2);
    if (!(tm_eqs(name, "title") || tm_eqs(name, "player_card"))) tm_error("Invalid cosmetic category");
    tv watched = tm_tab();
    dk_eq_rd r = Readers(context, watched);
    tv result = tm_tab();
    TM_PAIRS(Catalog(context, name, RdU32, &r), key, entry)
    {
        int allowed;
        if (tm_eqs(name, "title"))
            allowed = tm_truthy(tm_gets(context, "private_override")) || tm_truthy(DK_EQ_NATIVE(native, "title_available", tm_gets(entry, "at")));
        else allowed = tm_num(tm_gets(entry, "index")) == 0 || Owned(context, tm_num(tm_gets(entry, "id")), &r, 0, 0, NIL);
        if (allowed) tm_push(result, T("id", key, "index", tm_gets(entry, "index")));
    }
    TM_IPAIRS(watched, i, span)
    {
        if (!tm_eq(dk_read(tm_geti(span, 1), tm_num(tm_geti(span, 2))), tm_geti(span, 3))) tm_error("Cosmetics catalog changed");
    }
    tm_sort(result, ByIndex, NULL);
    RET1(result);
}

TM_EXPORT(DK_Extras_player_state)
{
    tv context = ARG(0), watched = ARG(2);
    double player = tm_num(ARG(1));
    dk_eq_rd r = Readers(context, watched);
    double manager = dk_eq_ptr(&r, dk_eq_global(context, 0x33264f8));
    double capacity = dk_eq_u32(&r, manager + 0x938);
    if (!(capacity >= 1 && capacity <= 128)) tm_error("Player equipment registry unavailable");
    double entries = dk_eq_ptr(&r, manager + 0x930);
    double index = -1;
    int have = 0;
    for (double i = 0; i <= capacity - 1; i++)
    {
        if (dk_eq_u32(&r, entries + i * 8) == player)
        {
            if (have) tm_error("Ambiguous player equipment");
            index = dk_eq_u32(&r, entries + i * 8 + 4);
            have = 1;
            if (!(index < 4)) tm_error("Invalid player equipment index");
        }
    }
    if (!have) tm_error("Player equipment is unavailable");
    RET3(N(manager + 0x96c + index * 0x44), N(manager + 0xa7c + index * 64), N(index));
}

/* booster_available's protected body */
typedef struct BA { tv context, native, entry, detail, watched, allowed; } BA;
static void BoosterBody(void* u)
{
    BA* b = (BA*)u;
    tv context = b->context, entry = b->entry, detail = b->detail;
    dk_eq_rd r = Readers(context, b->watched);
    double count = tm_num(tm_gets(tm_gets(context, "compat"), "booster_count"));
    double eindex = tm_num(tm_gets(entry, "index"));
    if (!(eindex >= 0 && eindex < count)) tm_error("Invalid booster index");
    double session = dk_eq_ptr(&r, dk_eq_global(context, 0x347cef0));
    tv bytes = dk_eq_read(&r, session + 0xb398, 8);
    tv host = dk_eq_read(&r, session + 0xb3a8, 8);
    tv zero = dk_eq_zero(8);
    tm_sets(detail, "remote_host", B(!tm_eq(host, zero) && !tm_eq(host, bytes)));
    if (tm_eq(bytes, zero)) tm_error("Local peer unavailable");
    int conflict = 0;
    /* Index zero means no booster and cannot collide with a teammate. */
    if (eindex != 0)
    {
        double players = dk_eq_ptr(&r, dk_eq_global(context, 0x3326468));
        double size = dk_eq_u32(&r, players + 0x84);
        if (!(size >= 1 && size <= 4)) tm_error("Booster squad is not ready");
        int local_count = 0;
        tv seen_peers = tm_tab(), seen_players = tm_tab(), seen_states = tm_tab();
        for (double i = 0; i <= size - 1; i++)
        {
            tv peer_bytes = dk_eq_read(&r, players + 0x2c8 + i * 0x38, 8);
            if (!(!tm_eq(peer_bytes, zero) && !tm_truthy(tm_get(seen_peers, peer_bytes)))) tm_error("Ambiguous booster squad peer");
            tm_set(seen_peers, peer_bytes, B(1));
            double player = dk_eq_u32(&r, dk_eq_ptr(&r, players + 0xe8 + i * 8) + 8);
            if (tm_truthy(tm_get(seen_players, N(player)))) tm_error("Ambiguous booster squad player");
            tm_set(seen_players, N(player), B(1));
            tv member = T("slot", N(i + 1), "local_player", B(tm_eq(peer_bytes, bytes)));
            tv ps[TM_MAXRET];
            XN(DK_Extras_player_state, ps, context, N(player), b->watched);
            if (tm_truthy(tm_get(seen_states, ps[2]))) tm_error("Ambiguous booster squad equipment");
            tm_set(seen_states, ps[2], B(1));
            if (tm_truthy(tm_gets(member, "local_player"))) local_count++;
            else
            {
                double applied = dk_eq_u32(&r, tm_num(ps[0]) + 0x10), selected = dk_eq_u32(&r, tm_num(ps[1]) + 0x10);
                tm_sets(member, "applied", N(applied));
                tm_sets(member, "selected", N(selected));
                /* Native rejection uses catalog count as an unset sentinel. */
                if (!(applied <= count && selected <= count)) tm_error("Booster squad equipment is not ready");
                if (applied == eindex || selected == eindex) conflict = 1;
            }
            tv squad = tm_gets(detail, "squad");
            tm_push(squad, member);
        }
        if (local_count != 1) tm_error("Local booster squad peer unavailable");
        /* A joining client's ship roster may contain only the local player. Keep this diagnostic; availability comes
         * from the native UI gate, which also consults mission records, rather than host presence here. */
        tm_sets(detail, "host_in_roster", B(tm_istrue(tm_get(seen_peers, host))));
        tm_sets(detail, "roster_complete", B(!tm_truthy(tm_gets(detail, "remote_host")) || tm_truthy(tm_gets(detail, "host_in_roster"))));
    }
    tm_sets(detail, "native_checked", B(!conflict));
    if (tm_truthy(tm_gets(detail, "native_checked")))
        tm_sets(detail, "native_available", B(tm_truthy(DK_EQ_NATIVE(b->native, "booster_available", NIL, bytes, N(eindex)))));
    tm_sets(detail, "native_ui_checked", tm_and(tm_gets(detail, "native_checked"), tm_gets(detail, "native_available")));
    if (tm_truthy(tm_gets(detail, "native_ui_checked")))
        /* RCX/RDX are unused; R8D is the catalog index, not the saved item ID. */
        tm_sets(detail, "native_ui_available", B(tm_truthy(DK_EQ_NATIVE(b->native, "booster_selectable", NIL, NIL, N(eindex)))));
    /* Abort on a join/leave or equipment change during this snapshot. */
    TM_IPAIRS(b->watched, i, span)
    {
        if (!tm_eq(dk_read(tm_geti(span, 1), tm_num(tm_geti(span, 2))), tm_geti(span, 3))) tm_error("Booster squad changed; retry");
    }
    const char* reason = conflict ? "squad_in_use"
                         : !tm_truthy(tm_gets(detail, "native_available")) ? "native_unavailable"
                         : !tm_truthy(tm_gets(detail, "native_ui_available")) ? "native_ui_unavailable"
                                                                              : "available";
    tm_sets(detail, "reason", S(reason));
    b->allowed = conflict ? B(0) : tm_and(tm_gets(detail, "native_available"), tm_gets(detail, "native_ui_available"));
}

TM_EXPORT(DK_Extras_booster_available)
{
    tv context = ARG(0), native = ARG(1), entry = ARG(2), report = ARG(3), phase = ARG(4);
    tv watched = tm_tab();
    tv detail = T("phase", tm_or(phase, S("check")), "id", dk_eq_id(tm_num(tm_gets(entry, "id"))), "index", tm_gets(entry, "index"),
                  "squad", dk_json_array(NIL));
    BA b = {context, native, entry, detail, watched, NIL};
    tv err = NIL;
    int ok = tm_pcallc(BoosterBody, &b, &err);
    tm_sets(detail, "allowed", ok && tm_truthy(b.allowed) ? b.allowed : B(0));
    if (!ok)
    {
        tm_sets(detail, "reason", S("squad_unavailable"));
        tm_sets(detail, "error", tm_tostring(err));
    }
    if (tm_truthy(report)) TM_CALL(report, S(tm_eqs(phase, "randomize") ? "randomize.booster_check" : "apply.booster_check"), dk_json_encode(detail));
    if (!ok) tm_throw(err);
    RET2(b.allowed, tm_gets(detail, "reason"));
}

TM_EXPORT(DK_Extras_confirm)
{
    tv context = ARG(0), info = ARG(1), target = ARG(2), fields = ARG(3);
    if (!tm_numeq(tm_gets(target, "schema_version"), 4)) RET1(tm_tab());
    dk_eq_rd r = Readers(context, NIL);
    tv ps[TM_MAXRET];
    XN(DK_Extras_player_state, ps, context, tm_gets(info, "player"));
    double actual = tm_num(ps[0]), pending = tm_num(ps[1]);
    tv diff = tm_tab();
    static const char* names[3] = {"title", "player_card", "booster"};
    static const double offsets[3] = {0x3c, 0x38, 0x10}, actual_offsets[3] = {0x34, 0x30, 0x10};
    TM_IPAIRS(dk_extras_fields(), i, name)
    {
        if (tm_isnil(fields) || tm_truthy(tm_get(fields, name)))
        {
            int k = 0;
            for (int j = 0; j < 3; j++)
                if (tm_eqs(name, names[j])) k = j;
            tv entry = tm_get(Catalog(context, name, RdU32, &r), tm_get(target, name));
            if (!tm_truthy(entry)) tm_error("Additional item disappeared");
            double index = tm_num(tm_gets(entry, "index"));
            if (dk_eq_u32(&r, actual + actual_offsets[k]) != index || dk_eq_u32(&r, pending + offsets[k]) != index)
                tm_push(diff, CAT(S("player "), name));
        }
    }
    RET1(diff);
}

TM_EXPORT(DK_Extras_preflight)
{
    tv context = ARG(0), native = ARG(1), info = ARG(2), target = ARG(3), current = ARG(4), report = ARG(5);
    if (!tm_numeq(tm_gets(target, "schema_version"), 4)) RET0();
    dk_eq_rd r = Readers(context, NIL);
    tv plan = T("changes", tm_tab(), "skipped", B(0), "report", report);
    X1(DK_Extras_player_state, context, tm_gets(info, "player"));
    double payload = tm_num(tm_gets(info, "payload"));
    tv specs = dk_extras_specs();
    TM_IPAIRS(dk_extras_fields(), i, name)
    {
        tv spec = tm_get(specs, name);
        tv before = dk_eq_read(&r, payload + tm_num(tm_gets(spec, "offset")), 4);
        if (!tm_eq(dk_eq_id(tm_num(dk_u32(before, 0))), tm_get(current, name))) tm_throw(CAT(S("Equipment changed: "), name));
        tv entry = tm_get(Catalog(context, name, RdU32, &r), tm_get(target, name));
        if (!tm_truthy(entry)) tm_throw(CAT(S("Item unavailable: "), name));
        if (!tm_eq(tm_get(target, name), tm_get(current, name)))
        {
            int allowed;
            if (tm_eqs(name, "title"))
                allowed = tm_truthy(tm_gets(context, "private_override")) || tm_truthy(DK_EQ_NATIVE(native, "title_available", tm_gets(entry, "at")));
            else
                allowed = tm_num(tm_gets(entry, "index")) == 0 ||
                          Owned(context, tm_num(tm_gets(entry, "id")), &r, tm_eqs(name, "booster") ? 4 : 8, 1, report);
            if (!allowed) tm_throw(CAT(S("Item is not unlocked: "), name, S(" ("), tm_get(target, name), S(")")));
            int free_ = 1;
            tv why = NIL;
            if (tm_eqs(name, "booster"))
            {
                tv br[TM_MAXRET];
                XN(DK_Extras_booster_available, br, context, native, entry, report, S("preflight"));
                free_ = tm_truthy(br[0]);
                why = br[1];
            }
            if (!free_)
            {
                tm_sets(plan, "skipped", B(1));
                tm_sets(plan, "skip_reason", why);
                tm_sets(target, "booster", tm_gets(current, "booster"));
            }
            else tm_push(tm_gets(plan, "changes"), T("name", name, "spec", spec, "entry", entry, "before", before));
        }
    }
    RET1(plan);
}

TM_EXPORT(DK_Extras_apply)
{
    tv context = ARG(0), native = ARG(1), info = ARG(2), plan = ARG(3), target = ARG(4), current = ARG(5), check = ARG(6), step = ARG(7);
    (void)context;
    if (!tm_truthy(plan)) RET0();
    double payload = tm_num(tm_gets(info, "payload"));
    TM_IPAIRS(tm_gets(plan, "changes"), i, v)
    {
        TM_CALL0(check);
        tv name = tm_gets(v, "name"), entry = tm_gets(v, "entry");
        double at = payload + tm_num(tm_gets(tm_gets(v, "spec"), "offset"));
        if (!tm_eq(dk_read(N(at), 4), tm_gets(v, "before"))) tm_throw(CAT(S("Equipment changed: "), name));
        if (tm_eqs(name, "booster"))
        {
            /* Check again immediately before the native request. The native setter repeats this gate and asks the
             * host to accept the choice. */
            tv br[TM_MAXRET];
            XN(DK_Extras_booster_available, br, context, native, entry, tm_gets(plan, "report"), S("before_request"));
            if (tm_truthy(br[0]))
            {
                TM_CALL(step, S("booster"));
                DK_EQ_NATIVE(native, "booster", NIL, tm_gets(info, "player"), tm_gets(entry, "index"));
                tm_sets(plan, "booster_requested", B(1));
            }
            else
            {
                tm_sets(plan, "skipped", B(1));
                tm_sets(plan, "skip_reason", br[1]);
                tm_sets(target, "booster", tm_gets(current, "booster"));
            }
        }
        else
        {
            TM_CALL(step, name);
            DK_EQ_NATIVE(native, "write_gear", N(at), tm_gets(v, "before"), tm_gets(entry, "id"));
            tm_call1(tm_get(native, name), 3, A(NIL, tm_gets(info, "player"), tm_gets(entry, "index")));
        }
    }
    RET0();
}
