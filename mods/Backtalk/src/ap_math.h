/* Attach Proof: pose maths, no game access (the offline test checks these).
 *
 * The engine's conventions (HellForge terminal_camera.c, build 25480438): row vectors. A world pose is a row-major 4x4
 * with the rows right, forward, up, position (16 floats, 4 a row). A local pose is 16 floats: rotation rows right,
 * forward, up (9), position (3), scale (3), one more float. A node's world = its local times its parent's world. */
#ifndef AP_MATH_H
#define AP_MATH_H
#include <math.h>
#include <string.h>

typedef struct { float r[3][3]; float t[3]; } ApXf;   /* affine, row vectors: p' = p * r + t */

static inline void ApFromWorld(const float w[16], ApXf* o)
{
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o->r[i][j] = w[4 * i + j];
    for (int j = 0; j < 3; j++) o->t[j] = w[12 + j];
}
static inline void ApFromLocal(const float l[16], ApXf* o)
{
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) o->r[i][j] = l[3 * i + j] * l[12 + i];
    for (int j = 0; j < 3; j++) o->t[j] = l[9 + j];
}
/* a then b (a * b) */
static inline void ApMul(const ApXf* a, const ApXf* b, ApXf* o)
{
    ApXf c;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) c.r[i][j] = a->r[i][0] * b->r[0][j] + a->r[i][1] * b->r[1][j] + a->r[i][2] * b->r[2][j];
    for (int j = 0; j < 3; j++) c.t[j] = a->t[0] * b->r[0][j] + a->t[1] * b->r[1][j] + a->t[2] * b->r[2][j] + b->t[j];
    *o = c;
}
/* 0 when it has no inverse */
static inline int ApInv(const ApXf* a, ApXf* o)
{
    const float (*m)[3] = a->r;
    float c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1], c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2], c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
    float det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02;
    if (!isfinite(det) || fabsf(det) < 1e-8f) return 0;
    float d = 1.0f / det;
    ApXf v;
    v.r[0][0] = c00 * d; v.r[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * d; v.r[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * d;
    v.r[1][0] = c01 * d; v.r[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * d; v.r[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * d;
    v.r[2][0] = c02 * d; v.r[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * d; v.r[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * d;
    for (int j = 0; j < 3; j++) v.t[j] = -(a->t[0] * v.r[0][j] + a->t[1] * v.r[1][j] + a->t[2] * v.r[2][j]);
    *o = v;
    return 1;
}
/* A world pose's rotation rows are unit length and square to each other (within tol): 1 yes. */
static inline int ApSquare(const float w[16], float tol)
{
    for (int i = 0; i < 3; i++)
    {
        const float* a = w + 4 * i;
        float len = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        if (!isfinite(len) || fabsf(len - 1.0f) > tol) return 0;
        for (int k = i + 1; k < 3; k++) { const float* b = w + 4 * k; if (fabsf(a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) > tol) return 0; }
    }
    return isfinite(w[12]) && isfinite(w[13]) && isfinite(w[14]);
}
static inline float ApDist(const float* a, const float* b)
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}
/* The local pose that puts a node at the world pose `want`, given the node's local and world poses now (its parent's
 * world = inverse(local) * world). The scale rows come out of the result; floats 15.. are kept from `local`.
 * 0 when a matrix has no inverse or the result is not finite. */
static inline int ApLocalFor(const float local[16], const float world[16], const ApXf* want, float out[16])
{
    ApXf l, w, li, parent, pi, nl;
    ApFromLocal(local, &l); ApFromWorld(world, &w);
    if (!ApInv(&l, &li)) return 0;
    ApMul(&li, &w, &parent);
    if (!ApInv(&parent, &pi)) return 0;
    ApMul(want, &pi, &nl);
    memcpy(out, local, 16 * sizeof(float));
    for (int i = 0; i < 3; i++)
    {
        float s = sqrtf(nl.r[i][0] * nl.r[i][0] + nl.r[i][1] * nl.r[i][1] + nl.r[i][2] * nl.r[i][2]);
        if (!isfinite(s) || s < 1e-6f) return 0;
        for (int j = 0; j < 3; j++) out[3 * i + j] = nl.r[i][j] / s;
        out[12 + i] = s;
    }
    for (int j = 0; j < 3; j++) { out[9 + j] = nl.t[j]; if (!isfinite(out[9 + j])) return 0; }
    return 1;
}
/* The local pose that puts a node at `want` under a parent whose world pose is `parent`. Floats 15.. are kept from
 * `keep`; scale comes out of the result. 0 when the parent has no inverse or the result is not finite. */
static inline int ApLocalUnder(const ApXf* parent, const ApXf* want, const float keep[16], float out[16])
{
    ApXf pi, nl;
    if (!ApInv(parent, &pi)) return 0;
    ApMul(want, &pi, &nl);
    memcpy(out, keep, 16 * sizeof(float));
    for (int i = 0; i < 3; i++)
    {
        float s = sqrtf(nl.r[i][0] * nl.r[i][0] + nl.r[i][1] * nl.r[i][1] + nl.r[i][2] * nl.r[i][2]);
        if (!isfinite(s) || s < 1e-6f) return 0;
        for (int j = 0; j < 3; j++) out[3 * i + j] = nl.r[i][j] / s;
        out[12 + i] = s;
    }
    for (int j = 0; j < 3; j++) { out[9 + j] = nl.t[j]; if (!isfinite(out[9 + j])) return 0; }
    return 1;
}
#endif
