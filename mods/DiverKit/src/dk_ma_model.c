/* Model (original lines 2064-2496): the preset database (presets.json), snapshot validation, copy and composition,
 * equipment masks, settings, and the preset store.
 *
 * Every call the original made through `M.x` goes through the module table (dk_model_table()), because HD2 Transmog
 * replaces Model.validate_snapshot, copy_snapshot and compose there; copy_snapshot is a closure whose named upvalues
 * are M and JSON (Transmog finds the snapshot JSON module through it). Deviation: pairs() order is the runtime's (only
 * which of several invalid keys an error message names can differ). */
#include "dk.h"

#include <string.h>

static tv modelTable;

static tv MT(void) { return dk_model_table(); }
static tv Mf(const char* k) { return tm_gets(MT(), k); }
#define MC(name, ...) DK_CALLT(MT(), (name), __VA_ARGS__)

static void Check(int ok, const char* msg) { if (!ok) tm_error("%s", msg); }
static void CheckV(int ok, tv msg) { if (!ok) tm_throw(msg); }

/* ---- small helpers ------------------------------------------------------------------------------------------------ */
static tv Strs(int n, const char* const* s)
{
    tv t = tm_tab();
    for (int i = 0; i < n; i++) tm_seti(t, i + 1, S(s[i]));
    return t;
}

