/* IMP-45 Impaler: the plug's state and the pack's rod count as pure functions (0.1.21), so they can be tested offline
 * (tests/logic_test.c) without the game. impaler.c calls them from PackTick. */
#pragma once
#include <stdint.h>
#include <math.h>

/* ---- the plug: 0 out (drawn, waits for R / the reload action), 1 going in (the plug's travel), 2 in (fires, reloads) */
enum { IMP_PLUG_OUT = 0, IMP_PLUG_GOING = 1, IMP_PLUG_IN = 2 };
enum { IMP_PLUG_EV_RESET = 1, IMP_PLUG_EV_START = 2, IMP_PLUG_EV_IN = 4 };
typedef struct { uint32_t gun, pack; int state; uint64_t since; int keyWas; } ImpPlug;

/* One tick with gun `gun` in hand and pack `pack` (its entity) worn. brk: since the last tick the pack was off.
 * Only that, another gun or another pack starts it unplugged again (0.1.31: a stow no longer does; play 12-05: every grenade
 * or stratagem throw put the gun on the back and pulled the plug, "cable disconnects"; 0.1.18-0.1.20 also reset after any
 * 0.3 s gap between ticks, so a game stutter pulled the plug). key: the plug key is down now. ask: the reload action asked to plug in.
 * onR 0: plugs in by itself on drawing. seated (0.1.24): the drawn plug reached the socket (the hand-carried plug's travel
 * has no fixed time): it ends the travel at once; travelMs is then the longest it may take. Returns IMP_PLUG_EV_* bits. */
static inline int ImpPlugStep(ImpPlug* p, uint32_t gun, uint32_t pack, int brk, uint64_t now, int key, int ask, int onR, uint64_t travelMs, int seated)
{
    int ev = 0;
    if (gun != p->gun || pack != p->pack || brk)
    {
        p->gun = gun; p->pack = pack; p->since = now; p->state = onR ? IMP_PLUG_OUT : IMP_PLUG_GOING; ev |= IMP_PLUG_EV_RESET;
        ask = 0;                                  /* a request from before this draw does not count */
    }
    if (p->state == IMP_PLUG_OUT && (ask || (key && !p->keyWas))) { p->state = IMP_PLUG_GOING; p->since = now; ev |= IMP_PLUG_EV_START; }
    p->keyWas = key;
    if (p->state == IMP_PLUG_GOING && (now - p->since >= travelMs || (seated && !(ev & IMP_PLUG_EV_START)))) { p->state = IMP_PLUG_IN; ev |= IMP_PLUG_EV_IN; }
    return ev;
}

/* ---- the pack's rods against the gun's one spare magazine (IMP_HUD_ONE): the gun shows one spare magazine while the
 * pack holds a rod; a reload that takes it costs the pack a rod. lastSet: the spare count we wrote last for gun `gun`
 * (0xFFFFFFFF: not known). */
typedef struct { uint32_t gun, lastSet; } ImpCount;
#define IMP_COUNT_UNKNOWN 0xFFFFFFFFu

/* 0.1.21: the no-pack branch zeroes the gun's spare magazine; that is not a reload. Forget what we wrote, or the next
 * tick with the pack on reads "spare 0 after we set 1" and takes a rod from the pack (every pack off / on cost one). */
static inline void ImpCountForget(ImpCount* c) { c->lastSet = IMP_COUNT_UNKNOWN; }

/* One count tick. have: the pack's rods; spare: the gun's spare magazines now; got: rods from supply boxes; blown: the pack
 * blew up. Returns the pack's new rod count; *want = the spare count to write to the gun. */
static inline uint32_t ImpCountStep(ImpCount* c, uint32_t gun, uint32_t have, uint32_t spare, uint32_t got, int blown, uint32_t cap, uint32_t* want)
{
    if (gun != c->gun) { c->gun = gun; c->lastSet = IMP_COUNT_UNKNOWN; }   /* 0.1.21: another gun: what we wrote was not on it */
    if (blown) { have = 0; got = 0; }
    if (spare == 0 && c->lastSet == 1u && have > 0) have--;                   /* a reload took the magazine: a rod leaves the pack */
    if (spare > 1u && c->lastSet != IMP_COUNT_UNKNOWN) have += spare - 1u;    /* anything that gave the gun more magazines gives the pack rods */
    have += got;
    if (have > cap) have = cap;
    *want = have > 0 ? 1u : 0u;
    return have;
}

/* 0.1.31 (play 12-05: an overcharge blast killed the Helldiver; the next pack called in came with 0 rods): the blast's "its rods
 * are gone" names the pack that blew. blown: that pack's entity (0: none); worn: the pack on the back now. 1: empty it. */
static inline int ImpBlownHits(uint32_t blown, uint32_t worn) { return blown != 0 && blown == worn; }

/* 0.1.31: rods a magazine refill gives the pack: per rods at scale 1, at least 1, at most a full pack (cap). Play 12-05 saw a
 * refill worth +49995 (scale 9999; the int could overflow on a larger scale). Not a number / not positive: 1, as before 0.1.31
 * (earlier plays logged "+1" refills whose scale is not known). */
