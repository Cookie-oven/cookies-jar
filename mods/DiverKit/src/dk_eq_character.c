/* Character (original lines 1053-1243): optional character preset fields (body type, victory pose, voice pack).
 * Layouts verified by native signatures and live A/B/A capture on 2026-10-03. Saved values are IDs, never catalog
 * indices. */
#include "dk_eq.h"

#include <string.h>

static tv fieldsT, specsT;
tv dk_character_fields(void)
{
    if (!tm_istab(fieldsT)) fieldsT = ARR(S("body_type"), S("victory_pose"), S("voice_pack"));
    return fieldsT;
}
tv dk_character_specs(void)
{
    if (!tm_istab(specsT))
        specsT = T("body_type", T("offset", N(0x120), "profile", N(0x14c)), "victory_pose", T("offset", N(0x138), "profile", N(0x164)),
                   "voice_pack", T("offset", N(0x134), "profile", N(0x160)));
    return specsT;
}
static double Offset(tv name) { return tm_num(tm_gets(tm_get(dk_character_specs(), name), "offset")); }
static double Profile(tv name) { return tm_num(tm_gets(tm_get(dk_character_specs(), name), "profile")); }

TM_EXPORT(DK_Character_is_field) { RET1(B(!tm_isnil(ARG(0)) && !tm_isnil(tm_get(dk_character_specs(), ARG(0))))); }

static dk_eq_rd Readers(tv context)
{
    dk_eq_rd r = {context, tm_tab(), "Character data unavailable", "Partial character data", "Invalid character value",
                  "Character pointer unavailable", "Character data changed; retry"};
    return r;
}

TM_EXPORT(DK_Character_capture)
{
    tv context = ARG(0);
    double payload = tm_num(ARG(1));
    dk_eq_rd r = Readers(context);
    tv result = tm_tab();
    TM_IPAIRS(dk_character_fields(), i, name)
    {
        double value = dk_eq_u32(&r, payload + Offset(name));
        if (value == 0) tm_throw(CAT(S("Character selection not ready: "), name));
        tm_set(result, name, dk_eq_id(value));
    }
    int random = tm_byte(dk_eq_read(&r, payload + 0x148, 1), 1);
    if (!(random <= 1)) tm_error("Invalid random voice flag");
    if (random == 1) tm_sets(result, "voice_pack", S("random"));
    dk_eq_check(&r);
    RET1(result);
}

/* catalog(context, name, read, u32, pointer) -> list, seen */
static tv Catalog(tv context, tv name, dk_eq_rd* r, tv* seen_out)
{
    tv result = tm_tab(), seen = tm_tab();
#define ADD(value, index, label_key, extra)                                                     \
    do {                                                                                        \
        double value_ = (value);                                                                \
        tv key_ = dk_eq_id(value_);                                                             \
        if (!(value_ != 0 && !tm_truthy(tm_get(seen, key_)))) tm_error("Invalid character catalog"); \
        tv v_ = tm_truthy(extra) ? (extra) : tm_tab();                                          \
        tm_sets(v_, "id", key_);                                                                \
        tm_sets(v_, "value", N(value_));                                                        \
        tm_sets(v_, "index", (index));                                                          \
        tm_sets(v_, "label_key", (label_key));                                                  \
        tm_push(result, v_);                                                                    \
        tm_set(seen, key_, v_);                                                                 \
    } while (0)
    if (tm_eqs(name, "body_type"))
    {
        double manager = dk_eq_ptr(r, dk_eq_global(context, 0x33264f8));
        double count = dk_eq_u32(r, manager + 0x18);
        if (!(count >= 1 && count <= 16)) tm_error("Body catalog out of bounds");
        double entries = dk_eq_ptr(r, manager + 0x10);
        for (double i = 0; i <= count - 1; i++)
        {
            double at = dk_eq_ptr(r, entries + i * 8);
            double e = dk_eq_u32(r, at);
            if (!(e <= 15)) tm_error("Invalid body enum");
            double value = dk_eq_u32(r, at + 4);
            double label = dk_eq_u32(r, at + 12);
            ADD(value, N(i), N(label), T("enum", N(e)));
        }
    }
    else if (tm_eqs(name, "voice_pack"))
    {
        tv count = tm_gets(tm_gets(context, "compat"), "voice_count");
        if (!tm_truthy(count)) tm_error("Voice catalog unresolved");
        if (!(count.n >= 1 && count.n <= 64)) tm_error("Voice catalog out of bounds");
        for (double i = 0; i <= count.n - 1; i++) ADD(dk_eq_u32(r, dk_eq_global(context, 0x32f9510) + i * 56 + 8), N(i), NIL, NIL);
        tv random = T("id", S("random"), "index", count, "label", S("Random"));
        tm_push(result, random);
        tm_sets(seen, "random", random);
    }
    else if (tm_eqs(name, "victory_pose"))
    {
        static const double rvas[2] = {0x32dbf20, 0x32fdf40}, strides[2] = {56, 128};
        static const char* keys[2] = {"pose_count", "emote_count"};
        for (int s = 0; s < 2; s++)
        {
            tv count = tm_gets(tm_gets(context, "compat"), keys[s]);
            if (!tm_truthy(count)) tm_error("Pose catalog unresolved");
            if (!(count.n >= 1 && count.n <= 512)) tm_error("Pose catalog out of bounds");
            for (double i = 0; i <= count.n - 1; i++)
            {
                double at = dk_eq_global(context, rvas[s]) + i * strides[s];
                /* Native choice builder only includes victory-capable emotes. */
                if (s == 0 || tm_byte(dk_eq_read(r, at + 0x74, 1), 1) != 0)
                {
                    double value = dk_eq_u32(r, at);
                    double index = (double)tm_len(result);
                    double label = dk_eq_u32(r, at + 16);
                    tv extra = T("offer", N(dk_eq_u32(r, at + 4)));
                    ADD(value, N(index), N(label), extra);
                }
            }
        }
    }
    else tm_error("Invalid character category");
#undef ADD
    if (seen_out) *seen_out = seen;
    return result;
}

