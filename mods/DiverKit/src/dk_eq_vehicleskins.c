/* VehicleSkins (original lines 1244-1479): unit customization IDs (Hellpod, shuttle and vehicles). No resource IDs or
 * preview indices are saved. The native setter normalizes linked categories.
 *
 * Difference forced by C: native.vehicle_skins receives the address of the 16-byte aligned buffer as a number (the
 * original passed a uint32_t* cdata). */
#include "dk_eq.h"

#include <stdint.h>
#include <string.h>

#define COUNT DK_VEHICLE_SKIN_COUNT

static dk_eq_rd Readers(tv context)
{
    dk_eq_rd r = {context, tm_tab(), "Vehicle skin data unavailable", "Partial vehicle skin data", "Invalid vehicle skin value",
                  "Vehicle skin pointer unavailable", "Vehicle skins changed; try again"};
    return r;
}
static int CheckFn(tv env, int argc, const tv* argv, tv* rets)
{
    dk_eq_rd r = {NIL, env, NULL, NULL, NULL, NULL, "Vehicle skins changed; try again"};
    dk_eq_check(&r);
    return 0;
}

static tv Decode(tv bytes)
{
    if (!tm_numeq(dk_u32(bytes, 0), COUNT)) tm_error("Unsupported vehicle skin layout");
    tv result = dk_json_array(NIL);
    for (int i = 1; i <= COUNT; i++) tm_seti(result, i, TM_FORMAT("0x%08X", dk_u32(bytes, i * 4)));
    return result;
}

TM_EXPORT(DK_VehicleSkins_capture)
{
    dk_eq_rd r = Readers(ARG(0));
    tv result = Decode(dk_eq_read(&r, tm_num(ARG(1)) + 0x14c, 52));
    dk_eq_check(&r);
    RET1(result);
}

static int Same(tv a, tv b)
{
    if (!tm_truthy(a) || !tm_truthy(b) || tm_len(a) != tm_len(b)) return 0;
    TM_IPAIRS(a, i, v)
    {
        if (!tm_eq(v, tm_geti(b, i))) return 0;
    }
    return 1;
}
TM_EXPORT(DK_VehicleSkins_same) { RET1(B(Same(ARG(0), ARG(1)))); }

static tv Catalog(tv context, dk_eq_rd* r, int details)
{
    double count = dk_eq_u32(r, dk_eq_global(context, 0x348e3f8));
    /* Both native setters address exactly twelve slots. New categories require reviewing their setter layout; new
     * skins within a category are dynamic. */
    if (count != COUNT) tm_error("Unsupported vehicle skin category count");
    double table_at = dk_eq_global(context, 0x37c8180);
    tv rows = tm_tab();
    for (double i = 0; i <= count - 1; i++)
    {
        double at = dk_eq_ptr(r, table_at + i * 8);
        tv header = dk_eq_read(r, at, 0x38);
        double category = tm_num(dk_u32(header, 8)), parent = tm_num(dk_u32(header, 4));
        if (!(category < COUNT && !tm_truthy(tm_geti(rows, category + 1)))) tm_error("Ambiguous vehicle skin category");
        if (!(parent <= COUNT)) tm_error("Invalid linked vehicle skin category");
        double n = tm_num(dk_u32(header, 0x30));
        if (!(n >= 1 && n <= 256)) tm_error("Vehicle skin catalog out of bounds");
        tv array = dk_pointer(header, 0x28);
        if (!tm_truthy(array)) tm_error("Vehicle skin catalog unavailable");
        tv row = T("parent", N(parent), "ids", tm_tab(), "items", tm_tab(), "label_key", dk_u32(header, 0xc));
        tm_seti(rows, category + 1, row);
        tv ids = tm_gets(row, "ids");
        for (double j = 0; j <= n - 1; j++)
        {
            double value = dk_eq_u32(r, array.n + j * 64 + 8);
            if (tm_truthy(tm_get(ids, N(value)))) tm_error("Duplicate vehicle skin ID");
            tm_set(ids, N(value), B(1));
            /* Native armory 0x191fa5d and reward metadata 0x17889a4 both localize +18. +10 is a per-vehicle asset hash,
             * not a text key. */
            if (details) tm_push(tm_gets(row, "items"), T("value", N(value), "label_key", N(dk_eq_u32(r, array.n + j * 64 + 0x18))));
        }
    }
    for (int i = 1; i <= COUNT; i++)
        if (!tm_truthy(tm_geti(rows, i))) tm_error("Missing vehicle skin category");
    return rows;
}

