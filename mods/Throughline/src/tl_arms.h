/* PLAS-60 Throughline 0.1.0: the approved reload's arms (anim/reload.py, exported by anim/make_tl_reload_data.py into
 * tl_reload_data.h, played by tl_reload.h) on your Helldiver, the way the IMP-45 Impaler's reach plays (impaler.c 0.1.32):
 * the engine's transform solve is hooked (both the serial and the job one, through HellForge's chain: Dual-Wield and the
 * Impaler hook the same two, each calls the next), and while a reload runs our arm bones go into your Helldiver's locals
 * just before the engine turns them into world poses. Standing and kneeling have their own clips; prone keeps the game's.
 * Only your Helldiver is touched (its worlds pointer), only while a reload runs. Unproven in game: the log says what it saw.
 * Included once by throughline.c after tl_fx.h. */
#pragma once
#include "tl_reload.h"

#define X_SOLVE 0x596F80u
#define X_SOLVE_PIN "48 8B C4 4C 89 48 20 4C 89 40 18 55 41 57 48 8D A8 D8 FD FF FF 48 81 EC 18 03 00 00"
#define X_JOB_SOLVE 0x596600u
#define X_JOB_SOLVE_PIN "48 8B C4 4C 89 48 20 55 41 54 48 8D A8 A8 FE FF FF 48 81 EC 48 02 00 00"

/* a resource name's id, as the game hashes names (MurmurHash64A, seed 0; hd2_ground_icon.h's hgi_name_id) */
static uint64_t ArmNameId(const char* name)
{
    const uint64_t m = 0xc6a4a7935bd1e995ull; const int r = 47;
    size_t len = strlen(name); uint64_t h = 0 ^ (len * m);
    const uint8_t* p = (const uint8_t*)name; const uint8_t* end = p + (len / 8) * 8;
    for (; p != end; p += 8) { uint64_t k; memcpy(&k, p, 8); k *= m; k ^= k >> r; k *= m; h ^= k; h *= m; }
    switch (len & 7)
    {
    case 7: h ^= (uint64_t)p[6] << 48; /* fall through */
    case 6: h ^= (uint64_t)p[5] << 40; /* fall through */
    case 5: h ^= (uint64_t)p[4] << 32; /* fall through */
    case 4: h ^= (uint64_t)p[3] << 24; /* fall through */
    case 3: h ^= (uint64_t)p[2] << 16; /* fall through */
    case 2: h ^= (uint64_t)p[1] << 8;  /* fall through */
    case 1: h ^= (uint64_t)p[0]; h *= m;
    }
    h ^= h >> r; h *= m; h ^= h >> r;
    return h;
}

typedef void (*ArmSolveFn)(uintptr_t hdr, uintptr_t locals, uintptr_t types, uintptr_t worlds, uintptr_t p5);
typedef uint8_t (*ArmHasNodeFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*ArmNodeIndexFn)(uint32_t unit, uint32_t name);
static ArmSolveFn g_armSolveOrig, g_armJobOrig;
static int g_armHooks;                       /* bit 0 serial, bit 1 job; -1 tried, none */
static TlRlState g_arm;                      /* node[] and the bases (under g_armBusy) */
static volatile LONG64 g_armStart, g_armStop, g_armWorlds;
static volatile LONG g_armBusy, g_armSolves, g_armEnds, g_armRun;
/* 0.1.16 (played 0.1.15: 395 / 372 / 268 / 86 solves per 5 s clip = the game's own reload showed on the other frames): a solve
 * of your Helldiver is also known by the worlds buffer it had before (it can swap between our ticks: both are read from YOUR
 * unit's scene graph, never another unit's); busy waits a moment, never skips at once; the done line says how many game frames
 * the clip ran over */
static volatile LONG64 g_armWorlds2; static volatile LONG g_armByHdr, g_armBusySkip, g_armTicks;
static uint32_t g_armRef;                    /* the body unit the nodes were looked up on */
static int g_armShoulder = -1;               /* its l_shoulder node (the stance's height) */
static LARGE_INTEGER g_armQpf;
static int g_armLines;
static float ArmSeconds(LONG64 now, LONG64 at) { return g_armQpf.QuadPart ? (float)((double)(now - at) / (double)g_armQpf.QuadPart) : 0.0f; }

