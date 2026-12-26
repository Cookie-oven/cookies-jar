/* ArmoryApply (original lines 4878-5109): Armory application is deliberately independent of MenuScreenLoadout: no
 * hidden deployment card/payload, stratagem setter, booster request, or team notification.
 *
 * pairs() order: the original iterated the constant tables {armor=0,helmet=1,cape=2}, {armor=true,...} and
 * `appearance` with pairs (LuaJIT's hash order, which differs between processes); here they go in the order the
 * original wrote them. That order decides only the order of the planned writes (and their armory.apply.step reports)
 * and which message wins when several fields fail at once. */
#include "dk_ar.h"

#include <string.h>

static const struct { const char* key; double index, offset; } kWeapons[3] = {{"primary", 1, 0x90}, {"pistol", 3, 0x94}, {"grenade", 4, 0x98}};
static const struct { const char* key; double offset; } kAppearance[8] = {{"armor", 12}, {"helmet", 4}, {"cape", 8}, {"body_type", 0},
                                                                         {"voice_pack", 20}, {"victory_pose", 24}, {"player_card", 28}, {"title", 36}};
static const char* kGear[3] = {"armor", "helmet", "cape"};

static double Number(tv value)
{
    tv n = tm_tonumber_base(tm_sub1(value, 3), 16);
    if (!tm_truthy(n)) tm_error("Invalid item ID");
    return n.n;
}

static tv NativeFn(tv native, const char* name) { return tm_gets(native, name); }

TM_EXPORT(DK_ArmoryApply_fields)
{
    tv mask = AR_MODEL("mask", ARG(0), S("apply"));
    tm_sets(mask, "stratagems", B(0));
    tm_sets(mask, "booster", B(0));
    RET1(mask);
}

/* ---- refresh_preview ---------------------------------------------------------------------------------------------- */
static tv PRead(tv watched, double at, double n)
{
    tv b = dk_read(N(at), n);
    if (!tm_truthy(b)) tm_error("Armory preview unavailable");
    if (!((double)tm_slen(b) == n)) tm_error("Incomplete Armory preview");
    tm_push(watched, T("at", N(at), "n", N(n), "b", b));
    return b;
}
static double PU32(tv watched, double at) { return tm_num(dk_u32(PRead(watched, at, 4), 0)); }

TM_EXPORT(DK_ArmoryApply_refresh_preview)
{
    tv context = ARG(0), native = ARG(1), plan = ARG(2);
    /* Native Armory tab-open/refresh route: rebuild the visible weapon/armor overview from the now-committed local
     * equipment. No tab switch, selector open, camera reset or UI-focus notification is needed. */
    tv mods = tm_gets(plan, "mods");
    int changed = tm_truthy(mods) && tm_truthy(tm_gets(mods, "rebuild"));
    static const char* visual[7] = {"primary", "pistol", "grenade", "armor", "helmet", "cape", "body_type"};
    TM_IPAIRS(tm_gets(plan, "writes"), i, w)
    {
        tv key = tm_gets(w, "key");
        for (int k = 0; k < 7; k++)
            if (tm_eqs(key, visual[k])) changed = 1;
    }
    if (!changed) RET1(S("unchanged"));
    if (!dk_ar_compat_ok(context)) tm_error("Game compatibility evidence changed");
    if (!tm_eq(X1(DK_Armory_identity, context), tm_gets(plan, "token"))) tm_error("Armory closed or player changed");
    double owner = tm_num(tm_gets(tm_gets(plan, "info"), "owner"));
    tv watched = tm_tab();
    double tab = PU32(watched, owner + 0x30);
    if (tab != 0 && tab != 1) RET1(S("other_tab"));
    if (tm_byte(PRead(watched, owner + 0x34, 1), 1) != 0 || tm_byte(PRead(watched, owner + 0x4daec, 1), 1) != 0) RET1(S("selector_open"));
    double grid = owner + 0x44698;
    if (!(PU32(watched, grid + 0x945c) == tab)) tm_error("Armory preview category changed");
    double selected = PU32(watched, grid + 0x9458);
    if (!(selected == 0xffffffff || selected < 3)) tm_error("Invalid Armory preview selection");
    double request = PU32(watched, grid + 0x9450);
    /* The overview owns an existing six-slot thumbnail request; native refresh releases it before reserving a
     * replacement. Never call on an unbuilt UI. */
    if (!(request < 6)) tm_error("Armory preview is not initialized");
    tv pool = dk_pointer(PRead(watched, dk_ar_global(context, 0x347cd80), 8), 0);
    if (!tm_truthy(pool)) tm_error("Preview pool unavailable");
    double state = PU32(watched, pool.n + 0x728 + request * 0x718);
    if (!(state >= 1 && state <= 8)) tm_error("Armory preview request is not active");
    /* A pending weapon/appearance selection must not be replaced by this refresh. */
    tv fresh = X1(DK_Armory_capture, context);
    if (!(tm_len(AR_APPLY("differences", tm_gets(plan, "target"), fresh, tm_gets(plan, "fields"))) == 0))
        tm_error("Armory equipment changed before preview refresh");
    TM_IPAIRS(watched, i, s)
    {
        if (!tm_eq(dk_read(tm_gets(s, "at"), tm_num(tm_gets(s, "n"))), tm_gets(s, "b"))) tm_error("Armory preview changed; refresh skipped");
    }
    if (!(tm_eq(X1(DK_Armory_identity, context), tm_gets(plan, "token")) && dk_ar_compat_ok(context))) tm_error("Armory preview context changed");
    TM_CALL(NativeFn(native, "armory_preview"), N(grid));
    RET1(S("requested"));
}

