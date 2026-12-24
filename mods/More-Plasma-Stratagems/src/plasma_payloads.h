#ifndef PLASMA_PAYLOADS_H
#define PLASMA_PAYLOADS_H
#include "hellforge_mod.h"
enum PlasmaProfile { PP_ORBITAL,PP_EAGLE,PP_MORTAR_MAX,PP_MORTAR_OVER,PP_SCORCHER,PP_SUN_DOG,PP_BARRAGE,PP_COUNT };
enum PlasmaShot { PS_ORBITAL_A,PS_ORBITAL_B,PS_EAGLE,PS_MORTAR_MAX,PS_MORTAR_OVER,PS_SCORCHER,PS_SUN_DOG,PS_BARRAGE_A,PS_BARRAGE_B,PS_COUNT };
int PlasmaPayloadsInit(const HfApi*,HfMod*);
void PlasmaPayloadsRowsReady(HfMod*);
void PlasmaPayloadsTick(HfMod*,float);
int PlasmaPayloadsReady(void);
uint32_t PlasmaShotId(enum PlasmaShot);
uint32_t PlasmaBlastId(enum PlasmaProfile);
/* Gate only this mod's rows; preserve every unrelated availability bit. */
void PlasmaGateStratagem(HfMod*,uint32_t);
#endif
