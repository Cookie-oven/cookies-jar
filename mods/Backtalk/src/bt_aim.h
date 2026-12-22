/* B/AR-23 Backtalk: the arm follows a target, as plain maths (no game calls; _tools/backtalk-test/test_aim.c).
 *
 * Everything is in bt_pose.h's build frame, which rides on the pack, so a leaning or running Helldiver never spoils the aim: the same
 * target is simply somewhere else in that frame. The gun's direction = the target's direction + an offset that glides to zero. On a new
 * target the offset is the angle between the two, so the gun swings over at a natural speed; once it is zero the gun stays on the target
 * however you turn. With no target the gun waits a moment, goes home and plays the approved look-round (bt_pose.h's clock) again.
 *
 * Lift: bt_reach.h says how far the arm must be up before the gun may point somewhere. It starts to rise before the gun gets there, and
 * the gun waits for it: the barrel never swings through your head. */
#ifndef BT_AIM_H
#define BT_AIM_H
#include "bt_pose.h"
#include "bt_reach.h"

#define BT_PITCH_MIN (-40.0f)               /* past these the gun would cut into its own cradle */
#define BT_PITCH_MAX 40.0f
#define BT_BARREL 0.050f                    /* the barrel's line above the tilt axis, m */
#define BT_REACH_OK 16.5f                   /* a need above this = your own body is in the way even with the arm up */
#define BT_YAW_SPEED 420.0f                 /* degrees a second, and a second a second */
#define BT_YAW_ACC 1900.0f
#define BT_PITCH_SPEED 240.0f
#define BT_PITCH_ACC 1200.0f
#define BT_LIFT_SPEED 3.2f                  /* whole lifts a second */
#define BT_LIFT_ACC 26.0f
#define BT_TRACK_SPEED 900.0f               /* the fastest the gun ever turns, your own turning included */
#define BT_HOLD 0.6f                        /* the target is gone: keeps looking there this long, s */
#define BT_ON_TARGET 2.0f                   /* this near its target in degrees, the gun is on it */

static inline float BtWrap(float d) { d = fmodf(d, 360.0f); return d > 180.0f ? d - 360.0f : d <= -180.0f ? d + 360.0f : d; }
static inline float BtClamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
/* How far up the arm must be to point there: 0 .. 16 (all the way), 24 your body is in the way. Between the table's places: straight lines. */
static inline float BtNeed(float yaw, float pitch)
{
    float y = fmodf(yaw, 360.0f), p = (BtClamp(pitch, -50.0f, 40.0f) + 50.0f) / 10.0f;
    if (!isfinite(y) || !isfinite(p)) return 0;
    y = (y < 0 ? y + 360.0f : y) / 5.0f;
    int i = (int)y, j = (int)p; float u = y - (float)i, v;
    if (j > 8) j = 8;
    v = p - (float)j; i %= 72; int k = (i + 1) % 72;
    return (kBtReach[j][i] * (1 - u) + kBtReach[j][k] * u) * (1 - v) + (kBtReach[j + 1][i] * (1 - u) + kBtReach[j + 1][k] * u) * v;
}
/* The lowest tilt at or above `pitch`, within the gun's limits, where your body is not in the way. */
static inline float BtFreePitch(float yaw, float pitch)
{
    float p = BtClamp(pitch, BT_PITCH_MIN, BT_PITCH_MAX), lo = p, hi;
    if (BtNeed(yaw, p) <= BT_REACH_OK) return p;
    for (hi = p + 5.0f; hi < BT_PITCH_MAX && BtNeed(yaw, hi) > BT_REACH_OK; hi += 5.0f) lo = hi;
    if (hi > BT_PITCH_MAX) hi = BT_PITCH_MAX;
    for (int k = 0; k < 8; k++) { float m = 0.5f * (lo + hi); if (BtNeed(yaw, m) > BT_REACH_OK) lo = m; else hi = m; }
    return hi;
}
/* The gun's tilt axis at a lift of 0 .. 1 */
static inline BtV BtPivot(float lift)
{
    float th = (24.0f + 38.0f * lift) * BT_RAD, l = BT_LA + 0.085f * lift;
    return btv(kBtP0.x, kBtP0.y + l * cosf(th), kBtP0.z + l * sinf(th) + BT_HT);
}
/* The turn and tilt that put the barrel's line through a point; 0 when it is too near (or not a point). */
static inline int BtSolve(BtV p, float lift, float* yaw, float* pitch)
{
    BtV d = btSub(p, BtPivot(lift)); float h = sqrtf(d.x * d.x + d.y * d.y), l = btLen(d);
    if (!(l > 0.6f) || !(l < 10000.0f) || !(h > 0.02f)) return 0;
    *yaw = atan2f(-d.x, d.y) / BT_RAD;
    *pitch = (atan2f(d.z, h) - asinf(BT_BARREL / l)) / BT_RAD;
    return 1;
}
/* Whether the gun could hit that point from where you stand: within its tilt, your own body not in the way. */
static inline int BtCanAim(BtV p)
{
    float y, t;
    return BtSolve(p, 1.0f, &y, &t) && t >= BT_PITCH_MIN && t <= BT_PITCH_MAX && BtNeed(y, t) <= BT_REACH_OK;
}