/* Profile/preset body IDs and native actor body enums are different values. Resolve through the verified live
 * catalog, never interpret the hash as an enum. */
TM_EXPORT(DK_Character_body_enum)
{
    tv context = ARG(0), value = ARG(1);
    if (!tm_truthy(X1(DK_Compat_verify, context))) tm_error("Game compatibility evidence changed");
    dk_eq_rd r = Readers(context);
    tv entries;
    Catalog(context, S("body_type"), &r, &entries);
    tv entry = tm_isnil(value) ? NIL : tm_get(entries, value);
    if (!tm_truthy(entry)) tm_error("Body type unavailable in current catalog");
    dk_eq_check(&r);
    RET1(tm_gets(entry, "enum"));
}

/* ownership(context, u32, pointer) -> function(entry) */
static int OwnedFn(tv env, int argc, const tv* argv, tv* rets)
{
    tv entry = ARG(0);
    /* Same offer fallback as native pose list builder 0x11dbde0. */
    tv offer = tm_gets(entry, "offer");
    int ok = (tm_truthy(offer) && !tm_numeq(offer, 0) && tm_istrue(tm_get(env, offer))) ||
             (!tm_isnil(tm_gets(entry, "value")) && tm_istrue(tm_get(env, tm_gets(entry, "value"))));
    RET1(B(ok));
}
static tv Ownership(tv context, dk_eq_rd* r)
{
    double progression = dk_eq_ptr(r, dk_eq_global(context, 0x347cef8));
    if (!(dk_eq_u32(r, progression + 0xddcf8) > 7)) tm_error("Character progression not ready");
    double count = dk_eq_u32(r, progression + dk_cat_count_at());
    if (!(count >= 1 && count <= dk_cat_capacity())) tm_error("Progression catalog unavailable");
    tv offers = tm_tab();
    for (double i = 0; i <= count - 1; i++)
    {
        double at = progression + dk_cat_index_at() + i * 24;
        double offer = dk_eq_u32(r, at + 4), index = dk_eq_u32(r, at);
        if (!(index < count)) tm_error("Invalid progression index");
        if (offer != 0 && tm_isnil(tm_get(offers, N(offer))))
        {
            /* Native lookup uses the first matching offer, including an unowned first entry. A later duplicate must
             * never grant access. */
            double status = dk_eq_u32(r, progression + dk_cat_records_at() + index * 184 + 0x14);
            tm_set(offers, N(offer), B(status == 2 || status == 4));
        }
    }
    return tm_fn(OwnedFn, offers);
}

static int LookupCall(tv env, int argc, const tv* argv, tv* rets) { return tm_call(tm_geti(env, 1), 1, A(tm_geti(env, 2)), rets); }

