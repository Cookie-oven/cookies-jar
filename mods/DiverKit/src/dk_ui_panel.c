/* Panel (original lines 2944-3616): the loadout panel above the Equipment button (and the compact Armory variant):
 * its layout, the retained GUI it draws (slots, toolbar, menu, icon picker, editors, redaction cover, tooltips) and
 * the hit/hover regions the main script and PadHotkeys read (surface.hits, surface.regions).
 *
 * HellForge differences:
 *   - There are no Stingray worlds: the original drew into the first world that was not the main one and skipped
 *     drawing (clearing) while none existed. The overlay always has its one screen, so a GUI is always created;
 *     self.world holds a marker for "the screen" so clear() still destroys only what draw() made.
 *   - The original bound the game's font material (Gui.material + Material.set_*) before drawing text. The overlay
 *     draws text in the game's typeface itself, so that setup (and its 'Font material unavailable' assert) is gone;
 *     the handles still take part in the redraw signature as before.
 *   - Skin previews: engine.Application.can_get is absent, so a native-ready preview is not shown ('Preview loading'
 *     or the controller's status text is), the original's branch for a preview material that cannot be loaded. */
#include "dk_ui.h"

#include <math.h>
#include <string.h>

#define MODEL dk_model_table()

static tv ModelField(const char* name) { return tm_gets(MODEL, name); }
static double MaxPresets(void) { return tm_num(ModelField("max_presets")); }
static tv PanelPrefs(tv value) { return DK_CALLT(MODEL, "panel_layout", value); }

static double Min(double a, double b) { return a < b ? a : b; }
static double Max(double a, double b) { return a > b ? a : b; }
static double Clamp(double v, double lo, double hi) { return Max(lo, Min(v, hi)); }
static double Num(tv t, const char* k) { return tm_num(tm_gets(t, k)); }

/* ---- layout ------------------------------------------------------------------------------------------------------ */
static tv Layout(tv anchor, tv countv, int collapsed, tv preferences)
{
    if (!tm_truthy(anchor) || !tm_isnum(countv)) return NIL;
    double count = countv.n;
    if (count < 1 || count > MaxPresets() || tm_fmod_lua(count, 1) != 0) return NIL;
    double width, height;
    tm_gui_resolution(&width, &height);
    double ax = Num(anchor, "x"), ay = Num(anchor, "y"), aw = Num(anchor, "w"), ah = Num(anchor, "h");
    if (width < 640 || height < 480 || aw <= 0 || ah <= 0 || ax < 0 || ay < 0 || ax + aw > width + 1) return NIL;
    double base = aw / 420, bottom = ay + ah;
    tv prefs = PanelPrefs(preferences);
    double ps = Num(prefs, "scale"), px = Num(prefs, "x"), py = Num(prefs, "y");
    int custom = ps != 100 || px != 0 || py != 0;
    if (tm_truthy(tm_gets(prefs, "free")))
    {
        double scale = Min(Min(base * ps / 100, (width - 8) / 624), (height - 8) / 834);
        if (!collapsed && height - bottom < 146 * base) return NIL;
        double capacity = Max(1, Min(10, floor(((height - bottom - 6 * base) / scale - 68) / 52)));
        double rows = Min(ceil(count / 5), capacity);
        double blocks = ceil(count / (rows * 5));
        double w = collapsed ? 80 : 10 + blocks * 410, h = collapsed ? 80 : 64 + rows * 52;
        scale = Min(Min(scale, (width - 8) / w), (height - 8) / h);
        double x = ax + px * width + (collapsed ? aw - 80 * scale : 0);
        double y = bottom + 6 * base + py * height;
        x = Clamp(x, 0, width - w * scale);
        y = Clamp(y, 0, height - h * scale);
        return T("scale", N(scale), "x", N(x), "y", N(y), "rows", N(rows), "blocks", N(blocks), "w", N(w), "h", N(h), "free", B(1),
                 "available_w", N((width - x) / scale), "available_h", N((height - y) / scale));
    }
    if (collapsed)
    {
        double scale = base * ps / 100;
        if (custom) scale = Min(Min(scale, (height - bottom - 10) / 80), width / 80);
        if (scale <= 0) return NIL;
        double x = ax + aw - 80 * scale, y = bottom + 6 * base;
        if (custom)
        {
            x = Clamp(x + px * width, 0, width - 80 * scale);
            y = Clamp(y + py * height, y, height - 80 * scale - 4);
        }
        if (y + 80 * scale > height - 4 || x < 0 || x + 80 * scale > width) return NIL;
        return T("scale", N(scale), "x", N(x), "y", N(y), "rows", N(0), "blocks", N(0), "w", N(80), "h", N(80), "available_w", N((width - x) / scale),
                 "available_h", N((height - y) / scale));
    }
    if (height - bottom < 146 * base) return NIL;
    for (double percent = ps; percent >= 50; percent -= 1)
    {
        double scale = base * percent / 100;
        double oy = bottom + 6 * base, ox = ax;
        if (custom)
        {
            if (height - oy >= 438 * scale && width >= 624 * scale)
            {
                ox = Clamp(ax + px * width, 0, width - 624 * scale);
                oy = Clamp(oy + py * height, oy, height - 438 * scale);
            }
        }
        double available_w = (width - ox) / scale, available_h = (height - oy) / scale;
        if (available_w >= 624 - 0.000001 && available_h >= 438 - 0.000001)
        {
            double capacity = Min(10, floor((available_h - 68) / 52));
            double rows = Min(ceil(count / 5), capacity);
            double blocks = ceil(count / (rows * 5));
            double panel_w = 10 + blocks * 410, panel_h = 64 + rows * 52;
            if (custom && panel_w + 4 <= width / scale)
            {
                ox = Clamp(ox, 0, width - (panel_w + 4) * scale);
                available_w = (width - ox) / scale;
            }
            if (panel_w + 4 <= available_w + 0.000001)
                return T("scale", N(scale), "x", N(ox), "y", N(oy), "rows", N(rows), "blocks", N(blocks), "w", N(panel_w), "h", N(panel_h),
                         "available_w", N(available_w), "available_h", N(available_h));
        }
    }
    return NIL;
}

TM_EXPORT(DK_Panel_layout) { RET1(Layout(ARG(1), ARG(2), tm_truthy(ARG(3)), ARG(4))); }
TM_EXPORT(DK_Panel_fits) { RET1(B(!tm_isnil(Layout(ARG(1), ARG(2), tm_truthy(ARG(3)), ARG(4))))); }

TM_EXPORT(DK_Panel_drag)
{
    tv anchor = ARG(1), count = ARG(2), preferences = ARG(3);
    double dx = tm_num(ARG(4)), dy = tm_num(ARG(5));
    tv prefs = PanelPrefs(preferences);
    tv actual = tm_assert(Layout(anchor, count, 0, prefs), S("Panel layout unavailable"));
    double width, height;
    tm_gui_resolution(&width, &height);
    double ax = Num(anchor, "x");
    double bottom = Num(anchor, "y") + Num(anchor, "h") + 6 * Num(anchor, "w") / 420;
    tm_sets(prefs, "free", B(1));
    tm_sets(prefs, "x", N(Max(-1, Min(1, (Num(actual, "x") + dx - ax) / width))));
    tm_sets(prefs, "y", N(Max(-1, Min(1, (Num(actual, "y") + dy - bottom) / height))));
    tv next_layout = tm_assert(Layout(anchor, count, 0, prefs), S("Panel layout unavailable"));
    tm_sets(prefs, "x", N(Max(-1, Min(1, (Num(next_layout, "x") - ax) / width))));
    tm_sets(prefs, "y", N(Max(-1, Min(1, (Num(next_layout, "y") - bottom) / height))));
    RET1(prefs);
}

/* Runtime catalogs/presets are stable between actions and periodic samples: keep their serialized content out of
 * the per-frame signature; a periodic revision also catches in-place edits made by attached adapters. */
static int BulkField(tv key)
{
    static const char* bulk[] = {"presets", "icons", "current", "skin_catalog", "cosmetic_choices"};
    for (int i = 0; i < 5; i++)
        if (tm_eqs(key, bulk[i])) return 1;
    return 0;
}

