/* PLAS-3 Cerberus 0.4.0: the shape of the cable, our own (user 12-12, 0.3.0 played: "cablew physics needs some attention" ->
 * "Stiff or kinked" -> picked "Our own cable code"). Pure maths, no loader and no game: game/tests/band_test.c runs it as it is.
 *
 * Everything is in the PACK's frame (metres; -x the wearer's right, +y behind, z up the pack). Each frame the caller gives the
 * plug's place (the gun's own hose bone), which way is up in the world, the ground, and the limbs to keep clear of. Out come 37
 * frames: 36 pieces of 5 cm and the plug.
 *   shape    a curve straight out of the port and straight into the plug with a broad droop, pushed clear of the arm, the leg and
 *            the ground in wide, smooth steps. The pack pays out the length that takes.
 *   motion   the middle follows that shape through a critically damped spring and trails a little behind your movement; both
 *            ends are exact, so the plug never leaves its socket. There is no simulated chain: nothing can fold, jitter or ring.
 *   feed     the pieces are counted back from the plug; what is not needed stays inside the pack. 0.6.0 (user 12-21: the belt slid
 *            in and out of the pack by half a link when walking): the length out is HELD (BandState.reel); it moves only when the
 *            curve needs BAND_HOLD more or less than it (a real reach). Up to that, the pieces at the port stay put and the whole
 *            free length stretches or shortens a little (BAND_HOLD over 1.8 m: under 3 %) instead.
 *   plug in  the plug comes out of the port and catches up with the hand's bone (BAND_OUT_S); detached: the cable slides back
 *            along its own last curve into the port (BAND_IN_S), plug last. */
#ifndef CERB_BAND_H
#define CERB_BAND_H
#include <math.h>
#include <string.h>

#define BAND_SEGS 36                       /* pieces of cable ... */
#define BAND_N (BAND_SEGS + 1)             /* ... and the plug */
#define BAND_SEG_L 0.05f
#define BAND_LEN 1.80f                     /* the cable in front of the plug */
#define BAND_NP 41                         /* points on the curve */
#define BAND_CAPS 5                        /* limbs to keep clear of, at most */
#define BAND_GONE 0.001f

static const float kBandPort[3] = {-0.254f, 0.128f, -0.212f};       /* the port's mouth (build_cerb.py PORT) */
static const float kBandOut[3] = {-1.0f, 0.0f, 0.0f};               /* out of it */
static const float kBandWide[3] = {0.0f, 0.0f, -1.0f};              /* the band's width there: upright (cable_motion.py W) */
static const float kBandIn[3] = {0.980581f, 0.0f, 0.196116f};       /* from the mouth into the pack */

#ifndef BAND_OUT_S
#define BAND_OUT_S 0.34f                   /* the plug from the port to the hand's bone */
#define BAND_IN_S 0.55f                    /* the whole cable back into the pack */
#define BAND_MAX 1.70f                     /* never more than this outside: the rest stays in the pack */
#define BAND_TURN 0.25f                    /* the handle of an end that has to turn across (m); twice that to turn round */
#define BAND_FAIR 16                       /* turns of evening out the bends */
#define BAND_DROOP 0.05f                   /* how far the middle hangs below a weightless curve (m) ... */
#define BAND_DROOP_K 0.22f                 /* ... and this much more per metre of the way */
#define BAND_HZ 2.2f                       /* the middle follows this fast ... */
#define BAND_DAMP 1.0f                     /* ... and this damped (1: no overshoot) */
#define BAND_LAG_MAX 0.10f                 /* the middle is never further than this from its shape (m) */
#define BAND_SWAY_HZ 1.6f
#define BAND_SWAY_DAMP 0.75f
#define BAND_SWAY_K 0.35f
#define BAND_SWAY_MAX 0.05f                /* trailing behind your movement, at most (m) */
#define BAND_SOAK 0.60f
#define BAND_INSIDE 0.165f                 /* a piece further in than this is not drawn */
#define BAND_GROUND 0.035f                 /* half the band, above the ground */
#define BAND_HOLD 0.05f                    /* 0.6.0: the curve may be this much longer or shorter than the length held out */
#endif

