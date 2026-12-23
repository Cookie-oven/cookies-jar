/* Queued C pump adapter. All mutable game state is owned by the SDK thread. */
#ifndef EXO_QUEUED_PUMP_NATIVE_H
#define EXO_QUEUED_PUMP_NATIVE_H
#include "pump_queue.h"
#include "pump_observer.h"
#include "pump_transform.h"
#include "pump_probe.h"
#include "pump_render_probe_native.h"
#include "pump_receipt_probe_native.h"
#include "queued_pump_contracts.h"
typedef struct {
    atomic_int ready,fault,foreign_seen;
    atomic_uint foreign_active;
    atomic_uint thread,unit;
    atomic_uintptr_t world;
    uintptr_t local_address,setter_address,pose_address;
    Owner candidate,owner;
    QpModelView view;
    QpState state;QpObserver observer;
    QpProbe probe;uint64_t probe_serial;unsigned render_probe_slot,receipt_probe_slot;float probe_age;
    uint64_t route,accepted_route;
    uintptr_t route_selection;
    uint32_t route_unit;
    int setter_inflight,blocked,installed,fault_logged;
    float init_timer;int waiting_logged;
    unsigned traces,refusal_traces;
} QpNative;
static QpNative qpn;
static FbLaunchOriginal qp_original_launch;
static FbWorldPose qp_original_pose;
static uint32_t (*qp_original_consume)(uintptr_t);
typedef struct {int active;uint32_t unit;float parent[16],base[3];alignas(16) float output[16];} QpScope;
static _Thread_local QpScope qp_scope;
static int qp_on_thread(void);
static void qp_probe_finish(const char *reason) {
    QpProbe *p=&qpn.probe;if(!p->active)return;
    qp_render_probe_end(qpn.render_probe_slot);
    qp_receipt_probe_end(qpn.receipt_probe_slot);
    hf->log(self,"pump-observe shot=%llu reason=%s unit=%08x requests=%u neutral=%u requested-max=%.7g (pose samples, not rendered proof)",
        (unsigned long long)p->shot,reason,qpn.owner.unit,p->requests,p->restore_requests,p->requested_excursion);
    static const char *names[]={"frame","before-consumer","after-consumer"};
    for(unsigned i=0;i<QP_PROBE_PHASES;i++)hf->log(self,
        "pump-observe-phase shot=%llu phase=%s attempts=%u local=%u world=%u previous=%u partial=%u matches=%u differs=%u local-max=%.7g world-max=%.7g previous-max=%.7g",
        (unsigned long long)p->shot,names[i],p->attempts[i],p->local_samples[i],p->world_samples[i],p->previous_samples[i],p->missing[i],
        p->matched[i],p->different[i],p->local_excursion[i],p->world_excursion[i],p->previous_excursion[i]);
    qp_render_probe_summary(qpn.render_probe_slot);qp_receipt_probe_summary(qpn.receipt_probe_slot);
    p->active=0;qpn.render_probe_slot=qpn.receipt_probe_slot=0;
}
static void qp_probe_start(void) {
    qp_probe_finish("retrigger");if(qpn.probe_serial==UINT64_MAX)return;
    qp_probe_begin(&qpn.probe,++qpn.probe_serial,qpn.state.base);qpn.probe_age=0;
    qpn.render_probe_slot=qp_render_probe_begin(qpn.probe_serial,&qpn.owner,&qpn.view,qpn.state.base);
    qpn.receipt_probe_slot=qp_receipt_probe_begin(qpn.probe_serial,&qpn.owner,&qpn.view,qpn.state.base);
}
static void qp_probe_capture(unsigned phase,int compare_request) {
    if(!qpn.probe.active || !qpn.state.owned || phase>=QP_PROBE_PHASES ||
       qpn.probe.attempts[phase]>=QP_PROBE_SAMPLES || !qp_on_thread())return;
    QpProbeSample sample={0};QpModelView before,after;float parent[16],pose[16];uintptr_t previous=0;
    int identity=model_pump_view(&qpn.owner,&before) && !memcmp(&before,&qpn.view,sizeof(before));
    if(identity) {
        sample.local_valid=read_at(before.local+81*64+0x24,sample.local,12) && qp_probe_finite(sample.local);
        sample.world_valid=read_at(before.poses+80*64,parent,64) && read_at(before.poses+81*64,pose,64) &&
            qp_transform_valid(pose) && qp_world_position(parent,qpn.probe.base,sample.neutral);
        if(sample.world_valid) {
            memcpy(sample.world,pose+12,12);
            sample.world_valid=matches(before.poses+80*64,parent,64) && matches(before.poses+81*64,pose,64);
        }
        if(atomic_load_explicit(&qpr_probe.previous_ready,memory_order_acquire) && pointer(before.graph+0x30,&previous)) {
            float old_parent[16],old_pose[16];
            sample.previous_valid=read_at(previous+80*64,old_parent,64) && read_at(previous+81*64,old_pose,64) &&
                qp_transform_valid(old_pose) && qp_world_position(old_parent,qpn.probe.base,sample.previous_neutral) &&
                matches(previous+80*64,old_parent,64) && matches(previous+81*64,old_pose,64) && matches(before.graph+0x30,&previous,8);
            if(sample.previous_valid)memcpy(sample.previous,old_pose+12,12);
        }
        identity=model_pump_view(&qpn.owner,&after) && !memcmp(&before,&after,sizeof(before));
        if(sample.local_valid && !matches(before.local+81*64+0x24,sample.local,12))sample.local_valid=0;
    }
    if(!identity)sample.local_valid=sample.world_valid=sample.previous_valid=0;
    if(compare_request && qpn.state.pending) {
        memcpy(sample.request,qpn.state.pending_value,12);sample.request_valid=1;
    }
    qp_probe_record(&qpn.probe,phase,&sample);
}
static void qp_fault(const char *reason) {
    if(!atomic_exchange_explicit(&qpn.fault,1,memory_order_acq_rel) && hf->log)
        hf->log(self,"queued pump stopped: %s; guarded neutral cleanup retained",reason);
}
static int qp_on_thread(void) {
    return atomic_load_explicit(&qpn.thread,memory_order_acquire)==GetCurrentThreadId();
}
static int qp_api(void) {
    FbNative *n=&fb_native;uintptr_t script,units,a,b,c;
    return atomic_load_explicit(&qpn.ready,memory_order_acquire) && qp_on_thread() &&
        n->code_ready && n->bound && n->local_position && n->set_position && n->world_pose &&
        n->unit_alive && n->has_node && n->find_node &&
        pointer(game_base+FB_SCRIPT_RVA,&script) && script==n->script &&
        pointer(script+0x18,&units) && units==n->units &&
        read_at(units,&a,8) && a==qpn.local_address && a==(uintptr_t)n->local_position &&
        read_at(units+0x38,&b,8) && b==qpn.setter_address && b==(uintptr_t)n->set_position &&
        read_at(units+0x90,&c,8) && c==qpn.pose_address && c==(uintptr_t)n->world_pose;
}
static int qp_sample(const Owner *owner,QpModelView *view,float local[3],float parent[16],float pose[16]) {
    QpModelView before,after;
    if(!qp_api() || !model_pump_view(owner,&before) || !fb_native.unit_alive(owner->unit) ||
       !fb_native.has_node(owner->unit,UINT32_C(0xb5d00f4d)) ||
       fb_native.find_node(owner->unit,UINT32_C(0xb5d00f4d))!=81 ||
       !read_at(before.local+81*64+0x24,local,12) || !qp_finite(local) ||
       !read_at(before.poses+80*64,parent,64) || !qp_transform_valid(parent) ||
       !read_at(before.poses+81*64,pose,64) || !qp_transform_valid(pose) ||
       !model_pump_view(owner,&after) || memcmp(&before,&after,sizeof(before)) ||
       !matches(before.local+81*64+0x24,local,12) || !matches(before.poses+80*64,parent,64))return 0;
    *view=before;return 1;
}
static void qp_settle_consumed_restore(uintptr_t world) {
    QpObserver *o=&qpn.observer;
    if(!qpn.state.owned || !qpn.state.pending_restore || world!=qpn.view.world ||
       qpn.setter_inflight || !qp_observer_ready(o) || o->world!=world ||
       o->consumed!=o->submitted || atomic_load_explicit(&qpn.foreign_seen,memory_order_acquire) ||
       atomic_load_explicit(&qpn.foreign_active,memory_order_acquire))return;
    QpModelView view;float local[3],parent[16],pose[16];uint32_t count;
    /* Same game-thread API, owner/rig and pose checks as normal cleanup. No
     * setter, evaluator or consumer call: settle only the completed ledger. */
    if(!qp_sample(&qpn.owner,&view,local,parent,pose) || memcmp(&view,&qpn.view,sizeof(view)) ||
       !read_u32(world+0x170038,&count) || count)return;
    (void)qp_settle_restore(&qpn.state,1,local,o->consumed,1);
}
static uint32_t queued_consume_hook(uintptr_t world) {
    if(!atomic_load_explicit(&qpn.ready,memory_order_acquire) ||
       world!=atomic_load_explicit(&qpn.world,memory_order_acquire))return qp_original_consume(world);
    if(!qp_on_thread()) {
        /* Never touch SDK-thread state or log through the SDK on another thread. */
        atomic_fetch_add_explicit(&qpn.foreign_active,1,memory_order_acq_rel);
        atomic_store_explicit(&qpn.foreign_seen,1,memory_order_release);
        atomic_store_explicit(&qpn.fault,1,memory_order_release);
        uint32_t result=qp_original_consume(world);
        atomic_fetch_sub_explicit(&qpn.foreign_active,1,memory_order_acq_rel);return result;
    }
    if(atomic_load_explicit(&qpn.foreign_seen,memory_order_acquire))qpn.observer.faulted=1;
    if(qpn.setter_inflight) {qp_fault("consumer reentered a setter");qpn.observer.faulted=1;}
    QpConsumeTicket ticket=qp_observer_enter(&qpn.observer,world,GetCurrentThreadId());
    int new_boundary=ticket.tracked && ticket.submitted>qpn.observer.consumed;
    qp_probe_capture(QP_PROBE_BEFORE,0);
    uint32_t result=qp_original_consume(world);
    qp_probe_capture(QP_PROBE_AFTER,new_boundary && !qpn.observer.faulted &&
        qpn.state.pending && qpn.state.pending_serial<=ticket.submitted);
    qp_observer_leave(&qpn.observer,ticket,GetCurrentThreadId());
    if(qpn.observer.faulted)qp_fault("consumer phase or nesting differs");
    qp_settle_consumed_restore(world);
    return result;
}
static const void *queued_pose_hook(uint32_t unit,uint32_t node) {
    /* The hook-chain original is mutable and must be read on every call. */
    const void *result=qp_original_pose(unit,node);
    if(!qp_scope.active || unit!=qp_scope.unit || node!=81 || !qp_on_thread())return result;
    float current[16];
    if(!result || !read_at((uintptr_t)result,current,64) ||
       !qp_neutral_pose(qp_scope.parent,current,qp_scope.base,qp_scope.output)) {
        qp_fault("launch pose unreadable");return result;
    }
    return qp_scope.output;
}
static uintptr_t queued_launch_hook(uintptr_t selection,uint32_t unit,uint32_t node) {
    if(!atomic_load_explicit(&qpn.ready,memory_order_acquire) ||
       unit!=atomic_load_explicit(&qpn.unit,memory_order_acquire) || node!=UINT32_C(0xb5d00f4d))
        return qp_original_launch(selection,unit,node);
    if(!qp_on_thread()) {
        atomic_store_explicit(&qpn.fault,1,memory_order_release);
        return qp_original_launch(selection,unit,node);
    }
    if(qp_scope.active) {
        QpScope saved=qp_scope;qp_scope.active=0;qp_fault("nested launcher call");
        uintptr_t result=qp_original_launch(selection,unit,node);qp_scope=saved;return result;
    }
    if(qpn.route!=UINT64_MAX)++qpn.route;else qp_fault("launch serial exhausted");
    qpn.route_selection=selection;qpn.route_unit=unit;
    QpModelView view;float local[3],parent[16],pose[16];
    if(qpn.state.owned && unit==qpn.owner.unit) {
        if(qp_sample(&qpn.owner,&view,local,parent,pose) && !memcmp(&view,&qpn.view,sizeof(view)) &&
           qp_known_position(&qpn.state,local)) {
            qp_scope.active=1;qp_scope.unit=unit;memcpy(qp_scope.parent,parent,64);memcpy(qp_scope.base,qpn.state.base,12);
        } else qp_fault("owned launch pose changed");
    }
    uintptr_t result=qp_original_launch(selection,unit,node);
    qp_scope.active=0;return result;
}
static int qp_lost(void) {
    if(fb_owner(&qpn.owner)==0)return 1;
    ModelUnit unit;
    return model_unit(&qpn.owner,&unit) && unit.world!=qpn.view.world;
}
static int qp_submit(const QpRequest *request,const float current[3]) {
    QpModelView view;float local[3],parent[16],pose[16];uint32_t queued;
    QpObserver *o=&qpn.observer;
    if(!qp_finite(request->value) || !qp_sample(&qpn.owner,&view,local,parent,pose) ||
       memcmp(&view,&qpn.view,sizeof(view)) || !qp_equal(current,local) ||
       !qp_known_position(&qpn.state,local) || qpn.setter_inflight || o->depth ||
       atomic_load_explicit(&qpn.foreign_active,memory_order_acquire) ||
       o->world!=view.world || o->submitted==UINT64_MAX ||
       !read_u32(view.world+0x170038,&queued) || queued>=8192 ||
       (!request->restore && (stopped || atomic_load_explicit(&qpn.fault,memory_order_acquire) || !qp_observer_ready(o))))return 0;
    uint64_t serial=o->submitted+1;
    alignas(16) float value[4]={request->value[0],request->value[1],request->value[2],0};
    /* Every refusal is above. Intent precedes the void setter; the receipt
     * boundary becomes visible only after the complete queued record exists. */
    qpn.setter_inflight=1;qp_submitted(&qpn.state,request,serial);qp_probe_request(&qpn.probe,request->value,request->restore);
    fb_native.set_position(qpn.owner.unit,81,value);
    qpn.setter_inflight=0;
    if(!qp_observer_publish(o,serial,view.world,GetCurrentThreadId()))qp_fault("submission publication failed");
    if(qpn.traces++<10)hf->log(self,"queued-pump request serial=%llu neutral=%d unit=%08x y=%.7g consumed=%llu",
        (unsigned long long)serial,request->restore,qpn.owner.unit,value[1],(unsigned long long)o->consumed);
    return 1;
}
static void qp_drive(float dt,int allow_move) {
    if(!qpn.state.owned)return;
    if(qp_lost()) {
        qp_probe_finish("owner-lost");
        qp_forget(&qpn.state);qpn.owner=(Owner){0};qpn.blocked=0;return;
    }
    QpModelView view;float local[3],parent[16],pose[16];uint32_t count;
    int valid=qp_sample(&qpn.owner,&view,local,parent,pose) && !memcmp(&view,&qpn.view,sizeof(view));
    int receipts_valid=!atomic_load_explicit(&qpn.foreign_seen,memory_order_acquire) && !qpn.observer.faulted;
    if(!receipts_valid && valid && !qp_known_position(&qpn.state,local)) {
        qp_cancel(&qpn.state);qpn.blocked=1;return;
    }
    int quiet=valid && !qpn.observer.depth && !qpn.setter_inflight && qp_observer_ready(&qpn.observer) &&
        receipts_valid && qpn.observer.consumed==qpn.observer.submitted && read_u32(view.world+0x170038,&count) && !count;
    QpRequest request;
    if(qp_update(&qpn.state,dt,valid,local,receipts_valid?qpn.observer.consumed:0,quiet,allow_move,&request) && !qp_submit(&request,local))
        qp_cancel(&qpn.state);
    if(qpn.state.faulted)qpn.blocked=1;
    if(!qpn.state.owned)qp_probe_finish("retired");
}
static void queued_pump_cancel(void) {
    if(!qp_on_thread())return;
    qp_cancel(&qpn.state);
    /* A nested cancellation may only mark intent; the normal consumer must
     * finish before we submit or acknowledge another command. */
    if(!qpn.observer.depth && !qpn.setter_inflight)qp_drive(0,0);
}
static void queued_pump_tick(const Context *c,int mounted_now,float dt) {
    if(!qpn.installed && !atomic_load_explicit(&qpn.ready,memory_order_acquire)) {
        qpn.init_timer-=dt;
        if(qpn.init_timer<=0){queued_pump_init();qpn.init_timer=.5f;}
    }
    if(!atomic_load_explicit(&qpn.ready,memory_order_acquire))return;
    unsigned thread=atomic_load_explicit(&fb_native.thread,memory_order_acquire);
    if(!thread || thread!=GetCurrentThreadId())return;
    unsigned previous=atomic_load_explicit(&qpn.thread,memory_order_acquire);
    if(previous && previous!=thread){atomic_store(&qpn.fault,1);return;}
    atomic_store_explicit(&qpn.thread,thread,memory_order_release);
    if(qpn.probe.active) {
        int compare=qpn.state.pending && !qpn.observer.faulted && !atomic_load(&qpn.foreign_seen) &&
            qpn.observer.consumed>=qpn.state.pending_serial;
        qp_probe_capture(QP_PROBE_FRAME,compare);
        if(isfinite(dt) && dt>0)qpn.probe_age+=dt;
        if(qpn.probe_age>=1)qp_probe_finish("sample-window-ended");
    }
    if(atomic_load_explicit(&qpn.fault,memory_order_acquire) && !qpn.fault_logged++)
        hf->log(self,"queued pump unavailable after an unsupported native thread or phase; restart required for movement");
    Owner mount={0};uintptr_t address;QpModelView view;float local[3],parent[16],pose[16];
    int valid=!stopped && c && mounted_now && stable(c) && mounted(c,&mount,&address)==1 &&
        model_current(&mount)!=EXO_MODEL_UNKNOWN && qp_sample(&mount,&view,local,parent,pose);
    if(qpn.state.owned) {
        int allow=valid && !memcmp(&mount,&qpn.owner,24) && !memcmp(&view,&qpn.view,sizeof(view)) &&
            !atomic_load_explicit(&qpn.fault,memory_order_acquire) && qp_observer_ready(&qpn.observer);
        qp_drive(dt,allow);
        if(qpn.state.owned)return;
    }
    if(!valid)return;
    if(memcmp(&mount,&qpn.candidate,24) || view.world!=qpn.view.world) {
        qpn.candidate=mount;qpn.view=view;qpn.blocked=0;qpn.route=qpn.accepted_route=0;
        qpn.route_selection=0;qpn.route_unit=0;
        if(!qp_observer_bind(&qpn.observer,view.world,thread)){qp_fault("observer binding failed");return;}
        atomic_store_explicit(&qpn.world,view.world,memory_order_release);
        atomic_store_explicit(&qpn.unit,mount.unit,memory_order_release);
    }
}
static int queued_pump_shot(const Context *c,const Owner *mount) {
    QpModelView view;float local[3],parent[16],pose[16],neutral[3];
    const char *stage="native-api";
    if(!qp_api())goto refused;
    stage="session-disabled";if(stopped || atomic_load_explicit(&qpn.fault,memory_order_acquire) || qpn.blocked)goto refused;
    stage="owner-context";if(!c || !stable(c) || !mount || memcmp(mount,&qpn.candidate,24))goto refused;
    stage="launch-route";if(qpn.route==qpn.accepted_route || qpn.route_unit!=mount->unit || qpn.route_selection!=c->block+0x8d0)goto refused;
    stage="consumer-warmup";if(!qp_observer_ready(&qpn.observer))goto refused;
    stage="model-pose";if(!qp_sample(mount,&view,local,parent,pose) || memcmp(&view,&qpn.view,sizeof(view)))goto refused;
    qpn.accepted_route=qpn.route;
    if(qpn.state.owned) {
        stage="owned-pose";if(memcmp(mount,&qpn.owner,24) || !qp_known_position(&qpn.state,local) || qpn.state.faulted)goto refused;
        qp_restart(&qpn.state);qp_probe_start();return 1;
    }
    /* Before the first write, the loaded hierarchy must reconstruct the
     * neutral world position. During queued movement the world cache may lag. */
    stage="initial-neutral-pose";
    if(!qp_world_position(parent,local,neutral) || fabsf(neutral[0]-pose[12])>.001f ||
       fabsf(neutral[1]-pose[13])>.001f || fabsf(neutral[2]-pose[14])>.001f || !qp_begin(&qpn.state,local))goto refused;
    qpn.owner=*mount;qp_probe_start();return 1;
refused:
    if(qpn.refusal_traces++<8)hf->log(self,"queued-pump refused stage=%s unit=%08x hook-state=%d warmed=%d route=%llu accepted-route=%llu",
        stage,mount?mount->unit:0,qpn.installed,qpn.observer.warmed,(unsigned long long)qpn.route,(unsigned long long)qpn.accepted_route);
    return 0;
}
/* cookie.4: what qp_table_target saw, for the "queued pump detail" line. stage: 0 not run, 1 own table check,
 * 2 anchor pins, 3+i anchor i, 9 passed. */
