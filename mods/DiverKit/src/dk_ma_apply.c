/* Apply (original lines 3775-4317): native bindings, the loadout session check, ownership checks, the apply plan
 * (preflight), differences, the equipment-card refresh, and the apply operation (new: start/poll/cancel).
 *
 * The module table (dk_apply_table()) holds every function with the original's parameter count; calls the original
 * made through `M.x` / `Model.x` go through the tables (HD2 Transmog wraps Apply.new and Model's snapshot functions).
 * Natives are function values calling dk_native with the original's signature. Deviations: VirtualQuery's
 * commit/execute test is tm_mem_executable_image (it also requires an image page: these are game.dll code); bind
 * iterates the function list in the original's source order (LuaJIT's pairs order is unspecified; it only decides
 * which unavailable function an error names); the Extras/Character field lists and Extras.specs offsets the original
 * read from those modules are their constant values here. */
#include "dk.h"

#include <string.h>

static tv applyTable;
#define MODEL(name, ...) DK_CALLT(dk_model_table(), (name), __VA_ARGS__)

static void Check(int ok, const char* msg) { if (!ok) tm_error("%s", msg); }
static void CheckV(int ok, tv msg) { if (!ok) tm_throw(msg); }

static const char* kExtrasFields[3] = {"title", "player_card", "booster"};
static const double kExtrasProfile[3] = {0x170, 0x168, 0x15c};
#define BOOSTER_OFFSET 0x130
static const char* kCharacterFields[3] = {"body_type", "victory_pose", "voice_pack"};

static tv reason(tv value) { return tm_gsub(tm_tostring(value), S("^.-:%d+: "), S(""), -1, NULL); }
static double number(tv value)
{
    if (!tm_isstr(value)) tm_error("attempt to index local 'value' (a %s value)", tm_typename(value));
    tv n = tm_tonumber_base(tm_sub1(value, 3), 16);
    Check(tm_truthy(n), "Invalid item ID");
    return n.n;
}

/* readers(context) */
static tv Rd(double at, double n) { tv b = dk_read(N(at), n); Check(tm_truthy(b), "Game data unavailable"); return b; }
static double U32(double at) { tv v = dk_u32(Rd(at, 4), 0); Check(tm_truthy(v), "Invalid integer"); return v.n; }
static double Ptr(double at) { tv v = dk_pointer(Rd(at, 8), 0); Check(tm_truthy(v), "Game pointer unavailable"); return v.n; }
static int Byte(tv s) { return tm_byte(s, 1); }

static double Game(tv context) { return tm_num(tm_gets(context, "game")); }
static double Addr(tv context, double rva) { return Game(context) + tm_num(X1(DK_Compat_address, context, N(rva))); }

/* ---- natives ---------------------------------------------------------------------------------------------------------- */
static const struct { const char* name; double rva; const char* sig; } kFunctions[] = {
    {"armory_commit", 0x1455a00, "void (*)(void *, bool)"},
    {"armory_preview", 0x18e1f20, "void (*)(void *)"},
    {"weapon_mod_slot", 0x1035130, "bool (*)(void *, uint32_t, uint32_t)"},
    {"weapon", 0x1365e60, "void (*)(void *, void *, uint32_t, uint32_t, uint32_t)"},
    {"armor", 0x8760b0, "void (*)(void *, uint32_t, uint32_t)"},
    {"helmet", 0x875cd0, "void (*)(void *, uint32_t, uint32_t)"},
    {"cape", 0x875ec0, "void (*)(void *, uint32_t, uint32_t)"},
    {"stratagem", 0x189cf80, "void (*)(void *, uint32_t, uint32_t)"},
    {"rebuild", 0x189d050, "void (*)(void *, uint64_t)"},
    {"available", 0x136fb90, "bool (*)(void *, uint32_t)"},
    {"commit", 0x1751280, "void (*)(void *)"},
    {"refresh", 0x189c6b0, "void (*)(void *, void *, bool, bool)"},
    {"equipment_icons", 0x18989e0, "void (*)(void *)"},
    {"title", 0x877060, "void (*)(void *, uint32_t, uint32_t)"},
    {"player_card", 0x876ed0, "void (*)(void *, uint32_t, uint32_t)"},
    {"title_available", 0x1266140, "bool (*)(void *)"},
    {"booster", 0x875800, "void (*)(void *, uint32_t, uint32_t)"},
    {"booster_available", 0x875110, "bool (*)(void *, uint64_t, uint32_t)"},
    {"booster_selectable", 0x875270, "bool (*)(void *, void *, uint32_t)"},
    {"booster_icon", 0x1893c70, "void (*)(void *, uint32_t)"},
    {"booster_notify", 0xbe5eb0, "void (*)(void *, uint32_t, uint32_t)"},
    {"vehicle_skins", 0x6ee790, "bool (*)(void *, void *)"},
    {"body_type", 0x874f80, "void (*)(void *, uint32_t, uint32_t)"},
    {"victory_pose", 0x876a50, "void (*)(void *, uint32_t, uint32_t)"},
    {"voice_pack", 0x8762a0, "void (*)(void *, uint32_t, uint32_t)"},
};

typedef struct Native { double at; int nargs; char kind[8]; char ret; } Native;

static char Kind(const char* t)
{
    while (*t == ' ') t++;
    if (!strncmp(t, "void *", 6) || !strncmp(t, "void*", 5)) return 'p';
    if (!strncmp(t, "uint32_t", 8)) return 'u';
    if (!strncmp(t, "uint64_t", 8)) return 'q';
    if (!strncmp(t, "bool", 4)) return 'b';
    if (!strncmp(t, "void", 4)) return 'v';
    return 'p';
}

static uint64_t ArgOf(tv v, char kind)
{
    if (tm_isnil(v)) return 0;
    if (tm_isbool(v)) return (uint64_t)v.b;
    /* a 64-bit value a double cannot hold exactly (a peer id) is passed as its 8 little-endian bytes */
    if (tm_isstr(v) && tm_slen(v) == 8 && kind == 'q') return tm_su64(v, 0);
    double n = tm_num(v);
    switch (kind)
    {
    case 'b': return n != 0;
    case 'u': return (uint32_t)(int64_t)n;
    default: return n < 0 ? (uint64_t)(int64_t)n : (uint64_t)n;
    }
}

static int CallNative(tv env, int argc, const tv* argv, tv* rets)
{
    Native* f = (Native*)tm_rawp(env);
    uint64_t a[8];
    for (int i = 0; i < f->nargs; i++) a[i] = ArgOf(ARG(i), f->kind[i]);
    uint64_t r = dk_native(f->at, f->nargs, a);
    if (f->ret == 'b') RET1(B((r & 0xff) != 0));
    if (f->ret == 'u') RET1(N((double)(uint32_t)r));
    return 0;
}

