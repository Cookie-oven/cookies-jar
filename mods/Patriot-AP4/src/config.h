/* EXO-45 Patriot heavy minigun round: the numbers worth tuning (our SSEO values: damage #288, projectile #69 of the
 * newer game build). Change, then let HellForge rebuild (next launch, or build-mod). */
#pragma once

/* the hit */
#define PAT_DAMAGE 90            /* unarmoured */
#define PAT_DURABLE 23           /* durable parts */
#define PAT_AP 4                 /* direct, slight and large angle */
#define PAT_AP_EXTREME 1         /* extreme angle */
#define PAT_DEMOLITION 10
#define PAT_STAGGER 20
#define PAT_PUSH 12

/* the bullet (tracer and sound stay the minigun's own) */
#define PAT_VELOCITY 820.0f      /* m/s */
#define PAT_MASS 11.0f           /* g */
#define PAT_DRAG 0.3f
#define PAT_GRAVITY 1.0f
#define PAT_PEN_SLOWDOWN 0.25f
