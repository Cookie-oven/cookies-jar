/* MLS-5H Hydra: the numbers worth tuning. Test values are marked; nothing here is final balance. */
#pragma once

/* Stratagem */
#define HY_TITLE "Hydra"
#define HY_DESIGNATION "MLS-5H"
#define HY_CODE "DRDDUR"     /* must not be (or start with, or be the start of) another code. In use: DRDDRR Flak, DRDDLL
                              * Leadwall, DRDDLR Impaler, DRDDRU / DRDDUL / DRDDLU Optical Arms, DLRLRR Exo, DLDRR Avenger,
                              * LRLRDUL Fire Mortar, LRLRDDR Gas Barrage. Not confirmed by the user yet. */
#define HY_COOLDOWN 150.0f   /* seconds before ship modules: all of them make it x 0.855 = 128 (0.7.6, the user: 120 showed about 1:30, wants 2:00) */

/* The shared "New Stratagems" heading: keep identical in every mod that registers it. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10
#define HY_ORDER 6           /* Flak 1, Impaler / Glaive 2, Thresher 3, Leadwall 4, Avenger 5 */

#define HY_GAME_BUILD "25480438"   /* the projectile pool and health records are read only on this build */
#define HY_CAPACITY 5u             /* rockets per launcher (the Commando has 4 and 4 fire nodes) */

/* The model (0.1.0): take A5, built by port\smart-rocket-launcher-model\game\build_hydra.py into data\c0052e5b38e18c33.patch_0 */
#define HY_OWN_MODEL 1             /* 1: our own unit, no stock sight, no laser guide; 0: the plain Commando (0.0.3) */
#define HY_UNIT "cookie/hydra/gun"
#define HY_FIFTH_NODE 876457690u         /* the unit's fifth fire node, hydra_muzzle_05 (the centre tube); the build prints it */
#define HY_FIFTH_OWN 1             /* 1: the 5th rocket leaves from HY_FIFTH_NODE (and that rocket's model goes with it);
                                    * 0: from the 1st node again, should a node this mod added not serve as a fire node */

/* The two fire modes are the weapon menu's ammo switch (hold reload): the names it shows */
#define HY_TXT_BIG_NAME "Single Target"
#define HY_TXT_BIG_LABEL "SINGLE TARGET"
#define HY_TXT_BIG_DESC "One heavy guided rocket for one big enemy. Look through the sight to lock."
#define HY_TXT_MULTI_NAME "Multi Target"
#define HY_TXT_MULTI_LABEL "MULTI TARGET"
#define HY_TXT_MULTI_DESC "One rocket that splits into five in the air, shared between your locks. For small and medium enemies."
#define HY_OWN_ICONS 1             /* 1: our own icons (icons session 12-08: stratagem + ground marker, HUD weapon panel, the two
                                    * rounds in the weapon menu); 0: the Commando's and the game's */
#ifndef HY_MINI_SDK_HOMING
#define HY_MINI_SDK_HOMING 0       /* TEST switch. 0: this mod steers the small rockets, a target each. 1: they are left to a
                                    * HellForge homing rule instead (only watched) */
#endif

/* SINGLE TARGET: one big rocket, HellForge's own homing (it takes the enemy most in line with the shot) */
#define HY_BIG_TURN 270.0f         /* degrees a second (0.5.0: 90 -> 270; turn radius = speed / turn: 127 m -> 25 m) */
#define HY_BIG_CONE 20.0f          /* half-angle it looks in */
#define HY_BIG_RANGE 300.0f
#define HY_BIG_ARM 3.0f            /* metres flown before it steers (0.7.2: 8 -> 3: a Charger 11 m away was past before it had turned) */
#define HY_AIM_HEIGHT 1.0f         /* metres above the target's root: only for what has no head and no row in kHyBody (0.7.2) */
/* 0.7.2 where a rocket aims (user: "lock on point is too low on the enemyes and it goes under"). Until 0.7.1 1 m above the root for
 * all: a Charger's legs (head 2.5 m up), the air under a Bile Titan (8.5 m). Now the enemy's own head bone, as the game moves it:
 * big ones at the head, the others HY_SMALL_SHARE of the way from the root up to it (the upper body: the sure hit). The heights are
 * from the game's own unit files (138 enemies; port/smart-rocket-launcher-model/NOTES.md). */
