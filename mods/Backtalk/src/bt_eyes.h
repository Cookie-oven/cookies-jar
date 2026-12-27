/* B/AR-23 Backtalk: its eyes. Included by bt_drive.h, whose BtRd, BtUnitOf and g_bt it uses.
 *
 *   game thread   BtEyes: ten times a second the living enemies (the health records, as HellForge's homing and our Hydra read them), the
 *                 nearest one within range that the gun could hit and has a clear line to; it keeps it until it dies, hides or leaves.
 *   render step   BtTargetPoint: where that enemy is in this very frame. BtMarkTick: where that is on the screen.
 *   overlay       BtDraw: the orange rhombus.
 * All around you: nothing here asks where you look. The line of sight is the game's own raycast against terrain and buildings, called and
 * checked exactly as our Hydra 0.6.x does it (port/smart-rocket-launcher-model/RAYCAST.md; thousands of casts in play). */
#ifndef BT_EYES_H
#define BT_EYES_H
#include "bt_aim.h"
#include "bt_enemies.h"
#include "bt_heavy.h"
#include "hd2_vehicle.h"    /* the vehicles Helldivers ride */

/* off: the middle of its body from its root, in the root's own axes; unit, graph: where the render step finds it without asking the engine */
typedef struct { uint32_t ent, ref; float off[3], size; uintptr_t unit, graph; } BtTarget;
typedef struct { uint32_t ent, ref; float pos[3], d; uint64_t kind; int done; } BtCand;
typedef struct { int show, aimed; uint32_t ent; LONG shots; float dx, dy, half; ULONGLONG at; } BtMark;  /* from the screen's centre, right and down, in units of 1080 a screen high */
typedef struct { float pos[3], normal[3], distance; uint32_t unit, actor, material, flags; } BtHit;
_Static_assert(sizeof(BtHit) == 0x2C, "the game writes 0x2C-byte hit records");
typedef uint32_t (*BtCastFn)(uint32_t query, const float* from, const float* dir, float length, uint32_t extra, BtHit* hits, uint32_t max);
typedef uintptr_t (*BtGraphFn)(uintptr_t unit);
typedef uint32_t (*BtCountFn)(uint32_t unit);

static SRWLOCK g_btLock = SRWLOCK_INIT;     /* guards these four */
static BtTarget g_btTarget;                 /* game thread -> render step; ent 0: none */
static ApXf g_btPackPose; static ULONGLONG g_btPackAt; static uint32_t g_btPackEnt;      /* render step -> game thread: the worn pack's frame in the world */
static BtMark g_btMark;                     /* render step -> overlay */

