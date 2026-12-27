/* PLAS-60 Throughline: the numbers worth tuning. Change, then let HellForge rebuild (next launch, or build-mod).
 * Every value is our own: the stock PLAS-45 Epoch and every other weapon keep theirs. */
#pragma once

/* Stratagem */
#define TL_TITLE "PLAS-60 Throughline"
#define TL_DESIGNATION "PLAS-60"
#define TL_CODE "DRDDRL"                  /* free among our mods (DRDDRR Flak, DRDDLR Impaler, ...); unchecked against the vanilla list */
#define TL_COOLDOWN 0.0f                  /* seconds; 0: the Epoch's own */
/* The selection-screen heading our new stratagems share. Keep these three identical in every mod that registers it. */
#define NEW_HEADING_NAME "cookie:new_stratagems"
#define NEW_HEADING_TITLE "New Stratagems"
#define NEW_HEADING_ORDER 10
#define TL_ORDER 13                        /* its own place under that heading: Flak 1, Impaler 2, Leadwall 4, ... Mini-Silo 12; never share one */

/* Charge: one number. Letting go sooner fires nothing (the Epoch fires nothing below its first level) and keeps the battery.
 * 0.1.5 (played 0.1.4: "ditch the explosion, let it be just fun"): holding is safe again, the hold limit is out of reach.
 * (0.1.4 had the Epoch's blast 0.65 s after full charge.) */
#define TL_CHARGE_S 3.0f
#define TL_HOLD_LIMIT_S 3600.0f

/* Batteries: one shot each; 1 in the gun + 3 spare (0.1.14, user 12-17: "lower ammo to only 3"; was 5); a supply box gives 2 */
#define TL_CAPACITY 1
#define TL_START_SPARE 3
#define TL_SUPPLY 2
#define TL_MAX_SPARE 3

/* The shot: our own copy of the RS-422 Railgun's round with a damage row of its own */
#define TL_DAMAGE 3000                    /* per enemy hit, the same on durable parts */
#define TL_AP 10                          /* armour penetration, every lane: "everything" */
#define TL_SPEED 2000.0f                  /* m/s */
#define TL_LIFETIME 0.2f                  /* s: 2000 x 0.2 = 400 m */

/* Pierce study (the core of the gun is unproven): four rounds that differ only in the projectile row's penetration_slowdown
 * (+0x40, unverified) take turns, one per shot; each deals a slightly different amount (3011..3014) so the damage events say
 * which one hit. The log line "SHOT n" counts the enemies each shot hit. TL_PIERCE_STUDY 0: variant 1 only. */
#define TL_PIERCE_STUDY 0   /* 0.1.7: off (0.1.6 play: all four values stop in a big body alike; the relays do the piercing) */
#define TL_VARIANTS 4
#define TL_CROSSHAIR_TYPE 4               /* 0.1.11: our weapon record's crosshair type (Epoch 14 shows through the sight; 4 = most guns'); -1 keep */
#define TL_FP_HIDE_M 0.8f                 /* 0.1.11: a game camera this near our gun = looking through the sight: no charge ring (Hydra's way) */
#define TL_HELD_GRACE_S 0.5f              /* 0.1.11: the gun counts as put away only after this long out of the hands (the held event flickers on stance changes) */
#define TL_SIG_FIRST 4000   /* 0.1.11: 4000 (user 12-17 "round it up to 4000 damage"; 0.1.7 3764, was 3011) */
#define TL_PEN_KEEP (-1.0f)               /* the Railgun round's own value */
#define TL_PEN_AMR (-2.0f)                /* the APW-1 Anti-Materiel Rifle round's value, read at load */
#define TL_PEN_VALUES {TL_PEN_KEEP, 0.0f, 1.0f, TL_PEN_AMR}