typedef struct { float x, y, z; } BV;
typedef struct { BV x, y, z, p; } BandFrame;                        /* x across the band, y along it towards the plug, z through it */
typedef struct { BV a, b; float r; } BandCap;
typedef struct
{
    float dt;
    int on;                                /* 1: the plug is in the hand or in the gun (the gun's bone says so); 0: not */
    BandFrame plug;                        /* where (pack frame) */
    BV up; float ground;                   /* the world's up in the pack's frame; points with up.p < ground are under the ground */
    int caps; BandCap cap[BAND_CAPS];
    int moved; BV vel;                     /* the pack's own velocity (pack frame, m/s); moved 0: not known */
} BandIn;
typedef struct
{
    int mode;                              /* 0 in the pack, 1 out, 2 going back in */
    float t, w;                            /* seconds in this mode; how far the plug has caught up with the bone */
    BandFrame from, plug;                  /* where the plug started from, and is */
    int have;                              /* x / v hold a shape */
    BV x[BAND_NP], v[BAND_NP];             /* the following middle, and its speed */
    BV drawn[BAND_NP];                     /* the curve as last drawn (what it slides back along) */
    BV sway, swayV;
    float len, calm, twist; int haveTwist; /* length outside; the same without the gun's shake */
    float reel0;                           /* the length when it was detached */
    float reel, fade;                      /* 0.6.0: the length held out of the pack; going back in, what it differed by (fading out) */
} BandState;
typedef struct { BandFrame f[BAND_N]; float sy[BAND_N]; int shown[BAND_N]; float len, stretch; } BandOut;

