/* EXO feedback controller. Original code under the project's MIT licence. */
#ifndef EXO_FEEDBACK_H
#define EXO_FEEDBACK_H
#include <stdint.h>
#include <string.h>
#include <math.h>
#define FB_MAX_TRAILS 32u
#define FB_SOUND 1u
#define FB_TRAIL 2u
#define FB_PUMP 4u
enum {FB_UNKNOWN,FB_ALIVE,FB_GONE};
enum {FB_KEEP,FB_STOP,FB_FORGET};
typedef struct {uint64_t resource;uint32_t id,unit;} FbId;
/* mech_base is the validated stock ancestry supplied by the native bridge.
 * Ownership/deduplication always retain the actual copied entity identity. */
typedef struct {uintptr_t world;FbId mount,ball;uint32_t kind,thrower;int committed,local;uint64_t mech_base;} FbShot;
typedef struct {FbId mount;float age,from,current;int active;} FbPump;
typedef struct {FbId ball;uint32_t kind,thrower,handle;uintptr_t world;float age,stationary,position[3];int active,positioned,stop;} FbTrail;
typedef struct {uintptr_t world;FbPump pump;FbTrail trails[FB_MAX_TRAILS];FbId recent[64];unsigned recent_count,recent_at,accepted;} FbState;
static inline int fb_same(FbId a,FbId b) {return a.resource==b.resource && a.id==b.id && a.unit==b.unit;}
static inline int fb_mech(uint64_t r) {
    return r==UINT64_C(0x79e4b3d2da5e45e3) || r==UINT64_C(0xc2d449ecf7facab1) ||
        r==UINT64_C(0x7b2326f6fd9c8069) || r==UINT64_C(0x35dbf54f016f3624);
}
static inline unsigned fb_accept(FbState *s,const FbShot *v) {
    if(!v->committed || !v->local || !v->world || !v->kind ||
       (!fb_mech(v->mount.resource) && !fb_mech(v->mech_base)) ||
       v->ball.resource!=UINT64_C(0x16f397ca5f51f271) || !v->mount.id || !v->ball.id ||
       !v->mount.unit || !v->ball.unit || v->mount.unit==UINT32_MAX || v->ball.unit==UINT32_MAX) return 0;
    if(s->world!=v->world) {unsigned total=s->accepted;memset(s,0,sizeof(*s));s->world=v->world;s->accepted=total;}
    for(unsigned i=0;i<s->recent_count;i++) if(fb_same(s->recent[i],v->ball)) return 0;
    s->recent[s->recent_at]=v->ball;s->recent_at=(s->recent_at+1)%64;
    if(s->recent_count<64) s->recent_count++;
    float from=s->pump.active && fb_same(s->pump.mount,v->mount)?s->pump.current:0;
    s->pump=(FbPump){.mount=v->mount,.from=from,.current=from,.active=1};
    unsigned flags=FB_SOUND|FB_PUMP;
    for(unsigned i=0;i<FB_MAX_TRAILS;i++) if(!s->trails[i].active) {
        s->trails[i]=(FbTrail){.ball=v->ball,.kind=v->kind,.thrower=v->thrower,.world=v->world,.active=1};
        flags|=FB_TRAIL;break;
    }
    s->accepted++;return flags;
}
static inline float fb_curve(float age,float from) {
    if(!isfinite(age) || !isfinite(from) || age<0 || age>=.4f) return 0;
    if(from>0) from=0;
    if(from<-.12f) from=-.12f;
    if(age<.12f) {float x=age/.12f;x=x*x*(3-2*x);return from+(-.12f-from)*x;}
    if(age<.16f) return -.12f;
    float x=(age-.16f)/.24f;x=x*x*(3-2*x);return -.12f*(1-x);
}
static inline float fb_pump_step(FbState *s,float dt) {
    if(!s->pump.active) return 0;
    if(!isfinite(dt) || dt<0) {s->pump=(FbPump){0};return 0;}
    s->pump.age+=dt;s->pump.current=fb_curve(s->pump.age,s->pump.from);
    if(s->pump.age>=.4f) s->pump.active=0;
    return s->pump.current;
}
static inline void fb_pump_cancel(FbState *s) {s->pump=(FbPump){0};}
static inline int fb_position(const float p[3]) {return p && isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]);}
static inline int fb_motion(FbTrail *t,float dt,const float p[3],int alive) {
    if(alive==FB_GONE) return FB_FORGET;
    if(!isfinite(dt) || dt<=0 || dt>1) return FB_KEEP;
    t->age+=dt;
    if(t->stop || t->age>=8) return FB_STOP;
    if(alive!=FB_ALIVE || !fb_position(p)) return FB_KEEP;
    if(t->positioned) {
        float dx=p[0]-t->position[0],dy=p[1]-t->position[1],dz=p[2]-t->position[2];
        float threshold=.15f*dt;
        if(dx*dx+dy*dy+dz*dz<=threshold*threshold) t->stationary+=dt;
        else t->stationary=0;
    }
    memcpy(t->position,p,12);t->positioned=1;
    return t->age>=.25f && t->stationary>=.18f?FB_STOP:FB_KEEP;
}
static inline unsigned fb_activation(FbState *s,uint32_t kind,uint32_t thrower,const float p[3]) {
    if(!fb_position(p)) return 0;
    unsigned count=0,which=0;
    for(unsigned i=0;i<FB_MAX_TRAILS;i++) {
        FbTrail *t=&s->trails[i];
        if(!t->active || !t->positioned || t->kind!=kind || t->thrower!=thrower) continue;
        float dx=p[0]-t->position[0],dy=p[1]-t->position[1],dz=p[2]-t->position[2];
        if(dx*dx+dy*dy+dz*dz<=.25f) {count++;which=i;}
    }
    if(count!=1) return 0;
    s->trails[which].stop=1;return 1;
}
#endif
