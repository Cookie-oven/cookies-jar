/* tm_gui.h: the original's retained Stingray screen GUIs, drawn into a transparent, click-through overlay window.
 *
 * Game thread: tm_gui_create/rect/text/destroy build retained primitive lists (malloc'd copies, no tv values);
 * tm_gui_present() publishes them, sorted by layer, when anything changed. Overlay thread: a WS_EX_LAYERED |
 * WS_EX_TRANSPARENT topmost tool window over the game's client area (the Vehicle Self-Destruct port's approach),
 * hidden while the game is not the foreground window, redrawn only when the published primitives, the window's size or
 * its position change. Text uses stb_truetype with FS Sinclair (the game's typeface, from the HellForge editor's
 * folder) or a Windows font; measuring and drawing share the same metrics.
 *
 * Text placement: a Gui.text position is the bottom-left of the line box, which is `size` pixels tall (the original
 * centres text with y + (h - size) / 2); the baseline sits the font's descent above it. text_extents returns
 * min = (0, 0) and max = (advance width, size) relative to the position. */
#include "tm_gui.h"
#include "tm_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#pragma GCC diagnostic ignored "-Wsign-compare"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "third/stb_truetype.h"
#pragma GCC diagnostic pop

/* ---- primitives ---------------------------------------------------------------------------------------------------- */
enum { P_RECT = 1, P_TEXT = 2, P_TRI = 3, P_IMG = 4 };
typedef struct Prim
{
    int type;
    double x, y, layer, w, h, size;
    double x2, y2, x3, y3; /* a triangle's other corners */
    uint32_t argb;
    char* text;
    int len;
    const tm_image* img; /* P_IMG: never freed, so frames may keep it */
} Prim;

typedef struct Gui
{
    int id, alive;
    Prim* p;
    int n, cap;
} Gui;

static Gui* guis;
static int nGuis, capGuis, nextId = 1;
static unsigned long version, published;

static Gui* Find(tv handle)
{
    if (handle.t != TV_RAW) return NULL;
    int id = *(int*)tm_rawp(handle);
    for (int i = 0; i < nGuis; i++)
        if (guis[i].id == id) return guis[i].alive ? &guis[i] : NULL;
    return NULL;
}

static tv Impl_create(void)
{
    if (nGuis == capGuis)
    {
        capGuis = capGuis ? capGuis * 2 : 16;
        guis = (Gui*)realloc(guis, sizeof(Gui) * (size_t)capGuis);
    }
    Gui* g = &guis[nGuis++];
    memset(g, 0, sizeof *g);
    g->id = nextId++;
    g->alive = 1;
    int* box = (int*)tm_raw_new(sizeof(int));
    *box = g->id;
    version++;
    return tm_rawv(box);
}

static void Impl_destroy(tv handle)
{
    Gui* g = Find(handle);
    if (!g) return;
    for (int i = 0; i < g->n; i++) free(g->p[i].text);
    free(g->p);
    int idx = (int)(g - guis);
    guis[idx] = guis[--nGuis];
    version++;
}

static int Impl_alive(tv handle) { return Find(handle) != NULL; }

static Prim* Add(Gui* g)
{
    if (g->n == g->cap)
    {
        g->cap = g->cap ? g->cap * 2 : 64;
        g->p = (Prim*)realloc(g->p, sizeof(Prim) * (size_t)g->cap);
    }
    Prim* p = &g->p[g->n++];
    memset(p, 0, sizeof *p);
    version++;
    return p;
}

ui_gui_trace_fn ui_gui_trace;

static void Impl_rect(tv handle, double x, double y, double layer, double w, double h, uint32_t argb)
{
    if (ui_gui_trace) ui_gui_trace(P_RECT, x, y, layer, w, h, 0, argb, NULL, 0);
    Gui* g = Find(handle);
    if (!g) return;
    Prim* p = Add(g);
    p->type = P_RECT, p->x = x, p->y = y, p->layer = layer, p->w = w, p->h = h, p->argb = argb;
}

static void Impl_text(tv handle, tv text, double size, double x, double y, double layer, uint32_t argb)
{
    tv s = tm_isstr(text) ? text : tm_tostring(text);
    if (ui_gui_trace) ui_gui_trace(P_TEXT, x, y, layer, 0, 0, size, argb, tm_cstr(s), (int)tm_slen(s));
    Gui* g = Find(handle);
    if (!g) return;
    Prim* p = Add(g);
    p->type = P_TEXT, p->x = x, p->y = y, p->layer = layer, p->size = size, p->argb = argb;
    p->len = (int)tm_slen(s);
    p->text = (char*)malloc((size_t)p->len + 1);
    memcpy(p->text, tm_cstr(s), (size_t)p->len + 1);
}

