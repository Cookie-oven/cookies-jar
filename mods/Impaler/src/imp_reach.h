/* IMP-45 Impaler 0.1.32: the plug-in reach (v4, user approved 2026-12-05 "Build it in"). Your right hand goes back to the
 * pack, the plug slides out along its cable into the open hand, the gun drops to a hip carry and the hand plugs it into the
 * socket, then takes the grip again. The motion is a baked clip (imp_reach_data.h, from the Blender mock-up on the real
 * rig); this file plays it on the engine's local poses. Pure: no game calls, so tests/reach_test.c runs it on the 0.1.28
 * pose capture before any of it reaches the game.
 *
 * Bones 0..IMP_REACH_TORSO-1 (spine1, spine2, chest, neck, head, r_clavicle): the clip's turn ON TOP of the game's own pose
 * this frame (walk, aim, crouch stay); the arms, fingers and attach_hand_r (the gun): the clip's local itself. Faded in
 * over IMP_REACH_FADE_IN, out over IMP_REACH_FADE_OUT at the clip's end (the clip starts and ends on the grip anyway).
 *
 * The engine solve can run twice a frame on the same locals (job solve, then the serial one or UpdateUnit), and a bone the
 * game does not animate keeps what we wrote. So each bone keeps a base: the game's own local, taken again only when the
 * local is not what we wrote last (ImpReachState). Our output always comes from that base: never applied twice. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "imp_reach_data.h"

#define IMP_REACH_FADE_IN 0.12f
#define IMP_REACH_FADE_OUT 0.15f
#define IMP_REACH_ABORT_S 0.15f        /* a stopped reach (gun stowed, pack off) fades out over this long */

typedef struct
{
    int16_t node[IMP_REACH_BONES];     /* the bone's node in your Helldiver's skeleton, -1 missing */
    float base[IMP_REACH_BONES][16];   /* the game's own local (see above) */
    float last[IMP_REACH_BONES][16];   /* what we wrote */
    uint8_t haveBase[IMP_REACH_BONES], wrote[IMP_REACH_BONES];
} ImpReachState;

static inline float ImpReachSmooth(float x) { x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; return x * x * (3.0f - 2.0f * x); }
/* how much of the clip shows at t (0..1); stopAge >= 0: seconds since the reach was stopped */
static inline float ImpReachWeight(float t, float stopAge)
{
    if (!(t >= 0.0f) || t >= IMP_REACH_T_END) return 0.0f;
    float w = ImpReachSmooth(t / IMP_REACH_FADE_IN) * ImpReachSmooth((IMP_REACH_T_END - t) / IMP_REACH_FADE_OUT);
    if (stopAge >= 0.0f) w *= 1.0f - ImpReachSmooth(stopAge / IMP_REACH_ABORT_S);
    return w;
}
static inline void ImpReachQNorm(float q[4])
{
    float n = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    n = n > 1e-20f ? 1.0f / sqrtf(n) : 0.0f;
    for (int k = 0; k < 4; k++) q[k] *= n;
    if (n == 0.0f) q[3] = 1.0f;
}
/* the clip's bone b at t (frames blended: quaternion nlerp, position lerp) */
static inline void ImpReachSample(int b, float t, float q[4], float p[3])
{
    float f = t * (float)IMP_REACH_FPS;
    if (!(f > 0.0f)) f = 0.0f;
    if (f > (float)(IMP_REACH_FRAMES - 1)) f = (float)(IMP_REACH_FRAMES - 1);
    int i = (int)f; if (i > IMP_REACH_FRAMES - 2) i = IMP_REACH_FRAMES - 2;
    float u = f - (float)i;
    const float *a = kReachQ[i][b], *c = kReachQ[i + 1][b];
    float d = a[0] * c[0] + a[1] * c[1] + a[2] * c[2] + a[3] * c[3], s = d < 0.0f ? -1.0f : 1.0f;
    for (int k = 0; k < 4; k++) q[k] = a[k] * (1.0f - u) + c[k] * s * u;
    ImpReachQNorm(q);
    for (int k = 0; k < 3; k++) p[k] = kReachP[i][b][k] * (1.0f - u) + kReachP[i + 1][b][k] * u;
}
/* engine rotation rows from a quaternion (imp_arm.h's ImpQuatTo, kept here so this file stands alone) */
static inline void ImpReachRot(const float q[4], float R[9])
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    R[0] = 1 - 2 * (y * y + z * z); R[1] = 2 * (x * y + z * w);     R[2] = 2 * (x * z - y * w);
    R[3] = 2 * (x * y - z * w);     R[4] = 1 - 2 * (x * x + z * z); R[5] = 2 * (y * z + x * w);
    R[6] = 2 * (x * z + y * w);     R[7] = 2 * (y * z - x * w);     R[8] = 1 - 2 * (x * x + y * y);
}
static inline void ImpReachQuatOf(const float L[9], float q[4])   /* imp_arm.h's ImpQuatOf (rows must be unit length) */
{
    float m00 = L[0], m01 = L[1], m02 = L[2], m10 = L[3], m11 = L[4], m12 = L[5], m20 = L[6], m21 = L[7], m22 = L[8], tr = m00 + m11 + m22;
    if (tr > 0.0f) { float s = sqrtf(tr + 1.0f) * 2.0f; q[3] = 0.25f * s; q[0] = (m12 - m21) / s; q[1] = (m20 - m02) / s; q[2] = (m01 - m10) / s; }
    else if (m00 > m11 && m00 > m22) { float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f; q[3] = (m12 - m21) / s; q[0] = 0.25f * s; q[1] = (m01 + m10) / s; q[2] = (m20 + m02) / s; }
    else if (m11 > m22) { float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f; q[3] = (m20 - m02) / s; q[0] = (m01 + m10) / s; q[1] = 0.25f * s; q[2] = (m12 + m21) / s; }
    else { float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f; q[3] = (m01 - m10) / s; q[0] = (m20 + m02) / s; q[1] = (m12 + m21) / s; q[2] = 0.25f * s; }
    ImpReachQNorm(q);
}
static inline int ImpReachFinite(const float* v, int n) { for (int k = 0; k < n; k++) if (!(v[k] == v[k]) || v[k] > 1e6f || v[k] < -1e6f) return 0; return 1; }

