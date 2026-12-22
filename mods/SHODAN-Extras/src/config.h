/* SHODAN Extras: the SHODAN (SSEO) changes HellForge's stats files cannot reach. Values = the SSEO config's. */
#pragma once

/* AX/ARC-3 K-9: its arc gun's fire rate (rpm). SSEO arc_rpm 30. */
#define K9_ARC_RPM 30.0f

/* EXO-55 Breakthrough left arm: its main armour (HealthComponentData +0x118). SSEO arm_armor 4. */
#define BREAKTHROUGH_LEFT_ARM_ARMOR 4u

/* Fire build-up per hit (the strength of the damage row's fire status slot). SSEO status5_strength 1.2. */
#define COOKOUT_FIRE 1.2f
#define BREAKER_INCENDIARY_FIRE 1.2f
/* CQC-9 Defoliation Tool: medium stun per hit. SSEO status38_strength 10. Build 25480438 gives it small stun 5, so
 * 1.1.0 turns that slot into medium stun first (the user's pick, 11-25). */
#define CQC9_STUN 10.0f

/* Renames (SSEO "rename" lines). Set RENAMES to 0 to keep the game's names. */
#define RENAMES 1
#define LIBERATOR_NAME "Liberator Explosive"
#define LIBERATOR_DESIGNATION "AR-23E"   /* the game's AR-23C */
#define LIBERATOR_DESC "A Liberator chambered for explosive rounds. Every hit bursts on impact and hurts whatever stands beside it, through light armour. Technically still a rifle."
/* The Commando rename moved: the Expendable Leadwall is its own stratagem now (cookie.expendable-leadwall). */

/* Scope of Authority backport's weapons (SSEO's live-game values). SOA_VALUES 0 leaves SoA's own. */
#define SOA_VALUES 1
#define MIST_CAPACITY 85u
#define MIST_MAGS_MAX 10u
#define MIST_MAGS_SUPPLY 10u
#define MIST_MAGS_START 7u
#define MIST_DURABLE 20
#define SIGHTLINER_DAMAGE 480
#define SIGHTLINER_DURABLE 300
#define SIGHTLINER_CROSSHAIR 0u
#define APEX_DRAG 0.0f
