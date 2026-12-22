/* PLAS-60 Throughline: the pure logic (no game, no Windows), covered by port\plasma-lance-model\tests\test_logic.c */
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

#define TL_WIN_MAX 64
#define TL_WINDOW_MS 1000u

/* the variant a damage amount belongs to: first .. first + count - 1 -> 0 .. count - 1; anything else -1 */
static inline int tl_variant_of_amount(int32_t amount, int32_t first, int count)
{
    if (count <= 0 || amount < first || amount >= first + count) return -1;
    return (int)(amount - first);
}

/* one shot's hits, collected for TL_WINDOW_MS from the first hit */
typedef struct TlWin
{
    int open, variant;
    uint64_t t0;
    int hits, targets, helldivers;
    uint32_t target[TL_WIN_MAX];
    float first[3], far_m;
    uint32_t dealer;
} TlWin;

static inline void tl_win_open(TlWin* w, int variant, uint64_t t_ms, const float pos[3], uint32_t dealer)
{
    memset(w, 0, sizeof *w);
    w->open = 1; w->variant = variant; w->t0 = t_ms; w->dealer = dealer;
    if (pos) memcpy(w->first, pos, sizeof w->first);
}

/* 1 if the target is new in this window. Every hit counts in hits; each target once in targets (64 at most). */
static inline int tl_win_add(TlWin* w, uint32_t target, const float pos[3], int is_helldiver)
{
    if (!w->open) return 0;
    w->hits++;
    if (pos)
    {
        float dx = pos[0] - w->first[0], dy = pos[1] - w->first[1], dz = pos[2] - w->first[2], d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d > w->far_m) w->far_m = d;
    }
    int n = w->targets < TL_WIN_MAX ? w->targets : TL_WIN_MAX;
    for (int i = 0; i < n; i++) if (w->target[i] == target) return 0;
    if (w->targets < TL_WIN_MAX) { w->target[w->targets++] = target; if (is_helldiver) w->helldivers++; return 1; }
    return 0;
}

static inline int tl_win_due(const TlWin* w, uint64_t now_ms) { return w->open && now_ms - w->t0 >= TL_WINDOW_MS; }

/* the charge as the sight and the strips show it: 0 .. 1 over full seconds */
static inline float tl_charge_fill(float held_s, float full_s)
{
    if (!(held_s > 0.0f) || !(full_s > 0.0f)) return 0.0f;
    float f = held_s / full_s;
    return f > 1.0f ? 1.0f : f;
}

/* the burn's glow after a shot: 1 at the shot, down to 0 after cool_s (eased: it holds its heat, then dies away) */
static inline float tl_burn_fill(float since_s, float cool_s)
{
    if (!(since_s >= 0.0f) || !(cool_s > 0.0f) || since_s >= cool_s) return 0.0f;
    float x = 1.0f - since_s / cool_s;
    return x * x * (3.0f - 2.0f * x);
}

/* 0.1.20 the heat screens' cooling fill: 1 at the shot down to 0 at cool_s, LINEAR (the glow shrinks into the seat at an even pace) */
static inline float tl_heat_cool_fill(float since_s, float cool_s)
{
    if (!(since_s >= 0.0f) || !(cool_s > 0.0f) || since_s >= cool_s) return 0.0f;
    return 1.0f - since_s / cool_s;
}

/* a shot left the gun: the rounds in the magazine dropped while no reload runs */
/* 0.1.18 (played 0.1.17: "cant reload at all"): the game ends its own reload at ~1.97x the time its refill came (refill 1.557 s ->
 * end 3.08 s, 1.10 -> 2.16 s; both scale with the reload's speed); a "not busy" from 0.85x that on is the game finishing, not a cancel */
static inline int tl_rl_game_ended(float t, float refill_t) { return refill_t > 0.0f && t >= 0.85f * 1.97f * refill_t; }
/* 0.1.19: our clip starts at the game's reload start now (StartReload), so the time from our start to the game's refill grew by
 * an unknown amount; the game's end comes 0.30 x its duration after its refill whatever that is: from 0.24 x on = it finished */