/* The look */
#define TL_BURN_COOL_S 1.5f               /* the back end glows red-hot after a shot this long ... */
#define TL_WARM_S 4.0f                    /* ... then its embers cool this long (0.1.14, node tl_warm), then soot */
/* 0.1.20 (user: the burn "looks really good in the videos ... in game it doesnt translate well"): the back end and the burnt battery
 * glow on two heat-GAUGE screens (textured crack pictures the game fills by a number): white-hot cracks burn off over TL_HEAT_HOT_S
 * (eased), the orange-red cooling cracks shrink into the battery seat over TL_HEAT_COOL_S (linear); the thrown battery's cooling
 * screen over TL_BATT_COOL_S */
#define TL_HEAT_HOT_S 1.2f
#define TL_HEAT_COOL_S 6.0f
#define TL_GAUGE_FILL 0xC9709900u         /* the heat shader's fill number (the Impaler's scope gauge, 0.1.30) */
#define TL_GAUGE_SCALE 1.0f               /* full = this value */

/* ---- 0.1.0 full build: the shot's look, the wide hit, the battery, sounds ---- */
#define TL_RANGE 400.0f          /* metres: the lance's and the round's reach */
#define TL_LANCE_SPEED 600.0f    /* m/s the lance you SEE flies (the round's hits arrive at TL_SPEED) */
#define TL_LANCE_LEN 14.0f       /* metres, as built (build_tl.py LANCE_L) */
#define TL_LANCE_W 1.9f          /* across, x the built 2.1 m: 4 m, the hit's width (user: "visuals should match") */
/* 0.1.16 (user 12-18 picked clip L28): lit, then everything collapses onto a white thread, then the thread burns out from the gun
 * to the tip. The whole look still lasts 2.25 s after the head stops, as the 0.1.4 linger did (the linger damage window is
 * HOLD + FADE, unchanged). */
#define TL_LANCE_HOLD_S 0.9f     /* once it reaches its end, the whole line stays lit (spinning) this long ... */
#define TL_LANCE_COLL_S 0.35f    /* ... then the core and both streak sets shrink onto the thread over this long ... */
#define TL_LANCE_BURN_S 1.0f     /* ... then the thread burns out, gun to tip, over this long */
#define TL_LANCE_SPIN 1.6f       /* rad/s the streaks turn while lit (the second set turns the other way, 1.3x) */
#define TL_LANCE_FADE_S (TL_LANCE_COLL_S + TL_LANCE_BURN_S)   /* the linger damage window uses HOLD + FADE (2.25 s, as before) */
#define TL_MUZZLE_X 0.07f        /* where the lance leaves the rails, gun space (metres) */
#define TL_MUZZLE_Y 0.72f
#define TL_MUZZLE_Z 0.20f
#define TL_WIDE 1                /* 1: the 4 m hit (parallel rounds round the line; host); 0: the lance's line only */
/* 0.1.25 (user 12-21: "up close hitbox seems finicky"; shot 2: an enemy in the zone took no main / side hit): they started 1.5 m AHEAD
 * of the muzzle, so anything nearer was behind them and a big bug close up swallowed their starts (a round starting inside a body
 * does not hit it). Now they start 0.5 m BEHIND the muzzle; our own shot's hits on the shooter are cancelled (OnDamagePre). */
#define TL_WIDE_AHEAD (-0.5f)    /* metres ahead of the muzzle they start (negative: behind it) */
#define TL_FX_AHEAD 1.5f         /* the plasma river (a look) still starts 1.5 m ahead: never round your head */
#define TL_RELAY 1               /* 0.1.7: relay volleys down the line, so the shot goes through big bodies (tl_fx.h RelayStart) */
#define TL_PIERCE_RANGE 125.0f   /* metres the relays reach (user 12-16: "125m"), stopped by the first wall */
#define TL_RELAY_STEP 6.0f       /* metres between relay volleys */
#define TL_RELAY_RING 6          /* rounds round each relay's centre one */
#define TL_RELAY_R 1.2f          /* their radius */
#define TL_RELAY_PER_TICK 7      /* volleys started per tick (125 m = 20 volleys in 3 ticks) */
/* 0.1.31 (user 12-21: "the initial big damage hit doesnt get the whole big hitbox"): behind a big body only the relays go on, and
 * they reached 1.2 m of the 2.0: a second ring at the full width. 0.1.33: the rounds leave all at once again (0.1.31's one ring a
 * frame spread the impacts over up to 0.2 s); the hit nearest the aim is chosen as the damage arrives (tl_fx.h PickHit). */
