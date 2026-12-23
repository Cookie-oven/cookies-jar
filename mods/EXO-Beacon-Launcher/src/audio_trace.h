/* Original C diagnostics, MIT. Poll only from the existing game-thread dispatcher.
 * Read-only queries; bounded buffers and first twelve accepted cues only.
 * Tracked source cursors prove progression, not final speaker audibility. */
#ifndef EXO_AUDIO_TRACE_H
#define EXO_AUDIO_TRACE_H
#include "audio_native.h"
typedef struct {
    ExoTraceGetListeners listeners;
    ExoTraceGetSourcePlayPosition time;
    ExoTraceGetSourcePlayPositions sources;
} ExoAudioTraceApi;
typedef struct {
    uint32_t shot,playing,event,observed_event;uint64_t object,observed_object;
    unsigned stage;float age;int owned;
    int32_t time_result,ms,sources_result,listeners_result;
    int time_valid,sources_valid;
    uint32_t source_count,source_copied,listener_total,listener_copied;
    uint64_t listeners[8];ExoTraceAkSourcePosition sources[8];
} ExoAudioTraceSample;
static inline int exo_audio_trace_sample(ExoNativeAudio *a,const ExoAudioTraceApi *api,
                                         unsigned slot,ExoAudioTraceSample *out){
    static const float deadlines[]={0,.08f,.35f,1.25f};
    if(!a || !api || !out || slot>=EXO_NATIVE_VOICES || !exo_native_api(a) ||
       !a->loaded || !a->api.initialized() || !api->listeners || !api->time || !api->sources)return 0;
    ExoNativeVoice *v=a->voices+slot;
    if(!v->playing || !v->shot || v->shot>12 || v->trace_step>=4 ||
       !isfinite(v->age) || v->age<deadlines[v->trace_step])return 0;
    ExoAudioTraceSample s={0};s.shot=v->shot;s.playing=v->playing;s.object=v->object;
    s.event=a->info.event;s.age=v->age;s.stage=v->trace_step;
    /* One sample per dispatcher pass, even when a long frame skips deadlines. */
    do{v->trace_step++;}while(v->trace_step<4 && v->age>=deadlines[v->trace_step]);
    s.observed_object=a->api.playing_object(v->playing);s.observed_event=a->api.playing_event(v->playing);
    s.owned=s.observed_object==v->object && s.observed_event==a->info.event;
    s.time_result=s.sources_result=-1;s.ms=-1;
    if(s.owned){
        int32_t ms=-1;s.time_result=api->time(v->playing,&ms,false);
        s.time_valid=s.time_result==1 && ms>=0;if(s.time_valid)s.ms=ms;
        s.source_count=8;s.sources_result=api->sources(v->playing,s.sources,&s.source_count,false);
        s.sources_valid=s.sources_result==1 && s.source_count<=8;
        if(s.sources_valid)s.source_copied=s.source_count;
    }
    s.listener_total=8;s.listeners_result=api->listeners(v->object,s.listeners,&s.listener_total);
    if(s.listeners_result==1 && s.listener_total<=8)s.listener_copied=s.listener_total;
    else if(s.listeners_result==2 && s.listener_total>8)s.listener_copied=8;
    *out=s;return 1;
}
#endif
