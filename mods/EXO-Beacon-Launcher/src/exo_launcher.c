/* Native C EXO launcher enablement for HellForge SDK 15, build 25480438.
 * 0.2.3-cookie.1: also runs where HellForge moved the entity records (0.5.0-nightly); see exo_records_offset.
 * Launcher accounting uses the official SDK. Optional feedback uses checked
 * native calls, SDK hooks and a read-only audio asset. No Lua or helper process.
 * Layout reference: the user's archived EXO Stratagem Launcher, inspected as
 * data. Instruction contracts are checked against the unpacked running module.
 */
#define HF_DISPATCHER_CLIENT_IMPLEMENTATION
#include "exo_dispatcher.h"
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include "contracts.h"
#include "model_options.h"
#include "light_contract.h"
#include "model_profile.h"
#include "copy_catalog.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define MAX_BEACONS 1024u
#define INVALID_ID 0x7fffu
#define AVATAR_RESOURCE UINT64_C(0x4d1c334d294dfa97)
#define BEACON_RESOURCE UINT64_C(0x16f397ca5f51f271)

static const uint64_t mechs[] = {
    UINT64_C(0x79e4b3d2da5e45e3), UINT64_C(0xc2d449ecf7facab1),
    UINT64_C(0x7b2326f6fd9c8069), UINT64_C(0x35dbf54f016f3624)
};
static ExoCopyCatalog mech_copies;
typedef struct {int active,blocked;unsigned notice;} ExoCopyState;
static ExoCopyState copy_states[EXO_COPY_MAX];
typedef struct { uint64_t resource; uint32_t id, unit; uint64_t other; } Owner;
typedef struct { uintptr_t slots; uint32_t capacity, empty, multiplier; } Map;
typedef struct { uintptr_t em, player, pool, avatars, seats, beacons, vehicles, visibility; } Roots;
typedef struct {
    uintptr_t em, pm, pool, world, player, owner_address, avatars, block, seats, seat_address;
    Owner owner;
    uint8_t player_record[24], seat[64];
    uintptr_t root_values[8], config_values[3];
    uint32_t goid, index;
    int has_seat;
} Context;
typedef struct { uint64_t resource; uint32_t id, unit; } Stamp;
typedef struct { uintptr_t address; uint8_t before[20], after[20]; size_t size; } Change;
typedef struct { uint32_t rva, size, flags; } Section;
static const HfApi *hf;
static HfMod *self;
static Roots roots;
static uintptr_t game_base;
static size_t game_size;
static Section sections[32];
static uint32_t section_count;
static atomic_int ready;
static ExoDispatcher frame_dispatcher;
/* These variables are used only by the game-thread callback. */
static int stopped, previously_mounted, have_seen, setup_logged, gap_logged;
static uintptr_t previous_world;
static Stamp previous_avatar, seen[MAX_BEACONS];
static size_t seen_count;
static uint32_t launches, cancellations;
static float setup_timer;
#if EXO_AUTO_MODELS
static int appearance_stopped,appearance_wait_logged;
static uint32_t stock_scan_cursor;
static float stock_scan_timer;
static void model_select(const Context *c);
static int model_policy(uint64_t resource);
static int model_current(const Owner *owner);
#endif
#if EXO_ENABLE_FEEDBACK
static void feedback_maintain(float dt);
static void feedback_pump_cancel(void);
static void feedback_pump_tick(const Context *c,int mounted_now,float dt);
static int feedback_shot(const Context *c,const Owner *ball,uint32_t kind);
static void feedback_accepted_sound(void);
static void feedback_stock_visibility(const Context *c,const Owner *owner,uintptr_t row);
static void feedback_audio_init(void);
static void feedback_audio_stop(void);
#if EXO_AUTO_MODELS
static void queued_pump_init(void);
static void queued_pump_cancel(void);
static void queued_pump_tick(const Context *c,int mounted_now,float dt);
static int queued_pump_shot(const Context *c,const Owner *mount);
#endif
#endif

static uint32_t u32(const void *p) { uint32_t v; memcpy(&v,p,4); return v; }
static uint64_t u64(const void *p) { uint64_t v; memcpy(&v,p,8); return v; }
static int range(uintptr_t p,size_t n) {
    return p >= 65536 && n > 0 && n <= 4096 && p < (UINT64_C(1)<<47)-n;
}
static int read_at(uintptr_t p,void *out,size_t n) { return range(p,n) && hf->read(p,out,n)==0; }
/* cookie.1: where the entity records (24 bytes an entity) lie from the EntityManager. The game's own place is
 * +0xf32f18; HellForge 0.5.0-nightly moves them out of the manager and rewrites the game's instructions, so
 * discover() reads the offset from two of those instructions. It is signed: the records may lie before the manager. */
static int64_t exo_records_offset=0xf32f18;
#define EXO_RECORD(em,index) ((uintptr_t)((int64_t)(em)+exo_records_offset)+(uintptr_t)(index)*24)
static int pointer(uintptr_t p,uintptr_t *out) {
    return read_at(p,out,8) && range(*out,1) && (*out & 7)==0;
}
/* Authored dl_bin tables can be four-byte aligned. Runtime controller/map
 * pointers still use the stricter eight-byte check above. All table accesses
 * below are bounded SDK copies, never unaligned C pointer dereferences. */