static void ArmApply(uintptr_t hdr, uintptr_t locals, uintptr_t worlds)   /* any solve thread */
{
    LONG64 start = g_armStart;
    if (start == 0 || worlds == 0 || hdr < 0x10000 || locals < 0x10000) return;
    int byHdr = 0;
    if (worlds != (uintptr_t)g_armWorlds) { if (worlds != (uintptr_t)g_armWorlds2) return; byHdr = 1; }
    int spin = 0;
    while (InterlockedCompareExchange(&g_armBusy, 1, 0) != 0) { if (++spin > 4000) { InterlockedIncrement(&g_armBusySkip); return; } YieldProcessor(); }
    if (byHdr) InterlockedIncrement(&g_armByHdr);
    if (g_armStart == start)
    {
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        LONG64 stop = g_armStop;
        float t = ArmSeconds(now.QuadPart, start), sa = stop ? ArmSeconds(now.QuadPart, stop) : -1.0f, w = TlRlWeightEnd(t, sa, TlRlEnd(g_arm.stance));
        uint32_t count = *(const uint32_t*)hdr;
        uint32_t* bits = *(uint32_t* const*)(hdr + 0x40u);
        if (count > 0 && count < 4096u && TlRlApply(&g_arm, (float*)locals, count, (uintptr_t)bits >= 0x10000 ? bits : NULL, t, w) > 0) InterlockedIncrement(&g_armSolves);
        if (w <= 0.0f && (t >= TlRlEnd(g_arm.stance) || (stop && sa >= TL_RL_ABORT_S))) { InterlockedCompareExchange64(&g_armStart, 0, start); InterlockedIncrement(&g_armEnds); }
    }
    InterlockedExchange(&g_armBusy, 0);
}
/* the held gun's own nodes into its solve (tl_fx.h GpPose): only that gun (its worlds pointer, set each tick), only a unit
 * with our node count, never blocking (busy: the locals keep last frame's poses, which are the unit's own and persist) */
