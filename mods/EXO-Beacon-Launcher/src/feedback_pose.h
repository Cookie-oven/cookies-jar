#ifndef EXO_FEEDBACK_POSE_H
#define EXO_FEEDBACK_POSE_H
#include <math.h>
#include <string.h>
enum {FB_POSE_NONE,FB_POSE_SET,FB_POSE_CONFLICT};
typedef struct {float base[3],written[3],delta;int owned;} FbPose;
static inline int fb_pose_finite(const float p[3]) {
    return isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]) &&
        fabsf(p[0])<16 && fabsf(p[1])<16 && fabsf(p[2])<16;
}
static inline int fb_pose_equal(const float a[3],const float b[3]) {
    return fb_pose_finite(a) && fb_pose_finite(b) && fabsf(a[0]-b[0])<.00001f &&
        fabsf(a[1]-b[1])<.00001f && fabsf(a[2]-b[2])<.00001f;
}
static inline int fb_pose_plan(const FbPose*s,const float in[3],float delta,float out[3]) {
    if(!fb_pose_finite(in) || !isfinite(delta) || delta>0 || delta<-.12001f) return FB_POSE_CONFLICT;
    float base[3];memcpy(base,in,12);
    if(s->owned) {
        if(fb_pose_equal(in,s->written)) memcpy(base,s->base,12);
        else if(!fb_pose_equal(in,s->base)) return FB_POSE_CONFLICT;
    }
    memcpy(out,base,12);out[1]+=delta;return FB_POSE_SET;
}
static inline int fb_pose_strip(const FbPose*s,const float in[3],float out[3]) {
    if(!fb_pose_finite(in)) return FB_POSE_CONFLICT;
    if(!s->owned) return FB_POSE_NONE;
    if(fb_pose_equal(in,s->written)) {memcpy(out,s->base,12);return FB_POSE_SET;}
    return fb_pose_equal(in,s->base)?FB_POSE_NONE:FB_POSE_CONFLICT;
}
static inline void fb_pose_commit(FbPose*s,const float base[3],const float written[3],float delta) {
    FbPose v={.delta=delta,.owned=1};memcpy(v.base,base,12);memcpy(v.written,written,12);*s=v;
}
#endif
