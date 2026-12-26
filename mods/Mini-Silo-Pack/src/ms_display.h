/* ms_display.h: what the pack and the pointer show, driven on their own nodes in the engine's render step.
 *
 * 0.2.0 LIVE COUNTERS (user 12-16 "fix display" -> picked "Live count", round 18 sketch, "red at 00"). The pack's display and the
 * pointer's counter carry 7-bar digits whose lit bars each sit on a node of their own (the model builds:
 * port/rocket-silo-pack-model/game/build_silo.py, game/pointer/build_pointer.py; the node tables come with them, ms_pack_digits.h /
 * ms_ptr_digits.h). A bar rests at scale 0.001 (hidden); lighting it = its node at scale 1. Dim "ghost" bars under them always show.
 *   pack     2 digits, amber; red at 0; "--" while the count does not read
 *   pointer  2 digits (the missiles in the pack on your back; "--" with no pack) + M1 / M2: the fire mode the pointer is set to
 * 0.3.0 (play 12-16: "shutters dont work", "no laser from the remote"):
 *   pack     its 12 lids (ms_pack_lids.h) swing open, cell by cell, as its missiles leave (cell 0 first), and shut on a refill
 *   pointer  a red beam from its lens to the point its laser marks, and a dot there, while the laser is on (the game's own beam never
 *            showed on our pointer; its laser marks all the same). The beam is drawn every frame it shows (it follows the hand).
 * The Backhand's route (bh_drive.h, proven in game on build 25480438; the same addresses and byte checks): set_local_pose on our
 * nodes and one update_unit, in the engine's render step. Digits only on a change, a new unit, and every DS_RESEND frames.
 * The game thread names the pack on your back, the pointer in your hand and what they show (one word each) and the laser (a small
 * sequence-locked record); the render step stands still when it has heard nothing for DS_BEAT_MS (loading, the mod unloading).
 * 1.1.0: a teammate's pack shows its count and its lids too (seats 2..4, from ms_mates.h); their pointer keeps its dim bars. */
#ifndef MS_DISPLAY_H
#define MS_DISPLAY_H
#include "ms_pack_digits.h"
#include "ms_ptr_digits.h"
#include "ms_pack_lids.h"

#define DS_RENDER_STEP 0x689BC0u
#define DS_RENDER_STEP_PIN "48 83 EC 58 33 C0 4C 8D 05 EB 71 00 01 48 89 44 24 30 48 8D 54 24 40 89 44 24 38 48 81 C1 90 01"
#define DS_SET_POSE 0x1FCAD0u
#define DS_SET_POSE_PIN "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8 D6 0D EA FF 48 8B C8 48 8B F0"
#define DS_UPDATE 0x1B2DC0u
#define DS_UPDATE_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8D AC 24 30 F8 FF FF"
#define DS_WORLD 0x317DE0u
#define DS_WORLD_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 12 84 6F 01 33 C9 0F 57 C0 8B D1 8B D9 44"
#define DS_ENGINE 0x3326308u                 /* game.dll: the engine's API; its +0x18 the units' functions */
#define DS_HAS_NODE 0x6D0u
#define DS_NODE 0x6D8u
#define DS_RESEND 120                        /* the same poses again every so many frames */
#define DS_BEAT_MS 500
#define DS_TRIES 5                           /* a unit without our nodes is looked at again this often, DS_RESEND frames apart */
#define DS_UNKNOWN 100                       /* a count that does not read: "--" */
#define DS_PTR_DIGITS 16                     /* the pointer's digit bars + M1 / M2; then the beam and the dot */
#define DS_PTR_BODY 10u                      /* the pointer's body node: the parent of all of ours */
#define DS_LID_OPEN_S 0.16f                  /* a lid's swing open (the sketch's 0.28 s, sped up: the missile leaves at once) */
#define DS_LID_SHUT_S 0.45f                  /* and shut again on a refill */
#define DS_BEAM_MIN 0.25f                    /* a laser point nearer the lens than this, or farther than DS_BEAM_MAX: no beam */
#define DS_BEAM_MAX 1500.0f

