/* B/MLS-6 Backhand: its eyes. Included by bh_drive.h, whose BhRd, BhUnitOf and g_bh it uses. Made from the Backtalk's (bt_eyes.h 0.4.1), for
 * several enemies at once.
 *
 *   game thread   BhEyes: ten times a second the living enemies (the game's health records), in this order: inside the lock area on your
 *                 screen, elsewhere in front of you, behind you; the nearest first in each. Up to BH_LOCKS of them with a clear line are
 *                 locked one after another. What a medium rocket cannot hurt and what a teammate stands next to is left alone.
 *   render step   BhTargetPoint: where an enemy is in this very frame. BhMarkTick: where that is on the screen.
 * The line of sight is the game's own raycast against terrain and buildings, called and checked as the Backtalk and the Hydra do it. */
#ifndef BH_EYES_H
#define BH_EYES_H
#include "bh_enemies.h"
#include "bh_heavy.h"
#include "hd2_vehicle.h"    /* the vehicles Helldivers ride */
#define BH_LOCKS 6

/* off: the middle of its body from its root, in the root's own axes; unit, graph: where the render step finds it without asking the engine */
typedef struct { uint32_t ent, ref; float off[3], size; uintptr_t unit, graph; } BhTarget;
typedef struct { uint32_t ent, ref; float pos[3], d, rank; uint64_t kind; int tier, done; } BhCand;
/* tier: 0 in the lock area, 1 ahead, 2 behind. age: how long it is being locked. need: rockets it still needs, the ones in the air not counted */
typedef struct { BhTarget t; uint64_t kind; float age, hidden, d; int tier, locked, body, air, need; } BhLock;
typedef struct { BhTarget t; float k; int locked, air; } BhShow;             /* what the marks need: k 0..1 how far it is locked */
typedef struct { int show, locked, air; float dx, dy, half, k; } BhMark;     /* from the screen's centre, right and down, in units of 1080 a screen high */
typedef struct { float pos[3], normal[3], distance; uint32_t unit, actor, material, flags; } BhHit;
_Static_assert(sizeof(BhHit) == 0x2C, "the game writes 0x2C-byte hit records");
typedef uint32_t (*BhCastFn)(uint32_t query, const float* from, const float* dir, float length, uint32_t extra, BhHit* hits, uint32_t max);

static BhLock g_bhLocks[BH_LOCKS]; static int g_bhLockN;                     /* game thread only, the best first */
static BhShow g_bhShow[BH_LOCKS]; static int g_bhShowN;                      /* game thread -> render step, under g_bhLock */
static BhMark g_bhMarks[BH_LOCKS]; static int g_bhMarkN, g_bhArea; static ULONGLONG g_bhMarkAt;      /* render step -> overlay, under g_bhLock */

