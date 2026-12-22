/* IMP-45 Impaler 0.1.32: the right hand's reach back to the pack's port and up to the gun's socket (user 12-04 picked "Right hand
 * back to the port", "make the animation look natural"; 12-05 "Build the animation"). Pure math, no game calls, so
 * tests/arm_test.c runs it on the 0.1.28 pose capture (session 372213bb) before any of it reaches the game.
 *
 * Skeleton (your Helldiver, read off that capture): chest 28 -> r_clavicle 65 -> r_shoulder 67 -> r_elbow 69 -> r_hand 71 ->
 * attach_hand_r 84 (the gun rides it); the pack rides node 29 (a child of 28). Everything here is in the chest's frame (28),
 * built from the engine locals of this very frame, so the body's own motion (walk, aim, sprint) needs no world pose at all.
 *
 * Engine locals: 16 floats, rotation rows (3x3), position, scale, pad; row vectors: p_parent = p_local @ M.
 *
 * The reach (ImpArmSolve): a two-bone IK puts the palm on a timed path (the grip -> past the hip -> the plug's park -> pulled
 * out -> above the socket -> into the socket -> back to the grip). The upper arm turns as one piece so the elbow stays a hinge
 * (no sideways bend), the hand keeps its own local turn (the wrist rides along as the game animates it), and attach_hand_r is
 * counter-turned so the gun stays exactly where the game put it (the left hand keeps its grip). The path starts and ends on
 * the game's own palm and elbow, so it begins and ends on the game's pose (no pop). */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

enum { IMP_ARM_CHEST = 28, IMP_ARM_PACK = 29, IMP_ARM_CLAV = 65, IMP_ARM_SHOULDER = 67, IMP_ARM_ELBOW = 69, IMP_ARM_HAND = 71, IMP_ARM_ATTACH = 84 };

typedef struct { float m[4][4]; } ImpM4;