static void Impl_triangle(tv handle, double x1, double y1, double x2, double y2, double x3, double y3, double layer, uint32_t argb)
{
    if (ui_gui_trace) ui_gui_trace(P_TRI, x1, y1, layer, x2, y2, 0, argb, NULL, 0);
    Gui* g = Find(handle);
    if (!g) return;
    Prim* p = Add(g);
    p->type = P_TRI, p->x = x1, p->y = y1, p->x2 = x2, p->y2 = y2, p->x3 = x3, p->y3 = y3, p->layer = layer, p->argb = argb;
}

static int Impl_image(tv handle, const tm_image* img, double x, double y, double layer, double w, double h, uint32_t argb)
{
    if (!img || img->w < 1 || img->h < 1) return 0;
    if (ui_gui_trace) ui_gui_trace(P_IMG, x, y, layer, w, h, 0, argb, NULL, 0);
    Gui* g = Find(handle);
    if (!g) return 1;
    Prim* p = Add(g);
    p->type = P_IMG, p->x = x, p->y = y, p->layer = layer, p->w = w, p->h = h, p->argb = argb, p->img = img;
    return 1;
}

tm_image* tm_image_new(int w, int h)
{
    if (w < 1 || h < 1 || w > 8192 || h > 8192) return NULL;
#ifdef _WIN32
    tm_image* img = (tm_image*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(tm_image) + (size_t)w * (size_t)h * 4);
#else
    tm_image* img = (tm_image*)calloc(1, sizeof(tm_image) + (size_t)w * (size_t)h * 4);
#endif
    if (!img) return NULL;
    img->w = w, img->h = h;
    return img;
}

void tm_image_free(tm_image* img)
{
    if (!img) return;
#ifdef _WIN32
    HeapFree(GetProcessHeap(), 0, img);
#else
    free(img);
#endif
}

static int Impl_bitmap(tv gui, tv material, double x, double y, double layer, double w, double h, uint32_t argb)
{
    (void)gui, (void)material, (void)x, (void)y, (void)layer, (void)w, (void)h, (void)argb;
    return 0; /* game materials are drawn only by the game's renderer */
}

/* ---- the font ------------------------------------------------------------------------------------------------------ */
static stbtt_fontinfo font;
static unsigned char* fontData;
static int fontReady = -1; /* -1 not tried, 0 none, 1 ready */
static char fontFolder[1024];
static float fontAscent, fontDescent; /* per unit pixel height: ascent - descent = 1 */

static unsigned char* FontFileRead(const char* path, size_t* n)
{
#ifdef _WIN32
    wchar_t w[1100];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1100) <= 0) return NULL;
    FILE* f = _wfopen(w, L"rb");
#else
    FILE* f = fopen(path, "rb");
#endif
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0 || size > (32 << 20)) { fclose(f); return NULL; }
    unsigned char* b = (unsigned char*)malloc((size_t)size);
    if (fread(b, 1, (size_t)size, f) != (size_t)size) { fclose(f); free(b); return NULL; }
    fclose(f);
    *n = (size_t)size;
    return b;
}

static int TryFont(const char* path)
{
    size_t n;
    unsigned char* b = FontFileRead(path, &n);
    if (!b) return 0;
    if (!stbtt_InitFont(&font, b, stbtt_GetFontOffsetForIndex(b, 0))) { free(b); return 0; }
    fontData = b;
    int a, d, g;
    stbtt_GetFontVMetrics(&font, &a, &d, &g);
    float span = (float)(a - d);
    fontAscent = a / span, fontDescent = d / span;
    snprintf(ui_gui_font_path, sizeof ui_gui_font_path, "%s", path);
    return 1;
}
char ui_gui_font_path[1024];

