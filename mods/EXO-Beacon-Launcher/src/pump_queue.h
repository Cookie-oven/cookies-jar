/* Queued pump controller. Original code under the project's MIT licence. */
#ifndef EXO_PUMP_QUEUE_H
#define EXO_PUMP_QUEUE_H
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef struct {
    float base[3];
    int owned, active, faulted;
    float age, from, offset;
    /* last is a consumed own pose; prior_value preserves the one nonzero
     * request superseded by a trailing neutral. Neither is a new base. */
    float last[3], pending_value[3], prior_value[3];
    uint64_t pending_serial;
    int pending, pending_restore, prior_valid, dirty;
} QpState;
typedef struct { float value[3]; int restore; } QpRequest;

static inline int qp_finite(const float value[3]) {
    return value && isfinite(value[0]) && isfinite(value[1]) && isfinite(value[2]);
}
static inline int qp_begin(QpState *s, const float base[3]) {
    if (s->owned || !qp_finite(base)) return 0;
    float copy[3];
    memcpy(copy, base, sizeof(copy));
    memset(s, 0, sizeof(*s));
    memcpy(s->base, copy, sizeof(copy));
    memcpy(s->last, copy, sizeof(copy));
    s->owned = s->active = 1;
    return 1;
}
static inline void qp_restart(QpState *s) {
    if (!s->owned || s->faulted) return;
    s->from = s->offset;
    s->age = 0;
    s->active = 1;
}
static inline void qp_cancel(QpState *s) { s->active = 0; }
static inline void qp_forget(QpState *s) { memset(s, 0, sizeof(*s)); }
static inline int qp_equal(const float a[3], const float b[3]) {
    return fabsf(a[0] - b[0]) < .00001f && fabsf(a[1] - b[1]) < .00001f &&
           fabsf(a[2] - b[2]) < .00001f;
}
/* Same 0.4-second travel as the feedback controller, including retrigger blend. */
static inline float qp_curve(float age, float from) {
    if (age >= .4f) return 0;
    if (age < .12f) {
        float x = age / .12f;
        x = x * x * (3 - 2 * x);
        return from + (-.12f - from) * x;
    }
    if (age < .16f) return -.12f;
    float x = (age - .16f) / .24f;
    x = x * x * (3 - 2 * x);
    return -.12f * (1 - x);
}
static inline void qp_retire(QpState *s) {
    int faulted = s->faulted;
    qp_forget(s);
    s->faulted = faulted;
}
static inline int qp_restore_request(const QpState *s, QpRequest *out) {
    memcpy(out->value, s->base, sizeof(out->value));
    out->restore = 1;
    return 1;
}
/* The adapter may observe these facts together immediately after the normal
 * consumer returns, before other producers refill the queue. No motion or
 * time advancement occurs here; all existing neutral-completion facts remain
 * required. The next callback need not rediscover a past quiet boundary.
 * Keep ownership here: the world cache may still contain the old pump pose,
 * so the adapter's neutral launch substitution must remain available. */
static inline int qp_settle_restore(QpState *s, int position_valid,
                                    const float current[3], uint64_t consumed,
                                    int quiet) {
    if (!s || !s->owned || !s->pending || !s->pending_restore ||
        !position_valid || !qp_finite(current) || consumed < s->pending_serial ||
        !quiet || !qp_equal(current, s->base)) return 0;
    s->pending = s->pending_restore = s->prior_valid = s->dirty = 0;
    s->pending_serial = 0;
    memcpy(s->last, current, sizeof(s->last));
    s->offset = 0;
    return 1;
}
static inline int qp_known_position(const QpState *s, const float current[3]) {
    if (!s->owned || !qp_finite(current)) return 0;
    return qp_equal(current, s->base) || qp_equal(current, s->last) ||
           (s->pending && qp_equal(current, s->pending_value)) ||
           (s->prior_valid && qp_equal(current, s->prior_value));
}
/* Adapter calls are serialized for one unchanged full owner and World.
 * consumed_through covers only setters completed before a normal consumer
 * entry, acknowledged after that consumer returns. quiet additionally means
 * that normal consumption completed and the queue is quiet; count zero alone
 * is insufficient. Invalid reads/timing stop movement and retain cleanup.
 * A returned request changes no submitted ledger fields until qp_submitted.
 */
static inline int qp_update(QpState *s, float dt, int position_valid,
                            const float current[3], uint64_t consumed_through,
                            int quiet, int allow_move, QpRequest *out) {
    if (!s->owned) return 0;
    if (!isfinite(dt) || dt < 0 || !position_valid || !qp_finite(current)) {
        qp_cancel(s);
        s->faulted = 1;
        return 0;
    }
    if (!qp_known_position(s, current)) {
        qp_cancel(s);
        s->faulted = 1;
        /* A future own write may still land. Wait for its receipt before
         * releasing ownership to the unrelated pose, without writing over it. */
        if (!s->pending || consumed_through >= s->pending_serial) qp_retire(s);
        return 0;
    }
    if (!allow_move) qp_cancel(s);
    if (s->active) {
        if (dt >= .4f - s->age) s->age = .4f;
        else s->age += dt;
        if (s->age >= .4f) qp_cancel(s);
    }
    if (!s->pending) s->offset = current[1] - s->base[1];
    if (s->pending) {
        if (s->pending_restore) {
            if (!qp_settle_restore(s, 1, current, consumed_through, quiet)) return 0;
            if (!s->active) { qp_retire(s); return 0; }
        } else if (consumed_through < s->pending_serial) {
            return s->active ? 0 : qp_restore_request(s, out);
        } else {
            s->pending = s->prior_valid = 0;
            s->pending_serial = 0;
            memcpy(s->last, current, sizeof(s->last));
            s->offset = current[1] - s->base[1];
        }
    }
    if (!s->active) {
        if (s->dirty) return qp_restore_request(s, out);
        if (quiet && qp_equal(current, s->base)) qp_retire(s);
        return 0;
    }
    memcpy(out->value, s->base, sizeof(out->value));
    out->value[1] += qp_curve(s->age, s->from);
    out->restore = 0;
    return !qp_equal(out->value, current);
}
/* Commit only at the adapter's actual void-setter boundary: after all refusal
 * guards, immediately before the setter with no intervening failure branch,
 * or immediately after it. Publish this serial to the consumer observer only
 * after the setter returns. serial is nonzero and monotonic in this World.
 * request must be the just-prepared request; the adapter never commits twice.
 */
static inline void qp_submitted(QpState *s, const QpRequest *request, uint64_t serial) {
    if (s->pending) {
        memcpy(s->prior_value, s->pending_value, sizeof(s->prior_value));
        s->prior_valid = 1;
    }
    memcpy(s->pending_value, request->value, sizeof(s->pending_value));
    s->pending = 1;
    s->pending_restore = request->restore;
    s->pending_serial = serial;
    s->offset = request->value[1] - s->base[1];
    if (!request->restore) s->dirty = 1;
}
#endif