/* ---- reading the world ---- */
static float BhDist(const float a[3], const float b[3]) { float d = 0; for (int k = 0; k < 3; k++) d += (a[k] - b[k]) * (a[k] - b[k]); return sqrtf(d); }
static uintptr_t BhGraphOf(uintptr_t unit)
{
    uintptr_t table = 0, graph = 0, sg;
    if (unit == 0 || !BhRd(unit, &table, 8) || !BhRd(table + 0xE8u, &graph, 8) || graph < g_bh.codeLo || graph >= g_bh.codeHi) return 0;
    return (sg = ((BhGraphFn)graph)(unit)) >= 0x10000 ? sg : 0;
}
static uintptr_t BhPoses(uintptr_t graph) { uintptr_t w = 0; return graph != 0 && BhRd(graph + 0x28u, &w, 8) && w >= 0x10000 ? w : 0; }
static void BhOut(const float p[3], const ApXf* x, float o[3]) { for (int j = 0; j < 3; j++) o[j] = p[0] * x->r[0][j] + p[1] * x->r[1][j] + p[2] * x->r[2][j] + x->t[j]; }
/* the build frame (bh_pose.h) from the pack's and back: half a turn about z and the backpack bone's place */
static BhV BhToBuild(const float q[3]) { return bhv(-q[0], -(q[1] + 0.1841f), q[2] + 1.3375f); }
static void BhFromBuild(BhV p, float q[3]) { q[0] = -p.x; q[1] = -p.y - 0.1841f; q[2] = p.z - 1.3375f; }
static int BhTargetPoint(const BhTarget* t, float out[3])
{
    ApXf root; uint32_t back = 0; float w[16]; uintptr_t worlds;             /* guarded reads only: an enemy may be gone at any moment */
    if (t->ent == 0 || t->unit == 0 || !BhRd(t->unit + 8u, &back, 4) || back != t->ref || !(worlds = BhPoses(t->graph)) || !BhRd(worlds, w, 64) || !BhPoseOk(w)) return 0;
    ApFromWorld(w, &root); BhOut(t->off, &root, out);
    return BhFinite(out, 3);
}
/* The middle of a body: the median place of its skeleton's nodes, and how far three quarters of them are from it. 1 m up and 1 m without one. */
static int BhMiddle(uint32_t ref, float off[3], float* size)
{
    static float w[BH_EYE_NODES][16]; float at[3][64], out[64]; ApXf root, inv; int n = 0, k = 0;
    off[0] = off[1] = 0; off[2] = 1.0f; *size = 1.0f;
    uintptr_t unit = BhUnitOf(ref), worlds = BhPoses(BhGraphOf(unit)); uint32_t count = worlds && g_bh.count ? g_bh.count(ref) : 0;
    if (count < 5 || count > 20000 || !BhNodeWorld(unit, 0, &root) || !ApInv(&root, &inv)) return 0;
    if (count > BH_EYE_NODES) count = BH_EYE_NODES;
    if (!BhRd(worlds, w, count * 64u)) return 0;
    for (int pass = 0; pass < 2; pass++)
    {
        n = 0;
        for (uint32_t i = 1, step = (count + 62) / 64; i < count && n < 64; i += step ? step : 1)
        {
            float l[3], d = BhDist(&w[i][12], root.t);
            if (!(d > 0.02f && d < 20.0f)) continue;                         /* sits on the root (a helper), or is nowhere near */
            BhOut(&w[i][12], &inv, l);
            if (pass == 0) for (int j = 0; j < 3; j++) { for (k = n; k > 0 && at[j][k - 1] > l[j]; k--) at[j][k] = at[j][k - 1]; at[j][k] = l[j]; }
            else { d = BhDist(l, off); for (k = n; k > 0 && out[k - 1] > d; k--) out[k] = out[k - 1]; out[k] = d; }
            n++;
        }
        if (n < 4) return 0;
        if (pass == 0) for (int j = 0; j < 3; j++) off[j] = at[j][n / 2];
    }
    *size = bhClamp(out[n * 3 / 4], 0.3f, 8.0f);
    return 1;
}