static int Font(void)
{
    if (fontReady >= 0) return fontReady;
    fontReady = 0;
    const char* env = getenv("TM_FONT");
    if (env && TryFont(env)) return fontReady = 1;
    const char* names[] = {"fs-sinclair-medium.ttf", "fs-sinclair.ttf"};
    const char* dirs[] = {"%s/%s", "%s/../hellforge-editor/%s", "%s/../../hellforge-editor/%s", "%s/../../mods/hellforge-editor/%s"};
    if (fontFolder[0])
        for (int d = 0; d < 4; d++)
            for (int i = 0; i < 2; i++)
            {
                char p[1200];
                snprintf(p, sizeof p, dirs[d], fontFolder, names[i]);
                if (TryFont(p)) return fontReady = 1;
            }
#ifdef _WIN32
    char win[MAX_PATH];
    UINT n = GetWindowsDirectoryA(win, MAX_PATH);
    if (n && n < MAX_PATH)
    {
        const char* sys[] = {"bahnschrift.ttf", "arialbd.ttf", "arial.ttf", "segoeui.ttf"};
        for (int i = 0; i < 4; i++)
        {
            char p[MAX_PATH + 64];
            snprintf(p, sizeof p, "%s\\Fonts\\%s", win, sys[i]);
            if (TryFont(p)) return fontReady = 1;
        }
    }
#endif
    return fontReady;
}

static int Utf8Next(const unsigned char** s, const unsigned char* end)
{
    const unsigned char* p = *s;
    int c = *p++;
    if (c >= 0xC0 && c < 0xE0 && p < end) c = ((c & 31) << 6) | (*p++ & 63);
    else if (c >= 0xE0 && c < 0xF0 && p + 1 < end) { c = ((c & 15) << 12) | ((p[0] & 63) << 6) | (p[1] & 63); p += 2; }
    else if (c >= 0xF0 && p + 2 < end) { c = ((c & 7) << 18) | ((p[0] & 63) << 12) | ((p[1] & 63) << 6) | (p[2] & 63); p += 3; }
    *s = p;
    return c;
}

/* advance width of text at pixel height size (thread-safe: reads the font only) */
static double Advance(const char* text, int len, double size)
{
    if (Font() != 1 || size <= 0) return len * size * 0.5;
    float scale = stbtt_ScaleForPixelHeight(&font, (float)size);
    const unsigned char* p = (const unsigned char*)text;
    const unsigned char* end = p + len;
    double x = 0;
    int prev = 0;
    while (p < end)
    {
        int c = Utf8Next(&p, end);
        int g = stbtt_FindGlyphIndex(&font, c);
        if (prev) x += scale * stbtt_GetGlyphKernAdvance(&font, prev, g);
        int adv, lsb;
        stbtt_GetGlyphHMetrics(&font, g, &adv, &lsb);
        x += scale * adv;
        prev = g;
    }
    return x;
}

ui_text_measure_fn ui_text_measure; /* tests replace the measurement */

static void Impl_text_extents(tv text, double size, double* min_x, double* min_y, double* max_x, double* max_y)
{
    tv s = tm_isstr(text) ? text : tm_tostring(text);
    double w = ui_text_measure ? ui_text_measure(tm_cstr(s), (int)tm_slen(s), size) : Advance(tm_cstr(s), (int)tm_slen(s), size);
    if (min_x) *min_x = 0;
    if (min_y) *min_y = 0;
    if (max_x) *max_x = w;
    if (max_y) *max_y = size;
}

/* ---- the window and resolution ------------------------------------------------------------------------------------- */
#ifdef _WIN32
static HWND overlay;
static volatile HWND gameWindow;

typedef struct FindW { DWORD pid; HWND best; LONG area; } FindW;
static BOOL CALLBACK FindProc(HWND w, LPARAM l)
{
    FindW* f = (FindW*)l;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != f->pid || w == overlay || !IsWindowVisible(w) || IsIconic(w)) return TRUE;
    RECT r;
    if (!GetClientRect(w, &r)) return TRUE;
    LONG area = (r.right - r.left) * (r.bottom - r.top);
    if (area > f->area) f->area = area, f->best = w;
    return TRUE;
}
static HWND GameWindow(void)
{
    HWND g = gameWindow;
    if (g && IsWindow(g) && IsWindowVisible(g)) return g;
    /* the foreground window of this process first (what the original's input sampled), else its largest */
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) GetWindowThreadProcessId(fg, &pid);
    if (fg && pid == GetCurrentProcessId() && fg != overlay) return gameWindow = fg;
    FindW f = {GetCurrentProcessId(), NULL, 0};
    EnumWindows(FindProc, (LPARAM)&f);
    return gameWindow = f.best;
}
#endif

ui_resolution_fn ui_test_resolution;

static void Impl_resolution(double* w, double* h)
{
    *w = 0, *h = 0;
    if (ui_test_resolution) { ui_test_resolution(w, h); return; }
#ifdef _WIN32
    HWND g = GameWindow();
    RECT rc;
    if (g && GetClientRect(g, &rc)) *w = rc.right - rc.left, *h = rc.bottom - rc.top;
#endif
}