static tv ViewSignature(tv view, tv cache)
{
    tv revision = tm_gets(view, "render_revision");
    if (tm_isnil(revision)) return dk_json_encode(view);
    tv compact = tm_tab();
    TM_PAIRS(view, key, value)
    {
        if (BulkField(key))
        {
            tv entry = tm_get(cache, key);
            if (!tm_truthy(entry) || !tm_eq(tm_gets(entry, "value"), value) || !tm_eq(tm_gets(entry, "revision"), revision))
            {
                tv encoded = dk_json_encode(value);
                double version = tm_truthy(entry) ? tm_num(tm_gets(entry, "version")) : 0;
                if (!tm_truthy(entry) || !tm_eq(tm_gets(entry, "encoded"), encoded)) version = version + 1;
                entry = T("value", value, "revision", revision, "encoded", encoded, "version", N(version));
                tm_set(cache, key, entry);
            }
            tm_set(compact, key, tm_gets(entry, "version"));
        }
        else if (!tm_eqs(key, "render_revision")) tm_set(compact, key, value);
    }
    return dk_json_encode(compact);
}
TM_EXPORT(DK_Panel_view_signature) { RET1(ViewSignature(ARG(0), ARG(1))); }

static tv ArmoryLayout(tv countv, int opened)
{
    double w, h;
    tm_gui_resolution(&w, &h);
    double count = tm_num(countv);
    if (!(w >= 640 && h >= 480 && count >= 1 && count <= 100)) tm_error("Armory viewport unavailable");
    double columns = count > 30 ? 10 : 5;
    double rows = ceil(count / columns);
    double pw = opened ? columns * 50 + 16 : 280, ph = opened ? rows * 42 + 142 : 44;
    double scale = Min(Min(Min(h / 1080, 1.5), (w * 0.48 - 24) / pw), (h - 180) / ph);
    scale = Max(0.25, scale);
    return T("x", N(w - pw * scale - 24), "y", N(h - 96 * Min(h / 1080, 1.5) - ph * scale), "w", N(pw), "h", N(ph), "scale", N(scale), "rows", N(rows),
             "columns", N(columns), "blocks", N(1), "free", B(1), "available_w", N(pw), "available_h", N(ph));
}
TM_EXPORT(DK_Panel_armory_layout) { RET1(ArmoryLayout(ARG(1), tm_truthy(ARG(2)))); }

/* ---- the surface --------------------------------------------------------------------------------------------------- */
typedef struct D
{
    tv self, view, gui, regions, hits;
    double s, ox, oy, layer, width, height;
    int free;
    double available_w, available_h;
    const char* group;
} D;

static uint32_t Color(double r, double g, double b, double a) { return dk_color(a, r, g, b); }
#define GOLD Color(255, 213, 0, 255)
#define WHITE Color(238, 242, 246, 255)
#define MUTED (dk_ui_pop ? Color(178, 192, 202, 255) : Color(153, 171, 184, 255))
/* HellForge: the overlay is drawn over the game's picture rather than inside its renderer, where the original's
 * see-through fills read as washed out. dk_ui_pop (on in game; the parity tests turn it off) makes the fills more
 * solid, the outlines brighter and gives text a dark shadow. */
int dk_ui_pop = 1;
#define NOLIMIT NAN

static void Rect(D* d, double x, double y, double w, double h, uint32_t c, double z)
{
    tm_gui_rect(d->gui, d->ox + x * d->s, d->oy + y * d->s, z + d->layer, w * d->s, h * d->s, c);
}

static double Measure(tv value, double size)
{
    double lx, ly, hx, hy;
    tm_gui_text_extents(value, size, &lx, &ly, &hx, &hy);
    return hx - lx;
}

static void Text(D* d, tv value, double x, double y, double size, uint32_t c, double limit, int raw)
{
    if (!raw) value = X1(DK_I18n_text, value);
    double maxw = (limit == limit ? limit : (420 - x - 8)) * d->s;
    double measure = Measure(value, size * d->s);
    if (measure > maxw) size = size * maxw / measure;
    if (dk_ui_pop)
    {
        double off = d->s > 1 ? d->s : 1;
        tm_gui_text(d->gui, value, size * d->s, d->ox + x * d->s + off, d->oy + y * d->s - off, 952.9 + d->layer, Color(0, 0, 0, ((c >> 24) & 255) * 0.85));
    }
    tm_gui_text(d->gui, value, size * d->s, d->ox + x * d->s, d->oy + y * d->s, 953 + d->layer, c);
}
static void TextC(D* d, const char* value, double x, double y, double size, uint32_t c, double limit, int raw)
{
    Text(d, S(value), x, y, size, c, limit, raw);
}

static void Outline(D* d, double x, double y, double w, double h, uint32_t c, double t)
{
    Rect(d, x, y, w, t, c, 952);
    Rect(d, x, y + h - t, w, t, c, 952);
    Rect(d, x, y, t, h, c, 952);
    Rect(d, x + w - t, y, t, h, c, 952);
}

typedef struct Pt { double x, y; } Pt;
static int Clip(const Pt* poly, int n, double bound, int keepGe, Pt* out)
{
    int m = 0;
    for (int i = 0; i < n; i++)
    {
        Pt a = poly[i], b = poly[(i + 1) % n];
        int ain = keepGe ? a.x >= bound : a.x <= bound, bin = keepGe ? b.x >= bound : b.x <= bound;
        if (ain) out[m++] = a;
        if (ain != bin)
        {
            double t = (bound - a.x) / (b.x - a.x);
            out[m].x = bound, out[m].y = a.y + t * (b.y - a.y);
            m++;
        }
    }
    return m;
}

static void Hatch(D* d, double x, double y, double w, double h)
{
    for (double start = -h; start <= w; start += 12)
    {
        Pt p0[4] = {{start, 0}, {start + 4, 0}, {start + h + 4, h}, {start + h, h}}, p1[16], p2[32];
        int n1 = Clip(p0, 4, 0, 1, p1);
        int n2 = Clip(p1, n1, w, 0, p2);
        for (int i = 1; i < n2 - 1; i++)
        {
            Pt a = p2[0], b = p2[i], c = p2[i + 1];
            tm_gui_triangle(d->gui, d->ox + (x + w - a.x) * d->s, d->oy + (y + a.y) * d->s, d->ox + (x + w - b.x) * d->s, d->oy + (y + b.y) * d->s,
                            d->ox + (x + w - c.x) * d->s, d->oy + (y + c.y) * d->s, 950 + d->layer, Color(220, 226, 231, dk_ui_pop ? 14 : 27));
        }
    }
}

static void Background(D* d, double x, double y, double w, double h, double opacity)
{
    if (opacity != opacity)
    {
        tv bg = tm_gets(d->view, "background");
        double i = tm_truthy(bg) ? tm_num(bg) : 1;
        opacity = i == 1 ? 85 : i == 2 ? 150 : i == 3 ? 215 : 255; /* ({85,150,215})[i] or (nil -> Color's 255) */
        if (dk_ui_pop) opacity = i == 1 ? 135 : i == 2 ? 200 : i == 3 ? 242 : 255;
    }
    Rect(d, x, y, w, h, Color(8, 12, 16, opacity), 949);
    Hatch(d, x, y, w, h);
    Outline(d, x, y, w, h, GOLD, 2);
    tm_push(d->regions, T("x", N(d->ox + x * d->s), "y", N(d->oy + y * d->s), "w", N(w * d->s), "h", N(h * d->s), "enabled", B(0)));
}

static tv SlotIndex(D* d) { return DK_CALLT(MODEL, "slot_index", T("presets", tm_gets(d->view, "presets")), tm_gets(d->view, "selected")); }
static int IsNull(tv v) { return dk_is_null(v); }

