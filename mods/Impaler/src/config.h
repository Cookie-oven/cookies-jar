/* IMP-45 Impaler: the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod). */
#pragma once

/* Stratagem */
#define IMP_TITLE "IMP-45 Impaler"        /* the rack has no name record: the title carries the designation */
#define IMP_DESIGNATION "IMP-45"
#define IMP_CODE "DRDDLR"                 /* 1 to 9 of U D L R; must not be (or start with, or be the start of) another code.
                                           * Taken by our mods: DRDDRR (Flak), DRDDUL and DRDDLU (Optical Arms). Unchecked
                                           * against the live game until the first live-check. */
#define IMP_COOLDOWN 0.0f                 /* seconds; 0: the Epoch's own */

/* The selection-screen heading our new stratagems share (Flak Cannon, Optical Arms fork). Keep these three identical in
 * every mod that registers it, or HellForge refuses the later one. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10

#define IMP_STOCK_SIGHT 0                 /* 0: the Epoch's own sight is not spawned on the gun (our model has its own); 1: it is */
#define IMP_OWN_OPTIC 2                   /* 2: the Epoch's optic attachment stays (aim + reticle), its unit swapped for our glass at spawn (0.1.4);
                                           * 1: our glass through the optics_unit field (0.1.3: drew nothing); 0: no optic (0.1.2: the aim left the sight) */
#define IMP_NO_EJECT 1                    /* 1: the magazine the reload throws away draws nothing (a fired dart is gone); 0: it is a dart */
#define IMP_NO_CHARGE_FX 1                /* 1: the Epoch's own charge particles are taken out of our gun's records; 0: only logged */
#define IMP_RODS_LEAVE 1                  /* 1: a rod leaves the pack's rack for every rod used (11 rods drawn = 11 spare; 10 at call-in: one is in the gun) */
#define IMP_CHARGE_SHOW 1                 /* 1: the charge shows on the gun: the sight's meter fills to full charge, the barrel's stage lamps run up, all blink past the overcharge */
/* 0.1.30 the charge gauges the laser way (user: "look for how the laser weapons do it"; picked L1 for the pack, N1 for the scope):
 * one screen each on the game's heat-gauge shader (the Epoch's material 6DFA768B4E2401A7, built in by build_gun.py /
 * build_backpack.py); the mod writes its fill number every frame, the shader fills the picture smoothly. */
#define IMP_GAUGE 1                       /* 1: the scope and pack screens show the charge (the old meter cells stay hidden); 0: the 0.1.29 bars */
#define IMP_GAUGE_FILL 0xC9709900u        /* the shader's fill number (WeaponHeat +184 on the laser guns) */
#define IMP_GAUGE_OVER 0x057F7BE1u        /* its OVERHEAT screen number (WeaponHeat +188) */
#define IMP_GAUGE_SCALE 1.0f              /* full = this value (UNTESTED: 1 assumed; the Home test also tries 100) */
#define IMP_GAUGE_DRAIN_S 1.2f            /* let go: the screens drain from full to empty in this long (the lasers cool down the same way) */
#define IMP_GAUGE_BLINK 0.85f             /* scope, past the overcharge: the fill flickers between full and this */
#define IMP_GAUGE_TEST 0 /* 0.1.61: off for release (was 1) */                  /* 1: Home cycles a gauge test (beeps 1..4): 1 live, 2 sweep 0..1 (3 s), 3 OVERHEAT screen on, 4 sweep 0..100 */
#define IMP_GAUGE_TEST_KEY 0x24           /* Home (the hand test is off) */
#define IMP_CHARGE_SPIN 1                 /* 1: the dart and its ring in the breech turn, faster as the charge rises */
#define IMP_OWN_SOUNDS 1                  /* 0.1.10: our WAVs (sounds\*.wav) play: charge, full charge, warning, fire, full fire, reload */
#define IMP_SOUND_VOLUME 0.8f             /* their volume, 0..1 (the game's sliders count on top of this (hd2_volume.h)) */
#define IMP_MUTE_EPOCH_SOUNDS 1           /* 1: our gun's own records lose the Epoch's firing events */
#define IMP_RAILGUN_CROSSHAIR 1           /* 1: our gun's third-person crosshair type = the RS-422 Railgun's (WeaponData +0x190, unverified; logged) */
#define IMP_CHARGE_ONE_TAKE 1            /* 1: impaler_charge_normal.wav is one continuous 6.6 s charge (take A, made for the 1.5 / 3.0 / 4.5 / 6.5 s timeline) */
#define IMP_MUTE_CHARGE_GUESS 1          /* 1: and its charge record's unnamed name-like words (the charge hum, we think; logged) */
#define IMP_HUD_ONE 1                     /* 0.1.10: like the Maxigun, the HUD shows one magazine: full with the pack on, red without; the rods are counted in the pack */
#define IMP_HUD_TEST 0                  /* 0.1.17 TEST: the key below cycles 4 ways of keeping the HUD's one magazine (beeps 1..4); logged 'HUD TEST' */
#define IMP_HUD_TEST_KEY 0x24             /* Home (taken: Insert Attach Proof, F5 Exo-K, F6 Refresh Ops, F7 Veins, F8 HellForge, F9 Sterilizer, F11 Behemoth) */
#define IMP_PACK_MIRROR 1                /* 1: the pack's own count (its HUD bar) follows the gun's spare rods */
#define IMP_ROD_MAG 1                     /* 1: the reload handles our rod; 0: the Epoch's battery */
#define IMP_GROUND_ICONS 1                /* 1: our own icons over the gun and the pack lying on the ground (marker table, hd2_ground_icon.h); 0: their bases' */
#define IMP_CABLE 1                       /* 0.1.14: the band and plug run from the pack's port to the gun's socket while you hold the gun with the pack on; 0: the plug stays parked */
#define IMP_CABLE_GATE 1                  /* 0.1.17 (user: "need to connect the cable so the gun can fire"): with the pack on, the gun fires only after
                                           * the plug's 0.7 s travel into the socket (timed from the gun coming into the hands); 0: at once */