static struct { int stage; uintptr_t entry,last; uint32_t type,last_type; } qp_diag;
static int qp_table_target(uintptr_t *out,int32_t *launch_disp) {
    int32_t displacement;uint32_t count;uintptr_t table;
    if(hf->read_code(game_base+QP_LAUNCH_RELOCATION_BEGIN,&displacement,4) ||
       !read_u32(game_base+QP_STRATAGEM_COUNT_RVA,&count) || count<QP_STRATAGEM_VANILLA_LOADED_ROWS || count>QP_STRATAGEM_MAX_TYPES)return 0;
    table=(uintptr_t)((int64_t)(game_base+QP_LAUNCH_RELOCATION_END)+displacement);
    if(!range(table,QP_STRATAGEM_MAX_TYPES*8) || (table&7))return 0;
    if(table==game_base+QP_STRATAGEM_VANILLA_TABLE_RVA) {
        HfField field=HF_FIELD(StratagemSettings,type);HfLiveValue value={0};uintptr_t row;uint32_t type;
        if(count!=QP_STRATAGEM_VANILLA_LOADED_ROWS || !hf->stratagem_row || hf->stratagem_row(150) ||
           !hf->get_live || !hf->get_live(self,(HfRef)33,&field,&value) || value.now.type!=HF_TYPE_U32 || value.now.number!=33 ||
           !read_at(table+33*8,&row,8) || !read_u32(row,&type) || type!=33)return 0;
    } else {
        /* cookie.5: one identity check whichever way HellForge answers. The author's branch wanted the type-150 row
         * at table+0xc68 (the pre-nightly layout); HellForge 0.5.0-nightly sometimes answers stratagem_row for type
         * 150 with a row in a separate block (live: table+0x616525000) and sometimes gives 0 (it answers only for a
         * mod's own stratagems). Now: the type-150 and the last type's pointers must each lead to a row holding that
         * type number (StratagemSettings.type, row +0), and an answer from HellForge must be that same row. The
         * anchor check below (game instructions pointing at the table's slots) still has to pass. */
        uintptr_t row=0,entry=0,last=0;uint32_t type=0,last_type=0;int ok;
        if(count<=QP_STRATAGEM_VANILLA_TYPES)return 0;
        if(hf->stratagem_row)row=hf->stratagem_row(QP_STRATAGEM_FIRST_ADDED_TYPE);
        ok=read_at(table+QP_STRATAGEM_FIRST_ADDED_TYPE*8,&entry,8) && read_u32(entry,&type) && type==QP_STRATAGEM_FIRST_ADDED_TYPE &&
           read_at(table+(uintptr_t)(count-1)*8,&last,8) && read_u32(last,&last_type) && last_type==count-1 &&
           (!row || row==entry);
        qp_diag.entry=entry;qp_diag.type=type;qp_diag.last=last;qp_diag.last_type=last_type;
        if(!ok){qp_diag.stage=1;return 0;}
    }
    if(!fb_pins(game_base,qp_table_anchor_pins,COUNT(qp_table_anchor_pins))){qp_diag.stage=2;return 0;}
    for(unsigned i=0;i<COUNT(qp_table_anchors);i++) {
        const QpTableAnchor *a=&qp_table_anchors[i];int32_t relative;
        if(hf->read_code(game_base+a->rva+a->disp_at,&relative,4) ||
           (uintptr_t)((int64_t)(game_base+a->rva+a->size)+relative)!=table+(uintptr_t)a->slot*8){qp_diag.stage=3+(int)i;return 0;}
    }
    qp_diag.stage=9;*out=table;*launch_disp=displacement;return 1;
}
static int qp_launch_pins(int32_t live_disp) {
    const uint32_t vanilla=QP_LAUNCH_VANILLA_DISPLACEMENT;uint8_t live[4],canonical[4];
    memcpy(live,&live_disp,4);memcpy(canonical,&vanilla,4);
    for(unsigned i=0;i<COUNT(qp_game_pins);i++) {
        const FbNativePin *p=&qp_game_pins[i];uint8_t actual[128];
        if(p->size>sizeof(actual) || p->rva>game_size || p->size>game_size-p->rva ||
           hf->read_code(game_base+p->rva,actual,p->size))return 0;
        for(unsigned j=0;j<p->size;j++) {
            uint32_t rva=p->rva+j;
            if(rva>=QP_LAUNCH_RELOCATION_BEGIN && rva<QP_LAUNCH_RELOCATION_END) {
                unsigned k=rva-QP_LAUNCH_RELOCATION_BEGIN;
                if(actual[j]!=live[k])return 0;
                actual[j]=canonical[k];
            }
        }
        if(memcmp(actual,p->bytes,p->size))return 0;
    }
    return 1;
}
static void queued_pump_init(void) {
    if(qpn.installed)return;
    HfField field=HF_FIELD(StratagemSettings,type);HfLiveValue value={0};
    if(!hf->get_live || !hf->get_live(self,(HfRef)33,&field,&value) || value.now.type!=HF_TYPE_U32 || value.now.number!=33) {
        if(!qpn.waiting_logged++)hf->log(self,"queued pump waiting for SDK stratagem data");
        return;
    }
    size_t size=0;uintptr_t engine=hf->module_base("helldivers2.exe",&size),table;int32_t displacement;
    if(!fb_native.code_ready || !model_contracts_ready || !hf->hook || !engine || size<0x1fd24fu ||
       !qp_table_target(&table,&displacement) || !qp_launch_pins(displacement) ||
       !fb_pins(engine,qp_engine_pins,COUNT(qp_engine_pins))) {
        {   /* cookie.2: say which check it was (log only; nothing here changes the decision) */
            uint32_t count=0;int32_t d=0;uintptr_t tb=0,row=0,t2=0;int32_t d2=0;
            int target=qp_table_target(&t2,&d2),launch=target?qp_launch_pins(d2):-1;
            int enginepins=engine?fb_pins(engine,qp_engine_pins,COUNT(qp_engine_pins)):-1;
            (void)read_u32(game_base+QP_STRATAGEM_COUNT_RVA,&count);
            if(!hf->read_code(game_base+QP_LAUNCH_RELOCATION_BEGIN,&d,4))tb=(uintptr_t)((int64_t)(game_base+QP_LAUNCH_RELOCATION_END)+d);
            if(hf->stratagem_row)row=hf->stratagem_row(QP_STRATAGEM_FIRST_ADDED_TYPE);
            hf->log(self,"queued pump detail: code_ready=%d model_contracts=%d engine=%d size_ok=%d table_target=%d launch_pins=%d engine_pins=%d; "
                "stratagem types %u (most %u), table at game.dll+0x%llx (vanilla +0x%x), first added row at table+0x%llx (expected +0x%x); own check stage %d: type-150 row table%+lld type %u, last row table%+lld type %u",
                (int)fb_native.code_ready,(int)model_contracts_ready,engine?1:0,size>=0x1fd24fu,target,launch,enginepins,
                (unsigned)count,(unsigned)QP_STRATAGEM_MAX_TYPES,(unsigned long long)(tb-game_base),(unsigned)QP_STRATAGEM_VANILLA_TABLE_RVA,
                (unsigned long long)(row-tb),(unsigned)QP_STRATAGEM_FIRST_ADDED_ROW_OFFSET,
                qp_diag.stage,(long long)(qp_diag.entry-tb),(unsigned)qp_diag.type,(long long)(qp_diag.last-tb),(unsigned)qp_diag.last_type);
        }
        qpn.installed=-2;hf->log(self,"queued pump unavailable: exact native contract or SDK stratagem-table identity differs");return;
    }
    uintptr_t recheck;int32_t repeated;
    if(!qp_table_target(&recheck,&repeated) || recheck!=table || repeated!=displacement)return;
    qpn.local_address=engine+0x1fc450;qpn.setter_address=engine+0x1fc720;qpn.pose_address=engine+0x1fd220;
    /* Partial registration is transparent: ready is published only after all
     * three hooks succeed, and each inactive wrapper always calls its original. */
    qpn.installed=-1;
    if(hf->hook(self,game_base+QP_LAUNCH_RVA,(void*)queued_launch_hook,(void**)&qp_original_launch) ||
       hf->hook(self,engine+0x1fd220,(void*)queued_pose_hook,(void**)&qp_original_pose) ||
       hf->hook(self,engine+0x12ea20,(void*)queued_consume_hook,(void**)&qp_original_consume)) {
        hf->log(self,"queued pump unavailable: hook registration refused; installed hooks remain pass-through");return;
    }
    qpn.installed=1;atomic_store_explicit(&qpn.ready,1,memory_order_release);
    qp_render_probe_init();
    qp_receipt_probe_init();
    hf->log(self,"queued C pump hooks ready; movement waits for the actual World/thread consumer and launch route (presentation untested)");
}
#endif
