/* IMP-45 Impaler: co-op, what the machines tell each other and what each makes of it (0.1.63). Pure decisions, no game calls:
 * tested by port/impaler-model/game/tests/coop_test.c. impaler.c does the sending, the drawing and the blast.
 *
 * First co-op play (2026-12-26), what was wrong:
 *   the friend's cable was not drawn: his messages were dropped as "our own echo" because he wore the pack we had worn before
 *   a teammate's reload left the rod sticking out: only our own reload ended the drawing of a rod, else a 6 s timeout
 *   his charge, dart and pack bar were never told to anybody
 *   OVERLOAD took the pack without a blast: spawn_explosion works on the host only, and "refused" was read as "done"
 * Now: only the shooter's machine says what the gun does, the others draw it. The host makes a teammate's blast, and the pack is
 * taken only when the host says the blast happened. */
#ifndef IMP_COOP_H
#define IMP_COOP_H
#include <stdint.h>
#include <string.h>

#define IMP_MSG_MAGIC 0x43504D49u           /* "IMPC" */
#define IMP_MSG_VERSION 4                   /* 1: 0.1.19's plugged / unplugged only; 2: 0.1.63; 3: 0.1.67, the sounds; 4: 0.1.68 */
enum { IMP_MSG_STATE = 1, IMP_MSG_BLAST_ASK = 2, IMP_MSG_BLAST_DONE = 3, IMP_MSG_BLAST_NO = 4, IMP_MSG_SOUND = 5 };
enum { IMP_SAY_FIRE = 1, IMP_SAY_FIRE_MAX = 2, IMP_SAY_RELOAD = 3 };    /* SOUND: `flags`, what our gun just did */
#define IMP_F_PLUGGED 1u                    /* STATE: the cable is in, or on its way in */
#define IMP_F_LOADED 2u                     /* STATE: a dart is in the gun and no reload runs */
#define IMP_F_CHARGING 4u                   /* STATE: a charge is held; `held` says how long */
#define IMP_F_OVERLOAD 8u                   /* STATE: fire is held in the OVERLOAD mode; `held` says how long */
#define IMP_F_BLOWING 16u                   /* STATE: ... to its end: the surge plays out */
#define IMP_F_PICKED 32u                    /* STATE: OVERLOAD is picked (0.1.68: his pack's bar blinks red) */
#define IMP_F_ALL 63u
#define IMP_F_GUN_TOO 1u                    /* BLAST_ASK: the gun goes up as well (OVERLOAD) */
#define IMP_RODS_UNKNOWN 255u
#define IMP_NO_NET 0x7FFFu                  /* the game's "no entity" network id */
#define IMP_HELD_MAX_CS 700u                /* centiseconds: past the 6.5 s limit nothing is held */
typedef struct
{
    uint32_t magic; uint8_t version, kind, flags, rods;     /* rods: spare ones in the pack */
    uint16_t held, seq, pack, zero;                         /* held: centiseconds; seq: which blast; pack: its network id */
} ImpMsg;
_Static_assert(sizeof(ImpMsg) == 16, "the same on every machine");

/* 0: not ours, broken or out of range (dropped); 1: good; -1: another Impaler version */
static inline int ImpMsgCheck(const void* data, uint32_t bytes, uint32_t rods_max, ImpMsg* out)
{
    uint32_t magic = 0; uint8_t version = 0;
    if (data == NULL || bytes < 5u) return 0;
    memcpy(&magic, data, 4); memcpy(&version, (const uint8_t*)data + 4, 1);
    if (magic != IMP_MSG_MAGIC) return 0;
    if (version != IMP_MSG_VERSION) return -1;
    if (bytes != sizeof *out) return 0;
    memcpy(out, data, sizeof *out);
    if (out->kind < IMP_MSG_STATE || out->kind > IMP_MSG_SOUND || out->zero != 0 || out->held > IMP_HELD_MAX_CS || out->pack > IMP_NO_NET) return 0;
    if (out->kind == IMP_MSG_STATE) return !(out->flags & ~IMP_F_ALL) && (out->rods <= rods_max || out->rods == IMP_RODS_UNKNOWN);
    if (out->kind == IMP_MSG_SOUND) return out->flags >= IMP_SAY_FIRE && out->flags <= IMP_SAY_RELOAD;
    return !(out->flags & ~IMP_F_GUN_TOO) && out->pack != IMP_NO_NET;
}
/* Is it time to tell the others? last: what they were told; since_ms: how long ago; tell: something is worth telling (a gun or a
 * pack of ours, or it just stopped being so). A change at once (20 a second at most), a held charge 4 times a second, else every 3 s. */