static tv NativeFn(double at, const char* sig)
{
    Native* f = (Native*)tm_raw_new(sizeof(Native));
    f->at = at;
    f->ret = Kind(sig);
    const char* p = strstr(sig, "(*)(");
    p = p ? p + 4 : "";
    f->nargs = 0;
    while (*p && *p != ')' && f->nargs < 8)
    {
        f->kind[f->nargs++] = Kind(p);
        while (*p && *p != ',' && *p != ')') p++;
        if (*p == ',') p++;
    }
    return tm_fn(CallNative, tm_rawv(f));
}

static int WriteGear(tv env, int argc, const tv* argv, tv* rets)
{
    double at = tm_num(ARG(0));
    tv expected = ARG(1);
    uint32_t id = (uint32_t)(int64_t)tm_num(ARG(2));
    Check(tm_eq(dk_read(N(at), 4), expected), "Equipment changed before apply");
    tv value = tm_le_u32(id);
    Check(dk_write(at, tm_cstr(value), 4), "Equipment write failed");
    Check(tm_eq(dk_read(N(at), 4), value), "Equipment write not confirmed");
    return 0;
}

static int WriteByte(tv env, int argc, const tv* argv, tv* rets)
{
    double at = tm_num(ARG(0));
    tv expected = ARG(1);
    Check(tm_slen(expected) == 1 && tm_eq(dk_read(N(at), 1), expected), "Character flag changed before apply");
    unsigned char data = (unsigned char)(int64_t)tm_num(ARG(2));
    Check(dk_write(at, &data, 1), "Character flag write failed");
    Check(tm_eq(dk_read(N(at), 1), SL(&data, 1)), "Character flag write not confirmed");
    return 0;
}

TM_EXPORT(DK_Apply_bind)
{
    tv context = ARG(0);
    Check(tm_eq(N(dk_game_base()), tm_gets(context, "game")), "Game module changed");
    Check(tm_truthy(X1(DK_Compat_verify, context)), "Game compatibility evidence changed");
    tv native = tm_tab();
    for (size_t i = 0; i < sizeof kFunctions / sizeof *kFunctions; i++)
    {
        double at = Addr(context, kFunctions[i].rva);
        CheckV(at >= 0 && tm_mem_executable_image((uint64_t)at), CAT(S("Apply function not executable: "), S(kFunctions[i].name)));
        tm_sets(native, kFunctions[i].name, NativeFn(at, kFunctions[i].sig));
    }
    tm_sets(native, "write_gear", tm_fn_arity(tm_fn(WriteGear, NIL), 3, 0));
    tm_sets(native, "write_byte", tm_fn_arity(tm_fn(WriteByte, NIL), 3, 0));
    RET1(native);
}

/* ---- session ------------------------------------------------------------------------------------------------------------ */
TM_EXPORT(DK_Apply_session)
{
    tv context = ARG(0);
    tv r[TM_MAXRET];
    XN(DK_Screen_identity, r, context);
    tv token = r[0], info = r[2];
    Check(tm_truthy(token) && tm_truthy(info), "Open the stratagem selection screen");
    double owner = tm_num(tm_gets(info, "owner")), card = tm_num(tm_gets(info, "card"));
    Check(Byte(Rd(owner + 0x2808, 1)) == 0, "Loadout screen is transitioning");
    Check(Byte(Rd(owner + 0x273990, 1)) == 0, "Close the equipment selector first");
    Check(Byte(Rd(card + 0x1ee0c, 1)) == 1, "Local player card is unavailable");
    double players = Ptr(Addr(context, 0x3326468));
    double count = U32(players + 0x84);
    Check(count >= 1 && count <= 4, "Player list is unavailable");
    Check(U32(players + 0x88) >= 1, "Local player is unavailable");
    double local_player = Ptr(players + 0xe8);
    tm_sets(info, "player", N(U32(local_player + 8)));
    double player = tm_num(tm_gets(info, "player"));
    Check(player == U32(card + 0x1edf8), "Local player changed");
    int found = 0;
    for (double i = 0; i <= count - 1; i++)
    {
        if (U32(Ptr(players + 0xe8 + i * 8) + 8) == player)
        {
            Check(!found, "Ambiguous local player");
            found = 1;
            Check(((uint32_t)U32(players + 0x3ac + i * 32) & 0x808) == 0, "Unready before applying a preset");
        }
    }
    Check(found, "Local player is unavailable");
    tm_sets(info, "mode", B(Byte(Rd(card + 0x1ee0e, 1)) != 0));
    RET2(token, info);
}

/* ---- ownership ---------------------------------------------------------------------------------------------------------- */
static int Noop(tv env, int argc, const tv* argv, tv* rets) { return 0; }

static int OwnershipCheck(tv env, int argc, const tv* argv, tv* rets)
{
    TM_IPAIRS(env, i, span)
        Check(tm_eq(dk_read(tm_gets(span, "at"), tm_num(tm_gets(span, "n"))), tm_gets(span, "bytes")), "Equipment ownership changed; try again");
    return 0;
}

static tv Watch(tv watched, double at, double n)
{
    tv b = Rd(at, n);
    tm_push(watched, T("at", N(at), "n", N(n), "bytes", b));
    return b;
}
static tv Watched32(tv watched, double at) { return dk_u32(Watch(watched, at, 4), 0); }

