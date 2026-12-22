/* SG-22D BoomStick: the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod).
 * Picked 2026-11-30: each shell = half of what the heavy-buckshot Bushwhacker deals in 3 shots (3 x 12 x 75 = 2700),
 * so 12 x 113 = 1356 per shell and both barrels = 2712. */
#pragma once

#define BS_DESIGNATION "SG-22D"
#define BS_NAME "BoomStick"

#define BS_SHELLS 2              /* barrels (the Bushwhacker: 3) */
#define BS_SPARE_SHELLS 24       /* carried, at the start and from a supply box (as our Bushwhacker) */

#define BS_PELLETS 12            /* pellets per shell */
#define BS_DAMAGE 113            /* per pellet, unarmoured */
#define BS_DURABLE 96            /* per pellet, durable parts */
#define BS_AP 4                  /* direct, slight and large angle; extreme stays the base's */
#define BS_STAGGER 50
#define BS_PUSH 40
#define BS_DRAG 1.0f             /* stock 10g buckshot: 0.5; higher = falls off sooner */

/* The flight of the stock 10g buckshot pellet (260): 385 m/s, 6 g, gravity 1, penetration slowdown 0.25 */
#define BS_VELOCITY 385.0f
#define BS_MASS 6.0f
#define BS_GRAVITY 1.0f
#define BS_PEN_SLOWDOWN 0.25f

/* ---- 0.2.0: what makes it a two-barrel gun of its own (all on its OWN records, scaled from the Bushwhacker's values) ---- */
#define BS_SIDE_SHELLS_LIVE 1    /* 0.3.0: the six side shells vanish one by one with the last six spare shells. 0: always all six */
#define BS_RECOIL_SCALE 1.5f     /* recoil against the Bushwhacker's (a shell is 1356 against 900): 1 = the same */
#define BS_SPREAD_SCALE 1.15f    /* pellet spread against the Bushwhacker's: shorter twin barrels, a little wider */
#define BS_ERGONOMICS_SCALE 0.9f /* handling against the Bushwhacker's: the block is heavier */
#define BS_SOUND 1               /* the shot: 0 the Bushwhacker's single shot, 1 the game's own three-barrel volley sound
                                  * for each shell (take A; no new sound data). Takes B / C need a sound bank of their own */