/* state() -> selected, saved */
static void State(tv context, dk_eq_rd* r, tv* selected, tv* saved)
{
    double session = dk_eq_ptr(r, dk_eq_global(context, 0x347cef0));
    tv peer = dk_eq_read(r, session + 0xb398, 8);
    if (tm_eq(peer, dk_eq_zero(8))) tm_error("Local peer unavailable");
    double players = dk_eq_ptr(r, dk_eq_global(context, 0x347ce50));
    double count = dk_eq_u32(r, players + 0x2d200);
    if (!(count >= 1 && count <= 32)) tm_error("Player records unavailable");
    double found = 0;
    int have = 0;
    for (double i = 0; i <= count - 1; i++)
    {
        double at = players + i * 0x1690;
        if (tm_eq(dk_eq_read(r, at, 8), peer))
        {
            if (have) tm_error("Ambiguous local peer");
            found = at + 0x38, have = 1;
        }
    }
    if (!have) tm_error("Local skin selection unavailable");
    *selected = Decode(dk_eq_read(r, found + 0x14c, 52));
    double profile = dk_eq_ptr(r, dk_eq_global(context, 0x347cdd8));
    *saved = Decode(dk_eq_read(r, profile + 0xba4, 52));
}

static tv Ownership(tv context, tv ids, dk_eq_rd* r, tv report, int filter)
{
    tv wanted = tm_tab();
    TM_IPAIRS(ids, i, value)
    {
        tv n = dk_eq_hexnum(value);
        if (!tm_numeq(n, 0)) tm_set(wanted, n, B(1));
    }
    tv result = tm_tab();
    tm_set(result, N(0), B(1));
    if (tm_truthy(tm_gets(context, "private_override")))
    {
        TM_PAIRS(wanted, item, v) { (void)v; tm_set(result, item, B(1)); }
        return result;
    }
    if (tm_empty(wanted)) return result; /* zero is the native default skin */
    double inventory = dk_eq_ptr(r, dk_eq_global(context, 0x347cef8));
    if (!(dk_eq_u32(r, inventory + 0xddcf8) > 7)) tm_error("Vehicle skin ownership is not ready");
    double count = dk_eq_u32(r, inventory + dk_cat_count_at());
    if (!(count >= 1 && count <= dk_cat_capacity())) tm_error("Vehicle skin ownership catalog unavailable");
    tv items = tm_tab(), offers = tm_tab();
    for (double i = 0; i <= count - 1; i++)
    {
        double entry = inventory + dk_cat_index_at() + i * 24;
        double index = dk_eq_u32(r, entry);
        if (!(index < count)) tm_error("Invalid skin ownership index");
        double offer = dk_eq_u32(r, entry + 4), item = dk_eq_u32(r, entry + 8);
        /* Mirror profile validation 0x1750f00..0x1751035: the first item record resolves an offer; its revoked flag is
         * +0xb5, not +0xb4. */
        if (tm_truthy(tm_get(wanted, N(item))) && !tm_truthy(tm_get(items, N(item)))) tm_set(items, N(item), T("offer", N(offer), "index", N(index)));
        if (!tm_truthy(tm_get(offers, N(offer)))) tm_set(offers, N(offer), N(index));
    }
    TM_PAIRS(wanted, item, w)
    {
        (void)w;
        tv entry = tm_get(items, item);
        tv index = tm_truthy(entry) ? tm_get(offers, tm_gets(entry, "offer")) : NIL;
        tv status = tm_truthy(index) ? N(dk_eq_u32(r, inventory + dk_cat_records_at() + index.n * 184 + 0x14)) : index;
        tv revoked = tm_truthy(entry) ? N(tm_byte(dk_eq_read(r, inventory + dk_cat_records_at() + tm_num(tm_gets(entry, "index")) * 184 + 0xb5, 1), 1)) : entry;
        int allowed = tm_truthy(entry) && !tm_numeq(tm_gets(entry, "offer"), 0) && (tm_numeq(status, 2) || tm_numeq(status, 4)) && tm_numeq(revoked, 0);
        if (tm_truthy(report))
        {
            tv rec = T("id", TM_FORMAT("0x%08X", item), "allowed", B(allowed));
            tm_sets(rec, "status", status);
            tm_sets(rec, "revoked", revoked);
            TM_CALL(report, S("apply.skin_ownership"), dk_json_encode(rec));
        }
        tm_set(result, item, B(allowed));
        if (!filter && !allowed) tm_throw(CAT(S("Vehicle skin is not unlocked: "), TM_FORMAT("0x%08X", item)));
    }
    return result;
}