TM_EXPORT(DK_Apply_ownership)
{
    tv context = ARG(0), target = ARG(1), current = ARG(2), mask = ARG(3), report = ARG(4);
    if (tm_truthy(tm_gets(context, "private_override"))) RET1(tm_fn(Noop, NIL));
    tv pending = tm_tab(), wanted = tm_tab();
    TM_IPAIRS(tm_gets(dk_model_table(), "fields"), i, name)
    {
        if (tm_truthy(tm_get(mask, name)) && tm_ne(tm_get(target, name), tm_get(current, name)))
        {
            double item = number(tm_get(target, name));
            tm_set(wanted, N(item), B(1));
            tm_push(pending, T("field", name, "id", tm_get(target, name), "item", N(item)));
        }
    }
    if (tm_len(pending) == 0) RET1(tm_fn(Noop, NIL));
    tv watched = tm_tab();
    double global = Addr(context, 0x347cef8);
    tv progression_v = dk_pointer(Watch(watched, global, 8), 0);
    Check(tm_truthy(progression_v), "Progression unavailable");
    double progression = progression_v.n;
    tv stage = Watched32(watched, progression + 0xddcf8);
    if (tm_truthy(report)) TM_CALL(report, S("apply.equipment_progression_stage"), stage);
    Check(tm_lt(N(7), stage), "Equipment ownership is not ready; try again");
    tv count_v = Watched32(watched, progression + dk_cat_count_at());
    Check(tm_le(N(1), count_v) && tm_le(count_v, N(dk_cat_capacity())), "Equipment ownership catalog unavailable");
    double count = count_v.n;
    tv records = tm_tab();
    for (double i = 0; i <= count - 1; i++)
    {
        double entry = progression + dk_cat_index_at() + i * 24;
        double item = U32(entry + 8);
        if (tm_truthy(tm_get(wanted, N(item))))
        {
            tv key = Watched32(watched, entry + 8);
            Check(tm_numeq(key, item), "Equipment ownership changed");
            tv index = Watched32(watched, entry);
            Check(tm_lt(index, count_v), "Invalid equipment ownership index");
            double state = progression + dk_cat_records_at() + index.n * 184;
            tv status = Watched32(watched, state + 0x14);
            int disabled = Byte(Watch(watched, state + 0xb4, 1));
            int allowed = (tm_numeq(status, 2) || tm_numeq(status, 4)) && disabled == 0;
            tv previous = tm_get(records, N(item));
            if (!tm_truthy(previous) || allowed)
                tm_set(records, N(item), T("allowed", B(allowed), "entry", N(i), "status", status, "disabled", N(disabled)));
        }
    }
    TM_IPAIRS(pending, i, item)
    {
        tv record = tm_get(records, tm_gets(item, "item"));
        int has = tm_truthy(record);
        if (tm_truthy(report))
        {
            tv e = T("field", tm_gets(item, "field"), "id", tm_gets(item, "id"), "allowed", has ? tm_or(tm_gets(record, "allowed"), B(0)) : B(0),
                     "result", S(has ? "matched" : "missing"));
            if (has) tm_sets(e, "entry", tm_gets(record, "entry")), tm_sets(e, "status", tm_gets(record, "status")), tm_sets(e, "disabled", tm_gets(record, "disabled"));
            TM_CALL(report, S("apply.equipment_ownership"), dk_json_encode(e));
        }
        CheckV(has && tm_truthy(tm_gets(record, "allowed")), CAT(S("Item is not unlocked: "), tm_gets(item, "field"), S(" ("), tm_gets(item, "id"), S(")")));
    }
    RET1(tm_fn(OwnershipCheck, watched));
}

/* ---- preflight ---------------------------------------------------------------------------------------------------------- */
static const struct { const char* name; double category, slot, offset; } kWeapons[3] = {
    {"primary", 1, 1, 0}, {"pistol", 3, 2, 0x60}, {"grenade", 4, 4, 0xc0}};
static const struct { const char* name; double category, offset; } kGear[3] = {{"armor", 0, 0x12c}, {"helmet", 1, 0x124}, {"cape", 2, 0x128}};

static tv WeaponSpec(int i) { return T("name", S(kWeapons[i].name), "category", N(kWeapons[i].category), "slot", N(kWeapons[i].slot), "offset", N(kWeapons[i].offset)); }
static tv GearSpec(int i) { return T("name", S(kGear[i].name), "category", N(kGear[i].category), "offset", N(kGear[i].offset)); }

