/* A/LAS-98 Laser Sentry cooling (cookie.laser-sentry-cooling): tuning. */
#pragma once

#define LSC_COOL_PER_SECOND 15.0f   /* heat lost per second, idle and while overheated. Stock idle rate: 5 (max heat 250,
                                     * so 50 s from full heat; at 15: about 17 s). Hot planets cool slower, cold faster
                                     * (the game's own multipliers stay). */
#define LSC_RETRY_SECONDS 2.0f      /* the heat record is not readable yet: try again this often... */
#define LSC_RETRY_FOR 60.0f         /* ...for this long after a mission starts */