/* id(v): a 10-character '0x' hex string other than 0x00000000 */
static int Id(tv v)
{
    if (!tm_isstr(v) || tm_slen(v) != 10) return 0;
    const char* p = tm_cstr(v);
    if (p[0] != '0' || p[1] != 'x') return 0;
    for (int i = 2; i < 10; i++)
    {
        char c = p[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return 0;
    }
    return strcmp(p, "0x00000000") != 0;
}

static const char* kSubfactions[] = {"subfaction:predator_strain", "subfaction:spore_burst_strain", "subfaction:rupture_strain",
                                     "subfaction:jet_brigade", "subfaction:incineration_corps", "subfaction:cyborg_legion",
                                     "subfaction:appropriators", "subfaction:vote_snatchers", "subfaction:mindless_masses",
                                     "subfaction:invasion_fleet"};

static int StratagemIconId(tv v)
{
    if (!tm_isstr(v)) return 0;
    tv caps[16];
    if (!tm_matchc(v, "^stratagem:([A-Za-z_][A-Za-z0-9_]*)$", caps)) return 0;
    return tm_slen(caps[0]) <= 96;
}

static tv extraIconIds;
static tv ExtraIconIds(void)
{
    if (tm_istab(extraIconIds)) return extraIconIds;
    extraIconIds = tm_tab();
    tv icons = dk_data("GameIcons");
    TM_IPAIRS(icons, i, icon) tm_set(extraIconIds, tm_gets(icon, "id"), B(1));
    return extraIconIds;
}

static int IconId(tv v)
{
    if (Id(v)) return 1;
    if (tm_isstr(v))
    {
        if (tm_truthy(tm_get(ExtraIconIds(), v))) return 1;
    }
    if (StratagemIconId(v)) return 1;
    if (tm_isstr(v))
        for (size_t i = 0; i < sizeof kSubfactions / sizeof *kSubfactions; i++)
            if (tm_eqs(v, kSubfactions[i])) return 1;
    static const char* others[] = {"faction:terminids", "faction:automatons", "faction:illuminate", "resource:sample_common",
                                   "resource:sample_rare", "resource:sample_super", "resource:super_credits", "resource:medal"};
    for (size_t i = 0; i < sizeof others / sizeof *others; i++)
        if (tm_eqs(v, others[i])) return 1;
    return 0;
}


/* ---- masks, layout, settings -------------------------------------------------------------------------------------- */
TM_EXPORT(DK_Model_mask)
{
    tv value = ARG(0), kind = ARG(1);
    tv out = tm_tab();
    int random = tm_eqs(kind, "random");
    TM_IPAIRS(Mf("apply_categories"), i, k)
    {
        if (!random || i <= 8)
        {
            int v;
            if (tm_isnil(value)) v = !random || !tm_eqs(k, "booster");
            else v = tm_istrue(tm_get(value, k));
            tm_set(out, k, B(v));
        }
    }
    RET1(out);
}

TM_EXPORT(DK_Model_any)
{
    tv mask = ARG(0), snapshot = ARG(1);
    TM_PAIRS(mask, k, v)
        if (tm_truthy(v) && (!tm_truthy(snapshot) || !tm_isnil(tm_get(snapshot, k)))) RET1(B(1));
    RET1(B(0));
}

static void ValidateMask(tv mask, tv kind)
{
    Check(tm_istab(mask) && !dk_is_array(mask), "Invalid equipment selection");
    tv allowed = MC("mask", NIL, kind);
    TM_PAIRS(mask, k, v)
        CheckV(!tm_isnil(tm_get(allowed, k)) && tm_isbool(v), CAT(S("Invalid equipment selection: "), tm_tostring(k)));
}
static int ValidateMaskFn(tv env, int argc, const tv* argv, tv* rets) { (void)env; ValidateMask(ARG(0), ARG(1)); return 0; }

TM_EXPORT(DK_Model_panel_layout)
{
    tv value = ARG(0);
    if (tm_isnil(value)) RET1(T("scale", N(100), "x", N(0), "y", N(0), "locked", B(1)));
    Check(tm_istab(value) && !dk_is_array(value), "Invalid panel layout");
    TM_PAIRS(value, key, v)
    {
        (void)v;
        Check(tm_eqs(key, "scale") || tm_eqs(key, "x") || tm_eqs(key, "y") || tm_eqs(key, "locked") || tm_eqs(key, "free"), "Invalid panel layout field");
    }
    tv free = tm_gets(value, "free"), locked = tm_gets(value, "locked"), scale = tm_gets(value, "scale");
    tv x = tm_gets(value, "x"), y = tm_gets(value, "y");
    Check(tm_isnil(free) || tm_isbool(free), "Invalid free panel position");
    Check(tm_isnil(locked) || tm_isbool(locked), "Invalid panel lock");
    Check(tm_isnum(scale) && tm_fmod_lua(scale.n, 1) == 0 && scale.n >= 50 && scale.n <= 175, "Invalid panel scale");
    Check(tm_isnum(x) && x.n >= -1 && x.n <= 1, "Invalid panel horizontal position");
    Check(tm_isnum(y) && y.n >= -1 && y.n <= 1, "Invalid panel vertical position");
    RET1(T("scale", scale, "x", x, "y", y, "locked", B(!tm_isfalse(locked)), "free", B(tm_istrue(free))));
}

TM_EXPORT(DK_Model_settings)
{
    tv db = ARG(0);
    tv settings = tm_or(tm_gets(db, "settings"), tm_tab());
    tv out = tm_tab();
    tm_sets(out, "random_fields", MC("mask", tm_gets(settings, "random_fields"), S("random")));
    tm_sets(out, "background", tm_or(tm_gets(settings, "background"), N(1)));
    tm_sets(out, "hide_randomized", B(tm_istrue(tm_gets(settings, "hide_randomized"))));
    tm_sets(out, "panel_collapsed", B(tm_istrue(tm_gets(settings, "panel_collapsed"))));
    tm_sets(out, "auto_apply_last_played", B(tm_istrue(tm_gets(settings, "auto_apply_last_played"))));
    tm_sets(out, "last_played_preset_id", tm_gets(settings, "last_played_preset_id"));
    tm_sets(out, "ministry_override", B(tm_istrue(tm_gets(settings, "ministry_override"))));
    tm_sets(out, "panel_layout", MC("panel_layout", tm_gets(settings, "panel_layout")));
    RET1(out);
}

TM_EXPORT(DK_Model_slot_count) { RET1(tm_or(tm_gets(ARG(0), "slot_count"), Mf("default_slots"))); }

TM_EXPORT(DK_Model_slot_index)
{
    tv db = ARG(0), slot = ARG(1);
    TM_IPAIRS(tm_gets(db, "presets"), i, p)
        if (tm_eq(tm_or(tm_gets(p, "slot"), N(i)), slot)) RET1(N(i));
    return 0;
}

/* ---- snapshots ------------------------------------------------------------------------------------------------------ */
static int ValidateSnapshot(tv env, int argc, const tv* argv, tv* rets)
{
    (void)env;
    tv s = ARG(0);
    tv sv = tm_istab(s) ? tm_gets(s, "schema_version") : NIL;
    Check(tm_istab(s) && (tm_numeq(sv, 2) || tm_numeq(sv, 3) || tm_numeq(sv, 4)), "Unsupported loadout version");
    int v4 = tm_numeq(sv, 4);
    if (tm_numeq(sv, 2))
    {
        tv b = tm_gets(s, "game_build");
        Check(tm_isnum(b) && b.n > 0 && tm_fmod_lua(b.n, 1) == 0, "Invalid source build");
    }
    else
    {
        tv src = tm_gets(s, "source_version");
        tv caps[16];
        Check(tm_isstr(src) && tm_slen(src) <= 96 && tm_matchc(src, "^[A-Za-z0-9_]+$", caps), "Invalid source version");
    }
    tv uf = tm_gets(s, "unavailable_fields");
    if (!tm_isnil(uf))
    {
        Check(tm_istab(uf) && !dk_is_null(uf) && !dk_is_array(uf), "Invalid unavailable fields");
        TM_PAIRS(uf, k, v)
            Check((tm_eqs(k, "armor") || tm_eqs(k, "helmet") || tm_eqs(k, "cape")) && tm_istrue(v), "Invalid unavailable field");
    }
    TM_IPAIRS(Mf("fields"), i, k)
    {
        tv value = tm_get(s, k);
        int ok = Id(value) || (tm_truthy(uf) && tm_truthy(tm_get(uf, k)) && tm_eqs(value, "0x00000000"));
        CheckV(ok, CAT(S("Missing equipment: "), k));
    }
    if (v4)
    {
        static const char* extra[3] = {"title", "player_card", "booster"};
        for (int i = 0; i < 3; i++)
        {
            tv value = tm_gets(s, extra[i]);
            CheckV(Id(value) || tm_eqs(value, "0x00000000"), CAT(S("Missing equipment: "), S(extra[i])));
        }
    }
    tv skins = tm_gets(s, "vehicle_skins");
    if (!tm_isnil(skins))
    {
        Check(v4 && dk_is_array(skins) && tm_len(skins) == 12, "Invalid vehicle skin selection");
        TM_IPAIRS(skins, i, value) Check(Id(value) || tm_eqs(value, "0x00000000"), "Invalid vehicle skin ID");
    }
    TM_IPAIRS(Mf("character_fields"), i, k)
    {
        tv value = tm_get(s, k);
        if (!tm_isnil(value))
            CheckV(v4 && (Id(value) || (tm_eqs(k, "voice_pack") && tm_eqs(value, "random"))), CAT(S("Invalid character selection: "), k));
    }
    tv pms = tm_gets(s, "primary_mod_slot");
    Check(tm_isnil(pms) || (tm_isnum(pms) && tm_fmod_lua(pms.n, 1) == 0 && pms.n >= 1 && tm_le(pms, Mf("primary_mod_slots"))),
          "Invalid primary weapon configuration slot");
    tv st = tm_gets(s, "stratagems");
    Check(dk_is_array(st) && tm_len(st) == 4, "Four slots required");
    TM_IPAIRS(st, i, v)
    {
        tv slot = tm_istab(v) ? tm_gets(v, "slot") : NIL, e = tm_istab(v) ? tm_gets(v, "enum") : NIL;
        Check(tm_istab(v) && tm_numeq(slot, i) && tm_isnum(e) && tm_fmod_lua(e.n, 1) == 0 && e.n >= 0 && e.n <= 4294967295.0, "Invalid stratagem slot");
        tv key = tm_gets(v, "key");
        tv caps[16];
        int ok = (e.n == 0 && dk_is_null(key)) ||
                 (e.n > 0 && tm_isstr(key) && tm_slen(key) <= 96 && tm_matchc(key, "^[A-Za-z_][A-Za-z0-9_]*$", caps));
        Check(ok, "Invalid stratagem key");
    }
    RET1(s);
}

/* copy_snapshot: upvalues M, JSON */
static int CopySnapshot(tv env, int argc, const tv* argv, tv* rets)
{
    tv M = tm_uv(env, "M"), JSON = tm_uv(env, "JSON");
    tv s = ARG(0);
    DK_CALLT(M, "validate_snapshot", s);
    tv sv = tm_gets(s, "schema_version");
    tv out = tm_tab();
    tm_sets(out, "schema_version", N(tm_numeq(sv, 4) ? 4 : 3));
    tv src = tm_gets(s, "source_version");
    tm_sets(out, "source_version", tm_truthy(src) ? src : CAT(S("legacy_"), tm_gets(s, "game_build")));
    tm_sets(out, "stratagems", TM_CALL0(tm_gets(JSON, "array")));
    TM_IPAIRS(tm_gets(M, "fields"), i, k) tm_set(out, k, tm_get(s, k));
    tm_sets(out, "primary_mod_slot", tm_gets(s, "primary_mod_slot"));
    tv uf = tm_gets(s, "unavailable_fields");
    if (tm_truthy(uf) && !tm_empty(uf))
    {
        tv copy = tm_tab();
        TM_PAIRS(uf, k, v) tm_set(copy, k, v);
        tm_sets(out, "unavailable_fields", copy);
    }
    if (tm_numeq(sv, 4))
    {
        static const char* extra[3] = {"title", "player_card", "booster"};
        for (int i = 0; i < 3; i++) tm_sets(out, extra[i], tm_gets(s, extra[i]));
    }
    TM_IPAIRS(tm_gets(M, "character_fields"), i, k) tm_set(out, k, tm_get(s, k));
    tv skins = tm_gets(s, "vehicle_skins");
    if (tm_truthy(skins))
    {
        tv copy = TM_CALL0(tm_gets(JSON, "array"));
        TM_IPAIRS(skins, i, v) tm_seti(copy, i, v);
        tm_sets(out, "vehicle_skins", copy);
    }
    tv st = tm_gets(out, "stratagems");
    TM_IPAIRS(tm_gets(s, "stratagems"), i, v)
        tm_seti(st, i, T("slot", N(i), "key", tm_gets(v, "key"), "enum", tm_gets(v, "enum")));
    RET1(out);
}
/* The C entry points of the three functions Transmog may replace call whatever the table holds now, as a Lua caller of
 * Model.x did. */
TM_EXPORT(DK_Model_copy_snapshot) { return tm_call(DK_MODEL_FN("copy_snapshot"), argc, argv, rets); }
TM_EXPORT(DK_Model_validate_snapshot) { return tm_call(DK_MODEL_FN("validate_snapshot"), argc, argv, rets); }
TM_EXPORT(DK_Model_compose) { return tm_call(DK_MODEL_FN("compose"), argc, argv, rets); }

TM_EXPORT(DK_Model_validate)
{
    tv db = ARG(0);
    Check(tm_istab(db) && tm_eqs(tm_gets(db, "format"), "codex-hd2-loadouts") && tm_numeq(tm_gets(db, "version"), 1), "Unsupported preset file");
    tv next_id = tm_gets(db, "next_id");
    Check(tm_isnum(next_id) && tm_fmod_lua(next_id.n, 1) == 0 && next_id.n > 0 && next_id.n < 1000000, "Invalid next ID");
    tv settings = tm_gets(db, "settings");
    if (!tm_isnil(settings))
    {
        Check(tm_istab(settings) && !dk_is_array(settings), "Invalid settings");
        if (!tm_isnil(tm_gets(settings, "random_fields"))) ValidateMask(tm_gets(settings, "random_fields"), S("random"));
        tv v;
        v = tm_gets(settings, "hide_randomized");
        Check(tm_isnil(v) || tm_isbool(v), "Invalid hidden random setting");
        v = tm_gets(settings, "panel_collapsed");
        Check(tm_isnil(v) || tm_isbool(v), "Invalid panel visibility setting");
        v = tm_gets(settings, "auto_apply_last_played");
        Check(tm_isnil(v) || tm_isbool(v), "Invalid auto-apply setting");
        v = tm_gets(settings, "ministry_override");
        Check(tm_isnil(v) || tm_isbool(v), "Invalid Ministry Override setting");
        tv last = tm_gets(settings, "last_played_preset_id");
        Check(tm_isnil(last) || (tm_isnum(last) && tm_fmod_lua(last.n, 1) == 0 && last.n > 0 && tm_lt(last, next_id)), "Invalid last played preset");
        tv level = tm_gets(settings, "background");
        Check(tm_isnil(level) || tm_numeq(level, 1) || tm_numeq(level, 2) || tm_numeq(level, 3), "Invalid background level");
        MC("panel_layout", tm_gets(settings, "panel_layout"));
    }
    tv count = MC("slot_count", db);
    Check(tm_isnum(count) && tm_fmod_lua(count.n, 1) == 0 && count.n >= 1 && tm_le(count, Mf("max_presets")), "Invalid slot count");
    tv presets = tm_gets(db, "presets");
    Check(dk_is_array(presets) && (double)tm_len(presets) <= tm_num(Mf("max_presets")), "Preset limit");
    tv used = tm_tab(), slots = tm_tab();
    TM_IPAIRS(presets, i, p)
    {
        tv slot = tm_or(tm_gets(p, "slot"), N(i));
        Check(tm_isnum(slot) && tm_fmod_lua(slot.n, 1) == 0 && slot.n >= 1 && tm_le(slot, Mf("max_presets")) && !tm_truthy(tm_get(slots, slot)), "Invalid preset slot");
        tm_set(slots, slot, B(1));
        tv id = tm_istab(p) ? tm_gets(p, "id") : NIL;
        Check(tm_istab(p) && tm_isnum(id) && tm_fmod_lua(id.n, 1) == 0 && id.n > 0 && tm_lt(id, next_id) && !tm_truthy(tm_get(used, id)), "Invalid preset ID");
        tm_set(used, id, B(1));
        tv name = tm_gets(p, "name");
        int nameOk = tm_isstr(name) && tm_slen(name) > 0 && tm_slen(name) <= 96;
        if (nameOk)
        {
            const unsigned char* q = (const unsigned char*)tm_cstr(name);
            for (size_t j = 0; j < tm_slen(name); j++)
                if (q[j] <= 31 || q[j] == ';') nameOk = 0;
        }
        Check(nameOk, "Invalid preset name");
        tv icon = tm_gets(p, "icon_title_id");
        Check(dk_is_null(icon) || IconId(icon), "Invalid icon ID");
        tv second = tm_gets(p, "icon_secondary_id");
        Check(tm_isnil(second) || dk_is_null(second) || IconId(second), "Invalid second icon ID");
        MC("validate_snapshot", tm_gets(p, "loadout"));
        if (!tm_isnil(tm_gets(p, "apply_fields"))) ValidateMask(tm_gets(p, "apply_fields"), S("apply"));
        tv pending = tm_gets(p, "armory_pending");
        Check(tm_isnil(pending) || tm_isbool(pending), "Invalid Armory save marker");
    }
    RET1(db);
}

TM_EXPORT(DK_Model_empty)
{
    RET1(T("format", S("codex-hd2-loadouts"), "version", N(1), "next_id", N(1), "presets", dk_json_array(NIL)));
}

static int Compose(tv env, int argc, const tv* argv, tv* rets)
{
    (void)env;
    tv saved = ARG(0), current = ARG(1), fields = ARG(2);
    MC("validate_snapshot", saved);
    if (tm_isnil(fields)) RET1(MC("copy_snapshot", saved));
    ValidateMask(fields, S("apply"));
    tv mask = MC("mask", fields, S("apply"));
    Check(tm_truthy(MC("any", mask, saved)), "Select at least one saved equipment category");
    tv out = MC("copy_snapshot", current);
    if (tm_truthy(tm_gets(mask, "primary"))) tm_sets(out, "primary_mod_slot", tm_gets(saved, "primary_mod_slot"));
    TM_IPAIRS(Mf("apply_categories"), i, k)
    {
        if (tm_truthy(tm_get(mask, k)) && !tm_isnil(tm_get(saved, k)))
        {
            CheckV(!tm_isnil(tm_get(out, k)), CAT(S("Current equipment unavailable: "), k));
            tv value = NIL;
            if (tm_eqs(k, "stratagems") || tm_eqs(k, "vehicle_skins")) value = tm_get(MC("copy_snapshot", saved), k);
            if (!tm_truthy(value)) value = tm_get(saved, k);
            tm_set(out, k, value);
            tv ouf = tm_gets(out, "unavailable_fields");
            if (tm_truthy(ouf)) tm_set(ouf, k, NIL);
            tv suf = tm_gets(saved, "unavailable_fields");
            if (tm_truthy(suf) && tm_truthy(tm_get(suf, k)))
            {
                if (!tm_truthy(tm_gets(out, "unavailable_fields"))) tm_sets(out, "unavailable_fields", tm_tab());
                tm_set(tm_gets(out, "unavailable_fields"), k, B(1));
            }
        }
    }
    if (!tm_numeq(tm_gets(saved, "schema_version"), 4))
    {
        tm_sets(out, "schema_version", N(3));
        tm_sets(out, "title", NIL), tm_sets(out, "player_card", NIL), tm_sets(out, "booster", NIL), tm_sets(out, "vehicle_skins", NIL);
        TM_IPAIRS(Mf("character_fields"), i, k) tm_set(out, k, NIL);
    }
    RET1(MC("validate_snapshot", out));
}

/* ---- the store ------------------------------------------------------------------------------------------------------ */
typedef struct Store { tv self, fs; } Store;
#define ST ((Store*)tm_rawp(env))

static tv DbCopy(tv db) { return dk_json_decode(dk_json_encode(db)); }

static int Failed(tv self, tv name, const char* stage, tv why, tv* rets)
{
    tv reason = tm_tostring(why);
    double a, b;
    tv caps[16];
    int ncaps;
    int runtime = tm_find(reason, S("table overflow"), 1, 1, &a, &b, caps, &ncaps) || tm_find(reason, S("not enough memory"), 1, 1, &a, &b, caps, &ncaps) ||
                  tm_find(reason, S("memory allocation"), 1, 1, &a, &b, caps, &ncaps);
    tm_push(tm_gets(self, "load_diagnostics"), T("file", name, "stage", S(stage), "reason", reason, "kind", S(runtime ? "runtime" : stage)));
    RET2(NIL, S(runtime ? "runtime" : stage));
}

static int Load(tv self, tv fs, const char* fname, tv* rets)
{
    tv name = S(fname);
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_gets(fs, "read"), 1, &name, r, &n)) return Failed(self, name, "read", r[0], rets);
    if (n < 2) r[1] = NIL;
    tv text = r[0], why = r[1];
    if (!tm_truthy(text))
    {
        if (tm_eqs(why, "missing")) RET2(NIL, S("missing"));
        return Failed(self, name, "read", why, rets);
    }
    if (!tm_pcall(tm_gets(dk_json_table(), "decode"), 1, &text, r, &n)) return Failed(self, name, "decode", r[0], rets);
    tv value = r[0];
    if (!tm_pcall(Mf("validate"), 1, &value, r, &n)) return Failed(self, name, "validation", r[0], rets);
    RET1(r[0]);
}