/* ---- the enemies ---- */
static BhCand g_bhCands[BH_EYE_CANDS]; static int g_bhCandN;
static int g_eyeLines;
#define EYE_LOG(...) do { if (g_eyeLines < 500) { g_eyeLines++; HF_API(g_bh.mod)->log(g_bh.mod, __VA_ARGS__); } } while (0)
static int BhListed(const uint64_t* list, size_t n, uint64_t kind)
{
    size_t lo = 0, hi = n;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (list[mid] < kind) lo = mid + 1; else hi = mid; }
    return lo < n && list[lo] == kind;
}
static int BhIsEnemy(uint64_t kind) { return BhListed(kBhEnemies, sizeof kBhEnemies / sizeof kBhEnemies[0], kind); }
static int BhIsHeavy(uint64_t kind) { return BhListed(kBhHeavy, sizeof kBhHeavy / sizeof kBhHeavy[0], kind); }
/* Whether an entity is alive in the engine (its index's generation). Unknown reads as alive. */
static int BhEntityAlive(uint32_t entity)
{
    uintptr_t ix = (uintptr_t)hf_global_EngineEntityIndex(g_bh.mod); uint32_t size = 0, index = entity & 0x3FFFFFu; uint64_t gens = 0; uint8_t gen = 0;
    if (ix == 0 || !BhRd(ix + 0x80u, &size, 4) || !BhRd(ix + 0x88u, &gens, 8)) return 1;
    return index < size && BhRd((uintptr_t)gens + index, &gen, 1) && gen == ((entity >> 22) & 0xFFu);
}
/* The vehicles on the field at the last look (hd2_vehicle.h) */
#define BH_CARS 24
static struct { uint32_t ref; const HvKind* kind; } g_bhCars[BH_CARS]; static int g_bhCarN;
/* The living enemies within `range` of `at` that a rocket can hurt; -1 when the list does not read */
static int BhScan(const float at[3], float range)
{
    uintptr_t hm = (uintptr_t)hf_global_HealthManager(g_bh.mod); uint32_t count = 0; uint64_t descs = 0, recs = 0; int n = 0, heavy = 0; static int told;
    if (hm == 0 || !BhRd(hm + 0x1020u, &count, 4) || !BhRd(hm + 0x1048u, &descs, 8) || !BhRd(hm + 0x1058u, &recs, 8) || count > 65536u) return -1;
    g_bhCarN = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t desc = 0, kind; uint8_t d[24]; uint32_t life = 9; BhCand* c; ApXf root; const HvKind* car;
        if (!BhRd((uintptr_t)descs + (uintptr_t)i * 8u, &desc, 8) || !BhRd((uintptr_t)desc, d, sizeof d)) continue;
        memcpy(&kind, d, 8);
        if ((car = HvKindOf(kind)) != NULL)                                  /* a wreck stands in the way as well: its life is not asked */
        {
            uint32_t ent; memcpy(&ent, d + 8, 4);
            if (g_bhCarN < BH_CARS && ent != 0 && BhEntityAlive(ent)) { memcpy(&g_bhCars[g_bhCarN].ref, d + 12, 4); g_bhCars[g_bhCarN++].kind = car; }
            continue;
        }
        if (n >= BH_EYE_CANDS || !BhIsEnemy(kind) || !BhRd((uintptr_t)recs + (uintptr_t)i * 0x1B8u + 0x19Cu, &life, 4) || life >= 2) continue;
        c = &g_bhCands[n]; memset(c, 0, sizeof *c); memcpy(&c->ent, d + 8, 4); memcpy(&c->ref, d + 12, 4); c->kind = kind;
        if (c->ent == 0 || !BhEntityAlive(c->ent) || !BhNodeWorld(BhUnitOf(c->ref), 0, &root)) continue;
        memcpy(c->pos, root.t, 12); c->d = BhDist(c->pos, at);
        if (c->d > range) continue;
        if (BhIsHeavy(kind)) heavy++; else n++;
    }
    if ((heavy > 0) != told) { told = heavy > 0; if (heavy) EYE_LOG("eyes: %d too heavy for medium rockets in range, left alone", heavy); }
    return n;
}
/* How many rockets a kind takes: its main health over what one does. */
static int BhWants(uint64_t kind)
{
    static struct { uint64_t kind; int n; } seen[48]; static int count;
    for (int i = 0; i < count; i++) if (seen[i].kind == kind) return seen[i].n;
    const HfHealth* h = hf_record(g_bh.mod, kind, HfHealth); int hp = h ? h->health : 0, n = hp > 0 ? (hp + BH_KILL_PER - 1) / BH_KILL_PER : 2;
    n = n < 1 ? 1 : n > BH_TUBES ? BH_TUBES : n;
    if (count < 48) { seen[count].kind = kind; seen[count++].n = n; EYE_LOG("eyes: %016llx has %d health: %d rocket%s", (unsigned long long)kind, hp, n, n == 1 ? "" : "s"); }
    return n;
}
/* Every Helldiver but you: where each stands. Every player's slot in the PlayerManager, as MyHelldiver reads it. */
static float g_bhFriends[4][3]; static int g_bhFriendN;
static void BhFriends(uint32_t me)
{
    const HfApi* hf = HF_API(g_bh.mod); uintptr_t pm = (uintptr_t)hf_global_PlayerManager(g_bh.mod); uint32_t count = 99;
    g_bhFriendN = 0;
    if (!pm || !BhRd(pm + 0x84u, &count, 4) || count > 4) return;
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t life = 2, network = 0x7FFF, e; ApXf root;
        if (!BhRd(pm + 0x2E0u + 0x38u * i, &life, 4) || life == 2 || !BhRd(pm + 0x3A8u + 0x20u * i, &network, 4) || network == 0x7FFF) continue;
        if ((e = hf->entity_of_network(g_bh.mod, network)) == 0 || e == 0xFFFFFFFFu || e == me || !BhNodeWorld(BhUnitOf(BhRefOf(e)), 0, &root)) continue;
        memcpy(g_bhFriends[g_bhFriendN++], root.t, 12);
    }
}
static int BhFriendBeside(const float at[3]) { for (int i = 0; i < g_bhFriendN; i++) if (BhDist(at, g_bhFriends[i]) < BH_FRIEND_BLAST) return 1; return 0; }
/* 1: a teammate stands within BH_FRIEND_GAP of the line from `from` along dir for len metres */
static int BhFriendOnLine(const float from[3], const float dir[3], float len)
{
    for (int i = 0; i < g_bhFriendN; i++) for (int k = 0; k < 4; k++)
    {
        float p[3] = {g_bhFriends[i][0] - from[0], g_bhFriends[i][1] - from[1], g_bhFriends[i][2] + 0.1f + 0.55f * (float)k - from[2]}, s = p[0] * dir[0] + p[1] * dir[1] + p[2] * dir[2], d = 0;
        if (s < -0.5f || s > len + 2.0f) continue;
        for (int j = 0; j < 3; j++) d += (p[j] - dir[j] * s) * (p[j] - dir[j] * s);
        if (d < BH_FRIEND_GAP * BH_FRIEND_GAP) return 1;
    }
    return 0;
}

