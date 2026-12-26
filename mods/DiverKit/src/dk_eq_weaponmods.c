/* WeaponMods (original lines 1480-1758): a preset references a native per-weapon configuration slot, never copies
 * attachments between accounts or changes their saved configurations. */
#include "dk_eq.h"

#include <string.h>

#define SLOTS DK_WEAPONMODS_SLOT_COUNT
#define CAPACITY DK_WEAPONMODS_CAPACITY
#define STRIDE DK_WEAPONMODS_STRIDE

static tv Read(double at, double n)
{
    tv value = dk_read(N(at), n);
    if (!tm_truthy(value)) tm_error("Weapon configurations unavailable; open weapon customization once");
    if (tm_slen(value) != (size_t)n) tm_error("Incomplete weapon configuration data");
    return value;
}
static double U32(tv bytes, double o) { return tm_num(dk_u32(bytes, o)); } /* api.u32 where the original used it unchecked */

/* storage(context) -> base, address, value */
static double Storage(tv context, double* address, tv* value)
{
    *address = dk_eq_global(context, 0x347cef8);
    *value = Read(*address, 8);
    tv progression = dk_pointer(*value, 0);
    if (!tm_truthy(progression)) tm_error("Weapon configuration profile unavailable");
    return progression.n + DK_WEAPONMODS_STORAGE_OFFSET;
}

static double Selection(tv snapshot)
{
    tv slot = tm_or(tm_gets(snapshot, "primary_mod_slot"), N(1));
    if (!(tm_isnum(slot) && tm_fmod_lua(slot.n, 1) == 0 && slot.n >= 1 && slot.n <= SLOTS)) tm_error("Invalid primary weapon configuration slot");
    return slot.n;
}

static tv Lookup(tv context, double id)
{
    double global;
    tv profile;
    double base = Storage(context, &global, &profile);
    double found = 0;
    int have = 0;
    tv data = NIL;
    /* Bounded chunks avoid hundreds of VirtualQuery calls per application. */
    for (double start = 0; start <= CAPACITY - 1; start += 16)
    {
        tv block = Read(base + start * STRIDE, 16 * STRIDE);
        for (int i = 0; i <= 15; i++)
            if (tm_numeq(dk_u32(block, i * STRIDE), id))
            {
                if (have) tm_error("Ambiguous primary weapon configuration");
                found = base + (start + i) * STRIDE, have = 1;
                data = tm_sub(block, i * STRIDE + 1, (i + 1) * STRIDE);
            }
    }
    if (!tm_eq(Read(global, 8), profile)) tm_error("Weapon configuration profile changed");
    if (have && !tm_eq(Read(found, STRIDE), data)) tm_error("Weapon configuration changed; retry");
    tv plan = T("base", N(base), "global", N(global), "profile", profile, "id", N(id));
    if (have) tm_sets(plan, "entry", N(found)), tm_sets(plan, "bytes", data);
    return plan;
}

