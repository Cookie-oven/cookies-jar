/* Original metadata-only EXO Wwise bank authoring. MIT, see LICENSE.
 * Format facts checked against installed game25480438/v154 bank records.
 * No original HIRC record, WEM, codebook or audio payload is copied here.
 * wwiser/bnnm was an external research validator; none of its code is used.
 */
#ifndef EXO_AUDIO_BANK_H
#define EXO_AUDIO_BANK_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define EXO_BANK_CAPACITY 2048u
#define EXO_BFGL_PACKAGE UINT64_C(0xf24cfa612428175b)
#define EXO_BFGL_BANK UINT32_C(0xc251c149)
/* Nearest output-bus override inherited by each selected original BFGL sound.
 * Its distant root points at an intentionally muted fallback: do not use it. */
#define EXO_AUDIO_PARENT_BUS UINT32_C(1467963052)
typedef struct {size_t size;uint32_t bank,event,bus,eq,limiter,sounds[5],actions[5];} ExoBankInfo;
typedef struct {unsigned char data[EXO_BANK_CAPACITY];size_t at;int failed;} ExoBankWriter;
static inline void eb_bytes(ExoBankWriter *w,const void *p,size_t n){
    if(w->failed || n>sizeof(w->data)-w->at){w->failed=1;return;}
    memcpy(w->data+w->at,p,n);w->at+=n;
}
static inline void eb_u8(ExoBankWriter *w,unsigned n){unsigned char b=(unsigned char)n;eb_bytes(w,&b,1);}
static inline void eb_u16(ExoBankWriter *w,unsigned n){eb_u8(w,n);eb_u8(w,n>>8);}
static inline void eb_u32(ExoBankWriter *w,uint32_t n){for(unsigned k=0;k<4;k++)eb_u8(w,n>>(k*8));}
static inline void eb_f32(ExoBankWriter *w,float f){uint32_t n;memcpy(&n,&f,4);eb_u32(w,n);}
static inline void eb_fix(ExoBankWriter *w,size_t p,uint32_t n){
    if(p>w->at || w->at-p<4){w->failed=1;return;}
    for(unsigned k=0;k<4;k++)w->data[p+k]=(unsigned char)(n>>(k*8));
}
/* Wwise lowercase FNV-1 names in this mod's own namespace. */
static inline uint32_t eb_id(const char *s){uint32_t n=2166136261u;while(*s)n=n*16777619u^(unsigned char)*s++;return n;}
static inline size_t eb_object(ExoBankWriter *w,unsigned type,uint32_t id){
    eb_u8(w,type);size_t p=w->at;eb_u32(w,0);eb_u32(w,id);return p;
}
static inline void eb_end(ExoBankWriter *w,size_t p){eb_fix(w,p,(uint32_t)(w->at-p-4));}
static inline void eb_empty_states(ExoBankWriter *w){eb_u8(w,0);eb_u8(w,0);}
static inline void eb_fx_end(ExoBankWriter *w){
    eb_u8(w,0); /* no media dependencies */
    eb_u16(w,0); /* no RTPCs */
    eb_empty_states(w);eb_u16(w,0); /* no states or property overrides */
}
static inline void eb_sound(ExoBankWriter *w,uint32_t id,uint32_t bus,uint32_t media,uint32_t cache,uint32_t size){
    size_t p=eb_object(w,2,id);
    eb_u32(w,0x40001);eb_u8(w,0);eb_u32(w,media);eb_u32(w,cache);eb_u32(w,size);eb_u8(w,0);
    eb_u8(w,1);eb_u8(w,0); /* no voice FX, override any inheritance */
    eb_u8(w,1);eb_u8(w,0); /* no metadata effects */
    eb_u32(w,bus);eb_u32(w,0);eb_u8(w,1);
    eb_u8(w,3);eb_u8(w,0);eb_u8(w,1);eb_u8(w,6); /* v154 volume, pitch, priority */
    eb_f32(w,-8.394370694621f);eb_f32(w,-568.717425998895f);eb_f32(w,95);
    eb_u8(w,0); /* no random modifiers */
    eb_u8(w,1); /* explicit 2D: local pilot cue, no attenuation */
    eb_u8(w,0);eb_u32(w,0); /* no aux sends */
    eb_u8(w,0x18);eb_u8(w,1);eb_u16(w,4);eb_u8(w,0);eb_u8(w,0);
    eb_empty_states(w);eb_u16(w,0);eb_end(w,p);
}
static inline int exo_bank_build(void *buffer,size_t capacity,ExoBankInfo *info){
    if(info)memset(info,0,sizeof(*info));
    if(!buffer || !info)return 0;
    ExoBankInfo b={0};ExoBankWriter w={0};
    b.bank=eb_id("exo_beacon_launcher/audio1/bank");b.event=eb_id("exo_beacon_launcher/audio1/fire");
    b.bus=eb_id("exo_beacon_launcher/audio1/bus");b.eq=eb_id("exo_beacon_launcher/audio1/eq");
    b.limiter=eb_id("exo_beacon_launcher/audio1/limiter");
    const char *sounds[5]={"exo_beacon_launcher/audio1/s1","exo_beacon_launcher/audio1/s2","exo_beacon_launcher/audio1/s3","exo_beacon_launcher/audio1/s4","exo_beacon_launcher/audio1/s5"};
    const char *actions[5]={"exo_beacon_launcher/audio1/a1","exo_beacon_launcher/audio1/a2","exo_beacon_launcher/audio1/a3","exo_beacon_launcher/audio1/a4","exo_beacon_launcher/audio1/a5"};
    const uint32_t media[5]={1012050377,136134107,1001372442,68032217,717232826};
    const uint32_t cache[5]={203282668,2589900086u,2867252360u,1260643451,2769187001u};
    const uint32_t bytes[5]={2854,8227,8953,8725,10068};
    for(unsigned k=0;k<5;k++){b.sounds[k]=eb_id(sounds[k]);b.actions[k]=eb_id(actions[k]);}
    eb_bytes(&w,"BKHD",4);eb_u32(&w,52);
    eb_u32(&w,154u^0x9211bcacu);eb_u32(&w,b.bank^0xa3107038u);
    eb_u32(&w,0x17705d3eu^0xc9cf6298u);eb_u32(&w,16u^0x09e04799u);
    eb_u32(&w,3350);eb_u32(&w,0);
    /* Original stable bank GUID/padding; no game-bank hash copied. */
    const unsigned char guid[16]={0x2c,0x51,0x44,0x1f,0xe5,0x1d,0x4d,0xc6,0x9b,0x38,0x74,0xb5,0x0c,0x13,0x99,0x01};
    eb_bytes(&w,guid,16);for(unsigned k=0;k<12;k++)eb_u8(&w,0);
    eb_bytes(&w,"HIRC",4);size_t hirc=w.at;eb_u32(&w,0);eb_u32(&w,14);
    size_t p=eb_object(&w,16,b.eq);eb_u32(&w,0x00690003);eb_u32(&w,56);
    for(unsigned k=0;k<3;k++){
        eb_u32(&w,k==0?4u:6u);eb_f32(&w,k==0?3.f:0.f);
        eb_f32(&w,k==0?180.f:1000.f);eb_f32(&w,.5f);eb_u8(&w,k==0);
    }
    eb_f32(&w,0);eb_u8(&w,0);eb_fx_end(&w);eb_end(&w,p);
    p=eb_object(&w,16,b.limiter);eb_u32(&w,0x006e0003);eb_u32(&w,22);
    eb_f32(&w,-1);eb_f32(&w,1000);eb_f32(&w,.005f);eb_f32(&w,.08f);eb_f32(&w,0);eb_u8(&w,0);eb_u8(&w,1);
    eb_fx_end(&w);eb_end(&w,p);
    /* An actual private mix bus puts EQ/limiting after the five-layer sum. */
    p=eb_object(&w,8,b.bus);eb_u32(&w,EXO_AUDIO_PARENT_BUS);
    eb_u8(&w,0); /* no bus property overrides */
    eb_u8(&w,0); /* inherited positioning */
    eb_u8(&w,0);eb_u32(&w,0); /* aux/reflections */
    eb_u8(&w,4);eb_u16(&w,20);eb_u32(&w,0x3102);eb_u8(&w,0); /* 5 layers x 4 voices, stereo */
    eb_u32(&w,0);eb_f32(&w,0);eb_u32(&w,0); /* no ducking */
    eb_u8(&w,2);eb_u8(&w,0);
    eb_u8(&w,0);eb_u32(&w,b.eq);eb_u8(&w,2);
    eb_u8(&w,1);eb_u32(&w,b.limiter);eb_u8(&w,2);
    eb_u8(&w,0);eb_u16(&w,0);eb_empty_states(&w);eb_end(&w,p);
    for(unsigned k=0;k<5;k++)eb_sound(&w,b.sounds[k],b.bus,media[k],cache[k],bytes[k]);
    for(unsigned k=0;k<5;k++){
        p=eb_object(&w,3,b.actions[k]);eb_u16(&w,0x0403);eb_u32(&w,b.sounds[k]);eb_u8(&w,0);
        eb_u8(&w,0);eb_u8(&w,0);eb_u8(&w,4);eb_u32(&w,b.bank);eb_u32(&w,0);eb_end(&w,p);
    }
    p=eb_object(&w,4,b.event);eb_u8(&w,5);for(unsigned k=0;k<5;k++)eb_u32(&w,b.actions[k]);eb_end(&w,p);
    eb_fix(&w,hirc,(uint32_t)(w.at-hirc-4));
    if(w.failed || w.at>capacity)return 0;
    b.size=w.at;memcpy(buffer,w.data,w.at);*info=b;return 1;
}
#endif
