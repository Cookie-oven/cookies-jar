/* PLAS-60 Throughline: the battery-swap reload's arm motion (round 14, user approved 2026-12-15) on top of the game's own Epoch
 * reload. The game keeps playing its stock reload clip (BCC72D87D37014D6); this file replaces the locals of the bones our
 * version changes (tl_reload_data.h: left arm + clavicle, right arm, left fingers) with the baked clip, faded in over
 * TL_RL_FADE_IN, out over TL_RL_FADE_OUT at the clip's end (it starts and ends on the stock pose anyway), and out over
 * TL_RL_ABORT_S when the reload is cancelled. Pure: no game calls, so tests/reload_test.c (port/plasma-lance-model) runs it.
 * Adapted from the Impaler's imp_reach.h (0.1.32, played): same base / last bookkeeping, same solve hook contract.
 *
 * Every bone is kind 1: the clip's local itself (imp_reach.h's torso kind 0 is not needed: the spine stays the game's).
 * The stance (0 standing, 1 kneeling) is chosen once, at TlRlStart: the two tables differ in how the gun is held.
 *
 * The engine solve can run twice a frame on the same locals (job solve, then the serial one or UpdateUnit), and a bone the
 * game does not animate keeps what we wrote. So each bone keeps a base: the game's own local, taken again only when the
 * local is not what we wrote last (TlRlState). Our output always comes from that base: never applied twice.
 *
 * TlRlBatt / TlRlBattNode: where the fresh battery is (it follows the left hand from TL_RL_PICK, then slides home), in the
 * gun unit's root space, for the mod's tl_batt node. */
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "tl_reload_data.h"

#define TL_RL_FADE_IN 0.12f
#define TL_RL_FADE_OUT 0.15f
#define TL_RL_ABORT_S 0.15f        /* a cancelled reload (sprint, dive, gun away) fades back to the game's pose over this long */

typedef struct
{
    int16_t node[TL_RL_BONES];     /* the bone's node in your Helldiver's skeleton, -1 missing */
    float base[TL_RL_BONES][16];   /* the game's own local (see above) */
    float last[TL_RL_BONES][16];   /* what we wrote */
    uint8_t haveBase[TL_RL_BONES], wrote[TL_RL_BONES];
    int stance;                    /* 0 standing, 1 kneeling: set by TlRlStart */
} TlRlState;

