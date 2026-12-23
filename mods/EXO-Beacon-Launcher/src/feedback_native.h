/* Pinned, game-thread native integration. Original C code, MIT licence.
 * Native audio or legacy read-only asset; no helper process or core changes.
 * Native signatures are independently checked comparison data.
 */
#ifndef EXO_FEEDBACK_NATIVE_H
#define EXO_FEEDBACK_NATIVE_H
#include <windows.h>
#include <stdalign.h>
#include "hellforge_components.h"
#include "feedback.h"
#include "feedback_pose.h"
#include "feedback_abi.h"
#include "feedback_contracts.h"
#include "visibility_contract.h"
#include "trail_event_contract.h"
#include "trail_pose_contract.h"
#include "pump_transform.h"
#include "audio_asset.h"
#if EXO_NATIVE_AUDIO
#include "audio_trace.h"
#endif
#include "feedback_colour.h"
typedef struct {uint64_t object;float age;int owned;} FbEmitter;
typedef struct {
    int code_ready,bound,hooked,audio_bound,trail_package,audio_package,warned,pose_warned,pump_supported;
    uintptr_t script,units,world_api,world,audio_base;
    uintptr_t methods[9];
    atomic_uint thread;
    float package_timer;
    uint32_t serial,played,trailed,pumped;
    unsigned pose_trace_count,flight_trace_count,trail_trace_count;
    unsigned emit_trace_count,emit_attempts,emit_invoked;
    unsigned pose_updates,emit_lines[FB_MAX_TRAILS];
    uint8_t stop_logged[FB_MAX_TRAILS];uintptr_t trail_destroy_address;
    const char *pose_status;
    int visibility_ready;float visibility_timer;unsigned visibility_logged;
    void (*visibility_submit)(uint32_t,uint64_t);Owner visibility_owner;
    FbLocalPosition local_position;FbSetLocalPosition set_position;FbWorldPose world_pose;
    FbUnitAlive unit_alive;FbHasNode has_node;FbFindNode find_node;
    FbDestroyEffect destroy_effect;FbEffectAlive effect_alive;FbStartEffect start_effect;
    FbEmitEffect emit_effect;int emit_ready;
    FbSetEffectPose pose_effect;int trail_pose_ready;
    FbRegisterSound register_sound;FbSoundPosition sound_position;FbPostSound post_sound;FbUnregisterSound unregister_sound;
    FbState state;Owner ball_owners[FB_MAX_TRAILS],pump_owner;
    FbPose pose;uint32_t pump_node;
    FbEmitter emitters[16];
    ExoAudio asset_audio;unsigned asset_warned;
#if EXO_NATIVE_AUDIO
    ExoNativeAudio native_audio;atomic_uint audio_stop_requested;
    ExoAudioTraceApi audio_trace;
    unsigned audio_notice;float audio_bind_timer;
#endif
} FbNative;
static FbNative fb_native;
#if !EXO_AUTO_MODELS
static FbLaunchOriginal fb_original_launch;
#endif
static void feedback_audio_init(void) {
#if EXO_NATIVE_AUDIO
    hf->log(self,"EXO native BFGL cue enabled; private definitions, installed media, no WAV access");
#else
    if(!hf->mod_folder)return;
    int result=exo_audio_load(&fb_native.asset_audio,hf->mod_folder(self));
    hf->log(self,"local audio asset preload result=%d mmresult=%u; Windows volume, no game distance processing",
        result,(unsigned)fb_native.asset_audio.last_mmresult);
#endif
}
static void feedback_audio_stop(void) {
#if EXO_NATIVE_AUDIO
    atomic_store_explicit(&fb_native.audio_stop_requested,1,memory_order_release);
    if(atomic_load_explicit(&fb_native.thread,memory_order_acquire)==GetCurrentThreadId() &&
       atomic_exchange_explicit(&fb_native.audio_stop_requested,0,memory_order_acq_rel))
        exo_native_stop(&fb_native.native_audio);
#else
    if(fb_native.asset_audio.ready && exo_audio_stop(&fb_native.asset_audio)!=EXO_AUDIO_OK && !fb_native.asset_warned++)
        hf->log(self,"local audio stop unavailable mmresult=%u; owned buffers retained safely",
            (unsigned)fb_native.asset_audio.last_mmresult);
#endif
}

