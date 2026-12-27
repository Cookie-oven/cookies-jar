/* LAS-98 Laser Cannon ramp (cookie.las98-ramp): tuning. The base (450/300 AP5, heat 6/s) is SSEO-Tuning's SHODAN values.
 * Stages run on continuous fire (beam hits less than LR_GAP s apart); a pause starts again from stage 1. After stage 4
 * (the sweet spot) it holds stage 3 until the beam stops. */
#pragma once

#define LR_GAP 0.35f            /* s without a beam hit that ends the run */
#define LR_BEAT 0.17f           /* s between two hits on one target that only the beam manages (it: 0.1; its fire: 0.25) */
/*                    seconds  damage x  AP (direct/slight/large) */
#define LR_S1_SECONDS 2.0f      /* stage 1: the SHODAN base, AP 5 */
#define LR_S2_SECONDS 2.0f
#define LR_S2_DAMAGE 1.20f
#define LR_S2_AP 5u
#define LR_S3_SECONDS 3.0f
#define LR_S3_DAMAGE 1.40f
#define LR_S3_AP 6u
#define LR_S4_SECONDS 1.0f      /* the sweet spot: a short burn */
#define LR_S4_DAMAGE 2.00f
#define LR_S4_AP 6u
#define LR_BASE_AP 5u           /* SSEO-Tuning's; the AP edit goes back to it when the run ends */
#define LR_DIAG 1               /* log the first beam hits and every stage change of the first runs */