static int data_pointer(uintptr_t p,uintptr_t *out) {
    return read_at(p,out,8) && range(*out,1) && (*out & 3)==0;
}
static int read_u32(uintptr_t p,uint32_t *out) { return read_at(p,out,4); }
static Stamp stamp(const Owner *o) { Stamp s={o->resource,o->id,o->unit}; return s; }
static int compare_stamp(const void *a,const void *b) {
    const Stamp *x=a,*y=b;
    if(x->id!=y->id) return x->id<y->id?-1:1;
    if(x->unit!=y->unit) return x->unit<y->unit?-1:1;
    if(x->resource!=y->resource) return x->resource<y->resource?-1:1;
    return 0;
}
static int stock_mech(uint64_t r) {for(size_t i=0;i<COUNT(mechs);i++)if(mechs[i]==r)return 1;return 0;}
static int mech(uint64_t r) {return stock_mech(r) || exo_copy_root(&mech_copies,r)!=0;}
static void discover_mech_copies(void){
    memset(&mech_copies,0,sizeof(mech_copies));
    memset(copy_states,0,sizeof(copy_states));
    if(!hf->content){hf->log(self,"EXO copy discovery unavailable: content API missing; stock EXOs retained");return;}
    for(unsigned i=0;i<EXO_CONTENT_LIMIT;i++){
        HfContent item={.size=sizeof(item)};int result=hf->content(self,i,&item);
        if(!result){
            exo_copy_resolve(&mech_copies,mechs,(unsigned)COUNT(mechs));
            unsigned accepted=0;for(unsigned k=0;k<mech_copies.count;k++)accepted+=mech_copies.entries[k].root!=0;
            hf->log(self,"EXO copy discovery: %u registered mech copies; records and rig checked separately",accepted);return;
        }
        if(result!=1 || item.size<offsetof(HfContent,base)+sizeof(item.base))break;
        if(item.kind==HF_KIND_ENTITY && !stock_mech(item.id) && !exo_copy_add(&mech_copies,item.id,item.base))break;
    }
    memset(&mech_copies,0,sizeof(mech_copies));
    hf->log(self,"EXO copy discovery refused an incomplete/oversized catalogue; stock EXOs retained");
}
static void stop_mod(const char *why) {
#if EXO_ENABLE_FEEDBACK
    feedback_pump_cancel();
    if(!stopped)feedback_audio_stop();
#endif
    if(!stopped) hf->log(self,"DISABLED: %s; no further writes this session",why);
    stopped=1;
}
static int matches(uintptr_t p,const void *value,size_t n) {
    uint8_t buffer[64]; return n<=sizeof(buffer) && read_at(p,buffer,n) && memcmp(buffer,value,n)==0;
}
static int lookup(uintptr_t address,uint32_t key,uint32_t *index) {
    Map m={0};
    if(!read_at(address,&m,20)) return -1;
    if(!m.capacity || key==m.empty) return 0;
    if(m.capacity>1048576 || (m.capacity&(m.capacity-1)) || !range(m.slots,8)) return -1;
    uint32_t start=key*m.multiplier;
    for(uint32_t i=0;i<m.capacity && i<128;i++) {
        uint32_t slot[2];
        if(!read_at(m.slots+(uintptr_t)((start+i)&(m.capacity-1))*8,slot,8)) return -1;
        if(slot[0]==m.empty) return 0;
        if(slot[0]==key) { if(slot[1]>=262144) return -1; *index=slot[1]; return 1; }
    }
    return -1;
}
static int get_context(Context *c) {
    memset(c,0,sizeof(*c));
    if(!pointer(roots.em,&c->em) || !pointer(roots.player,&c->pm) ||
       !pointer(roots.pool,&c->pool) || !pointer(c->pool,&c->world) ||
       !pointer(c->pm+0xe8,&c->player) || !read_at(c->player,c->player_record,24) ||
       !(c->player_record[20]&1) || !read_u32(c->pm+0x3a8,&c->goid) || c->goid==INVALID_ID) return 0;
    uint32_t entity_index, check, count;
    if(lookup(c->em+0xf22ec8,c->goid,&entity_index)!=1) return 0;
    c->owner_address=EXO_RECORD(c->em,entity_index);
    if(!read_at(c->owner_address,&c->owner,24) || c->owner.resource!=AVATAR_RESOURCE ||
       lookup(c->em+0xf1aeb0,c->owner.id,&check)!=1 || check!=entity_index ||
       !pointer(roots.avatars,&c->avatars) || lookup(c->avatars+0xf8,c->owner.id,&c->index)!=1 ||
       !read_u32(c->avatars+0x68,&count) || count>8 || c->index>=count) return 0;
    uintptr_t owner;
    if(!pointer(c->avatars+0x110+c->index*8,&owner) || owner!=c->owner_address) return 0;
    c->block=c->avatars+0x53d8b0+(uintptr_t)c->index*0x1238;
    if(!read_u32(c->block+0x8f8,&check) || check!=c->owner.id || !pointer(roots.seats,&c->seats)) return 0;
    int found=lookup(c->seats+0x20,c->owner.id,&check);
    if(found<0) return 0;
    if(found) {
        uintptr_t owners,rows; uint32_t seats;
        if(!read_u32(c->seats+0xc,&seats) || check>=seats || !pointer(c->seats+0x38,&owners) ||
           !pointer(owners+check*8,&owner) || owner!=c->owner_address || !pointer(c->seats+0x48,&rows)) return 0;
        c->seat_address=rows+(uintptr_t)check*0x40;
        if(!read_at(c->seat_address,c->seat,64)) return 0;
        c->has_seat=1;
    }
    const uintptr_t root_addresses[]={roots.em,roots.player,roots.pool,roots.avatars,roots.seats,roots.beacons,roots.vehicles,roots.visibility};
    for(size_t i=0;i<COUNT(root_addresses);i++) if(!read_at(root_addresses[i],&c->root_values[i],8)) return 0;
    if(!read_at(c->em+0xf12750,&c->config_values[0],8) || !read_at(c->em+0xf12aa8,&c->config_values[1],8)) return 0;
    if(EXO_USE_LIGHT_LAYOUT && !read_at(c->em+EXO_LIGHT_TABLE_OFFSET,&c->config_values[2],8)) return 0;
    return 1;
}
static int stable(const Context *c) {
    uintptr_t p; uint32_t v;
    int valid=pointer(roots.em,&p) && p==c->em && pointer(roots.player,&p) && p==c->pm &&
        pointer(roots.pool,&p) && p==c->pool && pointer(c->pool,&p) && p==c->world &&
        pointer(roots.avatars,&p) && p==c->avatars && pointer(c->pm+0xe8,&p) && p==c->player &&
        matches(c->player,c->player_record,24) && read_u32(c->pm+0x3a8,&v) && v==c->goid &&
        matches(c->owner_address,&c->owner,24) && lookup(c->avatars+0xf8,c->owner.id,&v)==1 && v==c->index &&
        pointer(roots.seats,&p) && p==c->seats &&
        (!c->has_seat || matches(c->seat_address,c->seat,64));
    if(!valid) return 0;
    const uintptr_t root_addresses[]={roots.em,roots.player,roots.pool,roots.avatars,roots.seats,roots.beacons,roots.vehicles,roots.visibility};
    for(size_t i=0;i<COUNT(root_addresses);i++) if(!read_at(root_addresses[i],&p,8) || p!=c->root_values[i]) return 0;
    return read_at(c->em+0xf12750,&p,8) && p==c->config_values[0] &&
        read_at(c->em+0xf12aa8,&p,8) && p==c->config_values[1] &&
        (!EXO_USE_LIGHT_LAYOUT || (read_at(c->em+EXO_LIGHT_TABLE_OFFSET,&p,8) && p==c->config_values[2]));
}
/* Every mutation is a small, bounded SDK write with compare/readback. A failed
 * write attempts restoration only while both the owner and written bytes match. */
