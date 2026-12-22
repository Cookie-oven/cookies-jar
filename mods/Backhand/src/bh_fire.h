/* B/MLS-6 Backhand: the rockets. Included by bh_drive.h after bh_eyes.h.
 *
 *   game thread   BhFire: while the pod points where it should, the line is clear of teammates and the enemy still needs some, one rocket after
 *                 another leaves its own tube: the loader's spawn_projectile, or, when you joined a friend, the host's (bh_net.h), one off the pack's
 *                 count, and the tube named to the render step, which empties it and kicks the pod.
 *                 BhPool: our rockets in the game's projectile pool. Each is turned to its enemy every update (the Hydra's way: its velocity
 *                 is written, the length kept); if that enemy dies it takes the nearest other one around.
 *   render step   BhPodTell: where the pod is in the world, which tubes are full, whether it is on its aim.
 * Own rocket, damage and blast rows (copies of the Rocket Sentry's with fixed numbers): no other weapon is touched. */
#ifndef BH_FIRE_H
#define BH_FIRE_H
#include "bh_sound.h"

typedef struct { uint32_t pack, ent; int on; unsigned full; float axis[3][3], at[3]; ULONGLONG when; } BhTell;      /* axis: the pod's right, ahead, up */
typedef struct { BhTarget t; int have, fill; ULONGLONG when; } BhOrder;      /* what to point at; fill: nothing to do, fill up */
static BhTell g_bhTell;                     /* render step -> game thread, under g_bhLock */
static BhOrder g_bhOrder;                   /* game thread -> render step, under g_bhLock */
/* Tubes that fired: bits 63-32 the pack, 31-16 its count after it, 5-0 the tubes. The render step takes the word whole. */
static volatile LONG64 g_bhShot;
static uint32_t g_bhRocket, g_bhBoom;       /* our projectile and blast types; 0: none, it does not fire */
#include "bh_net.h"

