/* B/MLS-6 Backhand: the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod).
 * 0.2.x = live fire: it finds enemies, locks on, marks them and fires homing rockets. */
#pragma once

/* Stratagem */
#define BH_TITLE "B/MLS-6 Backhand"
#define BH_PACK_TITLE "Backhand"
#define BH_DESIGNATION "B/MLS-6"
#define BH_CODE "DULUUL"                   /* down up left up up left. Must not be (or start with, or be the start of) another code; the Backtalk has DULUUR */
#define BH_COOLDOWN 480.0f                 /* seconds: the game's normal one for a backpack (60 while testing, up to 0.3.0) */

/* The shared "New Stratagems" heading: keep identical in every mod that registers it. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10
#define BH_ORDER 10                        /* Flak 1, Impaler 2, Thresher 3, Leadwall 4, Avenger 5, Hydra 6, Cerberus 7, Backtalk 8, EXO-K 9 */

#define BH_GAME_BUILD "25480438"           /* the arm moves only on this build */
#define BH_PACK_UNIT "cookie/backhand/pack"
#define BH_ICON "cookie/backhand/icons/battery"
#define BH_ICON_GROUND "cookie/backhand/icons/ground_pack"
#define BH_ICON_WORN "cookie/backhand/icons/worn_pack"

/* The rockets the pack holds, the six in the tubes included; shown on its display. Red from this share down. */
#define BH_FULL 72u
#define BH_REFILL 36u                      /* what a supply box adds */
#define BH_RED_SHARE 0.20f

/* It folds by itself while you lie down, dive or are thrown about: the pack leaning more than the first, for a moment; it comes out again
 * once the pack has leaned less than the second for a while. Degrees from upright, seconds. */
#define BH_LIE_AT 60.0f
#define BH_LIE_S 0.20f
#define BH_STAND_AT 45.0f
#define BH_STAND_S 0.80f                   /* the Backtalk's 0.5 fluttered around dives (play log 12-13) */
#define BH_SEAT_S 0.30f                    /* seconds out of a vehicle before it may come out again */
#define BH_CAR_GROW 0.35f                     /* metres a vehicle is taken larger than it is: a rocket is thick and sways */
#define BH_CAR_THROUGH 0.5f               /* metres of a line inside a vehicle that block it: less is a graze, or you stand against it */

/* Its eyes (bh_eyes.h). Metres and seconds. */
#define BH_RANGE 75.0f                     /* how near an enemy must be to be locked */
#define BH_RANGE_KEEP 8.0f                 /* ... and this much farther before it is let go */
#define BH_RANGE_MIN 5.0f                  /* nearer than this: too close to you for a blast */
#define BH_HOLD 10.0f                      /* an enemy already locked counts as this much nearer, so locks do not jump about */
#define BH_LOCK_FIRST 0.35f                /* the first lock takes this long */
#define BH_LOCK_NEXT 0.12f                 /* ... each further one this long */
#define BH_HIDE_S 0.8f                     /* out of sight this long: let go */
#define BH_AREA_W 380.0f                   /* the lock area round your crosshair: half its width and height, a screen being 1080 high */
#define BH_AREA_H 230.0f
#define BH_EYE_EVERY 0.1f                  /* between two looks */
#define BH_EYE_SETTLE 5                    /* looks that must pass every check before the first ray of a mission */
#define BH_EYE_CASTS 24                    /* enemies tried a look at most */
#define BH_EYE_MARGIN 1.0f                 /* ground this close to the enemy does not hide it */
#define BH_EYE_CANDS 256
#define BH_EYE_NODES 512

/* Its rockets (bh_fire.h). Own rows, started from the A/MLS-4X Rocket Sentry's: changing them changes no other weapon. */
#define BH_DAMAGE 150                      /* a hit, and to durable parts */
#define BH_DURABLE 90
#define BH_BLAST 70                        /* the blast, and to durable parts */
#define BH_BLAST_DURABLE 45
#define BH_AP 3                            /* armour both go through: medium */
#define BH_BLAST_INNER 0.8f                /* metres of full blast; none past the outer one */
#define BH_BLAST_OUTER 2.5f
#define BH_KILL_PER 180                    /* health one rocket is counted on to take: how many an enemy gets */
#define BH_ROCKET_SPEED 70.0f              /* metres a second */
#define BH_ROCKET_TURN 900.0f              /* degrees a second */
#define BH_ROCKET_ARM 1.5f                 /* metres it flies straight out of its tube first */
#define BH_ROCKET_LIFE 8.0f                /* seconds it is guided */
#define BH_GIVE_UP 3                       /* an enemy that stands after this many times the rockets it should take is left alone a while */
#define BH_GIVE_UP_S 12.0f                 /* ... this long */
#define BH_OFF_S 10.0f                     /* refused 20 times running: it waits this long, then twice as long, and so on */
#define BH_NEAR_YOU 6.0f                   /* a rocket that looks for another enemy takes none this near you */
#define BH_CLEAR 4.0f                      /* metres ahead of the tubes that must be free of walls */
#define BH_LANDED_S 0.30f                  /* a rocket that ended counts this much longer before another one is sent after it */
#define BH_HOP 25.0f                       /* metres: how far round it looks for another enemy when its own is dead */
#define BH_FIRE_EVERY 0.13f                /* seconds between two rockets */
#define BH_FILL_AFTER 1.2f                 /* nothing left to shoot at for this long: it folds and fills up */
#define BH_MOUTH 0.22f                     /* metres ahead of the pod's tilt axis where a rocket starts */
#define BH_FRIEND_GAP 1.0f                 /* it holds fire while a teammate is this near a rocket's way */
#define BH_FRIEND_BLAST 4.0f               /* ... and leaves an enemy alone with a teammate this near it */
#define BH_SAFE_MS 500u                    /* our own blasts spare every Helldiver this long after they go off */
#define BH_PACK_PACKAGE 0x15EB7241C3616351ull        /* packages/generated/loadout/recoilless_rifle_backpack: our model, paint and materials are a patch in it (hellforge-data.json) */
#define BH_ROCKET_PACKAGE 0x11BBDF8CE39E5FC5ull      /* the Rocket Sentry's: what our rocket and its blast look like (HellForge's references.json) */

/* Its launches (sounds\launch_*.wav). The game's sliders count on top of this (hd2_volume.h): this is their volume, 0..1. 0 below: silent. */
#define BH_OWN_SOUNDS 1
#define BH_SOUND_VOLUME 0.40f
