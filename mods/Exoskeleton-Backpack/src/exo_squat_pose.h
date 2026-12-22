/* exo_squat_pose.h (0.0.53): the jump's squat drawn on your Helldiver's bones. Pure maths, no game access (the offline
 * test, _tools/exo-k-test, checks it on a made-up leg).
 *
 * The user (11-24): "work on the jumping animation please", the Helldiver should really squat, then jump; picked in the
 * Blender mock-up (_tools/dual-wield-test/anim/exojump.py, "A: 48 cm"): hips 48 cm under a straight-legged stand, the back
 * leaning 32 deg, the feet where they are. Each frame of a squat, from the game's own pose of nine bones:
 *   boss   (parent of hips and spine1) lowered by d, straight down in the world;
 *   spine1 leaned forward about its own head (the arms, the gun and the head come with it);
 *   each leg: thigh, knee and foot solved again (two bones, the knee bent the way the game bends it, else forward): the
 *   ankle stays where the game puts it, the foot keeps the game's turn.
 * d = depth x how far the thighs are over (thigh + shin) x 0.985 - dip above the ankles: the game's own crouch counts.
 * The game's pose comes from the game's LOCAL poses (a bone the game did not write again since our write is given as the
 * one we replaced), chained from boss's parent: nothing piles up from frame to frame. */
#ifndef EXO_SQUAT_POSE_H
#define EXO_SQUAT_POSE_H
#include "ap_math.h"

enum { SP_BOSS, SP_HIPS, SP_SPINE1, SP_LTHIGH, SP_LKNEE, SP_LFOOT, SP_RTHIGH, SP_RKNEE, SP_RFOOT, SP_N };
static const int kSpParent[SP_N] = {-1, SP_BOSS, SP_BOSS, SP_HIPS, SP_LTHIGH, SP_LKNEE, SP_HIPS, SP_RTHIGH, SP_RKNEE};
static const uint32_t kSpName[SP_N] = {0x9b115563u, 0x668f6a68u, 0x58d886fbu, 0x8e1c9de6u, 0x8fd2dfecu, 0x8eb19d6au, 0x748f4281u, 0x3ac8154au, 0x46ddad11u};
static const char* const kSpLabel[SP_N] = {"boss", "hips", "spine1", "l_thigh", "l_knee", "l_foot", "r_thigh", "r_knee", "r_foot"};
/* the bones written (hips is not: it rides on boss) */
#define SP_WRITE ((1u << SP_BOSS) | (1u << SP_SPINE1) | (1u << SP_LTHIGH) | (1u << SP_LKNEE) | (1u << SP_LFOOT) | (1u << SP_RTHIGH) | (1u << SP_RKNEE) | (1u << SP_RFOOT))
#define SP_STRAIGHT 0.985f            /* a "straight" leg: this share of thigh + shin */

typedef struct { float d, lean, h, len[2][2], footErr, flip; } SpOut;   /* for the log: the drop, lean (rad), thighs over ankles, leg lengths */

