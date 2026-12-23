/* Original Shared Dispatcher. MIT. Copyright (c) 2026 enochlophobianumerophobia. */
#include <windows.h>
#include "hf_dispatcher.h"

/* This guard serializes enrollment reservations only. Frame operations NEVER acquire it.
 * Even enrollment uses TryAcquire: a paused administrator cannot make another caller wait. */
static SRWLOCK lock = SRWLOCK_INIT;
static INIT_ONCE once = INIT_ONCE_STATIC_INIT;
static uint64_t session;
static volatile LONG provider_state;
static volatile LONG64 first_tick, reentrant_ticks;
static volatile LONG dispatching;
typedef struct Slot { volatile LONG64 control; HfdClient client; } Slot;
static Slot slots[HFD_CAPACITY];
static uint32_t next_start; /* Sole admitted tick writer. */
enum { SLOT_FREE, SLOT_RESERVED, SLOT_INACTIVE, SLOT_ACTIVE, SLOT_RUNNING, SLOT_CANCEL };
#define MAX_GENERATION (UINT64_C(0x7fffffffffffffff) >> 8)
_Static_assert(sizeof(void*) == 8 && _Alignof(Slot) >= 8, "Windows x64 aligned atomic slots required");
static LONG64 load64(volatile LONG64* at) { return InterlockedCompareExchange64(at,0,0); }
static LONG load32(volatile LONG* at) { return InterlockedCompareExchange(at,0,0); }
static uint64_t generation(LONG64 value) { return (uint64_t)value >> 8; }
static unsigned phase(LONG64 value) { return (unsigned)((uint64_t)value & 255u); }
static LONG64 state_word(uint64_t gen,unsigned state) { return (LONG64)((gen << 8) | state); }
static BOOL CALLBACK initialize_session(PINIT_ONCE init,PVOID parameter,PVOID* context) {
    (void)init;(void)parameter;(void)context;
    FILETIME created,exited,kernel,user;
    if(!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user)) return FALSE;
    session=((uint64_t)created.dwHighDateTime<<32)|created.dwLowDateTime;
    session^=(uint64_t)(uintptr_t)&session; session^=(uint64_t)GetCurrentProcessId()<<32;
    if(!session)session=1; return TRUE;
}
static int enroll(const HfdClient* client,HfdToken* token) {
    if(!client||!token||client->size<sizeof *client||client->reserved||!client->mod||!client->callback)
        return HFD_INVALID;
    HfdClient copy=*client;
    LONG state=load32(&provider_state);
    if(state==HFD_PROVIDER_REFUSED)return HFD_REFUSED;
    if(state!=HFD_REGISTERED&&state!=HFD_RUNNING)return HFD_PENDING;
    if(!TryAcquireSRWLockExclusive(&lock))return HFD_PENDING; /* No retained reservation. */
    uint32_t index=HFD_CAPACITY; uint64_t gen=0;
    for(uint32_t i=0;i<HFD_CAPACITY;++i) {
        LONG64 old=load64(&slots[i].control);
        if(phase(old)!=SLOT_FREE||generation(old)==MAX_GENERATION)continue;
        uint64_t candidate=generation(old)+1;
        if(InterlockedCompareExchange64(&slots[i].control,state_word(candidate,SLOT_RESERVED),old)==old){
            index=i;gen=candidate;break;
        }
    }
    ReleaseSRWLockExclusive(&lock);
    if(index==HFD_CAPACITY)return HFD_REFUSED; /* No PIN side effect on capacity refusal. */
    HMODULE module;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                           (LPCWSTR)(uintptr_t)copy.callback,&module)){
        InterlockedExchange64(&slots[index].control,state_word(gen,SLOT_FREE));
        return HFD_REFUSED;
    }
    slots[index].client=copy; /* Immutable until a future FREE->RESERVED generation. */
    InterlockedExchange64(&slots[index].control,state_word(gen,SLOT_INACTIVE));
    HfdToken value={session,gen,index,0};*token=value;return HFD_OK;
}
static Slot* token_slot(HfdToken token) {
    if(token.session!=session||token.reserved||token.slot>=HFD_CAPACITY||!token.generation||
       token.generation>MAX_GENERATION)return NULL;
    return &slots[token.slot];
}
static int activate(HfdToken token) {
    Slot*s=token_slot(token);if(!s)return HFD_STALE;
    LONG64 old=load64(&s->control);
    if(generation(old)!=token.generation)return HFD_STALE;
    unsigned state=phase(old);
    if(state==SLOT_ACTIVE||state==SLOT_RUNNING)return HFD_OK;
    if(state!=SLOT_INACTIVE)return HFD_STALE;
    LONG64 seen=InterlockedCompareExchange64(&s->control,state_word(token.generation,SLOT_ACTIVE),old);
    if(seen==old)return HFD_OK;
    if(generation(seen)!=token.generation)return HFD_STALE;
    return phase(seen)==SLOT_ACTIVE||phase(seen)==SLOT_RUNNING?HFD_OK:HFD_BUSY;
}
static int cancel(HfdToken token) {
    Slot*s=token_slot(token);if(!s)return HFD_STALE;
    LONG64 old=load64(&s->control);
    if(generation(old)!=token.generation)return HFD_STALE;
    unsigned state=phase(old);
    if(state==SLOT_FREE)return HFD_DRAINED;
    if(state==SLOT_CANCEL)return HFD_PENDING;
    if(state!=SLOT_INACTIVE&&state!=SLOT_ACTIVE&&state!=SLOT_RUNNING)return HFD_BUSY;
    unsigned target=state==SLOT_RUNNING?SLOT_CANCEL:SLOT_FREE;
    LONG64 seen=InterlockedCompareExchange64(&s->control,state_word(token.generation,target),old);
    if(seen==old)return target==SLOT_CANCEL?HFD_PENDING:HFD_DRAINED;
    if(generation(seen)!=token.generation)return HFD_STALE;
    if(phase(seen)==SLOT_FREE)return HFD_DRAINED;
    if(phase(seen)==SLOT_CANCEL)return HFD_PENDING;
    return HFD_BUSY; /* No cancellation linearized; retain context and retry explicitly. */
}
static int status(HfdStatus* out) {
    if(!out||out->size<sizeof *out)return HFD_INVALID;
    uint32_t active=0;
    for(uint32_t i=0;i<HFD_CAPACITY;++i){unsigned state=phase(load64(&slots[i].control));active+=state==SLOT_ACTIVE||state==SLOT_RUNNING;}
    HfdStatus value={sizeof value,(uint32_t)load32(&provider_state),active,HFD_CAPACITY,
                     (uint64_t)load64(&first_tick),(uint64_t)load64(&reentrant_ticks)};
    *out=value;return HFD_OK; /* Individually atomic telemetry, not a global point-in-time snapshot. */
}
static void tick(HfMod* mod,float dt,void* user) {
    (void)mod;(void)user;
    if(InterlockedCompareExchange(&dispatching,1,0)){
        InterlockedIncrement64(&reentrant_ticks);return;
    }
    InterlockedExchange(&provider_state,HFD_RUNNING);InterlockedExchange64(&first_tick,1);
    HfdToken snapshot[HFD_CAPACITY];uint32_t count=0,start=next_start;
    next_start=(next_start+1)%HFD_CAPACITY;
    for(uint32_t n=0;n<HFD_CAPACITY;++n){
        uint32_t i=(start+n)%HFD_CAPACITY;LONG64 old=load64(&slots[i].control);
        if(phase(old)==SLOT_ACTIVE){HfdToken token={session,generation(old),i,0};snapshot[count++]=token;}
    }
    for(uint32_t i=0;i<count;++i){
        HfdToken token=snapshot[i];Slot*s=&slots[token.slot];
        LONG64 active=state_word(token.generation,SLOT_ACTIVE),running=state_word(token.generation,SLOT_RUNNING);
        if(InterlockedCompareExchange64(&s->control,running,active)!=active)continue;
        /* Selection CAS can lose only to cancellation/reuse, not an administrative busy guard.
         * Descriptor cannot change until this invocation completes and publishes FREE. */
        HfdClient client=s->client;client.callback(client.mod,dt,client.user);
        LONG64 seen=InterlockedCompareExchange64(&s->control,active,running);
        if(seen==state_word(token.generation,SLOT_CANCEL))
            InterlockedExchange64(&s->control,state_word(token.generation,SLOT_FREE));
    }
    InterlockedExchange(&dispatching,0);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf,HfMod* mod) {
    if(!hf||!mod||hf->version<15||hf->size<offsetof(HfApi,on_game_thread)+sizeof hf->on_game_thread||!hf->on_game_thread)return 1;
    if(!InitOnceExecuteOnce(&once,initialize_session,NULL,NULL))return 1;
    LONG previous=InterlockedCompareExchange(&provider_state,HFD_REGISTERING,HFD_UNINITIALIZED);
    if(previous!=HFD_UNINITIALIZED)return previous==HFD_PROVIDER_REFUSED;
    HMODULE module;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                           (LPCWSTR)(uintptr_t)tick,&module)){
        InterlockedExchange(&provider_state,HFD_PROVIDER_REFUSED);return 1;
    }
    int accepted=hf->on_game_thread(mod,tick,NULL);
    if(accepted==1)InterlockedCompareExchange(&provider_state,HFD_REGISTERED,HFD_REGISTERING);
    else if(accepted==0)InterlockedCompareExchange(&provider_state,HFD_PROVIDER_REFUSED,HFD_REGISTERING);
    return load32(&provider_state)==HFD_PROVIDER_REFUSED;
}
int hfd_query(uint32_t major,uint32_t minor,uint32_t out_size,HfdApi* out) {
    if(!out||out_size<sizeof(HfdApi))return HFD_INVALID;
    if(major!=HFD_MAJOR||minor>HFD_MINOR)return HFD_UNSUPPORTED;
    if(!InitOnceExecuteOnce(&once,initialize_session,NULL,NULL))return HFD_UNCERTAIN;
    HfdApi api={sizeof(HfdApi),HFD_MAGIC,HFD_MAJOR,HFD_MINOR,64,HFD_FEATURES,session,enroll,activate,cancel,status};
    *out=api;return HFD_OK;
}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID reserved){(void)instance;(void)reason;(void)reserved;return TRUE;}
