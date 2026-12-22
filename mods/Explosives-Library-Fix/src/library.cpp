/* Experimental shared registry, supported game build 25480438 only. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stddef.h>
#include "../include/explosives_library.h"
extern "C" { /* cookie: built as C++ by HellForge; keep the C symbol names the .cpp files and the SDK expect */
#define IMAGE_SIZE 0x4744000u
static uintptr_t gameBase;
#include "registry_patch.h"
static HfMod* owner;
static const HfApi* api;
static int rowsReady,failed,resync;
static DWORD gameThread;
static float retry;
static unsigned used;          /* slots taken */
static unsigned char taken[64]; /* cookie fix 2026-11-18: slot i is explosion NX_PRIVATE + i */
/* cookie fix 2026-11-18 (co-op): ids were handed out in arrival order, and the order the consumers register in
 * depends on when each donor package turns resident on that machine, so two machines could give the same explosion
 * different ids (a client then plays the wrong blast, or an empty slot). Now the slot comes from the name: the known
 * consumers' keys have fixed slots, any other key a slot from a hash of its name (16..63, probing on a clash). Same mods,
 * same ids, whatever the order. */
static const char* const kFixedKeys[]={
 "hade/plas/pulse","hade/plas/eagle","hade/plas/mortar_max","hade/plas/mortar_over","hade/plas/scorcher",
 "hade/plas/sun_dog","hade/plas/beel_barrage","hade/sear/blast","cookie/liberator_explosive/blast",
 "cookie/lightning_pacifier/arc_zap","cookie/speargun/he_blast","cookie/pulsar/blast","cookie/leadwall/backblast","cookie/fire_mortar/napalm"};
