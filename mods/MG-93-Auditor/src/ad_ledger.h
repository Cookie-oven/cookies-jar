/* MG-93 Auditor 0.3.0: the drum drops out on a reload, and the gun's screen shows the Ledger live.
 * DRUM: the drum's shell rides its own node au_drum, the flutes and rounds ride the rotor / helix. 0.4.0: while your Helldiver's layer
 * 10 plays the Auditor's reload (590 normal, 591 fast: OUR kneel clips) the drum on the gun is gone from 1.45 clip-s, a fresh one comes in
 * from the right with the left hand 2.62-3.30; the old one is the spent drum (au_spent, a second shell) held in the WORLD: it falls,
 * rolls out to the right, lies 20 s and sinks. Cancel the reload and the drum is simply back (the spent one still lies there).
 * LEDGER (user pick A, screen_ui.py; user 12-16: "display doesnt work"): 55 lit marks on nodes of their own (ledger_marks.py), shown at
 * size 1 or hidden at 0.001: lock brackets, chevron (white hot for a moment after a shot on the lock), range in metres + M, NO LOCK /
 * RELOAD, six cells that fill while the lock builds, the big round count and the drum bar.
 * Pure: tested offline (port\smart-lmg-model\game\test_ledger.c). */
#pragma once
#include <math.h>
#include <string.h>

/* ---- the drum's drop (0.4.0: CLIP seconds of our kneel reload, the same in the fast 591 and the normal 590 clip: both run the same
 * first 3.3 s; mkreload_clip.py / reload_hand.py). The game plays the clip faster to fit the reload's own time (591: 4.98 s in 3.29 s),
 * so ad_reload.h turns the state's seconds into clip seconds. User 12-16: "its too massive, just to appear at the right momment in the
 * animation"; "i would like the discarded mag to remain on the ground for a while" ---- */
#define AD_DROP_OUT 1.45f        /* the old drum leaves the gun: from here it is the spent drum (au_spent, held in the world) */
#define AD_DROP_SHOW 2.62f       /* the fresh drum shows, 24 cm out to the right, in the left hand's way */
#define AD_DROP_SLIDE 2.71f      /* ... slides in with the hand ... */
#define AD_DROP_HOME 3.21f       /* ... home ... */
#define AD_DROP_SEAT 3.30f       /* ... and a 6 mm clunk as it seats */
#define AD_DROP_SIDE 0.24f
#define AD_DROP_GONE 0.001f
static const float kAdDrumPivot[3] = {0.100f, 0.270f, -0.310f};   /* the drum's middle (DC + half its length) */

typedef struct AdDrop { float R[3][3], off[3], s; } AdDrop;   /* x -> pivot + off + s R (x - pivot) */

static inline float AdClamp01(float u) { return u < 0 ? 0 : u > 1 ? 1 : u; }
static inline float AdSmooth(float u) { u = AdClamp01(u); return u * u * (3 - 2 * u); }
/* the drum on the gun. reloading: 1 while layer 10 plays the reload; tc: CLIP seconds in it */
static inline void AdDropAt(int reloading, float tc, AdDrop* d)
{
    memset(d, 0, sizeof *d); d->s = 1.0f; d->R[0][0] = d->R[1][1] = d->R[2][2] = 1.0f;
    if (!reloading || tc < AD_DROP_OUT || tc >= AD_DROP_SEAT) return;
    if (tc < AD_DROP_SHOW) { d->s = AD_DROP_GONE; return; }                       /* out: the spent drum takes over */
    if (tc < AD_DROP_SLIDE) { d->off[0] = AD_DROP_SIDE; d->s = AD_DROP_GONE + (1.0f - AD_DROP_GONE) * AdSmooth((tc - AD_DROP_SHOW) / (AD_DROP_SLIDE - AD_DROP_SHOW)); return; }
    if (tc < AD_DROP_HOME) { d->off[0] = AD_DROP_SIDE * (1.0f - AdSmooth((tc - AD_DROP_SLIDE) / (AD_DROP_HOME - AD_DROP_SLIDE))); return; }
    d->off[0] = -0.006f * sinf(3.14159265f * (tc - AD_DROP_HOME) / (AD_DROP_SEAT - AD_DROP_HOME));
}

