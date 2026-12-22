/* SG-22 Bushwhacker heavy buckshot: the numbers worth tuning (Lua v4.1 "double drag"). Change, then let HellForge
 * rebuild (next launch, or build-mod). */
#pragma once

#define BUCK_PELLETS 12          /* pellets per barrel (stock 260: 9) */
#define BUCK_DAMAGE 75           /* per pellet, unarmoured */
#define BUCK_DURABLE 64          /* per pellet, durable parts */
#define BUCK_AP 4                /* direct, slight and large angle; extreme stays the base's */
#define BUCK_STAGGER 50
#define BUCK_PUSH 40
#define BUCK_DRAG 1.0f           /* stock 260: 0.5; higher = falls off sooner */

/* A twin of the stock pellet 260's flight (8 mm, 385 m/s, 6 g, gravity 1, penetration slowdown 0.25) */
#define BUCK_VELOCITY 385.0f
#define BUCK_MASS 6.0f
#define BUCK_GRAVITY 1.0f
#define BUCK_PEN_SLOWDOWN 0.25f
