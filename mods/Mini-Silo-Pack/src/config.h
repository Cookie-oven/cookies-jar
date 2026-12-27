/* MS-12 Hailstorm (was the Mini-silo pack): the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod).
 * (0.1.x was the fire test) the pointer fires the pack's missiles; looks and lids come with the models. Stats: port\rocket-silo-pack-model\STATS.md v2. */
#pragma once

/* Stratagem: name picked 12-18 (user: MS-12 Hailstorm); the code is still the first placeholder */
#define MS_TITLE "MS-12 Hailstorm"
#define MS_PACK_TITLE "Hailstorm"
#define MS_POINTER_TITLE "Hailstorm Pointer"
#define MS_DESIGNATION "MS-12"
#define MS_CODE "DURDLRU"                  /* down up right down left right up: placeholder; must not be (or start, or be the start of) another code */
#define MS_COOLDOWN 480.0f                 /* seconds: the game's normal one for a backpack */

/* The shared "New Stratagems" heading: keep identical in every mod that registers it. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10
#define MS_ORDER 12                        /* Flak 1 ... Backtalk 8, EXO-K 9, Backhand 10, Auditor 11 */

#define MS_GAME_BUILD "25480438"           /* it fires only on this build */
#define MS_PACK_UNIT "cookie/mini-silo/pack"  /* our pack model (port\rocket-silo-pack-model\game\build_silo.py), a patch of the Recoilless pack's archive */
#define MS_BACKBLAST 1          /* 1: each launch sets off a harmless backblast at your feet (the Recoilless's, own all-zero damage row) */
#define MS_BACKBLAST_GAP 0.2f   /* seconds between backblasts in a salvo (M2: one cloud, not twelve stacked) */
#define MS_BACKBLAST_DOWN 0.05f /* metres over your feet */
#define MS_PUFF 1               /* 1.0.2 (play 12-19: "blowback on the backpack shoots in front of the helldiver"; HellForge places an explosion but cannot
                                 * aim it, so the backblast cones went the game's default way): instead a ROUND dust puff (user picked) at the port under the
                                 * pack, HellForge's own copy made quiet on its row (no shake, no sound, zero damage; 1.0.3); 0 = the 0.5.8 cones */
#define MS_PUFF_LOOK 203u       /* the Impaler tentacle shove's dust burst (EXO-K's landing dust look 1, played) */
#define MS_DISPLAY 1         /* 0.2.0: live counters on the pack display and the pointer (0: dim bars only) */
#define MS_TWO_MODES 1       /* 0.3.0: the pointer gets a second fire mode (M2) in the weapon menu */
#define MS_OWN_AIM 1         /* 0.3.1: our own laser: a ray through the crosshair every update the pointer is in hand (0: the game's laser, 0.3.0) */
#define MS_AIM_RANGE 800.0f  /* how far it reaches (m) */
#define MS_OWN_SOUNDS 1      /* 0.3.1: each launch plays sounds\launch_*.wav (the Solo Silo's launch, remixed) */
#define MS_SOUND_VOLUME 0.40f /* its slider (the Backhand's is 0.40) */
#define MS_POINTER_UNIT "cookie/mini-silo/pointer_model"  /* our pointer model (game\pointer\build_pointer.py: the Silo remote made standalone from its geometry group), a patch of the remote's archive 18235e0c9ec0e636 */
#define MS_ICON "cookie/minisilo/icons/silo_pack"           /* call-in icon, S3 pack + salvo (icons\silo\final) */
#define MS_ICON_PACK "cookie/minisilo/icons/ground_pack"    /* the pack on the ground AND worn (one record, hgi_set) */
#define MS_ICON_POINTER "cookie/minisilo/icons/remote"      /* the pointer on the ground, D1 */
#define MS_ICON_HUD_POINTER "cookie/minisilo/icons/hud_pointer"   /* 0.3.1: HUD weapon strip of the pointer (own encyclopedia +0x30, hgi_hud_set; icon session P1) */

/* The pack */
#define MS_FULL 12u                        /* missiles in the pack */
#define MS_REFILL 4u                       /* what a supply box adds (STATS v2: open, +4 for now) */

/* One missile (STATS v2): 750 hit + 350 blast = 1100 on a direct hit, durable parts take the full amount (0.5.7, user 12-17: "small damage increase": was 650 + 300 = 950, +15 %). */
#define MS_HIT 800                         /* 0.6.0 (user 12-18: "a bit more damage"): was 750 */
#define MS_HIT_DURABLE 800
#define MS_HIT_AP 6u                       /* pierces tank armour */
#define MS_BLAST 600                       /* 1.0.5 (user 12-21: "more damage towards the splash area", then "make it 600 splash"): was 400 (0.6.0), 350 before */
#define MS_BLAST_DURABLE 600
#define MS_BLAST_AP 4u                     /* heavy */
#define MS_BLAST_INNER 3.0f                /* full damage to here (m); 0.6.0 ("a bigger splash area"): was 2 */
#define MS_BLAST_OUTER 8.0f                /* none past here; 0.6.0: was 6 */
#define MS_BLAST_DYNAMITE 1                /* 0.6.0 (user 12-18: "demolition force like the dynamite"): the blast's damage row is a copy of the TED-63 Dynamite detonation's (its demolition, stagger and push), with our damage and AP on top; 0: the Recoilless impact's */