static inline ImpM4 ImpM4Local(const float L[16])
{
    ImpM4 M; memset(&M, 0, sizeof M);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) M.m[r][c] = L[r * 3 + c] * L[12 + r];
    M.m[3][0] = L[9]; M.m[3][1] = L[10]; M.m[3][2] = L[11]; M.m[3][3] = 1.0f;
    return M;
}
/* back to engine local layout; scale = the rows' lengths; pad copied from `like` */
static inline void ImpM4ToLocal(const ImpM4* M, const float like[16], float L[16])
{
    for (int r = 0; r < 3; r++)
    {
        float s = sqrtf(M->m[r][0] * M->m[r][0] + M->m[r][1] * M->m[r][1] + M->m[r][2] * M->m[r][2]);
        float k = s > 1e-12f ? 1.0f / s : 0.0f;
        for (int c = 0; c < 3; c++) L[r * 3 + c] = M->m[r][c] * k;
        L[12 + r] = s;
    }
    L[9] = M->m[3][0]; L[10] = M->m[3][1]; L[11] = M->m[3][2]; L[15] = like[15];
}
static inline ImpM4 ImpM4Mul(const ImpM4* A, const ImpM4* B)   /* A then B (row vectors: p @ A @ B) */
{
    ImpM4 R;
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++)
        R.m[r][c] = A->m[r][0] * B->m[0][c] + A->m[r][1] * B->m[1][c] + A->m[r][2] * B->m[2][c] + A->m[r][3] * B->m[3][c];
    return R;
}
static inline ImpM4 ImpM4Inv(const ImpM4* M)   /* affine (last column 0 0 0 1) */
{
    const float (*a)[4] = M->m;
    float d = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    ImpM4 R; memset(&R, 0, sizeof R);
    float k = fabsf(d) > 1e-20f ? 1.0f / d : 0.0f;
    R.m[0][0] = (a[1][1] * a[2][2] - a[1][2] * a[2][1]) * k; R.m[0][1] = (a[0][2] * a[2][1] - a[0][1] * a[2][2]) * k; R.m[0][2] = (a[0][1] * a[1][2] - a[0][2] * a[1][1]) * k;
    R.m[1][0] = (a[1][2] * a[2][0] - a[1][0] * a[2][2]) * k; R.m[1][1] = (a[0][0] * a[2][2] - a[0][2] * a[2][0]) * k; R.m[1][2] = (a[0][2] * a[1][0] - a[0][0] * a[1][2]) * k;
    R.m[2][0] = (a[1][0] * a[2][1] - a[1][1] * a[2][0]) * k; R.m[2][1] = (a[0][1] * a[2][0] - a[0][0] * a[2][1]) * k; R.m[2][2] = (a[0][0] * a[1][1] - a[0][1] * a[1][0]) * k;
    for (int c = 0; c < 3; c++) R.m[3][c] = -(a[3][0] * R.m[0][c] + a[3][1] * R.m[1][c] + a[3][2] * R.m[2][c]);
    R.m[3][3] = 1.0f;
    return R;
}
/* ---- small vectors */
typedef struct { float x, y, z; } ImpV;
static inline ImpV impv(float x, float y, float z) { ImpV v = {x, y, z}; return v; }
static inline ImpV impadd(ImpV a, ImpV b) { return impv(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline ImpV impsub(ImpV a, ImpV b) { return impv(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline ImpV impmul(ImpV a, float k) { return impv(a.x * k, a.y * k, a.z * k); }
static inline float impdot(ImpV a, ImpV b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline ImpV impcross(ImpV a, ImpV b) { return impv(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float implen(ImpV a) { return sqrtf(impdot(a, a)); }
static inline ImpV impnorm(ImpV a, ImpV fallback) { float l = implen(a); return l > 1e-6f ? impmul(a, 1.0f / l) : fallback; }
static inline ImpV impmix(ImpV a, ImpV b, float t) { return impadd(a, impmul(impsub(b, a), t)); }
static inline ImpV ImpM4Pos(const ImpM4* M) { return impv(M->m[3][0], M->m[3][1], M->m[3][2]); }
static inline ImpV ImpM4Row(const ImpM4* M, int r) { return impv(M->m[r][0], M->m[r][1], M->m[r][2]); }
static inline ImpV ImpM4Point(const ImpM4* M, ImpV p)   /* a point of that frame, in its parent's */
{
    return impv(p.x * M->m[0][0] + p.y * M->m[1][0] + p.z * M->m[2][0] + M->m[3][0], p.x * M->m[0][1] + p.y * M->m[1][1] + p.z * M->m[2][1] + M->m[3][1],
                p.x * M->m[0][2] + p.y * M->m[1][2] + p.z * M->m[2][2] + M->m[3][2]);
}
static inline ImpV ImpM4Dir(const ImpM4* M, ImpV p)
{
    return impv(p.x * M->m[0][0] + p.y * M->m[1][0] + p.z * M->m[2][0], p.x * M->m[0][1] + p.y * M->m[1][1] + p.z * M->m[2][1], p.x * M->m[0][2] + p.y * M->m[1][2] + p.z * M->m[2][2]);
}
/* the turn taking orthonormal rows (u0 n0 w0) onto (u1 n1 w1), about `pivot`: p' = p @ R */
static inline ImpM4 ImpM4TurnAbout(ImpV u0, ImpV n0, ImpV u1, ImpV n1, ImpV pivot)
{
    ImpV w0 = impcross(u0, n0), w1 = impcross(u1, n1);
    float B0[3][3] = {{u0.x, u0.y, u0.z}, {n0.x, n0.y, n0.z}, {w0.x, w0.y, w0.z}}, B1[3][3] = {{u1.x, u1.y, u1.z}, {n1.x, n1.y, n1.z}, {w1.x, w1.y, w1.z}};
    ImpM4 R; memset(&R, 0, sizeof R);
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) R.m[r][c] = B0[0][r] * B1[0][c] + B0[1][r] * B1[1][c] + B0[2][r] * B1[2][c];   /* B0^T B1 */
    ImpV q = ImpM4Dir(&R, pivot);
    R.m[3][0] = pivot.x - q.x; R.m[3][1] = pivot.y - q.y; R.m[3][2] = pivot.z - q.z; R.m[3][3] = 1.0f;
    return R;
}
/* the shortest turn taking direction a onto b, about `pivot` */
static inline ImpM4 ImpM4Arc(ImpV a, ImpV b, ImpV pivot, ImpV hint)
{
    a = impnorm(a, hint); b = impnorm(b, hint);
    ImpV ax = impcross(a, b);
    if (implen(ax) < 1e-6f) ax = impnorm(impcross(a, hint), impv(0, 0, 1));
    ax = impnorm(ax, impv(0, 0, 1));
    return ImpM4TurnAbout(a, ax, b, ax, pivot);
}

/* ---- quaternion blend of two locals (the game's and ours) by w: rotation nlerp, position and scale lerp */
static inline void ImpQuatOf(const float L[16], float q[4])
{
    float m00 = L[0], m01 = L[1], m02 = L[2], m10 = L[3], m11 = L[4], m12 = L[5], m20 = L[6], m21 = L[7], m22 = L[8], tr = m00 + m11 + m22;
    if (tr > 0.0f) { float s = sqrtf(tr + 1.0f) * 2.0f; q[3] = 0.25f * s; q[0] = (m12 - m21) / s; q[1] = (m20 - m02) / s; q[2] = (m01 - m10) / s; }
    else if (m00 > m11 && m00 > m22) { float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f; q[3] = (m12 - m21) / s; q[0] = 0.25f * s; q[1] = (m01 + m10) / s; q[2] = (m20 + m02) / s; }
    else if (m11 > m22) { float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f; q[3] = (m20 - m02) / s; q[0] = (m01 + m10) / s; q[1] = 0.25f * s; q[2] = (m12 + m21) / s; }
    else { float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f; q[3] = (m01 - m10) / s; q[0] = (m20 + m02) / s; q[1] = (m12 + m21) / s; q[2] = 0.25f * s; }
}
static inline void ImpQuatTo(const float q[4], float L[16])
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    L[0] = 1 - 2 * (y * y + z * z); L[1] = 2 * (x * y + z * w);     L[2] = 2 * (x * z - y * w);
    L[3] = 2 * (x * y - z * w);     L[4] = 1 - 2 * (x * x + z * z); L[5] = 2 * (y * z + x * w);
    L[6] = 2 * (x * z + y * w);     L[7] = 2 * (y * z - x * w);     L[8] = 1 - 2 * (x * x + y * y);
}
static inline void ImpBlendLocal(const float A[16], const float B[16], float w, float out[16])
{
    if (w <= 0.0f) { memcpy(out, A, 64); return; }
    if (w >= 1.0f) { memcpy(out, B, 64); return; }
    float qa[4], qb[4], q[4]; ImpQuatOf(A, qa); ImpQuatOf(B, qb);
    float d = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3], sgn = d < 0.0f ? -1.0f : 1.0f, n = 0.0f;
    for (int k = 0; k < 4; k++) { q[k] = qa[k] * (1.0f - w) + qb[k] * sgn * w; n += q[k] * q[k]; }
    n = n > 1e-20f ? 1.0f / sqrtf(n) : 0.0f; for (int k = 0; k < 4; k++) q[k] *= n;
    ImpQuatTo(q, out);
    for (int k = 9; k < 15; k++) out[k] = A[k] + (B[k] - A[k]) * w;
    out[15] = A[15];
}

/* ---- the reach's timeline. Times in seconds from the R press; points in the pack's frame (node 29: x side, the port on -x;
 * -y toward the chest; z up), or live: the grip (the game's own palm this frame) and the socket (where the game holds the gun
 * this frame, plus some distance along the gun's up). The elbow's way (pole) has keys of its own; the live pole is the game's
 * own elbow. 0.1.32 test run 1 (tests/arm_test.c): a pole "back" turned into "up" (elbow over the shoulder) and a straight
 * lift from the hip to the socket passed 10 cm from the shoulder (the arm folded shut and flipped): the hand swings out
 * round the shoulder now, and every pole points out and down. */
#define IMP_ARM_PALM 0.075f            /* the palm's centre, along the hand's x from the wrist (r_hand's origin) */
#define IMP_ARM_FADE_S 0.10f           /* blend in / out (the path starts and ends on the game's pose anyway) */
#define IMP_ARM_RMIN 0.26f             /* the palm's target is kept this far from the shoulder joint (softly): run 3 (gun far forward,
                                        * the reload capture) passed the hand in front of the shoulder, the arm folded to 160 deg
                                        * and snapped straight; this keeps it out of that fold for any place the gun is in */
#define IMP_ARM_RSOFT 0.03f
#define IMP_ARM_SOFT_K 0.90f           /* soft reach: past this share of the arm's length the wrist eases toward 0.995 of it instead of
                                        * snapping straight (run 4: near full reach the elbow turned 26 deg in one frame) */
#define IMP_ARM_VMAX 1.6f              /* the plan: no stretch of the path faster than this on average (m/s); run 4: the gun far
                                        * forward made a 0.4 m swing in 0.2 s (5.5 m/s); longer stretches get more time */
enum { IMP_KEY_PACK = 0, IMP_KEY_GRIP = 1, IMP_KEY_SOCK = 2 };
typedef struct { float t; int kind; float p[3]; } ImpArmKey;            /* SOCK: p = offset from the socket in the gun's frame (84) */
typedef struct { float t; int live; float p[3]; } ImpArmPole;          /* live 1: the game's own elbow; 0: p in the pack's frame; 2: p in the gun's */
#define IMP_ARM_KEYS 12
#define IMP_ARM_POLES 7
typedef struct { ImpArmKey key[IMP_ARM_KEYS]; ImpArmPole pole[IMP_ARM_POLES]; int grabKey, seatKey; } ImpArmKeys;
static const ImpArmKeys kImpArmKeys = {   /* run 2: the swings were ~900 deg/s -> 1.78 s; run 5: the two elbow swings (back to the port,
                                           * out round the shoulder) still 770 deg/s -> 1.92 s (tests: < 720 deg/s) */
    {
        {0.00f, IMP_KEY_GRIP, {0, 0, 0}},
        {0.26f, IMP_KEY_PACK, {-0.340f, -0.220f, -0.080f}},   /* down the right side at the waist */
        {0.46f, IMP_KEY_PACK, {-0.310f, 0.040f, -0.110f}},    /* beside the port, coming in from outside */
        {0.56f, IMP_KEY_PACK, {-0.248f, 0.060f, -0.105f}},    /* at the plug's park (1.5 cm out of it: run 7, the wrist grazed the pack) */
        {0.64f, IMP_KEY_PACK, {-0.248f, 0.060f, -0.105f}},
        {0.74f, IMP_KEY_PACK, {-0.320f, 0.030f, -0.090f}},    /* pulled out */
        {1.06f, IMP_KEY_PACK, {-0.470f, -0.070f, 0.120f}},    /* swung out, round the shoulder */
        {1.26f, IMP_KEY_SOCK, {0.270f, 0, 0.020f}},           /* out beside the gun's right side, level with the socket */
        {1.38f, IMP_KEY_SOCK, {0.110f, 0, 0.020f}},           /* in: the plug at the socket from the outside (it slides the
                                                               * last 11 cm home itself); run 6: over the top, the wrist and
                                                               * forearm went through the stock */
        {1.44f, IMP_KEY_SOCK, {0.110f, 0, 0.020f}},
        {1.54f, IMP_KEY_SOCK, {0.250f, -0.050f, -0.010f}},    /* lets go, out to the side before dropping to the grip */
        {2.04f, IMP_KEY_GRIP, {0, 0, 0}},                     /* run 7: back to the grip took the shoulder 720 deg/s -> +0.12 s */
    },
    {
        {0.00f, 1, {0, 0, 0}},
        {0.26f, 0, {-1.00f, 0.00f, -0.55f}},                  /* reaching back: out and down */
        {0.74f, 0, {-1.00f, 0.00f, -0.55f}},
        {1.06f, 0, {-0.90f, -0.10f, -0.60f}},                 /* the swing up: out and down */
        {1.26f, 2, {1.00f, 0.50f, 0.00f}},                    /* at the socket (gun frame): out to its right, a little forward */
        {1.54f, 2, {1.00f, 0.50f, 0.00f}},
        {2.04f, 1, {0, 0, 0}},
    },
    3, 8,
};
/* the times one reach runs on (ImpArmPlanMake: the keys' times, stretched where the path is long for where the gun is) */
typedef struct { float key[IMP_ARM_KEYS], pole[IMP_ARM_POLES]; } ImpArmPlan;
static inline float ImpArmLength(const ImpArmPlan* pl) { return pl->key[IMP_ARM_KEYS - 1]; }

typedef struct
{
    float palmErr;                     /* palm to its target (m): 0 unless out of reach */
    float elbowDeg;                    /* the elbow's bend (0 straight) */
    int clamped;                       /* the target was out of the arm's reach (pulled in) */
    ImpV palm, elbow, wrist, target;   /* chest frame, for logs and tests */
} ImpArmDiag;

/* Catmull-Rom (time-scaled) through n keys; zero speed at the ends and where two keys are the same point (a hold) */
static inline ImpV ImpArmPath(const ImpV* P, const float* T, int n, float t)
{
    if (t <= T[0]) return P[0];
    if (t >= T[n - 1]) return P[n - 1];
    int i = 0; while (i < n - 2 && t > T[i + 1]) i++;
    float h = T[i + 1] - T[i], s = h > 1e-6f ? (t - T[i]) / h : 1.0f;
    ImpV m0 = impv(0, 0, 0), m1 = impv(0, 0, 0);
    if (i > 0 && implen(impsub(P[i], P[i - 1])) > 1e-4f && implen(impsub(P[i + 1], P[i])) > 1e-4f) m0 = impmul(impsub(P[i + 1], P[i - 1]), h / (T[i + 1] - T[i - 1]));
    if (i + 2 < n && implen(impsub(P[i + 2], P[i + 1])) > 1e-4f && implen(impsub(P[i + 1], P[i])) > 1e-4f) m1 = impmul(impsub(P[i + 2], P[i]), h / (T[i + 2] - T[i]));
    float s2 = s * s, s3 = s2 * s;
    return impadd(impadd(impmul(P[i], 2 * s3 - 3 * s2 + 1), impmul(m0, s3 - 2 * s2 + s)), impadd(impmul(P[i + 1], -2 * s3 + 3 * s2), impmul(m1, s3 - s2)));
}
static inline float ImpSmooth(float x) { x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; return x * x * (3.0f - 2.0f * x); }

/* this frame's chain and key points (chest frame) */
typedef struct { ImpM4 M29, M65, M67, M69, M71, M84, F67, F69, F71, F84; ImpV S, E0, H0, grip, sockC, up, P[IMP_ARM_KEYS]; float a, b; } ImpArmFrame;
static inline void ImpArmFrameOf(const float L28_29[16], const float L65[16], const float L67[16], const float L69[16], const float L71[16], const float L84[16],
                                 const float sock[3], const ImpArmKeys* k, ImpArmFrame* f)
{
    f->M29 = ImpM4Local(L28_29); f->M65 = ImpM4Local(L65); f->M67 = ImpM4Local(L67); f->M69 = ImpM4Local(L69); f->M71 = ImpM4Local(L71); f->M84 = ImpM4Local(L84);
    f->F67 = ImpM4Mul(&f->M67, &f->M65); f->F69 = ImpM4Mul(&f->M69, &f->F67); f->F71 = ImpM4Mul(&f->M71, &f->F69); f->F84 = ImpM4Mul(&f->M84, &f->F71);
    f->S = ImpM4Pos(&f->F67); f->E0 = ImpM4Pos(&f->F69); f->H0 = ImpM4Pos(&f->F71);
    f->a = implen(impsub(f->E0, f->S)); f->b = implen(impsub(f->H0, f->E0));
    f->grip = impadd(f->H0, impmul(impnorm(ImpM4Row(&f->F71, 0), impv(1, 0, 0)), IMP_ARM_PALM));
    f->sockC = ImpM4Point(&f->F84, impv(sock[0], sock[1], sock[2])); f->up = impnorm(ImpM4Row(&f->F84, 2), impv(0, 0, 1));
    for (int i = 0; i < IMP_ARM_KEYS; i++)
    {
        const ImpArmKey* q = &k->key[i];
        f->P[i] = q->kind == IMP_KEY_GRIP ? f->grip : q->kind == IMP_KEY_SOCK ? ImpM4Point(&f->F84, impv(sock[0] + q->p[0], sock[1] + q->p[1], sock[2] + q->p[2])) : ImpM4Point(&f->M29, impv(q->p[0], q->p[1], q->p[2]));
    }
}
/* once, at the R press: the keys' times, each stretch made long enough for IMP_ARM_VMAX; the elbow's keys follow the same warp */
static inline void ImpArmPlanMake(const float L28_29[16], const float L65[16], const float L67[16], const float L69[16], const float L71[16], const float L84[16],
                                  const float sock[3], const ImpArmKeys* k, ImpArmPlan* pl)
{
    ImpArmFrame f; ImpArmFrameOf(L28_29, L65, L67, L69, L71, L84, sock, k, &f);
    pl->key[0] = k->key[0].t;
    for (int i = 1; i < IMP_ARM_KEYS; i++)
    {
        float dur = k->key[i].t - k->key[i - 1].t, need = implen(impsub(f.P[i], f.P[i - 1])) / IMP_ARM_VMAX;
        pl->key[i] = pl->key[i - 1] + (need > dur ? need : dur);
    }
    for (int j = 0; j < IMP_ARM_POLES; j++)
    {
        float t = k->pole[j].t; int i = 0;
        while (i < IMP_ARM_KEYS - 2 && t > k->key[i + 1].t) i++;
        float h = k->key[i + 1].t - k->key[i].t, s = h > 1e-6f ? (t - k->key[i].t) / h : 0.0f; s = s < 0 ? 0 : s > 1 ? 1 : s;
        pl->pole[j] = pl->key[i] + (pl->key[i + 1] - pl->key[i]) * s;
    }
}

/* One frame. L28_29..L84: this frame's engine locals (the game's: pack 29 under the chest, clavicle 65, shoulder 67, elbow 69,
 * hand 71, attach_hand_r 84); sock: the socket in attach_hand_r's frame (kPlugInGun's position); pl: the reach's plan; t: seconds
 * since it began. Writes our locals for 67, 69, 71, 84 (blended with the game's by the fade). Returns 1 while the reach runs
 * (0 <= t < its length), 0 outside it (outs = the game's). */
static inline int ImpArmSolve(const float L28_29[16], const float L65[16], const float L67[16], const float L69[16], const float L71[16], const float L84[16],
                              const float sock[3], const ImpArmKeys* k, const ImpArmPlan* pl, float t, float o67[16], float o69[16], float o71[16], float o84[16], ImpArmDiag* dg)
{
    memcpy(o67, L67, 64); memcpy(o69, L69, 64); memcpy(o71, L71, 64); memcpy(o84, L84, 64);
    if (dg) memset(dg, 0, sizeof *dg);
    if (!(t >= 0.0f) || t >= ImpArmLength(pl)) return 0;
    ImpArmFrame f; ImpArmFrameOf(L28_29, L65, L67, L69, L71, L84, sock, k, &f);
    ImpM4 M29 = f.M29, M65 = f.M65, M69 = f.M69, M71 = f.M71, F67 = f.F67, F69 = f.F69, F71 = f.F71, F84 = f.F84;
    ImpV S = f.S, E0 = f.E0, H0 = f.H0; float a = f.a, b = f.b;
    ImpV xh0 = impnorm(ImpM4Row(&F71, 0), impv(1, 0, 0));
    ImpV target = ImpArmPath(f.P, pl->key, IMP_ARM_KEYS, t);
    {
        ImpV r = impsub(target, S); float rl = implen(r);
        float soft = IMP_ARM_RMIN + IMP_ARM_RSOFT * logf(1.0f + expf((rl - IMP_ARM_RMIN) / IMP_ARM_RSOFT));   /* >= RMIN, ~rl when well out */
        if (rl > 1e-4f && soft > rl) target = impadd(S, impmul(r, soft / rl));
    }
    /* the elbow's way: the game's own (live) at the ends */
    ImpV hs = impnorm(impsub(H0, S), impv(1, 0, 0));
    ImpV pole0 = impnorm(impsub(impsub(E0, S), impmul(hs, impdot(impsub(E0, S), hs))), impv(-1, 0, 0));
    ImpV pole = pole0;
    {
        int i = 0; while (i < IMP_ARM_POLES - 2 && t > pl->pole[i + 1]) i++;
        const ImpArmPole *pa = &k->pole[i], *pz = &k->pole[i + 1];
        ImpV va = pa->live == 1 ? pole0 : impnorm(ImpM4Dir(pa->live == 2 ? &F84 : &M29, impv(pa->p[0], pa->p[1], pa->p[2])), pole0);
        ImpV vz = pz->live == 1 ? pole0 : impnorm(ImpM4Dir(pz->live == 2 ? &F84 : &M29, impv(pz->p[0], pz->p[1], pz->p[2])), pole0);
        float h = pl->pole[i + 1] - pl->pole[i];
        pole = impnorm(impmix(va, vz, ImpSmooth(h > 1e-6f ? (t - pl->pole[i]) / h : 1.0f)), pole0);
    }
    /* solve for the wrist so the PALM lands on the target (the hand keeps its local turn: a few passes settle its x) */
    ImpV n0 = impnorm(impcross(impsub(E0, S), impsub(H0, E0)), impnorm(ImpM4Row(&F67, 2), impv(0, 0, 1)));
    ImpV u0 = impnorm(impsub(E0, S), impv(1, 0, 0));
    ImpM4 G67 = F67, G69 = F69, G71 = F71; ImpV xh = xh0, E = E0, Hc = H0; int clamped = 0;
    for (int pass = 0; pass < 3; pass++)
    {
        ImpV Ht = impsub(target, impmul(xh, IMP_ARM_PALM));
        ImpV d = impsub(Ht, S); float dist = implen(d), lo = fabsf(a - b) + 1e-3f, hi = (a + b) * 0.995f, ks = (a + b) * IMP_ARM_SOFT_K;
        clamped = dist > ks || dist < lo;
        if (dist > ks) dist = ks + (hi - ks) * (1.0f - expf(-(dist - ks) / (hi - ks)));   /* soft reach: eases toward hi, never snaps */
        dist = dist < lo ? lo : dist;
        ImpV u = impnorm(d, u0);
        float ca = (a * a + dist * dist - b * b) / (2.0f * a * dist); ca = ca > 1.0f ? 1.0f : ca < -1.0f ? -1.0f : ca;
        float sa = sqrtf(1.0f - ca * ca);
        ImpV v = impsub(pole, impmul(u, impdot(pole, u)));
        v = impnorm(v, impnorm(impsub(pole0, impmul(u, impdot(pole0, u))), impnorm(impcross(u, impv(0, 0, 1)), impv(1, 0, 0))));
        E = impadd(S, impadd(impmul(u, a * ca), impmul(v, a * sa)));
        Hc = impadd(S, impmul(u, dist));
        /* the hinge: cross(E-S, Hc-E) works out to -a*sin*dist*cross(u, v), so the axis is cross(v, u) for any bend, a straight
         * arm too (run 2: a nearly straight arm out of reach flipped 22 deg a frame on the bend's own normal) */
        ImpV u1 = impnorm(impsub(E, S), u0), n1 = impnorm(impcross(v, u), n0);
        /* keep the hinge's sense: the game's bend normal and ours on the same side */
        ImpM4 R1 = ImpM4TurnAbout(u0, n0, u1, n1, S);
        G67 = ImpM4Mul(&F67, &R1);
        G69 = ImpM4Mul(&M69, &G67);
        ImpM4 G71a = ImpM4Mul(&M71, &G69);   /* the forearm swung with the upper arm; now the elbow hinge turns it onto the wrist's spot */
        ImpM4 R2 = ImpM4Arc(impsub(ImpM4Pos(&G71a), E), impsub(Hc, E), E, n1);
        G69 = ImpM4Mul(&G69, &R2);
        G71 = ImpM4Mul(&M71, &G69);
        xh = impnorm(ImpM4Row(&G71, 0), xh0);
    }
    ImpV palm = impadd(ImpM4Pos(&G71), impmul(xh, IMP_ARM_PALM));
    /* back to locals; the gun's node counter-turned so its frame stays the game's */
    ImpM4 iF65 = ImpM4Inv(&M65), iG67 = ImpM4Inv(&G67), iG71 = ImpM4Inv(&G71);
    ImpM4 N67 = ImpM4Mul(&G67, &iF65), N69 = ImpM4Mul(&G69, &iG67), N84 = ImpM4Mul(&F84, &iG71);
    float s67[16], s69[16], s84[16];
    ImpM4ToLocal(&N67, L67, s67); ImpM4ToLocal(&N69, L69, s69); ImpM4ToLocal(&N84, L84, s84);
    float w = ImpSmooth(t / IMP_ARM_FADE_S) * ImpSmooth((ImpArmLength(pl) - t) / IMP_ARM_FADE_S);
    ImpBlendLocal(L67, s67, w, o67); ImpBlendLocal(L69, s69, w, o69); ImpBlendLocal(L84, s84, w, o84);
    if (w < 1.0f)
    {
        /* blended bones: the gun's node is made exact again against the blended arm */
        ImpM4 B67 = ImpM4Local(o67), B69 = ImpM4Local(o69);
        ImpM4 BF67 = ImpM4Mul(&B67, &M65), BF69 = ImpM4Mul(&B69, &BF67), BF71 = ImpM4Mul(&M71, &BF69), iB71 = ImpM4Inv(&BF71);
        ImpM4 B84 = ImpM4Mul(&F84, &iB71); ImpM4ToLocal(&B84, L84, o84);
    }
    if (dg)
    {
        dg->palm = palm; dg->elbow = E; dg->wrist = ImpM4Pos(&G71); dg->target = target; dg->clamped = clamped;
        dg->palmErr = implen(impsub(palm, target));
        ImpV ua = impnorm(impsub(E, S), u0), fa = impnorm(impsub(ImpM4Pos(&G71), E), u0);
        float c = impdot(ua, fa); c = c > 1.0f ? 1.0f : c < -1.0f ? -1.0f : c;
        dg->elbowDeg = acosf(c) * 57.29578f;
    }
    return 1;
}
