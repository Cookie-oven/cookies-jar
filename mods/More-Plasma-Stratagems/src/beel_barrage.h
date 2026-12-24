#ifndef MPS_BEEL_BARRAGE_H
#define MPS_BEEL_BARRAGE_H
#include "hellforge_mod.h"
int AddBeelOrbitalPlasmaBarrage(const HfApi* hf,HfMod* mod);
uint32_t BeelBarrageType(void);
void BeelBarrageTick(HfMod*,float,void*);
void BeelBarrageSpawned(HfMod*,const HfEventInfo*,void*);
void BeelBarrageCalled(HfMod*,const HfEventInfo*,void*);
void BeelBarrageMissionEnd(HfMod*,const HfEventInfo*,void*);
#endif