/* commit(next_db) */
static int Commit(tv self, tv fs, tv next_db, tv* rets)
{
    if (tm_truthy(tm_gets(self, "locked"))) RET2(B(0), tm_gets(self, "notice"));
    MC("validate", next_db);
    tv r[TM_MAXRET];
    tm_call(tm_gets(fs, "write_atomic"), 2, A(S("presets.json"), CAT(dk_json_encode(next_db), S("\n"))), r);
    if (!tm_truthy(r[0])) RET2(B(0), CAT(S("Save failed: "), tm_tostring(r[1])));
    tm_sets(self, "db", next_db);
    RET2(B(1), S("Saved locally"));
}
#define COMMIT(db) return Commit(ST->self, ST->fs, (db), rets)

static int Save(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), snapshot = ARG(1), index = ARG(2), slot = ARG(3), from_armory = ARG(4);
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(Mf("copy_snapshot"), 1, &snapshot, r, &n)) RET2(B(0), S("Select equipment on the loadout screen first"));
    tv copy = r[0];
    tv db = DbCopy(tm_gets(self, "db"));
    tv presets = tm_gets(db, "presets");
    if (tm_truthy(index))
    {
        if (!tm_truthy(tm_get(presets, index))) RET2(B(0), S("No preset selected"));
        tv preset = tm_get(presets, index);
        if (tm_truthy(from_armory))
        {
            tv previous = MC("copy_snapshot", tm_gets(preset, "loadout"));
            tm_sets(copy, "stratagems", tm_gets(previous, "stratagems"));
            tm_sets(copy, "booster", tm_or(tm_gets(previous, "booster"), tm_gets(copy, "booster")));
            if (tm_isnil(tm_gets(previous, "booster")))
            {
                tm_sets(preset, "apply_fields", MC("mask", tm_gets(preset, "apply_fields"), S("apply")));
                tm_sets(tm_gets(preset, "apply_fields"), "booster", B(0));
            }
            if (tm_isnil(tm_gets(copy, "vehicle_skins"))) tm_sets(copy, "vehicle_skins", tm_gets(previous, "vehicle_skins"));
            TM_IPAIRS(Mf("character_fields"), i, key)
                if (tm_isnil(tm_get(copy, key))) tm_set(copy, key, tm_get(previous, key));
        }
        else if (tm_truthy(tm_gets(preset, "armory_pending")))
        {
            tm_sets(preset, "apply_fields", MC("mask", tm_gets(preset, "apply_fields"), S("apply")));
            tm_sets(tm_gets(preset, "apply_fields"), "stratagems", B(1));
            tm_sets(tm_gets(preset, "apply_fields"), "booster", B(1));
            tm_sets(preset, "armory_pending", NIL);
        }
        tm_sets(preset, "loadout", copy);
    }
    else
    {
        if (!tm_truthy(slot))
        {
            double count = tm_num(MC("slot_count", db));
            for (double k = 1; k <= count; k++)
                if (!tm_truthy(MC("slot_index", db, N(k)))) { slot = N(k); break; }
        }
        if (!tm_truthy(slot) || tm_fmod_lua(tm_num(slot), 1) != 0 || slot.n < 1 || tm_lt(MC("slot_count", db), slot)) RET2(B(0), S("All visible slots are full"));
        if (tm_truthy(MC("slot_index", db, slot))) RET2(B(0), S("Slot already occupied"));
        tm_push(presets, T("id", tm_gets(db, "next_id"), "slot", slot, "name", CAT(S("Preset "), slot), "icon_title_id", dk_json_null(), "loadout", copy));
        tm_sets(db, "next_id", N(tm_num(tm_gets(db, "next_id")) + 1));
    }
    tv saved = tm_get(presets, tm_truthy(index) ? index : N((double)tm_len(presets)));
    if (tm_truthy(from_armory) && !tm_truthy(index))
    {
        tm_sets(saved, "apply_fields", MC("mask", NIL, S("apply")));
        tm_sets(tm_gets(saved, "apply_fields"), "stratagems", B(0));
        tm_sets(tm_gets(saved, "apply_fields"), "booster", B(0));
        tm_sets(saved, "armory_pending", B(1));
    }
    tv skipped = tm_tab();
    TM_IPAIRS(Mf("fields"), i, k)
    {
        tv uf = tm_gets(copy, "unavailable_fields");
        if (tm_truthy(uf) && tm_truthy(tm_get(uf, k)))
        {
            tm_sets(saved, "apply_fields", MC("mask", tm_gets(saved, "apply_fields"), S("apply")));
            tm_set(tm_gets(saved, "apply_fields"), k, B(0));
            tm_push(skipped, tm_get(Mf("labels"), k));
        }
    }
    Commit(ST->self, ST->fs, db, r);
    if (tm_truthy(r[0]) && tm_len(skipped) > 0) RET2(r[0], CAT(S("Saved; unsupported "), tm_tconcat(skipped, ", ", 1, -1), S(" excluded")));
    RET2(r[0], r[1]);
}