static void GpApply(uintptr_t hdr, uintptr_t locals, uintptr_t worlds)   /* any solve thread: never g_who here */
{
    if (worlds == 0 || hdr < 0x10000 || locals < 0x10000) return;
    TlGp* g = NULL;
    for (int s = 0; s < TL_SEATS && g == NULL; s++) if (worlds == (uintptr_t)g_gpS[s].worlds) g = &g_gpS[s];
    if (g == NULL || InterlockedCompareExchange(&g->busy, 1, 0) != 0) return;
    uint32_t count = *(const uint32_t*)hdr;
    uint32_t* bits = *(uint32_t* const*)(hdr + 0x40u);
    if (count == (uint32_t)TL_UNIT_NODES && worlds == (uintptr_t)g->worlds)
    {
        int n = 0;
        for (int k = 0; k < GP_N; k++)
        {
            if (!g->set[k]) continue;
            uint32_t nd = (uint32_t)kGpNode[k];
            memcpy((float*)locals + (size_t)nd * 16u, g->m[k], 64); n++;
            if ((uintptr_t)bits >= 0x10000) bits[(nd + 1u) >> 5] |= 1u << ((nd + 1u) & 31u);
        }
        if (n && (uintptr_t)bits >= 0x10000) bits[0] |= 1u;
        if (n) InterlockedIncrement(&g->hits);
    }
    InterlockedExchange(&g->busy, 0);
}
static void ArmSolveDetour(uintptr_t hdr, uintptr_t locals, uintptr_t types, uintptr_t worlds, uintptr_t p5)
{
    GpApply(hdr, locals, worlds);
    ArmApply(hdr, locals, worlds);
    g_armSolveOrig(hdr, locals, types, worlds, p5);
}
static void ArmJobDetour(uintptr_t hdr, uintptr_t locals, uintptr_t types, uintptr_t worlds, uintptr_t p5)
{
    GpApply(hdr, locals, worlds);
    ArmApply(hdr, locals, worlds);
    g_armJobOrig(hdr, locals, types, worlds, p5);
}
static void ArmHook(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (g_armHooks != 0 || !TL_RELOAD_ARMS) return;
    g_armHooks = -1; QueryPerformanceFrequency(&g_armQpf);
    uintptr_t exe = SameBuild(hf) ? hf->module_base("helldivers2.exe", NULL) : 0;
    if (!exe || hf->size < offsetof(HfApi, hook_ex) + sizeof(void*) || hf->hook_ex == NULL) { hf->log(mod, "reload arms: the engine's solve cannot be hooked here (other build or HellForge): the game's own reload plays"); return; }
    int h = 0;
    if (hf->code_matches(exe + X_JOB_SOLVE, X_JOB_SOLVE_PIN) && hf->hook_ex(mod, exe + X_JOB_SOLVE, (void*)ArmJobDetour, (void**)&g_armJobOrig, 0) == 0 && g_armJobOrig) h |= 2;
    if (hf->code_matches(exe + X_SOLVE, X_SOLVE_PIN) && hf->hook_ex(mod, exe + X_SOLVE, (void*)ArmSolveDetour, (void**)&g_armSolveOrig, 0) == 0 && g_armSolveOrig) h |= 1;
    g_armHooks = h ? h : -1;
    hf->log(mod, "reload arms: the engine's transform solve: job exe+0x%X %s, serial exe+0x%X %s", X_JOB_SOLVE, h & 2 ? "hooked" : "NOT hooked", X_SOLVE, h & 1 ? "hooked" : "NOT hooked");
}
static uintptr_t ArmUnits(HfMod* mod)
{
    uintptr_t game = HF_API(mod)->module_base("game.dll", NULL); uint64_t engine = 0, units = 0;
    if (!game || !Rd(mod, game + 0x3326308u, &engine, 8) || engine < 0x10000 || !Rd(mod, (uintptr_t)engine + 0x18u, &units, 8) || units < 0x10000) return 0;
    return (uintptr_t)units;
}
static uintptr_t ArmSlot(HfMod* mod, uintptr_t units, uint32_t off)
{
    uint64_t f = 0;
    return units && Rd(mod, units + off, &f, 8) && HandCode((uintptr_t)f) ? (uintptr_t)f : 0;
}
static uintptr_t ArmWorlds(HfMod* mod, uint32_t bref)
{
    uint32_t back = 0;
    uintptr_t u = bref ? (uintptr_t)g_ndUnitOf(bref) : 0, table = 0, graph = 0, sg = 0, worlds = 0;
    if (!u || !Rd(mod, u + 0x8u, &back, 4) || back != bref || !Rd(mod, u, &table, 8) || table < 0x10000 || !Rd(mod, table + 0xE8u, &graph, 8) || !HandCode((uintptr_t)graph) ||
        (sg = ((FxGraphFn)graph)(u)) == 0 || !Rd(mod, sg + 0x28u, &worlds, 8) || worlds < 0x10000) return 0;
    return worlds;
}
/* your Helldiver's body unit (its entity record +0xC), its bones looked up when it changes; 0 when not found */
static uint32_t ArmBody(HfMod* mod, uint32_t avatar)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* d = avatar && g_ndDesc ? g_ndDesc(avatar) : NULL; uint32_t e = 0, flags = 0, ref = 0;
    if (d == NULL || !Rd(mod, (uintptr_t)d + 0x8u, &e, 4) || e != avatar || !Rd(mod, (uintptr_t)d + 0x14u, &flags, 4) || !(flags & 1u) ||
        !Rd(mod, (uintptr_t)d + 0xCu, &ref, 4) || ref == 0 || ref == 0xFFFFFFFFu) return 0;
    if (ref == g_armRef) return ref;
    uintptr_t units = ArmUnits(mod), has = ArmSlot(mod, units, 0x6D0u), idx = ArmSlot(mod, units, 0x6D8u);
    int16_t nd[TL_RL_BONES]; int found = 0, arms = 1;
    for (int b = 0; b < TL_RL_BONES; b++)
    {
        uint32_t id = (uint32_t)(ArmNameId(kRlName[b]) >> 32), n = 0xFFFFFFFFu;
        if (has && idx && ((ArmHasNodeFn)has)(ref, id)) n = ((ArmNodeIndexFn)idx)(ref, id);
        nd[b] = n < 1024u ? (int16_t)n : (int16_t)-1;
        found += nd[b] >= 0;
    }
    for (int k = 0; k < TL_RL_NEED; k++) { int b = TlRlIndex(kRlNeed[k]); if (b < 0 || nd[b] < 0) arms = 0; }
    if (g_armLines++ < 20) hf->log(mod, "reload arms: your Helldiver (body unit %08x): %d of %d bones found%s", ref, found, TL_RL_BONES, arms ? "" : ": an arm bone is missing, the game's reload plays");
    if (!arms) return 0;
    while (InterlockedCompareExchange(&g_armBusy, 1, 0) != 0) Sleep(0);
    memcpy(g_arm.node, nd, sizeof nd); TlRlStart(&g_arm, 0);
    InterlockedExchange(&g_armBusy, 0);
    g_armRef = ref; g_armShoulder = nd[TlRlIndex("l_shoulder")];   /* by name (0.1.10: nd[1] became spine2 in 0.1.9) */
    return ref;
}
/* the stance from how high your Helldiver's left shoulder is over the GROUND under it (the game's raycast): 0 standing,
 * 1 kneeling, 2 prone (game's). 0.1.7: 0.1.3-0.1.6 measured it over the body's node 0, which sits at the hips and moves with
 * them (0.81-0.91 m standing AND crouched; photos 12-16 showed a standing Helldiver given the kneeling clip every time). */
