/* exo_squat_draw.h (0.0.53): the jump's squat drawn on your Helldiver's bones (included once, by exo_k.c, after
 * exo_frames.h). The maths: exo_squat_pose.h. The game's own crouch (0.0.28's squat) still runs: this only draws it
 * deeper (squat_dip), leaning (squat_lean), and the landing too (squat_land_dip).
 *
 * When: the game thread stamps the start (SdBegin: the jump held back for the squat, or the landing's crouch) and the
 * jump's real start (SdJumped); the render step reads the clock (ExoSquatDepth) each frame.
 * How: in the render step, before the frames' driver reads your bones, through the same engine calls (exo_frames.h:
 * set_local_pose, update_unit). update_unit recomputes ONE unit, so everything that hangs on your Helldiver (the gun and
 * what hangs on it, the pack, ...) is recomputed after it, parents first, as Dual-Wield 0.4.x does: what hangs on what
 * comes from the engine's own link and unlink calls, hooked here and only logged (Dual-Wield's link log, copied).
 * A bone the game does not write again each frame is put back as the game had it when the squat ends. */
#include "exo_squat_pose.h"

/* ---- the link log ----------------------------------------------------------------------------------------------------- */
/* [[game.dll+0x3326308]+0x8] is the engine's world API (Dual-Wield 0.3.0, read at game.dll 0x127E4EB): +0xC8 link(world,
 * child unit, child node, parent unit, parent node), +0xF8 unlink(world, child unit). Units are 32-bit references. */
typedef uintptr_t (*SdLinkFn)(uintptr_t world, uintptr_t child, uintptr_t childNode, uintptr_t parent, uintptr_t parentNode, uintptr_t a6);
typedef uintptr_t (*SdUnlinkFn)(uintptr_t world, uintptr_t child, uintptr_t c, uintptr_t d);
#define SD_RING 4096
#define SD_TREE 8192
#define SD_PROBE 16
#define SD_UNDER 48
#define SD_NONE 0xFFFFFFFFu
typedef struct { uint32_t kind, child, parent; } SdLink;   /* kind 1 link, 2 unlink */
static struct { SdLink e[SD_RING]; uint32_t ready[SD_RING]; uint32_t head, tail, lost; } g_sdRing;
static struct { uint32_t child[SD_TREE], parent[SD_TREE]; uint8_t used[SD_TREE]; } g_sdTree;
static SdLinkFn g_sdLink; static SdUnlinkFn g_sdUnlink;
static int g_sdHookTried, g_sdHooked;
static double g_sdHookNext;
static LONG g_sdTreeVersion;

