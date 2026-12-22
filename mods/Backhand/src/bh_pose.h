/* B/MLS-6 Backhand: where every moving part is, and how it moves, as plain maths (no game calls; _tools/backhand-test checks it
 * against the poses Blender gives for the approved model).
 *
 * The numbers are port/rocket-battery-model/battery_motion.py and battery_sketch.py (k=11 bay=4), in their own frame ("build": the
 * standing Helldiver, x right, y ahead, z up, metres). BhPose turns each part into the pack's frame (node 13 of cookie/backhand/pack:
 * turned half round about z, origin at the backpack bone) as row-vector poses with a scale; a hidden part has scale 0.001.
 *
 * BhStep is the movement: fold and unfold, the bay door, the six sleeves, the rockets sliding in. It can be switched at any moment;
 * nothing jumps. All zero = folded, door shut, six rockets loaded. BhAimStep turns the raised pod to a target. */
#ifndef BH_POSE_H
#define BH_POSE_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "ap_math.h"
#include "bh_nodes.h"

#define BH_TUBES 6
#define BH_RAD 0.01745329252f
#define BH_GONE 0.001f                       /* a hidden part's size */
#define BH_MOVING BH_YA1A                    /* the nodes before the digits */

typedef struct { float r[3][3], t[3]; } BhM;                             /* p' = r p + t */
typedef struct { float x, y, z; } BhV;
typedef struct { ApXf x; float s[3]; } BhPart;                           /* a node's local pose */
/* degrees; u 1 = folded. slide: -1 no rocket, 0 loaded, 1 still in the pack. door, sleeve: 0 shut / in, 1 open / out.
 * next: the rocket behind it in the pack: -1 not seen, 0 .. 1 sliding up to its place. */
typedef struct { float th, F, yaw, pitch, kick, door, slide[BH_TUBES], sleeve[BH_TUBES], next[BH_TUBES]; } BhState;

/* ---- the model's measures (golden.json has them again; the test compares) ---- */
static const BhV kBhP0 = {-0.308f, -0.330f, 1.524f};                     /* the shoulder's axle */
#define BH_LA 0.38788142f                                                /* the arm's length */
#define BH_HT 0.116f                                                     /* the pod's tilt axis above the wrist */
#define BH_THD 249.79010f                                                /* the arm's angle, folded */
#define BH_HOME 32.0f                                                    /* ... and up, looking ahead */
#define BH_U 0.267f                                                      /* how far a rocket slides from the pack into its tube */
#define BH_Y4 (-0.044f)                                                  /* a loaded rocket's tail */
#define BH_LR 0.145f                                                     /* a rocket's length */
static const float kBhTube[BH_TUBES][2] = {{-0.038f, 0.0185f}, {0, 0.0185f}, {0.038f, 0.0185f}, {-0.038f, -0.0185f}, {0, -0.0185f}, {0.038f, -0.0185f}};

static inline BhV bhv(float x, float y, float z) { BhV v = {x, y, z}; return v; }
static inline BhV bhAdd(BhV a, BhV b) { return bhv(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline BhM bhT(BhV v) { BhM m = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {v.x, v.y, v.z}}; return m; }
static inline BhM bhRx(float d) { float c = cosf(d * BH_RAD), s = sinf(d * BH_RAD); BhM m = {{{1, 0, 0}, {0, c, -s}, {0, s, c}}, {0, 0, 0}}; return m; }
static inline BhM bhRz(float d) { float c = cosf(d * BH_RAD), s = sinf(d * BH_RAD); BhM m = {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}, {0, 0, 0}}; return m; }
static inline BhV bhDir(const BhM* m, BhV v) { return bhv(m->r[0][0] * v.x + m->r[0][1] * v.y + m->r[0][2] * v.z, m->r[1][0] * v.x + m->r[1][1] * v.y + m->r[1][2] * v.z, m->r[2][0] * v.x + m->r[2][1] * v.y + m->r[2][2] * v.z); }
static inline BhV bhAt(const BhM* m, BhV v) { return bhAdd(bhDir(m, v), bhv(m->t[0], m->t[1], m->t[2])); }
static inline BhM bhDo(BhM a, BhM b)                                     /* b first, then a */
{
    BhM c; BhV t = bhAt(&a, bhv(b.t[0], b.t[1], b.t[2]));
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) c.r[i][j] = a.r[i][0] * b.r[0][j] + a.r[i][1] * b.r[1][j] + a.r[i][2] * b.r[2][j];
    c.t[0] = t.x; c.t[1] = t.y; c.t[2] = t.z;
    return c;
}
/* build space -> the pack's frame: K X S K^-1 with K = half a turn about z, then the backpack bone's place, and S the part's own scale
 * along its axes before it is placed */
