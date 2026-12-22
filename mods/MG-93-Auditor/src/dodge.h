/* dodge.h: guided rounds and rockets that bend round trees, rocks and walls (MG-93 Auditor; meant for the Hydra too).
 *
 * The rule (simulated first in port/smart-lmg-model/sim_dodge.py, fly()):
 *   every update a round looks along the line to its target, at most `look` metres and never past the target.
 *   Clear: it steers straight at the target and forgets which side it went round.
 *   Blocked: it tries a fan of directions round that line, small angles first (4, 8, 13, 20, 30, 45, 65 deg),
 *   8 directions round it with the side it used last time first, and steers to the first clear one, 3 deg wider.
 *   Nothing clear: it keeps steering at the target (and will probably hit the obstacle, as without dodging).
 *
 * "Looking" is a callback, so this file is pure and tested offline; in the game it is the game's own raycast
 * (closest hit, static bodies, damage_query: port/smart-rocket-launcher-model/RAYCAST.md, proven in the Hydra).
 * A budget shared by every round in one update caps the casts: a round that finds the budget spent keeps the
 * direction it chose last time. Header only, no globals, C99. */
#ifndef DODGE_H
#define DODGE_H
#include <math.h>
#include <stdint.h>

#define DG_FAN_N 7
#define DG_AZ_N 8
#define DG_EXTRA_DEG 3.0f          /* steer this much wider than the first clear look */
#define DG_NEAR 1.5f               /* closer than this to the target: no looking, straight in */
#define DG_SHORT 1.0f              /* a look stops this far short of the target (its feet, the ground under it) */
#define DG_PI 3.14159265358979f

static const float k_dgFan[DG_FAN_N] = {4.0f, 8.0f, 13.0f, 20.0f, 30.0f, 45.0f, 65.0f};

/* 1: something is in the way within `length` (its distance in *at when not NULL); 0: clear (or not known: then 0) */
typedef int (*DgCastFn)(void* user, const float from[3], const float dir[3], float length, float* at);

typedef struct DgState
{
    int side;                      /* -1: none; else the direction (0..7) it last went round */
    int have;                      /* 1: want[] holds the last chosen direction */
    float want[3];
    int casts;                     /* casts this round has made, in all */
    int dodges;                    /* updates in which it went round something */
    int stuck;                     /* updates in which nothing was clear */
} DgState;

typedef struct DgBudget { int left; int used; int refused; } DgBudget;

static inline void DgInit(DgState* s) { s->side = -1; s->have = 0; s->want[0] = s->want[1] = s->want[2] = 0.0f; s->casts = s->dodges = s->stuck = 0; }
static inline void DgBudgetSet(DgBudget* b, int casts) { b->left = casts; b->used = 0; b->refused = 0; }

static inline float DgDot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static inline int DgUnit(float v[3])
{
    float l = sqrtf(DgDot(v, v));
    if (!(l > 1e-6f) || !isfinite(l)) return 0;
    v[0] /= l; v[1] /= l; v[2] /= l;
    return 1;
}
static inline void DgCross(const float a[3], const float b[3], float o[3])
{
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
static inline int DgCast(DgBudget* b, DgState* s, DgCastFn cast, void* user, const float p[3], const float u[3], float len)
{
    if (b->left <= 0) { b->refused++; return -1; }
    b->left--; b->used++; s->casts++;
    return cast(user, p, u, len, (float*)0) ? 1 : 0;
}

/* Where round `s` at `pos` should steer to reach `aim`. Writes a unit direction to want[].
 * Returns 0 straight at the target (clear, too close, or nothing to look with), 1 round something,
 * 2 blocked and no way round found (straight at it), 3 the budget is spent (the last choice kept, or straight). */
static inline int DgWant(DgState* s, DgBudget* b, DgCastFn cast, void* user, const float pos[3], const float aim[3], float look, float want[3])
{
    float to[3] = {aim[0] - pos[0], aim[1] - pos[1], aim[2] - pos[2]};
    float d = sqrtf(DgDot(to, to));
    want[0] = to[0]; want[1] = to[1]; want[2] = to[2];
    if (!DgUnit(want)) { want[0] = 0; want[1] = 1; want[2] = 0; return 0; }
    if (cast == 0 || !(d > DG_NEAR) || !isfinite(d) || !(look > 0.0f)) { s->side = -1; s->have = 0; return 0; }
    float L = fminf(look, d - DG_SHORT);
    int r = DgCast(b, s, cast, user, pos, want, L);
    if (r < 0)
    {
        if (s->have) { want[0] = s->want[0]; want[1] = s->want[1]; want[2] = s->want[2]; }
        return 3;
    }
    if (r == 0) { s->side = -1; s->have = 1; s->want[0] = want[0]; s->want[1] = want[1]; s->want[2] = want[2]; return 0; }
    /* blocked: a ring of looks round the line. e1 level and across, e2 up; straight up or down: e1 = +X */
    float e1[3], e2[3]; const float z[3] = {0, 0, 1};
    DgCross(want, z, e1);
    if (!DgUnit(e1)) { e1[0] = 1; e1[1] = 0; e1[2] = 0; }
    DgCross(e1, want, e2); DgUnit(e2);
    int order[DG_AZ_N];
    for (int k = 0; k < DG_AZ_N; k++) order[k] = k;
    if (s->side >= 0 && s->side < DG_AZ_N)          /* the side it used last first, then its neighbours outwards */
    {
        int n = 0; order[n++] = s->side;
        for (int k = 1; k <= DG_AZ_N / 2; k++)
        {
            int a = (s->side + k) % DG_AZ_N, c = (s->side - k + DG_AZ_N) % DG_AZ_N;
            order[n++] = a;
            if (c != a) order[n++] = c;
        }
    }
    for (int f = 0; f < DG_FAN_N; f++)
    {
        float fa = k_dgFan[f] * DG_PI / 180.0f, cf = cosf(fa), sf = sinf(fa);
        for (int k = 0; k < DG_AZ_N; k++)
        {
            float az = (float)order[k] * DG_PI / 4.0f, o[3], u[3];
            for (int i = 0; i < 3; i++) { o[i] = e1[i] * cosf(az) + e2[i] * sinf(az); u[i] = want[i] * cf + o[i] * sf; }
            DgUnit(u);
            int c = DgCast(b, s, cast, user, pos, u, L);
            if (c < 0)                         /* spent mid-search: the last choice, else straight */
            {
                if (s->have) { want[0] = s->want[0]; want[1] = s->want[1]; want[2] = s->want[2]; }
                return 3;
            }
            if (c == 0)
            {
                float wa = fa + DG_EXTRA_DEG * DG_PI / 180.0f;
                for (int i = 0; i < 3; i++) want[i] = want[i] * cosf(wa) + o[i] * sinf(wa);
                DgUnit(want);
                s->side = order[k]; s->have = 1; s->dodges++;
                s->want[0] = want[0]; s->want[1] = want[1]; s->want[2] = want[2];
                return 1;
            }
        }
    }
    s->stuck++; s->have = 1; s->want[0] = want[0]; s->want[1] = want[1]; s->want[2] = want[2];
    return 2;
}
#endif
