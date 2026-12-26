/* The main script of DiverKit (original lines 6817-7466: start_presets), translated: the loadout panel's frame
 * (tick), its actions, the equipment capture, and the update hook.
 *
 * Every local of start_presets lives in one table of cells, and the closures the original made over them (tick,
 * capture, initialize, after, update, ...) are closures over those cells with the same upvalue names (tm_uvfn), so
 * HD2 Transmog's adapter can find this handler from the update chain and wrap `capture`, as it did in Lua
 * (debug.getupvalue/setupvalue). The globals the original used are the shared runtime's (tm_G()): CodexLoadouts (the
 * panel state, which Transmog looks for), HD2Transmog, update.
 *
 * HellForge differences (dk_main.h): no Bingus loader, so `loader.log_directory` (DiverKit.log, its rotation) is the
 * session's HellForge logs folder, and presets stay where the Bingus build kept them (Files.select's
 * <log directory>/../Loadouts with the Bingus loader's log directory, %LOCALAPPDATA%\CowboyBingus\Helldivers2\logs).
 * There is no shutdown event (HellForge never unloads a mod); DiverKit.log is flushed line by line. */
#include "dk.h"
#include "dk_main.h"
#include "dk_res.h"
#include "dk_eq.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define FN(name) static int name(tv env, int argc, const tv* argv, tv* rets)
#define L(k) tm_uv(env, (k))
#define LS(k, v) tm_uv_set(env, (k), (v))
#define ST(k) tm_gets(L("state"), (k))
#define STS(k, v) tm_sets(L("state"), (k), (v))
#define IS(v, s) tm_eqs((v), (s))

static tv Cells;     /* start_presets' locals */

static void Report(tv env, const char* key, tv value) { TM_CALL(L("report"), S(key), value); }
static tv MCALL1(const char* name, tv a) { return DK_CALLT(dk_model_table(), name, a); }
static tv StripPosition(tv message) { return tm_gsub(tm_tostring(message), S("^.-:%d+: "), S(""), -1, NULL); }
static int Matches(tv s, const char* pattern) { tv caps[16]; return tm_isstr(s) && tm_matchc(s, pattern, caps) > 0; }
static tv Settings(tv env) { return MCALL1("settings", tm_gets(L("store"), "db")); }
static double SlotCount(tv env) { return tm_num(MCALL1("slot_count", tm_gets(L("store"), "db"))); }

/* ---- report / close_previews --------------------------------------------------------------------------------------- */
FN(ReportFn)
{
    tv key = ARG(0);
    dk_log_value(L("file"), tm_cstr(tm_isstr(key) ? key : tm_tostring(key)), ARG(1));
    RET0();
}

static void ClosePreviews(tv env)
{
    tv previews = L("previews");
    if (tm_truthy(previews) && tm_truthy(tm_gets(previews, "key"))) TM_M0(previews, "close");
}
FN(ClosePreviewsFn) { ClosePreviews(env); RET0(); }

/* ---- initialize (in a coroutine: Compat.resolve pauses between scans) --------------------------------------------- */
FN(Initialize)
{
    tv file = L("file");
    tv context = X1(DK_prepare, file);
    LS("context", context);
    if (!(tm_truthy(context) && tm_truthy(X1(DK_signatures_ok, file, context)))) tm_error("Unsupported game layout");
    /* Loader already created this directory; Files accepts UTF-8 or ACP. */
    tv presets_logs = L("presets_log_directory");
    if (!tm_truthy(presets_logs)) tm_error("Loader log_directory unavailable");
    tv r[TM_MAXRET];
    XN(DK_Files_select, r, NIL, NIL, presets_logs);
    tv fs = r[0], directory = r[1], storage = r[2];
    Report(env, "presets.storage", storage);
    Report(env, "presets.path_encoding", tm_gets(fs, "path_encoding"));
    tv store = MCALL1("new", fs);
    LS("store", store);
    TM_IPAIRS(tm_gets(store, "load_diagnostics"), i, diagnostic) Report(env, "presets.load_error", dk_json_encode(diagnostic));
    Report(env, "presets.load_status", tm_gets(store, "load_status"));
    LS("ministry_override", X1(DK_MinistryOverride_new, context, store, L("report")));
    LS("last_played", X1(DK_LastPlayed_new, context, store, L("report")));
    STS("collapsed", tm_gets(Settings(env), "panel_collapsed"));
    STS("notice", !IS(tm_gets(store, "notice"), "") ? tm_gets(store, "notice") : ST("notice"));
    if (tm_truthy(tm_gets(context, "private_override")) && IS(tm_gets(store, "notice"), "")) STS("notice", S("Ministry Override enabled"));
    Report(env, "presets.directory", directory);
    Report(env, "presets.loaded", N((double)tm_len(tm_path(store, "db", "presets", NULL))));
    Report(env, "presets.slot_count", N(SlotCount(env)));
    Report(env, "presets.read_only", tm_gets(store, "locked"));
    Report(env, "ready", B(1));
    RET0();
}

/* ---- capture ------------------------------------------------------------------------------------------------------- */
FN(SampleForCapture)
{
    tv context = L("context");
    if (tm_truthy(ST("armory_active"))) RET1(dk_json_encode(X1(DK_Armory_capture, context)));
    RET1(X1(DK_sample_state, NIL, context));
}

FN(Capture)
{
    /* Never save the cached preview: resample identity and equipment on action. */
    tv transmog = L("transmog");
    tv context = L("context");
    if (!tm_truthy(TM_M0(transmog, "ready")))
    {
        STS("notice", tm_or(tm_gets(transmog, "reason"), S("Waiting for Transmog compatibility")));
        RET1(NIL);
    }
    tv r[TM_MAXRET];
    int n;
    int sampled = tm_pcall(tm_fn(SampleForCapture, env), 0, NULL, r, &n);
    tv encoded = r[0];
    if (!sampled)
    {
        if (!tm_eq(ST("capture_error"), tm_tostring(encoded))) { Report(env, "capture.error", encoded); STS("capture_error", tm_tostring(encoded)); }
        RET1(NIL);
    }
    if (!tm_truthy(encoded)) RET1(NIL);
    if (tm_truthy(ST("capture_error"))) { Report(env, "capture.recovered", B(1)); STS("capture_error", NIL); }
    tv parsed = dk_json_decode(encoded);
    int ok = tm_pcall(DK_MODEL_FN("copy_snapshot"), 1, &parsed, r, &n);
    tv snapshot = r[0];
    if (!ok)
    {
        if (!tm_eq(ST("validation_error"), tm_tostring(snapshot)))
        {
            Report(env, "capture.validation_error", snapshot);
            STS("validation_error", tm_tostring(snapshot));
            /* HellForge diagnostic: what the equipment readers reported (the original logged only the error) */
            Report(env, "capture.validation_detail", CAT(S("gear_status="), tm_tostring(tm_gets(parsed, "gear_status")), S(" stratagem_status="),
                                                         tm_tostring(tm_gets(parsed, "stratagem_status"))));
        }
        RET1(NIL);
    }
    STS("validation_error", NIL);
    tv unavailable = tm_gets(snapshot, "unavailable_fields");
    tv unsupported = dk_json_encode(tm_truthy(unavailable) ? unavailable : tm_tab());
    if (!tm_eq(unsupported, ST("unsupported_fields"))) { STS("unsupported_fields", unsupported); Report(env, "capture.unsupported_fields", unsupported); }
    if (tm_numeq(tm_gets(snapshot, "schema_version"), 4))
    {
        tv key = CAT(tm_gets(snapshot, "title"), S(","), tm_gets(snapshot, "player_card"), S(","), tm_gets(snapshot, "booster"));
        if (!tm_eq(key, ST("extra_snapshot")))
        {
            STS("extra_snapshot", key);
            Report(env, "capture.title", tm_gets(snapshot, "title"));
            Report(env, "capture.player_card", tm_gets(snapshot, "player_card"));
            Report(env, "capture.booster", tm_gets(snapshot, "booster"));
        }
    }
    tv skins_value = tm_gets(snapshot, "vehicle_skins");
    tv skins = dk_json_encode(tm_truthy(skins_value) ? skins_value : dk_json_null());
    tv character = dk_json_encode(T("body_type", tm_gets(snapshot, "body_type"), "victory_pose", tm_gets(snapshot, "victory_pose"), "voice_pack",
                                    tm_gets(snapshot, "voice_pack")));
    if (!tm_eq(ST("character_snapshot"), character)) { STS("character_snapshot", character); Report(env, "capture.character", character); }
    if (!tm_eq(ST("character_error"), tm_gets(context, "character_error")))
    {
        STS("character_error", tm_gets(context, "character_error"));
        Report(env, "capture.character_status", tm_or(ST("character_error"), S("recovered")));
    }
    if (!tm_eq(ST("skin_snapshot"), skins)) { STS("skin_snapshot", skins); Report(env, "capture.vehicle_skins", skins); }
    if (!tm_eq(ST("skin_error"), tm_gets(context, "vehicle_skins_error")))
    {
        STS("skin_error", tm_gets(context, "vehicle_skins_error"));
        Report(env, "capture.vehicle_skins_status", tm_or(ST("skin_error"), S("recovered")));
    }
    RET1(snapshot);
}
static tv CallCapture(tv env) { return TM_CALL0(L("capture")); } /* capture() through its cell (Transmog may wrap it) */