#define IMP_CABLE_COOP 1                  /* 0.1.19: every player's cable plugs in and moves on every machine (mod channel); 0: yours only */
#define IMP_CABLE_STOWED 1                /* 0.1.59 (play 12-12: "cable doesnt stay connected when hostering the weapon"): a plugged-in gun
                                           * keeps its cable while it hangs holstered on your back (round the pack's lower corner, slack
                                           * below it: imp_logic.h ImpCabStowCurve); 0: the plug goes back to its park, as before */
#define IMP_CAB_STOW_S 0.25f              /* seconds the band takes to swing from its way round your arm to that one, and back */
#define IMP_CAB_WRAP 1                   /* 0.1.18: the band bends round the Helldiver's torso (an oval column in the pack's frame) */
#define IMP_BODY_X 0.0f                   /* the column's centre, pack frame metres (x: side, port on -x; y: -y toward the chest) */
#define IMP_BODY_Y (-0.17f)
#define IMP_BODY_A 0.21f                  /* half width (x) */
#define IMP_BODY_B 0.14f                  /* half depth (y) */
#define IMP_BODY_ZLO (-0.55f)             /* from the hips ... */
#define IMP_BODY_ZHI 0.22f                /* ... to the shoulders (above: free, over the shoulder) */
/* 0.1.24 (user: "cable should curve around the helldivers more", R2 picked from sheet_cable_routes_R123): seated, the band runs
 * from the port down round the ribs under the raised right arm and up the chest to the socket, through these points in the
 * pack's frame (x side, port on -x; -y toward the chest; z up), Hermite through them (port_cable sketch: cable_routes.py) */
#define IMP_CAB_ROUTE 1                   /* 1: route through the points below (0.1.25: O1 outside the shoulder; 0.1.24 R2 under the arm cut through the arm, rejected); 0: 0.1.23 one sagging span */
#define IMP_CAB_ROUTE_N 3
#define IMP_CAB_ROUTE_PTS {{-0.29f, 0.02f, -0.06f}, {-0.36f, -0.09f, 0.11f}, {-0.37f, -0.20f, 0.27f}}
/* 0.1.24 (user: "i want a connecting cable animation" -> picked "Helldiver's hand does it"): R plays a reach-back animation on
 * your Helldiver; the hand that comes to the pack's port takes the plug, carries it (the band paying out round the route) and
 * the plug slides into the socket when the hand gets there. No hand at the port in time: the plug flies over as before. */
#define IMP_CAB_SEAT_HOME {-0.295f, -0.195f, 0.448f}   /* 0.1.26: the socket with the gun on the shoulder (pack node 13 frame) */
#define IMP_CAB_ROUTE_NEAR 0.15f          /* the route kept whole while the socket is this close to there ... */
#define IMP_CAB_ROUTE_FAR 0.45f           /* ... and gone past this (the reload takes the gun off the shoulder) */
#define IMP_CAB_ARM 1                     /* 0.1.26: the band keeps round the outside of your right arm, live (r_shoulder, r_elbow, r_hand) */
#define IMP_ARM_R_UPPER 0.10f             /* upper arm + shoulder armour radius, with a margin (m) */
#define IMP_ARM_R_LOWER 0.07f             /* forearm radius, with a margin */
#define IMP_ARM_OFF_UPPER 0.22f           /* 0.1.29: the band's one bend point, this far out from the shoulder bone (0.1.27: 0.13, felt glued to the arm) */
#define IMP_ARM_DROP 0.06f                /* 0.1.29: ... and this far below it, so it hangs past the arm's outside */
#define IMP_CAB_SLACK 0.05f               /* 0.1.29: how far the band sags in its middle (slack) */
#define IMP_ARM_OFF_LOWER 0.10f           /* ... and from the elbow bone */
#define IMP_ARM_UP 0.35f                  /* how much "outside" leans up (0: straight out sideways) */
#define IMP_POSE_CAP 0 /* 0.1.61: off for release (was 1) */                    /* 0.1.28: log your Helldiver's skeleton 3 times (still, 0.4 s / 1.0 s into a reload) for the reach-back mock-up */
#define IMP_POSE_CAP_NODES 160            /* nodes written (the arm ends near 84; the rest is the body) */
#define IMP_REACH 1                       /* 0.1.32 (user approved the mock-up 12-05, "Build it in"): our own plug-in clip on your Helldiver
                                           * (imp_reach.h), played in the engine's bone solve; the plug follows its clock. 0: the plug flies over */
#define IMP_REACH_LOG 1                   /* 'reach:' lines (start, solves seen, stop, end) */
#define IMP_HAND_PLUG 0   /* 0.1.28: off (the game's reload animations keep the hands in front, 0.56 m from the plug); our own reach-back clip replaces it */
#define IMP_HAND_ANIM 0                   /* which animation (the TEST key below cycles them in game, 1..4 beeps):
                                           * 0 reload_recoilless, 1 reload_autocannon, 2 reload_autocannon_fast, 3 reload_mg */