/* ---- line of sight ---- */
static BhCastFn g_bhCast; static int g_bhRay; static long g_bhCasts;         /* 0 not looked up, 1 ready, -1 not this build */
static uintptr_t g_bhDll, g_bhExe;
static int BhRaySetUp(void)
{
    static const uint8_t fetch[20] = {0x48, 0x8B, 0x45, 0x08, 0x33, 0xD2, 0xB9, 0x2B, 0xB8, 0x26, 0x4C, 0xFF, 0xD0, 0x48, 0x89, 0x05, 0x4B, 0x87, 0xE3, 0x02};
    static const uint8_t head[16] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70};
    const HfApi* hf = HF_API(g_bh.mod); uint8_t b[20]; uint64_t api = 0, cast = 0;
    if (g_bhRay) return g_bhRay;
    if (hf->module_base == NULL) return g_bhRay = -1;
    uintptr_t dll = hf->module_base("game.dll", NULL), exe = hf->module_base("helldivers2.exe", NULL);
    if (!dll || !exe) return 0;
    if (!BhRd(dll + 0x4EDBC9u, b, 20) || memcmp(b, fetch, 20) != 0) { EYE_LOG("eyes: the game's raycast is not fetched where it was: no targets this session"); return g_bhRay = -1; }
    if (!BhRd(dll + 0x3326328u, &api, 8) || api < 0x10000) return 0;
    if (!BhRd((uintptr_t)api + 0x68u, &cast, 8) || cast != exe + 0x77DEC0u || !BhRd((uintptr_t)cast, b, 16) || memcmp(b, head, 16) != 0)
    { EYE_LOG("eyes: the game's raycast is another function: no targets this session"); return g_bhRay = -1; }
    g_bhDll = dll; g_bhExe = exe; g_bhCast = (BhCastFn)(uintptr_t)cast;
    EYE_LOG("eyes: the game's raycast found");
    return g_bhRay = 1;
}
#ifndef BH_TEST_QUERY
/* The query for this look, or 0 (and why): then nothing may be cast. At a mission's end the game frees the query but leaves its number, and a
 * cast with a freed one crashes inside the game: its record is read back each time. */