static inline int ImpRefillRods(float scale, int per, int cap)
{
    if (!(scale > 0.0f)) return cap > 0 ? 1 : 0;
    float r = (float)per * scale;
    if (!(r < (float)cap)) return cap;
    int n = (int)(r + 0.5f);
    return n < 1 ? 1 : n > cap ? cap : n;
}

/* ---- 0.1.31: what a round leaving the gun was. overload: the hold was in the overload mode; held: the hold before it (s;
 * 0: none known: impaler.c takes it once); limit: IMP_CHARGE_LIMIT_S (0: no limit); parked: PackTick took the dart out just
 * now (plug gate / no pack). The plug gate comes first: play 12-05 23:43:08 saw a held-back dart called "the overcharge
 * blast" after a blast's 6.5 s hold (a stale hold). */
enum { IMP_SHOT_FIRED = 0, IMP_SHOT_BLAST, IMP_SHOT_HELD_BACK, IMP_SHOT_OVERLOAD_LEAK };
static inline int ImpShotKind(int overload, float held, float limit, int parked)
{
    if (overload) return IMP_SHOT_OVERLOAD_LEAK;
    if (parked) return IMP_SHOT_HELD_BACK;
    if (limit > 0.0f && held >= limit - 0.15f) return IMP_SHOT_BLAST;
    return IMP_SHOT_FIRED;
}

/* ---- 0.1.38 (play 12-07: "firing sound sometimes doesnt go off"; its log: two darts let go at 6.41 / 6.47 s were called "the
 * overcharge blast" by the hold alone and went silent, yet each landed with its arc impact 60 ms later and no blast ever went
 * off). A hold in the last 0.15 s before the limit is only a blast if our blast explosion is seen: at the release or within
 * wait_ms after it. release_at / boom_at / now: GetTickCount64() ms (boom_at 0: never). 1 blast, 0 a shot after all (its
 * sound plays late), -1 still waiting. */
static inline int ImpBlastVerdict(unsigned long long release_at, unsigned long long boom_at, unsigned long long now, unsigned wait_ms)
{
    if (boom_at != 0 && boom_at + 400u >= release_at && boom_at <= release_at + wait_ms + 50u) return 1;   /* seen just before or after */
    if (now >= release_at + wait_ms) return 0;
    return -1;
}

/* ---- 0.1.43 the stuck spear (play 12-07: "spear doesnt remain inplanted"; 0.1.38-0.1.42 proved no projectile row makes a
 * round stick: in this game sticking is an entity's own part, C4's). The pack's 11th rod (never shown: the pack holds 10) is
 * drawn where the dart hit. Its frame in the world from where it came (from: the gun), the hit, how deep its tip goes past
 * the hit (depth) and where the rod's sharp tip sits on its own axis (z = -tip; the rod's +z runs to its cap). The world's
 * up is +z. out: x, y, z axes, then the origin (12 floats). 0: no way to tell the direction (same point, absurd or NaN). */
static inline int ImpStuckFrame(const float from[3], const float hit[3], float depth, float tip, float out[12])
{
    float d[3] = {hit[0] - from[0], hit[1] - from[1], hit[2] - from[2]};
    float l2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    if (!(l2 > 1e-6f && l2 < 1e8f)) return 0;                       /* also false for NaN */
    float il = 1.0f / sqrtf(l2);
    for (int k = 0; k < 3; k++) d[k] *= il;
    float z[3] = {-d[0], -d[1], -d[2]};
    /* x = up x z (level); straight up or down: the world's x */
    float x[3] = {-z[1], z[0], 0.0f}, xl = sqrtf(x[0] * x[0] + x[1] * x[1]);
    if (xl < 1e-3f) { x[0] = 1.0f; x[1] = 0.0f; x[2] = 0.0f; }
    else { x[0] /= xl; x[1] /= xl; }
    float y[3] = {z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]};
    for (int k = 0; k < 3; k++) { out[k] = x[k]; out[3 + k] = y[k]; out[6 + k] = z[k]; out[9 + k] = hit[k] + d[k] * (depth - tip); }
    return 1;
}
/* it shows from the hit (at, ms; 0 none) for life_ms */
static inline int ImpStuckShows(unsigned long long now, unsigned long long at, unsigned life_ms)
{
    return at != 0 && now >= at && now - at < life_ms;
}

/* ---- 0.1.44 (play 12-07: "stuck spear doesnt save the heat state when it was shot then slowly cools in the ground"): the stuck
 * spear's heat, in the gun's hold seconds (imp_seams.h ImpSoakShells reads it): the hold it was shot with (shot; < 0 not known:
 * cold), cooling the full-to-limit span (limit - full) over cool_s seconds after the hit, never below 0. */
static inline float ImpStuckHeat(float shot, float since_s, float full, float limit, float cool_s)
{
    if (!(shot > 0.0f) || !(cool_s > 0.01f)) return 0.0f;
    if (since_s < 0.0f) since_s = 0.0f;
    float h = shot - since_s * (limit - full) / cool_s;
    return h > 0.0f ? h : 0.0f;
}
/* ---- 0.1.44 (play 12-07: our full-charge arc blast killed us at 8.9 m and 15 m; its photo shows the arc chain reaching us):
 * damage to our own Helldiver is our arc blast's (cancelled) when it comes within window_ms after the blast and dist (m from
 * the blast to where it hit us) is within radius; never drowning (8) or bleeding out (9). now, arc_at: GetTickCount64 ms. */