TM_EXPORT(DK_Apply_preflight)
{
    tv context = ARG(0), native = ARG(1), target = ARG(2), current = ARG(3), fields = ARG(4), report = ARG(5);
    MODEL("validate_snapshot", target);
    MODEL("validate_snapshot", current);
    tv mask = MODEL("mask", fields, S("apply"));
    tv tuf = tm_or(tm_gets(target, "unavailable_fields"), tm_tab());
    TM_PAIRS(tuf, k, v)
    {
        (void)v;
        CheckV(!tm_truthy(tm_get(mask, k)), CAT(S("Unsupported "), tm_get(tm_gets(dk_model_table(), "labels"), k), S("; exclude it in Preset settings")));
    }
    tv r[TM_MAXRET];
    tm_call(DK_APPLY_FN("session"), 1, &context, r);
    tv token = r[0], info = r[1];
    tv plan = T("token", token, "info", info, "weapons", tm_tab(), "gear", tm_tab(), "stratagems", tm_tab(), "target", target, "current", current);
    double payload = tm_num(tm_gets(info, "payload")), card = tm_num(tm_gets(info, "card"));
    double inventory = 0;
    if (tm_truthy(tm_gets(mask, "primary")) || tm_truthy(tm_gets(mask, "pistol")) || tm_truthy(tm_gets(mask, "grenade"))) inventory = Ptr(Addr(context, 0x33269e8));
    for (int wi = 0; wi < 3; wi++)
    {
        const char* name = kWeapons[wi].name;
        if (tm_truthy(tm_gets(mask, name)))
        {
            double id = number(tm_gets(target, name));
            double before = U32(payload + kWeapons[wi].offset);
            CheckV(before == number(tm_gets(current, name)), CAT(S("Equipment changed: "), S(name)));
            double count = U32(inventory + 0x1b40 + kWeapons[wi].category * 4);
            double first = U32(inventory + 0x1b24 + kWeapons[wi].category * 4);
            CheckV(count > 0 && count <= 1024 && first <= 8192 && first + count <= 8192, CAT(S("Weapon catalog unavailable: "), S(name)));
            int matched = 0;
            for (double i = 0; i <= count - 1; i++)
                if (U32(inventory + (first + i) * 32) == id) matched++;
            CheckV(matched == 1, CAT(S("Weapon unavailable: "), S(name)));
            if (tm_ne(tm_gets(current, name), tm_gets(target, name)))
                tm_push(tm_gets(plan, "weapons"), T("spec", WeaponSpec(wi), "id", N(id), "before", N(before)));
        }
        else CheckV(tm_eq(tm_gets(target, name), tm_gets(current, name)), CAT(S("Excluded equipment changed: "), S(name)));
    }
    if (tm_truthy(tm_gets(mask, "armor")) || tm_truthy(tm_gets(mask, "helmet")) || tm_truthy(tm_gets(mask, "cape")))
    {
        double catalog = Ptr(Addr(context, 0x33264f8));
        tm_sets(plan, "catalog", N(catalog));
        double array = Ptr(catalog);
        double count = U32(catalog + 8);
        Check(count > 0 && count <= 2048, "Armor catalog unavailable");
        int matches[3] = {0, 0, 0};
        for (double i = 0; i <= count - 1; i++)
        {
            double item = Ptr(array + i * 8);
            double id = U32(item);
            for (int g = 0; g < 3; g++)
                if (tm_truthy(tm_gets(mask, kGear[g].name)) && id == number(tm_gets(target, kGear[g].name)))
                {
                    CheckV(U32(item + 0x28) == kGear[g].category && !matches[g], CAT(S("Wrong armor category: "), S(kGear[g].name)));
                    matches[g] = 1;
                }
        }
        for (int g = 0; g < 3; g++)
        {
            const char* name = kGear[g].name;
            if (tm_truthy(tm_gets(mask, name)))
            {
                CheckV(matches[g], CAT(S("Equipment unavailable: "), S(name)));
                if (tm_ne(tm_gets(current, name), tm_gets(target, name)))
                {
                    tv before = Rd(payload + kGear[g].offset, 4);
                    CheckV(tm_numeq(dk_u32(before, 0), number(tm_gets(current, name))), CAT(S("Equipment changed: "), S(name)));
                    tm_push(tm_gets(plan, "gear"), T("spec", GearSpec(g), "id", N(number(tm_gets(target, name))), "before", before));
                }
            }
            else CheckV(tm_eq(tm_gets(target, name), tm_gets(current, name)), CAT(S("Excluded equipment changed: "), S(name)));
        }
    }
    else
        for (int g = 0; g < 3; g++)
            CheckV(tm_eq(tm_gets(target, kGear[g].name), tm_gets(current, kGear[g].name)), CAT(S("Excluded equipment changed: "), S(kGear[g].name)));
    tm_sets(plan, "check_ownership", tm_call1(DK_APPLY_FN("ownership"), 5, A(context, target, current, mask, report)));
    tv mods = X1(DK_WeaponMods_preflight, context, info, target, current, tm_gets(mask, "primary"), report);
    tm_sets(plan, "weapon_mods", mods);
    if (tm_truthy(mods) && tm_truthy(tm_gets(mods, "rebuild")) && tm_eq(tm_gets(target, "primary"), tm_gets(current, "primary")))
        tm_push(tm_gets(plan, "weapons"), T("spec", WeaponSpec(0), "id", N(number(tm_gets(target, "primary"))), "before", N(number(tm_gets(current, "primary")))));
    tm_sets(plan, "inventory", tm_truthy(tm_gets(mask, "stratagems")) ? N(Ptr(Addr(context, 0x347cef8))) : tm_gets(mask, "stratagems"));
    tv seen = tm_tab(), groups = tm_tab();
    int stratMask = tm_truthy(tm_gets(mask, "stratagems"));
    TM_IPAIRS(tm_gets(target, "stratagems"), i, v)
    {
        tv cur = tm_geti(tm_gets(current, "stratagems"), i);
        if (stratMask)
        {
            double widget = card + 0x5b78 + 0x8ec0 + (i - 1) * 0x12a8;
            double existing = U32(widget + 0x128c);
            Check(tm_numeq(tm_gets(cur, "enum"), existing), "Stratagems changed before apply");
            tv venum = tm_gets(v, "enum");
            int changed = !tm_numeq(venum, existing);
            Check(!changed || (Byte(Rd(widget + 0x1288, 1)) & 4) == 0, tm_cstr(CAT(S("Stratagem slot "), N(i), S(" is locked"))));
            double id = 0;
            Check(tm_lt(venum, tm_path(context, "compat", "stratagem_count", NULL)), "Invalid stratagem index");
            if (!tm_numeq(venum, 0))
            {
                int duplicate = !tm_isnil(tm_get(seen, venum));
                Check(tm_truthy(tm_gets(context, "private_multiselect")) || !duplicate, "Duplicate stratagem in preset");
                tm_set(seen, venum, B(1));
                double descriptor = Ptr(Addr(context, 0x37cb600) + venum.n * 8);
                Check(U32(descriptor) == venum.n && ((uint32_t)U32(descriptor + 0x80) & 2) != 0, "Invalid selectable stratagem");
                double name_at = Ptr(Addr(context, 0x21d4dd0) + venum.n * 8);
                Check(tm_truthy(X1(DK_Compat_readonly, context, N(name_at), N(128))), "Invalid stratagem name address");
                tv caps[16];
                int got = tm_matchc(Rd(name_at, 128), "^([^%z]+)%z", caps);
                Check(tm_eq(dk_stratagem_key(context, venum.n, got ? caps[0] : NIL), tm_gets(v, "key")), "Stratagem ID no longer matches preset");
                id = U32(descriptor + 4);
                Check(id != 0, "Stratagem item unavailable");
                int ok = !changed || tm_truthy(tm_gets(context, "private_override"));
                if (!ok) ok = tm_truthy(TM_CALL(tm_gets(native, "available"), tm_gets(plan, "inventory"), venum));
                CheckV(ok, CAT(S("Stratagem unavailable: "), tm_gets(v, "key")));
                uint32_t flags = (uint32_t)U32(descriptor + 0x104);
                static const uint32_t gm[3] = {0x100000, 0x200000, 0x400000};
                for (int g = 0; g < 3; g++)
                    if (!(tm_truthy(tm_gets(context, "private_multiselect")) && duplicate) && (flags & gm[g]) != 0)
                    {
                        Check(!tm_truthy(tm_get(groups, N(gm[g]))), "Incompatible stratagems in preset");
                        tm_set(groups, N(gm[g]), B(1));
                    }
            }
            tm_seti(tm_gets(plan, "stratagems"), i, T("id", N(id), "changed", B(changed)));
            tm_sets(plan, "stratagem_changed", tm_or(tm_gets(plan, "stratagem_changed"), B(changed)));
        }
        else
        {
            Check(tm_eq(tm_gets(v, "enum"), tm_gets(cur, "enum")) && tm_eq(tm_gets(v, "key"), tm_gets(cur, "key")), "Excluded stratagem changed");
            tm_seti(tm_gets(plan, "stratagems"), i, T("changed", B(0)));
        }
    }
    for (int e = 0; e < 3; e++)
    {
        tv t = tm_gets(target, kExtrasFields[e]);
        CheckV(tm_truthy(tm_gets(mask, kExtrasFields[e])) || tm_isnil(t) || tm_eq(t, tm_gets(current, kExtrasFields[e])), CAT(S("Excluded equipment changed: "), S(kExtrasFields[e])));
    }
    tm_sets(plan, "extras", X1(DK_Extras_preflight, context, native, info, target, current, report));
    tm_sets(plan, "skins", X1(DK_VehicleSkins_preflight, context, info, target, current, tm_gets(mask, "vehicle_skins"), report));
    tm_sets(plan, "character", X1(DK_Character_preflight, context, info, target, current, fields));
    TM_CALL0(tm_gets(plan, "check_ownership"));
    Check(tm_eq(tm_call1(DK_APPLY_FN("session"), 1, &context), token), "Loadout screen changed before apply");
    RET1(plan);
}

