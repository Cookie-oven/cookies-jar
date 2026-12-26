/* B/AR-23 Backtalk: the gun fires. Included by bt_drive.h after bt_eyes.h.
 *
 *   render step   BtMuzzleTell: where the barrel's mouth is in this frame, which way it looks, and whether it is on its target
 *   game thread   BtFire: short bursts at BT_RPM while the barrel is on the target, the line to it is clear and no teammate stands near it.
 *                 A round is the loader's spawn_projectile: yours, with the tracer and the hits of a real one. That works on the host
 *                 and alone; when you joined a friend the host fires it for you (bt_net.h).
 * Our own round and damage rows (copies of the Liberator's with fixed numbers): nothing here touches another gun.
 *
 * The flash is the Liberator's own effect, made in a copy of ours and set off through the engine's world functions, the table at
 * [[game.dll+3326308]+8], in the order the game's fire code does it (game.dll+61524C make once, +615438 place, +615469 set off):
 *   +280 make(world, effect, pose) -> id   +330 place(world, id, pose)   +2F8 set off(world, id, event, 0, how fast it moves)
 *   +2B8 alive(world, id)                  +2A0 take away(world, id)    +300 does this effect know this event (asked before it is made)
 * Each but `alive` and +300 puts one order in the world's queue (its count at world+230048; the engine stops the game at 8192: none of ours over
 * 4000). The same table and limits as our Cerberus' steam. Every function is checked by its bytes first; else: no flash. */
#ifndef BT_FIRE_H
#define BT_FIRE_H
#include "bt_sound.h"

typedef struct { uint32_t ent; int aimed; float pose[16], dir[3], vel[3], len; ULONGLONG at; } BtMuzzle;  /* pose: right, ahead, up, place */
static BtMuzzle g_btMuzzle;                 /* render step -> game thread, under g_btLock */
static volatile LONG g_btShots;             /* rounds fired this session: the render step sees it change and kicks the gun */
static uint32_t g_btRound;                  /* our projectile type; 0: none, it does not fire */

/* ---- the render step's part ---------------------------------------------------------------------------------------------- */
static void BtSpeed(float was[3], float vel[3], const float now[3], float dt, float top)       /* a soft speed of a moving point, m/s */
{
    float v[3], l = 0, k = BtClamp(dt * 8.0f, 0, 1);
    if (dt > 1e-4f)
    {
        for (int j = 0; j < 3; j++) { v[j] = (now[j] - was[j]) / dt; l += v[j] * v[j]; }
        l = sqrtf(l);
        if (l < 60.0f) for (int j = 0; j < 3; j++) vel[j] += (v[j] * (l > top ? top / l : 1.0f) - vel[j]) * k;       /* faster: it was moved, not running */
    }
    memcpy(was, now, 12);
}
static void BtMuzzleTell(BtLead* L, const BtAimer* a, const ApXf* pack, uint32_t ent, const float target[3], float dt)
{
    BtMuzzle m; memset(&m, 0, sizeof m);
    if (!L->have) { memcpy(L->pack, pack->t, 12); L->have = 1; }
    BtSpeed(L->pack, L->run, pack->t, dt, 12.0f);
    if (ent != L->ent) { L->ent = ent; memset(L->vel, 0, 12); if (ent) memcpy(L->was, target, 12); }
    if (ent)
    {
        BtM R = btDo(btRz(a->yaw), btRx(a->pitch)); float q[3], d = 0, dot = 0;
        BtV ax[3] = {btDir(&R, btv(1, 0, 0)), btDir(&R, btv(0, 1, 0)), btDir(&R, btv(0, 0, 1))}, mouth = btAdd(BtPivot(a->lift), btDir(&R, btv(0, BT_MUZZLE_Y, BT_BARREL)));
        BtSpeed(L->was, L->vel, target, dt, 15.0f);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) m.pose[4 * i + j] = -ax[i].x * pack->r[0][j] - ax[i].y * pack->r[1][j] + ax[i].z * pack->r[2][j];
        BtFromBuild(mouth, q); BtMove(q, pack, m.pose + 12); m.pose[15] = 1.0f;
        m.len = ApDist(target, m.pose + 12);
        for (int j = 0; j < 3; j++) { m.dir[j] = target[j] + L->vel[j] * m.len / BT_BULLET_SPEED - m.pose[12 + j]; d += m.dir[j] * m.dir[j]; }
        d = sqrtf(d);
        for (int j = 0; j < 3 && d > 0.05f; j++) { m.dir[j] /= d; dot += m.dir[j] * m.pose[4 + j]; }
        m.ent = ent; m.aimed = a->aimed && d > 0.05f && dot > 0.9945f && BtPoseOk(m.pose);              /* the round leaves along the barrel, give or take 6 degrees */
        memcpy(m.vel, L->run, 12); m.at = GetTickCount64();
    }
    AcquireSRWLockExclusive(&g_btLock); g_btMuzzle = m; ReleaseSRWLockExclusive(&g_btLock);
}
/* The gun's kick and the rounds climbing in their window after a shot, as in the approved film (motion.py). */
static void BtKick(BtState* s, float ago)
{
    float k = ago < 0.075f ? 0.008f * (1.0f - ago / 0.075f) : 0;
    s->kick = k; s->pitch += 60.0f * k; s->feed = BtEase(ago / 0.07f);
}

