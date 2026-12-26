/* PLAS-60 Throughline 0.1.0: what happens around the shot, outside the gun's own records.
 *   world    a node's world pose from a unit's scene graph (the Impaler's CabWorld, proven on build 25480438), the game's raycast
 *            (Hydra's / the Impaler's SurfCast), and spawned copies of our gun unit that show ONE of our nodes (Dual-Wield-2's MakeUnit):
 *            the root's children shrink to nothing, our node (on TL_BOSS) takes the shrink back.
 *   lance    a copy showing tl_lance flies along the shot (TL_LANCE_SPEED, for the eye) and stops at the first wall the raycast finds.
 *   wide     the 4 m hit (0.1.4; 2.1 m before): TL_WIDE_N parallel rounds of the shot's own kind around the lance's line (host), each enemy hit once
 *            per shot (the damage-pre listener cancels every later hit of the same shot on the same target).
 *   battery  the reload's battery parts on the held gun (latches, the burnt battery's kick along the rails, the fresh one going
 *            home) from anim/reload.py's keys, and the burnt battery thrown out as a copy showing tl_bburnt, cooling on the ground.
 * Included once by throughline.c after its node helpers (g_ndSetPose, g_ndUpdate, g_ndWorld, g_ndUnitOf, Rd, SameBuild). */
#pragma once

