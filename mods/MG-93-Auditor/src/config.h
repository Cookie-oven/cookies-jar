/* MG-93 Auditor, guidance TEST build: the numbers worth tuning. Design: port\smart-lmg-model\DESIGN.md (version 6). */
#pragma once

/* Stratagem */
#define AD_TITLE "Auditor"
#define AD_DESIGNATION "MG-93"
#define AD_CODE "DRDDDR"     /* free among our mods (Hydra DRDDUR, Flak DRDDRR, Leadwall DRDDLL, Impaler DRDDLR, Optical Arms
                              * DRDDRU / DRDDUL / DRDDLU, ...); the vanilla list is not checked: the log says if it is refused */
#define AD_COOLDOWN 480.0f   /* seconds, as the MG-206's support weapons; a test may lower it */
#define NEW_HEADING_NAME "cookie:new_stratagems"   /* the shared "New Stratagems" heading: identical in every mod that registers it */
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10
#define AD_ORDER 11          /* 0.2.3: 7 -> 11 (7 is the Cerberus's; a shared place hid the Throughline, 12-16). Flak 1, Impaler 2, Thresher 3, Leadwall 4, Avenger 5, Hydra 6, Cerberus 7, Backtalk 8, EXO-K 9, Backhand 10, Mini-Silo 12, Throughline 13 */
#define AD_OWN_ICONS 1       /* icons session 12-15 (C1): call-in, drop marker, HUD strip; 0: the MG-206's */
#define AD_OWN_MODEL 1       /* 0.2.0: the gun wears our model (cookie/auditor/gun, port\smart-lmg-model\game\build_auditor.py); 0: the MG-206's */
#define AD_DRUM 1            /* 0.2.0: the drum empties as you fire (ad_drive.h); 0: it stays full */
#define AD_NO_CROSSHAIR 1    /* 0.2.1: our weapon record's crosshair type -> 1 ("never": proven on the P-11 by the Homing Stim, user-confirmed) */
#define AD_NO_STOCK_OPTIC 1  /* 0.2.1: the MG-206's scope (default attachment, slot 2) is taken off; no optic to pick in the menus */
#define AD_HIP_HOLD 1        /* 0.2.1: the Maxigun's grip (hip hold) and hand offsets on our own Equipment record (ad_equip.h); 0: the MG-206's */
#define AD_STOW_MAXIGUN 1    /* 0.2.1: on the back where and how the Maxigun hangs (user: "too low", "sticks out"); 0: the MG-206's */
#define AD_SMOOTH_RELOAD 1   /* 0.2.2: longer blends into the kneeling MG reload and back while the Auditor is in your hands (ad_reload.h); 0: the game's 0.2 s */
#define AD_HIDE_STOCK_MAG 1  /* 0.2.0: the MG-206's magazine unit is swapped for a copy that draws nothing (when it is one we made a copy of) */
#define AD_GAME_BUILD "25480438"   /* the projectile pool, the cameras and the raycast are read only on this build */

/* The gun (DESIGN: USER 200 rounds, 2 magazines; slow-ish fire) */
#define AD_CAPACITY 200u
#define AD_SPARE_MAGS 1u     /* one in the gun, one spare (USER "2 mags"); the spare-magazine fields are "unverified" in the SDK: logged */
#define AD_RPM 300.0f        /* its only fire rate (the MG-206: a choice of 450 / 600 / 750) */

/* The round: our own copy of the JAR-5 Dominator's (row 177), with our own damage and blast */
#define AD_SPEED0 120.0f     /* m/s as it leaves the barrel (the row's speed) */
#define AD_BOOST 1           /* 1: our rounds speed up in flight (the jet), written into the game's projectile pool. UNTESTED:
                              * our rockets only ever turned. The log says what speed the next update reads back */