#define HY_AIM_BODY 1              /* 0: 1 m above the root, as until 0.7.1 */
#define HY_SMALL_SHARE 0.75f
#define HY_SNOUT_SINK 0.3f         /* metres under a "head1" bone (Chargers, Impaler, Factory Strider): their skull hangs down from it */
#define HY_AIM_MIN 0.5f            /* never lower than this above the root: a rocket coming in flat clears the ground */
#define HY_HEAD_MAX 130.0f         /* a head further than this from its root did not read (the Hive Lord's is 81 m up) */
#define HY_CLOSE_M 15.0f           /* nearer than this a rocket may turn harder, up to HY_CLOSE_TURN times: it does not slip past */
#define HY_CLOSE_TURN 3.0f

/* MULTI TARGET: the carrier flies HY_SPLIT_S seconds, then splits into HY_MINIS small rockets */
#define HY_SPLIT_S (40.0f / HY_CAR_SPEED)   /* seconds the carrier flies with no lock: 40 m (0.1.x: 70 m; user 12-09: "splits once touching the ground") */
#define HY_SPLIT_SHARE 0.45f        /* with locks it splits after this share of the way to the nearest lock, */
#define HY_SPLIT_MIN_S (16.0f / HY_CAR_SPEED)    /* within these limits: 16 m .. 120 m (0.5.0: set in metres, the speed changed) */
#define HY_SPLIT_MAX_S (120.0f / HY_CAR_SPEED)
#define HY_CAR_SPEED 120.0f        /* the carrier's speed, m/s (its row is set to it; 0.4.x logs 198..201 at 200; 0.6.0 its own) */
#define HY_MINIS 5
#define HY_FAN_DEG 24.0f           /* the small rockets leave in a fan this wide in all */
#define HY_FAN_LIFT_DEG 6.0f       /* and this much upward */
#define HY_PICK_CONE 40.0f         /* enemies inside this half-angle of the carrier's line are taken as targets */
#define HY_PICK_RANGE 200.0f
#define HY_MINI_TURN 360.0f        /* our own steering, degrees a second (0.5.0: 200 -> 360; turn radius 29 m -> 13 m) */
#define HY_MINI_ARM 3.0f           /* metres a small rocket flies before it steers */
#define HY_MINI_LIFE_MS 12000u     /* a tracked small rocket is forgotten after this */
#define HY_MINI_SDK_CONE 60.0f     /* HY_MINI_SDK_HOMING 1: that rule's cone */

/* Our own blasts spare the shooter (the Impaler's way): damage to your Helldiver within HY_SAFE_M of one of our blasts,
 * up to HY_SAFE_MS after it, is cancelled. */
#define HY_SAFE_MS 1500u
#define HY_SAFE_M 15.0f

/* 0.2.0 the lock (user 12-09: "scope just looks like a prop, no actual guided lock on system like the spear") */
#define HY_BIG_OWN 1                /* 1: this mod steers the big rocket to your first lock; no lock = it flies straight. 0: HellForge's rule (0.1.x) */
#define HY_LOCK_FIRST_S 0.5f        /* the first lock takes this long (design: 0.5 s single) */
#define HY_LOCK_NEXT_S 0.2f         /* each further one (design: 0.2 s a target) */
#define HY_LOCK_GRACE_S 0.6f        /* a lock outside the window is kept this long */
#define HY_LOCK_RANGE 300.0f
#define HY_LOCK_HALF_W 270.0f       /* the lock window either side of the screen's centre, in screen units (1080 a screen high): the sight's glass */
#define HY_LOCK_HALF_H 200.0f
#define HY_ADS_M 0.8f               /* a camera this near the launcher = looking through its sight (the eye sits 0.29 m from its root) */
#define HY_EYE_X -0.1475f           /* the eye behind the sight, in the launcher's space (game\export_hydra.py EYE) */
#define HY_EYE_Y -0.10f
#define HY_EYE_Z 0.2241f
#define HY_FIRE_RPM 40.0f           /* rounds a minute (the Commando's own: about 100). My pick, not confirmed. 0: left alone */
/* 0.3.0 (user: "i want it to have the spears crosshair and visible lock on"; the counter and dots stay: "dont hate at all") */
#define HY_SPEAR_CROSSHAIR 0        /* 0.6.2: 1 -> 0 (user: "mainly the ugly circle"): the Commando's own type 0 stays. 1: our third-person crosshair type = the FAF-14 Spear's (WeaponData +0x190, unverified; logged) */
#define HY_TRI_R 15.0f              /* a lock's triangle, centre to corner (units of 1080). Spear style: yellow while taken, green locked */
#define HY_TRI_FROM 2.2f            /* a triangle being taken starts this many times bigger and closes in */
/* 0.4.0 (user: "this should only work in M2, and make transitions between M1 and M2 if im holding right click on, which means
 * lock is already on"): SINGLE TARGET (M1) takes one lock, in HY_LOCK_FIRST_S; MULTI TARGET (M2) up to HY_LOCKS, each in
 * HY_MULTI_LOCK_S (the design: "Mode 1 0.5 s; Mode 2 0.2 s a target"). A switch while aiming keeps what is locked. */
