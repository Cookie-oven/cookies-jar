/* MG-93 Auditor 0.6.5: co-op, the rules without the game (tested offline: port\smart-lmg-model\game\test_coop.c).
 *   Seat 0 is you; seats 1..3 are the teammates. Whoever holds an Auditor tells the others what its drum and screen need: the rounds,
 *   the lock and its range, and how far the reload is. 0.6.5: also WHICH enemy is locked, so every machine steers its own copy of the rounds. Everything else (the drum's turn, the marks, the swap, the handle, the kick) is
 *   worked out on each machine from that, by the same code as your own gun.
 *   Whole numbers only, so nothing on the wire can be "not a number". The bytes come from another machine: nothing in them is trusted. */
#pragma once
#include <stdint.h>
#include <string.h>
#define AD_SEATS 4
#define AD_NET_MAGIC 0x32333941u     /* "A932": another layout gets another number */
#define AD_NO_NET 0x7FFFu            /* no gun in the hands */
#define AD_NO_ROUNDS 0xFFFFu
#define AD_FLAG_LOCK 1u
#define AD_FLAG_RELOAD 2u
#define AD_TELL_MIN 0.10f            /* s between two messages at least: 10 a second at most (the loader takes 64) */
#define AD_TELL_ROUNDS 0.20f         /* the count alone: one message a round at 300 a minute */
#define AD_TELL_RANGE 0.50f          /* the range alone, once it moved a metre */
#define AD_TELL_IDLE 2.0f            /* nothing new: said again, for somebody who just joined */
#define AD_HEARD_MS 6000u            /* three of those missed: they count as not holding it any more */
/* 0.6.5: each machine flies its own copy of every round, and only the hit on the machine that owns the target counts */
#define AD_WAIT_MS 300u              /* a teammate's round without a target waits this long for the word of a lock */
#define AD_WORD_SLACK 100            /* ms: a lock that began longer than this after the round was seen is not that round's */
#define AD_GONE 0xFFFFFFFFu          /* locked over there, not here: treated as a target that just died */
#define AD_CLIP_END 7.3f             /* clip seconds: longer than either reload clip (7.15 / 4.98) */
typedef struct AdMsg
{
    uint32_t magic;
    uint16_t gun, rounds;            /* the gun's network id (the same on every machine); its magazine */
    uint16_t range, clip, rate;      /* decimetres to the lock; the reload's clip time in ms; its speed in thousandths */
    uint16_t target, held;           /* 0.6.5: the locked enemy's network id (AD_NO_NET: none); ms it has been locked */
    uint8_t flags, build;            /* AD_FLAG_*; how far the lock is built, 0..255 */
} AdMsg;
_Static_assert(sizeof(AdMsg) == 20, "the same on every machine");

