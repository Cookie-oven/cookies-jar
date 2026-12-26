/* MG-93 Auditor: the working drum in game (user 12-15 "i wanna see the drum emptying out as the gun fires", "Try the code route").
 * Our gun unit (cookie/auditor/gun, port\smart-lmg-model\game\build_auditor.py) carries 18 nodes of its own (ad_nodes.h): the rotor
 * (flutes), the helix (follower) and 16 groups of rounds hanging on the helix. Once an update, while the Auditor is in your hands, the
 * game's own magazine count (MagazineRounds, as Dual-Wield and the Throughline read it) turns them (ad_drum.h).
 * The route is the Impaler's / Throughline's / Backtalk's (proven on build 25480438, same addresses and byte checks): set_local_pose on
 * our own appended nodes from the game thread, then one update_unit. A unit that does not carry all 18 nodes where the table says is
 * never touched (the stock MG-206, another mod's gun). 0.6.4: every player has a seat here (AdSeat): seat 0 is you, 1..3 are the
 * teammates, whose rounds, lock and reload come over the mod channel (ad_mates.h). The code that draws them is the same. */
#pragma once
#include "ad_drum.h"
#include "ad_nodes.h"
#include "ad_ledger.h"
#include "ad_coop.h"
#include <stdarg.h>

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

