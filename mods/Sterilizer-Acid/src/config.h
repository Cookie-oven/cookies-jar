/* TX-41 Sterilizer acid (cookie.sterilizer-acid): tuning. The per-hit Acid Storm itself is in ../hellforge-stats.json
 * (damage.primary.status_3_type 55, strength 2.0 as the old Lua had it). */
#pragma once

/* How the acid lingers after the last hit:
 *   1  per target (NOT WORKING under HellForge 0.4.0: apply_status takes only HF_STATUS_ fire/stun/gas/slow): every enemy the Sterilizer hit gets Acid Storm re-applied every ACID_REFRESH s until
 *      ACID_LINGER s after its last hit. The status row stays the game's, so acid rain weather is untouched. Host only.
 *   2  global (default since 0.2.0; Beelzebub's Sanitiser and the old Lua's way): Acid Storm's own duration becomes ACID_LINGER while a Sterilizer is in the
 *      mission (every Acid Storm, the weather's too), back to the game's 1 s at mission end. Works on every machine.
 *   0  off: only the per-hit status from the stats file (the game's 1 s).
 *   3  per target, through the game's own status function (default since 0.5.0, gas_mark.h): every enemy the Sterilizer
 *      or the Re-Educator hit gets Acid Storm re-applied every GAS_NUMB_REFRESH s for as long as it counts as stripped
 *      (GAS_STRIP_SECONDS after its last hit). No row is changed: the acid rain's Acid Storm stays the game's 1 s. Host
 *      only, build 25480438 only; anywhere else a target keeps just the 1 s of each hit. Needs GAS_NUMB 1 (it rides on
 *      the slow's checks). */
#define ACID_MODE 3   /* 0.2.0: mode 1 cannot work, HellForge's apply_status refuses 55 (session 23ce5de7: 933 refused); 0.5.0: 3 replaces 2 */
#define ACID_LINGER 20.0f     /* modes 1 and 2: s after the last hit (mode 3 uses GAS_STRIP_SECONDS, the same 20) */
#define ACID_REFRESH 0.5f     /* s between re-applies (Acid Storm itself lasts 1 s) */
#define ACID_BUILDUP 100.0f   /* apply_status buildup per re-apply (100: as a full hit) */
#define ACID_DIAG 1           /* 1: log the first damage events after a Sterilizer is out, to check the hit matching */

/* ---- 0.3.0: the gas rework (gas_rework.h), for the Sterilizer and the Re-Educator ---------------------------------- */
#define GAS_DPS 60                /* gas damage a second from our guns, per target (0: the game's own) */
#define GAS_STRIP_SECONDS 20.0f   /* how long after our last hit a target counts as armour-stripped (= ACID_LINGER) */
#define GAS_STRIP_MULT 2.0f       /* every other hit on a stripped target deals this many times its damage */
#define GAS_NUMB 1                /* 1: keep the slow on targets our guns hit */
#define GAS_NUMB_SECONDS 30.0f    /* numb this long after our last hit (longer than the strip and the gas) */
#define GAS_NUMB_REFRESH 0.5f     /* s between re-applies of the slow, and with it the Acid Storm (lasts 1 s) and the mark; 1.0 until 0.4.0 */
#define GAS_NUMB_BUILDUP 100.0f   /* apply_status buildup per re-apply (100: as a full hit) */

/* ---- 0.6.0: our guns' gas lasts GAS_SECONDS, per target (gas_rework.h) ------------------------------------------------
 * Until 0.5.0 the stats file made gas status 43 itself last 15 s: a shared row, so the Dog Breath's gas (and anything
 * else on 43) lasted 15 s too. Now the row is the game's own again, and the mod re-applies 43 (one of HellForge's own
 * apply_status statuses) on each enemy our guns hit directly, until the row's own time is all that is left. Host only:
 * on someone else's game our guns' gas lasts the game's 10 s. */
#define GAS_KEEP 1                /* 1: keep our guns' gas on a target GAS_SECONDS after their last direct hit */
#define GAS_SECONDS 15.0f         /* in all, after the last direct hit (spray or dart; gas ticks do not count) */
#define GAS_ROW_SECONDS 10.0f     /* the game's own duration of status 43, used when the row cannot be read (stats log 2026-11-20: 10 s) */
#define GAS_KEEP_BUILDUP 100.0f   /* apply_status buildup per re-apply (100: as a full hit) */

/* ---- 0.7.0: friends are left alone (faction.h) ------------------------------------------------------------------------ */
#define GAS_FRIENDS 1             /* 1: what shares a faction bit with the Helldivers (sentries, exosuits, SEAF: expected) is not a gassed enemy */

/* ---- 0.8.0: lingering gas clouds (gas_cloud.h): a first try, to be judged in game ------------------------------------
 * Where the Sterilizer's spray keeps hitting enemies, the game is asked for one of its own gas bursts. Host only. */
#define GAS_CLOUD 1               /* 1: the Sterilizer leaves gas clouds; 0: none */
#define GAS_CLOUD_EXPLOSION 177u  /* the game's row: 177 the G-4 Gas grenade's burst (the smallest lingering gas field in
                                   * HellForge's catalogue). Others: 270 MD-8 Gas Mine, 185 Gas Mortar shell, 331 Eagle Gas
                                   * Strike, 82 Orbital Gas Strike (1 / 15 / 20 m: far too big for a gun) */
