/* Pointer (original lines 3714-3774): the mouse over the game's client area, and PadHotkeys (5533-5675): optional
 * XInput state reads only (no native input interception or synthetic input). The original read the cursor and the
 * foreground window through user32 and the button through Stingray's Mouse; here Windows gives both (the left
 * button honouring swapped buttons, as Stingray's logical left). Linux tests use dk_test_pointer/dk_test_xinput. */
#include "dk_sup.h"

#include <math.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int (*dk_test_pointer)(int* api_ok, int* x, int* y, int* w, int* h, int* down);
int (*dk_test_xinput)(int index, int* buttons, int* lt, int* rt, int* rx, int* ry);

/* ---- Pointer ------------------------------------------------------------------------------------------------------ */
static int PtrReset(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0);
    tm_sets(self, "previous", NIL);
    tm_sets(self, "armed", NIL);
    return 0;
}

/* GetForegroundWindow, owned by this process: the window (a number) or 0 */
static double Foreground(void)
{
    if (dk_test_pointer)
    {
        int ok, x, y, w, h, d;
        return dk_test_pointer(&ok, &x, &y, &w, &h, &d) ? 1 : 0;
    }
#ifdef _WIN32
    HWND window = GetForegroundWindow();
    if (window == NULL) return 0;
    DWORD pid = 0;
    if (GetWindowThreadProcessId(window, &pid) == 0 || pid != GetCurrentProcessId()) return 0;
    return (double)(uintptr_t)window;
#else
    return 0;
#endif
}

static int PtrFocused(tv env, int argc, const tv* argv, tv* rets)
{
    double w = Foreground();
    RET1(w ? N(w) : NIL);
}

static int PtrSample(tv env, int argc, const tv* argv, tv* rets)
{
    double window = Foreground();
    if (!window) RET1(NIL);
    int x, y, w, h, down;
    if (dk_test_pointer)
    {
        int ok;
        dk_test_pointer(&ok, &x, &y, &w, &h, &down);
        if (!ok) RET1(NIL);
    }
    else
    {
#ifdef _WIN32
        POINT point;
        RECT rect;
        HWND hw = (HWND)(uintptr_t)window;
        if (GetCursorPos(&point) == 0 || ScreenToClient(hw, &point) == 0 || GetClientRect(hw, &rect) == 0) RET1(NIL);
        w = rect.right - rect.left, h = rect.bottom - rect.top, x = point.x, y = point.y;
        int vk = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
        down = (GetAsyncKeyState(vk) & 0x8000) != 0;
#else
        RET1(NIL);
#endif
    }
    if (w <= 0 || h <= 0 || x < 0 || y < 0 || x >= w || y >= h) RET1(NIL);
    double rw = 0, rh = 0;
    tm_gui_resolution(&rw, &rh);
    RET1(T("x", N(x * rw / w), "y", N((h - y) * rh / h), "down", B(down)));
}

static int PtrStep(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), sample = ARG(1), hit = ARG(2);
    if (!tm_truthy(sample)) { tm_method(self, "reset", 0, NULL, NULL); RET1(NIL); }
    tv clicked = NIL;
    tv previous = tm_gets(self, "previous");
    int down = tm_truthy(tm_gets(sample, "down"));
    /* A held button on entry/focus regain is never a new press. */
    if (!tm_isnil(previous))
    {
        if (down && !tm_truthy(previous)) tm_sets(self, "armed", hit);
        if (!down && tm_truthy(previous))
        {
            if (tm_truthy(hit) && tm_eq(hit, tm_gets(self, "armed"))) clicked = hit;
            tm_sets(self, "armed", NIL);
        }
    }
    tm_sets(self, "previous", tm_gets(sample, "down"));
    RET1(clicked);
}

TM_EXPORT(DK_Pointer_new)
{
    tv self = tm_tab();
    tm_sets(self, "reset", tm_fn_arity(tm_fn(PtrReset, NIL), 1, 0));
    tm_sets(self, "focused", tm_fn_arity(tm_fn(PtrFocused, NIL), 1, 0));
    tm_sets(self, "sample", tm_fn_arity(tm_fn(PtrSample, NIL), 1, 0));
    tm_sets(self, "step", tm_fn_arity(tm_fn(PtrStep, NIL), 3, 0));
    RET1(self);
}

/* ---- PadHotkeys --------------------------------------------------------------------------------------------------- */
#ifdef _WIN32
typedef struct { DWORD packet; WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } DkPadState;
typedef DWORD(WINAPI* XGet)(DWORD, DkPadState*);
static XGet xget;
static int xtried;
#endif