static inline void bhToPack(const BhM* X, const float s[3], BhPart* o)
{
    static const float d[3] = {-1, -1, 1}, k[3] = {0.0f, -0.1841f, -1.3375f};
    float R[3][3];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { R[i][j] = d[i] * X->r[i][j] * d[j]; o->x.r[j][i] = R[i][j]; }
    for (int i = 0; i < 3; i++) { o->x.t[i] = d[i] * X->t[i] + k[i] - (R[i][0] * s[0] * k[0] + R[i][1] * s[1] * k[1] + R[i][2] * s[2] * k[2]); o->s[i] = s[i]; }
}
static inline float BhEase(float s) { if (!(s > 0)) return 0; if (s >= 1) return 1; s = s * s * s * (10 + s * (6 * s - 15)); return s > 1 ? 1 : s; }

/* the pod's own frame: x across the tubes, y the way they shoot, z up, origin on its tilt axis */
static inline BhM BhPod(const BhState* s)
{
    BhM A = bhDo(bhT(kBhP0), bhRx(s->th)); BhV T = bhAt(&A, bhv(0, BH_LA, 0));
    return bhDo(bhDo(bhDo(bhDo(bhT(T), bhRx(s->F)), bhRz(s->yaw)), bhT(bhv(0, 0, BH_HT))), bhDo(bhRx(s->pitch), bhT(bhv(0, -s->kick, 0))));
}
static inline void BhPose(const BhState* s, BhPart out[BH_MOVING])
{
    static const BhState kDock = {.th = BH_THD, .F = 270, .yaw = -90};
    BhM X[BH_MOVING], A = bhDo(bhT(kBhP0), bhRx(s->th)), up = bhT(bhv(-kBhP0.x, -kBhP0.y, -kBhP0.z)), F, Y, g = BhPod(s), w = BhPod(&kDock);
    float S[BH_MOVING][3]; int hide[BH_MOVING]; memset(hide, 0, sizeof hide);
    BhV T = bhAt(&A, bhv(0, BH_LA, 0));
    F = bhDo(bhT(T), bhRx(s->F)); Y = bhDo(F, bhRz(s->yaw));
    X[BH_FORK] = bhDo(A, up); X[BH_CRADLE] = bhDo(F, up); X[BH_TABLE] = bhDo(Y, up); X[BH_GUN] = bhDo(bhDo(g, bhT(bhv(0, 0, -BH_HT))), up);
    for (int i = 0; i < BH_MOVING; i++) S[i][0] = S[i][1] = S[i][2] = 1.0f;
    for (int k = 0; k < BH_TUBES; k++)
    {
        float v = s->slide[k], u = v < 0 ? 0 : v; BhV p = bhAt(&w, bhv(kBhTube[k][0], 0, kBhTube[k][1]));
        X[BH_RK0 + k] = bhDo(g, bhT(bhv(0, BH_U * u, 0))); hide[BH_RK0 + k] = v < 0;
        X[BH_RD0 + k] = bhDo(w, bhT(bhv(0, BH_Y4 + BH_LR + BH_U * u, 0))); hide[BH_RD0 + k] = !(v > 0 && v < 1); S[BH_RD0 + k][1] = 1 - u < BH_GONE ? BH_GONE : 1 - u;
        X[BH_NX0 + k] = bhDo(w, bhT(bhv(0, BH_U + 0.10f * (1 - s->next[k]), 0))); hide[BH_NX0 + k] = s->next[k] < 0;
        X[BH_SL0 + k] = bhT(bhv(-0.1130f - 0.0785f * s->sleeve[k], p.y, p.z));
    }
    X[BH_DOOR] = bhT(bhv(0, 0, 0.178f * s->door));
    for (int i = 0; i < BH_MOVING; i++) { if (hide[i]) S[i][0] = S[i][1] = S[i][2] = BH_GONE; bhToPack(&X[i], S[i], &out[i]); }
}