static void SdPush(uint32_t kind, uint32_t child, uint32_t parent)
{
    uint32_t ticket = __atomic_fetch_add(&g_sdRing.head, 1, __ATOMIC_ACQ_REL), at = ticket % SD_RING;
    g_sdRing.e[at].kind = kind; g_sdRing.e[at].child = child; g_sdRing.e[at].parent = parent;
    __atomic_store_n(&g_sdRing.ready[at], ticket + 1, __ATOMIC_RELEASE);
}
static int SdPop(SdLink* out)
{
    uint32_t head = __atomic_load_n(&g_sdRing.head, __ATOMIC_ACQUIRE);
    if (head - g_sdRing.tail > SD_RING) { g_sdRing.lost += head - g_sdRing.tail - SD_RING; g_sdRing.tail = head - SD_RING; }
    if (g_sdRing.tail == head) return 0;
    uint32_t at = g_sdRing.tail % SD_RING;
    if (__atomic_load_n(&g_sdRing.ready[at], __ATOMIC_ACQUIRE) != g_sdRing.tail + 1) return 0;   /* still being written */
    *out = g_sdRing.e[at];
    g_sdRing.tail++;
    return 1;
}
static uintptr_t SdLinkDetour(uintptr_t world, uintptr_t child, uintptr_t childNode, uintptr_t parent, uintptr_t parentNode, uintptr_t a6)
{
    SdPush(1, (uint32_t)child, (uint32_t)parent);
    return g_sdLink(world, child, childNode, parent, parentNode, a6);
}
static uintptr_t SdUnlinkDetour(uintptr_t world, uintptr_t child, uintptr_t c, uintptr_t d)
{
    SdPush(2, (uint32_t)child, SD_NONE);
    return g_sdUnlink(world, child, c, d);
}
static int SdTreeFind(uint32_t child)
{
    uint32_t h = (child * 0x9E3779B1u) >> 19;
    for (uint32_t i = 0; i < SD_PROBE; i++)
    {
        uint32_t at = (h + i) & (SD_TREE - 1);
        if (!g_sdTree.used[at]) return -1;
        if (g_sdTree.child[at] == child) return (int)at;
    }
    return -1;
}
static void SdTreeSet(uint32_t child, uint32_t parent)
{
    uint32_t h = (child * 0x9E3779B1u) >> 19, at = h & (SD_TREE - 1);   /* a full neighbourhood: the first slot is reused */
    for (uint32_t i = 0; i < SD_PROBE; i++)
    {
        uint32_t s = (h + i) & (SD_TREE - 1);
        if (!g_sdTree.used[s] || g_sdTree.child[s] == child) { at = s; break; }
    }
    g_sdTree.child[at] = child; g_sdTree.parent[at] = parent; g_sdTree.used[at] = 1;
}
/* Every unit that hangs on root, directly or through another, parents first: how many (at most max). */
static int SdTreeUnder(uint32_t root, uint32_t* out, int max)
{
    int n = 0;
    for (int from = -1; from < n && n < max; from++)
    {
        uint32_t p = from < 0 ? root : out[from];
        for (int s = 0; s < SD_TREE && n < max; s++)
        {
            if (!g_sdTree.used[s] || g_sdTree.parent[s] != p || g_sdTree.child[s] == root) continue;
            int have = 0;
            for (int k = 0; k < n && !have; k++) have = out[k] == g_sdTree.child[s];
            if (!have) out[n++] = g_sdTree.child[s];
        }
    }
    return n;
}
static void SdHook(void)
{
    if (g_sdHookTried || !g_game || g_elapsed < g_sdHookNext || !g_set.squat_pose) return;
    uintptr_t engine, worlds, link = 0, unlink = 0;
    size_t exeSize = 0;
    uintptr_t exe = hf->module_base("helldivers2.exe", &exeSize);
    if (!exe || !Ptr(g_game + AP_ENGINE, &engine) || !Ptr(engine + 0x8, &worlds) || !Ptr(worlds + 0xC8, &link) || !Ptr(worlds + 0xF8, &unlink))
    { g_sdHookNext = g_elapsed + 2.0; return; }
    g_sdHookTried = 1;
    if (link <= exe || link - exe >= exeSize || unlink <= exe || unlink - exe >= exeSize)
    { Log("squat pose: the engine's link calls are not in helldivers2.exe (%p %p): the squat is drawn without what hangs on you", (void*)link, (void*)unlink); return; }
    if (hf->hook_ex(g_mod, link, (void*)SdLinkDetour, (void**)&g_sdLink, 0) != 0) { Log("squat pose: the link hook was refused: the squat is drawn without what hangs on you"); return; }
    if (hf->hook_ex(g_mod, unlink, (void*)SdUnlinkDetour, (void**)&g_sdUnlink, 0) != 0) Log("squat pose: the unlink hook was refused (links only)");
    g_sdHooked = 1;
    Log("squat pose: the engine's link calls are hooked (helldivers2.exe+0x%llX, +0x%llX; logging only: what hangs on you)",
        (unsigned long long)(link - exe), (unsigned long long)(unlink - exe));
}

/* ---- the bodies --------------------------------------------------------------------------------------------------------
 * 0.0.55 (the user, after 0.0.54's co-op frames: "so please continue fix"): the squat is drawn on each machine for
 * itself, so a buddy saw only the game's crouch on you. Now your EXO-K tells the others (HellForge's mod channel, send /
 * HF_ON_MESSAGE: the same mod on the other machines of the lobby) when your squat begins, when the jump goes and when you
 * land, with your squat settings; theirs draws it on your Helldiver, and yours on theirs. Slot 0 is you, 1..3 others. */