/* ---- reading the world ------------------------------------------------------------------------------------------------ */
static int BtPoseOk(const float w[16])
{
    for (int k = 0; k < 16; k++) if (!isfinite(w[k])) return 0;
    for (int k = 0; k < 3; k++) { float l = sqrtf(w[4 * k] * w[4 * k] + w[4 * k + 1] * w[4 * k + 1] + w[4 * k + 2] * w[4 * k + 2]); if (!(l > 0.2f && l < 5.0f)) return 0; }
    return fabsf(w[12]) < 100000.0f && fabsf(w[13]) < 100000.0f && fabsf(w[14]) < 100000.0f;
}
/* A unit's scene graph, which its table's +0xE8 gives, or 0; and its world poses, 64 bytes a node, at the graph's +0x28 */
static uintptr_t BtGraph(uintptr_t unit)
{
    uintptr_t table = 0, graph = 0, sg;
    if (unit == 0 || !BtRd(unit, &table, 8) || !BtRd(table + 0xE8u, &graph, 8) || graph < g_bt.codeLo || graph >= g_bt.codeHi) return 0;
    return (sg = ((BtGraphFn)graph)(unit)) >= 0x10000 ? sg : 0;
}
static uintptr_t BtPoses(uintptr_t graph) { uintptr_t w = 0; return graph != 0 && BtRd(graph + 0x28u, &w, 8) && w >= 0x10000 ? w : 0; }
static uintptr_t BtWorlds(uintptr_t unit) { return BtPoses(BtGraph(unit)); }
static int BtNodeWorld(uint32_t ref, int node, ApXf* o)
{
    float w[16]; uintptr_t worlds = BtWorlds(BtUnitOf(ref));
    if (!worlds || !BtRd(worlds + (uintptr_t)node * 64u, w, 64) || !BtPoseOk(w)) return 0;
    ApFromWorld(w, o);
    return 1;
}
static void BtMove(const float p[3], const ApXf* x, float o[3]) { for (int j = 0; j < 3; j++) o[j] = p[0] * x->r[0][j] + p[1] * x->r[1][j] + p[2] * x->r[2][j] + x->t[j]; }
/* the build frame (bt_pose.h) from the pack's and back: half a turn about z and the backpack bone's place */
static BtV BtToBuild(const float q[3]) { return btv(-q[0], -(q[1] + 0.1841f), q[2] + 1.3375f); }
static void BtFromBuild(BtV p, float q[3]) { q[0] = -p.x; q[1] = -p.y - 0.1841f; q[2] = p.z - 1.3375f; }
static int BtTargetPoint(const BtTarget* t, float out[3])
{
    ApXf root; uint32_t back = 0; float w[16]; uintptr_t worlds;        /* guarded reads only: an enemy may be gone at any moment */
    if (t->ent == 0 || t->unit == 0 || !BtRd(t->unit + 8u, &back, 4) || back != t->ref || !(worlds = BtPoses(t->graph)) || !BtRd(worlds, w, 64) || !BtPoseOk(w)) return 0;
    ApFromWorld(w, &root); BtMove(t->off, &root, out);
    return isfinite(out[0]) && isfinite(out[1]) && isfinite(out[2]);
}
/* The middle of a body: the median place of its skeleton's nodes, and how far three quarters of them are from it. 1 m up and 0 without one. */
static int BtMiddle(uint32_t ref, float off[3], float* size)
{
    static float w[BT_EYE_NODES][16]; float at[3][64], out[64]; ApXf root, inv; int n = 0, k = 0;
    off[0] = off[1] = 0; off[2] = 1.0f; *size = 1.0f;
    uintptr_t worlds = BtWorlds(BtUnitOf(ref)); uint32_t count = worlds && g_bt.count ? g_bt.count(ref) : 0;
    if (count < 5 || count > 20000 || !BtNodeWorld(ref, 0, &root) || !ApInv(&root, &inv)) return 0;
    if (count > BT_EYE_NODES) count = BT_EYE_NODES;
    if (!BtRd(worlds, w, count * 64u)) return 0;
    for (uint32_t i = 1, step = (count + 62) / 64; i < count && n < 64; i += step ? step : 1)
    {
        float l[3], d = 0;
        for (int j = 0; j < 3; j++) d += (w[i][12 + j] - root.t[j]) * (w[i][12 + j] - root.t[j]);
        if (!(d > 0.0004f && d < 400.0f)) continue;                     /* sits on the root (a helper), or is nowhere near */
        BtMove(&w[i][12], &inv, l);
        for (int j = 0; j < 3; j++) { for (k = n; k > 0 && at[j][k - 1] > l[j]; k--) at[j][k] = at[j][k - 1]; at[j][k] = l[j]; }
        n++;
    }
    if (n < 4) return 0;
    for (int j = 0; j < 3; j++) off[j] = at[j][n / 2];
    n = 0;
    for (uint32_t i = 1, step = (count + 62) / 64; i < count && n < 64; i += step ? step : 1)
    {
        float l[3], d = 0;
        for (int j = 0; j < 3; j++) d += (w[i][12 + j] - root.t[j]) * (w[i][12 + j] - root.t[j]);
        if (!(d > 0.0004f && d < 400.0f)) continue;
        BtMove(&w[i][12], &inv, l); d = sqrtf((l[0] - off[0]) * (l[0] - off[0]) + (l[1] - off[1]) * (l[1] - off[1]) + (l[2] - off[2]) * (l[2] - off[2]));
        for (k = n; k > 0 && out[k - 1] > d; k--) out[k] = out[k - 1];
        out[k] = d; n++;
    }
    *size = BtClamp(out[n * 3 / 4], 0.3f, 8.0f);
    return 1;
}