static inline float TlRlSmooth(float x) { x = x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; return x * x * (3.0f - 2.0f * x); }
/* how much of the clip shows at t (seconds since the reload started); stopAge >= 0: seconds since it was cancelled */
static inline float TlRlWeightEnd(float t, float stopAge, float tEnd)
{
    if (!(t >= 0.0f) || t >= tEnd) return 0.0f;
    float w = TlRlSmooth(t / TL_RL_FADE_IN) * TlRlSmooth((tEnd - t) / TL_RL_FADE_OUT);
    if (stopAge >= 0.0f) w *= 1.0f - TlRlSmooth(stopAge / TL_RL_ABORT_S);
    return w;
}
static inline float TlRlWeight(float t, float stopAge) { return TlRlWeightEnd(t, stopAge, TL_RL_T_END); }
/* 0.1.16 two-stage: slot TL_RL_SLOT_B (stage B, the gun is empty) or TL_RL_SLOT_FULL; anything else plays the full reload */
static inline int TlRlStanceOk(int s) { return s == TL_RL_SLOT_B ? TL_RL_SLOT_B : TL_RL_SLOT_FULL; }
static inline float TlRlEnd(int s) { return kRlTEnd[TlRlStanceOk(s)]; }
/* a per-frame table of the slot at t (frames blended) */
static inline float TlRlTab(const float tab[TL_RL_STANCES][TL_RL_FRAMES], int stance, float t)
{
    float f = t * (float)TL_RL_FPS; int s = TlRlStanceOk(stance);
    if (!(f > 0.0f)) f = 0.0f;
    if (f > (float)(TL_RL_FRAMES - 1)) f = (float)(TL_RL_FRAMES - 1);
    int i = (int)f; if (i > TL_RL_FRAMES - 2) i = TL_RL_FRAMES - 2;
    float u = f - (float)i;
    return tab[s][i] * (1.0f - u) + tab[s][i + 1] * u;
}
/* 0.1.16: the full motion's frame the clip shows at t (stage B runs the fetch faster: kRlFull), the gate's opening 0..1, the handle's drop (m) */
static inline float TlRlFullFrame(int stance, float t) { return TlRlTab(kRlFull, stance, t); }
static inline float TlRlGateAt(int stance, float t) { return TlRlTab(kRlGate, stance, t); }
static inline float TlRlHdropAt(int stance, float t) { return TlRlTab(kRlHdrop, stance, t); }
static inline void TlRlQNorm(float q[4])
{
    float n = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    n = n > 1e-20f ? 1.0f / sqrtf(n) : 0.0f;
    for (int k = 0; k < 4; k++) q[k] *= n;
    if (n == 0.0f) q[3] = 1.0f;
}
/* frame pair and blend for t (clamped to the clip) */
static inline int TlRlFrame(float t, float* u)
{
    float f = t * (float)TL_RL_FPS;
    if (!(f > 0.0f)) f = 0.0f;
    if (f > (float)(TL_RL_FRAMES - 1)) f = (float)(TL_RL_FRAMES - 1);
    int i = (int)f; if (i > TL_RL_FRAMES - 2) i = TL_RL_FRAMES - 2;
    *u = f - (float)i;
    return i;
}
static inline void TlRlQMix(const float* a, const float* c, float u, float q[4])
{
    float d = a[0] * c[0] + a[1] * c[1] + a[2] * c[2] + a[3] * c[3], s = d < 0.0f ? -1.0f : 1.0f;
    for (int k = 0; k < 4; k++) q[k] = a[k] * (1.0f - u) + c[k] * s * u;
    TlRlQNorm(q);
}
/* the clip's bone b at t for a stance (frames blended: quaternion nlerp, position lerp) */
static inline void TlRlSample(int stance, int b, float t, float q[4], float p[3])
{
    float u; int i = TlRlFrame(t, &u), s = TlRlStanceOk(stance);
    TlRlQMix(kRlQ[s][i][b], kRlQ[s][i + 1][b], u, q);
    for (int k = 0; k < 3; k++) p[k] = kRlP[s][i][b][k] * (1.0f - u) + kRlP[s][i + 1][b][k] * u;
}
/* engine rotation rows from a quaternion (imp_reach.h's ImpReachRot) */
static inline void TlRlRot(const float q[4], float R[9])
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    R[0] = 1 - 2 * (y * y + z * z); R[1] = 2 * (x * y + z * w);     R[2] = 2 * (x * z - y * w);
    R[3] = 2 * (x * y - z * w);     R[4] = 1 - 2 * (x * x + z * z); R[5] = 2 * (y * z + x * w);
    R[6] = 2 * (x * z + y * w);     R[7] = 2 * (y * z - x * w);     R[8] = 1 - 2 * (x * x + y * y);
}
static inline void TlRlQuatOf(const float L[9], float q[4])   /* imp_reach.h's ImpReachQuatOf (rows must be unit length) */
{
    float m00 = L[0], m01 = L[1], m02 = L[2], m10 = L[3], m11 = L[4], m12 = L[5], m20 = L[6], m21 = L[7], m22 = L[8], tr = m00 + m11 + m22;
    if (tr > 0.0f) { float s = sqrtf(tr + 1.0f) * 2.0f; q[3] = 0.25f * s; q[0] = (m12 - m21) / s; q[1] = (m20 - m02) / s; q[2] = (m01 - m10) / s; }
    else if (m00 > m11 && m00 > m22) { float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f; q[3] = (m12 - m21) / s; q[0] = 0.25f * s; q[1] = (m01 + m10) / s; q[2] = (m20 + m02) / s; }
    else if (m11 > m22) { float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f; q[3] = (m20 - m02) / s; q[0] = (m01 + m10) / s; q[1] = 0.25f * s; q[2] = (m12 + m21) / s; }
    else { float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f; q[3] = (m01 - m10) / s; q[0] = (m20 + m02) / s; q[1] = (m12 + m21) / s; q[2] = 0.25f * s; }
    TlRlQNorm(q);
}
static inline int TlRlFinite(const float* v, int n) { for (int k = 0; k < n; k++) if (!(v[k] == v[k]) || v[k] > 1e6f || v[k] < -1e6f) return 0; return 1; }

/* One bone's new local from its base (the game's): blended from the base to the clip's local by w. Rotation rows from the
 * blended quaternion (the base's rows are taken without their scale: rows 0..2 normalised first), position blended, scale and
 * pad (out[12..15]) always the base's. */
static inline void TlRlBone(int stance, int b, float t, float w, const float base[16], float out[16])
{
    float q[4], p[3], qb[4], Rb[9];
    memcpy(out, base, 64);
    if (w <= 0.0f) return;
    for (int r = 0; r < 3; r++)
    {
        float l = sqrtf(base[r * 3] * base[r * 3] + base[r * 3 + 1] * base[r * 3 + 1] + base[r * 3 + 2] * base[r * 3 + 2]); l = l > 1e-12f ? 1.0f / l : 0.0f;
        for (int c = 0; c < 3; c++) Rb[r * 3 + c] = base[r * 3 + c] * l;
    }
    TlRlSample(stance, b, t, q, p);
    TlRlQuatOf(Rb, qb);
    float qm[4]; TlRlQMix(qb, q, w > 1.0f ? 1.0f : w, qm);
    TlRlRot(qm, out);
    for (int k = 0; k < 3; k++) out[9 + k] = base[9 + k] + (p[k] - base[9 + k]) * (w > 1.0f ? 1.0f : w);
    if (!TlRlFinite(out, 16)) memcpy(out, base, 64);
}
/* A bone's place in kRlName by its name, -1 when the clip has none. 0.1.10: by name only, never a fixed number (0.1.9 put
 * spine1 / spine2 / chest first and the old fixed numbers read spine2 as the left shoulder). */
