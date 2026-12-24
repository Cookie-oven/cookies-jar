#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"
#define NAME "hade/plasma_exosuit/"
#define MUZZLE 0x57520abfu
#define DESCRIPTION "A heavily armored walking exosuit equipped with an automatic plasma cannon and a chargeable heavy plasma cannon."
#define COMMON_AMMO(N) \
 {HF_FIELD(WeaponMagazine,capacity),HF_U32(N)}, \
 {HF_FIELD(WeaponMagazine,starting_magazines),HF_U32(0)}, \
 {HF_FIELD(WeaponMagazine,max_magazines),HF_U32(0)}, \
 {HF_FIELD(WeaponMagazine,magazines_from_supply),HF_U32(0)}, \
 {HF_FIELD(WeaponMagazine,chambered),HF_U8(0)}, \
 {HF_FIELD(ProjectileWeapon,infinite_ammo),HF_U8(0)}, \
 {HF_FIELD(ProjectileWeapon,fire_node),HF_U32(MUZZLE)}, \
 {HF_FIELD(WeaponData,stationary_while_firing),HF_U8(0)}
static const HfSet scorcherSet[]={COMMON_AMMO(850),
 {HF_FIELD_AT(WeaponData,fire_modes,0),HF_U32(1)},
 {HF_FIELD_AT(WeaponData,fire_modes,1),HF_U32(1)},
 {HF_FIELD_AT(WeaponData,fire_modes,2),HF_U32(1)},
 {0}};
static const HfSet epochSet[]={COMMON_AMMO(20),
 {HF_FIELD(WeaponCharge,auto_fire_at_full),HF_U8(0)},
 {HF_FIELD(WeaponCharge,explode_at_overcharge),HF_U8(0)},
 {HF_FIELD(WeaponCharge,overcharge_explosion),HF_U32(0)},
 {HF_FIELD(WeaponCharge,overcharge_limit_seconds),HF_F32(1.0e9f)},
 {0}};
static const HfEntityDef scorcher={.size=sizeof(HfEntityDef),.name=NAME "scorcher_arm",.base=HF_ENTITY_PLAS1_SCORCHER,.unit=NAME "models/scorcher_arm",.own_all=1,.set=scorcherSet,.designation="PLAS-1",.title="Scorcher arm"};
static const HfEntityDef epoch={.size=sizeof(HfEntityDef),.name=NAME "epoch_arm",.base=HF_ENTITY_PLAS45_EPOCH,.unit=NAME "models/epoch_arm",.own_all=1,.set=epochSet,.designation="PLAS-45",.title="Epoch arm"};
static const HfMountDef mounts[]={{.slot=0,.entity=&scorcher},{.slot=1,.entity=&epoch},{0}};
static const HfEntityDef walker={.size=sizeof(HfEntityDef),.name=NAME "walker",.base=HF_ENTITY_EXO45_PATRIOT_EXOSUIT,.unit=NAME "models/paragon_body",.own_all=1,.mount=mounts,.designation="EXO/P-1",.title="Paragon",.description=DESCRIPTION};
static HfRef walkerRef,leftRef,rightRef;
#include "exosuit_paint.h"
#include "exosuit_hud.h"
#include "exosuit_ads.h"
static int entitiesReady,ready;
static float retry;
static int Hold(HfMod* mod,HfRef entity){
 const HfLoadoutPackage* p=hf_record(mod,entity,HfLoadoutPackage);
 return p&&p->package&&HF_API(mod)->load_package(mod,p->package)==HF_PACKAGE_RESIDENT;
}
static void Tick(HfMod* mod,float dt,void* user){
 if(entitiesReady){PaintTick(mod,dt);ExoHudInit(mod);}
 if(!entitiesReady||ready)return;retry-=dt;if(retry>0)return;retry=1;
 int a=Hold(mod,HF_ENTITY_PLAS1_SCORCHER),b=Hold(mod,HF_ENTITY_PLAS45_EPOCH),c=Hold(mod,HF_ENTITY_EXO51_LUMBERER_EXOSUIT);
 if(!a||!b||!c)return;
 const HfWeaponMagazine* lm=hf_record(mod,leftRef,HfWeaponMagazine);const HfWeaponMagazine* rm=hf_record(mod,rightRef,HfWeaponMagazine);
 const HfWeaponCharge* charge=hf_record(mod,rightRef,HfWeaponCharge);const HfMount* mount=hf_record(mod,walkerRef,HfMount);
 if(!lm||!rm||!charge||!mount)return;
 ready=1;
 HF_API(mod)->log(mod,"Paragon Exosuit ready: left ammo %u, right ammo %u; Epoch charge %.3f / %.3f / %.3f s, native projectiles %u / %u / %u; auto-fire %u, charge detonation %u, self-explosion %u; mounts %llx / %llx",lm->capacity,rm->capacity,charge->level_1,charge->level_2,charge->level_3,charge->level_1_projectile,charge->level_2_projectile,charge->level_3_projectile,charge->auto_fire_at_full,charge->explode_at_overcharge,charge->overcharge_explosion,(unsigned long long)mount->slot0_entity,(unsigned long long)mount->slot1_entity);
}
/* Prism removes the handheld optic attachment from its private weapon record:
   arm models have no attach_optic node. Reviewed build/stride and expected node only. */