/* ---- the enemies ------------------------------------------------------------------------------------------------------- */
static BtCand g_btCands[BT_EYE_CANDS];
static int g_eyeLines;
#define EYE_LOG(...) do { if (g_eyeLines < 600) { g_eyeLines++; HF_API(g_bt.mod)->log(g_bt.mod, __VA_ARGS__); } } while (0)
static int BtListed(const uint64_t* list, size_t n, uint64_t kind)
{
    size_t lo = 0, hi = n;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (list[mid] < kind) lo = mid + 1; else hi = mid; }
    return lo < n && list[lo] == kind;
}
static int BtIsEnemy(uint64_t kind) { return BtListed(kBtEnemies, sizeof kBtEnemies / sizeof kBtEnemies[0], kind); }
static int BtIsHeavy(uint64_t kind) { return BtListed(kBtHeavy, sizeof kBtHeavy / sizeof kBtHeavy[0], kind); }
static int g_btHeavies; static uint64_t g_btHeavyKind;     /* how many were left alone in the last look, and one of them */
/* Whether an entity is alive in the engine (its index's generation). Unknown reads as alive. */
static int BtEntityAlive(uint32_t entity)
{
    uintptr_t ix = (uintptr_t)hf_global_EngineEntityIndex(g_bt.mod); uint32_t size = 0, index = entity & 0x3FFFFFu; uint64_t gens = 0; uint8_t gen = 0;
    if (ix == 0 || !BtRd(ix + 0x80u, &size, 4) || !BtRd(ix + 0x88u, &gens, 8)) return 1;
    return index < size && BtRd((uintptr_t)gens + index, &gen, 1) && gen == ((entity >> 22) & 0xFFu);
}
/* The vehicles on the field at the last look (hd2_vehicle.h) */
#define BT_CARS 24
static struct { uint32_t ref; const HvKind* kind; } g_btCars[BT_CARS]; static int g_btCarN;
/* The living enemies within `range` of `at` that the gun can kill; -1 when the list does not read */
static int BtScan(const float at[3], float range)
{
    uintptr_t hm = (uintptr_t)hf_global_HealthManager(g_bt.mod); uint32_t count = 0; uint64_t descs = 0, recs = 0; int n = 0;
    if (hm == 0 || !BtRd(hm + 0x1020u, &count, 4) || !BtRd(hm + 0x1048u, &descs, 8) || !BtRd(hm + 0x1058u, &recs, 8) || count > 65536u) return -1;
    g_btHeavies = 0;
    g_btCarN = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t desc = 0, kind; uint8_t d[24]; uint32_t life = 9; BtCand* c; ApXf root; const HvKind* car;
        if (!BtRd((uintptr_t)descs + (uintptr_t)i * 8u, &desc, 8) || !BtRd((uintptr_t)desc, d, sizeof d)) continue;
        memcpy(&kind, d, 8);
        if ((car = HvKindOf(kind)) != NULL)                                  /* a wreck stands in the way as well: its life is not asked */
        {
            uint32_t ent; memcpy(&ent, d + 8, 4);
            if (g_btCarN < BT_CARS && ent != 0 && BtEntityAlive(ent)) { memcpy(&g_btCars[g_btCarN].ref, d + 12, 4); g_btCars[g_btCarN++].kind = car; }
            continue;
        }
        if (n >= BT_EYE_CANDS || !BtIsEnemy(kind) || !BtRd((uintptr_t)recs + (uintptr_t)i * 0x1B8u + 0x19Cu, &life, 4) || life >= 2) continue;
        c = &g_btCands[n]; memset(c, 0, sizeof *c); memcpy(&c->ent, d + 8, 4); memcpy(&c->ref, d + 12, 4); c->kind = kind;
        if (c->ent == 0 || !BtEntityAlive(c->ent) || !BtNodeWorld(c->ref, 0, &root)) continue;
        memcpy(c->pos, root.t, 12); c->d = ApDist(c->pos, at);
        if (c->d > range) continue;
        if (BtIsHeavy(kind)) { g_btHeavies++; g_btHeavyKind = kind; } else n++;
    }
    return n;
}