#define TL_PICK_NEAR 0.9f        /* m off the line: a hit this near counts at once (the centre and the 0.6 m ring) */
#define TL_PICK_MS 40u           /* a hit further out waits this long for a nearer one, then gets a round of its own */
#define TL_PICK_TRIES 3          /* rounds a held hit gets before it is let go (the enemy moved) */
#define TL_RELAY_RING2 8         /* 0.1.31: rounds of each relay's second ring (turned half a step from volley to volley) ... */
#define TL_RELAY_R2 TL_WIDE_R_EDGE   /* ... at the hit's full width */
#define TL_WIDE_INNER 6          /* 0.1.4 (user 12-16: "hitbox much bigger", picked 4 m): three rings, ~0.6 m apart on the outer one */
#define TL_WIDE_R_INNER 0.6f
#define TL_WIDE_MID 12
#define TL_WIDE_R_MID 1.2f
#define TL_WIDE_OUTER 18
#define TL_WIDE_R_OUTER 1.75f    /* 2 x 1.75 m + an enemy's own width ~ 4 m */
/* 0.1.22 (user 12-21: "the hitbox of the hit isnt as big as the outer radius of our effect"): the lance draws ~2.0 m out, the
 * outer ring was 1.75 m with 0.6 m gaps (a Dragonroach slipped through). A fourth ring AT the drawn edge, 0.52 m apart. */
#define TL_WIDE_EDGE 24
#define TL_WIDE_R_EDGE 2.0f
/* and the second phase covers the same width (its pulse was a core + 4 rounds at 0.9 m): a core + 8 / 12 / 18 at 0.7 / 1.35 / 2.0 m (tl_look.h) */
#define TL_P2_RINGS 3
#define TL_WIDE_SIG_FIRST 4010   /* the parallel and relay rounds deal 4010 .. (0.1.11: 4000 + 10; 0.1.7 3774, was 3021) */
#define TL_WIDE_LOOK 276u        /* their look: the AR-23 Liberator's small round (the lance covers them) */
#define TL_BATT_COOL_S 8.0f      /* the thrown battery's cracks glow this long */
#define TL_BATT_LIE_S 30.0f      /* it lies on the ground this long, then goes */
/* 0.1.26 (user 12-21, again: "warning epoch sound still plays"; 0.1.20's level-3-out-of-reach did not stop it; the firing events
 * are already off): the charge record's three per-level blocks (+0x08 / +0x20 / +0x38, 16 bytes each, unmapped) are logged and
 * every id-like word in them (not a small number, not a sane float) is zeroed on OUR record: the likeliest home of a
 * level-reached sound. 0: log only. */
#define TL_CHARGE_MUTE 1
#define TL_FULL_OUT_OF_REACH 1   /* 0.1.30 (played 0.1.29: "still beeps"; every Epoch sound event in the gun's data is now zeroed on ours,
                                  * so the beep is the charge logic's own): full charge (level 2) moved out of reach too, the shot fires at
                                  * level 1 (our round, x1). 0 = back to 0.1.29 */
#define TL_CHARGE_BLOCKS_ZERO 0  /* 0.1.28 (played 0.1.27: "beeps still on"): the six words 0.1.26 zeroed are in no sound bank
                                  * (hd2q scan 12-21): left alone again; TL_CHARGE_MUTE now runs tl_beep.h's sweep of the Epoch's
                                  * own 25 sound events through every weapon record of ours */