static int commit_mode(const Context *c,Change *changes,size_t count,int optional) {
    size_t done=0;
    for(size_t i=0;i<count;i++) {
        Change *v=&changes[i];
        if(v->size>20 || !stable(c) || !matches(v->address,v->before,v->size)) goto rollback;
        done=i+1;
        if(hf->write(v->address,v->after,v->size)!=0 || !matches(v->address,v->after,v->size)) goto rollback;
    }
    return 1;
rollback:
    while(done) {
        Change *v=&changes[--done];
        if(stable(c) && matches(v->address,v->after,v->size)) {
            if(hf->write(v->address,v->before,v->size)!=0 || !matches(v->address,v->before,v->size))
                hf->log(self,"restoration unverified at %p",(void*)v->address);
        } else if(!matches(v->address,v->before,v->size))
            hf->log(self,"restoration skipped at %p: owner or bytes changed",(void*)v->address);
    }
#if EXO_AUTO_MODELS
    if(optional) {appearance_stopped=1;hf->log(self,"model appearance updates disabled after guarded write failure; launcher permissions retained");}
    else stop_mod("ownership changed or a guarded write/readback failed");
#else
    (void)optional;stop_mod("ownership changed or a guarded write/readback failed");
#endif
    return 0;
}
static int commit(const Context *c,Change *changes,size_t count) {return commit_mode(c,changes,count,0);}
static int find_authored(uintptr_t table,uint32_t capacity,uint64_t resource,uint32_t limit,
                         uintptr_t *slot_address,uint8_t record[16],uint32_t *index) {
    uint32_t start=(uint32_t)(resource%capacity);
    for(uint32_t i=0;i<capacity;i++) {
        uintptr_t address=table+(uintptr_t)((start+i)%capacity)*16;
        if(!read_at(address,record,16)) return 0;
        uint64_t key=u64(record);
        if(key==resource) { *index=u32(record+8); *slot_address=address; return *index<limit; }
        if(!key) return 0;
    }
    return 0;
}
/* The SDK's documented read/write calls access the game's checked authored
 * table. Its root, 1376 slots, 3912-byte stride and 0x5600 row offset are
 * independently checked by loaded_light_fallback. Never change a shared row. */