enum { BT_AT_HOME = 0, BT_AT_HOLD, BT_AT_TARGET };
typedef struct
{
    int off;                                /* 1: off the film, turning by the numbers below (0 = the clock's film plays) */
    int src; uint32_t id;                   /* what it turns to, and which target */
    float yaw, pitch, lift;                 /* where the gun is */
    float ey, ep, vy, vp, vl;               /* how far from what it turns to, and the speeds of that and of the lift */
    float over;                             /* how much higher it tilts on its way than at its end: over your shoulder, not through it */
    float hold; int aimed;                  /* on = the barrel is on the target and nothing of yours is in the way */
} BtAimer;                                  /* all zero = on the film */

/* An offset and its speed, one step nearer to zero: speeds up and slows down by `acc`, never above `top`. */
static inline void BtGlide(float* e, float* v, float top, float acc, float dt)
{
    float a = fabsf(*e), want = sqrtf(1.4f * acc * a), soft = 16.0f * a;
    if (want > top) want = top;
    if (want > soft) want = soft;
    if (*e > 0) want = -want;
    *v += BtClamp(want - *v, -acc * dt, acc * dt);
    float was = *e;
    *e += *v * dt;
    if ((fabsf(*e) < 0.02f && fabsf(*v) < acc * dt + 1.0f) || (was * *e < 0 && fabsf(*v) < 2.0f * acc * dt)) *e = *v = 0;
}
/* 1: your body is not in the way there and the arm is high enough (or the place is no worse than the one before). */
static inline int BtMayGo(float lift, float y0, float p0, float y1, float p1)
{
    float n = BtNeed(y1, p1);
    return (n <= BT_REACH_OK && fminf(n, 16.0f) <= lift * 16.0f + 0.6f) || n <= BtNeed(y0, p0) + 1e-3f;
}
static inline void BtAimState(const BtAimer* a, BtState* s)
{
    BtStateAt(BT_OPEN_END, s);
    s->th = 24.0f + 38.0f * a->lift; s->F = 0; s->ext = 0.085f * a->lift; s->yaw = a->yaw; s->pitch = a->pitch;
}
/* One frame. on: switched on and on your back; id: the target (0 none) and p its place in the build frame. The state to draw in *s. */
static inline void BtAimStep(BtAimer* a, BtClock* c, int on, uint32_t id, BtV p, float dt, BtState* s)
{
    float wy = 0, wp = 0, py, pp; int has = on && id != 0 && c->mode == BT_SWEEP && BtSolve(p, a->lift, &wy, &wp), src;
    if (!(dt > 0)) dt = 0;
    if (!a->off)
    {
        if (!has)
        {
            float y = a->yaw;
            BtStep(c, on, dt); BtClockState(c, s);
            a->yaw = BtWrap(s->yaw); a->pitch = s->pitch; a->lift = BtClamp((s->th - 24.0f) / 38.0f, 0, 1); a->aimed = 0;
            a->vy = c->mode == BT_SWEEP && dt > 1e-4f ? BtClamp(BtWrap(a->yaw - y) / dt, -BT_YAW_SPEED, BT_YAW_SPEED) : 0;
            if (c->mode != BT_SWEEP) a->lift = a->yaw = a->pitch = 0;
            return;
        }
        a->off = 1; a->src = -1; a->vp = a->vl = 0;
    }
    if (has) { src = BT_AT_TARGET; a->hold = BT_HOLD; }
    else src = on && a->hold > 0 && a->src != BT_AT_HOME ? BT_AT_HOLD : BT_AT_HOME;
    if (src == BT_AT_HOLD) { a->hold -= dt; wy = a->yaw; wp = a->pitch; a->vy *= 0.8f; a->vp *= 0.8f; }
    int clear = !has || (wp >= BT_PITCH_MIN && wp <= BT_PITCH_MAX && BtNeed(wy, wp) <= BT_REACH_OK);
    wp = BtFreePitch(wy, wp);
    float way = BtWrap(wy - a->yaw), top = BtClamp(way, -100.0f, 100.0f), high = wp;
    for (int k = 1; k <= 10 && fabsf(way) > 3.0f; k++) high = fmaxf(high, BtFreePitch(a->yaw + top * (float)k / 10.0f, wp));
    float over = high - wp;
    wp = high;
    if (src != a->src || (has && id != a->id)) { a->ey = BtWrap(a->yaw - wy); a->ep = a->pitch - wp; a->src = src; a->id = has ? id : 0; }
    else a->ep += a->over - over;
    a->over = over;
    BtGlide(&a->ey, &a->vy, BT_YAW_SPEED, BT_YAW_ACC, dt); BtGlide(&a->ep, &a->vp, BT_PITCH_SPEED, BT_PITCH_ACC, dt);
    /* the lift: what the way there needs, from here to 100 degrees ahead */
    float need = fmaxf(BtNeed(a->yaw, a->pitch), BtNeed(a->yaw, wp));
    for (int k = 1; k <= 10; k++) need = fmaxf(need, BtNeed(a->yaw + top * (float)k / 10.0f, k < 5 ? a->pitch + (wp - a->pitch) * (float)k / 5.0f : wp));
    if (need > 16.0f) need = 16.0f;
    float want = BtClamp((need / 16.0f - a->lift) * 12.0f, -0.6f * BT_LIFT_SPEED, BT_LIFT_SPEED);
    a->vl += BtClamp(want - a->vl, -BT_LIFT_ACC * dt, BT_LIFT_ACC * dt); a->lift += a->vl * dt;
    if (a->lift < 0) a->lift = a->vl = 0;
    if (a->lift > 1) { a->lift = 1; a->vl = 0; }
    /* the turn, then the tilt: as far as the arm's height allows this frame */
    float dy = BtClamp(BtWrap(wy + a->ey - a->yaw), -BT_TRACK_SPEED * dt, BT_TRACK_SPEED * dt), dp = BtClamp(wp + a->ep - a->pitch, -BT_TRACK_SPEED * dt, BT_TRACK_SPEED * dt);
    float f = 1; int tries;
    for (tries = 0; tries < 4 && !BtMayGo(a->lift, a->yaw, a->pitch, py = a->yaw + dy * f, a->pitch); tries++) f *= 0.5f;
    if (tries < 4) a->yaw = BtWrap(a->yaw + dy * f);
    if (tries) a->vy *= 0.5f;
    f = 1;
    for (tries = 0; tries < 4 && !BtMayGo(a->lift, a->yaw, a->pitch, a->yaw, pp = a->pitch + dp * f); tries++) f *= 0.5f;
    if (tries < 4) a->pitch = BtClamp(a->pitch + dp * f, BT_PITCH_MIN, BT_PITCH_MAX);
    if (tries) a->vp *= 0.5f;
    a->ey = BtWrap(a->yaw - wy); a->ep = a->pitch - wp;
    a->aimed = has && clear && over < 0.01f && fabsf(a->ey) < BT_ON_TARGET && fabsf(a->ep) < BT_ON_TARGET;
    if (src == BT_AT_HOME && fabsf(a->ey) < 0.05f && fabsf(a->ep) < 0.05f && a->lift < 0.002f)      /* home: the film takes over where it starts */
    {
        memset(a, 0, sizeof *a);
        c->mode = BT_SWEEP; c->t = BT_OPEN_END; c->rest = on ? BT_REST : 0;
    }
    BtAimState(a, s);
    (void)py; (void)pp;
}
#endif