#define SD_BODIES 4
#define SD_MAGIC 0x51535845u              /* "EXSQ" */
#define SD_VERSION 1
typedef struct { uint32_t magic; uint8_t version, kind, pad[2]; float windup, land, dip, lean, landDip; } SdMsg;   /* kind 1 wind-up, 2 landing, 3 the jump went */
typedef struct
{
    /* the game thread writes these */
    volatile uint32_t avatar;             /* another player's Helldiver here (slots 1..; yours comes from g_frWho) */
    volatile LONG kind;                   /* 1 the jump's wind-up, 2 the landing, 0 none */
    volatile double at, end;              /* its start, s (SdNow); the wind-up: s after it the jump went (< 0 not yet) */
    volatile float windup, land, dip, lean, landDip;   /* the wearer's squat settings */
    uint32_t under[2][SD_UNDER];          /* what hangs on that Helldiver, two buffers: the game thread fills one, then flips */
    volatile LONG underN[2], underAt;
    uint32_t underRoot; LONG underVersion; double underNext;
    /* the render step's own */
    uint32_t ref;                         /* the body unit the nodes were looked up for */
    int32_t node[SP_N];
    float orig[SP_N][16], last[SP_N][16];
    uint8_t wrote[SP_N];
    int checked;                          /* the chain was checked on this unit */
    uint32_t odd;                         /* 1.0.5: another player's unit whose bones are not chained as read: not drawn on */
    uint8_t now;                          /* 0.0.65: drawn this render step: its bones given back after the frames read them */
    struct { unsigned frames, missed, restored, flips, kept; float d, lean, h, err, footErr, len[2][2]; int units, kind; } stat;
} SdBody;
static SdBody g_sd[SD_BODIES];
static int g_sdLines, g_sdOff, g_sdSubscribed, g_sdPeers, g_sdNetLines;
static long g_sdLost, g_sdSent, g_sdGot;

