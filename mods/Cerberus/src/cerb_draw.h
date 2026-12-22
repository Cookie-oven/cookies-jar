/* PLAS-3 Cerberus 0.4.0: our own cable on the screen. The shape is cerb_band.h's; here: whose pack and gun, where they are, and
 * the pieces' poses, set every frame in the engine's render step (the Impaler's way, proven in game: impaler.c CableTick /
 * CabStepDetour / CabWorld, whose addresses, byte checks and offsets these are; game build 25480438 only).
 *
 * The cable is 36 pieces + the plug on nodes of their own in OUR pack's unit (cerb_nodes.h). The game's own chain goes on
 * working behind it, undrawn (the unit belt_off): plugging in, feeding and unplugging stay the game's.
 *   signal  the gun's own hose bone: at the grip while unplugged, moved by the plug-in animation, then still at the socket. Every
 *           machine plays that on every Cerberus, so other players' cables need no messages.
 *   slots   one a player: yours first, then the others (PlayerManager). The game thread (DrawTick) says which pack, gun and body;
 *           the render step (DrawStep) reads their places and sets the poses. g_drawBusy keeps the two apart.
 * All or nothing: DrawReady is asked before the chain's record is written. If anything here is missing, the record gets the
 * visible cable of 0.3.0 instead and nothing of this runs (the pack's own pieces rest at a thousandth of their size). */
#ifndef CERB_DRAW_H
#define CERB_DRAW_H
#include "cerb_band.h"
#include "cerb_nodes.h"

#define X_SET_POSE 0x1FCAD0u
#define X_SET_POSE_PIN "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8 D6 0D EA FF 48 8B C8 48 8B F0"
#define X_UPDATE 0x1B2DC0u
#define X_UPDATE_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8D AC 24 30 F8 FF FF"
#define X_WORLD 0x317DE0u
#define X_WORLD_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 12 84 6F 01 33 C9 0F 57 C0 8B D1 8B D9 44"
#define X_RENDER_STEP 0x689BC0u
#define X_RENDER_STEP_PIN "48 83 EC 58 33 C0 4C 8D 05 EB 71 00 01 48 89 44 24 30 48 8D 54 24 40 89 44 24 38 48 81 C1 90 01"
#define G_ENGINE 0x3326308u                 /* game.dll: the engine's API; its +0x18 the units' functions */
#define UNIT_HAS_NODE 0x6D0u
#define UNIT_NODE 0x6D8u

#define DRAW_SLOTS 4
#define DRAW_BONES 9
enum { B_SHOULDER, B_ELBOW, B_HAND, B_THIGH, B_KNEE, B_FOOT, B_HIPS, B_SPINE, B_FOOT_L };
static const uint32_t kBodyBones[DRAW_BONES] = {0x1620B2CEu, 0x31E34DACu, 0x248004F5u, 0x748F4281u, 0x3AC8154Au, 0x46DDAD11u, 0x668F6A68u, 0x58D886FBu, 0x8EB19D6Au};
/* the limbs the cable stays outside of: from bone, to bone, how far (the limb + half the band; band_lib.py RAD) */
static const struct { uint8_t a, b; float r; } kLimbs[BAND_CAPS] = {{B_SHOULDER, B_ELBOW, 0.120f}, {B_ELBOW, B_HAND, 0.105f}, {B_THIGH, B_KNEE, 0.155f}, {B_KNEE, B_FOOT, 0.135f}, {B_HIPS, B_SPINE, 0.215f}};
static const float kHoseOut[3] = {-0.0024f, -0.1419f, 0.0012f};     /* the hose bone while unplugged, from the gun's boss (clip 34040D18) */
#define HOSE_OFF 0.03f                      /* further from there than this: plugged, or on its way */
#define HOSE_REACH 2.4f                     /* a plug further from the port than this is not ours to reach (m) */

