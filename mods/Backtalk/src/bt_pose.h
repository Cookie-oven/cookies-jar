/* B/AR-23 Backtalk: where every moving part of the turret is, as plain maths (no game calls; _tools/backtalk-test checks it against
 * the poses Blender gives for the approved model).
 *
 * The numbers are port/shoulder-turret-model/motion.py and turret_v6.py place(), kept in their own frame ("build": the standing
 * Helldiver, x right, y ahead, z up, metres). BtPose turns each part into the pack's frame (node 13 of cookie/backtalk/pack: turned
 * half round about z, origin at the backpack bone) as ApXf row-vector poses.
 *
 * The clock never invents a pose: it only runs along the approved movement, forwards or backwards. Switched off in the middle of
 * the sweep, it runs to the sweep's nearer end (both are the same straight-ahead pose) and then folds. */
#ifndef BT_POSE_H
#define BT_POSE_H
#include <math.h>
#include <string.h>
#include "ap_math.h"
#include "bt_nodes.h"

typedef struct { float th, F, ext, yaw, pitch, kick, feed, claw, jawF, jawR; } BtState;      /* degrees and metres, as motion.py */
typedef struct { float r[3][3], t[3]; } BtM;                                                  /* p' = r p + t */
typedef struct { float x, y, z; } BtV;

static const BtV kBtP0 = {-0.300f, -0.330f, 1.555f};             /* the shoulder servo's axle */
#define BT_LA 0.300f                                             /* the legs' length, slid in */
#define BT_HT 0.150f                                             /* the gun's tilt axis above the cradle */
#define BT_RAD 0.01745329252f