static void Button(D* d, tv key, tv label, double x, double y, double w, double h, int enabled, int selected, tv tip, int raw_label, int raw_tip)
{
    tv view = d->view;
    int hovered = tm_eq(tm_gets(view, "hover"), key) && enabled;
    if (dk_ui_pop)
    {
        Rect(d, x, y, w, h, selected ? Color(125, 100, 0, 170) : hovered ? Color(62, 72, 82, 200) : Color(4, 8, 12, 165), 951);
        Outline(d, x, y, w, h, selected ? GOLD : Color(214, 224, 232, enabled ? 225 : 105), selected ? 2 : 1);
    }
    else
    {
        Rect(d, x, y, w, h, selected ? Color(200, 165, 0, 52) : hovered ? Color(210, 220, 230, 42) : Color(10, 16, 22, 45), 951);
        Outline(d, x, y, w, h, selected ? GOLD : Color(200, 212, 220, enabled ? 145 : 55), selected ? 2 : 1);
    }
    if (enabled && tm_eq(tm_gets(view, "pad_focus"), key)) Outline(d, x + 3, y + 3, w - 6, h - 6, WHITE, 2);
    if (tm_eqs(key, "slots:less") || tm_eqs(key, "slots:more") || tm_eqs(key, "layout:smaller") || tm_eqs(key, "layout:larger"))
    {
        uint32_t c = enabled ? GOLD : Color(255, 213, 0, 95);
        Rect(d, x + (w - 18) / 2, y + (h - 3) / 2, 18, 3, c, 953);
        if (tm_eqs(key, "slots:more") || tm_eqs(key, "layout:larger")) Rect(d, x + (w - 3) / 2, y + (h - 18) / 2, 3, 18, c, 953);
    }
    else if (!tm_eqs(label, "")) Text(d, label, x + 10, y + (h - 16) / 2 + 3, 16, enabled ? (selected ? GOLD : WHITE) : MUTED, w - 20, raw_label);
    if (enabled)
        tm_push(d->hits, T("key", key, "group", S(d->group), "x", N(d->ox + x * d->s), "y", N(d->oy + y * d->s), "w", N(w * d->s), "h", N(h * d->s)));
    if (!enabled)
    {
        raw_tip = 0;
        tv index = SlotIndex(d);
        if (tm_truthy(tm_gets(view, "busy"))) tip = S("Wait for the current loadout to finish");
        else if (tm_truthy(tm_gets(view, "locked")))
            tip = tm_or(tm_gets(view, "lock_reason"), S("Preset file is read-only; check DiverKit.log"));
        else if (tm_eqs(key, "slots:less") || tm_eqs(key, "slots:more"))
            tip = CAT(S("Choose between 1 and "), N(MaxPresets()), S(" visible slots"));
        else if (tm_eqs(key, "rename") && !tm_truthy(index)) tip = S("Save a preset in the selected slot first");
        else if (tm_truthy(tip)) {}
        else if (!tm_truthy(index)) tip = S("Save a preset in the selected slot first");
        else if (IsNull(tm_gets(view, "current"))) tip = S("Current equipment unavailable; check DiverKit.log");
        else tip = S("Unavailable here");
    }
    tm_push(d->regions, T("key", key, "x", N(d->ox + x * d->s), "y", N(d->oy + y * d->s), "w", N(w * d->s), "h", N(h * d->s), "enabled", B(enabled),
                          "tip", raw_tip && tm_truthy(tip) ? tip : X1(DK_I18n_text, tip)));
}
static void ButtonC(D* d, const char* key, const char* label, double x, double y, double w, double h, int enabled, int selected, const char* tip)
{
    Button(d, S(key), S(label), x, y, w, h, enabled, selected, tip ? S(tip) : NIL, 0, 0);
}

typedef struct IconJob { D* d; tv icon; double x, y, size, h; } IconJob;
static void IconBody(void* u)
{
    IconJob* j = (IconJob*)u;
    D* d = j->d;
    tv g = d->gui;
    if (!tm_truthy(X1(DK_Icons_is_mesh, j->icon)))
    {
        tv guis = tm_gets(d->self, "icon_guis");
        g = tm_get(guis, tm_gets(j->icon, "id"));
        if (!tm_truthy(g)) { g = tm_gui_create(); tm_set(guis, tm_gets(j->icon, "id"), g); }
    }
    dk_icons_draw(g, j->icon, d->ox + j->x * d->s, d->oy + j->y * d->s, 954 + d->layer, j->size * d->s, j->h * d->s, WHITE);
}
static int TitleIcon(D* d, tv icon, double x, double y, double size, double h)
{
    if (!tm_truthy(icon)) return 0;
    IconJob j = {d, icon, x, y, size, h == h ? h : size};
    tv err;
    int ok = tm_pcallc(IconBody, &j, &err);
    if (!ok) tm_sets(d->self, "icon_error", tm_tostring(err));
    return ok;
}

static void Position(D* d, tv layout, double w, double h, double* px, double* py, int* side)
{
    double s = d->s, ox = d->ox, oy = d->oy;
    if (d->free)
    {
        double x = Max(4, Min(ox + 428 * s, d->width - w * s - 4));
        double y = Max(4, d->height - h * s - 4);
        if (x < ox + 412 * s && x + w * s > ox && y < oy + 42 * s && y + h * s > oy)
        {
            y = oy + 42 * s + 4;
            if (y + h * s > d->height - 4) y = oy - h * s - 4;
        }
        *px = (x - ox) / s, *py = (y - oy) / s, *side = 0;
        return;
    }
    *px = Max(0, Min(428, d->available_w - w - 4));
    *py = Max(42, d->available_h - h - 4);
    *side = 1;
}

static double IconAspect(const char* name) { return tm_num(tm_gets(dk_json_data(name), "aspect")); }

static tv IconMap(tv icons)
{
    tv map = tm_tab();
    if (tm_truthy(icons)) TM_IPAIRS(icons, i, icon) tm_set(map, tm_gets(icon, "id"), icon);
    return map;
}

static size_t LenOr(tv t) { return tm_truthy(t) ? tm_len(t) : 0; }

static tv Label(tv item) { return X1(DK_I18n_label, item); }
static tv Tr(const char* s) { return X1(DK_I18n_text, S(s)); }

/* the tooltip's measure function for I18n.wrap */
static int WrapMeasure(tv env, int argc, const tv* argv, tv* rets)
{
    double s = tm_num(env);
    RET1(N(Measure(ARG(0), 16 * s) / s));
}

static int SameWorld(tv a) { return tm_truthy(a); }

static void ExpandedPanel(D* d, tv layout, double count, double rows, double panel_width, double panel_height, double menu_x, double menu_y, int side_menu,
                          tv previews, tv anchor);