#define AD_SPEED_MAX 350.0f  /* m/s at full burn */
#define AD_ACCEL 900.0f      /* m/s each second: 120 -> 350 in about 0.25 s */
#define AD_LIFE 2.5f         /* seconds a round flies before it expires (400 m takes about 1.2 s) */
#define AD_DIRECT_DMG 100    /* direct hit, standard / durable, AP (MG-206: 150 / 35, AP4). 0.4.5: 150 / 60 -> 100 / 40 (user 12-18 "damage kinda crazy", blast back on top) */
#define AD_DIRECT_DUR 25     /* 0.5.5 (user 12-21: "lower damage to structures so it takes longer"): 40 -> 25; nests / spewers are 2,500 HP, 100 % durable: 25 + 10 a round = ~72 rounds, the MG-206 pace (35) */
#define AD_DIRECT_AP 4u
#define AD_BLAST_DMG 40      /* the contact blast (base: the P-33 Missile Pistol's). 0.2.1: 60 -> 40 (user "a little too powerful") */
#define AD_BLAST_DUR 10      /* 0.2.1: 40 -> 25; 0.5.5: 25 -> 10 (structures) */
#define AD_DEMOLITION 0u     /* 0.5.5 (user 12-21: "no holes / fabs"): demolition force of the bullet and its blast (was inherited: Dominator / P-33 blast); holes and fabricator vents need 20 explosive */
#define AD_BLAST_FULL 0.4f   /* m of full damage (0.2.1: 0.5 -> 0.4) */
#define AD_BLAST_GONE 1.2f   /* m where it is gone (0.2.1: 1.5 -> 1.2) */
#define AD_BLAST_AP 3u

/* Steering (simulated in port\smart-lmg-model\sim_round.py: 100 % from 10 to 400 m in the open) */
#define AD_TURN 720.0f       /* degrees a second. 0.2.1: 360 -> 720 (play 12-16: rounds circled targets far off the barrel line) */
#define AD_SPEED_MIN 30.0f   /* 0.2.1: a round with its target far to the side brakes, down to this, so its turning circle passes through
                              * the target (sim_wide.py: 0-30 % -> 100 % of hits within 40 m at 30-120 deg off the line) */
#define AD_BRAKE 3000.0f     /* m/s each second it may lose */
#define AD_REACH 0.8f        /* margin on that circle */
#define AD_RECOIL 0.125f /* 0.4.0 (play 12-16: "gun still too bouncy when shooting"; 0.3.1 0.25, 0.2.4 0.5) */
#define AD_DRIFT_CAP 0.25f       /* 0.4.0: drift at most this much of the Maxigun's (0.3.1: half) */
#define AD_ZERO_RECOIL 1         /* 0.4.3 (play 12-17: "the gun model in the helldivers hands bounces up and down when shooting", 4th time after 1/2, 1/4, 1/8): every
                                  * recoil value 0 (drift, climb, multipliers): each shot's aim kick lifts the arms at the hip. Still bouncing after this = not recoil */
#define AD_NO_ARM_KICK 1         /* 0.4.4 (play 12-17: "gun still bounced up and down when firing" with recoil 0.01 and every camera shake off): the Helldiver's
                                  * machine layer 24 blends 4-6 kick clips onto the arms by variable 10 'recoil_amount' (animlab: the only states reading it),
                                  * which the game sets each shot whatever the gun's recoil. Held at 0 each frame, before the scene update, while the Auditor is held */
#define AD_STEADY_HOLD 0         /* 0.5.1 OFF (play 12-19: "it gets stuck sometimes when im not aiming and just walking or running": layer 3 stayed in 59 after bursts; the bounce was the layer-12 fire clip, fixed in 0.5.0) WAS 1: 0.4.5 (play 12-18: "shooting animation is still TOO BOUNCY"): THE bounce = layer 3 leaving aim_high (59, raised hip pose)
                                  * for the empty state 67 on every burst and back, 1.0 s blends each way (0.4.4 hand probe L3 +96290 <-> +98E08). In our
                                  * machine copy exit_aim_high / exit_aim_hip stay in aim_high (standing 59, crouched 0): ad_reload_patch.h kAdSmSteady.
                                  * 0.4.6 CORRECTION: 59 is the FIRING pose (fire -> aim_high), 67 the carry: the gun rises on the first burst (0.25 s,
                                  * was 1.0 s) and then stays up; it drops back only through crouch / prone / dodge / holster */
/* 0.4.7 (play 12-18: "dropped mag doesnt act like any other dropped mag, it jitter and moves as the player moves"): the spent drum is a
 * real dropped object. Data: the MG-206's spent-casing effect copied as cookie/auditor/drum_drop_fx, throwing our drum shell
 * (cookie/auditor/drum_drop, the gun's own paint) instead of a casing. 0.4.8: that unit is no longer HellForge's glTF model (played 12-18:
 * nothing showed; skinned layout suspected) but built by build_auditor.py drum_drop_unit() on the GL-28 casing's plain layout, as Flak's casing. Code: where the drum leaves the gun, a
 * harmless carrier round (no damage, no blast, 0.05 s) is fired; its spawn effect is that drum, which the game's particle physics
 * drops, rolls and clears like a casing. Host only: as a client (or when the spawn is refused) the old held drum shows instead. */