#define HY_MULTI_LOCK_S 0.2f
/* 0.4.1: out of the sight the locks are kept this long (switching SINGLE / MULTI in the weapon menu may take you out of it);
 * a shot takes them only if fired through the sight or within HY_LOCK_FIRE_S of leaving it (hip fire later flies without) */
#define HY_LOCK_KEEP_S 1.5f
#define HY_LOCK_FIRE_S 0.4f
/* 0.5.0 (user 12-11 after the first real play: "a slower rocket, much better turn radius as well"): the rows' speeds are
 * set (0.4.x: big and carrier 200 m/s, small 100 m/s, the bases' own). Gravity is scaled with the square of the speed, so a
 * rocket that is not steered drops as much over the same distance as before. 0: a row keeps its base's speed. */
#define HY_BIG_SPEED 70.0f          /* SINGLE TARGET's big rocket (0.6.0, user: "main single target missle should be slower": 120 -> 70) */
#define HY_MINI_SPEED 80.0f         /* the five small rockets */
/* 0.5.0 (user: "lock on effects should appear in 3rd person as well"): in third person, holding the right mouse button
 * (0.7.9: or aiming with the game's own aim action, on any key or controller button: hy_aim.h) with the Hydra in hand
 * (and the game's window in front) aims: the nearest camera within HY_TP_M of the launcher that looks along it is used for the locks and the markers. Its view is wider than the sight's, so its lock window is smaller.
 * Through the sight (first person) the sight's own window is used, as before. */
#define HY_TP_LOCK 1
#define HY_TP_M 6.0f
#define HY_TP_HALF_W 420.0f        /* 0.6.0 (user: "rectangle corners should be wider apart and mark the maintains lock zone, the
                                    * inner circle should be the locking on zone"): the corners = where a lock is KEPT */
#define HY_TP_HALF_H 250.0f
#define HY_TP_LOCK_R 95.0f          /* SINGLE TARGET: where a lock is TAKEN (radius, units of 1080), as the Spear's ring was; 0.6.2: drawn
                                    * as a broken ring of our own, the game's is gone */
#define HY_TP_LOCK_R_MULTI 210.0f   /* MULTI TARGET (user: "bigger locking on area on the M2"): taken in this, drawn as the wider broken ring */
#define HY_ARC_DEG 28.0f            /* 0.6.2 the broken ring: four arcs this long, on the diagonals */
#define HY_ARC_POINTS 11
#define HY_TP_CENTRE 1              /* 0.6.2: our own small centre mark in third person. 0: none, should the game draw one for type 0 */
/* 0.7.12 (user: "you can see the gun coming back in as it regains lock capability"): aiming in third person with the launcher not
 * along the camera (no lock then), the frame stays, red, and a small circle shows where the launcher points. port/lock-frame-red/SPEC.md */
#define HY_RED_AFTER_S 0.08f        /* red once it is out for this long: the last good frame stays until then */
#define HY_GUN_R 11.0f              /* the circle, units of 1080 */
#define HY_GUN_FADE 28.0f           /* it fades over the last units to the middle */
#define HY_GUN_STILL_S 0.25f        /* back in: the launcher still for this long rests there, and the circle goes; */
#define HY_GUN_BACK_S 1.5f          /* ... and in any case this long after the red */
/* 0.6.0 MULTI TARGET top attack (user: "in M2 the main missile should go up and then split apart, smaller missiles raining
 * down onto the enemies"). Fired with locks, the carrier turns up towards a point above the locks: from the launcher,
 * HY_TOP_SHARE of the way to the locks' centre, HY_TOP_RISE of that distance above the higher of the two (within the
 * limits); it splits there and the small rockets dive onto the locks. With no lock it flies and splits as before. */