FN(CaptureForSaveBody)
{
    tv context = L("context");
    tv identity = tm_truthy(ST("armory_active")) ? tm_export_fn(DK_Armory_identity) : tm_export_fn(DK_Screen_identity);
    tv token = TM_CALL(identity, context);
    if (!tm_truthy(token)) tm_error("Equipment screen unavailable");
    tv first = CallCapture(env);
    if (!tm_truthy(first)) tm_error("Current equipment unavailable");
    tv r[TM_MAXRET];
    XN(DK_WeaponMods_capture, r, context, tm_gets(first, "primary"));
    tv chosen = r[0], check = r[1], origin = r[2];
    tv latest = CallCapture(env);
    if (!tm_truthy(latest)) tm_error("Current equipment unavailable");
    if (!tm_eq(tm_gets(latest, "primary"), tm_gets(first, "primary"))) tm_error("Primary weapon changed; retry");
    TM_CALL0(check);
    if (!tm_eq(TM_CALL(identity, context), token)) tm_error("Equipment screen changed; retry");
    tm_sets(latest, "primary_mod_slot", chosen);
    RET3(latest, chosen, origin);
}

FN(CaptureForSave)
{
    /* Read configurations only for an explicit save, never on idle frames. Keep the decorated capture closure so
     * Transmog metadata survives. */
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(tm_fn(CaptureForSaveBody, env), 0, NULL, r, &n);
    if (!ok)
    {
        Report(env, "capture.primary_mod_error", r[0]);
        RET2(NIL, CAT(S("Cannot save: "), StripPosition(r[0])));
    }
    tv snapshot = r[0], slot = r[1], source = r[2];
    Report(env, "capture.primary_mod_slot", slot);
    Report(env, "capture.primary_mod_weapon", tm_gets(snapshot, "primary"));
    Report(env, "capture.primary_mod_source", source);
    RET1(snapshot);
}

/* ---- handles: the game's font, atlas and font material (the Panel checks them before drawing) ---------------------- */
static tv Hash(double address)
{
    tv bytes = dk_read(N(address), 8);
    if (!tm_truthy(bytes)) tm_error("UI resource unreadable");
    if (tm_eq(bytes, tm_rep(S("\0"), 8))) tm_error("UI resource not ready");
    tv h = X1(DK_hex, bytes);
    return tm_lower(tm_sub1(h, 3));
}

FN(Handles)
{
    double now = dk_tick();
    if (tm_truthy(L("cached_handles")) && now < tm_num(L("next_handles"))) RET1(L("cached_handles"));
    tv context = L("context");
    double game = tm_num(tm_gets(context, "game"));
    tv bytes = dk_read(N(game + tm_num(X1(DK_Compat_address, context, N(dk_current_rva("material"))))), 8);
    tv pointer = dk_pointer(bytes, 0);
    if (!tm_truthy(pointer)) tm_error("Font material not ready");
    tv handles = T("font", Hash(game + tm_num(X1(DK_Compat_address, context, N(dk_current_rva("font"))))),
                   "atlas", Hash(game + tm_num(X1(DK_Compat_address, context, N(dk_current_rva("atlas"))))), "material", Hash(pointer.n + 24));
    LS("cached_handles", handles);
    LS("next_handles", N(now + 1000));
    RET1(handles);
}

static tv SelectedIndex(tv env) { return DK_CALLT(dk_model_table(), "slot_index", tm_gets(L("store"), "db"), ST("selected")); }

/* ---- action(kind, now, callback) ------------------------------------------------------------------------------------- */
typedef int (*ActionFn)(tv env, void* u, tv* notice); /* the callback: ok, notice */

static void Action(tv env, const char* kind, double now, ActionFn callback, void* u)
{
    if (!strcmp(kind, "overwrite") || !strcmp(kind, "delete"))
    {
        tv selected = tm_geti(tm_path(L("store"), "db", "presets", NULL), tm_numor(SelectedIndex(env), -1));
        tv index = SelectedIndex(env);
        selected = tm_isnil(index) ? NIL : tm_get(tm_path(L("store"), "db", "presets", NULL), index);
        if (!tm_truthy(selected)) { STS("notice", S("No preset selected")); return; }
        tv confirm = ST("confirm");
        if (!tm_truthy(confirm) || !IS(tm_gets(confirm, "kind"), kind) || !tm_eq(tm_gets(confirm, "id"), tm_gets(selected, "id")) ||
            now > tm_num(tm_gets(confirm, "until_ms")))
        {
            STS("confirm", T("kind", S(kind), "id", tm_gets(selected, "id"), "until_ms", N(now + 4000)));
            STS("notice", S("Select Confirm again within 4 seconds"));
            return;
        }
    }
    STS("confirm", NIL);
    tv notice = NIL;
    int ok = callback(env, u, &notice);
    STS("notice", notice);
    if (!ok) STS("menu", B(1));
    char key[96];
    snprintf(key, sizeof key, "action.%s", kind);
    Report(env, key, B(ok));
}

/* store:method(...) -> ok, message */
static int StoreCall(tv env, const char* method, int argc, const tv* argv, tv* notice)
{
    tv r[TM_MAXRET];
    tm_method(L("store"), method, argc, argv, r);
    *notice = r[1];
    return tm_truthy(r[0]);
}

typedef struct TickVars TickVars; /* the frame's locals the callbacks read */
struct TickVars { tv clicked, input; double now; tv scope, cover, anchor; };

