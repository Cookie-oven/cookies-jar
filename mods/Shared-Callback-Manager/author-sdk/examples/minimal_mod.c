/* Complete candidate authoring example. Original MIT; retain the header notice. */
#define HF_DISPATCHER_CLIENT_IMPLEMENTATION
#include "hf_dispatcher_client.h"

typedef struct ExampleContext {
    int initialized;
} ExampleContext;

/* Startup storage and callback code stay resident for the entire session. */
static HfdStartup startup;
static ExampleContext business;

#ifdef __cplusplus
extern "C" {
#endif
static void on_frame(HfMod* mod,float dt,void* user) {
    ExampleContext* context=(ExampleContext*)user;
    (void)mod;(void)dt;(void)context;
    /* Run the mod's initialized, short frame work here. No discovery or logging loop. */
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api,HfMod* mod) {
    /* Complete business setup first. Do not install other concurrent callbacks
     * or hooks before begin, and do not also register this work as an HF tick. */
    business.initialized=1;
    HfdClient client;
    client.size=sizeof client;
    client.reserved=0;
    client.mod=mod;
    client.callback=on_frame;
    client.user=&business;
    HfdRecoveryLimits limits;
    limits.shared_attempts=8;
    limits.raw_attempts=0;
    limits.activation_attempts=8;
    limits.shared_window_ms=2000;
    limits.total_window_ms=3000;
    int result=hfd_startup_begin(&startup,api,&client,&limits,250);
    if(result==HFD_OK) {
        int readiness=hfd_startup_ready(&startup);
        /* PENDING is a successful readiness latch while GAME_LOADED or the
         * shared provider is still awaited. Preserve that automatic recovery. */
        if(readiness==HFD_OK||readiness==HFD_PENDING)return 0;
    }
    /* Remain loaded but inactive on failure. This is not a working-feature claim.
     * PENDING/BUSY/uncertain cancellation retains business context. Even DRAINED
     * releases business context only; this example keeps both objects static. */
    (void)hfd_startup_cancel(&startup);
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID reserved) {
    (void)instance;(void)reason;(void)reserved;return TRUE;
}
#ifdef __cplusplus
}
#endif