/* ---- differences -------------------------------------------------------------------------------------------------------- */
TM_EXPORT(DK_Apply_differences)
{
    tv target = ARG(0), current = ARG(1), fields = ARG(2);
    if (!tm_truthy(current)) RET1(ARR(S("equipment unavailable")));
    tv mask = MODEL("mask", fields, S("apply"));
    tv diff = tm_tab();
    TM_IPAIRS(tm_gets(dk_model_table(), "fields"), i, k)
        if (tm_truthy(tm_get(mask, k)) && tm_ne(tm_get(target, k), tm_get(current, k))) tm_push(diff, k);
    if (tm_numeq(tm_gets(target, "schema_version"), 4))
        for (int e = 0; e < 3; e++)
            if (tm_truthy(tm_gets(mask, kExtrasFields[e])) && tm_ne(tm_gets(target, kExtrasFields[e]), tm_gets(current, kExtrasFields[e]))) tm_push(diff, S(kExtrasFields[e]));
    for (int c = 0; c < 3; c++)
    {
        const char* name = kCharacterFields[c];
        tv t = tm_gets(target, name);
        if (tm_truthy(tm_gets(mask, name)) && !tm_isnil(t) && tm_ne(t, tm_gets(current, name))) tm_push(diff, S(name));
    }
    TM_IPAIRS(tm_gets(target, "stratagems"), i, v)
    {
        tv actual = tm_truthy(tm_gets(current, "stratagems")) ? tm_geti(tm_gets(current, "stratagems"), i) : NIL;
        if (tm_truthy(tm_gets(mask, "stratagems")) &&
            (!tm_truthy(actual) || tm_ne(tm_gets(actual, "enum"), tm_gets(v, "enum")) || tm_ne(tm_gets(actual, "key"), tm_gets(v, "key"))))
            tm_push(diff, CAT(S("stratagem "), N(i)));
    }
    RET1(diff);
}

TM_EXPORT(DK_Apply_profile_differences)
{
    tv context = ARG(0), target = ARG(1), fields = ARG(2);
    tv diff = tm_tab();
    tv mask = MODEL("mask", fields, S("apply"));
    tv profile_v = dk_pointer(dk_read(N(Addr(context, 0x347cdd8)), 8), 0);
    if (!tm_truthy(profile_v)) RET1(ARR(S("profile unavailable")));
    double profile = profile_v.n;
    static const struct { const char* name; double off; } f[6] = {{"primary", 0x40}, {"pistol", 0x44}, {"grenade", 0x48}, {"helmet", 0x150}, {"cape", 0x154}, {"armor", 0x158}};
    for (int i = 0; i < 6; i++)
    {
        tv value = dk_u32(dk_read(N(profile + f[i].off), 4), 0);
        if (tm_truthy(tm_gets(mask, f[i].name)) && !tm_numeq(value, number(tm_gets(target, f[i].name)))) tm_push(diff, CAT(S("profile "), S(f[i].name)));
    }
    if (tm_numeq(tm_gets(target, "schema_version"), 4))
        for (int e = 0; e < 3; e++)
        {
            tv value = dk_u32(dk_read(N(profile + kExtrasProfile[e]), 4), 0);
            if (tm_truthy(tm_gets(mask, kExtrasFields[e])) && !tm_numeq(value, number(tm_gets(target, kExtrasFields[e])))) tm_push(diff, CAT(S("profile "), S(kExtrasFields[e])));
        }
    RET1(diff);
}

/* ---- refresh_card -------------------------------------------------------------------------------------------------------- */
typedef struct Card { tv info, check, native; double widget; } Card;
static void SameCard(tv info)
{
    double card = tm_num(tm_gets(info, "card"));
    Check(tm_eqs(Rd(card + 0x1ee0c, 1), "\1") && tm_eq(dk_pointer(Rd(card + 0x1edf0, 8), 0), tm_gets(info, "payload")), "Local equipment card changed");
}
static int RestoreByte(tv env, int argc, const tv* argv, tv* rets)
{
    Card* c = (Card*)tm_rawp(env);
    TM_CALL0(c->check);
    SameCard(c->info);
    if (tm_eq(dk_pointer(Rd(c->widget + 0x8308, 8), 0), tm_gets(c->info, "payload")) && tm_eq(Rd(c->widget + 0x831c, 1), SL("\0", 1)))
        TM_CALL(tm_gets(c->native, "write_byte"), N(c->widget + 0x831c), SL("\0", 1), N(1));
    return 0;
}

TM_EXPORT(DK_Apply_refresh_card)
{
    tv context = ARG(0), native = ARG(1), info = ARG(2), equipment_changed = ARG(3), check = ARG(4), report = ARG(5);
    tv refresh = tm_gets(native, "refresh");
    tv rargs[4] = {tm_gets(info, "card"), tm_gets(info, "payload"), B(1), tm_gets(info, "mode")};
    if (!tm_truthy(equipment_changed)) { tm_call(refresh, 4, rargs, NULL); return 0; }
    Check(tm_truthy(X1(DK_Compat_verify, context)), "Game compatibility evidence changed");
    TM_CALL0(check);
    SameCard(info);
    double card = tm_num(tm_gets(info, "card"));
    double widget = card + 0x5958 + 0xdba0;
    tv flag = Rd(widget + 0x831c, 1);
    Check(tm_eq(flag, SL("\0", 1)) || tm_eqs(flag, "\1"), "Invalid equipment tile state");
    tv cached = dk_pointer(Rd(widget + 0x8308, 8), 0);
    int invalidated = tm_eq(cached, tm_gets(info, "payload")) && tm_eqs(flag, "\1");
    if (invalidated) TM_CALL(tm_gets(native, "write_byte"), N(widget + 0x831c), flag, N(0));
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(refresh, 4, rargs, r, &n))
    {
        tv why = r[0];
        if (invalidated)
        {
            Card* c = (Card*)tm_raw_new(sizeof(Card));
            c->info = info, c->check = check, c->native = native, c->widget = widget;
            tm_pcall(tm_fn(RestoreByte, tm_rawv(c)), 0, NULL, r, &n);
        }
        tm_throw(why);
    }
    TM_CALL0(check);
    SameCard(info);
    Check(tm_eq(dk_pointer(Rd(widget + 0x8308, 8), 0), tm_gets(info, "payload")) && tm_eqs(Rd(widget + 0x831c, 1), "\1"), "Equipment tile refresh not confirmed");
    if (tm_eq(Rd(card + 0x1ee11, 1), SL("\0", 1)) && U32(card + 0x1b818) == 1)
    {
        TM_CALL(tm_gets(native, "equipment_icons"), N(widget));
        TM_CALL(report, S("apply.equipment_tiles"), S("repainted"));
    }
    else TM_CALL(report, S("apply.equipment_tiles"), S("updated_hidden"));
    return 0;
}