/* ---- the spent drum: a rigid world pose. Row vectors (the engine's): x' = x R + t, rows of R = the axes ---- */
#define AD_SPENT_RADIUS 0.128f
#define AD_SPENT_SIDE 0.50f      /* m/s out to the gun's right as it leaves */
#define AD_SPENT_STAY 20.0f      /* lies this long ... */
#define AD_SPENT_SINK 1.5f       /* ... then sinks 0.4 m into the ground and is gone */
typedef struct AdXf { float R[3][3], t[3]; } AdXf;
static inline void AdXfMul(const AdXf* a, const AdXf* b, AdXf* o)      /* first a, then b */
{
    AdXf r;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float v = 0; for (int k = 0; k < 3; k++) v += a->R[i][k] * b->R[k][j]; r.R[i][j] = v; }
    for (int j = 0; j < 3; j++) { float v = b->t[j]; for (int k = 0; k < 3; k++) v += a->t[k] * b->R[k][j]; r.t[j] = v; }
    *o = r;
}
static inline void AdXfInv(const AdXf* a, AdXf* o)      /* a rotation + a move only */
{
    AdXf r;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.R[i][j] = a->R[j][i];
    for (int j = 0; j < 3; j++) { float v = 0; for (int k = 0; k < 3; k++) v -= a->t[k] * r.R[k][j]; r.t[j] = v; }
    *o = r;
}
static inline float AdLen3(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
/* the row-vector matrix of a turn by ang about the unit axis a (right hand) */
static inline void AdTurn(const float a[3], float ang, float M[3][3])
{
    float c = cosf(ang), s = sinf(ang), C = 1 - c;
    float Rc[3][3] = {{c + a[0] * a[0] * C, a[0] * a[1] * C - a[2] * s, a[0] * a[2] * C + a[1] * s},
                      {a[1] * a[0] * C + a[2] * s, c + a[1] * a[1] * C, a[1] * a[2] * C - a[0] * s},
                      {a[2] * a[0] * C - a[1] * s, a[2] * a[1] * C + a[0] * s, c + a[2] * a[2] * C}};
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) M[i][j] = Rc[j][i];
}
/* 0.4.1 (user 12-17: "make that handle fold-able ... not so out of the silhouette"): the front handle (au_handle) on one hinge at its foot.
 * f: 0 held out (as built), 1 folded flat along the drum's left side. It opens as the Auditor comes into your hands and folds when it leaves. */
#define AD_FOLD_OPEN 0.30f       /* s: folded -> out */
#define AD_FOLD_SHUT 0.35f       /* s: out -> folded */
static inline float AdFoldStep(float f, int held, float dt)
{
    if (!(dt > 0.0f)) return f;
    if (dt > 0.1f) dt = 0.1f;
    f += held ? -dt / AD_FOLD_OPEN : dt / AD_FOLD_SHUT;
    return f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
}
/* the handle node's local pose: rest (the hinge spot, identity) turned about the hinge by angle x smooth(f) */
static inline void AdHandlePose(float f, const float rest[16], const float axis[3], float angle, float q[16])
{
    float M[3][3]; AdTurn(axis, angle * AdSmooth(f), M); memcpy(q, rest, 16 * sizeof(float));
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) q[3 * i + j] = M[i][j];
}

/* u: seconds since it left the gun; gun0: the gun's world pose then; ground: the ground's height (your Helldiver's feet then);
 * rest: au_spent's rest (local to the gun: in place on it). Out: au_spent's world pose. 0 once it has sunk away. It falls (and turns
 * level) as it leaves, lands, rolls ~20 cm out to the gun's right and stops, lies AD_SPENT_STAY s, sinks. */
