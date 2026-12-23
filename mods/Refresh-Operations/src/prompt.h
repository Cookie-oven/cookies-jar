/* Refresh Operations: the F6 prompt (the Lua's render()), as Cookie Overlay shapes.
 * The Lua drew in the game's GUI space (Stingray: (0, 0) bottom left, y up) from the difficulty bar's position; the
 * overlay draws in back-buffer pixels from the top left. RO_PROMPT_Y_UP 0 if the prompt shows mirrored (log line
 * "prompt drawn at ..." has the numbers). */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "cookie_overlay.h"

#ifndef RO_PROMPT_Y_UP
#define RO_PROMPT_Y_UP 1
#endif

typedef struct RoBox { float x, y, w, h, scale; } RoBox;

#define RO_RED 0xFFFF372Du     /* Color(255, 255, 55, 45) */
#define RO_FILL 0xEB140505u    /* Color(235, 20, 5, 5) */
#define RO_STRIPE 0x37BE2D23u  /* Color(55, 190, 45, 35) */
#define RO_WHITE 0xFFE0E1DCu   /* Color(255, 224, 225, 220) */
#define RO_INK 0xFF0F0F0Fu     /* Color(255, 15, 15, 15) */

/* The Lua's ui.stripe clip: keep the side of the line x + y = limit (above: >=, else <=). */
static int RoClip(float in[][2], int n, float limit, int above, float out[][2])
{
    int m = 0;
    for (int i = 0; i < n; i++)
    {
        const float* cur = in[i];
        const float* prev = in[(i + n - 1) % n];
        float a = prev[0] + prev[1] - limit, b = cur[0] + cur[1] - limit;
        int ia = above ? a >= 0 : a <= 0, ib = above ? b >= 0 : b <= 0;
        if (ia != ib)
        {
            float t = a / (a - b);
            out[m][0] = prev[0] + (cur[0] - prev[0]) * t;
            out[m][1] = prev[1] + (cur[1] - prev[1]) * t;
            m++;
        }
        if (ib) { out[m][0] = cur[0]; out[m][1] = cur[1]; m++; }
    }
    return m;
}

typedef struct RoOut { CoShape* shapes; uint32_t n, max; float screenH; } RoOut;

static float RoY(const RoOut* o, float y, float h) { return RO_PROMPT_Y_UP ? o->screenH - (y + h) : y; }

static void RoRect(RoOut* o, float x, float y, float w, float h, uint32_t color)
{
    if (o->n >= o->max) return;
    CoShape* s = &o->shapes[o->n++];
    memset(s, 0, sizeof *s);
    s->kind = CO_RECT; s->color = color;
    s->x = x; s->y = RoY(o, y, h); s->w = w; s->h = h;
}

static void RoTriangle(RoOut* o, const float a[2], const float b[2], const float c[2], uint32_t color)
{
    if (o->n >= o->max) return;
    CoShape* s = &o->shapes[o->n++];
    memset(s, 0, sizeof *s);
    s->kind = CO_TRIANGLE; s->color = color;
    s->x = a[0]; s->y = RoY(o, a[1], 0); s->x2 = b[0]; s->y2 = RoY(o, b[1], 0); s->x3 = c[0]; s->y3 = RoY(o, c[1], 0);
}

static void RoText(RoOut* o, float x, float y, float w, float h, float size, uint32_t flags, uint32_t color, const char* text)
{
    if (o->n >= o->max) return;
    CoShape* s = &o->shapes[o->n++];
    memset(s, 0, sizeof *s);
    s->kind = CO_TEXT; s->color = color; s->flags = flags; s->size = size;
    s->x = x; s->y = RoY(o, y, h); s->w = w; s->h = h;
    snprintf(s->text, sizeof s->text, "%s", text);
}

/* The prompt for a box in GUI space: red frame, dark fill, clipped diagonal stripes, the F6 keycap and the label. */
static uint32_t RoBuildPrompt(RoBox box, float screenH, const char* label, CoShape* shapes, uint32_t max)
{
    RoOut o = {shapes, 0, max, screenH};
    float k = box.scale, border = 2 * k;
    RoRect(&o, box.x, box.y, box.w, box.h, RO_RED);
    RoRect(&o, box.x + border, box.y + border, box.w - 2 * border, box.h - 2 * border, RO_FILL);
    float iw = box.w - 2 * border, ih = box.h - 2 * border;
    for (float offset = 0; offset <= iw + ih && 8 * k > 0.5f; offset += 8 * k)
    {
        float rect[4][2] = {{0, 0}, {iw, 0}, {iw, ih}, {0, ih}}, a[8][2], b[8][2];
        int na = RoClip(rect, 4, offset, 1, a);
        int nb = na > 0 ? RoClip(a, na, offset + 1.5f * k, 0, b) : 0;
        for (int i = 0; i < nb; i++) { b[i][0] += box.x + border; b[i][1] += box.y + border; }
        for (int i = 1; i + 1 < nb; i++) RoTriangle(&o, b[0], b[i], b[i + 1], RO_STRIPE);
    }
    float capX = box.x + 20 * k, capY = box.y + 12 * k, capW = 34 * k, capH = 26 * k, corner = 2 * k;
    RoRect(&o, capX + corner, capY, capW - 2 * corner, capH, RO_WHITE);  /* two rectangles: a keycap's cut corners */
    RoRect(&o, capX, capY + corner, capW, capH - 2 * corner, RO_WHITE);
    RoRect(&o, capX, capY - 4 * k, capW, 2 * k, RO_WHITE);
    RoText(&o, capX, capY, capW, capH, 22 * k, CO_CENTER_X | CO_CENTER_Y, RO_INK, "F6");
    RoText(&o, box.x + 68 * k, box.y, box.w - 82 * k, box.h, 22 * k, CO_CENTER_Y | CO_FIT, RO_RED, label);
    return o.n;
}
