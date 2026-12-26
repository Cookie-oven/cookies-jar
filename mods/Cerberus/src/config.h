/* PLAS-3 Cerberus: the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod).
 * Set A "Balanced" (the user's pick, 2026-12-09). */
#pragma once

/* Stratagem */
#define CERB_TITLE "PLAS-3 Cerberus"       /* the rack has no name record: the title carries the designation */
#define CERB_GUN_TITLE "Cerberus"
#define CERB_PACK_TITLE "Cerberus Cell Pack"
#define CERB_DESIGNATION "PLAS-3"
#define CERB_CODE "DRDDUU"                 /* must not be (or start with, or be the start of) another code. In use: DRDDRR Flak, DRDDLL
                                            * Leadwall, DRDDLR Impaler, DRDDUR Hydra, DRDDRU / DRDDUL / DRDDLU Optical Arms, DLRLRR Exo,
                                            * DLDRR Avenger, LRLRDUL Fire Mortar, LRLRDDR Gas Barrage. Not checked against the vanilla list. */
#define CERB_COOLDOWN 480.0f               /* seconds, as the Thresher */

/* The shared "New Stratagems" heading: keep identical in every mod that registers it. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10
#define CERB_ORDER 7                       /* Flak 1, Impaler / Glaive 2, Thresher 3, Leadwall 4, Avenger 5, Hydra 6 */

#define CERB_GAME_BUILD "25480438"         /* the worn pack and its live count are read (and the heat lock works) only on this build */

/* The model: 0 = the Maxigun's own gun and pack (the code base to test); 1 = our units (built by port\plasma-minigun-model\game) */
#define CERB_OWN_MODEL 1
#define CERB_GUN_UNIT "cookie/cerberus/gun"
#define CERB_PACK_UNIT "cookie/cerberus/pack"
#define CERB_BELT_UNIT "cookie/cerberus/belt"
#define CERB_BELT_OFF_UNIT "cookie/cerberus/belt_off"   /* the same chain with nothing to draw */
#define CERB_CABLE_CODE 1                  /* 1 (0.4.0): our own code moves the cable (src/cerb_draw.h); 0: the game's physics, as 0.3.0 */
#ifndef CERB_OWN_CABLE
#define CERB_OWN_CABLE 1                   /* 1: our cable hangs between pack and gun (src/cerb_cable.h; needs the belt unit in the data); 0: the Maxigun's belt */
#endif
#define CERB_OWN_ICON 1                    /* 1: the icons session's stratagem icon cookie/cerberus/icons/cerberus; 0: the Maxigun's */

/* The gun */
#define CERB_RPM 600.0f                    /* rounds a minute */
#define CERB_BARRELS 3                     /* one bolt each time a barrel passes the top: 600 rpm = 200 turns a minute */
#define CERB_WALK 1                        /* 1: you walk while firing (the stock Maxigun roots you) */
#define CERB_STEADY 1                      /* 1 (0.4.2): no camera shake from our shots, held fire or our bolts' blasts; 0: the Maxigun's and the Scorcher's */
#define CERB_RECOIL 0.5f                   /* (0.4.2) the recoil multipliers, both ways; the Maxigun's are 1.0 */
#define CERB_PACK_ROUNDS 600u              /* the pack: at call-in and at most (900 until 0.5.0; user: lower) */

/* The bolt: a copy of the PLAS-1 Scorcher's (its look, speed and impact), our own numbers */
/* 0.5.0: these are White Heat's numbers (and the one bolt's, should the modes be off); Fusion's cold bolt is below */
#define CERB_BOLT_DAMAGE 90
#define CERB_BOLT_DURABLE 40
#define CERB_BOLT_AP 4u                    /* heavy penetration (direct, slight and large angle; the extreme angle stays the Scorcher's) */
#define CERB_SPLASH_DAMAGE 40              /* the impact's blast; its durable damage keeps the Scorcher's share */
#define CERB_SPLASH_AP 3u
#define CERB_SPLASH_INNER 0.5f             /* metres: full damage */
#define CERB_SPLASH_OUTER 1.5f             /* metres: none beyond */