static void DropScope(HfMod* mod,HfRef ref){
 uint8_t* row=HF_API(mod)->record(mod,ref,"WeaponDataComponentData",25480438u,1232);
 if(!row)return;uint32_t node;memcpy(&node,row+0x1DC,4);
 if(node==0x4d25685au)memset(row+0x1D4,0,0x1F0-0x1D4);
}
/* Mounted arms retain native firing components but must not retain handheld
   model/view metadata. All writes below target this mod's own records only. */
static void MountedMetadata(HfMod* mod,HfRef ref,HfRef donor,uint64_t model){
 const HfApi* api=HF_API(mod);uint32_t stride=0;
 /* The handheld base's classification is separate from Unit/WeaponData.
    Use exactly the native mounted arm's tags; do not add them to handheld
    tags, which would leave the first-person classification in place. */
 uintptr_t tags=api->component_record("TagComponentData",donor,&stride);
 HfTag* ownTags=hf_record(mod,ref,HfTag);
 if(tags&&stride==sizeof(HfTag)&&ownTags){
  HfTag mounted;memcpy(&mounted,(const void*)tags,sizeof mounted);
  int terminated=0;uint64_t oldMask=0,newMask=0;
  for(unsigned i=0;i<64&&ownTags->tags[i];i++)oldMask|=ownTags->tags[i];
  for(unsigned i=0;i<64;i++){newMask|=mounted.tags[i];if(!mounted.tags[i]){terminated=1;break;}}
  if(terminated){memcpy(ownTags,&mounted,sizeof mounted);api->log(mod,"Mounted classification %llx: handheld mask %llx -> native arm mask %llx (donor %llx)",(unsigned long long)ref,(unsigned long long)oldMask,(unsigned long long)newMask,(unsigned long long)donor);}
  else api->log(mod,"Mounted classification refused: unterminated native tag list for %llx",(unsigned long long)donor);
 }else api->log(mod,"Mounted classification unavailable for %llx; tag record/stride mismatch",(unsigned long long)ref);
 stride=0;
 uintptr_t native=api->component_record("UnitComponentData",donor,&stride);
 HfUnit* own=hf_record(mod,ref,HfUnit);
 if(native&&stride==sizeof(HfUnit)&&own){memcpy(own,(const void*)native,sizeof *own);memcpy(own,&model,8);}
 else api->log(mod,"Mounted Unit metadata unavailable for %llx; custom model retained",(unsigned long long)ref);
 stride=0;native=api->component_record("WeaponDataComponentData",donor,&stride);
 HfWeaponData* data=hf_record(mod,ref,HfWeaponData);
 if(native&&stride==sizeof(HfWeaponData)&&data){
  HfWeaponData saved=*data;
  /* Preserve recoil/spread/fire modes/functions. Use the mech arm's later
     model/view configuration, then restore the exposed firing/HUD settings. */
  memcpy((uint8_t*)data+0xC0,(const uint8_t*)native+0xC0,sizeof *data-0xC0);
  data->ergonomics=saved.ergonomics;data->stationary_while_firing=saved.stationary_while_firing;
  data->crosshair_type=saved.crosshair_type;data->fire_ability=saved.fire_ability;data->fire_ability_2=saved.fire_ability_2;
  for(unsigned i=0;i<2;i++){
   unsigned at=i?0x12C:0xCC;uint32_t node;memcpy(&node,(uint8_t*)data+at,4);
   if(node==0x2c8ece2bu||node==MUZZLE){node=MUZZLE;memcpy((uint8_t*)data+at,&node,4);}
  }
  api->log(mod,"Mounted model/view metadata copied from %llx to %llx; weapon firing configuration preserved",(unsigned long long)donor,(unsigned long long)ref);
 }else api->log(mod,"Mounted WeaponData metadata unavailable for %llx; retained existing record",(unsigned long long)ref);
}
/* Beelzebub Prism 1.10.10 NotHandheld, current default ads_fix=1:
   native exosuit arms have no handheld flags at Unit +0x84. Run last so
   model metadata cannot restore them. Only the private Unit record changes. */
