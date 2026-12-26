/* ArmoryUI (original lines 5447-5532): fresh saves plus a separately scoped equipment-only apply controller. */
#include "dk_ar.h"

#include <math.h>

/* env U = {self, pointer, hotkeys, report, activation} */
static void Rep(tv U, const char* key, tv value) { TM_CALL(tm_gets(U, "report"), S(key), value); }

static int Clear(tv U, int argc, const tv* argv, tv* rets)
{
    tv self = tm_gets(U, "self"), activation = tm_gets(U, "activation");
    if (tm_truthy(activation)) TM_M(activation, "cancel", S("screen changed"));
    TM_M0(tm_gets(self, "surface"), "clear");
    TM_M0(tm_gets(U, "pointer"), "reset");
    TM_M0(tm_gets(U, "hotkeys"), "reset");
    tm_sets(self, "token", NIL);
    tm_sets(self, "confirm", NIL);
    tm_sets(self, "hover", NIL);
    tm_sets(self, "opened", B(0));
    tm_sets(self, "last_slot_click", NIL);
    return 0;
}

static int Step(tv U, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), token = ARG(1), store = ARG(2), capture = ARG(3), handles = ARG(4), icons = ARG(5), nowv = ARG(6), reason = ARG(7);
    double now = tm_num(nowv);
    tv pointer = tm_gets(U, "pointer"), hotkeys = tm_gets(U, "hotkeys"), activation = tm_gets(U, "activation");
    tv surface = tm_gets(self, "surface");
    tv db = tm_gets(store, "db");
    if (!tm_eq(tm_gets(self, "token"), token))
    {
        TM_M0(self, "clear");
        tm_sets(self, "token", token);
        Rep(U, "armory.visible", B(1));
    }
    tv input = TM_M0(pointer, "sample");
    tv pad = TM_CALL0(tm_gets(hotkeys, "sample"));
    if (!tm_truthy(input) && tm_truthy(pad) && tm_truthy(TM_M0(pointer, "focused"))) input = T("x", N(-1), "y", N(-1), "down", B(0));
    if (!tm_truthy(input))
    {
        if (tm_truthy(activation)) TM_M(activation, "cancel", S("window lost focus"));
        TM_M0(surface, "clear");
        TM_M0(pointer, "reset");
        TM_M0(hotkeys, "reset");
        tm_sets(self, "confirm", NIL);
        tm_sets(self, "last_slot_click", NIL);
        return 0;
    }
    if (tm_truthy(activation))
    {
        tv message = TM_M(activation, "poll", nowv);
        if (tm_truthy(message))
        {
            tm_sets(self, "notice", message);
            if (tm_eqs(message, "Preset applied")) Rep(U, "armory.apply.preset", tm_gets(self, "applying_id"));
            tm_sets(self, "applying_id", NIL);
        }
    }
    tv busy = tm_truthy(activation) ? tm_gets(activation, "busy") : activation;
    if (tm_num(tm_gets(self, "selected")) > tm_num(AR_MODEL("slot_count", db)))
    {
        tm_sets(self, "selected", N(1));
        tm_sets(self, "confirm", NIL);
    }
    tv confirm = tm_gets(self, "confirm");
    if (tm_truthy(confirm) && now > tm_num(tm_gets(confirm, "until_ms"))) tm_sets(self, "confirm", NIL);
    tv x = tm_gets(input, "x"), y = tm_gets(input, "y"), down = tm_gets(input, "down");
    tv hit = TM_M(surface, "hit", x, y);
    tm_sets(self, "hover", hit);
    tv clicked = TM_M(pointer, "step", input, hit);
    tv pad_action = TM_M(hotkeys, "step", pad, surface,
                         T("selected", tm_gets(self, "selected"), "collapsed", B(!tm_truthy(tm_gets(self, "opened"))), "busy", busy), nowv, down);
    if (tm_truthy(tm_gets(hotkeys, "active")))
    {
        tm_sets(self, "hover", tm_gets(hotkeys, "focus"));
        clicked = pad_action;
        tm_sets(self, "last_slot_click", NIL);
    }
    tv previous = tm_gets(self, "last_slot_click");
    if (tm_truthy(previous))
    {
        double at = tm_num(tm_gets(previous, "at"));
        if (tm_truthy(busy) || tm_truthy(reason) || !tm_truthy(tm_gets(self, "opened")) || now < at || now - at > 450 ||
            (tm_truthy(down) && !tm_eq(hit, CAT(S("armory:slot:"), tm_gets(previous, "slot")))))
            tm_sets(self, "last_slot_click", NIL);
    }
    tv caps[4];
    int slotClick = tm_truthy(clicked) && tm_matchc(clicked, "^armory:slot:%d+$", caps);
    if (tm_truthy(clicked) && !slotClick) tm_sets(self, "last_slot_click", NIL);
    if (tm_eqs(clicked, "armory:open"))
    {
        tm_sets(self, "opened", B(1));
        TM_M0(surface, "clear");
        TM_M0(pointer, "reset");
    }
    else if (tm_eqs(clicked, "armory:close") || tm_eqs(clicked, "pad:back"))
    {
        if (tm_truthy(activation)) TM_M(activation, "cancel", S("panel closed"));
        tm_sets(self, "opened", B(0));
        tm_sets(self, "confirm", NIL);
        TM_M0(surface, "clear");
        TM_M0(pointer, "reset");
    }
    else if (slotClick)
    {
        tm_matchc(clicked, "(%d+)$", caps);
        tm_sets(self, "selected", tm_tonumber(caps[0]));
        tm_sets(self, "confirm", NIL);
        tv index = AR_MODEL("slot_index", db, tm_gets(self, "selected"));
        tv preset = tm_truthy(index) ? tm_get(tm_gets(db, "presets"), index) : index;
        previous = tm_gets(self, "last_slot_click");
        tm_sets(self, "last_slot_click", NIL);
        if (!tm_truthy(busy) && !tm_truthy(reason))
        {
            tm_sets(self, "notice", S(tm_truthy(preset) ? "Double-click to apply" : "Select a slot and save your equipment"));
            /* Match deployment controls: mouse double-click, or one RT confirmation on the highlighted slot with
             * read-only hotkeys. */
            if (tm_truthy(preset) && tm_truthy(activation))
            {
                if (tm_truthy(pad_action) || (tm_truthy(previous) && tm_eq(tm_gets(previous, "slot"), tm_gets(self, "selected")) &&
                                              tm_eq(tm_gets(previous, "id"), tm_gets(preset, "id"))))
                {
                    tv r[TM_MAXRET];
                    tm_method(activation, "start", 3, A(tm_gets(preset, "loadout"), nowv, tm_gets(preset, "apply_fields")), r);
                    tm_sets(self, "notice", r[1]);
                    Rep(U, "armory.action.apply", r[0]);
                    if (tm_truthy(r[0])) tm_sets(self, "applying_id", tm_gets(preset, "id"));
                }
                else tm_sets(self, "last_slot_click", T("slot", tm_gets(self, "selected"), "id", tm_gets(preset, "id"), "at", nowv));
            }
        }
    }
    else if (tm_eqs(clicked, "armory:save") && !tm_truthy(busy) && !tm_truthy(tm_gets(store, "locked")) && !tm_truthy(reason))
    {
        tv index = AR_MODEL("slot_index", db, tm_gets(self, "selected"));
        tv preset = tm_truthy(index) ? tm_get(tm_gets(db, "presets"), index) : index;
        confirm = tm_gets(self, "confirm");
        if (tm_truthy(preset) && (!tm_truthy(confirm) || !tm_eq(tm_gets(confirm, "id"), tm_gets(preset, "id"))))
        {
            tm_sets(self, "confirm", T("id", tm_gets(preset, "id"), "until_ms", N(now + 4000)));
            tm_sets(self, "notice", S("Select Confirm again within 4 seconds"));
        }
        else
        {
            tv before = tm_gets(self, "token");
            tv r[TM_MAXRET];
            int n;
            int ok = tm_pcall(capture, 0, NULL, r, &n);
            tv snapshot = r[0], why = ok ? r[1] : NIL;
            /* Capture checks native identity again. Never reuse cached UI data. */
            if (!ok || !tm_truthy(snapshot))
            {
                tv notice = ok && tm_truthy(why) ? why : S("Current equipment unavailable; check DiverKit.log");
                tm_sets(self, "notice", tm_or(notice, S("Current equipment unavailable; check DiverKit.log")));
                Rep(U, "armory.save", B(0));
                if (!ok) Rep(U, "armory.capture_error", snapshot);
            }
            else if (tm_eq(tm_gets(self, "token"), before))
            {
                tm_method(store, "save_armory", 3, A(snapshot, index, tm_gets(self, "selected")), r);
                tm_sets(self, "notice", r[1]);
                Rep(U, "armory.save", r[0]);
                if (tm_truthy(r[0]))
                {
                    Rep(U, "armory.saved_slot", tm_gets(self, "selected"));
                    Rep(U, "armory.saved_fields", S("equipment_and_appearance"));
                }
            }
            tm_sets(self, "confirm", NIL);
        }
    }
    tv locked = tm_gets(store, "locked");
    if (!tm_truthy(locked)) locked = B(!tm_isnil(reason));
    if (!tm_truthy(locked)) locked = tm_truthy(activation) ? tm_gets(activation, "busy") : activation;
    tv view = T("armory", B(1), "armory_open", tm_gets(self, "opened"), "presets", tm_gets(db, "presets"), "selected", tm_gets(self, "selected"),
                "slot_count", AR_MODEL("slot_count", db), "icons", icons, "notice", tm_or(reason, tm_gets(self, "notice")), "hover",
                tm_gets(self, "hover"), "locked", locked, "lock_reason", tm_or(reason, tm_gets(store, "notice")), "confirm",
                B(!tm_isnil(tm_gets(self, "confirm"))), "background", tm_gets(AR_MODEL("settings", db), "background"), "pad_focus",
                tm_truthy(tm_gets(hotkeys, "active")) ? tm_or(tm_gets(hotkeys, "focus"), NIL) : NIL, "anchor",
                T("x", N(0), "y", N(0), "w", N(420), "h", N(42)), "render_revision", N(floor(now / 1000)));
    TM_M(surface, "draw", view, TM_CALL0(handles));
    return 0;
}

TM_EXPORT(DK_ArmoryUI_new)
{
    tv engine = ARG(0), pointer = ARG(1), hotkeys = ARG(2), report = ARG(3), activation = ARG(4);
    tv self = T("surface", X1(DK_Panel_new, engine), "opened", B(0), "selected", N(1), "notice", S("Select a slot and save your equipment"));
    tv U = T("self", self, "pointer", pointer, "hotkeys", hotkeys, "report", report, "activation", activation);
    tm_sets(self, "clear", tm_fn_arity(tm_fn(Clear, U), 1, 0));
    tm_sets(self, "step", tm_fn_arity(tm_fn(Step, U), 8, 0));
    RET1(self);
}