static float SpDot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static float SpLen(const float a[3]) { return sqrtf(SpDot(a, a)); }
static void SpCross(const float a[3], const float b[3], float o[3])
{
    float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    o[0] = x; o[1] = y; o[2] = z;
}
static int SpUnit(float a[3]) { float l = SpLen(a); if (!(l > 1e-6f)) return 0; a[0] /= l; a[1] /= l; a[2] /= l; return 1; }
/* v turned by `angle` about the unit axis k (Rodrigues) */
static void SpTurnVec(const float k[3], float c, float s, const float v[3], float o[3])
{
    float kv[3], d = SpDot(k, v);
    SpCross(k, v, kv);
    for (int j = 0; j < 3; j++) o[j] = v[j] * c + kv[j] * s + k[j] * d * (1.0f - c);
}
/* a world pose turned about the unit axis k through the point `pivot` */
static void SpTurnXf(ApXf* x, const float k[3], float angle, const float pivot[3])
{
    float c = cosf(angle), s = sinf(angle), rel[3];
    for (int i = 0; i < 3; i++) SpTurnVec(k, c, s, x->r[i], x->r[i]);
    for (int j = 0; j < 3; j++) rel[j] = x->t[j] - pivot[j];
    SpTurnVec(k, c, s, rel, rel);
    for (int j = 0; j < 3; j++) x->t[j] = pivot[j] + rel[j];
}
/* the turn taking direction u onto direction v: axis and angle (0 when they already agree or one is zero) */
static float SpTurnOnto(const float u[3], const float v[3], float k[3])
{
    float a[3] = {u[0], u[1], u[2]}, b[3] = {v[0], v[1], v[2]};
    if (!SpUnit(a) || !SpUnit(b)) return 0.0f;
    SpCross(a, b, k);
    float s = SpLen(k), c = SpDot(a, b);
    if (s < 1e-6f) return 0.0f;   /* the same way (or exactly opposite: never, for a knee) */
    k[0] /= s; k[1] /= s; k[2] /= s;
    return atan2f(s, c);
}
/* Two bones from H (lengths a then b) reaching for A, the knee bent toward `pole` (only its part across H->A counts).
 * K: the knee; *reach: the ankle actually reached (A, or on the line to it when out of reach). 0: no answer. */
static int SpKnee(const float H[3], const float A[3], const float pole[3], float a, float b, float K[3], float reach[3])
{
    float D[3] = {A[0] - H[0], A[1] - H[1], A[2] - H[2]}, dist = SpLen(D);
    if (!(dist > 1e-4f) || !(a > 1e-3f) || !(b > 1e-3f)) return 0;
    for (int j = 0; j < 3; j++) D[j] /= dist;
    float lo = fabsf(a - b) + 1e-3f, hi = (a + b) * 0.999f;
    dist = dist < lo ? lo : dist > hi ? hi : dist;
    for (int j = 0; j < 3; j++) reach[j] = H[j] + D[j] * dist;
    float ca = (a * a + dist * dist - b * b) / (2.0f * a * dist);
    ca = ca < -1.0f ? -1.0f : ca > 1.0f ? 1.0f : ca;
    float sa = sqrtf(1.0f - ca * ca), along = SpDot(pole, D), perp[3];
    for (int j = 0; j < 3; j++) perp[j] = pole[j] - D[j] * along;
    if (!SpUnit(perp)) return 0;
    for (int j = 0; j < 3; j++) K[j] = H[j] + D[j] * (a * ca) + perp[j] * (a * sa);
    return 1;
}

/* The squat this frame. game: the nine bones' game local poses; parent: boss's parent's world pose; fwd: the unit's
 * forward (any length; the knees decide its sign when they are bent enough to say); dip m, lean rad, depth 0..1.
 * out: local poses for the bones in SP_WRITE (others untouched). 1 done; 0 not (a pose with no inverse, a leg that
 * does not solve): nothing to write. */
