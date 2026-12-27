/* B/AR-23 Backtalk: the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod).
 * 0.3.x = it aims by itself, marks its target and fires. */
#pragma once

/* Stratagem */
#define BT_TITLE "B/AR-23 Backtalk"
#define BT_PACK_TITLE "Backtalk"
#define BT_DESIGNATION "B/AR-23"
#define BT_CODE "DULUUR"                   /* down up left up up right. Not checked against the vanilla list: to confirm in game */
#define BT_COOLDOWN 480.0f                 /* seconds: the game's normal one for a backpack (60 while testing, up to 0.3.3) */

/* The shared "New Stratagems" heading: keep identical in every mod that registers it. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10
#define BT_ORDER 8                         /* Flak 1, Impaler 2, Thresher 3, Leadwall 4, Avenger 5, Hydra 6, Cerberus 7 */

#define BT_GAME_BUILD "25480438"           /* the arm moves only on this build */
#define BT_PACK_UNIT "cookie/backtalk/pack"
#define BT_ICON "cookie/backtalk/icons/turret"
#define BT_ICON_GROUND "cookie/backtalk/icons/ground_pack"
#define BT_ICON_WORN "cookie/backtalk/icons/worn_pack"

/* The switch: the game's own backpack action, on whatever key or button you set it to (bt_key.h). Up to 0.4.3 it was the key 4, fixed. */

/* The ammunition the pack holds; shown on its display. Red from this share down. */
#define BT_FULL 420u
#define BT_REFILL 210u                     /* what a supply box adds */
#define BT_RED_SHARE 0.20f

/* Its eyes (bt_eyes.h): which enemy it takes, all around you. How the arm moves to it: the numbers at the top of bt_aim.h. */
#define BT_RANGE 75.0f                     /* metres: how near an enemy must be to be taken */
#define BT_RANGE_KEEP 5.0f                 /* ... and this much farther before it is let go */
#define BT_HIDE_S 0.8f                     /* seconds out of sight before it is let go */
#define BT_BLIND_S 1.0f                    /* seconds your own body may be in the way before another one is taken, if there is one */
#define BT_EYE_EVERY 0.1f                  /* seconds between two looks */
#define BT_EYE_SETTLE 5                    /* looks that must pass every check before the first ray of a mission */
#define BT_EYE_CASTS 32                    /* enemies tried a look at most, the nearest first */
#define BT_EYE_MARGIN 1.0f                 /* metres: ground this close to the enemy does not hide it */
#define BT_EYE_CANDS 256
#define BT_EYE_NODES 512

/* The gun (bt_fire.h). Its own round and damage, started from the AR-23 Liberator's numbers: changing them changes no other gun. What is not
 * here (its push, stagger, drag and weight) stays what the copy was made with; the log says it all at each start. */
#define BT_DAMAGE 90                       /* damage, and to durable parts */
#define BT_DURABLE 22
#define BT_AP 3                            /* armour it goes through: medium (the user; the Liberator's 2 up to 0.3.3) */
#define BT_BULLET_SPEED 900.0f             /* metres a second */
#define BT_RPM 640.0f                      /* rounds a minute inside a burst */
#define BT_BURST 7                         /* rounds a burst: one fewer to one more than this */
#define BT_PAUSE 0.35f                     /* seconds between two bursts */
#define BT_SPREAD 0.40f                    /* degrees a round may stray: half a metre at 75 m */
#define BT_FRIEND_GAP 0.8f                 /* metres: it holds fire while a teammate is this near the line of fire */
#define BT_FRIEND_PAST 15.0f               /* ... up to this far behind the target */
#define BT_MUZZLE_Y 0.47f                  /* the barrel's mouth, metres ahead of the gun's tilt axis (turret_v6.py) */

/* It folds by itself while you lie down, dive or are thrown about: the pack leaning more than the first, for a moment; it comes out again
 * once the pack has leaned less than the second for a while. Degrees from upright, seconds. */
#define BT_LIE_AT 60.0f
#define BT_LIE_S 0.20f
#define BT_STAND_AT 45.0f
#define BT_STAND_S 0.50f
#define BT_SEAT_S 0.30f                    /* seconds out of a vehicle before it may come out again */
#define BT_CAR_GROW 0.10f                     /* metres a vehicle is taken larger than it is: rounds spread */
#define BT_CAR_THROUGH 0.5f               /* metres of a line inside a vehicle that block it: less is a graze, or you stand against it */

/* Its own shots (sounds\*.wav). The game's sliders count on top of this (hd2_volume.h): this is their volume, 0..1. 0 below: silent. */
#define BT_OWN_SOUNDS 1
#define BT_SOUND_VOLUME 0.40f