#define TL_OWN_SOUNDS 1          /* 1: our sounds (sounds\tl_*.wav), the Epoch's firing sound off on our gun */
#define TL_SOUND_VOLUME 1.0f
#define TL_SOUND_COOL_GAIN 0.6f
#define TL_SOUND_BOOP_GAIN 0.5f   /* 0.1.14: the charge-ready tone, softer, once the fresh battery is latched (user: "boop of approval") */
#define TL_SOUND_RELOAD_GAIN 0.3f /* the eject and insert clacks (user 12-16: "reload sounds are extra loud"; -10 dB) */
#define TL_NO_GUN_RELOAD 1       /* 1: our gun's reload record loses the Epoch gun's own reload animation events (its canister motion and
                                  * clacks under ours; user 12-16) and the reload lasts as long as our clip; 0: as the Epoch */
#define TL_TWO_STAGE 1           /* 0.1.16 (user 12-19): two-stage reload: the refill waits for the seated battery; a cancelled reload
                                 * after the eject leaves the gun empty and the next reload is stage B (fetch + seat, 3.5 s). 0 = one stage */
#define TL_SIDE_KICK 0           /* 0.1.16 (user 12-18: "old burnt battery should kick back like it did before"): 0 = the burnt battery
                                    kicks out BACK off the rails at frame 13 even in the side-door reload; 1 = out of the side door at 32 */
#define TL_ALWAYS_KNEEL 1        /* 0.1.8 (user 12-16: "its only a crouched reload so please adjust to that"): the Epoch's reload kneels him,
                                  * so the kneeling clip always plays (prone: none); the ground height is still logged */
#define TL_NO_BODY_RELOAD 0      /* 1 (0.1.5-0.1.7): the Helldiver's own Epoch reload events off too. 0.1.8: 0 again: those
                                  * events are what kneel him for the reload, and our kneeling clip is built on that kneel */
#define TL_RELOAD_ARMS 1         /* 1: the approved reload's arms (tl_arms.h) standing and kneeling; 0: the game's Epoch reload */
#define TL_KNEEL_BELOW 1.15f     /* metres: left shoulder over the ground below this = kneeling (0.1.7: ground by raycast; logged each reload) */
#define TL_PRONE_BELOW 0.55f     /* ... below this = prone (no reload motion: the game's own is off) */

/* 0.1.13 LANCE EFFECTS (tl_look.h). Played 0.1.12 (12-17): "more visual effects to cover up the solid nature of our beam".
 * Our damage round flies TL_SPEED (2000 m/s): a trail on it lives one frame. So harmless rounds (no damage, no blast) on
 * vanilla energy rounds wear their effects round our mesh lance, which always flies. The damage round wears TL_WIDE_LOOK
 * (the Epoch's purple burst gone). Host only (spawn_projectile). 0: the 0.1.11 look (Epoch burst + our mesh lance only). */
#define TL_LANCE_FX 1
#define TL_SCORCHER_BOLT 142u    /* the PLAS-1 Scorcher's round (our Cerberus mod's SCORCHER_BOLT) */
#define TL_RAILGUN_ROUND 186u    /* the RS-422 Railgun's round: its trail is a heat haze */
#define TL_FX_RING 3             /* Quasar bolts in a ring round the lance (plus one in its core); 0.1.14: 4 -> 6 ("more particles"); 0.1.20: 3 on the inner hit ring */
#define TL_FX_RING_R 0.6f        /* metres from the line */
/* 0.1.20 (played 0.1.19: "the sparks that linger after and deal damage have a weird effect", "the main visual beam needs more love";
 * picked: the softened cage + the plasma river): our damage rounds wear NO look (they showed as white Liberator needles); soft
 * Scorcher plasma flies with the lance in rings at the hit radii (real bloom, the mesh cannot glow softly) */