/* native_customization(context, id): the game's own catalog filter evidence */
typedef struct NC { tv context; double id; tv spans, evidence; } NC;
static tv Watch(NC* c, double at, double n)
{
    tv b = Read(at, n);
    tm_push(c->spans, T("at", N(at), "n", N(n), "bytes", b));
    return b;
}
static double Ptr(NC* c, double at)
{
    tv p = dk_pointer(Watch(c, at, 8), 0);
    if (!tm_truthy(p)) tm_error("Weapon resource catalog unavailable");
    return p.n;
}
static void NativeCustomization(void* u)
{
    /* The native weapon setter omits ALL categories when resource+50h is zero OR its category/weapon attachment query
     * has no results. +50h is the first entry of a zero-terminated category list, not a customization count. Missing
     * resources are NOT evidence that a weapon has no modifications. */
    NC* c = (NC*)u;
    tv context = c->context;
    double id = c->id;
    double inventory = Ptr(c, dk_eq_global(context, 0x33269e8));
    tv count = dk_u32(Watch(c, inventory + 0x1b44, 4), 0);
    tv first = dk_u32(Watch(c, inventory + 0x1b28, 4), 0);
    if (!(count.n > 0 && count.n <= 1024 && first.n + count.n <= 8192)) tm_error("Weapon resource inventory unavailable");
    tv descriptor = NIL;
    for (double i = 0; i <= count.n - 1; i++)
    {
        double at = inventory + (first.n + i) * 32;
        if (tm_numeq(dk_u32(Read(at, 4), 0), id))
        {
            if (tm_truthy(descriptor)) tm_error("Ambiguous weapon resource");
            descriptor = Watch(c, at, 20);
            if (!tm_numeq(dk_u32(descriptor, 0), id)) tm_error("Weapon resource changed");
        }
    }
    if (!tm_truthy(descriptor)) tm_error("Weapon resource not found");
    if (!tm_numeq(dk_u32(descriptor, 0x10), 1)) tm_error("Unexpected primary weapon resource category");
    tv key = tm_sub(descriptor, 9, 16);
    if (tm_eq(key, dk_eq_zero(8))) tm_error("Weapon resource key unavailable");
    double manager = Ptr(c, dk_eq_global(context, 0x346bf98));
    double resources = Ptr(c, manager + 0xf12cf0);
    /* Native 50ed80 probes 382 entries (16 bytes), then indexes 1308h-byte records at +17e0h. Compare raw 64-bit
     * keys without Lua number rounding. */
    double selected = 0, index = 0;
    int have = 0;
    for (double start = 0; start <= 381; start += 128)
    {
        double n = 382 - start < 128 ? 382 - start : 128;
        tv block = Read(resources + start * 16, n * 16);
        for (double i = 0; i <= n - 1; i++)
            if (tm_eq(tm_sub(block, i * 16 + 1, i * 16 + 8), key))
            {
                if (have) tm_error("Ambiguous weapon resource key");
                selected = resources + (start + i) * 16, have = 1;
                index = U32(block, i * 16 + 8);
            }
    }
    if (!(have && index < 382)) tm_error("Weapon resource record unavailable");
    tv record = Watch(c, selected, 12);
    if (!(tm_eq(tm_sub(record, 1, 8), key) && tm_numeq(dk_u32(record, 8), index))) tm_error("Weapon resource record changed");
    tv categories = Watch(c, resources + 0x17e0 + index * 0x1308 + 0x50, 40);
    double first_category = U32(categories, 0);
    tv evidence = T("first_category", N(first_category), "categories", dk_json_array(NIL), "applicable", N(0));
    c->evidence = evidence;
    tv accepted = tm_tab();
    for (int i = 0; i <= 9; i++)
    {
        double category = U32(categories, i * 4);
        if (category == 0) break;
        tm_push(tm_gets(evidence, "categories"), N(category));
        tm_set(accepted, N(category), B(1));
    }
#define ADD_APPLICABLE(k) tm_sets(evidence, "applicable", N(tm_num(tm_gets(evidence, "applicable")) + (k)))
    if (first_category != 0)
    {
        /* Mirror 1370390's include-locked query used by the weapon setter. It checks native catalog membership and the
         * attachment's weapon parent, not ownership. No native allocations/calls are needed here. */
        double blocks = U32(Watch(c, dk_eq_global(context, 0x348da98), 4), 0);
        if (!(blocks > 0 && blocks <= 64)) tm_error("Weapon attachment catalog unavailable");
        double table_at = dk_eq_global(context, 0x37c5b50);
        tv candidates = tm_tab();
        double total = 0;
        for (double block = 0; block <= blocks - 1; block++)
        {
            tv header = Watch(c, Ptr(c, table_at + block * 8), 12);
            double n = U32(header, 8);
            total += n;
            if (!(total <= 8192)) tm_error("Weapon attachment catalog out of bounds");
            if (n > 0)
            {
                tv array = dk_pointer(header, 0);
                if (!tm_truthy(array)) tm_error("Weapon attachment entries unavailable");
                for (double start = 0; start <= n - 1; start += 32)
                {
                    double size = n - start < 32 ? n - start : 32;
                    tv data = Watch(c, array.n + start * 0x58, size * 0x58);
                    for (double i = 0; i <= size - 1; i++)
                    {
                        tv row = tm_sub(data, i * 0x58 + 1, (i + 1) * 0x58);
                        double types = U32(row, 0x38);
                        if (!(types <= 64)) tm_error("Weapon attachment categories out of bounds");
                        if (types > 0)
                        {
                            tv at = dk_pointer(row, 0x30);
                            if (!tm_truthy(at)) tm_error("Weapon attachment categories unavailable");
                            double category = U32(Watch(c, at.n, 4), 0);
                            /* The native query requires its primary category (the first type) in 1..9 and in the
                             * resource list. */
                            if (category >= 1 && category <= 9 && tm_truthy(tm_get(accepted, N(category))))
                            {
                                double item = U32(row, 8);
                                if (item == 0x1d25aa9d) ADD_APPLICABLE(1);
                                else tm_set(candidates, N(item), N(tm_numor(tm_get(candidates, N(item)), 0) + 1));
                            }
                        }
                    }
                }
            }
        }
        if (!(total > 0)) tm_error("Weapon attachment catalog not loaded");
        tm_sets(evidence, "catalog_entries", N(total));
        if (!tm_empty(candidates))
        {
            double progression = Ptr(c, dk_eq_global(context, 0x347cef8));
            double pcount = U32(Watch(c, progression + dk_cat_count_at(), 4), 0);
            if (!(pcount > 0 && pcount <= dk_cat_capacity())) tm_error("Weapon attachment progression unavailable");
            double base = progression + dk_cat_index_at();
            tv matched = tm_tab();
            for (double start = 0; start <= pcount - 1; start += 128)
            {
                double n = pcount - start < 128 ? pcount - start : 128;
                tv data = Watch(c, base + start * 24, n * 24);
                for (double i = 0; i <= n - 1; i++)
                {
                    double item = U32(data, i * 24 + 8);
                    if (tm_truthy(tm_get(candidates, N(item))) && !tm_truthy(tm_get(matched, N(item))))
                    {
                        /* This query uses +0x0c, unlike stratagem ownership's +0x10 parent. Both are backward row
                         * distances. */
                        double distance = U32(data, i * 24 + 0xc), row = start + i;
                        if (!(distance <= row)) tm_error("Invalid weapon attachment parent");
                        double parent = U32(Watch(c, base + (row - distance) * 24 + 8, 4), 0);
                        if (parent == id)
                        {
                            tm_set(matched, N(item), B(1));
                            ADD_APPLICABLE(tm_num(tm_get(candidates, N(item))));
                        }
                    }
                }
            }
        }
    }
#undef ADD_APPLICABLE
    TM_IPAIRS(c->spans, i, span)
    {
        if (!tm_eq(Read(tm_num(tm_gets(span, "at")), tm_num(tm_gets(span, "n"))), tm_gets(span, "bytes"))) tm_error("Weapon resource catalog changed; retry");
    }
    tm_sets(evidence, "reason", S(first_category == 0 ? "native_unmodified"
                                  : tm_numeq(tm_gets(evidence, "applicable"), 0) ? "native_filtered_no_choices"
                                                                                 : "native_choices_available"));
}