typedef void (*DsPoseFn)(uint32_t unit, int32_t node, const float* pose);
typedef void (*DsUpdateFn)(uintptr_t world, uintptr_t unit);
typedef uintptr_t (*DsWorldFn)(void);
typedef uint8_t (*DsHasFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*DsNodeFn)(uint32_t unit, uint32_t name);
typedef void (*DsStepFn)(void* app);
static struct { int state; DsPoseFn pose; DsUpdateFn update; DsWorldFn world; DsHasFn has; DsNodeFn node; DsStepFn step; HfFn_UnitFromHandle unitOf; HfFn_EntityDescriptor desc; LARGE_INTEGER freq, last; } g_ds;
/* game thread -> render step: bits 63-32 the entity (0 none), 15-0 what it shows + 1 (0: nothing yet) */
#define DS_SEATS 5                           /* 0 your pack, 1 the pointer in your hand, 2..4 teammates' packs */
static volatile LONG64 g_dsWord[DS_SEATS], g_dsBeat;
static volatile LONG g_dsLive;
/* the laser: written by the game thread between two increments of seq (odd = being written) */
static volatile struct { LONG seq; LONG on; float p[3]; } g_dsLaser;
typedef struct { uint32_t ent, ref; int shown, still, wait, tries, bad, lids, beam; float lid[MS_PACK_LIDS]; int lidSent; } DsUnit;
static DsUnit g_dsU[DS_SEATS];
static volatile LONG g_dsLines;
#define DS_LOG(...) do { if (InterlockedIncrement(&g_dsLines) <= 300) HF_API(g_mod)->log(g_mod, __VA_ARGS__); } while (0)
static const char* const kDsWhat[2] = {"pack", "pointer"};
static const float kDsHide[16] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0.001f, 0.001f, 0.001f, 0};