#define TL_ROUNDS_HIDDEN 1       /* 1: the shot, wide and linger rounds have no particle effects (spawn / flight effect 0, as EXO-K) */
#define TL_QUIET_ROUNDS 1        /* 1: the rounds that come after the shot make no sound (0.1.38, tl_quiet.h) */
#define TL_RIVER_MID 6           /* Scorcher plasma rounds at the middle hit ring (1.2 m) */
#define TL_RIVER_OUTER 8         /* and at the outer one (1.75 m) */
#define TL_WAKE_STEP 10.0f       /* metres between the wake's marks (a small plasma cloud at each); 0.1.26: 6 -> 10 (they live 5x longer) */
#define TL_WAKE_RANGE 100.0f     /* the wake stops here (or at the wall); 0.1.26: 150 -> 100 */
#define TL_WAKE_PER 2            /* plasma balls per cloud (0.1.22: 2 Epoch balls; 0.1.21's 3 Scorcher bolts drew as white needles) */
#define TL_WAKE_R 0.3f           /* balls this far round the cloud's centre */
#define TL_CLOUD_SPREAD 1.2f     /* 0.1.21: a cloud's centre this far (at most) off the line, inside the hit width */
#define TL_WAKE_SPEED 0.6f       /* m/s the old Scorcher fallback drifts at */
#define TL_CLOUD_LOOK 193u       /* 0.1.22 (played 0.1.21: "still reworks on the plasma clouds, softer"): the Epoch's own plasma ball's EFFECTS */
/* 0.1.23 (played 0.1.22: clouds never seen: "projectile 391 is not one HellForge's catalogue knows the packages of" = a copy of
 * 193 cannot be spawned): the cloud is a Railgun round (186, spawns fine) wearing 193's two effects, copied row to row.
 * 0.1.25 (played 0.1.24: "cloud still weird": 193's row does not read by type, the Scorcher needles stood in): the two effect
 * ids as 0.1.22's copy of 193 logged them, written in; no needle fallback (no effects = no clouds) */
#define TL_CLOUD_FX_MAIN 0x386423966E9FF9A2ull
#define TL_CLOUD_FX_TRAIL 0xA424C1FF90103592ull
#define TL_CLOUD_SPEED 0.15f     /* m/s the balls drift at: they hang (0.1.26: 0.35 -> 0.15, they live 5x longer) */
#define TL_CLOUD_LIFE_S 5.5f     /* 0.1.26 (user 12-21: "i also want the sparks to last way more, 5-6 seconds"; was 1.1) */
#define TL_WAKE_LIFE_S 1.6f      /* 0.1.21: was 0.35 s sparks */
#define TL_WAKE_GRAVITY 0.0f     /* 0.1.21: clouds do not fall */
/* 0.1.27 the PLASMA FIELD (played 0.1.26: "they look like soft balls but i dont like how they are static.. was hoping for
 * something animated"; picked: curling wisps + zaps, plus boil, surges and collapse). Replaces the 0.1.21-0.1.26 hanging clouds
 * (TL_CLOUD_SPEED / TL_CLOUD_LIFE_S above are no longer used). Spots every TL_FIELD_STEP m along the line (to TL_WAKE_RANGE or the
 * wall) light as the lance passes and live TL_FIELD_LIFE_S. Look only: the damage is the lingering pulses, unchanged.
 *   boil     each spot throws a short-lived Epoch ball every TL_BOIL_EVERY_S; it leaves at TL_WISP_SPEED, slows (drag) and
 *            floats up / sags / hangs by its kind, drawing the Epoch ball's own glowing tail = a curling wisp
 *   zaps     now and then a fast Epoch ball jumps from a spot to its neighbour (plasma crackling between them)
 *   surges   every TL_SURGE_MIN_S..MAX_S a few balls race down the line from the near end
 *   collapse each spot dies at its own time in the last TL_COLLAPSE_S, boiling thinner first */
