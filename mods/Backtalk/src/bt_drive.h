/* B/AR-23 Backtalk: puts the turret's nodes where bt_pose.h says, once a frame, in the engine's render step.
 *
 * The route is Attach Proof's / EXO-K's / the Cerberus' (all proven in game on build 25480438; the same addresses and byte
 * checks): set_local_pose on our own appended nodes, then one update_unit. Every node of ours is a child of the pack's node 13,
 * so the poses are in the pack's own frame and nothing of the Helldiver's body is read. 0.2.0: that node's place in the world is read,
 * and the target's (bt_eyes.h), to aim (bt_aim.h).
 *   game thread   BtTell: which pack is on your back, switched on or off, its rounds (the InterlockedExchange'd g_bt* words)
 *                 bt_fire.h: the rounds leave on this thread
 *   render step   BtFrame: the clock and the poses. Up to BT_PACKS packs: the one on your back, your teammates' (bt_mates.h), and ones
 *                 folding after a drop, a swap or a death; a pack is let go once it is folded and off everybody's back. */
#ifndef BT_DRIVE_H
#define BT_DRIVE_H
#include "bt_aim.h"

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
#define BT_PARENT 13                        /* the pack's node all of ours hang on */

#define BT_PACKS 8                          /* yours, three teammates', and ones still folding */
#define BT_MISS_FRAMES 60                   /* a pack whose unit does not read this many frames in a row is let go */
#define BT_DT_MAX 0.1f                      /* a hitch slows the arm, it never skips ahead */
#define BT_BARS 42                          /* 3 digits x 7 bars x amber / red */
#define BT_GONE 0.001f                      /* a dark bar's size */
#define BT_TRIES 5                          /* a unit without our nodes is looked at this often, 120 frames apart: it may still be loading */
#define BT_RESEND 120                       /* standing still: the same poses again every so many frames */

typedef void (*BtPoseFn)(uint32_t unit, int32_t node, const float* pose);
typedef void (*BtUpdateFn)(uintptr_t world, uintptr_t unit);
typedef uintptr_t (*BtWorldFn)(void);
typedef uint8_t (*BtHasNodeFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*BtNodeFn)(uint32_t unit, uint32_t name);
typedef void (*BtStepFn)(void* app);

static struct
{
    HfMod* mod; int state;                  /* 0 not looked at, 1 ready (hooked), -1 off this session */
    BtPoseFn pose; BtUpdateFn update; BtWorldFn world; HfFn_UnitFromHandle unitOf; HfFn_EntityDescriptor desc;
    BtHasNodeFn has; BtNodeFn node; BtStepFn step;
    uint32_t (*count)(uint32_t unit);       /* how many nodes a unit has */
    uintptr_t codeLo, codeHi;               /* helldivers2.exe, where the engine's functions are */
    LARGE_INTEGER qpf, last;
} g_bt;
static volatile LONG g_btStage;             /* render step -> game thread: the pack on your back: 0 not driven, else its stage + 1 */
static volatile LONG g_btLive, g_btPack, g_btOn, g_btOut, g_btRounds = -1;       /* in a mission; the pack on your back (0 none); switched on; on and nothing keeps it folded; its rounds (-1 unknown) */

typedef struct { uint32_t ent; float was[3], vel[3], pack[3], run[3]; int have; } BtLead;       /* how fast the target and you move */
typedef struct
{
    uint32_t ent, ref;                      /* the pack entity (0: free) and its unit once checked */
    int misses, still;                      /* frames its unit did not read; frames since the last send */
    BtAimer aim; uint32_t saw; float since; int said;       /* bt_aim.h; the target it turns to, for how long, whether it is told */
    BtLead lead; LONG shots; float ago;     /* bt_fire.h; the rounds seen fired, and how long ago the last one was */
    BtClock clock; int told;                /* the stage last logged */
    int mate;                               /* on a teammate's back when last driven */
    int shown;                              /* the number on the display x 2 + red; -1 not set yet */
    unsigned sends;
} BtPack;
static BtPack g_btPacks[BT_PACKS];
static uint32_t g_btBad, g_btBadLast; static int g_btBadWait, g_btBadTries;      /* a unit without our nodes (0: may be looked at again), the last such one, until when it is left alone, how often it was looked at */
static int g_btLines, g_aimLines;
#define BT_LOG(...) do { if (g_btLines < 200) { g_btLines++; HF_API(g_bt.mod)->log(g_bt.mod, __VA_ARGS__); } } while (0)