static int A_panel_drag(tv env, void* u, tv* notice) { return StoreCall(env, "set_panel_layout", 1, (tv*)u, notice); }
static int A_auto_apply(tv env, void* u, tv* notice)
{
    return StoreCall(env, "set_auto_apply_last_played", 1, A(B(!tm_truthy(tm_gets(Settings(env), "auto_apply_last_played")))), notice);
}
typedef struct Reorder { tv direction; double from, to; } Reorder;
static int A_reorder(tv env, void* u, tv* notice)
{
    Reorder* ro = (Reorder*)u;
    tv index = DK_CALLT(dk_model_table(), "slot_index", tm_gets(L("store"), "db"), N(ro->from));
    tv id = tm_truthy(index) ? tm_gets(tm_get(tm_path(L("store"), "db", "presets", NULL), index), "id") : index;
    tv r[TM_MAXRET];
    tm_method(L("store"), "move_slot", 3, A(N(ro->from), N(ro->to), id), r);
    tv ok = r[0], message = r[1];
    if (tm_truthy(ok))
    {
        STS("selected", N(ro->to));
        tv hotkeys = L("hotkeys");
        if (tm_truthy(tm_gets(hotkeys, "active")))
        {
            tv focus = (ro->to == 1 || ro->to == SlotCount(env)) ? CAT(S("select:"), N(ro->to)) : CAT(S("reorder:"), ro->direction, S(":"), N(ro->to));
            tm_sets(hotkeys, "focus", focus);
            STS("hover", focus);
        }
        Report(env, "preset.reorder", dk_json_encode(T("id", id, "from", N(ro->from), "to", N(ro->to))));
    }
    *notice = message;
    return tm_truthy(ok);
}
static int A_panel_lock(tv env, void* u, tv* notice)
{
    tv prefs = tm_gets(Settings(env), "panel_layout");
    tm_sets(prefs, "locked", B(!tm_truthy(tm_gets(prefs, "locked"))));
    tv r[TM_MAXRET];
    tm_method(L("store"), "set_panel_layout", 1, &prefs, r);
    int ok = tm_truthy(r[0]);
    *notice = ok ? S(tm_truthy(tm_gets(prefs, "locked")) ? "Panel position locked" : "Drag the strip above the slots to move") : r[1];
    return ok;
}
static int A_panel_layout(tv env, void* u, tv* notice)
{
    TickVars* t = (TickVars*)u;
    tv prefs = tm_gets(Settings(env), "panel_layout");
    tv choice = tm_sub1(t->clicked, 8);
    if (IS(choice, "reset")) prefs = X1_0(DK_Model_panel_layout);
    else if (IS(choice, "smaller")) tm_sets(prefs, "scale", N(fmax(50, tm_num(tm_gets(prefs, "scale")) - 5)));
    else if (IS(choice, "larger")) tm_sets(prefs, "scale", N(fmin(175, tm_num(tm_gets(prefs, "scale")) + 5)));
    else { *notice = S("Unknown layout action"); return 0; }
    if (!tm_truthy(X1(DK_Panel_fits, NIL, t->anchor, N(SlotCount(env)), B(0), prefs))) { *notice = S("Not enough room for this layout"); return 0; }
    tv r[TM_MAXRET];
    tm_method(L("store"), "set_panel_layout", 1, &prefs, r);
    if (tm_truthy(r[0]))
    {
        TM_M0(L("surface"), "clear");
        TM_M0(L("pointer"), "reset");
        STS("hover", NIL);
        Report(env, "panel.layout", dk_json_encode(prefs));
    }
    *notice = r[1];
    return tm_truthy(r[0]);
}
static int A_primary_mod_slot(tv env, void* u, tv* notice)
{
    TickVars* t = (TickVars*)u;
    tv caps[4];
    tm_matchc(t->clicked, "(%d+)$", caps);
    return StoreCall(env, "set_primary_mod_slot", 2, A(SelectedIndex(env), tm_tonumber(caps[0])), notice);
}
FN(CosmeticSelect) { return DK_Cosmetics_select(argc, argv, rets); }
static int A_cosmetic(tv env, void* u, tv* notice)
{
    TickVars* t = (TickVars*)u;
    tv value = tm_sub1(t->clicked, 14);
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(tm_fn(CosmeticSelect, NIL), 6, A(L("context"), L("store"), SelectedIndex(env), ST("cosmetic_kind"), value, CallCapture(env)), r, &n);
    if (!ok) { *notice = CAT(S("Cannot select: "), StripPosition(r[0])); return 0; }
    if (tm_truthy(r[0])) STS("editor", S("apply"));
    *notice = r[1];
    return tm_truthy(r[0]);
}
FN(SkinSelect) { return DK_Cosmetics_select_skin(argc, argv, rets); }
static int A_skin(tv env, void* u, tv* notice)
{
    TickVars* t = (TickVars*)u;
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(tm_fn(SkinSelect, NIL), 6, A(L("context"), L("store"), SelectedIndex(env), ST("skin_category"), tm_sub1(t->clicked, 11), CallCapture(env)), r, &n);
    if (!ok) { Report(env, "cosmetics.skin_error", r[0]); *notice = CAT(S("Cannot select: "), StripPosition(r[0])); return 0; }
    if (tm_truthy(r[0])) { STS("skin_category", NIL); STS("skin_page", N(1)); }
    *notice = r[1];
    return tm_truthy(r[0]);
}
static int A_background(tv env, void* u, tv* notice)
{
    return StoreCall(env, "set_background", 1, A(N(tm_fmod_lua(tm_num(tm_gets(Settings(env), "background")), 3) + 1)), notice);
}
static int A_hide_randomized(tv env, void* u, tv* notice)
{
    int value = !tm_truthy(tm_gets(Settings(env), "hide_randomized"));
    int ok = StoreCall(env, "set_hide_randomized", 1, A(B(value)), notice);
    if (ok && !value) STS("random_hidden", B(0));
    return ok;
}
static int A_rename(tv env, void* u, tv* notice)
{
    tv r[TM_MAXRET];
    XN(DK_Clipboard_read_name, r, NIL, NIL);
    if (!tm_truthy(r[0])) { *notice = r[1]; return 0; }
    return StoreCall(env, "rename", 2, A(SelectedIndex(env), r[0]), notice);
}
static int A_fields(tv env, void* u, tv* notice)
{
    TickVars* t = (TickVars*)u;
    tv key = tm_sub1(t->clicked, 7);
    if (IS(ST("editor"), "random"))
    {
        tv fields = tm_gets(Settings(env), "random_fields");
        tm_set(fields, key, B(!tm_truthy(tm_get(fields, key))));
        return StoreCall(env, "set_random_fields", 1, &fields, notice);
    }
    tv index = SelectedIndex(env);
    tv preset = tm_isnil(index) ? NIL : tm_get(tm_path(L("store"), "db", "presets", NULL), index);
    if (!tm_truthy(preset)) { *notice = S("No preset selected"); return 0; }
    tv fields = DK_CALLT(dk_model_table(), "mask", tm_gets(preset, "apply_fields"), S("apply"));
    tm_set(fields, key, B(!tm_truthy(tm_get(fields, key))));
    return StoreCall(env, "set_apply_fields", 2, A(SelectedIndex(env), fields), notice);
}
static int A_slot_count(tv env, void* u, tv* notice)
{
    TickVars* t = (TickVars*)u;
    double count = SlotCount(env) + (IS(t->clicked, "slots:more") ? 1 : -1);
    tv r[TM_MAXRET];
    tm_method(L("store"), "set_slot_count", 1, A(N(count)), r);
    if (tm_truthy(r[0]))
    {
        STS("selected", N(fmin(tm_num(ST("selected")), count)));
        STS("picker", B(0));
        STS("hover", NIL);
        STS("confirm", NIL);
        LS("last_slot_click", NIL);
        TM_M0(L("surface"), "clear");
        TM_M0(L("pointer"), "reset");
        Report(env, "presets.slot_count", N(count));
    }
    *notice = r[1];
    return tm_truthy(r[0]);
}
static int A_create(tv env, void* u, tv* notice)
{
    tv r[TM_MAXRET];
    tm_call(L("capture_for_save"), 0, NULL, r);
    tv snapshot = r[0];
    if (!tm_truthy(snapshot)) { *notice = r[1]; return 0; }
    tm_method(L("store"), "save", 3, A(snapshot, NIL, ST("selected")), r);
    if (tm_truthy(r[0]))
        TM_M(L("last_played"), "accepted", tm_gets(tm_get(tm_path(L("store"), "db", "presets", NULL), SelectedIndex(env)), "id"), snapshot);
    *notice = r[1];
    return tm_truthy(r[0]);
}
static int A_overwrite(tv env, void* u, tv* notice)
{
    tv r[TM_MAXRET];
    tm_call(L("capture_for_save"), 0, NULL, r);
    tv snapshot = r[0];
    if (!tm_truthy(snapshot)) { *notice = r[1]; return 0; }
    tm_method(L("store"), "save", 2, A(snapshot, SelectedIndex(env)), r);
    if (tm_truthy(r[0]))
        TM_M(L("last_played"), "accepted", tm_gets(tm_get(tm_path(L("store"), "db", "presets", NULL), SelectedIndex(env)), "id"), snapshot);
    *notice = r[1];
    return tm_truthy(r[0]);
}
FN(RandomTarget)
{
    tv current = CallCapture(env);
    if (!tm_truthy(current)) tm_error("Current equipment unavailable");
    double now = tm_num(ARG(0));
    RET1(X1(DK_Randomize_generate, L("context"), current, N(now + tm_num(ST("random_sequence")) * 104729), L("report"),
            tm_gets(Settings(env), "random_fields")));
}
static int A_randomize(tv env, void* u, tv* notice)
{
    TickVars* t = (TickVars*)u;
    STS("confirm", NIL);
    STS("picker", B(0));
    int hide = tm_truthy(tm_gets(Settings(env), "hide_randomized"));
    if (hide && (!tm_truthy(t->scope) || !tm_truthy(t->cover))) { *notice = S("Cannot hide equipment while loadout controls are transitioning"); return 0; }
    STS("random_sequence", N(tm_numor(ST("random_sequence"), 0) + 1));
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(tm_fn(RandomTarget, env), 1, A(N(t->now)), r, &n);
    tv target = r[0];
    if (!ok)
    {
        Report(env, "randomize.error", target);
        *notice = CAT(S("Cannot randomize: "), StripPosition(target));
        return 0;
    }
    tv activation = L("activation");
    if (!tm_truthy(tm_gets(activation, "busy"))) TM_M0(L("apply_events"), "reset");
    tm_method(activation, "start", 3, A(target, N(t->now), tm_gets(Settings(env), "random_fields")), r);
    int accepted = tm_truthy(r[0]);
    tv message = r[1];
    if (accepted)
    {
        TM_M0(L("last_played"), "clear_candidate");
        TM_M(L("apply_events"), "accepted", NIL, N(t->now));
        STS("random_hidden", B(hide));
        Report(env, "randomize.hidden", B(hide));
    }
    STS("applying_random", B(accepted));
    LS("next_sample", N(0));
    *notice = accepted ? S("Randomizing loadout...") : message;
    return accepted;
}
static int A_delete(tv env, void* u, tv* notice)
{
    int ok = StoreCall(env, "remove", 1, A(SelectedIndex(env)), notice);
    if (ok) STS("picker", B(0));
    return ok;
}
typedef struct IconArgs { tv id; } IconArgs;
static int A_icon(tv env, void* u, tv* notice)
{
    IconArgs* ia = (IconArgs*)u;
    int ok = StoreCall(env, "icon", 3, A(SelectedIndex(env), ia->id, ST("icon_slot")), notice);
    if (ok) STS("picker", B(0));
    return ok;
}