/* ---- line of sight ------------------------------------------------------------------------------------------------------ */
static BtCastFn g_btCast; static int g_btRay; static long g_btCasts;       /* 0 not looked up, 1 ready, -1 not this build */
static uintptr_t g_btDll, g_btExe;
static int BtRaySetUp(void)
{
    static const uint8_t fetch[20] = {0x48, 0x8B, 0x45, 0x08, 0x33, 0xD2, 0xB9, 0x2B, 0xB8, 0x26, 0x4C, 0xFF, 0xD0, 0x48, 0x89, 0x05, 0x4B, 0x87, 0xE3, 0x02};
    static const uint8_t head[16] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70};
    const HfApi* hf = HF_API(g_bt.mod); uint8_t b[20]; uint64_t api = 0, cast = 0;
    if (g_btRay) return g_btRay;
    if (hf->module_base == NULL) return g_btRay = -1;
    uintptr_t dll = hf->module_base("game.dll", NULL), exe = hf->module_base("helldivers2.exe", NULL);
    if (!dll || !exe) return 0;
    if (!BtRd(dll + 0x4EDBC9u, b, 20) || memcmp(b, fetch, 20) != 0) { EYE_LOG("eyes: the game's raycast is not fetched where it was: no targets this session"); return g_btRay = -1; }
    if (!BtRd(dll + 0x3326328u, &api, 8) || api < 0x10000) return 0;
    if (!BtRd((uintptr_t)api + 0x68u, &cast, 8) || cast != exe + 0x77DEC0u || !BtRd((uintptr_t)cast, b, 16) || memcmp(b, head, 16) != 0)
    { EYE_LOG("eyes: the game's raycast is another function: no targets this session"); return g_btRay = -1; }
    g_btDll = dll; g_btExe = exe; g_btCast = (BtCastFn)(uintptr_t)cast;
    EYE_LOG("eyes: the game's raycast found");
    return g_btRay = 1;
}
/* The query for this scan, or 0 (and why): then nothing may be cast. At a mission's end the game frees the query but leaves its number, and a
 * cast with a freed one crashes inside the game: its record is read back each time. */
static uint32_t BtQuery(const char** why)
{
    uint64_t game = 0, world = 0, scene = 0; uint32_t h = 0, rec[5]; int st = BtRaySetUp();
    if (st != 1) { *why = st < 0 ? "the raycast is off on this game build" : "the raycast is not set up yet"; return 0; }
    if (HF_API(g_bt.mod)->game_state(g_bt.mod) != HF_STATE_MISSION) { *why = "not in a mission"; return 0; }
    if (!BtRd(g_btDll + 0x3326340u, &game, 8) || game < 0x10000 || !BtRd((uintptr_t)game + 0x10E8u, &world, 8) || world == 0) { *why = "no game world"; return 0; }
    if (!BtRd((uintptr_t)game + 0x793A5F0u, &h, 4) || !(h & 0x80000000u) || (h & 0x7FFFFFFFu) >= 4096u) { *why = "no query"; return 0; }
    if (!BtRd(g_btExe + 0x27B9440u + (uintptr_t)(h & 0x7FFFFFFFu) * 20u, rec, sizeof rec) || rec[0] >= 4u || rec[1] != 1u || rec[2] != 3u || rec[3] != 0x393D9518u || rec[4] != 0x80000009u)
    { *why = "the query is freed"; return 0; }
    if (!BtRd(g_btExe + 0x27BA870u + (uintptr_t)rec[0] * 0xB0u + 0x20u, &scene, 8) || scene < 0x10000) { *why = "the physics world is not up"; return 0; }
    return h;
}
/* 1: a tank, an FRV or an exosuit stands on the line; where each is now, not where the last look saw it */
static int BtCarOnLine(const float from[3], const float dir[3], float len)
{
    float to[3]; ApXf root; static uint32_t told; static int lines;
    if (!(len > 0)) return 0;
    for (int k = 0; k < 3; k++) to[k] = from[k] + dir[k] * len;
    for (int i = 0; i < g_btCarN; i++)
        if (BtNodeWorld(g_btCars[i].ref, 0, &root) && HvOnLine(g_btCars[i].kind, &root, from, to, BT_CAR_GROW, BT_CAR_THROUGH))
        {
            if (told != g_btCars[i].ref && lines++ < 30) { told = g_btCars[i].ref; EYE_LOG("eyes: a vehicle (%016llx) stands before an enemy: not through it", (unsigned long long)g_btCars[i].kind->kind); }
            return 1;
        }
    return 0;
}
/* 1: terrain, a building or a vehicle between the two (more than BT_EYE_MARGIN before `to`) */
static int BtBlocked(uint32_t query, const float from[3], const float to[3])
{
    BtHit hits[5]; float dir[3], len = ApDist(to, from);
    if (!(len > 0.05f) || !(len < 2000.0f)) return 1;
    for (int k = 0; k < 3; k++) dir[k] = (to[k] - from[k]) / len;
    memset(hits, 0, sizeof hits);
    uint32_t n = g_btCast(query, from, dir, len, 0, hits, 5);
    g_btCasts++;
    if (n > 0 && isfinite(hits[0].distance) && hits[0].distance >= 0 && hits[0].distance < len - BT_EYE_MARGIN) return 1;
    return BtCarOnLine(from, dir, len - BT_EYE_MARGIN);
}

