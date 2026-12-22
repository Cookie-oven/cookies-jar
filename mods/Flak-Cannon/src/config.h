/* FLK-28 Flak Cannon: the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod). */
#pragma once

/* Stratagem */
#define FLAK_TITLE "FLK-28 Mallet"        /* the rack has no name record: the title carries the designation.
                                           * 0.1.2 (user pick 12-21): renamed from "FLK-28 Flak Cannon". The mod id, folder,
                                           * resource names (cookie/flak_cannon/...) and log lines keep the old name. */
#define FLAK_CODE "DRDDRR"                /* 1 to 9 of U D L R; must not be (or start with, or be the start of) another
                                           * code. Optical Arms has DRDDUL and DRDDLU. Change it if the game clashes. */
#define FLAK_COOLDOWN 0.0f                /* seconds; 0: the GL-28's own */

/* The selection-screen heading our new stratagems share (Flak Cannon, Optical Arms fork). Keep these three identical in
 * every mod that registers it, or HellForge refuses the later one. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10

/* Pod-break pickup bug hunt (2026-11-16): 1 = the Flak's pod brings the VANILLA GL-28 gun (slot 0) with our Flak
 * backpack (slot 1). Break the pod before pickup, then try both: tells whether our rack copy or our item copies are what
 * the game won't let you pick up. 0 = normal. Set back to 0 after the test. */
/* Test 1 result (user, 2026-11-16): vanilla gun picked up, our pack copy NOT -> our item copies are the fault.
 * Test 2: gun copy without its own unit (vanilla look, own_all on); pack copy with its unit but own_all OFF (shares the
 * GL-28 pack's records; its belt numbers stay vanilla). Which one picks up after the pod breaks tells unit vs own_all. */
/* 2026-11-20: set to 0 (user: install the gun remodel with the pod test off). Test 2 was still running; its result
 * was not recorded. With 0 the gun uses its own unit cookie/flak_cannon/gun (the remodel) and the pack its own records. */
#define FLAK_POD_TEST 0

/* The round: 0 = a copy of the SG-225 Breaker's pellet (small package, the shotgun look; the default),
 *            1 = a copy of the EXO-55 Breakthrough's flak (loads the exosuit's package: heavier, its own look). */
#define FLAK_ROUND 0
#define FLAK_PELLETS 16                   /* pellets per shot */
#define FLAK_DAMAGE 40                    /* per pellet, unarmoured */
#define FLAK_DURABLE 15                   /* per pellet, durable parts */
#define FLAK_AP 4                         /* armour penetration (direct, slight, large); 4: heavy */
#define FLAK_DEMOLITION 10
#define FLAK_STAGGER 20
#define FLAK_PUSH 15
#define FLAK_DRAG 1.0f                    /* 0: keep the base pellet's; higher = pellets lose speed sooner */

/* The gun (a copy of the GL-28 Belt-Fed Grenade Launcher: its hold, belt and backpack feed) */
/* The rate selector's slots, in the GL-28's order (vanilla 160 / 240 / 320, the middle one the default the gun spawns
 * with). Slot 0 must be above 0: a 0 there lost the whole selector (2026-11-16). Two choices wanted (user, 2026-11-16):
 * 250 and 320, 320 the default; slot 2 left at 0 to drop the third choice (untested: if the selector then shows a
 * "0" choice or vanishes, set FLAK_RPM_HIGH to 320.0f). */
#define FLAK_RPM_LOW 250.0f
#define FLAK_RPM 340.0f                   /* default rate (user 2026-11-20: buffed from 320) */
#define FLAK_RPM_HIGH 0.0f
#define FLAK_SPREAD 200.0f                /* mrad, full width, both axes (BFGL-Breaker used 200) */

/* The backpack belt */
#define FLAK_BELT 150                     /* rounds it holds (the network field is 10 bits: at most 1023) */
#define FLAK_BELT_START 150               /* rounds at call-in */
#define FLAK_BELT_RESUPPLY 75             /* rounds a supply box adds */
/* The ammo counter on the pack (src/pack_counter.h): the mod turns it from the belt's rounds; the game does not. */
#define FLAK_COUNTER 1                    /* 0: off (the pack then always shows a full belt) */
#define FLAK_COUNTER_SPAN 0.93f           /* the animation variable at an empty belt (0 at full). 0.93 hides all six shells whether the
                                           * game reads it as seconds or as a 0..1 share of the 30-frame clip; first play 2026-11-21 decides */
/* Own icons (0.1.4): gun in the weapon panel, dropped gun, dropped / worn pack. 0: the GL-28's show. */
#define FLAK_ICONS 1
