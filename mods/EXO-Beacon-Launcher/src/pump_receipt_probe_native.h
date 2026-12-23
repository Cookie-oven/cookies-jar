/* Passive SDK15 render-graph candidates. Original code MIT. No pose writes,
 * forced calls or extra callback. Current-map identity cannot prove payload
 * generation or exact request ownership. */
#ifndef EXO_PUMP_RECEIPT_PROBE_NATIVE_H
#define EXO_PUMP_RECEIPT_PROBE_NATIVE_H
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <float.h>
#include "pump_receipt_contracts.h"
#define QRR_SLOTS 64u
#define QRR_SAMPLES 128u
typedef void (*QpReceiptOriginal)(void*,uint32_t,const void*,uint8_t);
typedef struct {
    /* Immutable after publication; never reused during the session. */
    uint64_t shot;Owner owner;QpModelView view;float base[3];uintptr_t pool;
    uint32_t full_id;unsigned thread;
    atomic_uint calls,claimed,samples,missing81,owner_fail,read_fail,workers,capped,late,max_bits,summary;
} QrrSlot;
typedef struct {atomic_uint ready,active;unsigned attempted,used,capacity_logged;QrrSlot slots[QRR_SLOTS];} QrrNative;
static QrrNative qrr_probe;
static QpReceiptOriginal qp_receipt_original;
typedef struct {
    uintptr_t allocator,pool,render_pool,objects,map,object,manager,current,dirty;
    uint32_t mask,object_count,map_count,index,dirty_word;
    uint8_t source[12],current_header[16],dirty_header[16];
    float parent[12],pose[12];
} QrrSnapshot;
static int qrr_read(uintptr_t base,uintptr_t offset,void *out,size_t size){
    if(!base || !size || base>UINTPTR_MAX-offset)return 0;
    uintptr_t at=base+offset;if(at>UINTPTR_MAX-(size-1))return 0;
    return read_at(at,out,size);
}
static uint32_t qrr_u32(const uint8_t *p){uint32_t v;memcpy(&v,p,4);return v;}
static uintptr_t qrr_ptr(const uint8_t *p){uintptr_t v;memcpy(&v,p,8);return v;}
static int qrr_affine(const float packed[12],float matrix[16]){
    memset(matrix,0,64);matrix[15]=1;
    for(unsigned r=0;r<3;r++)for(unsigned c=0;c<4;c++){
        float value=packed[r*4+c];if(!isfinite(value))return 0;matrix[c*4+r]=value;
    }
    return qp_transform_valid(matrix);
}
static int qrr_claim(QrrSlot *s){
    unsigned n=atomic_load_explicit(&s->claimed,memory_order_relaxed);
    for(unsigned retry=0;retry<QRR_SAMPLES && n<QRR_SAMPLES;retry++)
        if(atomic_compare_exchange_strong_explicit(&s->claimed,&n,n+1,memory_order_relaxed,memory_order_relaxed))return 1;
    atomic_store_explicit(&s->capped,1,memory_order_relaxed);return 0;
}
static void qrr_max(QrrSlot *s,float value){
    unsigned bits,old;_Static_assert(sizeof(bits)==sizeof(value),"32-bit float");memcpy(&bits,&value,4);
    old=atomic_load_explicit(&s->max_bits,memory_order_relaxed);
    /* Strong CAS failures require another successful publication; there can
     * be at most 128 publications, so this loop has a fixed bound. */
    for(unsigned retry=0;retry<QRR_SAMPLES && old<bits;retry++)
        if(atomic_compare_exchange_strong_explicit(&s->max_bits,&old,bits,memory_order_relaxed,memory_order_relaxed))return;
}
static int qrr_snapshot(QrrSlot *s,uintptr_t manager,uint32_t slot,uintptr_t graph,QrrSnapshot *v){
    memset(v,0,sizeof(*v));
    if(!qrr_read(manager,8,&v->allocator,8) || v->allocator<0x1e8 || (v->allocator&7))return 0;
    uintptr_t render=v->allocator-0x1e8;
    if(!qrr_read(s->view.world,0x2301f8,&v->pool,8) || v->pool!=s->pool ||
       !qrr_read(s->view.graph,4,v->source,12) || qrr_u32(v->source)!=s->full_id ||
       v->pool>UINTPTR_MAX-0x10 || qrr_ptr(v->source+4)!=v->pool+0x10 ||
       !qrr_read(render,0x150,&v->render_pool,8) || v->render_pool!=v->pool ||
       !qrr_read(v->pool,0x40,&v->mask,4) || slot!=(s->full_id&v->mask) ||
       !qrr_read(render,0x168,&v->object_count,4) || !v->object_count || v->object_count>1000000 ||
       !qrr_read(render,0x170,&v->objects,8) ||
       !qrr_read(render,0x1b8,&v->map_count,4) || !v->map_count || v->map_count>1000000 || slot>=v->map_count ||
       !qrr_read(render,0x1c0,&v->map,8) ||
       !qrr_read(v->map,(uintptr_t)slot*4,&v->index,4) || v->index>=v->object_count ||
       !qrr_read(v->objects,(uintptr_t)v->index*8,&v->object,8) || v->object!=graph ||
       !qrr_read(render,0x268,&v->manager,8) || v->manager!=manager ||
       !qrr_read(graph,0x10,v->current_header,16) || qrr_u32(v->current_header)!=198 ||
       qrr_u32(v->current_header+4)<198 || qrr_u32(v->current_header+4)>1000000 ||
       !qrr_read(graph,0x50,v->dirty_header,16) || qrr_u32(v->dirty_header+8)<96 || qrr_u32(v->dirty_header+8)>4096)return 0;
    v->current=qrr_ptr(v->current_header+8);v->dirty=qrr_ptr(v->dirty_header);
    return qrr_read(v->dirty,8,&v->dirty_word,4) && qrr_read(v->current,80*48,v->parent,48) && qrr_read(v->current,81*48,v->pose,48);
}
typedef struct {uintptr_t allocator,first_manager,render_pool,pool;uint32_t mask;uint8_t source[12];} QrrPrefix;
static int qrr_prefix(QrrSlot *s,uintptr_t manager,uint32_t slot,QrrPrefix *v){
    memset(v,0,sizeof(*v));
    if(!qrr_read(manager,8,&v->allocator,8) || v->allocator<0x1e8 || (v->allocator&7))return 0;
    uintptr_t render=v->allocator-0x1e8;
    return qrr_read(render,0x268,&v->first_manager,8) && v->first_manager==manager &&
        qrr_read(render,0x150,&v->render_pool,8) && v->render_pool==s->pool &&
        qrr_read(s->view.world,0x2301f8,&v->pool,8) && v->pool==s->pool &&
        qrr_read(s->view.graph,4,v->source,12) && qrr_u32(v->source)==s->full_id &&
        v->pool<=UINTPTR_MAX-0x10 && qrr_ptr(v->source+4)==v->pool+0x10 &&
        qrr_read(v->pool,0x40,&v->mask,4) && slot==(s->full_id&v->mask);
}
static void qrr_observe(QrrSlot *s,unsigned active,uintptr_t manager,uint32_t slot,uintptr_t graph){
    QpModelView before,after;QrrSnapshot first,second;float parent[16],pose[16],neutral[3];
    if(!model_pump_view(&s->owner,&before) || memcmp(&before,&s->view,sizeof(before))){atomic_fetch_add(&s->owner_fail,1);return;}
    int valid=qrr_snapshot(s,manager,slot,graph,&first) && qrr_snapshot(s,manager,slot,graph,&second) && !memcmp(&first,&second,sizeof(first));
    if(!model_pump_view(&s->owner,&after) || memcmp(&before,&after,sizeof(before))){atomic_fetch_add(&s->owner_fail,1);return;}
    if(!valid || !qrr_affine(first.parent,parent) || !qrr_affine(first.pose,pose) || !qp_world_position(parent,s->base,neutral)){
        atomic_fetch_add(&s->read_fail,1);return;
    }
    double x=(double)pose[12]-neutral[0],y=(double)pose[13]-neutral[1],z=(double)pose[14]-neutral[2];
    double distance=sqrt(x*x+y*y+z*z);
    if(!isfinite(distance) || distance>FLT_MAX){atomic_fetch_add(&s->read_fail,1);return;}
    if(atomic_load_explicit(&qrr_probe.active,memory_order_acquire)!=active){atomic_fetch_add(&s->late,1);return;}
    if(!(first.dirty_word&0x00040000u)){atomic_fetch_add(&s->missing81,1);return;}
    atomic_fetch_add_explicit(&s->samples,1,memory_order_relaxed);qrr_max(s,(float)distance);
}
static void qp_receipt_probe_hook(void *manager,uint32_t slot,const void *graph,uint8_t flag){
    unsigned active=atomic_load_explicit(&qrr_probe.active,memory_order_acquire);
    if(atomic_load_explicit(&qrr_probe.ready,memory_order_acquire) && active && active<=QRR_SLOTS && !flag){
        /* This manager serves all graphs. Two equal six-read/48-byte prefixes
         * filter pool/full-ID/slot and first-manager identity before claiming
         * the per-shot budget or doing the more expensive owner/view checks. */
        QrrPrefix first,second;QrrSlot *s=&qrr_probe.slots[active-1];
        if(qrr_prefix(s,(uintptr_t)manager,slot,&first) && qrr_prefix(s,(uintptr_t)manager,slot,&second) &&
           !memcmp(&first,&second,sizeof(first))){
            atomic_fetch_add_explicit(&s->calls,1,memory_order_relaxed);
            if(GetCurrentThreadId()!=s->thread)atomic_fetch_add_explicit(&s->workers,1,memory_order_relaxed);
            if(qrr_claim(s))qrr_observe(s,active,(uintptr_t)manager,slot,(uintptr_t)graph);
        }
    }
    /* Read the mutable chain pointer on every invocation, including partial
     * registration and disabled/failed reads. Preserve all four arguments. */
    qp_receipt_original(manager,slot,graph,flag);
}
static void qp_receipt_probe_init(void){
    if(qrr_probe.attempted || !model_exe || !hf || !hf->hook || !hf->read_code)return;
    qrr_probe.attempted=1;
    if(model_exe>UINTPTR_MAX-0x58efb0u || !fb_pins(model_exe,qrr_code_pins,COUNT(qrr_code_pins))){hf->log(self,"pump render candidate unavailable: complete native contract differs");return;}
    if(hf->hook(self,model_exe+0x58e9e0,(void*)qp_receipt_probe_hook,(void**)&qp_receipt_original)){
        hf->log(self,"pump render candidate unavailable: registration refused; installed wrapper remains pass-through");return;
    }
    atomic_store_explicit(&qrr_probe.ready,1,memory_order_release);
    hf->log(self,"passive pump render candidate probe ready; fullpayload/requestgeneration-unverified");
}
/* Begin runs only on the existing game-thread dispatcher. Refusal messages
 * belong here; the worker hook and observation helpers never log. */