#define IMP_HAND_TEST 0                   /* 1: Home cycles the animation (beeps 1..4) and the hands' path is logged ('hand:' lines). 0.1.30: off, Home is the gauge test's */
#define IMP_HAND_TEST_KEY 0x24            /* Home (IMP_HUD_TEST is 0, so it is free) */
#define IMP_HAND_GRAB_R 0.16f             /* a hand this close (m) to the parked plug takes it */
#define IMP_HAND_GRAB_FAR 0.35f           /* ... or one within this that turns away (its closest pass): the plug eases into it */
#define IMP_HAND_TAKE_S 0.12f             /* the plug's ease from its park into the hand */
#define IMP_HAND_SEAT_R 0.14f             /* the carried plug this close to its socket slides in */
#define IMP_HAND_GRAB_S 2.0f              /* no hand at the port by then: the plug flies over by itself */
#define IMP_HAND_MAX_S 3.0f               /* the whole connect never takes longer (then it seats) */
#define IMP_HAND_SLIDE_S 0.15f            /* the last slide into the socket */
#define IMP_PLUG_ON_R 1                 /* 0.1.18 (user: "cable shouldnt automatically connect, just like the maxigun ... needs R input
                                           * with the gun in hand"): drawn with the pack on, the gun is unplugged (no shot, no reload) until
                                           * the key below is pressed; then the plug goes in (0.7 s). Stowed, it comes out. 0: plugs in by itself */
#define IMP_PLUG_KEY 0x52                 /* R, read beside the game's own reload action (imp_key.h: any key or controller button) */
#define IMP_HUD_ICON 1                 /* 1: our own silhouette in the HUD weapon panel (own encyclopedia record +0x30, hgi_hud_set; icon session E2, 12-03); 0: the Epoch's */

/* Our own models. 0 until data/ holds the units (the gun then looks like the Epoch, the pack like the Recoilless
 * Rifle's). The user wants the first INSTALL to wear our models (2026-12-01): install only with this at 1. */
#define IMP_OWN_UNITS 1

/* The dart: a copy of the RS-422 Railgun's round with a damage row of its own. The row holds the numbers of the OVERCHARGE (4.5 s);
 * the charge record scales them down for an early release. */
#define IMP_DAMAGE 2300                   /* unarmoured, from 4.5 s on (user spec) */
#define IMP_DURABLE 2300                   /* durable parts, from 4.5 s on (user spec) */
#define IMP_AP 0                          /* armour penetration, all lanes; 0: keep the Railgun round's */
#define IMP_DEMOLITION 0                  /* 0: keep the Railgun round's */
#define IMP_STAGGER 0                     /* 0: keep */
#define IMP_PUSH 0                        /* 0: keep */
#define IMP_FIRE_STATUS 5u                /* status type: 5 = fire (the Flak's probe notes) */
#define IMP_FIRE_STRENGTH 1.0f            /* 0: no burn. Written into the first free status slot of our damage row */

/* Charge (the Epoch's WeaponCharge record; every field is "unverified" in the SDK, so the mod logs the Epoch's own
 * values before it writes ours). A time of 0 keeps the Epoch's. */