/* 0.9.0, a haze trailing the spray (the user's pick): smaller steps, more puffs. */
#define GAS_CLOUD_HITS 4          /* Sterilizer hits (its gas ticks count) on enemies, outside every live puff, before one is left */
#define GAS_CLOUD_WINDOW 2.0f     /* s: a longer pause between such hits starts the count again */
#define GAS_CLOUD_SPACING 3.5f    /* m: no new puff this close to one still counted as live (0.8.x: 6) */
#define GAS_CLOUD_SECONDS 12.0f   /* s a puff counts as live for the spacing (the game decides how long it really stays) */
#define GAS_CLOUD_GAP 0.8f        /* s at least between two puffs (0.8.x: 1.5) */
#define GAS_CLOUD_MAX 8           /* live puffs at once (at most 8; 0.8.x: 6) */
/* 0.9.0: no grenade blast. The puff is a PRIVATE copy of GAS_CLOUD_EXPLOSION (Explosives Library, our fork) without its
 * particle effect and camera shake, with a damage row of our own at GAS_CLOUD_DAMAGE_SCALE of the grenade's burst; its
 * lingering gas is the grenade's own (expected: Fire Mortar's napalm copy kept its ground fire the same way). HellForge's
 * spawn_explosion refuses private rows, so a carrier projectile of ours (a copy of GAS_CLOUD_CARRIER) is fired straight
 * down from GAS_CLOUD_DROP m above the spot and bursts into it on impact. */
#define GAS_CLOUD_QUIET_BURST 1   /* 1: the private, quiet puff; 0: the grenade's own burst through spawn_explosion (0.8.x) */
#define GAS_CLOUD_CARRIER 343u    /* the carrier: a copy of the P-35 Re-Educator's dart (small and fast; its row is ours) */
#define GAS_CLOUD_DAMAGE 449u     /* the damage row 177 deals (references.json); the copy is ours */
#define GAS_CLOUD_DAMAGE_SCALE 0.05f /* x its standard and durable damage: the burst barely hurts; the gas it leaves is the game's */
#define GAS_CLOUD_PACKAGE 0x25A04F6D9707D2CCull /* 177's package (references.json) */
#define GAS_CLOUD_KEY "cookie/sterilizer_acid/haze" /* Explosives Library key (a name: every machine gets the same id) */
#define GAS_CLOUD_DROP 1.0f       /* m above the spot the carrier starts */
#define GAS_CLOUD_LIBRARY_WAIT 45.0f /* s before the log says the quiet puff is not ready (it keeps trying) */
#define GAS_CLOUD_BLAST_FALLBACK 0 /* 1: while the quiet puff is not ready, the grenade's own burst instead; 0: no puff */
#define GAS_CLOUD_TRIES 10.0f     /* s the mod keeps asking while the burst's package loads */
#define GAS_CLOUD_POLL 0.2f       /* s between askings */
#define GAS_CLOUD_QUIET 5.0f      /* s without clouds after a refusal */
#define GAS_CLOUD_QUIET_HOST 30.0f /* the same when the refusal was "only the host" */
#define GAS_CLOUD_REEDUCATOR 0    /* 1: the Re-Educator's darts count too */
#define GAS_CLOUD_DIAG 10         /* log lines a mission about gas ticks near a cloud (who the game says dealt them) */

/* ---- 0.4.0: the mark experiment (gas_mark.h): a visible mark on the enemies our guns hit ---------------------------- */
/* ---- 0.10.0: the weakened look on every bug (gas_look.h) -------------------------------------------------------------- */
#define GAS_LOOK 1                /* 1: an enemy our guns weaken shows its faction's look below while weakened; 0 off */
#define GAS_LOOK_FACTIONS 7       /* 0.11.0, which factions: 1 Terminids, 2 Illuminate, 4 Automatons (add them up) */
#define GAS_LOOK_SECONDS 20.0f    /* how long after the last hit (the strip's own 20 s) */
#define GAS_LOOK_REEDUCATOR 1     /* 1: the Re-Educator's hits show it too */
/* The looks, per faction: three colours each, in the order of the variables named. 0.10.0 played: the bug look works.
 * Each faction's colours stand apart from its own (survey of the game's materials, _tools\enemy_bodies.py --survey):
 *   Terminids    blood_color0, blood_color1, burn_scorch. Their own blood is olive / yellow-green: RED veins + burn 0.5
 *                (the burn looks orange at 0.5; veins only: third { 0, 0, 0 }).
 *   Illuminate   the same variables. Their own veins are black and their glow cyan-blue (0, 0.5, 1): ORANGE veins + burn.
 *   Automatons   light0_color, light1_color, light2_color (their armour has no veins or burn). Their own lights are red
 *                (1, 0, 0): ACID GREEN. Only where a material has lights (eyes, glows); the armour itself stays. */
