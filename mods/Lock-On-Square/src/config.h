/* Lock-On Square: the numbers worth tuning. Units: the screen is 1080 high. */
#pragma once
#define LS_GAME_BUILD "25480438"    /* on any other build nothing is touched */

#define LS_LOCK_R 141.0f            /* THE LOCK AREA: a circle this wide (radius) round the middle of the screen; the game's own is 100. 141 covers
                                     * the whole square (its cut corner reaches 141), 112 its sides only. A test value: Cookie has not picked yet.
                                     * One number for all four guns, the game keeps only one */
/* The square (port/lock-frame-red/SPEC.md, "Picked by Cookie") */
#define LS_HALF 112.0f              /* middle to a side */
#define LS_CUT 26.0f                /* the diagonal takes this much off each side */
#define LS_ARM 20.0f                /* and the line goes on this far along the side */
#define LS_LINE 2.4f
#define LS_ALPHA 153                /* 60 %, in every state (0..255) */
#define LS_CENTRE 1                 /* our own dot in the middle, only while the game draws none itself; 0: never */

/* Red: the gun does not point along the camera (more than about 37 deg off) */
#define LS_ALONG 0.8f
#define LS_RED_AFTER_S 0.08f        /* only after this long */
#define LS_GUN_R 11.0f              /* the small circle: where the gun points */
#define LS_GUN_FADE 28.0f           /* it fades over the last units to the middle */
#define LS_GUN_STILL_S 0.25f        /* back in: at rest for this long, or this long after the red, it goes */
#define LS_GUN_BACK_S 1.5f

/* The game's ring is hidden only while our square can be drawn and the lock reads */
#define LS_GOOD_S 0.5f              /* all well for this long: ring hidden, our lock area */
#define LS_BAD_S 0.25f              /* not well for this long: both back as the game has them */
