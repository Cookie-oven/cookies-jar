/* B/MLS-6 Backhand: puts the battery's nodes where bh_pose.h says, once a frame, in the engine's render step.
 *
 * The Backtalk's route (bt_drive.h 0.4.1, itself Attach Proof's / EXO-K's / the Cerberus': proven in game on build 25480438; the same
 * addresses and byte checks): set_local_pose on our own appended nodes, then one update_unit. Every node of ours is a child of the pack's
 * node 13, so the poses are in the pack's own frame; only that node's place in the world is read (to see you lie down).
 *   game thread   Update (backhand.c): which pack is on your back, switched on or off (bh_key.h), its rockets (g_bhShare), what it aims at and
 *                 which tubes fire (bh_eyes.h, bh_fire.h)
 *   render step   BhFrame: the movement, the aim and the poses. Up to BH_PACKS packs: the one on your back, your teammates' (bh_mates.h), and ones folding after a drop, a swap or
 *                 a death. Nothing moves while the game thread is silent (loading, the mod unloaded); a pack is let go once it stands still, folded, off your back. */
#ifndef BH_DRIVE_H
#define BH_DRIVE_H
#include "bh_pose.h"

#define X_RENDER_STEP 0x689BC0u
#define X_RENDER_STEP_PIN "48 83 EC 58 33 C0 4C 8D 05 EB 71 00 01 48 89 44 24 30 48 8D 54 24 40 89 44 24 38 48 81 C1 90 01"
#define X_SET_POSE 0x1FCAD0u
#define X_SET_POSE_PIN "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8 D6 0D EA FF 48 8B C8 48 8B F0"
#define X_UPDATE 0x1B2DC0u
#define X_UPDATE_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8D AC 24 30 F8 FF FF"
#define X_WORLD 0x317DE0u
#define X_WORLD_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 12 84 6F 01 33 C9 0F 57 C0 8B D1 8B D9 44"
#define G_ENGINE 0x3326308u                 /* game.dll: the engine's API; its +0x18 the units' functions */
#define UNIT_HAS_NODE 0x6D0u
#define UNIT_NODE 0x6D8u
#define UNIT_COUNT 0x4F8u                   /* Unit.num_scene_graph_items */
#define BH_PARENT 13                        /* the pack's node all of ours hang on */

#define BH_PACKS 8
#define BH_MISS_FRAMES 60                   /* a pack whose unit does not read this many frames in a row is let go */
#define BH_DT_MAX 0.1f                      /* a hitch slows the arm, it never skips ahead */
#define BH_BARS 28                          /* 2 digits x 7 bars x amber / red */
#define BH_RESEND 120                       /* standing still: the same poses again every so many frames */
#define BH_TRIES 5                          /* a unit without our nodes is looked at this often, BH_RESEND frames apart: it may still be loading */
#define BH_BEAT_MS 500                      /* no word from the game thread for this long: everything stands still */
_Static_assert(BH_YA1A == BH_MOVING && BH_YR1A == BH_YA1A + BH_BARS / 2 && BH_NODES == BH_YA1A + BH_BARS, "the digits follow the moving parts");

typedef void (*BhPoseFn)(uint32_t unit, int32_t node, const float* pose);
typedef void (*BhUpdateFn)(uintptr_t world, uintptr_t unit);
typedef uintptr_t (*BhWorldFn)(void);
typedef uint8_t (*BhHasNodeFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*BhNodeFn)(uint32_t unit, uint32_t name);
typedef uintptr_t (*BhGraphFn)(uintptr_t unit);
typedef void (*BhStepFn)(void* app);
typedef uint32_t (*BhCountFn)(uint32_t unit);