/* Flight. Metres, seconds, degrees. */
#define MS_MISSILE_PACKAGE 0x6CA87637EAEB5923ull  /* 1.1.0: the Recoilless Rifle's: what our missile and its blast look like (HellForge's references) */
#define MS_LAUNCH_FX "cookie/mini-silo/launch_fx"  /* 1.1.2: our copy of the Recoilless rocket's glow, in MS_MISSILE_PACKAGE (hellforge-data.json): not double width at birth, softer start */
#define MS_STREAK 2.5f                     /* 1.1.2: metres of streak behind it in full flight, as the game's rocket has (250 m/s x 0.01 s) */
#define MS_SPEED 52.5f                     /* m/s (0.5.7, user 12-17: "slow the rocket down 25%": was 70) */
#define MS_LIFE 30.0f                      /* seconds before it gives up (1.6 km at 52.5 m/s: "as far as the laser touches") */
#define MS_LAUNCH_UP 0.75f                 /* no pack node 13 to read: this high over the pack's root (0.1.x) */
#define MS_TUBE_CLEAR 0.12f                /* 0.3.0: a missile starts this far over its tube's mouth */
#define MS_CLIMB 8.0f                      /* straight up this far before it turns; 0.4.0 (user 12-17 picked the HOT LAUNCH clip): 15 -> 8 */
#define MS_CLIMB_NEAR 15.0f                /* ... but a mark nearer than MS_NEAR_FLAT (flat): the old 15 m, room to turn down onto it */
#define MS_NEAR_FLAT 25.0f
#define MS_HOT_LAUNCH 1                    /* 0.4.0: the motor lights in the tube: it leaves at MS_SPEED_START and speeds up to MS_SPEED over MS_BOOST_TIME (0: MS_SPEED at once) */
#define MS_SPEED_START 20.0f               /* m/s out of the tube */
#define MS_BOOST_TIME 0.35f                /* seconds to full speed (8 m climbed in ~0.23 s) */
#define MS_TUBE_FLASH 1                    /* 0.4.0: each launch sets off a harmless flash + soot puff at the tube mouth (the Commando's backblast, the same all-zero damage row) */
#define MS_VENT_FLASH 1                    /* 0.5.8 (play 12-18: "backblast of the rockets should be under the pack ... exhaust ports down so its not so blinding on the camera"): the launch flash leaves from two exhaust ports under the pack (left, right, in turn), not the tube mouth; 0: the tube mouth (0.4.0) */
#define MS_VENT_X 0.10f                    /* the ports, in the pack's frame (node 13: x across, y away from your back, z up; its underside is at z -0.349) */
#define MS_VENT_Y 0.20f
#define MS_VENT_Z -0.40f
/* 0.5.0 Silo-style seeker (the game's SeekingMissileComponentData has these same knobs: minimum / preferred speed, acceleration,
 * a turn rate blended from "at the blend angle" to "aligned"). Play 12-17: near marks fell 10-18 m off: at a fixed 70 m/s the turn was
 * 13 m wide. Now it slows and turns sharp while far off its line, and runs fast and steady once on it. */