#define IMP_CHARGE_MIN_S 1.5f             /* level 1: shortest hold that fires */
#define IMP_CHARGE_FULL_S 3.0f            /* level 2: full charge */
#define IMP_CHARGE_OVER_S 4.5f            /* level 3: overcharge */
#define IMP_DAMAGE_MULT_MIN 0.45f         /* share of the top damage at the shortest hold; the game draws a straight line from here (1.5 s) to the
                                           * top (4.5 s). 0.1.58 (user 12-12 "Yes, build it"): 0.30 -> 0.45 = 1,035 / 1,668 / 2,300 at 1.5 / 3.0 / 4.5 s
                                           * (was 690 / 1,495 / 2,300: a full charge left a Bile Titan's 1,500 head on 5 health) */
#define IMP_DAMAGE_MULT_FULL 1.00f        /* at full overcharge */
#define IMP_PEN_MULT_MIN 0.0f             /* 0: keep the Epoch's */
#define IMP_PEN_MULT_FULL 0.0f

/* Overcharge: held too long, the gun goes up with the GP-20 Ultimatum's blast (user 2026-12-01: "it goes big boom ,
 * ultimatum area of effect"). */
#define IMP_CHARGE_LIMIT_S 6.5f           /* held this long, the capacitors let go (the Epoch: 3.25 s); 0: the Epoch's */
#define IMP_BLAST_WAIT_MS 150u           /* 0.1.38: a release this close to the limit is a blast only if our blast explosion comes within this */
#define IMP_BOOM_AT_LEVEL3 0              /* 1: blow up the moment stage 3 is reached (0.1.4 did: no stage 3 shot was possible) */
#define IMP_DART_SLIDE 0.17f              /* 0.1.12: metres the dart slides forward as the charge starts (seen in first person); 0.1.66: 0.12 -> 0.17, picked by the user from sketch/nail_forward.mp4 (B, +5 cm) */
#define IMP_DART_CREEP 0.06f              /* and more by full charge */
#define IMP_HEAT_SLEEVE 0                 /* 0.1.16: 0 = the dart's ring stays a ring (0.1.15 played: "an orange cylinder completely envelops
                                           * the rod and starts to blimp in and out"); 1 = 0.1.12's hot sleeve stretched over the dart */
#define IMP_HEAT_EDDY 1                   /* 0.1.17 (user picked R2 "eddy"): the dart's helical lands glow dull red -> orange -> white hot over the charge */
#define IMP_HEAT_BODY 1                   /* and the dart's body glows dark red from full charge; 0: lands only */
#define IMP_HEAT_SMOOTH 1                 /* 0.1.22 (user: "heat up animation ... smoother and nicer"): each colour sweeps rear -> tip and pushes
                                           * the one before it out; let go without firing, it cools back down the same way. 0: 0.1.17's hard switches */
#define IMP_HEAT_LEVELS 3                 /* dull red (from 0.4 s), orange (from the first stage), white hot (from full charge) */
#define IMP_HEAT_SWEEP_S 0.5f             /* seconds each colour takes to sweep the dart */
#define IMP_HEAT_BODY_S 1.0f              /* seconds the body's dark-red glow takes to spread, from full charge */
#define IMP_HEAT_COOL 2.0f                /* cooling speed after a let-go (seconds of heat lost per second: white hot to dark in ~1.8 s) */
#define IMP_HEAT_SEAMS 1                  /* 0.1.35 (user picked K3 "glowing seams"): the lands are ridges; a thin red line runs into them, widens,
                                           * orange fills them from the middle by full charge, a white-hot core grows past it (imp_seams.h);
                                           * needs the gun model built with seams (imp_fx_nodes.h has IMP_SEAM_A); 0: 0.1.22's sweeps */
#define IMP_HEAT_SOAK 1                   /* 0.1.36 (user picked R1 "Soak, love it"): past full charge the heat soaks from the seams into the whole dart:
                                           * a thin glowing skin over it (our copy of the laser heat shader, picture paint/soak_r1) spreads from the tip
                                           * back over IMP_SOAK_SPREAD_S, warming cherry -> orange -> yellow to the blast (imp_seams.h ImpSoak);
                                           * needs the gun model built with the soak (imp_fx_nodes.h has IMP_FX_HEATS).
                                           * 0.1.42 (the shader lit only the tip; user picked "Own glow shells"): the model has three lit
                                           * sleeves instead (IMP_FX_HEATC0), cherry from full charge, orange from the overcharge,
                                           * yellow-white to the blast, each rising out of the dart from the tip back (ImpSoakShells) */
#define IMP_SOAK_SPREAD_S 1.2f            /* seconds the soak takes to cover the dart, from full charge */
#define IMP_SOAK_TEST 0                   /* 1: End cycles a soak test (beeps 1..4): 1 live, 2 the soak is the mesh's second-to-last material,
                                           * 3 fill x100, 4 neutral colour 1 1 1; 'soak' log lines + photos at FULL+0.6 s, OVER, LIMIT-0.4 s */
#define IMP_SOAK_TEST_KEY 0x23            /* End */
#define IMP_SOAK_TEST_START 0            /* 0.1.39: the soak test a session starts in (0 live, 2 fill x100: is the fill too small to reach the body?) */
#define IMP_SOAK_HIDES_BODY 1            /* 0.1.38: the flat red body glow (HEATB) is hidden while the soak skin is on (it painted over it) */
#define IMP_SOAK_SHOTS 0 /* 0.1.61: off for release (was 12) */                 /* photos of the dart per session (Cookie Overlay 1.1); 0: none */
#define IMP_HEAT_REAR (-0.1305f)          /* the lands' rear and tip along the bore, metres from the dart's pivot (build_gun.py: y -0.349 .. -0.107, seams -0.112; pivot -0.2185) */
#define IMP_HEAT_TIP 0.1115f              /* used by 0.1.22's sweeps only (the old flat lands); the seam ridges end at 0.1065 and need no tip */
#define IMP_OVERLOAD 1                    /* 0.1.17 (user: "separate firing option ... overloads the backpack and explodes, ~1 s hold, different
                                           * sound, for extreme needs" + "the normal firing key"): a second fire mode in the weapon menu; in it,
                                           * holding fire blows the worn pack (Ultimatum blast, kills you), no dart leaves */
#define IMP_OVERLOAD_KEY_HOLD 1           /* 0.1.46 (user: "overload mode shouldnt need a cable or ammo check ... its meant to be a last
                                           * resort"): with OVERLOAD picked and no charge running (no rod in the gun, not plugged in), holding
                                           * IMP_OVERLOAD_KEY counts as the hold (the game in front, no mouse cursor showing = no menu, no map) */
#define IMP_OVERLOAD_KEY 0x01             /* the left mouse button (fire) */
#define IMP_OVERLOAD_BEEP_S 0.20f         /* 0.1.46 ("a more alarming sound"): the warning beep again this often through the overload hold */
#define IMP_CAB_REACH_OUT 1.8f             /* 0.1.49 (play 12-08: a melee swing takes the socket 1.21-1.28 m from the port, and the cable
                                           * dropped to its park on every swing): a cable that is on lets go only past this (m); it goes
                                           * on below 1.2 as before (impaler.c CAB_REACH). The log's 'went out to' line gives the swing's reach */
#define IMP_CAB_LOOSE 1.4f                /* 0.1.46 (play 12-07: melee made the cable loop high): the band is never longer than this x the
                                           * straight way through its points (its curve's tangents are halved until it is) */
#define IMP_OVER_BLINK_S 0.5f              /* 0.1.68 (user 12-27): OVERLOAD picked: the pack's bar blinks red, once in this many seconds (half on, half off);
                                           * fire held: solid red */
#define IMP_OVERLOAD_S 1.0f               /* seconds held in the overload mode */
#define IMP_BOLTS 1                       /* 0.1.56 (user 12-11: "custom effect, just some visual blue lightning arcs, no flashes", picked R3
                                           * "busy ladder", ice blue; the 0.1.55 Arc Thrower study is off): 14 glowing bolts of the gun model
                                           * itself (port\impaler-model\game\bolts.py) across the side slit flicker while charging
                                           * (impaler.c ChargeBolts). Glow only: no light, no particles. 0: never shown */