/* ---- flight, plain maths ---- */
#define BH_PI 3.14159265f
static float bhLen(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
/* Turns v towards `to` by at most `angle` radians, keeping its length. */
static void BhTurn(float v[3], const float to[3], float angle)
{
    float speed = bhLen(v), far_ = bhLen(to), a[3], b[3], side[3], c = 0, l;
    if (!(speed > 1e-3f) || !(far_ > 1e-3f) || !(angle > 0) || !isfinite(speed) || !isfinite(far_)) return;
    for (int k = 0; k < 3; k++) { a[k] = v[k] / speed; b[k] = to[k] / far_; c += a[k] * b[k]; }
    c = bhClamp(c, -1, 1);
    if (angle >= acosf(c)) { for (int k = 0; k < 3; k++) v[k] = b[k] * speed; return; }
    for (int k = 0; k < 3; k++) side[k] = b[k] - a[k] * c;                   /* the part of `to` across the flight */
    if ((l = bhLen(side)) < 1e-3f) { side[0] = -a[1]; side[1] = a[0]; side[2] = 0; if ((l = bhLen(side)) < 1e-3f) { side[0] = 1; side[1] = side[2] = 0; l = 1; } }      /* straight behind it: round by the side, level */
    for (int k = 0; k < 3; k++) v[k] = (a[k] * cosf(angle) + side[k] / l * sinf(angle)) * speed;
}
/* How fast a rocket turns after a time in the air, degrees a second: harder the longer it takes, so that it never circles an enemy. */
static float BhTurnRate(float t) { return BH_ROCKET_TURN * (t > 1.0f ? t < 3.0f ? t : 3.0f : 1.0f); }

/* ---- the projectile pool (hydra.c's offsets, proven in play on build 25480438) ---- */
#define PS_RUNNING 0x28u
#define PS_COUNTER 0x30u                    /* shots so far; a shot's slot is its number & 0x7FF */
#define PS_FLAGS 0x203Cu                    /* u16 a slot: bit 1 in flight, bit 0 ended */
#define PS_FLIGHT 0x3040u                   /* 0x70 a slot: 0-2 place, 3-5 velocity, 12 metres flown */
#define PS_TYPE 0xE5040u
#define PS_SLOTS 2048u
#define BH_AIR 64                           /* everybody's */
typedef struct { int slot; uint32_t type, mate, ent; BhTarget t; float flown, age, last, at[3], way[3]; int turned, hopped; } BhRocket;      /* slot -1: asked for, not seen in the pool yet; -2: just ended. mate: the teammate whose it is, 0 yours */
static BhRocket g_bhAir[BH_AIR]; static int g_bhAirN;
static struct { uintptr_t sys; uint32_t counter; int held, lines; long hits, lost; } g_pool;
static int BhMineInAir(void) { int n = 0; for (int i = 0; i < g_bhAirN; i++) n += g_bhAir[i].mate == 0; return n; }
static void BhAirAdd(const BhTarget* t, const float at[3], const float way[3], uint32_t mate, uint32_t type)
{
    if (g_bhAirN >= BH_AIR) return;
    BhRocket* r = &g_bhAir[g_bhAirN++]; memset(r, 0, sizeof *r); r->slot = -1; r->type = type; r->mate = mate; r->t = *t; r->ent = t->ent; memcpy(r->at, at, 12); memcpy(r->way, way, 12);
}
/* Rockets on their way to it, a teammate's too */
static int BhFlying(uint32_t ent) { int n = 0; for (int i = 0; i < g_bhAirN; i++) n += g_bhAir[i].ent == ent; return n; }
/* What each enemy has had, so that one that will not die does not empty the pack. clock: seconds since its last one. */
static struct { uint32_t ent; int sent; float since; } g_bhHad[32];
static uint32_t g_bhMe;                     /* your Helldiver, kept while it does not read for a moment */
static int g_bhSafe;                        /* our own blasts are kept off you: without that nothing is fired */
static void BhHadClock(float dt) { for (int i = 0; i < 32; i++) if (g_bhHad[i].ent && (g_bhHad[i].since += dt) > BH_GIVE_UP_S) g_bhHad[i].ent = 0; }
static void BhHadOne(uint32_t ent)
{
    int k = 0;
    for (int i = 0; i < 32; i++) { if (g_bhHad[i].ent == ent) { g_bhHad[i].sent++; g_bhHad[i].since = 0; return; } if (g_bhHad[k].ent && (!g_bhHad[i].ent || g_bhHad[i].since > g_bhHad[k].since)) k = i; }
    g_bhHad[k].ent = ent; g_bhHad[k].sent = 1; g_bhHad[k].since = 0;
}
static int BhHopeless(uint32_t ent, int wants) { for (int i = 0; i < 32; i++) if (g_bhHad[i].ent == ent) return g_bhHad[i].sent >= BH_GIVE_UP * wants; return 0; }
static void BhAirDrop(int i) { g_bhAir[i] = g_bhAir[--g_bhAirN]; }
/* Its enemy is gone: the nearest other one of the last look, not too far off its way and not beside a teammate. */
static float g_bhRescan;                    /* seconds until the enemies may be looked up again for a teammate's rocket */
static int BhNextFor(BhRocket* r)
{
    int best = -1; float bd = BH_HOP, v = bhLen(r->way), you[3]; BhTarget t; ULONGLONG at;
    if (r->mate)                                                             /* a teammate's: near them, not you; your own eyes may be shut */
    {
        if (!BhFeet(r->mate, you)) return 0;
        if (g_bhLockN == 0 && g_eye.good < BH_EYE_SETTLE && g_bhRescan <= 0) { int n = BhScan(r->at, BH_HOP); g_bhRescan = 0.1f; g_bhCandN = n > 0 ? n : 0; }
    }
    else
    {
    AcquireSRWLockShared(&g_bhLock); memcpy(you, g_bhPackPose.t, 12); at = g_bhPackAt; ReleaseSRWLockShared(&g_bhLock);
    if (g_bhLockN == 0 && g_eye.good < BH_EYE_SETTLE) return 0;              /* its eyes are shut: what it saw last is old */
    if (at == 0 || GetTickCount64() - at > 500) return 0;                    /* where you stand is not known */
    }
    BhFriends(r->mate ? r->mate : g_bhMe);
    for (int i = 0; i < g_bhCandN; i++)
    {
        BhCand* c = &g_bhCands[i]; ApXf root; uintptr_t unit = BhUnitOf(c->ref);
        if (c->ent == r->ent || !BhNodeWorld(unit, 0, &root) || BhDist(root.t, you) < BH_NEAR_YOU) continue;
        memcpy(c->pos, root.t, 12);                                          /* where it is now, not at the last look */
        float to[3] = {c->pos[0] - r->at[0], c->pos[1] - r->at[1], c->pos[2] + 1.0f - r->at[2]}, d = bhLen(to);
        float ahead = v > 1 && d > 0.1f ? (to[0] * r->way[0] + to[1] * r->way[1] + to[2] * r->way[2]) / (v * d) : 0;
        if (!(d < bd) || ahead < -0.2f || BhFriendBeside(c->pos) || !BhEntityAlive(c->ent)) continue;
        bd = d; best = i;
    }
    if (r->mate) BhFriends(g_bhMe);                                          /* yours again, for your own trigger */
    if (best < 0) return 0;
    memset(&t, 0, sizeof t); t.ent = g_bhCands[best].ent; t.ref = g_bhCands[best].ref; t.unit = BhUnitOf(t.ref); t.graph = t.unit ? BhGraphOf(t.unit) : 0;
    if (!t.graph) return 0;
    BhMiddle(t.ref, t.off, &t.size);
    r->t = t; r->ent = t.ent; r->hopped++;
    return 1;
}
static void BhPool(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod); uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(mod); uint8_t running = 0; uint32_t counter = 0;
    if (sys == 0 || !BhRd(sys + PS_RUNNING, &running, 1) || running != 1 || !BhRd(sys + PS_COUNTER, &counter, 4)) { g_pool.held = 0; g_bhAirN = 0; return; }
    if (!g_pool.held || g_pool.sys != sys) { g_pool.sys = sys; g_pool.counter = counter; g_pool.held = 1; g_bhAirN = 0; return; }
    if (!(dt > 0 && dt < 1.0f)) dt = 1.0f / 60.0f;
    if (g_bhRescan > 0) g_bhRescan -= dt;
    uint32_t n = counter - g_pool.counter, from = g_pool.counter; g_pool.counter = counter;
    if (n > PS_SLOTS) n = 0;
    if (n > 256) { from += n - 256; n = 256; }
    for (uint32_t i = 0; i < n && g_bhAirN > 0; i++)                         /* new shots: each takes the place asked for that it left from */
    {
        int slot = (int)((from + i) & (PS_SLOTS - 1)), k = -1; uint32_t type = 0; float f[14], near_ = 12.0f + BH_ROCKET_SPEED * dt;
        if (!BhRd(sys + PS_TYPE + (uintptr_t)slot * 4u, &type, 4) || type == 0 || (type != g_bhRocket && type != g_bhGhost) || !BhRd(sys + PS_FLIGHT + (uintptr_t)slot * 0x70u, f, sizeof f) || !BhFinite(f, 6)) continue;
        for (int j = 0; j < g_bhAirN; j++) if (g_bhAir[j].slot == -1 && g_bhAir[j].type == type) { float d = BhDist(g_bhAir[j].at, f); if (d < near_) { near_ = d; k = j; } }
        if (k < 0) continue;
        BhRocket* r = &g_bhAir[k]; r->slot = slot; r->flown = f[12]; r->age = 0; memcpy(r->at, f, 12); memcpy(r->way, f + 3, 12);
        if (g_pool.lines++ < 12) hf->log(mod, "rocket: %sin the air (slot %d), %.0f m/s, for %08x", r->mate ? "a teammate's " : "", slot, (double)bhLen(f + 3), r->ent);
    }
    for (int i = 0; i < g_bhAirN;)
    {
        BhRocket* r = &g_bhAir[i]; uintptr_t flight = sys + PS_FLIGHT + (uintptr_t)r->slot * 0x70u; uint32_t type = 0; uint16_t flags = 0; float f[14], aim[3];
        r->age += dt;
        if (r->slot == -2) { if (r->age > BH_LANDED_S) BhAirDrop(i); else i++; continue; }        /* still counts as on its way: the game takes a moment to let an enemy die */
        if (r->slot < 0) { if (r->age > 2.0f) { if (g_pool.lines++ < 60) hf->log(mod, "rocket: one asked for never showed up"); BhAirDrop(i); } else i++; continue; }
        if (!BhRd(sys + PS_TYPE + (uintptr_t)r->slot * 4u, &type, 4) || type != r->type || !BhRd(sys + PS_FLAGS + (uintptr_t)r->slot * 2u, &flags, 2) || !(flags & 2) || (flags & 1) ||
            !BhRd(flight, f, sizeof f) || !BhFinite(f, 6) || !isfinite(f[12]) || f[12] < r->flown || r->age > BH_ROCKET_LIFE)
        {
            int old = r->age > BH_ROCKET_LIFE, hit = !old && r->last > 0 && r->last < 6.0f; g_pool.hits += hit; g_pool.lost += !hit;
            if (g_pool.lines++ < 160) hf->log(mod, "rocket: %s after %.2f s, %.0f m flown, last seen %.1f m from %08x, turned %d times%s; so far %ld at their enemy, %ld not", old ? "given up" : "ended",
                (double)r->age, (double)r->flown, (double)r->last, r->ent, r->turned, r->hopped ? ", changed its enemy on the way" : "", g_pool.hits, g_pool.lost);
            r->slot = -2; r->age = 0; i++; continue;
        }
        r->flown = f[12]; memcpy(r->at, f, 12); memcpy(r->way, f + 3, 12); r->last = -1;
        if (!BhEntityAlive(r->ent) || !BhTargetPoint(&r->t, aim)) { BhNextFor(r); i++; continue; }      /* steered from the next update on; nobody else: it flies on straight */
        float to[3] = {aim[0] - f[0], aim[1] - f[1], aim[2] - f[2]}, v[3] = {f[3], f[4], f[5]}; r->last = bhLen(to);
        if (f[12] >= BH_ROCKET_ARM && bhLen(v) > 1.0f) { BhTurn(v, to, BhTurnRate(r->age) * BH_RAD * dt); if (BhFinite(v, 3) && hf->write(flight + 0x0Cu, v, 12) == 0) r->turned++; }
        i++;
    }
}