typedef void (*DrPoseFn)(uint32_t unit, int32_t node, const float* pose);
typedef void (*DrUpdateFn)(uintptr_t world, uintptr_t unit);
typedef uintptr_t (*DrWorldFn)(void);
typedef uintptr_t (*DrGraphFn)(uintptr_t unit);
typedef uint8_t (*DrHasNodeFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*DrNodeFn)(uint32_t unit, uint32_t name);
typedef void (*DrStepFn)(void* app);

static struct
{
    HfMod* mod; int state;                  /* 0 not looked at, 1 ready (hooked), -1 off this session */
    DrPoseFn pose; DrUpdateFn update; DrWorldFn world; HfFn_UnitFromHandle unitOf; HfFn_EntityDescriptor desc;
    DrHasNodeFn has; DrNodeFn node; DrStepFn step;
    LARGE_INTEGER qpf, last;
} g_draw;
typedef struct
{
    uint32_t avatar;
    /* the game thread's word (under the lock) */
    uint32_t packRef, gunRef, bodyRef, gunEntity; int hose, boss, bones[DRAW_BONES];
    int leaving;                            /* the pack is off this back: its cable still goes in, then the slot lets go */
    /* the render step's */
    BandState band; int drawn, haveAt; BV at, vel; int told;
    uint32_t badPose;
} DrawSlot;
static DrawSlot g_dr[DRAW_SLOTS];
static volatile LONG g_drawBusy;

/* 0.4.3: how fast the game runs with a Cerberus about and what our own code takes of it, in the log only (user 12-12: "performance
 * drops once the cerberus loads"). One line each SPEED_S seconds and at each change of what the gun is doing. Numbers under the draw lock. */
#define SPEED_S 15.0
#define SPEED_LINES 160
enum { SPEED_NONE, SPEED_CARRIED, SPEED_OUT, SPEED_DOWN };
static const char* const kSpeed[4] = {"no Cerberus yet", "pack on, cable in", "cable out", "pack off"};
static struct { int now, want, lines; double sum, worst, cable, tick; uint32_t frames, ticks; } g_speed;
static int g_drawLines;
static void DrawLock(void) { while (InterlockedCompareExchange(&g_drawBusy, 1, 0) != 0) Sleep(0); }
static void DrawUnlock(void) { InterlockedExchange(&g_drawBusy, 0); }