#define IMP_BOLT_FROM_S 0.4f              /* from this long a hold */
#define IMP_BOLT_SLOW_MS 450u             /* a bolt set's dark time is 30..99 % of this as the charge starts, shrinking to... */
#define IMP_BOLT_FAST_MS 90u              /* ... this at full charge (about 8 of the 14 bolts lit at once) */
#define IMP_BOLT_WILD_MS 40u              /* past the overcharge (about 11 lit) */
#define IMP_BOLT_ON_MIN_MS 50u            /* a set shows for 50..119 ms each time, at a new place */
#define IMP_BOLT_ON_SPAN_MS 70u
#define IMP_BOLT_FAR 3                    /* 1 time in 3 on the far side (the game camera sees the gun's right side) */
#define IMP_CHARGE_ARCS 0                 /* 0.1.54 (play 12-11 of 0.1.53: "arcs are blinding during chargeup"): OFF. The arc burst is the
                                           * Railgun's muzzle flash recoloured: its own bright light + heat haze; HellForge only recolours a
                                           * copy (brightness kept) and the 0.35 pose scale did not tame it. User picked: hunt a smaller game
                                           * effect. 0.1.53 (play 12-09: "i would love some charge particles between the rails to really emphasize
                                           * it being a dangerous thing"; user picked arcs rail to rail): while a charge is held, our arc
                                           * burst bursts small at a random spot of the gap between the rails, more often as it climbs */
#define IMP_ARC_STUDY 0                   /* 0.1.55 TEST (user 12-11: "hunt a smaller game effect", "Yes, build it"): while a charge is held,
                                           * each hold tries ONE candidate effect at the gap between the rails, in turn (hold 1 the first,
                                           * hold 7 the first again), one try every IMP_ARC_STUDY_MS from IMP_CHARGE_ARC_FROM_S. An effect
                                           * that answers the flash event is fired as the trail's are; one that does not is made (whether
                                           * make alone plays it is the question) and moved. Logged: 'arc study: hold N ...'. Let go: every
                                           * study instance still alive is moved far below the world (no destroy call is known). */
#define IMP_ARC_STUDY_PKG 0x2A9FB8F5D0576EAEull   /* packages/generated/loadout/arc_thrower (hd2q), held for the session like the De-Escalator's */
#define IMP_ARC_STUDY_N 6
#define IMP_ARC_STUDY_FX {0xBD72549EF1F5BF9Dull, 0xC43DCFB252CF5F3Eull, 0xD5A4446AB1455831ull, 0x913C622ADDEE1187ull, 0xE70B762201596806ull, 0x32DA369291EAEE9Dull}
                                          /* hd2q 12-11: 1 in the Arc Thrower's AND the Railgun's package (both guns charge); 2, 3 the Arc
                                           * Thrower's only; 4, 5, 6 shared by the Arc Thrower and the Blitzer. Left out: 6C3208B3FAB4A0B4
                                           * (22 KB, likely the arc beam) and DE1366AB5F523F7C (452 bytes) */
#define IMP_ARC_STUDY_MS 600u
#define IMP_ARC_STUDY_SLOTS 4
#define IMP_CHARGE_ARC_FROM_S 0.4f        /* the first arc after this hold (when the dart starts to glow) */
#define IMP_CHARGE_ARC_SLOW_MS 500u       /* ms between arcs at the first, shrinking evenly to ... */
#define IMP_CHARGE_ARC_FAST_MS 200u       /* ... this at full charge (3.0 s), kept to the overcharge (4.5 s) */
#define IMP_CHARGE_ARC_WILD_MS 90u        /* past the overcharge */
#define IMP_CHARGE_ARC_N 4                /* effect instances kept and used in turn */
#define IMP_CHARGE_ARC_SCALE 0.35f        /* the pose's axes scaled by this: whether the engine honours a scale for an effect is NOT known */
#define IMP_CHARGE_ARC_A 0.35f            /* the stretch of the line gun's dart -> muzzle they burst on (0 the dart's pivot, 1 the muzzle) */
#define IMP_CHARGE_ARC_B 0.95f
#define IMP_FX_ARC 1                      /* 0.1.18: the arc burst at the muzzle (our tinted copy of the Railgun's muzzle flash); 0: none, as the Epoch */
#define IMP_TRAIL 1                        /* 0.1.49 (play 12-08: "dart doesnt leave any trail nor the particles when shooting"; the photos:
                                           * flash and trail show for ONE frame, the dart flies 2000 m/s; the user picked "C normal, B
                                           * full"): our own effect instances, made the way the game makes a muzzle flash (impaler.c
                                           * Trail*), placed on the line muzzle -> hit and fired in bursts: a normal shot the molten spray
                                           * (hot tungsten, IMP_TRAIL_HOT_MS), full charge and over the arc burst (IMP_TRAIL_ARC_MS); the
                                           * same effect bursts at the muzzle for IMP_TRAIL_MUZZLE_MS. Your own shots only */
#define IMP_TRAIL_N 5                      /* instances of each effect (the most a line gets). 0.1.52 (play 12-09 of 0.1.51: "effects are good,
                                           * maybe still a bit too flashy and blinding"): 5, a 28 m shot fires about 5 effects (0.1.51: 9 or 10).
                                           * 0.1.51 ("particles on the shot are
                                           * too much, blinding in fact"; the photos: a white blob at the muzzle on a normal shot, the
                                           * whole sight whited out on a full charge): 8, was 32; about 13 effects a shot, were about 95 */
#define IMP_TRAIL_MAX_M 80.0f              /* the line is drawn this far from the muzzle at most */
#define IMP_TRAIL_STEP_M 5.0f              /* never closer together than this (0.1.52: was 3; 0.1.51: was 0.6) */
#define IMP_TRAIL_SKIP_M 8.0f              /* the line starts this far in front of the muzzle (none of it in your face; 0.1.52: was 5); a hit
                                           * closer than this + 1 m gets no line */