static inline int ImpStateDue(const ImpMsg* last, const ImpMsg* now, uint64_t since_ms, int tell)
{
    if (last->flags != now->flags || last->rods != now->rods) return since_ms >= 50u;
    if (!tell) return 0;
    return since_ms >= ((now->flags & (IMP_F_CHARGING | IMP_F_OVERLOAD)) ? 250u : 3000u);
}
/* How long a teammate has held the charge by now: what he said plus the time since. No word for 1.5 s: the hold is over. */
static inline float ImpMateHeld(uint8_t flags, uint16_t held_cs, uint64_t age_ms, float limit_s)
{
    if (!(flags & IMP_F_CHARGING) || age_ms > 1500u) return 0.0f;
    float t = (float)held_cs * 0.01f + (float)age_ms * 0.001f;
    return t < 0.01f ? 0.01f : t < limit_s ? t : limit_s;
}
/* A rod spawned outside a gun's own spawn = somebody began a reload. 1: it is ours. Alone, always. With others: only with our Impaler
 * in hand and empty (a loaded one cannot be reloaded). */
static inline int ImpRodMine(int together, int holding, int rounds) { return !together || (holding && rounds <= 0); }
/* The longest our own reload can draw the rod in the hand (ms). It ends by the magazine after about 1.5 s; the cap is for a machine that
 * never sees it empty. Alone: 6 s, as always. */
static inline uint32_t ImpReloadCap(int together) { return together ? 2500u : 6000u; }

/* ---- the blast of a machine that joined: asked of the host, asked again until he answers ---- */
enum { IMP_ASK_IDLE = 0, IMP_ASK_OUT, IMP_ASK_DONE, IMP_ASK_NO };
#define IMP_ASK_AGAIN_MS 400u
#define IMP_ASK_GIVE_UP_MS 5000u            /* longer than the host tries (IMP_HOST_TRY_MS): a late yes must not find us gone */
#define IMP_HOST_TRY_MS 3000u
typedef struct { int state; uint16_t seq, pack; uint64_t at, said; } ImpAsk;
enum { IMP_BLAST_NO = 0, IMP_BLAST_YES = 1, IMP_BLAST_WAIT = 2 };
/* One look. *send: tell the host now. IMP_BLAST_YES / _NO end it (once); _WAIT: look again. */
static inline int ImpAskStep(ImpAsk* a, uint16_t pack, uint64_t now, int* send)
{
    *send = 0;
    if (a->state == IMP_ASK_IDLE || a->pack != pack)
    {
        a->state = IMP_ASK_OUT; if (++a->seq == 0) a->seq = 1;
        a->pack = pack; a->at = a->said = now; *send = 1; return IMP_BLAST_WAIT;
    }
    if (a->state == IMP_ASK_DONE) { a->state = IMP_ASK_IDLE; return IMP_BLAST_YES; }
    if (a->state == IMP_ASK_NO || now - a->at > IMP_ASK_GIVE_UP_MS) { a->state = IMP_ASK_IDLE; return IMP_BLAST_NO; }
    if (now - a->said >= IMP_ASK_AGAIN_MS) { a->said = now; *send = 1; }
    return IMP_BLAST_WAIT;
}
/* The host's answer. 1: it was to our open question. */
static inline int ImpAskAnswer(ImpAsk* a, const ImpMsg* m)
{
    if (a->state != IMP_ASK_OUT || m->seq != a->seq || m->pack != a->pack) return 0;
    a->state = m->kind == IMP_MSG_BLAST_DONE ? IMP_ASK_DONE : IMP_ASK_NO; return 1;
}
/* ---- the host's side, per teammate: one blast per question, whatever is asked again ---- */
typedef struct { int open, had; uint16_t seq, pack; uint8_t flags; uint64_t until, blew; } ImpHostBlast;
enum { IMP_HOST_IGNORE = 0, IMP_HOST_OPEN, IMP_HOST_SAY_DONE, IMP_HOST_SAY_NO };
/* allowed: the pack is an Impaler's and that teammate wears it (or wore it a moment ago) */
static inline int ImpHostAsked(ImpHostBlast* b, const ImpMsg* m, int allowed, uint64_t now)
{
    if (b->open) return IMP_HOST_IGNORE;                                                    /* being made: the answer follows */
    if (b->had && m->seq == b->seq && m->pack == b->pack) return IMP_HOST_SAY_DONE;          /* made already: the answer was lost */
    if (!allowed || (b->had && now - b->blew < 3000u)) return IMP_HOST_SAY_NO;
    b->open = 1; b->seq = m->seq; b->pack = m->pack; b->flags = m->flags; b->until = now + IMP_HOST_TRY_MS;
    return IMP_HOST_OPEN;
}
static inline void ImpHostEnd(ImpHostBlast* b, int blew, uint64_t now) { b->open = 0; b->had = blew; b->blew = now; }