static int BtRd(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(g_bt.mod)->read(a, out, n) == 0; }
/* a unit by its reference, alive and the same one, or 0 */
static uintptr_t BtUnitOf(uint32_t ref)
{
    uint32_t back = 0;
    if (ref == 0 || ref == 0xFFFFFFFFu) return 0;
    uintptr_t u = (uintptr_t)g_bt.unitOf(ref);
    return u != 0 && BtRd(u + 0x8u, &back, 4) && back == ref ? u : 0;
}
/* an entity's unit reference, or 0 */
static uint32_t BtRefOf(uint32_t entity)
{
    uint32_t check = 0, ref = 0;
    if (entity == 0 || entity == 0xFFFFFFFFu) return 0;
    uintptr_t d = (uintptr_t)g_bt.desc(entity);
    return d != 0 && BtRd(d + 0x8u, &check, 4) && check == entity && BtRd(d + 0xCu, &ref, 4) ? ref : 0;
}
static int BtFinite(const float* p, int n) { for (int i = 0; i < n; i++) if (!isfinite(p[i])) return 0; return 1; }
#include "bt_key.h"
#include "bt_eyes.h"
#include "bt_fire.h"
/* A teammate's Backtalk, game thread -> render step, under g_btLock. pack 0: none. shots: rounds it has fired so far */
typedef struct { uint32_t pack; int rounds, out; LONG shots; BtTarget t; } BtSeat;
static BtSeat g_btSeats[BT_SEATS];
/* 1: this unit carries all our nodes, each where the table says */
static int BtFits(uint32_t ref, uint32_t ent)
{
    for (int k = 0; k < BT_NODES; k++)
        if (!g_bt.has(ref, kBtId[k]) || g_bt.node(ref, kBtId[k]) != (uint32_t)(BT_NODE0 + k))
        {
            if (ref != g_btBadLast) g_btBadTries = 0;          /* each unit has its own tries */
            g_btBad = g_btBadLast = ref; g_btBadWait = BT_RESEND; g_btBadTries++;
            BT_LOG("arm: pack %u (unit %08x) has no node %s at %d: %s", ent, ref, kBtName[k], BT_NODE0 + k, g_btBadTries < BT_TRIES ? "looked at again in a moment" : "it is left alone");
            return 0;
        }
    BT_LOG("arm: pack %u (unit %08x): all %d nodes in place", ent, ref, BT_NODES);
    return 1;
}
static void BtSendParts(uint32_t ref, const BtState* s)
{
    ApXf out[BT_MOVING];
    BtPose(s, out);
    for (int k = 0; k < BT_MOVING; k++)
    {
        float p[16];
        memcpy(p, out[k].r, 36); memcpy(p + 9, out[k].t, 12); p[12] = p[13] = p[14] = 1.0f; p[15] = kBtRest[k][15];
        if (BtFinite(p, 15)) g_bt.pose(ref, BT_NODE0 + k, p);
    }
}
static void BtSendDigits(uint32_t ref, int rounds, int red)
{
    int d[3]; BtDigits(rounds, d);
    for (int b = 0; b < BT_BARS; b++)
    {
        int isRed = b >= BT_BARS / 2, k = b % (BT_BARS / 2), lit = rounds >= 0 && isRed == red && (BtBars(d[k / 7]) >> (k % 7) & 1u);
        float p[16]; memcpy(p, kBtRest[BT_YA0A + b], sizeof p); p[12] = p[13] = p[14] = lit ? 1.0f : BT_GONE;
        g_bt.pose(ref, BT_NODE0 + BT_YA0A + b, p);
    }
}
static const char* BtStage(int mode) { return mode == BT_FOLDED ? "folded" : mode == BT_OPENING ? "unfolding" : mode == BT_SWEEP ? "out" : "folding"; }

