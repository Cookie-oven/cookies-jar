/* Original Shared Dispatcher API. MIT. Copyright (c) 2026 enochlophobianumerophobia. */
#ifndef HF_DISPATCHER_H
#define HF_DISPATCHER_H
#include "hellforge_mod.h"
#define HFD_MAGIC UINT32_C(0x48464431)
#define HFD_MAJOR 1u
#define HFD_MINOR 0u
#define HFD_CAPACITY 64u
#define HFD_FEATURE_SERIAL UINT32_C(1)
#define HFD_FEATURE_DRAIN UINT32_C(2)
#define HFD_FEATURES (HFD_FEATURE_SERIAL | HFD_FEATURE_DRAIN)
#define HFD_OK 0
#define HFD_UNSUPPORTED 1
#define HFD_INVALID 2
#define HFD_REFUSED 3
#define HFD_PENDING 4
#define HFD_DRAINED 5
#define HFD_STALE 6
#define HFD_UNCERTAIN 7
#define HFD_BUSY 8 /* Bounded atomic attempt lost a race. Cancellation NOT confirmed;
                    * retain context, retry explicitly; never free/fallback on BUSY. */
#define HFD_UNINITIALIZED 0u
#define HFD_REGISTERING 1u
#define HFD_REGISTERED 2u
#define HFD_RUNNING 3u
#define HFD_PROVIDER_REFUSED 4u

typedef struct HfdToken {
    uint64_t session;
    uint64_t generation;
    uint32_t slot;
    uint32_t reserved;
} HfdToken;
/* Caller-owned context stays valid through PENDING or BUSY cancellation. Callback code is pinned by enroll.
 * Enrollment copies this structure, is inactive, and retains nothing on non-OK return. */
typedef struct HfdClient {
    uint32_t size;
    uint32_t reserved;
    HfMod* mod;
    HfTickCallback callback;
    void* user;
} HfdClient;
typedef struct HfdStatus {
    uint32_t size;
    uint32_t state;
    uint32_t active;
    uint32_t capacity;
    uint64_t first_tick; /* 0 or 1: observed HF callback, not a time value. */
    uint64_t reentrant_ticks;
} HfdStatus;
typedef struct HfdApi {
    uint32_t size;
    uint32_t magic;
    uint32_t major;
    uint32_t minor;
    uint32_t pointer_bits;
    uint32_t features;
    uint64_t session;
    int (*enroll)(const HfdClient*, HfdToken*);
    int (*activate)(HfdToken);
    int (*cancel)(HfdToken); /* One bounded atomic transition. BUSY is NOT a drain acknowledgment.
                             * PENDING means cancellation installed with invocation still in flight.
                             * STALE after reuse also proves no old invocation remains, but must
                             * never authorize operations on the replacement enrollment. */
    int (*status)(HfdStatus*);
} HfdApi;
typedef int (*HfdQuery)(uint32_t major, uint32_t minor, uint32_t out_size, HfdApi* out);
/* Query success means ABI availability, not registration or business readiness. Unsupported/invalid
 * queries do not enroll or write output. API, provider and all callable code remain resident until exit.
 * Tokens are process-local identities, not security boundaries. No client may reset/reinitialize provider.
 * Tick/activate/cancel/status contain no waiting lock or retry spin. Query/init/enroll are control-plane
 * operations with OS initialization/residency costs, not frame callback work. Status is sampled telemetry. */
HF_MOD_EXPORT int hfd_query(uint32_t major, uint32_t minor, uint32_t out_size, HfdApi* out);
#endif