/* ---- publishing ---------------------------------------------------------------------------------------------------- */
typedef struct Frame
{
    Prim* p; /* sorted by layer; text copied */
    int n;
    unsigned long version;
} Frame;

#ifdef _WIN32
static CRITICAL_SECTION lock;
static HANDLE wake;
static volatile LONG running, stopping;
#endif
static Frame shared;

static void FreeFrame(Frame* f)
{
    for (int i = 0; i < f->n; i++) free(f->p[i].text);
    free(f->p);
    f->p = NULL, f->n = 0;
}

static Frame Snapshot(void)
{
    Frame f = {0};
    int total = 0;
    for (int i = 0; i < nGuis; i++) total += guis[i].n;
    if (!total) { f.version = version; return f; }
    Prim** order = (Prim**)malloc(sizeof(Prim*) * (size_t)total);
    /* stable order: gui creation order (ids rise), then primitive order */
    int k = 0;
    int* idx = (int*)malloc(sizeof(int) * (size_t)nGuis);
    for (int i = 0; i < nGuis; i++) idx[i] = i;
    for (int i = 1; i < nGuis; i++)
        for (int j = i; j > 0 && guis[idx[j - 1]].id > guis[idx[j]].id; j--) { int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t; }
    for (int i = 0; i < nGuis; i++)
        for (int j = 0; j < guis[idx[i]].n; j++) order[k++] = &guis[idx[i]].p[j];
    free(idx);
    /* stable sort by layer (pointer order equals insertion order only within a gui, so use an index sort) */
    for (int i = 1; i < total; i++)
    {
        Prim* v = order[i];
        int j = i;
        while (j > 0 && order[j - 1]->layer > v->layer) { order[j] = order[j - 1]; j--; }
        order[j] = v;
    }
    f.p = (Prim*)malloc(sizeof(Prim) * (size_t)total);
    for (int i = 0; i < total; i++)
    {
        f.p[i] = *order[i];
        if (order[i]->text)
        {
            f.p[i].text = (char*)malloc((size_t)order[i]->len + 1);
            memcpy(f.p[i].text, order[i]->text, (size_t)order[i]->len + 1);
        }
    }
    f.n = total;
    f.version = version;
    free(order);
    return f;
}

static void Impl_present(void)
{
    if (published == version) return;
    published = version;
#ifdef _WIN32
    if (!running) return;
    Frame f = Snapshot();
    EnterCriticalSection(&lock);
    Frame old = shared;
    shared = f;
    LeaveCriticalSection(&lock);
    FreeFrame(&old);
    SetEvent(wake);
#else
    Frame f = Snapshot();
    Frame old = shared;
    shared = f;
    FreeFrame(&old);
#endif
}

/* ---- rasterising --------------------------------------------------------------------------------------------------- */
typedef struct Canvas { int w, h; uint32_t* px; } Canvas; /* BGRA premultiplied, top-down */

static void Over(uint32_t* d, float a, float r, float g, float b)
{
    uint32_t v = *d;
    float k = 1 - a;
    int nb = (int)(b + (float)(v & 255) * k + 0.5f), ng = (int)(g + (float)((v >> 8) & 255) * k + 0.5f);
    int nr = (int)(r + (float)((v >> 16) & 255) * k + 0.5f), na = (int)(a * 255 + (float)(v >> 24) * k + 0.5f);
    if (nb > 255) nb = 255;
    if (ng > 255) ng = 255;
    if (nr > 255) nr = 255;
    if (na > 255) na = 255;
    *d = (uint32_t)nb | ((uint32_t)ng << 8) | ((uint32_t)nr << 16) | ((uint32_t)na << 24);
}

static void PaintRect(Canvas* c, const Prim* p)
{
    float A = (float)((p->argb >> 24) & 255) / 255.0f;
    if (A <= 0) return;
    float R = (float)((p->argb >> 16) & 255) * A, G = (float)((p->argb >> 8) & 255) * A, Bc = (float)(p->argb & 255) * A;
    double top = c->h - (p->y + p->h), bottom = c->h - p->y;
    int x0 = (int)floor(p->x + 0.5), x1 = (int)floor(p->x + p->w + 0.5);
    int y0 = (int)floor(top + 0.5), y1 = (int)floor(bottom + 0.5);
    if (x1 == x0 && p->w > 0) x1 = x0 + 1; /* hairlines stay visible */
    if (y1 == y0 && p->h > 0) y1 = y0 + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->w) x1 = c->w;
    if (y1 > c->h) y1 = c->h;
    for (int y = y0; y < y1; y++)
    {
        uint32_t* row = c->px + (size_t)y * (size_t)c->w;
        for (int x = x0; x < x1; x++) Over(&row[x], A, R, G, Bc);
    }
}

