#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"
#include "sun_dog.h"
#include "plasma_payloads.h"
#define NAME "hade/sun_dog/"
#define IMAGE_SIZE 0x4744000u
#define LOYALIST_BLAST 126u
#define MG_PACKAGE 0xBE6C260FADCB8719ull
#define ROVER_PACKAGE 0x32CB44321DA1B5A0ull
#define BASE_GUN 0xA32621E3BDE13379ull
#define LIBERATOR_MAGAZINE 0x1A3C51EC3FC5FE99ull
#define BASE_PACK 0x255EBC5767D7CEECull
#define BASE_DRONE 0xA0FF2F9A0CA6992Aull
#define BASE_RACK 0x0807D288AD22601Bull
#define ROVER_DRONE 0x5BEEC97F4C7F4AE9ull
#define SHOTS 24u
#define SPARES 4u
#define CHARGE_SECONDS 0.75f
static uintptr_t gameBase;
static HfRef gun,drone,pack,rack;
static uint32_t bolt;
static uint32_t stratagem;
static int entitiesReady,graphReady;
static float retry;
static int graphFailureLogged;
static int assetsReady;
static int magazineRemoved;
static unsigned impactLogs;
static unsigned blastHitLogs;
static uint32_t lastImpactSource;
static uint64_t lastImpactUpdate;
static float lastImpactPosition[3];
static uint32_t gunInstances[32];
static unsigned gunInstanceCount;
static HfEntityDef gunDef,droneDef,packDef,rackDef;
static HfSet gunSet[80],packSet[5],rackSet[12];
static HfMountDef mount[2];
static uint64_t payload[2];
static HfEditorEntity editorEntities[5];
#include "sun_dog_private_graph.h"
static int ConfigureGun(HfMod* mod)
{
    HfProjectileWeapon* w=hf_record(mod,gun,HfProjectileWeapon);
    HfWeaponMagazine* m=hf_record(mod,gun,HfWeaponMagazine);
    if(!w||!m)return 0;
    w->projectile=bolt;m->first_projectile=bolt;
    for(unsigned i=0;i<32;i++)m->pattern[i]=bolt;
    uint32_t stride=0;
    uintptr_t rounds=HF_API(mod)->component_record("WeaponRoundsComponentData",gun,&stride);
    if(rounds&&stride==sizeof(HfWeaponRounds)) {
        HfWeaponRounds* r=(HfWeaponRounds*)rounds;
        r->primary_projectile=bolt;r->alternate_projectile=bolt;
    }
    return 1;
}
void SunDogTick(HfMod* mod,float dt,void* user)
{
    PlasmaGateStratagem(mod,stratagem);
    if(!entitiesReady||!PlasmaPayloadsReady())return;
    retry-=dt;if(retry>0)return;retry=1;
    const HfApi* hf=HF_API(mod);
    if(!assetsReady) {
        int mg=hf->load_package(mod,MG_PACKAGE),rover=hf->load_package(mod,ROVER_PACKAGE);
        if(mg!=HF_PACKAGE_RESIDENT||rover!=HF_PACKAGE_RESIDENT)return;
        assetsReady=1;hf->log(mod,"Sun Dog assets resident: MG package with bundled plasma model/effects, Rover chassis");
    }
    if(!ConfigureGun(mod))return;
    if(!magazineRemoved) {
        magazineRemoved=LinkPrivateDrone(mod,gun,BASE_GUN,LIBERATOR_MAGAZINE,0)>0;
        if(magazineRemoved)hf->log(mod,"Sun Dog: inherited Liberator magazine attachment disabled in private gun records");
    }
    int wasReady=graphReady;
    if(!graphReady)graphReady=LinkPrivateDrone(mod,pack,BASE_PACK,BASE_DRONE,drone)>0;
    if(!graphReady && !graphFailureLogged) {
        hf->log(mod,"Sun Dog disabled: private backpack-to-drone link not found; no vanilla records changed");
        graphFailureLogged=1;
    }
    HfHellpodRack* r=hf_record(mod,rack,HfHellpodRack);
    if(r)r->slot0_item=graphReady?pack:0;
    if(graphReady&&!wasReady)hf->log(mod,"Sun Dog ready: private drone %llx, MG gun %llx -> private library projectile %u",(unsigned long long)drone,(unsigned long long)gun,bolt);
    if(graphReady)retry=5;
}
void SunDogEntitiesReady(HfMod* mod,HfEvent event,void* user)
{
    entitiesReady=1;graphReady=0;assetsReady=0;magazineRemoved=0;graphFailureLogged=0;retry=0;
    size_t image=0;gameBase=HF_API(mod)->module_base("game.dll",&image);
    if(image!=IMAGE_SIZE){entitiesReady=0;HF_API(mod)->log(mod,"Unsupported game image; Sun Dog disabled");return;}
    if(!HF_API(mod)->load_package(mod,MG_PACKAGE))HF_API(mod)->log(mod,"Sun Dog MG assets not yet ready");
    if(!HF_API(mod)->load_package(mod,ROVER_PACKAGE))HF_API(mod)->log(mod,"Sun Dog Rover assets not yet ready");
}
void SunDogMissionStart(HfMod* mod,const HfEventInfo* info,void* user)
{
    gunInstanceCount=0;graphReady=0;assetsReady=0;impactLogs=0;blastHitLogs=0;lastImpactSource=0;retry=0;
    SunDogTick(mod,0,NULL);
}
void SunDogSpawnObserved(HfMod* mod,const HfEventInfo* info,void* user)
{
    const HfSpawnEvent* e=(const HfSpawnEvent*)info;
    if(e->resource==gun&&gunInstanceCount<32)gunInstances[gunInstanceCount++]=e->entity;
}
void SunDogImpactObserved(HfMod* mod,const HfEventInfo* info,void* user)
{
    const HfExplosionEvent* e=(const HfExplosionEvent*)info;
    if(!PlasmaBlastId(PP_SUN_DOG)||e->type!=PlasmaBlastId(PP_SUN_DOG))return;
    int ours=0;for(unsigned i=0;i<gunInstanceCount;i++)ours|=gunInstances[i]==e->source;
    if(!ours)return;
    lastImpactSource=e->source;lastImpactUpdate=info->update;
    memcpy(lastImpactPosition,e->position,sizeof lastImpactPosition);
    if(impactLogs++<8)
        HF_API(mod)->log(mod,"Sun Dog private Loyalist-style blast request: type %u, source %u, owner %u, at %.2f %.2f %.2f",e->type,e->source,e->owner,e->position[0],e->position[1],e->position[2]);
}
void SunDogDamageObserved(HfMod* mod,const HfEventInfo* info,void* user)
{
    const HfDamageEvent* e=(const HfDamageEvent*)info;
    if(e->kind!=4||!lastImpactSource||blastHitLogs>=16)return;
    float distance=0;
    for(unsigned i=0;i<3;i++){float d=e->position[i]-lastImpactPosition[i];distance+=d*d;}
    int sourceMatches=e->dealer==lastImpactSource;
    int nearRequest=info->update>=lastImpactUpdate&&info->update-lastImpactUpdate<=4&&distance<=25;
    if(!sourceMatches&&!nearRequest)return;
    blastHitLogs++;
    HF_API(mod)->log(mod,"Sun Dog blast damage observation: target %u, amount %d, dealer %u, owner %u, source-match %d, near-request %d",e->target,e->amount,e->dealer,e->owner,sourceMatches,nearRequest);
}
#define SET(C,F,V) gunSet[n++]=(HfSet){HF_FIELD(C,F),V}
int SunDogInit(const HfApi* hf,HfMod* mod)
{
    if(hf->version<16)return 1;bolt=PlasmaShotId(PS_SUN_DOG);if(!bolt)return 1;
    unsigned n=0;
    for(unsigned i=0;i<3;i++)gunSet[n++]=(HfSet){HF_FIELD_AT(ProjectileWeapon,fire_rate,i),HF_F32(80)};
    SET(ProjectileWeapon,infinite_ammo,HF_U8(0));
    SET(ProjectileWeapon,spinup_time,HF_F32(CHARGE_SECONDS));
    SET(ProjectileWeapon,projectile_entity,HF_U64(0));
    SET(ProjectileWeapon,speed_multiplier,HF_F32(1));
    SET(ProjectileWeapon,ejection_effect,HF_U64(0));
    SET(ProjectileWeapon,casing_effect,HF_U64(0));
    SET(ProjectileWeapon,link_effect,HF_U64(0));
    SET(ProjectileWeapon,muzzle_flash,HF_U64(0));
    SET(WeaponMagazine,capacity,HF_U32(SHOTS));
    SET(WeaponMagazine,starting_magazines,HF_U32(1));
    SET(WeaponMagazine,max_magazines,HF_U32(1));
    SET(WeaponMagazine,magazines_from_supply,HF_U32(1));
    SET(WeaponMagazine,chambered,HF_U8(0));
    gunDef=(HfEntityDef){.size=sizeof gunDef,.name=NAME "gun",.base=BASE_GUN,
        .own_all=1,.set=gunSet,.unit=NAME "models/loyalist_body"};
    gun=hf->register_entity(mod,&gunDef);if(!gun)return 1;
    mount[0]=(HfMountDef){.slot=0,.resource=gun};
    droneDef=(HfEntityDef){.size=sizeof droneDef,.name=NAME "drone",.base=BASE_DRONE,
        .model_from=ROVER_DRONE,.own_all=1,.mount=mount};
    drone=hf->register_entity(mod,&droneDef);if(!drone)return 1;
    packSet[0]=(HfSet){HF_FIELD(Deposit,capacity),HF_U32(SPARES)};
    packSet[1]=(HfSet){HF_FIELD(Deposit,start_amount),HF_I32(SPARES)};
    packSet[2]=(HfSet){HF_FIELD(Deposit,refill_amount),HF_U32(SPARES)};
    packDef=(HfEntityDef){.size=sizeof packDef,.name=NAME "backpack",.base=BASE_PACK,.own_all=1,
        .set=packSet,.title="Sun Dog",.designation="AX/PLAS-14"};
    pack=hf->register_entity(mod,&packDef);if(!pack)return 1;
    rackSet[0]=(HfSet){HF_FIELD(HellpodRack,slot0_item),HF_U64(0)};
    rackSet[1]=(HfSet){HF_FIELD(HellpodRack,spawn_count),HF_U32(1)};
    rackDef=(HfEntityDef){.size=sizeof rackDef,.name=NAME "rack",.base=BASE_RACK,.own_all=1,.set=rackSet,
        .title="AX/PLAS-14 \"Sun Dog\""};
    rack=hf->register_entity(mod,&rackDef);if(!rack)return 1;
    editorEntities[0]=(HfEditorEntity){pack,BASE_PACK};
    editorEntities[1]=(HfEditorEntity){rack,BASE_RACK};
    editorEntities[2]=(HfEditorEntity){drone,BASE_DRONE};
    editorEntities[3]=(HfEditorEntity){gun,BASE_GUN};
    payload[0]=rack;payload[1]=0x73F8498BFFDCF415ull;
    HfStratagem s={.size=sizeof s,.base=HF_STRATAGEM_AXAR23_GUARD_DOG,.name=NAME "stratagem",
        .title="Sun Dog",.description="An autonomous drone that fires explosive plasma bolts at a measured pace. Returns to its backpack to reload its 24-shot magazine; carries four spare magazines.",
        .code="LLURDUU",.icon=NAME "icons/sun_dog",.payload=payload,.payload_count=2,
        .package=MG_PACKAGE,.loads_item=HF_ITEM_PLAS15_LOYALIST,
        .editor_like=HF_STRATAGEM_AXAR23_GUARD_DOG,.editor_entities=editorEntities};
    stratagem=hf->add_stratagem(mod,&s);if(!stratagem)return 1;
    /* SDK 15 registers entity cased text as high32(resource_hash(name#text)) ^ 1.
     * Reuse that registered text for loadout; leave the field HUD name_text alone. */
    uint32_t fullName=(uint32_t)(hf->resource_hash(NAME "rack#text")>>32)^1u;
    if(!fullName)fullName=1;
    if(hf_set(mod,stratagem,StratagemSettings,cased_name_text,HF_U32(fullName)))return 1;
    hf->log(mod,"Sun Dog private library projectile; fixed private damage profile; full-charge Loyalist visuals, 24 shots/four spares; 0.75-second spinup and 80 RPM; visible per-shot charging is not implemented");
    return 0;
}