static int SaveArmory(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0);
    return tm_method(self, "save", 4, A(ARG(1), ARG(2), ARG(3), B(1)), rets);
}

static int MoveSlot(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), from = ARG(1), to = ARG(2), expected_id = ARG(3);
    if (tm_truthy(tm_gets(self, "locked"))) RET2(B(0), tm_gets(self, "notice"));
    tv count = MC("slot_count", tm_gets(self, "db"));
    tv list[2] = {from, to};
    for (int i = 0; i < 2 && !tm_isnil(list[i]); i++)
    {
        tv slot = list[i];
        if (!tm_isnum(slot) || tm_fmod_lua(slot.n, 1) != 0 || slot.n < 1 || tm_lt(count, slot)) RET2(B(0), S("Invalid preset slot"));
    }
    if (tm_isnil(from) || tm_isnil(to)) RET2(B(0), S("Invalid preset slot"));
    tv source = MC("slot_index", tm_gets(self, "db"), from), destination = MC("slot_index", tm_gets(self, "db"), to);
    if (!tm_truthy(source)) RET2(B(0), S("Source slot is empty"));
    if (tm_truthy(expected_id) && !tm_eq(tm_gets(tm_get(tm_gets(tm_gets(self, "db"), "presets"), source), "id"), expected_id))
        RET2(B(0), S("Preset changed; drag it again"));
    if (tm_eq(from, to)) RET2(B(1), S("Preset position unchanged"));
    tv db = DbCopy(tm_gets(self, "db"));
    tv presets = tm_gets(db, "presets");
    tm_sets(tm_get(presets, source), "slot", to);
    if (tm_truthy(destination)) tm_sets(tm_get(presets, destination), "slot", from);
    tv r[TM_MAXRET];
    Commit(ST->self, ST->fs, db, r);
    RET2(r[0], tm_truthy(r[0]) ? S(tm_truthy(destination) ? "Presets swapped" : "Preset moved") : r[1]);
}