/* ---- our rockets spare you and your teammates ---- */
#define BH_SEATS 3                          /* the other players */
static uint32_t g_bhPals[BH_SEATS];         /* their Helldivers, while in co-op */
static struct { float at[3]; ULONGLONG when; } g_bhBlasts[12]; static int g_bhBlastAt;
static void BhOnBlast(HfMod* mod, const HfExplosionEvent* e, void* user)
{
    (void)mod; (void)user;
    if (e == NULL || e->type == 0 || (e->type != g_bhBoom && e->type != g_bhGhostBoom)) return;
    memcpy(g_bhBlasts[g_bhBlastAt].at, e->position, 12); g_bhBlasts[g_bhBlastAt].when = GetTickCount64(); g_bhBlastAt = (g_bhBlastAt + 1) % 12;
}
static void BhOnHurt(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    static int lines; ULONGLONG now = GetTickCount64(); int diver; (void)user;
    if (e == NULL || e->damage.target == 0 || (e->damage.kind != 4u && e->damage.kind != 0)) return;      /* 4: an explosion, 0: a projectile */
    diver = e->damage.target == g_bhMe; for (int i = 0; i < BH_SEATS; i++) diver |= e->damage.target == g_bhPals[i];
    if (!diver) return;
    if (e->damage.kind == 0)                                                 /* one of our rockets itself, flown into a Helldiver: one is right there and the number is ours */
    {
        if (e->damage.amount != BH_DAMAGE && e->damage.amount != BH_DURABLE) return;
        for (int i = 0; i < g_bhAirN; i++) if (BhDist(g_bhAir[i].at, e->damage.position) < 3.0f)
        { e->cancel = 1; if (lines++ < 20) HF_API(mod)->log(mod, "safety: our own rocket spares %s", e->damage.target == g_bhMe ? "you" : "a teammate"); return; }
        return;
    }
    if (e->damage.amount < 0 || e->damage.amount > BH_BLAST) return;         /* more than ours can do: somebody else's blast */
    for (int i = 0; i < 12; i++) if (g_bhBlasts[i].when && now - g_bhBlasts[i].when <= BH_SAFE_MS && BhDist(g_bhBlasts[i].at, e->damage.position) <= BH_BLAST_OUTER + 2.0f)
    { e->cancel = 1; if (lines++ < 20) HF_API(mod)->log(mod, "safety: our own blast spares %s (%d damage)", e->damage.target == g_bhMe ? "you" : "a teammate", e->damage.amount); return; }
}