static int Draw(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), view = ARG(1), handles = ARG(2), previews = ARG(3);
    tv cache = env;
    double width, height;
    tm_gui_resolution(&width, &height);
    if (!(width >= 640 && height >= 480)) tm_error("Viewport too small");
    tv signature = CAT(N(dk_i18n_revision()), S(":"), ViewSignature(view, cache), N(width), S(":"), N(height), tm_gets(handles, "font"),
                       tm_gets(handles, "material"), tm_gets(handles, "atlas"));
    if (SameWorld(tm_gets(self, "world")) && tm_eq(tm_gets(self, "signature"), signature)) RET0();
    TM_M0(self, "clear");
    tv gui = tm_gui_create();
    tm_sets(self, "gui", gui);
    tm_sets(self, "world", S("screen"));
    tv anchor = tm_assert(tm_gets(view, "anchor"), S("Equipment button unavailable"));
    tv countv = tm_or(tm_gets(view, "slot_count"), ModelField("default_slots"));
    tv layout = tm_truthy(tm_gets(view, "armory")) ? ArmoryLayout(countv, tm_truthy(tm_gets(view, "armory_open"))) : NIL;
    if (!tm_truthy(layout))
        layout = tm_assert(Layout(anchor, countv, tm_truthy(tm_gets(view, "collapsed")), tm_gets(view, "panel_layout")), S("Equipment button outside viewport"));
    double count = tm_num(countv);
    double rows = Num(layout, "rows");
    double panel_height = Num(layout, "h"), panel_width = Num(layout, "w");
    D dd = {self, view, gui, tm_gets(self, "regions"), tm_gets(self, "hits"), Num(layout, "scale"), Num(layout, "x"), Num(layout, "y"), 0, width, height,
            tm_truthy(tm_gets(layout, "free")), Num(layout, "available_w"), Num(layout, "available_h"), "main"};
    D* d = &dd;
    double menu_x, menu_y;
    int side_menu;
    Position(d, layout, 420, 346, &menu_x, &menu_y, &side_menu);
    if (tm_truthy(tm_gets(view, "armory")))
    {
        Background(d, 0, 0, panel_width, panel_height, NOLIMIT);
        if (!tm_truthy(tm_gets(view, "armory_open"))) ButtonC(d, "armory:open", "ARMORY LOADOUTS", 4, 4, panel_width - 8, 36, 1, 0, NULL);
        else
        {
            tv db = T("presets", tm_gets(view, "presets"));
            tv index = DK_CALLT(MODEL, "slot_index", db, tm_gets(view, "selected"));
            tv chosen = tm_truthy(index) ? tm_get(tm_gets(view, "presets"), index) : index;
            tv icon_map = IconMap(tm_gets(view, "icons"));
            TextC(d, "ARMORY LOADOUTS", 8, panel_height - 26, 18, GOLD, panel_width - 16, 0);
            Text(d, tm_truthy(chosen) ? tm_gets(chosen, "name") : S("Select a slot and save your equipment"), 8, panel_height - 48, 14, WHITE, panel_width - 16,
                 !tm_isnil(chosen));
            double columns = Num(layout, "columns");
            for (double slot = 1; slot <= count; slot++)
            {
                tv i = DK_CALLT(MODEL, "slot_index", db, N(slot));
                tv preset = tm_truthy(i) ? tm_get(tm_gets(view, "presets"), i) : i;
                double x = 8 + tm_fmod_lua(slot - 1, columns) * 50;
                double y = 82 + (rows - 1 - floor((slot - 1) / columns)) * 42;
                Button(d, CAT(S("armory:slot:"), N(slot)), S(""), x, y, 44, 36, 1, tm_numeq(tm_gets(view, "selected"), slot),
                       tm_truthy(preset) ? tm_gets(preset, "name") : S("Empty slot - select and save your equipment"), 0, !tm_isnil(preset));
                tv first = tm_truthy(preset) ? tm_get(icon_map, tm_gets(preset, "icon_title_id")) : NIL;
                tv second = tm_truthy(preset) ? tm_get(icon_map, tm_gets(preset, "icon_secondary_id")) : NIL;
                if (tm_truthy(first) && tm_truthy(second)) { TitleIcon(d, first, x + 3, y + 8, 18, NAN); TitleIcon(d, second, x + 23, y + 8, 18, NAN); }
                else if (!TitleIcon(d, tm_or(first, second), x + 8, y + 4, 28, NAN)) Text(d, TM_FORMAT("%02d", N(slot)), x + 10, y + 12, 15, WHITE, 30, 1);
                if (tm_truthy(preset)) Rect(d, x + 17, y + 2, 10, 2, GOLD, 954);
            }
            double half = (panel_width - 24) / 2;
            Button(d, S("armory:save"), S(tm_truthy(tm_gets(view, "confirm")) ? "Confirm" : tm_truthy(chosen) ? "Overwrite" : "Save preset"), 8, 40, half, 32,
                   !tm_truthy(tm_gets(view, "locked")), 0, tm_gets(view, "lock_reason"), 0, 0);
            ButtonC(d, "armory:close", "Close", 16 + half, 40, half, 32, 1, 0, NULL);
            Text(d, tm_or(tm_gets(view, "notice"), S("Saved locally")), 8, 12, 13, GOLD, panel_width - 16, 0);
        }
    }
    else if (tm_truthy(tm_gets(view, "collapsed")))
    {
        Background(d, 0, 0, 80, 80, NOLIMIT);
        ButtonC(d, "panel:expand", "", 0, 0, 80, 80, !tm_truthy(tm_gets(view, "busy")), 1, "Show loadouts");
        double h = 64 * d->s, w = h * IconAspect("DefenseIcon");
        X1(DK_DefenseIcon_draw, NIL, gui, N(d->ox + (80 * d->s - w) / 2), N(d->oy + 8 * d->s), N(w), N(h), N(954));
    }
    else ExpandedPanel(d, layout, count, rows, panel_width, panel_height, menu_x, menu_y, side_menu, previews, anchor);

    tv redaction = tm_gets(view, "redaction");
    if (tm_truthy(redaction))
    {
        tv box = redaction;
        double scale = Num(anchor, "w") / 420;
        double bx = Num(box, "x"), by = Num(box, "y"), bw = Num(box, "w"), bh = Num(box, "h");
        if (bx >= 0 && by >= 0 && bw > 0 && bh > 0 && bx + bw <= width && by + bh <= Num(anchor, "y") && by + bh <= height)
        {
            double cover_z = d->free ? 930 : 990;
            tm_gui_rect(gui, bx, by, cover_z, bw, bh, Color(0, 0, 0, 255));
            D saved = *d;
            d->s = scale, d->ox = bx, d->oy = by, d->layer = cover_z - 949;
            Hatch(d, 0, 0, bw / scale, bh / scale);
            Outline(d, 0, 0, bw / scale, bh / scale, GOLD, 2);
            d->s = saved.s, d->ox = saved.ox, d->oy = saved.oy, d->layer = saved.layer;
            double icon_h = Min(72 * scale, bh * 0.336), icon_w = icon_h * IconAspect("MinistryIcon");
            double center = by + bh / 2;
            X1(DK_MinistryIcon_draw, NIL, gui, N(bx + (bw - icon_w) / 2), N(center - 4 * scale), N(icon_w), N(icon_h), N(cover_z + 2));
            const char* lines[2] = {"REDACTED BY THE", "MINISTRY OF TRUTH"};
            double ys[2] = {center - 28 * scale, center - 51 * scale}, sizes[2] = {16 * scale, 20 * scale};
            for (int k = 0; k < 2; k++)
            {
                tv value = Tr(lines[k]);
                double size = sizes[k];
                double lx, ly, hx, hy;
                tm_gui_text_extents(value, size, &lx, &ly, &hx, &hy);
                double measure = hx - lx, limit = bw - 20 * scale;
                if (measure > limit)
                {
                    size = size * limit / measure;
                    tm_gui_text_extents(value, size, &lx, &ly, &hx, &hy);
                    measure = hx - lx;
                }
                tm_gui_text(gui, value, size, bx + (bw - measure) / 2 - lx, ys[k], cover_z + 4, GOLD);
            }
            tv region = T("x", N(bx), "y", N(by), "w", N(bw), "h", N(bh), "enabled", B(0));
            if (d->free) tm_insert(d->regions, 1, region);
            else tm_push(d->regions, region);
        }
    }
    /* Tooltips have no hit region and sit above all icon GUIs. */
    for (size_t i = tm_len(d->regions); i >= 1; i--)
    {
        tv r = tm_geti(d->regions, (double)i);
        tv key = tm_gets(r, "key"), tip = tm_gets(r, "tip");
        if (tm_truthy(key) && tm_eq(key, tm_gets(view, "hover")) && tm_truthy(tip))
        {
            d->layer = 40;
            double s = d->s;
            double measured = Measure(tip, 16 * s) / s + 16;
            double w = Min(Min(500, Max(48, measured)), (d->free ? width / s : d->available_w) - 8);
            tv lines = X1(DK_I18n_wrap, tip, tm_fn(WrapMeasure, N(s)), N(w - 16));
            double nl = (double)tm_len(lines);
            double tip_h = 12 + nl * 20, line_h = 20, max_h = (height - 8) / s;
            if (tip_h > max_h) { line_h = (max_h - 12) / nl; tip_h = max_h; }
            double rx = Num(r, "x"), ry = Num(r, "y"), rh = Num(r, "h");
            double x = Max(d->free ? -d->ox / s + 4 : 0, Min((rx - d->ox) / s, d->available_w - w - 4));
            double y = (ry + rh - d->oy) / s + 4;
            if (d->oy + (y + tip_h) * s > height - 4) y = (ry - d->oy) / s - tip_h - 4;
            y = Max((4 - d->oy) / s, Min(y, (height - 4 - d->oy) / s - tip_h));
            Rect(d, x, y, w, tip_h, Color(8, 12, 16, 240), 949);
            Outline(d, x, y, w, tip_h, GOLD, 1);
            TM_IPAIRS(lines, n, line) Text(d, line, x + 8, y + 6 + (nl - n) * line_h, Min(16, line_h * 0.8), WHITE, w - 16, 1);
            break;
        }
    }
    tm_sets(self, "signature", signature);
    RET0();
}

