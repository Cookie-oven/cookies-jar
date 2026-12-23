/* Original EXO native sound lifecycle, MIT. Serialized game-thread calls only.
 * Four owned persistent emitters and one metadata bank live for this session.
 * No unload of original banks, no file IO, no threads/processes or global DSP.
 */
#ifndef EXO_AUDIO_NATIVE_H
#define EXO_AUDIO_NATIVE_H
#include <stdalign.h>
#include <math.h>
#include "audio_bank.h"
#include "audio_native_contracts.h"
#include "audio_trace_contracts.h"
#define EXO_NATIVE_VOICES 4u
typedef struct {
    ExoAkIsInitialized initialized;ExoAkIsPluginRegistered plugin;
    ExoAkLoadMemoryCopy load;ExoAkQueryEventObjects event;
    ExoAkQueryPosition position;ExoAkRegister register_object;
    ExoAkPostEvent post;ExoAkStopPlayingID stop;
    ExoAkQueryObjectFromPlayingID playing_object;ExoAkQueryEventFromPlayingID playing_event;
} ExoNativeAudioApi;
typedef struct {uint64_t object;uint32_t playing,shot;float age;unsigned trace_step;int stopping;} ExoNativeVoice;
typedef struct {
    ExoNativeAudioApi api;ExoBankInfo info;
    alignas(16) unsigned char bytes[EXO_BANK_CAPACITY];
    ExoNativeVoice voices[EXO_NATIVE_VOICES];
    unsigned serial,posted;int bound,loaded,failed,last_result;
} ExoNativeAudio;
static inline int exo_native_api(const ExoNativeAudio *a){
    return a && a->bound && a->api.initialized && a->api.plugin && a->api.load && a->api.event &&
        a->api.position && a->api.register_object && a->api.post && a->api.stop &&
        a->api.playing_object && a->api.playing_event;
}
static inline int exo_native_prepare(ExoNativeAudio *a,int resident){
    if(!exo_native_api(a) || a->failed)return 0;
    if(a->loaded)return 1;
    if(!resident || !a->api.initialized())return 0;
    if(!a->api.plugin(3,0,105) || !a->api.plugin(3,0,110)){a->failed=1;a->last_result=-2;return 0;}
    if(!exo_bank_build(a->bytes,sizeof(a->bytes),&a->info)){a->failed=1;a->last_result=-3;return 0;}
    uint32_t n=0;int32_t result=a->api.event(a->info.event,&n,NULL);
    if(result!=15){a->failed=1;a->last_result=-4;return 0;}
    uint32_t id=0;result=a->api.load(a->bytes,(uint32_t)a->info.size,&id);a->last_result=result;
    if(result!=1 || id!=a->info.bank){a->failed=1;return 0;}
    a->loaded=1;return 1;
}
static inline int exo_native_owned_playing(ExoNativeAudio *a,const ExoNativeVoice *v){
    return v->playing && a->api.playing_object(v->playing)==v->object && a->api.playing_event(v->playing)==a->info.event;
}
static inline void exo_native_stop(ExoNativeAudio *a){
    if(!exo_native_api(a) || !a->loaded || !a->api.initialized())return;
    for(unsigned k=0;k<EXO_NATIVE_VOICES;k++){
        ExoNativeVoice *v=a->voices+k;
        if(v->playing && !v->stopping){
            if(exo_native_owned_playing(a,v))a->api.stop(v->playing,0,4);
            v->stopping=1;
        }
    }
}
static inline void exo_native_tick(ExoNativeAudio *a,float dt){
    if(!exo_native_api(a) || !a->loaded || !a->api.initialized() || !isfinite(dt) || dt<=0 || dt>5)return;
    for(unsigned k=0;k<EXO_NATIVE_VOICES;k++){
        ExoNativeVoice *v=a->voices+k;if(!v->playing)continue;v->age+=dt;
        /* Keep an ID long enough for the asynchronous post to reach audio's
         * queue, even when a query has not observed that post yet. */
        if(v->age>=2.25f && !exo_native_owned_playing(a,v)){v->playing=0;v->stopping=0;continue;}
        if(v->age>=3 && !v->stopping){
            if(exo_native_owned_playing(a,v))a->api.stop(v->playing,0,4);
            v->stopping=1;
        }
    }
}
static inline int exo_native_play(ExoNativeAudio *a){
    if(!exo_native_api(a) || !a->loaded || a->failed || !a->api.initialized())return 0;
    for(unsigned k=0;k<EXO_NATIVE_VOICES;k++){
        ExoNativeVoice *v=a->voices+k;if(v->playing)continue;
        if(!v->object){
            uint64_t candidate=0;ExoAkWorldTransform position;
            /* Bounded collision checks. Existing objects are never claimed. */
            for(unsigned attempt=0;attempt<16 && a->serial<256;attempt++){
                uint64_t next=UINT64_C(0x45584f4200000000)|++a->serial;
                if(a->api.position(next,&position)==15){candidate=next;break;}
            }
            if(!candidate){a->last_result=-5;return 0;}
            int32_t result=a->api.register_object(candidate);a->last_result=result;
            if(result!=1)return 0;
            v->object=candidate;
        }
        uint32_t playing=a->api.post(a->info.event,v->object,EXO_TRACE_ENABLE_SOURCE_PLAY_POSITION,NULL,NULL,0,NULL,0);
        if(!playing){a->last_result=-6;return 0;}
        v->playing=playing;v->age=0;v->stopping=0;v->shot=++a->posted;v->trace_step=0;return 1;
    }
    a->last_result=0;return 0;
}
#endif