/* 0.6.4: what one Auditor in somebody's hands needs. Seat 0 is yours; the names below it are what the rest of the mod calls its parts */
typedef struct AdSeat
{
    struct { uint32_t ref; uintptr_t unit; float p[2 + AD_DRUM_GROUPS][16]; float mk[AD_MARKS]; int ready, dropped; } out;   /* 0.2.4: worked out in the update, sent in the scene hook */
    /* 0.3.0: the reload as layer 10 plays it (yours: the scene hook writes, ad_reload.h; a teammate's: ad_mates.h). 0.4.0: + clip seconds, the
     * reload's kind, the ground under the Helldiver; 0.6.4: + the clip's speed */
    struct { int on, kind, spent, hasGround; float t, clip, ground, rate; } mag;
    struct { int on; uint32_t ref; LARGE_INTEGER at; AdXf gun0; float ground; HfMod* mod; } spent;      /* 0.4.0: the spent drum, held in the world (ad_ledger.h AdSpentWorld) */
    struct { AdXf gun0; float ground; LARGE_INTEGER at; } move;   /* 0.4.9: where the drum left the gun, for its own unit (auditor.c DrumUnitTick) */
    /* 0.4.7: a real dropped drum asked for (AdDrumSend, where the drum leaves the gun) and made from Tick on the game thread.
     * state: 0 none, 1 asked, 2 made (the held drum stays hidden), 3 refused (the held drum shows) */
    struct { volatile LONG state; float pos[3], dir[3]; int tries; } drop;
    struct { uint32_t handle; uintptr_t world; int lying; } dd;   /* 0.4.9: that dropped drum's unit: made once, moved, parked between */
    LARGE_INTEGER shotAt; volatile LONG shotN;                    /* 0.4.9: the last round out and a count (the kick, the fire motion probe) */
    int handleOut; float handleFold;                              /* 0.4.1: the handle is not folded yet; 0.4.2: how far it is folded (0 out .. 1 folded), for the grip hold */
    struct { int locked; float build, range; } led;               /* what the gun's screen shows of the lock */
    int held;                                                     /* a teammate's: it is in their hands (yours: g_heldGun) */
    long sends, sendsSeen; int missed;                            /* a teammate's: the poses sent, and updates in a row without any (ad_mates.h) */
    uint32_t lastGun, lastRef, badRef; AdDrum drum; int32_t lastIn; float hot;
    LARGE_INTEGER foldAt; int wasHeld, saidDrum, saidScreen, saidSpent, saidHandle;
} AdSeat;
#define AD_SEAT_NEW {.handleFold = 1.0f, .lastIn = -99, .wasHeld = -1}
static AdSeat g_seat[AD_SEATS] = {AD_SEAT_NEW, AD_SEAT_NEW, AD_SEAT_NEW, AD_SEAT_NEW};
#define g_adOut g_seat[0].out
#define g_mag g_seat[0].mag
#define g_shotAt g_seat[0].shotAt
#define g_shotN g_seat[0].shotN
#define g_handleFold g_seat[0].handleFold
static int UnitWorld(HfMod* mod, uint32_t unit, float w[16]);
static int AdHeld(const AdSeat* s) { return s == &g_seat[0] ? g_heldGun != 0 : s->held; }
/* a seat for another player. The dropped drum's unit stays: it ends its fall and is used again */
static void AdSeatClear(AdSeat* s)
{
    AdSeat n = AD_SEAT_NEW; memcpy(&n.move, &s->move, sizeof n.move); memcpy(&n.dd, &s->dd, sizeof n.dd); *s = n;
}
/* another seat's Auditor is this very one (picked up from their hands): that seat poses it, this one lets go */
static int AdTaken(const AdSeat* s)
{
    for (int k = 0; k < AD_SEATS; k++) if (&g_seat[k] != s && g_seat[k].out.ready && g_seat[k].out.ref == s->out.ref && AdHeld(&g_seat[k])) return 1;
    return 0;
}
/* a log line; a teammate's says whose */
static void AdSay(const AdSeat* s, const char* fmt, ...)
{
    char t[400]; va_list a; HfMod* mod = s->spent.mod;
    if (mod == NULL) return;
    va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a);
    if (s == &g_seat[0]) HF_API(mod)->log(mod, "%s", t); else HF_API(mod)->log(mod, "co-op: seat %d: %s", (int)(s - g_seat), t);
}
static int AdGunWorld(const AdSeat* s, AdXf* x)
{
    float w[16];
    if (!s->spent.mod || !UnitWorld(s->spent.mod, s->out.ref, w)) return 0;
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
/* the magazine by this machine's own count (0 for a gun it has none of), -1: not known */
static int32_t AdRounds(HfMod* mod, uint32_t gun)
{
    HfFn_MagazineRounds rounds = hf_fn_MagazineRounds(mod); void* weapons = (void*)hf_global_WeaponManager(mod);
    return rounds != NULL && weapons != NULL ? rounds(weapons, gun) : -1;
}
/* once an update, game thread: gun = the Auditor in this seat's hands, ref / unit = its unit handle and object, in = the rounds in it */
static void AdDrumTick(HfMod* mod, AdSeat* s, uint32_t gun, uint32_t ref, uintptr_t unit, int32_t in, float dt)
{
    if (g_ad.state <= 0 || gun == 0 || ref == 0 || unit == 0 || ref == s->badRef) return;
    if (gun != s->lastGun || ref != s->lastRef)
    {
        if (!AdFits(mod, ref)) { s->badRef = ref; return; }
        s->lastGun = gun; s->lastRef = ref; memset(&s->drum, 0, sizeof s->drum); s->lastIn = -99;
    }
    s->spent.mod = mod;
    if (in != s->lastIn && s->saidDrum < 40 && (s->lastIn == -99 || in > s->lastIn || in == 0 || in % 50 == 0))
    {
        s->saidDrum++; AdSay(s, "drum: %d round(s) in the magazine%s", (int)in, s->lastIn != -99 && in > s->lastIn ? " (reloaded: full at once)" : "");
    }
    /* 0.3.0: the chevron white hot for a moment when a round leaves on the lock */
    s->hot = in >= 0 && s->lastIn >= 0 && in < s->lastIn && s->led.locked ? 0.18f : s->hot > dt ? s->hot - dt : 0.0f;
    if (in >= 0 && s->lastIn >= 0 && in < s->lastIn) { QueryPerformanceCounter(&s->shotAt); InterlockedAdd(&s->shotN, s->lastIn - in); }   /* 0.4.9 */
    s->lastIn = in;
    AdLedgerIn li = {in, s->led.locked, s->led.build, s->led.range, s->mag.on, s->hot};
    AdLedger(&li, s->out.mk, AD_MARKS);
    if (s->saidScreen < 2 && in >= 0) { s->saidScreen++; AdSay(s, "screen: the Ledger is live (%d rounds, %s)", (int)in, s->led.locked ? "locked" : "no lock"); }
    float f = AdDrumStep(&s->drum, in, dt);
    AdDrumHelix(f, kAdRest[0], s->out.p[0], 0); AdDrumHelix(f, kAdRest[1], s->out.p[1], 1);
    for (int k = 0; k < AD_DRUM_GROUPS; k++) AdDrumGroup(k, f, kAdRest[2 + k], s->out.p[2 + k]);
    s->out.ref = ref; s->out.unit = unit; s->out.ready = 1;
}
/* the poses the last update worked out (drum 18, au_drum, 55 screen marks, 0.4.1 the handle); 'after': the scene update has run, so the unit is updated once more */
static void AdDrumSend(AdSeat* s, int after)
{
    s->sends++;
    AdDrop d; float q[16];
    AdDropAt(s->mag.on, s->mag.clip, &d);                                  /* 0.4.0: the drum swaps in clip time (ad_ledger.h) */
    {   /* 0.4.0: the spent drum. It leaves at AD_DROP_OUT, then lies where it fell (in the world) while the gun is in your hands */
        LARGE_INTEGER now; static LARGE_INTEGER hz; AdXf g, inv, rest, wd, loc; float q[16];
        QueryPerformanceCounter(&now); if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
        if (s->mag.on && !s->mag.spent && s->mag.clip >= AD_DROP_OUT && AdGunWorld(s, &g))
        {
            s->mag.spent = 1; s->spent.on = 1; s->spent.ref = s->out.ref; s->spent.at = now; s->spent.gun0 = g;
            s->spent.ground = s->mag.hasGround ? s->mag.ground : g.t[2] - 0.25f;
            if (AD_DRUM_UNIT || (AD_DRUM_REAL && g_carrier != 0))      /* 0.4.7: a real dropped drum from the drum's middle (auditor.c DrumDropTick); 0.4.9: its own unit (DrumUnitTick) */
            {
                s->move.gun0 = g; s->move.ground = s->spent.ground; s->move.at = now;
                for (int j = 0; j < 3; j++) { s->drop.pos[j] = g.t[j]; s->drop.dir[j] = g.R[1][j]; for (int k = 0; k < 3; k++) s->drop.pos[j] += kAdDrumPivot[k] * g.R[k][j]; }
                s->drop.tries = 0; InterlockedExchange(&s->drop.state, 1);
            }
            if (s->saidSpent++ < 20) AdSay(s, "drum: the spent drum leaves the gun (gun at %.2f %.2f %.2f, ground %.2f%s)", (double)g.t[0], (double)g.t[1], (double)g.t[2], (double)s->spent.ground, s->mag.hasGround ? "" : ", a guess");
        }
        if (AD_DRUM_LAG_PROBE && s == &g_seat[0] && s->spent.on && AdGunWorld(s, &g))   /* 0.4.6: does the gun move AFTER our after-scene write? (play 12-18: the drum jitters, follows you) */
        {
            static float usedAt[3], usedPrev[3]; static int have, n, said; static double lagSum, lagMax, stepSum; static LARGE_INTEGER told;
            if (!after && have)
            {   /* the gun now (this frame, before the scene update) against where it was when we last placed the drum (last frame, after it) */
                float dx = g.t[0] - usedAt[0], dy = g.t[1] - usedAt[1], dz = g.t[2] - usedAt[2], lag = sqrtf(dx * dx + dy * dy + dz * dz);
                float sx = usedAt[0] - usedPrev[0], sy = usedAt[1] - usedPrev[1], sz = usedAt[2] - usedPrev[2];
                n++; lagSum += lag; if (lag > lagMax) lagMax = lag; stepSum += sqrtf(sx * sx + sy * sy + sz * sz);
                if (now.QuadPart - told.QuadPart > hz.QuadPart && n >= 10 && said < 30 && s->spent.mod)
                {
                    said++; told = now;
                    HF_API(s->spent.mod)->log(s->spent.mod, "drum lag probe: over %d frames the gun moved %.1f cm on average (top %.1f) after we placed the drum, against %.1f cm a frame between placings (0 = no late move: the drum's lag is elsewhere)",
                        n, 100.0 * lagSum / n, 100.0 * lagMax, 100.0 * stepSum / n);
                    n = 0; lagSum = lagMax = stepSum = 0;
                }
            }
            if (after) { memcpy(usedPrev, usedAt, sizeof usedAt); memcpy(usedAt, g.t, sizeof usedAt); have = 1; }
        }
        int shown = 0;
        if (s->spent.on && (!AdHeld(s) || s->spent.ref != s->out.ref)) { s->spent.on = 0; if (s->saidSpent++ < 20) AdSay(s, "drum: the spent drum is gone (the Auditor left %s hands)", s == &g_seat[0] ? "your" : "their"); }
        if ((AD_DRUM_UNIT || AD_DRUM_REAL) && s->spent.on)          /* 0.4.7: the real drum took over (2): the held one ends; asked (1): hidden until fired or AD_DRUM_REAL_WAIT */
        {
            LONG ds = s->drop.state; float u = (float)((double)(now.QuadPart - s->spent.at.QuadPart) / (double)hz.QuadPart);
            if (ds == 2) { s->spent.on = 0; if (s->saidSpent++ < 20) AdSay(s, "drum: the real dropped drum took over (the held one ends)"); }
            else if (ds == 1 && u > AD_DRUM_REAL_WAIT && InterlockedCompareExchange(&s->drop.state, 3, 1) == 1 && s->saidSpent++ < 20)
                AdSay(s, "drum: no real drop after %.1f s: the held drum shows", (double)AD_DRUM_REAL_WAIT);
        }
        if (s->spent.on && !((AD_DRUM_UNIT || AD_DRUM_REAL) && s->drop.state == 1))
        {
            float u = (float)((double)(now.QuadPart - s->spent.at.QuadPart) / (double)hz.QuadPart);
            AdXfFromPose(kAdDrumRest, &rest);
            if (!AdSpentWorld(u, &s->spent.gun0, s->spent.ground, &rest, &wd)) { s->spent.on = 0; if (s->saidSpent++ < 20) AdSay(s, "drum: the spent drum has sunk away"); }
            else if (AdGunWorld(s, &g)) { AdXfInv(&g, &inv); AdXfMul(&wd, &inv, &loc); AdXfToPose(&loc, kAdDrumRest, q); g_ad.pose(s->out.ref, AD_NODE_SPENT, q); shown = 1; }
        }
        if (!shown) { memcpy(q, kAdDrumRest, sizeof q); q[12] = q[13] = q[14] = AD_DROP_GONE; g_ad.pose(s->out.ref, AD_NODE_SPENT, q); }
    }
    {   /* 0.4.1: the front handle opens as the Auditor comes into your hands, folds when it leaves (ad_ledger.h AdFoldStep). It starts
         * folded, so the first draw opens it. 'dropped' stays set until it is folded: the poses keep going out after the gun leaves you */
        static LARGE_INTEGER hz; LARGE_INTEGER now; float q[16], fold = s->handleFold;
        QueryPerformanceCounter(&now); if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
        float dt = s->foldAt.QuadPart ? (float)((double)(now.QuadPart - s->foldAt.QuadPart) / (double)hz.QuadPart) : 0.0f; s->foldAt = now;
        int held = AdHeld(s);
        if (held != s->wasHeld && s->saidHandle++ < 20) AdSay(s, "handle: %s (the Auditor %s %s hands) (fold %.2f)", held ? "opens" : "folds away", held ? "is in" : "left", s == &g_seat[0] ? "your" : "their", (double)fold);
        s->wasHeld = held;
        fold = AD_FOLD_HANDLE ? AdFoldStep(fold, held, dt) : 0.0f;
        AdHandlePose(fold, kAdHandleRest, kAdHandleAxis, AD_HANDLE_FOLD, q); g_ad.pose(s->out.ref, AD_NODE_HANDLE, q);
        s->handleOut = fold < 1.0f; s->handleFold = fold;
    }
    s->out.dropped = d.s != 1.0f || d.off[0] != 0.0f || d.off[2] != 0.0f || s->spent.on || s->handleOut;
    AdDropPose(&d, s->out.p[0], q); g_ad.pose(s->out.ref, AD_NODE_ROTOR, q);
    AdDropPose(&d, s->out.p[1], q); g_ad.pose(s->out.ref, AD_NODE_HELIX, q);
    AdDropPose(&d, kAdDrumRest, q); g_ad.pose(s->out.ref, AD_NODE_DRUM, q);
    if (AD_KICK_BACK > 0.0f)   /* 0.5.0: our kick: the gun body slides back along the barrel (gun y) on each round and eases forward */
    {
        static LARGE_INTEGER hz; LARGE_INTEGER now; QueryPerformanceCounter(&now); if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
        float t = s->shotAt.QuadPart ? (float)((double)(now.QuadPart - s->shotAt.QuadPart) / (double)hz.QuadPart) : 9.0f, f;
        f = t < 0.0f ? 0.0f : t < AD_KICK_RISE ? t / AD_KICK_RISE : exp2f(-(t - AD_KICK_RISE) / AD_KICK_EASE);
        if (f < 0.002f) f = 0.0f;
        float k[16] = {1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, -AD_KICK_BACK * f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f};
        g_ad.pose(s->out.ref, AD_NODE_BODY, k);
    }
    for (int k = 0; k < AD_DRUM_GROUPS; k++) g_ad.pose(s->out.ref, AD_NODE_GROUP0 + k, s->out.p[2 + k]);
    for (int k = 0; k < AD_MARKS; k++)                                   /* 0.3.0: the Ledger */
    {
        memcpy(q, kAdMarkRest[k], sizeof q); float v = s->out.mk[k];
        if (k == AD_MK_BAR) { q[12] = v > 0 ? v : AD_DROP_GONE; q[13] = q[14] = v > 0 ? 1.0f : AD_DROP_GONE; }
        else q[12] = q[13] = q[14] = v > 0 ? 1.0f : AD_DROP_GONE;
        g_ad.pose(s->out.ref, AD_NODE_MARK0 + k, q);
    }
    if (after) { uintptr_t w = g_ad.world(); if (w) g_ad.update(w, s->out.unit); }
}
