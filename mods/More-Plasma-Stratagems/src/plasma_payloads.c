/* Gameplay settings owned by this consumer. All table extension is in the
 * external Explosives Library provider. Never edit native damage/blast rows. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "plasma_payloads.h"
#include "explosives_library.h"
#define PREFIX "hade/plas/"
typedef struct DamageSpec {int standard,durable;uint32_t ap[4],demo,stagger,push;} DamageSpec;
typedef struct Profile {
 const char* key;uint32_t donor,directBase,blastBase;uint64_t package;
 float inner,outer,shock;DamageSpec direct,blast;
} Profile;
#define D(S,U,A,B,C,E,F,G,H) {S,U,{A,B,C,E},F,G,H}
static const Profile profiles[PP_COUNT]={
 {PREFIX "pulse",407,61,61,0xA7B23B55209766AEull,3,4,5,D(0,0,0,0,0,0,0,0,0),D(800,800,5,5,5,0,40,35,30)},
 {PREFIX "eagle",407,59,61,0xA7B23B55209766AEull,3,4,5,D(400,200,5,5,5,0,40,35,30),D(800,800,5,5,5,0,40,35,30)},
 {PREFIX "mortar_max",227,58,60,0xA7B23B55209766AEull,2.3f,3,4,D(400,200,4,4,4,0,10,30,15),D(500,500,4,4,4,0,30,35,30)},
 {PREFIX "mortar_over",407,59,61,0xA7B23B55209766AEull,3,4,5,D(400,200,5,5,5,0,10,30,15),D(800,800,5,5,5,0,30,35,30)},
 {PREFIX "scorcher",155,56,306,0xC51F160470B34AE3ull,1,2,2,D(100,50,2,2,2,0,10,20,10),D(100,100,3,0,0,0,10,10,7)},
 {PREFIX "sun_dog",126,62,315,0xBE6C260FADCB8719ull,2.9f,3,4,D(125,50,3,3,3,0,10,20,10),D(200,200,3,3,3,0,10,35,30)},
 {PREFIX "beel_barrage",407,262,61,0xA7B23B55209766AEull,3,4,5,D(3500,3500,7,7,6,6,50,20,20),D(900,900,5,5,5,0,50,35,30)}
};
#undef D
typedef struct ShotSpec {uint32_t base,visual;enum PlasmaProfile profile;const char* name;} ShotSpec;
static const ShotSpec shotSpecs[PS_COUNT]={
 {194,193,PP_ORBITAL,PREFIX "pulse_a"},{137,193,PP_ORBITAL,PREFIX "pulse_b"},
 {194,193,PP_EAGLE,PREFIX "eagle_shell"},{346,165,PP_MORTAR_MAX,PREFIX "mortar_max_shell"},
 {346,193,PP_MORTAR_OVER,PREFIX "mortar_over_shell"},{142,0,PP_SCORCHER,PREFIX "scorcher_bolt"},
 {341,0,PP_SUN_DOG,PREFIX "sun_dog_bolt"},{194,193,PP_BARRAGE,PREFIX "barrage_a"},
 {137,193,PP_BARRAGE,PREFIX "barrage_b"}
};
static uint32_t directIds[PP_COUNT],damageIds[PP_COUNT],blasts[PP_COUNT],shots[PS_COUNT];
static const char* directNames[PP_COUNT]={PREFIX "pulse/direct",PREFIX "eagle/direct",PREFIX "mortar_max/direct",PREFIX "mortar_over/direct",PREFIX "scorcher/direct",PREFIX "sun_dog/direct",PREFIX "barrage/direct"};
static const char* blastNames[PP_COUNT]={PREFIX "pulse/blast",PREFIX "eagle/blast",PREFIX "mortar_max/blast",PREFIX "mortar_over/blast",PREFIX "scorcher/blast",PREFIX "sun_dog/blast",PREFIX "barrage/blast"};
static int rowsReady,active,waitingLogged;
static uint32_t inertDamage;
static float retry;
int PlasmaPayloadsReady(void){return active;}
uint32_t PlasmaShotId(enum PlasmaShot s){return s>=0&&s<PS_COUNT?shots[s]:0;}
uint32_t PlasmaBlastId(enum PlasmaProfile p){return p>=0&&p<PP_COUNT?blasts[p]:0;}
/* Queue owned defaults during init so HellForge applies load-order precedence.
 * Never wipe a live row or reapply damage when the external registry activates. */