/* ---- the choice ---------------------------------------------------------------------------------------------------------- */
static struct { BtTarget t; uint64_t kind; float wait, hidden, blind, kept; int good, body; const char* why; } g_eye;      /* game thread only */
static void BtEyesShow(void) { AcquireSRWLockExclusive(&g_btLock); g_btTarget = g_eye.t; ReleaseSRWLockExclusive(&g_btLock); }
static void BtEyesDrop(const char* why)
{
    if (g_eye.t.ent) EYE_LOG("eyes: %08x let go after %.1f s: %s", g_eye.t.ent, (double)g_eye.kept, why);
    memset(&g_eye.t, 0, sizeof g_eye.t); g_eye.hidden = g_eye.blind = g_eye.kept = 0;
}
/* Where that enemy's middle is, and whether the gun could hit it from here */
static int BtSee(const BtCand* c, const ApXf* inv, BtTarget* t, float at[3])
{
    float q[3];
    t->ent = c->ent; t->ref = c->ref; g_eye.body = BtMiddle(c->ref, t->off, &t->size); t->unit = BtUnitOf(c->ref); t->graph = t->unit ? BtGraph(t->unit) : 0;
    if (!BtTargetPoint(t, at)) return 0;
    BtMove(at, inv, q);
    return 1 + BtCanAim(BtToBuild(q));
}
static void BtChoose(float dt)
{
    ApXf pack, inv; ULONGLONG at; float eye[3], q[3], p[3]; const char* why = NULL; BtTarget t;
    AcquireSRWLockShared(&g_btLock); pack = g_btPackPose; at = g_btPackAt; ReleaseSRWLockShared(&g_btLock);
    uint32_t query = BtQuery(&why);
    if (query && g_eye.good < BT_EYE_SETTLE) { g_eye.good++; query = 0; why = "the mission's world settles"; }
    else if (!query) g_eye.good = 0;
    if (query && (at == 0 || GetTickCount64() - at > 500 || !ApInv(&pack, &inv))) { query = 0; why = "the pack's place does not read"; }
    if (why != g_eye.why) { g_eye.why = why; EYE_LOG("eyes: %s%s", why ? "closed: " : "open", why ? why : ""); }
    if (!query) { BtEyesDrop("the eyes are closed"); return; }
    BtFromBuild(BtPivot(1.0f), q); BtMove(q, &pack, eye);
    int n = BtScan(eye, BT_RANGE + BT_RANGE_KEEP), cur = -1, casts = 0;
    if (n < 0) return;                                                  /* the list did not read this time: all stays */
    static int heavies; if ((g_btHeavies > 0) != heavies) { heavies = g_btHeavies > 0; if (heavies) EYE_LOG("eyes: %d too heavy to kill in range, left alone (one is %016llx)", g_btHeavies, (unsigned long long)g_btHeavyKind); }
    if (g_eye.t.ent)
    {
        for (int i = 0; i < n; i++) if (g_btCands[i].ent == g_eye.t.ent) cur = i;
        if (cur < 0) BtEyesDrop("dead, gone or out of range");
        else
        {
            int see = BtSee(&g_btCands[cur], &inv, &t, p);
            g_eye.kept += dt;
            for (int k = 0; g_eye.body && k < 3; k++) g_eye.t.off[k] += (t.off[k] - g_eye.t.off[k]) * 0.25f;       /* its middle moves as it moves: softly */
            g_eye.t.ref = t.ref; g_eye.t.unit = t.unit; g_eye.t.graph = t.graph;
            g_eye.hidden = see && !BtBlocked(query, eye, p) ? 0 : g_eye.hidden + dt;
            g_eye.blind = see == 2 ? 0 : g_eye.blind + dt;
            if (g_eye.hidden > BT_HIDE_S) BtEyesDrop("hidden");
            else if (g_eye.blind <= BT_BLIND_S) return;                 /* it stays on this one */
        }
    }
    for (int tries = 0; tries < BT_EYE_CASTS; tries++)                  /* the nearest first, until one will do */
    {
        int best = -1;
        for (int i = 0; i < n; i++) if (!g_btCands[i].done && g_btCands[i].ent != g_eye.t.ent && g_btCands[i].d <= BT_RANGE && (best < 0 || g_btCands[i].d < g_btCands[best].d)) best = i;
        if (best < 0) return;
        g_btCands[best].done = 1;
        if (BtSee(&g_btCands[best], &inv, &t, p) != 2) continue;
        casts++;
        if (BtBlocked(query, eye, p)) continue;
        BtEyesDrop("your body is in the way, another one is free");
        g_eye.t = t; g_eye.kind = g_btCands[best].kind;
        EYE_LOG("eyes: target %08x (%016llx) at %.1f m, its middle %.2f m up, size %.2f m; %d enemies in range, %d tried, %ld casts so far", t.ent, (unsigned long long)g_eye.kind,
            (double)g_btCands[best].d, (double)(p[2] - g_btCands[best].pos[2]), (double)t.size, n, casts, g_btCasts);
        return;
    }
}
/* Every game update. on: the worn Backtalk is switched on. */
static void BtEyes(int on, float dt)
{
    if (!on) { if (g_eye.t.ent) { BtEyesDrop("switched off or put down"); BtEyesShow(); } g_eye.wait = 0; g_eye.good = 0; return; }
    if (g_eye.t.ent && !BtEntityAlive(g_eye.t.ent)) { BtEyesDrop("gone"); BtEyesShow(); }
    if (dt > 0 && dt < 1.0f) g_eye.wait += dt;
    if (g_eye.wait < BT_EYE_EVERY) return;
    LARGE_INTEGER a, b; static double worst = 0.5;
    QueryPerformanceCounter(&a); BtChoose(g_eye.wait); QueryPerformanceCounter(&b); g_eye.wait = 0;
    double ms = g_bt.qpf.QuadPart ? 1000.0 * (double)(b.QuadPart - a.QuadPart) / (double)g_bt.qpf.QuadPart : 0;
    if (ms > worst * 1.5) { worst = ms; EYE_LOG("eyes: the slowest look so far took %.2f ms", ms); }
    BtEyesShow();
}

