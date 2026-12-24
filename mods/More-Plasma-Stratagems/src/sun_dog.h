#ifndef MPS_SUN_DOG_H
#define MPS_SUN_DOG_H
#include "hellforge_mod.h"
int SunDogInit(const HfApi* hf,HfMod* mod);
void SunDogEntitiesReady(HfMod* mod,HfEvent event,void* user);
void SunDogTick(HfMod* mod,float dt,void* user);
void SunDogMissionStart(HfMod* mod,const HfEventInfo* info,void* user);
void SunDogSpawnObserved(HfMod* mod,const HfEventInfo* info,void* user);
void SunDogImpactObserved(HfMod* mod,const HfEventInfo* info,void* user);
void SunDogDamageObserved(HfMod* mod,const HfEventInfo* info,void* user);
#endif