static double SdNow(void)
{
    LARGE_INTEGER now, freq;
    QueryPerformanceCounter(&now); QueryPerformanceFrequency(&freq);
    return (double)now.QuadPart / (double)freq.QuadPart;
}
static void SdBeginOn(SdBody* b, int kind, float windup, float land, float dip, float lean, float landDip)
{
    InterlockedExchange(&b->kind, 0);
    b->windup = windup; b->land = land; b->dip = dip; b->lean = lean; b->landDip = landDip;
    b->end = -1.0; b->at = SdNow();
    InterlockedExchange(&b->kind, kind);
    b->underNext = 0;   /* what hangs on that Helldiver, fresh for it */
}
static int SdCanSend(void) { return hf->size >= offsetof(HfApi, send) + sizeof(void*) && hf->send != NULL; }
/* your squat, told to the other machines (only with other players there: none in solo) */
static void SdSend(int kind)
{
    if (g_sdPeers <= 0 || !SdCanSend()) return;
    SdMsg m;
    memset(&m, 0, sizeof m);
    m.magic = SD_MAGIC; m.version = SD_VERSION; m.kind = (uint8_t)kind;
    m.windup = g_set.squat_windup; m.land = g_set.squat_land; m.dip = g_set.squat_dip; m.lean = g_set.squat_lean; m.landDip = g_set.squat_land_dip;
    int refused = hf->send(g_mod, HF_TO_ALL, &m, sizeof m) != 0;
    if (!refused) g_sdSent++;
    if (g_sdNetLines++ < 160)   /* 1.0.5: every one, up to a cap: the next co-op log is the proof */
        Log("squat pose: %s told to the other players%s", kind == 1 ? "your jump's squat" : kind == 2 ? "your landing" : "your jump going", refused ? ": REFUSED (HellForge's log says why)" : "");
}
/* the game thread: your squat begins (kind 1 the jump's wind-up, 2 the landing) */
static void SdBegin(int kind)
{
    if (!g_set.squat_pose || !(g_set.squat_dip > 0.0f)) return;
    SdBeginOn(&g_sd[0], kind, g_set.squat_windup, g_set.squat_land, g_set.squat_dip, g_set.squat_lean, g_set.squat_land_dip);
    SdSend(kind);
}
/* the game thread: your held-back jump started */
static void SdJumped(void)
{
    if (g_sd[0].kind == 1 && g_sd[0].end < 0.0) { g_sd[0].end = SdNow() - g_sd[0].at; SdSend(3); }
}
static float SdSane(float v, float lo, float hi) { return isfinite(v) ? ExoClamp(v, lo, hi) : lo; }
static int NetHear(const HfMessageEvent* e);   /* 1.0.6: exo_net.h: a burning pack, a landing */
/* another machine's EXO-K: its player's squat (game thread) */
static void SdOnMessage(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)mod; (void)user;
    const HfMessageEvent* m = (const HfMessageEvent*)event;
    SdMsg q;
    if (event->kind != HF_ON_MESSAGE || NetHear(m) || m->bytes < sizeof q) return;
    memcpy(&q, m->data, sizeof q);
    if (q.magic != SD_MAGIC) return;
    if (q.version != SD_VERSION) { if (g_sdNetLines++ < 40) Log("squat pose: a message from another EXO-K of another version (%u): ignored", q.version); return; }
    g_sdGot++;
    if (!g_set.squat_pose) return;
    uint32_t av = AvatarOfPeer(m->from);
    if (!av) { if (g_sdNetLines++ < 40) Log("squat pose: another player's squat (peer %016llx), but that player's Helldiver is not found here", (unsigned long long)m->from); return; }
    SdBody* b = NULL;
    for (int i = 1; i < SD_BODIES && !b; i++) if (g_sd[i].avatar == av) b = &g_sd[i];
    for (int i = 1; i < SD_BODIES && !b; i++) if (g_sd[i].avatar == 0) b = &g_sd[i];
    for (int i = 1; i < SD_BODIES && !b; i++) if (g_sd[i].kind == 0) b = &g_sd[i];
    if (!b) b = &g_sd[1];
    b->avatar = av;
    if (q.kind == 3) { if (b->kind == 1 && b->end < 0.0) b->end = SdNow() - b->at; }
    else if (q.kind == 1 || q.kind == 2)
        SdBeginOn(b, q.kind, SdSane(q.windup, 0.0f, 1.5f), SdSane(q.land, 0.0f, 3.0f), SdSane(q.dip, 0.0f, 0.7f), SdSane(q.lean, 0.0f, 60.0f), SdSane(q.landDip, 0.0f, 0.7f));
    if (g_sdNetLines++ < 160)
        Log("squat pose: another player's %s (Helldiver entity %u): drawn on that player here", q.kind == 1 ? "jump squat" : q.kind == 2 ? "landing" : "jump going", av);
}
/* At load (exo_k.c's hellforge_mod_init): the mod channel. */
static void SdInit(void)
{
    if (hf->size >= offsetof(HfApi, subscribe) + sizeof(void*) && hf->subscribe != NULL && SdCanSend())
        g_sdSubscribed = hf->subscribe(g_mod, HF_ON_MESSAGE, SdOnMessage, NULL, 0) != 0;   /* 1 listening */
    Log("squat pose: %s", g_sdSubscribed ? "the other players' EXO-K squats come in through HellForge's mod channel"
                                                     : "this HellForge has no mod channel: the squat is drawn on your own Helldiver only");
}
/* what hangs on one body's Helldiver, for the render step */
static void SdUnderFor(SdBody* b, uint32_t avatar, const char* whose)
{
    uint32_t root = avatar && g_frDesc ? FrRefOf(avatar) : 0;
    if (root == b->underRoot && (g_sdTreeVersion == b->underVersion || g_elapsed < b->underNext)) return;
    LONG next = b->underAt ^ 1;
    LONG n = root ? SdTreeUnder(root, b->under[next], SD_UNDER) : 0;
    InterlockedExchange(&b->underN[next], n);
    InterlockedExchange(&b->underAt, next);
    if (root != b->underRoot && root && g_sdLines++ < 60) Log("squat pose: %s Helldiver's unit %08X: %ld unit(s) hang on it%s", whose, root, (long)n, g_sdHooked ? "" : " (no link log)");
    b->underRoot = root; b->underVersion = g_sdTreeVersion; b->underNext = g_elapsed + 0.2;
}
/* Each game-thread frame (exo_k.c's Tick, also out of a mission): the link log, what hangs on each Helldiver drawn;
 * peers: how many other players there are (0: your squat is told to nobody). */
static void SdTick(uint32_t avatar, int peers)
{
    SdLink l;
    g_sdPeers = peers;
    SdHook();
    while (SdPop(&l))
    {
        if (l.kind == 1) SdTreeSet(l.child, l.parent);
        else { int at = SdTreeFind(l.child); if (at >= 0) g_sdTree.parent[at] = SD_NONE; }
        g_sdTreeVersion++;
    }
    if (g_sdRing.lost != (uint32_t)g_sdLost) { g_sdLost = (long)g_sdRing.lost; if (g_sdLines++ < 60) Log("squat pose: %ld link call(s) lost (more than %d between two updates)", g_sdLost, SD_RING); }
    SdUnderFor(&g_sd[0], avatar, "your");
    for (int i = 1; i < SD_BODIES; i++) if (g_sd[i].avatar && g_sd[i].kind) SdUnderFor(&g_sd[i], g_sd[i].avatar, "another player's");
}

