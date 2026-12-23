#ifndef EXO_PUMP_OBSERVER_H
#define EXO_PUMP_OBSERVER_H

#include <limits.h>
#include <stdint.h>

/* Pure state, serialized by the adapter on its recorded SDK game thread.
 * The adapter must handle actual off-thread notifications atomically before
 * touching this state. These functions never call or replace the consumer.
 */
typedef struct QpObserver {
    uintptr_t world;
    unsigned thread;
    unsigned depth;
    int warmed;
    int faulted;
    uint64_t submitted;
    uint64_t consumed;
    uint64_t lineage;
} QpObserver;

typedef struct QpConsumeTicket {
    uintptr_t world;
    uint64_t lineage;
    uint64_t submitted;
    int tracked;
} QpConsumeTicket;

static inline int qp_observer_bind(QpObserver *observer, uintptr_t world,
                                    unsigned thread)
{
    uint64_t lineage;
    if (!observer) return 0;
    if (!world || !thread || observer->depth) {
        observer->faulted = 1;
        return 0;
    }
    if (observer->world == world && observer->thread == thread) return 1;
    if (observer->lineage == UINT64_MAX) {
        observer->faulted = 1;
        return 0;
    }
    lineage = observer->lineage + 1;
    observer->world = world;
    observer->thread = thread;
    observer->depth = 0;
    observer->warmed = 0;
    observer->faulted = 0;
    observer->submitted = 0;
    observer->consumed = 0;
    observer->lineage = lineage;
    return 1;
}

/* Capture the submission boundary before the original consumer runs.
 * Unrelated Worlds are transparent, including nested unrelated calls.
 */
static inline QpConsumeTicket qp_observer_enter(QpObserver *observer,
                                                uintptr_t world, unsigned thread)
{
    QpConsumeTicket ticket = {0};
    if (!observer || !observer->world || observer->world != world) return ticket;
    if (!thread || observer->thread != thread || observer->depth == UINT_MAX) {
        observer->faulted = 1;
        return ticket;
    }
    if (observer->depth) observer->faulted = 1;
    ++observer->depth;
    ticket.world = world;
    ticket.lineage = observer->lineage;
    ticket.submitted = observer->submitted;
    ticket.tracked = 1;
    return ticket;
}

/* Call only after the matching original consumer returns. Its batch count
 * and the live queue count are deliberately absent from this receipt API.
 */
static inline void qp_observer_leave(QpObserver *observer, QpConsumeTicket ticket,
                                     unsigned thread)
{
    if (!observer || !ticket.tracked) return;
    if (ticket.world != observer->world || ticket.lineage != observer->lineage)
        return;
    if (!thread || observer->thread != thread || !observer->depth) {
        observer->faulted = 1;
        return;
    }
    --observer->depth;
    if (ticket.submitted > observer->submitted) observer->faulted = 1;
    if (observer->faulted || observer->depth) return;
    if (ticket.submitted > observer->consumed)
        observer->consumed = ticket.submitted;
    observer->warmed = 1;
}

/* The adapter publishes only after a standard setter has returned. Faulted
 * observers may still record a neutral cleanup request, but cannot receipt it.
 */
static inline int qp_observer_publish(QpObserver *observer, uint64_t serial,
                                       uintptr_t world, unsigned thread)
{
    if (!observer) return 0;
    if (!world || !thread || observer->world != world ||
        observer->thread != thread || observer->depth ||
        observer->submitted == UINT64_MAX ||
        serial != observer->submitted + 1) {
        observer->faulted = 1;
        return 0;
    }
    observer->submitted = serial;
    return 1;
}

static inline int qp_observer_ready(const QpObserver *observer)
{
    return observer && observer->world && observer->thread &&
           observer->warmed && !observer->faulted && !observer->depth;
}

#endif
