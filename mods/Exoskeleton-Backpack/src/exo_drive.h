/* EXO-K driver core (plan Task 8; v31 port 2026-11-22): pure maths + the deploy state machine, no game calls. Shared
 * unchanged by Attach Proof (test) and Exo-K (Task 10). Needs <stdint.h>, "ap_math.h" and "exo_pieces.h" before it.
 *
 * Conventions (ap_math.h): row vectors, a point p goes to p x M; world poses are 16 floats, rows right, forward, up,
 * position. Mirrors port/exo-model/fold_math.py exactly (the Python the approved fold renders used, v4 + the v31f fold);
 * the offline test _tools/attach-proof-test/test_drive.c checks both against the same golden vectors.
 *
 * Deploy timing (fold_math.py v4, approved with the v6 video): each group g (0 head + the soft spine / hip pieces,
 * 1 shoulders, 2 thighs, 3 elbows = forearms, 4 knees = shins) has a raw blend b[g] that moves toward its target (1 worn,
 * 0 not) once its delay since the last change of direction has passed:
 *   unfold (equip): delays 0, 0.10, 0.20, 0.45, 0.55 s at 2.0 per s: the frames swing onto the limbs, then the forearms
 *                   and shins open like knife blades; all done at 1.05 s;
 *   fold (drop):    delays 0.30, 0.25, 0.20, 0.05, 0 s at 4.0 per s: shins and forearms shut first, head and spine
 *                   last; all done at 0.55 s (the dropped pack lands at about 0.6 s).
 * A piece's blend = smoothstep(b[g]). A reversal mid-way continues from the current b[g], so nothing snaps.
 * Pieces: a root piece blends between its stowed and its deployed world about its hinge; a knife child (parent >= 0, a
 * forearm / shin) blends its pose RELATIVE to its parent (stowed x inverse(parent stowed) -> deployed x inverse(parent
 * deployed)) about its own hinge, then rides the parent's current pose. Soft pieces fold too (they tuck under the pack).
 * Every blend keeps the piece's own turning direction past a 90 deg turn (ExoLongWay), so a live pose that pushes a fold
 * past 180 deg (a straight knee) does not flip the piece to the other side. */
#ifndef EXO_DRIVE_H
#define EXO_DRIVE_H
#include <math.h>
#include <string.h>

#define EXO_STOWED 0
#define EXO_UNFOLD 1
#define EXO_DEPLOYED 2
#define EXO_FOLD 3
#define EXO_GROUPS 5
#define EXO_UNFOLD_SPEED 2.0f
#define EXO_FOLD_SPEED 4.0f
#define EXO_BONE_TOL 1e-3f            /* a bone's rotation rows must be unit and square to each other within this */

typedef struct { int state; float t; float b[EXO_GROUPS]; } ExoDeploy;   /* all zero = stowed */

/* group g's delay after the equip (worn 1) or the drop (worn 0), s */
static inline float ExoDelay(int worn, int g)
{
    static const float unfold[EXO_GROUPS] = {0.00f, 0.10f, 0.20f, 0.45f, 0.55f};
    static const float fold[EXO_GROUPS] = {0.30f, 0.25f, 0.20f, 0.05f, 0.00f};
    if (g < 0 || g >= EXO_GROUPS) return 0.0f;
    return worn ? unfold[g] : fold[g];
}