static int ArmStance(HfMod* mod, uint32_t bref, float* height)
{
    float R[16], S[16]; SurfHit hit;
    *height = -1.0f;
    if (g_armShoulder < 0 || !FxWorld(mod, bref, 0, R) || !FxWorld(mod, bref, g_armShoulder, S)) return 0;
    V3 up = vnorm(Row(R, 2)), sh = Row(S, 3);
    float hips = vdot(vsub(sh, Row(R, 3)), up);
    if (SurfCast(mod, vadd(sh, vmul(up, 0.05f)), vmul(up, -1.0f), 3.0f, &hit))
    {
        *height = hit.distance - 0.05f;
        if (g_armLines < 40) HF_API(mod)->log(mod, "reload stance: left shoulder %.2f m over the ground (%.2f m over node 0): %s", (double)*height, (double)hips,
                                             *height > TL_KNEEL_BELOW ? "standing" : *height > TL_PRONE_BELOW ? "kneeling" : "prone");
        return *height > TL_KNEEL_BELOW ? 0 : *height > TL_PRONE_BELOW ? 1 : 2;
    }
    *height = hips;
    if (g_armLines < 40) HF_API(mod)->log(mod, "reload stance: no ground under the shoulder within 3 m (%.2f m over node 0): standing clip", (double)hips);
    return 0;
}
static int g_armProne;                       /* 0.1.37: the last reload began lying down (the game's own, no clip of ours) */
/* how high the left shoulder is over the ground now; -1: not known. Says nothing in the log */
static float ArmHeight(HfMod* mod, uint32_t avatar)
{
    float R[16], S[16]; SurfHit hit; uint32_t bref = ArmBody(mod, avatar);
    if (!bref || g_armShoulder < 0 || !FxWorld(mod, bref, 0, R) || !FxWorld(mod, bref, g_armShoulder, S)) return -1.0f;
    V3 up = vnorm(Row(R, 2));
    return SurfCast(mod, vadd(Row(S, 3), vmul(up, 0.05f)), vmul(up, -1.0f), 3.0f, &hit) ? hit.distance - 0.05f : -1.0f;
}
/* the game thread, at the reload's start: 0 standing / 1 kneeling clip runs; -1 none (prone, not found) */
static int ArmBegin(HfMod* mod, uint32_t avatar, int stageB)   /* 0.1.16: stageB 1 = the gun is empty: stage B (fetch + seat) */
{
    const HfApi* hf = HF_API(mod);
    g_armProne = 0;
    if (!TL_RELOAD_ARMS || g_armHooks <= 0) return -1;
    if (g_armStart != 0 && g_armStop == 0) return g_arm.stance;    /* one already runs: it goes on (its bases stay the game's) */
    uint32_t bref = ArmBody(mod, avatar);
    if (!bref) return -1;
    float hgt; int stance = ArmStance(mod, bref, &hgt);
    if (TL_ALWAYS_KNEEL && stance != 2) stance = stageB ? TL_RL_SLOT_B : TL_RL_SLOT_FULL;   /* 0.1.8: the Epoch's reload always kneels him; 0.1.16: slot = stage */
    uintptr_t worlds = ArmWorlds(mod, bref);
    if (stance == 2 || !worlds)
    {
        g_armProne = stance == 2;
        if (g_armLines++ < 40) hf->log(mod, "reload arms: not played (%s, shoulder %.2f m up): the game's reload", stance == 2 ? "prone" : "the scene graph does not read", (double)hgt);
        return -1;
    }
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    while (InterlockedCompareExchange(&g_armBusy, 1, 0) != 0) Sleep(0);
    TlRlStart(&g_arm, stance);
    InterlockedExchange64(&g_armWorlds, (LONG64)worlds); InterlockedExchange64(&g_armStop, 0); InterlockedExchange(&g_armSolves, 0);
    InterlockedExchange64(&g_armWorlds2, 0); InterlockedExchange(&g_armByHdr, 0); InterlockedExchange(&g_armBusySkip, 0); InterlockedExchange(&g_armTicks, 0);
    InterlockedExchange64(&g_armStart, now.QuadPart == 0 ? 1 : now.QuadPart);
    InterlockedExchange(&g_armBusy, 0);
    LONG run = InterlockedIncrement(&g_armRun);
    if (g_armLines++ < 60) hf->log(mod, "reload arms %ld: %s clip (shoulder %.2f m up), %.2f s", (long)run, stance == TL_RL_SLOT_B ? "stage B (empty gun: fetch + seat)" : "full", (double)hgt, (double)TlRlEnd(stance));
    return stance;
}
static void ArmStop(HfMod* mod, const char* why)
{
    if (g_armStart == 0 || g_armStop != 0) return;
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    if (InterlockedCompareExchange64(&g_armStop, now.QuadPart == 0 ? 1 : now.QuadPart, 0) == 0 && g_armLines++ < 60)
        HF_API(mod)->log(mod, "reload arms %ld: stopped (%s), %.2f s in: back to the game's pose", (long)g_armRun, why, (double)ArmSeconds(now.QuadPart, g_armStart));
}
/* seconds into the running clip, or -1 */
static float ArmTime(void)
{
    LONG64 s = g_armStart; LARGE_INTEGER now;
    if (s == 0 || g_armStop != 0) return -1.0f;
    QueryPerformanceCounter(&now);
    return ArmSeconds(now.QuadPart, s);
}
static void ArmTick(HfMod* mod)
{
    static LONG ends;
    LONG64 start = g_armStart;
    if (start != 0 && g_armRef != 0)
    {
        InterlockedIncrement(&g_armTicks);
        uintptr_t w = ArmWorlds(mod, g_armRef);
        if (w && w != (uintptr_t)g_armWorlds) { InterlockedExchange64(&g_armWorlds2, g_armWorlds); InterlockedExchange64(&g_armWorlds, (LONG64)w); }
        LARGE_INTEGER now; QueryPerformanceCounter(&now);
        float el = ArmSeconds(now.QuadPart, start);
        if (el > TL_RL_T_END + 2.0f && g_armStop == 0) ArmStop(mod, "the clip ran past its end");
        if (el > TL_RL_T_END + 4.0f && InterlockedCompareExchange64(&g_armStart, 0, start) == start && g_armLines++ < 60)
            HF_API(mod)->log(mod, "reload arms %ld: the engine's solve never showed your Helldiver (%ld solves): given up", (long)g_armRun, (long)g_armSolves);
    }
    LONG e = g_armEnds;
    if (e != ends) { ends = e; if (g_armLines++ < 60) HF_API(mod)->log(mod, "reload arms %ld: done, played in %ld solves over %ld game frames (%ld on the earlier worlds buffer, %ld busy skips)", (long)g_armRun, (long)g_armSolves, (long)g_armTicks, (long)g_armByHdr, (long)g_armBusySkip); }
}