/* ---- the rhombus ------------------------------------------------------------------------------------------------------------ */
#define BT_CAMS 8
static HfFn_CameraWorldToScreen g_btW2SNext;
static void* volatile g_btCams[BT_CAMS]; static volatile ULONGLONG g_btCamAt[BT_CAMS];
static int g_btScreen; static volatile LONG g_btScreenClosed, g_btDraws, g_btSums; static float g_btSumOff;
/* Where a point is on the screen: right and down from its centre in units of 1080 a screen high, and how far ahead. The game's own sum
 * (helldivers2.exe+0x4D40F0, read in the dump) done here, with guarded reads only: the camera's node in the world, its own turn (+0x80, a
 * quaternion) and place (+0x90) before that, looking along the second axis, up the third; the field of view is the vertical one. */
static int BtProject(void* cam, const float p[3], float out[3], float eye[3], float* k)
{
    uintptr_t sg = 0, worlds; int32_t node = -1; float w[16], l[7], fov = 0; ApXf own, at, all, inv;
    if (cam == NULL || !BtRd((uintptr_t)cam + 0x18u, &sg, 8) || !BtRd((uintptr_t)cam + 0x20u, &node, 4) || node < 0 || node > 4096 || !(worlds = BtPoses(sg)) ||
        !BtRd(worlds + (uintptr_t)node * 64u, w, 64) || !BtPoseOk(w) || !BtRd((uintptr_t)cam + 0x34u, &fov, 4) || !(fov > 0.05f && fov < 3.0f) || !BtRd((uintptr_t)cam + 0x80u, l, sizeof l)) return 0;
    float x = l[0], y = l[1], z = l[2], q = l[3], n = x * x + y * y + z * z + q * q, s = n == 0 ? 1.0f : 2.0f / n;
    for (int i = 0; i < 7; i++) if (!isfinite(l[i])) return 0;
    ApXf turn = {{{1 - s * (y * y + z * z), s * (x * y + q * z), s * (x * z - q * y)}, {s * (x * y - q * z), 1 - s * (x * x + z * z), s * (y * z + q * x)}, {s * (x * z + q * y), s * (y * z - q * x), 1 - s * (x * x + y * y)}}, {l[4], l[5], l[6]}};
    own = turn; ApFromWorld(w, &at); ApMul(&own, &at, &all);
    if (!ApInv(&all, &inv)) return 0;
    float v[3]; BtMove(p, &inv, v); memcpy(eye, all.t, 12); *k = 540.0f / tanf(fov * 0.5f);
    out[2] = v[1];
    if (!(v[1] > 0.5f)) { out[0] = out[1] = 0; return 1; }
    out[0] = v[0] / v[1] * *k; out[1] = -v[2] / v[1] * *k;
    return isfinite(out[0]) && isfinite(out[1]);
}
/* The game asks this for its own markers, with the camera you look through: that camera is remembered, with the time. */
static float* BtW2S(float* out, void* camera, const float* position, int32_t width, int32_t height)
{
    int k = 0, old = 0;
    for (; k < BT_CAMS && g_btCams[k] != camera; k++) if (g_btCamAt[k] < g_btCamAt[old]) old = k;
    if (k == BT_CAMS) { k = old; g_btCams[k] = camera; }                /* a new one takes the place of the one unused for longest */
    g_btCamAt[k] = GetTickCount64();
    if (g_btW2SNext == NULL) return out;
    float* r = g_btW2SNext(out, camera, position, width, height);
    if (g_btSums < 2000 && g_btLive && r != NULL && position != NULL && height > 0)              /* our own sum against the game's, for the log */
    {
        float m[3], eye[3], k;
        if (BtProject(camera, position, m, eye, &k) && m[2] > 1.0f && fabsf(m[0]) < 900.0f && fabsf(m[1]) < 500.0f)
        {
            float u = 1080.0f / (float)height, dx = (r[0] - 0.5f * (float)width) * u - m[0], dy = (0.5f * (float)height - r[1]) * u - m[1], d = sqrtf(dx * dx + dy * dy);
            if (d > g_btSumOff) g_btSumOff = d;
            InterlockedIncrement(&g_btSums);
        }
    }
    return r;
}
/* The mark for a point in the world, seen by the camera in use; not shown when it is behind you. pack: the pack's place. ent: the enemy; aimed: the
 * barrel is on it; shots: rounds fired so far. */