static int PayloadMatches(tv context, double payload, tv plan)
{
    tv b = Read(payload, 0x54);
    if (!tm_eq(dk_u32(b, 0), tm_gets(plan, "id"))) return 0;
    tv have = tm_tab();
    int empty = 1;
    for (int i = 0; i <= 9; i++)
    {
        double category = U32(b, 4 + i * 4), value = U32(b, 0x2c + i * 4);
        if (category != 0xffffffff)
        {
            if (!(category < 10 && tm_isnil(tm_get(have, N(category))))) tm_error("Invalid weapon modification payload");
            tm_set(have, N(category), N(value));
            empty = 0;
        }
        else if (value != 0) return 0;
    }
    int matches = 1;
    tv settings = tm_gets(plan, "settings");
    for (int i = 0; i <= 9; i++)
        if (!tm_eq(tm_or(tm_get(have, N(i)), N(0)), dk_u32(settings, i * 4))) { matches = 0; break; }
    if (matches) { tm_sets(plan, "payload_mode", S("saved_configuration")); return 1; }
    if (!empty) return 0;
    /* Accept an absent list only when the game's own catalog filter explains it. Missing resources or dropped
     * attachments on an eligible weapon still fail confirmation; saved configurations are never cleared or
     * rewritten. */
    NC c = {context, tm_num(tm_gets(plan, "id")), tm_tab(), NIL};
    tv err;
    int ok = tm_pcallc(NativeCustomization, &c, &err);
    tv evidence = c.evidence;
    tm_sets(plan, "native_filter", ok ? evidence : NIL);
    tm_sets(plan, "native_filter_error", ok ? NIL : tm_tostring(err));
    int filtered = ok && tm_numeq(tm_gets(evidence, "applicable"), 0);
    tm_sets(plan, "payload_mode", filtered ? tm_gets(evidence, "reason") : S("unconfirmed"));
    if (filtered && !tm_eq(Read(payload, 0x54), b)) tm_error("Weapon modification payload changed");
    return filtered;
}