static inline int AdSpentWorld(float u, const AdXf* gun0, float ground, const AdXf* rest, AdXf* out)
{
    if (!(u >= 0.0f) || u > AD_SPENT_STAY + AD_SPENT_SINK) return 0;
    float c0[3], y[3], yh[3], side[3], d[3] = {0, 0, 0};
    for (int j = 0; j < 3; j++) { c0[j] = gun0->t[j]; for (int k = 0; k < 3; k++) c0[j] += kAdDrumPivot[k] * gun0->R[k][j]; }
    for (int j = 0; j < 3; j++) y[j] = gun0->R[1][j];
    yh[0] = y[0]; yh[1] = y[1]; yh[2] = 0; side[0] = gun0->R[0][0]; side[1] = gun0->R[0][1]; side[2] = 0;
    float ly = AdLen3(yh), ls = AdLen3(side);
    if (ly < 1e-4f || ls < 1e-4f) return 0;
    for (int j = 0; j < 3; j++) { yh[j] /= ly; side[j] /= ls; }
    const float g = 9.8f; float drop = c0[2] - (ground + AD_SPENT_RADIUS); if (drop < 0) drop = 0;
    float tl = sqrtf(2.0f * drop / g), fall = u < tl ? u : tl, f = tl > 1e-4f ? fall / tl : 1.0f, run = AD_SPENT_SIDE * fall;
    if (u > tl) run += AD_SPENT_SIDE / 2.5f * (1.0f - expf(-2.5f * (u - tl)));
    for (int j = 0; j < 3; j++) d[j] = side[j] * run;
    d[2] -= 0.5f * g * fall * fall;
    if (u > AD_SPENT_STAY) d[2] -= 0.4f * AdSmooth((u - AD_SPENT_STAY) / AD_SPENT_SINK);
    /* level: y onto yh, by the fall's fraction; then it rolls about yh as far as it ran */
    float ax[3] = {y[1] * yh[2] - y[2] * yh[1], y[2] * yh[0] - y[0] * yh[2], y[0] * yh[1] - y[1] * yh[0]}, la = AdLen3(ax), Lv[3][3], Rl[3][3];
    float dot = (y[0] * yh[0] + y[1] * yh[1] + y[2] * yh[2]) / AdLen3(y);
    if (la > 1e-5f) { for (int j = 0; j < 3; j++) ax[j] /= la; AdTurn(ax, acosf(dot > 1 ? 1 : dot < -1 ? -1 : dot) * f, Lv); }
    else { memset(Lv, 0, sizeof Lv); Lv[0][0] = Lv[1][1] = Lv[2][2] = 1; }
    /* rolling without slip: the ground contact stands still, so it turns about +yh (right hand) when it runs along yh x up = (yh.y, -yh.x, 0) */
    float rollAx[3] = {yh[0], yh[1], 0}, sgn = yh[1] * side[0] - yh[0] * side[1] > 0 ? 1.0f : -1.0f;
    AdTurn(rollAx, sgn * run / AD_SPENT_RADIUS, Rl);
    AdXf rot = {{{0}}}, at0, w0;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float v = 0; for (int k = 0; k < 3; k++) v += Lv[i][k] * Rl[k][j]; rot.R[i][j] = v; }
    AdXfMul(rest, gun0, &w0);                                   /* where it sat on the gun */
    for (int j = 0; j < 3; j++) at0.t[j] = w0.t[j] - c0[j];
    memcpy(at0.R, w0.R, sizeof at0.R);
    AdXfMul(&at0, &rot, out);                                   /* turned about its middle ... */
    for (int j = 0; j < 3; j++) out->t[j] += c0[j] + d[j];     /* ... then carried */
    return 1;
}
/* a pose (16 floats: rows 0-8, move 9-11, scale 12-14, [15]) from / to AdXf */
static inline void AdXfFromPose(const float q[16], AdXf* x) { for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) x->R[i][j] = q[3 * i + j]; for (int j = 0; j < 3; j++) x->t[j] = q[9 + j]; }
static inline void AdXfToPose(const AdXf* x, const float like[16], float q[16]) { memcpy(q, like, 16 * sizeof(float)); for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) q[3 * i + j] = x->R[i][j]; for (int j = 0; j < 3; j++) q[9 + j] = x->t[j]; }
/* a node pose (rotation stored transposed 0-8, translation 9-11, scale 12-14) carried by the drop */
static inline void AdDropPose(const AdDrop* d, const float in[16], float out[16])
{
    float R[3][3], t[3]; memcpy(out, in, 16 * sizeof(float));
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) R[i][j] = in[3 * j + i];       /* R[i][j] stored at [3 j + i] */
    for (int i = 0; i < 3; i++) t[i] = in[9 + i] - kAdDrumPivot[i];
    for (int i = 0; i < 3; i++)
    {
        float a = 0; for (int k = 0; k < 3; k++) a += d->R[i][k] * t[k];
        out[9 + i] = kAdDrumPivot[i] + d->off[i] + d->s * a;
        for (int j = 0; j < 3; j++) { float b = 0; for (int k = 0; k < 3; k++) b += d->R[i][k] * R[k][j]; out[3 * j + i] = b; }
        out[12 + i] = in[12 + i] * d->s;
    }
}