/* ---- the render step ---------------------------------------------------------------------------------------------------- */
static int SdSame(const float* a, const float* b) { for (int k = 0; k < 15; k++) if (fabsf(a[k] - b[k]) > 1e-5f) return 0; return 1; }
static int SdStop(const char* why)
{
    if (!g_sdOff) FrLog("squat pose OFF for this session: %s. The jump's squat is the game's crouch only", why);
    g_sdOff = 1;
    return 0;
}
/* a body unit's scene graph */
static int SdGraph(uint32_t ref, uintptr_t* unit, uintptr_t* locals, uintptr_t* worlds)
{
    uintptr_t table, graph, sg;
    if ((*unit = g_frUnit(ref)) == 0 || U32(*unit + 8u, ~ref) != ref) return 0;
    if (!FrPtr(*unit, &table) || !FrPtr(table + 0xE8u, &graph)) return 0;
    return (sg = ((ApGraphFn)graph)(*unit)) != 0 && FrPtr(sg + 0x20u, locals) && FrPtr(sg + 0x28u, worlds);
}
/* everything that hangs on the body, recomputed after it (parents first) */
static int SdUpdateUnder(SdBody* b, uintptr_t world)
{
    LONG at = b->underAt, n = b->underN[at];
    uint32_t list[SD_UNDER];
    if (n < 0 || n > SD_UNDER) return 0;
    memcpy(list, b->under[at], (size_t)n * sizeof list[0]);
    int done = 0;
    for (LONG i = 0; i < n; i++)
    {
        uintptr_t u = g_frUnit(list[i]);
        if (u && U32(u + 8u, ~list[i]) == list[i]) { g_frUpdate(world, u); done++; }
    }
    return done;
}
/* the squat is over (or this body is gone): a bone the game did not write again since ours is given back as it was */
static void SdPutBack(SdBody* b, uint32_t ref)
{
    int any = 0, restored = 0;
    for (int n = 0; n < SP_N; n++) any |= b->wrote[n];
    if (!any) return;
    uintptr_t unit, locals, worlds, world;
    if (ref == b->ref && SdGraph(ref, &unit, &locals, &worlds) && (world = g_frWorld()) != 0)
    {
        for (int n = 0; n < SP_N; n++)
        {
            float cur[16];
            if (!b->wrote[n] || !Rd(locals + (uintptr_t)b->node[n] * 64u, cur, sizeof cur) || !SdSame(cur, b->last[n])) continue;
            g_frSetPose(ref, b->node[n], b->orig[n]); restored++;
        }
        if (restored) { g_frUpdate(world, unit); SdUpdateUnder(b, world); }
    }
    memset(b->wrote, 0, sizeof b->wrote);
    b->stat.restored += (unsigned)restored;
}
static void SdReport(SdBody* b, int local)
{
    if (!b->stat.frames && !b->stat.missed) return;
    if (g_sdLines++ < 60)
        FrLog("squat pose (%s%s): %u frame(s) drawn, %u missed; hips down up to %.0f cm (thighs %.0f cm over the ankles before), back leaned up to %.0f deg; "
              "legs %.0f+%.0f / %.0f+%.0f cm; ankles off the game's up to %.1f cm, drawn off ours up to %.1f cm; %d unit(s) hanging on the Helldiver recomputed; "
              "bones the game left as ours (given back) %u; forward taken from the knees %u time(s)",
            local ? "" : "another player's ", b->stat.kind == 1 ? "jump" : "landing", b->stat.frames, b->stat.missed, 100.0 * b->stat.d, 100.0 * b->stat.h, (double)b->stat.lean * 57.29578,
            100.0 * b->stat.len[0][0], 100.0 * b->stat.len[0][1], 100.0 * b->stat.len[1][0], 100.0 * b->stat.len[1][1], 100.0 * b->stat.footErr,
            100.0 * b->stat.err, b->stat.units, b->stat.restored, b->stat.flips);
    memset(&b->stat, 0, sizeof b->stat);
}
/* The nine bones on this body unit, once: 1 found. */
static int SdNodes(SdBody* b, uint32_t ref)
{
    if (ref == b->ref) return 1;
    for (int n = 0; n < SP_N; n++)
    {
        if (!g_frHasNode(ref, kSpName[n])) { if (g_sdLines++ < 60) FrLog("squat pose: the Helldiver (unit %08X) has no bone %s: not drawn on it", ref, kSpLabel[n]); return 0; }
        uint32_t i = g_frNodeIndex(ref, kSpName[n]);
        if (i == 0 || i > 1024) { if (g_sdLines++ < 60) FrLog("squat pose: bone %s is node %u: not drawn", kSpLabel[n], i); return 0; }
        b->node[n] = (int32_t)i;
    }
    memset(b->wrote, 0, sizeof b->wrote);
    b->ref = ref; b->checked = 0;
    return 1;
}
/* The chain read (boss -> hips -> thigh -> knee -> foot, boss -> spine1) against the game's world poses this frame:
 * the worst miss, m (9 when a pose does not read). */