/* ---- what a teammate's gun looks like: the lamps (bit per lamp, in the order lamps[] of ImpMateLamps' caller) ---- */
typedef struct { float angle, speed, hv, gauge, clock; } ImpMateLook;
/* One step of a teammate's gun, as GunFx moves ours: tt the seconds held (0: none), loaded a dart in. */
static inline void ImpMateStep(ImpMateLook* m, float tt, int loaded, float dt, float full, float over, float cool, float drain)
{
    float step = dt < 0.0f ? 0.0f : dt < 0.1f ? dt : 0.1f, want = tt > 0.0f ? 6.2831853f * (1.5f + 6.0f * (tt < over ? tt / over : 1.0f)) : 0.0f, rate = want > m->speed ? 8.0f : 1.5f;
    m->speed += (want - m->speed) * (rate * step < 1.0f ? rate * step : 1.0f);
    m->angle += m->speed * step; while (m->angle >= 6.2831853f) m->angle -= 6.2831853f;
    if (!loaded) m->hv = 0.0f; else if (tt > 0.0f) m->hv = tt; else { m->hv -= step * cool; if (m->hv < 0.0f) m->hv = 0.0f; }
    if (tt > 0.0f) m->gauge = tt < full ? tt / full : 1.0f; else { m->gauge -= step / drain; if (m->gauge < 0.0f) m->gauge = 0.0f; }
    m->clock += step; if (m->clock > 1000.0f) m->clock = 0.0f;
}
/* ---- 0.1.67: what a teammate's gun sounds like here (the game's own sounds are off on our gun, and ours were only ever played for
 * the one who holds it) ---- */
#define IMP_MATE_GAIN_LOST 0.35f            /* one of the two is not found (dead, spectating): from the middle distance */
/* how loud at that many metres: half at 12 m, a fifth at 48 m */
static inline float ImpFarGain(float m) { return m >= 0.0f ? 1.0f / (1.0f + m / 12.0f) : IMP_MATE_GAIN_LOST; }
enum { IMP_HOLD_NONE = 0, IMP_HOLD_CHARGE, IMP_HOLD_OVERLOAD };
typedef struct { int on; float beep; uint64_t seen; } ImpMateSnd;           /* on: which hold is heard now */
typedef struct { int stop, start, beep; float at; } ImpMateDo;              /* stop / start: IMP_HOLD_*; at: seconds into the clip */
/* One look at his hold: his last word (flags, held, how old it is), here: his gun is in his hands on this machine too. A hold ends when
 * he says so, 1.5 s after his last word (a lost connection), or 0.2 s after his gun is gone (dropped, dead; one missed look is not). */
static inline ImpMateDo ImpMateSndStep(ImpMateSnd* s, uint8_t flags, uint16_t held_cs, uint64_t age_ms, int here, uint64_t now, float dt, float beep_s)
{
    ImpMateDo o = {0, 0, 0, 0.0f};
    int want = age_ms > 1500u ? IMP_HOLD_NONE : flags & IMP_F_OVERLOAD ? IMP_HOLD_OVERLOAD : flags & IMP_F_CHARGING ? IMP_HOLD_CHARGE : IMP_HOLD_NONE;
    if (here) s->seen = now; else if (s->on == IMP_HOLD_NONE || now - s->seen > 200u) want = IMP_HOLD_NONE;
    if ((flags & IMP_F_BLOWING) && age_ms <= 1500u) { if (s->on == IMP_HOLD_OVERLOAD) s->on = IMP_HOLD_NONE; want = IMP_HOLD_NONE; }   /* the surge plays out, as his does */
    if (want != s->on)
    {
        o.stop = s->on; o.start = want; s->on = want; s->beep = 0.0f;
        o.at = (float)held_cs * 0.01f + (float)age_ms * 0.001f; if (o.at < 0.25f) o.at = 0.0f;   /* heard late (he came near, we just joined): from where he is */
    }
    if (s->on == IMP_HOLD_OVERLOAD && (s->beep -= dt) <= 0.0f) { o.beep = 1; s->beep = beep_s; }
    return o;
}
#endif