/* ---- quaternions (w, x, y, z), the same formulas as fold_math.py ---- */
static inline void ExoQuatOf(const float r[3][3], float q[4])               /* r = row-vector rotation; m = its column form */
{
    float m[3][3];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m[i][j] = r[j][i];
    float t = m[0][0] + m[1][1] + m[2][2], s;
    if (t > 0) { s = sqrtf(t + 1.0f) * 2; q[0] = 0.25f * s; q[1] = (m[2][1] - m[1][2]) / s; q[2] = (m[0][2] - m[2][0]) / s; q[3] = (m[1][0] - m[0][1]) / s; }
    else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) { s = sqrtf(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2; q[0] = (m[2][1] - m[1][2]) / s; q[1] = 0.25f * s; q[2] = (m[0][1] + m[1][0]) / s; q[3] = (m[0][2] + m[2][0]) / s; }
    else if (m[1][1] > m[2][2]) { s = sqrtf(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2; q[0] = (m[0][2] - m[2][0]) / s; q[1] = (m[0][1] + m[1][0]) / s; q[2] = 0.25f * s; q[3] = (m[1][2] + m[2][1]) / s; }
    else { s = sqrtf(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2; q[0] = (m[1][0] - m[0][1]) / s; q[1] = (m[0][2] + m[2][0]) / s; q[2] = (m[1][2] + m[2][1]) / s; q[3] = 0.25f * s; }
    float n = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (int k = 0; k < 4; k++) q[k] /= n;
}
static inline void ExoMatOf(const float qin[4], float r[3][3])              /* unit quaternion -> row-vector rotation */
{
    float n = sqrtf(qin[0] * qin[0] + qin[1] * qin[1] + qin[2] * qin[2] + qin[3] * qin[3]);
    float w = qin[0] / n, x = qin[1] / n, y = qin[2] / n, z = qin[3] / n;
    float m[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
                     {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
                     {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r[i][j] = m[j][i];
}
/* slerp the shortest way round, or (longway 1) the other way round (fold_math.slerp) */
static inline void ExoSlerpWay(const float q0[4], const float q1in[4], float s, int longway, float q[4])
{
    float q1[4], d = q0[0] * q1in[0] + q0[1] * q1in[1] + q0[2] * q1in[2] + q0[3] * q1in[3];
    float sg = (d < 0) ? -1.0f : 1.0f;                                                   /* the shortest way round */
    if (longway) sg = -sg;
    for (int k = 0; k < 4; k++) q1[k] = sg * q1in[k];
    d *= sg;
    if (d < -0.9995f) { for (int k = 0; k < 4; k++) q1[k] = -q1[k]; d = -d; }           /* (a full turn: back to the short way) */
    if (d > 0.9995f)
    {
        float n = 0;
        for (int k = 0; k < 4; k++) { q[k] = q0[k] + (q1[k] - q0[k]) * s; n += q[k] * q[k]; }
        n = sqrtf(n); for (int k = 0; k < 4; k++) q[k] /= n;
        return;
    }
    float th = acosf(d), a = sinf((1 - s) * th) / sinf(th), b = sinf(s * th) / sinf(th);
    for (int k = 0; k < 4; k++) q[k] = a * q0[k] + b * q1[k];
}
static inline void ExoSlerp(const float q0[4], const float q1[4], float s, float q[4]) { ExoSlerpWay(q0, q1, s, 0, q); }

/* ---- the turning direction lock (v31 port; fold_math.long_way) ----
 * The shortest-way slerp flips sides when the live pose pushes a piece's stowed -> deployed turn past 180 deg (the shin is
 * folded 170 deg against the thigh at the bind pose, so a straight leg mid-fold snapped it 75 cm through the leg). Each
 * piece keeps `turn` = the turning axis of its fold at the bind pose, in its own frame (M = deployed.r x stowed.r^T); past a
 * 90 deg turn the blend keeps turning that way round. 1 = take the long way. */
#define EXO_LOCK_COS 0.70710678f      /* quaternion w of a 90 deg turn: the lock decides only past it */
static inline int ExoLongWay(const float turn[3], const ApXf* stowed, const ApXf* deployed)
{
    if (!(turn[0] * turn[0] + turn[1] * turn[1] + turn[2] * turn[2] > 1e-12f)) return 0;
    float m[3][3], q[4];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++)
        m[i][j] = deployed->r[i][0] * stowed->r[j][0] + deployed->r[i][1] * stowed->r[j][1] + deployed->r[i][2] * stowed->r[j][2];
    ExoQuatOf(m, q);
    if (q[0] < 0) for (int k = 0; k < 4; k++) q[k] = -q[k];
    return q[0] < EXO_LOCK_COS && (q[1] * turn[0] + q[2] * turn[1] + q[3] * turn[2]) < 0;
}

/* ---- a piece's deployed world pose from the Helldiver's bones ---- */
static inline int ExoXfFinite(const ApXf* x)
{
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) if (!isfinite(x->r[i][j])) return 0;
    for (int j = 0; j < 3; j++) if (!isfinite(x->t[j])) return 0;
    return 1;
}
/* rows made unit and square to each other (Gram-Schmidt, row 0 kept, row 2 = row 0 x row 1); 0 when degenerate */
static inline int ExoOrtho(float r[3][3])
{
    float n0 = sqrtf(r[0][0] * r[0][0] + r[0][1] * r[0][1] + r[0][2] * r[0][2]);
    if (!isfinite(n0) || n0 < 1e-6f) return 0;
    for (int j = 0; j < 3; j++) r[0][j] /= n0;
    float d = r[1][0] * r[0][0] + r[1][1] * r[0][1] + r[1][2] * r[0][2];
    for (int j = 0; j < 3; j++) r[1][j] -= d * r[0][j];
    float n1 = sqrtf(r[1][0] * r[1][0] + r[1][1] * r[1][1] + r[1][2] * r[1][2]);
    if (!isfinite(n1) || n1 < 1e-6f) return 0;
    for (int j = 0; j < 3; j++) r[1][j] /= n1;
    r[2][0] = r[0][1] * r[1][2] - r[0][2] * r[1][1];
    r[2][1] = r[0][2] * r[1][0] - r[0][0] * r[1][2];
    r[2][2] = r[0][0] * r[1][1] - r[0][1] * r[1][0];
    return 1;
}
/* rigid (soft 0: one bone, weight 1) = that bone's world; soft = anchor x orthonormalized(sum_i w_i (bindInv_i x boneWorld_i)).
 * 0, and `out` untouched, when a weighted bone is missing, not finite, or not a pure rotation (scaled / sheared). */
static inline int ExoPieceWorld(const ExoPiece* p, const float boneWorld[4][16], const int boneOk[4], ApXf* out)
{
    float wsum = 0;
    for (int i = 0; i < 4; i++)
    {
        if (!(p->weight[i] > 0)) continue;
        if (!boneOk[i] || !ApSquare(boneWorld[i], EXO_BONE_TOL)) return 0;
        wsum += p->weight[i];
    }
    if (!(wsum > 1e-6f)) return 0;
    ApXf res;
    if (!p->soft)                         /* rigid limb piece (anchor = its bone's bind): the bone itself. A soft piece on ONE */
        ApFromWorld(boneWorld[0], &res);  /* bone (exo_spine2soft914) still takes the soft path: its anchor is not the bone */
    else
    {
        ApXf m; memset(&m, 0, sizeof m);
        for (int i = 0; i < 4; i++)
        {
            if (!(p->weight[i] > 0)) continue;
            ApXf bi, bw, sk; ApFromWorld(p->bindInv[i], &bi); ApFromWorld(boneWorld[i], &bw); ApMul(&bi, &bw, &sk);
            float w = p->weight[i] / wsum;
            for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) m.r[r][c] += w * sk.r[r][c];
            for (int c = 0; c < 3; c++) m.t[c] += w * sk.t[c];
        }
        if (!ExoOrtho(m.r)) return 0;
        ApXf an; ApFromWorld(p->anchor, &an); ApMul(&an, &m, &res);
    }
    if (!ExoXfFinite(&res)) return 0;
    *out = res;
    return 1;
}

/* ---- the deploy state machine ---- */
static inline float ExoSmooth(float b) { b = b < 0 ? 0 : b > 1 ? 1 : b; return b * b * (3 - 2 * b); }

static inline void ExoDeployStep(ExoDeploy* d, int worn, float dt)
{
    if (!isfinite(dt) || dt < 0) dt = 0;
    for (int g = 0; g < EXO_GROUPS; g++) if (!isfinite(d->b[g])) d->b[g] = worn ? 1.0f : 0.0f;
    if (worn && (d->state == EXO_STOWED || d->state == EXO_FOLD)) { d->state = EXO_UNFOLD; d->t = 0; }
    else if (!worn && (d->state == EXO_DEPLOYED || d->state == EXO_UNFOLD)) { d->state = EXO_FOLD; d->t = 0; }
    if (d->state != EXO_UNFOLD && d->state != EXO_FOLD) return;
    float target = worn ? 1.0f : 0.0f, speed = worn ? EXO_UNFOLD_SPEED : EXO_FOLD_SPEED;
    float t0 = isfinite(d->t) ? d->t : 0, t1 = t0 + dt;
    int done = 1;
    for (int g = 0; g < EXO_GROUPS; g++)
    {
        float delay = ExoDelay(worn, g);
        float run = t1 - (t0 > delay ? t0 : delay);                                   /* time inside this step after the delay */
        if (run > 0)
        {
            float step = speed * run;
            d->b[g] = worn ? fminf(1.0f, d->b[g] + step) : fmaxf(0.0f, d->b[g] - step);
        }
        if (d->b[g] != target) done = 0;
    }
    d->t = t1;
    if (done) d->state = worn ? EXO_DEPLOYED : EXO_STOWED;
}
/* 0 stowed .. 1 deployed; a group outside 0..4 never folds (1) */
static inline float ExoPieceBlend(const ExoDeploy* d, int group)
{
    if (group < 0 || group >= EXO_GROUPS) return 1.0f;
    return ExoSmooth(d->b[group]);
}

/* ---- the pose between stowed and deployed: rotate about the hinge point while the hinge travels straight ----
 * q = slerp(quat(stowed.r), quat(deployed.r), s); h = lerp(hinge x stowed, hinge x deployed, s); out.r = mat(q);
 * out.t = h - hinge x out.r.  The ends are returned exactly. A knife child passes its poses RELATIVE to its parent.
 * The slerp keeps the piece's own turning direction (ExoLongWay with p->turn). */
static inline void ExoBlendPose(const ExoPiece* p, const ApXf* stowedWorld, const ApXf* deployedWorld, float s, ApXf* out)
{
    if (!(s > 0)) { *out = *stowedWorld; return; }
    if (s >= 1) { *out = *deployedWorld; return; }
    float q0[4], q1[4], q[4];
    ExoQuatOf(stowedWorld->r, q0); ExoQuatOf(deployedWorld->r, q1);
    ExoSlerpWay(q0, q1, s, ExoLongWay(p->turn, stowedWorld, deployedWorld), q);
    ApXf o; ExoMatOf(q, o.r);
    const float* h = p->hinge;
    for (int j = 0; j < 3; j++)
    {
        float hs = h[0] * stowedWorld->r[0][j] + h[1] * stowedWorld->r[1][j] + h[2] * stowedWorld->r[2][j] + stowedWorld->t[j];
        float hd = h[0] * deployedWorld->r[0][j] + h[1] * deployedWorld->r[1][j] + h[2] * deployedWorld->r[2][j] + deployedWorld->t[j];
        float ho = h[0] * o.r[0][j] + h[1] * o.r[1][j] + h[2] * o.r[2][j];
        o.t[j] = hs + (hd - hs) * s - ho;
    }
    *out = o;
}

/* ---- aimed pieces (v40, 2026-11-24; fold_math.aim_frame / two_link / aim_pose) ----
 * A piece that spans two bodies (a pack -> arm link, its rams, a lower-spine strut half) follows no bone and has no fold
 * of its own: each frame it is placed from the CURRENT poses A, B of the two things it hangs between (a piece listed
 * before it, or the pack's node 9), so it stays connected while they move and while they fold.
 *   kind 1  origin = pt[0] on A; x toward pt[1] on B; z = up (a direction in A's frame) made square to x; y = z cross x.
 *   kind 2  the upper bar of a two-bar linkage pt[0] (on A) -> elbow -> pt[1] (on B), bar lengths len[0], len[1], the elbow
 *           bending toward up (the pole, in A's frame): origin = pt[0], x toward the elbow, z = the linkage's plane normal.
 *           A target out of reach is clamped (the bars straighten or fold up fully).
 * 0 (out untouched) when it has no direction. */
static inline int ExoUnit3(float v[3])
{
    float n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!isfinite(n) || n <= 1e-7f) return 0;
    v[0] /= n; v[1] /= n; v[2] /= n;
    return 1;
}
static inline int ExoAimFrame(const float o[3], const float t[3], const float up[3], ApXf* out)
{
    float x[3] = {t[0] - o[0], t[1] - o[1], t[2] - o[2]};
    if (!ExoUnit3(x)) return 0;
    float d = up[0] * x[0] + up[1] * x[1] + up[2] * x[2];
    float z[3] = {up[0] - x[0] * d, up[1] - x[1] * d, up[2] - x[2] * d};
    if (!ExoUnit3(z)) return 0;
    for (int j = 0; j < 3; j++) { out->r[0][j] = x[j]; out->r[2][j] = z[j]; out->t[j] = o[j]; }
    out->r[1][0] = z[1] * x[2] - z[2] * x[1];
    out->r[1][1] = z[2] * x[0] - z[0] * x[2];
    out->r[1][2] = z[0] * x[1] - z[1] * x[0];
    return 1;
}
static inline int ExoAimPose(const ExoPiece* p, const ApXf* A, const ApXf* B, ApXf* out)
{
    float o[3], t[3], up[3];
    for (int j = 0; j < 3; j++)
    {
        o[j] = p->pt[0][0] * A->r[0][j] + p->pt[0][1] * A->r[1][j] + p->pt[0][2] * A->r[2][j] + A->t[j];
        t[j] = p->pt[1][0] * B->r[0][j] + p->pt[1][1] * B->r[1][j] + p->pt[1][2] * B->r[2][j] + B->t[j];
        up[j] = p->up[0] * A->r[0][j] + p->up[1] * A->r[1][j] + p->up[2] * A->r[2][j];
    }
    if (p->kind == 1) return ExoAimFrame(o, t, up, out);
    float u[3] = {t[0] - o[0], t[1] - o[1], t[2] - o[2]};
    float D = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
    if (!ExoUnit3(u)) return 0;
    float d = up[0] * u[0] + up[1] * u[1] + up[2] * u[2];
    float v[3] = {up[0] - u[0] * d, up[1] - u[1] * d, up[2] - u[2] * d};
    if (!ExoUnit3(v)) return 0;
    float L1 = p->len[0], L2 = p->len[1], lo = fabsf(L1 - L2) + 1e-4f, hi = L1 + L2 - 1e-4f;
    D = D < lo ? lo : D > hi ? hi : D;
    float a = (L1 * L1 - L2 * L2 + D * D) / (2 * D), hh = L1 * L1 - a * a, h = hh > 0 ? sqrtf(hh) : 0.0f;
    float e[3], n[3] = {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
    for (int j = 0; j < 3; j++) e[j] = o[j] + u[j] * a + v[j] * h;
    return ExoAimFrame(o, e, n, out);
}

/* ---- every piece's world pose this frame (fold_math.knife_pose / stow_frames.pose_at) ----
 * node9 = the pack's node 9 world (stowed world = stowed x node 9). deployed[i] / ok[i] = ExoPieceWorld's result for
 * piece i. ok 0 (its bones are missing): the piece stays folded: a root piece at its stowed pose, a knife child folded
 * against its parent's current pose (also when only the parent's bones are missing). Poses in kPieces order: a parent is
 * always listed before its child; a parent index that breaks that is treated as no parent. */
static inline void ExoPoseAll(const ExoDeploy* d, const ApXf* node9, const ApXf deployed[EXO_PIECES], const int ok[EXO_PIECES],
                              ApXf out[EXO_PIECES])
{
    for (int i = 0; i < EXO_PIECES; i++)
    {
        const ExoPiece* p = &kPieces[i];
        ApXf sl; ApFromLocal(p->stowed, &sl);
        if (p->kind)                          /* aimed: from the current poses of its two references (the pack: node 9) */
        {
            const ApXf* A = (p->ref[0] >= 0 && p->ref[0] < i) ? &out[p->ref[0]] : node9;
            const ApXf* B = (p->ref[1] >= 0 && p->ref[1] < i) ? &out[p->ref[1]] : node9;
            ApXf m;
            if (ExoAimPose(p, A, B, &m) && ExoXfFinite(&m))
            {
                if (p->group >= 0 && p->group < EXO_GROUPS)   /* v50: an aimed piece with a group (the struts) slides from its stowed pose */
                { ApXf sw; ApMul(&sl, node9, &sw); ExoBlendPose(p, &sw, &m, ExoPieceBlend(d, p->group), &out[i]); }
                else out[i] = m;
            }
            else ApMul(&sl, node9, &out[i]);
            continue;
        }
        int par = p->parent;
        if (par < 0 || par >= i)
        {
            ApXf sw; ApMul(&sl, node9, &sw);
            float s = ok[i] ? ExoPieceBlend(d, p->group) : 0.0f;
            ExoBlendPose(p, &sw, ok[i] ? &deployed[i] : &sw, s, &out[i]);
            continue;
        }
        ApXf psl, psi, srel, drel, dpi, rel;                  /* stowed relative pose = stowed x inverse(parent stowed): node 9 cancels */
        ApFromLocal(kPieces[par].stowed, &psl);
        if (!ApInv(&psl, &psi)) { ApXf sw; ApMul(&sl, node9, &sw); out[i] = sw; continue; }
        ApMul(&sl, &psi, &srel);
        float s = (ok[i] && ok[par]) ? ExoPieceBlend(d, p->group) : 0.0f;
        if (s > 0 && ApInv(&deployed[par], &dpi)) ApMul(&deployed[i], &dpi, &drel);
        else { s = 0.0f; drel = srel; }
        ExoBlendPose(p, &srel, &drel, s, &rel);
        ApMul(&rel, &out[par], &out[i]);
    }
}
#endif