#define AD_DRUM_REAL 0            /* 0.4.9: off. 0.4.7 / 0.4.8 PLAYED 12-18/19: the carrier fired every time, no drum ever drew */
/* 0.4.9 (play 12-19: "issue with drum not dropping on the floor when reloading"): the spent drum is a unit of its own in the world,
 * spawned with the engine's World.spawn_unit (helldivers2.exe+0x1A7E50, HellForge's WorldSpawnUnit; Dual-Wield-2's gun 2 is made the
 * same way) from cookie/auditor/drum_unit (models/drum_unit.glb, the drum shell in the gun's paint). The code poses its root from the
 * game thread with the same fall, roll, 20 s rest and sink as before (ad_ledger.h AdSpentWorld). No gun is its parent, so nothing
 * drags it along or makes it jitter, and it stays when you switch weapons. Used again at the next reload (parked under the map
 * between). If the engine makes nothing, the old drum held on the gun shows. Local to your game (co-op players do not see it). */
#define AD_DRUM_UNIT 1
/* 0.4.9 (play 12-19: "while shooting, motion is too much up and down, it should be a little back and forth"): layer 24's body kick
 * poses play the neutral pose in our machine copy (mkreload.py kAdSmQuiet), and a probe measures the gun's motion against your body
 * per burst ('fire motion' lines) so the next change is aimed, not guessed. */
#define AD_QUIET_KICK 0          /* 0.5.0: REVERTED (0.4.9 PLAYED 12-19: "doesnt fix it at all, revert the animation change") */
#define AD_FIRE_PROBE 1
/* 0.5.0: the real cause, from 0.4.9's 'fire motion' lines (the gun went up and down once per ROUND) and the machine: layer 12 restarts the
 * MG fire clip (arms: right shoulder 12 deg up, left elbow 20) with no blend on every round. In our machine copy the fire events lead to
 * layer 12's empty state (mkreload.py kAdSmNoFire): no fire clip, the arms hold still. Only while the Auditor is in your hands. */
#define AD_NO_FIRE_CLIP 1
/* 0.5.0 (user: "it should be a little back and forth"): our own kick. The gun body (node 2, which carries 113 of its 116 nodes) slides
 * back along the barrel on every round and eases forward: AD_KICK_BACK metres, back in AD_KICK_RISE s, half way home every AD_KICK_EASE s.
 * 0 = no kick. */
#define AD_KICK_BACK 0.015f
#define AD_KICK_RISE 0.02f
#define AD_KICK_EASE 0.025f
#define AD_NODE_BODY 2
#define AD_DRUM_REAL_WAIT 0.5f   /* s: the carrier's packages may load first; past this the old held drum shows */
#define AD_DRUM_LAG_PROBE 1      /* 0.4.6: logs whether the gun moves after we place the spent drum each frame (the jitter's suspect); logs only */
#define AD_SM_VARS 0x80u         /* machine +0x80: the 54 variables (floats, in the machine data's order; DW2 reads them here) */
#define AD_VAR_RECOIL 10
#define AD_HAND_PROBE 1          /* 0.4.3 (play 12-17: "still problem with hand in first person": the hold was on, the fist still floats): logs where your left hand
                                  * really is against the gun's IK_left (gun space, cm) at the hip and in the sights, plus the IK entry's bytes; logs only */
#define AD_RACK_SHIFT 1          /* 0.4.4 (play 12-17: "still off in pod"): our rack's slots 0 / 1 (offset x y z at +0x0C/+0x10/+0x14, then degrees; the
                                  * MG-206's 0 -0.6 -0.1, turn 0 90 0, read by the 0.4.3 rack probe) moved by our gun's bulk against the MG-206's: ours sits
                                  * 0.19 m further along the muzzle (up in the pod) and 0.22 m lower in its own frame. Up: certain. Sideways: gun +z = rack +x
                                  * under a right-handed 90 deg turn about the pod's upright (if it moves the wrong way: AD_RACK_DX -0.22) */