static inline uint32_t AdPack(float v, float scale, uint32_t max) { v = v * scale + 0.5f; return !(v > 0.0f) ? 0u : v >= (float)max ? max : (uint32_t)v; }
static inline void AdMsgMake(AdMsg* m, uint32_t gun, int rounds, int locked, float build, float range, int reloading, float clip, float rate, uint32_t target, float held)
{
    memset(m, 0, sizeof *m); m->magic = AD_NET_MAGIC; m->gun = (uint16_t)(gun < AD_NO_NET ? gun : AD_NO_NET); m->rounds = AD_NO_ROUNDS; m->target = AD_NO_NET;
    if (m->gun == AD_NO_NET) return;
    if (rounds >= 0 && rounds <= (int)AD_CAPACITY) m->rounds = (uint16_t)rounds;
    m->flags = (uint8_t)((locked ? AD_FLAG_LOCK : 0u) | (reloading ? AD_FLAG_RELOAD : 0u));
    m->build = (uint8_t)AdPack(build, 255.0f, 255u);
    if (locked) m->range = (uint16_t)AdPack(range, 10.0f, 9990u);
    if (locked && target < AD_NO_NET) { m->target = (uint16_t)target; m->held = (uint16_t)AdPack(held, 1000.0f, 60000u); }
    if (reloading) { m->clip = (uint16_t)AdPack(clip, 1000.0f, 20000u); m->rate = (uint16_t)AdPack(rate, 1000.0f, 5000u); if (m->rate < 200u) m->rate = 1000u; }
}
/* 0: good, else which check it failed (for the log) */
static inline int AdMsgBad(const void* data, uint32_t bytes, AdMsg* m)
{
    if (data == NULL || bytes != sizeof *m) return 1;
    memcpy(m, data, sizeof *m);
    if (m->magic != AD_NET_MAGIC) return 2;
    if (m->gun > AD_NO_NET || (m->rounds > AD_CAPACITY && m->rounds != AD_NO_ROUNDS) || (m->flags & ~(AD_FLAG_LOCK | AD_FLAG_RELOAD)) || m->range > 9990u || m->target > AD_NO_NET) return 3;
    if (m->clip > 20000u || ((m->flags & AD_FLAG_RELOAD) && (m->rate < 200u || m->rate > 5000u))) return 4;
    return 0;
}
/* must the others hear now? s: seconds since the last word */
static inline int AdMsgDue(const AdMsg* now, const AdMsg* said, float s)
{
    if (now->gun == AD_NO_NET && said->gun == AD_NO_NET) return 0;                        /* nothing in your hands, and they know it */
    if (s < AD_TELL_MIN) return 0;
    if (now->gun != said->gun || now->flags != said->flags || now->target != said->target) return 1;
    if ((now->flags & AD_FLAG_RELOAD) && now->clip < said->clip) return 1;                /* a new reload right after the last */
    if (now->rounds != said->rounds && (s >= AD_TELL_ROUNDS || now->rounds > said->rounds)) return 1;
    int moved = (int)now->range - (int)said->range;
    if ((moved >= 10 || moved <= -10) && s >= AD_TELL_RANGE) return 1;
    return s >= AD_TELL_IDLE;
}
/* the seats keep their player while that one is in the lobby. peers: the others now (0: none). Returns the seats that changed, a bit each */
static inline uint32_t AdSeatsUpdate(uint64_t seat[AD_SEATS], const uint64_t* peers, int n)
{
    uint32_t changed = 0;
    for (int k = 1; k < AD_SEATS; k++)
    {
        int here = 0;
        for (int i = 0; i < n; i++) here |= seat[k] != 0 && peers[i] == seat[k];
        if (seat[k] != 0 && !here) { seat[k] = 0; changed |= 1u << k; }
    }
    for (int i = 0; i < n; i++)
    {
        int at = 0, empty = 0;
        if (peers[i] == 0) continue;
        for (int k = AD_SEATS - 1; k >= 1; k--) { if (seat[k] == peers[i]) at = k; if (seat[k] == 0) empty = k; }
        if (at == 0 && empty != 0) { seat[empty] = peers[i]; changed |= 1u << empty; }
    }
    return changed;
}
static inline int AdSeatOf(const uint64_t seat[AD_SEATS], uint64_t peer) { for (int k = 1; k < AD_SEATS; k++) if (peer != 0 && seat[k] == peer) return k; return 0; }

/* a teammate's reload here: its clip time, run on from when they said it. 0: none runs (or their "over" never came) */
static inline int AdMateClip(const AdMsg* m, float since, float* clip)
{
    if (!(m->flags & AD_FLAG_RELOAD)) return 0;
    *clip = (float)m->clip / 1000.0f + (since > 0.0f ? since : 0.0f) * (float)m->rate / 1000.0f;
    return *clip < AD_CLIP_END;
}
/* is this message's reload another one than the message before it told of? */
static inline int AdMateNewReload(const AdMsg* was, const AdMsg* now)
{
    return (now->flags & AD_FLAG_RELOAD) && (!(was->flags & AD_FLAG_RELOAD) || was->gun != now->gun || (uint32_t)now->clip + 300u < was->clip);
}
/* their rounds: what they said, else this machine's own count of that gun */
static inline int AdMateRounds(const AdMsg* m, int mine) { return m->rounds != AD_NO_ROUNDS ? (int)m->rounds : mine; }

/* 0.6.5: does a teammate's round, seen here `after` ms before their last word came (below 0: after it), take the target of that word?
 * A lock that began only after the round had left is not its own: on the shooter's screen that round flies straight. */
static inline int AdWordTakes(const AdMsg* m, int64_t after) { return (m->flags & AD_FLAG_LOCK) && m->target < AD_NO_NET && after - (int64_t)m->held <= AD_WORD_SLACK; }
