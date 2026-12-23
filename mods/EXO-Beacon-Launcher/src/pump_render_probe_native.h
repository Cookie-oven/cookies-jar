/* Passive observation of the normal render-transfer input. Original code MIT.
 * Include after Owner, QpModelView, SDK/read helpers and pump_transform.h.
 * No pose writes, evaluator calls, extra frame callback or render substitution.
 */
#ifndef EXO_PUMP_RENDER_PROBE_NATIVE_H
#define EXO_PUMP_RENDER_PROBE_NATIVE_H
#include <stdatomic.h>
#include <stdint.h>
#include <float.h>
#include <math.h>
#include <string.h>
#include "pump_render_contracts.h"

#define QPR_SLOTS 64u
#define QPR_SAMPLES 128u
typedef void (*QpRenderOriginal)(void*,const void*,const uint32_t*,uint32_t);
typedef struct {
    /* Immutable after active is published; a slot is never reused. */
    uint64_t shot;Owner owner;QpModelView view;float base[3];unsigned thread;
    atomic_uint calls,claimed,samples,owner_fail,read_fail,node81,node173,workers,capped,max_bits,max_node81_bits,summary;
} QpRenderSlot;
typedef struct {
    atomic_uint ready,active,previous_ready;
    /* Only init/begin on the existing game-thread dispatcher access these. */
    unsigned attempted,used,capacity_logged;
    QpRenderSlot slots[QPR_SLOTS];
} QpRenderNative;
static QpRenderNative qpr_probe;
static QpRenderOriginal qp_render_original;