static void BtMarkTick(const float p[3], float size, const float pack[3], uint32_t ent, int aimed, LONG shots)
{
    BtMark m; ULONGLONG now = GetTickCount64(), best = 0;
    memset(&m, 0, sizeof m); m.at = now; m.ent = ent; m.aimed = aimed; m.shots = shots;
    for (int i = 0; i < BT_CAMS; i++)
    {
        float o[3], eye[3], k; ULONGLONG at = g_btCamAt[i];
        if (at + 300 < now || at < best || !BtProject(g_btCams[i], p, o, eye, &k) || !(ApDist(eye, pack) < 15.0f)) continue;
        best = at; m.dx = o[0]; m.dy = o[1]; m.show = o[2] > 0.5f && fabsf(o[0]) < 4000.0f && fabsf(o[1]) < 4000.0f;
        m.half = m.show ? BtClamp(0.9f * size / o[2] * k, 20.0f, 95.0f) : 0;
    }
    AcquireSRWLockExclusive(&g_btLock); g_btMark = m; ReleaseSRWLockExclusive(&g_btLock);
}
/* The user's pick (sheet_rhombus_r19.png, A5 "Jaws"): two long sides and a small point above and below, wide apart and thin while the gun turns to an
 * enemy; the sides bite shut round it, a solid point in the middle, once the barrel is on it; they jump a little and go pale with every round. On the overlay's thread, which alone uses g_btLook. */
