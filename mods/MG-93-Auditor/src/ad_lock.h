/* MG-93 Auditor: the one lock (DESIGN.md "Lock, so that it never feels sluggish in a crowd"). Pure, tested offline
 * (port\smart-lmg-model\game\test_lock.c). Built on the Hydra's HyLockStepMax with one lock:
 *   - its target is not among the living read this scan: dropped at once (the next one is taken in the same step);
 *   - the enemy in the lock area nearest the centre is taken, locked after `lockS` seconds;
 *   - a held lock is kept while its target is in the wider keep zone, `grace` seconds after it leaves it;
 *   - another enemy takes over (still locked, no gap) once it is in the lock area and `margin` units nearer the centre (or the held one is
 *     no longer in the lock area at all), so two neighbours do not make it flicker. */
#pragma once
#include "ad_logic.h"

/* Returns 1 while the one lock is locked. */
static inline int AdLockStep(HyLockState* s, const HySeen* seen, int count, float dt, float lockS, float grace, float margin)
{
    if (s->n < 0 || s->n > HY_LOCKS) s->n = 0;
    if (s->n > 1) s->n = 1;
    if (count < 0) count = 0;
    if (s->n == 1)
    {
        int at = -1;
        for (int k = 0; k < count; k++) if (seen[k].entity == s->l[0].entity) { at = k; break; }
        if (at < 0) s->n = 0;                      /* dead, or not read: gone now, not after a grace */
    }
    HyLockStepMax(s, 1, seen, count, dt, lockS, lockS, grace, 1);
    if (s->n == 1)
    {
        int cur = -1, best = -1;
        for (int k = 0; k < count; k++)
        {
            if (seen[k].entity == s->l[0].entity) cur = k;
            if (seen[k].in && seen[k].entity != 0 && (best < 0 || seen[k].off < seen[best].off)) best = k;
        }
        if (best >= 0 && cur >= 0 && best != cur && (!seen[cur].in || seen[best].off + margin < seen[cur].off))
        {
            HyLock* l = &s->l[0];
            l->locked = l->locked || lockS <= 0.0f;      /* a held lock moves at once: no gap where rounds fly straight */
            l->entity = seen[best].entity; l->unit = seen[best].unit; l->t = 0; l->gone = 0; l->big = seen[best].big;
        }
    }
    return s->n == 1 && s->l[0].locked;
}