/* ---- a node's world pose (rows 0..2 the axes, row 3 the position) -------------------------------------------------- */
typedef uintptr_t (*FxGraphFn)(uintptr_t unit);
static int FxWorld(HfMod* mod, uint32_t ref, int node, float out[16])
{
    if (!SameBuild(HF_API(mod))) return 0;                    /* the +0xE8 / +0x28 offsets are this build's */
    uintptr_t u = g_ndUnitOf ? (uintptr_t)g_ndUnitOf(ref) : 0, table = 0, graph = 0, sg = 0, worlds = 0; uint32_t back = 0;
    if (!u || !Rd(mod, u + 0x8u, &back, 4) || back != ref || !Rd(mod, u, &table, 8) || table < 0x10000 || !Rd(mod, table + 0xE8u, &graph, 8) || graph < 0x10000) return 0;
    if ((sg = ((FxGraphFn)graph)(u)) == 0 || !Rd(mod, sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !Rd(mod, worlds + (uintptr_t)node * 64u, out, 64)) return 0;
    for (int k = 0; k < 3; k++)
    {
        float l = sqrtf(out[4 * k] * out[4 * k] + out[4 * k + 1] * out[4 * k + 1] + out[4 * k + 2] * out[4 * k + 2]);
        if (!(l > 0.5f && l < 2.0f)) return 0;
    }
    for (int k = 0; k < 16; k++) if (!isfinite(out[k])) return 0;
    return 1;
}
typedef struct V3 { float x, y, z; } V3;
static V3 v3(float x, float y, float z) { V3 r = {x, y, z}; return r; }
static V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 vmul(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 vcross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static V3 vnorm(V3 a) { float l = sqrtf(vdot(a, a)); return l > 1e-9f ? vmul(a, 1.0f / l) : v3(0, 1, 0); }
static V3 Row(const float* W, int r) { return v3(W[4 * r], W[4 * r + 1], W[4 * r + 2]); }
/* a point given in the matrix's own space, in the world (row-vector matrices: p * R + t) */
static V3 XPt(const float* W, V3 p) { return vadd(vadd(vadd(vmul(Row(W, 0), p.x), vmul(Row(W, 1), p.y)), vmul(Row(W, 2), p.z)), Row(W, 3)); }
static V3 XDir(const float* W, V3 p) { return vadd(vadd(vmul(Row(W, 0), p.x), vmul(Row(W, 1), p.y)), vmul(Row(W, 2), p.z)); }
/* rotate v about unit axis a by angle (radians), right hand */
static V3 vrot(V3 v, V3 a, float ang) { float c = cosf(ang), s = sinf(ang); return vadd(vadd(vmul(v, c), vmul(vcross(a, v), s)), vmul(a, vdot(a, v) * (1.0f - c))); }

/* ---- the game's raycast (the Impaler 0.1.59's, from Hydra 0.6.0: port/smart-rocket-launcher-model/RAYCAST.md) ------- */
typedef struct SurfHit { float pos[3], normal[3], distance; uint32_t unit, actor, material, flags; } SurfHit;
_Static_assert(sizeof(SurfHit) == 0x2C, "the game writes 0x2C-byte hit records");
typedef uint32_t (*SurfCastFn)(uint32_t query, const float* from, const float* dir, float length, uint32_t extra, SurfHit* hits, uint32_t max);
static SurfCastFn g_surfCast; static uintptr_t g_surfDll, g_surfExe; static int g_surfState;
static int SurfSetUp(HfMod* mod)
{
    static const uint8_t fetchPin[20] = {0x48, 0x8B, 0x45, 0x08, 0x33, 0xD2, 0xB9, 0x2B, 0xB8, 0x26, 0x4C, 0xFF, 0xD0, 0x48, 0x89, 0x05, 0x4B, 0x87, 0xE3, 0x02};
    static const uint8_t headPin[16] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70};
    const HfApi* hf = HF_API(mod);
    if (g_surfState != 0) return g_surfState;
    uint8_t fetch[20], head[16]; uint64_t api = 0, cast = 0; uintptr_t dll, exe;
    if (!SameBuild(hf)) goto off;
    dll = hf->module_base("game.dll", NULL); exe = hf->module_base("helldivers2.exe", NULL);
    if (dll == 0 || exe == 0) return 0;
    if (!Rd(mod, dll + 0x4EDBC9u, fetch, sizeof fetch) || memcmp(fetch, fetchPin, sizeof fetch) != 0) goto off;
    if (!Rd(mod, dll + 0x3326328u, &api, 8) || api < 0x10000) return 0;
    if (!Rd(mod, (uintptr_t)api + 0x68u, &cast, 8) || cast != exe + 0x77DEC0u || !Rd(mod, (uintptr_t)cast, head, sizeof head) || memcmp(head, headPin, sizeof head) != 0) goto off;
    g_surfDll = dll; g_surfExe = exe; g_surfCast = (SurfCastFn)(uintptr_t)cast; g_surfState = 1;
    hf->log(mod, "raycast: the game's own found (helldivers2.exe+0x77DEC0): the lance stops at walls, the battery lands on the ground");
    return 1;
off:
    g_surfState = -1; hf->log(mod, "raycast: none on this build: the lance flies its full range, the battery stops 1 m below where it left the gun");
    return -1;
}
static uint32_t SurfQuery(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint64_t game = 0, world = 0, scene = 0; uint32_t h = 0, rec[5];
    if (SurfSetUp(mod) != 1 || hf->size < offsetof(HfApi, game_state) + sizeof(void*) || hf->game_state == NULL || hf->game_state(mod) != HF_STATE_MISSION) return 0;
    if (!Rd(mod, g_surfDll + 0x3326340u, &game, 8) || game < 0x10000 || !Rd(mod, (uintptr_t)game + 0x10E8u, &world, 8) || world == 0 ||
        !Rd(mod, (uintptr_t)game + 0x793A5F0u, &h, 4) || !(h & 0x80000000u) || (h & 0x7FFFFFFFu) >= 4096u) return 0;
    if (!Rd(mod, g_surfExe + 0x27B9440u + (uintptr_t)(h & 0x7FFFFFFFu) * 20u, rec, sizeof rec) || rec[0] >= 4u || rec[1] != 1u || rec[2] != 3u || rec[3] != 0x393D9518u ||
        rec[4] != 0x80000009u || !Rd(mod, g_surfExe + 0x27BA870u + (uintptr_t)rec[0] * 0xB0u + 0x20u, &scene, 8) || scene < 0x10000) return 0;
    return h;
}
/* the first static surface (terrain, rocks, buildings) from `from` along unit `dir` within `length`: 1 and *hit, or 0 */
static int SurfCast(HfMod* mod, V3 from, V3 dir, float length, SurfHit* out)
{
    SurfHit hits[5]; memset(hits, 0, sizeof hits);
    uint32_t h = SurfQuery(mod);
    float f[3] = {from.x, from.y, from.z}, d[3] = {dir.x, dir.y, dir.z};
    for (int k = 0; k < 3; k++) if (!isfinite(f[k]) || !isfinite(d[k])) return 0;
    if (h == 0 || g_surfCast == NULL || !(length > 0.01f)) return 0;
    if (length > 499.0f) length = 499.0f;
    if (g_surfCast(h, f, d, length, 0, hits, 5) == 0) return 0;
    *out = hits[0];
    for (int k = 0; k < 3; k++) if (!isfinite(out->pos[k]) || !isfinite(out->normal[k])) return 0;
    return isfinite(out->distance) && out->distance >= 0.0f && out->distance <= length + 0.01f;
}

/* ---- spawned copies of our gun unit showing one node ---------------------------------------------------------------- */
static const int kHide[TL_HIDE_N] = TL_HIDE_NODES;
typedef struct FxCopy { uint32_t ref; uintptr_t world; int node; } FxCopy;
static int FxLive(HfMod* mod, FxCopy* c)
{
    uint32_t back = 0; uintptr_t u;
    if (c->ref == 0 || g_ndWorld == NULL || c->world != g_ndWorld()) return 0;
    u = (uintptr_t)g_ndUnitOf(c->ref);
    return u && Rd(mod, u + 8u, &back, 4) && back == c->ref;
}
static void FxNode(uint32_t ref, int node, const float rot9[9], V3 pos, V3 scale)
{
    float pose[16] = {rot9[0], rot9[1], rot9[2], rot9[3], rot9[4], rot9[5], rot9[6], rot9[7], rot9[8], pos.x, pos.y, pos.z, scale.x, scale.y, scale.z, TL_NODE_F15};
    g_ndSetPose(ref, node, pose);
}
static const float kI9[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
static void FxUpdate(HfMod* mod, uint32_t ref)
{
    uintptr_t w = g_ndWorld ? g_ndWorld() : 0, u = (uintptr_t)g_ndUnitOf(ref);
    (void)mod;
    if (w && u && g_ndUpdate) g_ndUpdate(w, u);
}
/* the copy (made now if it has none in this world); 0 when it cannot be made */
static int FxMake(HfMod* mod, FxCopy* c, int node, const char* what, V3 at)
{
    if (FxLive(mod, c)) return 1;
    c->ref = 0;
    if (g_spawnUnit == NULL || g_ndWorld == NULL || g_ourGunUnit == 0) return 0;
    uintptr_t world = g_ndWorld(); uint64_t none = 0, res = g_ourGunUnit;
    if (!world) return 0;
    float pose[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, at.x, at.y, at.z, 1};
    void* o = g_spawnUnit((void*)world, &res, &none, pose, 0, 0, 1, 0);
    uint32_t h = 0;
    if (o == NULL || !Rd(mod, (uintptr_t)o + 8u, &h, 4) || h == 0) { HF_API(mod)->log(mod, "%s: the engine made no copy of our gun unit", what); return 0; }
    c->ref = h; c->world = world; c->node = node;
    for (int i = 0; i < TL_HIDE_N; i++) FxNode(h, kHide[i], kI9, v3(0, 0, 0), v3(0.001f, 0.001f, 0.001f));
    FxNode(h, node, kI9, v3(0, 0, 0), v3(0.001f, 0.001f, 0.001f));
    FxUpdate(mod, h);                                                  /* nothing shows until it is placed */
    HF_API(mod)->log(mod, "%s: a copy of our gun unit made (unit %08x), shows node %d only", what, h, node);
    return 1;
}
/* pose the copy: its root at the world matrix (rot rows r0 r1 r2, position p); its node at its build pivot, scaled */
static void FxPlace(HfMod* mod, FxCopy* c, V3 r0, V3 r1, V3 r2, V3 p, V3 pivot, V3 scale)
{
    float rot[9] = {r0.x, r0.y, r0.z, r1.x, r1.y, r1.z, r2.x, r2.y, r2.z};
    FxNode(c->ref, 0, rot, p, v3(1, 1, 1));
    FxNode(c->ref, c->node, kI9, vmul(pivot, 1000.0f), vmul(scale, 1000.0f));   /* under the shrunk boss: x 1000 back */
    FxUpdate(mod, c->ref);
}
static void FxPark(HfMod* mod, FxCopy* c)
{
    if (!FxLive(mod, c)) return;
    FxNode(c->ref, c->node, kI9, v3(0, 0, 0), v3(0.001f, 0.001f, 0.001f));
    FxUpdate(mod, c->ref);
}

/* ---- the lance in flight -------------------------------------------------------------------------------------------- */
/* 0.1.37 co-op: one of each per player (tl_coop.h seats). g_who = the seat the game thread is working for; the damage listeners run on
 * any thread and name the seat themselves, never g_who */
typedef struct TlLance { int on; float t, stop; V3 from, dir, right, up; } TlLance;
static FxCopy g_lanceCopyS[TL_SEATS];
static TlLance g_lanceS[TL_SEATS];
#define g_lanceCopy (g_lanceCopyS[g_who])
#define g_lance (g_lanceS[g_who])
static void LanceStart(HfMod* mod, V3 muzzle, V3 dir, V3 up)
{
    SurfHit hit;
    V3 right = vnorm(vcross(dir, up)); up = vnorm(vcross(right, dir));
    g_lance.on = 1; g_lance.t = 0.0f; g_lance.from = muzzle; g_lance.dir = dir; g_lance.right = right; g_lance.up = up;
    g_lance.stop = SurfCast(mod, muzzle, dir, TL_RANGE, &hit) ? hit.distance : TL_RANGE;
    if (!FxMake(mod, &g_lanceCopy, TL_NODE_LANCE, "lance", muzzle)) { g_lance.on = 0; return; }
    static int lines;
    if (lines++ < 12) HF_API(mod)->log(mod, "lance: flies %.1f m (%s)", (double)g_lance.stop, g_lance.stop < TL_RANGE ? "a wall stops it" : "its full range");
}
/* a node's world matrix as the scene graph has it, any scale (FxWorld insists on ~1); 1 when it reads */
static int FxWorldAny(HfMod* mod, uint32_t ref, int node, float out[16])
{
    if (!SameBuild(HF_API(mod))) return 0;
    uintptr_t u = g_ndUnitOf ? (uintptr_t)g_ndUnitOf(ref) : 0, table = 0, graph = 0, sg = 0, worlds = 0; uint32_t back = 0;
    if (!u || !Rd(mod, u + 0x8u, &back, 4) || back != ref || !Rd(mod, u, &table, 8) || table < 0x10000 || !Rd(mod, table + 0xE8u, &graph, 8) || graph < 0x10000) return 0;
    if ((sg = ((FxGraphFn)graph)(u)) == 0 || !Rd(mod, sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !Rd(mod, worlds + (uintptr_t)node * 64u, out, 64)) return 0;
    return 1;
}
/* played 12-16: the log said the lance flew, the player saw nothing. The first shots' frames log where the engine really
 * has the copy (root and lance node: place, axis lengths) next to where we asked for it */
static void LanceProbe(HfMod* mod, int frame, V3 want, float w, float sy)
{
    static int shots, lines; static int lastFrame = 1 << 30;
    if (frame <= lastFrame) shots++;
    lastFrame = frame;
    if (shots > 2 || lines >= 40) return;
    float R[16], L[16]; int r = FxWorldAny(mod, g_lanceCopy.ref, 0, R), l = FxWorldAny(mod, g_lanceCopy.ref, g_lanceCopy.node, L);
    V3 rp = r ? Row(R, 3) : v3(NAN, NAN, NAN), lp = l ? Row(L, 3) : v3(NAN, NAN, NAN);
    float lx = l ? sqrtf(vdot(Row(L, 0), Row(L, 0))) : NAN, ly = l ? sqrtf(vdot(Row(L, 1), Row(L, 1))) : NAN;
    lines++;
    HF_API(mod)->log(mod, "lance probe shot %d frame %d: asked root at (%.1f %.1f %.1f) w %.2f len %.2f | engine root (%.1f %.1f %.1f) %s, lance node (%.1f %.1f %.1f) axes x %.3f y %.3f %s",
        shots, frame, (double)want.x, (double)want.y, (double)want.z, (double)w, (double)sy, (double)rp.x, (double)rp.y, (double)rp.z, r ? "" : "(no read)",
        (double)lp.x, (double)lp.y, (double)lp.z, (double)lx, (double)ly, l ? "" : "(no read)");
}
/* 0.1.16 (user 12-18 picked clip L28: "Yes, build it"): one copy shows three of our nodes, all with their point at the head:
 *   tl_lance   the white-hot core and the first set of streaks, spinning TL_LANCE_SPIN;
 *   tl_swirl   the second set of streaks, spinning the other way, 1.3x as fast;
 *   tl_thread  the thread. Lit TL_LANCE_HOLD_S once the head stops; then the core and both sets shrink onto the thread
 *              (TL_LANCE_COLL_S, spinning faster); the thread flashes and burns out from the gun to the tip (TL_LANCE_BURN_S).
 * The copy's root stays at the muzzle (0.1.13: the engine culls by the root). */
static void LanceRotY(float a, float r[9]) { float c = cosf(a), s = sinf(a); r[0] = c; r[1] = 0; r[2] = -s; r[3] = 0; r[4] = 1; r[5] = 0; r[6] = s; r[7] = 0; r[8] = c; }
static void LanceShow(uint32_t ref, int node, float spin, V3 at, float w, float len)
{
    float r[9]; LanceRotY(spin, r);
    if (w < 0.001f || len < 0.001f) { FxNode(ref, node, kI9, v3(0, 0, 0), v3(0.001f, 0.001f, 0.001f)); return; }
    FxNode(ref, node, r, vmul(at, 1000.0f), v3(w * 1000.0f, len * 1000.0f, w * 1000.0f));   /* under the shrunk boss: x 1000 back */
}
static void LanceTick(HfMod* mod, float dt)
{
    if (!g_lance.on) return;
    if (!FxLive(mod, &g_lanceCopy)) { static int gone; if (gone++ < 4) HF_API(mod)->log(mod, "lance: its copy is gone mid-flight"); g_lance.on = 0; return; }
    static V3 askedAt; static float askedW, askedLen; static int frame;
    if (g_who != 0) {}                                            /* the probe follows your own lance only */
    else if (g_lance.t == 0.0f) frame = 0;
    else LanceProbe(mod, frame, askedAt, askedW, askedLen);       /* last frame's ask vs what the engine kept since */
    if (g_who == 0) frame++;
    g_lance.t += dt;
    float d = g_lance.t * TL_LANCE_SPEED, head = d < g_lance.stop ? d : g_lance.stop;
    float after = d > g_lance.stop ? (d - g_lance.stop) / TL_LANCE_SPEED : 0.0f;
    float tc = after - TL_LANCE_HOLD_S, tb = tc - TL_LANCE_COLL_S;          /* time into the collapse, into the burn-out */
    if (tb >= TL_LANCE_BURN_S) { g_lance.on = 0; FxPark(mod, &g_lanceCopy); LanceShow(g_lanceCopy.ref, TL_NODE_SWIRL, 0, v3(0, 0, 0), 0, 0); LanceShow(g_lanceCopy.ref, TL_NODE_THREAD, 0, v3(0, 0, 0), 0, 0); FxUpdate(mod, g_lanceCopy.ref); return; }
    float sy = head / TL_LANCE_LEN, w = TL_LANCE_W;
    if (head < 1.0f) w *= 0.12f + 0.88f * head;                                    /* narrow as it leaves the rails */
    if (sy < 0.001f) sy = 0.001f;
    float spin = TL_LANCE_SPIN * g_lance.t;
    if (tc > 0.0f)
    {
        float x = tc < TL_LANCE_COLL_S ? tc / TL_LANCE_COLL_S : 1.0f;
        w *= powf(1.0f - x, 1.6f); spin += 6.0f * tc * tc;
    }
    float burn = tb > 0.0f ? tb / TL_LANCE_BURN_S : 0.0f;
    float wt = TL_LANCE_W * (tc > 0.0f ? 1.6f * (1.0f - burn) + 0.4f : 1.0f);    /* the thread swells as the rest collapses onto it */
    if (tb > 0.0f && tb < 0.10f) wt += TL_LANCE_W * 2.2f * (1.0f - tb / 0.10f);  /* and flashes as it starts to burn out */
    float ty = sy * (1.0f - burn);                                                 /* shortens from the gun end: the point stays at the head */
    float rot[9] = {g_lance.right.x, g_lance.right.y, g_lance.right.z, g_lance.dir.x, g_lance.dir.y, g_lance.dir.z, g_lance.up.x, g_lance.up.y, g_lance.up.z};
    V3 hd = v3(0, head, 0);
    FxNode(g_lanceCopy.ref, 0, rot, g_lance.from, v3(1, 1, 1));
    LanceShow(g_lanceCopy.ref, TL_NODE_LANCE, spin, hd, w, sy);
    LanceShow(g_lanceCopy.ref, TL_NODE_SWIRL, -1.3f * spin - 0.7f, hd, w * 1.05f, sy);
    LanceShow(g_lanceCopy.ref, TL_NODE_THREAD, 0.0f, hd, wt, ty);
    FxUpdate(mod, g_lanceCopy.ref);
    if (g_who == 0) askedAt = vadd(g_lance.from, vmul(g_lance.dir, head)), askedW = w, askedLen = sy;
}

/* ---- the wide hit: parallel rounds round the line, each enemy once per shot ---------------------------------------- */
static struct { int on, variant; float age; V3 muzzle, dir, up; } g_wideRetryS[TL_SEATS];
static volatile LONG g_wideOutS[TL_SEATS];
#define g_wideRetry (g_wideRetryS[g_who])
#define g_wideOut (g_wideOutS[g_who])
static void WideFire(HfMod* mod, int variant, V3 muzzle, V3 dir, V3 up)
{
    const HfApi* hf = HF_API(mod);
    static int lines;
    if (NetJoined()) return;                       /* 0.1.37: the host fires them for you (tl_net.h) */
    if (!TL_WIDE || g_wide[variant] == 0 || hf->size < offsetof(HfApi, spawn_projectile) + sizeof(void*) || hf->spawn_projectile == NULL) return;
    V3 right = vnorm(vcross(dir, up)); up = vnorm(vcross(right, dir));
    V3 at0 = vadd(muzzle, vmul(dir, TL_WIDE_AHEAD));
    float d[3] = {dir.x, dir.y, dir.z};
    int ok = 0, n = 0;
    static const int kCount[4] = {TL_WIDE_INNER, TL_WIDE_MID, TL_WIDE_OUTER, TL_WIDE_EDGE};
    static const float kR[4] = {TL_WIDE_R_INNER, TL_WIDE_R_MID, TL_WIDE_R_OUTER, TL_WIDE_R_EDGE};
    for (int ring = 0; ring < 4; ring++)   /* 0.1.22: + the edge ring at the lance's drawn edge */
    {
        int count = kCount[ring]; float r = kR[ring];
        for (int k = 0; k < count; k++)
        {
            float a = 6.2831853f * ((float)k + 0.5f * (float)(ring & 1)) / (float)count;
            V3 p = vadd(at0, vadd(vmul(right, r * cosf(a)), vmul(up, r * sinf(a))));
            float pos[3] = {p.x, p.y, p.z};
            int res = hf->spawn_projectile(mod, g_wide[variant], pos, d); n++;
            if (res == (int)HF_ACT_WAITING && n == 1)
            {
                /* the round's look is still loading (the call asked for it): the same shot again next frames, 0.25 s at most */
                if (!g_wideRetry.on) { g_wideRetry.on = 1; g_wideRetry.age = 0.0f; g_wideRetry.variant = variant; g_wideRetry.muzzle = muzzle; g_wideRetry.dir = dir; g_wideRetry.up = up; }
                return;
            }
            ok += res == (int)HF_ACT_DONE || res == (int)HF_ACT_REQUESTED;
        }
    }
    if (g_who != 0 && ok > 0)
    {   /* a teammate's centre round is his machine's and cancelled there: the host fires one down the middle too */
        float pos[3] = {at0.x, at0.y, at0.z}; int res = hf->spawn_projectile(mod, g_wide[variant], pos, d);
        n++; ok += res == (int)HF_ACT_DONE || res == (int)HF_ACT_REQUESTED;
    }
    g_wideOut = ok;   /* 0.1.33: PickHit may hold a hit back only when our rounds really leave (the host) */
    if (lines++ < 8) hf->log(mod, "wide hit: %d of %d parallel rounds out (type %u; not the host? then none: %s)", ok, n, g_wide[variant], ok ? "fine" : hf->last_log(mod));
}
/* 0.1.7 relay volleys (played 0.1.6: "doesnt go through big enemy bodies": SHOT 4 = 14 hits on 1 target over 3.8 m, every round
 * stopped in one big body). Small volleys start further down the line, every TL_RELAY_STEP m out to TL_PIERCE_RANGE (user: 125 m),
 * never past the first wall: each starts beyond what stopped the ones before. The one-hit list cancels repeat hits on a target.
 * Spread over a few frames (TL_RELAY_PER_TICK stages each). */
/* 0.1.33 (played 0.1.32: "i did notice a lag between the visual effects now so just make them look like they used to"): the shot
 * leaves as in 0.1.30 again, all side rounds in the shot's tick; 0.1.31's best-hit choice is made in PickHit instead. */
static struct { int on, variant, k, kmax; V3 at0, dir, right, up; } g_relayS[TL_SEATS];
#define g_relay (g_relayS[g_who])
static void RelayStart(HfMod* mod, int variant, V3 muzzle, V3 dir, V3 up)
{
    if (!TL_RELAY || !TL_WIDE || g_wide[variant] == 0 || NetJoined()) return;
    V3 right = vnorm(vcross(dir, up)); up = vnorm(vcross(right, dir));
    float reach = TL_PIERCE_RANGE; SurfHit hit;
    if (SurfCast(mod, muzzle, dir, TL_PIERCE_RANGE, &hit)) reach = hit.distance - 0.5f;
    g_relay.on = reach > TL_WIDE_AHEAD + TL_RELAY_STEP; g_relay.variant = variant; g_relay.k = 1;
    g_relay.kmax = (int)((reach - TL_WIDE_AHEAD) / TL_RELAY_STEP);
    g_relay.at0 = vadd(muzzle, vmul(dir, TL_WIDE_AHEAD)); g_relay.dir = dir; g_relay.right = right; g_relay.up = up;
    static int lines;
    if (lines++ < 8) HF_API(mod)->log(mod, "relay: %d volleys of %d rounds every %.0f m out to %.1f m (%s)", g_relay.on ? g_relay.kmax : 0, 1 + TL_RELAY_RING + TL_RELAY_RING2,
        (double)TL_RELAY_STEP, (double)reach, reach < TL_PIERCE_RANGE ? "a wall" : "its full reach");
}
static int g_relayLeft;   /* 0.1.37: the tick's volleys are shared by all seats, yours first: four shots at once load the host's frame no more than one */
static void RelayTick(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (!g_relay.on) return;
    if (hf->size < offsetof(HfApi, spawn_projectile) + sizeof(void*) || hf->spawn_projectile == NULL) { g_relay.on = 0; return; }
    float d[3] = {g_relay.dir.x, g_relay.dir.y, g_relay.dir.z};
    for (int n = 0; n < TL_RELAY_PER_TICK && g_relayLeft > 0 && g_relay.k <= g_relay.kmax; n++, g_relay.k++, g_relayLeft--)
    {
        V3 c = vadd(g_relay.at0, vmul(g_relay.dir, TL_RELAY_STEP * (float)g_relay.k));
        for (int j = 0; j <= TL_RELAY_RING + TL_RELAY_RING2; j++)
        {
            V3 p = c;
            if (j > 0)
            {   /* 0.1.31: + a second ring at the hit's full width */
                int two = j > TL_RELAY_RING, cnt = two ? TL_RELAY_RING2 : TL_RELAY_RING; float r = two ? TL_RELAY_R2 : TL_RELAY_R;
                float a = 6.2831853f * ((float)j + 0.5f * (float)(g_relay.k & 1)) / (float)cnt;
                p = vadd(c, vadd(vmul(g_relay.right, r * cosf(a)), vmul(g_relay.up, r * sinf(a))));
            }
            float pos[3] = {p.x, p.y, p.z};
            hf->spawn_projectile(mod, g_wide[g_relay.variant], pos, d);
        }
    }
    if (g_relay.k > g_relay.kmax) g_relay.on = 0;
}
static void WideRetry(HfMod* mod, float dt)
{
    if (!g_wideRetry.on) return;
    g_wideRetry.age += dt;
    if (g_wideRetry.age > 0.25f) { g_wideRetry.on = 0; HF_API(mod)->log(mod, "wide hit: the parallel rounds' look did not load in time: this shot hit along the lance's line only"); return; }
    float age = g_wideRetry.age; g_wideRetry.on = 0;
    /* a few frames late, from the same muzzle (the 600 ms one-hit window still covers them) */
    WideFire(mod, g_wideRetry.variant, g_wideRetry.muzzle, g_wideRetry.dir, g_wideRetry.up);
    if (g_wideRetry.on) g_wideRetry.age = age;                         /* still loading: the clock keeps running from the shot */
}

/* Which hits are this shot's: the game reports our damage changed (3011 arrives as 2964, 2977, x2, x5: played 12-16), so
 * the amount cannot tell. A hit within TL_DEDUP_MS of the shot (2000 m/s over 400 m = 0.2 s, late parallel rounds 0.25 s)
 * and within TL_HIT_NEAR of the lance's line (the outer ring of rounds plus a body's reach) is the shot's. */
#define TL_DEDUP_MS 600u
#define TL_HIT_NEAR (TL_WIDE_R_EDGE + 0.9f)    /* the hit's edge ring (0.1.22; was the 1.75 m ring) + a body's reach */
static volatile LONG g_lineShotS[TL_SEATS];              /* the shot whose line that seat's lance holds (0: none yet) */
#define g_lineShot (g_lineShotS[g_who])
static float ShotLineOff(int who, const float p[3], float* along)   /* 0.1.31: metres off the shot's line, and along it from the muzzle */
{
    const TlLance* l = &g_lanceS[who];
    V3 q = vsub(v3(p[0], p[1], p[2]), l->from);
    float t = vdot(q, l->dir); V3 r = vsub(q, vmul(l->dir, t));
    *along = t; return sqrtf(vdot(r, r));
}
static int OnShotLine(int who, const float p[3])
{
    float t, off = ShotLineOff(who, p, &t);
    return t >= -1.0f && t <= g_lanceS[who].stop + 3.0f && off <= TL_HIT_NEAR;
}
/* targets already hit by shot `shot` (lance or parallel rounds): one hit per enemy per shot */
static volatile LONG g_dedupBusy;
static struct { uint32_t target[128]; int hits[128], n; long shot; } g_dedupS[TL_SEATS];   /* shot 0: none yet (keys start at 1) */
/* 0.1.21: `max` hits per target per key (the second phase: TL_P2_HITS); returns 1 when this hit is one too many, and the
 * hit's number (1 ..) in *nth */
static int DedupOver(int who, long shot, uint32_t target, int max, int* nth)
{
    int over = 0, i;
    while (InterlockedCompareExchange(&g_dedupBusy, 1, 0) != 0) Sleep(0);
    uint32_t* t = g_dedupS[who].target; int* h = g_dedupS[who].hits; int* n = &g_dedupS[who].n;
    if (shot != g_dedupS[who].shot) { g_dedupS[who].shot = shot; *n = 0; }
    for (i = 0; i < *n; i++) if (t[i] == target) break;
    if (i == *n && *n < 128) { t[*n] = target; h[(*n)++] = 0; }
    if (i < *n) { if (h[i] >= max) over = 1; else h[i]++; if (nth) *nth = h[i] + over; }
    InterlockedExchange(&g_dedupBusy, 0);
    return over;
}
/* 0.1.33: which of a shot's many hits on an enemy is the one that counts (tl_logic.h tl_pick_*). All rounds arrive in the same
 * frame in no order: a hit near the aim counts at once; an outer one (a leg, a claw) is held TL_PICK_MS, and when nothing nearer came
 * its place gets one round of its own (PickTick). Hits come on any thread: the one-hit list's lock guards both. */
static TlPick g_pickS[TL_SEATS];
#define g_pick (g_pickS[g_who])
static void PickStart(void)
{
    while (InterlockedCompareExchange(&g_dedupBusy, 1, 0) != 0) Sleep(0);
    tl_pick_start(&g_pick);
    InterlockedExchange(&g_dedupBusy, 0);
}
static int PickHit(int who, uint32_t target, float off, const float at[3], ULONGLONG now)
{
    while (InterlockedCompareExchange(&g_dedupBusy, 1, 0) != 0) Sleep(0);
    int r = tl_pick_hit(&g_pickS[who], target, off, at, now, TL_PICK_NEAR, g_wideOutS[who] > 0);
    InterlockedExchange(&g_dedupBusy, 0);
    return r;
}
static void PickTick(HfMod* mod)
{
    static int lines;
    for (int n = 0; n < TL_PICK_MAX; n++)
    {
        float at[3], off = 0.0f; uint32_t target = 0; int tries = 0;
        while (InterlockedCompareExchange(&g_dedupBusy, 1, 0) != 0) Sleep(0);
        int r = tl_pick_due(&g_pick, GetTickCount64(), TL_PICK_MS, TL_PICK_TRIES, &target, at, &off, &tries);
        InterlockedExchange(&g_dedupBusy, 0);
        if (r == 0) return;
        if (r == 2) { if (lines++ < 40) HF_API(mod)->log(mod, "pick: target %u got away from its held hit (%.2f m off the line) after %d rounds", target, (double)off, tries); continue; }
        V3 p = vsub(v3(at[0], at[1], at[2]), vmul(g_lance.dir, tries == 1 ? 0.6f : 1.5f));
        float pos[3] = {p.x, p.y, p.z}, d[3] = {g_lance.dir.x, g_lance.dir.y, g_lance.dir.z};
        int res = HF_API(mod)->spawn_projectile(mod, g_wide[0], pos, d);
        if (lines++ < 40) HF_API(mod)->log(mod, "pick: target %u: no hit nearer than %.2f m off the line: round %d to that place (answer %d)", target, (double)off, tries, res);
    }
}

/* ---- the battery: the reload's gun parts and the thrown burnt battery ----------------------------------------------- */
enum { BAT_FRESH, BAT_BURNT, BAT_EMPTY };
static FxCopy g_throwCopyS[TL_SEATS];
#define g_throwCopy (g_throwCopyS[g_who])
#define g_throw (g_throwS[g_who])
static float g_seatGain[TL_SEATS] = {1.0f};               /* how loud that player's gun is here (tl_mates.h); yours 1 */
static struct { int on, landed; float t, heat, lie; V3 c, v, axis; float spin; V3 r0, r1, r2; } g_throwS[TL_SEATS];   /* c: the battery's centre (world) */
static const float kBattPivot[3] = TL_PIVOT_BATT, kBurntPivot[3] = TL_PIVOT_BBURNT, kLatR[3] = TL_PIVOT_LATR, kLatL[3] = TL_PIVOT_LATL;
#ifdef TL_PIVOT_DOOR
static const float kDoorPivot[3] = TL_PIVOT_DOOR;
#else
static const float kDoorPivot[3] = {0.0f, 0.0f, 0.0f};   /* 0.1.16: no door */
#endif
static void ThrowStart(HfMod* mod, const float* Wg, int side)
{   /* side (0.1.15 side door): kicked out to the gun's left, not back off the rails */
    V3 c0 = side ? v3(kBurntPivot[0] - TL_RL_SIDE_OUT, kBurntPivot[1], kBurntPivot[2]) : v3(kBurntPivot[0], kBurntPivot[1] - RL_OUT, kBurntPivot[2]);
    if (!FxMake(mod, &g_throwCopy, TL_NODE_BBURNT, "burnt battery", XPt(Wg, c0))) return;
    memset(&g_throw, 0, sizeof g_throw);
    g_throw.on = 1; g_throw.heat = 1.0f;
    g_throw.r0 = Row(Wg, 0); g_throw.r1 = Row(Wg, 1); g_throw.r2 = Row(Wg, 2);
    g_throw.c = XPt(Wg, c0);
    g_throw.v = side ? XDir(Wg, v3(-RL_V0, 0, 0.6f)) : XDir(Wg, v3(0, -RL_V0, 0.6f));   /* out of the open side (or back off the rails), a little up */
    g_throw.axis = vnorm(XDir(Wg, side ? v3(.15f, 1, 0) : v3(1, .15f, 0))); g_throw.spin = -2.6f;
}
static void ThrowTick(HfMod* mod, float dt)
{
    if (!g_throw.on) return;
    if (!FxLive(mod, &g_throwCopy)) { g_throw.on = 0; return; }
    g_throw.t += dt;
    if (!g_throw.landed)
    {
        V3 step = vadd(vmul(g_throw.v, dt), v3(0, 0, -4.905f * dt * dt));
        float len = sqrtf(vdot(step, step)); SurfHit hit;
        if (len > 1e-5f && SurfCast(mod, g_throw.c, vmul(step, 1.0f / len), len + 0.06f, &hit))
        {
            g_throw.landed = 1; g_throw.c = v3(hit.pos[0] + hit.normal[0] * 0.07f, hit.pos[1] + hit.normal[1] * 0.07f, hit.pos[2] + hit.normal[2] * 0.07f);
            V3 n = vnorm(v3(hit.normal[0], hit.normal[1], hit.normal[2])), fwd = vsub(g_throw.r1, vmul(n, vdot(g_throw.r1, n)));
            fwd = vnorm(fwd); g_throw.r2 = n; g_throw.r1 = fwd; g_throw.r0 = vnorm(vcross(fwd, n));
            if (TL_OWN_SOUNDS) TlSound(HF_API(mod), mod, TL_SND_COOL, TL_SOUND_COOL_GAIN * g_seatGain[g_who], 0);
            static int lines; if (lines++ < 6) HF_API(mod)->log(mod, "burnt battery: landed after %.2f s", (double)g_throw.t);
        }
        else if (g_throw.t > 3.0f || (g_surfState == -1 && g_throw.t > 0.45f)) g_throw.landed = 1;    /* nothing found under it: it stops where it is */
        else
        {
            g_throw.c = vadd(g_throw.c, step); g_throw.v = vadd(g_throw.v, v3(0, 0, -9.81f * dt));
            float a = g_throw.spin * dt;
            g_throw.r0 = vrot(g_throw.r0, g_throw.axis, a); g_throw.r1 = vrot(g_throw.r1, g_throw.axis, a); g_throw.r2 = vrot(g_throw.r2, g_throw.axis, a);
        }
    }
    else g_throw.lie += dt;
    float heat = tl_heat_cool_fill(g_throw.t, TL_BATT_COOL_S);   /* 0.1.20: its cooling screen's fill */
    if (g_throw.landed && g_throw.lie > 0.1f && heat <= 0.0f && g_throw.heat <= 0.0f)   /* only once cold (a linear fill moves < 0.002 a frame) */
    {
        if (g_throw.lie > TL_BATT_LIE_S) { g_throw.on = 0; FxPark(mod, &g_throwCopy); }
        return;                                                        /* lying still and cooled: nothing to redo */
    }
    g_throw.heat = heat;
    /* the root so that the battery's centre (its build pivot) lands on c: root = c - pivot * R */
    float R[16] = {g_throw.r0.x, g_throw.r0.y, g_throw.r0.z, 0, g_throw.r1.x, g_throw.r1.y, g_throw.r1.z, 0, g_throw.r2.x, g_throw.r2.y, g_throw.r2.z, 0, 0, 0, 0, 1};
    V3 root = vsub(g_throw.c, XDir(R, v3(kBurntPivot[0], kBurntPivot[1], kBurntPivot[2])));
    FxPlace(mod, &g_throwCopy, g_throw.r0, g_throw.r1, g_throw.r2, root, v3(kBurntPivot[0], kBurntPivot[1], kBurntPivot[2]), v3(1, 1, 1));
    /* 0.1.20: the spent battery's cooling cracks (its heat screens, build_tl.py bburnt.cool) shrink into its seat end as it cools */
    {   float fl[TL_GAUGES]; for (int k = 0; k < TL_GAUGES; k++) fl[k] = -1.0f;
        fl[TL_GAUGE_HOT] = 0.0f; fl[TL_GAUGE_COOL] = heat;
        GaugeSet(mod, g_throwCopy.ref, fl); }
    if (g_throw.lie > TL_BATT_LIE_S) { g_throw.on = 0; FxPark(mod, &g_throwCopy); }
}
/* the held gun's battery parts at reload frame f (f < 0: no reload running), for battery state st */
/* The held gun's own nodes (latches, both batteries, the burn skin). Played 12-16: "battery jitter". Posed from the game
 * thread and then forced through an update of the gun, they used the gun's place from another moment than the engine's
 * own pass and swam as the gun moved. Now, while the engine's transform solve is hooked (tl_arms.h), their local poses go
 * into that solve for this gun (GpApply), the moment the engine turns locals into world poses; else the old way. */
#ifndef TL_NODE_DOOR      /* 0.1.16 (user 12-18: "ditch the side door too"): the model has no door; its pose is skipped */
#define TL_NODE_DOOR (-1)
#endif
#ifndef TL_NODE_GATE      /* 0.1.16: the crossbar's gate and the battery's top handle (build_tl.py); -1: a model without them */
#define TL_NODE_GATE (-1)
#define TL_PIVOT_GATE {0.0f, 0.0f, 0.0f}
#endif
#ifndef TL_NODE_HANDLE
#define TL_NODE_HANDLE (-1)
#define TL_PIVOT_HANDLE {0.0f, 0.0f, 0.0f}
#endif
#ifndef TL_NODE_SOOTR      /* 0.1.24: the movers' own soot (build_tl.py tl_sootr / tl_sootl / tl_sootg); -1: a model without them */
#define TL_NODE_SOOTR (-1)
#endif
#ifndef TL_NODE_SOOTL
#define TL_NODE_SOOTL (-1)
#endif
#ifndef TL_NODE_SOOTG
#define TL_NODE_SOOTG (-1)
#endif
static const float kGatePivot[3] = TL_PIVOT_GATE;   /* the handle hangs on the battery's own pivot (tl_handle = tl_batt's) */
enum { GP_LATR, GP_LATL, GP_BBURNT, GP_BATT, GP_BURN, GP_HEAT, GP_WARM, GP_DOOR, GP_GATE, GP_HANDLE, GP_SOOTR, GP_SOOTL, GP_SOOTG, GP_N };
static const int kGpNode[GP_N] = {TL_NODE_LATR, TL_NODE_LATL, TL_NODE_BBURNT, TL_NODE_BATT, TL_NODE_BURN, TL_NODE_HEAT, TL_NODE_WARM, TL_NODE_DOOR, TL_NODE_GATE, TL_NODE_HANDLE, TL_NODE_SOOTR, TL_NODE_SOOTL, TL_NODE_SOOTG};
typedef struct TlGp
{
    float m[GP_N][16]; int set[GP_N];
    volatile LONG busy; volatile LONG64 worlds;                    /* this gun's world poses (its solve's worlds) */
    int solve;                                                     /* 1: GpApply poses them */
    volatile LONG hits; int off, ticks;                            /* solves that posed them; 1: the solve never saw this gun, old way */
} TlGp;
static TlGp g_gpS[TL_SEATS];                                       /* 0.1.37: the gun in each player's hands */
#define g_gp (g_gpS[g_who].m)
#define g_gpSet (g_gpS[g_who].set)
#define g_gpBusy (g_gpS[g_who].busy)
#define g_gpWorlds (g_gpS[g_who].worlds)
#define g_gpSolve (g_gpS[g_who].solve)
#define g_gpHits (g_gpS[g_who].hits)
#define g_gpOff (g_gpS[g_who].off)
static void GpPose(uint32_t ref, int k, const float rot9[9], V3 pos, V3 scale)
{
    float p[16] = {rot9[0], rot9[1], rot9[2], rot9[3], rot9[4], rot9[5], rot9[6], rot9[7], rot9[8], pos.x, pos.y, pos.z, scale.x, scale.y, scale.z, TL_NODE_F15};
    if (kGpNode[k] < 0) return;                                    /* 0.1.16: no such node in this model (the door) */
    if (!g_gpSolve) { g_ndSetPose(ref, kGpNode[k], p); return; }
    while (InterlockedCompareExchange(&g_gpBusy, 1, 0) != 0) Sleep(0);
    memcpy(g_gp[k], p, 64); g_gpSet[k] = 1;
    InterlockedExchange(&g_gpBusy, 0);
}
/* the handle on the battery: the battery's own local (rows rot9, translation pos) with the handle drop m into its slot (0.1.16).
 * The model's handle rests flush (sunk RL_HSINK: an unposed gun shows it home), so it is lifted by RL_HSINK - drop along the battery's z */
static void GpHandle(uint32_t ref, const float rot9[9], V3 pos, float drop, int vis)
{
    float s = vis ? 1.0f : 0.001f, up = RL_HSINK - drop;
    GpPose(ref, GP_HANDLE, rot9, v3(pos.x + up * rot9[6], pos.y + up * rot9[7], pos.z + up * rot9[8]), v3(s, s, s));
}
static void GunParts(HfMod* mod, uint32_t ref, float f, int st, int stance, float gate, int burned)
{   /* f: the FULL motion's frame (0.1.16: stage B maps its clip onto it, TlRlFullFrame); stance: the clip slot that plays (-1: none /
     * the game's own reload); kRlSide[stance] = the side-door reload (0.1.15); gate 0..1 open */
    V3 pb = v3(kBattPivot[0], kBattPivot[1], kBattPivot[2]), pk = v3(kBurntPivot[0], kBurntPivot[1], kBurntPivot[2]);
    int stageB = stance == TL_RL_SLOT_B;
    /* 0.1.16 two-stage: the clamps stay open on an empty gun (stage A threw the battery out) until the new one locks them */
    float deg = f >= 0 ? (stageB && f < RL_CLAMP_LOCK ? 70.0f : RlKey(kLatch, 6, f)) : (st == BAT_EMPTY ? 70.0f : 0.0f);
    float gone = 0.001f, a = deg * 0.017453293f;
    /* latches: about z at their hinges, the left one mirrored (anim/cycle.py) */
    float rr[9] = {cosf(a), sinf(a), 0, -sinf(a), cosf(a), 0, 0, 0, 1}, rl[9] = {cosf(-a), sinf(-a), 0, -sinf(-a), cosf(-a), 0, 0, 0, 1};
    GpPose(ref, GP_LATR, rr, v3(kLatR[0], kLatR[1], kLatR[2]), v3(1, 1, 1));
    /* 0.1.15 side door: the bay's left wall + end-frame corner pop out to the left and slide down (kRlDoor); the left latch rides on it */
    int side = stance >= 0 && stance < TL_RL_STANCES && kRlSide[stance];
    float dr[2] = {0.0f, 0.0f};
    if (side && f >= 0) tl_rl_pair(kRlDoor[stance], TL_RL_FRAMES, f, dr);
    GpPose(ref, GP_DOOR, kI9, v3(kDoorPivot[0] - dr[0], kDoorPivot[1], kDoorPivot[2] - dr[1]), v3(1, 1, 1));
    GpPose(ref, GP_LATL, rl, v3(kLatL[0] - dr[0], kLatL[1], kLatL[2] - dr[1]), v3(1, 1, 1));
    /* the burnt battery on the gun: seated after a shot, sliding back from the kick until it leaves the rails */
    int sk = side && TL_SIDE_KICK;   /* 0.1.16: back kick again unless TL_SIDE_KICK */
    float slide = f >= 0 ? RlOldSlide(sk ? f - (float)(TL_RL_SIDE_KICK - RL_KICK) : f) : 0.0f;   /* sk: kicked later out of the door */
    int burntOn = st == BAT_BURNT && slide <= (sk ? TL_RL_SIDE_OUT : RL_OUT);
    GpPose(ref, GP_BBURNT, kI9, sk ? v3(pk.x - slide, pk.y, pk.z) : v3(pk.x, pk.y - slide, pk.z), burntOn ? v3(1, 1, 1) : v3(gone, gone, gone));
    /* the fresh battery: seated when fresh; in a reload, on the rails from frame 60, going home */
    float out = f >= 0 ? RlFreshOut(f) : (st == BAT_FRESH ? 0.0f : -1.0f);
    if (st == BAT_FRESH && f >= 0 && f < RL_KICK) out = 0.0f;
    if (g_who != 0 && f >= 60.0f && out < 0.0f) out = 0.0f;   /* 0.1.37: a teammate's has no hand clip over it: pressed home (-2 mm) it must not blink out */
    GpPose(ref, GP_BATT, kI9, v3(pb.x, pb.y - (out > 0 ? out : 0), pb.z), out >= 0 ? v3(1, 1, 1) : v3(gone, gone, gone));
    /* 0.1.16: the top handle rides the battery, up until the palm presses it flush (95..101); the gate slides open for its posts */
    GpHandle(ref, kI9, v3(pb.x, pb.y - (out > 0 ? out : 0), pb.z), f >= 0 ? RlHdrop(f) : RL_HSINK, out >= 0);
    GpPose(ref, GP_GATE, kI9, v3(kGatePivot[0] + TL_GATE_OPEN * gate, kGatePivot[1], kGatePivot[2]), v3(1, 1, 1));
    /* 0.1.24 (played 0.1.22: "burned texture stays in place during reload as the claws move"): their soot rides them (same pivots
     * as the latches / gate in build_tl.py), shown only once the gun is burned, as the rest of the burn */
    float bs = burned ? 1.0f : gone;
    GpPose(ref, GP_SOOTR, rr, v3(kLatR[0], kLatR[1], kLatR[2]), v3(bs, bs, bs));
    GpPose(ref, GP_SOOTL, rl, v3(kLatL[0] - dr[0], kLatL[1], kLatL[2] - dr[1]), v3(bs, bs, bs));
    GpPose(ref, GP_SOOTG, kI9, v3(kGatePivot[0] + TL_GATE_OPEN * gate, kGatePivot[1], kGatePivot[2]), v3(bs, bs, bs));
    (void)mod;
}