/* ---- the flash ----------------------------------------------------------------------------------------------------------- */
#define AR23_PACKAGE 0xDBD9381F9EA9788Full   /* packages/generated/loadout/assault_rifle (references.json) */
#define G_FX_WORLD 0x346BFA0u               /* game.dll: the world its own effects go into */
#define FX_QUEUE 0x230048u
#define FX_SYSTEM 0x230888u                 /* what `alive` and +300 look in, without a check of their own */
#define FX_EVENT 0xF5EACFD8u                /* what sets a muzzle flash off */
typedef uint32_t (*BtFxMake)(uintptr_t world, uint64_t effect, const float* pose);
typedef void (*BtFxPlace)(uintptr_t world, uint32_t id, const float* pose);
typedef void (*BtFxFire)(uintptr_t world, uint32_t id, uint32_t event, const float* at, const float* velocity);
typedef uint8_t (*BtFxAlive)(uintptr_t world, uint32_t id);
typedef void (*BtFxAway)(uintptr_t world, uint32_t id);
typedef uint8_t (*BtFxKnows)(uintptr_t world, uint64_t effect, uint32_t event);
static struct { uint32_t mate[3]; ULONGLONG mateBorn[3]; int state, in, lines; float wait; BtFxMake make; BtFxPlace place; BtFxFire fire; BtFxAlive alive; BtFxAway away; BtFxKnows knows; ULONGLONG born; uintptr_t game, world; uint64_t effect; uint32_t id; long made, shown; } g_fx;
static uintptr_t BtFxWorld(uint32_t most)   /* the world for effects now, or 0; another one than last time: what we made went with the old one */
{
    uint64_t w = 0; uint32_t queued = 0;
    if (!BtRd(g_fx.game + G_FX_WORLD, &w, 8) || w < 0x10000 || (w & 7) != 0) w = 0;
    if ((uintptr_t)w != g_fx.world) { g_fx.world = (uintptr_t)w; g_fx.id = 0; memset(g_fx.mate, 0, sizeof g_fx.mate); }
    return w != 0 && BtRd((uintptr_t)w + FX_QUEUE, &queued, 4) && queued < most ? (uintptr_t)w : 0;
}
static int BtFxReady(HfMod* mod)
{
    static const struct { uint32_t at, is; const char* pin; } fn[6] = {
        {0x280u, 0x337D60u, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 49 8B F0 48 8B EA"},
        {0x330u, 0x337F10u, "4C 8D 89 40 00 17 00 B8 01 00 00 00 F0 41 0F C1 81 08 00 0C 00 3D 00 20"},
        {0x2F8u, 0x337E50u, "4C 8D 91 40 00 17 00 B8 01 00 00 00 F0 41 0F C1 82 08 00 0C 00 3D 00 20"},
        {0x2B8u, 0x338270u, "48 83 EC 28 48 8B 89 88 08 23 00 48 8B 01 FF 90 B0 00 00 00"},
        {0x2A0u, 0x3380C0u, "4C 8D 81 40 00 17 00 B8 01 00 00 00 F0 41 0F C1 80 08 00 0C 00 3D 00 20 00 00 72 0B C7 04 25 00 00 00 00 4F"},
        {0x300u, 0x338250u, "48 8B 89 88 08 23 00 48 8B 01 48 FF A0 C0 00 00 00"}};
    const HfApi* hf = HF_API(mod); uint64_t engine = 0, api = 0, f[6] = {0}; int ok;
    if (g_fx.state) return g_fx.state > 0;
    g_fx.state = -1;
    uintptr_t exe = hf->module_base != NULL ? hf->module_base("helldivers2.exe", NULL) : 0; g_fx.game = exe ? hf->module_base("game.dll", NULL) : 0;
    ok = g_fx.game != 0 && hf->code_matches != NULL && hf->load_package != NULL && BtRd(g_fx.game + G_ENGINE, &engine, 8) && BtRd((uintptr_t)engine + 8u, &api, 8);
    for (int k = 0; ok && k < 6; k++) ok = BtRd((uintptr_t)api + fn[k].at, &f[k], 8) && f[k] == exe + fn[k].is && hf->code_matches(exe + fn[k].is, fn[k].pin);
    if (ok) { g_fx.make = (BtFxMake)(uintptr_t)f[0]; g_fx.place = (BtFxPlace)(uintptr_t)f[1]; g_fx.fire = (BtFxFire)(uintptr_t)f[2]; g_fx.alive = (BtFxAlive)(uintptr_t)f[3]; g_fx.away = (BtFxAway)(uintptr_t)f[4]; g_fx.knows = (BtFxKnows)(uintptr_t)f[5]; g_fx.state = 1; }
    hf->log(mod, "flash: %s", ok ? "the engine's effect functions are as read" : "OFF this session: an engine function is not the one that was read");
    return g_fx.state > 0;
}
/* While one is worn: the Liberator's package, which holds its flash; asked for once a second until it is in. */
static void BtFxLoad(HfMod* mod, float dt)
{
    if (g_fx.in || !BtFxReady(mod) || (g_fx.wait -= dt) > 0) return;
    g_fx.wait = 1.0f;
    if (HF_API(mod)->load_package(mod, AR23_PACKAGE) != HF_PACKAGE_RESIDENT) return;
    const HfProjectileWeapon* gun = hf_record(mod, HF_ENTITY_AR23_LIBERATOR, HfProjectileWeapon);
    g_fx.in = 1; g_fx.effect = gun != NULL ? gun->muzzle_flash : 0;
    HF_API(mod)->log(mod, "flash: the Liberator's package is in, its flash is %016llx%s", (unsigned long long)g_fx.effect, g_fx.effect ? "" : ": none is shown");
}
static void BtFxFlash(HfMod* mod, const float pose[16], const float vel[3], uint32_t* id, ULONGLONG* born)
{
    uintptr_t world = g_fx.state > 0 && g_fx.effect ? BtFxWorld(4000u) : 0;
    uint64_t system = 0;
    if (!world || !BtRd(world + FX_SYSTEM, &system, 8) || system < 0x10000) return;
    if (*id == 0 || (GetTickCount64() - *born > 100 && !g_fx.alive(world, *id)))       /* just ordered: the engine has not made it yet */
    {
        if (!g_fx.knows(world, g_fx.effect, FX_EVENT)) { HF_API(mod)->log(mod, "flash: the engine does not know %016llx as a muzzle flash: none this session", (unsigned long long)g_fx.effect); g_fx.effect = 0; return; }
        *id = g_fx.make(world, g_fx.effect, pose); g_fx.made++; *born = GetTickCount64();
        if (*id == 0xFFFFFFFFu) *id = 0;
        if (g_fx.lines++ < 6) HF_API(mod)->log(mod, "flash: ours %s (id %u)", *id ? "made" : "REFUSED by the engine", *id);
        if (*id == 0) return;
    }
    g_fx.place(world, *id, pose); g_fx.fire(world, *id, FX_EVENT, NULL, vel); g_fx.shown++;
}
static void BtFxShot(HfMod* mod, const BtMuzzle* m) { BtFxFlash(mod, m->pose, m->vel, &g_fx.id, &g_fx.born); }
/* A teammate's flash (seat k): each gun has its own, so two never share one. dir: a unit vector */
static void BtFxMateShot(HfMod* mod, int k, const float at[3], const float dir[3])
{
    static const float still[3]; float w[16] = {0}, l = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
    if (!(l > 1e-3f)) return;                                           /* straight up or down: the gun never points there */
    w[0] = dir[1] / l; w[1] = -dir[0] / l; memcpy(w + 4, dir, 12);      /* right, ahead, up = right x ahead */
    w[8] = w[1] * w[6]; w[9] = -w[0] * w[6]; w[10] = w[0] * w[5] - w[1] * w[4]; memcpy(w + 12, at, 12); w[15] = 1.0f;
    BtFxFlash(mod, w, still, &g_fx.mate[k], &g_fx.mateBorn[k]);
}
static void BtFxMateStop(int k)
{
    if (g_fx.state <= 0 || g_fx.mate[k] == 0) return;
    uintptr_t world = BtFxWorld(7900u);
    if (world && g_fx.mate[k]) g_fx.away(world, g_fx.mate[k]);
    g_fx.mate[k] = 0;
}
static void BtFxStop(void)                  /* off your back, or the mission is over */
{
    if (g_fx.state <= 0 || g_fx.id == 0) return;
    uintptr_t world = BtFxWorld(7900u);
    if (world && g_fx.id) g_fx.away(world, g_fx.id);
    g_fx.id = 0;
}

#include "bt_net.h"

/* ---- the trigger ----------------------------------------------------------------------------------------------------------- */
static struct { float wait; int left, burst, refused, off, waited; uint32_t seed; int lines; long shots, held; const char* why; } g_gun;        /* game thread only */
#define GUN_LOG(...) do { if (g_gun.lines < 200) { g_gun.lines++; HF_API(g_bt.mod)->log(g_bt.mod, __VA_ARGS__); } } while (0)
static float BtRandom(void) { g_gun.seed = g_gun.seed * 1664525u + 1013904223u; return (float)(g_gun.seed >> 8) / 16777216.0f; }      /* 0 .. 1 */
/* Every Helldiver but you: where each stands. At most `max`. Every player's slot in the PlayerManager, as MyHelldiver reads it. */
static int BtFriends(HfMod* mod, uint32_t me, float at[][3], int max)
{
    const HfApi* hf = HF_API(mod); uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod); uint32_t count = 99; int n = 0;
    if (!pm || !BtRd(pm + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t i = 0; i < count && n < max; i++)
    {
        uint32_t life = 2, network = 0x7FFF, e; ApXf root;
        if (!BtRd(pm + 0x2E0u + 0x38u * i, &life, 4) || life == 2 || !BtRd(pm + 0x3A8u + 0x20u * i, &network, 4) || network == 0x7FFF) continue;
        if ((e = hf->entity_of_network(mod, network)) == 0 || e == 0xFFFFFFFFu || e == me || !BtNodeWorld(BtRefOf(e), 0, &root)) continue;
        memcpy(at[n++], root.t, 12);
    }
    return n;
}
/* 1: somebody stands within BT_FRIEND_GAP of the line of fire, a little more the farther away, up to BT_FRIEND_PAST behind the target */
static int BtFriendNear(const float from[3], const float dir[3], float len, const float at[3])
{
    for (int k = 0; k < 4; k++)
    {
        float p[3] = {at[0] - from[0], at[1] - from[1], at[2] + 0.1f + 0.55f * (float)k - from[2]}, s = p[0] * dir[0] + p[1] * dir[1] + p[2] * dir[2], d = 0, gap;
        if (s < -0.5f || s > len + BT_FRIEND_PAST) continue;
        for (int j = 0; j < 3; j++) d += (p[j] - dir[j] * s) * (p[j] - dir[j] * s);
        gap = BT_FRIEND_GAP + 0.012f * (s > 0 ? s : 0);
        if (d < gap * gap) return 1;
    }
    return 0;
}
static void BtBurstEnd(void)
{
    if (g_gun.burst > 0) { BtSound(BT_SHOTS + (int)(BtRandom() * BT_TAILS), 1.0f); if (g_gun.wait < BT_PAUSE) g_gun.wait = BT_PAUSE; }
    g_gun.burst = 0; g_gun.left = BT_BURST - 1 + (int)(BtRandom() * 3.0f);
}
static int BtShoot(HfMod* mod, const BtMuzzle* m, uint32_t me, int left)       /* 1: a round left the barrel. left: the count after it */
{
    const HfApi* hf = HF_API(mod); float d[3], a = 6.2831853f * BtRandom(), r = tanf(BT_SPREAD * BT_RAD) * sqrtf(BtRandom()), l = 0;
    for (int j = 0; j < 3; j++) { d[j] = m->dir[j] + r * cosf(a) * m->pose[j] + r * sinf(a) * m->pose[8 + j]; l += d[j] * d[j]; }
    l = sqrtf(l);
    for (int j = 0; j < 3; j++) d[j] /= l;
    if (BtJoined())                                                         /* the host's is the one that hits; you see yours at once */
    {
        if (!BtNetShot(mod, m->pose + 12, d, me, m->ent, left)) { g_gun.wait = 0.15f; return 0; }
        BtOwnRound(0, me, m->pose + 12); BtGhostFire(mod, m->pose + 12, d, me); return 1;
    }
    uint32_t got = (uint32_t)hf->spawn_projectile(mod, g_btRound, m->pose + 12, d);
    if (got == HF_ACT_DONE || got == HF_ACT_REQUESTED || got == HF_ACT_QUEUED) { g_gun.refused = 0; if (BtTogether()) BtNetShot(mod, m->pose + 12, d, me, m->ent, left); return 1; }
    if (got == HF_ACT_WAITING) { if (!g_gun.waited++) GUN_LOG("fire: its round is being loaded"); }
    else if (++g_gun.refused >= 20) { g_gun.off = 1; GUN_LOG("fire: refused 20 times (%s): it holds fire for the rest of this mission", hf->last_log(mod)); }
    g_gun.wait = 0.15f;
    return 0;
}
/* Every game update. go: worn, switched on, not lying down. target: what the eyes hold, seen at their last look. The rounds left, after this one. */
static int BtFire(HfMod* mod, int go, uint32_t me, uint32_t target, int rounds, float dt)
{
    BtMuzzle m; const char* why = NULL; float friends[4][3]; int n;
    if (!(dt > 0)) dt = 0;
    g_gun.wait -= dt;
    if (g_gun.wait < -0.1f) g_gun.wait = -0.1f;                         /* a hitch is not made up for */
    AcquireSRWLockShared(&g_btLock); m = g_btMuzzle; ReleaseSRWLockShared(&g_btLock);
    if (!go || g_btRound == 0 || g_gun.off || rounds <= 0 || target == 0 || m.ent != target || !m.aimed || GetTickCount64() - m.at > 150) { BtBurstEnd(); return rounds; }
    n = BtFriends(mod, me, friends, 4);
    for (int i = 0; i < n; i++) if (BtFriendNear(m.pose + 12, m.dir, m.len, friends[i])) why = "a teammate is near the line of fire";
    if (BtJoined() && !BtHostHere()) why = "the host's Backtalk does not answer, and only the host can fire";
    if (why != g_gun.why) { g_gun.why = why; if (why) { g_gun.held++; GUN_LOG("fire: held: %s (%.1f m to the target)", why, (double)m.len); } }
    if (why) { BtBurstEnd(); return rounds; }
    for (int k = 0; k < 2 && g_gun.wait <= 0 && rounds > 0; k++)
    {
        if (g_gun.left <= 0) { BtBurstEnd(); break; }
        if (!BtShoot(mod, &m, me, rounds - 1)) break;
        g_gun.wait += 60.0f / BT_RPM; g_gun.left--; g_gun.burst++; g_gun.shots++; rounds--;
        InterlockedIncrement(&g_btShots);
        BtFxShot(mod, &m); BtSound((int)(g_gun.shots * 5 % BT_SHOTS), 0.92f + 0.12f * BtRandom());
        if (g_gun.shots == 1 || g_gun.shots % 100 == 0) GUN_LOG("fire: round %ld at %08x, %.1f m away; %d left; flash shown %ld times (%ld made), %ld sounds (%ld lost)", g_gun.shots, target, (double)m.len, rounds, g_fx.shown, g_fx.made, (long)g_btSounds, (long)g_btSoundsLost);
    }
    return rounds;
}
static void BtFireForget(void) { BtFxStop(); g_gun.off = g_gun.refused = g_gun.waited = g_gun.burst = 0; g_gun.left = BT_BURST; g_gun.wait = 0; g_gun.why = NULL; }
#endif