/* One bone's new local from its base (the game's): kind 0 (torso) turned by the clip's turn faded by w; else blended from the
 * base to the clip's local by w. Position of the base kept for the torso; scale and pad always the base's. */
static inline void ImpReachBone(int b, float t, float w, const float base[16], float out[16])
{
    float q[4], p[3], R[9];
    memcpy(out, base, 64);
    if (w <= 0.0f) return;
    ImpReachSample(b, t, q, p);
    if (b < IMP_REACH_TORSO)
    {
        float id[4] = {0, 0, 0, 1}, s = q[3] < 0.0f ? -1.0f : 1.0f;
        for (int k = 0; k < 4; k++) q[k] = id[k] * (1.0f - w) + q[k] * s * w;
        ImpReachQNorm(q); ImpReachRot(q, R);
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) out[r * 3 + c] = R[r * 3] * base[c] + R[r * 3 + 1] * base[3 + c] + R[r * 3 + 2] * base[6 + c];   /* D * M_base */
    }
    else
    {
        float qb[4]; ImpReachQuatOf(base, qb);
        float d = qb[0] * q[0] + qb[1] * q[1] + qb[2] * q[2] + qb[3] * q[3], s = d < 0.0f ? -1.0f : 1.0f;
        for (int k = 0; k < 4; k++) q[k] = qb[k] * (1.0f - w) + q[k] * s * w;
        ImpReachQNorm(q); ImpReachRot(q, out);
        for (int k = 0; k < 3; k++) out[9 + k] = base[9 + k] + (p[k] - base[9 + k]) * w;
    }
    if (!ImpReachFinite(out, 16)) memcpy(out, base, 64);
}
/* Clip start (a new reach): bases forgotten. */
static inline void ImpReachReset(ImpReachState* st) { memset(st->haveBase, 0, sizeof st->haveBase); memset(st->wrote, 0, sizeof st->wrote); }
/* The solve of your Helldiver: our pose into its locals (count of them), changed bits marked as the engine's SetPose does.
 * w = ImpReachWeight(t, ...). w 0 (the end, a stop): each bone still holding our write goes back to its base, once.
 * Returns the bones written. */
static inline int ImpReachApply(ImpReachState* st, float* locals, uint32_t count, uint32_t* bits, float t, float w)
{
    int n = 0;
    for (int b = 0; b < IMP_REACH_BONES; b++)
    {
        int nd = st->node[b];
        if (nd < 0 || (uint32_t)nd >= count) continue;
        float* L = locals + (size_t)nd * 16u;
        int ours = st->wrote[b] && memcmp(L, st->last[b], 64) == 0;
        if (!ours) { if (!ImpReachFinite(L, 16)) continue; memcpy(st->base[b], L, 64); st->haveBase[b] = 1; }
        if (!st->haveBase[b]) continue;
        if (w <= 0.0f)
        {
            if (ours) { memcpy(L, st->base[b], 64); n++; if (bits) bits[((uint32_t)nd + 1u) >> 5] |= 1u << (((uint32_t)nd + 1u) & 31u); }
            st->wrote[b] = 0;
            continue;
        }
        float out[16]; ImpReachBone(b, t, w, st->base[b], out);
        memcpy(L, out, 64); memcpy(st->last[b], out, 64); st->wrote[b] = 1; n++;
        if (bits) bits[((uint32_t)nd + 1u) >> 5] |= 1u << (((uint32_t)nd + 1u) & 31u);
    }
    if (n && bits) bits[0] |= 1u;
    return n;
}

/* ---- the plug's timeline (the same clock): 0 parked, 1 out of the park into the hand (w 0..1, then held), 2 from the hand
 * into the socket (w 0..1), 3 seated. */
typedef struct { int state; float w; } ImpReachPlugAt;
static inline ImpReachPlugAt ImpReachPlug(float t)
{
    ImpReachPlugAt r = {0, 0.0f};
    if (!(t >= IMP_REACH_T_OUT)) return r;
    if (t < IMP_REACH_T_IN) { r.state = 1; r.w = ImpReachSmooth((t - IMP_REACH_T_OUT) / IMP_REACH_SLIDE); return r; }
    if (t < IMP_REACH_T_IN + IMP_REACH_SLIDE_IN) { r.state = 2; r.w = ImpReachSmooth((t - IMP_REACH_T_IN) / IMP_REACH_SLIDE_IN); return r; }
    r.state = 3; r.w = 1.0f; return r;
}