static int Remove(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), index = ARG(1);
    if (!tm_truthy(tm_get(tm_gets(tm_gets(self, "db"), "presets"), index))) RET2(B(0), S("No preset selected"));
    tv db = DbCopy(tm_gets(self, "db"));
    tv removed = tm_remove(tm_gets(db, "presets"), tm_num(index));
    tv settings = tm_gets(db, "settings");
    if (tm_truthy(settings) && tm_eq(tm_gets(settings, "last_played_preset_id"), tm_gets(removed, "id"))) tm_sets(settings, "last_played_preset_id", NIL);
    COMMIT(db);
}

/* db.settings = M.settings(db); db.settings[key] = value; commit */
static tv WithSetting(tv self, const char* key, tv value)
{
    tv db = DbCopy(tm_gets(self, "db"));
    tm_sets(db, "settings", MC("settings", db));
    tm_sets(tm_gets(db, "settings"), key, value);
    return db;
}

static int SetAutoApply(tv env, int argc, const tv* argv, tv* rets)
{
    tv value = ARG(1);
    if (!tm_isbool(value)) RET2(B(0), S("Invalid auto-apply setting"));
    tv r[TM_MAXRET];
    Commit(ST->self, ST->fs, WithSetting(ARG(0), "auto_apply_last_played", value), r);
    RET2(r[0], tm_truthy(r[0]) ? S(value.b ? "Auto-apply enabled for the next deployment" : "Auto-apply disabled") : r[1]);
}