/* a filled triangle, 4 samples per pixel */
static void PaintTri(Canvas* c, const Prim* p)
{
    float A = (float)((p->argb >> 24) & 255) / 255.0f;
    if (A <= 0) return;
    float R = (float)((p->argb >> 16) & 255), G = (float)((p->argb >> 8) & 255), Bc = (float)(p->argb & 255);
    double ax = p->x, ay = c->h - p->y, bx = p->x2, by = c->h - p->y2, cx = p->x3, cy = c->h - p->y3;
    double area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    if (area == 0) return;
    double minx = fmin(ax, fmin(bx, cx)), maxx = fmax(ax, fmax(bx, cx)), miny = fmin(ay, fmin(by, cy)), maxy = fmax(ay, fmax(by, cy));
    int x0 = (int)floor(minx), x1 = (int)ceil(maxx), y0 = (int)floor(miny), y1 = (int)ceil(maxy);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->w) x1 = c->w;
    if (y1 > c->h) y1 = c->h;
    static const double off[4][2] = {{0.25, 0.25}, {0.75, 0.25}, {0.25, 0.75}, {0.75, 0.75}};
    for (int y = y0; y < y1; y++)
    {
        uint32_t* row = c->px + (size_t)y * (size_t)c->w;
        for (int x = x0; x < x1; x++)
        {
            int in = 0;
            for (int k = 0; k < 4; k++)
            {
                double px = x + off[k][0], py = y + off[k][1];
                double w0 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
                double w1 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
                double w2 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
                if (area > 0 ? (w0 >= 0 && w1 >= 0 && w2 >= 0) : (w0 <= 0 && w1 <= 0 && w2 <= 0)) in++;
            }
            if (!in) continue;
            float a = A * (float)in / 4.0f;
            Over(&row[x], a, R * a, G * a, Bc * a);
        }
    }
}

/* an image scaled into its rectangle (bilinear), tinted by the colour */
static void PaintImage(Canvas* c, const Prim* p)
{
    const tm_image* img = p->img;
    float A = (float)((p->argb >> 24) & 255) / 255.0f;
    if (A <= 0 || p->w <= 0 || p->h <= 0) return;
    float tr = (float)((p->argb >> 16) & 255) / 255.0f, tg = (float)((p->argb >> 8) & 255) / 255.0f, tb = (float)(p->argb & 255) / 255.0f;
    double top = c->h - (p->y + p->h), left = p->x;
    int x0 = (int)floor(left), x1 = (int)ceil(left + p->w), y0 = (int)floor(top), y1 = (int)ceil(top + p->h);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->w) x1 = c->w;
    if (y1 > c->h) y1 = c->h;
    double sx = img->w / p->w, sy = img->h / p->h;
    for (int y = y0; y < y1; y++)
    {
        double fy = (y + 0.5 - top) * sy - 0.5;
        if (fy < -0.5 || fy > img->h - 0.5) continue;
        int iy = (int)floor(fy);
        float wy = (float)(fy - iy);
        int ya = iy < 0 ? 0 : iy, yb = iy + 1 >= img->h ? img->h - 1 : iy + 1;
        uint32_t* row = c->px + (size_t)y * (size_t)c->w;
        for (int x = x0; x < x1; x++)
        {
            double fx = (x + 0.5 - left) * sx - 0.5;
            if (fx < -0.5 || fx > img->w - 0.5) continue;
            int ix = (int)floor(fx);
            float wx = (float)(fx - ix);
            int xa = ix < 0 ? 0 : ix, xb = ix + 1 >= img->w ? img->w - 1 : ix + 1;
            uint32_t q[4] = {img->px[(size_t)ya * img->w + xa], img->px[(size_t)ya * img->w + xb], img->px[(size_t)yb * img->w + xa],
                             img->px[(size_t)yb * img->w + xb]};
            float k[4] = {(1 - wx) * (1 - wy), wx * (1 - wy), (1 - wx) * wy, wx * wy};
            float a = 0, r = 0, g = 0, b = 0;
            for (int i = 0; i < 4; i++)
            {
                b += k[i] * (float)(q[i] & 255), g += k[i] * (float)((q[i] >> 8) & 255), r += k[i] * (float)((q[i] >> 16) & 255);
                a += k[i] * (float)(q[i] >> 24);
            }
            a = a / 255.0f * A;
            if (a <= 0.002f) continue;
            Over(&row[x], a, r * tr * A, g * tg * A, b * tb * A);
        }
    }
}