/* ---- the movement ---- */
#define BH_UNFOLD_S 0.95f
#define BH_FOLD_S 0.85f
#define BH_DOOR_S 0.40f
#define BH_DOOR_AT 0.27f                     /* this much of the way down, the door starts to open */
#define BH_DOOR_OFF 0.25f                    /* ... and this much of the way up again, it starts to shut */
#define BH_WAIT_S 0.10f                      /* docked and open: a moment before the first rocket */
#define BH_LOAD_S 0.40f                      /* one rocket of a set on its way; a single one takes BH_LOAD1_S */
#define BH_LOAD1_S 0.36f
#define BH_GAP_S 0.022f                      /* the rockets of a set start this long after each other */
#define BH_SLEEVE_S 0.12f
#define BH_NEXT_S 0.47f                      /* the next rocket moves up behind a loaded one: 0.12 s nothing, then 0.35 s */
#define BH_KICK_S 0.16f
#define BH_TURN_FOLD 60.0f                   /* degrees: it folds only from this near the front; farther round it turns back first */

typedef struct { float at, from, to, t, dur; } BhAxis;                   /* eased from one place to another */
static inline void BhGo(BhAxis* a, float to, float dur) { a->from = a->at; a->to = to; a->t = 0; a->dur = dur; }
static inline void BhAxisStep(BhAxis* a, float dt) { if (!(a->dur > 0)) return; a->t += dt; a->at = a->from + (a->to - a->from) * BhEase(a->t / a->dur); if (a->t >= a->dur) { a->at = a->to; a->dur = 0; } }

typedef struct
{
    float out;                               /* 0 folded .. 1 up, even time */
    float door;                              /* 0 shut .. 1 open, even time */
    BhAxis yaw, pitch, lift;                 /* where it aims; lift: degrees the arm stands above its home */
    unsigned empty;                          /* a bit per empty tube */
    unsigned set; float load; int loading;   /* the tubes being filled, and for how long */
    int want;                                /* it wants to go down and fill up */
    int down;                                /* going or staying down (the step before) */
    float settle[BH_TUBES], kick;            /* time left until the next rocket stands behind this one; time left of the kick */
    unsigned shots;                          /* rockets gone since it was made */
    float vy, vp, vl;                        /* how fast it turns, tilts and lifts while it aims, degrees a second */
    int late;                                /* told to fold while it pointed far round: it turns to the front first */
} BhMove;

