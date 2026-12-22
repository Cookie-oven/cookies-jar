/* S-11 Speargun Gas + HE (cookie.speargun-gas-he-code): tuning. Spear damage is stock 650 / 275 (2026-11-18:
 * SSEO-Tuning no longer buffs it; the damage row of spear 125, which both our spears use). */
#pragma once

#define SG_HE_SAME_DAMAGE 1     /* 1: the HE spear hits with the main spear's damage row (stock 650 / 275); 0: keeps spear 300's own */

/* The HE spear's blast. 0.3.0: the compact blast of our pre-EAC Lua mod 0.2.0+ again ("delayed detonation + smaller
 * blast": 800 / 800, AP5, demolition 30, stagger 35, push 30, radii 3 / 4 / 5 m). It is a PRIVATE explosion from
 * Explosives Library (hade.explosives-library, ABI 1) with a damage row of our own, so nothing is shared: the G-12
 * grenade keeps its own blast and a change to the G-12 does not change the spear. Only the look and sound are the
 * G-12 detonation's (donor 175). */
#define SG_HE_COMPACT 1         /* 1: the compact private blast below; 0: the full G-12 detonation (SG_HE_BLAST) */
#define SG_HE_KEY "cookie/speargun/he_blast"   /* Explosives Library key (a fixed id in our fork's list) */
#define SG_HE_PACKAGE 0x67B87368042C8B99ull    /* the G-12 detonation's effect package (references.json, explosion 175) */
#define SG_HE_INNER 3.0f        /* m, full damage (G-12: 2.5) */
#define SG_HE_OUTER 4.0f        /* m, damage falls to 0 here (G-12: 7) */
#define SG_HE_SHOCKWAVE 5.0f    /* m (G-12: 9) */
#define SG_HE_DAMAGE_BASE 357u  /* the G-12 detonation's damage row: our row is a copy of it, then set to these */
#define SG_HE_STANDARD 800
#define SG_HE_DURABLE 800
#define SG_HE_AP 5u             /* direct, slight and large angle */
#define SG_HE_DEMOLITION 30u
#define SG_HE_STAGGER 35u
#define SG_HE_PUSH 30u

#define SG_HE_BLAST 175u        /* without the library (or SG_HE_COMPACT 0): the full G-12 HE detonation, 800 / 800 AP4,
                                 * radii 2.5 / 7 / 9 m. (NOT 407: that is the PLAS-45 Epoch's in build 25480438.) */
#define SG_LIBRARY_WAIT 45.0f   /* s before saying the library is missing (it keeps trying) */