static inline int tl_rl_game_ended2(float t, float refill_t, float dur) { return refill_t > 0.0f && t - refill_t >= 0.24f * dur; }
static inline int tl_shot(int32_t before, int32_t now) { return before > 0 && now >= 0 && now < before; }

/* 0.1.12 look study: how long the look round lives to cover `range` metres at `speed` m/s (a little over, so it reaches
 * the end of the lance's flight); 1 s if the speed makes no sense. And the look after `k` of `n`, always 0 .. n-1. */
static inline float tl_look_lifetime(float range, float speed) { return speed > 1.0f && range > 0.0f ? range / speed + 0.05f : 1.0f; }
/* 0.1.14 the lingering beam's damage window: from the later of (the one-hit window's end + 50 ms) and the head reaching its end,
 * to the end of the fade; *t0 >= *t1 means none */
static inline void tl_linger_window(float stop, float speed, float hold, float fade, float dedup_s, float* t0, float* t1)
{
    float arrive = speed > 1.0f ? stop / speed : 0.0f, a = dedup_s + 0.05f;
    *t0 = arrive > a ? arrive : a; *t1 = arrive + hold + fade;
}
/* pulses due by time t, window [t0, t1], one each `tick` s from t0 */
static inline int tl_linger_pulses(float t, float t0, float t1, float tick)
{
    if (tick <= 0.0f || t < t0 || t0 >= t1) return 0;
    float e = t < t1 ? t : t1;
    return 1 + (int)((e - t0) / tick + 1e-4f);   /* a pulse due exactly at the end still counts */
}
/* 0.1.33 one hit per enemy per shot, the best one. tl_pick_hit: 0 = this hit counts, 1 = the enemy had its hit, 2 = held (cancel it).
 * tl_pick_due: 1 = fire a round at the held place now, 2 = given up, 0 = nothing due. A hit counts at once when it is near the aim,
 * when our round for it is under way, when no round of ours can follow (canFire 0: not the host), or when the list is full. */
#define TL_PICK_MAX 128
typedef struct { uint32_t target; int taken, tries; float off, at[3]; unsigned long long due; } TlPickSlot;
typedef struct { int n; TlPickSlot s[TL_PICK_MAX]; } TlPick;
static inline void tl_pick_start(TlPick* p) { p->n = 0; }
static inline int tl_pick_hit(TlPick* p, uint32_t target, float off, const float at[3], unsigned long long now, float nearOff, int canFire)
{
    int i = 0;
    while (i < p->n && p->s[i].target != target) i++;
    if (i == TL_PICK_MAX) return 0;
    TlPickSlot* s = &p->s[i];
    if (i == p->n) { p->n++; s->target = target; s->taken = s->tries = 0; s->off = 1e9f; s->due = now; }
    if (s->taken) return 1;
    if (!(off > nearOff) || s->tries > 0 || !canFire) { s->taken = 1; return 0; }
    if (off < s->off) { s->off = off; s->at[0] = at[0]; s->at[1] = at[1]; s->at[2] = at[2]; }
    return 2;
}
static inline int tl_pick_due(TlPick* p, unsigned long long now, unsigned waitMs, int maxTries, uint32_t* target, float at[3], float* off, int* tries)
{
    for (int i = 0; i < p->n; i++)
    {
        TlPickSlot* s = &p->s[i];
        if (s->taken || now - s->due < waitMs) continue;
        *target = s->target; *off = s->off; at[0] = s->at[0]; at[1] = s->at[1]; at[2] = s->at[2]; *tries = s->tries;
        if (s->tries >= maxTries) { s->taken = 1; return 2; }
        s->due = now; *tries = ++s->tries;
        return 1;
    }
    return 0;
}
/* 0.1.27 plasma field collapse: how likely a spot still boils at time t; full until `collapse` s before it dies, then
 * falling linearly to 0 at `dies` (each spot dies at its own random time, so the field goes dark spot by spot) */