/* ---- preflight ---------------------------------------------------------------------------------------------------- */
static tv FRead(tv spans, double at, double n)
{
    tv b = dk_read(N(at), n);
    if (!tm_truthy(b)) tm_error("Armory data unavailable");
    if (!((double)tm_slen(b) == n)) tm_error("Incomplete Armory data");
    tm_push(spans, T("at", N(at), "n", N(n), "b", b));
    return b;
}
static double FU32(tv spans, double at) { return tm_num(dk_u32(FRead(spans, at, 4), 0)); }
static double FPtr(tv spans, double at)
{
    tv v = dk_pointer(FRead(spans, at, 8), 0);
    if (!tm_truthy(v)) tm_error("Armory pointer unavailable");
    return v.n;
}
/* plan.check: env {context, token, spans} */
static int PlanCheck(tv env, int argc, const tv* argv, tv* rets)
{
    if (!tm_eq(X1(DK_Armory_identity, tm_gets(env, "context")), tm_gets(env, "token"))) tm_error("Armory closed or player changed");
    TM_IPAIRS(tm_gets(env, "spans"), i, s)
    {
        if (!tm_eq(dk_read(tm_gets(s, "at"), tm_num(tm_gets(s, "n"))), tm_gets(s, "b"))) tm_error("Armory selection changed; retry");
    }
    return 0;
}
static void Write(tv plan, tv spans, double at, double value, const char* key, int byte)
{
    tv before = FRead(spans, at, byte ? 1 : 4);
    double have = byte ? tm_byte(before, 1) : tm_num(dk_u32(before, 0));
    if (have != value)
        tm_push(tm_gets(plan, "writes"), T("at", N(at), "before", before, "id", N(value), "key", S(key), "byte", byte ? B(1) : NIL));
}
static tv Recipe(tv value)
{
    if (!tm_truthy(value)) return S("");
    return tm_tconcat(ARR(tm_gets(value, "appearance_id"), tm_gets(value, "stats_id"), tm_gets(value, "passive_variant_id")), ":", 1, -1);
}

