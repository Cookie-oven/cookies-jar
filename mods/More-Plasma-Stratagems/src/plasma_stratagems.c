/* Library-backed balance test. Engine registration belongs to the external provider. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"
#include "plasma_icons.h"
#include "menu/plasma_menu.h"
#include "sun_dog.h"
#include "plasma_barrage.h"
#include "beel_barrage.h"
#include "plasma_payloads.h"
#ifndef PLASMA_TEST
int MpsEdictInit(const HfApi*,HfMod*);
int MpsParagonInit(const HfApi*,HfMod*);
#endif
#define NAME "hade/plasma_stratagems/"
#define MODEL_NAME "hade/plasma_stratagems/models/"
#define ORBITAL_120MM_ENTITY 0x2D3BD00B1ED411B1ull
#define EAGLE_GAS_ENTITY 0xDBB286AD7ED9DF96ull
#define ORBITAL_PACKAGE 0x25B8CFF26C7C0112ull
#define EAGLE_PACKAGE 0xD2CEBF1FEDB86A19ull
#define EPOCH_PACKAGE 0xA7B23B55209766AEull
#define SCORCHER_PACKAGE 0xC51F160470B34AE3ull
#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
static HfMod* nativeMod;
static HfRef orbitalEntity,eagleEntity,mortarEntity,scorcherEntity;
static uint32_t orbitalType,eagleType,mortarType,scorcherType;
static uint32_t orbitalProjectile,orbitalProjectileB,eagleProjectile;
static uint32_t mortarProjectileMax,mortarProjectileOver;
static int entitiesReady,projectilesReady,mortarOvercharged;
static int scorcherAmmoAdjusted;
static float retryDelay;
static HfSet orbitalSet[24],mortarSet[8],scorcherSet[12];
/* Firing audio/muzzle belong to the weapon component, not its projectile. */
static const HfCopy scorcherEffects[]={
    HF_COPY_GROUP(HF_ENTITY_PLAS1_SCORCHER,ProjectileWeapon,firing_sounds),
    {HF_ENTITY_PLAS1_SCORCHER,HF_FIELD(ProjectileWeapon,muzzle_flash)},
    {HF_ENTITY_PLAS1_SCORCHER,HF_FIELD(ProjectileWeapon,shockwave_type)},
    {HF_ENTITY_PLAS1_SCORCHER,HF_FIELD(ProjectileWeapon,use_faint_shockwave)},
    {0}
};
static HfEntityDef orbitalDef,eagleDef,mortarDef,scorcherDef;
static const HfSet eagleDefaults[]={
    {HF_FIELD(Eagle,airstrike_pattern),HF_I32(3)},
    {HF_FIELD(Eagle,drop_interval),HF_F32(.12f)},
    {0}
};
static uint64_t orbitalPayload[1],eaglePayload[1],mortarPayload[2],scorcherPayload[2];
static int ConfigureMortar(HfMod* mod);
static int ConfigureAll(HfMod* mod);
static void GateSelection(HfMod* mod){
 PlasmaGateStratagem(mod,orbitalType);PlasmaGateStratagem(mod,eagleType);
 PlasmaGateStratagem(mod,mortarType);PlasmaGateStratagem(mod,scorcherType);
}
int PlasmaMortarOvercharged(void){return mortarOvercharged;}
int PlasmaMortarModeSet(int overcharged)
{
    if(overcharged!=0&&overcharged!=1)return 0;
    mortarOvercharged=overcharged;
    return !entitiesReady||!PlasmaPayloadsReady()||ConfigureMortar(nativeMod);
}
/* Entity selectors are SDK-checked private records. Carrier edits below are
 * only on added projectile rows; shared native projectiles/blasts stay intact. */