static int fb_exec_in(uintptr_t base,size_t size,uintptr_t p) {
    uint32_t peoff;uint8_t pe[24];uint16_t count,optional;
    if(!base || p<base || p-base>=size || !read_u32(base+0x3c,&peoff) || peoff>4096 ||
       !read_at(base+peoff,pe,24) || memcmp(pe,"PE\0\0",4)) return 0;
    memcpy(&count,pe+6,2);memcpy(&optional,pe+20,2);
    if(!count || count>64 || optional>4096) return 0;
    for(unsigned i=0;i<count;i++) {
        uint8_t s[40];if(!read_at(base+peoff+24+optional+i*40,s,40)) return 0;
        if((u32(s+36)&0x20000000u) && p-base>=u32(s+12) && p-base-u32(s+12)<u32(s+8)) return 1;
    }
    return 0;
}
static int fb_pins(uintptr_t base,const FbNativePin *pins,size_t count) {
    uint8_t actual[128];
    for(size_t i=0;i<count;i++) {
        if(pins[i].size>sizeof(actual) || hf->read_code(base+pins[i].rva,actual,pins[i].size) ||
           memcmp(actual,pins[i].bytes,pins[i].size)) return 0;
    }
    return 1;
}
static void fb_method_trace(const char *name,uintptr_t method,unsigned length) {
    uint8_t bytes[128];size_t exe_size=0;uintptr_t exe=hf->module_base("helldivers2.exe",&exe_size);
    const char *module="game.dll";uintptr_t base=game_base;
    if(fb_exec_in(exe,exe_size,method)) {module="helldivers2.exe";base=exe;}
    else if(!in_section(method,1,1,0)) return;
    if(length>sizeof(bytes) || hf->read_code(method,bytes,length)) {
        hf->log(self,"feedback-method %s %s+%llx unreadable",name,module,(unsigned long long)(method-base));return;
    }
    for(unsigned at=0;at<length;at+=32) {
        char hex[65];for(unsigned i=0;i<32;i++) {hex[i*2]="0123456789abcdef"[bytes[at+i]>>4];hex[i*2+1]="0123456789abcdef"[bytes[at+i]&15];}hex[64]=0;
        hf->log(self,"feedback-method %s %s+%llx bytes=%s",name,module,(unsigned long long)(method-base+at),hex);
    }
}
#if !EXO_AUTO_MODELS
static int fb_pose_failure(const char *stage,const float *current,const float *planned,const float *observed) {
    FbNative *n=&fb_native;const float missing[3]={NAN,NAN,NAN};
    if(!current)current=missing;if(!planned)planned=missing;if(!observed)observed=missing;
    n->pose_status=stage;
    if(n->pose_trace_count++<4) hf->log(self,
        "pump-failure stage=%s unit=%08x node=%u current=(%.7g %.7g %.7g) base=(%.7g %.7g %.7g) written=(%.7g %.7g %.7g) planned=(%.7g %.7g %.7g) observed=(%.7g %.7g %.7g)",
        stage,n->pump_owner.unit,n->pump_node,current[0],current[1],current[2],n->pose.base[0],n->pose.base[1],n->pose.base[2],
        n->pose.written[0],n->pose.written[1],n->pose.written[2],planned[0],planned[1],planned[2],observed[0],observed[1],observed[2]);
    return 0;
}
#endif
static int fb_runtime(void) {
    FbNative *n=&fb_native;uintptr_t script,units,world_api,world,methods[9];
    if(!n->code_ready || GetCurrentThreadId()!=atomic_load_explicit(&n->thread,memory_order_acquire) || !pointer(game_base+FB_SCRIPT_RVA,&script) ||
       !pointer(script+0x18,&units) || !pointer(script+8,&world_api) || !pointer(game_base+FB_WORLD_RVA,&world)) return 0;
    const uint32_t offsets[]={0,0x38,0x90,0x720,0x6d0,0x6d8,0x2a0,0x2b8,0};
    for(unsigned i=0;i<8;i++) if(!read_at((i<6?units:world_api)+offsets[i],&methods[i],8) || !range(methods[i],1)) return 0;
    methods[8]=game_base+FB_PARTICLE_START_RVA;
    if(n->bound) {
        if(script!=n->script || units!=n->units || world_api!=n->world_api || memcmp(methods,n->methods,sizeof(methods))) return 0;
    } else {
        size_t exe_size=0;uintptr_t exe=hf->module_base("helldivers2.exe",&exe_size);
        for(unsigned i=0;i<8;i++) if(!fb_exec_in(exe,exe_size,methods[i]) && !in_section(methods[i],1,1,0)) return 0;
        n->script=script;n->units=units;n->world_api=world_api;memcpy(n->methods,methods,sizeof(methods));
        n->local_position=(FbLocalPosition)methods[0];n->set_position=(FbSetLocalPosition)methods[1];
        n->world_pose=(FbWorldPose)methods[2];n->unit_alive=(FbUnitAlive)methods[3];
        n->has_node=(FbHasNode)methods[4];n->find_node=(FbFindNode)methods[5];
        n->destroy_effect=(FbDestroyEffect)methods[6];n->effect_alive=(FbEffectAlive)methods[7];
        n->start_effect=(FbStartEffect)methods[8];n->bound=1;
        fb_method_trace("local-position",methods[0],128);
        fb_method_trace("set-local-position",methods[1],128);
        fb_method_trace("world-pose",methods[2],64);
        uintptr_t particle_method;
        if(read_at(world_api+0x280,&particle_method,8)) fb_method_trace("create-particles",particle_method,128);
        if(read_at(world_api+0x340,&particle_method,8)) fb_method_trace("link-particles",particle_method,64);
    }
    if(n->world!=world) {
        feedback_audio_stop();
        /* Old particles belong to the old world's handle namespace. */
        n->world=world;n->state=(FbState){0};n->pose=(FbPose){0};memset(&n->pump_owner,0,sizeof(n->pump_owner));
        n->visibility_owner=(Owner){0};n->visibility_timer=0;
    }
    return 1;
}
/* 1 exact live owner, 0 gone/recycled, -1 temporarily unreadable. */
static int fb_owner(const Owner *expected) {
    uintptr_t em;uint32_t index;Owner owner;
    if(!pointer(roots.em,&em)) return -1;
    int found=lookup(em+0xf1aeb0,expected->id,&index);
    if(found<0) return -1;
    if(!found) return 0;
    if(!read_at(EXO_RECORD(em,index),&owner,24)) return -1;
    return memcmp(&owner,expected,24)==0;
}
static int fb_unit(const Owner *o) {return fb_owner(o)==1 && fb_native.unit_alive(o->unit);}
static void fb_emit_owned(const Owner *owner,const FbTrail *trail,const float matrix[16]) {
    FbNative *n=&fb_native;uintptr_t method=0,pose_method=0;uint32_t queued=UINT32_MAX,handle=trail->handle;
    size_t trail_index=(size_t)(trail-n->state.trails);
    const float *position=matrix+12;
    const char *stage="disabled";int queue_read=0;n->emit_attempts++;
    if(stopped || !n->emit_ready || !n->emit_effect || !n->trail_pose_ready || !n->pose_effect)goto observed;
    if(!n->trail_destroy_address || n->trail_destroy_address!=(uintptr_t)n->destroy_effect)goto observed;
    stage="trail-state";if(!trail->active || !trail->handle || trail->stop || !qp_transform_valid(matrix) || !fb_position(position))goto observed;
    stage="runtime";if(!fb_runtime())goto observed;
    stage="owner-world";if(!trail->active || trail->world!=n->world || !fb_unit(owner))goto observed;
    stage="method-read";if(!read_at(n->world_api+0x2f8,&method,8))goto observed;
    stage="method-identity";if(method!=(uintptr_t)n->emit_effect)goto observed;
    stage="pose-method";if(!read_at(n->world_api+0x330,&pose_method,8) || pose_method!=(uintptr_t)n->pose_effect)goto observed;
    stage="queue-read";if(!(queue_read=read_u32(n->world+0x230048,&queued)))goto observed;
    stage="queue-busy";if(queued>4094)goto observed;
    stage="final-owner-world";if(!matches(game_base+FB_WORLD_RVA,&n->world,8) || fb_owner(owner)!=1)goto observed;
    /* This unlinked effect must hold a WORLD pose before its event snapshots
     * the transform. The event's position argument alone does not set it.
     * Both pinned wrappers copy their inputs; the normal consumer preserves
     * pose(type5) then event(type4) order. Reserve a two-command capacity margin. */
    n->pose_effect(n->world,trail->handle,matrix);n->pose_updates++;
    stage="post-pose-owner-world";
    if(!matches(game_base+FB_WORLD_RVA,&n->world,8) || fb_owner(owner)!=1)goto observed;
    n->emit_effect(n->world,trail->handle,UINT32_C(0x1a1ae62c),position,NULL);
    n->emit_invoked++;stage="invoked";
observed:
    n->emit_trace_count++;
    if(trail_index<FB_MAX_TRAILS && n->emit_lines[trail_index]++<2) {
        uintptr_t manager=0,vtable=0;size_t engine_size=0;uintptr_t engine=hf->module_base("helldivers2.exe",&engine_size);
        if(!pointer(n->world+0x230888,&manager) || !pointer(manager,&vtable))vtable=0;
        uintptr_t vtable_rva=engine && vtable>=engine && vtable-engine<engine_size?vtable-engine:0;
        hf->log(self,"trail-emit stage=%s handle=%08x unit=%08x attempts=%u invoked=%u poses=%u method=%llx expected=%llx queue-readable=%d queued=%u manager-vtable-rva=%llx world-position=(%.7g %.7g %.7g) (invocation is not rendered output)",
            stage,handle,owner->unit,n->emit_attempts,n->emit_invoked,n->pose_updates,(unsigned long long)method,
            (unsigned long long)(uintptr_t)n->emit_effect,queue_read,queued,(unsigned long long)vtable_rva,position[0],position[1],position[2]);
    }
}
#if !EXO_AUTO_MODELS
static int fb_local(const Owner *o,float out[3]) {
    if(!fb_unit(o) || fb_native.pump_node!=81) return 0;
    const float *p=fb_native.local_position(o->unit,81);
    return p && read_at((uintptr_t)p,out,12) && fb_pose_finite(out) && fb_owner(o)==1;
}
static int fb_set_tracked(const Owner *o,const float p[3],const FbPose *attempt) {
    alignas(16) float value[4]={p[0],p[1],p[2],0};float check[3];
    if(!fb_native.pump_supported)return fb_pose_failure("deferred-setter-withheld",NULL,p,NULL);
    if(!fb_pose_finite(p) || !fb_unit(o)) return fb_pose_failure("setter-preflight",NULL,p,NULL);
    /* This is the last fallible preflight before the void native setter. */
    if(attempt) fb_native.pose=*attempt;
    fb_native.set_position(o->unit,81,value);
    if(!fb_local(o,check)) return fb_pose_failure("setter-readback-unreadable",NULL,p,NULL);
    if(!fb_pose_equal(p,check)) return fb_pose_failure("setter-readback",NULL,p,check);
    return 1;
}
static int fb_set(const Owner *o,const float p[3]) {return fb_set_tracked(o,p,NULL);}
#endif
static int fb_position_world(const Owner *o,uint32_t node,float out[3]) {
    alignas(16) float matrix[16];
    if(!fb_unit(o)) return 0;
    const void *p=fb_native.world_pose(o->unit,node);
    if(!p || !read_at((uintptr_t)p,matrix,64) || !fb_position(matrix+12) || fb_owner(o)!=1) return 0;
    memcpy(out,matrix+12,12);return 1;
}
static int fb_matrix_world(const Owner *o,uint32_t node,float out[16]) {
    if(!fb_unit(o))return 0;
    const void *p=fb_native.world_pose(o->unit,node);
    return p && read_at((uintptr_t)p,out,64) && qp_transform_valid(out) && fb_position(out+12) && fb_owner(o)==1;
}
static int fb_destroy_trail(FbTrail *trail) {
    FbNative *n=&fb_native;uint32_t queued;uintptr_t method;
    if(!trail->handle)return 1;
    if(trail->world!=n->world || !matches(game_base+FB_WORLD_RVA,&n->world,8))return 0;
    if(!n->trail_destroy_address || n->trail_destroy_address!=(uintptr_t)n->destroy_effect ||
       !read_at(n->world_api+0x2a0,&method,8) || method!=n->trail_destroy_address)return 0;
    /* Creation is also queued: not-playing does not prove there is no owned
     * instance waiting to be created. Native deletion safely ignores absent
     * own IDs, and follows a pending create in the same FIFO. */
    if(!read_u32(n->world+0x230048,&queued) || queued>=4096 ||
       !matches(game_base+FB_WORLD_RVA,&n->world,8))return 0;
    n->destroy_effect(n->world,trail->handle);return 1;
}
static void feedback_stock_visibility(const Context *c,const Owner *owner,uintptr_t row) {
    FbNative *n=&fb_native;
    if(!n->visibility_ready || !n->visibility_submit ||
       (n->visibility_timer>0 && !memcmp(owner,&n->visibility_owner,24)) || !fb_runtime() || !stable(c) || !fb_unit(owner)) return;
#if EXO_AUTO_MODELS
    if(model_current(owner)!=EXO_MODEL_STOCK)return;
#else
    if(EXO_PRESERVE_MODEL_VISIBILITY)return;
#endif
    uintptr_t manager,owners,owner_pointer,rows,bases;uint32_t index,count;
    if(!pointer(roots.visibility,&manager) || lookup(manager+0x18,owner->id,&index)!=1 ||
       !read_u32(manager+0xc,&count) || index>=count || !pointer(manager+0x30,&owners) ||
       !pointer(owners+(uintptr_t)index*8,&owner_pointer) || !matches(owner_pointer,owner,24) ||
       !pointer(manager+0x38,&rows) || row!=rows+(uintptr_t)index*24 || !pointer(manager+0x40,&bases))return;
    uint8_t flags[24];uint64_t base;if(!read_at(row,flags,24) || !read_at(bases+(uintptr_t)index*8,&base,8))return;
    uint64_t pending=u64(flags+8),dirty=u64(flags+16);
    uint64_t effective=(base&~dirty)|(pending&dirty);
    uint32_t index_now,count_now;
    if((effective&UINT64_C(0xc000))!=UINT64_C(0x8000) || !matches(row,flags,24) ||
       !matches(bases+(uintptr_t)index*8,&base,8) || !matches(manager+0x38,&rows,8) || !matches(manager+0x40,&bases,8) ||
       !matches(manager+0x30,&owners,8) || !read_u32(manager+0xc,&count_now) || count_now!=count ||
       lookup(manager+0x18,owner->id,&index_now)!=1 || index_now!=index ||
       !matches(owners+(uintptr_t)index*8,&owner_pointer,8) || !matches(owner_pointer,owner,24) || !stable(c) || !fb_unit(owner))return;
    /* The game's controller propagates only on mask change. Replay the same
     * complete effective mask for late/replaced materials, retaining all bits. */
    n->visibility_submit(owner->unit,effective);n->visibility_owner=*owner;n->visibility_timer=.25f;
    if(n->visibility_logged++<4) hf->log(self,"stock visibility material mask submitted unit=%08x base=%016llx pending=%016llx dirty=%016llx effective=%016llx (rendering unconfirmed)",
        owner->unit,(unsigned long long)base,(unsigned long long)pending,(unsigned long long)dirty,(unsigned long long)effective);
}
#if !EXO_AUTO_MODELS
static int fb_strip_pump(void) {
    float current[3],base[3];FbNative *n=&fb_native;
    if(!n->pose.owned) return 1;
    if(!fb_local(&n->pump_owner,current)) {
        /* An unreadable owner/pose is a retry, not evidence the write is gone. */
        if(fb_owner(&n->pump_owner)==0) n->pose.owned=0;
        return 0;
    }
    int result=fb_pose_strip(&n->pose,current,base);
    if(result==FB_POSE_CONFLICT) {n->pose.owned=0;return 0;}
    if(result==FB_POSE_SET && !fb_set(&n->pump_owner,base)) return 0;
    n->pose.owned=0;return 1;
}
static void feedback_pump_cancel(void) {
    if(fb_native.bound && fb_runtime()) (void)fb_strip_pump();
    fb_pump_cancel(&fb_native.state);
}
static int fb_apply_pump(float delta) {
    FbNative *n=&fb_native;float current[3],planned[3],base[3];
    if(!n->pump_supported) return fb_pose_failure("deferred-setter-withheld",NULL,NULL,NULL);
    if(!n->hooked) return fb_pose_failure("hook-unavailable",NULL,NULL,NULL);
    if(!fb_local(&n->pump_owner,current)) return fb_pose_failure("pose-read-or-owner",NULL,NULL,NULL);
    if(fb_pose_plan(&n->pose,current,delta,planned)!=FB_POSE_SET) return fb_pose_failure("plan-conflict",current,NULL,NULL);
    memcpy(base,planned,12);base[1]-=delta;
    /* A refused preflight keeps the old write; an attempted setter keeps the
     * new write even if its verification read is temporarily unavailable. */
    FbPose attempt;fb_pose_commit(&attempt,base,planned,delta);
    int applied=fb_set_tracked(&n->pump_owner,planned,&attempt);
    if(applied && n->flight_trace_count++<6) hf->log(self,"pump-write unit=%08x age=%.6f delta=%.7g before=(%.7g %.7g %.7g) after=(%.7g %.7g %.7g)",
        n->pump_owner.unit,n->state.pump.age,delta,current[0],current[1],current[2],planned[0],planned[1],planned[2]);
    return applied;
}
static uintptr_t feedback_launch_hook(uintptr_t selection,uint32_t unit,uint32_t node) {
    FbNative *n=&fb_native;
    if(GetCurrentThreadId()!=atomic_load_explicit(&n->thread,memory_order_acquire))
        return fb_original_launch(selection,unit,node);
    FbPose saved=n->pose;int stripped=0;
    if(n->code_ready && n->bound && unit==n->pump_owner.unit &&
       node==UINT32_C(0xb5d00f4d) && saved.owned && fb_runtime()) {
        /* Also neutralize after a pilot/context change: the exact owned node,
         * not the current pilot, determines whether this displacement is ours. */
        stripped=fb_strip_pump();
    }
    /* Preserve the original machine return register for all observed callers. */
    uintptr_t result=fb_original_launch(selection,unit,node);
    if(stripped && fb_runtime() && fb_unit(&n->pump_owner)) {
        float p[3];
        if(fb_local(&n->pump_owner,p) && fb_pose_equal(p,saved.base)) {
            (void)fb_set_tracked(&n->pump_owner,saved.written,&saved);
        }
    }
    return result;
}
#else
static void feedback_pump_cancel(void) {queued_pump_cancel();fb_pump_cancel(&fb_native.state);}
#endif
static void fb_audio_bind(void) {
#if EXO_NATIVE_AUDIO
    ExoNativeAudio *a=&fb_native.native_audio;size_t size=0;
    uintptr_t base=hf->module_base("wwise_pluginw64_release.dll",&size);
    if(a->bound || a->failed || !base || size!=EXO_WWISE_IMAGE_SIZE)return;
    uint32_t keys[4],expected[4]={EXO_WWISE_HEADER_VERSION_KEY_VALUE,EXO_WWISE_HEADER_BANK_ID_KEY_VALUE,
        EXO_WWISE_HEADER_LANGUAGE_ID_KEY_VALUE,EXO_WWISE_HEADER_ALT_VALUES_KEY_VALUE};
    if(!read_at(base+EXO_WWISE_HEADER_VERSION_KEY_RVA,keys,sizeof(keys)) || memcmp(keys,expected,sizeof(keys)))return;
    uint8_t actual[128];
    for(unsigned k=0;k<COUNT(exo_ak_contract_pins);k++){
        const ExoAudioContractPin *p=exo_ak_contract_pins+k;
        if(p->size>sizeof(actual) || p->rva>size || p->size>size-p->rva ||
           hf->read_code(base+p->rva,actual,p->size) || memcmp(actual,p->bytes,p->size))return;
    }
    for(unsigned k=0;k<COUNT(exo_trace_pins);k++){
        const ExoTraceNativePin *p=exo_trace_pins+k;
        if(p->size>sizeof(actual) || p->rva>size || p->size>size-p->rva ||
           hf->read_code(base+p->rva,actual,p->size) || memcmp(actual,p->bytes,p->size))return;
    }
    a->api=(ExoNativeAudioApi){
        .initialized=(ExoAkIsInitialized)(base+EXO_WWISE_IS_INITIALIZED_RVA),
        .plugin=(ExoAkIsPluginRegistered)(base+EXO_WWISE_IS_PLUGIN_REGISTERED_RVA),
        .load=(ExoAkLoadMemoryCopy)(base+EXO_WWISE_LOAD_BANK_MEMORY_COPY_RVA),
        .event=(ExoAkQueryEventObjects)(base+EXO_WWISE_QUERY_EVENT_OBJECTS_RVA),
        .position=(ExoAkQueryPosition)(base+EXO_WWISE_QUERY_POSITION_RVA),
        .register_object=(ExoAkRegister)(base+EXO_WWISE_REGISTER_GAME_OBJECT_RVA),
        .post=(ExoAkPostEvent)(base+EXO_WWISE_POST_EVENT_RVA),
        .stop=(ExoAkStopPlayingID)(base+EXO_WWISE_STOP_PLAYING_ID_RVA),
        .playing_object=(ExoAkQueryObjectFromPlayingID)(base+EXO_WWISE_QUERY_OBJECT_FROM_PLAYING_ID_RVA),
        .playing_event=(ExoAkQueryEventFromPlayingID)(base+EXO_WWISE_QUERY_EVENT_FROM_PLAYING_ID_RVA)};
    fb_native.audio_trace=(ExoAudioTraceApi){
        .listeners=(ExoTraceGetListeners)(base+EXO_TRACE_GET_LISTENERS_RVA),
        .time=(ExoTraceGetSourcePlayPosition)(base+EXO_TRACE_GET_SOURCE_PLAY_POSITION_RVA),
        .sources=(ExoTraceGetSourcePlayPositions)(base+EXO_TRACE_GET_SOURCE_PLAY_POSITIONS_RVA)};
    a->bound=1;hf->log(self,"EXO native audio and source/listener trace contracts matched; waiting for BFGL package and engine");
#else
    FbNative *n=&fb_native;size_t size=0;uintptr_t base=hf->module_base("wwise_pluginw64_release.dll",&size);
    if(n->audio_bound || !base || size!=FB_AUDIO_IMAGE_SIZE || !fb_pins(base,fb_audio_pins,COUNT(fb_audio_pins))) return;
    n->audio_base=base;n->register_sound=(FbRegisterSound)(base+FB_AUDIO_REGISTER_RVA);
    n->sound_position=(FbSoundPosition)(base+FB_AUDIO_POSITION_RVA);n->post_sound=(FbPostSound)(base+FB_AUDIO_POST_RVA);
    n->unregister_sound=(FbUnregisterSound)(base+FB_AUDIO_UNREGISTER_RVA);n->audio_bound=1;
#endif
}
#if EXO_NATIVE_AUDIO
static void fb_audio_trace(void){
    FbNative *n=&fb_native;ExoAudioTraceSample s;
    for(unsigned k=0;k<EXO_NATIVE_VOICES;k++)if(exo_audio_trace_sample(&n->native_audio,&n->audio_trace,k,&s)){
        hf->log(self,"EXO audio trace shot=%u stage=%u age=%.3f playing=%u object=%016llx event=%08x owned=%d observed_object=%016llx observed_event=%08x cursor_result=%d cursor_valid=%d ms=%d sources_result=%d source_count=%u source_copied=%u listeners_result=%d listener_total=%u listener_copied=%u",
            s.shot,s.stage,(double)s.age,s.playing,(unsigned long long)s.object,s.event,s.owned,
            (unsigned long long)s.observed_object,s.observed_event,s.time_result,s.time_valid,s.ms,
            s.sources_result,s.source_count,s.source_copied,s.listeners_result,s.listener_total,s.listener_copied);
        for(unsigned j=0;j<s.listener_copied;j++)hf->log(self,"EXO audio listener shot=%u stage=%u index=%u id=%016llx",
            s.shot,s.stage,j,(unsigned long long)s.listeners[j]);
        for(unsigned j=0;j<s.source_copied;j++){
            const ExoTraceAkSourcePosition *p=s.sources+j;
            hf->log(self,"EXO audio source shot=%u stage=%u node=%08x media=%u ms=%d sample=%u tick=%u",
                s.shot,s.stage,p->node_id,p->media_id,p->ms_time,p->sample_position,p->buffer_tick);
        }
    }
}
#endif
static void fb_sound(const float position[3]) {
#if EXO_NATIVE_AUDIO
    (void)position;FbNative *n=&fb_native;
    if(GetCurrentThreadId()!=atomic_load_explicit(&n->thread,memory_order_acquire))return;
    if(exo_native_play(&n->native_audio)){
        n->played++;if(n->played<=12)hf->log(self,"EXO BFGL cue posted=%u event=%08x; native playback request",n->played,n->native_audio.info.event);
    } else if(!n->asset_warned++)hf->log(self,"EXO BFGL cue unavailable loaded=%d result=%d; launcher retained",n->native_audio.loaded,n->native_audio.last_result);
#else
    FbNative *n=&fb_native;FbAkTransform transform;
    if(n->asset_audio.ready) {
        int result=exo_audio_play(&n->asset_audio);
        if(result==EXO_AUDIO_OK)n->played++;
        else if(result<0 && !n->asset_warned++)hf->log(self,"local audio playback failed result=%d mmresult=%u; launcher accounting retained",
            result,(unsigned)n->asset_audio.last_mmresult);
        return;
    }
    if(!n->audio_package || !n->audio_bound || !fb_ak_transform(position,&transform)) return;
    for(unsigned i=0;i<COUNT(n->emitters);i++) if(!n->emitters[i].owned) {
        /* Native game sources are u32; this mod owns a separate high namespace. */
        uint64_t object=UINT64_C(0x45584f4200000000)|(++n->serial);
        if(n->register_sound(object)!=1) return;
        n->emitters[i]=(FbEmitter){.object=object,.owned=1};
        if(n->sound_position(object,&transform,3)==1 && n->post_sound(UINT32_C(0x33901b2a),object,0,NULL,NULL,0,NULL,0)) n->played++;
        return;
    }
#endif
}
static void feedback_accepted_sound(void) {
#if EXO_NATIVE_AUDIO
    fb_sound(NULL);
#else
    if(fb_native.asset_audio.ready)fb_sound(NULL);
#endif
}
static void feedback_maintain(float dt) {
    FbNative *n=&fb_native;
    if(!n->code_ready) return;
    if(!atomic_load_explicit(&n->thread,memory_order_relaxed))
        atomic_store_explicit(&n->thread,GetCurrentThreadId(),memory_order_release);
    if(GetCurrentThreadId()!=atomic_load_explicit(&n->thread,memory_order_relaxed) || !isfinite(dt) || dt<=0 || dt>1) return;
#if EXO_NATIVE_AUDIO
    if(atomic_exchange_explicit(&n->audio_stop_requested,0,memory_order_acq_rel))exo_native_stop(&n->native_audio);
    exo_native_tick(&n->native_audio,dt);
    fb_audio_trace();
    n->audio_bind_timer-=dt;if(n->audio_bind_timer<=0){fb_audio_bind();n->audio_bind_timer=.5f;}
#endif
    if(!fb_runtime()) return;
    n->visibility_timer-=dt;
#if !EXO_NATIVE_AUDIO
    fb_audio_bind();
    for(unsigned i=0;i<COUNT(n->emitters);i++) if(n->emitters[i].owned) {
        n->emitters[i].age+=dt;
        if(n->emitters[i].age>=2 && n->audio_bound && n->unregister_sound(n->emitters[i].object)==1) n->emitters[i].owned=0;
    }
#endif
    n->package_timer-=dt;
    if(n->package_timer<=0 && hf->load_package && !stopped) {
        n->trail_package=hf->load_package(self,UINT64_C(0x82dcd83d81a385f3))==HF_PACKAGE_RESIDENT;
#if EXO_NATIVE_AUDIO
        n->audio_package=hf->load_package(self,EXO_BFGL_PACKAGE)==HF_PACKAGE_RESIDENT;
        int was_ready=n->native_audio.loaded;
        if(exo_native_prepare(&n->native_audio,n->audio_package) && !was_ready)
            hf->log(self,"EXO BFGL metadata bank ready id=%08x event=%08x bytes=%u parent_bus=%u tracking=%08x; original BFGL unchanged",n->native_audio.info.bank,n->native_audio.info.event,(unsigned)n->native_audio.info.size,EXO_AUDIO_PARENT_BUS,EXO_TRACE_ENABLE_SOURCE_PLAY_POSITION);
        if(n->native_audio.failed && !n->audio_notice++)hf->log(self,"EXO native audio disabled result=%d; launcher/trails/animation retained",n->native_audio.last_result);
#else
        n->audio_package=hf->load_package(self,UINT64_C(0x0089bbe3e284fcaa))==HF_PACKAGE_RESIDENT;
#endif
        n->package_timer=.5f;
    }
    for(unsigned i=0;i<FB_MAX_TRAILS;i++) {
        FbTrail *t=&n->state.trails[i];if(!t->active) continue;
        Owner *owner=&n->ball_owners[i];int known=fb_owner(owner);float position[3];alignas(16) float matrix[16];
        if(t->world!=n->world || known==0 || (known==1 && !n->unit_alive(owner->unit))) {
            if(!n->stop_logged[i])hf->log(self,"trail-drop handle=%08x reason=%s age=%.5f owner=%d",t->handle,t->world!=n->world?"world":known==0?"owner-gone":"unit-dead",t->age,known);
            n->stop_logged[i]=1;
            if(t->world!=n->world)t->active=0;
            else {t->stop=1;if(fb_destroy_trail(t))t->active=0;}
            continue;
        }
        int valid=known==1 && fb_matrix_world(owner,0,matrix);
        if(valid)memcpy(position,matrix+12,12);
        if(n->trail_trace_count<12) {
            uint32_t playing=known==1 && t->handle?n->effect_alive(n->world,t->handle):0;
            hf->log(self,"trail-frame handle=%08x unit=%08x world=%llx age=%.5f owner=%d position-valid=%d xyz=(%.7g %.7g %.7g) playing=%u stationary=%.5f stop=%d",
                t->handle,owner->unit,(unsigned long long)n->world,t->age,known,valid,valid?position[0]:NAN,valid?position[1]:NAN,valid?position[2]:NAN,playing,t->stationary,t->stop);
            n->trail_trace_count++;
        }
        int action=fb_motion(t,dt,valid?position:NULL,valid?FB_ALIVE:FB_UNKNOWN);
        if(action==FB_KEEP && valid)fb_emit_owned(owner,t,matrix);
        if(action==FB_STOP) {
            if(!n->stop_logged[i])hf->log(self,"trail-stop handle=%08x reason=%s age=%.5f stationary=%.5f",t->handle,t->stop?"activation-or-pending":t->age>=8?"timeout":"motion",t->age,t->stationary);
            n->stop_logged[i]=1;
            /* The unlinked handle is ours independently of a readable ball.
             * A stop or flight ceiling must not retain it indefinitely. */
            if(fb_destroy_trail(t))t->active=0;else t->stop=1;
        }
    }
}
static void feedback_pump_tick(const Context *c,int mounted_now,float dt) {
#if EXO_AUTO_MODELS
    queued_pump_tick(c,mounted_now,dt);
#else
    FbNative *n=&fb_native;Owner mount;uintptr_t address;
    if(!n->state.pump.active && !n->pose.owned) return;
    if(!n->code_ready || !fb_runtime() || !mounted_now || mounted(c,&mount,&address)!=1 ||
       memcmp(&mount,&n->pump_owner,24) || !stable(c)) {feedback_pump_cancel();return;}
    float delta=fb_pump_step(&n->state,dt);
    if(!fb_apply_pump(delta)) {
        const char *reason=n->pose_status;
        feedback_pump_cancel();
        if(!n->pose_warned++) hf->log(self,"feedback pump stopped: stage=%s; launch accounting retained",reason?reason:"context");
    } else if(!n->state.pump.active) {n->pose.owned=0;}
#endif
}
static int feedback_shot(const Context *c,const Owner *ball,uint32_t kind) {
    FbNative *n=&fb_native;Owner mount;uintptr_t address;
    if(!n->code_ready || !fb_runtime() || !stable(c) || !fb_unit(ball) || mounted(c,&mount,&address)!=1 || !fb_unit(&mount)) return 0;
    FbShot shot={.world=n->world,.mount={mount.resource,mount.id,mount.unit},.ball={ball->resource,ball->id,ball->unit},
        .kind=kind,.thrower=c->owner.id,.committed=1,.local=1,
        .mech_base=stock_mech(mount.resource)?mount.resource:exo_copy_root(&mech_copies,mount.resource)};
    unsigned actions=fb_accept(&n->state,&shot);if(!actions)return 1;
#if !EXO_AUTO_MODELS
    int pose_clear=fb_strip_pump();
    if(pose_clear) {n->pump_owner=mount;n->pose=(FbPose){0};}
#endif
#if !EXO_AUTO_MODELS || !EXO_NATIVE_AUDIO
    uint32_t shot_node=n->has_node(mount.unit,UINT32_C(0xb5d00f4d))?n->find_node(mount.unit,UINT32_C(0xb5d00f4d)):UINT32_MAX;
#endif
#if !EXO_AUTO_MODELS
    if(pose_clear) n->pump_node=shot_node;
#endif
#if EXO_NATIVE_AUDIO
    fb_sound(NULL);
#else
    float sound_position[3];
    if(n->asset_audio.ready)fb_sound(NULL);
    else if(shot_node==81 && fb_position_world(&mount,81,sound_position))fb_sound(sound_position);
#endif
    if(actions&FB_TRAIL) for(unsigned i=0;i<FB_MAX_TRAILS;i++) {
        FbTrail *t=&n->state.trails[i];if(!t->active || !fb_same(t->ball,shot.ball) || t->handle) continue;
        n->ball_owners[i]=*ball;n->emit_lines[i]=0;n->stop_logged[i]=0;
        FbTrailColour colour=fb_trail_colour(kind);
        alignas(16) float zero[4]={0},rotation[4]={0,0,0,1};
        FbEffectSetting setting={.resource=colour.resource,.node=UINT32_C(0x57ee7f9f),.orphan=0,.flags=1};
        if(n->trail_package && n->emit_ready && n->trail_pose_ready && n->trail_destroy_address &&
           n->trail_destroy_address==(uintptr_t)n->destroy_effect && fb_unit(ball))t->handle=n->start_effect(n->world,ball->unit,&setting,zero,rotation);
        if(t->handle) n->trailed++;else t->active=0;
        {
            hf->log(self,"trail-colour kind=%u hud-known=%d hud=%u beam-known=%d beam=%u selected=%s",
                kind,colour.hud_known,colour.hud,colour.beam_known,colour.beam,colour.name);
            float root[3],anchor[3];int has_root=fb_position_world(ball,0,root);
            int valid_unit=fb_unit(ball);uint32_t anchor_node=0;
            if(valid_unit && n->has_node(ball->unit,UINT32_C(0x57ee7f9f)) && fb_unit(ball)) anchor_node=n->find_node(ball->unit,UINT32_C(0x57ee7f9f));
            int has_anchor=valid_unit && fb_position_world(ball,anchor_node,anchor);
            int playing_known=t->handle && fb_unit(ball);
            uint32_t playing=playing_known?n->effect_alive(n->world,t->handle):0;
            hf->log(self,"trail-create resource=%016llx handle=%08x playing=%u playing-known=%d package=%d world=%llx unit=%08x node=%u root-valid=%d root=(%.7g %.7g %.7g) anchor-valid=%d anchor=(%.7g %.7g %.7g)",
                (unsigned long long)setting.resource,t->handle,playing,playing_known,n->trail_package,(unsigned long long)n->world,ball->unit,anchor_node,has_root,
                has_root?root[0]:NAN,has_root?root[1]:NAN,has_root?root[2]:NAN,has_anchor,has_anchor?anchor[0]:NAN,has_anchor?anchor[1]:NAN,has_anchor?anchor[2]:NAN);
        }
        break;
    }
#if EXO_AUTO_MODELS
    if(queued_pump_shot(c,&mount))n->pumped++;
    fb_pump_cancel(&n->state);
#else
    int pump_model=1;
    if(n->pump_supported && pump_model && pose_clear && n->hooked && n->pump_node==81 && fb_apply_pump(n->state.pump.current)) n->pumped++;
    else fb_pump_cancel(&n->state);
#endif
    if(n->state.accepted==1 || n->state.accepted%25==0)
        hf->log(self,"feedback launches %u: nonzero trail returns %u, accepted sound requests %u, pump starts %u (counters only; presentation unconfirmed)",
            n->state.accepted,n->trailed,n->played,n->pumped);
    return 1;
}
static void feedback_activated(HfMod *mod,const HfEventInfo *info,void *user) {
    (void)mod;(void)user;
    if(!fb_native.code_ready || !info || info->size<sizeof(HfStratagemEvent) || !fb_runtime()) return;
    const HfStratagemEvent *event=(const HfStratagemEvent*)info;
    (void)fb_activation(&fb_native.state,event->type,event->thrower,event->position);
}
static void feedback_native_init(void) {
    if(!hf->hook || !hf->load_package || !fb_pins(game_base,fb_game_pins,COUNT(fb_game_pins))) {
        hf->log(self,"feedback disabled: native contracts/API unavailable; command launcher remains active");return;
    }
    fb_native.code_ready=1;
    size_t engine_size=0;uintptr_t engine=hf->module_base("helldivers2.exe",&engine_size);
    fb_native.emit_ready=engine && engine_size>0x337f08u &&
        fb_pins(game_base,fb_emit_game_pins,COUNT(fb_emit_game_pins)) && fb_pins(engine,fb_emit_engine_pins,COUNT(fb_emit_engine_pins));
    if(fb_native.emit_ready)fb_native.emit_effect=(FbEmitEffect)(engine+0x337e50u);
    else hf->log(self,"trail event unavailable: native emission contract differs");
    fb_native.trail_pose_ready=engine && engine_size>0x337fa3u &&
        fb_pins(game_base,fb_trail_pose_game_pins,COUNT(fb_trail_pose_game_pins)) &&
        fb_pins(engine,fb_trail_pose_engine_pins,COUNT(fb_trail_pose_engine_pins)) &&
        fb_pins(engine,fb_trail_destroy_engine_pins,COUNT(fb_trail_destroy_engine_pins));
    if(fb_native.trail_pose_ready){fb_native.pose_effect=(FbSetEffectPose)(engine+0x337f10u);fb_native.trail_destroy_address=engine+0x3380c0u;}
    else hf->log(self,"trail world-pose path unavailable: native contract differs");
    fb_native.visibility_ready=fb_pins(game_base,fb_visibility_pins,COUNT(fb_visibility_pins));
    if(fb_native.visibility_ready)fb_native.visibility_submit=(void(*)(uint32_t,uint64_t))(game_base+0x721560u);
    else hf->log(self,"stock material visibility replay unavailable: native contract differs");
    /* Keep the legacy synchronous adapter disabled. The unified build uses
     * the separate queued controller and passive completion observer. */
    fb_native.pump_supported=0;
#if !EXO_AUTO_MODELS
    if(fb_native.pump_supported && hf->hook(self,entry("beacon_launch"),(void*)feedback_launch_hook,(void**)&fb_original_launch)==0) fb_native.hooked=1;
    hf->log(self,"pump withheld: native position setter is deferred; safe render/firing phase remains unverified");
#endif
    hf->log(self,"feedback native call-site contracts verified; waiting for unit API, world and stock asset packages");
}
#endif
