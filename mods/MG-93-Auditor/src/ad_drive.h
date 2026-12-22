/* MG-93 Auditor: the working drum in game (user 12-15 "i wanna see the drum emptying out as the gun fires", "Try the code route").
 * Our gun unit (cookie/auditor/gun, port\smart-lmg-model\game\build_auditor.py) carries 18 nodes of its own (ad_nodes.h): the rotor
 * (flutes), the helix (follower) and 16 groups of rounds hanging on the helix. Once an update, while the Auditor is in your hands, the
 * game's own magazine count (MagazineRounds, as Dual-Wield and the Throughline read it) turns them (ad_drum.h).
 * The route is the Impaler's / Throughline's / Backtalk's (proven on build 25480438, same addresses and byte checks): set_local_pose on
 * our own appended nodes from the game thread, then one update_unit. A unit that does not carry all 18 nodes where the table says is
 * never touched (the stock MG-206, another mod's gun). Only your own gun is driven; a co-op Helldiver's drum stays as it was built. */
#pragma once
#include "ad_drum.h"
#include "ad_nodes.h"
#include "ad_ledger.h"

#define AD_X_SET_POSE 0x1FCAD0u
#define AD_X_SET_POSE_PIN "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 49 8B D8 48 63 FA E8 D6 0D EA FF 48 8B C8 48 8B F0"
#define AD_X_UPDATE 0x1B2DC0u
#define AD_X_UPDATE_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57 48 8D AC 24 30 F8 FF FF"
#define AD_X_WORLD 0x317DE0u
#define AD_X_WORLD_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 48 8B 05 12 84 6F 01 33 C9 0F 57 C0 8B D1 8B D9 44"
#define AD_G_ENGINE 0x3326308u              /* game.dll: the engine's API; its +0x18 the units' functions */
#define AD_UNIT_HAS_NODE 0x6D0u
#define AD_UNIT_NODE 0x6D8u
#define AD_DRUM_RESEND 120                  /* standing still: the same poses again every so many updates */

typedef void (*AdPoseFn)(uint32_t unit, int32_t node, const float* pose);
typedef void (*AdUpdateFn)(uintptr_t world, uintptr_t unit);
typedef uintptr_t (*AdWorldFn)(void);
typedef uint8_t (*AdHasNodeFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*AdNodeFn)(uint32_t unit, uint32_t name);
static struct { int state; AdPoseFn pose; AdUpdateFn update; AdWorldFn world; AdHasNodeFn has; AdNodeFn node; } g_ad;

