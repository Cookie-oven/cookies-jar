#ifndef MPS_PLASMA_BARRAGE_H
#define MPS_PLASMA_BARRAGE_H
#include "hellforge_mod.h"
int PlasmaBarrageInit(const HfApi* hf,HfMod* mod,uint32_t shellA,uint32_t shellB);
void PlasmaBarrageEntitiesReady(HfMod* mod,HfEvent event,void* user);
void PlasmaBarrageTick(HfMod* mod,float dt);
int PlasmaBarragePreferenceSet(int preferMine);
int PlasmaBarrageBeelAvailable(void);
#endif