static inline float tl_field_keep(float t, float dies, float collapse)
{
    if (!(t < dies)) return 0.0f;
    if (collapse <= 0.0f || t <= dies - collapse) return 1.0f;
    return (dies - t) / collapse;
}
static inline int tl_look_after(int k, int n) { return n > 0 ? ((k % n) + n + 1) % n : 0; }

/* ---- the reload's gun parts, from anim/reload.py (approved 12-15) ---- */
#include <math.h>
/* anim/reload.py, 30 fps from the reload's start (the magazine unit spawning): */
#define RL_FPS 30.0f
#define RL_END 153.0f
#define RL_KICK 13.0f
#define RL_OUT 0.36f
#define RL_V0 3.0f
#define RL_DROP 90.0f
#define RL_SEAT 0.045f
#define RL_REFILL_F 98.0f   /* 0.1.16 two-stage: the game's refill (ReloadMagazine) is held until the full motion's frame 98 (battery seated, clamps closing) */
#define RL_HSINK 0.0415f    /* 0.1.16: the top handle sinks this far into its slot once the battery is seated (anim/reload.py HSINK) */
#define RL_CLAMP_LOCK 102.0f
/* 0.1.16: the handle's drop at full frame f (reload.py HDROP: pressed flush 95..101) */
static inline float RlHdrop(float f) { float x = (f - 95.0f) / 6.0f; x = x < 0 ? 0 : x > 1 ? 1 : x; return RL_HSINK * x * x * (3 - 2 * x); }
static float RlSs(float a, float b, float t) { float x = (t - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static float RlKey(const float (*K)[2], int n, float t)
{
    if (t <= K[0][0]) return K[0][1];
    for (int i = 0; i + 1 < n; i++) if (t < K[i + 1][0]) return K[i][1] + (K[i + 1][1] - K[i][1]) * RlSs(K[i][0], K[i + 1][0], t);
    return K[n - 1][1];
}
static const float kLatch[6][2] = {{11, 0}, {13, 78}, {15, 70}, {102, 70}, {103.5f, -4}, {105, 0}};
/* metres the burnt battery has slid back along the rails at frame f (reload.py: spring kick, then about 3 m/s) */
static float RlOldSlide(float f)
{
    float tt = (f - RL_KICK) / RL_FPS;
    if (tt < 0) return 0.0f;
    return tt < 0.10f ? fminf(RL_V0 * tt, 0.5f * (RL_V0 / 0.10f) * tt * tt) : RL_V0 * (tt - 0.05f);
}
/* metres the fresh battery is still out at frame f (reload.py S_in), or -1 while it is not on the rails yet */
/* 0.1.15: a per-frame table of 2 values (the side door: out, down), read at a fractional frame (clamped, linear between frames) */
static inline void tl_rl_pair(const float (*tab)[2], int frames, float f, float out[2])
{
    if (frames <= 0) { out[0] = out[1] = 0.0f; return; }
    if (f <= 0.0f) { out[0] = tab[0][0]; out[1] = tab[0][1]; return; }
    if (f >= (float)(frames - 1)) { out[0] = tab[frames - 1][0]; out[1] = tab[frames - 1][1]; return; }
    int i = (int)f; float x = f - (float)i;
    out[0] = tab[i][0] + (tab[i + 1][0] - tab[i][0]) * x; out[1] = tab[i][1] + (tab[i + 1][1] - tab[i][1]) * x;
}
static float RlFreshOut(float f)
{   /* 0.1.14: the short insert of the new kneeling reload (anim/reload.py S_IN_REST): nose in the bay at 0.15 m out, home by 90,
     * seated with the latches (the clip's own table rules in game; this is the fallback) */
    static const float k[7][2] = {{60, .17f}, {72, .15f}, {79, .13f}, {90, RL_SEAT}, {100.2f, RL_SEAT}, {102, -.002f}, {103.5f, 0}};
    if (f < 60.0f) return -1.0f;
    return RlKey(k, 7, f);
}