static inline int ImpArcSafe(unsigned long long now, unsigned long long arc_at, float dist, unsigned window_ms, float radius, unsigned kind)
{
    return arc_at != 0 && now >= arc_at && now - arc_at <= window_ms && dist <= radius && kind != 8u && kind != 9u;
}

/* ---- 0.1.45 (user: "Yes, build it": the stuck spear rides the enemy it hit). Which of the last n hits (damage events: when,
 * where, what kind) is our dart's: the nearest to the spear's hit within window_ms and radius m of it, of a kind in the mask
 * `kinds` (bit k = kind k; review 0.1.45: the dart's own hit, kinds 0 and 1, not its blast's on every enemy round it); -1 none. */
static inline int ImpRidePick(int n, const unsigned long long* at, const float (*pos)[3], const unsigned* kind, unsigned kinds, unsigned long long hit_at, const float hit[3], unsigned window_ms, float radius)
{
    int best = -1; float bd = radius * radius;
    for (int i = 0; i < n; i++)
    {
        if (at[i] == 0 || hit_at == 0 || kind[i] > 31u || !((kinds >> kind[i]) & 1u)) continue;
        long long dt = (long long)at[i] - (long long)hit_at;
        if (dt > (long long)window_ms || dt < -(long long)window_ms) continue;
        float dx = pos[i][0] - hit[0], dy = pos[i][1] - hit[1], dz = pos[i][2] - hit[2], d = dx * dx + dy * dy + dz * dz;
        if (d < bd || (best < 0 && d <= bd)) { bd = d; best = i; }
    }
    return best;
}
/* A frame (x, y, z axes, origin: 12 floats) into a node's frame (its world pose W: rows 0..2 the axes, any scale, 12..14 the
 * position) and back: the spear kept on a moving bone. 0: the node's axes do not read. */
/* ---- 0.1.46 (play 12-07: "melee-ing with the weapon makes the cable look funky": the band looped high over the pack when the
 * gun's socket turned away). The band is a Hermite curve through n points P with tangents T: its length with the tangents
 * scaled by ts, and the largest scale in 1/8 .. 1 (found by halving the interval, so it changes smoothly: review 0.1.46) at
 * which it is no longer than max_ratio x the straight way through the points. */
static inline float ImpHermLen(int n, const float (*P)[3], const float (*T)[3], float ts, int samples)
{
    float len = 0.0f, prev[3] = {P[0][0], P[0][1], P[0][2]};
    for (int i = 1; i <= samples; i++)
    {
        float t = (float)i / (float)samples, g = t * (float)(n - 1); int sg = (int)g; if (sg > n - 2) sg = n - 2;
        float lt = g - (float)sg, t2 = lt * lt, t3 = t2 * lt, d2 = 0.0f;
        for (int k = 0; k < 3; k++)
        {
            float v = P[sg][k] * (2 * t3 - 3 * t2 + 1) + ts * T[sg][k] * (t3 - 2 * t2 + lt) + P[sg + 1][k] * (-2 * t3 + 3 * t2) + ts * T[sg + 1][k] * (t3 - t2);
            d2 += (v - prev[k]) * (v - prev[k]); prev[k] = v;
        }
        len += sqrtf(d2);
    }
    return len;
}
static inline float ImpCabTangentScale(int n, const float (*P)[3], const float (*T)[3], float max_ratio)
{
    float poly = 0.0f;
    if (n < 2) return 1.0f;
    for (int i = 0; i + 1 < n; i++) { float d2 = 0.0f; for (int k = 0; k < 3; k++) d2 += (P[i + 1][k] - P[i][k]) * (P[i + 1][k] - P[i][k]); poly += sqrtf(d2); }
    float lim = poly * max_ratio + 0.02f, lo = 0.125f, hi = 1.0f;
    if (ImpHermLen(n, P, T, hi, 48) <= lim) return 1.0f;
    if (ImpHermLen(n, P, T, lo, 48) > lim) return lo;
    for (int k = 0; k < 7; k++) { float mid = 0.5f * (lo + hi); if (ImpHermLen(n, P, T, mid, 48) <= lim) lo = mid; else hi = mid; }
    return lo;
}
/* 0.1.46 review: the OVERLOAD key hold counts only after fire was seen up while OVERLOAD was picked (switching to OVERLOAD with
 * fire held, or a hold that already blew the pack, never starts one). *armed: kept by the caller. Returns 1 while the hold counts. */
