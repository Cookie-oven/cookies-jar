/* Loaded model observations through the official checked memory API. */
#ifndef EXO_MODEL_RUNTIME_H
#define EXO_MODEL_RUNTIME_H
#include "model_contracts.h"
static uintptr_t model_exe;
static int model_contracts_ready;
static int model_profiles[4];
static uintptr_t model_context_world;
static Owner model_last_owner;
static int model_last_profile;
/* Bounded diagnostic observations, never inputs to mutation decisions. */
static const char *model_probe_stage;
static uint64_t model_probe_body,model_probe_base,model_probe_copy;
static uint32_t model_probe_meshes;
typedef struct {
    uintptr_t registry,objects,generations,object,resource,world,meshes,vtable;
    uint64_t resource_id;uint32_t count,unit;
} ModelUnit;
static int model_owner(const Owner *owner) {
    uintptr_t em;uint32_t index;
    return owner && mech(owner->resource) && pointer(roots.em,&em) && lookup(em+0xf1aeb0,owner->id,&index)==1 &&
        matches(EXO_RECORD(em,index),owner,24);
}
static int model_body_resource(const Owner *owner,uint64_t body){
    if(stock_mech(owner->resource))return stock_mech(body);
    uint64_t root=exo_copy_root(&mech_copies,owner->resource);
    if(!root)return 0;
    if(body==root)return 1; /* preserve the previously supported direct identity */
    if(!hf->component_record)return 0;
    /* Actual SDK15 plan exposes UnitComponentData, stride136. Matching
     * official OwnUnitRecord reads/writes the model resource at byte0.
     * Read-only: no new field accessor or entity/body identity is invented. */
    uint32_t bs=0,cs=0,check=0;uint64_t base=0,copy=0;
    uintptr_t cp=hf->component_record("UnitComponentData",owner->resource,&cs);
    if(cp){
        if(cs!=136 || (cp&3) || !read_at(cp,&copy,8))return 0;
        model_probe_copy=copy;
        if(copy!=body)return 0;
        /* The vanilla base getter may be ambiguous. Its own Unit row plus a
         * supported stock body identity does not depend on that shared row. */
        if(stock_mech(body))return hf->component_record("UnitComponentData",owner->resource,&check)==cp &&
            check==136 && matches(cp,&copy,8);
    }
    uintptr_t bp=hf->component_record("UnitComponentData",root,&bs);
    if(!bp || bs!=136 || (bp&3) || !read_at(bp,&base,8) || !base)return 0;
    model_probe_base=base;
    if(cp && copy!=base)return 0;
    if(body!=base || hf->component_record("UnitComponentData",root,&check)!=bp ||
       check!=136 || !matches(bp,&base,8))return 0;
    uintptr_t again=hf->component_record("UnitComponentData",owner->resource,&check);
    return again==cp && (!cp || (check==136 && matches(cp,&copy,8)));
}
static int model_unit(const Owner *owner,ModelUnit *out) {
    ModelUnit v={0};uint32_t capacity,actual;uint8_t generation;uintptr_t first,second;
    model_probe_stage="owner";model_probe_body=model_probe_base=model_probe_copy=0;model_probe_meshes=0;
    if(!model_contracts_ready || !model_owner(owner) || !owner->unit || owner->unit>=0x40000000u) return 0;
    model_probe_stage="unit-registry-or-layout";
    uint32_t index=owner->unit&0x3fffffu;
    if(!pointer(model_exe+0x1a100f0,&v.registry) || !read_u32(v.registry+0x98,&capacity) || capacity>1000000 || index>=capacity ||
       !pointer(v.registry+0xa0,&v.generations) || !read_at(v.generations+index,&generation,1) || generation!=((owner->unit>>22)&255) ||
       !pointer(v.registry+0x88,&v.objects) || !pointer(v.objects+(uintptr_t)index*8,&v.object) ||
       !read_u32(v.object+8,&actual) || actual!=owner->unit || !pointer(v.object,&v.vtable) ||
       !read_at(v.vtable+0xe8,&first,8) || first!=model_exe+0x2bd870 ||
       !read_at(v.vtable+0x1e8,&second,8) || second!=model_exe+0x2beb90 ||
       !pointer(v.object+0x18,&v.world) || !pointer(v.object+0x30,&v.resource) ||
       !read_at(v.resource,&v.resource_id,8))return 0;
    model_probe_body=v.resource_id;model_probe_stage="declared-body";
    if(!model_body_resource(owner,v.resource_id))return 0;
    model_probe_stage="mesh-count";
    if(!read_u32(v.object+0xc8,&v.count))return 0;
    model_probe_meshes=v.count;
    if(v.count!=8 || !pointer(v.object+0xd0,&v.meshes))return 0;
    model_probe_stage="unit-ready";
    v.unit=actual;*out=v;return 1;
}
static int model_detect(const Owner *owner) {
    ModelUnit before,after;uintptr_t mesh[16],names[8];ExoMeshSlots slots[8]={{0}};
    if(!model_unit(owner,&before))return EXO_MODEL_UNKNOWN;
    model_probe_stage="mesh-array-read";
    if(!read_at(before.meshes,mesh,sizeof(mesh)))return EXO_MODEL_UNKNOWN;
    model_probe_stage="mesh-slots";
    for(unsigned i=0;i<8;i++) {
        uintptr_t p=mesh[i*2];
        if(!range(p,0x68) || (p&7) || !read_u32(p+0x58,&slots[i].count) || slots[i].count<1 || slots[i].count>3 ||
           !data_pointer(p+0x60,&names[i]) || !read_at(names[i],slots[i].slots,slots[i].count*4)) return EXO_MODEL_UNKNOWN;
    }
    if(!model_unit(owner,&after))return EXO_MODEL_UNKNOWN;
    model_probe_stage="mesh-stability";
    if(memcmp(&before,&after,sizeof(before)) || !model_owner(owner) ||
       !matches(before.meshes,mesh,64) || !matches(before.meshes+64,mesh+8,64)) return EXO_MODEL_UNKNOWN;
    for(unsigned i=0;i<8;i++) {
        uintptr_t pointer_now;uint32_t count_now;
        if(!read_u32(mesh[i*2]+0x58,&count_now) || count_now!=slots[i].count ||
           !data_pointer(mesh[i*2]+0x60,&pointer_now) || pointer_now!=names[i] ||
           !matches(names[i],slots[i].slots,slots[i].count*4)) return EXO_MODEL_UNKNOWN;
    }
    int profile=exo_model_profile(slots,8);model_probe_stage=profile==EXO_MODEL_UNKNOWN?"mesh-profile":"supported";
    return profile;
}
static void model_select(const Context *c) {
    memset(model_profiles,0,sizeof(model_profiles));
    if(model_context_world!=c->world) {model_last_owner=(Owner){0};model_last_profile=0;model_context_world=c->world;}
    Owner mount;uintptr_t address;if(mounted(c,&mount,&address)!=1){model_last_owner=(Owner){0};model_last_profile=0;return;}
    for(unsigned i=0;i<4;i++)if(mechs[i]==mount.resource) {
        int profile=model_detect(&mount);
        if(profile!=model_last_profile || memcmp(&mount,&model_last_owner,24)) hf->log(self,"model selected for EXO %016llx unit=%08x: %s (loaded mesh slots)",
            (unsigned long long)mount.resource,mount.unit,profile==EXO_MODEL_STOCK?"stock":profile==EXO_MODEL_CONCEPT?"Concept Mech":"unknown; appearance preserved");
        model_profiles[i]=profile;model_last_owner=mount;model_last_profile=profile;break;
    }
    if(!stock_mech(mount.resource)){
        int profile=model_detect(&mount);
        if(profile!=model_last_profile || memcmp(&mount,&model_last_owner,24)){
            hf->log(self,"EXO copy model %016llx: %s",(unsigned long long)mount.resource,
                profile==EXO_MODEL_STOCK?"stock":profile==EXO_MODEL_CONCEPT?"Concept":"unsupported body; appearance preserved");
            if(profile==EXO_MODEL_UNKNOWN)hf->log(self,
                "EXO copy model refusal stage=%s body=%016llx base-unit=%016llx copy-unit=%016llx meshes=%u; new appearance/pump movement withheld; guarded cleanup retained",
                model_probe_stage?model_probe_stage:"unknown",(unsigned long long)model_probe_body,
                (unsigned long long)model_probe_base,(unsigned long long)model_probe_copy,model_probe_meshes);
        }
        model_last_owner=mount;model_last_profile=profile;
    }
}
static int model_policy(uint64_t resource) {for(unsigned i=0;i<4;i++)if(mechs[i]==resource)return model_profiles[i];return EXO_MODEL_UNKNOWN;}
static int model_current(const Owner *owner) {return model_detect(owner);}
typedef struct {uintptr_t world,graph,local,poses,parents;} QpModelView;
static int model_pump_view(const Owner *owner,QpModelView *out) {
    ModelUnit before,after;QpModelView v={0};uint32_t count,parent;
    if(!out)return 0;*out=(QpModelView){0};
    if(!model_unit(owner,&before))return 0;
    v.world=before.world;v.graph=before.object+0x60;
    if(!read_u32(v.graph+0x10,&count) || count!=198 || !pointer(v.graph+0x20,&v.local) ||
       !pointer(v.graph+0x28,&v.poses) || !data_pointer(v.graph+0x38,&v.parents) ||
       !read_u32(v.parents+81*4,&parent) || parent!=0x00500001u ||
       !model_unit(owner,&after) || memcmp(&before,&after,sizeof(before)) ||
       !matches(v.graph+0x10,&count,4) || !matches(v.graph+0x20,&v.local,8) ||
       !matches(v.graph+0x28,&v.poses,8) || !matches(v.graph+0x38,&v.parents,8) ||
       !matches(v.parents+81*4,&parent,4))return 0;
    *out=v;return 1;
}
static void model_runtime_init(void) {
    model_contracts_ready=0;model_context_world=0;model_last_owner=(Owner){0};model_last_profile=0;memset(model_profiles,0,sizeof(model_profiles));
    size_t size=0;model_exe=hf->module_base("helldivers2.exe",&size);uint8_t bytes[128];
    if(!model_exe)return;
    for(unsigned i=0;i<COUNT(model_pins);i++) {
        const ExoModelPin *p=&model_pins[i];
        if(p->rva>size || p->length>size-p->rva || hf->read_code(model_exe+p->rva,bytes,p->length) || memcmp(bytes,p->bytes,p->length)) {
            hf->log(self,"model detection unavailable: engine layout differs; model appearance preserved");return;
        }
    }
    model_contracts_ready=1;hf->log(self,"automatic stock/Concept model detection ready; unknown models preserve appearance");
}
#endif