/* ---- the render step's part ---- */
static void BhPodTell(uint32_t pack, uint32_t ent, int on, unsigned full, const BhState* s, const ApXf* w)
{
    BhTell t; memset(&t, 0, sizeof t); BhM g = BhPod(s); float q[3];
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) t.axis[i][j] = -g.r[0][i] * w->r[0][j] - g.r[1][i] * w->r[1][j] + g.r[2][i] * w->r[2][j];
    for (int i = 0; i < 3; i++) { float l = bhLen(t.axis[i]); if (!(l > 1e-3f)) return; for (int j = 0; j < 3; j++) t.axis[i][j] /= l; }
    BhFromBuild(bhv(g.t[0], g.t[1], g.t[2]), q); BhOut(q, w, t.at);
    t.pack = pack; t.ent = ent; t.on = on; t.full = full; t.when = GetTickCount64();
    AcquireSRWLockExclusive(&g_bhLock); g_bhTell = t; ReleaseSRWLockExclusive(&g_bhLock);
}
static LONG64 BhShotWord(uint32_t pack, int left, unsigned tubes) { return (LONG64)((uint64_t)pack << 32 | (uint64_t)(uint16_t)left << 16 | (tubes & 0x3Fu)); }
/* The tubes of this pack that fired since the last frame; *left: its count after them */
static unsigned BhShotTake(uint32_t pack, int* left)
{
    for (;;)
    {
        LONG64 w = g_bhShot; if ((uint32_t)((uint64_t)w >> 32) != pack || pack == 0) return 0;
        if (InterlockedCompareExchange64(&g_bhShot, 0, w) == w) { *left = (int)((uint64_t)w >> 16 & 0xFFFFu); return (unsigned)w & 0x3Fu; }
    }
}

