/* Passive C-owned pump measurements. Original code under LICENSE. */
#ifndef EXO_PUMP_PROBE_H
#define EXO_PUMP_PROBE_H
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <float.h>
enum {QP_PROBE_FRAME,QP_PROBE_BEFORE,QP_PROBE_AFTER,QP_PROBE_PHASES};
#define QP_PROBE_SAMPLES 128u
typedef struct {
    int local_valid,world_valid,previous_valid,request_valid;
    float local[3],world[3],neutral[3],previous[3],previous_neutral[3],request[3];
} QpProbeSample;
typedef struct {
    uint64_t shot;
    int active;float base[3];
    unsigned requests,restore_requests,attempts[QP_PROBE_PHASES],local_samples[QP_PROBE_PHASES],
        world_samples[QP_PROBE_PHASES],previous_samples[QP_PROBE_PHASES],missing[QP_PROBE_PHASES],
        matched[QP_PROBE_PHASES],different[QP_PROBE_PHASES];
    float requested_excursion,local_excursion[QP_PROBE_PHASES],world_excursion[QP_PROBE_PHASES],previous_excursion[QP_PROBE_PHASES];
} QpProbe;
static inline int qp_probe_finite(const float p[3]) {
    return p && isfinite(p[0]) && isfinite(p[1]) && isfinite(p[2]);
}
static inline int qp_probe_distance(const float a[3],const float b[3],float *out) {
    if(!qp_probe_finite(a) || !qp_probe_finite(b))return 0;
    double x=(double)a[0]-b[0],y=(double)a[1]-b[1],z=(double)a[2]-b[2];
    double d=sqrt(x*x+y*y+z*z);if(!isfinite(d) || d>FLT_MAX)return 0;
    *out=(float)d;return 1;
}
static inline void qp_probe_max(float *out,float value){if(value>*out)*out=value;}
static inline void qp_probe_begin(QpProbe *probe,uint64_t shot,const float base[3]) {
    if(!probe)return;
    float copy[3]={0};int valid=shot && qp_probe_finite(base);if(valid)memcpy(copy,base,12);
    memset(probe,0,sizeof(*probe));if(!valid)return;
    probe->active=1;probe->shot=shot;memcpy(probe->base,copy,12);
}
static inline void qp_probe_request(QpProbe *probe,const float request[3],int restore) {
    float distance;if(!probe || !probe->active || !qp_probe_distance(request,probe->base,&distance))return;
    if(probe->requests<UINT32_MAX)probe->requests++;
    if(restore && probe->restore_requests<UINT32_MAX)probe->restore_requests++;
    qp_probe_max(&probe->requested_excursion,distance);
}
static inline void qp_probe_record(QpProbe *probe,unsigned phase,const QpProbeSample *sample) {
    if(!probe || !probe->active || !sample || phase>=QP_PROBE_PHASES || probe->attempts[phase]>=QP_PROBE_SAMPLES)return;
    probe->attempts[phase]++;float distance;int complete=1,local=0;
    if(sample->local_valid && qp_probe_distance(sample->local,probe->base,&distance)) {
        local=1;probe->local_samples[phase]++;qp_probe_max(&probe->local_excursion[phase],distance);
    } else complete=0;
    if(sample->world_valid && qp_probe_distance(sample->world,sample->neutral,&distance)) {
        probe->world_samples[phase]++;qp_probe_max(&probe->world_excursion[phase],distance);
    } else complete=0;
    if(sample->previous_valid && qp_probe_distance(sample->previous,sample->previous_neutral,&distance)) {
        probe->previous_samples[phase]++;qp_probe_max(&probe->previous_excursion[phase],distance);
    }
    if(local && sample->request_valid && qp_probe_distance(sample->local,sample->request,&distance)) {
        if(distance<.00001f)probe->matched[phase]++;else probe->different[phase]++;
    }
    if(!complete)probe->missing[phase]++;
}
#endif
