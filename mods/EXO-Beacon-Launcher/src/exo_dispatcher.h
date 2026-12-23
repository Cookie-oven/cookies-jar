/* Original EXO consumer adapter. MIT, copyright 2026
 * enochlophobianumerophobia. One static startup, no embedded provider. */
#ifndef EXO_DISPATCHER_H
#define EXO_DISPATCHER_H
#include <stdatomic.h>
#include "hf_dispatcher_client.h"
#define EXO_DISPATCHER_THREAD_CAPACITY 16u
#define EXO_DISPATCHER_CLOSED 0
#define EXO_DISPATCHER_PUBLISHING 1
#define EXO_DISPATCHER_OPEN 2
#define EXO_DISPATCHER_STOPPED 3
typedef struct {
    HfdStartup startup;
    const HfApi *api;
    HfdClient original;
    atomic_int begun,init_complete,business_complete,publication,cancelled;
    atomic_int begin_result,ready_attempted,ready_result,sdk_cancel_result,cancel_result;
    _Atomic(atomic_int *) business_ready;
    uint32_t init_thread;
    atomic_uint load_thread;
    /* Only the serialized business callback writes these bounded observations. */
    uint64_t calls;
    uint32_t business_ids[16],business_count,business_overflow;
    uint32_t timer_ids[16],timer_count,timer_overflow;
    uint32_t union_ids[16],union_count,union_overflow;
} ExoDispatcher;
static int exo_dispatcher_add_id(uint32_t *ids,uint32_t *count,uint32_t *overflow,uint32_t id){
    if(!id)return 0;
    for(uint32_t i=0;i<*count;i++)if(ids[i]==id)return 0;
    if(*count<EXO_DISPATCHER_THREAD_CAPACITY){ids[(*count)++]=id;return 1;}
    if(!*overflow){*overflow=1;return 1;}return 0;
}
static int exo_dispatcher_status(ExoDispatcher *state,HfdStartupStatus *out){
    *out=(HfdStartupStatus){0};out->size=sizeof *out;
    return hfd_startup_get_status(&state->startup,out);
}
static void exo_dispatcher_deliver(HfMod *mod,float dt,void *user){
    ExoDispatcher *state=user;
    if(atomic_load_explicit(&state->publication,memory_order_acquire)!=EXO_DISPATCHER_OPEN)return;
    state->original.callback(mod,dt,state->original.user);
    if(state->calls!=UINT64_MAX)++state->calls;
    uint32_t id=GetCurrentThreadId();
    int changed=exo_dispatcher_add_id(state->business_ids,&state->business_count,&state->business_overflow,id);
    if(!changed&&state->calls!=1&&state->calls!=120)return;
    HfdStartupStatus s;int observed=exo_dispatcher_status(state,&s);
    exo_dispatcher_add_id(state->union_ids,&state->union_count,&state->union_overflow,state->init_thread);
    exo_dispatcher_add_id(state->union_ids,&state->union_count,&state->union_overflow,atomic_load(&state->load_thread));
    exo_dispatcher_add_id(state->union_ids,&state->union_count,&state->union_overflow,id);
    if(observed==HFD_OK){
        exo_dispatcher_add_id(state->union_ids,&state->union_count,&state->union_overflow,s.initial_control_thread);
        for(unsigned i=0;i<HFD_STARTUP_THREAD_CAPACITY;i++){
            uint32_t timer_id=s.timer_threads[i];if(!timer_id)continue;
            int fresh=exo_dispatcher_add_id(state->timer_ids,&state->timer_count,&state->timer_overflow,timer_id);
            exo_dispatcher_add_id(state->union_ids,&state->union_count,&state->union_overflow,timer_id);
            if(fresh&&state->api->log)state->api->log(mod,"dispatcher timer_thread_id=%u observation=historical",timer_id);
        }
        if(s.timer_thread_overflow){state->timer_overflow=1;state->union_overflow=1;}
    }
    if(state->api->log)state->api->log(mod,
        "dispatcher business callbacks=%llu first_business=1 status=%d plan=%u phase=%u route=%u reason=%u caller_ready=%u ready_result=%d business_thread_id=%u business_unique=%u business_overflow=%u init_thread_id=%u load_thread_id=%u control_thread_id=%u timer_observation=%s timer_callbacks=%u timer_unique=%u timer_overflow=%u local_union=%u union_overflow=%u pool_overhead=UNMEASURED",
        (unsigned long long)state->calls,observed,s.plan,s.phase,s.route,s.reason,s.ready,
        atomic_load(&state->ready_result),id,state->business_count,state->business_overflow,state->init_thread,
        atomic_load(&state->load_thread),s.initial_control_thread,s.timer_callbacks?"OBSERVED":"UNOBSERVED",
        s.timer_callbacks,state->timer_count,state->timer_overflow,state->union_count,state->union_overflow);
}
static int exo_dispatcher_cancel(ExoDispatcher *state){
    if(!state)return HFD_INVALID;
    atomic_store_explicit(&state->cancelled,1,memory_order_release);
    atomic_exchange_explicit(&state->publication,EXO_DISPATCHER_STOPPED,memory_order_acq_rel);
    atomic_int *ready=atomic_load_explicit(&state->business_ready,memory_order_acquire);
    if(ready)atomic_store_explicit(ready,0,memory_order_release);
    int sdk=hfd_startup_cancel(&state->startup);
    atomic_store(&state->sdk_cancel_result,sdk);
    /* A constructing wrapper may still read the caller's descriptor. Do not
     * confirm its drain until it has stopped reading those arguments. */
    int result=sdk==HFD_DRAINED&&atomic_load_explicit(&state->begun,memory_order_acquire)==1?HFD_PENDING:sdk;
    atomic_store(&state->cancel_result,result);return result;
}
static int exo_dispatcher_begin(ExoDispatcher *state,const HfApi *api,const HfdClient *client,atomic_int *business_ready){
    if(!state)return HFD_INVALID;
    if(atomic_load_explicit(&state->cancelled,memory_order_acquire))return HFD_REFUSED;
    int expected=0;
    if(!atomic_compare_exchange_strong_explicit(&state->begun,&expected,1,memory_order_acq_rel,memory_order_acquire))
        return expected==1?HFD_BUSY:atomic_load(&state->begin_result);
    if(atomic_load_explicit(&state->cancelled,memory_order_acquire)){
        atomic_store_explicit(&state->begun,2,memory_order_release);return HFD_REFUSED;
    }
    int result=HFD_INVALID;
    if(api&&client&&business_ready&&client->size>=sizeof *client&&!client->reserved&&client->mod&&client->callback){
        state->api=api;state->original=*client;atomic_store_explicit(&state->business_ready,business_ready,memory_order_release);state->init_thread=GetCurrentThreadId();
        atomic_store(business_ready,0);atomic_store(&state->ready_result,-1);atomic_store(&state->cancel_result,-1);atomic_store(&state->sdk_cancel_result,-1);
        HfdClient bridge={sizeof bridge,0,client->mod,exo_dispatcher_deliver,state};
        HfdRecoveryLimits limits={8,0,8,2000,3000};
        result=hfd_startup_begin(&state->startup,api,&bridge,&limits,250);
        if(result!=HFD_OK)(void)exo_dispatcher_cancel(state);
        HfdStartupStatus s;int observed=exo_dispatcher_status(state,&s);
        if(api->log)api->log(client->mod,
            "dispatcher begin result=%d status=%d plan=%u phase=%u route=%u reason=%u caller_ready=%u ready_attempted=0 first_business=0 init_thread_id=%u",
            result,observed,s.plan,s.phase,s.route,s.reason,s.ready,state->init_thread);
    }
    atomic_store(&state->begin_result,result);
    atomic_store_explicit(&state->begun,2,memory_order_release);return result;
}
static int exo_dispatcher_publish(ExoDispatcher *state){
    if(!state||atomic_load_explicit(&state->cancelled,memory_order_acquire))return HFD_REFUSED;
    if(atomic_load_explicit(&state->begun,memory_order_acquire)!=2)return HFD_PENDING;
    if(atomic_load(&state->begin_result)!=HFD_OK)return HFD_REFUSED;
    if(atomic_load_explicit(&state->init_complete,memory_order_acquire)!=1||
       atomic_load_explicit(&state->business_complete,memory_order_acquire)!=1)return HFD_PENDING;
    int expected=EXO_DISPATCHER_CLOSED;
    if(!atomic_compare_exchange_strong_explicit(&state->publication,&expected,EXO_DISPATCHER_PUBLISHING,memory_order_acq_rel,memory_order_acquire))
        return expected==EXO_DISPATCHER_OPEN?atomic_load(&state->ready_result):expected==EXO_DISPATCHER_STOPPED?HFD_REFUSED:HFD_PENDING;
    atomic_store(&state->ready_attempted,1);
    int result=hfd_startup_ready(&state->startup);atomic_store(&state->ready_result,result);
    HfdStartupStatus s;int observed=exo_dispatcher_status(state,&s);
    if(state->api->log)state->api->log(state->original.mod,
        "dispatcher readiness result=%d status=%d plan=%u phase=%u route=%u reason=%u caller_ready=%u first_business=0 init_thread_id=%u load_thread_id=%u control_thread_id=%u timer_observation=%s timer_callbacks=%u timer_overflow=%u",
        result,observed,s.plan,s.phase,s.route,s.reason,s.ready,state->init_thread,atomic_load(&state->load_thread),s.initial_control_thread,
        s.timer_callbacks?"OBSERVED":"UNOBSERVED",s.timer_callbacks,s.timer_thread_overflow);
    if(result!=HFD_OK&&result!=HFD_PENDING){(void)exo_dispatcher_cancel(state);return result;}
    atomic_int *ready=atomic_load_explicit(&state->business_ready,memory_order_acquire);
    atomic_store_explicit(ready,1,memory_order_release);
    expected=EXO_DISPATCHER_PUBLISHING;
    if(!atomic_compare_exchange_strong_explicit(&state->publication,&expected,EXO_DISPATCHER_OPEN,memory_order_acq_rel,memory_order_acquire)){
        atomic_store_explicit(ready,0,memory_order_release);return HFD_REFUSED;
    }
    return result;
}
static int exo_dispatcher_finish_init(ExoDispatcher *state){
    if(!state)return HFD_INVALID;
    atomic_store_explicit(&state->init_complete,1,memory_order_release);return exo_dispatcher_publish(state);
}
static int exo_dispatcher_business_ready(ExoDispatcher *state){
    if(!state)return HFD_INVALID;
    int expected=0;
    if(atomic_compare_exchange_strong_explicit(&state->business_complete,&expected,-1,memory_order_acq_rel,memory_order_acquire)){
        atomic_store(&state->load_thread,GetCurrentThreadId());atomic_store_explicit(&state->business_complete,1,memory_order_release);
    }
    return exo_dispatcher_publish(state);
}
#endif