static int unique_authored(uintptr_t table,uint32_t capacity,uint32_t index) {
    uint8_t slots[2048]; size_t owners=0;
    for(uint32_t first=0;first<capacity;first+=128) {
        uint32_t count=capacity-first; if(count>128) count=128;
        if(!read_at(table+(uintptr_t)first*16,slots,(size_t)count*16)) return 0;
        for(uint32_t i=0;i<count;i++) if(u64(slots+i*16) && u32(slots+i*16+8)==index) owners++;
    }
    return owners==1;
}
static int light_shape(const uint8_t effects[160]) {
    const uint8_t zero[12]={0};
    for(size_t i=0;i<2;i++) {
        const uint8_t *effect=effects+i*80,*expected=light_effect_expected+i*80;
        if(memcmp(effect,expected,8) || memcmp(effect+20,expected+20,60) ||
           (memcmp(effect+8,zero,12) && memcmp(effect+8,loaded_light_offset,12))) return 0;
    }
    return 1;
}
static int stock_profile(uint64_t resource) {
#if EXO_AUTO_MODELS
    return model_policy(resource)==EXO_MODEL_STOCK;
#else
    (void)resource;return !EXO_PRESERVE_MODEL_VISIBILITY;
#endif
}
static int concept_lights(uint64_t resource) {
#if EXO_AUTO_MODELS
    return model_policy(resource)==EXO_MODEL_CONCEPT;
#else
    (void)resource;return EXO_ALIGN_LOADED_LIGHTS;
#endif
}
static int setup_combined(const Context *c) {
#if EXO_AUTO_MODELS
    model_select(c);
    int selected_profiles[4];for(unsigned i=0;i<4;i++)selected_profiles[i]=model_policy(mechs[i]);
#endif
    int any_stock=0,any_lights=0;
    for(unsigned i=0;i<4;i++){any_stock|=stock_profile(mechs[i]);any_lights|=concept_lights(mechs[i]);}
    uintptr_t vehicle_table,visibility_table=0,light_table=0;
    if(!data_pointer(c->em+0xf12750,&vehicle_table)) return 0;
    if(any_stock && !data_pointer(c->em+0xf12aa8,&visibility_table)) return 0;
    if(any_lights && !data_pointer(c->em+EXO_LIGHT_TABLE_OFFSET,&light_table)) return 0;
    Change plan[16]; size_t n=0;
    uint8_t slots[4][16],visibility_slots[4][16]; uintptr_t slot_at[4],visibility_slot_at[4];
    uint8_t light_slots[4][16]; uintptr_t light_slot_at[4];
    for(size_t i=0;i<COUNT(mechs);i++) {
        uint32_t vi; uint32_t permissions[5];
        if(!find_authored(vehicle_table,40,mechs[i],40,&slot_at[i],slots[i],&vi)) return 0;
        uintptr_t permission=vehicle_table+0x280+(uintptr_t)vi*0xe78+0xd90;
        if(!read_at(permission,permissions,20)) return 0;
        int present=0,empty=-1;
        for(int j=0;j<5;j++) { if(permissions[j]==5) present=1; if(!permissions[j] && empty<0) empty=j; }
        if(!present) {
            if(empty<0) return 0;
            Change *v=&plan[n++]; memset(v,0,sizeof(*v)); v->address=permission+(uintptr_t)empty*4; v->size=4;
            uint32_t five=5; memcpy(v->after,&five,4);
        }
        if(stock_profile(mechs[i])) {
            uint32_t si; uint8_t descriptor[16];
            if(!find_authored(visibility_table,544,mechs[i],272,&visibility_slot_at[i],visibility_slots[i],&si)) return 0;
#if EXO_AUTO_MODELS
            if(!unique_authored(visibility_table,544,si))return 0;
#endif
            uintptr_t visual=visibility_table+0x2200+(uintptr_t)si*640+0x70;
            if(!read_at(visual,descriptor,16)) return 0;
            if(memcmp(descriptor,"\x95\x66\x8c\xc1\x0e\0",6) ||
               memcmp(descriptor+8,"\x26\x4c\xcc\xae\x0f\0",6) ||
               descriptor[7] || descriptor[15] || descriptor[6]>1 || descriptor[14]>1) return 0;
            if(descriptor[6]!=0 || descriptor[14]!=1) {
                Change *v=&plan[n++]; memset(v,0,sizeof(*v)); v->address=visual; v->size=16;
                memcpy(v->before,descriptor,16); memcpy(v->after,descriptor,16); v->after[6]=0; v->after[14]=1;
            }
        }
    }
    for(size_t i=0;i<COUNT(mechs);i++) if(concept_lights(mechs[i])) {
        uint32_t index; uint8_t effects[160];
        if(!find_authored(light_table,1376,mechs[i],688,&light_slot_at[i],light_slots[i],&index) ||
           !unique_authored(light_table,1376,index)) return 0;
        uintptr_t effect=light_table+0x5600+(uintptr_t)index*3912+8;
        if(!read_at(effect,effects,160) || !light_shape(effects)) return 0;
        for(size_t j=0;j<2;j++) if(memcmp(effects+j*80+8,loaded_light_offset,12)) {
            Change *v=&plan[n++]; memset(v,0,sizeof(*v)); v->address=effect+j*80+8; v->size=12;
            memcpy(v->before,effects+j*80+8,12); memcpy(v->after,loaded_light_offset,12);
        }
    }
    uintptr_t check;
#if EXO_AUTO_MODELS
    model_select(c);
    for(unsigned i=0;i<4;i++)if(model_policy(mechs[i])!=selected_profiles[i])return 0;
#endif
    if(!stable(c) || !data_pointer(c->em+0xf12750,&check) || check!=vehicle_table) return 0;
    if(any_stock &&
       (!data_pointer(c->em+0xf12aa8,&check) || check!=visibility_table)) return 0;
    if(any_lights &&
       (!data_pointer(c->em+EXO_LIGHT_TABLE_OFFSET,&check) || check!=light_table)) return 0;
    for(size_t i=0;i<COUNT(mechs);i++) {
        if(!matches(slot_at[i],slots[i],16)) return 0;
        if(stock_profile(mechs[i]) && !matches(visibility_slot_at[i],visibility_slots[i],16)) return 0;
        if(concept_lights(mechs[i]) && !matches(light_slot_at[i],light_slots[i],16)) return 0;
    }
    if(n && !commit_mode(c,plan,n,EXO_AUTO_MODELS)) return 0;
    if(!setup_logged) {
#if EXO_AUTO_MODELS
        hf->log(self,"launcher permissions enabled for all four EXOs; appearance selected per loaded stock/Concept model");
#else
        hf->log(self,EXO_PRESERVE_MODEL_VISIBILITY ?
            "enabled launcher permissions for all four EXO resources; Concept Mech model visibility preserved; native C only" :
            "enabled stock launcher permissions and visibility for all four EXO resources; native C only");
#endif
        setup_logged=1;
        if(any_lights) hf->log(self,"red/blue loaded-beacon lights aligned for detected Concept models; projectile spawning unchanged");
    }
    return 1;
}
#if EXO_AUTO_MODELS
static int setup_permissions(const Context *c) {
    uintptr_t table;if(!data_pointer(c->em+0xf12750,&table))return 0;
    Change plan[4]={{0}};size_t count=0;uintptr_t at[4];uint8_t slots[4][16];
    for(unsigned i=0;i<4;i++) {
        uint32_t row,values[5];
        if(!find_authored(table,40,mechs[i],40,&at[i],slots[i],&row))return 0;
        uintptr_t address=table+0x280+(uintptr_t)row*0xe78+0xd90;
        if(!read_at(address,values,20))return 0;
        int present=0,empty=-1;
        for(unsigned j=0;j<5;j++){if(values[j]==5)present=1;if(!values[j] && empty<0)empty=(int)j;}
        if(!present){if(empty<0)return 0;Change *v=&plan[count++];v->address=address+(uintptr_t)empty*4;v->size=4;uint32_t five=5;memcpy(v->after,&five,4);}
    }
    uintptr_t now;if(!stable(c) || !data_pointer(c->em+0xf12750,&now) || now!=table)return 0;
    for(unsigned i=0;i<4;i++)if(!matches(at[i],slots[i],16))return 0;
    return !count || commit(c,plan,count);
}
/* Vehicle component91 is absent from this version's named SDK profile.
 * Use the same pinned native table as stock, accessed only through HF read/
 * write. Official component_sizes.h:40slots,21vanilla records,3704bytes.
 * registry.c retains that index/header and appends at most192owned records.
 * Verified runtime evidence confirms records from21; no named API is invented. */