/* ---- tick ---------------------------------------------------------------------------------------------------------- */
FN(LocalizerProvider) { RET1(X1(DK_Cosmetics_localizer, L("context"))); }
FN(ArmoryCapture) { return tm_call(L("capture"), 0, NULL, rets); } /* function() return capture() end */
FN(IconsRead) { return DK_Icons_read(argc, argv, rets); }
/* HellForge: the game-archive index (dk_res.h) became ready, so read the icons again at once */
static int IconArtChanged(void)
{
    static unsigned seen;
    unsigned g = dk_res_generation();
    if (g == seen) return 0;
    seen = g;
    return 1;
}
FN(ArmoryUiStep)
{
    tv transmog = L("transmog");
    tv reason = tm_truthy(TM_M0(transmog, "ready")) ? NIL : tm_or(tm_gets(transmog, "reason"), S("Waiting for Transmog compatibility"));
    tm_method(L("armory_ui"), "step", 7, A(ARG(0), L("store"), L("capture_for_save"), L("handles"), L("icons"), ARG(1), reason), NULL);
    RET0();
}
FN(ArmoryUiClear) { TM_M0(L("armory_ui"), "clear"); RET0(); }
FN(CosmeticsRead) { return DK_Cosmetics_read(argc, argv, rets); }
FN(CosmeticsReadSkins) { return DK_Cosmetics_read_skins(argc, argv, rets); }
FN(ApplySession) { return tm_call(DK_APPLY_FN("session"), argc, argv, rets); }
FN(SurfaceClear) { TM_M0(L("surface"), "clear"); RET0(); }
FN(SurfaceDraw)
{
    tm_method(L("surface"), "draw", 3, A(ARG(0), TM_CALL0(L("handles")), L("previews")), NULL);
    RET0();
}
FN(ClearGuiFn) { TM_M0(L("surface"), "clear"); RET0(); } /* SkinPreviews' clear_gui: function() surface:clear() end */

static void ResetInputs(tv env)
{
    TM_M0(L("surface"), "clear");
    TM_M0(L("pointer"), "reset");
    TM_M0(L("hotkeys"), "reset");
}

static tv Cancel(tv env, const char* why) { return TM_M(L("activation"), "cancel", S(why)); }