#define GAS_LOOK_TERMINIDS { { 1.0f, 0, 0 }, { 1.0f, 0, 0 }, { 0.5f, 0, 0 } }
#define GAS_LOOK_ILLUMINATE { { 1.0f, 0.4f, 0 }, { 1.0f, 0.4f, 0 }, { 0.5f, 0, 0 } }
#define GAS_LOOK_AUTOMATONS { { 0.3f, 1.0f, 0 }, { 0.3f, 1.0f, 0 }, { 0.3f, 1.0f, 0 } }
/* 0.13.0, the STRONG look (the user, after a Re-Educator play: its look on the enemy "should be bigger"): brighter colours
 * (over 1.0), a heavier burn and, for bugs and Illuminate, a 4th value: blood_subsurface (the blood colour seen through
 * the skin; the game's own is 0.5). A first try: which of these makes it look bigger is not known yet. A bug a gun with
 * the strong look hit keeps it until its look ends. */
#define GAS_LOOK_STRONG_REEDUCATOR 1   /* 1: the Re-Educator's hits give the strong look */
#define GAS_LOOK_STRONG_STERILIZER 0   /* 1: the Sterilizer's too (0: its look stays the plain one above) */
/* 0.14.0 (played 0.13.0, the user: "bigger re-educator effect please"): colours 4 (0.13.0: 2.5), the full burn 1.0 (0.8),
 * and a 5th value for bugs: sss_intensity 2.0 (the game's own 0.8-1.0). Order: blood_color0, blood_color1, burn_scorch,
 * blood_subsurface, sss_intensity; Automatons: light0/1/2_color (4th and 5th unused). */
#define GAS_LOOK_STRONG_TERMINIDS { { 4.0f, 0, 0 }, { 4.0f, 0, 0 }, { 1.0f, 0, 0 }, { 1.0f, 0, 0 }, { 2.0f, 0, 0 } }
#define GAS_LOOK_STRONG_ILLUMINATE { { 4.0f, 1.6f, 0 }, { 4.0f, 1.6f, 0 }, { 1.0f, 0, 0 }, { 1.0f, 0, 0 }, { 0, 0, 0 } }
#define GAS_LOOK_STRONG_AUTOMATONS { { 1.2f, 4.0f, 0 }, { 1.2f, 4.0f, 0 }, { 1.2f, 4.0f, 0 }, { 0, 0, 0 }, { 0, 0, 0 } }
#define GAS_LOOK_STALKER 0        /* 0.15.1: 0 = Stalkers left alone, game default (the user: "keep them default, no changes
                                   * since armor strip on them wouldnt matter much visually"). 1 = the bug look on them too
                                   * (0.12.0-0.15.0; untested in play). Invisible Stalkers: see STALKER-INVISIBLE.md */
#define GAS_LOOK_REFRESH 0.25f    /* the variables are set again this often while the look is on */
#define GAS_LOOK_SAY 40           /* look on / back lines in the log (0.15.0: 40, was 12) */
#define GAS_RE_DIAG 30            /* 0.15.0: Re-Educator hit lines and stray gas hit lines in the log, per mission */
#define GAS_LOOK_SAY_MISS 20      /* 0.15.0: log lines a mission about hits that showed no look, and why */
#define GAS_LOOK_SAY_TYPES 80     /* "type ...: which body" lines in the log (one per enemy type) */
/* Entity types whose body is another unit's, matched by hand: { type, unit }. charger_tier2 and entry 1169 show
 * charger_bull's body (seen in game 2026-11-20). */
#define GAS_LOOK_BY_HAND { {0xA05BD1EC67B3AC4Cull, 0x3AFF5FD7D5450B99ull}, {0xFD5247653C897803ull, 0x3AFF5FD7D5450B99ull} }

#define GAS_MARK 0               /* 1: F9 steps through the candidates below (off at every start); 0: no mark, no key. 0.9.2: 0, the user had it removed */
#define GAS_MARK_KEY 0x78         /* F9 (F5 / F6 are Exo-K's and Refresh Operations', F8 HellForge's editor) */
#define GAS_MARK_BUILDUP 1000.0f  /* buildup per re-apply, with the slow (1000: surely over any threshold) */
#if ACID_MODE == 3 && !GAS_NUMB
#error ACID_MODE 3 needs GAS_NUMB 1: the Acid Storm request rides on the slow's checks
#endif
/* Vanilla status rows that attach an effect and are not damage, a stun or gas (STATUS-ROWS.md, names from the table):
 * 25 Stim Fx (the stim's effect; 4 s), 29 Stim Combat Drugs (10 s; has a stat multiplier: may do more than look),
 * 36 Hidden (0.5 s: flickers at a 1 s refresh), 4 Confusion (the effect Acid Splash and Dark Fluid also use; 12 s; may
 * confuse). Left out on purpose: 63 Illuminate Scrambler (its effect is only loaded on Illuminate missions), 64
 * Constitution (heals), 20 Cactus and 10 Acid Splash (damage), the stuns. */
#define GAS_MARK_LIST { {25u, "Stim Fx"}, {29u, "Stim Combat Drugs"}, {36u, "Hidden"}, {4u, "Confusion"} }