TM_EXPORT(DK_WeaponMods_preflight)
{
    tv context = ARG(0), info = ARG(1), target = ARG(2), current = ARG(3), enabled = ARG(4), report = ARG(5);
    if (!tm_truthy(enabled)) RET1(NIL);
    tv idv = dk_eq_hexnum(tm_gets(target, "primary"));
    if (!tm_truthy(idv)) tm_error("Invalid primary weapon");
    double slot = Selection(target);
    tv plan = Lookup(context, idv.n);
    tm_sets(plan, "slot", N(slot));
    if (tm_isnil(tm_gets(plan, "entry")))
    {
        /* Weapons without a customization record still use the normal selection path. Old presets default to slot 1
         * and never need new file fields. */
        if (slot != 1) tm_error("Save this weapon configuration in the Armory first");
        tm_sets(plan, "absent", B(1));
        if (tm_truthy(report)) TM_CALL(report, S("apply.primary_mods"), S("no_saved_configuration"));
        RET1(plan);
    }
    tv bytes = tm_gets(plan, "bytes");
    double active = U32(bytes, 8);
    if (!(active == 0xffffffff || active < SLOTS)) tm_error("Unknown weapon configuration layout");
    tm_sets(plan, "settings", tm_sub(bytes, 13 + (slot - 1) * 40, 12 + slot * 40));
    int sw = active != slot - 1;
    tm_sets(plan, "switch", B(sw));
    if (sw)
    {
        tv pending = Read(tm_num(tm_gets(plan, "base")) + 0x12800, 58);
        if (!(tm_numeq(dk_u32(pending, 0), 0) || tm_numeq(dk_u32(pending, 4), 0xffffffff) || tm_eq(tm_sub(pending, 49, 58), dk_eq_zero(10))))
            tm_error("Finish editing weapon modifications in the Armory first");
        tm_sets(plan, "pending", pending);
    }
    int rebuild = !tm_eq(tm_gets(target, "primary"), tm_gets(current, "primary")) || sw ||
                  (!tm_truthy(tm_gets(info, "armory")) && !PayloadMatches(context, tm_num(tm_gets(info, "payload")), plan));
    tm_sets(plan, "rebuild", B(rebuild));
    if (tm_truthy(report))
    {
        TM_CALL(report, S("apply.primary_mod_slot"), N(slot));
        tv mode = tm_gets(plan, "payload_mode");
        if (tm_eqs(mode, "native_unmodified") || tm_eqs(mode, "native_filtered_no_choices")) TM_CALL(report, S("apply.primary_mods"), mode);
    }
    RET1(plan);
}

static void Check(tv plan)
{
    if (!tm_truthy(plan)) return;
    if (!tm_eq(Read(tm_num(tm_gets(plan, "global")), 8), tm_gets(plan, "profile"))) tm_error("Weapon configuration profile changed");
    if (tm_truthy(tm_gets(plan, "entry")))
    {
        if (!tm_eq(Read(tm_num(tm_gets(plan, "entry")), STRIDE), tm_gets(plan, "bytes"))) tm_error("Saved weapon configuration changed; retry");
        if (tm_truthy(tm_gets(plan, "pending")) && !tm_eq(Read(tm_num(tm_gets(plan, "base")) + 0x12800, 58), tm_gets(plan, "pending")))
            tm_error("Weapon editor changed; retry");
    }
}
TM_EXPORT(DK_WeaponMods_check) { Check(ARG(1)); RET0(); }

static int CaptureCheck(tv env, int argc, const tv* argv, tv* rets)
{
    tv context = tm_geti(env, 1), plan = tm_geti(env, 2);
    Check(plan);
    if (!tm_truthy(tm_gets(plan, "entry")))
    {
        tv again = Lookup(context, tm_num(tm_gets(plan, "id")));
        if (!(tm_eq(tm_gets(again, "profile"), tm_gets(plan, "profile")) && !tm_truthy(tm_gets(again, "entry")))) tm_error("Weapon configuration changed; retry");
    }
    return 0;
}

TM_EXPORT(DK_WeaponMods_capture)
{
    tv context = ARG(0), primary = ARG(1);
    if (!tm_truthy(X1(DK_Compat_verify, context))) tm_error("Game compatibility evidence changed");
    tv idv = dk_eq_hexnum(primary);
    if (!tm_truthy(idv)) tm_error("Invalid primary weapon");
    if (idv.n == 0) tm_error("Primary weapon unavailable");
    tv plan = Lookup(context, idv.n);
    double slot = 1;
    const char* source = "no_saved_configuration";
    if (tm_truthy(tm_gets(plan, "entry")))
    {
        double active = U32(tm_gets(plan, "bytes"), 8);
        if (!(active == 0xffffffff || active < SLOTS)) tm_error("Unknown weapon configuration layout");
        slot = active == 0xffffffff ? 1 : active + 1;
        source = active == 0xffffffff ? "stock_default" : "native_saved_slot";
        tv pending = Read(tm_num(tm_gets(plan, "base")) + 0x12800, 58);
        tm_sets(plan, "pending", pending);
        if (!(!tm_numeq(dk_u32(pending, 0), idv.n) || tm_numeq(dk_u32(pending, 4), 0xffffffff) || tm_eq(tm_sub(pending, 49, 58), dk_eq_zero(10))))
            tm_error("Finish editing weapon modifications in the Armory first");
    }
    RET3(N(slot), tm_fn(CaptureCheck, ARR(context, plan)), S(source));
}