/* XInputGetState(index): 1 with the fields, 0 when the call failed or returned non-zero */
static int PadRead(int index, int* buttons, int* lt, int* rt, int* rx, int* ry)
{
    if (dk_test_xinput) return dk_test_xinput(index, buttons, lt, rt, rx, ry) == 0;
#ifdef _WIN32
    if (!xget) return 0;
    DkPadState s;
    memset(&s, 0, sizeof s);
    if (xget((DWORD)index, &s) != 0) return 0;
    *buttons = s.buttons, *lt = s.lt, *rt = s.rt, *rx = s.rx, *ry = s.ry;
    return 1;
#else
    return 0;
#endif
}

static int PadAvailable(void)
{
    if (dk_test_xinput)
    {
        int b, l, r, x, y;
        return dk_test_xinput(-1, &b, &l, &r, &x, &y) != -1;
    }
#ifdef _WIN32
    if (!xtried)
    {
        xtried = 1;
        static const char* names[] = {"xinput1_4", "xinput1_3", "xinput9_1_0"};
        for (int i = 0; i < 3 && !xget; i++)
        {
            HMODULE lib = LoadLibraryA(names[i]);
            if (lib) xget = (XGet)(void*)GetProcAddress(lib, "XInputGetState");
        }
    }
    return xget != NULL;
#else
    return 0;
#endif
}

static double Axis(int n) { return (double)n / (n < 0 ? 32768 : 32767); }

static tv PadValue(int index)
{
    int buttons, lt, rt, rx, ry;
    if (!PadRead(index, &buttons, &lt, &rt, &rx, &ry)) return NIL;
    return T("source", CAT(S("XInput"), N(index)), "toggle", B(((buttons / 64) % 2) == 1), "confirm", N(rt / 255.0), "cancel", N(lt / 255.0),
             "x", N(Axis(rx)), "y", N(Axis(ry)));
}

static int PadReaderFn(tv env, int argc, const tv* argv, tv* rets)
{
    tv previous = tm_gets(env, "previous");
    if (tm_truthy(previous))
    {
        tv value = PadValue((int)tm_num(previous));
        if (tm_truthy(value)) RET1(value);
        tm_sets(env, "previous", NIL);
        /* A disconnect produces a neutral reset before another device takes over. */
        RET1(NIL);
    }
    for (int index = 0; index <= 3; index++)
    {
        tv value = PadValue(index);
        if (tm_truthy(value)) { tm_sets(env, "previous", N(index)); RET1(value); }
    }
    return 0;
}
static int PadNone(tv env, int argc, const tv* argv, tv* rets) { RET1(NIL); }

TM_EXPORT(DK_PadHotkeys_reader)
{
    if (!PadAvailable()) RET1(tm_fn(PadNone, NIL));
    RET1(tm_fn(PadReaderFn, tm_tab()));
}

static tv Find(tv hits, tv key)
{
    TM_IPAIRS(hits, i, h) if (tm_eq(tm_gets(h, "key"), key)) return h;
    return NIL;
}

static double F(tv t, const char* k) { return tm_num(tm_gets(t, k)); }

TM_EXPORT(DK_PadHotkeys_controls)
{
    tv surface = ARG(0), view = ARG(1);
    tv hits = tm_tab();
    tv list = tm_gets(surface, "hits");
    if (!tm_truthy(list)) list = tm_tab();
    int picker = tm_truthy(tm_gets(view, "picker")), menu = tm_truthy(tm_gets(view, "menu")), sorting = tm_truthy(tm_gets(view, "sorting"));
    tv editor = tm_gets(view, "editor");
    int has_editor = tm_truthy(editor);
    TM_IPAIRS(list, i, h)
    {
        tv g = tm_gets(h, "group");
        tv group = tm_truthy(g) ? g : S("main");
        tv key = tm_gets(h, "key");
        int allowed = tm_eqs(key, "panel:collapse") || tm_eqs(key, "panel:expand") || (picker && tm_eqs(group, "picker")) ||
                      (sorting && !picker && !has_editor && tm_eqs(group, "main")) ||
                      (!picker && has_editor &&
                       (tm_eqs(group, tm_eqs(editor, "cosmetic") ? "cosmetic" : "options") || (tm_eqs(editor, "random") && tm_eqs(key, "randomize")))) ||
                      (!picker && !has_editor && menu && (tm_eqs(group, "menu") || tm_eqs(key, "menu"))) ||
                      (!picker && !has_editor && !menu && tm_eqs(group, "main"));
        if (allowed && tm_eq(TM_M(surface, "hit", N(F(h, "x") + F(h, "w") / 2), N(F(h, "y") + F(h, "h") / 2)), key)) tm_push(hits, h);
    }
    RET1(hits);
}