static int T2(tv v) { return tm_truthy(v); }
#define VG(k) tm_gets(view, (k))

static void ExpandedPanel(D* d, tv layout, double count, double rows, double panel_width, double panel_height, double menu_x, double menu_y, int side_menu,
                          tv previews, tv anchor)
{
    tv view = d->view, self = d->self, gui = d->gui;
    tv presets = VG("presets");
    tv db = T("presets", presets);
    tv index = DK_CALLT(MODEL, "slot_index", db, VG("selected"));
    tv selected = T2(index) ? tm_get(presets, index) : index;
    int has_selected = !tm_isnil(selected);
    int writable = !T2(VG("locked")) && !T2(VG("busy"));
    int busy = T2(VG("busy"));
    int current_null = IsNull(VG("current"));
    tv prefs = PanelPrefs(VG("panel_layout"));
    int locked = T2(tm_gets(prefs, "locked"));
    tv icon_map = IconMap(VG("icons"));
    int sorting = T2(VG("sorting"));
    Background(d, 0, 0, panel_width, panel_height, NOLIMIT);
    d->group = "drag";
    ButtonC(d, "panel:drag", locked ? "" : "Drag to move", 4, panel_height - 21, panel_width - 44, 18, writable && !locked, 0,
            "Hold the left mouse button here to move the panel");
    d->group = "main";
    ButtonC(d, "panel:lock", "", panel_width - 36, panel_height - 21, 28, 18, writable, 0, locked ? "Unlock panel position" : "Lock panel position");
    double lx = panel_width - 29, ly = panel_height - 18;
    Outline(d, lx, ly, 14, 8, GOLD, 2);
    Rect(d, lx + 6, ly + 2, 2, 3, GOLD, 954);
    Outline(d, lx + (locked ? 3 : 8), ly + 7, 8, 6, GOLD, 2);
    if (!locked) Rect(d, lx + 8, ly + 7, 2, 3, Color(8, 12, 16, 255), 955);
    for (double slot = 1; slot <= count; slot++)
    {
        tv i = DK_CALLT(MODEL, "slot_index", db, N(slot));
        tv p = T2(i) ? tm_get(presets, i) : i;
        double block = floor((slot - 1) / (rows * 5));
        double cell = tm_fmod_lua(slot - 1, rows * 5);
        double x = 8 + block * 410 + tm_fmod_lua(cell, 5) * 82;
        double y = 42 + (rows - 1 - floor(cell / 5)) * 52;
        int is_sel = tm_numeq(VG("selected"), slot);
        Button(d, CAT(S("select:"), N(slot)), S(""), x, y, 76, 44, !busy, is_sel, T2(p) ? tm_gets(p, "name") : S("Empty slot - select and save your equipment"), 0,
               !tm_isnil(p));
        tv first = T2(p) ? tm_get(icon_map, tm_gets(p, "icon_title_id")) : NIL;
        tv second = T2(p) ? tm_get(icon_map, tm_gets(p, "icon_secondary_id")) : NIL;
        int displayed = 0;
        if (T2(first) && T2(second))
        {
            int left = TitleIcon(d, first, x + (sorting ? 19 : 6), y + (sorting ? 13 : 7), sorting ? 18 : 30, NAN);
            int right = TitleIcon(d, second, x + 40, y + (sorting ? 13 : 7), sorting ? 18 : 30, NAN);
            displayed = left || right;
        }
        else displayed = TitleIcon(d, tm_or(first, second), x + (sorting ? 25 : 21), y + (sorting ? 9 : 5), sorting ? 26 : 34, NAN);
        if (!displayed)
        {
            tv label = TM_FORMAT("%02d", N(slot));
            double lox, loy, hix, hiy;
            tm_gui_text_extents(label, 18 * d->s, &lox, &loy, &hix, &hiy);
            Text(d, label, x + (76 - (hix - lox) / d->s) / 2 - lox / d->s, y + 15, 18, is_sel ? GOLD : WHITE, 70, 0);
        }
        if (T2(p)) Rect(d, x + 33, y + 2, 10, 2, GOLD, 953);
        if (sorting && T2(p))
        {
            for (int k = 0; k < 2; k++)
            {
                int right = k == 1;
                double ax = x + (right ? 59 : 1);
                int enabled = writable && (right ? slot < count : slot > 1);
                Button(d, CAT(S("reorder:"), S(right ? "right" : "left"), S(":"), N(slot)), S(""), ax, y + 5, 16, 34, enabled, 0,
                       S(right ? "Move to next slot (swap if occupied)" : "Move to previous slot (swap if occupied)"), 0, 0);
                double tip = right ? ax + 12 : ax + 4, tail = right ? ax + 4 : ax + 12;
                tm_gui_triangle(gui, d->ox + tip * d->s, d->oy + (y + 22) * d->s, d->ox + tail * d->s, d->oy + (y + (right ? 29 : 15)) * d->s,
                                d->ox + tail * d->s, d->oy + (y + (right ? 15 : 29)) * d->s, 954 + d->layer, enabled ? GOLD : MUTED);
            }
        }
    }
    if (has_selected) Text(d, VG("notice"), 8, 17, 14, GOLD, 102, 0);
    else ButtonC(d, "create", "Save preset", 8, 7, 102, 28, writable && !current_null, 0, NULL);
    int random_open = tm_eqs(VG("editor"), "random");
    tv random_reason = B(0);
    if (random_open)
    {
        random_reason = VG("apply_reason");
        if (!T2(random_reason) && current_null) random_reason = S("Current equipment unavailable; check DiverKit.log");
        if (!T2(random_reason))
        {
            tv mask = DK_CALLT(MODEL, "mask", VG("random_fields"), S("random"));
            tv cur = tm_or(VG("current"), tm_tab());
            random_reason = !T2(DK_CALLT(MODEL, "any", mask, cur)) ? S("Select at least one random category") : B(0);
        }
    }
    Button(d, S("randomize"), S("Randomize all"), 116, 7, 156, 28, !busy && !T2(random_reason), random_open,
           T2(random_reason) ? random_reason : S(random_open ? "Randomize the checked categories" : "Choose which equipment to randomize"), 0, 0);
    ButtonC(d, "menu", T2(VG("menu")) ? "Close" : "Manage", 278, 7, 84, 28, !busy, 0, NULL);
    ButtonC(d, "panel:collapse", "", 368, 7, 44, 28, !busy, 0, "Hide loadouts");
    double badge_h = 24 * d->s, badge_w = badge_h * IconAspect("DefenseIcon");
    X1(DK_DefenseIcon_draw, NIL, gui, N(d->ox + (390 * d->s - badge_w / 2)), N(d->oy + 9 * d->s), N(badge_w), N(badge_h), N(954));
    tv editor = VG("editor");
    tv selected_name = has_selected ? tm_gets(selected, "name") : NIL;
    if (T2(VG("menu")) && !T2(editor))
    {
        d->layer = 10;
        d->group = "menu";
        double mx = menu_x, my = menu_y;
        Background(d, mx, my, 420, 346, NOLIMIT);
        ButtonC(d, "auto:last_played", T2(VG("auto_apply_last_played")) ? "[x] Auto-apply last played" : "[ ] Auto-apply last played", mx + 8, my + 302, 404, 32,
                writable, 0, "On the next deployment, apply the last preset confirmed in a mission; selection alone is not remembered");
        ButtonC(d, "sort:toggle", sorting ? "[x] Reorder slots" : "[ ] Reorder slots", mx + 8, my + 264, 404, 32, writable, 0,
                "Show arrows to move or swap presets; applying is disabled while sorting");
        Text(d, CAT(S("Loadouts: "), N(count), S(" / "), N(MaxPresets())), mx + 10, my + 236, 16, WHITE, 270, 0);
        ButtonC(d, "slots:less", "-", mx + 304, my + 226, 48, 32, writable && count > 1, 0, NULL);
        ButtonC(d, "slots:more", "+", mx + 360, my + 226, 52, 32, writable && count < MaxPresets(), 0, NULL);
        Text(d, has_selected ? selected_name : S("Select a saved preset"), mx + 10, my + 196, 17, GOLD, 192, has_selected);
        ButtonC(d, "layout", "Panel layout", mx + 212, my + 186, 200, 32, writable, 0, NULL);
        {
            tv bg = VG("background");
            double b = T2(bg) ? tm_num(bg) : 1;
            const char* names[3] = {"Transparent", "Medium", "Dark"};
            if (!(b == 1 || b == 2 || b == 3)) tm_error("attempt to concatenate a nil value");
            Button(d, S("background"), CAT(S("Background: "), S(names[(int)b - 1])), mx + 8, my + 150, 404, 32, writable, 0, NIL, 0, 0);
        }
        ButtonC(d, "applyparts", "Preset settings", mx + 8, my + 112, 196, 32, writable && has_selected, 0, NULL);
        ButtonC(d, "rename", "Paste name", mx + 212, my + 112, 200, 32, writable && has_selected, 0, "Copy a name, then click to paste (up to 96 UTF-8 bytes)");
        ButtonC(d, "icon", T2(VG("picker")) ? "Close icons" : "Choose icons", mx + 8, my + 74, 196, 32, writable && has_selected, 0, NULL);
        ButtonC(d, "delete", tm_eqs(VG("confirm"), "delete") ? "Confirm delete" : "Delete preset", mx + 212, my + 74, 200, 32, writable && has_selected, 0, NULL);
        ButtonC(d, "overwrite", tm_eqs(VG("confirm"), "overwrite") ? "Confirm overwrite" : "Overwrite", mx + 8, my + 36, 196, 32,
                writable && has_selected && !current_null, 0, NULL);
        int empty = has_selected && !T2(DK_CALLT(MODEL, "any", DK_CALLT(MODEL, "mask", tm_gets(selected, "apply_fields"), S("apply")), tm_gets(selected, "loadout")));
        tv reason = sorting ? S("Turn off Reorder slots to apply a preset") : VG("apply_reason");
        if (!T2(reason)) reason = empty ? S("Select at least one category in Preset settings") : (has_selected ? B(0) : NIL);
        Button(d, S("apply"), S(busy ? "Applying..." : "Apply preset"), mx + 212, my + 36, 200, 32, !busy && has_selected && !current_null && !T2(reason), 0,
               reason, 0, 0);
        Text(d, VG("notice"), mx + 10, my + 12, 14, GOLD, 400, 0);
    }
    if (T2(VG("picker")))
    {
        d->layer = 20;
        d->group = "picker";
        double dx, dy;
        int side;
        Position(d, layout, 400, 348, &dx, &dy, &side);
        if (side_menu) dx = Max(0, Min(menu_x + 428, d->available_w - 404));
        Background(d, dx, dy, 400, 348, 255);
        tv icons = VG("icons");
        double nicons = (double)LenOr(icons);
        double pages = Max(1, ceil(nicons / 60));
        double page = Min(T2(VG("icon_page")) ? tm_num(VG("icon_page")) : 1, pages);
        Text(d, pages > 1 ? CAT(S("CHOOSE ICON"), S("  "), N(page), S(" / "), N(pages)) : S("CHOOSE ICON"), dx + 10, dy + 320, 18, GOLD, 380, 0);
        int icon_slot = tm_numeq(VG("icon_slot"), 2) ? 2 : 1;
        ButtonC(d, "iconslot:1", "Icon 1", dx + 10, dy + 278, 186, 30, writable && has_selected, icon_slot == 1, "Choose or clear the first preset icon");
        ButtonC(d, "iconslot:2", "Icon 2", dx + 204, dy + 278, 186, 30, writable && has_selected, icon_slot == 2, "Choose or clear the second preset icon");
        tv chosen = has_selected ? tm_gets(selected, icon_slot == 1 ? "icon_title_id" : "icon_secondary_id") : NIL;
        for (double item = (page - 1) * 60 + 1; item <= Min(page * 60, nicons); item++)
        {
            tv icon = tm_geti(icons, item);
            double i = item - (page - 1) * 60;
            double x = dx + 10 + tm_fmod_lua(i - 1, 10) * 38, y = dy + 238 - floor((i - 1) / 10) * 38;
            tv id = tm_gets(icon, "id");
            Button(d, CAT(S("iconpick:"), id), S(""), x, y, 34, 34, writable, tm_eq(chosen, id), tm_gets(icon, "label"), 0, T2(tm_gets(icon, "label_native")));
            TitleIcon(d, icon, x + 2, y + 2, 30, NAN);
        }
        if (nicons == 0)
        {
            TextC(d, "Title icons are not available yet.", dx + 12, dy + 229, 16, WHITE, 376, 0);
            TextC(d, "Open Character > Titles, then return.", dx + 12, dy + 204, 16, MUTED, 376, 0);
        }
        if (pages > 1)
        {
            ButtonC(d, "iconclear", "Clear icon", dx + 10, dy + 8, 150, 30, writable && has_selected, 0, NULL);
            ButtonC(d, "iconprev", "Prev", dx + 166, dy + 8, 62, 30, !busy && page > 1, 0, NULL);
            ButtonC(d, "iconnext", "Next", dx + 234, dy + 8, 62, 30, !busy && page < pages, 0, NULL);
            ButtonC(d, "icon", "Close", dx + 302, dy + 8, 88, 30, !busy, 0, NULL);
        }
        else
        {
            ButtonC(d, "iconclear", "Clear icon", dx + 10, dy + 8, 186, 30, writable && has_selected, 0, NULL);
            ButtonC(d, "icon", "Close", dx + 204, dy + 8, 186, 30, !busy, 0, NULL);
        }
    }
    double dx, dy;
    int side;
    if (tm_eqs(editor, "skins"))
    {
        d->layer = 20, d->group = "options";
        tv category = NIL;
        tv catalog = VG("skin_catalog");
        if (T2(catalog))
            TM_IPAIRS(catalog, i, row) if (tm_eq(tm_gets(row, "category"), VG("skin_category"))) { category = row; break; }
        int has_cat = T2(category);
        double panel_w = has_cat ? 560 : 420;
        Position(d, layout, panel_w, 390, &dx, &dy, &side);
        Background(d, dx, dy, panel_w, 390, NOLIMIT);
        tv choices = has_cat ? tm_gets(category, "choices") : tm_or(catalog, tm_tab());
        double nch = (double)tm_len(choices);
        double pages = Max(1, ceil(nch / 7));
        double page = Min(T2(VG("skin_page")) ? tm_num(VG("skin_page")) : 1, pages);
        TextC(d, has_cat ? "CHOOSE SKIN" : "VEHICLE SKINS", dx + 10, dy + 362, 18, GOLD, 400, 0);
        Text(d, has_cat ? Label(category) : S("Choose a skin for each vehicle"), dx + 10, dy + 338, 16, WHITE, 400, has_cat);
        tv current = VG("current");
        tv saved = has_selected ? tm_gets(tm_gets(selected, "loadout"), "vehicle_skins") : NIL;
        if (!T2(saved)) saved = (T2(current) && !IsNull(current)) ? tm_gets(current, "vehicle_skins") : B(0);
        tv preview = NIL;
        for (double i = (page - 1) * 7 + 1; i <= Min(page * 7, nch); i++)
        {
            tv choice = tm_geti(choices, i);
            double y = dy + 292 - (i - (page - 1) * 7 - 1) * 40;
            if (has_cat)
            {
                int active = T2(saved) && tm_eq(tm_get(saved, N(tm_num(tm_gets(category, "category")) + 1)), tm_gets(choice, "id"));
                Button(d, CAT(S("skin:pick:"), tm_gets(choice, "id")), Label(choice), dx + 8, y, 264, 36, writable && has_selected, active, NIL, 1, 0);
                if (!T2(preview) || active) preview = choice;
            }
            else
            {
                tv chosen = T2(saved) ? tm_get(saved, N(tm_num(tm_gets(choice, "category")) + 1)) : saved;
                tv name = Tr(T2(chosen) ? "Unavailable skin" : "Not saved");
                TM_IPAIRS(tm_gets(choice, "choices"), k, skin) if (tm_eq(tm_gets(skin, "id"), chosen)) { name = Label(skin); break; }
                Text(d, Label(choice), dx + 10, y + 21, 15, WHITE, 308, 1);
                Text(d, name, dx + 10, y + 5, 13, MUTED, 308, 1);
                Button(d, CAT(S("skin:category:"), tm_gets(choice, "category")), S("Choose"), dx + 330, y, 82, 36,
                       writable && has_selected && tm_len(tm_gets(choice, "choices")) > 0, 0, Label(choice), 0, 1);
            }
        }
        if (has_cat)
        {
            for (double i = (page - 1) * 7 + 1; i <= Min(page * 7, nch); i++)
                if (tm_eq(VG("hover"), CAT(S("skin:pick:"), tm_gets(tm_geti(choices, i), "id")))) { preview = tm_geti(choices, i); break; }
            int shown = 0;
            tv art = T2(preview) && T2(previews) ? TM_M(previews, "get", tm_gets(preview, "id")) : NIL;
            if (T2(art) && T2(tm_gets(art, "native_ready")))
            {
                /* App.can_get('material', ...) is absent here: the preview material cannot be loaded */
                shown = 0;
            }
            if (!shown)
            {
                tv msg = (T2(preview) && tm_eqs(tm_gets(preview, "id"), "0x00000000")) ? S("Default paint") : tm_or(VG("skin_preview_status"), S("Preview loading"));
                Text(d, msg, dx + 286, dy + 203, 15, MUTED, 264, 0);
            }
            if (T2(preview)) Text(d, Label(preview), dx + 286, dy + 63, 15, GOLD, 264, 1);
        }
        if (nch == 0) TextC(d, "No available skins. See the message below.", dx + 10, dy + 292, 15, MUTED, 400, 0);
        Text(d, VG("notice"), dx + 10, dy + 34, 13, GOLD, 400, 0);
        ButtonC(d, "skin:prev", "Prev", dx + 8, dy + 4, 80, 26, !busy && page > 1, 0, NULL);
        ButtonC(d, "skin:next", "Next", dx + 94, dy + 4, 80, 26, !busy && page < pages, 0, NULL);
        Text(d, CAT(N(page), S(" / "), N(pages)), dx + 186, dy + 13, 14, WHITE, 80, 0);
        ButtonC(d, "skin:back", "Back", dx + panel_w - 116, dy + 4, 108, 26, !busy, 0, NULL);
    }
    else if (tm_eqs(editor, "cosmetic"))
    {
        d->layer = 20, d->group = "cosmetic";
        tv kind = VG("cosmetic_kind");
        int list_only = tm_eqs(kind, "body_type") || tm_eqs(kind, "victory_pose") || tm_eqs(kind, "voice_pack");
        double panel_w = list_only ? 420 : 620;
        Position(d, layout, panel_w, 390, &dx, &dy, &side);
        Background(d, dx, dy, panel_w, 390, NOLIMIT);
        int card = tm_eqs(kind, "player_card");
        tv choices = tm_or(VG("cosmetic_choices"), tm_tab());
        double nch = (double)tm_len(choices);
        double pages = Max(1, ceil(nch / 7));
        double page = Min(T2(VG("cosmetic_page")) ? tm_num(VG("cosmetic_page")) : 1, pages);
        tv title = list_only ? CAT(S("CHOOSE "), tm_upper(tm_get(ModelField("labels"), kind))) : S(card ? "CHOOSE PLAYER CARD" : "CHOOSE TITLE");
        Text(d, title, dx + 10, dy + 362, 18, GOLD, panel_w - 20, 0);
        TextC(d, "Saved to this preset; equipped when applied", dx + 10, dy + 341, 14, WHITE, panel_w - 20, 0);
        tv preview = NIL;
        for (double i = (page - 1) * 7 + 1; i <= Min(page * 7, nch); i++)
        {
            tv choice = tm_geti(choices, i);
            double y = dy + 292 - (i - (page - 1) * 7 - 1) * 40;
            tv key = CAT(S("cosmeticpick:"), tm_gets(choice, "id"));
            int active = has_selected && tm_eq(tm_get(tm_gets(selected, "loadout"), kind), tm_gets(choice, "id"));
            Button(d, key, S(""), dx + 8, y, 404, 36, writable, active, Label(choice), 0, 1);
            if (list_only) {}
            else if (card) TitleIcon(d, tm_gets(choice, "art"), dx + 16, y + 2, 20, 32);
            else TitleIcon(d, tm_gets(choice, "art"), dx + 12, y + 3, 30, NAN);
            Text(d, Label(choice), dx + (list_only ? 18 : 50), y + 12, 16, active ? GOLD : WHITE, list_only ? 384 : 354, 1);
            if (!T2(preview) || active) preview = choice;
        }
        TM_IPAIRS(choices, j, choice2) if (tm_eq(VG("hover"), CAT(S("cosmeticpick:"), tm_gets(choice2, "id")))) { preview = choice2; break; }
        if (T2(preview) && !list_only)
        {
            int visible = card ? TitleIcon(d, tm_gets(preview, "art"), dx + 442, dy + 82, 160, 256) : TitleIcon(d, tm_gets(preview, "art"), dx + 458, dy + 176, 128, NAN);
            if (!visible) TextC(d, "Preview unavailable", dx + 434, dy + 207, 15, MUTED, 178, 0);
            Text(d, Label(preview), dx + 430, dy + 57, 15, GOLD, 182, 1);
        }
        else if (!T2(preview)) TextC(d, "No available items. See the message below.", dx + 10, dy + 292, 16, MUTED, panel_w - 20, 0);
        Text(d, VG("notice"), dx + 10, dy + 34, 13, GOLD, panel_w - 20, 0);
        ButtonC(d, "cosmetic:prev", "Prev", dx + 8, dy + 4, 80, 26, !busy && page > 1, 0, NULL);
        ButtonC(d, "cosmetic:next", "Next", dx + 94, dy + 4, 80, 26, !busy && page < pages, 0, NULL);
        Text(d, CAT(N(page), S(" / "), N(pages)), dx + 186, dy + 13, 14, WHITE, 80, 0);
        ButtonC(d, "cosmetic:close", "Back", dx + panel_w - (list_only ? 130 : 190), dy + 4, list_only ? 122 : 182, 26, !busy, 0, NULL);
    }
    else if (tm_eqs(editor, "weaponmods"))
    {
        d->layer = 20, d->group = "options";
        Position(d, layout, 420, 280, &dx, &dy, &side);
        Background(d, dx, dy, 420, 280, NOLIMIT);
        TextC(d, "PRIMARY WEAPON MODIFICATIONS", dx + 10, dy + 250, 18, GOLD, 400, 0);
        TextC(d, "Saved in the Armory for this weapon", dx + 10, dy + 225, 15, WHITE, 400, 0);
        tv chosenv = has_selected ? tm_gets(tm_gets(selected, "loadout"), "primary_mod_slot") : NIL;
        double chosen = T2(chosenv) ? tm_num(chosenv) : 1;
        double slots = tm_num(ModelField("primary_mod_slots"));
        for (double slot = 1; slot <= slots; slot++)
            Button(d, CAT(S("weaponmods:"), N(slot)), slot == 1 ? S("Slot 1 (default)") : CAT(S("Slot "), N(slot)), dx + 8, dy + 174 - (slot - 1) * 40, 404, 34,
                   writable && has_selected, chosen == slot, S("Used only when Primary is enabled in this preset"), 0, 0);
        Text(d, VG("notice"), dx + 10, dy + 52, 13, GOLD, 400, 0);
        ButtonC(d, "weaponmods:back", "Back", dx + 8, dy + 8, 404, 32, !busy, 0, NULL);
    }
    else if (tm_eqs(editor, "layout"))
    {
        d->layer = 20, d->group = "options";
        Position(d, layout, 420, 280, &dx, &dy, &side);
        tv lp = PanelPrefs(VG("panel_layout"));
        double scale = Num(lp, "scale");
        double actual = floor(d->s / (Num(anchor, "w") / 420) * 100 + 0.5);
        Background(d, dx, dy, 420, 280, NOLIMIT);
        TextC(d, "PANEL LAYOUT", dx + 10, dy + 250, 18, GOLD, 400, 0);
        Text(d, CAT(S("Scale: "), N(scale), S("%")), dx + 10, dy + 210, 17, WHITE, 224, 0);
        ButtonC(d, "layout:smaller", "-", dx + 248, dy + 196, 76, 36, writable && scale > 50, 0, "Minimum scale: 50%");
        ButtonC(d, "layout:larger", "+", dx + 332, dy + 196, 76, 36, writable && scale < 175, 0, "Maximum scale: 175%");
        Text(d, actual < scale ? CAT(S("Fits on screen at "), N(actual), S("%")) : S("Position and size are saved locally"), dx + 10, dy + 175, 14, MUTED, 400, 0);
        TextC(d, "Use the padlock above the loadout slots to unlock.", dx + 10, dy + 126, 15, WHITE, 400, 0);
        TextC(d, "Then drag the strip beside it with the mouse.", dx + 10, dy + 100, 15, WHITE, 400, 0);
        TextC(d, "Drag anywhere on screen; position is saved locally", dx + 10, dy + 64, 14, MUTED, 400, 0);
        ButtonC(d, "layout:reset", "Reset layout", dx + 8, dy + 8, 196, 34, writable, 0, NULL);
        ButtonC(d, "editor:close", "Back", dx + 212, dy + 8, 200, 34, !busy, 0, NULL);
    }
    else if (T2(editor))
    {
        d->layer = 20, d->group = "options";
        int random = tm_eqs(editor, "random");
        tv cats = ModelField("apply_categories");
        double total = random ? 8 : (double)tm_len(cats);
        double h = (random ? 136 : 104) + ceil(total / 2) * 36;
        Position(d, layout, 420, h, &dx, &dy, &side);
        Background(d, dx, dy, 420, h, NOLIMIT);
        TextC(d, random ? "RANDOMIZE EQUIPMENT" : "APPLY FROM THIS PRESET", dx + 10, dy + h - 28, 18, GOLD, 400, 0);
        if (!random) Text(d, has_selected ? selected_name : S("Select a saved preset"), dx + 10, dy + h - 52, 16, WHITE, 400, has_selected);
        tv fields = DK_CALLT(MODEL, "mask", random ? VG("random_fields") : (has_selected ? tm_gets(selected, "apply_fields") : selected), S(random ? "random" : "apply"));
        tv labels = ModelField("labels");
        for (double i = 1; i <= total; i++)
        {
            tv k = tm_geti(cats, i);
            double x = dx + 8 + tm_fmod_lua(i - 1, 2) * 204, y = dy + h - (random ? 66 : 90) - floor((i - 1) / 2) * 36;
            tv snapshot = random ? VG("current") : (has_selected ? tm_gets(selected, "loadout") : selected);
            tv ua = T2(snapshot) && T2(tm_gets(snapshot, "unavailable_fields")) ? tm_get(tm_gets(snapshot, "unavailable_fields"), k) : NIL;
            int unsupported = !random && T2(ua);
            int available = T2(snapshot) && !IsNull(snapshot) && !tm_isnil(tm_get(snapshot, k)) && !unsupported;
            int editable = !random && (tm_eqs(k, "primary") || tm_eqs(k, "title") || tm_eqs(k, "player_card") || tm_eqs(k, "vehicle_skins") ||
                                       tm_eqs(k, "body_type") || tm_eqs(k, "victory_pose") || tm_eqs(k, "voice_pack"));
            int on = T2(tm_get(fields, k));
            tv tip = NIL;
            if (!available)
                tip = S(unsupported ? "Unsupported slot excluded; equip a valid item and overwrite to include it"
                        : random    ? "Current equipment unavailable; check DiverKit.log"
                                    : "Not saved yet - overwrite this preset with current equipment");
            else if (random && tm_eqs(k, "stratagems"))
                tip = S("At most one support weapon and one backpack; a weapon with its own backpack uses both. Expendable weapons do not count toward these limits.");
            else if (tm_eqs(k, "vehicle_skins")) tip = S("Saved Hellpod, Pelican and vehicle paint schemes");
            Button(d, CAT(S("field:"), k), CAT(S(on ? "[x] " : "[ ] "), tm_get(labels, k)), x, y, editable ? 122 : 196, 30, writable && available, on, tip, 0, 0);
            if (editable)
                Button(d, CAT(S("choose:"), k), S("Choose"), x + 128, y, 68, 30, writable && has_selected, 0,
                       tm_eqs(k, "primary") ? S("Choose the saved weapon configuration from the Armory")
                                            : CAT(S("Choose an unlocked "), tm_get(labels, k), S(" for this preset")), 0, 0);
        }
        if (random)
        {
            ButtonC(d, "random:hide", T2(VG("hide_randomized")) ? "[x] Hide randomized loadout" : "[ ] Hide randomized loadout", dx + 8, dy + 68, 404, 30, writable,
                    T2(VG("hide_randomized")), "Hide the local equipment tiles after the next roll; uncheck to reveal");
            TextC(d, "Click Randomize all again to roll", dx + 10, dy + 46, 15, WHITE, 400, 0);
            ButtonC(d, "editor:close", "Close", dx + 8, dy + 8, 404, 30, !busy, 0, NULL);
        }
        else ButtonC(d, "editor:close", "Done", dx + 8, dy + 8, 404, 30, !busy, 0, NULL);
    }
    (void)self;
}

