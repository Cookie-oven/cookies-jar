/* Heavy revolver: the numbers worth tuning. All of them go on the gun's OWN records and rows (own_all copy of the P-4 Senator,
 * own bullet, own damage): no other weapon reads them. The numbers are the demo's (our-mods/Breacher-50cal). */
#pragma once
#define RV_VERSION "0.3.15"
#define RV_OWN_SOUND 1                    /* our own heavy shot sound; 0: the Senator's */
#define RV_DESIGNATION "P-3"
#define RV_NAME "Triumvir"

#define RV_ROUNDS 3                       /* chambers; the model, the clips and spent_rounds.h are made for three */
#define RV_SPARE_START 9                  /* three full loads at the start ... */
#define RV_SPARE_MAX 15                   /* ... five at most, a supply box fills all five (as the demo) */
#define RV_RPM 100.0f
#define RV_RELOAD_SECONDS 3.75f           /* how long the game takes for its 4.5 s reload script (the Senator: 2.8, "seems too fast"): three rounds 4.7 s, one 3.0 s */

#define RV_VELOCITY 600.0f                /* m/s, tungsten round */
#define RV_MASS 52.0f
#define RV_DRAG 0.3f                      /* low: keeps its punch at long range */
#define RV_GRAVITY 0.5f
#define RV_DAMAGE 600
#define RV_DURABLE 540
#define RV_AP 5                           /* at every angle */
#define RV_DEMOLITION 25
#define RV_STAGGER 50
#define RV_PUSH 30

#define RV_SIGHTS 1                       /* Fin (default) and scope as sight choices in the armory. 0: no sight at all, for a test without add_attachment
                                           * (Optical Arms once crashed at load with it on an older HellForge; SoA ran two on 0.5.0) */
#define RV_IRON_BASE 0xB7303DA1u          /* REFLEX SIGHT: changes no stats, and players own it (tests/check_catalogue.py). Not the PISTOL REFLEX SIGHT 469F34D9: nobody owns that one, so the armory never listed the Fin (0.3.0 - 0.3.4) */
#define RV_SCOPE_BASE 0xE8C28B34u         /* COMBAT SCOPE 4x: -2 ergonomics (its zoom does not reach a sidearm: scope_view.h) */
/* 0.3.3, looking through the scope in first person (scope_view.h): the Senator we stand on has no zoom and an eye set for iron sights. */
#define RV_SCOPE_ZOOM 4.0f
#define RV_SCOPE_FILL 0.18f               /* how much of the screen's height the scope's window fills */
#define RV_SCOPE_WINDOW 0.01405f          /* half the window, m (unit_optic.py prints it) */
#define RV_SCOPE_HANG {0.0f, 0.0366f, -0.0324f}    /* its attach_offset joint (unit_optic.py): how a gun with the scope is told from one with the Fin sight */