TM_EXPORT(DK_ArmoryApply_preflight)
{
    tv context = ARG(0), native = ARG(1), snapshot = ARG(2), current = ARG(3), fields = ARG(4), report = ARG(5);
    if (!dk_ar_compat_ok(context)) tm_error("Game compatibility evidence changed");
    tv mask = X1(DK_ArmoryApply_fields, fields);
    if (!tm_truthy(AR_MODEL("any", mask, snapshot))) tm_error("Select at least one equipment or appearance category");
    tv target = AR_MODEL("compose", snapshot, current, mask);
    tv r[TM_MAXRET];
    XN(DK_Armory_identity, r, context);
    tv token = r[0], info = r[1];
    if (!tm_truthy(token)) tm_error("Open the Armory first");
    tm_sets(info, "armory", B(1));
    tv spans = tm_tab();
    double owner = tm_num(tm_gets(info, "owner")), profile = tm_num(tm_gets(info, "profile"));
    if (tm_byte(FRead(spans, owner + 0x34, 1), 1) != 0) tm_error("Close the equipment selector first");
    tv fresh = X1(DK_Armory_capture, context);
    if (!(tm_len(AR_APPLY("differences", current, fresh)) == 0 &&
          tm_truthy(X1(DK_VehicleSkins_same, tm_gets(current, "vehicle_skins"), tm_gets(fresh, "vehicle_skins")))))
        tm_error("Armory selection changed; retry");
    tv unavailable = tm_gets(target, "unavailable_fields");
    if (tm_truthy(unavailable))
        TM_PAIRS(unavailable, key, v)
        {
            (void)v;
            if (tm_truthy(tm_get(mask, key)))
                tm_throw(CAT(S("Unsupported "), tm_get(tm_gets(dk_model_table(), "labels"), key), S("; exclude it in Preset settings")));
        }
    /* The existing Transmog bridge requires a deployment card. Preserve an already equipped recipe, but never equip
     * only the carrier of another one. */
    tv transmog_current = tm_gets(current, "transmog");
    tv current_recipe = tm_truthy(tm_gets(mask, "armor")) && tm_truthy(tm_gets(snapshot, "transmog")) ? tm_gets(snapshot, "transmog") : transmog_current;
    if (tm_truthy(tm_gets(mask, "armor")) && (tm_truthy(transmog_current) || tm_truthy(current_recipe)))
    {
        if (!(tm_eq(tm_gets(target, "armor"), tm_gets(current, "armor")) && tm_eq(Recipe(transmog_current), Recipe(current_recipe))))
            tm_error("Apply Transmog armor on the stratagem selection screen");
    }
    tv checkenv = T("context", context, "token", token, "spans", spans);
    tv plan = T("token", token, "info", info, "target", target, "current", current, "fields", mask, "writes", tm_tab(), "check",
                tm_fn(PlanCheck, checkenv));
    /* Pin the full committed/candidate blocks (including excluded fields). */
    FRead(spans, owner + 0x38, 100);
    FRead(spans, profile + 0x14c, 44);
    FRead(spans, profile + 0x40, 12);
    double inventory = 0;
    int haveInventory = 0;
    for (int w = 0; w < 3; w++)
    {
        if (!tm_truthy(tm_gets(mask, kWeapons[w].key))) continue;
        if (!haveInventory) inventory = FPtr(spans, dk_ar_global(context, 0x33269e8)), haveInventory = 1;
        double count = FU32(spans, inventory + 0x1b40 + kWeapons[w].index * 4);
        double first = FU32(spans, inventory + 0x1b24 + kWeapons[w].index * 4);
        if (!(count > 0 && count <= 1024 && first <= 8192 && first + count <= 8192)) tm_error("Weapon catalog unavailable: %s", kWeapons[w].key);
        double id = Number(tm_gets(target, kWeapons[w].key));
        int matched = 0;
        for (double i = 0; i <= count - 1; i++)
            if (FU32(spans, inventory + (first + i) * 32) == id) matched++;
        if (matched != 1) tm_error("Weapon unavailable: %s", kWeapons[w].key);
        Write(plan, spans, owner + kWeapons[w].offset, id, kWeapons[w].key, 0);
    }
    if (tm_truthy(tm_gets(mask, "armor")) || tm_truthy(tm_gets(mask, "helmet")) || tm_truthy(tm_gets(mask, "cape")))
    {
        double catalog = FPtr(spans, dk_ar_global(context, 0x33264f8));
        double array = FPtr(spans, catalog);
        double count = FU32(spans, catalog + 8);
        if (!(count > 0 && count <= 2048)) tm_error("Armor catalog unavailable");
        int found[3] = {0, 0, 0};
        for (double i = 0; i <= count - 1; i++)
        {
            double at = FPtr(spans, array + i * 8);
            double id = FU32(spans, at);
            for (int k = 0; k < 3; k++)
                if (tm_truthy(tm_gets(mask, kGear[k])) && id == Number(tm_gets(target, kGear[k])))
                {
                    if (!(!found[k] && FU32(spans, at + 40) == k)) tm_error("Wrong armor category: %s", kGear[k]);
                    found[k] = 1;
                }
        }
        for (int k = 0; k < 3; k++)
            if (tm_truthy(tm_gets(mask, kGear[k])) && !found[k]) tm_error("Equipment unavailable: %s", kGear[k]);
    }
    for (int a = 0; a < 8; a++)
    {
        const char* key = kAppearance[a].key;
        tv want = tm_gets(target, key);
        if (!(tm_truthy(tm_gets(mask, key)) && !tm_isnil(want) && !tm_eq(want, tm_gets(current, key)))) continue;
        int character = tm_truthy(X1(DK_Character_is_field, S(key)));
        if (!strcmp(key, "title") || !strcmp(key, "player_card") || character)
        {
            tv choices = character ? X1(DK_Character_choices, context, S(key)) : X1(DK_Extras_choices, context, native, S(key));
            int allowed = 0;
            TM_IPAIRS(choices, i, item)
            {
                if (tm_eq(tm_gets(item, "id"), want)) allowed = 1;
            }
            if (!allowed) tm_error("Item is not unlocked: %s", key);
        }
        if (!strcmp(key, "voice_pack"))
        {
            int random = tm_eqs(want, "random");
            /* Random preserves the current concrete voice, as deployment does; the native character commit persists
             * and applies the random flag. */
            Write(plan, spans, owner + 0x8c, random ? 1 : 0, key, 1);
            if (!random) Write(plan, spans, owner + 0x64 + kAppearance[a].offset, Number(want), key, 0);
        }
        else Write(plan, spans, owner + 0x64 + kAppearance[a].offset, Number(want), key, 0);
    }
    /* Native commit resubmits the whole appearance block, including armor. */
    if (!(tm_len(tm_gets(plan, "writes")) == 0 || !tm_truthy(tm_gets(current, "transmog"))))
        tm_error("Apply Transmog armor on the stratagem selection screen");
    tm_sets(plan, "check_ownership", AR_APPLY("ownership", context, target, current, mask, report));
    tm_sets(plan, "mods", X1(DK_WeaponMods_preflight, context, info, target, current, tm_gets(mask, "primary"), report));
    tm_sets(plan, "skins", X1(DK_VehicleSkins_preflight, context, info, target, current, tm_gets(mask, "vehicle_skins"), report));
    TM_CALL0(tm_gets(plan, "check"));
    TM_CALL0(tm_gets(plan, "check_ownership"));
    X1(DK_WeaponMods_check, context, tm_gets(plan, "mods"));
    RET1(plan);
}