static uint32_t BhQuery(const char** why)
{
    uint64_t game = 0, world = 0, scene = 0; uint32_t h = 0, rec[5]; int st = BhRaySetUp();
    if (st != 1) { *why = st < 0 ? "the raycast is off on this game build" : "the raycast is not set up yet"; return 0; }
    if (HF_API(g_bh.mod)->game_state(g_bh.mod) != HF_STATE_MISSION) { *why = "not in a mission"; return 0; }
    if (!BhRd(g_bhDll + 0x3326340u, &game, 8) || game < 0x10000 || !BhRd((uintptr_t)game + 0x10E8u, &world, 8) || world == 0) { *why = "no game world"; return 0; }
    if (!BhRd((uintptr_t)game + 0x793A5F0u, &h, 4) || !(h & 0x80000000u) || (h & 0x7FFFFFFFu) >= 4096u) { *why = "no query"; return 0; }
    if (!BhRd(g_bhExe + 0x27B9440u + (uintptr_t)(h & 0x7FFFFFFFu) * 20u, rec, sizeof rec) || rec[0] >= 4u || rec[1] != 1u || rec[2] != 3u || rec[3] != 0x393D9518u || rec[4] != 0x80000009u)
    { *why = "the query is freed"; return 0; }
    if (!BhRd(g_bhExe + 0x27BA870u + (uintptr_t)rec[0] * 0xB0u + 0x20u, &scene, 8) || scene < 0x10000) { *why = "the physics world is not up"; return 0; }
    return h;
}
#endif
/* 1: a tank, an FRV or an exosuit stands on the line; where each is now, not where the last look saw it */
static int BhCarOnLine(const float from[3], const float dir[3], float len)
{
    float to[3]; ApXf root; static uint32_t told; static int lines;
    if (!(len > 0)) return 0;
    for (int k = 0; k < 3; k++) to[k] = from[k] + dir[k] * len;
    for (int i = 0; i < g_bhCarN; i++)
        if (BhNodeWorld(BhUnitOf(g_bhCars[i].ref), 0, &root) && HvOnLine(g_bhCars[i].kind, &root, from, to, BH_CAR_GROW, BH_CAR_THROUGH))
        {
            if (told != g_bhCars[i].ref && lines++ < 30) { told = g_bhCars[i].ref; EYE_LOG("eyes: a vehicle (%016llx) stands before an enemy: not through it", (unsigned long long)g_bhCars[i].kind->kind); }
            return 1;
        }
    return 0;
}
/* 1: terrain, a building or a vehicle between the two (more than BH_EYE_MARGIN before `to`) */
static int BhBlocked(uint32_t query, const float from[3], const float to[3])
{
    BhHit hits[5]; float dir[3], len = BhDist(to, from);
    if (!(len > 0.05f) || !(len < 2000.0f)) return 1;
    for (int k = 0; k < 3; k++) dir[k] = (to[k] - from[k]) / len;
    memset(hits, 0, sizeof hits);
    uint32_t n = g_bhCast(query, from, dir, len, 0, hits, 5);
    g_bhCasts++;
    if (n > 0 && isfinite(hits[0].distance) && hits[0].distance >= 0 && hits[0].distance < len - BH_EYE_MARGIN) return 1;
    return BhCarOnLine(from, dir, len - BH_EYE_MARGIN);
}

/* ---- your camera ---- */
#define BH_CAMS 8
static HfFn_CameraWorldToScreen g_bhW2SNext;
static void* volatile g_bhCams[BH_CAMS]; static volatile ULONGLONG g_bhCamAt[BH_CAMS];
typedef struct { ApXf inv; float eye[3], k; } BhView;                        /* world -> camera: x right, y ahead, z up; k: units of 1080 a screen high for a slope of one */
/* The game's own sum (helldivers2.exe+0x4D40F0) with guarded reads only, as the Backtalk does it: the camera's node in the world, its own turn
 * (+0x80, a quaternion) and place (+0x90) before that; the field of view is the vertical one. */