#define HY_TOP_SHARE 0.5f
#define HY_TOP_RISE 0.5f
#define HY_TOP_RISE_MIN 25.0f
#define HY_TOP_RISE_MAX 80.0f
#define HY_CAR_TURN 300.0f          /* the carrier's own steering, degrees a second */
#define HY_CAR_ARM 2.0f             /* metres it flies before it turns up */
#define HY_TOP_MAX_S 2.0f           /* the longest it flies before the split (the split gives up after 3 s) */
#define HY_TOP_DIVE 0.7f            /* a small rocket leaves this much towards its target, the rest along its fan (a burst, then the dive) */
/* 0.6.0 line of sight (user: "it locks onto enemies it doesnt have line of sight to"). Before an enemy in the window is
 * locked (or kept), the game's own raycast is cast from the camera to it, against static bodies only (terrain, rocks: the
 * game's "damage_query", closest hit). Something in between takes it out of the window, so a lock is not taken and a
 * held one drops after HY_LOCK_GRACE_S. Only on game build 25480438 (the addresses are checked once); on any other build,
 * or whenever the check cannot be made, locking is as before (through walls). */
#define HY_LOS 1
#define HY_LOS_MARGIN 1.0f          /* metres: a hit this close to the enemy (the ground at its feet) does not block */
/* 0.6.1 balance pass (user: "balance pass on damage numbers"; numbers from helldivers.wiki.gg 12-12, the rows log theirs as
 * loaded). Reference: Commando 1100 AP6 x 4, EAT-17 2000 AP6 x 2, Rocket Sentry 525 AP5 a rocket, Charger head 1200 and
 * Bile Titan head 1500 (both armour 4), tank turret 2100 (armour 5).
 * 0.6.2 (user: "a damage pass for numbers, big rocket, small rockets as well"), from the game's own health rows (build 25480438):
 *   SINGLE TARGET  one big rocket: 1500 AP6 (0.6.1: 1300; 0.7.3: 2000, see below)
 *   MULTI TARGET   five small ones: 300 (250 durable) AP4 each (0.6.1: 260 / 208) = 1500 a shot: one to a Warrior, two to a
 *                  Devastator's chest, three to a Stalker or Brood Commander; full on medium armour, two thirds on heavy
 *                  (Charger, Hulk), nothing on tanks. The groups' mode, not a second anti-tank shot
 * 0.7.3 (user: "single target rocket should do more damage", after two Charger Behemoths took two rockets each): 2000, the
 *                  EAT-17's own. One now does a Behemoth's head (1600), a Harvester's 2000 zone, a Veracitor's 1600 ones;
 *                  as before one to a Charger's head (1200), two to a tank turret or a tank's hull. A MULTI carrier that hits
 *                  something before it splits has the same row */
#define HY_BIG_DMG 2000
#define HY_BIG_DUR 2000
#define HY_MINI_DMG 300
#define HY_MINI_DUR 250
#define HY_MINI_AP 4u               /* direct, slight and large angle (the Rocket Sentry's 5); extreme stays the base's */

/* 0.6.6 (user: "single target should lock onto big things only, swarm should lock onto medium and small things only"): which
 * enemies are big is kHyBig in hydra_enemies.h. Also for the targets a carrier fired with no lock picks at its split. 0: any. */
#define HY_BY_SIZE 1
/* 0.7.0 co-op (user: "make some last optimizations and co-op integration"). 1: your machine tells the other players' Hydras
 * what your rockets follow and where your carrier splits, so they see the same rockets; as a guest your own carrier splits
 * too (until 0.6.6 only the host's did). Every player needs this same version. 0: nothing is sent or taken. */
#define HY_COOP 1
#define HY_COOP_WAIT_MS 1500        /* a word and the copy of the shot it is about find each other within this long */
#define HY_COOP_NEAR 40.0f          /* metres between the two machines' idea of where that shot began */
#define HY_COOP_RATE 24             /* messages a second taken in all (three players firing: about 4) */
/* 0.6.3 (user: "lock on sounds", "remaster some of the lock on sounds already in game", picked the Spear's): sounds\lock_*.wav.
 * A hum while a target is being locked (0.6.4: silent when there is none to lock), a hit at each lock (MULTI TARGET: a step higher each, the full one at the
 * last), the blipping tone while locked, a falling one when the last lock is lost with its target alive. Only you hear them. */
#define HY_OWN_SOUNDS 1
#define HY_SOUND_VOLUME 0.4f        /* 0..1 (0.6.3: 0.8, the user: "kinda loud"; 0.4 is 6 dB less); the game's sliders count on top of this (hd2_volume.h) */