#define AD_RACK_DY (0.02f)    /* 0.6.0 (user 12-21 screenshot: centred now, "higher up so the butt isnt in the ground"): -0.10 -> +0.02 (+12 cm; the muzzle had ~18 cm left under the panel top). 0.5.9 (user 12-21 "prop it a bit higher"): -0.186 -> -0.10 (+8 cm). Was: only the barrel axis (certain): our gun 0.48 m longer than the HMG, centred on its length = 0.19 m lower than the vanilla spot ("high" in 0.4.3) */
#define AD_RACK_DX (0.0f)     /* 0.5.8 (user 12-21 "check again with vanilla position of the hmg"): sideways off; history: vanilla spot (0.4.3) = gun VISIBLE "left / high"; x +0.22..+0.35 and z moves hid it inside the pod (turn direction guess was wrong) */
#define AD_RACK_DZ (0.25f)      /* 0.5.9: 0.5.8 photo (Throughline shot-009, 12-21 20:19:38) = gun VISIBLE in front of the panel at its LEFT edge. Slot x = depth (x +0.22..0.35 hid it behind the panel), so z = sideways: +0.25 to centre it (sign unproven: if it goes further left, -0.25) CONFIRMED 12-21: centred (+z right) */
#define AD_RACK_PROBE 1          /* 0.4.3: logs the pod rack records (ours, MG-206, Maxigun) to find where the gun sits in the pod; logs only */
#define AD_CASELESS 1            /* 0.4.3 (user 12-17 "Caseless, no casings", as picked 12-15): no casings, no links, no casing sound (the Cerberus' way) */
#define AD_NO_RICOCHET 1         /* 0.4.3 (user 12-17 "Never bounce off"): our round never ricochets; arming distance 0 too (an unarmed round bounces anyway) */
#define AD_RAW_SHOT_SHAKES 72u   /* ProjectileWeapon +72 / +80 / +88: the camera shakes played ONE per shot (world / shooter / holder state 6; game.dll+0x6150F3..
                                  * 0x61518D, build 25480438; 0 = none, each tested before use). Cerberus' finding (cerberus.c RAW_SHOT_SHAKES) */
#define AD_NO_FIRE_SHAKE 1       /* 0.4.0: no camera shake while firing (ProjectileWeapon +0x120, unverified field) */
#define AD_PROBE_WIELDABLE 1     /* 0.4.0: log which entities have a Wieldable record (first person off needs one), logs only */
#define AD_FOLD_HANDLE 1        /* 0.4.1: the front handle folds down along the drum when the Auditor leaves your hands (0: always out) */
#define AD_RECOIL_OLD 0.5f       /* 0.2.4 (play 12-16: "shooting is too violent in animation"): the MG-206's recoil (drift + climb) times this, own record only */
#define AD_OWN_RELOAD 1         /* 0.4.0: the reload plays our kneel clips (animations/reload.json on our rig copy; arms hold the gun clear of the ground) when loaded */
#define AD_HOLD_R_HIP 1         /* 0.4.0 (play 12-16: "still problem when holding R"): in our copy of the Helldiver's machine, idle 585's link into the
                                  * weapon-menu pose 429 points back at 585: the menu opens, the body stays in the hip hold, the hand on the gun */
#define AD_NO_ADS 1             /* 0.3.1 (user 12-16: "we can just disable first person"): our own Wieldable record says no aiming down sights; 0: the game's */
#define AD_FIRE_MOTION_NONE 1   /* 0.3.1: no per-shot firing motion at all (fire_ability 0 = "none", SDK); 0: the Maxigun's 2708 */
#define AD_IMPACT_BLAST 1       /* 0.4.5 (user 12-18: "explosion visual and sounds are completely off, i want them bringed back"): ON again, the Bolt Pistol pop (AD_BOLT_BLAST). WAS 0: 0.3.1 (play 12-16: "dirt impact explosion is too much", user picked "Bullet impact only"): the round hits like a heavy MG round, no explosion; 1: our blast as before */
#define AD_JET_TRAIL 1       /* 0.2.7 ("bullets should have a jet trail"): our round flies with the P-33 missile's flight + main effects (its jet and smoke) */
#define AD_SMALL_FLASH 1     /* 0.2.7 ("muzzle flash can be smaller and work better with our side exhausts"): the JAR-5 Dominator's gyrojet flash and shockwave instead of the MG-206's */
#define AD_FP_GRIP 1         /* 0.4.2 ON again (play 12-17, first person: "the hand"): the hand spot is the leaned handle now (0.4.1, arm clear of the body), so holding it there always is safe; 0.4.0: OFF (play 12-16: "front facing arm clips through the body"): IK_left back to the Maxigun hold's own spot, where the new handle goes; 0.2.6 ("first person still has weird grip", "make it work with our model"): left-hand IK held on our grip while aiming (ad_ikgrip.h) */
#define AD_MAXIGUN_KICK 1    /* 0.2.5 (0.2.4 played: "gun moves too much while shooting"): the Maxigun's firing motion (2708, made for this hip hold) instead of the MG-206's shoulder kick (2675), and the Maxigun's drift (20 20 vs our 25 40); climb stays the MG-206's x AD_RECOIL */
#define AD_SMALL_DUST 1      /* 0.5.2 (user 12-19: "bullet explosion dust cloud could be smaller"): the blast draws our copy of the Bolt Pistol pop,
                              * cookie/auditor/blast_fx, with its two dust systems (smoke puff + billowing cloud) at a quarter size (0.5.2: half); flash, ring and light
                              * stay. Scale: port\smart-lmg-model\dust\dust_fx.py DUST. 0: the game's pop */
