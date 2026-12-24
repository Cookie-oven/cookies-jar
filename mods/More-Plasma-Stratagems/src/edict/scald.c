#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"
#include "explosives_library.h"
#define UNIT "hade/scald/grenade"
#define EPOCH_OVERCHARGE_PROJECTILE 193u
#define EPOCH_PACKAGE 0xA7B23B55209766AEull
#define IMPACT_PACKAGE 0x21E90918DF69EFF7ull
/* cookie fix: demolition 10 is small-arms force, too weak for bug holes / fabricators. The private blast now takes the
   demolition force of the vanilla grenades that close them (DamageInfo 358 G-16 Impact, 357 G-12 High Explosive
   detonations, read live), never less than EDICT_DEMOLITION_FALLBACK. */
#define G16_IMPACT_DAMAGE 358u
#define G12_HE_DAMAGE 357u
#define EDICT_DEMOLITION_FALLBACK 30u
static HfRef grenade;
static uint32_t item,blastDamage;
static int entitiesReady,projectilesReady,configured,waitingLogged;
static float retry;
static const char* const owned[]={"ExplosiveComponentData","ThrowableComponentData",NULL};
static const HfField impactField=HF_FIELD(ProjectileSettings,impact_explosion);
static const HfField demolitionField=HF_FIELD(DamageInfo,demolition);
/* The strongest demolition force of the vanilla G-16/G-12 detonations (as the game holds them now), at least the
   fallback; set live on the Edict's own blast damage row. */
static void MatchGrenadeDemolition(const HfApi* api,HfMod* mod){
 static const uint32_t rows[]={G16_IMPACT_DAMAGE,G12_HE_DAMAGE};
 uint32_t force=EDICT_DEMOLITION_FALLBACK,read=0;
 for(unsigned i=0;i<sizeof rows/sizeof rows[0];i++){
  HfLiveValue v={0};
  if(!api->get_live(mod,rows[i],&demolitionField,&v)||v.now.type!=HF_TYPE_U32)continue;
  read++;if(v.now.number>force&&v.now.number<=255)force=(uint32_t)v.now.number;
  api->log(mod,"Edict demolition: vanilla damage %u holds demolition %.0f",rows[i],v.now.number);
 }
 const HfValue value=HF_U32(force);
 int applied=api->set_live(mod,blastDamage,&demolitionField,&value,0);
 api->log(mod,"Edict demolition: blast damage %u demolition %u (%u of 2 vanilla grenade rows read, floor %u): %s",blastDamage,force,read,EDICT_DEMOLITION_FALLBACK,applied?"set":"REFUSED (init value stays)");
}
static void Ready(HfMod* mod,HfEvent event,void* user){
 if(event==HF_EVENT_ENTITIES_READY){entitiesReady=1;configured=0;}
 if(event==HF_EVENT_PROJECTILES_READY)projectilesReady=1;
 retry=0;
}
static void Tick(HfMod* mod,float dt,void* user){
 if(!entitiesReady||!projectilesReady||configured)return;
 retry-=dt;if(retry>0)return;retry=1;
 const HfApi* api=HF_API(mod);
 if(api->load_package(mod,EPOCH_PACKAGE)!=HF_PACKAGE_RESIDENT||api->load_package(mod,IMPACT_PACKAGE)!=HF_PACKAGE_RESIDENT)return;
 HfLiveValue native={0};
 if(!api->get_live(mod,EPOCH_OVERCHARGE_PROJECTILE,&impactField,&native)||native.now.type!=HF_TYPE_U32||native.now.number<=0){
  if(!waitingLogged)api->log(mod,"Edict waiting: native Epoch overcharge projectile 193 impact payload unavailable; no fallback explosion substituted");
  waitingLogged=1;return;
 }
 HfExplosive* explosive=hf_record(mod,grenade,HfExplosive);
 HfThrowable* throwable=hf_record(mod,grenade,HfThrowable);
 if(!explosive||!throwable)return;
 const ElApi* lib=ElFind();if(!lib)return;
 ElExplosion definition={.size=sizeof definition,.base=(uint32_t)native.now.number,.damage=blastDamage,.name="hade/sear/blast",.package=EPOCH_PACKAGE};
 /* cookie fix: the first id is kept; after a data reload it is written back, not registered again (a library that
    refuses a key it already has would leave the Edict with no blast) */
 static uint32_t keptBlast;
 if(!keptBlast)keptBlast=lib->register_explosion(&definition);
 uint32_t blast=keptBlast;if(!blast)return;
 explosive->explosion=blast;
 MatchGrenadeDemolition(api,mod);
 configured=1;
 api->log(mod,"G/P-35 Edict ready: item=%u entity=%llx; native projectile 193 -> impact explosion %u; %u/%u grenades; native throw range %.2f/%.2f, speed override %.2f; native Impact contact detonation; private blast with grenade demolition force (G-16/G-12, min 30); no custom projectile",item,(unsigned long long)grenade,explosive->explosion,throwable->starting_count,throwable->max_count,throwable->launch_distance_min,throwable->launch_distance_max,throwable->launch_speed_override);
}
int MpsEdictInit(const HfApi* api,HfMod* mod){
 if(api->version<16||strcmp(api->build_id(),"25480438"))return 1;
 const HfDamage damage={.size=sizeof damage,.base=61,.name="hade/sear/blast_damage",.scale=1};
 blastDamage=api->add_damage(mod,&damage);if(!blastDamage||hf_set(mod,blastDamage,DamageInfo,demolition,HF_U32(EDICT_DEMOLITION_FALLBACK)))return 1;
 const HfWeapon weapon={.size=sizeof weapon,.base=HF_ITEM_G16_IMPACT,.unit=UNIT,.designation="G/P-35",.name="Edict",
  .description="A throwable plasma battery that erupts into a concentrated blast on impact.",.own_components=owned,.own_all=1};
 item=api->add_weapon(mod,&weapon);if(!item)return 1;
 grenade=api->weapon_entity(item);if(!grenade)return 1;
 if(hf_set(mod,grenade,Throwable,starting_count,HF_U32(3))||hf_set(mod,grenade,Throwable,max_count,HF_U32(6))||hf_set(mod,grenade,Explosive,explosion,HF_U32(0)))return 1;
 if(api->on(mod,HF_EVENT_ENTITIES_READY,Ready,NULL)||api->on(mod,HF_EVENT_PROJECTILES_READY,Ready,NULL))return 1;
 if(!api->on_game_thread(mod,Tick,NULL)){api->log(mod,"Edict disabled: normal game-thread callback registration failed");return 1;}
 api->log(mod,"Edict 0.1.4: three starting, six capacity; projectile 193 blast donor with private demolition force of the vanilla G-16/G-12 (min 30, cookie fix); requires Explosives Library 0.3.0; native throw and supply refill");
 return 0;
}