/* bars a..g = bits 0..6; '-' = g alone */
static const uint8_t kDsSeg[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
static uint8_t DsDigit(int count, int place) { if (count < 0 || count >= DS_UNKNOWN) return 0x40; return kDsSeg[place ? count % 10 : count / 10 % 10]; }
/* what a part shows: pack code = its count (DS_UNKNOWN "--"); pointer code = count * 2 + mode (1 = M2) */
static int DsLit(int which, int code, int k)
{
    if (which == 0) { int red = k >= 14, j = k % 14; return red == (code == 0) && (DsDigit(code, j / 7) >> (j % 7) & 1u); }
    if (k == 14) return (code & 1) == 0;
    if (k == 15) return (code & 1) == 1;
    return DsDigit(code >> 1, k / 7) >> (k % 7) & 1u;
}
/* how many lids stand open for a pack count: the cells already emptied (-1 while the count does not read: leave them) */
static int DsOpenFor(int count) { return count < 0 || count >= DS_UNKNOWN ? -1 : count >= MS_PACK_LIDS ? 0 : MS_PACK_LIDS - count; }
static uintptr_t DsUnitOf(uint32_t ref)
{
    uint32_t back = 0;
    if (ref == 0 || ref == 0xFFFFFFFFu) return 0;
    uintptr_t u = (uintptr_t)g_ds.unitOf(ref);
    return u != 0 && Rd(u + 0x8u, &back, 4) && back == ref ? u : 0;
}
static uint32_t DsRefOf(uint32_t entity)
{
    uint32_t check = 0, ref = 0;
    if (entity == 0 || entity == 0xFFFFFFFFu) return 0;
    uintptr_t d = (uintptr_t)g_ds.desc(entity);
    return d != 0 && Rd(d + 0x8u, &check, 4) && check == entity && Rd(d + 0xCu, &ref, 4) ? ref : 0;
}
static int DsAt(uint32_t ref, const uint32_t* ids, int n, uint32_t node0)
{
    for (int k = 0; k < n; k++) if (!g_ds.has(ref, ids[k]) || g_ds.node(ref, ids[k]) != node0 + (uint32_t)k) return 0;
    return 1;
}
static int DsFits(int which, uint32_t ref)
{
    return which ? DsAt(ref, kPtrDigId, MS_PTR_DIG_PARTS, MS_PTR_DIG_NODE0) : DsAt(ref, kPackDigId, MS_PACK_DIG_BARS, MS_PACK_DIG_NODE0);
}
static void DsSend(int which, uint32_t ref, int code)
{
    int n = which ? DS_PTR_DIGITS : MS_PACK_DIG_BARS; uint32_t node0 = which ? MS_PTR_DIG_NODE0 : MS_PACK_DIG_NODE0;
    for (int k = 0; k < n; k++)
    {
        float s = DsLit(which, code, k) ? 1.0f : 0.001f;
        float p[16] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, s, s, s, which ? kPtrDigF15 : kPackDigF15};
        g_ds.pose(ref, (int32_t)(node0 + (uint32_t)k), p);
    }
}
/* A turn of a radians about the unit axis ax, as the pose's 9 rotation floats: the images of the x, y and z axes, one after another */
static void DsTurn(const float ax[3], float a, float r[9])
{
    float c = cosf(a), s = sinf(a), t = 1.0f - c, x = ax[0], y = ax[1], z = ax[2];
    float m[3][3] = {{t * x * x + c, t * x * y - s * z, t * x * z + s * y}, {t * x * y + s * z, t * y * y + c, t * y * z - s * x}, {t * x * z - s * y, t * y * z + s * x, t * z * z + c}};
    for (int col = 0; col < 3; col++) for (int row = 0; row < 3; row++) r[col * 3 + row] = m[row][col];
}
static void DsSendLid(uint32_t ref, int k, float deg)
{
    float p[16]; memcpy(p, kPackLidRest[k], sizeof p);
    DsTurn(kPackLidAxis, deg * 0.01745329f, p);
    g_ds.pose(ref, (int32_t)(MS_PACK_LID_NODE0 + (uint32_t)k), p);
}
/* the pack's lids, one frame: each swings toward its place. 1: a pose was sent. */
static int DsLids(DsUnit* u, uint32_t ref, int code, float dt)
{
    int open = DsOpenFor(code), sent = 0;
    if (!u->lids || open < 0) return 0;
    for (int k = 0; k < MS_PACK_LIDS; k++)
    {
        float want = k < open ? MS_LID_OPEN_DEG : 0.0f, was = u->lid[k], step = MS_LID_OPEN_DEG * dt / (want > was ? DS_LID_OPEN_S : DS_LID_SHUT_S);
        u->lid[k] = want > was ? fminf(want, was + step) : fmaxf(want, was - step);
        if (u->lid[k] != was || !u->lidSent) { DsSendLid(ref, k, u->lid[k]); sent = 1; }
    }
    u->lidSent = 1;
    return sent;
}
static void DsHideBeam(uint32_t ref)
{
    g_ds.pose(ref, (int32_t)(MS_PTR_DIG_NODE0 + MS_PTR_BEAM_PART), kDsHide); g_ds.pose(ref, (int32_t)(MS_PTR_DIG_NODE0 + MS_PTR_DOT_PART), kDsHide);
}
/* the pointer's beam + dot, one frame, from its body's world pose and the laser's point. 1: a pose was sent. */
static int DsBeam(DsUnit* u, uint32_t ref, uintptr_t unit)
{
    float pt[3], w[16], loc[3], len = 0, ax[3][3]; LONG seq, on;
    do { seq = g_dsLaser.seq; on = g_dsLaser.on; pt[0] = g_dsLaser.p[0]; pt[1] = g_dsLaser.p[1]; pt[2] = g_dsLaser.p[2]; } while ((seq & 1) || seq != g_dsLaser.seq);
    int show = on && UnitNodeWorld(unit, DS_PTR_BODY, w);
    for (int i = 0; show && i < 3; i++)                               /* the body's axes, each over its length squared (for the inverse) */
    {
        float l2 = w[i * 4] * w[i * 4] + w[i * 4 + 1] * w[i * 4 + 1] + w[i * 4 + 2] * w[i * 4 + 2];
        if (!(l2 > 1e-6f)) show = 0;
        else for (int j = 0; j < 3; j++) ax[i][j] = w[i * 4 + j] / l2;
    }
    if (show)
    {
        float e[3], d[3];                                             /* the lens in the world; the point from it, in the body's frame */
        for (int j = 0; j < 3; j++) e[j] = w[12 + j] + kPtrEmitter[0] * w[j] + kPtrEmitter[1] * w[4 + j] + kPtrEmitter[2] * w[8 + j];
        for (int j = 0; j < 3; j++) d[j] = pt[j] - e[j];
        for (int i = 0; i < 3; i++) loc[i] = d[0] * ax[i][0] + d[1] * ax[i][1] + d[2] * ax[i][2];
        len = sqrtf(loc[0] * loc[0] + loc[1] * loc[1] + loc[2] * loc[2]);
        show = len > DS_BEAM_MIN && len < DS_BEAM_MAX;
    }
    if (!show)
    {
        if (!u->beam) return 0;
        DsHideBeam(ref); u->beam = 0;
        return 1;
    }
    float z[3] = {loc[0] / len, loc[1] / len, loc[2] / len}, x[3], y[3], up[3] = {0, 0, 1};
    if (fabsf(z[2]) > 0.9f) { up[1] = 1; up[2] = 0; }
    x[0] = up[1] * z[2] - up[2] * z[1]; x[1] = up[2] * z[0] - up[0] * z[2]; x[2] = up[0] * z[1] - up[1] * z[0];
    float xl = sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]); x[0] /= xl; x[1] /= xl; x[2] /= xl;
    y[0] = z[1] * x[2] - z[2] * x[1]; y[1] = z[2] * x[0] - z[0] * x[2]; y[2] = z[0] * x[1] - z[1] * x[0];
    float thick = 1.0f + len * 0.05f, dot = fminf(8.0f, fmaxf(0.5f, len / 20.0f));   /* review 12-16: the dot ~5 cm a 20 m, 40 cm from 160 m (was 2.5 cm at 30 m) */
    float beam[16] = {x[0], x[1], x[2], y[0], y[1], y[2], z[0], z[1], z[2], kPtrEmitter[0], kPtrEmitter[1], kPtrEmitter[2], thick, thick, len, kPtrDigF15};
    float tip[16] = {1, 0, 0, 0, 1, 0, 0, 0, 1, kPtrEmitter[0] + loc[0], kPtrEmitter[1] + loc[1], kPtrEmitter[2] + loc[2], dot, dot, dot, kPtrDigF15};
    g_ds.pose(ref, (int32_t)(MS_PTR_DIG_NODE0 + MS_PTR_BEAM_PART), beam); g_ds.pose(ref, (int32_t)(MS_PTR_DIG_NODE0 + MS_PTR_DOT_PART), tip);
    if (!u->beam) DS_LOG("display: pointer %u: the laser beam shows (%.1f m to its point)", u->ent, (double)len);
    u->beam = 1;
    return 1;
}
static void DsFrame(void)
{
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    float dt = g_ds.last.QuadPart && g_ds.freq.QuadPart ? (float)(now.QuadPart - g_ds.last.QuadPart) / (float)g_ds.freq.QuadPart : 0.0f;
    g_ds.last = now; if (!(dt >= 0 && dt < 0.25f)) dt = 0.25f;
    if (!g_dsLive) { memset(g_dsU, 0, sizeof g_dsU); return; }      /* no mission: touch nothing, forget all */
    if ((LONG64)GetTickCount64() - g_dsBeat > DS_BEAT_MS) return;
    for (int seat = 0; seat < DS_SEATS; seat++)
    {
        const int which = seat == 1;                                 /* what it is: 0 a pack, 1 the pointer */
        LONG64 w = g_dsWord[seat]; uint32_t ent = (uint32_t)((uint64_t)w >> 32); int code = (int)(w & 0xFFFF) - 1; DsUnit* u = &g_dsU[seat];
        if (ent != u->ent)
        {
            /* the pointer leaves the hand (holstered, dropped): its beam goes first, if its unit still answers */
            uintptr_t old = which == 1 && u->beam && u->ref ? DsUnitOf(u->ref) : 0;
            if (old) { DsHideBeam(u->ref); uintptr_t world = g_ds.world(); if (world) g_ds.update(world, old); }
            memset(u, 0, sizeof *u); u->ent = ent; u->shown = -1;
        }
        if (ent == 0 || code < 0 || u->bad) continue;
        if (u->wait > 0) { u->wait--; continue; }
        uint32_t ref = DsRefOf(ent); uintptr_t unit = ref ? DsUnitOf(ref) : 0;
        if (!unit) continue;
        if (ref != u->ref)
        {
            if (!DsFits(which, ref))
            {
                if (++u->tries >= DS_TRIES) { u->bad = 1; DS_LOG("display: %s %u (unit %08x) has no counter nodes of ours: left as it is", kDsWhat[which], ent, ref); }
                else u->wait = DS_RESEND;
                continue;
            }
            u->ref = ref; u->shown = -1; u->lidSent = 0; u->beam = 0;
            u->lids = which == 0 && DsAt(ref, kPackLidId, MS_PACK_LIDS, MS_PACK_LID_NODE0);
            if (u->lids) { int o = DsOpenFor(code); for (int k = 0; k < MS_PACK_LIDS; k++) u->lid[k] = k < o ? MS_LID_OPEN_DEG : 0.0f; }   /* a pack seen anew: its lids as they are */
            DS_LOG("display: %s %u (unit %08x): all %d nodes of ours in place%s", kDsWhat[which], ent, ref, which ? MS_PTR_DIG_PARTS : MS_PACK_DIG_BARS,
                which ? " (counter, M1 / M2, laser beam and dot)" : u->lids ? " + all 12 lids" : ", NO lids (an older pack model?)");
        }
        int sent = 0;
        if (code != u->shown || ++u->still >= DS_RESEND)
        {
            if (code != u->shown)
            {
                int c = which ? code >> 1 : code;
                DS_LOG(which ? "display: pointer %u shows %s%d%s, M%d" : "display: pack %u shows %s%d%s", ent, c >= DS_UNKNOWN ? "--(" : c < 10 ? "0" : "", c >= DS_UNKNOWN ? -1 : c,
                    c >= DS_UNKNOWN ? ")" : which == 0 && c == 0 ? " (red)" : "", (code & 1) + 1);
                if (which == 0 && u->lids) DS_LOG("display: pack %u: %d lid(s) open", ent, DsOpenFor(code) < 0 ? 0 : DsOpenFor(code));
            }
            if (u->still >= DS_RESEND) u->lidSent = 0;               /* the lids again with the digits */
            DsSend(which, ref, code); u->shown = code; u->still = 0; sent = 1;
        }
        if (which == 0) sent |= DsLids(u, ref, code, dt);
        else sent |= DsBeam(u, ref, unit);
        if (sent) { uintptr_t world = g_ds.world(); if (world) g_ds.update(world, unit); }
    }
}
static void DsRenderStep(void* app)
{
    if (g_ds.state == 1) DsFrame();
    g_ds.step(app);
}
/* Once a session, from Ready(). 1: the displays run. */
static int DsReady(const HfApi* hf, uintptr_t exe, uintptr_t game)
{
    const char* why = NULL; uint64_t engine = 0, units = 0, has = 0, node = 0;
    if (g_ds.state) return g_ds.state > 0;
    g_ds.state = -1;
    QueryPerformanceFrequency(&g_ds.freq);
    size_t size = exe ? ((IMAGE_NT_HEADERS64*)(exe + (uintptr_t)((IMAGE_DOS_HEADER*)exe)->e_lfanew))->OptionalHeader.SizeOfImage : 0;
    if (!MS_DISPLAY) why = "switched off (config.h MS_DISPLAY 0)";
    else if (!exe || !game) why = "another game build";
    else if (!hf->code_matches(exe + DS_SET_POSE, DS_SET_POSE_PIN) || !hf->code_matches(exe + DS_UPDATE, DS_UPDATE_PIN) || !hf->code_matches(exe + DS_WORLD, DS_WORLD_PIN) ||
             !hf->code_matches(exe + DS_RENDER_STEP, DS_RENDER_STEP_PIN)) why = "an engine function's bytes differ";
    else if ((g_ds.unitOf = hf_fn_UnitFromHandle(g_mod)) == NULL || (g_ds.desc = hf_fn_EntityDescriptor(g_mod)) == NULL) why = "the loader does not know the unit or entity lookup";
    else if (!Rd(game + DS_ENGINE, &engine, 8) || !Rd((uintptr_t)engine + 0x18u, &units, 8) || !Rd((uintptr_t)units + DS_HAS_NODE, &has, 8) ||
             !Rd((uintptr_t)units + DS_NODE, &node, 8) || has - exe >= size || node - exe >= size) why = "the engine's unit functions do not read";
    else
    {
        g_ds.has = (DsHasFn)(uintptr_t)has; g_ds.node = (DsNodeFn)(uintptr_t)node;
        g_ds.pose = (DsPoseFn)(exe + DS_SET_POSE); g_ds.update = (DsUpdateFn)(exe + DS_UPDATE); g_ds.world = (DsWorldFn)(exe + DS_WORLD);
        if (hf->hook_ex(g_mod, exe + DS_RENDER_STEP, (void*)DsRenderStep, (void**)&g_ds.step, 0) != 0 || g_ds.step == NULL) why = "the render step could not be hooked";
        else g_ds.state = 1;
    }
    hf->log(g_mod, "display: %s%s", why == NULL ? "live counters, lids and laser beam ready (render step hooked)" : "OFF this session, the displays show dim bars only: ", why == NULL ? "" : why);
    return g_ds.state > 0;
}
/* game thread, every update in a mission: what each display shows. mode: 0 M1, 1 M2. */
static void DsShare(uint32_t pack, int packCount, uint32_t pointer, int ptrCount, int mode)
{
    int pc = packCount < 0 || packCount >= DS_UNKNOWN ? DS_UNKNOWN : packCount, qc = ptrCount < 0 || ptrCount >= DS_UNKNOWN ? DS_UNKNOWN : ptrCount;
    InterlockedExchange64(&g_dsWord[0], pack ? (LONG64)((uint64_t)pack << 32 | (uint64_t)(pc + 1)) : 0);
    InterlockedExchange64(&g_dsWord[1], pointer ? (LONG64)((uint64_t)pointer << 32 | (uint64_t)(qc * 2 + (mode == 1) + 1)) : 0);
    InterlockedExchange64(&g_dsBeat, (LONG64)GetTickCount64()); InterlockedExchange(&g_dsLive, 1);
}
/* game thread: a teammate's pack (0..2) and its count (DS_UNKNOWN: "--"); pack 0: none */
static void DsShareMate(int i, uint32_t pack, int count)
{
    int c = count < 0 || count >= DS_UNKNOWN ? DS_UNKNOWN : count;
    if (i >= 0 && i < DS_SEATS - 2) InterlockedExchange64(&g_dsWord[2 + i], pack ? (LONG64)((uint64_t)pack << 32 | (uint64_t)(c + 1)) : 0);
}
/* game thread: the laser of the pointer in hand (on, and the point it marks) */
static void DsShareLaser(int on, const float p[3])
{
    InterlockedIncrement(&g_dsLaser.seq);
    g_dsLaser.on = on && p != NULL; if (on && p != NULL) { g_dsLaser.p[0] = p[0]; g_dsLaser.p[1] = p[1]; g_dsLaser.p[2] = p[2]; }
    InterlockedIncrement(&g_dsLaser.seq);
}
static void DsOff(void) { InterlockedExchange(&g_dsLive, 0); for (int i = 0; i < DS_SEATS; i++) InterlockedExchange64(&g_dsWord[i], 0); DsShareLaser(0, NULL); }
#endif