static int LookupCall(tv env, int argc, const tv* argv, tv* rets) { return tm_call(tm_geti(env, 1), 1, A(tm_geti(env, 2)), rets); }
/* label(key, fallback) -> name, generated */
static tv Label(tv lookup, tv key, tv fallback, int* generated)
{
    if (tm_truthy(lookup) && !tm_numeq(key, 0))
    {
        tv rr[TM_MAXRET];
        int n;
        if (tm_pcall(tm_fn(LookupCall, ARR(lookup, key)), 0, NULL, rr, &n) && tm_truthy(rr[0]) && !tm_eqs(rr[0], ""))
        {
            *generated = 0;
            return rr[0];
        }
    }
    *generated = 1;
    return fallback;
}

TM_EXPORT(DK_VehicleSkins_choices)
{
    tv context = ARG(0), lookup = ARG(1);
    if (!tm_truthy(X1(DK_Compat_verify, context))) tm_error("Game compatibility evidence changed");
    dk_eq_rd r = Readers(context);
    tv rows = Catalog(context, &r, 1);
    tv ids = dk_json_array(NIL), roots = tm_tab();
    TM_IPAIRS(rows, i, row)
    {
        TM_IPAIRS(tm_gets(row, "items"), j, item) { tm_push(ids, TM_FORMAT("0x%08X", tm_gets(item, "value"))); }
        double root = i;
        tv visited = tm_tab();
        for (;;)
        {
            double parent = tm_num(tm_gets(tm_geti(rows, root), "parent"));
            if (parent == COUNT || parent == root - 1) break;
            if (tm_truthy(tm_geti(visited, root))) tm_error("Cyclic vehicle skin categories");
            tm_seti(visited, root, B(1));
            root = parent + 1;
        }
        tm_seti(roots, i, N(root));
    }
    tv owned = Ownership(context, ids, &r, NIL, 1);
    tv out = dk_json_array(NIL);
    TM_IPAIRS(rows, i, row)
    {
        if (!tm_numeq(tm_geti(roots, i), i)) continue;
        tv members = dk_json_array(NIL);
        TM_IPAIRS(roots, child, root)
        {
            if (tm_numeq(root, i)) tm_push(members, N(child - 1));
        }
        tv choices = dk_json_array(NIL);
        TM_IPAIRS(tm_gets(row, "items"), j, item)
        {
            tv value = tm_gets(item, "value");
            tv available = tm_get(owned, value);
            TM_IPAIRS(members, k, child)
            {
                available = tm_and(available, tm_get(tm_gets(tm_geti(rows, child.n + 1), "ids"), value));
            }
            if (tm_truthy(available))
            {
                int generated;
                tv name = Label(lookup, tm_gets(item, "label_key"), CAT(S("Skin "), TM_FORMAT("%02d", N(j))), &generated);
                if (tm_numeq(value, 0)) name = S("Default"), generated = 1;
                tm_push(choices, T("id", TM_FORMAT("0x%08X", value), "label", name, "label_fallback", generated ? B(1) : NIL));
            }
        }
        int generated;
        tv name = Label(lookup, tm_gets(row, "label_key"), CAT(S("Vehicle category "), N(i)), &generated);
        tm_push(out, T("category", N(i - 1), "label", name, "label_fallback", generated ? B(1) : NIL, "members", members, "choices", choices));
    }
    dk_eq_check(&r);
    RET1(out);
}