/* ---- the Ledger ---- */
typedef struct AdLedgerIn
{
    int rounds;          /* in the magazine, -1 unknown */
    int locked;          /* a lock that holds */
    float build;         /* 0..1 while a lock builds */
    float range;         /* metres to the lock */
    int reloading;
    float hot;           /* seconds the chevron still shows white hot */
} AdLedgerIn;

/* segments a..g (bit 0 = a) for '0'..'9' */
static const unsigned char kAdSeg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
/* three digits '%3d' (blank leading zeros; value < 0: all dark) into 21 shown flags starting at mk[first] */
static inline void AdLedgerNumber(float* mk, int first, int value)
{
    if (value > 999) value = 999;
    int d[3] = {value / 100, value / 10 % 10, value % 10};
    for (int i = 0; i < 3; i++)
    {
        int blank = value < 0 || (i == 0 && value < 100) || (i == 1 && value < 10);
        for (int s = 0; s < 7; s++) mk[first + 7 * i + s] = !blank && (kAdSeg[d[i]] >> s & 1) ? 1.0f : 0.0f;
    }
}
/* mk[AD_MARKS]: 0 hidden, else the size (the bar: its length 0..1) */
static inline void AdLedger(const AdLedgerIn* in, float* mk, int count)
{
    for (int k = 0; k < count; k++) mk[k] = 0.0f;
    int lock = in->locked && !in->reloading, n = in->rounds;
    if (lock)
    {
        mk[AD_MK_BRK] = 1.0f; mk[in->hot > 0 ? AD_MK_CHEVH : AD_MK_CHEV] = 1.0f; mk[AD_MK_M] = 1.0f;
        AdLedgerNumber(mk, AD_MK_R0A, (int)(in->range + 0.5f));
        for (int i = 0; i < 6; i++) mk[AD_MK_W0 + i] = 1.0f;
    }
    else
    {
        if (in->reloading || n == 0) mk[AD_MK_RELOAD] = 1.0f;
        else mk[AD_MK_NOLOCK] = 1.0f;
        if (!in->reloading) { int c = (int)(AdClamp01(in->build) * 6.0f); for (int i = 0; i < c && i < 6; i++) mk[AD_MK_W0 + i] = 1.0f; }
    }
    AdLedgerNumber(mk, AD_MK_C0A, n);
    if (n > 0) mk[AD_MK_BAR] = (float)n / (float)AD_CAPACITY > 1.0f ? 1.0f : (float)n / (float)AD_CAPACITY;
}