static int BhViewOf(void* cam, BhView* v)
{
    uintptr_t sg = 0, worlds; int32_t node = -1; float w[16], l[7], fov = 0; ApXf own, at, all;
    if (cam == NULL || !BhRd((uintptr_t)cam + 0x18u, &sg, 8) || !BhRd((uintptr_t)cam + 0x20u, &node, 4) || node < 0 || node > 4096 || !(worlds = BhPoses(sg)) ||
        !BhRd(worlds + (uintptr_t)node * 64u, w, 64) || !BhPoseOk(w) || !BhRd((uintptr_t)cam + 0x34u, &fov, 4) || !(fov > 0.05f && fov < 3.0f) || !BhRd((uintptr_t)cam + 0x80u, l, sizeof l) || !BhFinite(l, 7)) return 0;
    float x = l[0], y = l[1], z = l[2], q = l[3], n = x * x + y * y + z * z + q * q, s = n == 0 ? 1.0f : 2.0f / n;
    own = (ApXf){{{1 - s * (y * y + z * z), s * (x * y + q * z), s * (x * z - q * y)}, {s * (x * y - q * z), 1 - s * (x * x + z * z), s * (y * z + q * x)}, {s * (x * z + q * y), s * (y * z - q * x), 1 - s * (x * x + y * y)}}, {l[4], l[5], l[6]}};
    ApFromWorld(w, &at); ApMul(&own, &at, &all);
    memcpy(v->eye, all.t, 12); v->k = 540.0f / tanf(fov * 0.5f);
    return ApInv(&all, &v->inv);
}
/* out: right and down from the screen's centre, and how far ahead (0 or less: behind you) */
static int BhProject(const BhView* v, const float p[3], float out[3])
{
    float q[3]; BhOut(p, &v->inv, q);
    if (!BhFinite(q, 3)) return 0;
    out[2] = q[1]; out[0] = out[1] = 0;
    if (q[1] > 0.5f) { out[0] = q[0] / q[1] * v->k; out[1] = -q[2] / q[1] * v->k; }
    return 1;
}
/* The camera you look through: the one the game asked its markers with last, near you. */
static int BhCamera(const float you[3], BhView* v)
{
    ULONGLONG now = GetTickCount64(), best = 0; BhView t;
    for (int i = 0; i < BH_CAMS; i++) { ULONGLONG at = g_bhCamAt[i]; if (at + 300 < now || at <= best || !BhViewOf(g_bhCams[i], &t) || !(BhDist(t.eye, you) < 15.0f)) continue; best = at; *v = t; }
    return best != 0;
}
static float* BhW2S(float* out, void* camera, const float* position, int32_t width, int32_t height)
{
    int k = 0, old = 0;
    for (; k < BH_CAMS && g_bhCams[k] != camera; k++) if (g_bhCamAt[k] < g_bhCamAt[old]) old = k;
    if (k == BH_CAMS) { k = old; g_bhCams[k] = camera; }                     /* a new one takes the place of the one unused for longest */
    g_bhCamAt[k] = GetTickCount64();
    return g_bhW2SNext ? g_bhW2SNext(out, camera, position, width, height) : out;
}