static void ClearHandheld(HfMod* mod,HfRef ref){
 uint8_t* row=HF_API(mod)->record(mod,ref,"UnitComponentData",25480438u,136);
 if(!row){HF_API(mod)->log(mod,"Prism ADS fix unavailable: no private Unit record for %llx",(unsigned long long)ref);return;}
 uint32_t before;memcpy(&before,row+0x84,4);memset(row+0x84,0,4);
 HF_API(mod)->log(mod,"Prism ADS fix: private arm %llx Unit +0x84 %08x -> 00000000",(unsigned long long)ref,before);
}
static void Ready(HfMod* mod,HfEvent event,void* user){
 MountedMetadata(mod,leftRef,0x0736BEE2D6328726ull,0x69e0dd7c229c9947ull);
 MountedMetadata(mod,rightRef,0x17C5D12D8D5DEE2Cull,0x268654f2beb7da9bull);
 DropScope(mod,leftRef);DropScope(mod,rightRef);
 ClearHandheld(mod,leftRef);ClearHandheld(mod,rightRef);
 const HfUnit* left=hf_record(mod,leftRef,HfUnit);const HfUnit* right=hf_record(mod,rightRef,HfUnit);
 uint64_t lm=0,rm=0;if(left)memcpy(&lm,left,8);if(right)memcpy(&rm,right,8);
 HF_API(mod)->log(mod,"Custom arm units after registration: Scorcher %llx (expected 69e0dd7c229c9947); Epoch %llx (expected 268654f2beb7da9b)",(unsigned long long)lm,(unsigned long long)rm);
 entitiesReady=1;ready=0;retry=0;
}
int MpsParagonInit(const HfApi* api,HfMod* mod){
 if(api->version<16||strcmp(api->build_id(),"25480438"))return 1;
 walkerRef=api->register_entity(mod,&walker);if(!walkerRef)return 1;
 leftRef=api->resource_hash(scorcher.name);rightRef=api->resource_hash(epoch.name);
 static uint64_t payload[2];payload[0]=walkerRef;payload[1]=HF_ENTITY_PELICAN_TRANSPORT;
 static HfEditorEntity editor[4];editor[0]=(HfEditorEntity){walkerRef,HF_ENTITY_EXO45_PATRIOT_EXOSUIT};editor[1]=(HfEditorEntity){leftRef,HF_ENTITY_PLAS1_SCORCHER};editor[2]=(HfEditorEntity){rightRef,HF_ENTITY_PLAS45_EPOCH};
 HfStratagem s={.size=sizeof s,.base=HF_STRATAGEM_EXO45_PATRIOT,.name=NAME "stratagem",.title="Paragon Exosuit",.description=DESCRIPTION,.icon=NAME "icons/stratagem",.code="LDRURUL",.payload=payload,.payload_count=2,.loads_item=HF_ITEM_PLAS45_EPOCH,.editor_like=HF_STRATAGEM_EXO45_PATRIOT,.editor_entities=editor};
 uint32_t type=api->add_stratagem(mod,&s);if(!type)return 1;
 if(api->on(mod,HF_EVENT_ENTITIES_READY,Ready,NULL)||!api->on_game_thread(mod,Tick,NULL))return 1;
 PaintInit(mod);ParagonAdsInit(mod);
 api->log(mod,"MPS Paragon Exosuit: stratagem %u; integrated into MPS; native Scorcher/Epoch weapons and payloads, own arm records, safe charge hold; 850/20 rounds; SDK 16; mounted classification ADS correction and per-instance paint test",type);
 return 0;
}
