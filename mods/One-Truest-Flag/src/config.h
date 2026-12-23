/* One Truest Flag (cookie.one-truest-flag): tuning. Port of fooguwu's Lua mod v1.1.2 (Bingus), same numbers. */
#pragma once

#define OTF_CHARGE_RANGE 35.0f   /* m around a Helldiver carrying the flag */
#define OTF_HOLD_RANGE 25.0f     /* m around where a flag was planted */
#define OTF_LINGER 1.6f          /* s charging stays after the flag leaves its bearer's hands (not when planted) */
#define OTF_PLANT_WINDOW 2.0f    /* s: leaving the hands this soon after ability 20 / 21 counts as planting */
#define OTF_PICKUP_RANGE 3.0f    /* m: an interaction (ability 93) this close to a planted flag picks it up */
#define OTF_NEAR_FLAG 6.0f       /* m: Helldivers this close to a planted flag are checked every frame */

/* Stamina while charging: drops shrink by DRAIN, refills grow by RECOVERY. */
#define OTF_STAMINA_DRAIN 0.3f
#define OTF_STAMINA_RECOVERY 0.3f

/* Holding ground also grants Adreno-Defibrillator's revive by making your armor passive slot read 19 (the Lua mod's
 * way). OFF by default here: HellForge's own research (passives.c) says that passive's effect needs a package the game
 * loads only when your armor has it, and HellForge refuses that swap for the same reason, so the revive could fail or
 * crash at the moment you die. 1: on (the original behaviour); safe with an Adreno armor on. */
#ifndef OTF_REVIVE
#define OTF_REVIVE 0
#endif