/* ---- the choice ---- */
static int BhFlying(uint32_t ent);                                           /* bh_fire.h: rockets on their way to it */
static int BhHopeless(uint32_t ent, int wants);                              /* ... and whether it has had more than enough */
static struct { float wait; int good; const char* why; long looks; double worst; } g_eye;
static void BhEyesShow(void)
{
    AcquireSRWLockExclusive(&g_bhLock);
    for (int i = 0; i < g_bhLockN; i++) { const BhLock* l = &g_bhLocks[i]; g_bhShow[i] = (BhShow){l->t, l->locked ? 1.0f : bhClamp(l->age / BH_LOCK_FIRST, 0, 0.95f), l->locked, l->air}; }
    g_bhShowN = g_bhLockN;
    ReleaseSRWLockExclusive(&g_bhLock);
}
static void BhEyesShut(void) { if (g_bhLockN || g_bhShowN) { g_bhLockN = 0; BhEyesShow(); } }
/* Where an enemy stands for you: 0 in the lock area, 1 ahead, 2 behind. Without a camera: by the way the pack faces, and nothing is "in the area". */
static int BhTier(const BhView* v, const ApXf* pack, const float p[3])
{
    float o[3];
    if (v) { if (!BhProject(v, p, o) || !(o[2] > 0)) return 2; return o[2] > 0.5f && fabsf(o[0]) <= BH_AREA_W && fabsf(o[1]) <= BH_AREA_H ? 0 : 1; }
    float d = 0; for (int j = 0; j < 3; j++) d -= (p[j] - pack->t[j]) * pack->r[1][j];       /* ahead of you = the pack's -y */
    return d > 0 ? 1 : 2;
}
static void BhChoose(uint32_t me, float dt)
{
    ApXf pack; ULONGLONG at; float eye[3], q[3]; const char* why = NULL; BhView view; BhLock was[BH_LOCKS]; int wasN = g_bhLockN, casts = 0;
    AcquireSRWLockShared(&g_bhLock); pack = g_bhPackPose; at = g_bhPackAt; ReleaseSRWLockShared(&g_bhLock);
    uint32_t query = BhQuery(&why);
    if (query && g_eye.good < BH_EYE_SETTLE) { g_eye.good++; query = 0; why = "the mission's world settles"; }
    else if (!query) g_eye.good = 0;
    if (query && (at == 0 || GetTickCount64() - at > 500)) { query = 0; why = "the pack's place does not read"; }
    if (why != g_eye.why) { g_eye.why = why; EYE_LOG("eyes: %s%s", why ? "closed: " : "open", why ? why : ""); }
    if (!query) { BhEyesShut(); return; }
    BhState up; memset(&up, 0, sizeof up); up.th = BH_HOME + BH_LIFT; BhM pod = BhPod(&up);
    BhFromBuild(bhv(pod.t[0], pod.t[1], pod.t[2]), q); BhOut(q, &pack, eye);
    int n = BhScan(eye, BH_RANGE + BH_RANGE_KEEP), cam = BhCamera(pack.t, &view);
    if (n < 0) return;                                                       /* the list did not read this time: all stays */
    g_bhCandN = n; BhFriends(me); g_eye.looks++;
    memcpy(was, g_bhLocks, sizeof was);
    for (int i = 0; i < n; i++)
    {
        BhCand* c = &g_bhCands[i]; int held = 0; float mid[3] = {c->pos[0], c->pos[1], c->pos[2] + 1.0f};
        for (int k = 0; k < wasN; k++) held |= was[k].t.ent == c->ent;
        c->tier = BhTier(cam ? &view : NULL, &pack, mid);
        c->done = c->d < BH_RANGE_MIN || (!held && c->d > BH_RANGE) || BhFriendBeside(c->pos);
        c->rank = 1000.0f * (float)c->tier + c->d - (held ? BH_HOLD : 0) + (BhFlying(c->ent) >= BhWants(c->kind) || BhHopeless(c->ent, BhWants(c->kind)) ? 5000.0f : 0);    /* enough on its way: the others first */
    }
    g_bhLockN = 0;
    while (g_bhLockN < BH_LOCKS && casts < BH_EYE_CASTS)
    {
        int best = -1, old = -1; BhLock l; float p[3], off[3], size;
        for (int i = 0; i < n; i++) if (!g_bhCands[i].done && (best < 0 || g_bhCands[i].rank < g_bhCands[best].rank)) best = i;
        if (best < 0) break;
        BhCand* c = &g_bhCands[best]; c->done = 1;
        for (int k = 0; k < wasN; k++) if (was[k].t.ent == c->ent) old = k;
        if (old >= 0) l = was[old]; else memset(&l, 0, sizeof l);
        int body = BhMiddle(c->ref, off, &size);
        if (old < 0 || !l.body) memcpy(l.t.off, off, 12); else if (body) for (int k = 0; k < 3; k++) l.t.off[k] += (off[k] - l.t.off[k]) * 0.25f;       /* its middle moves as it moves: softly */
        if (old < 0 || body) l.t.size = size;
        l.body |= body; l.t.ent = c->ent; l.t.ref = c->ref; l.t.unit = BhUnitOf(c->ref); l.t.graph = l.t.unit ? BhGraphOf(l.t.unit) : 0; l.kind = c->kind; l.tier = c->tier; l.d = c->d;
        if (!BhTargetPoint(&l.t, p)) continue;
        casts++;
        l.hidden = BhBlocked(query, eye, p) ? l.hidden + dt : 0;
        if (old < 0 ? l.hidden > 0 : l.hidden > BH_HIDE_S) continue;
        g_bhLocks[g_bhLockN++] = l;
    }
}
/* Every update: locks are taken one after another, the best first. */
static void BhLockClock(float dt)
{
    int any = 0; static int lines;
    for (int i = 0; i < g_bhLockN; i++) any |= g_bhLocks[i].locked;
    for (int i = 0; i < g_bhLockN; i++)
    {
        BhLock* l = &g_bhLocks[i]; int wants = BhWants(l->kind);
        l->air = BhFlying(l->t.ent); l->need = wants > l->air && !BhHopeless(l->t.ent, wants) ? wants - l->air : 0;
    }
    for (int i = 0; i < g_bhLockN; i++)
    {
        BhLock* l = &g_bhLocks[i];
        if (l->locked || l->hidden > 0) continue;
        l->age += dt;
        if (l->age >= (any ? BH_LOCK_NEXT : BH_LOCK_FIRST))
        {
            l->locked = 1;
            if (lines++ < 200) EYE_LOG("lock: %08x (%016llx), %s, %.0f m away, %d rocket%s; %d of %d locked on", l->t.ent, (unsigned long long)l->kind, l->tier == 0 ? "in your lock area" : l->tier == 1 ? "in front" : "behind you",
                (double)l->d, l->need, l->need == 1 ? "" : "s", i + 1, g_bhLockN);
        }
        break;                                                               /* one at a time */
    }
}
/* Every game update. on: the worn Backhand is out. */
static void BhEyes(int on, uint32_t me, float dt)
{
    if (!on) { BhEyesShut(); g_eye.wait = BH_EYE_EVERY; g_eye.good = 0; return; }
    if (!(dt > 0 && dt < 1.0f)) dt = 0;
    g_eye.wait += dt;
    for (int i = 0; i < g_bhLockN;) if (BhEntityAlive(g_bhLocks[i].t.ent)) i++; else { g_bhLockN--; memmove(&g_bhLocks[i], &g_bhLocks[i + 1], (size_t)(g_bhLockN - i) * sizeof g_bhLocks[0]); }
    if (g_eye.wait >= BH_EYE_EVERY)
    {
        LARGE_INTEGER a, b; QueryPerformanceCounter(&a); BhChoose(me, g_eye.wait); QueryPerformanceCounter(&b); g_eye.wait = 0;
        double ms = g_bh.qpf.QuadPart ? 1000.0 * (double)(b.QuadPart - a.QuadPart) / (double)g_bh.qpf.QuadPart : 0;
        if (ms > 1.0 && ms > g_eye.worst * 1.5) { g_eye.worst = ms; EYE_LOG("eyes: the slowest look so far took %.2f ms", ms); }
    }
    BhLockClock(dt); BhEyesShow();
}