static inline int BhCount(unsigned m) { int n = 0; for (; m; m &= m - 1) n++; return n; }
static inline int BhLoaded(const BhMove* m) { return BH_TUBES - BhCount(m->empty); }
/* rockets still in the pack; rounds < 0: not known, as good as full */
static inline int BhReserve(const BhMove* m, int rounds) { int n = rounds < 0 ? 99 : rounds - BhLoaded(m); return n < 0 ? 0 : n; }
static inline int BhCanLoad(const BhMove* m, int rounds) { return m->empty != 0 && BhReserve(m, rounds) > 0; }
static inline int BhIdle(const BhMove* m, int rounds)
{
    if (m->out > 0 || m->door > 0 || m->loading || m->kick > 0 || BhCanLoad(m, rounds) || m->yaw.dur > 0 || m->pitch.dur > 0 || m->lift.dur > 0) return 0;
    for (int k = 0; k < BH_TUBES; k++) if (m->settle[k] > 0) return 0;
    return 1;
}
/* One rocket leaves tube k. 0: nothing in it. */
static inline int BhShoot(BhMove* m, int k)
{
    if (k < 0 || k >= BH_TUBES || m->empty >> k & 1u) return 0;
    m->empty |= 1u << k; m->kick = BH_KICK_S; m->shots++;
    return 1;
}
static inline void BhStep(BhMove* m, int on, int rounds, float dt)
{
    /* never more rockets in the tubes than the pack owns; also in a frame of no length (the first one) */
    for (int k = BH_TUBES - 1; k >= 0 && rounds >= 0 && BhLoaded(m) > rounds; k--) if (!(m->set >> k & 1u)) m->empty |= 1u << k;
    if (!(dt > 0)) return;
    if (BhCanLoad(m, rounds) && (m->out <= 0 || BhLoaded(m) == 0)) m->want = 1;         /* docked it fills up before it comes out; empty it goes down */
    if (m->want && !m->loading && !BhCanLoad(m, rounds)) m->want = 0;
    int down = !on || m->want || m->loading;
    if (down && !m->down) { m->vy = m->vp = m->vl = 0; BhGo(&m->yaw, 0, 0.65f); m->late = m->out >= 1 ? 2 : 1; }
    if (!down) m->late = 0;
    if (m->late && (m->late == 1 || fabsf(m->yaw.at) <= BH_TURN_FOLD)) { m->late = 0; BhGo(&m->pitch, 0, 0.45f); BhGo(&m->lift, 0, 0.50f); }
    m->down = down;
    if (!m->late) m->out += down ? -dt / BH_FOLD_S : dt / BH_UNFOLD_S;
    m->out = m->out < 0 ? 0 : m->out > 1 ? 1 : m->out;
    int open = m->loading || (down && m->out <= 1 - BH_DOOR_AT && BhCanLoad(m, rounds)) || (!down && m->door > 0 && m->out < BH_DOOR_OFF);
    m->door += (open ? dt : -dt) / BH_DOOR_S; m->door = m->door < 0 ? 0 : m->door > 1 ? 1 : m->door;
    for (int k = 0; k < BH_TUBES; k++) { m->settle[k] -= dt; if (m->settle[k] < 0) m->settle[k] = 0; }
    if (!m->loading && m->out <= 0 && m->door >= 1 && BhCanLoad(m, rounds))
    {
        int left = BhReserve(m, rounds); m->set = 0;
        for (int k = 0; k < BH_TUBES && left > 0; k++) if (m->empty >> k & 1u) { m->set |= 1u << k; left--; }
        m->loading = 1; m->load = -BH_WAIT_S;
    }
    else if (m->loading)
    {
        int n = BhCount(m->set), i = 0; float d = n > 1 ? BH_LOAD_S : BH_LOAD1_S;
        m->load += dt;
        for (int k = 0; k < BH_TUBES; k++)
            if (m->set >> k & 1u) { if (m->empty >> k & 1u && m->load >= d + BH_GAP_S * i) { m->empty &= ~(1u << k); m->settle[k] = BH_NEXT_S; } i++; }
        if (m->load > d + BH_GAP_S * (n - 1) + 0.02f + BH_SLEEVE_S) { m->loading = 0; m->set = 0; m->want = 0; }
    }
    BhAxisStep(&m->yaw, dt); BhAxisStep(&m->pitch, dt); BhAxisStep(&m->lift, dt);
    m->kick -= dt; if (m->kick < 0) m->kick = 0;
}
static inline void BhStateOf(const BhMove* m, int rounds, BhState* s)
{
    float u = BhEase(1 - m->out), a = 1 - BhEase(u / 0.30f), since = BH_KICK_S - m->kick, kick = 0;
    if (m->kick > 0) { float q = 1 - since / BH_KICK_S, r = since / 0.02f + 0.4f; kick = q * q * (r > 1 ? 1 : r); }
    s->th = BH_HOME + m->lift.at; s->th += (BH_THD - s->th) * u; s->F = 270 * u;
    s->yaw = m->yaw.at * a - 90 * BhEase((u - 0.30f) / 0.40f); s->pitch = m->pitch.at * a + 2.2f * kick; s->kick = 0.009f * kick;
    s->door = BhEase(m->door);
    int n = BhCount(m->set), i = 0, left = BhReserve(m, rounds); float d = n > 1 ? BH_LOAD_S : BH_LOAD1_S, end = d + BH_GAP_S * (n - 1);
    unsigned moving = 0;
    for (int k = 0; k < BH_TUBES; k++)
    {
        int gone = m->empty >> k & 1u, mine = m->loading && (m->set >> k & 1u);
        s->slide[k] = gone ? -1.0f : 0.0f; s->sleeve[k] = 0;
        if (!mine) continue;
        float t = m->load - BH_GAP_S * i; i++;
        s->sleeve[k] = BhEase((t + 0.13f) / BH_SLEEVE_S) * (1 - BhEase((m->load - end - 0.02f) / BH_SLEEVE_S));
        if (gone && m->load >= -0.02f) { float v = 1 - BhEase(t / d); s->slide[k] = v < 1e-6f ? 1e-6f : v; moving |= 1u << k; left--; }
    }
    /* what stands behind them in the pack: the last few stand behind the tubes that need them */
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < BH_TUBES; k++)
        {
            if ((int)(m->empty >> k & 1u) != (pass == 0)) continue;
            float since2 = BH_NEXT_S - m->settle[k];
            if (moving >> k & 1u) { s->next[k] = -1; continue; }
            s->next[k] = left > 0 && since2 >= 0.12f ? BhEase((since2 - 0.12f) / 0.35f) : -1;
            if (left > 0) left--;
        }
}

/* ---- aiming. Where the pod may point comes from port/rocket-battery-model/game/aim_check.py (the standing Helldiver, every turn and tilt):
 * raised by BH_LIFT it clears the body and the pack by 17 cm all the way round; on your head's side it has to look up a little for its rockets
 * to clear you by 14 cm. Over BH_TILT_MAX the pod would touch its cradle. A rocket turns by itself, so an enemy outside that is still hit. ---- */