#define TL_FIELD_STEP 8.0f
#define TL_FIELD_SPOTS 13         /* at most (100 m / 8) */
#define TL_FIELD_LIFE_S 5.5f      /* as long as the lingering damage */
#define TL_COLLAPSE_S 1.2f
#define TL_BOIL_EVERY_S 0.35f     /* each spot; ~13 spots x 0.9 / 0.35 = ~33 wisps alive at most */
#define TL_WISP_SPEED 1.6f        /* m/s out of the spot ... */
#define TL_WISP_DRAG 1.6f         /* ... slowing as it curls */
#define TL_WISP_LIFE_S 0.9f
#define TL_WISP_RISE (-0.12f)     /* gravity factors of the three wisp kinds (1.0 = normal gravity; negative floats up, unproven) */
#define TL_WISP_SAG 0.2f
#define TL_WISP_JITTER 0.5f       /* a wisp starts this far (at most) round its spot */
#define TL_ZAP_EVERY_S 0.15f      /* a chance of a zap this often ... */
#define TL_ZAP_CHANCE 0.4f        /* ... ~2.7 zaps a second */
#define TL_ZAP_SPEED 45.0f
#define TL_ZAP_LIFE_S 0.18f       /* 8 m: spot to neighbour */
#define TL_SURGE_N 0              /* 0.1.28 (played 0.1.27: "i dont like the ones that go the same way the shot went"): surges OFF */
#define TL_SURGE_SPEED 30.0f
#define TL_SURGE_MIN_S 1.1f
#define TL_SURGE_MAX_S 1.8f
#define TL_HAZE_N 3              /* heat-haze puffs off the back end after a shot (0.1.13: instead of the red-hot triangles) */
#define TL_HAZE_SPEED 1.2f       /* m/s up */
#define TL_HAZE_LIFE_S TL_BURN_COOL_S
/* 0.1.14 LINGERING BEAM (user 12-17: "beam lingers a bit, i want the lingering beam to deal damage as well be it smaller
 * damage"; "more improvements to the particles"). While the lance hangs lit and fades (TL_LANCE_HOLD_S + TL_LANCE_FADE_S after
 * it reaches its end), a small piercing pulse runs down its line every TL_LINGER_TICK_S: a core round + TL_LINGER_RING round it
 * at TL_LINGER_R, own damage row, one hit per enemy per pulse. Pulses start only after the shot's one-hit window (TL_DEDUP_MS),
 * so the shot's own hit is never taken by them. Each pulse also throws TL_CRACKLE_N plasma sparks off the line. */
#define TL_LINGER 1
#define TL_LINGER_DMG 150        /* per pulse, standard (the shot deals ~4,000) */
#define TL_LINGER_DURABLE 75     /* per pulse, durable */
#define TL_LINGER_AP 3           /* medium armour (the shot: 10) */
#define TL_LINGER_TICK_S 0.5f   /* 0.1.26: 0.3 -> 0.5 s (the pulses now run 5.5 s: up to ~1,650 to one enemy standing in it, was ~900) */
#define TL_LINGER_LAST_S 5.5f    /* 0.1.26 (user 12-21: "damage last longer as well"): pulses for at least this long, as long as the clouds live */
#define TL_LINGER_RING 4
#define TL_LINGER_R 0.9f
#define TL_CRACKLE_N 2           /* plasma clouds per pulse along the hanging line, FIRST SECOND of pulses only (0.1.26: they live 5.5 s) */
#define TL_CRACKLE_FOR_S 1.0f
/* 0.1.21 SECOND PHASE (user 12-21: 3 Chargers in a line survived one hit each; "maybe a second phase that does ~1000 damage
 * normal to fleshy bits, i dont want it to be killing tool for the hivelord"). The lingering beam's FIRST pulse is the second
 * phase: its own rows, TL_P2_HITS hits per enemy of TL_P2_DMG at medium armour (plates and heavy armour shrug it off), so up
 * to ~1,000 lands on an enemy's soft parts. The later pulses stay the small lingering damage. */
#define TL_P2 1
#define TL_P2_DMG 250            /* per hit, standard */
#define TL_P2_DURABLE 50         /* per hit, durable parts (barely) */
#define TL_P2_AP 3               /* medium armour, as the lingering pulses */
#define TL_P2_HITS 4             /* hits per enemy in the phase: 4 x 250 = ~1,000 */
#define TL_HAZE_LINE 1           /* a Railgun round rides the lance: its heat-haze trail hangs along the whole line */