/* ---- new ------------------------------------------------------------------------------------------------------------------ */
typedef struct Op { tv context, capture, report; } Op;
#define OP ((Op*)tm_rawp(env))
static void Report(tv report, const char* key, tv value) { TM_CALL(report, S(key), value); }

static int Cancel(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), message = ARG(1);
    if (!tm_truthy(tm_gets(self, "busy"))) return 0;
    tm_sets(self, "busy", B(0));
    Report(OP->report, "apply.result", S("interrupted"));
    RET1(CAT(S("Apply verification interrupted: "), message));
}

/* start's protected body and the closures it hands out */
typedef struct Job { tv self, context, capture, report, snapshot, now, fields, plan; double mutations; } Job;
#define JOB ((Job*)tm_rawp(env))

static int JobCheck(tv env, int argc, const tv* argv, tv* rets)
{
    Job* j = JOB;
    Check(tm_eq(tm_call1(DK_APPLY_FN("session"), 1, &j->context), tm_gets(j->plan, "token")), "Loadout screen changed during apply");
    TM_CALL0(tm_gets(j->plan, "check_ownership"));
    return 0;
}
static int JobStep(tv env, int argc, const tv* argv, tv* rets)
{
    Job* j = JOB;
    j->mutations++;
    Report(j->report, "apply.step", ARG(0));
    return 0;
}

static int StartBody(tv env, int argc, const tv* argv, tv* rets)
{
    Job* j = JOB;
    tv context = j->context, report = j->report, fields = j->fields, self = j->self;
    tv native = tm_call1(DK_APPLY_FN("bind"), 1, &context);
    tv current = TM_CALL0(j->capture);
    Check(tm_truthy(current), "Current equipment unavailable");
    tv target = MODEL("compose", j->snapshot, current, fields);
    Report(report, "apply.fields", dk_json_encode(MODEL("mask", fields, S("apply"))));
    if (tm_isnil(fields) || tm_truthy(tm_gets(fields, "stratagems"))) target = X1(DK_Compat_remap, context, target, dk_model_table());
    tv plan = tm_call1(DK_APPLY_FN("preflight"), 6, A(context, native, target, current, fields, report));
    j->plan = plan;
    tv info = tm_gets(plan, "info");
    double payload = tm_num(tm_gets(info, "payload"));
    tv check = tm_fn(JobCheck, env), step = tm_fn(JobStep, env);
    X1(DK_WeaponMods_apply, context, native, tm_gets(plan, "weapon_mods"), check, step);
    X1(DK_WeaponMods_check, context, tm_gets(plan, "weapon_mods"));
    X1(DK_Character_apply, context, native, info, tm_gets(plan, "character"), check, step);
    TM_IPAIRS(tm_gets(plan, "weapons"), i, w)
    {
        TM_CALL0(check);
        tv spec = tm_gets(w, "spec");
        if (tm_eqs(tm_gets(spec, "name"), "primary")) X1(DK_WeaponMods_check, context, tm_gets(plan, "weapon_mods"));
        CheckV(tm_numeq(tm_gets(w, "before"), U32(payload + tm_num(tm_gets(spec, "offset")))), CAT(S("Equipment changed: "), tm_gets(spec, "name")));
        j->mutations++;
        Report(report, "apply.step", tm_gets(spec, "name"));
        tm_call(tm_gets(native, "weapon"), 5, A(tm_gets(info, "owner"), tm_gets(info, "payload"), tm_gets(spec, "category"), tm_gets(spec, "slot"), tm_gets(w, "id")), NULL);
        CheckV(tm_numeq(tm_gets(w, "id"), U32(payload + tm_num(tm_gets(spec, "offset")))), CAT(S("Weapon selection rejected: "), tm_gets(spec, "name")));
    }
    TM_IPAIRS(tm_gets(plan, "gear"), i, g)
    {
        TM_CALL0(check);
        tv spec = tm_gets(g, "spec");
        j->mutations++;
        Report(report, "apply.step", tm_gets(spec, "name"));
        tm_call(tm_gets(native, "write_gear"), 3, A(N(payload + tm_num(tm_gets(spec, "offset"))), tm_gets(g, "before"), tm_gets(g, "id")), NULL);
        tm_call(tm_get(native, tm_gets(spec, "name")), 3, A(tm_gets(plan, "catalog"), tm_gets(info, "player"), tm_gets(g, "id")), NULL);
    }
    if (tm_truthy(tm_gets(plan, "stratagem_changed")))
    {
        TM_CALL0(check);
        j->mutations++;
        Report(report, "apply.step", S("stratagems"));
        TM_IPAIRS(tm_gets(plan, "stratagems"), i, v)
            if (tm_truthy(tm_gets(v, "changed"))) tm_call(tm_gets(native, "stratagem"), 3, A(tm_gets(info, "card"), N(i - 1), tm_gets(v, "id")), NULL);
        tm_call(tm_gets(native, "rebuild"), 2, A(tm_gets(info, "card"), N(-1)), NULL);
    }
    X1(DK_Extras_apply, context, native, info, tm_gets(plan, "extras"), target, current, check, step);
    if (j->mutations > 0)
    {
        TM_CALL0(check);
        Report(report, "apply.step", S("commit"));
        tm_call(tm_gets(native, "commit"), 1, A(tm_gets(info, "payload")), NULL);
        int changed = tm_len(tm_gets(plan, "weapons")) > 0 || tm_len(tm_gets(plan, "gear")) > 0;
        tm_call(DK_APPLY_FN("refresh_card"), 6, A(context, native, info, B(changed), check, report), NULL);
    }
    double now = tm_num(j->now);
    tm_sets(self, "target", target), tm_sets(self, "token", tm_gets(plan, "token"));
    tm_sets(self, "deadline", N(now + 5000)), tm_sets(self, "started", N(now)), tm_sets(self, "poll_count", N(0));
    tm_sets(self, "fields", fields);
    tv extras = tm_gets(plan, "extras"), skins = tm_gets(plan, "skins");
    tm_sets(self, "extra_plan", extras), tm_sets(self, "native", native), tm_sets(self, "info", info);
    tm_sets(self, "weapon_mod_plan", tm_gets(plan, "weapon_mods"));
    tm_sets(self, "skin_plan", skins);
    tm_sets(self, "skins_applied", B(!(tm_truthy(skins) && tm_truthy(tm_gets(skins, "changed")))));
    tm_sets(self, "extra_committed", B(!(tm_truthy(extras) && tm_len(tm_gets(extras, "changes")) > 0)));
    tm_sets(self, "booster_notified", B(0));
    if (tm_truthy(extras) && tm_truthy(tm_gets(extras, "skipped")))
        Report(report, "apply.booster", S(tm_eqs(tm_gets(extras, "skip_reason"), "squad_incomplete") ? "skipped_squad_incomplete" : "skipped_in_use"));
    tm_sets(self, "next_poll", N(now)), tm_sets(self, "matches", N(0)), tm_sets(self, "busy", B(1)), tm_sets(self, "operations", N(j->mutations));
    Report(report, "apply.requested", B(1));
    Report(report, "apply.operations", N(j->mutations));
    return 0;
}