typedef struct {
    uintptr_t table,address;uint32_t row;int inherited;
    uint8_t header[32],index[640];
} CopyVehicleRecord;
static int copy_vehicle_record(const Context *c,const ExoCopyEntry *entry,CopyVehicleRecord *out){
    CopyVehicleRecord v={0};uintptr_t at[2],now;uint8_t slots[2][16],record[0xe78];uint32_t rows[2];
    /* Only the component index and byte extent are interpreted. The remaining
     * header bytes are opaque generation evidence, not inferred format rules. */
    if(!data_pointer(c->em+0xf12750,&v.table) || !read_at(v.table-32,v.header,32) ||
       u32(v.header)!=91 || u32(v.header+20)!=0x280+21*0xe78 ||
       !read_at(v.table,v.index,sizeof(v.index)) ||
       !find_authored(v.table,40,entry->root,21,&at[0],slots[0],&rows[0]) ||
       !find_authored(v.table,40,entry->id,213,&at[1],slots[1],&rows[1]) ||
       u32(slots[0]+12) || u32(slots[1]+12))return 0;
    unsigned roots_found=0,copies_found=0,references=0,stock_counts[4]={0};
    for(unsigned i=0;i<40;i++){
        uint64_t id=u64(v.index+i*16);uint32_t row=u32(v.index+i*16+8);
        for(unsigned j=0;j<4;j++)if(id==mechs[j]){
            if(row>=21 || u32(v.index+i*16+12))return 0;
            stock_counts[j]++;
        }
        roots_found+=id==entry->root;copies_found+=id==entry->id;
        references+=id!=0 && row==rows[1];
    }
    if(roots_found!=1 || copies_found!=1)return 0;
    for(unsigned i=0;i<4;i++)if(stock_counts[i]!=1)return 0;
    v.row=rows[1];v.inherited=v.row<21;
    if(v.inherited ? v.row!=rows[0] : references!=1)return 0;
    v.address=v.table+0x280+(uintptr_t)v.row*0xe78;
    if(!read_at(v.address,record,sizeof(record)) || !stable(c) ||
       !data_pointer(c->em+0xf12750,&now) || now!=v.table ||
       !matches(v.table-32,v.header,32) ||
       !matches(at[0],slots[0],16) || !matches(at[1],slots[1],16))return 0;
    for(unsigned i=0;i<sizeof(v.index);i+=64)if(!matches(v.table+i,v.index+i,64))return 0;
    *out=v;return 1;
}
static int same_copy_vehicle(const Context *c,const ExoCopyEntry *entry,const CopyVehicleRecord *before){
    CopyVehicleRecord now={0};return copy_vehicle_record(c,entry,&now) && !memcmp(before,&now,sizeof(now));
}
static int copy_permission_commit(const Context *c,const ExoCopyEntry *entry,const CopyVehicleRecord *view,const uint32_t before[5],unsigned empty){
    uint32_t after[5];memcpy(after,before,20);after[empty]=5;
    uintptr_t address=view->address+0xd90+empty*4;
    if(view->inherited || !same_copy_vehicle(c,entry,view) || !matches(view->address+0xd90,before,20))return 0;
    int result=hf->write(address,after+empty,4);
    if(!result && same_copy_vehicle(c,entry,view) && matches(view->address+0xd90,after,20))return 1;
    /* Only restore our exact four bytes while the same unique row is still
     * identified. Another owner's later value is never overwritten. */
    if(same_copy_vehicle(c,entry,view) && matches(address,after+empty,4)){
        if(hf->write(address,before+empty,4) || !matches(address,before+empty,4))
            hf->log(self,"EXO copy permission restoration unverified for %016llx",(unsigned long long)entry->id);
    }
    return 0;
}
static void setup_copy_permissions(const Context *c){
    for(unsigned i=0;i<mech_copies.count;i++){
        ExoCopyEntry *entry=mech_copies.entries+i;ExoCopyState *state=copy_states+i;
        int was_active=state->active;state->active=0;if(!entry->root || state->blocked)continue;
        CopyVehicleRecord view={0};uint32_t values[5];int present=0,empty=-1;
        if(!copy_vehicle_record(c,entry,&view) || !read_at(view.address+0xd90,values,20)){
            if(!state->notice++)hf->log(self,"EXO copy %016llx deferred: native vehicle table/row ownership not verified",(unsigned long long)entry->id);
            continue;
        }
        for(unsigned j=0;j<5;j++){if(values[j]==5)present=1;if(!values[j] && empty<0)empty=(int)j;}
        if(!present && empty<0){if(!state->notice++)hf->log(self,"EXO copy %016llx skipped: permission list has no free slot",(unsigned long long)entry->id);continue;}
        if(view.inherited && !present)continue;
        if(!same_copy_vehicle(c,entry,&view) || !matches(view.address+0xd90,values,20))continue;
        if(!present && !copy_permission_commit(c,entry,&view,values,(unsigned)empty)){
            state->blocked=1;hf->log(self,"EXO copy %016llx disabled after guarded permission failure; stock EXOs retained",(unsigned long long)entry->id);continue;
        }
        state->active=1;
        if(!was_active)hf->log(self,"EXO copy %016llx launcher ready: %s vehicle row %u (stock base %016llx)",
            (unsigned long long)entry->id,view.inherited?"inherited":"own",view.row,(unsigned long long)entry->root);
    }
}
static int copy_mount_ready(const Context *c,const Owner *owner,uintptr_t address){
    if(stock_mech(owner->resource))return 1;
    int at=exo_copy_index(&mech_copies,owner->resource);
    if(at<0 || !copy_states[at].active || copy_states[at].blocked)return 0;
    uintptr_t manager,owners,p;uint32_t index,count;
    return pointer(roots.vehicles,&manager) && lookup(manager+0x38,owner->id,&index)==1 &&
        read_u32(manager+0x24,&count) && count<=262144 && index<count && pointer(manager+0x50,&owners) &&
        pointer(owners+(uintptr_t)index*8,&p) && p==address && matches(address,owner,24) && stable(c);
}
#endif
static int setup(const Context *c) {
#if EXO_AUTO_MODELS
    if(!setup_permissions(c))return 0;
    setup_copy_permissions(c);
    if(appearance_stopped)return 1;
    if(!setup_combined(c) && !appearance_wait_logged++)hf->log(self,"model appearance deferred: layout/shared-row conflict; launcher permissions remain enabled");
    return !stopped;
#else
    return setup_combined(c);
#endif
}
static int mounted(const Context *c,Owner *out,uintptr_t *address) {
    if(!c->has_seat || u32(c->seat+8)!=4) return 0;
    uint32_t index,id=u32(c->seat);
    if(lookup(c->em+0xf1aeb0,id,&index)!=1) return -1;
    *address=EXO_RECORD(c->em,index);
    if(!read_at(*address,out,24) || out->id!=id) return -1;
    if(!mech(out->resource))return 0;
#if EXO_AUTO_MODELS
    return copy_mount_ready(c,out,*address)?1:0;
#else
    return stock_mech(out->resource)?1:0;
#endif
}
static int show_stock(const Context *c,const Owner *mount,uintptr_t owner_address) {
#if EXO_AUTO_MODELS
    if(appearance_stopped)return 1;
    if(!copy_mount_ready(c,mount,owner_address))return 1;
    if(model_current(mount)!=EXO_MODEL_STOCK) return 1;
#else
    if(EXO_PRESERVE_MODEL_VISIBILITY) return 1;
#endif
    uintptr_t manager,owners,rows,p; uint32_t index,count;
    if(!pointer(roots.visibility,&manager) || lookup(manager+0x18,mount->id,&index)!=1 ||
       !read_u32(manager+0xc,&count) || index>=count || !pointer(manager+0x30,&owners) ||
       !pointer(owners+index*8,&p) || p!=owner_address || !pointer(manager+0x38,&rows)) return 0;
    uint32_t flags[6]; uintptr_t row=rows+index*24;
    if(!read_at(row,flags,24) || !matches(owner_address,mount,24)) return 0;
    uint32_t after[4]; memcpy(after,flags+2,16);
    after[0]=(after[0]&~0xc000u)|0x8000u; after[2]|=0xc000u;
    if(!memcmp(after,flags+2,16)) {
#if EXO_ENABLE_FEEDBACK
        feedback_stock_visibility(c,mount,row);
#endif
        return 1;
    }
    if(!stable(c) || !matches(owner_address,mount,24) || !pointer(roots.visibility,&p) || p!=manager ||
       lookup(manager+0x18,mount->id,&count)!=1 || count!=index || !matches(row,flags,24)) return 0;
    Change change={.address=row+8,.size=16}; memcpy(change.before,flags+2,16); memcpy(change.after,after,16);
    int applied=commit_mode(c,&change,1,EXO_AUTO_MODELS);
#if EXO_ENABLE_FEEDBACK
    if(applied)feedback_stock_visibility(c,mount,row);
#endif
    return applied;
}
#if EXO_AUTO_MODELS
/* Vehicle components exist before boarding. Visit a bounded slice in the same
 * dispatcher, retrying late model/material loads without another callback. */