static int RememberPlayed(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), id = ARG(1);
    int found = 0;
    TM_IPAIRS(tm_gets(tm_gets(self, "db"), "presets"), i, p) if (tm_eq(tm_gets(p, "id"), id)) found = 1;
    if (!found) RET2(B(0), S("Last played preset no longer exists"));
    if (tm_eq(tm_gets(MC("settings", tm_gets(self, "db")), "last_played_preset_id"), id)) RET2(B(1), S("Last played preset unchanged"));
    COMMIT(WithSetting(self, "last_played_preset_id", id));
}

static int SetSlotCount(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), count = ARG(1);
    tv max = Mf("max_presets");
    if (!tm_isnum(count) || tm_fmod_lua(count.n, 1) != 0 || count.n < 1 || tm_lt(max, count)) RET2(B(0), CAT(S("Choose 1-"), max, S(" loadouts")));
    tv db = DbCopy(tm_gets(self, "db"));
    tm_sets(db, "slot_count", count);
    tv r[TM_MAXRET];
    Commit(ST->self, ST->fs, db, r);
    RET2(r[0], tm_truthy(r[0]) ? CAT(S("Loadouts: "), count, S(" / "), max) : r[1]);
}

static int Rename(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), index = ARG(1), name = ARG(2);
    if (!tm_truthy(tm_get(tm_gets(tm_gets(self, "db"), "presets"), index))) RET2(B(0), S("No preset selected"));
    tv db = DbCopy(tm_gets(self, "db"));
    tm_sets(tm_get(tm_gets(db, "presets"), index), "name", name);
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(Mf("validate"), 1, &db, r, &n)) RET2(B(0), S("Name must be 1-96 bytes without control characters"));
    COMMIT(db);
}

static int SetRandomFields(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), fields = ARG(1);
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(ValidateMaskFn, NIL), 2, A(fields, S("random")), r, &n)) RET2(B(0), S("Invalid random selection"));
    COMMIT(WithSetting(self, "random_fields", MC("mask", fields, S("random"))));
}

static int SetBackground(tv env, int argc, const tv* argv, tv* rets)
{
    tv level = ARG(1);
    if (!tm_numeq(level, 1) && !tm_numeq(level, 2) && !tm_numeq(level, 3)) RET2(B(0), S("Invalid background level"));
    COMMIT(WithSetting(ARG(0), "background", level));
}

static int SetHideRandomized(tv env, int argc, const tv* argv, tv* rets)
{
    tv value = ARG(1);
    if (!tm_isbool(value)) RET2(B(0), S("Invalid hidden random setting"));
    tv r[TM_MAXRET];
    Commit(ST->self, ST->fs, WithSetting(ARG(0), "hide_randomized", value), r);
    RET2(r[0], tm_truthy(r[0]) ? S(value.b ? "Next random loadout will be hidden" : "Random loadout revealed") : r[1]);
}

static int SetPanelCollapsed(tv env, int argc, const tv* argv, tv* rets)
{
    tv value = ARG(1);
    if (!tm_isbool(value)) RET2(B(0), S("Invalid panel visibility setting"));
    COMMIT(WithSetting(ARG(0), "panel_collapsed", value));
}

static int SetPanelLayout(tv env, int argc, const tv* argv, tv* rets)
{
    tv value = ARG(1);
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(Mf("panel_layout"), 1, &value, r, &n)) RET2(B(0), S("Invalid panel layout"));
    COMMIT(WithSetting(ARG(0), "panel_layout", r[0]));
}

static int SetPrimaryModSlot(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), index = ARG(1), slot = ARG(2);
    if (!tm_truthy(tm_get(tm_gets(tm_gets(self, "db"), "presets"), index))) RET2(B(0), S("No preset selected"));
    if (!tm_isnil(slot) && (!tm_isnum(slot) || tm_fmod_lua(slot.n, 1) != 0 || slot.n < 1 || tm_lt(Mf("primary_mod_slots"), slot)))
        RET2(B(0), S("Invalid primary weapon configuration slot"));
    tv db = DbCopy(tm_gets(self, "db"));
    tm_sets(tm_gets(tm_get(tm_gets(db, "presets"), index), "loadout"), "primary_mod_slot", slot);
    COMMIT(db);
}

static int SetApplyFields(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), index = ARG(1), fields = ARG(2);
    tv presets = tm_gets(tm_gets(self, "db"), "presets");
    if (!tm_truthy(tm_get(presets, index))) RET2(B(0), S("No preset selected"));
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(ValidateMaskFn, NIL), 2, A(fields, S("apply")), r, &n)) RET2(B(0), S("Invalid apply selection"));
    tv uf = tm_or(tm_gets(tm_gets(tm_get(presets, index), "loadout"), "unavailable_fields"), tm_tab());
    TM_PAIRS(uf, k, v)
    {
        (void)v;
        if (tm_truthy(tm_get(fields, k))) RET2(B(0), CAT(S("Unsupported "), tm_get(Mf("labels"), k), S("; equip a valid item and overwrite first")));
    }
    tv db = DbCopy(tm_gets(self, "db"));
    tv preset = tm_get(tm_gets(db, "presets"), index);
    tm_sets(preset, "apply_fields", MC("mask", fields, S("apply")));
    tm_sets(preset, "armory_pending", NIL);
    COMMIT(db);
}

