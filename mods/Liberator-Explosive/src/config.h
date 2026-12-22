/* AR-23E Liberator Explosive (cookie.liberator-explosive): tuning. Bullet 90/22 and the name are in SSEO-Tuning /
 * SHODAN-Extras (they already were); this mod adds the HE / FLAK ammo switch and, since 0.2.0, the rounds' own blast. */
#pragma once

#define LE_FLAK_FUSE 4.5f      /* m: FLAK rounds go off this close to an enemy (Lua 0.6.3: "Wide", the user's pick) */
#define LE_ARMING 2.0f         /* m before either round can explode (no point-blank self-damage) */
#define LE_NO_SELF_DAMAGE 1     /* 1: the shooter takes no damage from their own HE / FLAK blasts (teammates: LE_TEAMMATE_SHARE) */
#define LE_SELF_WINDOW 0.5f     /* s after a blast that its damage may still arrive */
#define LE_TEAMMATE_SHARE 0.25f /* other Helldivers caught in your blast take this share of its damage (1: all, 0: none) */
#define LE_DIAG 1               /* 1: log the first 16 blast hits near our blasts each mission, with every id (set 0 once checked in game) */
#define LE_SPEED 900.0f        /* m/s (SSEO-Tuning sets the stock round 310 the same) */

/* ---- The blast's look (0.2.0) ----------------------------------------------------------------------------------
 * 0.1.0 used explosion 167 itself (the P-34 Breacher's impact blast): big smoke / dirt cloud and a bright flash.
 * ExplosionSettings has no effect field HellForge exposes, so the look is changed by the explosion row we use:
 * a private explosion from Explosives Library (hade.explosives-library, ABI 1) that copies a DONOR row's
 * effect / sound and gets OUR damage row and radii below. 167 (and the Breacher) stay untouched.
 * Donor choices (row, its effect package):
 *   388 P/40-K Bolt Pistol impact       0x9514615D563612F1 (pistol_shark)       small bolt-round burst   <- default
 *   234 A/AC-8 Autocannon Sentry impact 0x54DC633A67BAA93D (autocannon_turret)  autocannon shell
 *    59 CB-9 Exploding Crossbow impact  0xBA40A2814D01BDA0 (crossbow_greyfax)   crossbow bolt
 *   361 GL-21 Grenade Launcher impact   0x0089BBE3E284FCAA (grenade_launcher)   40 mm grenade (bigger)
 * Pick rows without shrapnel (AC-8 404 / GL-28 393 / G-6 257 carry shrapnel projectiles). */
#define LE_LOOK_DONOR 388u
#define LE_LOOK_PACKAGE 0x9514615D563612F1ull
#define LE_LOOK_KEY "cookie/liberator_explosive/blast"   /* Explosives Library key (stable; change it with the donor) */
/* 0.2.5 (playtest: "too many blinding effects, dirt, smoke", again, with the Bolt Pistol's look): at the Liberator's
 * rate of fire any blast effect piles up. The blast now has NO particle effect and NO camera shake of its own (our
 * Explosives Library fork's flags): the round still shows a bullet's own hit and the blast keeps its sound and damage.
 * Set one back to 0 for the donor's effect / shake. Needs the fork 0.3.0-cookie.5; an older library refuses the flags
 * and the rounds fall back to blast 167. */
#define LE_BLAST_NO_EFFECT 1
#define LE_BLAST_NO_SHAKE 1

/* Radii: SSEO-Tuning's for 167 ("P-34 Breacher (impact)"), so the blast reaches as far as before. */
#define LE_BLAST_INNER 0.5f
#define LE_BLAST_OUTER 1.5f
#define LE_BLAST_SHOCKWAVE 2.0f

/* Blast damage: our own copy of damage row 69 (167's) with SSEO-Tuning's values for 69 written in, so the hit
 * stays the 60/30 AP3 blast. Keep these equal to SSEO-Tuning's "damage" "69" (the log warns if they differ).
 * Fields SSEO-Tuning does not set (extreme-angle AP, status types) stay row 69's. */
#define LE_BLAST_DAMAGE_BASE 69u
#define LE_BLAST_STANDARD 60
#define LE_BLAST_DURABLE 30
#define LE_BLAST_AP 3u            /* direct, slight and large angle */
#define LE_BLAST_DEMOLITION 10u
#define LE_BLAST_STAGGER 15u
#define LE_BLAST_PUSH 5u
#define LE_BLAST_STATUS_STRENGTH 0.0f   /* all four status slots (SSEO-Tuning: 0) */

/* Without Explosives Library (not installed, or it refuses for this long after the rounds are ready), the rounds
 * fall back to 0.1.0's blast: the shared explosion 167 with its big look. */
#define LE_FALLBACK_BLAST 167u
#define LE_LIBRARY_WAIT 45.0f     /* s */