static struct { uint32_t ref; uintptr_t unit; float p[2 + AD_DRUM_GROUPS][16]; float mk[AD_MARKS]; int ready, dropped; } g_adOut;   /* 0.2.4: worked out in the update, sent in the scene hook */
/* 0.3.0: the reload as layer 10 plays it (the scene hook writes, ad_reload.h), the lock as LockTick last saw it */
static struct { int on, kind, spent, hasGround; float t, clip, ground; } g_mag;   /* 0.4.0: + clip seconds, the reload's kind, the ground under you */
static int UnitWorld(HfMod* mod, uint32_t unit, float w[16]);
/* 0.4.0: the spent drum, held in the world (ad_ledger.h AdSpentWorld) */
static struct { int on; uint32_t ref; LARGE_INTEGER at; AdXf gun0; float ground; HfMod* mod; } g_spent;
static struct { AdXf gun0; float ground; LARGE_INTEGER at; } g_ddMove;   /* 0.4.9: where the drum left the gun, for its own unit (auditor.c DrumUnitTick) */
static LARGE_INTEGER g_shotAt; static volatile LONG g_shotN;   /* 0.4.9: the last round out and a count, for the fire motion probe (ad_reload.h) */
static int g_handleOut;      /* 0.4.1: the handle is not folded yet */
static float g_handleFold = 1.0f;   /* 0.4.2: how far it is folded (0 out .. 1 folded), for the grip hold (ad_ikgrip.h) */
static int AdGunWorld(AdXf* x)
{
    float w[16];
    if (!g_spent.mod || !UnitWorld(g_spent.mod, g_adOut.ref, w)) return 0;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) x->R[i][j] = w[4 * i + j];
    for (int j = 0; j < 3; j++) x->t[j] = w[12 + j];
    return 1;
}
static int AdRd(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }
/* Looked at once a session. 1: the drum can turn. */
static int AdDrumReady(HfMod* mod, int buildOk)
{
    const HfApi* hf = HF_API(mod); const char* why = NULL;
    if (g_ad.state) return g_ad.state > 0;
    g_ad.state = -1;
    int pins = hf->code_matches != NULL && hf->module_base != NULL;
    uintptr_t exe = buildOk && pins ? hf->module_base("helldivers2.exe", NULL) : 0, game = buildOk && pins ? hf->module_base("game.dll", NULL) : 0;
    uint64_t engine = 0, units = 0, has = 0, node = 0;
    size_t size = exe ? ((IMAGE_NT_HEADERS64*)(exe + (uintptr_t)((IMAGE_DOS_HEADER*)exe)->e_lfanew))->OptionalHeader.SizeOfImage : 0;
    if (!AD_DRUM) why = "switched off (AD_DRUM 0)";
    else if (!exe || !game) why = "another game build, or a loader that cannot check code";
    else if (!hf->code_matches(exe + AD_X_SET_POSE, AD_X_SET_POSE_PIN) || !hf->code_matches(exe + AD_X_UPDATE, AD_X_UPDATE_PIN) ||
             !hf->code_matches(exe + AD_X_WORLD, AD_X_WORLD_PIN)) why = "an engine function's bytes differ";
    else if (!AdRd(mod, game + AD_G_ENGINE, &engine, 8) || !AdRd(mod, (uintptr_t)engine + 0x18u, &units, 8) || !AdRd(mod, (uintptr_t)units + AD_UNIT_HAS_NODE, &has, 8) ||
             !AdRd(mod, (uintptr_t)units + AD_UNIT_NODE, &node, 8) || has - exe >= size || node - exe >= size) why = "the engine's unit functions do not read";
    else
    {
        g_ad.has = (AdHasNodeFn)(uintptr_t)has; g_ad.node = (AdNodeFn)(uintptr_t)node;
        g_ad.pose = (AdPoseFn)(exe + AD_X_SET_POSE); g_ad.update = (AdUpdateFn)(exe + AD_X_UPDATE); g_ad.world = (AdWorldFn)(exe + AD_X_WORLD);
        g_ad.state = 1;
    }
    hf->log(mod, "drum: %s%s", why == NULL ? "ready (it turns with the magazine)" : "OFF this session, it stays full: ", why == NULL ? "" : why);
    return g_ad.state > 0;
}
/* 1: this unit carries all our drum nodes, each where the table says */
static int AdFits(HfMod* mod, uint32_t ref)
{
    for (int k = 0; k < AD_NODE_COUNT; k++)
        if (!g_ad.has(ref, kAdNodeId[k]) || g_ad.node(ref, kAdNodeId[k]) != (uint32_t)(AD_NODE0 + k))
        {
            HF_API(mod)->log(mod, "drum: unit %08x has no drum node %d where ours sits: not our model, left alone", ref, k);
            return 0;
        }
    for (int k = 0; k < AD_X_COUNT; k++)          /* 0.3.0: au_drum + the Ledger's marks */
        if (!g_ad.has(ref, kAdXId[k]) || g_ad.node(ref, kAdXId[k]) != (uint32_t)(AD_NODE_DRUM + k))
        {
            HF_API(mod)->log(mod, "drum: unit %08x has no drum / screen node %d where ours sits (an older build of our model?): left alone", ref, k);
            return 0;
        }
    HF_API(mod)->log(mod, "drum: unit %08x carries all %d drum nodes, au_drum and the %d screen marks", ref, AD_NODE_COUNT, AD_MARKS);
    return 1;
}
/* once an update, game thread: gun = the Auditor in your hands (0: none), ref / unit = its unit handle and object */
static void AdDrumTick(HfMod* mod, uint32_t gun, uint32_t ref, uintptr_t unit, float dt)
{
    static uint32_t lastGun, lastRef, badRef; static AdDrum drum; static int lines; static int32_t lastIn = -99;
    if (g_ad.state <= 0 || gun == 0 || ref == 0 || unit == 0 || ref == badRef) return;
    if (gun != lastGun || ref != lastRef)
    {
        if (!AdFits(mod, ref)) { badRef = ref; return; }
        lastGun = gun; lastRef = ref; memset(&drum, 0, sizeof drum); lastIn = -99;
    }
    HfFn_MagazineRounds rounds = hf_fn_MagazineRounds(mod); void* weapons = (void*)hf_global_WeaponManager(mod);
    int32_t in = rounds != NULL && weapons != NULL ? rounds(weapons, gun) : -1;
    if (in != lastIn && lines < 40 && (lastIn == -99 || in > lastIn || in == 0 || in % 50 == 0))
    {
        lines++; HF_API(mod)->log(mod, "drum: %d round(s) in the magazine%s", (int)in, lastIn != -99 && in > lastIn ? " (reloaded: full at once)" : "");
    }
    /* 0.3.0: the chevron white hot for a moment when a round leaves on the lock */
    static float hot; hot = in >= 0 && lastIn >= 0 && in < lastIn && g_ledLock.locked ? 0.18f : hot > dt ? hot - dt : 0.0f;
    if (in >= 0 && lastIn >= 0 && in < lastIn) { QueryPerformanceCounter(&g_shotAt); InterlockedAdd(&g_shotN, lastIn - in); }   /* 0.4.9 */
    lastIn = in;
    AdLedgerIn li = {in, g_ledLock.locked, g_ledLock.build, g_ledLock.range, g_mag.on, hot};
    AdLedger(&li, g_adOut.mk, AD_MARKS);
    { static int said; if (said < 2 && in >= 0) { said++; HF_API(mod)->log(mod, "screen: the Ledger is live (%d rounds, %s)", (int)in, g_ledLock.locked ? "locked" : "no lock"); } }
    float s = AdDrumStep(&drum, in, dt);
    AdDrumHelix(s, kAdRest[0], g_adOut.p[0], 0); AdDrumHelix(s, kAdRest[1], g_adOut.p[1], 1);
    for (int k = 0; k < AD_DRUM_GROUPS; k++) AdDrumGroup(k, s, kAdRest[2 + k], g_adOut.p[2 + k]);
    g_adOut.ref = ref; g_adOut.unit = unit; g_adOut.ready = 1; g_spent.mod = mod;
}
/* the poses the last update worked out (drum 18, au_drum, 55 screen marks, 0.4.1 the handle); 'after': the scene update has run, so the unit is updated once more */
static void AdDrumSend(int after)
{
    AdDrop d; float q[16];
    AdDropAt(g_mag.on, g_mag.clip, &d);                                  /* 0.4.0: the drum swaps in clip time (ad_ledger.h) */
    {   /* 0.4.0: the spent drum. It leaves at AD_DROP_OUT, then lies where it fell (in the world) while the gun is in your hands */
        static int lines; LARGE_INTEGER now; static LARGE_INTEGER hz; AdXf g, inv, rest, wd, loc; float q[16];
        QueryPerformanceCounter(&now); if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
        if (g_mag.on && !g_mag.spent && g_mag.clip >= AD_DROP_OUT && AdGunWorld(&g))
        {
            g_mag.spent = 1; g_spent.on = 1; g_spent.ref = g_adOut.ref; g_spent.at = now; g_spent.gun0 = g;
            g_spent.ground = g_mag.hasGround ? g_mag.ground : g.t[2] - 0.25f;
            if (AD_DRUM_UNIT || (AD_DRUM_REAL && g_carrier != 0))      /* 0.4.7: a real dropped drum from the drum's middle (auditor.c DrumDropTick); 0.4.9: its own unit (DrumUnitTick) */
            {
                g_ddMove.gun0 = g; g_ddMove.ground = g_spent.ground; g_ddMove.at = now;
                for (int j = 0; j < 3; j++) { g_drumDrop.pos[j] = g.t[j]; g_drumDrop.dir[j] = g.R[1][j]; for (int k = 0; k < 3; k++) g_drumDrop.pos[j] += kAdDrumPivot[k] * g.R[k][j]; }
                g_drumDrop.tries = 0; InterlockedExchange(&g_drumDrop.state, 1);
            }
            if (lines++ < 20 && g_spent.mod) HF_API(g_spent.mod)->log(g_spent.mod, "drum: the spent drum leaves the gun (gun at %.2f %.2f %.2f, ground %.2f%s)", (double)g.t[0], (double)g.t[1], (double)g.t[2], (double)g_spent.ground, g_mag.hasGround ? "" : ", a guess");
        }
        if (AD_DRUM_LAG_PROBE && g_spent.on && AdGunWorld(&g))   /* 0.4.6: does the gun move AFTER our after-scene write? (play 12-18: the drum jitters, follows you) */
        {
            static float usedAt[3], usedPrev[3]; static int have, n, said; static double lagSum, lagMax, stepSum; static LARGE_INTEGER told;
            if (!after && have)
            {   /* the gun now (this frame, before the scene update) against where it was when we last placed the drum (last frame, after it) */
                float dx = g.t[0] - usedAt[0], dy = g.t[1] - usedAt[1], dz = g.t[2] - usedAt[2], lag = sqrtf(dx * dx + dy * dy + dz * dz);
                float sx = usedAt[0] - usedPrev[0], sy = usedAt[1] - usedPrev[1], sz = usedAt[2] - usedPrev[2];
                n++; lagSum += lag; if (lag > lagMax) lagMax = lag; stepSum += sqrtf(sx * sx + sy * sy + sz * sz);
                if (now.QuadPart - told.QuadPart > hz.QuadPart && n >= 10 && said < 30 && g_spent.mod)
                {
                    said++; told = now;
                    HF_API(g_spent.mod)->log(g_spent.mod, "drum lag probe: over %d frames the gun moved %.1f cm on average (top %.1f) after we placed the drum, against %.1f cm a frame between placings (0 = no late move: the drum's lag is elsewhere)",
                        n, 100.0 * lagSum / n, 100.0 * lagMax, 100.0 * stepSum / n);
                    n = 0; lagSum = lagMax = stepSum = 0;
                }
            }
            if (after) { memcpy(usedPrev, usedAt, sizeof usedAt); memcpy(usedAt, g.t, sizeof usedAt); have = 1; }
        }
        int shown = 0;
        if (g_spent.on && (!g_heldGun || g_spent.ref != g_adOut.ref)) { g_spent.on = 0; if (lines++ < 20 && g_spent.mod) HF_API(g_spent.mod)->log(g_spent.mod, "drum: the spent drum is gone (the Auditor left your hands)"); }
        if ((AD_DRUM_UNIT || AD_DRUM_REAL) && g_spent.on)          /* 0.4.7: the real drum took over (2): the held one ends; asked (1): hidden until fired or AD_DRUM_REAL_WAIT */
        {
            LONG ds = g_drumDrop.state; float u = (float)((double)(now.QuadPart - g_spent.at.QuadPart) / (double)hz.QuadPart);
            if (ds == 2) { g_spent.on = 0; if (lines++ < 20 && g_spent.mod) HF_API(g_spent.mod)->log(g_spent.mod, "drum: the real dropped drum took over (the held one ends)"); }
            else if (ds == 1 && u > AD_DRUM_REAL_WAIT && InterlockedCompareExchange(&g_drumDrop.state, 3, 1) == 1 && lines++ < 20 && g_spent.mod)
                HF_API(g_spent.mod)->log(g_spent.mod, "drum: no real drop after %.1f s: the held drum shows", (double)AD_DRUM_REAL_WAIT);
        }
        if (g_spent.on && !((AD_DRUM_UNIT || AD_DRUM_REAL) && g_drumDrop.state == 1))
        {
            float u = (float)((double)(now.QuadPart - g_spent.at.QuadPart) / (double)hz.QuadPart);
            AdXfFromPose(kAdDrumRest, &rest);
            if (!AdSpentWorld(u, &g_spent.gun0, g_spent.ground, &rest, &wd)) { g_spent.on = 0; if (lines++ < 20 && g_spent.mod) HF_API(g_spent.mod)->log(g_spent.mod, "drum: the spent drum has sunk away"); }
            else if (AdGunWorld(&g)) { AdXfInv(&g, &inv); AdXfMul(&wd, &inv, &loc); AdXfToPose(&loc, kAdDrumRest, q); g_ad.pose(g_adOut.ref, AD_NODE_SPENT, q); shown = 1; }
        }
        if (!shown) { memcpy(q, kAdDrumRest, sizeof q); q[12] = q[13] = q[14] = AD_DROP_GONE; g_ad.pose(g_adOut.ref, AD_NODE_SPENT, q); }
    }
    {   /* 0.4.1: the front handle opens as the Auditor comes into your hands, folds when it leaves (ad_ledger.h AdFoldStep). It starts
         * folded, so the first draw opens it. 'dropped' stays set until it is folded: the poses keep going out after the gun leaves you */
        static float fold = 1.0f; static LARGE_INTEGER last, hz; static int lines, wasHeld = -1; LARGE_INTEGER now; float q[16];
        QueryPerformanceCounter(&now); if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
        float dt = last.QuadPart ? (float)((double)(now.QuadPart - last.QuadPart) / (double)hz.QuadPart) : 0.0f; last = now;
        int held = g_heldGun != 0;
        if (held != wasHeld && lines++ < 20 && g_spent.mod) HF_API(g_spent.mod)->log(g_spent.mod, "handle: %s (fold %.2f)", held ? "opens (the Auditor is in your hands)" : "folds away (the Auditor left your hands)", (double)fold);
        wasHeld = held;
        fold = AD_FOLD_HANDLE ? AdFoldStep(fold, held, dt) : 0.0f;
        AdHandlePose(fold, kAdHandleRest, kAdHandleAxis, AD_HANDLE_FOLD, q); g_ad.pose(g_adOut.ref, AD_NODE_HANDLE, q);
        g_handleOut = fold < 1.0f; g_handleFold = fold;
    }
    g_adOut.dropped = d.s != 1.0f || d.off[0] != 0.0f || d.off[2] != 0.0f || g_spent.on || g_handleOut;
    AdDropPose(&d, g_adOut.p[0], q); g_ad.pose(g_adOut.ref, AD_NODE_ROTOR, q);
    AdDropPose(&d, g_adOut.p[1], q); g_ad.pose(g_adOut.ref, AD_NODE_HELIX, q);
    AdDropPose(&d, kAdDrumRest, q); g_ad.pose(g_adOut.ref, AD_NODE_DRUM, q);
    if (AD_KICK_BACK > 0.0f)   /* 0.5.0: our kick: the gun body slides back along the barrel (gun y) on each round and eases forward */
    {
        static LARGE_INTEGER hz; LARGE_INTEGER now; QueryPerformanceCounter(&now); if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
        float t = g_shotAt.QuadPart ? (float)((double)(now.QuadPart - g_shotAt.QuadPart) / (double)hz.QuadPart) : 9.0f, f;
        f = t < 0.0f ? 0.0f : t < AD_KICK_RISE ? t / AD_KICK_RISE : exp2f(-(t - AD_KICK_RISE) / AD_KICK_EASE);
        if (f < 0.002f) f = 0.0f;
        float k[16] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, -AD_KICK_BACK * f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f};
        g_ad.pose(g_adOut.ref, AD_NODE_BODY, k);
    }
    for (int k = 0; k < AD_DRUM_GROUPS; k++) g_ad.pose(g_adOut.ref, AD_NODE_GROUP0 + k, g_adOut.p[2 + k]);
    for (int k = 0; k < AD_MARKS; k++)                                   /* 0.3.0: the Ledger */
    {
        memcpy(q, kAdMarkRest[k], sizeof q); float v = g_adOut.mk[k];
        if (k == AD_MK_BAR) { q[12] = v > 0 ? v : AD_DROP_GONE; q[13] = q[14] = v > 0 ? 1.0f : AD_DROP_GONE; }
        else q[12] = q[13] = q[14] = v > 0 ? 1.0f : AD_DROP_GONE;
        g_ad.pose(g_adOut.ref, AD_NODE_MARK0 + k, q);
    }
    if (after) { uintptr_t w = g_ad.world(); if (w) g_ad.update(w, g_adOut.unit); }
}