static inline BV bv(float x, float y, float z) { BV r = {x, y, z}; return r; }
static inline BV bvp(const float* p) { return bv(p[0], p[1], p[2]); }
static inline BV badd(BV a, BV b) { return bv(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline BV bsub(BV a, BV b) { return bv(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline BV bmul(BV a, float k) { return bv(a.x * k, a.y * k, a.z * k); }
static inline float bdot(BV a, BV b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline BV bcross(BV a, BV b) { return bv(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float blen(BV a) { return sqrtf(bdot(a, a)); }
static inline BV bnorm(BV a, BV other) { float l = blen(a); return l > 1e-5f ? bmul(a, 1.0f / l) : other; }
static inline BV blerp(BV a, BV b, float t) { return badd(a, bmul(bsub(b, a), t)); }
static inline float bclamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float bsmooth(float t) { t = bclamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
static inline int bfinite(BV a) { return isfinite(a.x) && isfinite(a.y) && isfinite(a.z); }
/* a frame from its way and (about) its width */
static inline BandFrame BandFrameOf(BV way, BV wide, BV p)
{
    BandFrame f; f.y = bnorm(way, bv(-1, 0, 0));
    BV x = bsub(wide, bmul(f.y, bdot(wide, f.y)));
    if (blen(x) < 1e-3f) { x = fabsf(f.y.z) < 0.9f ? bv(0, 0, -1) : bv(0, 1, 0); x = bsub(x, bmul(f.y, bdot(x, f.y))); }
    f.x = bnorm(x, bv(0, 0, -1)); f.z = bcross(f.x, f.y); f.p = p;
    return f;
}
/* v turned as the smallest turn turns direction a to b (both unit) */
static inline BV BandCarry(BV v, BV a, BV b)
{
    float c = bdot(a, b);
    if (c < -0.999f) return v;                                      /* straight back: cannot happen on our curves; keep it */
    BV k = bcross(a, b);
    return badd(badd(bmul(v, c), bcross(k, v)), bmul(k, bdot(k, v) / (1.0f + c)));
}
static inline float BandLength(const BV* q) { float l = 0.0f; for (int i = 1; i < BAND_NP; i++) l += blen(bsub(q[i], q[i - 1])); return l; }

/* The bell a push or the droop spreads over: 1 at t = c, 0 (and level) at both ends, wide everywhere. */
static inline float BandBell(float t, float c)
{
    float u = t < c ? t / c : (1.0f - t) / (1.0f - c);
    return bsmooth(u);
}
/* The sharpest bends even out, as in a springy strip: points at equal steps first (a cubic crowds them where it turns), then a
 * few rounds of fairing; the two points at each end keep its direction. (The length is free: nothing pinches.) */
static inline void BandFair(BV* q, BV D0, BV D1)
{
    BV g[BAND_NP]; float acc[BAND_NP];
    for (int turn = 0; turn < BAND_FAIR; turn++)
    {
        acc[0] = 0.0f;
        for (int i = 1; i < BAND_NP; i++) acc[i] = acc[i - 1] + blen(bsub(q[i], q[i - 1]));
        const float step = acc[BAND_NP - 1] / (BAND_NP - 1);
        for (int i = 0, k = 0; i < BAND_NP; i++)
        {
            float u = step * (float)i;
            while (k < BAND_NP - 2 && acc[k + 1] < u) k++;
            float s = acc[k + 1] - acc[k];
            g[i] = blerp(q[k], q[k + 1], s > 1e-7f ? bclamp((u - acc[k]) / s, 0.0f, 1.0f) : 0.0f);
        }
        for (int i = 1; i < BAND_NP - 1; i++) q[i] = g[i];
        q[1] = badd(q[0], bmul(D0, step)); q[BAND_NP - 2] = bsub(q[BAND_NP - 1], bmul(D1, step));
        for (int it = 0; it < 12; it++)
        {
            for (int i = 2; i < BAND_NP - 2; i++)
                g[i] = bmul(bsub(bmul(badd(q[i - 1], q[i + 1]), 4.0f), badd(q[i - 2], q[i + 2])), 1.0f / 6.0f);
            for (int i = 2; i < BAND_NP - 2; i++) q[i] = blerp(q[i], g[i], 0.6f);
        }
    }
}
/* The shape to take: port -> plug. `slack` 0..1: how much droops. Made afresh every frame from the two ends alone (no history,
 * so an odd shape cannot stay): long handles along both ends' directions, a broad droop, then broad pushes off the limbs and
 * the ground. Every step is a wide, smooth one: no corner can come out of it. The pack pays out whatever length this takes. */
static inline void BandShape(const BandIn* in, const BandFrame* plug, float slack, BV* q)
{
    const BV P0 = bvp(kBandPort), D0 = bvp(kBandOut), P1 = plug->p, D1 = plug->y, down = bmul(in->up, -1.0f);
    const float way = blen(bsub(P1, P0));
    const BV dir = bnorm(bsub(P1, P0), D0);
    /* an end that looks away from the other has to turn round first: a longer handle */
    const float back0 = 1.0f - bdot(D0, dir), back1 = 1.0f - bdot(D1, dir);        /* 0 ahead .. 1 across .. 2 backwards */
    const float room = bclamp(way / 0.25f, 0.25f, 1.0f);
    float m0 = bclamp(way * 0.28f, 0.02f, 0.40f) + BAND_TURN * back0 * room, m1 = bclamp(way * 0.28f, 0.02f, 0.40f) + BAND_TURN * back1 * room;
    /* (a gun rolled so that the cable comes in from above: it has to climb there, so it hangs less) */
    const float above = bclamp(bdot(D1, down), 0.0f, 1.0f);
    float droop = slack * (1.0f - above) * (BAND_DROOP + BAND_DROOP_K * bclamp(way, 0.0f, 1.2f)), len = 0.0f;
    const float most = way * 1.04f > BAND_MAX ? way * 1.04f : BAND_MAX;
    for (int fit = 0; fit < 6; fit++)                               /* never more than the pack holds: flatter then */
    {
        const BV T0 = bmul(D0, 3.0f * m0), T1 = bmul(D1, 3.0f * m1);               /* a Bezier's handles of m0 / m1 */
        for (int i = 0; i < BAND_NP; i++)
        {
            float t = (float)i / (BAND_NP - 1), t2 = t * t, t3 = t2 * t;
            q[i] = badd(badd(bmul(P0, 2 * t3 - 3 * t2 + 1), bmul(T0, t3 - 2 * t2 + t)), badd(bmul(P1, -2 * t3 + 3 * t2), bmul(T1, t3 - t2)));
            q[i] = badd(q[i], bmul(down, droop * BandBell(t, 0.5f)));
        }
        len = BandLength(q);
        if (len <= most) break;
        m0 *= 0.8f; m1 *= 0.8f; droop *= 0.7f;
    }
    for (int pass = 0; pass < 5; pass++)
    {
        int hit = 0;
        for (int c = 0; c < in->caps && c < BAND_CAPS; c++)         /* off the limbs, leaning to the wearer's right (the cable's side) */
        {
            const BandCap* k = &in->cap[c]; BV ab = bsub(k->b, k->a), sum = bv(0, 0, 0); float ll = bdot(ab, ab), w = 0.0f, at = 0.0f, deep = 0.0f;
            BV axis = bnorm(ab, bv(0, 0, 1)), side = bv(-1, 0, 0);
            side = bnorm(bsub(side, bmul(axis, bdot(side, axis))), bv(-1, 0, 0));
            for (int i = 2; i < BAND_NP - 2; i++)
            {
                float t = (float)i / (BAND_NP - 1), u = ll > 1e-8f ? bclamp(bdot(bsub(q[i], k->a), ab) / ll, 0.0f, 1.0f) : 0.0f;
                BV r = bsub(q[i], badd(k->a, bmul(ab, u))); float d = blen(r), pen = (k->r - d) * bsmooth((t < 0.5f ? t : 1.0f - t) / 0.18f);
                if (pen <= 0.0f) continue;
                BV rr = bsub(r, bmul(axis, bdot(r, axis))), to = bnorm(badd(bnorm(rr, side), bmul(side, 1.2f)), side);
                sum = badd(sum, bmul(to, pen)); w += pen; at += pen * t; if (pen > deep) deep = pen;
            }
            if (w <= 1e-6f) continue;
            BV push = bmul(bnorm(sum, side), deep * 1.15f); float mid = bclamp(at / w, 0.30f, 0.70f); hit = 1;
            for (int i = 1; i < BAND_NP - 1; i++) q[i] = badd(q[i], bmul(push, BandBell((float)i / (BAND_NP - 1), mid)));
        }
        float under = 0.0f, at = 0.0f, w = 0.0f;                    /* on the ground, not under it */
        for (int i = 1; i < BAND_NP - 1; i++)
        {
            float t = (float)i / (BAND_NP - 1), d = in->ground + BAND_GROUND - bdot(in->up, q[i]);
            if (d > 0.0f) { if (d > under) under = d; at += d * t; w += d; }
        }
        if (w > 1e-6f)
        {
            float mid = bclamp(at / w, 0.30f, 0.70f); hit = 1;
            for (int i = 1; i < BAND_NP - 1; i++) q[i] = badd(q[i], bmul(in->up, bclamp(under * 1.1f, 0.0f, 1.0f) * BandBell((float)i / (BAND_NP - 1), mid)));
        }
        if (!hit) break;
    }
    BandFair(q, D0, D1);
}

/* Frames at arc length u along x (u < 0: inside the port, straight on in). acc: its running length. */
static inline BV BandAt(const BV* x, const float* acc, float u)
{
    if (u <= 0.0f) return badd(bvp(kBandPort), bmul(bvp(kBandIn), -u));
    int lo = 0, hi = BAND_NP - 1;
    if (u >= acc[hi]) return x[hi];
    while (hi - lo > 1) { int m = (lo + hi) / 2; if (acc[m] <= u) lo = m; else hi = m; }
    float s = acc[hi] - acc[lo];
    return blerp(x[lo], x[hi], s > 1e-7f ? (u - acc[lo]) / s : 0.0f);
}
static inline void BandHide(BandOut* o) { for (int j = 0; j < BAND_N; j++) { o->f[j] = BandFrameOf(bvp(kBandOut), bvp(kBandWide), badd(bvp(kBandPort), bmul(bvp(kBandIn), 0.12f))); o->sy[j] = BAND_GONE; o->shown[j] = 0; } o->len = 0.0f; o->stretch = 1.0f; }

/* The pieces along the curve x, the plug's origin at arc length `at` (the curve's end, or less while it goes back in). */
static inline void BandLay(BandState* s, const BV* x, float at, const BandFrame* plug, int reel, BandOut* o)
{
    float acc[BAND_NP]; acc[0] = 0.0f;
    for (int i = 1; i < BAND_NP; i++) acc[i] = acc[i - 1] + blen(bsub(x[i], x[i - 1]));
    /* further than the cable is long: the pieces stretch rather than leave a gap at the port */
    float k = at > BAND_LEN - BAND_SEG_L ? at / (BAND_LEN - BAND_SEG_L) : 1.0f, L = BAND_SEG_L * k, u0 = at - BAND_LEN * k;
    BV Q[BAND_SEGS + 1], D[BAND_SEGS], X[BAND_SEGS]; float U[BAND_SEGS + 1];
    /* the gun's shake would push every piece to and fro along the cable: the last BAND_SOAK metres take it up instead */
    const float off = reel ? 0.0f : bclamp(at - s->calm, -0.03f, 0.03f);
    /* 0.6.0: what the held length differs by is spread over the whole free length, the port end fixed, the plug exact */
    const int hold = s->reel > 0.0f && isfinite(s->reel); const float held = !hold ? 0.0f : reel ? s->fade : bclamp(at - s->reel, -BAND_HOLD, BAND_HOLD);
    const float mouth = BAND_LEN * k - (hold ? s->reel : at);      /* where along the pieces the port's mouth is: from there on, less and less of it */
    for (int j = 0; j <= BAND_SEGS; j++)
    {
        U[j] = u0 + L * (float)j - (hold ? held * (1.0f - bclamp((L * (float)j - mouth) / (BAND_LEN * k - mouth), 0.0f, 1.0f)) : off * (1.0f - bsmooth((L * (float)j - (BAND_LEN * k - BAND_SOAK)) / BAND_SOAK)));
        Q[j] = BandAt(x, acc, U[j]);
    }
    /* the width, carried along without a twist from the port; what is missing at the plug is spread over the free length */
    BV way = bvp(kBandOut), wide = bvp(kBandWide);
    for (int j = 0; j < BAND_SEGS; j++)
    {
        BV d = bnorm(bsub(Q[j + 1], Q[j]), way);
        if (U[j + 1] > 0.0f) { wide = BandCarry(wide, way, d); way = d; }
        wide = bnorm(bsub(wide, bmul(d, bdot(wide, d))), bvp(kBandWide));
        D[j] = d; X[j] = wide;
    }
    BandFrame pf = *plug;
    if (!reel)
    {
        BV end = BandCarry(wide, way, plug->y);
        float a = atan2f(bdot(bcross(end, plug->x), plug->y), bdot(end, plug->x));
        if (s->haveTwist) { while (a - s->twist > 3.14159265f) a -= 6.2831853f; while (a - s->twist < -3.14159265f) a += 6.2831853f; if (fabsf(a) > 4.4f) a -= a > 0 ? 6.2831853f : -6.2831853f; }
        s->twist = a; s->haveTwist = 1;
    }
    for (int j = 0; j < BAND_SEGS; j++)
    {
        float u = 0.5f * (U[j] + U[j + 1]), w = bsmooth((u - 0.04f) / (at - 0.10f > 0.05f ? at - 0.10f : 0.05f)), a = s->twist * w;
        float c = cosf(a), n = sinf(a);
        BandFrame* f = &o->f[j];
        f->y = D[j]; f->x = badd(bmul(X[j], c), bmul(bcross(D[j], X[j]), n)); f->z = bcross(f->x, f->y); f->p = Q[j];
        o->sy[j] = blen(bsub(Q[j + 1], Q[j])) / BAND_SEG_L * 1.01f;
        o->shown[j] = U[j + 1] > -BAND_INSIDE;
        if (!o->shown[j] || o->sy[j] < 0.02f) { o->shown[j] = 0; o->sy[j] = BAND_GONE; }
    }
    if (reel) { pf = o->f[BAND_SEGS - 1]; pf.p = Q[BAND_SEGS]; }
    o->f[BAND_SEGS] = pf; o->sy[BAND_SEGS] = 1.0f; o->shown[BAND_SEGS] = at > -BAND_INSIDE;
    if (!o->shown[BAND_SEGS]) o->sy[BAND_SEGS] = BAND_GONE;
    o->len = at; o->stretch = k; s->plug = pf;
}

static inline void BandReset(BandState* s) { memset(s, 0, sizeof *s); }

/* One frame. 1: the cable is drawn (o holds it); 0: it is all in the pack (o holds hidden pieces). */
static inline int BandStep(BandState* s, const BandIn* in, BandOut* o)
{
    float dt = isfinite(in->dt) ? bclamp(in->dt, 0.0f, 0.1f) : 0.0f;
    int on = in->on && bfinite(in->plug.p) && bfinite(in->plug.x) && bfinite(in->plug.y) && bfinite(in->up);
    if (on && s->mode != 1)
    {
        /* out of the port, or from where it was on its way back in */
        if (s->mode == 2 && s->plug.p.x != 0.0f) s->from = s->plug;
        else { s->from = BandFrameOf(bvp(kBandOut), bvp(kBandWide), bvp(kBandPort)); s->haveTwist = 0; }
        s->mode = 1; s->t = 0.0f; s->have = 0; s->sway = s->swayV = bv(0, 0, 0);
    }
    else if (!on && s->mode == 1)
    {
        s->mode = 2; s->t = 0.0f; s->reel0 = s->len; s->fade = s->reel > 0.0f && isfinite(s->reel) ? bclamp(s->len - s->reel, -BAND_HOLD, BAND_HOLD) : 0.0f;
        if (!s->have) s->mode = 0;
    }
    if (s->mode == 0) { BandHide(o); return 0; }
    s->t += dt;
    if (s->mode == 2)
    {
        float k = bclamp(s->t / BAND_IN_S, 0.0f, 1.0f), e = 0.3f * k + 0.7f * bsmooth(k), at = s->reel0 - e * (s->reel0 + BAND_INSIDE + 0.01f);
        if (k >= 1.0f) { BandReset(s); BandHide(o); return 0; }
        if (s->reel > 0.0f) s->fade = s->fade * (1.0f - bclamp(dt / (BAND_IN_S * (1.0f - k) + dt), 0.0f, 1.0f));      /* gone by the end */
        BandLay(s, s->drawn, at, &s->plug, 1, o);
        return 1;
    }
    /* the plug: from where it started to the bone, bowed out to the side */
    float w = bsmooth(s->t / BAND_OUT_S); s->w = w;
    BandFrame p = in->plug;
    if (w < 1.0f)
    {
        BV way = bsub(in->plug.p, s->from.p), bow = bmul(bvp(kBandOut), 0.45f * 4.0f * w * (1.0f - w) * bclamp(blen(way), 0.0f, 0.5f));
        BV fwd = bnorm(way, bvp(kBandOut));
        p = BandFrameOf(badd(badd(bmul(s->from.y, 1.0f - w), bmul(in->plug.y, w)), bmul(fwd, 4.0f * w * (1.0f - w))),
                        badd(bmul(s->from.x, 1.0f - w), bmul(in->plug.x, w)), badd(blerp(s->from.p, in->plug.p, w), bow));
    }
    BV q[BAND_NP]; BandShape(in, &p, w, q);
    /* trailing a little behind the wearer's own movement */
    if (in->moved && bfinite(in->vel) && blen(in->vel) < 40.0f)
    {
        BV to = bmul(in->vel, -BAND_SWAY_K * 0.1f); float l = blen(to); to = bmul(to, BAND_SWAY_MAX / (BAND_SWAY_MAX + l));
        float om = 6.2831853f * BAND_SWAY_HZ; int n = 1 + (int)(dt / 0.008f); float hh = dt / (float)n;
        for (int k = 0; k < n; k++)
        {
            BV a = bsub(bmul(bsub(to, s->sway), om * om), bmul(s->swayV, 2.0f * BAND_SWAY_DAMP * om));
            s->swayV = badd(s->swayV, bmul(a, hh)); s->sway = badd(s->sway, bmul(s->swayV, hh));
        }
        l = blen(s->sway); if (l > BAND_SWAY_MAX * 1.3f) s->sway = bmul(s->sway, BAND_SWAY_MAX * 1.3f / l);
    }
    /* the middle follows through the spring; the ends are exact */
    float om = 6.2831853f * BAND_HZ * (w < 1.0f ? 4.0f : 1.0f); int n = 1 + (int)(dt / 0.008f); float hh = dt / (float)n;
    BV x[BAND_NP];
    for (int i = 0; i < BAND_NP; i++)
    {
        float t = (float)i / (BAND_NP - 1), e = bsmooth((t < 0.5f ? t : 1.0f - t) / 0.35f);
        BV to = badd(q[i], bmul(s->sway, powf(4.0f * t * (1.0f - t), 1.5f)));
        if (!s->have || !bfinite(s->x[i]) || !bfinite(s->v[i])) { s->x[i] = to; s->v[i] = bv(0, 0, 0); }
        for (int k = 0; k < n; k++)
        {
            BV a = bsub(bmul(bsub(to, s->x[i]), om * om), bmul(s->v[i], 2.0f * BAND_DAMP * om));
            s->v[i] = badd(s->v[i], bmul(a, hh)); s->x[i] = badd(s->x[i], bmul(s->v[i], hh));
        }
        BV off = bsub(s->x[i], to); float l = blen(off);
        if (l > BAND_LAG_MAX) { s->x[i] = badd(to, bmul(off, BAND_LAG_MAX / l)); s->v[i] = bmul(s->v[i], 0.8f); }
        x[i] = blerp(q[i], s->x[i], e);
    }
    s->len = BandLength(x);
    if (!s->have || w < 1.0f) s->reel = s->len;      /* 0.6.0: held from the moment the plug is home */
    else if (!(s->reel > 0.0f) || !isfinite(s->reel)) s->reel = s->len;
    else if (s->len > s->reel + BAND_HOLD) s->reel = s->len - BAND_HOLD;      /* a real reach: the pack pays out */
    else if (s->len < s->reel - BAND_HOLD) s->reel = s->len + BAND_HOLD;      /* ... or takes back */
    if (!s->have || w < 1.0f) s->calm = s->len;
    else { s->calm += (s->len - s->calm) * (1.0f - expf(-dt * 6.0f)); s->calm = bclamp(s->calm, s->len - 0.03f, s->len + 0.03f); }
    s->have = 1;
    BandLay(s, x, s->len, &p, 0, o);
    memcpy(s->drawn, x, sizeof x);
    return 1;
}
#endif