/* ---- the trigger ---- */
static struct { float wait, idle, since, rest; uint32_t pack, ent; unsigned pending; int refused, rests, waited, off, lines, next; long shots; const char* why; } g_gun;      /* game thread only */
#define GUN_LOG(...) do { if (g_gun.lines < 300) { g_gun.lines++; HF_API(g_bh.mod)->log(g_bh.mod, __VA_ARGS__); } } while (0)
static void BhFireForget(void) { g_gun.off = g_gun.refused = g_gun.waited = g_gun.rests = 0; g_gun.rest = 0; memset(g_bhHad, 0, sizeof g_bhHad); g_gun.pending = 0; g_gun.wait = g_gun.idle = 0; g_gun.ent = g_gun.pack = 0; g_gun.why = NULL; memset(g_bhBlasts, 0, sizeof g_bhBlasts); }
/* 1: a rocket left tube k for l's enemy */
static int BhLaunch(HfMod* mod, const BhTell* m, int k, const BhLock* l, int left)
{
    const HfApi* hf = HF_API(mod); float at[3];
    int joined = BhJoined();
    if (g_bhAirN >= BH_AIR) return 0;
    for (int j = 0; j < 3; j++) at[j] = m->at[j] + m->axis[0][j] * kBhTube[k][0] + m->axis[1][j] * BH_MOUTH + m->axis[2][j] * kBhTube[k][1];
    uint32_t got = joined ? BhNetShot(mod, k, at, m->axis[1], g_bhMe, l->t.ent, left) ? HF_ACT_DONE : 0 : (uint32_t)hf->spawn_projectile(mod, g_bhRocket, at, m->axis[1]);
    if (got == HF_ACT_DONE || got == HF_ACT_REQUESTED || got == HF_ACT_QUEUED)
    {
        if (joined) BhGhostFire(mod, at, m->axis[1], g_bhMe);                /* you see it at once; the host's is the one that hits */
        else if (BhTogether()) BhNetShot(mod, k, at, m->axis[1], g_bhMe, l->t.ent, left);
        BhAirAdd(&l->t, at, m->axis[1], 0, joined ? g_bhGhost : g_bhRocket);
        g_gun.refused = g_gun.rests = 0; BhHadOne(l->t.ent); return 1;
    }
    if (got == HF_ACT_WAITING) { if (!g_gun.waited++) GUN_LOG("fire: its rocket is being loaded"); }
    else if (++g_gun.refused >= 20) { g_gun.refused = 0; g_gun.rest = BH_OFF_S * (float)(1 << (g_gun.rests < 5 ? g_gun.rests : 5)); g_gun.rests++; GUN_LOG("fire: refused 20 times (%s): it waits %.0f s", hf->last_log(mod), (double)g_gun.rest); }
    g_gun.wait = 0.15f;
    return 0;
}
/* Every game update, after the eyes. go: the pack on your back is out. Returns its rockets after this update. */
static int BhFire(HfMod* mod, int go, uint32_t pack, int rounds, uintptr_t where, float dt)
{
    static const int order[BH_TUBES] = {1, 4, 0, 5, 2, 3}; BhTell m; BhOrder o; const char* why = NULL; const BhLock* l = NULL; float p[3], dir[3], len;
    memset(&o, 0, sizeof o); o.when = GetTickCount64();
    if (!(dt > 0 && dt < 1.0f)) dt = 0;
    BhHadClock(dt); if (g_gun.rest > 0) g_gun.rest -= dt;
    g_gun.wait -= dt; if (g_gun.wait < -0.05f) g_gun.wait = -0.05f;          /* a hitch is not made up for */
    if (pack != g_gun.pack) { g_gun.pack = pack; g_gun.pending = 0; g_gun.ent = 0; g_gun.idle = 0; }
    AcquireSRWLockShared(&g_bhLock); m = g_bhTell; ReleaseSRWLockShared(&g_bhLock);
    g_gun.since += dt;
    if (m.pack == pack) g_gun.pending &= m.full;                             /* the render step has emptied those */
    if (g_gun.since > 1.0f) g_gun.pending = 0;                               /* long taken: a tube still named here has been filled since */
    if (go && !g_gun.off && g_bhRocket && g_bhSafe)
    {
        for (int pass = 0; pass < 2 && !l; pass++)                           /* it finishes with one enemy, then takes the best next one */
            for (int i = 0; i < g_bhLockN && !l; i++)
            {
                const BhLock* c = &g_bhLocks[i];
                if ((pass == 0 && c->t.ent != g_gun.ent) || !c->locked || c->need <= 0 || c->hidden > 0) continue;
                l = c;
            }
        if (!l && g_bhLockN > 0) { o.t = g_bhLocks[0].t; o.have = 1; }       /* still locking, or enough on their way: it looks at the best one */
    }
    g_gun.ent = l ? l->t.ent : 0;
    if (l) { o.t = l->t; o.have = 1; }
    g_gun.idle = o.have || !go || BhMineInAir() ? 0 : g_gun.idle + dt;
    o.fill = g_gun.idle > BH_FILL_AFTER;
    AcquireSRWLockExclusive(&g_bhLock); g_bhOrder = o; ReleaseSRWLockExclusive(&g_bhLock);
    unsigned full = m.full & ~g_gun.pending;
    if (!l || rounds <= 0 || !m.on || m.pack != pack || m.ent != l->t.ent || !full || GetTickCount64() - m.when > 150 || !BhTargetPoint(&l->t, p)) return rounds;
    for (int j = 0; j < 3; j++) dir[j] = p[j] - m.at[j];
    if (!((len = bhLen(dir)) > 1.0f)) return rounds;
    for (int j = 0; j < 3; j++) dir[j] /= len;
    if (!g_pool.held) why = "the game's projectiles do not read, a rocket could not be guided";
    else if (BhJoined() && !BhHostHere()) why = "the host's Backhand does not answer, and only the host can fire";
    else if (BhFriendBeside(p)) why = "a teammate stands beside the enemy";
    else if (BhFriendOnLine(m.at, dir, len) || BhFriendOnLine(m.at, m.axis[1], len < 12.0f ? len : 12.0f)) why = "a teammate is in the way";
    else if (g_gun.wait <= 0)                                                /* a wall, a ledge or a tree right before the tubes? */
    {
        const char* shut = NULL; uint32_t query = BhQuery(&shut); float out_[3], clear = len < BH_CLEAR ? len : BH_CLEAR;
        for (int j = 0; j < 3; j++) out_[j] = m.at[j] + m.axis[1][j] * (clear + BH_EYE_MARGIN);
        if (!query || BhBlocked(query, m.at, out_)) { why = "something stands right before the tubes"; g_gun.wait = 0.1f; }
    }
    else return rounds;                                                      /* between two rockets */
    if (why != g_gun.why) { g_gun.why = why; if (why) GUN_LOG("fire: held: %s", why); }
    if (why || g_gun.rest > 0) return rounds;
    for (int i = 0; i < BH_TUBES; i++)
    {
        int k = order[(g_gun.next + i) % BH_TUBES];
        if (!(full >> k & 1u)) continue;
        uint32_t left = (uint32_t)rounds - 1u;
        if (!BhLaunch(mod, &m, k, l, (int)left)) return rounds;
        if (HF_API(mod)->write(where, &left, 4) != 0) { g_gun.off = 1; GUN_LOG("fire: the pack's count cannot be written: it holds fire for this mission"); }
        g_gun.next = (g_gun.next + i + 1) % BH_TUBES; g_gun.pending |= 1u << k; g_gun.since = 0; g_gun.shots++; rounds--; g_gun.wait += BH_FIRE_EVERY;
        for (LONG64 w;;) { w = g_bhShot; unsigned had = (uint32_t)((uint64_t)w >> 32) == pack ? (unsigned)w & 0x3Fu : 0; if (InterlockedCompareExchange64(&g_bhShot, BhShotWord(pack, rounds, had | 1u << k), w) == w) break; }
        InterlockedExchange64(&g_bhShare, BhShare(pack, rounds));            /* the tube first, then the count: the render step never sees a rocket too few for its tubes */
        BhSound((int)(g_gun.shots % BH_CLIPS), 1.0f);
        if (g_gun.shots <= 12 || g_gun.shots % 25 == 0) GUN_LOG("fire: rocket %ld, tube %d, at %08x, %.1f m away; %d left", g_gun.shots, k + 1, l->t.ent, (double)len, rounds);
        break;
    }
    return rounds;
}
#endif