static int ConfigureWeapon(HfMod* mod,HfRef ref,uint32_t projectile)
{
    HfProjectileWeapon* w=hf_record(mod,ref,HfProjectileWeapon);
    HfWeaponMagazine* m=hf_record(mod,ref,HfWeaponMagazine);
    if(!w||!m)return 0;
    w->projectile=projectile;m->first_projectile=projectile;
    for(unsigned i=0;i<32;i++)m->pattern[i]=projectile;
    uint32_t stride=0;
    uintptr_t rounds=HF_API(mod)->component_record("WeaponRoundsComponentData",ref,&stride);
    if(rounds&&stride==sizeof(HfWeaponRounds)) {
        HfWeaponRounds* r=(HfWeaponRounds*)rounds;
        r->primary_projectile=projectile;r->alternate_projectile=projectile;
    }
    return 1;
}
static int ConfigureMortar(HfMod* mod)
{return ConfigureWeapon(mod,mortarEntity,mortarOvercharged?mortarProjectileOver:mortarProjectileMax);}
static int ConfigureEagle(HfMod* mod)
{
    HfEagle* e=hf_record(mod,eagleEntity,HfEagle);
    if(!e)return 0;
    uint32_t kind=0,old=0;
    memcpy(&kind,(uint8_t*)e+0x10,4);memcpy(&old,(uint8_t*)e+0x18,4);
    if(kind!=5||(old!=188&&old!=eagleProjectile))return 0;
    memcpy((uint8_t*)e+0x18,&eagleProjectile,4);
    /* Flight defaults are declared at registration; preserve live editor overrides. */
    return 1;
}
static int ConfigureAll(HfMod* mod)
{
    if(!entitiesReady||!projectilesReady||!PlasmaPayloadsReady())return 0;
    HfBombardment* o=hf_record(mod,orbitalEntity,HfBombardment);
    if(!o)return 0;
    o->shells[0]=orbitalProjectile;o->shells[1]=orbitalProjectileB;o->shells[2]=orbitalProjectileB;
    for(unsigned i=3;i<8;i++)o->shells[i]=0;
    if(!scorcherAmmoAdjusted){
        HfWeaponMagazine* magazine=hf_record(mod,scorcherEntity,HfWeaponMagazine);
        if(!magazine)return 0;
        uint32_t base=magazine->capacity;
        magazine->capacity=base>=33?base-33:0;
        scorcherAmmoAdjusted=1;
        HF_API(mod)->log(mod,"Scorcher Sentry base ammunition: %u -> %u (-33); cooldown 120 seconds",base,magazine->capacity);
    }
    int eagle=ConfigureEagle(mod),mortar=ConfigureMortar(mod);
    int sentry=ConfigureWeapon(mod,scorcherEntity,PlasmaShotId(PS_SCORCHER));
    return eagle&&mortar&&sentry;
}
static void Ready(HfMod* mod,HfEvent event,void* user)
{
    entitiesReady=1;retryDelay=0;GateSelection(mod);
    const HfApi* hf=HF_API(mod);
    const uint64_t packages[]={ORBITAL_PACKAGE,EAGLE_PACKAGE,EPOCH_PACKAGE,SCORCHER_PACKAGE};
    for(unsigned i=0;i<sizeof packages/sizeof *packages;i++)hf->load_package(mod,packages[i]);
    ConfigureAll(mod);
    SunDogEntitiesReady(mod,event,user);
    PlasmaBarrageEntitiesReady(mod,event,user);
    const HfProjectileWeapon* s=hf_record(mod,scorcherEntity,HfProjectileWeapon);
    if(s)hf->log(mod,"Scorcher sentry firing effects: MIDI %u, single %08x, mode4 %08x, mode7 %08x, loop %08x/%08x, muzzle %llx, casing %llx",s->use_midi_event_system,s->fire_single_audio_event,s->fire_single_audio_event_mode4,s->fire_single_audio_event_mode7,s->fire_loop_start_audio_event,s->fire_loop_stop_audio_event,(unsigned long long)s->muzzle_flash,(unsigned long long)s->casing_effect);
}
static void ProjectilesReady(HfMod* mod,HfEvent event,void* user){
 PlasmaPayloadsRowsReady(mod);projectilesReady=1;retryDelay=0;GateSelection(mod);
}
static void Tick(HfMod* mod,float dt,void* user)
{
    PlasmaMenuTick(dt);
    PlasmaPayloadsTick(mod,dt);GateSelection(mod);
    BeelBarrageTick(mod,dt,user);
    SunDogTick(mod,dt,user);
    PlasmaBarrageTick(mod,dt);
    if(!entitiesReady||!projectilesReady)return;
    retryDelay-=dt;if(retryDelay>0)return;retryDelay=1;
    ConfigureAll(mod);
}
static void Called(HfMod* mod,const HfEventInfo* info,void* user)
{
    BeelBarrageCalled(mod,info,user);
    const HfStratagemEvent* e=(const HfStratagemEvent*)info;
    if(e->type!=orbitalType&&e->type!=eagleType&&e->type!=mortarType&&e->type!=scorcherType)return;
    retryDelay=0;ConfigureAll(mod);
    HF_API(mod)->log(mod,"Plasma stratagem call %u: orbital %u/%u, Eagle %u, mortar %u, sentry %u; private library payloads; no shared damage window",e->type,orbitalProjectile,orbitalProjectileB,eagleProjectile,mortarOvercharged?mortarProjectileOver:mortarProjectileMax,PlasmaShotId(PS_SCORCHER));
}
/* Diagnostic observations only. Damage timing/source correlations are not exact attribution. */
typedef struct RecentBlast {uint32_t type,source;uint64_t update;float position[3];} RecentBlast;
static RecentBlast recent[8];
static unsigned requests,hits;
static int RelevantBlast(uint32_t type)
{for(unsigned i=0;i<PP_COUNT;i++)if(type&&type==PlasmaBlastId((enum PlasmaProfile)i))return 1;return 0;}
static void ExplosionObserved(HfMod* mod,const HfEventInfo* info,void* user)
{
    SunDogImpactObserved(mod,info,user);
    const HfExplosionEvent* e=(const HfExplosionEvent*)info;
    if(!RelevantBlast(e->type))return;
    RecentBlast* r=&recent[requests%8];r->type=e->type;r->source=e->source;r->update=info->update;
    memcpy(r->position,e->position,sizeof r->position);
    if(requests++<24)HF_API(mod)->log(mod,"Private library blast request: type %u, source %u, owner %u, position %.2f %.2f %.2f",e->type,e->source,e->owner,e->position[0],e->position[1],e->position[2]);
}
static void DamageObserved(HfMod* mod,const HfEventInfo* info,void* user)
{
    SunDogDamageObserved(mod,info,user);
    const HfDamageEvent* e=(const HfDamageEvent*)info;
    if(e->kind!=4||hits>=32)return;
    unsigned count=requests<8?requests:8;
    for(unsigned i=0;i<count;i++) {
        const RecentBlast* r=&recent[i];
        if(info->update<r->update||info->update-r->update>4)continue;
        float distance=0;for(unsigned j=0;j<3;j++){float d=e->position[j]-r->position[j];distance+=d*d;}
        int source=r->source&&r->source==e->dealer;
        if(!source&&distance>144)continue;
        hits++;HF_API(mod)->log(mod,"Explosion damage observation: private request %u, target %u, amount %d, dealer %u, source-match %d, distance-squared %.2f",r->type,e->target,e->amount,e->dealer,source,distance);break;
    }
}
static void MissionStarted(HfMod* mod,const HfEventInfo* info,void* user)
{SunDogMissionStart(mod,info,user);requests=hits=0;memset(recent,0,sizeof recent);retryDelay=0;ConfigureAll(mod);}
static void SentrySettings(HfSet* set,float rpm,uint32_t capacity)
{
    unsigned n=0;
    set[n++]=(HfSet){HF_FIELD_AT(ProjectileWeapon,fire_rate,1),HF_F32(rpm)};
    if(capacity)set[n++]=(HfSet){HF_FIELD(WeaponMagazine,capacity),HF_U32(capacity)};
    set[n]=(HfSet){0};
}
static void SpawnObserved(HfMod* mod,const HfEventInfo* info,void* user)
{SunDogSpawnObserved(mod,info,user);BeelBarrageSpawned(mod,info,user);}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf,HfMod* mod)
{
    if(PlasmaPayloadsInit(hf,mod))return 1;nativeMod=mod;
    orbitalProjectile=PlasmaShotId(PS_BARRAGE_A);orbitalProjectileB=PlasmaShotId(PS_BARRAGE_B);
    eagleProjectile=PlasmaShotId(PS_EAGLE);
    mortarProjectileMax=PlasmaShotId(PS_MORTAR_MAX);mortarProjectileOver=PlasmaShotId(PS_MORTAR_OVER);
    unsigned n=0;
    orbitalSet[n++]=(HfSet){HF_FIELD(Bombardment,shells_per_salvo),HF_U32(6)};
    orbitalSet[n++]=(HfSet){HF_FIELD(Bombardment,salvos),HF_U32(1)};
    orbitalSet[n++]=(HfSet){HF_FIELD(Bombardment,shell_interval),HF_F32(.12f)};
    orbitalSet[n++]=(HfSet){HF_FIELD(Bombardment,shell_interval_random),HF_F32(0)};
    orbitalSet[n++]=(HfSet){HF_FIELD(Bombardment,scatter),HF_F32(12)};
    orbitalSet[n++]=(HfSet){HF_FIELD(Bombardment,salvo_scatter),HF_F32(0)};
    orbitalSet[n++]=(HfSet){HF_FIELD(Bombardment,walking_speed),HF_F32(0)};
    /* Same three-entry native shell pattern as the 120mm / Beelzebub. Direct
     * assignment on entities-ready avoids unsupported-reference catalogue edits. */
    orbitalDef=(HfEntityDef){.size=sizeof orbitalDef,.name=NAME "orbital_payload",.base=ORBITAL_120MM_ENTITY,.own_all=1,.set=orbitalSet};
    eagleDef=(HfEntityDef){.size=sizeof eagleDef,.name=NAME "eagle_payload",.base=EAGLE_GAS_ENTITY,.own_all=1,.set=eagleDefaults};
    SentrySettings(mortarSet,60,18);SentrySettings(scorcherSet,350,0);
    unsigned fx=1;
    scorcherSet[fx++]=(HfSet){HF_FIELD(ProjectileWeapon,ejection_effect),HF_U64(0)};
    scorcherSet[fx++]=(HfSet){HF_FIELD(ProjectileWeapon,casing_effect),HF_U64(0)};
    scorcherSet[fx++]=(HfSet){HF_FIELD(ProjectileWeapon,link_effect),HF_U64(0)};
    scorcherSet[fx++]=(HfSet){HF_FIELD(ProjectileWeapon,casing_audio_event),HF_U32(0)};
    scorcherSet[fx++]=(HfSet){HF_FIELD(ProjectileWeapon,casing_playbacks),HF_U32(0)};
    scorcherSet[fx++]=(HfSet){HF_FIELD(ProjectileWeapon,casing_impact_type),HF_U32(0)};
    scorcherSet[fx]=(HfSet){0};
    mortarDef=(HfEntityDef){.size=sizeof mortarDef,.name=NAME "plasma_mortar_entity",.base=HF_ENTITY_AM12_MORTAR_SENTRY,.unit=MODEL_NAME "plasma_mortar",.own_all=1,.set=mortarSet,.title="Plasma Mortar Sentry",.designation="A/PM-12"};
    scorcherDef=(HfEntityDef){.size=sizeof scorcherDef,.name=NAME "scorcher_sentry_entity",.base=HF_ENTITY_AMG43_MACHINE_GUN_SENTRY,.unit=MODEL_NAME "scorcher_sentry",.own_all=1,.set=scorcherSet,.copy=scorcherEffects,.title="Scorcher Sentry",.designation="A/PLAS-1"};
    orbitalEntity=hf->register_entity(mod,&orbitalDef);eagleEntity=hf->register_entity(mod,&eagleDef);
    mortarEntity=hf->register_entity(mod,&mortarDef);scorcherEntity=hf->register_entity(mod,&scorcherDef);
    if(!orbitalEntity||!eagleEntity||!mortarEntity||!scorcherEntity)return 1;
    orbitalPayload[0]=orbitalEntity;eaglePayload[0]=eagleEntity;
    mortarPayload[0]=mortarEntity;mortarPayload[1]=SUPPORT_HELLPOD;
    scorcherPayload[0]=scorcherEntity;scorcherPayload[1]=SUPPORT_HELLPOD;
    HfStratagem s={.size=sizeof s,.base=HF_STRATAGEM_ORBITAL_GAS_STRIKE,.name=NAME "orbital_plasma_strike",.title="Orbital Plasma Strike",
        .description="A concentrated volley of superheated plasma shells fired from orbit. Each shell bursts in a searing blast across the target area.",.code="LLURDDR",.icon=ORBITAL_PLASMA_ICON,.cooldown=120,
        .payload=orbitalPayload,.payload_count=1,.package=ORBITAL_PACKAGE,.loads_item=HF_ITEM_PLAS45_EPOCH,.flags=HF_TRAIT_ORBITAL|HF_TRAIT_EXPLOSIVE};
    orbitalType=hf->add_stratagem(mod,&s);
    if(!orbitalType||hf_set(mod,orbitalType,StratagemSettings,call_in_time,HF_F32(2)))return 1;
    s=(HfStratagem){.size=sizeof s,.base=HF_STRATAGEM_EAGLE_GAS_AIRSTRIKE,.name=NAME "eagle_plasma_airstrike",.title="Eagle Plasma Airstrike",
        .description="An Eagle strike dropping a line of shells that burst as heavy plasma blasts.",.code="LLURDDU",.icon=EAGLE_PLASMA_ICON,
        .payload=eaglePayload,.payload_count=1,.package=EAGLE_PACKAGE,.loads_item=HF_ITEM_PLAS45_EPOCH,.flags=HF_TRAIT_EAGLE|HF_TRAIT_EXPLOSIVE};
    eagleType=hf->add_stratagem(mod,&s);
    s=(HfStratagem){.size=sizeof s,.base=HF_STRATAGEM_AM12_MORTAR_SENTRY,.name=NAME "plasma_mortar_sentry",.title="Plasma Mortar Sentry",
        .description="An automated mortar that launches charged plasma shells in a high arc. Choose Max Charge or Overcharge in the mod options. Keep clear of enemies approaching its firing position.",.code="LLURDLR",.icon=MORTAR_PLASMA_ICON,.cooldown=180,
        .payload=mortarPayload,.payload_count=2,.package=0x8C5A99A9A40D5B8Dull,.loads_item=HF_ITEM_PLAS45_EPOCH,.flags=HF_TRAIT_HELLPOD|HF_TRAIT_SENTRY|HF_TRAIT_EXPLOSIVE};
    mortarType=hf->add_stratagem(mod,&s);
    s=(HfStratagem){.size=sizeof s,.base=HF_STRATAGEM_AMG43_MACHINE_GUN_SENTRY,.name=NAME "scorcher_sentry",.title="Scorcher Sentry",.cooldown=120,
        .description="An automated sentry firing explosive plasma bolts at a steady rate, sweeping approaching enemies with plasma.",.code="LLURDLU",.icon=SCORCHER_SENTRY_ICON,
        .payload=scorcherPayload,.payload_count=2,.package=0x154BD6143819DF7Dull,.loads_item=HF_ITEM_PLAS1_SCORCHER,.flags=HF_TRAIT_HELLPOD|HF_TRAIT_SENTRY|HF_TRAIT_EXPLOSIVE};
    scorcherType=hf->add_stratagem(mod,&s);
    if(!eagleType||!mortarType||!scorcherType||SunDogInit(hf,mod)||PlasmaBarrageInit(hf,mod,PlasmaShotId(PS_ORBITAL_A),PlasmaShotId(PS_ORBITAL_B)))return 1;
    hf->on(mod,HF_EVENT_ENTITIES_READY,Ready,NULL);
    hf->on(mod,HF_EVENT_PROJECTILES_READY,ProjectilesReady,NULL);
    hf->subscribe(mod,HF_ON_STRATAGEM,Called,NULL,0);hf->subscribe(mod,HF_ON_MISSION_START,MissionStarted,NULL,0);
    hf->subscribe(mod,HF_ON_MISSION_END,BeelBarrageMissionEnd,NULL,0);
    hf->subscribe(mod,HF_ON_SPAWN,SpawnObserved,NULL,0);
    hf->subscribe(mod,HF_ON_EXPLOSION,ExplosionObserved,NULL,0);hf->subscribe(mod,HF_ON_DAMAGE,DamageObserved,NULL,0);
    if(!hf->on_game_thread(mod,Tick,NULL)){hf->log(mod,"MPS DISABLED: normal game-thread callback registration failed; see modloader.log");return 1;}
#ifdef PLASMA_TEST
    PlasmaMenuInit(mod,L"C:\\HD2-Modding\\Super-Destroyer-Cassette-Futurism\\build\\plasma-stratagems-library\\test-options.ini");
#else
    PlasmaMenuInit(mod,NULL);
#endif
    #ifndef PLASMA_TEST
    if(MpsEdictInit(hf,mod)||MpsParagonInit(hf,mod))return 1;
    #endif
    hf->log(mod,"More Plasma Stratagems 2.3.0: REQUIRES Explosives Library ABI 1 (0.3.0 recommended on HellForge 0.4.0); fixed private payload profiles; warbond requirements removed; Scorcher underside corrected; menu and identities retained");
    return 0;
}