TM_EXPORT(DK_Character_choices)
{
    tv context = ARG(0), name = ARG(1), lookup = ARG(2);
    if (!tm_truthy(X1(DK_Compat_verify, context))) tm_error("Game compatibility evidence changed");
    dk_eq_rd r = Readers(context);
    tv list = Catalog(context, name, &r, NULL);
    tv owned = (!tm_truthy(tm_gets(context, "private_override")) && tm_eqs(name, "victory_pose")) ? Ownership(context, &r) : B(0);
    tv out = dk_json_array(NIL);
    TM_IPAIRS(list, i, entry)
    {
        if (!tm_truthy(owned) || tm_truthy(TM_CALL(owned, entry)))
        {
            tv label = tm_gets(entry, "label");
            if (!tm_truthy(label) && tm_truthy(lookup) && tm_truthy(tm_gets(entry, "label_key")))
            {
                tv rr[TM_MAXRET];
                int n;
                if (tm_pcall(tm_fn(LookupCall, ARR(lookup, tm_gets(entry, "label_key"))), 0, NULL, rr, &n)) label = rr[0];
            }
            int generated = !tm_truthy(label) || tm_eqs(tm_gets(entry, "id"), "random");
            if (!tm_truthy(label))
            {
                tv e = tm_gets(entry, "enum");
                if (tm_eqs(name, "body_type") && tm_numeq(e, 0)) label = S("Brawny");
                else if (tm_eqs(name, "body_type") && tm_numeq(e, 1)) label = S("Lean");
            }
            if (!tm_truthy(label))
                label = CAT(S(tm_eqs(name, "voice_pack") ? "Voice Pack " : tm_eqs(name, "body_type") ? "Body Type " : "Victory Pose "),
                            N(tm_num(tm_gets(entry, "index")) + 1));
            tm_push(out, T("id", tm_gets(entry, "id"), "index", tm_gets(entry, "index"), "label", label, "label_fallback", generated ? B(1) : NIL));
        }
    }
    dk_eq_check(&r);
    RET1(out);
}

static int CheckFn(tv env, int argc, const tv* argv, tv* rets)
{
    dk_eq_rd r = {NIL, env, NULL, NULL, NULL, NULL, "Character data changed; retry"};
    dk_eq_check(&r);
    return 0;
}

TM_EXPORT(DK_Character_preflight)
{
    tv context = ARG(0), info = ARG(1), target = ARG(2), current = ARG(3), fields = ARG(4);
    tv wanted = tm_tab();
    TM_IPAIRS(dk_character_fields(), i, name)
    {
        if (!tm_isnil(tm_get(target, name)) && (tm_isnil(fields) || tm_truthy(tm_get(fields, name)))) tm_push(wanted, name);
    }
    if (tm_len(wanted) == 0) RET0();
    dk_eq_rd r = Readers(context);
    tv changes = tm_tab();
    tv ps[TM_MAXRET];
    XN(DK_Extras_player_state, ps, context, tm_gets(info, "player"));
    double actual = tm_num(ps[0]);
    double manager = dk_eq_ptr(&r, dk_eq_global(context, 0x33264f8));
    double payload = tm_num(tm_gets(info, "payload"));
    TM_IPAIRS(wanted, i, name)
    {
        if (tm_isnil(tm_get(current, name))) tm_throw(CAT(S("Current character unavailable: "), name));
        tv entries;
        Catalog(context, name, &r, &entries);
        tv entry = tm_get(entries, tm_get(target, name));
        if (!tm_truthy(entry)) tm_throw(CAT(S("Character item unavailable: "), name));
        if (tm_eqs(name, "victory_pose") && !tm_truthy(tm_gets(context, "private_override")))
            if (!tm_truthy(TM_CALL(Ownership(context, &r), entry))) tm_error("Victory pose is not unlocked");
        tv before = dk_eq_read(&r, payload + Offset(name), 4);
        tv random = tm_eqs(name, "voice_pack") ? dk_eq_read(&r, payload + 0x148, 1) : NIL;
        if (tm_truthy(random) && !tm_eq(dk_eq_read(&r, actual + 0x28, 1), random)) tm_error("Voice state and loadout disagree; retry");
        tv value = (tm_truthy(random) && tm_byte(random, 1) == 1) ? S("random") : dk_eq_id(tm_num(dk_u32(before, 0)));
        if (!tm_eq(value, tm_get(current, name))) tm_throw(CAT(S("Character selection changed: "), name));
        if (!tm_eq(tm_get(target, name), tm_get(current, name)))
        {
            tv change = T("name", name, "entry", entry, "before", before);
            tm_sets(change, "random", random);
            tm_push(changes, change);
        }
    }
    dk_eq_check(&r);
    /* check: the reader's re-read of every span, as a function value */
    tv check = tm_fn(CheckFn, r.spans);
    RET1(T("changes", changes, "actual", ps[0], "pending", ps[1], "manager", N(manager), "check", check));
}