static int Start(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0);
    if (tm_truthy(tm_gets(self, "busy"))) RET2(B(0), S("A preset is already being applied"));
    Job* j = (Job*)tm_raw_new(sizeof(Job));
    j->self = self, j->context = OP->context, j->capture = OP->capture, j->report = OP->report;
    j->snapshot = ARG(1), j->now = ARG(2), j->fields = ARG(3), j->mutations = 0;
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(StartBody, tm_rawv(j)), 0, NULL, r, &n))
    {
        tv why = r[0];
        tm_sets(self, "busy", B(0));
        Report(j->report, "apply.error", why);
        Report(j->report, "apply.operations", N(j->mutations));
        Report(j->report, "apply.result", S(j->mutations > 0 ? "partial" : "rejected"));
        RET2(B(0), CAT(S(j->mutations > 0 ? "Apply incomplete: " : "Cannot apply: "), reason(why)));
    }
    RET2(B(1), S("Applying preset..."));
}

/* poll's protected parts */
typedef struct Poll { tv self, context, report, current; } Poll;
static int ExtraCommit(tv env, int argc, const tv* argv, tv* rets)
{
    Poll* p = (Poll*)tm_rawp(env);
    tv self = p->self, context = p->context, report = p->report;
    tv info = tm_gets(self, "info"), native = tm_gets(self, "native"), token = tm_gets(self, "token");
    Check(tm_eq(tm_call1(DK_APPLY_FN("session"), 1, &context), token), "Loadout screen changed");
    X1(DK_WeaponMods_check, context, tm_gets(self, "weapon_mod_plan"));
    tm_call(tm_gets(native, "commit"), 1, A(tm_gets(info, "payload")), NULL);
    if (tm_truthy(tm_gets(tm_gets(self, "extra_plan"), "booster_requested")))
    {
        Check(tm_eq(tm_call1(DK_APPLY_FN("session"), 1, &context), token), "Loadout screen changed");
        double value = U32(tm_num(tm_gets(info, "payload")) + BOOSTER_OFFSET);
        Check(value == number(tm_gets(tm_gets(self, "target"), "booster")), "Booster changed before display refresh");
        Check(tm_truthy(X1(DK_Compat_verify, context)), "Game compatibility evidence changed");
        Check(tm_len(X1(DK_Extras_confirm, context, info, tm_gets(self, "target"), tm_gets(self, "fields"))) == 0, "Booster acceptance changed");
        Check(tm_eq(tm_call1(DK_APPLY_FN("session"), 1, &context), token), "Loadout screen changed");
        Check(!tm_truthy(tm_gets(self, "booster_notified")), "Booster notification already sent");
        tm_sets(self, "booster_notified", B(1));
        tm_call(tm_gets(native, "booster_notify"), 3, A(NIL, tm_gets(info, "player"), N(value)), NULL);
        Report(report, "apply.booster_notification", S("sent"));
        Report(report, "apply.booster_notification_id", tm_gets(tm_gets(self, "target"), "booster"));
        tm_call(tm_gets(native, "booster_icon"), 2, A(N(tm_num(tm_gets(info, "card")) + 0x5b78 + 0x8af8), N(value)), NULL);
        Report(report, "apply.booster_display", S("refreshed"));
    }
    return 0;
}
static int SkinsApply(tv env, int argc, const tv* argv, tv* rets)
{
    Poll* p = (Poll*)tm_rawp(env);
    tv self = p->self, context = p->context, report = p->report;
    Check(tm_truthy(X1(DK_Compat_verify, context)), "Game compatibility evidence changed");
    Check(tm_eq(tm_call1(DK_APPLY_FN("session"), 1, &context), tm_gets(self, "token")), "Loadout screen changed");
    tv plan = X1(DK_VehicleSkins_preflight, context, tm_gets(self, "info"), tm_gets(self, "target"), p->current, B(1), report);
    TM_CALL0(tm_gets(plan, "check"));
    tm_sets(self, "skin_plan", plan);
    if (tm_truthy(tm_gets(plan, "changed")))
    {
        Report(report, "apply.step", S("vehicle_skins"));
        tm_sets(self, "operations", N(tm_num(tm_gets(self, "operations")) + 1));
        Report(report, "apply.operations", tm_gets(self, "operations"));
        X1(DK_VehicleSkins_apply, context, tm_gets(self, "native"), tm_gets(self, "target"), tm_gets(self, "info"), p->current);
    }
    return 0;
}

static void Append(tv diff, tv list, const char* prefix)
{
    TM_IPAIRS(list, i, name) tm_push(diff, prefix ? CAT(S(prefix), name) : name);
}