/* ---- the marks, render step ---- */
static void BhMarkTick(const ApXf* pack, int area)
{
    BhShow s[BH_LOCKS]; BhMark m[BH_LOCKS]; int n; BhView v; memset(m, 0, sizeof m);
    AcquireSRWLockShared(&g_bhLock); memcpy(s, g_bhShow, sizeof s); n = g_bhShowN; ReleaseSRWLockShared(&g_bhLock);
    int cam = BhCamera(pack->t, &v);
    for (int i = 0; i < n; i++)
    {
        float p[3], o[3];
        if (!cam || !BhTargetPoint(&s[i].t, p) || !BhProject(&v, p, o) || !(o[2] > 0.5f) || fabsf(o[0]) > 4000.0f || fabsf(o[1]) > 4000.0f) continue;
        m[i] = (BhMark){1, s[i].locked, s[i].air, o[0], o[1], bhClamp(0.85f * s[i].t.size / o[2] * v.k, 16.0f, 80.0f), s[i].k};
    }
    AcquireSRWLockExclusive(&g_bhLock); memcpy(g_bhMarks, m, sizeof m); g_bhMarkN = n; g_bhArea = area && cam; g_bhMarkAt = GetTickCount64(); ReleaseSRWLockExclusive(&g_bhLock);
}
#endif