FN(Tick)
{
    double now = dk_tick();
    if (now - tm_num(L("started")) < 15000) RET0();
    if (!tm_truthy(L("context")))
    {
        if (!tm_truthy(L("initializing"))) LS("initializing", tm_co_new(L("initialize")));
        tv r[TM_MAXRET];
        int n;
        int ok = tm_co_resume(L("initializing"), 0, NULL, r, &n);
        if (!ok) tm_throw(r[0]);
        if (strcmp(tm_co_status(L("initializing")), "dead")) RET0();
    }
    tv context = L("context");
    tv state = L("state");
    TM_M(L("transmog"), "step", N(now), L("tick"), state);
    if (!tm_truthy(L("activation"))) LS("activation", DK_CALLT(dk_apply_table(), "new", context, L("capture"), tm_gets(L("apply_events"), "report")));
    tv activation = L("activation");
    if (!tm_truthy(tm_gets(activation, "busy"))) TM_M0(L("apply_events"), "reset");
    tv scope = X1(DK_Screen_redaction_scope, context);
    TM_M(L("last_played"), "observe", scope, N(now));
    if (!tm_eq(scope, ST("redaction_scope"))) { STS("redaction_scope", scope); STS("random_hidden", B(0)); }
    tv r[TM_MAXRET];
    XN(DK_Screen_identity, r, context);
    tv token = r[0], anchor = r[1], detail = r[2];
    if (!tm_eq(token, L("screen_token")))
    {
        TM_M0(L("ministry_override"), "reset");
        STS("sorting", B(0));
        LS("cached_handles", NIL), LS("next_handles", N(0)), LS("render_revision", N(tm_num(L("render_revision")) + 1));
        ClosePreviews(env);
        tv message = Cancel(env, "screen changed");
        if (tm_truthy(message)) STS("notice", message);
        LS("screen_token", token);
        STS("visible", B(!tm_isnil(token)));
        STS("confirm", NIL);
        LS("current", NIL), LS("next_sample", N(0));
        STS("hover", NIL);
        LS("last_slot_click", NIL);
        STS("menu", B(0)), STS("picker", B(0)), STS("editor", NIL);
        STS("drag", NIL), STS("drag_layout", NIL);
        ResetInputs(env);
        Report(env, "panel.visible", ST("visible"));
        if (tm_truthy(anchor))
            Report(env, "panel.anchor", TM_FORMAT("%.1f,%.1f %.1fx%.1f", tm_gets(anchor, "x"), tm_gets(anchor, "y"), tm_gets(anchor, "w"), tm_gets(anchor, "h")));
    }
    tv armory_token = !tm_truthy(token) ? X1(DK_Armory_identity, context) : NIL;
    if (tm_truthy(armory_token))
    {
        STS("armory_active", B(1));
        if (!tm_truthy(L("armory_ui")))
        {
            LS("armory_activation", X1(DK_ArmoryTransmog_new, context, tm_fn(ArmoryCapture, env), L("report"), L("transmog")));
            LS("armory_ui", X1(DK_ArmoryUI_new, NIL, L("pointer"), L("hotkeys"), L("report"), L("armory_activation")));
        }
        TM_CALL(L("observe_language"), N(now), tm_fn(LocalizerProvider, env));
        if (IconArtChanged()) LS("next_icons", N(0));
        if (now >= tm_num(L("next_icons")))
        {
            LS("next_icons", N(now + 30000));
            int n;
            int ok = tm_pcall(tm_fn(IconsRead, NIL), 2, A(context, NIL), r, &n);
            if (ok) LS("icons", dk_json_array(r[0]));
            else Report(env, "armory.icons_error", r[0]);
        }
        if (now < tm_num(L("next_armory_ui"))) RET0();
        int n;
        int ok = tm_pcall(tm_fn(ArmoryUiStep, env), 2, A(armory_token, N(now)), r, &n);
        if (!ok)
        {
            tm_pcall(tm_fn(ArmoryUiClear, env), 0, NULL, NULL, NULL);
            LS("cached_handles", NIL), LS("next_handles", N(0));
            Report(env, "armory.ui_error", r[0]);
            LS("next_armory_ui", N(now + 5000));
        }
        RET0();
    }
    else if (tm_truthy(ST("armory_active")))
    {
        STS("armory_active", B(0));
        TM_M0(L("armory_ui"), "clear");
        LS("next_armory_ui", N(0));
        Report(env, "armory.visible", B(0));
        LS("cached_handles", NIL), LS("next_handles", N(0));
    }
    if (!tm_truthy(ST("visible"))) { TM_M0(L("ministry_override"), "reset"); RET0(); }
    if (tm_truthy(TM_CALL(L("observe_language"), N(now), tm_fn(LocalizerProvider, env))))
    {
        LS("cached_handles", NIL), LS("next_handles", N(0)), LS("render_revision", N(tm_num(L("render_revision")) + 1));
        /* Refresh only open native catalogs; saved IDs and preset names stay untouched. */
        if (IS(ST("editor"), "cosmetic"))
        {
            int n;
            if (tm_pcall(tm_fn(CosmeticsRead, NIL), 4, A(context, NIL, ST("cosmetic_kind"), L("icons")), r, &n)) STS("cosmetic_choices", r[0]);
        }
        else if (IS(ST("editor"), "skins"))
        {
            /* the original called Cosmetics.skins, which Cosmetics does not define: its pcall always failed, so the
             * open skin catalog was kept */
        }
    }
    tv cover = X1(DK_Screen_redaction_box, context, anchor, detail);
    double vw, vh;
    tm_gui_resolution(&vw, &vh);
    tv layout_key = CAT(dk_json_encode(tm_truthy(anchor) ? anchor : dk_json_null()), S(":"), N(vw), S(":"), N(vh));
    if (!tm_eq(L("anchor_key"), layout_key))
    {
        ClosePreviews(env);
        LS("anchor_key", layout_key);
        TM_M0(L("pointer"), "reset");
        LS("last_slot_click", NIL);
        STS("drag", NIL), STS("drag_layout", NIL);
        tv hotkeys = L("hotkeys");
        tm_sets(hotkeys, "armed", NIL), tm_sets(hotkeys, "back_armed", NIL), tm_sets(hotkeys, "direction", NIL);
    }
    tv pointer = L("pointer"), hotkeys = L("hotkeys"), surface = L("surface"), store = L("store");
    tv input = TM_M0(pointer, "sample");
    tv pad = TM_CALL0(tm_gets(hotkeys, "sample"));
    tv pad_source = tm_truthy(pad) ? tm_gets(pad, "source") : NIL;
    if (!tm_truthy(pad_source)) pad_source = S("unavailable");
    if (!tm_eq(ST("pad_source"), pad_source)) { STS("pad_source", pad_source); Report(env, "controller.source", pad_source); }
    /* A cursor outside the client must not prevent controller use, but the foreground window must still belong to
     * this game. */
    if (!tm_truthy(input) && tm_truthy(pad) && !tm_truthy(ST("drag")) && tm_truthy(TM_M0(pointer, "focused")))
        input = T("x", N(-1), "y", N(-1), "down", B(0));
    if (!tm_truthy(X1(DK_Panel_fits, NIL, anchor, N(SlotCount(env)), ST("collapsed"), tm_gets(Settings(env), "panel_layout"))))
    {
        TM_M0(L("ministry_override"), "reset");
        ClosePreviews(env);
        if (!tm_truthy(ST("layout_wait"))) Report(env, "panel.layout_wait", B(1));
        STS("layout_wait", B(1)), STS("confirm", NIL);
        LS("last_slot_click", NIL);
        tv message = Cancel(env, "loadout panel transitioning");
        if (tm_truthy(message)) STS("notice", message);
        STS("drag", NIL), STS("drag_layout", NIL);
        ResetInputs(env);
        RET0();
    }
    if (tm_truthy(ST("layout_wait"))) { STS("layout_wait", B(0)); Report(env, "panel.layout_wait", B(0)); }
    if (!tm_truthy(input))
    {
        TM_M0(L("ministry_override"), "reset");
        ClosePreviews(env);
        tv message = Cancel(env, "window lost focus");
        if (tm_truthy(message)) STS("notice", message);
        STS("drag", NIL), STS("drag_layout", NIL);
        STS("confirm", NIL), STS("hover", NIL);
        LS("last_slot_click", NIL);
        ResetInputs(env);
        RET0();
    }
    tv message = TM_M(activation, "poll", N(now));
    tm_method(L("apply_events"), "completed", 3, A(message, tm_gets(activation, "busy"), N(now)), r);
    tv completed = r[0], played_id = r[1];
    message = tm_or(completed, message);
    if (tm_truthy(played_id)) TM_M(L("last_played"), "accepted", played_id, CallCapture(env));
    if (tm_truthy(message))
    {
        STS("notice", tm_truthy(ST("applying_random")) && IS(message, "Preset applied") ? S("Random loadout applied") : message);
        if (!tm_truthy(tm_gets(activation, "busy"))) STS("applying_random", B(0));
        LS("next_sample", N(0));
    }
    if (now >= tm_num(L("next_sample")))
    {
        LS("current", CallCapture(env));
        LS("next_sample", N(now + 1000));
        if (!tm_truthy(tm_gets(activation, "busy"))) TM_M(L("last_played"), "sample", L("current"));
        int n;
        int ready = tm_pcall(tm_fn(ApplySession, NIL), 1, &context, r, &n);
        STS("apply_reason", !ready ? StripPosition(r[0]) : NIL);
    }
    if (IconArtChanged()) LS("next_icons", N(0));
    if (now >= tm_num(L("next_icons")))
    {
        LS("next_icons", N(now + 30000));
        /* Optional title art must not stop the panel, selection or saving. */
        int n;
        int ok = tm_pcall(tm_fn(IconsRead, NIL), 2, A(context, NIL), r, &n);
        if (ok)
        {
            tv stats = r[1];
            LS("icons", dk_json_array(r[0]));
            STS("last_catalog_error", NIL);
            Report(env, "title_icons.renderable", N((double)tm_len(L("icons"))));
            if (tm_truthy(stats))
                TM_PAIRS(stats, k, v)
                {
                    tv key = CAT(S("title_icons."), k);
                    Report(env, tm_cstr(key), v);
                }
        }
        else
        {
            LS("icons", dk_json_array(NIL));
            tv why = tm_tostring(r[0]);
            if (!tm_eq(why, ST("last_catalog_error"))) { Report(env, "title_icons.error", why); STS("last_catalog_error", why); }
        }
    }
    if (tm_truthy(ST("confirm")) && now > tm_num(tm_gets(ST("confirm"), "until_ms"))) { STS("confirm", NIL); STS("notice", S("Confirmation expired")); }
    double ix = tm_num(tm_gets(input, "x")), iy = tm_num(tm_gets(input, "y"));
    int down = tm_truthy(tm_gets(input, "down"));
    STS("hover", TM_M(surface, "hover", N(ix), N(iy)));
    tv hit = TM_M(surface, "hit", N(ix), N(iy));
    tv prefs = tm_gets(Settings(env), "panel_layout");
    if (!tm_truthy(ST("drag")) && tm_isfalse(tm_gets(pointer, "previous")) && down && IS(hit, "panel:drag") && !tm_truthy(tm_gets(prefs, "locked")) &&
        !tm_truthy(tm_gets(store, "locked")) && !tm_truthy(tm_gets(activation, "busy")) && !tm_truthy(ST("collapsed")))
    {
        STS("drag", T("x", N(ix), "y", N(iy), "prefs", prefs));
        STS("confirm", NIL);
        LS("last_slot_click", NIL);
    }
    int dragging = tm_truthy(ST("drag"));
    tv clicked = NIL;
    if (dragging)
    {
        tv drag = ST("drag");
        STS("drag_layout", X1(DK_Panel_drag, NIL, anchor, N(SlotCount(env)), tm_gets(drag, "prefs"), N(ix - tm_num(tm_gets(drag, "x"))), N(iy - tm_num(tm_gets(drag, "y")))));
        TM_M0(pointer, "reset");
        TM_M0(hotkeys, "reset");
        if (!down)
        {
            tv moved = ST("drag_layout");
            STS("drag", NIL), STS("drag_layout", NIL);
            Action(env, "panel_drag", now, A_panel_drag, &moved);
            TM_M0(surface, "clear");
            STS("hover", NIL);
            Report(env, "panel.layout", dk_json_encode(tm_gets(Settings(env), "panel_layout")));
        }
    }
    else clicked = TM_M(pointer, "step", input, hit);
    STS("busy", tm_gets(activation, "busy"));
    tv pad_clicked = NIL;
    if (!dragging)
    {
        tv pc = TM_M(hotkeys, "step", pad, surface, state, N(now), tm_gets(input, "down"));
        pad_clicked = tm_truthy(pc) ? pc : NIL;
    }
    if (tm_truthy(tm_gets(hotkeys, "active"))) { STS("hover", tm_gets(hotkeys, "focus")); clicked = pad_clicked; LS("last_slot_click", NIL); }
    if (!tm_eq(ST("pad_active"), tm_gets(hotkeys, "active"))) { STS("pad_active", tm_gets(hotkeys, "active")); Report(env, "controller.active", tm_gets(hotkeys, "active")); }
    if (tm_truthy(tm_gets(hotkeys, "active")) && !tm_eq(ST("pad_focus"), tm_gets(hotkeys, "focus")))
    {
        STS("pad_focus", tm_gets(hotkeys, "focus"));
        Report(env, "controller.focus", tm_gets(hotkeys, "focus"));
    }
    if (tm_truthy(pad_clicked)) Report(env, "controller.action", pad_clicked);
    if (tm_truthy(clicked)) TM_M0(L("last_played"), "cancel_auto");
    if (tm_truthy(clicked)) LS("render_revision", N(tm_num(L("render_revision")) + 1));
    if (IS(clicked, "pad:back"))
    {
        if (tm_truthy(ST("picker"))) STS("picker", B(0));
        else if (IS(ST("editor"), "skins") && !tm_isnil(ST("skin_category"))) { STS("skin_category", NIL); STS("skin_page", N(1)); }
        else if (IS(ST("editor"), "cosmetic") || IS(ST("editor"), "skins") || IS(ST("editor"), "weaponmods")) STS("editor", S("apply"));
        else if (tm_truthy(ST("editor"))) STS("editor", NIL);
        else if (tm_truthy(ST("menu"))) STS("menu", B(0));
        else TM_M0(hotkeys, "reset");
        STS("confirm", NIL);
        clicked = NIL;
    }
    if (tm_truthy(pad_clicked) && tm_truthy(clicked) && Matches(clicked, "^select:"))
    {
        STS("selected", tm_tonumber(tm_sub1(clicked, 8)));
        STS("picker", B(0)), STS("editor", NIL);
        if (tm_truthy(SelectedIndex(env)) && !tm_truthy(ST("sorting"))) clicked = S("apply");
    }
    if (tm_truthy(tm_gets(activation, "busy"))) { clicked = NIL; LS("last_slot_click", NIL); }
    tv secret_scope = NIL;
    if (tm_truthy(ST("menu")) && !tm_truthy(ST("picker")) && !tm_truthy(ST("editor")) && !tm_truthy(ST("collapsed")) && !tm_truthy(ST("sorting")) &&
        !tm_truthy(tm_gets(hotkeys, "active")) && !tm_truthy(ST("drag")) && !tm_truthy(tm_gets(activation, "busy")) && !tm_truthy(tm_gets(store, "locked")) &&
        tm_truthy(SelectedIndex(env)))
        secret_scope = CAT(tm_tostring(L("screen_token")), S(":"), ST("selected"));
    tv override_notice = TM_M(L("ministry_override"), "step", clicked, N(now), secret_scope);
    if (tm_truthy(override_notice)) { STS("notice", override_notice); STS("confirm", NIL); LS("last_slot_click", NIL); }
    if (IS(clicked, "apply") && tm_truthy(ST("sorting"))) clicked = NIL;
    if (IS(clicked, "sort:toggle"))
    {
        STS("sorting", B(!tm_truthy(ST("sorting"))));
        STS("confirm", NIL);
        LS("last_slot_click", NIL);
        STS("notice", S(tm_truthy(ST("sorting")) ? "Use arrows to move or swap presets" : "Sorting disabled"));
    }
    TickVars t = {clicked, input, now, scope, cover, anchor};
    if (IS(clicked, "auto:last_played")) Action(env, "auto_apply", now, A_auto_apply, &t);
    if (Matches(clicked, "^reorder:") && tm_truthy(ST("sorting")) && !tm_truthy(tm_gets(store, "locked")))
    {
        tv caps[4];
        int nc = tm_matchc(clicked, "^reorder:(%a+):(%d+)$", caps);
        tv direction = nc ? caps[0] : NIL, from = nc ? tm_tonumber(caps[1]) : NIL;
        if (tm_truthy(from) && (IS(direction, "left") || IS(direction, "right")))
        {
            Reorder ro = {direction, from.n, from.n + (IS(direction, "left") ? -1 : 1)};
            Action(env, "reorder", now, A_reorder, &ro);
            LS("last_slot_click", NIL);
        }
    }
    /* A different press breaks the pair, including clicks outside the panel. */
    tv last = L("last_slot_click");
    if (tm_truthy(last) && (now - tm_num(tm_gets(last, "at")) > 450 || (down && !tm_eq(ST("hover"), CAT(S("select:"), tm_gets(last, "slot")))))) LS("last_slot_click", NIL);
    if (tm_truthy(clicked) && !Matches(clicked, "^select:")) LS("last_slot_click", NIL);
    if (tm_truthy(clicked) && tm_truthy(ST("confirm")) && !tm_eq(clicked, tm_gets(ST("confirm"), "kind"))) STS("confirm", NIL);
    if (IS(clicked, "panel:collapse") || IS(clicked, "panel:expand"))
    {
        if (IS(clicked, "panel:expand") && !tm_truthy(X1(DK_Panel_fits, NIL, anchor, N(SlotCount(env)), B(0), tm_gets(Settings(env), "panel_layout"))))
            STS("notice", S("Not enough room to expand loadouts"));
        else
        {
            STS("collapsed", B(IS(clicked, "panel:collapse")));
            STS("menu", B(0)), STS("picker", B(0)), STS("editor", NIL), STS("confirm", NIL), STS("hover", NIL);
            LS("last_slot_click", NIL);
            TM_M0(surface, "clear");
            TM_M0(pointer, "reset");
            tm_sets(hotkeys, "armed", NIL), tm_sets(hotkeys, "back_armed", NIL), tm_sets(hotkeys, "direction", NIL);
            tm_method(store, "set_panel_collapsed", 1, A(ST("collapsed")), r);
            tv saved = r[0], why = r[1];
            if (!tm_truthy(saved)) STS("notice", CAT(S("Visibility changed for this session; "), why));
            Report(env, "panel.collapsed", ST("collapsed"));
            Report(env, "panel.visibility_saved", saved);
        }
    }
    if (IS(clicked, "menu"))
    {
        STS("menu", B(!tm_truthy(ST("menu"))));
        STS("editor", NIL);
        if (!tm_truthy(ST("menu"))) STS("picker", B(0));
    }
    if (IS(clicked, "icon")) { STS("picker", B(!tm_truthy(ST("picker")))); STS("editor", NIL); STS("icon_page", N(1)); STS("icon_slot", N(1)); LS("next_icons", N(0)); }
    if (IS(clicked, "iconslot:1") || IS(clicked, "iconslot:2")) STS("icon_slot", tm_tonumber(tm_sub1(clicked, 10)));
    if (IS(clicked, "randomize"))
    {
        if (IS(ST("editor"), "random")) clicked = S("randomize:run"), t.clicked = clicked;
        else { STS("editor", S("random")); STS("picker", B(0)); }
    }
    if (IS(clicked, "applyparts")) { STS("editor", S("apply")); STS("picker", B(0)); }
    if (IS(clicked, "layout")) { STS("editor", S("layout")); STS("picker", B(0)); }
    if (IS(clicked, "panel:lock")) Action(env, "panel_lock", now, A_panel_lock, &t);
    if (Matches(clicked, "^layout:")) Action(env, "panel_layout", now, A_panel_layout, &t);
    if (IS(clicked, "weaponmods:back")) STS("editor", S("apply"));
    if (Matches(clicked, "^weaponmods:%d+$")) Action(env, "primary_mod_slot", now, A_primary_mod_slot, &t);
    if (IS(clicked, "choose:primary")) { STS("editor", S("weaponmods")); STS("picker", B(0)); }
    else if (IS(clicked, "choose:vehicle_skins"))
    {
        STS("editor", S("skins")), STS("picker", B(0)), STS("skin_category", NIL), STS("skin_page", N(1));
        int n;
        int ok = tm_pcall(tm_fn(CosmeticsReadSkins, NIL), 1, &context, r, &n);
        tv choices = r[0];
        STS("skin_catalog", ok ? choices : dk_json_array(NIL));
        STS("notice", ok ? S("Choose a vehicle, then a skin") : CAT(S("Cannot list skins: "), StripPosition(choices)));
        Report(env, "cosmetics.vehicle_skins", ok ? N((double)tm_len(choices)) : tm_tostring(choices));
    }
    else if (Matches(clicked, "^choose:"))
    {
        STS("cosmetic_kind", tm_sub1(clicked, 8)), STS("cosmetic_page", N(1)), STS("editor", S("cosmetic")), STS("picker", B(0));
        int n;
        int ok = tm_pcall(tm_fn(CosmeticsRead, NIL), 4, A(context, NIL, ST("cosmetic_kind"), L("icons")), r, &n);
        tv choices = r[0];
        STS("cosmetic_choices", ok ? choices : dk_json_array(NIL));
        STS("notice", ok ? S("Choose an item for this preset") : CAT(S("Cannot list items: "), StripPosition(choices)));
        tv key = CAT(S("cosmetics."), ST("cosmetic_kind"));
        Report(env, tm_cstr(key), ok ? N((double)tm_len(choices)) : tm_tostring(choices));
    }
    if (IS(clicked, "cosmetic:close")) STS("editor", S("apply"));
    if (IS(clicked, "cosmetic:prev")) STS("cosmetic_page", N(fmax(1, tm_numor(ST("cosmetic_page"), 1) - 1)));
    if (IS(clicked, "cosmetic:next"))
    {
        tv choices = ST("cosmetic_choices");
        double count = tm_truthy(choices) ? (double)tm_len(choices) : 0;
        STS("cosmetic_page", N(fmin(fmax(1, ceil(count / 7)), tm_numor(ST("cosmetic_page"), 1) + 1)));
    }
    if (Matches(clicked, "^cosmeticpick:")) Action(env, "cosmetic", now, A_cosmetic, &t);
    if (Matches(clicked, "^skin:category:"))
    {
        STS("skin_category", tm_tonumber(tm_sub1(clicked, 15)));
        STS("skin_page", N(1));
        STS("notice", S("Saved to this preset; equipped when applied"));
    }
    if (IS(clicked, "skin:back"))
    {
        if (!tm_isnil(ST("skin_category"))) { STS("skin_category", NIL); STS("skin_page", N(1)); }
        else STS("editor", S("apply"));
    }
    if (IS(clicked, "skin:prev")) STS("skin_page", N(fmax(1, tm_numor(ST("skin_page"), 1) - 1)));
    if (IS(clicked, "skin:next"))
    {
        tv catalog = ST("skin_catalog");
        tv choices = tm_truthy(catalog) ? catalog : tm_tab();
        if (tm_truthy(catalog))
            TM_IPAIRS(catalog, i, row)
                if (tm_eq(tm_gets(row, "category"), ST("skin_category"))) { choices = tm_gets(row, "choices"); break; }
        STS("skin_page", N(fmin(fmax(1, ceil((double)tm_len(choices) / 7)), tm_numor(ST("skin_page"), 1) + 1)));
    }
    if (Matches(clicked, "^skin:pick:")) Action(env, "skin", now, A_skin, &t);
    if (IS(clicked, "editor:close")) STS("editor", NIL);
    if (IS(clicked, "background")) Action(env, "background", now, A_background, &t);
    if (IS(clicked, "random:hide")) Action(env, "hide_randomized", now, A_hide_randomized, &t);
    if (IS(clicked, "rename")) Action(env, "rename", now, A_rename, &t);
    if (Matches(clicked, "^field:")) Action(env, "fields", now, A_fields, &t);
    if (IS(clicked, "iconprev")) STS("icon_page", N(fmax(1, tm_numor(ST("icon_page"), 1) - 1)));
    if (IS(clicked, "iconnext")) STS("icon_page", N(fmin(fmax(1, ceil((double)tm_len(L("icons")) / 60)), tm_numor(ST("icon_page"), 1) + 1)));
    if (IS(clicked, "slots:less") || IS(clicked, "slots:more")) Action(env, "slot_count", now, A_slot_count, &t);
    if (Matches(clicked, "^select:"))
    {
        tv slot = tm_tonumber(tm_sub1(clicked, 8));
        if (tm_truthy(slot) && slot.n >= 1 && slot.n <= SlotCount(env))
        {
            tv lsc = L("last_slot_click");
            int dbl = tm_truthy(lsc) && tm_eq(tm_gets(lsc, "slot"), slot) && now >= tm_num(tm_gets(lsc, "at")) && now - tm_num(tm_gets(lsc, "at")) <= 450;
            STS("selected", slot), STS("picker", B(0)), STS("editor", NIL);
            int saved = !tm_isnil(SelectedIndex(env));
            STS("notice", S(tm_truthy(ST("sorting")) ? "Use arrows to move or swap presets" : saved ? "Double-click to apply" : "Select a slot and save your equipment"));
            if (dbl && saved && !tm_truthy(ST("sorting"))) { clicked = S("apply"); t.clicked = clicked; LS("last_slot_click", NIL); }
            else LS("last_slot_click", !tm_truthy(ST("sorting")) && saved ? T("slot", slot, "at", N(now)) : NIL);
        }
    }
    if (IS(clicked, "create")) Action(env, "create", now, A_create, &t);
    if (IS(clicked, "overwrite")) Action(env, "overwrite", now, A_overwrite, &t);
    int due_ok = !tm_truthy(clicked) && !down && !tm_truthy(tm_gets(activation, "busy")) && !tm_isnil(L("current")) && !tm_truthy(ST("apply_reason")) &&
                 tm_truthy(TM_M0(L("transmog"), "ready")) && !tm_truthy(ST("menu")) && !tm_truthy(ST("editor")) && !tm_truthy(ST("sorting")) && !tm_truthy(ST("drag"));
    tv auto_preset = TM_M(L("last_played"), "due", N(now), B(due_ok));
    if (tm_truthy(auto_preset))
    {
        clicked = S("apply");
        t.clicked = clicked;
        if (tm_num(tm_gets(auto_preset, "slot")) <= SlotCount(env)) STS("selected", tm_gets(auto_preset, "slot"));
    }
    if (IS(clicked, "apply"))
    {
        tv index = SelectedIndex(env);
        tv preset = tm_truthy(auto_preset) ? auto_preset : (tm_isnil(index) ? NIL : tm_get(tm_path(store, "db", "presets", NULL), index));
        if (tm_truthy(preset))
        {
            TM_M0(L("last_played"), "clear_candidate");
            STS("confirm", NIL), STS("picker", B(0)), STS("applying_random", B(0));
            tv loadout = tm_gets(preset, "loadout");
            tv apply_fields = tm_gets(preset, "apply_fields");
            int needs_transmog = tm_truthy(tm_gets(loadout, "transmog")) && (tm_isnil(apply_fields) || tm_truthy(tm_gets(apply_fields, "armor")));
            tv ok, msg;
            if (!tm_truthy(tm_gets(activation, "busy"))) TM_M0(L("apply_events"), "reset");
            if (needs_transmog && !tm_truthy(TM_M0(L("transmog"), "attached")))
            {
                ok = B(0);
                msg = S("Cannot apply: saved armor requires a connected Transmog adapter");
            }
            else
            {
                tm_method(activation, "start", 3, A(loadout, N(now), apply_fields), r);
                ok = r[0], msg = r[1];
            }
            if (tm_truthy(ok)) { STS("random_hidden", B(0)); TM_M(L("apply_events"), "accepted", tm_gets(preset, "id"), N(now)); }
            STS("notice", msg);
            LS("next_sample", N(0));
            Report(env, "action.apply", ok);
            if (!tm_truthy(ok)) Report(env, "action.apply_reason", msg);
        }
    }
    if (IS(clicked, "randomize:run")) Action(env, "randomize", now, A_randomize, &t);
    if (IS(clicked, "delete")) Action(env, "delete", now, A_delete, &t);
    if (IS(clicked, "iconclear")) { IconArgs ia = {dk_json_null()}; Action(env, "icon", now, A_icon, &ia); }
    if (Matches(clicked, "^iconpick:"))
    {
        tv id = tm_sub1(clicked, 10);
        TM_IPAIRS(L("icons"), i, icon)
        {
            if (tm_eq(tm_gets(icon, "id"), id))
            {
                IconArgs ia = {id};
                Action(env, "icon", now, A_icon, &ia);
                break;
            }
        }
    }
    if (!tm_truthy(L("previews")) && IS(ST("editor"), "skins") && !tm_isnil(ST("skin_category")))
        LS("previews", X1(DK_SkinPreviews_new, context, NIL, L("report"), tm_fn(ClearGuiFn, env)));
    if (tm_truthy(L("previews")))
    {
        tv index = SelectedIndex(env);
        tv preset = tm_isnil(index) ? NIL : tm_get(tm_path(store, "db", "presets", NULL), index);
        tv saved = tm_truthy(preset) ? tm_gets(tm_gets(preset, "loadout"), "vehicle_skins") : (tm_truthy(L("current")) ? tm_gets(L("current"), "vehicle_skins") : L("current"));
        TM_M(L("previews"), "step", N(now), state, saved);
    }
    if (now >= tm_num(L("next_ui")))
    {
        tv settings = Settings(env);
        tv previews = L("previews");
        tv view = tm_tab();
        tm_sets(view, "presets", tm_path(store, "db", "presets", NULL));
        tm_sets(view, "selected", ST("selected"));
        tm_sets(view, "slot_count", N(SlotCount(env)));
        tm_sets(view, "render_revision", CAT(N(floor(now / 1000)), S(":"), L("render_revision")));
        tm_sets(view, "sorting", ST("sorting"));
        tm_sets(view, "auto_apply_last_played", tm_gets(settings, "auto_apply_last_played"));
        tm_sets(view, "current", tm_truthy(L("current")) ? L("current") : dk_json_null());
        tm_sets(view, "notice", ST("notice"));
        tm_sets(view, "icons", L("icons"));
        tm_sets(view, "anchor", anchor);
        tm_sets(view, "menu", ST("menu"));
        tm_sets(view, "collapsed", ST("collapsed"));
        tm_sets(view, "picker", ST("picker"));
        tm_sets(view, "icon_page", tm_or(ST("icon_page"), N(1)));
        tm_sets(view, "icon_slot", tm_or(ST("icon_slot"), N(1)));
        tm_sets(view, "hover", ST("hover"));
        tm_sets(view, "locked", tm_gets(store, "locked"));
        tm_sets(view, "busy", tm_gets(activation, "busy"));
        tm_sets(view, "editor", ST("editor"));
        tm_sets(view, "random_fields", tm_gets(settings, "random_fields"));
        tm_sets(view, "background", tm_gets(settings, "background"));
        tm_sets(view, "panel_layout", tm_or(ST("drag_layout"), tm_gets(settings, "panel_layout")));
        tm_sets(view, "hide_randomized", tm_gets(settings, "hide_randomized"));
        tm_sets(view, "redaction", tm_truthy(ST("random_hidden")) ? cover : NIL);
        tm_sets(view, "pad_focus", tm_truthy(tm_gets(hotkeys, "active")) ? tm_gets(hotkeys, "focus") : NIL);
        tm_sets(view, "lock_reason", tm_gets(store, "notice"));
        tm_sets(view, "apply_reason", ST("apply_reason"));
        tm_sets(view, "cosmetic_kind", ST("cosmetic_kind"));
        tm_sets(view, "cosmetic_page", tm_or(ST("cosmetic_page"), N(1)));
        tm_sets(view, "cosmetic_choices", ST("cosmetic_choices"));
        tm_sets(view, "skin_catalog", ST("skin_catalog"));
        tm_sets(view, "skin_category", ST("skin_category"));
        tm_sets(view, "skin_page", tm_or(ST("skin_page"), N(1)));
        tm_sets(view, "skin_preview_revision", tm_truthy(previews) ? tm_gets(previews, "revision") : N(0));
        tm_sets(view, "skin_preview_status", tm_truthy(previews) ? tm_gets(previews, "status") : previews);
        tm_sets(view, "confirm", tm_truthy(ST("confirm")) ? tm_gets(ST("confirm"), "kind") : dk_json_null());
        int n;
        int ok = tm_pcall(tm_fn(SurfaceDraw, env), 1, &view, r, &n);
        tv icon_error = tm_gets(surface, "icon_error");
        if (tm_truthy(icon_error) && !tm_eq(icon_error, ST("last_icon_error"))) { Report(env, "icon.error", icon_error); STS("last_icon_error", icon_error); }
        if (!ok)
        {
            tm_pcall(tm_fn(SurfaceClear, env), 0, NULL, NULL, NULL);
            TM_M0(pointer, "reset");
            Report(env, "ui.error", r[0]);
            LS("next_ui", N(now + 5000));
        }
    }
    RET0();
}