#define IMP_TRAIL_WAIT_MS 150u             /* no hit this long after the shot: no line (a shot into the sky) */
#define IMP_TRAIL_HOT_MS {0u}              /* 0.1.52: one burst (0.1.51 two, 0.1.49 five) */
#define IMP_TRAIL_ARC_MS {0u}
#define IMP_TRAIL_BURSTS 1
#define IMP_TRAIL_MUZZLE_MS 200u           /* the muzzle is read this long after the shot (where the line starts) */
#define IMP_TRAIL_MUZZLE_EVERY_MS 50u
#define IMP_TRAIL_MUZZLE_HOT 1             /* 0.1.51: effects of ours at the muzzle on a normal shot (were about 10: two every 50 ms) */
#define IMP_TRAIL_MUZZLE_ARC 0             /* 0.1.51: ... on a full charge: none (ten arc bursts at the muzzle whited the sight out) */
#define IMP_TRAIL_EVENT 0xF5EACFD8u        /* the event the game fires a muzzle flash with (game.dll 0x615450) */
#define IMP_MUZZLE_NAME 0x57520ABFu        /* attach_muzzle */
#define IMP_MUZZLE_NODE 23                 /* ... where the gun's unit has it (checked by name when the unit's names read) */
#define IMP_FX_MOLTEN 0                   /* 0.1.47: 0 = the Railgun round's own trail (play 12-07: no trail seen: the Eruptor's FLASH in the trail slot is a
                                           * one-time burst, and the dart is 30 m on a frame later); 1: 0.1.18's molten spray (our tinted copy of that flash) */
#define IMP_FX_FLASH_SPLIT 1              /* 0.1.47 / 0.1.48 (play 12-07: no muzzle flash seen): 1 = a shot below full charge fires the Railgun's own flash,
                                           * untouched; from full charge on our arc burst copy. 0.1.48: written into the charge record's LEVELS, which is
                                           * where a charged release takes its flash from (0.1.47 wrote muzzle_flash: never fired by a charged gun). The
                                           * shot photos are tagged rail / arc: which of the two draws tells whether our copy is at fault. 0: the arc burst always */
#define IMP_FX_FLASH_RAIL 0x1AC4839B4491CE84ull   /* the RS-422 Railgun's muzzle flash (its package is held: DART_PACKAGE) */
#define IMP_FX_LEVEL_STEP 0x18            /* the WeaponCharge record: a charge level is 24 bytes (+0 seconds, +4 projectile, +8 its flash effect) */
#define IMP_FX_LEVEL_FX 0x08
#define IMP_OVERLOAD_AMMO 1              /* 0.1.18: OVERLOAD is the reload menu's second round (Lightning Pacifier ammo switch): pick it, hold fire */
#define IMP_OVERLOAD_AMMO_VALUE 1u        /* the switch's value that means OVERLOAD (logged 'overload: gun .. ammo switch N') */
#define IMP_OWN_AMMO_TEXT 1              /* 0.1.22 (user: "proper names for the firing modes"): the reload menu's rounds get the names below;
                                          * 0: the game's STANDARD / HE texts. One language for every game language */
#define IMP_TXT_DART_NAME "Tungsten Dart"
#define IMP_TXT_DART_LABEL "TUNGSTEN DART"
#define IMP_TXT_DART_DESC "A 45 cm tungsten dart. Hold fire: 1.5 s for a shot, 3 s for a full charge, 4.5 s for an overcharge. At 6.5 s the gun decides for you."
#define IMP_TXT_OVER_NAME "Capacitor Overload"
#define IMP_TXT_OVER_LABEL "OVERLOAD"
#define IMP_TXT_OVER_DESC "Dumps the backpack's capacitors through the cable. Hold fire for 1 second and the backpack and the gun explode, with you between them. For when there is no way out."
#define IMP_AMMO_ICONS_OWN 1            /* 1: our ammo_dart / ammo_overload icons (icon session); 0: the game's firemode_single / ammo_he */
#define IMP_OVERLOAD_MODES 0             /* 0.1.18: 0 = the Epoch's own fire modes, overload mode off (0.1.17's 1 = the Railgun's 5 6 broke
                                           * the charge: auto shot at 1.5 s, full holds froze); 1: the Railgun's two modes; 2: the Epoch's + auto */
#define IMP_PACK_BLOWS 1                /* 0.1.11: the overcharge blast sets off the GP-20 Ultimatum's blast at the worn pack too, and empties it */
#define IMP_OVERCHARGE_BOOM 1             /* 0: no explosion at all */
#define IMP_LIMIT_BLOWS 1                 /* 0.1.57 (play 12-12: "backpack doesnt explode properly"): of two holds to the 6.5 s limit the game blew one
                                           * and FIRED the other (6.50 s, no blast). 1: a shot that left at the limit sets off the pack's and
                                           * the gun's blast all the same, as OVERLOAD does */
#define IMP_PACK_VANISH 1                 /* 0.1.57 (user 12-12: "Vanish from my back"): the pack that blew is not drawn any more, at once; if you
                                           * lived through it, it is taken out of the game once it comes off your back */
#define IMP_PACK_VANISH_OFF_S 1.0f        /* off the back this long (s) before it is taken */
#define IMP_PACK_HIDE_NODE 13             /* the pack unit's node every drawn part hangs under (its rest: no turn, at its parent) */
#define IMP_OVERLOAD_WRECKS 1             /* 0.1.51 (play 12-09: "in overload, explosion happens, backpack and gun stay intact which isnt the
                                           * case after they explode"): the gun and the pack that blew are taken out of the game (the
                                           * engine's RemoveEntity) once you no longer carry them (the blast drops them); 0: they stay */