static struct
{
    HfMod* mod; int state;                  /* 0 not looked at, 1 ready (hooked), -1 off this session */
    BhPoseFn pose; BhUpdateFn update; BhWorldFn world; HfFn_UnitFromHandle unitOf; HfFn_EntityDescriptor desc;
    BhHasNodeFn has; BhNodeFn node; BhCountFn count; BhStepFn step;
    uintptr_t codeLo, codeHi;               /* helldivers2.exe, where the engine's functions are */
    LARGE_INTEGER qpf, last;
} g_bh;
/* in a mission; switched on; on and nothing keeps it folded */
static volatile LONG g_bhLive, g_bhOn, g_bhOut;
/* The pack on your back and its rockets, always changed together: one word, so neither thread ever sees one pack with another's count. Bits
 * 63-32 the pack (0 none), 31-16 its count + 1 (0 unknown). */
static volatile LONG64 g_bhShare;
static LONG64 BhShare(uint32_t pack, int rounds) { return (LONG64)((uint64_t)pack << 32 | (uint64_t)(uint16_t)(rounds < 0 ? 0 : rounds + 1) << 16); }
static uint32_t BhSharePack(LONG64 w) { return (uint32_t)((uint64_t)w >> 32); }
static int BhShareRounds(LONG64 w) { return (int)((uint64_t)w >> 16 & 0xFFFFu) - 1; }
static SRWLOCK g_bhLock = SRWLOCK_INIT;     /* guards the next line and what bh_eyes.h and bh_fire.h say it does */
static ApXf g_bhPackPose; static ULONGLONG g_bhPackAt; static uint32_t g_bhPackEnt;      /* render step -> game thread: the worn pack's frame in the world, when, and whose */
static volatile LONG64 g_bhBeat;            /* the game thread's last update, ms */

typedef struct
{
    uint32_t ent, ref;                      /* the pack entity (0: free) and its unit once checked */
    int misses, still;                      /* frames its unit did not read; frames since the last send */
    BhMove move; int told;                  /* the stage last logged */
    int rounds, shown;                      /* its rockets now, -1 unknown; the number on the display x 2 + red, -1 not set yet */
} BhPack;
static BhPack g_bhPacks[BH_PACKS];
static uint32_t g_bhBad, g_bhBadLast; static int g_bhBadWait, g_bhBadTries;      /* a unit without our nodes (0: may be looked at again), the last such one, until when it is left alone, how often it was looked at */
static int g_bhLines;
#define BH_LOG(...) do { if (g_bhLines < 600) { g_bhLines++; HF_API(g_bh.mod)->log(g_bh.mod, __VA_ARGS__); } } while (0)