/* ---- the update hook ------------------------------------------------------------------------------------------------ */
FN(TickPcall) { return tm_call(L("tick"), 0, NULL, rets); }
FN(StopUi)
{
    TM_M0(L("surface"), "clear");
    if (tm_truthy(L("armory_ui"))) TM_M0(L("armory_ui"), "clear");
    RET0();
}

static int Busy(tv env, const char* key)
{
    tv a = L(key);
    return tm_truthy(a) && tm_truthy(tm_gets(a, "busy"));
}

FN(After)
{
    if (!tm_truthy(L("stopped")))
    {
        double start = tm_clock();
        int was_busy = Busy(env, "activation") || Busy(env, "armory_activation");
        int initializing_now = tm_isnil(L("context"));
        tv r[TM_MAXRET];
        int n;
        int ok = tm_pcall(tm_fn(TickPcall, env), 0, NULL, r, &n);
        double elapsed = tm_clock() - start;
        int busy = was_busy || Busy(env, "activation") || Busy(env, "armory_activation");
        const char* phase = initializing_now ? "startup" : busy ? "applying" : tm_truthy(ST("armory_active")) ? "armory" : tm_truthy(ST("visible")) ? "deployment" : "hidden";
        TM_M(L("performance"), "sample", S(phase), N(elapsed), N(dk_tick()));
        if (!ok)
        {
            LS("stopped", B(1));
            tm_pcall(L("close_previews"), 0, NULL, NULL, NULL);
            tm_pcall(tm_fn(StopUi, env), 0, NULL, NULL, NULL);
            Report(env, "runtime.error", r[0]);
        }
    }
    for (int i = 0; i < argc && i < TM_MAXRET; i++) rets[i] = argv[i];
    return argc < TM_MAXRET ? argc : TM_MAXRET;
}