/* ---- new ---------------------------------------------------------------------------------------------------------- */
/* each instance: env E = {self, context, capture, report, options} */
static void Report(tv E, const char* key, tv value) { TM_CALL(tm_gets(E, "report"), S(key), value); }

static int Cancel(tv E, int argc, const tv* argv, tv* rets)
{
    tv self = tm_gets(E, "self"), message = ARG(1);
    if (!tm_truthy(tm_gets(self, "busy"))) return 0;
    tm_sets(self, "busy", B(0));
    Report(E, "armory.apply.result", S("interrupted"));
    RET1(CAT(S("Apply verification interrupted: "), message));
}

/* start's state (the original's locals changes, plan, native, written, committed): table St */
static int StartCheck(tv St, int argc, const tv* argv, tv* rets)
{
    tv context = tm_gets(St, "context"), plan = tm_gets(St, "plan");
    if (!dk_ar_compat_ok(context)) tm_error("Game compatibility evidence changed");
    if (!tm_eq(X1(DK_Armory_identity, context), tm_gets(plan, "token"))) tm_error("Armory closed or player changed");
    TM_CALL0(tm_gets(plan, "check_ownership"));
    return 0;
}
static void Bump(tv St) { tm_sets(St, "changes", N(tm_num(tm_gets(St, "changes")) + 1)); }
static int StepFn(tv St, int argc, const tv* argv, tv* rets)
{
    Bump(St);
    TM_CALL(tm_gets(St, "report"), S("armory.apply.step"), ARG(0));
    return 0;
}