static float SdChain(const float L[SP_N][16], const float W[SP_N][16])
{
    ApXf l, w, li, parent, G[SP_N];
    float worst = 0.0f;
    ApFromLocal(L[SP_BOSS], &l); ApFromWorld(W[SP_BOSS], &w);
    if (!ApInv(&l, &li)) return 9.0f;
    ApMul(&li, &w, &parent);
    for (int n = 0; n < SP_N; n++)
    {
        ApXf ln;
        ApFromLocal(L[n], &ln);
        ApMul(&ln, kSpParent[n] < 0 ? &parent : &G[kSpParent[n]], &G[n]);
        float e = ApDist(G[n].t, W[n] + 12);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { float r = fabsf(G[n].r[i][j] - W[n][4 * i + j]); if (r > e) e = r; }
        if (!(e <= 9.0f)) e = 9.0f;
        if (e > worst) worst = e;
    }
    return worst;
}
#include "exo_squat_pieces.h"   /* 0.0.61: the armour pieces you see (SpcStep / SpcDraw / SpcPutBack) */
/* One body this render step. */
static void SdPoseBody(SdBody* b, uint32_t avatar, int local)
{
    LONG kind = b->kind;
    float depth = 0.0f;
    if (kind)
    {
        float t = (float)(SdNow() - b->at), dip = b->dip;
        depth = ExoSquatDepth((int)kind, t, (float)b->end, b->windup, b->land, dip > 0.0f ? b->landDip / dip : 0.0f);
        if (depth <= 0.0f && t > 0.05f) { InterlockedCompareExchange(&b->kind, 0, kind); kind = 0; }
    }
    uint32_t ref = avatar ? FrRefOf(avatar) : 0;
    if (!kind || depth <= 0.0f || !g_set.squat_pose || !ref)
    {
        SdPutBack(b, ref);
        if (local) SpcPutBack(ref);
        if (!kind) SdReport(b, local);
        return;
    }
    if (!local && ref == b->odd) { InterlockedCompareExchange(&b->kind, 0, kind); return; }   /* 1.0.5 */
    if (!SdNodes(b, ref)) { b->stat.missed++; return; }
    uintptr_t unit, locals, worlds, world = g_frWorld();
    float cur[SP_N][16], W[SP_N][16], game[SP_N][16], out[SP_N][16], root[16];
    if (!world || !SdGraph(ref, &unit, &locals, &worlds) || !Rd(worlds, root, sizeof root)) { b->stat.missed++; return; }
    for (int n = 0; n < SP_N; n++)
        if (!Rd(locals + (uintptr_t)b->node[n] * 64u, cur[n], 64) || !Rd(worlds + (uintptr_t)b->node[n] * 64u, W[n], 64)) { b->stat.missed++; return; }
    if (!b->checked)   /* the first squat on this body: nothing of ours in it yet */
    {
        int ours = 0;
        for (int n = 0; n < SP_N; n++) ours |= b->wrote[n];
        if (!ours)
        {
            float miss = SdChain(cur, W);
            if (miss > 0.02f && !local)   /* 1.0.5: theirs only: yours stays on */
            {
                b->odd = ref;
                InterlockedCompareExchange(&b->kind, 0, kind);
                if (g_sdLines++ < 60) FrLog("squat pose: another player's Helldiver (unit %08X): its bones are not chained as read (%.1f cm / %.3f off): the squat is not drawn on it", ref, 100.0 * miss, (double)miss);
                return;
            }
            if (miss > 0.02f)
            {
                char why[160];
                snprintf(why, sizeof why, "the bones boss / hips / spine1 / legs are not chained as read (the game's own world poses are %.1f cm / %.3f off)", 100.0 * miss, (double)miss);
                SdStop(why);
                return;
            }
            b->checked = 1;
            FrLog("squat pose: the bones of unit %08X (%s) are chained as read (worst %.2f mm): drawing the squat", ref, local ? "yours" : "another player's", 1000.0 * miss);
        }
    }
    for (int n = 0; n < SP_N; n++)
    {
        if (b->wrote[n] && SdSame(cur[n], b->last[n])) { memcpy(game[n], b->orig[n], 64); b->stat.kept++; }   /* not written again by the game */
        else { memcpy(game[n], cur[n], 64); memcpy(b->orig[n], cur[n], 64); }
    }
    ApXf bl, bw, bli, parent;
    ApFromLocal(cur[SP_BOSS], &bl); ApFromWorld(W[SP_BOSS], &bw);
    if (!ApInv(&bl, &bli)) { b->stat.missed++; return; }
    ApMul(&bli, &bw, &parent);   /* boss's parent, as drawn */
    SpOut o;
    float fwd[3] = {root[4], root[5], root[6]};
    if (!SpSolve((const float (*)[16])game, &parent, fwd, b->dip, b->lean * 0.017453293f, depth, out, &o)) { b->stat.missed++; return; }
    for (int n = 0; n < SP_N; n++)
    {
        if (!(SP_WRITE & (1u << n))) continue;
        g_frSetPose(ref, b->node[n], out[n]);
        memcpy(b->last[n], out[n], 64); b->wrote[n] = 1;
    }
    b->now = 1;
    g_frUpdate(world, unit);
    int units = SdUpdateUnder(b, world);
    if (local) SpcDraw(ref, world, worlds, b->node, (const float (*)[16])out);   /* 0.0.61: squat_pieces 2 */
    float after[2][16];   /* the ankles as drawn */
    static const int ft[2] = {SP_LFOOT, SP_RFOOT};
    for (int s = 0; s < 2; s++)
        if (Rd(worlds + (uintptr_t)b->node[ft[s]] * 64u, after[s], 64))
        {
            float e = ApDist(after[s] + 12, W[ft[s]] + 12);   /* vs the game's ankle (the leg solve keeps it) */
            if (o.footErr < 0.5f && e > b->stat.err) b->stat.err = e;
        }
    if (!b->stat.frames) b->stat.kind = (int)kind;
    b->stat.frames++; b->stat.units = units;
    if (o.d > b->stat.d) { b->stat.d = o.d; b->stat.h = o.h; }
    if (o.lean > b->stat.lean) b->stat.lean = o.lean;
    if (o.footErr > b->stat.footErr) b->stat.footErr = o.footErr;
    if (o.flip) b->stat.flips++;
    memcpy(b->stat.len, o.len, sizeof o.len);
}
/* Each render step, before the frames' driver (exo_frames.h's FrStepDetour): yours, then the other players'. */
static void SdPose(void)
{
    if (g_sdOff) return;
    uint64_t who = (uint64_t)InterlockedCompareExchange64(&g_frWho, 0, 0);
    for (int i = 0; i < SD_BODIES && !g_sdOff; i++)
    {
        uint32_t avatar = i == 0 ? (uint32_t)(who >> 32) : g_sd[i].avatar;
        if (i > 0 && avatar && avatar == (uint32_t)(who >> 32)) continue;   /* never two writers on one body */
        SdPoseBody(&g_sd[i], avatar, i == 0);
    }
}
/* 0.0.61: the render step's hook (exo_frames.h's g_frBefore): the piece diagnostic on an unposed frame, then the squat */
static void SdBeforeFrames(void) { SpcStep(); SdPose(); }
/* 0.0.65 (the limbs that came off the body with 0.0.53..0.0.58's squat): once the frames have read the drawn bones, the
 * body's own local poses are given back as the game had them this frame, so nothing of ours is left in the body for the
 * next frame to build on. The world poses stay drawn for this frame (no update_unit): the frames, what hangs on the body
 * and the armour pieces (SpcDraw) were placed from them. */
static void SdAfterFrames(void)
{
    for (int i = 0; i < SD_BODIES; i++)
    {
        SdBody* b = &g_sd[i];
        if (!b->now) continue;
        b->now = 0;
        for (int n = 0; n < SP_N; n++)
            if ((SP_WRITE & (1u << n)) && b->wrote[n]) g_frSetPose(b->ref, b->node[n], b->orig[n]);
    }
}
