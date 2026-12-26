/* Cosmetics (original lines 4635-4735): the native text lookup, the title/player card/booster and character
 * pickers' choices, vehicle paint choices, and saving a choice into a preset. MinistryOverride (4736-4782): removed in this
 * copy, see below. */
#include "dk_fl.h"
#include "dk_ui.h"

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int (*dk_fl_query_hook)(double address, uint32_t* state, uint32_t* protect);

/* VirtualQuery(address, region, 48) == 48, with region's State (+32) and Protect (+36) */
static int Query(double address, uint32_t* state, uint32_t* protect)
{
    if (dk_fl_query_hook) return dk_fl_query_hook(address, state, protect);
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mbi;
    if (VirtualQuery((const void*)(uintptr_t)address, &mbi, sizeof mbi) != 48) return 0;
    *state = mbi.State, *protect = mbi.Protect;
    return 1;
#else
    (void)address, (void)state, (void)protect;
    return 0;
#endif
}

static tv Pointer(double at) { return dk_pointer(dk_read(N(at), 8), 0); }

typedef struct Lookup { double address; } Lookup;
FL_FN(LookupFn)
{
    Lookup* l = (Lookup*)tm_rawp(env);
    tv key = ARG(0);
    if (tm_numeq(key, 0)) RET0();
    double p = (double)DK_NATIVE(l->address, (uint64_t)(uint32_t)tm_num(key));
    if (p == 0) RET0();
    tv out = tm_tab();
    for (int i = 0; i <= 255; i++)
    {
        tv v = dk_read(N(p + i), 1);
        if (!tm_truthy(v)) RET0();
        if (tm_byte(v, 1) == 0)
        {
            tv text = tm_gsub(tm_tconcat(out, "", 1, -1), S("[%z\1-\31]"), S(" "), -1, NULL);
            tv caps[16];
            if (tm_slen(text) != 0 && !tm_matchc(text, "^#ID%[", caps)) RET1(text);
            RET0();
        }
        tm_push(out, v);
    }
    RET0();
}

TM_EXPORT(DK_Cosmetics_localizer)
{
    /* Verified 0x1780210 calls the engine lookup with a uint32 key in ECX through engine+0x10 / +0x3e8. Read only; no
     * fallback scratch-buffer writes. */
    tv context = ARG(0);
    tv root = Pointer(tm_num(fl_global(context, 0x3326308)));
    if (!tm_truthy(root)) RET0();
    tv engine = Pointer(root.n + 0x10);
    if (!tm_truthy(engine)) RET0();
    tv address = Pointer(engine.n + 0x3e8);
    if (!tm_truthy(address)) RET0();
    uint32_t state, protect;
    if (!Query(address.n, &state, &protect)) RET0();
    if (state != 0x1000 || !(protect == 0x10 || protect == 0x20 || protect == 0x40 || protect == 0x80)) RET0();
    Lookup* l = (Lookup*)tm_raw_new(sizeof(Lookup));
    l->address = address.n;
    RET1(tm_fn(LookupFn, tm_rawv(l)));
}

/* Extras.specs (base, stride) of the cosmetics read here */
static int Spec(tv name, double* base, double* stride)
{
    if (tm_eqs(name, "title")) { *base = 0x32af3e0, *stride = 104; return 1; }
    if (tm_eqs(name, "player_card")) { *base = 0x32c9960, *stride = 24; return 1; }
    if (tm_eqs(name, "booster")) { *base = 0x32fda90, *stride = 56; return 1; }
    return 0;
}

static tv Localizer(tv context)
{
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_export_fn(DK_Cosmetics_localizer), 1, &context, r, &n)) return NIL;
    return r[0];
}

