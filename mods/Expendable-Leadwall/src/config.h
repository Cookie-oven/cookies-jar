/* MLS-4L Expendable Leadwall: the numbers worth tuning (our SHODAN Commando-Flak, as its own stratagem). */
#pragma once

/* Stratagem */
#define LW_TITLE "Expendable Leadwall"
#define LW_DESIGNATION "MLS-4L"
#define LW_CODE "DRDDLL"     /* must not be (or start with, or be the start of) another code: the Flak has DRDDRR, Optical
                              * Arms DRDDUL / DRDDLU. Change it if the game clashes. */
#define LW_COOLDOWN 0.0f     /* seconds; 0: the Commando's own */

/* The shared "New Stratagems" heading: keep identical in every mod that registers it. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10
#define LW_ORDER 4           /* Flak 1, Glaive 2, Thresher 3 */

/* The launcher (SHODAN's values, recoil cut in 1.1.0) */
#define LW_CAPACITY 12u      /* shots per launcher */
#define LW_RPM 180.0f
#define LW_SPREAD 200.0f     /* mrad, both axes */
#define LW_ERGONOMICS 20.0f
#define LW_SWAY 0.5f
/* Recoil. 1.0.0 had SSEO-Tuning's 20 / 2 / 300 / 300 (30x the stock Commando's vertical 10): playtest "blowback too
 * much, clutters view". Stock Commando: 2.5 sideways, 10 up. 1.1 - 1.3.4: 5 / 1 / 40 / 40.
 * 1.3.5 (2026-11-23, the user: "could have more vertical climb when firing to make it feel heavier"): both upward
 * values doubled to 80 (8x the stock Commando, about a quarter of 1.0.0's 300); sideways unchanged, so it climbs
 * straight up. More or less: change the two _V numbers together.
 * 1.4.4 (2026-11-24, after the remodel, the user: "vertical climb could be better on the gun, recoil wise"): both upward
 * values 80 -> 140 (14x the stock Commando, under half of 1.0.0's 300 that cluttered the view); sideways unchanged. */
#define LW_RECOIL_DRIFT_H 5.0f
#define LW_RECOIL_CLIMB_H 1.0f
#define LW_RECOIL_DRIFT_V 140.0f
#define LW_RECOIL_CLIMB_V 140.0f

/* Smoke and blast, all off since 1.3.0 (playtest: "still has a lot of blowback and smoke, remove"). The #ifndef lets the
 * offline tests build the other settings. */
#ifndef LW_MUZZLE
#define LW_MUZZLE 0             /* muzzle flash: 0 none, 1 the Commando's own, 2 the EXO-55 Breakthrough cannon's (most smoke) */
#endif
#ifndef LW_BACKBLAST_SMOKE
#define LW_BACKBLAST_SMOKE 0    /* 1: the Commando's backblast smoke behind the launcher, with no damage (needs Explosives
                                 * Library); 0: no backblast at all */
#endif
#ifndef LW_ROUND_TRAIL
#define LW_ROUND_TRAIL 1        /* 1: the flak round keeps its trail effect (1.3.2: the user wants the trail); 0: taken off */
#endif
#ifndef LW_ROUND_FLIGHT_SOUND
#define LW_ROUND_FLIGHT_SOUND 0 /* 1.4.7: 0: our round makes no sound of its own while it flies; 1: it keeps the Breakthrough's */
#endif
#ifndef LW_IMPACT_CLASS
#define LW_IMPACT_CLASS 0       /* the flak pellets' impact class: 0 = the round's own (4, heavy). 1 = shotgun buckshot's, an
                                 * untested idea for smaller dust where they land (1.3.3 had it on; off again in 1.3.4: the
                                 * user is fine with the dust downrange, the smoke at the gun was the complaint) */
#endif
#define LW_IMPACT_CLASS_STOCK 4u /* what round 68 holds there; anything else is left alone */
#define LW_LIBRARY_WAIT 45.0f   /* s before saying the library is missing (it keeps trying) */

/* 1.4.4-icon.2: our own marker over the dropped Leadwall (images/ground_gun.png) instead of the Commando's. 0: the Commando's. */
#ifndef LW_GROUND_ICON
#define LW_GROUND_ICON 1
#endif