#define IMP_OVERLOAD_WRECK_WAIT_S 0.75f   /* not before this long after the blast (the drop shows in the inventory about 0.5 s after) */
#define IMP_OVERLOAD_WRECK_QUIT_S 6.0f    /* still carried this long after the blast (you lived through it): left alone */
#define IMP_ARC_IMPACT 1                  /* 0.1.33 (user 12-06): the GL-52 De-Escalator's arc blast where the dart hits (its package loaded for the session); 0: none */
#define IMP_ARC_SAFE 1                    /* 0.1.44 (play 12-07: the arc blast still killed us at 8.9 m and 15 m; the photo shows its arc chain
                                           * reaching us): damage to your own Helldiver from IMP_ARC_SAFE_MS after our arc blast and within
                                           * IMP_ARC_SAFE_M of it is cancelled (HellForge's damage-before event; a stun or push may still land) */
#define IMP_ARC_SAFE_MS 1500u
#define IMP_ARC_SAFE_M 30.0f
#define IMP_ARC_ARM_M 5.0f                /* the dart arms after this many metres (the GL-52 4); 0.1.41: 5 (0 killed the shooter: the arc hurts within 3 m) */
#define IMP_ARC_NO_BOUNCE 1               /* 0.1.41: the full-charge dart never bounces (an unarmed close hit just strikes) */
#define IMP_DART_NO_BOUNCE 1              /* 0.1.52 (play 12-09: "i want it to have no deflection on shallow angles either"): the plain dart
                                           * never bounces either (its row's ricochets 1 -> 0: a flat hit strikes and sticks) */
#define IMP_STIM_PROBE 0 /* 0.1.61: off for release (was 1) */                  /* 0.1.33: log the Stim Pistol's and De-Escalator's projectile rows beside ours (the stuck-nail study) */
#define IMP_STICK_TEST 0                  /* 0.1.38 (user 12-07: "spear doesnt stick into the ground or into the enemy"): the stuck-spear study:
                                           * the Speargun's / Stim Pistol's rows logged beside ours, and their unknown words laid over our darts */
#define IMP_STICK_START 1                 /* the mode a session starts in: 0 ours, 1 the Speargun's words, 2 the Stim Pistol's */
#define IMP_STICK_TEST_KEY 0x22           /* Page Down: cycles the mode (beeps mode + 1) */
#define IMP_STICK_SPEARGUN_ROW 125u       /* HF_PROJECTILE_S11_SPEARGUN */
#define IMP_STICK_STIM_ROW 318u           /* the P-11 Stim Pistol's projectile (editor catalog) */
#define IMP_STICK_LIFE_MAX 10.0f          /* seconds: a stuck dart lives this long at most */
#define IMP_STUCK 1                       /* 0.1.43 (play 12-07: "spear doesnt remain inplanted"; 0.1.38-0.1.42 proved no projectile row makes
                                           * a round stick): the pack's 11th rod (never shown there: the pack holds 10) is drawn where your dart
                                           * hit, tip in, along the way it flew; the stick photos (IMP_STICK_SHOTS) are taken of it */
#define IMP_STUCK_S 30.0f                 /* seconds it stays (a new hit moves it); 0.1.44: 30 (play 12-07: "stays too little in the ground") */
#define IMP_STUCK_PUSH 0.50f               /* 0.1.46 (play 12-07: "model of the spear is wayy back than the impact point", photos: it hangs
                                           * in front of the wall): the game asks for the dart's blast short of the surface; the spear is
                                           * drawn this much further along the dart's way. A FIRST VALUE from the photos; the log's
                                           * 'stuck: calibration' line (a hit on an enemy) gives the measured one */
#define IMP_STUCK_SURFACE 1               /* 0.1.49 (play 12-08, the calibration lines: the dart's own hit on an enemy is 0.19-0.23 m past
                                           * the blast point, so the 0.50 m push made for walls buried the spear in enemies): when the
                                           * dart's own hit on a unit is known, the spear's tip goes IMP_STUCK_DEPTH past THAT point and
                                           * the push is not used; a hit on ground or rock keeps the push */
#define IMP_STUCK_STEADY 1                /* 0.1.49 (play 12-08: "dart jitter on the point of contact"): the spear is a node of the pack
                                           * on your back, up to 35 m from it, so the smallest error in the pack's pose is a big one out
                                           * there. The pack's own pose is brought up to the frame before it is read, the result is read
                                           * back and set again if it is off by more than IMP_STUCK_STEADY_M, and the log's
                                           * 'stuck: hit N steady' line says how much each step was off (the measure of the cause) */
#define IMP_STUCK_STEADY_M 0.002f
#define IMP_STUCK_OWN 1                   /* 0.1.50 (user 12-08, after "dart jitter on the point of contact": "Build it now"): the stuck
                                           * spear is a unit of its own, the reload's rod unit (cookie/impaler/rod) spawned once per
                                           * mission at the first hit, the way the game spawns it (the world and the resource of the game's
                                           * own rod spawns), and posed by its root in every render step: nothing of it hangs on the pack's
                                           * pose any more. The pack's spare rod is then drawn as nothing (it shows again whenever the
                                           * unit is not there: the fallback); the heat sleeves stay on the pack's nodes. 0: as 0.1.49. */
#define IMP_STUCK_OWN_BACK 0.221f         /* the rod unit's origin behind the pack rod's pivot, on the rod's axis (build_gun.py: the rod's
                                           * rear 0.351 above the pivot, ROD_BACK 0.13) */
