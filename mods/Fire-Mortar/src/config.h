/* Fire Mortar Sentry (cookie.fire-mortar): tuning. Values = our Lua Fire Mortar 0.24 where HellForge reaches them. */
#pragma once
#define FM_SHELLS 3u            /* shells per shot (pellets of one volley) */
#define FM_SPREAD 150.0f        /* the sentry's spread, sideways and up/down (mrad); the EMS mortar's 50 */
#define FM_BLAST 359u           /* the shell's burst: the Eagle Napalm Airstrike bomb blast (2 / 10 / 15 m, 250, fire) */
#define FM_ORANGE_TRAIL 1       /* 1: the A/M-12 Mortar Sentry's orange trail and shell look (its package is held) */
#define FM_VOLLEYS 16u          /* rounds per magazine: the EMS Mortar's 16 (the A/M-12 it copies has 36) */
#define FM_HOTROD 1             /* 1: the 0.24 Hot Rod flame paint (its unit from hellforge-data.json); 0: the plain mortar */
#define FM_CODE "LRLRDUL"       /* none of the installed code mods' codes start with LRLR */
#define FM_COOLDOWN 0.0f        /* s; 0: the EMS Mortar's */
#define FM_NO_MUSHROOM 1        /* 1: the burst has no fireball / mushroom cloud and no camera shake (needs Explosives Library, our fork
                                 * 0.3.0-cookie.5+); the damage and the burning ground stay. 0: the napalm bomb's full look */
#define FM_BURST_LOOK 69u       /* 2.5.0: the look of the shell's burst: 69 the G-13 Incendiary Impact grenade's blast (its
                                 * particles and sound; ITS fire on the ground too: unplayed, may be smaller than the napalm's).
                                 * Others: 224 G-10 Incendiary, 72 incendiary mine, 409 Pyrotech. 0: no look at all (2.4.1) */
#define FM_BURST_PACKAGE 0xB2D139F78A2E2120ull  /* the look's package (references.json): 69's; 224's 0x5DF489ABBE211839 */
#define FM_BLAST_INNER 2.0f     /* the burst's radii, m: the napalm bomb blast 359's 2 / 10 / 15 */
#define FM_BLAST_OUTER 10.0f
#define FM_BLAST_SHOCKWAVE 15.0f
#define FM_LIBRARY_WAIT 45.0f   /* s before saying the library is missing (it keeps trying) */
#define FM_EMS_RHYTHM 1         /* 1: the EMS Mortar's firing rhythm (one shot of FM_SHELLS, then a 6 s wait); 0: the A/M-12's
                                 * own (4 shots a second apart, then a pause: 12 shells a cycle) */
#define FM_FIREPROOF 1          /* 1: the sentry takes no burning (any damage over time) and nothing from its own napalm bursts */
#define FM_PUDDLE 1             /* 1: a Fire Mortar that is DESTROYED leaves fire where it stood: one burst of its own napalm (2.4.0) */
#define FM_PUDDLE_BLAST 224u     /* 2.4.1: the burst a destroyed sentry leaves: 224 the G-10 Incendiary grenade's (fire on the
                                 * ground, no mushroom cloud). HellForge's spawn_explosion only takes explosions its catalogue
                                 * knows the packages of, so the shell's private napalm copy cannot be asked for (it would be
                                 * refused); 359, the shell's vanilla napalm bomb blast, comes with the fireball and shake. */
#define FM_PUDDLE_RECENT 5.0f   /* s: "destroyed" = it took a hit (one that got through) this recently before it went; a sentry
                                 * that just runs out of time or ammunition is left alone */
#define FM_PUDDLE_TRIES 10.0f   /* s the mod keeps asking for the burst while its package loads */
#define FM_DIAG 1               /* 1: log the first 16 hits a Fire Mortar takes each mission (kind, element): set 0 once checked */