static inline BtV btv(float x, float y, float z) { BtV v = {x, y, z}; return v; }
static inline BtV btAdd(BtV a, BtV b) { return btv(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline BtV btSub(BtV a, BtV b) { return btv(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline BtV btMul(BtV a, float s) { return btv(a.x * s, a.y * s, a.z * s); }
static inline float btDot(BtV a, BtV b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline BtV btCross(BtV a, BtV b) { return btv(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float btLen(BtV a) { return sqrtf(btDot(a, a)); }
static inline BtV btUnit(BtV a) { float l = btLen(a); return l > 1e-9f ? btMul(a, 1.0f / l) : btv(0, 0, 1); }
static inline BtM btT(BtV v) { BtM m = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {v.x, v.y, v.z}}; return m; }
static inline BtM btRx(float d) { float c = cosf(d * BT_RAD), s = sinf(d * BT_RAD); BtM m = {{{1, 0, 0}, {0, c, -s}, {0, s, c}}, {0, 0, 0}}; return m; }
static inline BtM btRz(float d) { float c = cosf(d * BT_RAD), s = sinf(d * BT_RAD); BtM m = {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}, {0, 0, 0}}; return m; }
static inline BtV btDir(const BtM* m, BtV v) { return btv(m->r[0][0] * v.x + m->r[0][1] * v.y + m->r[0][2] * v.z, m->r[1][0] * v.x + m->r[1][1] * v.y + m->r[1][2] * v.z, m->r[2][0] * v.x + m->r[2][1] * v.y + m->r[2][2] * v.z); }
static inline BtV btAt(const BtM* m, BtV v) { return btAdd(btDir(m, v), btv(m->t[0], m->t[1], m->t[2])); }
static inline BtM btDo(BtM a, BtM b)                                                          /* b first, then a */
{
    BtM c; BtV t = btAt(&a, btv(b.t[0], b.t[1], b.t[2]));
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) c.r[i][j] = a.r[i][0] * b.r[0][j] + a.r[i][1] * b.r[1][j] + a.r[i][2] * b.r[2][j];
    c.t[0] = t.x; c.t[1] = t.y; c.t[2] = t.z;
    return c;
}
/* a frame whose z runs along d and whose x stays as near the world's x as it can */
static inline BtM btBasis(BtV at, BtV d)
{
    BtV z = btUnit(d), x = btSub(btv(1, 0, 0), btMul(z, z.x));
    if (btLen(x) < 1e-4f) x = btSub(btv(0, 1, 0), btMul(z, z.y));
    x = btUnit(x); BtV y = btCross(z, x);
    BtM m = {{{x.x, y.x, z.x}, {x.y, y.y, z.y}, {x.z, y.z, z.z}}, {at.x, at.y, at.z}};
    return m;
}
static inline BtV btBez(const BtV p[4], float t)
{
    float u = 1.0f - t;
    return btAdd(btAdd(btMul(p[0], u * u * u), btMul(p[1], 3 * u * u * t)), btAdd(btMul(p[2], 3 * u * t * t), btMul(p[3], t * t * t)));
}
/* build space -> the pack's frame: K X K^-1 with K = half a turn about z, then the backpack bone's place */
static inline void btToPack(const BtM* X, ApXf* o)
{
    static const float s[3] = {-1, -1, 1}, k[3] = {0.0f, -0.1841f, -1.3375f};
    float R[3][3];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { R[i][j] = s[i] * X->r[i][j] * s[j]; o->r[j][i] = R[i][j]; }
    for (int i = 0; i < 3; i++) o->t[i] = s[i] * X->t[i] + k[i] - (R[i][0] * k[0] + R[i][1] * k[1] + R[i][2] * k[2]);
}

/* ---- the movement (motion.py) ---- */
#define BT_OPEN_END 1.75f                /* unfolded, straight ahead: the sweep starts */
#define BT_SWEEP_END 7.50f               /* the sweep is back at the same pose */
#define BT_FOLD_FROM 7.75f
#define BT_END 9.50f
typedef struct { float t, v; } BtKey;
static inline float BtEase(float s) { s = s < 0 ? 0 : s > 1 ? 1 : s; return s * s * s * (10 + s * (6 * s - 15)); }
static inline float BtTrack(const BtKey* k, int n, float t)
{
    if (t <= k[0].t) return k[0].v;
    for (int i = 0; i + 1 < n; i++) if (t <= k[i + 1].t) return k[i].v + (k[i + 1].v - k[i].v) * BtEase((t - k[i].t) / (k[i + 1].t - k[i].t));
    return k[n - 1].v;
}
#define BT_TRACK(k, t) BtTrack(k, (int)(sizeof(k) / sizeof((k)[0])), t)
static inline void BtStateAt(float t, BtState* s)
{
    static const BtKey LIFT[] = {{1.75f, 0}, {3.05f, 0}, {3.35f, .52f}, {3.60f, .52f}, {3.95f, 0}, {4.60f, 0}, {5.10f, 1}, {7.00f, 1}, {7.50f, 0}};
    static const BtKey YAW[] = {{1.75f, 0}, {1.95f, -8}, {2.35f, 25}, {3.15f, 25}, {3.90f, 180}, {4.90f, 180}, {5.50f, 270}, {6.45f, 270}, {7.15f, 360}};
    static const BtKey PITCH[] = {{1.75f, 0}, {2.35f, 3}, {3.15f, 3}, {3.90f, 4}, {4.80f, 4}, {5.50f, -5}, {6.45f, -5}, {7.15f, 0}};
    static const BtKey CLAW[] = {{0, 1}, {1.30f, 1}, {1.60f, 0}, {7.80f, 0}, {8.05f, 1}};
    static const BtKey JAWF[] = {{0, 0}, {.95f, 0}, {1.40f, 90}, {7.98f, 90}, {8.35f, 0}};
    static const BtKey JAWR[] = {{0, 0}, {.06f, 0}, {.36f, 100}, {.95f, 100}, {1.40f, -90}, {7.98f, -90}, {8.40f, 100}, {9.08f, 100}, {9.28f, 0}};
    float up = BtEase((t - 0.40f) / 1.35f) - BtEase((t - 7.75f) / 1.35f), l = BT_TRACK(LIFT, t);
    s->th = 244 - 220 * up + 38 * l; s->F = 270 * (1 - up); s->ext = 0.090f * (1 - up) + 0.085f * l;
    s->yaw = BT_TRACK(YAW, t); s->pitch = BT_TRACK(PITCH, t); s->kick = s->feed = 0;
    s->claw = BT_TRACK(CLAW, t); s->jawF = BT_TRACK(JAWF, t); s->jawR = BT_TRACK(JAWR, t);
}

/* ---- the clock ---- */
enum { BT_FOLDED = 0, BT_OPENING, BT_SWEEP, BT_FOLDING };
typedef struct { int mode; float t, rest; } BtClock;                  /* all zero = folded */
#define BT_HOME_SPEED 2.0f               /* switched off mid-sweep: to the nearer end at this many times the normal speed */
#define BT_REST 1.5f                     /* looks straight ahead this long between two sweeps, s */
static inline void BtStep(BtClock* c, int on, float dt)
{
    if (!(dt > 0)) return;
    for (int guard = 0; guard < 8 && dt > 0; guard++)                 /* what is left of a step after a stage ends goes into the next one */
    {
        float left = 0;
        switch (c->mode)
        {
        case BT_FOLDED:
            if (!on) return;
            c->mode = BT_OPENING; c->t = 0; left = dt; break;
        case BT_OPENING:
            c->t += on ? dt : -dt;
            if (c->t >= BT_OPEN_END) { left = c->t - BT_OPEN_END; c->mode = BT_SWEEP; c->t = BT_OPEN_END; c->rest = BT_REST; }
            else if (c->t <= 0) { c->mode = BT_FOLDED; c->t = 0; return; }
            break;
        case BT_SWEEP:
            if (on)
            {
                if (c->rest > 0) { c->rest -= dt; if (c->rest < 0) { left = -c->rest; c->rest = 0; } break; }
                c->t += dt;
                if (c->t >= BT_SWEEP_END) { left = c->t - BT_SWEEP_END; c->t = BT_OPEN_END; c->rest = BT_REST; }
                break;
            }
            c->rest = 0;
            {
                int ahead = c->t > 0.5f * (BT_OPEN_END + BT_SWEEP_END); float go = ahead ? BT_SWEEP_END - c->t : c->t - BT_OPEN_END, step = dt * BT_HOME_SPEED;
                if (step >= go) { left = (step - go) / BT_HOME_SPEED; c->mode = BT_FOLDING; c->t = BT_FOLD_FROM; }
                else c->t += ahead ? step : -step;
            }
            break;
        default:
            c->t += on ? -dt : dt;
            if (c->t >= BT_END) { c->mode = BT_FOLDED; c->t = 0; return; }
            if (c->t <= BT_FOLD_FROM) { left = BT_FOLD_FROM - c->t; c->mode = BT_SWEEP; c->t = BT_OPEN_END; c->rest = BT_REST; if (!on) left = 0; }
        }
        dt = left;
    }
}
static inline void BtClockState(const BtClock* c, BtState* s) { BtStateAt(c->mode == BT_FOLDED ? 0.0f : c->t, s); }

/* ---- the parts ---- */
/* Every node up to the last sleeve ring (0 .. BT_RING00 + BT_RINGS - 1), in the pack's frame; the digits do not move. */
#define BT_MOVING (BT_RING00 + BT_RINGS)
static inline void BtPose(const BtState* s, ApXf out[BT_MOVING])
{
    static const float CXH = -0.197f, CY[2] = {-0.236f, -0.372f};
    BtM X[BT_MOVING], A = btDo(btT(kBtP0), btRx(s->th)), up = btT(btMul(kBtP0, -1)), F, Y, g, R = btRx(s->th);
    BtV T = btAt(&A, btv(0, BT_LA + s->ext, 0));
    F = btDo(btT(T), btRx(s->F)); Y = btDo(F, btRz(s->yaw));
    g = btDo(btDo(btDo(Y, btT(btv(0, 0, BT_HT))), btRx(s->pitch)), btT(btv(0, -s->kick, 0)));
    X[BT_FORK] = btDo(A, up);
    X[BT_SLIDE] = btDo(btDo(A, btT(btv(0, s->ext - 0.085f, 0))), up);
    X[BT_CRADLE] = btDo(F, up);
    X[BT_TABLE] = btDo(Y, up);
    X[BT_GUN] = btDo(btDo(g, btT(btv(0, 0, -BT_HT))), up);
    X[BT_ROUNDS] = btDo(btDo(Y, btT(btv(0, 0, 0.0125f * (s->feed - floorf(s->feed))))), up);
    for (int k = 0; k < 2; k++)           /* the two pistons that keep the cradle level: housing, inner tube, rod */
    {
        float x = k ? 0.0445f : -0.0445f; BtV p = btAt(&A, btv(x, 0.105f, -0.015f)), q = btAt(&F, btv(x, -0.030f, -0.065f)), d = btSub(q, p);
        float L = btLen(d), m = L - 0.170f; m = m < 0.004f ? 0.004f : m > 0.114f ? 0.114f : m;
        X[BT_BARREL0 + k] = btBasis(p, d); X[BT_MID0 + k] = btDo(btBasis(p, d), btT(btv(0, 0, m))); X[BT_ROD0 + k] = btBasis(q, d);
    }
    {                                     /* the ammo sleeve: one curve from the servo to the cradle */
        BtV S = btAdd(kBtP0, btDir(&R, btv(0, 0.058f, 0.022f))), e = btAt(&F, btv(0, -0.060f, 0)); float d = btLen(btSub(e, S));
        BtV c[4] = {S, btAdd(S, btDir(&R, btv(0, 0.40f * d, 0))), btAt(&F, btv(0, -0.060f - 0.36f * d, 0)), e};
#define BT_P(i) btBez(c, (float)(i) / 160.0f)
        for (int k = 0; k < BT_RINGS; k++)
        {
            int i = kBtRingAt[k], a = i > 0 ? i - 1 : 0, b = i < 160 ? i + 1 : 160;
            X[BT_RING00 + k] = btBasis(BT_P(i), btSub(BT_P(b), BT_P(a)));
        }
        X[BT_COLLAR] = btBasis(BT_P(156), btSub(BT_P(158), BT_P(154)));
#undef BT_P
    }
    X[BT_CLAW] = btT(btv(-0.040f * s->claw, 0, 0));
    for (int k = 0; k < 2; k++) X[BT_JAWF + k] = btDo(btDo(btDo(X[BT_CLAW], btT(btv(CXH, CY[k], 0))), btRz(k ? s->jawR : s->jawF)), btT(btv(-CXH, -CY[k], 0)));
    for (int i = 0; i < BT_MOVING; i++) btToPack(&X[i], &out[i]);
}

/* Which of a digit's seven bars (bit 0 = a .. 6 = g) are lit; -1 = blank. */
static inline unsigned BtBars(int digit)
{
    static const uint8_t k[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    return digit < 0 || digit > 9 ? 0u : k[digit];
}
/* The three digits of a round count, left to right; leading zeros stay dark. */
static inline void BtDigits(int n, int d[3])
{
    n = n < 0 ? 0 : n > 999 ? 999 : n;
    d[0] = n >= 100 ? n / 100 : -1; d[1] = n >= 10 ? n / 10 % 10 : -1; d[2] = n % 10;
}
#endif