/* a unit by its reference, alive and the same one, or 0 */
static uintptr_t DrUnit(uint32_t ref)
{
    uint32_t back = 0;
    if (ref == 0 || ref == 0xFFFFFFFFu) return 0;
    uintptr_t u = (uintptr_t)g_draw.unitOf(ref);
    return u != 0 && Rd(g_draw.mod, u + 0x8u, &back, 4) && back == ref ? u : 0;
}
/* an entity's unit reference (and what it is a copy of), or 0 */
static uint32_t DrUnitRef(uint32_t entity, uint64_t* resource)
{
    uint32_t check = 0, ref = 0; *resource = 0;
    if (entity == 0 || entity == 0xFFFFFFFFu) return 0;
    uintptr_t d = (uintptr_t)g_draw.desc(entity);
    if (!d || !Rd(g_draw.mod, d + 0x8u, &check, 4) || check != entity || !Rd(g_draw.mod, d, resource, 8) || !Rd(g_draw.mod, d + 0xCu, &ref, 4)) return 0;
    return DrUnit(ref) ? ref : 0;
}
static int DrNode(uint32_t ref, uint32_t name)
{
    if (!g_draw.has(ref, name)) return -1;
    uint32_t n = g_draw.node(ref, name);
    return n < 1024u ? (int)n : -1;
}
/* a node's world pose: rows 0..2 the axes, row 3 the place. The unit's table +0xE8 gives its scene graph, whose +0x28 the matrices. */
static int DrWorld(uintptr_t unit, int node, float out[16])
{
    uint64_t table = 0, graph = 0, worlds = 0; uintptr_t sg;
    if (!unit || node < 0 || !Rd(g_draw.mod, unit, &table, 8) || table < 0x10000 || !Rd(g_draw.mod, (uintptr_t)table + 0xE8u, &graph, 8) || graph < 0x10000) return 0;
    if ((sg = ((DrGraphFn)(uintptr_t)graph)(unit)) == 0 || !Rd(g_draw.mod, sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !Rd(g_draw.mod, (uintptr_t)worlds + (uintptr_t)node * 64u, out, 64)) return 0;
    for (int k = 0; k < 4; k++)
    {
        BV a = bvp(out + 4 * k); float l = blen(a);
        if (!bfinite(a) || (k < 3 && !(l > 0.5f && l < 2.0f))) return 0;
    }
    return 1;
}
/* a world point / direction into a node's frame */
static BV DrIn(const float* W, BV p, int point)
{
    BV d = point ? bsub(p, bvp(W + 12)) : p, X = bvp(W), Y = bvp(W + 4), Z = bvp(W + 8);
    return bv(bdot(d, X) / bdot(X, X), bdot(d, Y) / bdot(Y, Y), bdot(d, Z) / bdot(Z, Z));
}
/* pack space is the boss's frame moved by the boss's rest place */
static BV DrPack(const float* W, BV p) { return badd(DrIn(W, p, 1), bvp(kPackBoss)); }

static void DrSet(uint32_t ref, const BandOut* o)
{
    for (int j = 0; j < CERB_SEG_NODES; j++)
    {
        const BandFrame* f = &o->f[j]; BV p = bsub(f->p, bvp(kPackBoss)); float s = o->shown[j] ? 1.0f : BAND_GONE, sy = o->shown[j] ? o->sy[j] : BAND_GONE;
        float pose[16] = {f->x.x, f->x.y, f->x.z, f->y.x, f->y.y, f->y.z, f->z.x, f->z.y, f->z.z, p.x, p.y, p.z, s, sy, s, kSegRest[15]};
        g_draw.pose(ref, CERB_SEG_NODE0 + j, pose);
    }
}
static void DrHide(DrawSlot* S, uintptr_t unit)
{
    BandOut o; BandHide(&o);
    if (unit && S->drawn) { DrSet(S->packRef, &o); uintptr_t w = g_draw.world(); if (w) g_draw.update(w, unit); }
    S->drawn = 0; BandReset(&S->band); S->haveAt = 0;
}

/* The render step, lock held: one player's cable. */
static void DrawOne(DrawSlot* S, float dt)
{
    float W[16], G[16], H[16];
    if (S->packRef == 0) return;
    uintptr_t pack = DrUnit(S->packRef);
    if (!pack) { S->packRef = 0; S->leaving = 0; S->drawn = 0; S->haveAt = 0; BandReset(&S->band); return; }      /* the pack is gone, its pieces with it */
    if (!DrWorld(pack, CERB_PACK_BOSS, W))
    {
        if (S->badPose++ == 0 && g_drawLines++ < 40) HF_API(g_draw.mod)->log(g_draw.mod, "cable: pack unit %08x: its place does not read: no cable this frame", S->packRef);
        return;
    }
    BandIn in; memset(&in, 0, sizeof in);
    in.dt = dt; in.up = bv(W[2], W[6], W[10]);      /* the world's up along the pack's own axes */
    float low = W[14];
    uintptr_t gun = S->leaving ? 0 : DrUnit(S->gunRef);
    if (gun && S->hose >= 0 && S->boss >= 0 && DrWorld(gun, S->boss, G) && DrWorld(gun, S->hose, H))
    {
        BV at = DrIn(G, bvp(H + 12), 1), plug = DrPack(W, bvp(H + 12));
        if (blen(bsub(at, bvp(kHoseOut))) > HOSE_OFF && blen(bsub(plug, bvp(kBandPort))) < HOSE_REACH)
        {
            in.on = 1;
            in.plug = BandFrameOf(DrIn(W, bvp(H + 4), 0), DrIn(W, bvp(H), 0), plug);
            if (H[14] < low) low = H[14];
        }
    }
    if (!in.on && S->band.mode == 0) { if (S->drawn) DrHide(S, pack); S->haveAt = 0; return; }       /* all in the pack: nothing to do */
    uintptr_t body = in.on ? DrUnit(S->bodyRef) : 0; BV b[DRAW_BONES]; int have[DRAW_BONES] = {0};
    for (int k = 0; body && k < DRAW_BONES; k++)
    {
        float B[16];
        if (S->bones[k] < 0 || !DrWorld(body, S->bones[k], B)) continue;
        b[k] = DrPack(W, bvp(B + 12)); have[k] = blen(b[k]) < 3.0f;
        if (have[k] && B[14] < low) low = B[14];
    }
    for (int k = 0; k < BAND_CAPS; k++)
        if (have[kLimbs[k].a] && have[kLimbs[k].b]) { in.cap[in.caps].a = b[kLimbs[k].a]; in.cap[in.caps].b = b[kLimbs[k].b]; in.cap[in.caps++].r = kLimbs[k].r; }
    /* the ground: a hand under the lowest thing known of the Helldiver (feet, hips, pack, plug) */
    in.ground = have[B_FOOT] || have[B_FOOT_L] ? low - 0.10f - (W[14] - bdot(in.up, bvp(kPackBoss))) : -1e6f;
    BV at = bvp(W + 12);
    if (S->haveAt && dt > 1e-4f)
    {
        BV v = bmul(bsub(at, S->at), 1.0f / dt);
        if (blen(v) < 40.0f) { S->vel = blerp(S->vel, DrIn(W, v, 0), 1.0f - expf(-dt * 12.0f)); in.moved = 1; in.vel = S->vel; } else S->vel = bv(0, 0, 0);
    }
    else if (!S->haveAt) S->vel = bv(0, 0, 0);
    S->at = at; S->haveAt = 1;
    BandOut o;
    if (!BandStep(&S->band, &in, &o)) { DrHide(S, pack); return; }
    DrSet(S->packRef, &o); S->drawn = 1;
    uintptr_t w = g_draw.world(); if (w) g_draw.update(w, pack);
    if (S->told != S->band.mode && g_drawLines < 40)
    {
        S->told = S->band.mode; g_drawLines++;
        BV p = in.plug.p;
        HF_API(g_draw.mod)->log(g_draw.mod, "cable: player %d: %s (pack unit %08x, gun unit %08x, %d limbs known, plug at %.2f %.2f %.2f of the pack)", (int)(S - g_dr),
            S->band.mode == 1 ? "out of the port, to the gun" : "back into the pack", S->packRef, S->gunRef, in.caps, (double)p.x, (double)p.y, (double)p.z);
    }
}
static void DrawStep(void* app)
{
    if (g_draw.mod != NULL && InterlockedCompareExchange(&g_drawBusy, 1, 0) == 0)
    {
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        double dt = g_draw.last.QuadPart && g_draw.qpf.QuadPart ? (double)(now.QuadPart - g_draw.last.QuadPart) / (double)g_draw.qpf.QuadPart : 0.0;
        g_draw.last = now;
        for (int i = 0; i < DRAW_SLOTS; i++) DrawOne(&g_dr[i], (float)(dt < 0.0 ? 0.0 : dt > 0.1 ? 0.1 : dt));
        LARGE_INTEGER done; QueryPerformanceCounter(&done);
        int any = 0, out = 0;
        for (int i = 0; i < DRAW_SLOTS; i++) { any |= g_dr[i].packRef != 0; out |= g_dr[i].drawn; }
        g_speed.want = out ? SPEED_OUT : any ? SPEED_CARRIED : g_speed.now == SPEED_NONE ? SPEED_NONE : SPEED_DOWN;
        if (dt > 0.0 && dt < 5.0) { g_speed.sum += dt; g_speed.frames++; if (dt > g_speed.worst) g_speed.worst = dt; }      /* longer: a loading screen */
        if (g_draw.qpf.QuadPart) g_speed.cable += (double)(done.QuadPart - now.QuadPart) / (double)g_draw.qpf.QuadPart;
        DrawUnlock();
    }
    g_draw.step(app);
}

/* 1: everything our own cable needs is here and the render step is hooked. Looked at once a session. */
static int DrawReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (g_draw.state) return g_draw.state > 0;
    g_draw.state = -1; g_draw.mod = NULL;
    const char* why = NULL;
    int pins = hf->size >= offsetof(HfApi, hook_ex) + sizeof(void*) && hf->code_matches != NULL && hf->hook_ex != NULL && hf->module_base != NULL;
    uintptr_t exe = g_buildOk && pins ? hf->module_base("helldivers2.exe", NULL) : 0, game = g_buildOk && pins ? hf->module_base("game.dll", NULL) : 0;
    if (!CERB_OWN_MODEL) why = "the pack is the Maxigun's";
    else if (!exe || !game) why = "another game build, or a loader that cannot check code";
    else if (!hf->code_matches(exe + X_SET_POSE, X_SET_POSE_PIN) || !hf->code_matches(exe + X_UPDATE, X_UPDATE_PIN) || !hf->code_matches(exe + X_WORLD, X_WORLD_PIN) ||
             !hf->code_matches(exe + X_RENDER_STEP, X_RENDER_STEP_PIN)) why = "an engine function's bytes differ";
    else
    {
        uint64_t engine = 0, units = 0, has = 0, node = 0;
        size_t exeSize = ((IMAGE_NT_HEADERS64*)(exe + (uintptr_t)((IMAGE_DOS_HEADER*)exe)->e_lfanew))->OptionalHeader.SizeOfImage;
        g_draw.unitOf = hf_fn_UnitFromHandle(mod); g_draw.desc = hf_fn_EntityDescriptor(mod);
        if (g_draw.unitOf == NULL || g_draw.desc == NULL) why = "the loader does not know the unit or entity lookup";
        else if (!Rd(mod, game + G_ENGINE, &engine, 8) || !Rd(mod, (uintptr_t)engine + 0x18u, &units, 8) || !Rd(mod, (uintptr_t)units + UNIT_HAS_NODE, &has, 8) || !Rd(mod, (uintptr_t)units + UNIT_NODE, &node, 8) ||
                 has - exe >= exeSize || node - exe >= exeSize) why = "the engine's unit functions do not read";
        else
        {
            g_draw.has = (DrHasNodeFn)(uintptr_t)has; g_draw.node = (DrNodeFn)(uintptr_t)node;
            g_draw.pose = (DrPoseFn)(exe + X_SET_POSE); g_draw.update = (DrUpdateFn)(exe + X_UPDATE); g_draw.world = (DrWorldFn)(exe + X_WORLD);
            QueryPerformanceFrequency(&g_draw.qpf);
            g_draw.mod = mod;
            if (hf->hook_ex(mod, exe + X_RENDER_STEP, (void*)DrawStep, (void**)&g_draw.step, 0) != 0) { why = "the render step could not be hooked"; g_draw.mod = NULL; }
        }
    }
    if (why == NULL) g_draw.state = 1;
    hf->log(mod, "cable: %s%s", why == NULL ? "our own code moves it (render step hooked; the game's chain works on behind it, undrawn)" : "our own code is OFF this session, the game's physics moves it as in 0.3.0: ", why == NULL ? "" : why);
    return g_draw.state > 0;
}