static void PaintText(Canvas* c, const Prim* p)
{
    if (Font() != 1 || p->size <= 0.5 || !p->text) return;
    float A = (float)((p->argb >> 24) & 255) / 255.0f;
    if (A <= 0) return;
    float R = (float)((p->argb >> 16) & 255), G = (float)((p->argb >> 8) & 255), Bc = (float)(p->argb & 255);
    float scale = stbtt_ScaleForPixelHeight(&font, (float)p->size);
    double baseline = c->h - (p->y - fontDescent * p->size); /* screen y of the baseline */
    double x = p->x;
    const unsigned char* s = (const unsigned char*)p->text;
    const unsigned char* end = s + p->len;
    int prev = 0;
    while (s < end)
    {
        int ch = Utf8Next(&s, end);
        int g = stbtt_FindGlyphIndex(&font, ch);
        if (prev) x += scale * stbtt_GetGlyphKernAdvance(&font, prev, g);
        int adv, lsb;
        stbtt_GetGlyphHMetrics(&font, g, &adv, &lsb);
        float fx = (float)(x - floor(x));
        float fy = (float)(baseline - floor(baseline));
        int w, h, ox, oy;
        unsigned char* bm = stbtt_GetGlyphBitmapSubpixel(&font, scale, scale, fx, fy, g, &w, &h, &ox, &oy);
        if (bm)
        {
            int left = (int)floor(x) + ox, topy = (int)floor(baseline) + oy;
            for (int yy = 0; yy < h; yy++)
            {
                int py = topy + yy;
                if (py < 0 || py >= c->h) continue;
                uint32_t* row = c->px + (size_t)py * (size_t)c->w;
                for (int xx = 0; xx < w; xx++)
                {
                    int px = left + xx;
                    unsigned char v = bm[yy * w + xx];
                    if (!v || px < 0 || px >= c->w) continue;
                    float a = A * v / 255.0f;
                    Over(&row[px], a, R * a, G * a, Bc * a);
                }
            }
            stbtt_FreeBitmap(bm, NULL);
        }
        x += scale * adv;
        prev = g;
    }
}

static void Render(Canvas* c, const Frame* f)
{
    memset(c->px, 0, (size_t)c->w * (size_t)c->h * 4);
    for (int i = 0; i < f->n; i++)
    {
        if (f->p[i].type == P_RECT) PaintRect(c, &f->p[i]);
        else if (f->p[i].type == P_TRI) PaintTri(c, &f->p[i]);
        else if (f->p[i].type == P_IMG) PaintImage(c, &f->p[i]);
        else PaintText(c, &f->p[i]);
    }
}

/* offline: draw everything published into pixels (BGRA premultiplied, top-down) */
int ui_gui_render(uint32_t* pixels, int w, int h)
{
    Frame f = Snapshot();
    Canvas c = {w, h, pixels};
    Render(&c, &f);
    int n = f.n;
    FreeFrame(&f);
    return n;
}

void ui_gui_reset(void)
{
    while (nGuis) { Gui* g = &guis[0]; for (int i = 0; i < g->n; i++) free(g->p[i].text); free(g->p); guis[0] = guis[--nGuis]; }
    version++;
}

/* ---- the overlay thread -------------------------------------------------------------------------------------------- */
#ifdef _WIN32
typedef HDC(WINAPI* CreateCompatibleDCFn)(HDC);
typedef HBITMAP(WINAPI* CreateDIBSectionFn)(HDC, const BITMAPINFO*, UINT, void**, HANDLE, DWORD);
typedef HGDIOBJ(WINAPI* SelectObjectFn)(HDC, HGDIOBJ);
typedef BOOL(WINAPI* DeleteObjectFn)(HGDIOBJ);
typedef BOOL(WINAPI* DeleteDCFn)(HDC);
typedef BOOL(WINAPI* GdiFlushFn)(void);
static struct { CreateCompatibleDCFn CreateCompatibleDC; CreateDIBSectionFn CreateDIBSection; SelectObjectFn SelectObject;
    DeleteObjectFn DeleteObject; DeleteDCFn DeleteDC; GdiFlushFn GdiFlush; } Gdi;

