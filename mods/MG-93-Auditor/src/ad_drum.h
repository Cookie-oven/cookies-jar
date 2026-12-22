/* MG-93 Auditor: the working drum (user 12-15: "i wanna see the drum emptying out as the gun fires", "Try the code route").
 * Pure, tested offline (port\smart-lmg-model\game\test_drum.c). The same screw as the approved clip (anim_M7.py, sketch\A2):
 * 200 rounds on one spiral, 25 a turn, 56 mm a turn. A shot turns the drum 1/25 and moves the spiral 2.24 mm BACK, so the
 * front empties first and the next round always stands at 12 o'clock in the opaque rear cap. The rounds ride 16 group nodes
 * (half a turn each); a group is shrunk to nothing once its last round is inside the rear cap. Drawn by our own nodes posed in
 * the render step (the Backtalk's route, bt_drive.h, proven in play), from the game's own magazine count (MagazineRounds,
 * proven by Dual-Wield).
 * Pose layout (the Backtalk's / unitbones.py): rotation 3x3 stored transposed (p[3*i + j] = R[j][i]), translation 9-11,
 * scale 12-14, p[15] from the rest pose. Our helix and rotor rest axis-aligned with the gun: the drum axis is +Y. */
#pragma once
#include <math.h>
#include <string.h>

#define AD_DRUM_N 200                /* rounds on the spiral */
#define AD_DRUM_TURN 25              /* rounds a turn */
#define AD_DRUM_PITCH (0.056f / 25.0f)
#define AD_DRUM_P0 (-0.0300f)        /* round 0's tail, along the axis from the helix node, at rest */
#define AD_DRUM_GROUPS 16
#define AD_DRUM_LEN 0.049f           /* a round's length */
#define AD_DRUM_EASE 0.12f           /* seconds one shot's turn takes */
#define AD_DRUM_GONE 0.001f          /* a hidden group's size (the Backtalk's dark bars) */

/* the first round of group k (half turns: 0, 13, 25, 38, ... as anim_M7.py's round(12.5 k)) */
static inline int AdDrumGroupFirst(int k) { return (int)floorf(12.5f * (float)k + 0.5f); }

typedef struct AdDrum { float shown, from, to, t; int have; } AdDrum;

/* rounds: the magazine now (-1 unknown: nothing changes). Returns the rounds fired as drawn (fractions mid-turn). */
static inline float AdDrumStep(AdDrum* d, int rounds, float dt)
{
    if (!(dt >= 0.0f) || dt > 0.25f) dt = dt > 0.25f ? 0.25f : 0.0f;
    if (rounds >= 0)
    {
        if (rounds > AD_DRUM_N) rounds = AD_DRUM_N;
        float fired = (float)(AD_DRUM_N - rounds);
        if (!d->have || fired < d->to - 0.5f) { d->have = 1; d->shown = d->from = d->to = fired; d->t = AD_DRUM_EASE; }   /* first look, or a reload: at once */
        else if (fired > d->to + 0.5f) { d->from = d->shown; d->to = fired; d->t = 0.0f; }                                  /* new shots: turn to them */
    }
    if (!d->have) return 0.0f;
    d->t += dt;
    float u = d->t / AD_DRUM_EASE; u = u <= 0 ? 0 : u >= 1 ? 1 : u * u * (3 - 2 * u);
    d->shown = d->from + (d->to - d->from) * u;
    return d->shown;
}
/* the helix (rounds) and the rotor (flutes) for `s` rounds fired; rest[] = the node's rest pose (its translation is kept) */
static inline void AdDrumHelix(float s, const float rest[16], float out[16], int withBack)
{
    float a = 6.28318531f * s / (float)AD_DRUM_TURN, c = cosf(a), sn = sinf(a);
    float R[3][3] = {{c, 0, sn}, {0, 1, 0}, {-sn, 0, c}};
    memcpy(out, rest, 16 * sizeof(float));
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) out[3 * i + j] = R[j][i];
    if (withBack) out[10] = rest[10] - s * AD_DRUM_PITCH;
}
/* 1: group k is drawn with `s` rounds fired: while one of its rounds is not fired yet. A fired round leaves at 12 o'clock in
 * the opaque rear cap, and the rest of a part-fired group stands no more than 4.5 mm past the glass edge (as the approved clip) */
static inline int AdDrumGroupShown(int k, float s)
{
    int last = AdDrumGroupFirst(k + 1) - 1;
    return s < (float)last + 1.0f - 1e-3f;
}
static inline void AdDrumGroup(int k, float s, const float rest[16], float out[16])
{
    memcpy(out, rest, 16 * sizeof(float));
    float g = AdDrumGroupShown(k, s) ? 1.0f : AD_DRUM_GONE;
    out[12] = out[13] = out[14] = g;
}
