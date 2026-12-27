/* MG-93 Auditor 0.6.7: the lock frame turns red instead of vanishing while the gun does not point along the camera (Cookie, 12-27: "you can
 * see the gun coming back in as it regains lock capability"; the rules and the look: port\lock-frame-red\SPEC.md, row C).
 * Display only: no lock is taken, kept or lost differently. Pure, tested offline (port\smart-lmg-model\game\test_frame.c).
 *   - red after 0.08 s out (the last good frame stays that long), and only while red says something: see AdFrameStep;
 *   - the circle: the gun's own direction in the picture, held to the frame's edge; back in, it runs to the middle and fades. */
#pragma once
#include "ad_logic.h"

/* the Helldiver's machine 4D1C334D294DFA97, states as offsets in its data (animlab sm.py), beside AD_L9_IDLE / AD_L10_IDLE */
static inline int AdBodyFree(uint32_t l0, uint32_t l8, uint32_t l9, uint32_t l10)
{
    if (l0 == 0x16630u || l0 == 0x173E0u || l0 == 0x18620u || l0 == 0x18CA8u) return 0;        /* layer 0, states 72 75 78 79: every state "sprint" leads to */
    if (l8 != 0xA6E60u) return 0;                                                               /* layer 8 state 0: no climb, jump, dive, fall, emote */
    if (l9 != 0x281D80u) return 0;                                                              /* layer 9 state 235: no throw, no melee */
    return l10 == 0x859BC0u || l10 == 0x4A8050u;                                                /* layer 10 states 585, 199 (prone): not reloading, drawing, calling in */
}

typedef struct AdFrame { float out, back; int shown, red, run; } AdFrame;     /* out: s since gun and camera agreed; run: the circle runs to the middle */
typedef struct AdFrameOut { int show; float gx, gy, ga; } AdFrameOut;                   /* show: 0 nothing, 1 the frame's own colour, 2 red, 3 the last good one again; the circle: place, 0..1 */

/* where the gun points in the picture, units from the middle (y down), drawn back along its line to the frame's edge: behind the camera too,
 * so it waits on the side of the shorter turn. 0: a number is none */
static inline int AdFrameCircle(const HyView* v, const float gun[3], float halfW, float halfH, float* x, float* y)
{
    float r = HyDot(gun, v->right), d = -HyDot(gun, v->up), z = HyDot(gun, v->fwd), edge = 1e9f, s;
    if (!HyFinite3(gun) || !isfinite(r) || !isfinite(d) || !isfinite(z)) return 0;
    if (fabsf(r) < 1e-4f && fabsf(d) < 1e-4f) { if (z > 0) { *x = *y = 0; return 1; } r = 1e-4f; }      /* straight back at the camera: either side */
    if (fabsf(r) > 1e-6f) edge = halfW / fabsf(r);
    if (fabsf(d) > 1e-6f && halfH / fabsf(d) < edge) edge = halfH / fabsf(d);
    s = z > 1e-3f && v->k / z < edge ? v->k / z : edge;
    *x = r * s; *y = d * s;
    return isfinite(*x) && isfinite(*y);
}
/* once an update. agree: the gun points along the camera; may: the body is free, and the picture is known; doing: aiming or firing.
 * x, y: AdFrameCircle's. Out: red only while aiming or firing, or `linger` s after the two last agreed */
static inline AdFrameOut AdFrameStep(AdFrame* f, int agree, int may, int doing, float x, float y, float dt, float hold, float linger)
{
    AdFrameOut o = {0, x, y, 0};
    if (agree)
    {
        if (f->red) { f->red = 0; f->run = 1; f->back = 0; }
        f->out = 0; f->shown = 1; o.show = 1;
        if (f->run)
        {
            /* a hip hold need not rest in the exact middle: gone after 1.3 s at the latest */
            f->back += dt; o.ga = fminf(1.0f, sqrtf(x * x + y * y) / 28.0f) * fminf(1.0f, fmaxf(0.0f, (1.3f - f->back) / 0.3f));
            if (!(o.ga > 0.05f)) { o.ga = 0; f->run = 0; }
        }
        return o;
    }
    f->out += dt;
    if (may && !f->red && f->shown && f->out <= hold) { o.show = 3; return o; }
    f->shown = 0; f->run = 0;
    f->red = may && f->out < 1e6f && (doing || f->out < linger);
    if (f->red) { o.show = 2; o.ga = 1; }
    return o;
}
/* another gun, or none: nothing is red until gun and camera have agreed */
static inline void AdFrameNew(AdFrame* f) { memset(f, 0, sizeof *f); f->out = 1e7f; }