static inline int TlRlIndex(const char* name)
{
    for (int b = 0; b < TL_RL_BONES; b++) if (strcmp(kRlName[b], name) == 0) return b;
    return -1;
}
/* the arm bones a body must have for our reload to play (else the game's own plays) */
static const char* const kRlNeed[] = {"l_clavicle", "l_shoulder", "l_elbow", "l_hand", "l_hand_twist", "r_shoulder", "r_elbow", "r_hand", "r_hand_twist"};
#define TL_RL_NEED ((int)(sizeof kRlNeed / sizeof kRlNeed[0]))
/* Reload start: bases forgotten, the stance kept for the whole clip (0 standing, 1 kneeling; anything else = standing). */
static inline void TlRlStart(TlRlState* st, int stance)
{
    memset(st->haveBase, 0, sizeof st->haveBase); memset(st->wrote, 0, sizeof st->wrote); st->stance = TlRlStanceOk(stance);
}
/* The solve of your Helldiver: our pose into its locals (count of them), changed bits marked as the engine's SetPose does
 * (imp_reach.h). w = TlRlWeight(t, ...). w 0 (the end, a stop): each bone still holding our write goes back to its base, once.
 * Bones the stance does not use (kRlUse 0) are never touched. Returns the bones written. */
static inline int TlRlApply(TlRlState* st, float* locals, uint32_t count, uint32_t* bits, float t, float w)
{
    int n = 0, s = TlRlStanceOk(st->stance);
    for (int b = 0; b < TL_RL_BONES; b++)
    {
        int nd = st->node[b];
        if (nd < 0 || (uint32_t)nd >= count || !kRlUse[s][b]) continue;
        float* L = locals + (size_t)nd * 16u;
        int ours = st->wrote[b] && memcmp(L, st->last[b], 64) == 0;
        if (!ours) { if (!TlRlFinite(L, 16)) continue; memcpy(st->base[b], L, 64); st->haveBase[b] = 1; }
        if (!st->haveBase[b]) continue;
        if (w <= 0.0f)
        {
            if (ours) { memcpy(L, st->base[b], 64); n++; if (bits) bits[((uint32_t)nd + 1u) >> 5] |= 1u << (((uint32_t)nd + 1u) & 31u); }
            st->wrote[b] = 0;
            continue;
        }
        float out[16]; TlRlBone(s, b, t, w, st->base[b], out);
        memcpy(L, out, 64); memcpy(st->last[b], out, 64); st->wrote[b] = 1; n++;
        if (bits) bits[((uint32_t)nd + 1u) >> 5] |= 1u << (((uint32_t)nd + 1u) & 31u);
    }
    if (n && bits) bits[0] |= 1u;
    return n;
}

/* ---- the fresh battery (the same clock as the arms) ----
 * TlRlBatt: q = its turn (x y z w; TlRlRot(q) gives engine rows) about the seated centre kRlBattC, d = how far that centre is
 * from its seated place, both in the gun unit's root space. Returns 1 once it is in the hand (t >= TL_RL_PICK / 30 s), 0 before
 * (q, d then already hold the PICK pose). t past the end = seated (q identity, d 0). */
static inline int TlRlBatt(int stance, float t, float q[4], float d[3])
{
    float u; int i = TlRlFrame(t, &u), s = TlRlStanceOk(stance);
    const float *a = kRlBatt[s][i], *c = kRlBatt[s][i + 1];
    TlRlQMix(a, c, u, q);
    for (int k = 0; k < 3; k++) d[k] = a[4 + k] * (1.0f - u) + c[4 + k] * u;
    float f = (t > 0.0f ? t : 0.0f) * (float)TL_RL_FPS + 1e-3f; int fi = (int)f; if (fi > TL_RL_FRAMES - 1) fi = TL_RL_FRAMES - 1;
    (void)u; return kRlBatt[s][fi][7] > 0.5f;      /* 0.1.16: the table's own visible flag (stage B fetches earlier than TL_RL_PICK) */
}
/* the same as a node local for a node with no rest turn whose rest translation is pivot (tl_batt: pivot = kRlBattC; parent the
 * gun's boss node = the unit root): out[0..8] engine rotation rows, out[9..11] its translation. Returns TlRlBatt's visible. */
static inline int TlRlBattNode(int stance, float t, const float pivot[3], float out[12])
{
    float q[4], d[3]; int v = TlRlBatt(stance, t, q, d);
    TlRlRot(q, out);
    for (int k = 0; k < 3; k++)
    {
        float r = pivot[0] - kRlBattC[0], g = pivot[1] - kRlBattC[1], h = pivot[2] - kRlBattC[2];   /* (pivot - c) turned: row vector times rows */
        out[9 + k] = r * out[k] + g * out[3 + k] + h * out[6 + k] + kRlBattC[k] + d[k];
    }
    return v;
}