static int SetCosmetic(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), index = ARG(1), field = ARG(2), value = ARG(3), current = ARG(4);
    int character = tm_eqs(field, "body_type") || tm_eqs(field, "victory_pose") || tm_eqs(field, "voice_pack");
    if (!tm_eqs(field, "title") && !tm_eqs(field, "player_card") && !character) RET2(B(0), S("Invalid cosmetic category"));
    if (!tm_truthy(tm_get(tm_gets(tm_gets(self, "db"), "presets"), index))) RET2(B(0), S("No preset selected"));
    if (!Id(value) && !(!character && tm_eqs(value, "0x00000000")) && !(tm_eqs(field, "voice_pack") && tm_eqs(value, "random")))
        RET2(B(0), S("Invalid cosmetic ID"));
    tv db = DbCopy(tm_gets(self, "db"));
    tv preset = tm_get(tm_gets(db, "presets"), index);
    if (!tm_numeq(tm_gets(tm_gets(preset, "loadout"), "schema_version"), 4))
    {
        tv r[TM_MAXRET];
        int n;
        int ok = tm_pcall(Mf("copy_snapshot"), 1, &current, r, &n);
        if (!ok || !tm_numeq(tm_gets(r[0], "schema_version"), 4)) RET2(B(0), S("Current character equipment unavailable"));
        tv copy = r[0];
        tm_sets(preset, "loadout", MC("copy_snapshot", tm_gets(preset, "loadout")));
        tv loadout = tm_gets(preset, "loadout");
        tm_sets(loadout, "schema_version", N(4));
        static const char* extra[3] = {"title", "player_card", "booster"};
        for (int i = 0; i < 3; i++) tm_sets(loadout, extra[i], tm_gets(copy, extra[i]));
        tm_sets(preset, "apply_fields", MC("mask", tm_gets(preset, "apply_fields"), S("apply")));
        tv af = tm_gets(preset, "apply_fields");
        tm_sets(af, "title", B(0)), tm_sets(af, "player_card", B(0)), tm_sets(af, "booster", B(0));
        tm_set(af, field, B(1));
    }
    if (character && tm_isnil(tm_get(tm_gets(preset, "loadout"), field)))
    {
        tm_sets(preset, "apply_fields", MC("mask", tm_gets(preset, "apply_fields"), S("apply")));
        tm_set(tm_gets(preset, "apply_fields"), field, B(1));
    }
    tm_set(tm_gets(preset, "loadout"), field, value);
    tv r[TM_MAXRET];
    Commit(ST->self, ST->fs, db, r);
    RET2(r[0], tm_truthy(r[0]) ? CAT(tm_get(Mf("labels"), field), S(" saved to preset")) : r[1]);
}

typedef struct SkinJob { tv preset, current, values; } SkinJob;
static int SetSkinsBody(tv env, int argc, const tv* argv, tv* rets)
{
    SkinJob* j = (SkinJob*)tm_rawp(env);
    tv preset = j->preset;
    tm_sets(preset, "loadout", MC("copy_snapshot", tm_gets(preset, "loadout")));
    tv loadout = tm_gets(preset, "loadout");
    if (!tm_numeq(tm_gets(loadout, "schema_version"), 4))
    {
        tv copy = MC("copy_snapshot", j->current);
        Check(tm_numeq(tm_gets(copy, "schema_version"), 4), "Current equipment unavailable");
        tm_sets(loadout, "schema_version", N(4));
        static const char* extra[3] = {"title", "player_card", "booster"};
        for (int i = 0; i < 3; i++) tm_sets(loadout, extra[i], tm_gets(copy, extra[i]));
        tm_sets(preset, "apply_fields", MC("mask", tm_gets(preset, "apply_fields"), S("apply")));
        tv af = tm_gets(preset, "apply_fields");
        tm_sets(af, "title", B(0)), tm_sets(af, "player_card", B(0)), tm_sets(af, "booster", B(0));
    }
    if (!tm_truthy(tm_gets(loadout, "vehicle_skins")))
    {
        tm_sets(preset, "apply_fields", MC("mask", tm_gets(preset, "apply_fields"), S("apply")));
        tm_sets(tm_gets(preset, "apply_fields"), "vehicle_skins", B(1));
    }
    tm_sets(loadout, "vehicle_skins", dk_json_decode(dk_json_encode(j->values)));
    MC("validate_snapshot", loadout);
    return 0;
}

static int SetVehicleSkins(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), index = ARG(1), values = ARG(2), current = ARG(3);
    if (!tm_truthy(tm_get(tm_gets(tm_gets(self, "db"), "presets"), index))) RET2(B(0), S("No preset selected"));
    tv db = DbCopy(tm_gets(self, "db"));
    SkinJob* j = (SkinJob*)tm_raw_new(sizeof(SkinJob));
    j->preset = tm_get(tm_gets(db, "presets"), index), j->current = current, j->values = values;
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(SetSkinsBody, tm_rawv(j)), 0, NULL, r, &n))
    {
        int count = 0;
        tv msg = tm_gsub(tm_tostring(r[0]), S("^.-:%d+: "), S(""), -1, &count);
        RET3(B(0), msg, N(count));
    }
    Commit(ST->self, ST->fs, db, r);
    RET2(r[0], tm_truthy(r[0]) ? S("Vehicle skin saved to preset") : r[1]);
}

static int Icon(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), index = ARG(1), title_id = ARG(2), position = ARG(3);
    if (!tm_truthy(tm_get(tm_gets(tm_gets(self, "db"), "presets"), index))) RET2(B(0), S("No preset selected"));
    if (!tm_truthy(position)) position = N(1);
    if (!tm_numeq(position, 1) && !tm_numeq(position, 2)) RET2(B(0), S("Invalid icon position"));
    if (!dk_is_null(title_id) && !IconId(title_id)) RET2(B(0), S("Icon unavailable"));
    tv db = DbCopy(tm_gets(self, "db"));
    tm_sets(tm_get(tm_gets(db, "presets"), index), tm_numeq(position, 1) ? "icon_title_id" : "icon_secondary_id", title_id);
    COMMIT(db);
}

