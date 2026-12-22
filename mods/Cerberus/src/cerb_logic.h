/* PLAS-3 Cerberus: the heat count and the lock, pure (no game calls), so it runs in a test as it runs in the game.
 *
 * The gun draws its rounds from the pack. The count is fed by the pack's own live count going down while the gun is in
 * the hands; at the cap the gun is LOCKED: the pack's rounds are taken out ("parked", the gun finds no ammunition) and
 * given back when the count has cooled to zero. The caller reads and writes the pack; before every step it gives the
 * parked rounds back to a pack that is no longer the worn one (CerbLeft), so parked rounds always belong to the worn pack. */
#pragma once
#include <stdint.h>
#include <string.h>

#define CERB_UNKNOWN 0xFFFFFFFFu
#define CERB_MAX_STEP_SHOTS 40u    /* a fall of the count larger than this in one step is not gunfire (0.5 s at 600 rpm is 5) */

typedef struct CerbHeat
{
    float heat;           /* 0 .. cap */
    float sinceShot;      /* seconds since the last shot */
    int locked;
    uint32_t prev;        /* the pack's count at the last step (CERB_UNKNOWN: none) */
    uint32_t prevPack;
    uint32_t parked;      /* rounds taken out of parkedPack */
    uint32_t parkedPack;  /* 0: none */
    uint32_t shots, locks;
} CerbHeat;

typedef struct CerbRules { float cap, lockSeconds, coolPause, coolSeconds; uint32_t packMax; } CerbRules;

typedef struct CerbStep
{
    int write;            /* 1: write `value` as the worn pack's count */
    uint32_t value;
    uint32_t fired;       /* shots counted in this step */
    int locked, freed;    /* the lock began / ended in this step */
} CerbStep;

/* The worn pack is no longer `parkedPack` (taken off, dropped, another one put on, the mission over): returns the rounds
 * to give back to that pack (the caller adds them to its count if it still exists) and forgets them. */
static inline uint32_t CerbLeft(CerbHeat* h, uint32_t* pack)
{
    uint32_t n = h->parked;
    *pack = h->parkedPack;
    h->parked = 0; h->parkedPack = 0;
    return n;
}

/* One step of dt seconds. pack: the worn Cerberus pack (0: none); have: its live count (ignored without a pack);
 * holding: the gun is in the local player's hands. */
static inline void CerbTick(CerbHeat* h, const CerbRules* r, float dt, uint32_t pack, uint32_t have, int holding, CerbStep* out)
{
    memset(out, 0, sizeof *out);
    if (!(dt > 0.0f)) dt = 0.0f;
    if (dt > 0.5f) dt = 0.5f;
    if (!h->locked)
    {
        uint32_t fired = 0;
        if (pack != 0 && holding && h->prevPack == pack && h->prev != CERB_UNKNOWN && have < h->prev && h->prev - have <= CERB_MAX_STEP_SHOTS) fired = h->prev - have;
        if (fired != 0) { h->heat += (float)fired; h->sinceShot = 0.0f; h->shots += fired; out->fired = fired; }
        else
        {
            h->sinceShot += dt;
            if (h->sinceShot > r->coolPause && r->coolSeconds > 0.0f) h->heat -= r->cap / r->coolSeconds * dt;
        }
        if (h->heat < 0.0f) h->heat = 0.0f;
        if (h->heat >= r->cap) { h->heat = r->cap; h->locked = 1; h->locks++; out->locked = 1; }
    }
    else
    {
        h->heat -= (r->lockSeconds > 0.0f ? r->cap / r->lockSeconds : r->cap * 1000.0f) * dt;
        if (h->heat <= 0.0f) { h->heat = 0.0f; h->locked = 0; h->sinceShot = r->coolPause + 1.0f; out->freed = 1; }
    }
    if (h->locked)
    {
        if (pack != 0)
        {
            if (h->parkedPack != pack) { h->parked = 0; h->parkedPack = pack; }     /* the caller gave an old pack its rounds back already */
            if (have != 0)                                                        /* the lock's first step, or a supply box during it */
            {
                h->parked += have;
                if (h->parked > r->packMax) h->parked = r->packMax;
                out->write = 1; out->value = 0; have = 0;
            }
        }
    }
    else if (h->parkedPack != 0 && pack == h->parkedPack)
    {
        uint32_t back = have + h->parked;
        if (back > r->packMax) back = r->packMax;
        out->write = 1; out->value = back; have = back;
        h->parked = 0; h->parkedPack = 0;
    }
    h->prev = pack != 0 ? have : CERB_UNKNOWN;
    h->prevPack = pack;
}