static int QueueDamageDefaults(HfMod* mod,uint32_t id,const DamageSpec* spec){
 if(hf_set(mod,id,DamageInfo,standard_damage,HF_I32(spec->standard))||
    hf_set(mod,id,DamageInfo,durable_damage,HF_I32(spec->durable)))return 0;
 for(unsigned i=0;i<4;i++){
  HfField f=HF_FIELD_AT(DamageInfo,armor_penetration,i);HfValue value=HF_U32(spec->ap[i]);
  if(HF_API(mod)->set_field(mod,id,&f,&value))return 0;
 }
 if(hf_set(mod,id,DamageInfo,demolition,HF_U32(spec->demo))||
    hf_set(mod,id,DamageInfo,stagger,HF_U32(spec->stagger))||
    hf_set(mod,id,DamageInfo,push_force,HF_U32(spec->push)))return 0;
 const HfSet status[]={
  {HF_FIELD(DamageInfo,status_1_type),HF_U32(0)},{HF_FIELD(DamageInfo,status_1_strength),HF_F32(0)},
  {HF_FIELD(DamageInfo,status_2_type),HF_U32(0)},{HF_FIELD(DamageInfo,status_2_strength),HF_F32(0)},
  {HF_FIELD(DamageInfo,status_3_type),HF_U32(0)},{HF_FIELD(DamageInfo,status_3_strength),HF_F32(0)},
  {HF_FIELD(DamageInfo,status_4_type),HF_U32(0)},{HF_FIELD(DamageInfo,status_4_strength),HF_F32(0)}
 };
 for(unsigned i=0;i<sizeof status/sizeof status[0];i++)
  if(HF_API(mod)->set_field(mod,id,&status[i].field,&status[i].value))return 0;
 return 1;
}
void PlasmaPayloadsRowsReady(HfMod* mod){
 const HfApi* hf=HF_API(mod);rowsReady=0;active=0;retry=0;
 HfDamageInfo* direct[PP_COUNT];HfDamageInfo* damage[PP_COUNT];HfProjectileSettings* projectiles[PS_COUNT];
 for(unsigned i=0;i<PP_COUNT;i++){
  if(i==PP_SCORCHER)continue;
  direct[i]=(HfDamageInfo*)hf->damage_row(directIds[i]);damage[i]=(HfDamageInfo*)hf->damage_row(damageIds[i]);
  if(!direct[i]||direct[i]->id!=directIds[i]||!damage[i]||damage[i]->id!=damageIds[i])return;
 }
 for(unsigned i=0;i<PS_COUNT;i++){
  if(i==PS_SCORCHER)continue;
  projectiles[i]=(HfProjectileSettings*)hf->projectile_row(shots[i]);if(!projectiles[i]||projectiles[i]->type!=shots[i])return;
 }
 /* Defaults were queued at init. Readiness must not touch rows other mods edited. */
 rowsReady=1;
}
void PlasmaPayloadsTick(HfMod* mod,float dt){
 if(!rowsReady||active)return;retry-=dt;if(retry>0)return;retry=1;
 const HfApi* hf=HF_API(mod);const ElApi* lib=ElFind();
 if(!lib){if(!waitingLogged)hf->log(mod,"MPS LIBRARY WAITING: enable Explosives Library ABI 1 (0.3.0 recommended on HellForge 0.4.0); owned stratagems disabled");waitingLogged=1;return;}
 for(unsigned i=0;i<PP_COUNT;i++){
  if(i==PP_SCORCHER)continue;
  /* Eagle retains its private direct-hit row, but uses the same blast as
   * Orbital Strike/Pulse in both balance presets. No second EL slot. */
  if(i==PP_EAGLE){blasts[i]=blasts[PP_ORBITAL];if(!blasts[i])return;continue;}
  if(blasts[i])continue;const Profile* p=&profiles[i];
  ElExplosion e={.size=sizeof e,.base=p->donor,.damage=damageIds[i],.flags=EL_RADII|EL_SHRAPNEL,
   .name=p->key,.package=p->package,.inner_radius=p->inner,.outer_radius=p->outer,.shockwave_radius=p->shock,.shrapnel_count=0};
  blasts[i]=lib->register_explosion(&e);if(!blasts[i])return;
 }
 HfProjectileSettings* rows[PS_COUNT];
 for(unsigned i=0;i<PS_COUNT;i++){
  if(i==PS_SCORCHER)continue;
  rows[i]=(HfProjectileSettings*)hf->projectile_row(shots[i]);if(!rows[i]||rows[i]->type!=shots[i])return;
 }
 for(unsigned i=0;i<PS_COUNT;i++){
  if(i==PS_SCORCHER)continue;
  unsigned p=shotSpecs[i].profile;rows[i]->impact_explosion=blasts[p];rows[i]->expiry_explosion=0;
  hf->log(mod,"MPS PRIVATE shot=%u profile=%s damage=%u explosion=%u",shots[i],profiles[p].key,directIds[p],blasts[p]);
 }
 active=1;hf->log(mod,"MPS LIBRARY ACTIVE: five private explosions, thirteen private damage rows, eight private projectiles; Scorcher Sentry uses native projectile 142; Pulse/Eagle share blast demolition 40; no shared native damage edits; fixed balance");
}
int PlasmaPayloadsInit(const HfApi* hf,HfMod* mod){
 if(hf->version<16||strcmp(hf->build_id(),"25480438"))return 1;shots[PS_SCORCHER]=142;blasts[PP_SCORCHER]=155;
 for(unsigned i=0;i<PP_COUNT;i++){
  if(i==PP_SCORCHER)continue;
  HfDamage d={.size=sizeof d,.base=profiles[i].directBase,.name=directNames[i],.scale=1};directIds[i]=hf->add_damage(mod,&d);
  d.base=profiles[i].blastBase;d.name=blastNames[i];damageIds[i]=hf->add_damage(mod,&d);
  if(!directIds[i]||!damageIds[i]||!QueueDamageDefaults(mod,directIds[i],&profiles[i].direct)||!QueueDamageDefaults(mod,damageIds[i],&profiles[i].blast))return 1;
 }
 HfDamage zero={.size=sizeof zero,.base=61,.name=PREFIX "inert_damage",.scale=1};
 inertDamage=hf->add_damage(mod,&zero);if(!inertDamage)return 1;
 const DamageSpec inert={0};if(!QueueDamageDefaults(mod,inertDamage,&inert))return 1;
 for(unsigned i=0;i<PS_COUNT;i++){
  if(i==PS_SCORCHER)continue;
  const ShotSpec* s=&shotSpecs[i];HfProjectile p={.size=sizeof p,.base=s->base,.name=s->name,.damage=directIds[s->profile],.visual_from=s->visual};
  if(s->visual){p.flight_effect=0xA424C1FF90103592ull;if(s->visual==193)p.spawn_effect=0x386423966E9FF9A2ull;}
  shots[i]=hf->add_projectile(mod,&p);if(!shots[i])return 1;
  if(hf_set(mod,shots[i],ProjectileSettings,impact_explosion,HF_U32(0))||hf_set(mod,shots[i],ProjectileSettings,expiry_explosion,HF_U32(0)))return 1;
 }
 return 0;
}
typedef struct Gate {uint32_t type,stable,select,enable;} Gate;
static Gate gates[6];static unsigned gateCount;
void PlasmaGateStratagem(HfMod* mod,uint32_t type){
 const HfApi* hf=HF_API(mod);HfStratagemSettings* row=(HfStratagemSettings*)hf->stratagem_row(type);
 if(!row||row->type!=type)return;unsigned i;
 for(i=0;i<gateCount;i++)if(gates[i].type==type)break;
 uint32_t select,enable;memcpy(&select,(uint8_t*)row+0x80,4);memcpy(&enable,(uint8_t*)row+0xc0,4);
 if(i==gateCount){if(gateCount==6)return;gates[gateCount++]=(Gate){type,row->stable_id,select&2u,enable&1u};}
 Gate* g=&gates[i];if(g->stable!=row->stable_id)return;
 select=(select&~2u)|(active?g->select:0);enable=(enable&~1u)|(active?g->enable:0);
 memcpy((uint8_t*)row+0x80,&select,4);memcpy((uint8_t*)row+0xc0,&enable,4);
}