TM_EXPORT(DK_PadHotkeys_neighbor)
{
    tv hits = ARG(0), key = ARG(1), direction = ARG(2);
    tv origin = Find(hits, key);
    if (!tm_truthy(origin)) return 0;
    tv best = NIL;
    double score = 0;
    int have = 0;
    int horizontal = tm_eqs(direction, "left") || tm_eqs(direction, "right");
    TM_IPAIRS(hits, i, h)
    {
        if (tm_eq(h, origin)) continue;
        double dx = F(h, "x") + F(h, "w") / 2 - F(origin, "x") - F(origin, "w") / 2;
        double dy = F(h, "y") + F(h, "h") / 2 - F(origin, "y") - F(origin, "h") / 2;
        double along = tm_eqs(direction, "right") ? dx : tm_eqs(direction, "left") ? -dx : tm_eqs(direction, "up") ? dy : -dy;
        double across = horizontal ? fabs(dy) : fabs(dx);
        int aligned = across < (horizontal ? (F(origin, "h") + F(h, "h")) / 2 : (F(origin, "w") + F(h, "w")) / 2);
        if (along > 1)
        {
            double value = along + across * 2 + (aligned ? 0 : 100000);
            if (!have || value < score) best = tm_gets(h, "key"), score = value, have = 1;
        }
    }
    RET1(best);
}

static int PadReset(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0);
    tm_sets(self, "active", B(0));
    tm_sets(self, "focus", NIL);
    tm_sets(self, "source", NIL);
    tm_sets(self, "ready", B(0));
    tm_sets(self, "scope", NIL);
    tm_sets(self, "previous_toggle", B(0));
    tm_sets(self, "confirm", B(0));
    tm_sets(self, "cancel", B(0));
    tm_sets(self, "armed", NIL);
    tm_sets(self, "back_armed", NIL);
    tm_sets(self, "direction", NIL);
    return 0;
}

static tv Or(tv a, tv b) { return tm_truthy(a) ? a : b; }

