/* Lightning Pacifier (cookie.lightning-pacifier) 0.3.0: tuning. Rate and bullet damage are in ../hellforge-stats.json
 * (275 rpm, bullet 66/12). */
#pragma once

#define LP_ARMING_METERS 4.0f   /* ARC rounds make no lightning closer than this (no self-zap) */
#define LP_NO_SELF_DAMAGE 1    /* 1: the shooter takes no damage from their own zap or its arcs; teammates LP_TEAMMATE_SHARE */
#define LP_TEAMMATE_SHARE 0.25f /* other Helldivers caught in your zap or its arcs take this share (1: all, 0: none) */
#define LP_OWN_NORMAL_ROUND 1   /* 1: STANDARD mode fires our own copy of round 98 with the STANDARD label; 0: vanilla 98 */

/* ---- The ARC round's own explosion ("the zap") -------------------------------------------------------------------
 * A private copy of the De-Escalator's impact explosion 41 made through Explosives Library (hade.explosives-library):
 * the same look and arc type, but its own row, its own damage row and smaller radii. The De-Escalator's row 41 and its
 * damage rows stay stock. Without Explosives Library the ARC round fires plain bullets (the log says so).
 * Stock explosion 41: radii 1 / 3 / 4 m and damage row 366 = 0 damage (all of its harm is the arcs). */
#define LP_ZAP_INNER 0.5f       /* m, full damage (stock 41: 1.0) */
#define LP_ZAP_OUTER 1.5f       /* m, damage falls to 0 here (stock 41: 3.0) */
#define LP_ZAP_SHOCKWAVE 2.0f   /* m (stock 41: 4.0); EL needs inner <= outer <= shockwave */
/* Its damage row: our copy of the De-Escalator's arc row 201 (electric, stun), set to a primary-weapon zap.
 * For scale: Pacifier bullet 66/12 AP3; De-Escalator arc 100/70 AP4 per arc (SSEO-Tuning: 150/100), 10 arcs a burst. */
#define LP_ZAP_STANDARD 20      /* damage to unarmoured parts */
#define LP_ZAP_DURABLE 8        /* damage to durable parts */
#define LP_ZAP_AP 2             /* light armour penetration (row 201: 4 = heavy) on direct/slight/large; extreme 0 */
#define LP_ZAP_DEMOLITION 0     /* row 201: 20 */
#define LP_ZAP_STAGGER 10       /* row 201: 35 */
#define LP_ZAP_PUSH 5           /* row 201: 10 */
#define LP_ZAP_STUN 0.5f        /* strength of the row's stun status (row 201: 1.75) */

/* ---- The arcs ----------------------------------------------------------------------------------------------------
 * The explosion still releases the De-Escalator's arc type 15, whose damage row (201) and arc count (10) are fields no
 * SDK call or EL can change for a copy. So the arcs of OUR explosion are cut down live (HF_ON_DAMAGE_PRE): its first
 * LP_ARCS arc hits deal LP_ARC_SCALE of their damage, the rest none. The De-Escalator's own arcs are never touched. */
/* 0.4.0 (playtest: "still shoots the OP De-Escalator rounds"; the log: 66 zaps, 0 arcs seen). The arcs our zap spawned are
 * the De-Escalator's own (arc row 15, damage row 201: 150 / 100 with SSEO-Tuning, 12 m, 3 chains) and their damage does
 * NOT pass HF_ON_DAMAGE_PRE, so the cut below never ran: every ARC bullet hit like a small De-Escalator. A mod cannot
 * add an arc row of its own, so the zap now spawns NO arcs (our Explosives Library fork's EL_NO_ARC): the ARC round is
 * its small electric blast (damage and radii above) and its stun, halved to LP_ZAP_STUN 0.5. 1 = the old arcs back. */
#define LP_ZAP_ARCS 0
#define LP_ARC_ICON_OWN 1      /* 1: our bullet-and-lightning icon for the ARC round; 0: the game's ammo_stun */
#define LP_ARC_ICON "cookie/lightning_pacifier/icons/ammo_arc"
#define LP_ARC_STANDARD 30      /* damage of one of our arcs. Fixed: worked out from the De-Escalator's arc row as it is
                                 * at mission start, so buffing or nerfing the De-Escalator no longer changes the Pacifier */
#define LP_ARC_SCALE 0.20f      /* only if that row cannot be read: 150/100 (SSEO) -> 30/20 per arc; stock 100/70 -> 20/14 (0.2.x: 0.28, 3 arcs) */
#define LP_ARCS 2               /* damaging arcs per ARC hit; the rest are cancelled (their stun may still land) */
#define LP_ARC_ELEMENT 2u      /* damage element of an arc: HellForge names element 2 arc (armor-perks.json); bug test
                                 * 2026-11-18: without it the player's own grenades, Eagles and melee within 0.6 s / 20 m of a
                                 * zap were cut too. If ARC hits come back at full damage, the "diag damage" lines say the
                                 * arcs' real element: set it here. */
#define LP_ARC_MIN_AMOUNT 20    /* a hit below this is not an arc (bullet push, impacts): left alone, uses no arc slot */
#define LP_BLAST_WINDOW 0.6f    /* s after our explosion that its arcs land */
#define LP_BLAST_RADIUS 20.0f   /* m from our explosion that its arcs land (arc range 10-12, chained) */
#define LP_EL_WAIT 30.0f        /* s to wait for Explosives Library before saying (once) that ARC rounds have no zap */
#define LP_DIAG 1               /* 1: log the first damage events near our explosions, to check the matching */