#define MS_TURN 360.0f                     /* degrees a second while MS_BLEND_ANGLE or more off its line ... */
#define MS_TURN_ALIGNED 150.0f             /* ... and this once on it */
#define MS_BLEND_ANGLE 60.0f
#define MS_SPEED_TURN 30.0f                /* m/s while far off its line (MS_SPEED once on it) */
#define MS_ACCEL 90.0f                     /* m/s a second, speeding up or slowing down */
#define MS_LOFT_K 1.2f                     /* top attack: it flies at a point this many metres over the mark per metre still to go flat ... */
#define MS_LOFT_MAX 35.0f                  /* ... at most this high: it comes down onto the mark from above (70-89 deg in the flight test) */
#define MS_LOFT_FLOOR 0.7f                 /* revision 12-17: a mark on a surface facing up at least this much (45 deg slope) gets the whole loft ... */
#define MS_LOFT_WALL 0.3f                  /* ... one facing up this little or less (a wall, a door, a vent) none: the missile flies straight in */
/* MS_MIN_RANGE: gone in 0.5.0 (user 12-17: "ditch the safety lock on range completely") */
#define MS_GAME_AIM 1                      /* 0.5.0: the laser aims as the Solo Silo's does: from the pointer toward the Helldiver's own aim point (0: the camera ray) */
#define MS_LASER_WHILE_AIMING 1            /* 0.3.3 (play 12-16: "laser pointer is on all the time"): beam + dot only while you aim (right mouse button held); 0: always */
#define MS_LASER_ON_CLICK 1                /* 0.5.8 (play 12-18: "laser is always on, i only want it on when clicking"): beam + dot only while fire (left mouse) is held; 0: also while aiming */
#define MS_KEEP_ON_SWITCH 1                /* 0.3.3 (play 12-16: "keeps dropping"): our pointer record's WeaponData +0x1CC (the Silo remote's 'thrown away when put down') -> 0 */
#define MS_FIRST_PERSON 1                  /* 0.3.3 (play 12-16: "cant go first person with the pointer"): our pointer record may aim down sights (Wieldable allow_ads 1) */
#define MS_NO_STOCK_OPTIC 1                /* 1.0.1 (play 12-19: "old solo silo scope is there"): our pointer record spawns no optic unit at attach_optic
                                           * (WeaponCustomization +0x78) and no default optic attachment (slot 2): the Silo remote's ring scope
                                           * was drawn over our slim pod + frameless glass (round-12 concept) */
#define MS_SKY_JUMP 1000.0f                /* a laser point this far from the mark and not 100 m lower: the skyline, ignored */

/* The pointer */
#define MS_M1_EVERY 0.4f                   /* M1: one missile a press, at most this often (1.0.2, user 12-19: "faster firerate", picked 0.4; was 0.8) */
#define MS_M2_EVERY 0.2f                   /* M2: every missile left, this far apart ... */
#define MS_C4_DETONATOR 0x51F50D6321F52F3Dull   /* 0.5.2: the C4 Charge Detonator (pickup/v1/c4-charge-detonator): its weapon-menu setup is copied */
#define MS_MENU_FROM_C4 1                  /* 0.5.2: 1 copy the detonator's fire modes / functions onto our pointer; 0 keep 0.3.0's */
#define MS_MENU_ICONS 1                    /* 0.5.3: 1 our pointer's weapon-menu entries get the icons below (AbilityWeapon +0x18 / +0x40) */
#define MS_ICON_M1 0x21D1E8DBE1D68D92ULL        /* 0.5.9: our own icon (icon session, picked 12-18), Guided: missile on a dashed curve at a reticle: cookie/minisilo/icons/mode_guided */
#define MS_ICON_M2 0xFC68284E0B293A0AULL        /* 0.5.9: our own icon (icon session, picked 12-18), Salvo: 4 missiles in a V at a reticle: cookie/minisilo/icons/mode_salvo */
#define MS_MENU_NAMES 1                    /* 0.5.5: 1 our pointer's menu entries get the names below (our own text ids, ms_text.h) */
#define MS_TXT_M1 "Guided"                 /* 0.5.5: the weapon menu's name for fire mode 1 (0.5.8: no "M1", user) */
#define MS_TXT_M2 "Salvo"                  /* 0.5.5: ... and for fire mode 2 */
#define MS_LOCK_ENEMY 1                    /* 0.5.5: 1 a dot on an enemy locks the missile (or M2's rectangle) onto that enemy: it follows it */
#define MS_LOCK_R 5.0f                     /* 0.5.5: when the hit's unit does not match: the nearest enemy whose centre is this close (m) to the dot */
#define MS_LEAD_MAX 1.0f                   /* 0.5.6: a locked missile aims ahead of a moving enemy by its speed x the time to it, at most this long (s); 0 off */
#define MS_COAST_R 2.5f                    /* review 0.5.1: this close to its point a missile stops steering and flies straight on (never circles) */
#define MS_LOCK_SINK 0.6f                  /* 1.0.4: a locked point sinks this far into the enemy (toward its root, at most half way): the dot is on its skin */
#define MS_AIM_BLOCKED 2.0f                /* review 0.5.1: the pointer's dot this much short of the aim point = its line is blocked near you: the crosshair's point */
#define MS_M2_SCATTER 1.5f                 /* ... each onto a random point this far (radius, m) round the mark it locked; 0.5.1, was a 1.2 m ring */
#define MS_M2_COLS 4                       /* 0.5.4: M2 lands on a rectangle: this many across your line of fire ... */
#define MS_M2_ROWS 3                       /* ... this many deep along it (4 x 3 = the 12 missiles) ... */
#define MS_M2_GAP 2.5f                     /* ... this far apart (m): 7.5 m wide, 5 m deep */
#define MS_PRESS_MERGE_MS 400              /* the ability's start and the laser coming on within this: one press */
#define MS_MARK_WAIT_MS 1500               /* a press whose laser marks nothing in this long fires nothing */