#define IMP_STUCK_OWN_DROP 0.015f         /* the rod's axis below the unit's origin (build_gun.py ROD_DROP) */
#define IMP_STUCK_OWN_TRIES 3             /* spawns per world at most (a unit the game took away is made again) */
#define IMP_STUCK_OWN_MESH 0x5893AF56u    /* the rod unit's first mesh node (node 4; the others: 5, 9, 10, 11) */
#define IMP_STUCK_RIDE 1                  /* 0.1.45 (user: "Yes, build it"): a spear stuck in an enemy rides it: the damage event naming
                                           * what our dart hit (within IMP_STUCK_RIDE_MS and IMP_STUCK_RIDE_M of the spear's hit) gives the
                                           * unit; the spear keeps its place on that unit's nearest node (walk, turn, ragdoll); the unit gone
                                           * for IMP_STUCK_RIDE_GONE_MS: the spear goes with it. A hit on nothing alive stays where it hit. */
#define IMP_STUCK_RIDE_MS 500u
#define IMP_STUCK_RIDE_M 2.0f
#define IMP_STUCK_RIDE_GONE_MS 400u
#define IMP_STUCK_COOL_S 15.0f            /* 0.1.44: seconds it takes to cool from the limit's heat to full charge's (dark): its glow sleeves
                                           * (the pack's rod 10, cherry / orange / yellow-white) shrink back to the tip as the gun's spread out */
#define IMP_STUCK_DEPTH 0.15f             /* how far (m) its tip goes in past the hit */
#define IMP_STUCK_MIN_DIP 25.0f           /* 0.1.53 (play 12-09 of 0.1.52: "some issues with the darts shot at shallow angles on the ground",
                                           * the photo: the spear lay flat on the grass, laid along a near-level shot's line): on a hit that
                                           * is not on an enemy the spear is tipped down to at least this many degrees below level (user
                                           * picked 25), turned about where it went in, its heading kept. No raycast here, so ground and
                                           * walls are not told apart: a level shot into a wall leans 25 deg nose-down too. 0: as 0.1.52 */
#define IMP_SURF 1                        /* 0.1.59 (play 12-12: "rework on the embedded spear head when shooting"; photo: the whole spear lay
                                           * along a rock's face): the game's own raycast (Hydra's, build 25480438) finds the surface the
                                           * dart hit and which way it faces; the spear goes in there, head first. 0, or no raycast: the
                                           * blast point + IMP_STUCK_PUSH along the shot, tipped by IMP_STUCK_MIN_DIP, as before */
#define IMP_SURF_REACH 0.9f               /* metres round the blast point the surface is looked for (the game sets the blast off 0.25 m off it) */
#define IMP_SURF_OFF 0.25f
#define IMP_SURF_FAR 60.0f                /* nothing there (the dart snapped a tree, broke a crate): the next thing this far along its way */
#define IMP_SURF_DEPTH 0.18f              /* how far (m) its tip goes in, along the spear */
#define IMP_SURF_MIN_DEG 40.0f            /* it meets the surface at this angle at least (a flat hit is turned in, its heading kept):
                                           * 18 cm at 40 deg = the tip 11.5 cm under the surface, 28 cm of the spear standing out */
#define IMP_SURF_WAIT_MS 150u             /* the spear shows once the surface is known, or after this long the old way */
#define IMP_STUCK_TIP 0.105f              /* the rod's sharp tip below its pivot on its own axis (pack_LOCK_1201 rod_tip z -0.105..-0.015) */
#define IMP_STUCK_ROD 10                  /* the pack's rod it is (0..10): 10 is never shown on the pack */
#define IMP_STUCK_PARENT 14               /* the rods' parent node (build_backpack.py BODY) */
#define IMP_STUCK_MARK_BASE 181u          /* HF_EXPLOSION_DUMMY: the plain dart's hit marker (no damage, radius below); the full dart's is its arc blast */
#define IMP_STUCK_MARK_R 0.05f
#define IMP_STICK_SHOTS 0 /* 0.1.61: off for release (was 12) */                /* shots photographed (four photos each: at the shot, 0.08, 0.4 and 2.5 s after) */
#define IMP_EAR_SHOTS 0 /* 0.1.61: off for release (was 3) */                   /* 0.1.33: record the speakers (WASAPI loopback) around the first 3 charges into the session's log folder,
                                           * impaler-ear-N.wav, to prove whether the fire sound reaches Windows' output; 0: off */
#define IMP_BOOM_INNER 0.0f               /* metres; 0: the Ultimatum's own */
#define IMP_BOOM_OUTER 0.0f
#define IMP_BOOM_SHOCK 0.0f

/* Rods: one in the gun, the rest in the pack. The gun carries NO spare rods itself. */
#define IMP_NEEDS_PACK 1                  /* 1: held without the Impaler pack on your back, the gun is emptied and cannot fire
                                           * (user 2026-12-01: "Cannot fire at all"); the rod returns with the pack. 0: off */
#define IMP_GAME_FEED 0                   /* 0: the spare rods are the gun's own magazines, reloadable only with the pack worn
                                           * (0.1.1; works). 1: the game's backpack feed (did NOT reach the Epoch copy, 2026-12-01) */
#define IMP_MATE_ROD_MS 1550u              /* 0.1.63: how long a teammate's reload shows its new rod (ours: 1.53 and 1.58 s in the 12-26 log) */
#define IMP_PACK_RODS 10                  /* rods the pack holds (11 in all with the loaded one) */
#define IMP_PACK_START 10                 /* at call-in */
#define IMP_PACK_RESUPPLY 5               /* rods a supply box adds */