static int LoadGdi(void)
{
    HMODULE m = LoadLibraryW(L"gdi32.dll");
    if (!m) return 0;
#define GET(n) if (!(Gdi.n = (n##Fn)(void*)GetProcAddress(m, #n))) return 0
    GET(CreateCompatibleDC); GET(CreateDIBSection); GET(SelectObject); GET(DeleteObject); GET(DeleteDC); GET(GdiFlush);
#undef GET
    return 1;
}

static LRESULT CALLBACK OverlayProc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(w, m, a, b);
}

static DWORD WINAPI OverlayThread(void* unused)
{
    (void)unused;
    if (!LoadGdi()) { tm_log("transmog overlay: gdi32 is unavailable; nothing is drawn"); return 0; }
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = OverlayProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"HD2TransmogOverlay";
    RegisterClassExW(&wc);
    overlay = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        wc.lpszClassName, L"HD2 Transmog", WS_POPUP, 0, 0, 1, 1, NULL, NULL, wc.hInstance, NULL);
    if (!overlay) { tm_log("transmog overlay: the window could not be made (%lu)", GetLastError()); return 0; }
    HDC screen = GetDC(NULL), mem = Gdi.CreateCompatibleDC(screen);
    ReleaseDC(NULL, screen);
    HBITMAP bitmap = NULL;
    uint32_t* bits = NULL;
    int bw = 0, bh = 0, shown = 0, logged = 0;
    unsigned long copiedVersion = (unsigned long)-1;
    int painted = 0;
    POINT drawnAt = {0, 0};
    Frame local = {0};
    while (!stopping)
    {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        EnterCriticalSection(&lock);
        int changed = shared.version != copiedVersion;
        if (changed)
        {
            copiedVersion = shared.version;
            painted = 0;
            FreeFrame(&local);
            local.n = shared.n;
            local.version = shared.version;
            local.p = shared.n ? (Prim*)malloc(sizeof(Prim) * (size_t)shared.n) : NULL;
            for (int i = 0; i < shared.n; i++)
            {
                local.p[i] = shared.p[i];
                if (shared.p[i].text)
                {
                    local.p[i].text = (char*)malloc((size_t)shared.p[i].len + 1);
                    memcpy(local.p[i].text, shared.p[i].text, (size_t)shared.p[i].len + 1);
                }
            }
        }
        LeaveCriticalSection(&lock);
        HWND gw = local.n ? GameWindow() : NULL;
        RECT rc;
        POINT origin = {0, 0};
        int visible = gw && GetForegroundWindow() == gw && GetClientRect(gw, &rc) && ClientToScreen(gw, &origin) && rc.right > 0 && rc.bottom > 0;
        if (!visible)
        {
            if (shown) { ShowWindow(overlay, SW_HIDE); shown = 0; }
            painted = 0; /* redraw when shown again */
            MsgWaitForMultipleObjects(1, &wake, FALSE, local.n ? 100 : 250, QS_ALLINPUT);
            continue;
        }
        int w = rc.right, h = rc.bottom;
        int moved = origin.x != drawnAt.x || origin.y != drawnAt.y || w != bw || h != bh;
        if (!painted || moved)
        {
            if (w != bw || h != bh)
            {
                if (bitmap) Gdi.DeleteObject(bitmap);
                BITMAPINFO bi;
                memset(&bi, 0, sizeof bi);
                bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER), bi.bmiHeader.biWidth = w, bi.bmiHeader.biHeight = -h;
                bi.bmiHeader.biPlanes = 1, bi.bmiHeader.biBitCount = 32, bi.bmiHeader.biCompression = BI_RGB;
                bitmap = Gdi.CreateDIBSection(mem, &bi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
                if (!bitmap) { bw = bh = 0; MsgWaitForMultipleObjects(0, NULL, FALSE, 200, QS_ALLINPUT); continue; }
                Gdi.SelectObject(mem, bitmap);
                bw = w, bh = h;
            }
            Canvas c = {w, h, bits};
            Render(&c, &local);
            Gdi.GdiFlush();
            POINT zero = {0, 0};
            SIZE size = {w, h};
            BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            if (!UpdateLayeredWindow(overlay, NULL, &origin, &size, mem, &zero, 0, &blend, ULW_ALPHA) && !logged)
            {
                logged = 1;
                tm_log("transmog overlay: drawing failed (%lu)", GetLastError());
            }
            painted = 1;
            drawnAt = origin;
        }
        if (!shown)
        {
            SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            shown = 1;
        }
        MsgWaitForMultipleObjects(1, &wake, FALSE, 50, QS_ALLINPUT);
    }
    FreeFrame(&local);
    if (bitmap) Gdi.DeleteObject(bitmap);
    Gdi.DeleteDC(mem);
    DestroyWindow(overlay);
    return 0;
}
#endif