static inline int ImpOverKey(int* armed, int overload_picked, int key_down, int charge_running, int done)
{
    if (!overload_picked) { *armed = 0; return 0; }
    if (!key_down) { *armed = 1; return 0; }
    if (done) *armed = 0;
    return *armed && !charge_running;
}
static inline int ImpRideAxes(const float W[16], float a[3][3])
{
    for (int k = 0; k < 3; k++)
    {
        float l = sqrtf(W[4 * k] * W[4 * k] + W[4 * k + 1] * W[4 * k + 1] + W[4 * k + 2] * W[4 * k + 2]);
        if (!(l > 1e-4f && l < 1e4f)) return 0;
        for (int j = 0; j < 3; j++) a[k][j] = W[4 * k + j] / l;
    }
    return 1;
}
static inline int ImpRideLocal(const float W[16], const float F[12], float L[12])
{
    float a[3][3]; if (!ImpRideAxes(W, a)) return 0;
    for (int v = 0; v < 4; v++)
    {
        float d[3] = {F[3 * v], F[3 * v + 1], F[3 * v + 2]};
        if (v == 3) { d[0] -= W[12]; d[1] -= W[13]; d[2] -= W[14]; }
        for (int k = 0; k < 3; k++) L[3 * v + k] = d[0] * a[k][0] + d[1] * a[k][1] + d[2] * a[k][2];
    }
    return 1;
}
static inline int ImpRideWorld(const float W[16], const float L[12], float F[12])
{
    float a[3][3]; if (!ImpRideAxes(W, a)) return 0;
    for (int v = 0; v < 4; v++)
        for (int j = 0; j < 3; j++) F[3 * v + j] = L[3 * v] * a[0][j] + L[3 * v + 1] * a[1][j] + L[3 * v + 2] * a[2][j] + (v == 3 ? W[12 + j] : 0.0f);
    return 1;
}
/* 0.1.48: the charge level a release after `held` seconds reaches, as the game's charge release picks it (game.dll 0x762920: the
 * highest level whose time the hold has passed, each compared on its own): 0, 1, 2, or -1 none (no shot). That level's effect in
 * the charge record is the muzzle flash the shot fires. */
static inline int ImpChargeLevel(float held, float l1, float l2, float l3)
{
    return held >= l3 ? 2 : held >= l2 ? 1 : held >= l1 ? 0 : -1;
}
/* 0.1.49 (play 12-08: each melee swing took the gun's socket 1.21-1.28 m from the pack's port, past the one 1.2 m limit, and the
 * cable dropped to its park and came back, four swings out of four): the limit has two sides. A cable that is on stays on
 * up to `out`; one that is parked (or was never on) goes on only below `in`. 1 = on. */
static inline int ImpCabReachOk(float reach, int parked, float in, float out)
{
    return reach < (parked ? in : out);
}
/* 0.1.49: the dart's own hit on what it struck, as the stuck spear's surface point: `along` metres past the blast point on the
 * dart's way and `beside` metres off it. Usable when not more than `back` behind, `ahead` past and `side` beside. */
static inline int ImpStuckSurfaceOk(float along, float beside, float back, float ahead, float side)
{
    return along >= -back && along <= ahead && beside >= 0.0f && beside <= side;
}
/* 0.1.49: how far (m) a point `lever` metres from a parent is thrown when the parent's pose goes from A to B (16 floats each:
 * rows x, y, z, then the position): the parent's own move plus its largest axis turn (radians, the chord) times the lever.
 * Why a spear 30 m from the pack that carries it shakes by decimetres when the pack's pose is a frame old. */
static inline float ImpPoseShake(const float A[16], const float B[16], float lever, float* move, float* turn)
{
    float m = 0.0f, tmax = 0.0f;
    for (int j = 0; j < 3; j++) m += (B[12 + j] - A[12 + j]) * (B[12 + j] - A[12 + j]);
    m = sqrtf(m);
    for (int k = 0; k < 3; k++)
    {
        float la = 0.0f, lb = 0.0f, d = 0.0f;
        for (int j = 0; j < 3; j++) { la += A[4 * k + j] * A[4 * k + j]; lb += B[4 * k + j] * B[4 * k + j]; }
        la = sqrtf(la); lb = sqrtf(lb);
        if (!(la > 1e-6f) || !(lb > 1e-6f)) continue;
        for (int j = 0; j < 3; j++) { float e = B[4 * k + j] / lb - A[4 * k + j] / la; d += e * e; }
        d = sqrtf(d);
        if (d > tmax) tmax = d;
    }
    if (move != NULL) *move = m;
    if (turn != NULL) *turn = tmax;
    return m + tmax * (lever > 0.0f ? lever : 0.0f);
}
/* ---- 0.1.49 our own trail (user 12-08: "C normal, B full"). The dart flies 2000 m/s: it is at the target within a frame, so
 * the game's flight effect and muzzle flash show for one frame. Our own effect instances are placed along the line from the
 * muzzle to the hit and fired in a few bursts.
 * How many instances a line of `len` metres gets: one every `step` metres at least, `n_max` at most, over `max_len` at most. */
static inline int ImpTrailCount(float len, float max_len, float step, int n_max)
{
    if (!(len > 0.0f) || !(step > 0.0f) || n_max <= 0) return 0;
    if (len > max_len) len = max_len;
    int n = (int)(len / step);
    return n < 1 ? 1 : n > n_max ? n_max : n;
}
/* The share (0..1) of the instances burst `k` of `bursts` fires: all in the first, fewer each time, never none. */
static inline float ImpTrailShare(int k, int bursts)
{
    if (bursts <= 0 || k < 0 || k >= bursts) return 0.0f;
    return 1.0f - (float)k / (float)bursts;
}
/* Instance i of n on the line `from` -> `to`, `jitter` (0..1) of a step further on, the line cut at `max_len` metres, rolled
 * `roll` radians about the line: the engine's effect pose (16 floats: rows right, forward = along the line, up, position;
 * +3/+7/+11 are 0, +15 is 1). 0 when the line has no length or the numbers are none. */