/* One pack this frame. worn: 0 on nobody's back, 1 on yours, 2 on a teammate's (mate says the rest). 0: done with it. */
static int BtDrive(BtPack* s, int worn, int on, int rounds, const BtSeat* mate, float dt)
{
    uint32_t ref = BtRefOf(s->ent); uintptr_t unit = ref ? BtUnitOf(ref) : 0;
    if (!unit) { if (++s->misses < BT_MISS_FRAMES) return 1; BT_LOG("arm: pack %u is gone (%s)", s->ent, BtStage(s->clock.mode)); return 0; }
    s->misses = 0;
    if (ref != s->ref)                      /* new here, or the game gave it another unit: everything is sent again */
    {
        if (ref == g_btBad || !BtFits(ref, s->ent)) return 0;
        s->ref = ref; s->shown = -1; s->still = BT_RESEND;
    }
    int was = s->clock.mode, number = rounds >= 0 ? rounds * 2 + (rounds <= (int)(BT_RED_SHARE * (float)BT_FULL)) : s->shown, sent = 0;
    BtState st; BtTarget t; ApXf pack, inv; BtV at = btv(0, 0, 0); float p[3]; int see = 0;
    int held; memset(&t, 0, sizeof t);
    if ((held = worn && BtNodeWorld(ref, BT_PARENT, &pack)) != 0)
    {
        if (mate) t = mate->t; else { AcquireSRWLockExclusive(&g_btLock); g_btPackPose = pack; g_btPackAt = GetTickCount64(); g_btPackEnt = s->ent; t = g_btTarget; ReleaseSRWLockExclusive(&g_btLock); }
        if (on && t.ent && s->clock.mode == BT_SWEEP && BtTargetPoint(&t, p) && ApInv(&pack, &inv)) { float q[3]; BtMove(p, &inv, q); at = BtToBuild(q); see = 1; if (!mate) BtMarkTick(p, t.size, pack.t, t.ent, s->aim.aimed, g_btShots); }
    }
    BtAimStep(&s->aim, &s->clock, worn && on, see ? t.ent : 0, at, dt, &st);
    if (held && !mate) BtMuzzleTell(&s->lead, &s->aim, &pack, see ? t.ent : 0, p, dt);
    LONG fired = mate ? mate->shots : g_btShots;
    if (worn && s->shots != fired) { s->shots = fired; s->ago = 0; } else s->ago += dt;
    if (s->ago < 0.2f && s->clock.mode == BT_SWEEP) BtKick(&st, s->ago);
    if ((see ? t.ent : 0) != s->saw) { s->saw = see ? t.ent : 0; s->since = 0; s->said = 0; }
    s->since += dt;
    if (s->saw && s->aim.aimed && !s->said && !mate)
    {
        s->said = 1;
        if (g_aimLines++ < 120) HF_API(g_bt.mod)->log(g_bt.mod, "aim: on %08x after %.2f s: turn %.0f, tilt %.0f, lift %.2f", s->saw, (double)s->since, (double)s->aim.yaw, (double)s->aim.pitch, (double)s->aim.lift);
    }
    if (was != BT_FOLDED || s->clock.mode != BT_FOLDED || ++s->still >= BT_RESEND)
    {
        BtSendParts(ref, &st);
        if (s->still >= BT_RESEND && s->shown >= 0) BtSendDigits(ref, s->shown / 2, s->shown & 1);
        s->still = 0; sent = 1;
    }
    if (worn && number != s->shown && number >= 0) { BtSendDigits(ref, number / 2, number & 1); s->shown = number; sent = 1; }
    if (sent) { uintptr_t w = g_bt.world(); if (w) g_bt.update(w, unit); s->sends++; }
    if (s->told != s->clock.mode)
    {
        s->told = s->clock.mode;
        BT_LOG("arm: pack %u: %s (%s, display %d%s)", s->ent, BtStage(s->clock.mode), mate ? "on a teammate's back" : worn ? on ? "on your back, out" : "on your back, off or empty or lying down" : "off your back",
            s->shown < 0 ? -1 : s->shown / 2, s->shown >= 0 && (s->shown & 1) ? " red" : "");
    }
    return worn || s->clock.mode != BT_FOLDED;
}
static void BtFrame(float dt)
{
    uint32_t worn = (uint32_t)g_btPack; int on = g_btOut != 0, rounds = (int)g_btRounds; LONG stage = 0; BtSeat seats[BT_SEATS];
    dt = !(dt > 0) ? 0 : dt > BT_DT_MAX ? BT_DT_MAX : dt;
    if (!g_btLive) { memset(g_btPacks, 0, sizeof g_btPacks); g_btBad = g_btBadLast = 0; g_btBadWait = g_btBadTries = 0; InterlockedExchange(&g_btStage, 0); return; }      /* no mission: touch nothing, forget all */
    if (g_btBadWait > 0 && --g_btBadWait == 0 && g_btBadTries < BT_TRIES) g_btBad = 0;
    AcquireSRWLockShared(&g_btLock); memcpy(seats, g_btSeats, sizeof seats); ReleaseSRWLockShared(&g_btLock);
    for (int w = 0; w <= BT_SEATS; w++)     /* yours, then the teammates': each gets a place here */
    {
        uint32_t who = w ? seats[w - 1].pack : worn; int have = who == 0;
        for (int i = 0; i < BT_PACKS; i++) have |= g_btPacks[i].ent == who;
        if (have) continue;
        uint32_t ref = BtRefOf(who); int at = 0;
        if (ref != 0 && ref != g_btBad && BtUnitOf(ref) != 0)
        {
            while (at < BT_PACKS - 1 && g_btPacks[at].ent != 0) at++;       /* none free: the last one stays as it stands */
            memset(&g_btPacks[at], 0, sizeof g_btPacks[at]); g_btPacks[at].ent = who; g_btPacks[at].shown = -1; g_btPacks[at].told = -1; g_btPacks[at].shots = w ? seats[w - 1].shots : g_btShots; g_btPacks[at].ago = 9;
        }
    }
    for (int i = 0; i < BT_PACKS; i++)
    {
        BtPack* p = &g_btPacks[i]; const BtSeat* mate = NULL; int mine = p->ent == worn;
        if (p->ent == 0) continue;
        for (int k = 0; k < BT_SEATS && !mine; k++) if (seats[k].pack == p->ent) mate = &seats[k];
        if (p->mate != (mate != NULL)) { p->mate = mate != NULL; p->shots = mate ? mate->shots : g_btShots; }        /* handed over: the other count of rounds */
        if (!BtDrive(p, mine ? 1 : mate ? 2 : 0, mate ? mate->out && mate->rounds != 0 : on, mate ? mate->rounds : rounds, mate, dt)) memset(p, 0, sizeof *p);
        else if (mine) stage = p->clock.mode + 1;
    }
    InterlockedExchange(&g_btStage, stage);
}
static void BtRenderStep(void* app)
{
    if (g_bt.state == 1)
    {
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        double dt = g_bt.last.QuadPart && g_bt.qpf.QuadPart ? (double)(now.QuadPart - g_bt.last.QuadPart) / (double)g_bt.qpf.QuadPart : 0.0;
        g_bt.last = now;
        BtFrame((float)dt);
    }
    g_bt.step(app);
}
/* Looked at once a session, at the first mission. 1: the arm can move. */
static int BtReady(HfMod* mod, int buildOk)
{
    const HfApi* hf = HF_API(mod); const char* why = NULL;
    if (g_bt.state) return g_bt.state > 0;
    g_bt.state = -1; g_bt.mod = mod;
    int pins = hf->size >= offsetof(HfApi, hook_ex) + sizeof(void*) && hf->code_matches != NULL && hf->hook_ex != NULL && hf->module_base != NULL;
    uintptr_t exe = buildOk && pins ? hf->module_base("helldivers2.exe", NULL) : 0, game = buildOk && pins ? hf->module_base("game.dll", NULL) : 0;
    uint64_t engine = 0, units = 0, has = 0, node = 0, count = 0;
    size_t size = exe ? ((IMAGE_NT_HEADERS64*)(exe + (uintptr_t)((IMAGE_DOS_HEADER*)exe)->e_lfanew))->OptionalHeader.SizeOfImage : 0;
    if (!exe || !game) why = "another game build, or a loader that cannot check code";
    else if (!hf->code_matches(exe + X_SET_POSE, X_SET_POSE_PIN) || !hf->code_matches(exe + X_UPDATE, X_UPDATE_PIN) || !hf->code_matches(exe + X_WORLD, X_WORLD_PIN) ||
             !hf->code_matches(exe + X_RENDER_STEP, X_RENDER_STEP_PIN)) why = "an engine function's bytes differ";
    else if ((g_bt.unitOf = hf_fn_UnitFromHandle(mod)) == NULL || (g_bt.desc = hf_fn_EntityDescriptor(mod)) == NULL) why = "the loader does not know the unit or entity lookup";
    else if (!BtRd(game + G_ENGINE, &engine, 8) || !BtRd((uintptr_t)engine + 0x18u, &units, 8) || !BtRd((uintptr_t)units + UNIT_HAS_NODE, &has, 8) ||
             !BtRd((uintptr_t)units + UNIT_NODE, &node, 8) || !BtRd((uintptr_t)units + UNIT_COUNT, &count, 8) ||
             has - exe >= size || node - exe >= size || count - exe >= size) why = "the engine's unit functions do not read";
    else
    {
        g_bt.has = (BtHasNodeFn)(uintptr_t)has; g_bt.node = (BtNodeFn)(uintptr_t)node; g_bt.count = (BtCountFn)(uintptr_t)count;
        g_bt.codeLo = exe; g_bt.codeHi = exe + size;
        g_bt.pose = (BtPoseFn)(exe + X_SET_POSE); g_bt.update = (BtUpdateFn)(exe + X_UPDATE); g_bt.world = (BtWorldFn)(exe + X_WORLD);
        QueryPerformanceFrequency(&g_bt.qpf);
        if (hf->hook_ex(mod, exe + X_RENDER_STEP, (void*)BtRenderStep, (void**)&g_bt.step, 0) != 0) why = "the render step could not be hooked";
        else { g_bt.state = 1; BtKeySetUp(mod, game); }
    }
    hf->log(mod, "arm: %s%s", why == NULL ? "ready (render step hooked)" : "OFF this session, the pack stays folded: ", why == NULL ? "" : why);
    return g_bt.state > 0;
}
#endif