static void Impl_start(const char* font_folder)
{
    if (font_folder) snprintf(fontFolder, sizeof fontFolder, "%s", font_folder);
    if (Font() == 1) tm_log("transmog overlay: font %s", ui_gui_font_path);
    else tm_log("transmog overlay: no font found; text is not drawn");
#ifdef _WIN32
    if (running) return;
    InitializeCriticalSection(&lock);
    wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    running = 1;
    HANDLE t = CreateThread(NULL, 0, OverlayThread, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else { running = 0; tm_log("transmog overlay: the display thread could not start"); }
#endif
}

static void Impl_stop(void)
{
#ifdef _WIN32
    stopping = 1;
    if (wake) SetEvent(wake);
#endif
}

/* ---- one overlay per process ---------------------------------------------------------------------------------------- */
/* Every mod DLL using the shared runtime draws through the first one that started its overlay, so all GUIs share one
 * window and one layer order, as the original's GUIs shared the game's renderer. */
typedef struct GuiVt
{
    int version;
    tv (*create)(void);
    void (*destroy)(tv);
    int (*alive)(tv);
    void (*rect)(tv, double, double, double, double, double, uint32_t);
    void (*text)(tv, tv, double, double, double, double, uint32_t);
    void (*text_extents)(tv, double, double*, double*, double*, double*);
    int (*bitmap)(tv, tv, double, double, double, double, double, uint32_t);
    void (*resolution)(double*, double*);
    void (*triangle)(tv, double, double, double, double, double, double, double, uint32_t);
    void (*present)(void);
    /* version 2 */
    int (*image)(tv, const tm_image*, double, double, double, double, double, uint32_t);
} GuiVt;
static const GuiVt kOwn = {2, Impl_create, Impl_destroy, Impl_alive, Impl_rect, Impl_text, Impl_text_extents, Impl_bitmap,
                           Impl_resolution, Impl_triangle, Impl_present, Impl_image};
static const GuiVt* Vt(void)
{
    if (tmi_S && tmi_S->gui && ((const GuiVt*)tmi_S->gui)->version >= 1) return (const GuiVt*)tmi_S->gui;
    return &kOwn;
}
tv tm_gui_create(void) { return Vt()->create(); }
void tm_gui_destroy(tv gui) { Vt()->destroy(gui); }
int tm_gui_alive(tv gui) { return Vt()->alive(gui); }
void tm_gui_rect(tv gui, double x, double y, double layer, double w, double h, uint32_t argb) { Vt()->rect(gui, x, y, layer, w, h, argb); }
void tm_gui_text(tv gui, tv text, double size, double x, double y, double layer, uint32_t argb) { Vt()->text(gui, text, size, x, y, layer, argb); }
void tm_gui_text_extents(tv text, double size, double* a, double* b, double* c, double* d) { Vt()->text_extents(text, size, a, b, c, d); }
int tm_gui_bitmap(tv gui, tv material, double x, double y, double layer, double w, double h, uint32_t argb) { return Vt()->bitmap(gui, material, x, y, layer, w, h, argb); }
void tm_gui_resolution(double* w, double* h) { Vt()->resolution(w, h); }
void tm_gui_triangle(tv gui, double x1, double y1, double x2, double y2, double x3, double y3, double layer, uint32_t argb) { Vt()->triangle(gui, x1, y1, x2, y2, x3, y3, layer, argb); }
void tm_gui_present(void) { Vt()->present(); }
int tm_gui_image(tv gui, const tm_image* img, double x, double y, double layer, double w, double h, uint32_t argb)
{
    const GuiVt* vt = Vt();
    return vt->version >= 2 && vt->image ? vt->image(gui, img, x, y, layer, w, h, argb) : 0;
}
int tm_gui_provider(void) { return Vt() == &kOwn; }
void tm_gui_start(const char* font_folder)
{
    tmi_attach();
    if (tmi_S->gui && tmi_S->gui != (const void*)&kOwn) { tm_log("overlay: drawing through the overlay another mod started"); return; }
    tmi_S->gui = &kOwn;
    Impl_start(font_folder);
}
void tm_gui_stop(void) { if (Vt() == &kOwn) Impl_stop(); }