#define BH_LIFT 30.0f
#define BH_TILT_MIN (-20.0f)
#define BH_TILT_MAX 22.0f
#define BH_TURN_V 620.0f                     /* degrees a second, and a second a second */
#define BH_TURN_A 5200.0f
#define BH_TILT_V 260.0f
#define BH_TILT_A 2600.0f
#define BH_LIFT_V 130.0f
#define BH_LIFT_A 900.0f
#define BH_ON_DEG 5.0f                       /* this near the aim is on it */
static inline float bhClamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float bhWrap(float d) { d = fmodf(d, 360.0f); return d > 180.0f ? d - 360.0f : d <= -180.0f ? d + 360.0f : d; }
/* the lowest tilt at which a rocket leaves clear of you, for a turn (+ left) */
static inline float BhTiltMin(float yaw)
{
    yaw = bhWrap(yaw);
    float a = 18.0f - (yaw + 42.0f), b = 18.0f + (yaw + 88.0f);          /* falls off ahead of and behind the head, a degree a degree */
    return bhClamp(a < b ? a : b, BH_TILT_MIN, 18.0f);
}
static inline void BhSlew(float* at, float* v, float to, float vmax, float acc, float dt)
{
    float e = to - *at, d = fabsf(e), top = sqrtf(1.2f * acc * d), want;
    if (top > vmax) top = vmax;
    if (top * dt >= d) { if (fabsf(*v) * dt <= d + 0.5f) { *at = to; *v = 0; return; } top = d / dt; }
    want = e < 0 ? -top : top;
    *v += bhClamp(want - *v, -acc * dt, acc * dt); *at += *v * dt;
}
/* The turn and tilt that point the raised pod at a point of the build frame */
static inline void BhAngles(BhV p, float* yaw, float* pitch)
{
    BhState s; memset(&s, 0, sizeof s); s.th = BH_HOME + BH_LIFT;
    BhM m = BhPod(&s); float x = p.x - m.t[0], y = p.y - m.t[1], z = p.z - m.t[2];
    *yaw = atan2f(-x, y) / BH_RAD; *pitch = atan2f(z, sqrtf(x * x + y * y)) / BH_RAD;
}
/* One step of aiming, after BhStep; have 0: nothing to aim at, back to looking ahead. 1: it points there (as near as it may) and a rocket may leave. */
static inline int BhAimStep(BhMove* m, int have, float yaw, float pitch, float dt)
{
    if (m->down || m->out < 1 || !(dt > 0)) return 0;
    if (have && !(isfinite(yaw) && isfinite(pitch))) have = 0;
    m->yaw.dur = m->pitch.dur = m->lift.dur = 0; m->yaw.at = bhWrap(m->yaw.at);
    if (!have) yaw = pitch = 0;
    float turn = m->yaw.at + bhWrap(yaw - m->yaw.at), low = have ? BhTiltMin(m->yaw.at) : BH_TILT_MIN, tilt = bhClamp(pitch, low, BH_TILT_MAX);
    BhSlew(&m->yaw.at, &m->vy, turn, BH_TURN_V, BH_TURN_A, dt); BhSlew(&m->pitch.at, &m->vp, tilt, BH_TILT_V, BH_TILT_A, dt); BhSlew(&m->lift.at, &m->vl, have ? BH_LIFT : 0, BH_LIFT_V, BH_LIFT_A, dt);
    m->pitch.at = bhClamp(m->pitch.at, BH_TILT_MIN, BH_TILT_MAX); m->lift.at = bhClamp(m->lift.at, 0, BH_LIFT);
    float off = fabsf(turn - m->yaw.at); m->yaw.at = bhWrap(m->yaw.at);
    return have && off < BH_ON_DEG && m->lift.at > BH_LIFT - 1.0f && m->pitch.at >= BhTiltMin(m->yaw.at) - 1.0f && fabsf(tilt - m->pitch.at) < BH_ON_DEG;
}
/* Nothing to shoot at: go down and fill up, if there is something to fill up with. */
static inline void BhAskFill(BhMove* m, int rounds) { if (!m->down && m->out >= 1 && BhCanLoad(m, rounds)) m->want = 1; }

/* Which of a digit's seven bars (bit 0 = a .. 6 = g) are lit; -1 = blank. */
static inline unsigned BhBars(int digit)
{
    static const uint8_t k[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    return digit < 0 || digit > 9 ? 0u : k[digit];
}
/* The two lit digits of a rocket count, left to right; a leading zero stays dark. */
static inline void BhDigits(int n, int d[2]) { n = n < 0 ? 0 : n > 99 ? 99 : n; d[0] = n >= 10 ? n / 10 : -1; d[1] = n % 10; }
#endif
