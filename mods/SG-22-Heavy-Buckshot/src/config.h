/* SG-22 Bushwhacker buckshot: the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod).
 * 1.1.0: back to the stock shell, with three more pellets and medium penetration. Damage (54, 15 durable), stagger and
 * push are not here: they stay the game's own. The heavy version lives on in the SG-22D BoomStick. */
#pragma once

#define BUCK_PELLETS 12          /* pellets per barrel (stock 260: 9) */
#define BUCK_AP 3                /* medium: direct, slight and large angle (stock 2, light); extreme stays the base's */
#define BUCK_DRAG 0.5f           /* stock 260: 0.5; higher = falls off sooner */

/* A twin of the stock pellet 260's flight (8 mm, 385 m/s, 6 g, gravity 1, penetration slowdown 0.25) */
#define BUCK_VELOCITY 385.0f
#define BUCK_MASS 6.0f
#define BUCK_GRAVITY 1.0f
#define BUCK_PEN_SLOWDOWN 0.25f