static int qpr_claim(QpRenderSlot *s) {
    unsigned n=atomic_load_explicit(&s->claimed,memory_order_relaxed);
    /* Strong CAS cannot fail spuriously. Other successful claims increase n,
     * so this loop has at most QPR_SAMPLES failed exchanges, with no waits. */
    while(n<QPR_SAMPLES)
        if(atomic_compare_exchange_strong_explicit(&s->claimed,&n,n+1,memory_order_relaxed,memory_order_relaxed))return 1;
    atomic_store_explicit(&s->capped,1,memory_order_relaxed);return 0;
}
static void qpr_max(atomic_uint *value,float distance) {
    unsigned bits,previous;_Static_assert(sizeof(bits)==sizeof(distance),"32-bit float representation");
    memcpy(&bits,&distance,sizeof(bits));previous=atomic_load_explicit(value,memory_order_relaxed);
    /* Only finite nonnegative floats reach this integer-order maximum. */
    while(previous<bits && !atomic_compare_exchange_strong_explicit(value,&previous,bits,
           memory_order_relaxed,memory_order_relaxed)){}
}
static int qpr_list_stable(const uint32_t *indices,const uint32_t *copy,uint32_t count) {
    size_t bytes=(size_t)count*4;
    for(size_t at=0;at<bytes;at+=64) {
        size_t size=bytes-at;if(size>64)size=64;
        if(!matches((uintptr_t)indices+at,(const uint8_t*)copy+at,size))return 0;
    }
    return 1;
}
static void qpr_observe(QpRenderSlot *s,const uint32_t *indices,uint32_t count) {
    QpModelView before,after;uint32_t nodes[198],id;float parent[16],pose[16],neutral[3];int failed=0;
    if(!model_pump_view(&s->owner,&before) || memcmp(&before,&s->view,sizeof(before))) {
        atomic_fetch_add_explicit(&s->owner_fail,1,memory_order_relaxed);return;
    }
    if(count>198 || (count && !read_at((uintptr_t)indices,nodes,(size_t)count*4)) ||
       !read_at(before.graph+4,&id,4) || !read_at(before.poses+80*64,parent,64) ||
       !read_at(before.poses+81*64,pose,64))failed=1;
    if(!failed && (!matches(before.graph+4,&id,4) ||
       !matches(before.poses+80*64,parent,64) || !matches(before.poses+81*64,pose,64) ||
       !qpr_list_stable(indices,nodes,count) ||
       !qp_transform_valid(pose) || !qp_world_position(parent,s->base,neutral)))failed=1;
    if(!model_pump_view(&s->owner,&after) || memcmp(&before,&after,sizeof(before))) {
        atomic_fetch_add_explicit(&s->owner_fail,1,memory_order_relaxed);return;
    }
    unsigned has81=0,has173=0;
    if(!failed)for(unsigned i=0;i<count;i++) {
        if(nodes[i]>=198){failed=1;break;}has81|=nodes[i]==81;has173|=nodes[i]==173;
    }
    if(failed){atomic_fetch_add_explicit(&s->read_fail,1,memory_order_relaxed);return;}
    double x=(double)pose[12]-neutral[0],y=(double)pose[13]-neutral[1],z=(double)pose[14]-neutral[2];
    double distance=sqrt(x*x+y*y+z*z);
    if(!isfinite(distance) || distance>FLT_MAX){atomic_fetch_add_explicit(&s->read_fail,1,memory_order_relaxed);return;}
    atomic_fetch_add_explicit(&s->samples,1,memory_order_relaxed);
    atomic_fetch_add_explicit(&s->node81,has81,memory_order_relaxed);
    atomic_fetch_add_explicit(&s->node173,has173,memory_order_relaxed);qpr_max(&s->max_bits,(float)distance);
    if(has81)qpr_max(&s->max_node81_bits,(float)distance);
}
static void qp_render_probe_hook(void *queue,const void *graph,const uint32_t *indices,uint32_t count) {
    unsigned active=atomic_load_explicit(&qpr_probe.active,memory_order_acquire);
    if(atomic_load_explicit(&qpr_probe.ready,memory_order_acquire) && active && active<=QPR_SLOTS) {
        QpRenderSlot *s=&qpr_probe.slots[active-1];
        if((uintptr_t)graph==s->view.graph) {
            atomic_fetch_add_explicit(&s->calls,1,memory_order_relaxed);
            if(GetCurrentThreadId()!=s->thread)atomic_fetch_add_explicit(&s->workers,1,memory_order_relaxed);
            if(qpr_claim(s))qpr_observe(s,indices,count);
        }
    }
    /* Read the mutable hook-chain pointer on every call, including inactive,
     * unsupported and partially registered paths. Arguments are unchanged. */
    qp_render_original(queue,graph,indices,count);
}
static void qp_render_probe_init(void) {
    if(qpr_probe.attempted || !model_exe || !hf || !hf->hook || !hf->read_code)return;
    qpr_probe.attempted=1;
    atomic_store_explicit(&qpr_probe.previous_ready,
        fb_pins(model_exe,qpr_previous_pins,COUNT(qpr_previous_pins)),memory_order_release);
    if(model_exe>UINTPTR_MAX-0x4f2176u || !fb_pins(model_exe,qpr_code_pins,COUNT(qpr_code_pins))) {
        hf->log(self,"pump render probe unavailable: complete transfer/allocator contract differs");return;
    }
    if(hf->hook(self,model_exe+0x4f20b0,(void*)qp_render_probe_hook,(void**)&qp_render_original)) {
        hf->log(self,"pump render probe unavailable: hook registration refused; any installed wrapper remains pass-through");return;
    }
    atomic_store_explicit(&qpr_probe.ready,1,memory_order_release);
    hf->log(self,"passive pump render-transfer input probe ready; source matrices are not proof of rendered pixels");
}
static unsigned qp_render_probe_begin(uint64_t shot,const Owner *owner,const QpModelView *view,const float base[3]) {
    atomic_store_explicit(&qpr_probe.active,0,memory_order_release);
    QpModelView actual;
    if(!atomic_load_explicit(&qpr_probe.ready,memory_order_acquire) || !shot || !owner || !view || !base ||
       !isfinite(base[0]) || !isfinite(base[1]) || !isfinite(base[2]) ||
       !model_pump_view(owner,&actual) || memcmp(&actual,view,sizeof(actual)))return 0;
    if(qpr_probe.used>=QPR_SLOTS) {
        if(!qpr_probe.capacity_logged++)hf->log(self,"pump render probe unmeasured: 64 immutable shot slots exhausted; restart required for more observations");
        return 0;
    }
    unsigned index=qpr_probe.used++;QpRenderSlot *s=&qpr_probe.slots[index];
    s->shot=shot;s->owner=*owner;s->view=*view;memcpy(s->base,base,12);s->thread=GetCurrentThreadId();
    atomic_store_explicit(&qpr_probe.active,index+1,memory_order_release);return index+1;
}
static void qp_render_probe_end(unsigned slot) {
    if(!slot || slot>QPR_SLOTS)return;unsigned expected=slot;
    atomic_compare_exchange_strong_explicit(&qpr_probe.active,&expected,0,memory_order_acq_rel,memory_order_acquire);
}
static void qp_render_probe_summary(unsigned slot) {
    if(!slot || slot>qpr_probe.used || slot>QPR_SLOTS)return;QpRenderSlot *s=&qpr_probe.slots[slot-1];
    if(atomic_exchange_explicit(&s->summary,1,memory_order_relaxed))return;
    unsigned bits=atomic_load_explicit(&s->max_bits,memory_order_relaxed);float distance;memcpy(&distance,&bits,4);
    unsigned sent_bits=atomic_load_explicit(&s->max_node81_bits,memory_order_relaxed);float sent_distance;memcpy(&sent_distance,&sent_bits,4);
    /* One bounded game-thread snapshot, without waiting for workers. A worker
     * already holding this immutable slot may still add observations later.
     * calls/workers cover all matching-graph calls; samples/failures/membership
     * cover at most 128 attempts. node81/node173 count valid sampled lists,
     * independently of whether their sampled source displacement is nonzero. */
    hf->log(self,"pump-render-source shot=%llu slot=%u snapshot=1 calls=%u attempts=%u samples=%u owner-fail=%u read-fail=%u node81=%u node173=%u workers=%u source-max=%.7g source81-max=%.7g capped=%u",
        (unsigned long long)s->shot,slot,atomic_load(&s->calls),atomic_load(&s->claimed),atomic_load(&s->samples),
        atomic_load(&s->owner_fail),atomic_load(&s->read_fail),atomic_load(&s->node81),atomic_load(&s->node173),
        atomic_load(&s->workers),distance,sent_distance,atomic_load(&s->capped));
}
#endif
