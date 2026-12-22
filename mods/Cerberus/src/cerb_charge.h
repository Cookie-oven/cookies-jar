/* PLAS-3 Cerberus 0.5.0: Fusion's count, pure (no game calls): how many Fusion bolts have hit each enemy, each within the window
 * of the last. A fixed table: a new enemy takes an empty place, else the one longest without a hit. */
#pragma once
#include <stdint.h>
#include <string.h>

#define CHARGE_SLOTS 16
typedef struct ChargeSlot { uint32_t enemy; uint64_t what; int hits; float idle; } ChargeSlot;      /* enemy 0: empty; what: its resource (an id can come back as something else) */
typedef struct Charge { ChargeSlot s[CHARGE_SLOTS]; } Charge;

static inline void ChargeTick(Charge* c, float dt, float window)
{
    if (!(dt > 0.0f)) return;
    for (int i = 0; i < CHARGE_SLOTS; i++)
        if (c->s[i].enemy != 0 && (c->s[i].idle += dt) > window) memset(&c->s[i], 0, sizeof c->s[i]);
}

/* One hit. 1: this was the `need`th (the count starts again). */
static inline int ChargeHit(Charge* c, uint32_t enemy, uint64_t what, int need)
{
    int at = -1;
    if (enemy == 0 || enemy == 0xFFFFFFFFu) return 0;
    for (int i = 0; i < CHARGE_SLOTS && at < 0; i++) if (c->s[i].enemy == enemy) at = i;
    if (at < 0)
    {
        at = 0;
        for (int i = 0; i < CHARGE_SLOTS; i++)
        {
            if (c->s[i].enemy == 0) { at = i; break; }
            if (c->s[i].idle > c->s[at].idle) at = i;
        }
        memset(&c->s[at], 0, sizeof c->s[at]);
    }
    ChargeSlot* s = &c->s[at];
    if (s->what != what) s->hits = 0;
    s->enemy = enemy; s->what = what; s->idle = 0.0f;
    if (++s->hits < need) return 0;
    memset(s, 0, sizeof *s);
    return 1;
}