#define EL_FIXED_SLOTS 16u
static unsigned lastProbe; /* collisions the last hashed name met (0: its own slot) */
static int SlotFor(const char* name){
 lastProbe=0;
 for(unsigned i=0;i<sizeof kFixedKeys/sizeof kFixedKeys[0];i++)if(!strcmp(kFixedKeys[i],name))return taken[i]?-1:(int)i;
 uint32_t h=2166136261u;for(const char* c=name;*c;c++){h^=(uint8_t)*c;h*=16777619u;}
 for(unsigned k=0;k<64u-EL_FIXED_SLOTS;k++){unsigned s=EL_FIXED_SLOTS+(h+k)%(64u-EL_FIXED_SLOTS);if(!taken[s]){lastProbe=k;return (int)s;}}
 return -1;
}
static HfExplosionSettings rows[64] __attribute__((aligned(8)));
static ElExplosion specs[64];
static char names[64][128];
static int Same(const ElExplosion* a,const ElExplosion* b){
 return a->base==b->base&&a->damage==b->damage&&a->flags==b->flags&&a->package==b->package&&
 (!(a->flags&EL_RADII)||(a->inner_radius==b->inner_radius&&a->outer_radius==b->outer_radius&&a->shockwave_radius==b->shockwave_radius))&&
 (!(a->flags&EL_SHRAPNEL)||a->shrapnel_count==b->shrapnel_count);
}
#include "editor_bridge.h"
static uint32_t RegisterImpl(const ElExplosion* d){
 if(!nxReady||GetCurrentThreadId()!=gameThread||!d||d->size!=sizeof *d||!d->name||!d->name[0]||
    strlen(d->name)>127||!strchr(d->name,'/')||!d->base||d->base>=423||d->flags&~(EL_RADII|EL_SHRAPNEL|EL_NO_EFFECT|EL_NO_SHAKE|EL_NO_ARC|EL_NO_SOUND)||
    !d->damage||!api->damage_row(d->damage))return 0;
 if((d->flags&EL_RADII)&&(!isfinite(d->inner_radius)||!isfinite(d->outer_radius)||!isfinite(d->shockwave_radius)||
   d->inner_radius<0||d->outer_radius<d->inner_radius||d->shockwave_radius<d->outer_radius))return 0;
 for(unsigned i=0;i<64;i++)if(taken[i]&&!strcmp(names[i],d->name))return Same(&specs[i],d)?NX_PRIVATE+i:0;
 int slot=SlotFor(d->name);if(slot<0)return 0;
 if(d->package&&api->load_package(owner,d->package)!=HF_PACKAGE_RESIDENT)return 0;
 /* cookie.8: the donor through the game's own table, the copy into the slot's row of HellForge's table */
 HfExplosionSettings row;if(!NxDonor(api,d->base,&row))return 0;
 uintptr_t live=NxLive(api,(unsigned)slot);if(!live)return 0;
 uintptr_t aux=0;uint64_t count=0;memcpy(&aux,(uint8_t*)&row+40,8);memcpy(&count,(uint8_t*)&row+48,8);
 if(count){uint8_t probe;if(!aux||api->read(aux,&probe,1))return 0;}
 uint32_t id=NX_PRIVATE+(uint32_t)slot;memcpy(&row,&id,4);row.damage=d->damage;
 if(d->flags&EL_RADII){row.inner_radius=d->inner_radius;row.outer_radius=d->outer_radius;row.shockwave_radius=d->shockwave_radius;}
 if(d->flags&EL_SHRAPNEL)row.shrapnel_count=d->shrapnel_count;
 /* cookie fork 0.3.0-cookie.6: a blast without its particle effect (+56, a u64 resource: 78 of the game's 422 rows have none)
    and/or without its aux list (+40 pointer, +48 count: the camera shake; 22 rows have none) */
 if(d->flags&EL_NO_EFFECT)memset((uint8_t*)&row+56,0,8);
 if(d->flags&EL_NO_SHAKE)memset((uint8_t*)&row+40,0,16);
 /* 0.3.0-cookie.6: no arcs from the copy (+120, the ArcSettings row it spawns: 15 on the De-Escalator's, 0 on 419 of 422 rows) */
 if(d->flags&EL_NO_ARC)memset((uint8_t*)&row+120,0,4);
 /* 0.3.0-cookie.7: no sound from the copy (+64, the u32 audio event id; field names from filediver's explosion_settings.go) */
 if(d->flags&EL_NO_SOUND)memset((uint8_t*)&row+64,0,4);
 rows[slot]=row;editorDefaults[slot]=row;specs[slot]=*d;strcpy(names[slot],d->name);specs[slot].name=names[slot];taken[slot]=1;
 memcpy((void*)live,&rows[slot],sizeof row);used++;
 api->log(owner,"EL REGISTER name=%s explosion=%u (slot %d) donor=%u private_damage=%u radii=%.2f/%.2f/%.2f",d->name,id,slot,d->base,d->damage,row.inner_radius,row.outer_radius,row.shockwave_radius);
 if(lastProbe)api->log(owner,"EL NOTE name=%s is not in the fixed list and its slot was taken (%u collision(s)): in co-op its id %u can differ between machines that load mods in another order",d->name,lastProbe,id);
 return id;
}
static uint32_t Register(const ElExplosion* d){AcquireSRWLockExclusive(&editorLock);uint32_t id=RegisterImpl(d);ReleaseSRWLockExclusive(&editorLock);return id;}
static int CopyImpl(uint32_t id,HfExplosionSettings* out){
 if(!nxReady||GetCurrentThreadId()!=gameThread||!out||id<NX_PRIVATE||id>=NX_PRIVATE+64||!taken[id-NX_PRIVATE])return 0;
 *out=rows[id-NX_PRIVATE];return 1;
}
static int Copy(uint32_t id,HfExplosionSettings* out){AcquireSRWLockShared(&editorLock);int ok=CopyImpl(id,out);ReleaseSRWLockShared(&editorLock);return ok;}
static const char* Status(void){return nxReady?"ready":nxFailure;}
static const ElApi service={sizeof(ElApi),EL_ABI,Register,Copy,Status};
HF_MOD_EXPORT const ElApi* explosives_library_get_api(uint32_t abi){return abi==EL_ABI?&service:NULL;}
static void Ready(HfMod* mod,HfEvent event,void* user){rowsReady=1;resync=1;}
/* cookie.8: the tables can load again (the event fires again); HellForge's rows are then the placeholders' again. */
static void Resync(void){
 unsigned again=0,lost=0;AcquireSRWLockExclusive(&editorLock);
 for(unsigned i=0;i<64;i++)if(taken[i]){uintptr_t live=NxLive(api,i);if(!live){lost++;continue;}
  if(memcmp((void*)live,&rows[i],sizeof rows[i])){memcpy((void*)live,&rows[i],sizeof rows[i]);again++;}}
 ReleaseSRWLockExclusive(&editorLock);
 if(again||lost)api->log(owner,"EL RESYNC: the tables loaded again; %u registered explosion(s) written back, %u without a row",again,lost);
}
static void Tick(HfMod* mod,float dt,void* user){
 gameThread=GetCurrentThreadId();EditorTick();if(!rowsReady||failed)return;
 if(nxReady){if(resync){resync=0;Resync();}return;}
 retry-=dt;if(retry>0)return;retry=2;
 if(api->load_package(owner,0xA7B23B55209766AEull)!=HF_PACKAGE_RESIDENT)return;
 resync=0;if(!NxInstall(mod)){failed=1;api->log(mod,"EL DISABLED: %s at RVA %llx; restart required",nxFailure,(unsigned long long)nxFailureRva);}
}
extern int ElInplaceInit(const HfApi*,HfMod*);
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf,HfMod* mod){
 if(hf->version<16||strcmp(hf->build_id(),"25480438"))return 1;
 owner=mod;api=hf;
 if(!NxReserve(hf,mod)){failed=1;hf->log(mod,"EL DISABLED: %s (slot %llu); the editor part still runs",nxFailure,(unsigned long long)nxFailureRva);}
 ElInplaceInit(hf,mod);hf->on(mod,HF_EVENT_PROJECTILES_READY,Ready,NULL);
 hf->log(mod,"Explosives Library 0.3.0-cookie.8 ABI 1 (slots in HellForge's explosion table; ids by name: same on every machine with the same mods) + stock editor integration; restart between changes; 64 private explosion slots");
 if(!hf->on_game_thread(mod,Tick,NULL)){hf->log(mod,"EL DISABLED: normal game-thread callback registration failed; see modloader.log");return 1;}
 return 0;
}
} /* extern "C" (cookie) */