TM_EXPORT(DK_WeaponMods_apply)
{
    tv context = ARG(0), native = ARG(1), plan = ARG(2), check = ARG(3), changed = ARG(4);
    if (!tm_truthy(plan) || !tm_truthy(tm_gets(plan, "switch"))) RET0();
    TM_CALL0(check);
    Check(plan);
    if (!tm_truthy(X1(DK_Compat_verify, context))) tm_error("Game compatibility evidence changed");
    TM_CALL(changed, S("primary_modifications"));
    if (!tm_truthy(DK_EQ_NATIVE(native, "weapon_mod_slot", tm_gets(plan, "base"), tm_gets(plan, "id"), N(tm_num(tm_gets(plan, "slot")) - 1))))
        tm_error("Weapon configuration switch rejected");
    tv data = Read(tm_num(tm_gets(plan, "entry")), STRIDE);
    if (!tm_numeq(dk_u32(data, 8), tm_num(tm_gets(plan, "slot")) - 1)) tm_error("Weapon configuration switch not confirmed");
    /* A slot selection must not overwrite saved attachment choices. */
    if (!tm_eq(tm_sub(data, 13, 132), tm_sub(tm_gets(plan, "bytes"), 13, 132))) tm_error("Saved weapon configurations changed during selection");
    tm_sets(plan, "bytes", data);
    tm_sets(plan, "pending", NIL);
    RET0();
}

static int Confirm(tv context, tv payload, tv plan)
{
    if (!tm_truthy(plan) || tm_truthy(tm_gets(plan, "absent"))) return 1;
    Check(plan);
    return tm_numeq(dk_u32(tm_gets(plan, "bytes"), 8), tm_num(tm_gets(plan, "slot")) - 1) && PayloadMatches(context, tm_num(payload), plan);
}
TM_EXPORT(DK_WeaponMods_confirm) { RET1(B(Confirm(ARG(0), ARG(1), ARG(2)))); }

TM_EXPORT(DK_WeaponMods_confirm_armory)
{
    tv plan = ARG(1);
    if (!tm_truthy(plan) || tm_truthy(tm_gets(plan, "absent"))) RET1(B(1));
    Check(plan);
    RET1(B(tm_numeq(dk_u32(tm_gets(plan, "bytes"), 8), tm_num(tm_gets(plan, "slot")) - 1)));
}

TM_EXPORT(DK_WeaponMods_diagnostics)
{
    tv payload = ARG(1), plan = ARG(2);
    if (!tm_truthy(plan) || tm_truthy(tm_gets(plan, "absent"))) RET1(T("saved_configuration", B(0)));
    tv data = Read(tm_num(tm_gets(plan, "entry")), STRIDE), equipped = Read(tm_num(payload), 0x54);
    tv expected = dk_json_array(NIL), slots = dk_json_array(NIL), values = dk_json_array(NIL);
    tv settings = tm_gets(plan, "settings");
    for (int i = 0; i <= 9; i++)
    {
        tm_push(expected, TM_FORMAT("0x%08X", dk_u32(settings, i * 4)));
        tm_push(slots, dk_u32(equipped, 4 + i * 4));
        tm_push(values, TM_FORMAT("0x%08X", dk_u32(equipped, 0x2c + i * 4)));
    }
    tv out = T("weapon", TM_FORMAT("0x%08X", tm_gets(plan, "id")), "slot", tm_gets(plan, "slot"), "active", dk_u32(data, 8),
               "saved_record_changed", B(!tm_eq(data, tm_gets(plan, "bytes"))), "expected", expected, "categories", slots, "actual", values);
    tm_sets(out, "payload_mode", tm_gets(plan, "payload_mode"));
    tm_sets(out, "native_filter", tm_gets(plan, "native_filter"));
    tm_sets(out, "native_filter_error", tm_gets(plan, "native_filter_error"));
    RET1(out);
}

TM_EXPORT(DK_WeaponMods_mission_matches)
{
    tv context = ARG(0), payload = ARG(1), snapshot = ARG(2);
    tv plan = X1(DK_WeaponMods_preflight, context, T("payload", payload), snapshot, snapshot, B(1));
    RET1(B((!tm_truthy(plan) || !tm_truthy(tm_gets(plan, "switch"))) && Confirm(context, payload, plan)));
}