TM_EXPORT(DK_Cosmetics_read)
{
    tv context = ARG(0), name = ARG(2), title_icons = ARG(3);
    tv Apply = dk_apply_table();
    if (tm_truthy(X1(DK_Character_is_field, name)))
    {
        tv token = DK_CALLT(Apply, "session", context);
        tv lookup = Localizer(context);
        tv choices = X1(DK_Character_choices, context, name, lookup);
        if (!tm_eq(DK_CALLT(Apply, "session", context), token)) tm_error("Loadout screen changed");
        RET1(choices);
    }
    tv native = DK_CALLT(Apply, "bind", context);
    tv token = DK_CALLT(Apply, "session", context);
    tv choices = X1(DK_Extras_choices, context, native, name);
    double base = 0, stride = 0;
    int haveSpec = Spec(name, &base, &stride);
    tv lookup = Localizer(context);
    tv art = tm_tab();
    if (tm_truthy(title_icons)) TM_IPAIRS(title_icons, ii, icon) { (void)ii; tm_set(art, tm_gets(icon, "id"), icon); }
    int title = tm_eqs(name, "title");
    TM_IPAIRS(choices, ci, choice)
    {
        (void)ci;
        if (!haveSpec) tm_error("attempt to index local 'spec' (a nil value)");
        double at = tm_num(tm_gets(context, "game")) + tm_num(X1(DK_Compat_address, context, N(base))) + tm_num(tm_gets(choice, "index")) * stride;
        tv bytes = dk_read(N(at), stride);
        if (!tm_truthy(bytes)) tm_error("Cosmetic descriptor unreadable");
        if (!tm_eq(dk_u32(bytes, 0), tm_tonumber_base(tm_sub1(tm_gets(choice, "id"), 3), 16))) tm_error("Cosmetic changed during read");
        tv label = NIL;
        if (tm_truthy(lookup))
        {
            tv key = dk_u32(bytes, title ? 8 : 16);
            tv r[TM_MAXRET];
            int n;
            if (tm_pcall(lookup, 1, &key, r, &n)) label = r[0];
            if (!tm_truthy(label) && tm_eqs(name, "player_card"))
            {
                tv k2 = dk_u32(bytes, 20);
                if (tm_pcall(lookup, 1, &k2, r, &n)) label = r[0];
            }
        }
        tm_sets(choice, "label_fallback", B(!tm_truthy(label)));
        tm_sets(choice, "label", tm_truthy(label) ? label : CAT(S(title ? "Title " : "Player card "), TM_FORMAT("%02d", N(tm_num(tm_gets(choice, "index")) + 1))));
        if (title) tm_sets(choice, "art", tm_get(art, tm_gets(choice, "id")));
        else
        {
            /* hash(bytes:sub(9, 16)); engine.Application.can_get('material', ...) is the game-archive index here */
            char resource[17];
            for (int i = 0; i < 8; i++) snprintf(resource + 2 * i, 3, "%02x", (unsigned)tm_su8(bytes, (size_t)(15 - i)));
            if (strcmp(resource, "0000000000000000") && dk_icons_available("material", resource))
                tm_sets(choice, "art", T("id", CAT(S("card:"), tm_gets(choice, "id")), "kind", S("player_card"), "material", S(resource)));
        }
    }
    if (!tm_eq(DK_CALLT(Apply, "session", context), token)) tm_error("Loadout screen changed");
    RET1(dk_json_array(choices));
}

TM_EXPORT(DK_Cosmetics_read_skins)
{
    tv context = ARG(0);
    tv Apply = dk_apply_table();
    tv token = DK_CALLT(Apply, "session", context);
    if (!tm_truthy(X1(DK_Compat_verify, context))) tm_error("Game compatibility evidence changed");
    tv lookup = Localizer(context);
    tv choices = X1(DK_VehicleSkins_choices, context, lookup);
    if (!tm_eq(DK_CALLT(Apply, "session", context), token)) tm_error("Loadout screen changed");
    RET1(choices);
}

TM_EXPORT(DK_Cosmetics_select_skin)
{
    tv context = ARG(0), store = ARG(1), index = ARG(2), category = ARG(3), value = ARG(4), current = ARG(5);
    tv Apply = dk_apply_table();
    tv token = DK_CALLT(Apply, "session", context);
    tv preset = tm_get(tm_gets(tm_gets(store, "db"), "presets"), index);
    if (!tm_truthy(preset)) tm_error("No preset selected");
    tv base = tm_gets(tm_gets(preset, "loadout"), "vehicle_skins");
    if (!tm_truthy(base)) base = tm_truthy(current) ? tm_gets(current, "vehicle_skins") : current;
    tv values = X1(DK_VehicleSkins_choose, context, base, category, value);
    if (!tm_eq(DK_CALLT(Apply, "session", context), token)) tm_error("Loadout screen changed");
    return tm_method(store, "set_vehicle_skins", 3, A(index, values, current), rets);
}

TM_EXPORT(DK_Cosmetics_select)
{
    tv context = ARG(0), store = ARG(1), index = ARG(2), name = ARG(3), value = ARG(4), current = ARG(5);
    tv Apply = dk_apply_table();
    tv native = DK_CALLT(Apply, "bind", context);
    tv token = DK_CALLT(Apply, "session", context);
    int allowed = 0;
    tv choices = tm_truthy(X1(DK_Character_is_field, name)) ? X1(DK_Character_choices, context, name) : X1(DK_Extras_choices, context, native, name);
    TM_IPAIRS(choices, i, entry)
    {
        (void)i;
        if (tm_eq(tm_gets(entry, "id"), value)) { allowed = 1; break; }
    }
    if (!allowed) tm_error("This item is no longer unlocked or available");
    if (!tm_eq(DK_CALLT(Apply, "session", context), token)) tm_error("Loadout screen changed");
    return tm_method(store, "set_cosmetic", 4, A(index, name, value, current), rets);
}

/* ---- MinistryOverride ----------------------------------------------------------------------------------------------- */
/* REMOVED in 8.14.38-cookie.3 (Cookie's Jar): the original's hidden click sequence could turn off the ownership checks and
 * the one-of-each stratagem rule for presets. Here both rules always hold, whatever an older presets file has saved. The
 * object stays because the panel calls its reset and step. */
FL_FN(MONothing) { RET0(); }

TM_EXPORT(DK_MinistryOverride_new)
{
    tv context = ARG(0), report = tm_truthy(ARG(2)) ? ARG(2) : tm_noop_fn();
    tm_sets(context, "private_override", B(0));
    tm_sets(context, "private_multiselect", B(0));
    TM_CALL(report, S("ownership_checks"), B(1));
    TM_CALL(report, S("duplicate_stratagems_allowed"), B(0));
    tv self = tm_tab();
    tm_sets(self, "reset", tm_fn(MONothing, NIL));
    tm_sets(self, "step", tm_fn(MONothing, NIL));
    RET1(self);
}