static int StartBody(tv St, int argc, const tv* argv, tv* rets)
{
    tv context = tm_gets(St, "context"), report = tm_gets(St, "report");
    tv current = tm_assert(TM_CALL0(tm_gets(St, "capture")), S("Current equipment unavailable"));
    tv native = AR_APPLY("bind", context);
    tm_sets(St, "native", native);
    tv plan = X1(DK_ArmoryApply_preflight, context, native, tm_gets(St, "snapshot"), current, tm_gets(St, "fields"), report);
    tm_sets(St, "plan", plan);
    TM_CALL(report, S("armory.apply.fields"), dk_json_encode(tm_gets(plan, "fields")));
    tv check = tm_fn(StartCheck, St);
    TM_CALL0(tm_gets(plan, "check"));
    TM_CALL0(check);
    X1(DK_WeaponMods_apply, context, native, tm_gets(plan, "mods"), check, tm_fn(StepFn, St));
    TM_CALL0(tm_gets(plan, "check"));
    tv written = tm_gets(St, "written");
    TM_IPAIRS(tm_gets(plan, "writes"), i, write)
    {
        TM_CALL0(check);
        Bump(St);
        TM_CALL(report, S("armory.apply.step"), tm_gets(write, "key"));
        if (tm_truthy(tm_gets(write, "byte"))) TM_CALL(tm_gets(native, "write_byte"), tm_gets(write, "at"), tm_gets(write, "before"), tm_gets(write, "id"));
        else TM_CALL(tm_gets(native, "write_gear"), tm_gets(write, "at"), tm_gets(write, "before"), tm_gets(write, "id"));
        tm_push(written, write);
    }
    if (tm_len(written) > 0)
    {
        TM_CALL0(check);
        tm_sets(St, "committed", B(1));
        /* Same candidate -> committed/profile path as native Armory selection. false defers disk serialization to the
         * normal Armory close/save. */
        TM_CALL(tm_gets(native, "armory_commit"), tm_gets(tm_gets(plan, "info"), "owner"), B(0));
    }
    tv skins = tm_gets(plan, "skins");
    if (tm_truthy(skins) && tm_truthy(tm_gets(skins, "changed")))
    {
        TM_CALL0(check);
        TM_CALL0(tm_gets(skins, "check"));
        Bump(St);
        TM_CALL(report, S("armory.apply.step"), S("vehicle_skins"));
        X1(DK_VehicleSkins_apply, context, native, tm_gets(plan, "target"), tm_gets(plan, "info"), tm_gets(plan, "current"));
    }
    tv self = tm_gets(St, "self");
    tv now = tm_gets(St, "now");
    tm_sets(self, "plan", plan);
    tm_sets(self, "native", native);
    tm_sets(self, "busy", B(1));
    tm_sets(self, "next_poll", now);
    tm_sets(self, "deadline", N(tm_num(now) + 6000));
    tm_sets(self, "matches", N(0));
    tm_sets(self, "started", now);
    tm_sets(self, "poll_count", N(0));
    return 0;
}

static int Start(tv E, int argc, const tv* argv, tv* rets)
{
    tv self = tm_gets(E, "self"), context = tm_gets(E, "context");
    if (tm_truthy(tm_gets(self, "busy"))) RET2(B(0), S("A preset is already being applied"));
    tv St = T("self", self, "context", context, "capture", tm_gets(E, "capture"), "report", tm_gets(E, "report"), "snapshot", ARG(1), "now",
              ARG(2), "fields", ARG(3), "changes", N(0), "written", tm_tab(), "committed", B(0));
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(tm_fn(StartBody, St), 0, NULL, r, &n);
    tv why = r[0];
    double changes = tm_num(tm_gets(St, "changes"));
    Report(E, "armory.apply.operations", N(changes));
    if (!ok)
    {
        /* Undo only our uncommitted candidate writes, with the original controller still live and each byte still
         * equal to what we wrote. */
        tv plan = tm_gets(St, "plan"), native = tm_gets(St, "native");
        if (tm_truthy(plan) && tm_truthy(native) && !tm_truthy(tm_gets(St, "committed")) &&
            tm_eq(X1(DK_Armory_identity, context), tm_gets(plan, "token")))
        {
            tv written = tm_gets(St, "written");
            for (double i = (double)tm_len(written); i >= 1; i--)
            {
                tv w = tm_geti(written, i);
                int byte = tm_truthy(tm_gets(w, "byte"));
                tv cur = dk_read(tm_gets(w, "at"), byte ? 1 : 4);
                if (tm_truthy(cur) && (byte ? tm_byte(cur, 1) : tm_num(dk_u32(cur, 0))) == tm_num(tm_gets(w, "id")))
                {
                    tv before = tm_gets(w, "before");
                    tv old = byte ? N(tm_byte(before, 1)) : dk_u32(before, 0);
                    tv rr[TM_MAXRET];
                    int nn;
                    if (!tm_pcall(tm_gets(native, byte ? "write_byte" : "write_gear"), 3, A(tm_gets(w, "at"), cur, old), rr, &nn))
                        Report(E, "armory.apply.restore_error", rr[0]);
                }
            }
        }
        Report(E, "armory.apply.error", why);
        Report(E, "armory.apply.result", S(changes > 0 ? "partial" : "rejected"));
        RET2(B(0), CAT(S(changes > 0 ? "Apply incomplete: " : "Cannot apply: "), dk_ar_reason(why)));
    }
    RET2(B(1), S("Applying preset..."));
}