static int PollM(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), now = ARG(1);
    tv context = OP->context, report = OP->report, capture = OP->capture;
    if (!tm_truthy(tm_gets(self, "busy")) || tm_lt(now, tm_gets(self, "next_poll"))) return 0;
    double t = tm_num(now);
    tm_sets(self, "next_poll", N(t + 250));
    tm_sets(self, "poll_count", N(tm_num(tm_gets(self, "poll_count")) + 1));
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(DK_APPLY_FN("session"), 1, &context, r, &n);
    if (!ok || tm_ne(r[0], tm_gets(self, "token"))) return tm_method(self, "cancel", 1, A(S("screen or player changed")), rets);
    int captured = tm_pcall(capture, 0, NULL, r, &n);
    tv current = r[0];
    tv target = tm_gets(self, "target"), info = tm_gets(self, "info"), fields = tm_gets(self, "fields");
    tv diff = tm_call1(DK_APPLY_FN("differences"), 3, A(target, captured && tm_truthy(current) ? current : NIL, fields));
    if (tm_pcall(tm_export_fn(DK_Extras_confirm), 4, A(context, info, target, fields), r, &n)) Append(diff, r[0], NULL);
    else tm_push(diff, S("player equipment unavailable"));
    if (tm_pcall(tm_export_fn(DK_Character_confirm), 4, A(context, info, target, fields), r, &n)) Append(diff, r[0], "character ");
    else tm_push(diff, S("character state unavailable"));
    Poll* p = (Poll*)tm_raw_new(sizeof(Poll));
    p->self = self, p->context = context, p->report = report, p->current = current;
    if (tm_len(diff) == 0 && !tm_truthy(tm_gets(self, "extra_committed")))
    {
        if (!tm_pcall(tm_fn(ExtraCommit, tm_rawv(p)), 0, NULL, r, &n))
        {
            Report(report, "apply.extra_commit_error", r[0]);
            return tm_method(self, "cancel", 1, A(reason(r[0])), rets);
        }
        tm_sets(self, "extra_committed", B(1)), tm_sets(self, "matches", N(0));
        return 0;
    }
    int mods_ok = tm_pcall(tm_export_fn(DK_WeaponMods_confirm), 3, A(context, tm_gets(info, "payload"), tm_gets(self, "weapon_mod_plan")), r, &n);
    int mods_match = mods_ok && tm_truthy(r[0]);
    Append(diff, tm_call1(DK_APPLY_FN("profile_differences"), 3, A(context, target, fields)), NULL);
    if (tm_len(diff) == 0 && !tm_truthy(tm_gets(self, "skins_applied")))
    {
        if (!tm_pcall(tm_fn(SkinsApply, tm_rawv(p)), 0, NULL, r, &n))
        {
            tm_sets(self, "busy", B(0));
            Report(report, "apply.error", r[0]);
            Report(report, "apply.result", S("partial"));
            RET1(CAT(S("Apply incomplete: "), reason(r[0])));
        }
        tm_sets(self, "skins_applied", B(1)), tm_sets(self, "matches", N(0)), tm_sets(self, "deadline", N(t + 5000));
        Report(report, "apply.vehicle_skins", S(tm_truthy(tm_gets(tm_gets(self, "skin_plan"), "skipped")) ? "skipped_catalog_mismatch" : "requested"));
        return 0;
    }
    if (tm_truthy(tm_gets(self, "skin_plan")) && tm_truthy(tm_gets(self, "skins_applied")))
    {
        if (!captured || !tm_truthy(current) || !tm_truthy(X1(DK_VehicleSkins_same, tm_gets(target, "vehicle_skins"), tm_gets(current, "vehicle_skins"))))
            tm_push(diff, S("loadout vehicle skins"));
        if (tm_pcall(tm_export_fn(DK_VehicleSkins_confirm), 2, A(context, target), r, &n)) Append(diff, r[0], NULL);
        else tm_push(diff, S("vehicle skin state unavailable"));
    }
    if (!mods_ok || !mods_match) tm_push(diff, S("primary weapon modifications"));
    if (tm_len(diff) == 0) tm_sets(self, "matches", N(tm_num(tm_gets(self, "matches")) + 1));
    else tm_sets(self, "matches", N(0));
    tv extra_plan = tm_gets(self, "extra_plan"), mod_plan = tm_gets(self, "weapon_mod_plan");
    if (tm_num(tm_gets(self, "matches")) >= 2)
    {
        tm_sets(self, "busy", B(0));
        Report(report, "apply.elapsed_ms", N(t - tm_num(tm_gets(self, "started"))));
        Report(report, "apply.poll_count", tm_gets(self, "poll_count"));
        if (tm_truthy(mod_plan) && tm_truthy(tm_gets(mod_plan, "payload_mode"))) Report(report, "apply.primary_mod_payload", tm_gets(mod_plan, "payload_mode"));
        Report(report, "apply.result", S("verified"));
        if (tm_truthy(extra_plan) && tm_truthy(tm_gets(extra_plan, "skipped")))
            RET1(S(tm_eqs(tm_gets(extra_plan, "skip_reason"), "squad_incomplete") ? "Preset applied" : "Preset applied; booster in use - skipped"));
        RET1(S("Preset applied"));
    }
    if (t >= tm_num(tm_gets(self, "deadline")))
    {
        tm_sets(self, "busy", B(0));
        Report(report, "apply.result", S("not_verified"));
        Report(report, "apply.elapsed_ms", N(t - tm_num(tm_gets(self, "started"))));
        Report(report, "apply.poll_count", tm_gets(self, "poll_count"));
        if (!mods_ok || !mods_match)
        {
            int d = tm_pcall(tm_export_fn(DK_WeaponMods_diagnostics), 3, A(context, tm_gets(info, "payload"), mod_plan), r, &n);
            Report(report, "apply.primary_mod_diagnostic", d ? dk_json_encode(r[0]) : tm_tostring(r[0]));
        }
        tv joined = tm_tconcat(diff, ", ", 1, -1);
        Report(report, "apply.mismatch", joined);
        RET1(CAT(S("Apply not confirmed"), tm_len(diff) > 0 ? CAT(S(": "), joined) : S("")));
    }
    return 0;
}

static int NewImpl(tv fnenv, int argc, const tv* argv, tv* rets)
{
    (void)fnenv;
    tv self = T("busy", B(0));
    Op* op = (Op*)tm_raw_new(sizeof(Op));
    op->context = ARG(0), op->capture = ARG(1), op->report = tm_truthy(ARG(2)) ? ARG(2) : tm_noop_fn();
    tv env = tm_rawv(op);
    tm_sets(self, "cancel", tm_fn_arity(tm_fn(Cancel, env), 2, 0));
    tm_sets(self, "start", tm_fn_arity(tm_fn(Start, env), 4, 0));
    tm_sets(self, "poll", tm_fn_arity(tm_fn(PollM, env), 2, 0));
    RET1(self);
}

/* Apply.new as a Lua caller saw it: whatever the table holds now (HD2 Transmog decorates it) */
TM_EXPORT(DK_Apply_new) { return tm_call(DK_APPLY_FN("new"), argc, argv, rets); }

/* ---- the module table -------------------------------------------------------------------------------------------------- */
static tv Fn(tm_export f, int params) { return tm_fn_arity(tm_export_fn(f), params, 0); }
tv dk_apply_table(void)
{
    if (tm_istab(applyTable)) return applyTable;
    tv M = tm_tab();
    applyTable = M;
    tm_sets(M, "bind", Fn(DK_Apply_bind, 1));
    tm_sets(M, "session", Fn(DK_Apply_session, 1));
    tm_sets(M, "ownership", Fn(DK_Apply_ownership, 5));
    tm_sets(M, "preflight", Fn(DK_Apply_preflight, 6));
    tm_sets(M, "differences", Fn(DK_Apply_differences, 3));
    tm_sets(M, "profile_differences", Fn(DK_Apply_profile_differences, 3));
    tm_sets(M, "refresh_card", Fn(DK_Apply_refresh_card, 6));
    tm_sets(M, "new", tm_fn_arity(tm_fn(NewImpl, NIL), 3, 0));
    return M;
}