static int PadStep(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), sample = ARG(1), surface = ARG(2), view = ARG(3);
    double now = tm_num(ARG(4));
    tv mouse_down = ARG(5);
    if (!tm_truthy(sample)) { tm_method(self, "reset", 0, NULL, NULL); return 0; }
    if (!tm_eq(tm_gets(self, "source"), tm_gets(sample, "source")))
    {
        tm_method(self, "reset", 0, NULL, NULL);
        tm_sets(self, "source", tm_gets(sample, "source"));
    }
    double x = tm_num(Or(tm_gets(sample, "x"), N(0))), y = tm_num(Or(tm_gets(sample, "y"), N(0)));
    double rt = tm_num(Or(tm_gets(sample, "confirm"), N(0))), lt = tm_num(Or(tm_gets(sample, "cancel"), N(0)));
    double magnitude = fmax(fabs(x), fabs(y));
    tv toggle = tm_gets(sample, "toggle");
    if (tm_truthy(mouse_down)) { tm_method(self, "reset", 0, NULL, NULL); return 0; }
    if (!tm_truthy(tm_gets(self, "ready")))
    {
        tm_sets(self, "ready", B(!tm_truthy(toggle) && rt <= 0.2 && lt <= 0.2 && magnitude < 0.3));
        tm_sets(self, "previous_toggle", B(tm_istrue(toggle)));
        return 0;
    }
    int old_confirm = tm_truthy(tm_gets(self, "confirm")), old_cancel = tm_truthy(tm_gets(self, "cancel"));
    int confirm = rt >= 0.6 || (old_confirm && rt > 0.2);
    int cancel = lt >= 0.6 || (old_cancel && lt > 0.2);
    tm_sets(self, "confirm", B(confirm));
    tm_sets(self, "cancel", B(cancel));
    int toggled = tm_truthy(toggle) && !tm_truthy(tm_gets(self, "previous_toggle"));
    tm_sets(self, "previous_toggle", B(tm_istrue(toggle)));
    if (toggled)
    {
        tm_sets(self, "active", B(!tm_truthy(tm_gets(self, "active"))));
        tm_sets(self, "armed", NIL), tm_sets(self, "back_armed", NIL), tm_sets(self, "direction", NIL);
        /* Require trigger release after entering/leaving, including a held trigger on the same frame as L3. A does
         * not participate at all. */
        tm_sets(self, "confirm", B(1)), tm_sets(self, "cancel", B(1));
        if (!tm_truthy(tm_gets(self, "active"))) tm_sets(self, "ready", B(0));
        return 0;
    }
    if (!tm_truthy(tm_gets(self, "active"))) return 0;
    tv scope;
    if (tm_truthy(tm_gets(view, "collapsed"))) scope = S("collapsed");
    else if (tm_truthy(tm_gets(view, "picker"))) scope = CAT(S("picker:"), Or(tm_gets(view, "icon_page"), N(1)));
    else if (tm_truthy(tm_gets(view, "editor")))
        scope = CAT(S("editor:"), tm_gets(view, "editor"), S(":"), Or(tm_gets(view, "cosmetic_page"), N(1)), S(":"),
                    Or(tm_gets(view, "skin_category"), S("categories")), S(":"), Or(tm_gets(view, "skin_page"), N(1)));
    else if (tm_truthy(tm_gets(view, "menu"))) scope = S("menu");
    else scope = S("main");
    int changed = !tm_eq(tm_gets(self, "scope"), scope);
    if (changed)
    {
        tm_sets(self, "scope", scope), tm_sets(self, "focus", NIL), tm_sets(self, "armed", NIL), tm_sets(self, "back_armed", NIL);
        tm_sets(self, "direction", NIL);
    }
    if (tm_truthy(tm_gets(view, "busy")))
    {
        tm_sets(self, "armed", NIL), tm_sets(self, "back_armed", NIL), tm_sets(self, "direction", NIL);
        return 0;
    }
    tv hits = X1(DK_PadHotkeys_controls, surface, view);
    if (tm_len(hits) == 0) { tm_sets(self, "armed", NIL), tm_sets(self, "back_armed", NIL); return 0; }
    tv focus = tm_gets(self, "focus");
    if (!tm_truthy(Find(hits, focus)))
    {
        tv counterpart = tm_eqs(focus, "slots:more") ? S("slots:less") : tm_eqs(focus, "slots:less") ? S("slots:more") : B(0);
        tv sel = CAT(S("select:"), Or(tm_gets(view, "selected"), N(1)));
        tv first = tm_geti(hits, 1);
        tv nf;
        if (tm_truthy(counterpart) && tm_truthy(Find(hits, counterpart))) nf = counterpart;
        else if (tm_truthy(Find(hits, sel))) nf = sel;
        else nf = tm_truthy(first) ? tm_gets(first, "key") : first;
        tm_sets(self, "focus", nf);
        tm_sets(self, "armed", NIL);
    }
    tv direction = NIL;
    tv old_direction = tm_gets(self, "direction");
    if (magnitude >= 0.55) direction = S(fabs(x) > fabs(y) ? (x > 0 ? "right" : "left") : (y > 0 ? "up" : "down"));
    else if (magnitude >= 0.3) direction = old_direction;
    if (tm_truthy(direction) && (!tm_eq(direction, old_direction) || now >= tm_num(Or(tm_gets(self, "repeat_at"), N(0)))))
    {
        tv next_key = X1(DK_PadHotkeys_neighbor, hits, tm_gets(self, "focus"), direction);
        if (tm_truthy(next_key)) { tm_sets(self, "focus", next_key); tm_sets(self, "armed", NIL); }
        tm_sets(self, "repeat_at", N(now + (!tm_eq(direction, old_direction) ? 350 : 140)));
    }
    tm_sets(self, "direction", direction);
    if (confirm && cancel) { tm_sets(self, "armed", NIL), tm_sets(self, "back_armed", NIL); return 0; }
    tv action = NIL;
    if (cancel && !old_cancel && !changed) { tm_sets(self, "back_armed", B(1)); tm_sets(self, "armed", NIL); }
    if (!cancel && old_cancel && tm_truthy(tm_gets(self, "back_armed"))) { tm_sets(self, "back_armed", NIL); action = S("pad:back"); }
    if (confirm && !old_confirm && !changed && !cancel) tm_sets(self, "armed", tm_gets(self, "focus"));
    if (!confirm && old_confirm)
    {
        tv armed = tm_gets(self, "armed"), f = tm_gets(self, "focus");
        if (tm_truthy(armed) && tm_eq(armed, f) && tm_truthy(Find(hits, f))) action = f;
        tm_sets(self, "armed", NIL);
    }
    RET1(action);
}

TM_EXPORT(DK_PadHotkeys_new)
{
    tv self = T("sample", X1(DK_PadHotkeys_reader, ARG(0)));
    tm_sets(self, "reset", tm_fn_arity(tm_fn(PadReset, NIL), 1, 0));
    tm_method(self, "reset", 0, NULL, NULL);
    tm_sets(self, "step", tm_fn_arity(tm_fn(PadStep, NIL), 6, 0));
    RET1(self);
}