static int PollBody(tv E, int argc, const tv* argv, tv* rets)
{
    tv context = tm_gets(E, "context"), plan = tm_gets(tm_gets(E, "self"), "plan");
    tv current = tm_assert(TM_CALL0(tm_gets(E, "capture")), S("Current equipment unavailable"));
    tv target = tm_gets(plan, "target");
    tv result = AR_APPLY("differences", target, current, tm_gets(plan, "fields"));
    if (!tm_truthy(X1(DK_WeaponMods_confirm_armory, context, tm_gets(plan, "mods")))) tm_push(result, S("primary weapon modifications"));
    if (tm_truthy(tm_gets(plan, "skins")))
    {
        if (!tm_truthy(X1(DK_VehicleSkins_same, tm_gets(target, "vehicle_skins"), tm_gets(current, "vehicle_skins")))) tm_push(result, S("vehicle skins"));
        TM_IPAIRS(X1(DK_VehicleSkins_confirm, context, target), i, key) tm_push(result, key);
    }
    RET1(result);
}

static int Poll(tv E, int argc, const tv* argv, tv* rets)
{
    tv self = tm_gets(E, "self"), context = tm_gets(E, "context");
    double now = tm_num(ARG(1));
    if (!tm_truthy(tm_gets(self, "busy")) || now < tm_num(tm_gets(self, "next_poll"))) return 0;
    tm_sets(self, "next_poll", N(now + 250));
    tv plan = tm_gets(self, "plan");
    tm_sets(self, "poll_count", N(tm_num(tm_gets(self, "poll_count")) + 1));
    if (!tm_eq(X1(DK_Armory_identity, context), tm_gets(plan, "token"))) return tm_method(self, "cancel", 1, A(S("screen or player changed")), rets);
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(tm_fn(PollBody, E), 0, NULL, r, &n);
    tv diff = r[0];
    if (ok && tm_len(diff) == 0) tm_sets(self, "matches", N(tm_num(tm_gets(self, "matches")) + 1));
    else tm_sets(self, "matches", N(0));
    if (tm_num(tm_gets(self, "matches")) >= 2)
    {
        tm_sets(self, "busy", B(0));
        Report(E, "armory.apply.result", S("verified"));
        Report(E, "armory.apply.elapsed_ms", N(now - tm_num(tm_gets(self, "started"))));
        Report(E, "armory.apply.poll_count", tm_gets(self, "poll_count"));
        /* Visual refresh cannot undo or misreport a confirmed equipment change. Do this once, after readback, rather
         * than rebuilding models every tick. */
        int refreshed = 1;
        tv status = S("deferred");
        tv options = tm_gets(E, "options");
        if (!(tm_truthy(options) && tm_truthy(tm_gets(options, "defer_preview"))))
        {
            tv rr[TM_MAXRET];
            int nn;
            refreshed = tm_pcall(tm_export_fn(DK_ArmoryApply_refresh_preview), 3, A(context, tm_gets(self, "native"), plan), rr, &nn);
            status = rr[0];
        }
        Report(E, refreshed ? "armory.preview.result" : "armory.preview.error", status);
        RET1(S("Preset applied"));
    }
    if (now >= tm_num(tm_gets(self, "deadline")))
    {
        tm_sets(self, "busy", B(0));
        Report(E, "armory.apply.result", S("not_verified"));
        Report(E, "armory.apply.elapsed_ms", N(now - tm_num(tm_gets(self, "started"))));
        Report(E, "armory.apply.poll_count", tm_gets(self, "poll_count"));
        Report(E, "armory.apply.mismatch", ok ? tm_tconcat(diff, ", ", 1, -1) : diff);
        RET1(S("Apply not confirmed"));
    }
    return 0;
}

TM_EXPORT(DK_ArmoryApply_new)
{
    tv self = T("busy", B(0));
    tv report = tm_truthy(ARG(2)) ? ARG(2) : tm_noop_fn();
    tv E = T("self", self, "context", ARG(0), "capture", ARG(1), "report", report, "options", ARG(3));
    tm_sets(self, "cancel", tm_fn_arity(tm_fn(Cancel, E), 2, 0));
    tm_sets(self, "start", tm_fn_arity(tm_fn(Start, E), 4, 0));
    tm_sets(self, "poll", tm_fn_arity(tm_fn(Poll, E), 2, 0));
    RET1(self);
}
