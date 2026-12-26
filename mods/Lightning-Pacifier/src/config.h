/* Lightning Pacifier (cookie.lightning-pacifier) 0.5.0: tuning. Rate and bullet damage are in ../hellforge-stats.json
 * (275 rpm, bullet 66/12). */
#pragma once

#define LP_ARMING_METERS 6.5f   /* ARC rounds make no lightning closer than this: more than LP_ARC_RANGE, so the first jump cannot reach the shooter */
#define LP_NO_SELF_DAMAGE 1     /* 1: the shooter takes no damage from their own zap; teammates LP_TEAMMATE_SHARE */
#define LP_TEAMMATE_SHARE 0.25f /* other Helldivers caught in your zap take this share (1: all, 0: none) */
#define LP_OWN_NORMAL_ROUND 1   /* 1: STANDARD mode fires our own copy of round 98 with the STANDARD label; 0: vanilla 98 */
#define LP_ARC_ICON_OWN 1       /* 1: our bullet-and-lightning icon for the ARC round; 0: the game's ammo_stun */
#define LP_ARC_ICON "cookie/lightning_pacifier/icons/ammo_arc"

/* ---- The zap: the small blast where an ARC round lands. Our own explosion (add_explosion), the De-Escalator's look (41) ---- */
#define LP_ZAP_INNER 0.5f       /* m, full damage (stock 41: 1.0) */
#define LP_ZAP_OUTER 1.5f       /* m, damage falls to 0 here (stock 41: 3.0) */
#define LP_ZAP_SHOCKWAVE 2.0f   /* m (stock 41: 4.0) */
#define LP_ZAP_STANDARD 20
#define LP_ZAP_DURABLE 8

/* ---- The lightning that jumps on from there. Our own arc (add_arc), a copy of the De-Escalator's (15) with its own damage.
 * 0.2.x fired the De-Escalator's whole burst (10 arcs of 100 to 150: "OP"), 0.3.x and 0.4.0 none at all, because a mod could
 * not have an arc of its own. The old Lua mod had 3 arcs of 42. */
#define LP_ARCS 2               /* bolts per hit (stock 15: 10) */
#define LP_ARC_CHAIN 3          /* enemies one bolt can jump through (stock 15: 3) */
#define LP_ARC_RANGE 6.0f       /* m per jump (stock 15: 12) */
#define LP_ARC_STANDARD 30      /* one jump's damage; the De-Escalator's: 100/70 */
#define LP_ARC_DURABLE 15

/* ---- Both damage rows: copies of the De-Escalator's arc damage 201 (electric, stun) ---- */
#define LP_ZAP_AP 2             /* light armour (201: 4) */
#define LP_ARC_AP 3             /* medium, as the Pacifier's bullet */
#define LP_DEMOLITION 0         /* 201: 20 */
#define LP_STAGGER 10           /* 201: 35 */
#define LP_PUSH 5               /* 201: 10 */
#define LP_STUN 0.5f            /* 201: 1.75 */

#define LP_ARC_ELEMENT 2u       /* damage element of an arc */
#define LP_BLAST_WINDOW 0.6f    /* s after our explosion that its hits land */
#define LP_BLAST_RADIUS 20.0f   /* m from our explosion that its hits land */
#define LP_DIAG 1               /* 1: log the first damage events near our explosions */