TM_EXPORT(DK_VehicleSkins_choose)
{
    tv context = ARG(0), base = ARG(1), category = ARG(2), value = ARG(3);
    if (!(dk_is_array(base) && tm_len(base) == COUNT)) tm_error("Current vehicle skins unavailable");
    /* Re-read availability when clicked; a stale picker never grants ownership. */
    tv selected = NIL;
    TM_IPAIRS(X1(DK_VehicleSkins_choices, context), i, row)
    {
        if (tm_eq(tm_gets(row, "category"), category)) { selected = row; break; }
    }
    if (!tm_truthy(selected)) tm_error("Vehicle category unavailable");
    int allowed = 0;
    TM_IPAIRS(tm_gets(selected, "choices"), i, choice)
    {
        if (tm_eq(tm_gets(choice, "id"), value)) { allowed = 1; break; }
    }
    if (!allowed) tm_error("This vehicle skin is no longer unlocked or available");
    tv result = dk_json_array(NIL);
    TM_IPAIRS(base, i, v) { tm_seti(result, i, v); }
    TM_IPAIRS(tm_gets(selected, "members"), i, child) { tm_seti(result, child.n + 1, value); }
    RET1(result);
}

TM_EXPORT(DK_VehicleSkins_preflight)
{
    tv context = ARG(0), info = ARG(1), target = ARG(2), current = ARG(3), enabled = ARG(4), report = ARG(5);
    if (!tm_truthy(enabled) || !tm_truthy(tm_gets(target, "vehicle_skins"))) RET0();
    if (!tm_truthy(tm_gets(current, "vehicle_skins"))) tm_error("Current vehicle skins unavailable");
    if (!tm_truthy(X1(DK_Compat_verify, context))) tm_error("Game compatibility evidence changed");
    dk_eq_rd r = Readers(context);
    tv rows = Catalog(context, &r, 0);
    tv selected, saved;
    State(context, &r, &selected, &saved);
    tv payload = tm_truthy(tm_gets(info, "armory")) ? selected : Decode(dk_eq_read(&r, tm_num(tm_gets(info, "payload")) + 0x14c, 52));
    if (!(Same(selected, tm_gets(current, "vehicle_skins")) && Same(payload, selected) && Same(saved, selected)))
        tm_error("Vehicle skins are still updating; try again");
    tv unavailable = dk_json_array(NIL);
    TM_IPAIRS(tm_gets(target, "vehicle_skins"), i, value)
    {
        tv number = dk_eq_hexnum(value);
        if (tm_isnil(number) || !tm_truthy(tm_get(tm_gets(tm_geti(rows, i), "ids"), number)))
        {
            tv matches = dk_json_array(NIL);
            TM_IPAIRS(rows, category, row)
            {
                if (!tm_isnil(number) && tm_truthy(tm_get(tm_gets(row, "ids"), number))) tm_push(matches, N(category - 1));
            }
            tv rec = T("category", N(i - 1), "id", value, "catalog_categories", matches);
            tm_sets(rec, "current", tm_geti(tm_gets(current, "vehicle_skins"), i));
            tm_push(unavailable, rec);
        }
    }
    if (tm_len(unavailable) > 0)
    {
        /* Some live profiles contain a paint from another category (including freshly captured presets). Do not guess
         * a migration or feed that ID to the native batch setter. Preserve the entire current paint block: linked
         * categories make a partial batch unsafe to infer here. */
        dk_eq_check(&r);
        if (tm_truthy(report)) TM_CALL(report, S("apply.vehicle_skins_skipped"), dk_json_encode(T("reason", S("catalog_mismatch"), "items", unavailable)));
        tv preserved = dk_json_array(NIL);
        TM_IPAIRS(tm_gets(current, "vehicle_skins"), i, value) { tm_seti(preserved, i, value); }
        tm_sets(target, "vehicle_skins", preserved); /* composed operation only; saved preset is untouched */
        RET1(T("changed", B(0), "skipped", B(1), "check", tm_fn(CheckFn, r.spans)));
    }
    tv skins = tm_gets(target, "vehicle_skins");
    TM_IPAIRS(skins, i, value)
    {
        double parent = tm_num(tm_gets(tm_geti(rows, i), "parent"));
        if (!(parent == COUNT || tm_eq(tm_geti(skins, parent + 1), value))) tm_error("Linked vehicle skins disagree");
    }
    Ownership(context, skins, &r, report, 0);
    dk_eq_check(&r);
    RET1(T("changed", B(!Same(skins, tm_gets(current, "vehicle_skins"))), "check", tm_fn(CheckFn, r.spans)));
}