static inline int ImpTrailPose(const float from[3], const float to[3], int i, int n, float jitter, float max_len, float roll, float out[16])
{
    float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]}, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(len > 1e-3f) || !(len < 1e6f) || n <= 0 || i < 0 || i >= n || !isfinite(roll) || !(max_len > 0.0f)) return 0;
    for (int j = 0; j < 3; j++) d[j] /= len;
    if (len > max_len) len = max_len;
    if (!(jitter >= 0.0f)) jitter = 0.0f;
    if (jitter > 1.0f) jitter = 1.0f;
    float f = ((float)i + jitter) / (float)n, r[3] = {d[1], -d[0], 0.0f}, rl = sqrtf(r[0] * r[0] + r[1] * r[1]);
    if (rl < 1e-6f) { r[0] = 1.0f; r[1] = 0.0f; rl = 1.0f; }   /* review 0.1.49: only a line that is upright to a millionth: 1e-3 left the frame a little askew */
    r[0] /= rl; r[1] /= rl;
    float u[3] = {r[1] * d[2] - r[2] * d[1], r[2] * d[0] - r[0] * d[2], r[0] * d[1] - r[1] * d[0]}, c = cosf(roll), s = sinf(roll);
    for (int j = 0; j < 3; j++)
    {
        out[j] = r[j] * c + u[j] * s; out[4 + j] = d[j]; out[8 + j] = u[j] * c - r[j] * s;
        out[12 + j] = from[j] + d[j] * len * f;
    }
    out[3] = out[7] = out[11] = 0.0f; out[15] = 1.0f;
    return 1;
}
/* 0.1.51 (play 12-09: "particles on the shot are too much, blinding in fact"): the trail's line starts `skip` metres along
 * `from` -> `to`, so none of it bursts in the shooter's face. 1: `out` is that point and *left (may be NULL) the length that is
 * left; 0: the line is not more than `skip` + 1 m long (no line then) or the numbers are none. `out` may be `from`. */
static inline int ImpTrailStart(const float from[3], const float to[3], float skip, float out[3], float* left)
{
    float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]}, len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!isfinite(from[0]) || !isfinite(from[1]) || !isfinite(from[2]) || !isfinite(len) || !(skip >= 0.0f) || !(len > skip + 1.0f) || !(len < 1e6f)) return 0;
    float o[3] = {from[0] + d[0] / len * skip, from[1] + d[1] / len * skip, from[2] + d[2] / len * skip};
    out[0] = o[0]; out[1] = o[1]; out[2] = o[2];
    if (left != NULL) *left = len - skip;
    return 1;
}
/* 0.1.51 (play 12-09: after the overload "backpack and gun stay intact"): what to do with a thing that blew, `t` seconds
 * after the blast: 0 wait, 1 take it out of the game now, -1 leave it (still carried after `quit` seconds: its carrier lived).
 * Never taken while it is carried, and never before `wait` seconds (the blast's drop has to show first). */
static inline int ImpWreckStep(float t, int carried, float wait, float quit)
{
    if (!(t >= 0.0f) || !(wait >= 0.0f) || !(quit >= wait)) return -1;   /* no numbers: nothing is taken */
    if (t < wait) return 0;
    if (!carried) return 1;
    return t >= quit ? -1 : 0;
}
/* ---- 0.1.50 (user 12-08: "Build it now"): the stuck spear as a unit of its own (cookie/impaler/rod, the reload's rod), not a
 * node of the pack. F is the spear's frame as ImpStuckFrame makes it (x, y, z axes, then the pivot: the pack rod's node frame,
 * the rod along z with its tip at z = -tip). The rod unit holds the same rod along its +y (tip at +y), its axis `drop` metres
 * below its origin on its z, its origin `back` metres behind the pivot on the rod's axis (build_gun.py: R, ROD_DROP, c).
 * So a point (px, py, pz) of the rod's node frame is (px, back - pz, py - drop) in the unit. Out: the unit root's local pose
 * (16 floats: x, y, z axes, position, scale 1, 0) and the engine's 4x4 of the same (rows x, y, z, position; the 4th column
 * 0, 0, 0, 1); either may be NULL. 0 when a number is none. */
static inline int ImpSpearRoot(const float F[12], float back, float drop, float local[16], float world[16])
{
    for (int i = 0; i < 12; i++) if (!isfinite(F[i])) return 0;
    if (!isfinite(back) || !isfinite(drop)) return 0;
    float a[4][3];
    for (int j = 0; j < 3; j++)
    {
        a[0][j] = F[j]; a[1][j] = -F[6 + j]; a[2][j] = F[3 + j];
        a[3][j] = F[9 + j] + back * F[6 + j] + drop * F[3 + j];
    }
    if (local != NULL)
    {
        for (int v = 0; v < 4; v++) for (int j = 0; j < 3; j++) local[3 * v + j] = a[v][j];
        local[12] = local[13] = local[14] = 1.0f; local[15] = 0.0f;
    }
    if (world != NULL)
        for (int v = 0; v < 4; v++) { for (int j = 0; j < 3; j++) world[4 * v + j] = a[v][j]; world[4 * v + 3] = v == 3 ? 1.0f : 0.0f; }
    return 1;
}