/* 0.5.0 (the user's OK, 2026-12-13; DESIGN-0.5.0.md). Fusion */
#define CERB_FUSION_DAMAGE 70              /* the cold bolt */
#define CERB_FUSION_DURABLE 30
#define CERB_FUSION_SPLASH 30              /* its impact's blast (radius as above) */
#define CERB_FUSION_HITS 25                /* so many of your bolts on one enemy (0.5.0: 12, 0.5.1: 30; user 2026-12-14: 25) ... */
#define CERB_FUSION_WINDOW 3.0f            /* ... each within this many seconds of the last = the fusion blast: */
#define CERB_FUSION_BLAST 600
#define CERB_FUSION_AP 5u
#define CERB_FUSION_INNER 2.0f             /* metres: full damage */
#define CERB_FUSION_OUTER 4.0f
#define CERB_FUSION_STAGGER 40u            /* the Scorcher's bolt has 20, our railgun copy 35, the AMW-20 40 (logs) */
/* White Heat: from here to the lock. The bolts go back to CERB_BOLT_* and a wider blast */
#define CERB_WHITE_HEAT 68.0f              /* the last quarter, as it was with 90 of 120 */
#define CERB_WHITE_SPLASH_OUTER 2.5f
#define CERB_WHITE_FIRE 3.0f               /* the fire status's strength in the white bolts (our Messer's bolt; the Breaker Incendiary's pellet has 0.6) */
#define CERB_FX_BOLT "cookie/cerberus/fx/bolt_white"      /* game/build_white.py */
/* Cerberus Barks: at every lock, round the wearer */
#define CERB_BARKS_DAMAGE 3000            /* 0.6.0 (user 12-21: "doesnt do damage at all, it should be a really nice one, that keeps the user safe", then "9 meter radius, 3000 damage"; 0.5.x: 30, 6 m) */
#define CERB_BARKS_SPARE 2.0f            /* 0.6.0: another Helldiver within OUTER + this: the nova goes off harmless (we cannot spare them) */
#define CERB_BARKS_AP 4u                  /* heavy penetration: medium armour too */
#define CERB_BARKS_INNER 9.0f             /* metres: full damage ... */
#define CERB_BARKS_OUTER 9.0f             /* ... and none past it. You and every other Helldiver take nothing (cerb_modes.h HurtSoon) */
#define CERB_BARKS_STAGGER 50u
#define CERB_BARKS_STUN 100.0f             /* the stuns' build-up (100: as a full hit) */

/* Heat: this mod's own count (the game's heat cannot sit on a Maxigun copy) */
#define CERB_HEAT 1                        /* 0: no heat, no lock */
#define CERB_HEAT_CAP 90.0f                /* 1 a shot: at 90 the gun locks (120 until 0.5.2; user 2026-12-14: 90) ... */
#define CERB_LOCK_SECONDS 7.0f             /* ... and cools for this long before it fires again (4 until 0.6.0; user 2026-12-21: "make the cooldown timer longer once youve overheated"; 7 is our pick) */
#define CERB_COOL_PAUSE 0.5f               /* below the lock: cooling starts this long after the last shot ... */
#define CERB_COOL_SECONDS 3.0f             /* ... and takes this long from full: 30 heat a second, as before 0.5.3 */
#define CERB_FUMES 1                       /* 1 (0.4.0): steam from the gun's and the pack's vents while locked (src/cerb_fumes.h) */
#define CERB_HUD 1                         /* 1: the heat bar under the crosshair while the gun is in your hands */

/* 0.7.0 (user 2026-12-21: "explosion sound and maybe a lead up to it"): played by the mod itself (src/cerb_sound.h) */
#define CERB_OVERHEAT_SOUND 1              /* 1: a build-up from White Heat to the lock and an explosion at the lock; 0: neither */
#ifndef CERB_LEAD_VOLUME
#define CERB_LEAD_VOLUME 0.65f             /* 0..1; the game's sliders count on top of this (hd2_volume.h). 0.65: as loud as the Impaler's charge */
#define CERB_BOOM_VOLUME 0.75f             /* as loud as the Impaler's blast; the explosion is a heavier Epoch impact (user 2026-12-22) */
#endif
#define CERB_MATE_NOVA 1                   /* 0.8.0: 1: the host deals a joined player's nova for them, enemy by enemy (cerb_mate.h); 0: it is only a picture, as in 0.7.5 */
#define CERB_MATE_GAP 12.0                 /* seconds between two such novas of one player: a gun needs 16 (7 locked, 9 of fire) */
#define CERB_MATE_EVEN 0.65f               /* the share that goes through armour as strong as the nova's AP (the game's known rule; not read from its code) */
#define CERB_MATE_FUSION 1                 /* 0.8.0: 1: fusion blasts are told to the others: all see them, and the host deals a joined player's (cerb_mate.h); 0: off for a joined player, unseen by the others */
#define CERB_FUSE_BURST 4                  /* of one player: this many at once ... */
#define CERB_FUSE_EVERY 2.0                /* ... then one in this many seconds (25 hits at 600 a minute take 2.5) */
#define CERB_FUSE_REACH 400.0f             /* metres from the shooter: the bolt starts at 550 m/s and its drag stops it before 370 */
#define CERB_FUSE_OFF 30.0f                /* metres from the enemy's own middle to where it was hit: the largest are some 20 long */
#define CERB_MATE_BOOM 1                   /* 0.7.5: 1: a teammate's explosion is heard too, quieter with the distance (half at 12 m); their build-up never is */

/* Sound: 0 = the Scorcher's own shot event, as it is; 1 = our bank's (take A "heavy"; not built yet) */
#define CERB_OWN_SOUND 1          /* 1: our own bank (sound/build_bank.py, take A heavy); 0: the Scorcher's stock shot */