TM_EXPORT(DK_Model_new)
{
    tv fs = ARG(0);
    tv self = T("db", MC("empty", NIL), "locked", B(0), "notice", S(""), "load_diagnostics", tm_tab(), "load_status", S("new"));
    tv r[TM_MAXRET];
    Load(self, fs, "presets.json", r);
    tv db = r[0], why = r[1];
    if (tm_truthy(db)) { tm_sets(self, "db", db); tm_sets(self, "load_status", S("loaded")); }
    else
    {
        Load(self, fs, "presets.json.bak", r);
        tv backup = r[0], backup_why = r[1];
        if (tm_truthy(backup))
        {
            tm_sets(self, "db", backup), tm_sets(self, "locked", B(1)), tm_sets(self, "load_status", S("backup"));
            tm_sets(self, "notice", S("Backup opened; saving disabled"));
        }
        else if (!tm_eqs(why, "missing") || !tm_eqs(backup_why, "missing"))
        {
            tm_sets(self, "locked", B(1)), tm_sets(self, "load_status", S("blocked"));
            tm_sets(self, "notice", S("Preset file is read-only; check DiverKit.log"));
        }
    }
    TM_IPAIRS(tm_gets(tm_gets(self, "db"), "presets"), i, p) tm_sets(p, "slot", tm_or(tm_gets(p, "slot"), N(i)));
    Store* st = (Store*)tm_raw_new(sizeof(Store));
    st->self = self, st->fs = fs;
    tv env = tm_rawv(st);
    static const struct { const char* name; tm_cfunction f; int params; } methods[] = {
        {"save", Save, 5}, {"save_armory", SaveArmory, 4}, {"move_slot", MoveSlot, 4}, {"remove", Remove, 2},
        {"set_auto_apply_last_played", SetAutoApply, 2},
        {"remember_played", RememberPlayed, 2}, {"set_slot_count", SetSlotCount, 2}, {"rename", Rename, 3},
        {"set_random_fields", SetRandomFields, 2}, {"set_background", SetBackground, 2},
        {"set_hide_randomized", SetHideRandomized, 2}, {"set_panel_collapsed", SetPanelCollapsed, 2},
        {"set_panel_layout", SetPanelLayout, 2}, {"set_primary_mod_slot", SetPrimaryModSlot, 3},
        {"set_apply_fields", SetApplyFields, 3}, {"set_cosmetic", SetCosmetic, 5}, {"set_vehicle_skins", SetVehicleSkins, 4},
        {"icon", Icon, 4}};
    for (size_t i = 0; i < sizeof methods / sizeof *methods; i++)
        tm_sets(self, methods[i].name, tm_fn_arity(tm_fn(methods[i].f, env), methods[i].params, 0));
    RET1(self);
}

/* ---- the module table ------------------------------------------------------------------------------------------------ */
static tv Fn(tm_export f, int params) { return tm_fn_arity(tm_export_fn(f), params, 0); }

tv dk_model_table(void)
{
    if (tm_istab(modelTable)) return modelTable;
    tv M = tm_tab();
    modelTable = M;
    static const char* fields[] = {"primary", "pistol", "grenade", "armor", "cape", "helmet"};
    tm_sets(M, "fields", Strs(6, fields));
    tm_sets(M, "max_presets", N(100));
    tm_sets(M, "default_slots", N(15));
    tm_sets(M, "primary_mod_slots", N(3));
    static const char* categories[] = {"primary", "pistol", "grenade", "armor", "helmet", "cape", "stratagems", "booster", "title", "player_card"};
    tm_sets(M, "categories", Strs(10, categories));
    tv apply = tm_tab();
    TM_IPAIRS(tm_gets(M, "categories"), i, k) tm_seti(apply, i, k);
    tm_push(apply, S("vehicle_skins"));
    static const char* character[] = {"body_type", "victory_pose", "voice_pack"};
    tm_sets(M, "character_fields", Strs(3, character));
    TM_IPAIRS(tm_gets(M, "character_fields"), i, k) tm_push(apply, k);
    tm_sets(M, "apply_categories", apply);
    tm_sets(M, "labels", T("primary", S("Primary"), "pistol", S("Sidearm"), "grenade", S("Grenade"), "armor", S("Armor"), "helmet", S("Helmet"),
                           "cape", S("Cape"), "stratagems", S("Stratagems"), "booster", S("Booster"), "title", S("Title"),
                           "player_card", S("Player card"), "vehicle_skins", S("Vehicle skins")));
    tv labels = tm_gets(M, "labels");
    tm_sets(labels, "body_type", S("Body type")), tm_sets(labels, "victory_pose", S("Victory pose")), tm_sets(labels, "voice_pack", S("Voice pack"));
    tm_sets(M, "mask", Fn(DK_Model_mask, 2));
    tm_sets(M, "any", Fn(DK_Model_any, 2));
    tm_sets(M, "panel_layout", Fn(DK_Model_panel_layout, 1));
    tm_sets(M, "settings", Fn(DK_Model_settings, 1));
    tm_sets(M, "slot_count", Fn(DK_Model_slot_count, 1));
    tm_sets(M, "slot_index", Fn(DK_Model_slot_index, 2));
    tm_sets(M, "validate_snapshot", tm_fn_arity(tm_fn(ValidateSnapshot, NIL), 1, 0));
    tv cells = T("M", M, "JSON", dk_json_table());
    tm_sets(M, "copy_snapshot", tm_fn_arity(tm_uvfn(CopySnapshot, cells, "M,JSON"), 1, 0));
    tm_sets(M, "validate", Fn(DK_Model_validate, 1));
    tm_sets(M, "empty", Fn(DK_Model_empty, 0));
    tm_sets(M, "compose", tm_fn_arity(tm_fn(Compose, NIL), 3, 0));
    tm_sets(M, "new", Fn(DK_Model_new, 1));
    return M;
}