static unsigned qrr_refuse_begin(uint64_t shot,const char *stage){
    if(hf && hf->log)hf->log(self,"pump-render-candidate shot=%llu unmeasured stage=%s",(unsigned long long)shot,stage);
    return 0;
}
static unsigned qp_receipt_probe_begin(uint64_t shot,const Owner *owner,const QpModelView *view,const float base[3]){
    atomic_store_explicit(&qrr_probe.active,0,memory_order_release);
    QpModelView before,after;uint8_t source[12],again[12];uintptr_t pool,second_pool;
    if(!atomic_load_explicit(&qrr_probe.ready,memory_order_acquire))return qrr_refuse_begin(shot,"not-ready");
    if(!shot || !owner || !view || !base || !isfinite(base[0]) || !isfinite(base[1]) || !isfinite(base[2]))return qrr_refuse_begin(shot,"input");
    if(!model_pump_view(owner,&before) || memcmp(&before,view,sizeof(before)))return qrr_refuse_begin(shot,"owner");
    if(!qrr_read(view->graph,4,source,12) || qrr_u32(source)==0x00ffffffu || qrr_u32(source)==UINT32_MAX)return qrr_refuse_begin(shot,"source-ID");
    if(!qrr_read(view->world,0x2301f8,&pool,8) || !pool || (pool&7) || pool>UINTPTR_MAX-0x10 || qrr_ptr(source+4)!=pool+0x10)return qrr_refuse_begin(shot,"pool-link");
    if(!qrr_read(view->graph,4,again,12) || memcmp(source,again,12) ||
       !qrr_read(view->world,0x2301f8,&second_pool,8) || second_pool!=pool ||
       !model_pump_view(owner,&after) || memcmp(&before,&after,sizeof(before)))return qrr_refuse_begin(shot,"unstable");
    if(qrr_probe.used>=QRR_SLOTS){if(!qrr_probe.capacity_logged++)hf->log(self,"pump render candidate unmeasured: 64 immutable slots exhausted");return 0;}
    unsigned index=qrr_probe.used++;QrrSlot *s=&qrr_probe.slots[index];
    s->shot=shot;s->owner=*owner;s->view=*view;memcpy(s->base,base,12);s->pool=pool;s->full_id=qrr_u32(source);s->thread=GetCurrentThreadId();
    atomic_store_explicit(&qrr_probe.active,index+1,memory_order_release);return index+1;
}
static void qp_receipt_probe_end(unsigned slot){
    if(!slot || slot>QRR_SLOTS)return;unsigned expected=slot;
    atomic_compare_exchange_strong_explicit(&qrr_probe.active,&expected,0,memory_order_acq_rel,memory_order_acquire);
}
static void qp_receipt_probe_summary(unsigned slot){
    if(!slot || slot>qrr_probe.used || slot>QRR_SLOTS)return;QrrSlot *s=&qrr_probe.slots[slot-1];
    if(atomic_exchange_explicit(&s->summary,1,memory_order_relaxed))return;
    unsigned bits=atomic_load_explicit(&s->max_bits,memory_order_relaxed);float distance;memcpy(&distance,&bits,4);
    hf->log(self,"pump-render-candidate shot=%llu slot=%u snapshot=1 inflight-late-updates=possible fullpayload/requestgeneration-unverified calls=%u claims=%u samples=%u missing-dirty81=%u owner-fail=%u read-fail=%u late=%u workers=%u candidate-max=%.7g capped=%u",
        (unsigned long long)s->shot,slot,atomic_load(&s->calls),atomic_load(&s->claimed),atomic_load(&s->samples),atomic_load(&s->missing81),
        atomic_load(&s->owner_fail),atomic_load(&s->read_fail),atomic_load(&s->late),atomic_load(&s->workers),distance,atomic_load(&s->capped));
}
#endif