static void stock_spawn_visibility(const Context *c,float dt) {
    if(appearance_stopped)return;
    stock_scan_timer-=dt;if(stock_scan_timer>0)return;
    stock_scan_timer=.25f;
    uintptr_t manager,owners;uint32_t count;
    if(!pointer(roots.vehicles,&manager) || !read_u32(manager+0x24,&count) || count>262144 ||
       !pointer(manager+0x50,&owners)) {stock_scan_cursor=0;return;}
    if(!count){stock_scan_cursor=0;return;}
    if(stock_scan_cursor>=count)stock_scan_cursor=0;
    uint32_t end=count-stock_scan_cursor;if(end>32)end=32;
    end+=stock_scan_cursor;
    while(stock_scan_cursor<end) {
        uint32_t slot=stock_scan_cursor++,index;uintptr_t address;Owner owner;
        if(!pointer(owners+(uintptr_t)slot*8,&address) || !read_at(address,&owner,24) || !mech(owner.resource) ||
           lookup(c->em+0xf1aeb0,owner.id,&index)!=1 || address!=EXO_RECORD(c->em,index) ||
           lookup(manager+0x38,owner.id,&index)!=1 || index!=slot)continue;
        if(!stable(c) || !matches(roots.vehicles,&manager,8) || !matches(manager+0x24,&count,4) ||
           !matches(manager+0x50,&owners,8) || !matches(owners+(uintptr_t)slot*8,&address,8) ||
           !matches(address,&owner,24))return;
        (void)show_stock(c,&owner,address);
        if(stopped || appearance_stopped)return;
    }
    if(stock_scan_cursor==count)stock_scan_cursor=0;
}
#endif
static int movement(const Context *c,const Owner *mount,uintptr_t owner_address) {
    uintptr_t manager,owners,rows,types,p; uint32_t index,count,type;
    if(!pointer(roots.vehicles,&manager) || lookup(manager+0x38,mount->id,&index)!=1 ||
       !read_u32(manager+0x24,&count) || index>=count || !pointer(manager+0x60,&types) ||
       !read_u32(types+index*8+4,&type) || type!=2 || !pointer(manager+0x50,&owners) ||
       !pointer(owners+index*8,&p) || p!=owner_address || !pointer(manager+0x58,&rows)) return 0;
    float values[3]; uint8_t enabled;
    uintptr_t row=rows+index*0x30;
    if(!read_at(c->avatars+0x150+(uintptr_t)c->index*0xa7aec+0xa7ae0,values,12) ||
       !isfinite(values[0]) || !isfinite(values[1]) || !isfinite(values[2]) ||
       !matches(owner_address,mount,24) || !read_at(row+0x2c,&enabled,1) || enabled>1) return 0;
    Change changes[2]={{.address=row,.size=12},{.address=row+0x2c,.size=1}};
    if(!read_at(row,changes[0].before,12)) return 0;
    memcpy(changes[0].after,values,12); changes[1].before[0]=enabled; changes[1].after[0]=1;
    if(!stable(c) || !matches(owner_address,mount,24) || !pointer(roots.vehicles,&p) || p!=manager ||
       lookup(manager+0x38,mount->id,&count)!=1 || count!=index) return 0;
    return commit(c,changes,2);
}
static int clear_selection(const Context *c,const uint32_t loaded[3]) {
    if(!matches(c->block+0x8fc,loaded,12)) return 0;
    Change v={.address=c->block+0x8fc,.size=4}; memcpy(v.before,loaded,4);
    return commit(c,&v,1);
}
static int beacons(const Context *c,const uint32_t loaded[3],int is_mounted) {
    uintptr_t manager,owners,rows,replicated,p;
    Map map={0}; Stamp current[MAX_BEACONS]; size_t count=0;
    if(!pointer(roots.beacons,&manager) || !read_at(manager+0x30,&map,20) ||
       map.capacity>65536 || (map.capacity && (map.capacity&(map.capacity-1)))) return 0;
    if(!map.capacity) { seen_count=0; have_seen=1; return 1; }
    if(!range(map.slots,8) || !pointer(manager+0x48,&owners) || !pointer(manager+0x50,&rows) ||
       !pointer(manager+0x60,&replicated)) return 0;
    uint32_t accepted_index=0,accepted_tuple[4]={0}; Owner accepted_owner={0}; int accepted=0;
    for(uint32_t i=0;i<map.capacity;i++) {
        uint32_t entry[2]; Owner owner;
        if(!read_at(map.slots+(uintptr_t)i*8,entry,8)) return 0;
        if(entry[0]==map.empty || entry[1]==UINT32_MAX) continue;
        if(entry[1]>=262144 || !pointer(owners+(uintptr_t)entry[1]*8,&p) ||
           !read_at(p,&owner,24) || owner.id!=entry[0]) return 0;
        if(owner.resource!=BEACON_RESOURCE) continue;
        if(count==MAX_BEACONS) return 0;
        Stamp id=stamp(&owner); current[count++]=id;
        if(have_seen && is_mounted && loaded[0] &&
           !bsearch(&id,seen,seen_count,sizeof(Stamp),compare_stamp)) {
            uint32_t tuple[4],sequence;
            if(!read_at(rows+(uintptr_t)entry[1]*0x4c,tuple,16) || !read_u32(c->block+0x110c,&sequence)) return 0;
            if(!memcmp(tuple,loaded,12) && tuple[3]==c->owner.id && loaded[2]==sequence) {
                if(accepted) return 0;
                accepted=1; accepted_index=entry[1]; accepted_owner=owner; memcpy(accepted_tuple,tuple,16);
            }
        }
    }
    if(!stable(c) || !pointer(roots.beacons,&p) || p!=manager || !matches(manager+0x30,&map,20)) return 0;
    if(accepted) {
        uint32_t index;
        if(lookup(manager+0x30,accepted_owner.id,&index)!=1 || index!=accepted_index ||
           !pointer(owners+(uintptr_t)index*8,&p) || !matches(p,&accepted_owner,24) ||
           !matches(rows+(uintptr_t)index*0x4c,accepted_tuple,16) || !matches(c->block+0x8fc,loaded,12)) return 0;
        Change changes[2]={{.address=replicated+(uintptr_t)index*0x28+8,.size=20},
                           {.address=c->block+0x8fc,.size=4}};
        if(!read_at(changes[0].address,changes[0].before,20)) return 0;
        memcpy(changes[0].after,changes[0].before,20); memcpy(changes[0].after,loaded,4);
        if(!read_at(c->pm+0x2c8,changes[0].after+8,8)) return 0;
        memcpy(changes[0].after+16,loaded+1,4); memcpy(changes[1].before,loaded,4);
        if(!commit(c,changes,2)) return 0;
        launches++;
#if EXO_ENABLE_FEEDBACK
        /* This committed command is already local and once-only. Local audio
         * needs no native effect/pose API when that optional bridge is absent. */
        if(!feedback_shot(c,&accepted_owner,loaded[0]))feedback_accepted_sound();
#endif
        if(launches==1 || launches%25==0) hf->log(self,"accepted stock EXO launches: %u; loaded selection cleared",launches);
    }
    qsort(current,count,sizeof(Stamp),compare_stamp); memcpy(seen,current,count*sizeof(Stamp));
    seen_count=count; have_seen=1; return 1;
}
static void tick(HfMod *mod,float dt,void *user) {
    (void)mod; (void)user;
    if(!atomic_load_explicit(&ready,memory_order_acquire) || !isfinite(dt) || dt<=0 || dt>1) return;
#if EXO_ENABLE_FEEDBACK
    if(stopped) {feedback_maintain(dt);feedback_pump_cancel();return;}
#else
    if(stopped) return;
#endif
    uint32_t state=hf->game_state(self);
    if(state!=HF_STATE_MISSION && state!=HF_STATE_SHIP) {
#if EXO_ENABLE_FEEDBACK
        feedback_pump_cancel();
        if(previous_world)feedback_audio_stop();
#endif
        have_seen=0; previously_mounted=0; previous_world=0; return;
    }
#if EXO_ENABLE_FEEDBACK
    feedback_maintain(dt);
#endif
    Context c;
    if(!get_context(&c)) {
#if EXO_ENABLE_FEEDBACK
        feedback_pump_cancel();
        if(previous_world)feedback_audio_stop();
#endif
        have_seen=0; previously_mounted=0; previous_world=0; return;
    }
    Stamp identity=stamp(&c.owner);
    if(previous_world!=c.world || compare_stamp(&identity,&previous_avatar)) {
#if EXO_ENABLE_FEEDBACK && EXO_NATIVE_AUDIO
        feedback_audio_stop();
#endif
        previous_world=c.world; previous_avatar=identity; have_seen=0; previously_mounted=0; setup_timer=0;
#if EXO_AUTO_MODELS
        stock_scan_cursor=0;stock_scan_timer=0;
        for(unsigned i=0;i<mech_copies.count;i++)copy_states[i].active=0;
#endif
    }
    setup_timer-=dt;
    if(setup_timer<=0) {
        if(!setup(&c)) {
#if EXO_ENABLE_FEEDBACK
            feedback_pump_cancel();
#endif
            if(!gap_logged && !stopped) { hf->log(self,"waiting: EXO configuration layout/ownership is not ready; no enablement committed"); gap_logged=1; }
            return;
        }
        gap_logged=0; setup_timer=0.25f;
    }
#if EXO_AUTO_MODELS
    stock_spawn_visibility(&c,dt);
#endif
    Owner mount; uintptr_t owner_address; int is_mounted=mounted(&c,&mount,&owner_address);
#if EXO_ENABLE_FEEDBACK
    feedback_pump_tick(&c,is_mounted==1,dt);
#endif
    if(is_mounted<0) { have_seen=0; return; }
#if EXO_ENABLE_FEEDBACK && EXO_NATIVE_AUDIO
    if(!is_mounted && previously_mounted)feedback_audio_stop();
#endif
    uint32_t loaded[3],menu,sequence;
    if(!read_at(c.block+0x8fc,loaded,12) || !read_u32(c.block+0xfd8,&menu) || !read_u32(c.block+0x110c,&sequence)) return;
    if(is_mounted) {
        (void)show_stock(&c,&mount,owner_address);
        if(menu&512u) (void)movement(&c,&mount,owner_address);
    }
    if(stopped) return;
    if(loaded[0] && loaded[2]==sequence && ((is_mounted && (menu&512u)) || (!is_mounted && previously_mounted))) {
        if(!clear_selection(&c,loaded)) { have_seen=0; return; }
        loaded[0]=0; cancellations++;
    }
    if(is_mounted && !previously_mounted) have_seen=0;
    if(is_mounted) { if(!beacons(&c,loaded,1)) have_seen=0; }
    else { have_seen=0; seen_count=0; }
    previously_mounted=is_mounted;
}
static const Contract *contract(const char *name) {
    if(EXO_USE_LIGHT_LAYOUT && !strcmp(light_contract.name,name)) return &light_contract;
    for(size_t i=0;i<COUNT(contracts);i++) if(!strcmp(contracts[i].name,name)) return &contracts[i];
    return NULL;
}
static int in_section(uintptr_t p,size_t size,int code,int writable) {
    if(p<game_base || p-game_base>game_size || size>game_size-(p-game_base)) return 0;
    uintptr_t rva=p-game_base;
    for(uint32_t i=0;i<section_count;i++) {
        Section *s=&sections[i];
        if(rva>=s->rva && rva+size<=(uintptr_t)s->rva+s->size &&
           !!(s->flags&0x20000000u)==code && (!writable || (s->flags&0x80000000u))) return 1;
    }
    return 0;
}
static uintptr_t relative(const char *name,uint32_t operand,uint32_t end,int code) {
    const Contract *r=contract(name); int32_t displacement;
    if(!r || hf->read_code(game_base+r->rva+operand,&displacement,4)) return 0;
    uintptr_t target=(uintptr_t)((int64_t)(game_base+r->rva+end)+displacement);
    return in_section(target,code?1:8,code,!code)?target:0;
}
static uintptr_t entry(const char *name) { const Contract *r=contract(name); return r?game_base+r->rva:0; }
static int discover(void) {
    game_base=hf->module_base("game.dll",&game_size);
    if(!game_base || game_size!=74727424u) return 0;
    uint32_t pe_offset; uint8_t pe[24],optional[64];
    if(!read_u32(game_base+0x3c,&pe_offset) || pe_offset>4096 ||
       !read_at(game_base+pe_offset,pe,24) || memcmp(pe,"PE\0\0",4) || u32(pe+8)!=1790161983u ||
       !read_at(game_base+pe_offset+24,optional,64) || u32(optional+56)!=74727424u) return 0;
    uint16_t count,optional_size; memcpy(&count,pe+6,2); memcpy(&optional_size,pe+20,2);
    if(!count || count>COUNT(sections) || optional_size<64 || optional_size>4096) return 0;
    section_count=count;
    for(uint32_t i=0;i<count;i++) {
        uint8_t s[40];
        if(!read_at(game_base+pe_offset+24+optional_size+i*40,s,40)) return 0;
        sections[i]=(Section){u32(s+12),u32(s+8),u32(s+36)};
    }
    for(size_t i=0;i<COUNT(contracts)+EXO_USE_LIGHT_LAYOUT;i++) {
        const Contract *r=i<COUNT(contracts)?&contracts[i]:&light_contract; uint8_t actual[320];
        if(r->size>sizeof(actual) || !in_section(game_base+r->rva,r->size,1,0) ||
           hf->read_code(game_base+r->rva,actual,r->size)) return 0;
        for(size_t j=0;j<r->size;j++) if(((actual[j]^r->bytes[j])&r->mask[j])!=0) {
            hf->log(self,"instruction contract differs: %s +%zu; no writes",r->name,j); return 0;
        }
    }
    {   /* cookie.1: avatar_records +106 is lea r15,[rcx*8+records]; canonical_entity +158 is lea rax,[rax+records/8] */
        const Contract *a=contract("avatar_records"),*e=contract("canonical_entity"); int32_t da,de;
        if(!a || !e || hf->read_code(game_base+a->rva+106,&da,4) || hf->read_code(game_base+e->rva+158,&de,4)) return 0;
        if((da&7) || (int64_t)da!=(int64_t)de*8) {
            hf->log(self,"entity records: two instructions disagree (%d and %d x 8); no writes",(int)da,(int)de); return 0;
        }
        exo_records_offset=da;
        hf->log(self,"entity records at EntityManager%s0x%llx (the game's own place: +0xf32f18)",da<0?"-":"+",
            (unsigned long long)(da<0?-(int64_t)da:(int64_t)da));
    }
    roots=(Roots){
        .em=relative("vehicle_fallback",8,12,0), .player=relative("owner_3a4bde",3,7,0),
        .pool=relative("pool_global",3,7,0), .avatars=relative("beacon_launch",150,154,0),
        .seats=relative("owner_549aff",3,7,0), .beacons=relative("beacons",3,7,0),
        .vehicles=relative("vehicle_getter",37,41,0), .visibility=relative("visibility_runtime",3,7,0)};
    if(!roots.em || !roots.player || !roots.pool || !roots.avatars || !roots.seats || !roots.beacons || !roots.vehicles || !roots.visibility) return 0;
    if(EXO_USE_LIGHT_LAYOUT && roots.em!=relative("loaded_light_fallback",8,12,0)) return 0;
    return roots.em==relative("visibility_fallback",8,12,0) && roots.em==relative("canonical_entity",19,23,0) &&
        roots.em==relative("owner_fd9630",7,11,0) && roots.player==relative("owner_4db76b",3,7,0) &&
        relative("permission",4,8,1)==entry("vehicle_getter") &&
        relative("vehicle_getter",205,209,1)==entry("vehicle_fallback") &&
        roots.vehicles==relative("movement",20,24,0) && roots.vehicles==relative("movement",107,111,0) &&
        relative("movement",13,17,1)==entry("menu_open") &&
        relative("mounted_launch",7,11,1)==entry("beacon_launch") &&
        roots.avatars==relative("menu_open",31,35,0) && roots.avatars==relative("menu_base",12,16,0) &&
        roots.avatars==relative("menu_base",46,50,0);
}
#if EXO_ENABLE_FEEDBACK
#include "feedback_native.h"
#endif
#if EXO_AUTO_MODELS
#include "model_runtime.h"
#if EXO_ENABLE_FEEDBACK
#include "queued_pump_native.h"
#endif
#endif
static void loaded(HfMod *mod,HfEvent event,void *user) {
    (void)mod; (void)event; (void)user;
    if(!discover()) { hf->log(self,"unsupported runtime contracts; launcher remains disabled"); (void)exo_dispatcher_cancel(&frame_dispatcher); return; }
    discover_mech_copies();
#if EXO_AUTO_MODELS
    model_runtime_init();
#endif
#if EXO_ENABLE_FEEDBACK
    feedback_native_init();
#endif
    hf->log(self,"%u runtime instruction contracts verified; waiting for a stable local avatar",(unsigned)(COUNT(contracts)+EXO_USE_LIGHT_LAYOUT));
    (void)exo_dispatcher_business_ready(&frame_dispatcher);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi *api,HfMod *mod) {
    if(!api || !mod || api->version<15 || api->size<offsetof(HfApi,read_code)+sizeof(api->read_code) ||
       !api->build_id || strcmp(api->build_id(),"25480438") || !api->read_code || !api->read || !api->write ||
       !api->game_state || !api->on_game_thread || !api->on || !api->log || !api->module_base) return 1;
    hf=api; self=mod;
    HfdClient frame={sizeof frame,0,mod,tick,NULL};
    int startup=exo_dispatcher_begin(&frame_dispatcher,api,&frame,&ready);
    if(startup!=HFD_OK)return 0; /* Loaded, safely inactive; readiness may be PENDING. */
#if EXO_ENABLE_FEEDBACK
    feedback_audio_init();
    /* SDK 7 requires event subscriptions during mod initialization. */
    if(hf->subscribe && !hf->subscribe(self,HF_ON_STRATAGEM,feedback_activated,NULL,0))
        hf->log(self,"feedback activation listener unavailable; motion/timeout cleanup retained");
#endif
    /* SDK startup was armed before concurrent callbacks. The original business
     * event can be synchronous; publish only after its setup AND this entry
     * point's final logging have both completed. */
    int result=hf->on(mod,HF_EVENT_GAME_LOADED,loaded,NULL);
    if(result) {
        hf->log(mod,"initialization failed: game-loaded callback registration was refused");
        (void)exo_dispatcher_cancel(&frame_dispatcher);
    } else {
        hf->log(mod,"native C game-loaded callback registered; business readiness pending");
        (void)exo_dispatcher_finish_init(&frame_dispatcher);
    }
    return result;
}