/* ---- 0.1.53 (play 12-09 of 0.1.52: "some issues with the darts shot at shallow angles on the ground", the photo: the spear lay
 * flat on the grass): the spear is laid along the shot's line, so a near-level shot lays it flat. Here its line is tipped down to
 * at least min_dip degrees below level (its heading kept), turned about where it went in (hit + push along the shot's line),
 * its tip depth past that point as before. *was (may be NULL): the shot line's own angle below level, degrees. min_dip <= 0, or
 * a line already steep enough: the same frame as ImpStuckFrame(from, hit, push + depth, tip). A line straight up keeps itself. */
static inline int ImpStuckFrameDip(const float from[3], const float hit[3], float push, float depth, float tip, float min_dip, float out[12], float* was)
{
    float d[3] = {hit[0] - from[0], hit[1] - from[1], hit[2] - from[2]};
    float l2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    if (!(l2 > 1e-6f && l2 < 1e8f) || !isfinite(push)) return 0;   /* also false for NaN */
    float il = 1.0f / sqrtf(l2);
    for (int k = 0; k < 3; k++) d[k] *= il;
    float s = -d[2];
    if (s > 1.0f) s = 1.0f;
    if (s < -1.0f) s = -1.0f;
    float own = asinf(s) * 57.2957795f;
    if (was != NULL) *was = own;
    float e[3] = {hit[0] + d[0] * push, hit[1] + d[1] * push, hit[2] + d[2] * push};
    float hl = sqrtf(d[0] * d[0] + d[1] * d[1]);
    if (min_dip > 0.0f && min_dip < 90.0f && hl > 1e-3f && own < min_dip)
    {
        float a = min_dip / 57.2957795f, c = cosf(a) / hl;
        d[0] *= c; d[1] *= c; d[2] = -sinf(a);
    }
    float f[3] = {e[0] - d[0], e[1] - d[1], e[2] - d[2]};
    return ImpStuckFrame(f, e, depth, tip, out);
}
/* ---- 0.1.53 the charge arcs between the rails: ms until the next arc for a charge held t s; 0 = none (not charging, or before
 * from_s). from_s -> full_s: slow_ms shrinking evenly to fast_ms; full_s -> over_s: fast_ms; from over_s on: wild_ms. */
static inline unsigned ImpChargeArcGap(float t, float from_s, float full_s, float over_s, unsigned slow_ms, unsigned fast_ms, unsigned wild_ms)
{
    if (!isfinite(t) || !(t > 0.0f) || !(t >= from_s)) return 0u;
    if (t >= over_s) return wild_ms;
    if (t >= full_s || !(full_s > from_s)) return fast_ms;
    float f = (t - from_s) / (full_s - from_s);
    return (unsigned)((float)slow_ms + ((float)fast_ms - (float)slow_ms) * f + 0.5f);
}
/* ---- 0.1.56 the charge bolts (user 12-11: "custom effect, just some visual blue lightning arcs, no flashes"; R3 busy ladder):
 * one bolt set's flicker. Called with the time `now` (ms): gap_ms 0 (not charging) hides it at once. Otherwise the first call
 * waits 0..gap_ms-1 ms (the sets do not light together), then it shows for on_min..on_min+on_span-1 ms at a new place (dy in
 * -dy_max..dy_max along the slit; rot bit 0 = the far side, 1 time in `far_n`; bit 1 = upside down, half the time), then stays
 * dark for 30..99 % of gap_ms, and so on. Returns 1 when the set was shown, moved or hidden. */
typedef struct { uint64_t until; int on, armed, rot; float dy; } ImpBolt;
static inline uint32_t ImpRand(uint32_t* s)
{
    uint32_t x = *s ? *s : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5; *s = x; return x;
}
static inline int ImpBoltStep(ImpBolt* b, uint64_t now, unsigned gap_ms, uint32_t* rng, float dy_max, unsigned on_min, unsigned on_span, unsigned far_n)
{
    if (gap_ms == 0u) { int was = b->on; b->on = 0; b->armed = 0; b->until = 0; return was; }
    if (!b->armed) { b->armed = 1; b->on = 0; b->until = now + ImpRand(rng) % gap_ms; return 0; }
    if (now < b->until) return 0;
    if (b->on) { b->on = 0; b->until = now + (uint64_t)gap_ms * (30u + ImpRand(rng) % 70u) / 100u; return 1; }
    b->on = 1; b->until = now + on_min + (on_span ? ImpRand(rng) % on_span : 0u);
    b->dy = dy_max * ((float)(ImpRand(rng) % 20001u) / 10000.0f - 1.0f);
    b->rot = ((far_n && ImpRand(rng) % far_n == 0u) ? 1 : 0) | ((ImpRand(rng) & 1u) ? 2 : 0);
    return 1;
}
/* ---- 0.1.57 did a shot leave because the hold ran into the limit (the game then fires or blows, as it likes)? `held` is the
 * last hold seen, up to a frame or two short of the real one. */