static int BhRd(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(g_bh.mod)->read(a, out, n) == 0; }
/* The game's u32 hash maps: {u64 buckets, u32 capacity, u32 empty key, u32 multiplier}, buckets {u32 key, u32 value}. */
static int BhMap(uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20]; uint64_t buckets; uint32_t capacity, empty, multiplier;
    if (!BhRd(header, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 1048576u || key == empty) return 0;
    uint32_t start = key * multiplier, probes = capacity < 4096u ? capacity : 4096u;
    for (uint32_t i = 0; i < probes; i++)
    {
        uint32_t pair[2];
        if (!BhRd((uintptr_t)(buckets + (uint64_t)((start + i) % capacity) * 8), pair, 8)) return 0;
        if (pair[0] == key) { if (pair[1] == 0xFFFFFFFFu) return 0; *value = pair[1]; return 1; }
        if (pair[0] == empty) return 0;
    }
    return 0;
}
/* a unit by its reference, alive and the same one, or 0 */
static uintptr_t BhUnitOf(uint32_t ref)
{
    uint32_t back = 0;
    if (ref == 0 || ref == 0xFFFFFFFFu) return 0;
    uintptr_t u = (uintptr_t)g_bh.unitOf(ref);
    return u != 0 && BhRd(u + 0x8u, &back, 4) && back == ref ? u : 0;
}
/* an entity's unit reference, or 0 */
static uint32_t BhRefOf(uint32_t entity)
{
    uint32_t check = 0, ref = 0;
    if (entity == 0 || entity == 0xFFFFFFFFu) return 0;
    uintptr_t d = (uintptr_t)g_bh.desc(entity);
    return d != 0 && BhRd(d + 0x8u, &check, 4) && check == entity && BhRd(d + 0xCu, &ref, 4) ? ref : 0;
}
static int BhFinite(const float* p, int n) { for (int i = 0; i < n; i++) if (!isfinite(p[i])) return 0; return 1; }
/* a node's world matrix as it must look (the Backtalk's check): three real axes, a place on the map */
static int BhPoseOk(const float w[16])
{
    if (!BhFinite(w, 16)) return 0;
    for (int k = 0; k < 3; k++) { float l = sqrtf(w[4 * k] * w[4 * k] + w[4 * k + 1] * w[4 * k + 1] + w[4 * k + 2] * w[4 * k + 2]); if (!(l > 0.2f && l < 5.0f)) return 0; }
    return fabsf(w[12]) < 100000.0f && fabsf(w[13]) < 100000.0f && fabsf(w[14]) < 100000.0f;
}
/* A node's world pose: the unit's table +0xE8 gives its scene graph, whose +0x28 holds 64 bytes a node */
static int BhNodeWorld(uintptr_t unit, int node, ApXf* o)
{
    float w[16]; uintptr_t table = 0, graph = 0, sg, worlds = 0;
    if (unit == 0 || !BhRd(unit, &table, 8) || !BhRd(table + 0xE8u, &graph, 8) || graph < g_bh.codeLo || graph >= g_bh.codeHi) return 0;
    if ((sg = ((BhGraphFn)graph)(unit)) < 0x10000 || !BhRd(sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !BhRd(worlds + (uintptr_t)node * 64u, w, 64) || !BhPoseOk(w)) return 0;
    ApFromWorld(w, o);
    return 1;
}
#include "bh_key.h"
#include "bh_eyes.h"
#include "bh_fire.h"
#include "bh_marks.h"

/* A teammate's Backhand, game thread -> render step, under g_bhLock. pack 0: none. shot: tubes that fired since the last frame */
typedef struct { uint32_t pack; int rounds, out; unsigned shot; BhOrder o; } BhSeat;
static BhSeat g_bhSeats[BH_SEATS];

/* 1: this unit carries all our nodes, each where the table says */
static int BhFits(uint32_t ref, uint32_t ent)
{
    for (int k = 0; k < BH_NODES; k++)
        if (!g_bh.has(ref, kBhId[k]) || g_bh.node(ref, kBhId[k]) != (uint32_t)(BH_NODE0 + k))
        {
            BH_LOG("arm: pack %u (unit %08x) has no node %s at %d: it is left alone", ent, ref, kBhName[k], BH_NODE0 + k);
            if (ref != g_bhBadLast) g_bhBadTries = 0;          /* each unit has its own tries */
            g_bhBad = g_bhBadLast = ref; g_bhBadWait = BH_RESEND; g_bhBadTries++;
            return 0;
        }
    BH_LOG("arm: pack %u (unit %08x): all %d nodes in place", ent, ref, BH_NODES);
    return 1;
}
static void BhSendParts(uint32_t ref, const BhState* s)
{
    BhPart out[BH_MOVING];
    BhPose(s, out);
    for (int k = 0; k < BH_MOVING; k++)
    {
        float p[16];
        memcpy(p, out[k].x.r, 36); memcpy(p + 9, out[k].x.t, 12); memcpy(p + 12, out[k].s, 12); p[15] = kBhRest[k][15];
        if (BhFinite(p, 15)) g_bh.pose(ref, BH_NODE0 + k, p);
    }
}
static void BhSendDigits(uint32_t ref, int rounds, int red)
{
    int d[2]; BhDigits(rounds, d);
    for (int b = 0; b < BH_BARS; b++)
    {
        int isRed = b >= BH_BARS / 2, k = b % (BH_BARS / 2), lit = rounds >= 0 && isRed == red && (BhBars(d[k / 7]) >> (k % 7) & 1u);
        float p[16]; memcpy(p, kBhRest[BH_YA1A + b], sizeof p); p[12] = p[13] = p[14] = lit ? 1.0f : BH_GONE;
        g_bh.pose(ref, BH_NODE0 + BH_YA1A + b, p);
    }
}
static int BhStage(const BhMove* m) { return m->loading ? 4 : m->out <= 0 ? 0 : m->out >= 1 && !m->down ? 2 : m->down ? 3 : 1; }
static const char* const kBhStage[5] = {"folded", "unfolding", "out", "folding", "loading"};

/* One pack this frame. worn: 0 on nobody's back, 1 on yours, 2 on a teammate's (mate says the rest). 0: done with it. */
static int BhDrive(BhPack* s, int worn, int on, int rounds, const BhSeat* mate, float dt)
{
    uint32_t ref = BhRefOf(s->ent); uintptr_t unit = ref ? BhUnitOf(ref) : 0; BhState st; ApXf pack;
    if (!unit) { if (++s->misses < BH_MISS_FRAMES) return 1; BH_LOG("arm: pack %u is gone (%s)", s->ent, kBhStage[BhStage(&s->move)]); return 0; }
    s->misses = 0;
    if (ref != s->ref)                      /* new here, or the game gave it another unit: everything is sent again */
    {
        if (ref == g_bhBad || !BhFits(ref, s->ent)) return 0;
        s->ref = ref; s->shown = -1; s->still = BH_RESEND;
    }
    /* its count; off your back or unreadable: what it had then */
    if (worn && rounds >= 0) s->rounds = rounds;
    unsigned tubes = s->move.empty; int left = 0, quiet, sent = 0, placed = 0;
    if (mate) for (int k = 0; k < BH_TUBES; k++) if (mate->shot >> k & 1u) BhShoot(&s->move, k);
    for (unsigned k = 0, gone = BhShotTake(s->ent, &left); k < BH_TUBES; k++) if (gone >> k & 1u) { BhShoot(&s->move, (int)k); s->rounds = left; }
    int have = s->rounds; quiet = BhIdle(&s->move, have) && !(worn && on);
    if (worn && !(mate && !on)) placed = BhNodeWorld(unit, BH_PARENT, &pack);
    if (worn == 1 && placed) { AcquireSRWLockExclusive(&g_bhLock); g_bhPackPose = pack; g_bhPackEnt = s->ent; g_bhPackAt = GetTickCount64(); ReleaseSRWLockExclusive(&g_bhLock); }
    BhStep(&s->move, worn && on, have, dt);
    if (worn && on)
    {
        BhOrder o; float p[3], yaw = 0, pitch = 0; int see = 0, aimed; ApXf inv;
        if (mate) o = mate->o; else { AcquireSRWLockShared(&g_bhLock); o = g_bhOrder; ReleaseSRWLockShared(&g_bhLock); }
        int fresh = GetTickCount64() - o.when < 300;
        if (fresh && o.have && placed && BhTargetPoint(&o.t, p) && ApInv(&pack, &inv)) { float q[3]; BhOut(p, &inv, q); BhAngles(BhToBuild(q), &yaw, &pitch); see = 1; }
        aimed = BhAimStep(&s->move, see, yaw, pitch, dt);
        if (fresh && o.fill) BhAskFill(&s->move, have);
        if (placed && worn == 1) { BhStateOf(&s->move, have, &st); BhPodTell(s->ent, see ? o.t.ent : 0, aimed, ~s->move.empty & 0x3Fu, &st, &pack); BhMarkTick(&pack, 1); }
    }
    else if (worn == 1 && placed) { BhStateOf(&s->move, have, &st); BhPodTell(s->ent, 0, 0, ~s->move.empty & 0x3Fu, &st, &pack); }      /* off: its tubes are still told, so none stays marked as just fired */
    int number = have >= 0 ? have * 2 + (have <= (int)(BH_RED_SHARE * (float)BH_FULL)) : s->shown;
    if (s->move.empty != tubes) quiet = 0;  /* its count went below its tubes while it stood still */
    if (!quiet || ++s->still >= BH_RESEND)
    {
        BhStateOf(&s->move, have, &st); BhSendParts(ref, &st);
        if (s->still >= BH_RESEND && s->shown >= 0) BhSendDigits(ref, s->shown / 2, s->shown & 1);
        s->still = 0; sent = 1;
    }
    if (number != s->shown && number >= 0) { BhSendDigits(ref, number / 2, number & 1); s->shown = number; sent = 1; }
    if (sent) { uintptr_t w = g_bh.world(); if (w) g_bh.update(w, unit); }
    int stage = BhStage(&s->move);
    if (s->told != stage)
    {
        s->told = stage;
        BH_LOG("arm: pack %u: %s (%s, %d in the tubes, display %d%s)", s->ent, kBhStage[stage], worn == 2 ? "on a teammate's back" : worn ? on ? "on your back, on" : "on your back, off or empty or lying down" : "off your back",
            BhLoaded(&s->move), s->shown < 0 ? -1 : s->shown / 2, s->shown >= 0 && (s->shown & 1) ? " red" : "");
    }
    return worn || !BhIdle(&s->move, s->rounds);
}
static void BhFrame(float dt)
{
    LONG64 share = g_bhShare; uint32_t worn = BhSharePack(share); int on = g_bhOut != 0, rounds = BhShareRounds(share); BhSeat seats[BH_SEATS];       /* the word first: a new pack is named only after the switch is off */
    dt = !(dt > 0) ? 0 : dt > BH_DT_MAX ? BH_DT_MAX : dt;
    if (!g_bhLive) { memset(g_bhPacks, 0, sizeof g_bhPacks); g_bhBad = g_bhBadLast = 0; g_bhBadWait = g_bhBadTries = 0; return; }      /* no mission: touch nothing, forget all */
    if ((LONG64)GetTickCount64() - g_bhBeat > BH_BEAT_MS) return;
    if (g_bhBadWait > 0 && --g_bhBadWait == 0 && g_bhBadTries < BH_TRIES) g_bhBad = 0;
    AcquireSRWLockExclusive(&g_bhLock); memcpy(seats, g_bhSeats, sizeof seats); for (int i = 0; i < BH_SEATS; i++) g_bhSeats[i].shot = 0; ReleaseSRWLockExclusive(&g_bhLock);
    for (int w = 0; w <= BH_SEATS; w++)                                      /* yours, then the teammates': each gets a place here */
    {
        uint32_t who = w ? seats[w - 1].pack : worn; int have = who == 0;
        for (int i = 0; i < BH_PACKS; i++) have |= g_bhPacks[i].ent == who;
        if (have) continue;
        uint32_t ref = BhRefOf(who); int at = 0;
        if (ref != 0 && ref != g_bhBad && BhUnitOf(ref) != 0)
        {
            while (at < BH_PACKS - 1 && g_bhPacks[at].ent != 0) at++;       /* none free: the last one stays as it stands */
            memset(&g_bhPacks[at], 0, sizeof g_bhPacks[at]); g_bhPacks[at].ent = who; g_bhPacks[at].rounds = g_bhPacks[at].shown = g_bhPacks[at].told = -1;
        }
    }
    for (int i = 0; i < BH_PACKS; i++)
    {
        BhPack* p = &g_bhPacks[i]; const BhSeat* mate = NULL; int mine = p->ent == worn;
        if (p->ent == 0) continue;
        for (int k = 0; k < BH_SEATS && !mine; k++) if (seats[k].pack == p->ent) mate = &seats[k];
        if (!BhDrive(p, mine ? 1 : mate ? 2 : 0, mate ? mate->out && mate->rounds != 0 : on, mate ? mate->rounds : rounds, mate, dt)) memset(p, 0, sizeof *p);
    }
}
static void BhRenderStep(void* app)
{
    if (g_bh.state == 1)
    {
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        double dt = g_bh.last.QuadPart && g_bh.qpf.QuadPart ? (double)(now.QuadPart - g_bh.last.QuadPart) / (double)g_bh.qpf.QuadPart : 0.0;
        g_bh.last = now;
        BhFrame((float)dt);
    }
    g_bh.step(app);
}
/* Looked at once a session, at the first mission. 1: the arm can move. */
static int BhReady(HfMod* mod, int buildOk)
{
    const HfApi* hf = HF_API(mod); const char* why = NULL;
    if (g_bh.state) return g_bh.state > 0;
    g_bh.state = -1; g_bh.mod = mod;
    int pins = hf->size >= offsetof(HfApi, hook_ex) + sizeof(void*) && hf->code_matches != NULL && hf->hook_ex != NULL && hf->module_base != NULL;
    uintptr_t exe = buildOk && pins ? hf->module_base("helldivers2.exe", NULL) : 0, game = buildOk && pins ? hf->module_base("game.dll", NULL) : 0;
    uint64_t engine = 0, units = 0, has = 0, node = 0, count = 0;
    size_t size = exe ? ((IMAGE_NT_HEADERS64*)(exe + (uintptr_t)((IMAGE_DOS_HEADER*)exe)->e_lfanew))->OptionalHeader.SizeOfImage : 0;
    if (!exe || !game) why = "another game build, or a loader that cannot check code";
    else if (!hf->code_matches(exe + X_SET_POSE, X_SET_POSE_PIN) || !hf->code_matches(exe + X_UPDATE, X_UPDATE_PIN) || !hf->code_matches(exe + X_WORLD, X_WORLD_PIN) ||
             !hf->code_matches(exe + X_RENDER_STEP, X_RENDER_STEP_PIN)) why = "an engine function's bytes differ";
    else if ((g_bh.unitOf = hf_fn_UnitFromHandle(mod)) == NULL || (g_bh.desc = hf_fn_EntityDescriptor(mod)) == NULL) why = "the loader does not know the unit or entity lookup";
    else if (!BhRd(game + G_ENGINE, &engine, 8) || !BhRd((uintptr_t)engine + 0x18u, &units, 8) || !BhRd((uintptr_t)units + UNIT_HAS_NODE, &has, 8) ||
             !BhRd((uintptr_t)units + UNIT_NODE, &node, 8) || !BhRd((uintptr_t)units + UNIT_COUNT, &count, 8) || has - exe >= size || node - exe >= size || count - exe >= size) why = "the engine's unit functions do not read";
    else
    {
        g_bh.has = (BhHasNodeFn)(uintptr_t)has; g_bh.node = (BhNodeFn)(uintptr_t)node; g_bh.count = (BhCountFn)(uintptr_t)count; g_bh.codeLo = exe; g_bh.codeHi = exe + size;
        g_bh.pose = (BhPoseFn)(exe + X_SET_POSE); g_bh.update = (BhUpdateFn)(exe + X_UPDATE); g_bh.world = (BhWorldFn)(exe + X_WORLD);
        QueryPerformanceFrequency(&g_bh.qpf);
        if (hf->hook_ex(mod, exe + X_RENDER_STEP, (void*)BhRenderStep, (void**)&g_bh.step, 0) != 0) why = "the render step could not be hooked";
        else { g_bh.state = 1; BhKeySetUp(mod, game); }
    }
    hf->log(mod, "arm: %s%s", why == NULL ? "ready (render step hooked)" : "OFF this session, the pack stays folded: ", why == NULL ? "" : why);
    return g_bh.state > 0;
}
#endif
