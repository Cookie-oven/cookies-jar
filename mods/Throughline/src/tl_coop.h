/* PLAS-60 Throughline 0.1.37: co-op, the rules without the game (tested offline: port\plasma-lance-model\tests\coop_test.c).
 *
 *   Seat 0 is you; seats 1..3 are the teammates. Only the shooter's machine decides that a shot left and tells the others.
 *   The rounds that hurt (the 4 m hit, the relays, the second phase, the lingering pulses) can only be fired by the host, so it fires
 *   them for a teammate's shot too. The gun's own centre round is the game's: its hits are applied on the SHOOTER's machine (the
 *   friend's log, 12-26 19:07:46), where the host's one-hit list never sees them. So a joined shooter whose shot the host took over
 *   cancels them: the host's rounds give the one main hit. No host with this mod: the centre round hurts as before. */
#ifndef TL_COOP_H
#define TL_COOP_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#define TL_SEATS 4
#define TL_NET_MAGIC 0x31374C54u           /* "TL71": another layout gets another number */
#define TL_NO_NET 0x7FFFu
#define TL_AT_MAX 5.0f                     /* a muzzle is never further than this from its shooter's body */
enum { TL_MSG_STATE = 1, TL_MSG_SHOT = 2, TL_MSG_HERE = 3 };   /* how your gun stands; a shot left; this machine has the mod */
enum { TL_RLS_NONE = 0, TL_RLS_FULL = 1, TL_RLS_B = 2, TL_RLS_GAME = 3 };   /* which reload runs (GAME: the game's own, prone) */
#define TL_FLAG_BURNED 1u
#define TL_FLAG_CHARGING 2u
typedef struct
{
    uint32_t magic; uint8_t kind, bat, flags, stage;       /* bat: 0 fresh, 1 burnt, 2 none */
    uint16_t gun, shot;                                    /* the gun's network id; the shooter's shot number */
    float charge, since, reload;                           /* seconds held; since the last shot (99: long ago); into the reload (-1: none) */
    float at[3], dir[3], up[3];                            /* SHOT: the muzzle from the shooter's body, the line, the gun's up */
} TlMsg;
_Static_assert(sizeof(TlMsg) == 60, "the same on every machine");

static inline int tl_fin(const float* v, int n) { for (int i = 0; i < n; i++) if (!isfinite(v[i])) return 0; return 1; }
/* 0: good; else which check it failed (for the log). The bytes come from another machine: nothing in them is trusted */
static inline int tl_msg_bad(const void* data, uint32_t bytes, TlMsg* m)
{
    if (data == NULL || bytes != sizeof *m) return 1;
    memcpy(m, data, sizeof *m);
    if (m->magic != TL_NET_MAGIC) return 2;
    if (m->kind < TL_MSG_STATE || m->kind > TL_MSG_HERE) return 3;
    if (m->bat > 2 || m->stage > TL_RLS_GAME || (m->flags & ~(TL_FLAG_BURNED | TL_FLAG_CHARGING)) || m->gun > TL_NO_NET) return 4;
    if (!tl_fin(&m->charge, 12)) return 5;
    if (m->charge < 0.0f || m->charge > 7200.0f || m->since < 0.0f || m->since > 100.0f || m->reload < -1.0f || m->reload > 12.0f) return 6;
    if (m->kind == TL_MSG_SHOT)
    {
        float a = sqrtf(m->at[0] * m->at[0] + m->at[1] * m->at[1] + m->at[2] * m->at[2]), d = sqrtf(m->dir[0] * m->dir[0] + m->dir[1] * m->dir[1] + m->dir[2] * m->dir[2]),
              u = sqrtf(m->up[0] * m->up[0] + m->up[1] * m->up[1] + m->up[2] * m->up[2]), x = m->dir[0] * m->up[0] + m->dir[1] * m->up[1] + m->dir[2] * m->up[2];
        if (!(a < TL_AT_MAX) || !(d > 0.9f && d < 1.1f) || !(u > 0.9f && u < 1.1f) || !(fabsf(x) < 0.2f) || m->gun == TL_NO_NET) return 7;
    }
    return 0;
}
/* must the others hear now? s seconds since the last word; at once when a step changed (0.1 s apart), else twice a second */
static inline int tl_state_due(const TlMsg* now, const TlMsg* said, float s)
{
    if (s < 0.1f) return 0;
    if (s >= 0.5f) return 1;
    return now->gun != said->gun || now->bat != said->bat || now->flags != said->flags || now->stage != said->stage || (now->stage && now->reload < said->reload);
}
/* a teammate's shots: one battery is one shot and a reload takes seconds, so one
 * shot per charge: never two at once, the next 2.5 s later (a charge is 3 s; the rest is room for messages that bunch up on the way) */
static inline void tl_tokens_add(float* tokens, float dt) { if (dt > 0.0f && dt < 1.0f) *tokens += dt * 0.4f; if (*tokens > 1.0f) *tokens = 1.0f; }
static inline int tl_tokens_take(float* tokens) { if (*tokens < 1.0f) return 0; *tokens -= 1.0f; return 1; }

/* whose shot is a hit: metres off each open line (< 0: not on it); the nearest, or -1. With one line open: that one, as in solo */
static inline int tl_nearest_line(const float off[TL_SEATS])
{
    int best = -1;
    for (int s = 0; s < TL_SEATS; s++) if (off[s] >= 0.0f && (best < 0 || off[s] < off[best])) best = s;
    return best;
}
/* Reload rules -------------------------------------------------------------------------------------------------------------
 * The game roots you only at a reload's start. Started lying down, it goes on when you get up: you could finish it walking.
 * height: the shoulder over the ground (< 0: not known). 1 once you have clearly been up for 0.2 s */
static inline int tl_rise(float* up, float height, float prone, float dt)
{
    if (height < 0.0f) return 0;
    *up = height > prone + 0.15f ? *up + (dt > 0.0f && dt < 1.0f ? dt : 0.0f) : 0.0f;
    return *up >= 0.2f;
}
/* "the game never became busy": only when it was never seen busy. busyFor 99 = the game ended its own shorter reload and ours goes on
 * (busySeen is cleared there): that is no refusal (co-op play 12-26: it dropped the held refill at 2.44 s, reload to be done again) */
static inline int tl_never_busy(int busy, int busySeen, float busyFor, float tc) { return busy == 0 && !busySeen && busyFor < 99.0f && tc > 0.35f; }
/* the game says "busy" but its reload does not run: the stock battery always spawned 1.49-1.61 s in (12 of 12 reloads logged), never in the
 * one of 12-26 19:16:23, which went on to its end while the Helldiver could walk. Only for the full reload: stage B's comes at 0.1 s or 1.1 s */
static inline int tl_rl_stalled(int stageB, int canister, int refill, float tc) { return !stageB && !canister && !refill && tc > 2.0f; }
/* how loud a teammate's gun is d metres away */
static inline float tl_far_gain(float d) { return d >= 0.0f ? 1.0f / (1.0f + d / 12.0f) : 0.0f; }
#endif