static uint32_t DrPackOn(HfMod* mod, uint32_t avatar) { return WornPack(mod, avatar); }
/* the Cerberus in that Helldiver's hands, or 0 (HellForge's own weapon poll reads the same cells) */
static uint32_t DrGunIn(HfMod* mod, uint32_t avatar)
{
    uintptr_t w = (uintptr_t)hf_global_WielderManager(mod); uint64_t slots = 0, res = 0; uint32_t inst = 0, held = 0;
    if (!w || !Map(mod, w + 0x30u, avatar, &inst) || inst >= 0x10000u || !Rd(mod, w + 0x60u, &slots, 8) || slots < 0x10000 ||
        !Rd(mod, (uintptr_t)slots + (uintptr_t)inst * 0x1D0u, &held, 4) || held == avatar) return 0;
    return DrUnitRef(held, &res) && res == (uint64_t)g_weapon ? held : 0;
}
/* every player's Helldiver but yours */
static int DrOthers(HfMod* mod, uint32_t mine, uint32_t out[DRAW_SLOTS])
{
    const HfApi* hf = HF_API(mod); int n = 0; uint32_t count = 99;
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod);
    if (!pm || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*) || hf->entity_of_network == NULL || !Rd(mod, pm + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t i = 0; i < count && n < DRAW_SLOTS - 1; i++)
    {
        uint32_t state = 0, network = 0x7FFF;
        if (!Rd(mod, pm + 0x2E0u + 0x38u * i, &state, 4) || state != 3 || !Rd(mod, pm + 0x3A8u + 0x20u * i, &network, 4) || network == 0x7FFF) continue;
        uint32_t e = hf->entity_of_network(mod, network);
        if (e != 0 && e != 0xFFFFFFFFu && e != mine) out[n++] = e;
    }
    return n;
}
/* The game thread: what one slot's player wears and holds. */
static void DrSlotTick(HfMod* mod, DrawSlot* S, uint32_t avatar, uint32_t held)
{
    uint64_t res = 0; uint32_t pack = avatar ? DrPackOn(mod, avatar) : 0, pref = pack ? DrUnitRef(pack, &res) : 0, gref = 0, bref = 0, gun = held;
    int hose = -1, boss = -1, bones[DRAW_BONES];
    if (pref && pref != S->packRef && (DrNode(pref, CERB_SEG_FIRST) != CERB_SEG_NODE0 || DrNode(pref, CERB_SEG_PLUG) != CERB_SEG_NODE0 + BAND_SEGS || DrNode(pref, CERB_PACK_BOSS_NAME) != CERB_PACK_BOSS))
    {
        if (g_drawLines++ < 40) HF_API(mod)->log(mod, "cable: pack unit %08x does not carry our pieces where they should be: no cable on it", pref);
        pref = 0;
    }
    /* put away, it stays plugged in on your back: the last gun held counts while it is one of ours and in nobody else's hands */
    if (gun == 0 && S->avatar == avatar) gun = S->gunEntity;
    if (gun != 0 && gun != held) for (int i = 0; i < DRAW_SLOTS; i++) if (&g_dr[i] != S && g_dr[i].gunEntity == gun) gun = 0;
    if (gun != 0) { gref = DrUnitRef(gun, &res); if (res != (uint64_t)g_weapon) { gref = 0; gun = 0; } }
    if (gref) { hose = gref == S->gunRef ? S->hose : DrNode(gref, CERB_GUN_HOSE); boss = gref == S->gunRef ? S->boss : DrNode(gref, CERB_PACK_BOSS_NAME); }
    if (pref) bref = DrUnitRef(avatar, &res);
    if (bref == S->bodyRef) memcpy(bones, S->bones, sizeof bones);
    else for (int k = 0; k < DRAW_BONES; k++) bones[k] = bref ? DrNode(bref, kBodyBones[k]) : -1;
    DrawLock();
    S->avatar = avatar; S->gunEntity = gun;
    if (pref != S->packRef)
    {
        if (S->packRef != 0 && pref == 0 && S->band.mode != 0) S->leaving = 1;      /* taken off, or its wearer died: the cable slides in first */
        else
        {
            if (S->packRef != 0) DrHide(S, DrUnit(S->packRef));
            S->packRef = pref; S->leaving = 0; S->drawn = 0; S->haveAt = 0; S->told = 0; S->badPose = 0; BandReset(&S->band);
        }
    }
    else S->leaving = 0;
    S->gunRef = gref; S->hose = hose; S->boss = boss; S->bodyRef = bref; memcpy(S->bones, bones, sizeof bones);
    DrawUnlock();
}
static void DrawForget(void);
/* The game thread, after our own work of this tick, which took `took` seconds. */
static void SpeedTick(HfMod* mod, double took)
{
    char line[220]; line[0] = 0;
    if (g_draw.state <= 0) return;
    DrawLock();
    g_speed.tick += took; g_speed.ticks++;
    if (g_speed.want != g_speed.now || g_speed.sum >= SPEED_S)
    {
        if (g_speed.frames >= 60 && g_speed.sum > 0.0 && g_speed.lines < SPEED_LINES)
        {
            g_speed.lines++;
            snprintf(line, sizeof line, "speed: %s: %.0f frames a second over %.0f s, slowest frame %.0f ms; our own work %.3f ms a frame (cable %.3f, heat and steam %.3f)", kSpeed[g_speed.now],
                g_speed.frames / g_speed.sum, g_speed.sum, g_speed.worst * 1000.0, (g_speed.cable + g_speed.tick) * 1000.0 / g_speed.frames, g_speed.cable * 1000.0 / g_speed.frames, g_speed.tick * 1000.0 / g_speed.frames);
        }
        g_speed.now = g_speed.want; g_speed.sum = g_speed.worst = g_speed.cable = g_speed.tick = 0.0; g_speed.frames = g_speed.ticks = 0;
    }
    DrawUnlock();
    if (line[0]) HF_API(mod)->log(mod, "%s", line);
}
static void DrawTick(HfMod* mod, uint32_t mine, uint32_t held)
{
    uint32_t others[DRAW_SLOTS] = {0}; int seen[DRAW_SLOTS] = {1};
    static int on;
    if (g_draw.state <= 0) return;
    if (CableState() != CABLE_WRITTEN && CableState() != CABLE_ALREADY)      /* the visible chain is on, or a data reload lost the record: no second cable */
    { if (on) DrawForget(); on = 0; return; }
    on = 1;
    DrSlotTick(mod, &g_dr[0], mine, held);
    int n = DrOthers(mod, mine, others);
    for (int i = 1; i < DRAW_SLOTS; i++)                /* each keeps its slot */
        for (int k = 0; k < n; k++) if (others[k] != 0 && g_dr[i].avatar == others[k]) { seen[i] = 1; DrSlotTick(mod, &g_dr[i], others[k], DrGunIn(mod, others[k])); others[k] = 0; }
    for (int i = 1; i < DRAW_SLOTS; i++) if (!seen[i] && (g_dr[i].avatar || g_dr[i].packRef)) DrSlotTick(mod, &g_dr[i], 0, 0);
    for (int k = 0; k < n; k++)
        for (int i = 1; i < DRAW_SLOTS && others[k] != 0; i++)
            if (g_dr[i].avatar == 0 && g_dr[i].packRef == 0) { DrSlotTick(mod, &g_dr[i], others[k], DrGunIn(mod, others[k])); others[k] = 0; }
}
/* the world ends: every cable away, every slot forgets */
static void DrawForget(void)
{
    if (g_draw.state <= 0) return;
    DrawLock();
    for (int i = 0; i < DRAW_SLOTS; i++) if (g_dr[i].packRef) DrHide(&g_dr[i], DrUnit(g_dr[i].packRef));
    memset(g_dr, 0, sizeof g_dr);
    for (int i = 0; i < DRAW_SLOTS; i++) g_dr[i].hose = g_dr[i].boss = -1;
    DrawUnlock();
}
#endif