#define BT_MARK_IN 0.12f                    /* seconds to snap shut */
#define BT_MARK_OUT 0.45f                   /* ... and to open again: slower, so that a twitch of the barrel does not show */
#define BT_MARK_COOL 0.22f                  /* seconds from pale back to orange after a round: longer than between two rounds */
static struct { uint32_t ent; LONG shots; float lock, heat; } g_btLook;
static HfColour BtTint(float heat, float a) { return HF_RGBA(255, (int)(122 + 92 * heat), (int)(150 * heat), (int)a); }
/* arm, wide: how far a corner reaches along the rhombus and how thick it is; [0] above and below, [1] the two sides */
static void BtCorners(const HfDraw* d, float x, float y, float r, const float arm[2], const float wide[2], HfColour c, HfColour edge)
{
    HfPoint q[4] = {{x, y - r}, {x + 0.78f * r, y}, {x, y + r}, {x - 0.78f * r, y}};
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 4; i++)
    {
        const HfPoint *a = &q[(i + 3) & 3], *b = &q[(i + 1) & 3]; float l = arm[i & 1], w = wide[i & 1];
        HfPoint p[3] = {{q[i].x + (a->x - q[i].x) * l, q[i].y + (a->y - q[i].y) * l}, q[i], {q[i].x + (b->x - q[i].x) * l, q[i].y + (b->y - q[i].y) * l}};
        d->lines(p, 3, pass ? c : edge, pass ? w : w + 1.8f, 0);
    }
}
static int BtDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    BtMark m; (void)user;
    if (in != NULL && in->closing) { InterlockedExchange(&g_btScreenClosed, 1); return 0; }
    if (d == NULL || d->size < offsetof(HfDraw, polygon) + sizeof d->polygon || d->lines == NULL || d->polygon == NULL) return 1;
    AcquireSRWLockShared(&g_btLock); m = g_btMark; ReleaseSRWLockShared(&g_btLock);
    if (!m.show || GetTickCount64() - m.at > 200) { g_btLook.ent = 0; return 1; }                  /* out of sight: it hunts anew when it comes back */
    dt = dt > 0 && dt < 0.1f ? dt : dt >= 0.1f ? 0.1f : 0;
    if (m.ent != g_btLook.ent) { g_btLook.ent = m.ent; g_btLook.lock = g_btLook.heat = 0; g_btLook.shots = m.shots; }
    if (m.shots != g_btLook.shots) { g_btLook.shots = m.shots; g_btLook.heat = 1; } else g_btLook.heat = BtClamp(g_btLook.heat - dt / BT_MARK_COOL, 0, 1);
    g_btLook.lock = BtClamp(g_btLook.lock + (m.aimed ? dt / BT_MARK_IN : -dt / BT_MARK_OUT), 0, 1);
    float k = g_btLook.lock, h = g_btLook.heat * k, x = d->width * 0.5f + m.dx, y = 540.0f + m.dy, r = m.half, a = 165 + 80 * k, s;
    k = k * k * (3 - 2 * k);
    const float arm[2] = {r < 42.0f ? BtClamp(5.5f / BtClamp(r, 10.0f, 42.0f), 0.13f, 0.30f) : 0.13f, 0.50f}, wide[2] = {2.0f + 0.6f * k, 2.2f + 2.0f * k};
    BtCorners(d, x, y, r * (1.5f - 0.5f * k + 0.10f * h), arm, wide, BtTint(h, a), HF_RGBA(30, 14, 0, 150));
    s = r * (0.12f + 0.05f * h) * k; s = s > 0 && s < 3.0f * k ? 3.0f * k : s;                      /* far off the point stays big enough to see */
    if (k > 0.3f) { HfPoint p[4] = {{x, y - s}, {x + 0.78f * s, y}, {x, y + s}, {x - 0.78f * s, y}}; d->polygon(p, 4, BtTint(h, a)); }
    InterlockedIncrement(&g_btDraws);
    return 1;
}
static void BtMarkSetUp(HfMod* mod)
{
    static HfScreen screen; const HfApi* hf = HF_API(mod);
    int hook = hf_hook_CameraWorldToScreen(mod, BtW2S, &g_btW2SNext, 0) == 0;
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || hf->add_screen == NULL || hf->screen_show == NULL) { hf->log(mod, "rhombus: this loader draws no screens: the gun aims, nothing is marked"); return; }
    screen.size = sizeof screen; screen.name = "Backtalk target"; screen.draw = BtDraw;
    g_btScreen = hf->add_screen(mod, &screen);
    if (g_btScreen > 0) hf->screen_show(mod, g_btScreen, 1);
    hf->log(mod, "rhombus: screen %d%s, the game's projection %s", g_btScreen, g_btScreen > 0 ? "" : " REFUSED", hook ? "asked for" : "REFUSED: nothing is marked");
}
static void BtMarkKeep(HfMod* mod)
{
    static int said;
    if (g_btScreen > 0 && InterlockedExchange(&g_btScreenClosed, 0)) HF_API(mod)->screen_show(mod, g_btScreen, 1);        /* something closed it: open again */
    static int told;
    if (!told && g_btSums >= 2000) { told = 1; HF_API(mod)->log(mod, "rhombus: our sum against the game's own, %ld times: at most %.2f units apart on a screen 1080 high", (long)g_btSums, (double)g_btSumOff); }
    if (!said && g_btDraws > 0) { said = 1; HF_API(mod)->log(mod, "rhombus: the overlay draws it"); }
}
#endif