static int SpSolve(const float game[SP_N][16], const ApXf* parent, const float fwd[3], float dip, float lean, float depth, float out[SP_N][16], SpOut* o)
{
    ApXf G[SP_N], W[SP_N];
    memset(o, 0, sizeof *o);
    for (int n = 0; n < SP_N; n++)
    {
        ApXf l;
        ApFromLocal(game[n], &l);
        ApMul(&l, kSpParent[n] < 0 ? parent : &G[kSpParent[n]], &G[n]);
    }
    static const int th[2] = {SP_LTHIGH, SP_RTHIGH}, kn[2] = {SP_LKNEE, SP_RKNEE}, ft[2] = {SP_LFOOT, SP_RFOOT};
    float len = 0.0f, h = 0.0f, bend[3] = {0, 0, 0};
    for (int s = 0; s < 2; s++)
    {
        float u[3], v[3], m[3];
        for (int j = 0; j < 3; j++) { u[j] = G[kn[s]].t[j] - G[th[s]].t[j]; v[j] = G[ft[s]].t[j] - G[kn[s]].t[j]; }
        o->len[s][0] = SpLen(u); o->len[s][1] = SpLen(v);
        len += 0.5f * (o->len[s][0] + o->len[s][1]);
        h += 0.5f * (G[th[s]].t[2] - G[ft[s]].t[2]);
        for (int j = 0; j < 3; j++) m[j] = G[kn[s]].t[j] - 0.5f * (G[th[s]].t[j] + G[ft[s]].t[j]);   /* the knee off the hip-ankle line */
        bend[0] += m[0]; bend[1] += m[1];
    }
    float F[3] = {fwd[0], fwd[1], 0.0f};
    if (!SpUnit(F)) return 0;
    if (SpLen(bend) > 0.06f && SpDot(bend, F) < 0.0f) { F[0] = -F[0]; F[1] = -F[1]; o->flip = 1; }   /* knees bent the other way: that is forward */
    float d = h - (len * SP_STRAIGHT - dip);
    d = depth * (d < 0.0f ? 0.0f : d > dip ? dip : d);
    o->d = d; o->h = h; o->lean = lean * depth;

    for (int n = 0; n < SP_N; n++) W[n] = G[n];
    W[SP_BOSS].t[2] -= d; W[SP_HIPS].t[2] -= d; W[SP_SPINE1].t[2] -= d;
    {
        float up[3] = {0, 0, 1}, k[3];
        SpCross(up, F, k);   /* (Z x F) x Z = F: the turn takes up toward forward */
        if (SpUnit(k) && o->lean != 0.0f) SpTurnXf(&W[SP_SPINE1], k, o->lean, W[SP_SPINE1].t);
    }
    for (int s = 0; s < 2; s++)
    {
        float H[3], A[3], pole[3], K[3], reach[3], k1[3], k2[3], u[3], v[3];
        for (int j = 0; j < 3; j++)
        {
            H[j] = G[th[s]].t[j] - (j == 2 ? d : 0.0f);
            A[j] = G[ft[s]].t[j];
            pole[j] = G[kn[s]].t[j] - G[th[s]].t[j] + 0.05f * F[j];   /* the game's bend, a little forward so a straight leg has one */
        }
        if (!SpKnee(H, A, pole, o->len[s][0], o->len[s][1], K, reach)) return 0;
        for (int j = 0; j < 3; j++) { u[j] = G[kn[s]].t[j] - G[th[s]].t[j]; v[j] = K[j] - H[j]; }
        float a1 = SpTurnOnto(u, v, k1);
        ApXf thigh = G[th[s]], knee = G[kn[s]];
        if (a1 != 0.0f) { SpTurnXf(&thigh, k1, a1, G[th[s]].t); SpTurnXf(&knee, k1, a1, G[th[s]].t); }
        for (int j = 0; j < 3; j++) { thigh.t[j] = H[j]; knee.t[j] = K[j]; }
        for (int j = 0; j < 3; j++) { float w = G[ft[s]].t[j] - G[kn[s]].t[j]; u[j] = w; v[j] = reach[j] - K[j]; }
        if (a1 != 0.0f) { float c = cosf(a1), sn = sinf(a1); SpTurnVec(k1, c, sn, u, u); }
        float a2 = SpTurnOnto(u, v, k2);
        if (a2 != 0.0f) SpTurnXf(&knee, k2, a2, knee.t);
        W[th[s]] = thigh; W[kn[s]] = knee;
        for (int j = 0; j < 3; j++) W[ft[s]].t[j] = reach[j];
        float e = ApDist(reach, A);
        if (e > o->footErr) o->footErr = e;
    }
    for (int n = 0; n < SP_N; n++)
    {
        if (!(SP_WRITE & (1u << n))) continue;
        if (!ApLocalUnder(kSpParent[n] < 0 ? parent : &W[kSpParent[n]], &W[n], game[n], out[n])) return 0;
    }
    return 1;
}
#endif
