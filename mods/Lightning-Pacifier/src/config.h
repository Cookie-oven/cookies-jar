/* Lightning Pacifier (cookie.lightning-pacifier) 0.6.3: tuning. Every number of the gun's two rounds and of its lightning is here;
 * only the ARC rate of fire (275 rpm) is in ../hellforge-stats.json. Nothing here is shared with another weapon. */
#pragma once

#define LP_GAME_BUILD "25480438" /* the lightning is aimed by our own hook on this build only */
#define LP_ARMING_METERS 2.0f   /* ARC rounds make no lightning closer than this (the Liberator Explosive's own arming distance) */
#define LP_SPARE_SHOOTER 1      /* 1: our lightning never picks or hits the Helldiver who fired it */
#define LP_ARC_ICON "cookie/lightning_pacifier/icons/ammo_arc"
#define LP_BULLET_ICON "cookie/lightning_pacifier/icons/ammo_bullet"
#define LP_GUN_NAME "Arc Pacifier"         /* the designation AR-32 stays */
#define LP_GUN_NAME_UPPER "ARC PACIFIER"
#define LP_BULLET_LABEL "BULLET"           /* the plain round in the reload menu: STANDARD does not fit there */

/* ---- The bullet: our own damage row for both rounds (the stock 116: 55/10) ---- */
#define LP_BULLET_STANDARD 66
#define LP_BULLET_DURABLE 12
#define LP_BULLET_RPM 700       /* the stock Pacifier's; ARC fires at the stats file's 275 */

/* ---- The lightning. Our own arc (add_arc), a copy of the De-Escalator's (15) that every number below is written into ---- */
#define LP_ARCS 3               /* bolts per hit, each at an enemy of its own while there are enough */
#define LP_ARC_CHAIN 3          /* enemies one bolt can jump through */
#define LP_ARC_SPLIT 1          /* a bolt never forks */
#define LP_ARC_RANGE 6.0f       /* m from the hit to an enemy, and per jump */
#define LP_ARC_STANDARD 30      /* one bolt's damage */
#define LP_ARC_DURABLE 15
#define LP_ARC_AP 3             /* medium armour, as the Pacifier's bullet */
#define LP_ARC_DEMOLITION 0
#define LP_ARC_STAGGER 10
#define LP_ARC_PUSH 5
#define LP_ARC_STUN 0.5f

#define LP_NEAR 1.2f            /* m: an enemy this close to the hit is the one the bullet struck; the bolts go to the others first */
#define LP_CONE_AIMED 6.0f      /* first shot's spread when we aim it (15 degrees each side) */
#define LP_CONE_LOOSE 180.0f    /* when we cannot: anything in the half ball around the game's own random direction */
