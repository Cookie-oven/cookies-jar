/* Utility Slot settings (compile-time for 0.1.0). */
#ifndef US_CONFIG_H
#define US_CONFIG_H
#define US_UTILITY_KEY '6'   /* draws the utility */
#define US_SUPPORT_KEY '3'   /* the game's support key: back to the support weapon while the utility is in hand */
#define US_SETTLE_MS 120     /* after the primary is in hand, before the attach */
#define US_HUD_QUIET 1       /* clear the HUD's weapon notice our own swap raises */
#define US_NET_SEND 1        /* co-op: send the new inventory row after our swap, as USS does */
#define US_DEATH_DROP 1      /* drop the kept item when the Helldiver goes down */
#define US_DEATH_WATCH 1     /* 0.3.2 (user 12-18: "dying doesnt drop the laser pointer"): HellForge never sends player down on this build (0 in 6 plays), so we read the Helldiver's own health record each 100 ms and drop on death ourselves */
#define US_MINI_KEEP 0       /* 0.3.3 (Mini-Silo play 12-19: "cant drop remote from q menu"): 0.3.1 put the Mini-Silo pointer back whenever it left the support slot (a weapon swap used to throw it away); since Mini-Silo 0.3.3 (+0x1CC 0) swaps never do (0 rescues in every play since), so the only rescues left were the user's own drops. 1 = the old rescue */
#define US_SILO_AIM 1        /* 0.2.2: steer a used Silo remote's missile to where its laser pointed (0: log only) */
#define US_SILO_GUIDE_MS 1500 /* how long after the remote is used we keep setting that point (the missile may leave late) */
#define US_SILO_GUARD 1      /* 0.2.3: a Solo Silo remote launches only when its laser marks a place on the map */
#define US_SILO_HOLD_MS 250  /* 0.2.5: a garbage mark held this long is a held trigger (launch now), shorter is a tap */
#define US_SILO_KEEP 0       /* 0.2.7: an untagged Solo Silo remote is not used up (the game's delete call is refused, it goes back in hand) */
#define US_SILO_HOLD_LAUNCH 1 /* 0.2.8: back to 1 (0.2.7 keep made a zombie remote); 0.2.7: 0 = a held trigger launches only at the first tag (the user's rule); 1 = 0.2.5's launch after US_SILO_HOLD_MS */
#endif