/* ---- Panel.new ------------------------------------------------------------------------------------------------------ */
static int Clear(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0);
    if (tm_truthy(tm_gets(self, "world")))
    {
        tv guis = tm_gets(self, "icon_guis");
        if (tm_truthy(guis)) TM_PAIRS(guis, k, g) tm_gui_destroy(g);
        if (tm_truthy(tm_gets(self, "gui"))) tm_gui_destroy(tm_gets(self, "gui"));
    }
    tm_sets(self, "icon_guis", tm_tab());
    tm_sets(self, "icon_error", NIL);
    tm_sets(self, "gui", NIL), tm_sets(self, "world", NIL), tm_sets(self, "signature", NIL);
    tm_sets(self, "hits", tm_tab());
    tm_sets(self, "regions", tm_tab());
    RET0();
}

static int Find(tv env, int argc, const tv* argv, tv* rets, int hit)
{
    tv self = ARG(0);
    double x = tm_num(ARG(1)), y = tm_num(ARG(2));
    tv regions = tm_gets(self, "regions");
    if (!tm_truthy(regions)) RET1(NIL);
    for (size_t i = tm_len(regions); i >= 1; i--)
    {
        tv r = tm_geti(regions, (double)i);
        double rx = Num(r, "x"), ry = Num(r, "y"), rw = Num(r, "w"), rh = Num(r, "h");
        if (x >= rx && x < rx + rw && y >= ry && y < ry + rh)
        {
            if (hit) RET1(tm_truthy(tm_gets(r, "enabled")) ? tm_gets(r, "key") : NIL);
            RET1(tm_gets(r, "key"));
        }
    }
    RET0();
}
static int Hit(tv env, int argc, const tv* argv, tv* rets) { return Find(env, argc, argv, rets, 1); }
static int Hover(tv env, int argc, const tv* argv, tv* rets) { return Find(env, argc, argv, rets, 0); }

TM_EXPORT(DK_Panel_new)
{
    tv self = tm_tab();
    tv cache = tm_tab(); /* signature_cache */
    tm_sets(self, "clear", tm_fn(Clear, NIL));
    tm_sets(self, "hit", tm_fn(Hit, NIL));
    tm_sets(self, "hover", tm_fn(Hover, NIL));
    tm_sets(self, "draw", tm_fn(Draw, cache));
    RET1(self);
}