static inline int ImpLimitShot(float held, float limit)
{
    return limit > 0.0f && isfinite(held) && held >= limit - 0.025f;
}
/* 0.1.57 the pack that blew and stayed on a living back: 1 = take it now (off the back for need_s without a break). */
static inline int ImpOffBack(float* off_s, int carried, float dt, float need_s)
{
    *off_s = carried ? 0.0f : *off_s + (dt > 0.1f ? 0.1f : dt > 0.0f ? dt : 0.0f);
    return *off_s >= need_s;
}
/* ---- 0.1.59 the cable while the gun is holstered (play 12-12: "cable doesnt stay connected when hostering the weapon"). The
 * pack's frame: x side (the port on -x), y back (-y toward the chest), z up. Holstered, the gun hangs barrel up behind the pack's
 * +x edge (the body's "support" joint; the 12-04 capture puts the socket at 0.26 0.21 -0.35, the logs of 12-11/12 catch it on its
 * way at 0.12..0.23 0.21..0.32 -0.42..-0.57). How far the socket is in that place, 0..1: behind the back plate and below the
 * port's height; in the hands it is in front of it or above. No state: the same on every machine. */
static inline float ImpSmooth01(float v) { return !(v > 0.0f) ? 0.0f : v >= 1.0f ? 1.0f : v * v * (3.0f - 2.0f * v); }
static inline float ImpCabStowW(const float so[3])
{
    return ImpSmooth01((so[1] - 0.04f) / 0.10f) * ImpSmooth01((0.02f - so[2]) / 0.15f);
}
/* The band's points 0..ns: out of the port (p0, way d0), down round the pack's lower corner on that side, slack below its back, and
 * in along the plug's way (p1, way dy; dz: the plug's way into the socket, so -dz is off the gun's face). */
#define IMP_STOW_HALF 0.18f          /* the pack: half width, ... */
#define IMP_STOW_BACK 0.182f         /* ... its back face, ... */
#define IMP_STOW_LOW (-0.196f)       /* ... its underside (build/imppack_export.npz) */
static inline void ImpCabStowCurve(const float p0[3], const float d0[3], const float p1[3], const float dy[3], const float dz[3], int ns, float (*out)[3])
{
    float K[5][3], T[5][3], low = (p0[2] < IMP_STOW_LOW ? p0[2] : IMP_STOW_LOW);
    for (int k = 0; k < 3; k++)
    {
        K[0][k] = p0[k]; K[4][k] = p1[k];
        K[3][k] = p1[k] - 0.15f * dy[k] - 0.035f * dz[k];              /* off the gun's edge, clear of its face */
    }
    K[3][2] -= 0.0f;
    K[1][0] = -IMP_STOW_HALF - 0.075f; K[1][1] = p0[1] + 0.06f; K[1][2] = low - 0.03f;
    K[2][0] = K[1][0] + 0.40f * (K[3][0] - K[1][0]); K[2][1] = IMP_STOW_BACK + 0.03f; K[2][2] = (K[3][2] < low ? K[3][2] : low) - 0.02f;
    if (K[3][1] > K[2][1]) K[2][1] = 0.5f * (K[2][1] + K[3][1]);
    for (int i = 1; i < 4; i++) for (int k = 0; k < 3; k++) T[i][k] = 0.5f * (K[i + 1][k] - K[i - 1][k]);
    float a = 0.0f, b = 0.0f;
    for (int k = 0; k < 3; k++) { a += (K[1][k] - K[0][k]) * (K[1][k] - K[0][k]); b += (K[4][k] - K[3][k]) * (K[4][k] - K[3][k]); }
    a = 0.9f * sqrtf(a); b = 0.8f * sqrtf(b);
    for (int k = 0; k < 3; k++) { T[0][k] = a * d0[k]; T[4][k] = b * dy[k]; }
    for (int i = 0; i <= ns; i++)
    {
        float g = 4.0f * (float)i / (float)ns; int s = (int)g; if (s > 3) s = 3;
        float t = g - (float)s, t2 = t * t, t3 = t2 * t;
        for (int k = 0; k < 3; k++)
            out[i][k] = K[s][k] * (2 * t3 - 3 * t2 + 1) + T[s][k] * (t3 - 2 * t2 + t) + K[s + 1][k] * (-2 * t3 + 3 * t2) + T[s + 1][k] * (t3 - t2);
    }
}

/* ---- 0.1.59 the spear's place from the surface itself (play 12-12: "rework on the embedded spear head when shooting"; photo
 * shot-025: the whole spear, its head too, lay along a rock's face). The game sets the dart's blast off 0.25 m off the surface
 * along the surface's own normal (12-12: the hits whose place is known are all 0.250 m from it), so no push along the shot's line
 * can find the surface. The game's raycast gives it: s the point of the surface nearest the blast, n its normal. The spear goes in
 * at s along the shot's way d (a unit vector), turned toward the surface until it meets it at min_deg at least, its tip depth
 * metres along its own line past s. out: as ImpStuckFrame. *was (may be NULL): the shot's own angle to the surface. 0: no numbers. */