FN(Update)
{
    tv previous = L("previous"), after = L("after");
    if (tm_truthy(previous))
    {
        tv r[TM_MAXRET];
        int n = tm_call(previous, argc, argv, r);
        return tm_call(after, n, r, rets);
    }
    return tm_call(after, 0, NULL, rets);
}

/* ---- start_presets -------------------------------------------------------------------------------------------------- */
typedef struct StartArgs { const dk_settings* s; } StartArgs;

static void StartPresets(void* u)
{
    const dk_settings* s = ((StartArgs*)u)->s;
    tv G = tm_G();
    if (tm_truthy(tm_gets(G, "CodexLoadouts"))) return;
    /* the loader: HellForge's session logs folder for DiverKit.log; the Bingus loader's log folder for the presets */
    if (!s->log_directory || !*s->log_directory) tm_error("Loader unavailable");
    tv cells = tm_tab();
    Cells = cells;
    tv env = tm_uvenv(cells, "");
    tv archive_result;
    {
        tv r[TM_MAXRET];
        int n;
        int archived = tm_pcall(tm_export_fn(DK_Files_rotate_log), 3, A(NIL, NIL, S(s->log_directory)), r, &n);
        archive_result = r[0];
        tv file = dk_open_log(s->log_directory);
        if (!tm_truthy(file)) tm_error("Log unavailable");
        LS("file", file);
        if (!archived) dk_log_value(file, "log.archive_error", archive_result);
        else dk_log_value(file, "log.path_encoding", archive_result);
    }
    tv file = L("file");
    LS("presets_log_directory", S(s->presets_log_directory));
    LS("pointer", X1(DK_Pointer_new, NIL, NIL, NIL));
    LS("hotkeys", X1(DK_PadHotkeys_new, NIL));
    tv state = T("visible", B(0), "selected", N(1), "menu", B(0), "picker", B(0), "notice", S("Select a slot and save your equipment"));
    LS("state", state);
    tm_sets(G, "CodexLoadouts", state);
    LS("surface", X1(DK_Panel_new, NIL));
    LS("next_armory_ui", N(0));
    LS("icons", dk_json_array(NIL));
    LS("started", N(dk_tick()));
    LS("next_sample", N(0)), LS("next_icons", N(0)), LS("next_ui", N(0));
    LS("stopped", B(0)), LS("closed", B(0));
    LS("render_revision", N(0));
    LS("next_handles", N(0));
    LS("Model", dk_model_table());
    LS("Apply", dk_apply_table());
    LS("JSON", dk_json_table());
    LS("close_previews", tm_uvfn(ClosePreviewsFn, cells, "previews"));
    dk_write_line(file, S("=== " DK_TITLE " ==="));
    dk_log_value(file, "randomize.ownership_checks", B(1));
    dk_log_value(file, "randomize.stratagem_filter", S("owned_selectable_non_service"));
    dk_log_value(file, "build", S(DK_BUILD));
    dk_log_value(file, "memory_writes", S("on_apply_only"));
    dk_log_value(file, "apply_supported", B(1));
    tv report = tm_fn_arity(tm_uvfn(ReportFn, cells, "file,log_value"), 2, 0);
    LS("report", report);
    LS("performance", X1(DK_Performance_new, report));
    LS("observe_language", X1(DK_I18n_observer, report));
    LS("transmog", X1(DK_Transmog_new, report));
    LS("apply_events", X1(DK_ApplyEvents_new, report));
    Report(env, "input.mode", S("mouse_and_pad_hotkeys"));
    Report(env, "controller.support", S("xinput_read_only"));
    Report(env, "native_code_patching", B(0));
    Report(env, "skin_preview.mode", S("native_category_paint_thumbnails"));
    /* the closures, named as the original's close over these locals */
    LS("initialize", tm_uvfn(Initialize, cells, "context,prepare,file,signatures_ok,Files,ffi,kernel,loader,report,store,Model,JSON,ministry_override,"
                                               "MinistryOverride,last_played,LastPlayed,state"));
    LS("capture", tm_uvfn(Capture, cells, "transmog,state,context,Armory,JSON,sample_state,report,Model"));
    LS("capture_for_save", tm_uvfn(CaptureForSave, cells, "state,Armory,Screen,context,capture,WeaponMods,report"));
    LS("handles", tm_uvfn(Handles, cells, "kernel,cached_handles,next_handles,context,hex,Compat,CURRENT"));
    LS("tick", tm_uvfn(Tick, cells,
                       "kernel,started,context,initializing,initialize,transmog,tick,state,activation,Apply,capture,apply_events,Screen,"
                       "last_played,screen_token,ministry_override,cached_handles,next_handles,render_revision,close_previews,current,"
                       "next_sample,last_slot_click,surface,pointer,hotkeys,report,Armory,armory_ui,armory_activation,ArmoryTransmog,"
                       "ArmoryUI,engine,observe_language,Cosmetics,next_icons,Icons,icons,JSON,next_armory_ui,anchor_key,Panel,Model,"
                       "store,action,capture_for_save,handles,selected_index,Clipboard,ffi,Randomize,SkinPreviews,previews,next_ui"));
    LS("after", tm_uvfn(After, cells, "stopped,os,activation,armory_activation,context,tick,performance,state,kernel,close_previews,surface,armory_ui,report"));
    LS("previous", tm_gets(G, "update"));
    tm_sets(G, "update", tm_uvfn(Update, cells, "previous,after"));
    STS("status", S("scheduled"));
    Report(env, "scheduled", B(1));
    (void)archive_result;
}

int dk_main_start(const dk_settings* settings)
{
    StartArgs a = {settings};
    tv err;
    if (!tm_pcallc(StartPresets, &a, &err))
    {
        tm_log("[DiverKit] startup failed: %s", tm_cstror(tm_tostring(err), "?"));
        return 0;
    }
    return 1;
}

tv dk_main_cells(void) { return Cells; }