TM_EXPORT(DK_Character_apply)
{
    tv context = ARG(0), native = ARG(1), info = ARG(2), plan = ARG(3), check = ARG(4), step = ARG(5);
    if (!tm_truthy(plan)) RET0();
    /* Validate the complete read set before the first character mutation. */
    TM_CALL0(tm_gets(plan, "check"));
    double payload = tm_num(tm_gets(info, "payload"));
    double actual = tm_num(tm_gets(plan, "actual"));
    TM_IPAIRS(tm_gets(plan, "changes"), i, v)
    {
        TM_CALL0(check);
        TM_CALL(step, tm_gets(v, "name"));
        tv name = tm_gets(v, "name"), entry = tm_gets(v, "entry");
        if (tm_eqs(name, "voice_pack"))
        {
            double random = tm_eqs(tm_gets(entry, "id"), "random") ? 1 : 0;
            /* Native 0x18dd790 writes this byte in authoritative character state; payload+0x148 is persisted by
             * native commit. Preserve adjacent bytes. */
            tv before = dk_read(N(actual + 0x28), 1);
            if (!tm_truthy(before)) tm_error("Voice state unavailable");
            if (!tm_eq(before, tm_gets(v, "random"))) tm_error("Voice state and loadout disagree; retry");
            DK_EQ_NATIVE(native, "write_byte", N(actual + 0x28), before, N(random));
            DK_EQ_NATIVE(native, "write_byte", N(payload + 0x148), tm_gets(v, "random"), N(random));
            if (random == 0)
            {
                DK_EQ_NATIVE(native, "write_gear", N(payload + 0x134), tm_gets(v, "before"), tm_gets(entry, "value"));
                DK_EQ_NATIVE(native, "voice_pack", tm_gets(plan, "manager"), tm_gets(info, "player"), tm_gets(entry, "value"));
            }
        }
        else
        {
            DK_EQ_NATIVE(native, "write_gear", N(payload + Offset(name)), tm_gets(v, "before"), tm_gets(entry, "value"));
            tm_call1(tm_get(native, name), 3,
                     A(NIL, tm_gets(info, "player"), tm_eqs(name, "body_type") ? tm_gets(entry, "enum") : tm_gets(entry, "value")));
        }
    }
    (void)context;
    RET0();
}

TM_EXPORT(DK_Character_confirm)
{
    tv context = ARG(0), info = ARG(1), target = ARG(2), fields = ARG(3);
    tv wanted = tm_tab();
    TM_IPAIRS(dk_character_fields(), i, name)
    {
        if (!tm_isnil(tm_get(target, name)) && (tm_isnil(fields) || tm_truthy(tm_get(fields, name)))) tm_push(wanted, name);
    }
    if (tm_len(wanted) == 0) RET1(tm_tab());
    dk_eq_rd r = Readers(context);
    tv ps[TM_MAXRET];
    XN(DK_Extras_player_state, ps, context, tm_gets(info, "player"));
    double actual = tm_num(ps[0]), pending = tm_num(ps[1]);
    double profile = dk_eq_ptr(&r, dk_eq_global(context, 0x347cdd8));
    tv diff = tm_tab();
    TM_IPAIRS(wanted, i, name)
    {
        tv value = tm_get(target, name);
        if (tm_eqs(name, "voice_pack"))
        {
            int random = tm_eqs(value, "random") ? 1 : 0;
            if (tm_byte(dk_eq_read(&r, actual + 0x28, 1), 1) != random || tm_byte(dk_eq_read(&r, profile + 0x174, 1), 1) != random)
                tm_push(diff, S("random voice"));
            if (random == 0 && (!tm_eq(dk_eq_id(dk_eq_u32(&r, actual + 0x24)), value) || !tm_eq(dk_eq_id(dk_eq_u32(&r, pending + 0x28)), value) ||
                                !tm_eq(dk_eq_id(dk_eq_u32(&r, profile + Profile(name))), value)))
                tm_push(diff, name);
        }
        else
        {
            tv expected = dk_eq_hexnum(value);
            double offset = 0x2c;
            if (tm_eqs(name, "body_type"))
            {
                tv entries;
                Catalog(context, name, &r, &entries);
                tv entry = tm_get(entries, value);
                if (!tm_truthy(entry)) tm_error("Body type disappeared");
                expected = tm_gets(entry, "enum");
                offset = 0;
            }
            if (!tm_numeq(expected, dk_eq_u32(&r, actual + offset)) || !tm_numeq(expected, dk_eq_u32(&r, pending + offset)) ||
                !tm_eq(dk_eq_id(dk_eq_u32(&r, profile + Profile(name))), value))
                tm_push(diff, name);
        }
    }
    RET1(diff);
}