static inline int ImpStuckFrameSurf(const float d[3], const float s[3], const float n[3], float depth, float tip, float min_deg, float out[12], float* was)
{
    float dl = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]), nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    for (int k = 0; k < 3; k++) if (!isfinite(s[k])) return 0;
    if (!(dl > 1e-4f && dl < 1e4f) || !(nl > 0.5f && nl < 2.0f)) return 0;       /* also false for NaN */
    float u[3], m[3], c = 0.0f;
    for (int k = 0; k < 3; k++) { u[k] = d[k] / dl; m[k] = n[k] / nl; c -= u[k] * m[k]; }
    if (c < 0.0f) { c = -c; for (int k = 0; k < 3; k++) m[k] = -m[k]; }          /* a normal pointing away from the shot: its other side */
    if (c > 1.0f) c = 1.0f;
    if (was != NULL) *was = asinf(c) * 57.2957795f;
    float a = min_deg / 57.2957795f;
    if (min_deg > 0.0f && min_deg < 90.0f && c < sinf(a))
    {
        float p[3], pl = 0.0f;                                                   /* the way along the surface */
        for (int k = 0; k < 3; k++) { p[k] = u[k] + c * m[k]; pl += p[k] * p[k]; }
        pl = sqrtf(pl);
        if (!(pl > 1e-4f)) return 0;
        for (int k = 0; k < 3; k++) u[k] = p[k] / pl * cosf(a) - m[k] * sinf(a);
    }
    float f[3] = {s[0] - u[0], s[1] - u[1], s[2] - u[2]};
    return ImpStuckFrame(f, s, depth, tip, out);
}
/* The nearest surface round a point: the directions to cast (the shot's way first, then down, level and slanted ways). */
#define IMP_SURF_DIRS 27
static inline void ImpSurfDir(int i, const float d[3], float out[3])
{
    if (i <= 0 || i >= IMP_SURF_DIRS) { for (int k = 0; k < 3; k++) out[k] = d[k]; return; }
    int c = i - 1; if (c >= 13) c++;                                              /* 26 of a 3 x 3 x 3 block's 27, not its middle */
    float v[3] = {(float)(c % 3 - 1), (float)((c / 3) % 3 - 1), (float)(c / 9 - 1)}, l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    for (int k = 0; k < 3; k++) out[k] = v[k] / l;
}
/* How unlikely a face found by a cast (way v, normal n, dist metres from the blast) is the one the dart hit: its plane should lie `off`
 * from the blast, facing the shot. *plane: that distance. Smaller is better. */
static inline float ImpSurfScore(const float d[3], const float v[3], const float n[3], float dist, float off, float* plane)
{
    float vn = 0.0f, dn = 0.0f;
    for (int k = 0; k < 3; k++) { vn += v[k] * n[k]; dn += d[k] * n[k]; }
    float p = dist * fabsf(vn);
    if (plane != NULL) *plane = p;
    if (!isfinite(p)) return 1e9f;
    return fabsf(p - off) + (dn > 0.02f ? 0.5f : 0.0f) + 0.1f * dist;
}
/* 0.1.67: the charge record's words that start a sound or a shake of the Epoch's (game.dll 0x73C8F0 the charge's update, 0x7406A0 the
 * trigger's), by place. Until 0.1.66 they were picked by "does not look like a number": +0x84 (c56f8995) reads as -3832.6 and was left,
 * so past 3.0 s of a hold the Epoch's own full-charge sound still started, and was cut at the release. The game asks nowhere whose gun
 * it is there. +0xC4 (6d8a2bf2): the trigger pulled while the gun may not fire. */
#define IMP_CHARGE_MUTE_N 11
static const uint8_t kImpChargeMute[IMP_CHARGE_MUTE_N] = {0x78, 0x7C, 0x80, 0x84, 0x88, 0x8C, 0x90, 0xA8, 0xAC, 0xB0, 0xC4};
/* ---- 0.1.68 (user 12-27: "when overload is selected the backpack bar should blink red. going fully red when click is held") ----
 * The pack's old red cell (its glow material's red, hidden since the 0.1.30 screen) is stretched over the whole screen and put just in
 * front of it: the screen's own picture has yellow and white in it, so no fill makes it all red. 1: the red is on.
 * t: seconds since OVERLOAD was picked (it starts lit); holding: fire is held for it. */
static inline int ImpOverRed(int picked, int holding, float t, float period) { return holding ? 1 : picked && fmodf(t < 0.0f ? 0.0f : t, period) < 0.5f * period; }
/* metres, in the pack's frame (y out of its back): the screen and the red cell at rest, as built (build_backpack.py, imppack_export.npz) */
#define IMP_RED_SCREEN_LO -0.030f
#define IMP_RED_SCREEN_HI 0.244f
#define IMP_RED_SCREEN_Y 0.1695f
#define IMP_RED_CELL_LO 0.2033f
#define IMP_RED_CELL_HI 0.2440f
#define IMP_RED_CELL_FRONT 0.1685f
#define IMP_RED_PROUD 0.0015f             /* the red's face is this far in front of the screen */
static inline void ImpRedPose(const float rest[16], float out[16])
{
    for (int i = 0; i < 16; i++) out[i] = rest[i];
    out[10] += IMP_RED_SCREEN_Y + IMP_RED_PROUD - IMP_RED_CELL_FRONT;
    out[11] += 0.5f * (IMP_RED_SCREEN_LO + IMP_RED_SCREEN_HI) - 0.5f * (IMP_RED_CELL_LO + IMP_RED_CELL_HI);
    out[12] = out[13] = 1.0f; out[14] = (IMP_RED_SCREEN_HI - IMP_RED_SCREEN_LO) / (IMP_RED_CELL_HI - IMP_RED_CELL_LO);
}