TM_EXPORT(DK_VehicleSkins_apply)
{
    tv context = ARG(0), native = ARG(1), target = ARG(2), info = ARG(3), current = ARG(4);
    /* Native 0x6ee790 takes a 16-byte-aligned count + 12 uint32 IDs and may normalize child entries in that
     * caller-owned buffer. Keep it alive. */
    uint8_t* storage = (uint8_t*)tm_raw_new(68);
    uintptr_t at = (uintptr_t)storage;
    uint32_t* aligned = (uint32_t*)(storage + ((16 - at % 16) % 16));
    aligned[0] = COUNT;
    tv skins = tm_gets(target, "vehicle_skins");
    TM_IPAIRS(skins, i, value) { aligned[(int)i] = (uint32_t)tm_num(dk_eq_hexnum(value)); }
    if (!tm_truthy(DK_EQ_NATIVE(native, "vehicle_skins", NIL, N((double)(uintptr_t)aligned)))) tm_error("Vehicle skin selection rejected");
    TM_IPAIRS(skins, i, value)
    {
        if (!tm_numeq(dk_eq_hexnum(value), (double)aligned[(int)i])) tm_error("Vehicle skin links changed during apply");
    }
    /* storage is deliberately referenced after the synchronous native call. */
    volatile uint8_t keep = storage[0];
    (void)keep;
    if (tm_len(X1(DK_VehicleSkins_confirm, context, target)) != 0) tm_error("Native vehicle skin update was not confirmed");
    /* MenuScreenLoadout copies the local player's entire payload only when its local slot changes
     * (0x146fd7a..0x146fdba). It does not refresh skin fields on ordinary ticks. Keep that cache coherent after the
     * native setter has updated session + profile, or a later equipment commit restores old skins. */
    if (tm_truthy(tm_gets(info, "armory"))) RET0(); /* no deployment cache exists in the Armory */
    tv writes = tm_tab();
    double payload = tm_num(tm_gets(info, "payload"));
    tv cur = tm_gets(current, "vehicle_skins");
    TM_IPAIRS(skins, i, value)
    {
        double a = payload + 0x150 + (i - 1) * 4;
        tv before = dk_read(N(a), 4);
        if (!tm_truthy(before)) tm_error("Loadout skin cache unavailable");
        if (!tm_eq(dk_u32(before, 0), dk_eq_hexnum(tm_geti(cur, i)))) tm_error("Loadout skin cache changed");
        if (!tm_eq(value, tm_geti(cur, i))) tm_push(writes, T("at", N(a), "before", before, "value", dk_eq_hexnum(value)));
    }
    TM_IPAIRS(writes, i, w) { DK_EQ_NATIVE(native, "write_gear", tm_gets(w, "at"), tm_gets(w, "before"), tm_gets(w, "value")); }
    RET0();
}

TM_EXPORT(DK_VehicleSkins_confirm)
{
    tv context = ARG(0), target = ARG(1);
    if (!tm_truthy(tm_gets(target, "vehicle_skins"))) RET1(tm_tab());
    dk_eq_rd r = Readers(context);
    tv selected, saved;
    State(context, &r, &selected, &saved);
    dk_eq_check(&r);
    tv diff = tm_tab();
    if (!Same(selected, tm_gets(target, "vehicle_skins"))) tm_push(diff, S("session vehicle skins"));
    if (!Same(saved, tm_gets(target, "vehicle_skins"))) tm_push(diff, S("saved vehicle skins"));
    RET1(diff);
}