#define AD_BOLT_BLAST 1      /* 0.2.4 ("explosion effect and sound are too much"): the blast looks and sounds like the P/40-K Bolt Pistol's pop, not the P-33 missile's; our own damage stays */
#define AD_ARM 2.0f          /* metres flown before it steers */
#define AD_AIM_HEIGHT 0.8f   /* metres above the target's root (fallback when the enemy has none of the nodes below; big ones: AD_AIM_BIG) */
#define AD_AIM_BIG 1.4f
#define AD_AIM_BY_BODY 1     /* 0.4.4 (play 12-17: "cases where locked on targets get missed, bullet goes under the enemy"; 12 locked rounds ended on the
                              * ground 2-10 m from their target): the aim point from the enemy's own skeleton, 3/4 of the way from its root up to its
                              * head (or neck; a chest / spine node as it is), 0.5-3 m above the root, so it scales with the enemy and its stance */
#define AD_LIFE_MS 6000u     /* a tracked round is forgotten after this */

/* Bending round trees, rocks and walls (dodge.h; USER: "i want that tracking rocket/bullets can go around objects") */
#define AD_DODGE 1           /* 0: straight at the target, as the Hydra */
#define AD_LOOK 35.0f        /* metres a round looks ahead along its line to the target */
#define AD_CASTS 32          /* casts in one update for all rounds together (the Hydra's 24 a scan are proven in play) */

/* The lock: ONE target, super fast (USER), always on while the gun is in hand (it is carried at the hip: no sight) */
#define AD_LOCK_S 0.05f      /* seconds to lock */
#define AD_LOCK_HALF_W 120.0f /* where a lock is TAKEN, either side of the screen's centre (units of a 1080-high screen): 240 x 180 (0.4.5, user 12-18 "bigger lock on area": x1.5 of 160 x 120) */
#define AD_LOCK_HALF_H 90.0f
#define AD_KEEP_HALF_W 300.0f   /* where a held lock is KEPT (0.4.5: 220 x 160 -> 300 x 220, still wider than the lock area) */
#define AD_KEEP_HALF_H 220.0f
#define AD_SWITCH 15.0f      /* another enemy takes the lock once it is this much nearer the centre */
#define AD_GRACE_S 0.15f     /* a lock out of the keep zone is held this long */
#define AD_RANGE 400.0f      /* metres */
#define AD_CAM_M 6.0f        /* a game camera this near the gun, looking along it, is the one we aim with */
#define AD_LOS 1             /* no lock through terrain (the game's raycast) */
#define AD_LOS_MARGIN 1.0f

/* The marker: green M4 chevron (port\smart-lmg-model\sketch\R1_sheet_marker.png), about 40 % of the Backtalk's */
#define AD_MARK_R 8.0f       /* half width of the chevron, units of 1080 (0.4.5: 11 -> 16; 0.4.8, user 12-18 "lock on marks got bigger ... i want them smaller than they were": 8) */
#define AD_HUD_MENU_HIDE 1   /* 0.4.5: the lock HUD hides while a menu is up (mouse cursor showing) or the game is not in front */
#define AD_RED_FRAME 1       /* 0.6.7 (Cookie 12-27): while the gun does not point along the camera the frame is red, with a circle where the gun points (ad_frame.h); 0: it hides, as before */
#define AD_RED_HOLD_S 0.08f  /* out for less than this: the last good frame stays (no flicker) */
#define AD_RED_LINGER_S 1.5f /* neither aiming nor firing: red this long after gun and camera last agreed, then hidden */
#define AD_GUN_R 7.0f        /* the circle, units of 1080 */
#define AD_FRAME_ARM 9.0f    /* the lock area's corner marks, px of 1080 (12; 0.4.5 18; 0.4.8 smaller than ever: 9). The lock AREA stays 240 x 180 (0.4.5) */

/* Our own blasts spare the shooter (the Hydra's rule) */
#define AD_SAFE_MS 1500u
#define AD_SAFE_M 4.0f
