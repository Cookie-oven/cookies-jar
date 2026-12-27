/* MG-93 Auditor 0.2.2: a smoother way from the Maxigun's hip hold into the MG-206's kneeling reload and back (user 12-16: "it'll be
 * a kneeling animation like the normal hmg ... just needs the transition between maxigun hold to kneeling reload"; "build a
 * smoother one").
 * READ (port\smart-lmg-model\NOTES.md, animlab sm.py on the Helldiver's own machine 4D1C334D294DFA97): only layer 10 answers
 * reload_mg / reload_mg_fast, from its idle state 585, with a direct 0.2 s crossfade into a whole-body clip (the kneel), and
 * goes back on weapon_end with 0.2 s; the grip type plays no part. Here: a copy of the machine's data in our own memory where
 * only those 4 blend times are longer (ad_reload_patch.h, made by mkreload.py, each value checked against the game's first),
 * and while the Auditor is in your hands your Helldiver's machine points at the copy (Dual-Wield 2's switch, PLAYED: the
 * pointer at machine +0x28 and each layer's current-state pointer moved into the copy). No state and no clip differs, so no
 * layer is entered again: nothing moves at the switch itself. Off as soon as the Auditor leaves your hands, the mission ends,
 * or the game gives your Helldiver another machine. Only your Helldiver; another player's is never touched. */
#pragma once
#include "ad_reload_patch.h"
#define AD_SM_OWNER 0x00u
#define AD_SM_RESOURCE 0x28u
#define AD_SM_LAYERS 0x48u
#define AD_SM_CURRENT 0x50u
#define AD_SM_LAYER_COUNT 31u
#define AD_UNIT_SM 0x178u

static struct { int ok, on, told, ours; uint32_t scenes; uintptr_t copy, from, sm; uint32_t unit; HfMod* mod; HfFn_WorldUpdateScene next; HfFn_ResourceManagerGet get; } g_rl;
#define AD_SM_MANAGER 0x20u          /* the resource manager the machine looks its clips up in (Dual-Wield 2's SM_MANAGER) */
#define AD_CLIP_TYPE 0x931E336D7646CC26ull   /* 'animation' */

static uintptr_t RlPtr(uintptr_t a) { uint64_t v = 0; return Rd(g_rl.mod, a, &v, 8) && v >= 0x10000 ? (uintptr_t)v : 0; }
/* every layer's current state moved from one copy of the data to the other; nothing written unless each lies inside `from` */
static int RlSwitch(uintptr_t sm, uintptr_t from, uintptr_t to)
{
    uintptr_t cur = RlPtr(sm + AD_SM_CURRENT); uint64_t p[AD_SM_LAYER_COUNT]; uint32_t n = 0;
    if (RlPtr(sm + AD_SM_RESOURCE) != from || !Rd(g_rl.mod, sm + AD_SM_LAYERS, &n, 4) || n != AD_SM_LAYER_COUNT || !cur || !Rd(g_rl.mod, cur, p, sizeof p)) return -1;
    for (uint32_t i = 0; i < AD_SM_LAYER_COUNT; i++) if (p[i] && (p[i] < from || p[i] >= from + AD_SM_SIZE)) return -1;
    for (uint32_t i = 0; i < AD_SM_LAYER_COUNT; i++) if (p[i]) p[i] = p[i] - from + to;
    *(volatile uint64_t*)(sm + AD_SM_RESOURCE) = to;
    memcpy((void*)cur, p, sizeof p);
    return 1;
}
/* the data is the machine the patch was made from: its header and the 4 values; 0 yes, else what differs */
static const char* RlSame(uintptr_t res)
{
    MEMORY_BASIC_INFORMATION m;
    for (uintptr_t a = res; a < res + AD_SM_SIZE; a = (uintptr_t)m.BaseAddress + m.RegionSize)
        if (!VirtualQuery((void*)a, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return "its data is not all in memory";
    if (memcmp((const void*)res, kAdSmHeader, sizeof kAdSmHeader) != 0) return "the header";
    for (int i = 0; i < AD_SM_PATCHES; i++) { float f; memcpy(&f, (const void*)(res + kAdSmBlend[i].at), 4); if (f != kAdSmBlend[i].old) return "a blend time"; }
    for (int i = 0; i < AD_SM_TARGETS; i++) { uint32_t v; memcpy(&v, (const void*)(res + kAdSmTarget[i].at), 4); if (v != kAdSmTarget[i].old) return "a link target"; }
    for (int i = 0; AD_STEADY_HOLD && i < AD_SM_STEADY; i++) { uint32_t v; memcpy(&v, (const void*)(res + kAdSmSteady[i].at), 4); if (v != kAdSmSteady[i].old) return "a layer-3 link target"; }
    for (int i = 0; i < AD_SM_CLIPS; i++) { uint64_t v; memcpy(&v, (const void*)(res + kAdSmClip[i].at), 8); if (v != kAdSmClip[i].old) return "a reload clip"; }
    for (int i = 0; AD_NO_FIRE_CLIP && i < AD_SM_NOFIRE; i++) { uint32_t v; memcpy(&v, (const void*)(res + kAdSmNoFire[i].at), 4); if (v != kAdSmNoFire[i].old) return "a layer-12 fire link"; }
    for (int i = 0; AD_QUIET_KICK && i < AD_SM_QUIET; i++) { uint64_t v; memcpy(&v, (const void*)(res + kAdSmQuiet[i].at), 8); if (v != kAdSmQuiet[i].old) return "a layer-24 kick pose"; }
    return NULL;
}
/* your Helldiver's machine in this world, checked; 0 when there is none */
static uintptr_t RlMachine(uintptr_t world, uint32_t* unitOut)
{
    uint32_t avatar = (uint32_t)g_avatar, unit = 0, back = 0;
    if (avatar == 0 || g_unitOf == NULL || EntityOf(g_rl.mod, avatar, &unit) == 0 || unit == 0) return 0;
    uintptr_t o = (uintptr_t)g_unitOf(unit), sm;
    if (o == 0 || !Rd(g_rl.mod, o + 8u, &back, 4) || back != unit || RlPtr(o + 0x18u) != world || (sm = RlPtr(o + AD_UNIT_SM)) == 0 || RlPtr(sm + AD_SM_OWNER) != o) return 0;
    *unitOut = unit; return sm;
}
static void RlOff(const char* why)
{
    const HfApi* hf = HF_API(g_rl.mod);
    if (g_rl.sm && RlPtr(g_rl.sm + AD_SM_RESOURCE) == g_rl.copy)
        hf->log(g_rl.mod, "reload blend: off (%s): %s", why, RlSwitch(g_rl.sm, g_rl.copy, g_rl.from) > 0 ? "the game's machine is back" : "a layer lay outside our copy: left as it is");
    else hf->log(g_rl.mod, "reload blend: off (%s): the machine is not on our copy any more, nothing to give back", why);
    g_rl.on = 0; g_rl.sm = 0; g_rl.unit = 0;
}
static void DrumApply(HfMod* mod, uintptr_t world, int after);   /* auditor.c: the drum's poses, every frame (0.2.4) */
/* 0.3.0: the Auditor's reload as layer 10 plays it (590 normal, 591 fast; the same offsets in our copy of the data), timed by the
 * wall clock, turned into clip seconds (0.4.0), for the drum's drop and the spent drum (ad_ledger.h) */
#define AD_L10_RELOAD 0x864B40u
#define AD_L10_RELOAD_FAST 0x866E58u
static void AdMagFrame(uintptr_t world)
{
    static int lines; static LARGE_INTEGER at, hz;
    uint32_t unit = 0; uintptr_t sm;
    /* 0.3.1 (play 12-16: the reload restarted every 16 ms, the drum never dropped): the scene hook runs for more than one world a frame;
     * only the pass for your Helldiver's world counts. With the Auditor out of your hands it is over. */
    if (!g_heldGun || g_shared)
    {
        if (g_mag.on && lines++ < 40) HF_API(g_rl.mod)->log(g_rl.mod, "drum: reload over (the Auditor left your hands)");
        g_mag.on = 0; g_mag.t = 0; g_mag.clip = 0; return;
    }
    if (!world || (sm = RlMachine(world, &unit)) == 0) return;
    uintptr_t res = sm ? RlPtr(sm + AD_SM_RESOURCE) : 0, cur = sm ? RlPtr(sm + AD_SM_CURRENT) : 0; uint64_t p[AD_SM_LAYER_COUNT]; int st = 0;
    if (res && cur && Rd(g_rl.mod, cur, p, sizeof p))
    {
        st = p[10] - res == AD_L10_RELOAD ? 590 : p[10] - res == AD_L10_RELOAD_FAST ? 591 : 0;
        BodySee((uint32_t)(p[0] - res), (uint32_t)(p[8] - res), (uint32_t)(p[9] - res), (uint32_t)(p[10] - res));      /* 0.6.7: for the red frame (ad_frame.h) */
    }
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
    /* 0.4.0: clip seconds. The game plays the clip faster to fit the reload's own time (0.3.1 log: the fast reload, a 4.98 s clip, took
     * 3.29 s). Its rate is learned from each reload that runs to its end (one that ends between 0.75x and 1.4x of the time expected). */
    static const float len[2] = {7.150f, 4.983f}; static float rate[2] = {4.983f / 3.29f, 4.983f / 3.29f}; int k = st == 590 ? 0 : 1;
    if (st && !g_mag.on)
    {
        g_mag.on = 1; g_mag.t = 0; g_mag.clip = 0; g_mag.kind = k; g_mag.spent = 0; g_mag.rate = rate[k]; at = now;
        { float w[16] = {0}; g_mag.hasGround = UnitWorld(g_rl.mod, unit, w); g_mag.ground = w[14]; }   /* your Helldiver's feet: the ground the spent drum lands on */
        if (lines++ < 40) HF_API(g_rl.mod)->log(g_rl.mod, "drum: reload (%s, clip at %.2fx, ends in ~%.2f s): the old drum leaves at %.2f s, a fresh one is seated at %.2f s; ground %s %.2f",
                                                 st == 590 ? "normal" : "fast", (double)rate[k], (double)(len[k] / rate[k]), (double)(AD_DROP_OUT / rate[k]), (double)(AD_DROP_SEAT / rate[k]), g_mag.hasGround ? "at your feet" : "unknown,", (double)g_mag.ground);
        /* which machine variable carries the clip's speed: logged for the first two reloads (DW2 reads them at +0x80) */
        { static int said; uintptr_t v = RlPtr(sm + 0x80u); float f[54];
          if (said < 2 && v && Rd(g_rl.mod, v, f, sizeof f)) { char t[400]; int n = 0; said++;
              for (int i = 0; i < 54 && n < 380; i++) if (f[i] > 1.02f && f[i] < 4.0f) n += snprintf(t + n, sizeof t - n, " v%d=%.3f", i, (double)f[i]);
              HF_API(g_rl.mod)->log(g_rl.mod, "drum: machine variables over 1 at the reload's start:%s", n ? t : " none"); } }
    }
    else if (st) { g_mag.t = (float)((double)(now.QuadPart - at.QuadPart) / (double)hz.QuadPart); g_mag.clip = g_mag.t * rate[g_mag.kind]; }
    else if (g_mag.on)
    {
        float want = len[g_mag.kind] / rate[g_mag.kind], r = g_mag.t / want; int learn = r > 0.75f && r < 1.4f;
        if (learn) rate[g_mag.kind] = len[g_mag.kind] / g_mag.t;
        if (lines++ < 40) HF_API(g_rl.mod)->log(g_rl.mod, "drum: reload over after %.2f s (clip %.2f of %.2f s)%s", (double)g_mag.t, (double)g_mag.clip, (double)len[g_mag.kind],
                                                 learn ? "; clip rate learned" : g_mag.clip < AD_DROP_SEAT ? " (cut short: the drum is simply back)" : " (cut short)");
        g_mag.on = 0; g_mag.t = 0; g_mag.clip = 0;
    }
}
/* 0.4.0: our two kneel reload clips (mkreload_clip.py) are loaded: found by name in the machine's resource manager, with the
 * Helldiver's 90 bones and their own lengths (a missing clip gives the engine's stand-in, not NULL: Dual-Wield 2's check). 0 yes, else why */
static const char* RlOurClips(uintptr_t sm)
{
    uintptr_t mgr = RlPtr(sm + AD_SM_MANAGER); uint64_t type = AD_CLIP_TYPE;
    if (!AD_OWN_RELOAD) return "switched off in config.h";
    /* 0.4.2 (play 12-17: "no resource manager" at every draw): the engine's lookup was asked for at init, before the game's code is decoded
     * (the grip hook's 0.3.0 trap); asked again here until it is known (Dual-Wield 2 asks late too) */
    if (!g_rl.get) g_rl.get = hf_fn_ResourceManagerGet(g_rl.mod);
    if (!g_rl.get) return "the engine's resource lookup is not known yet";
    if (!mgr) return "the machine has no resource manager at +0x20";
    for (int i = 0; i < AD_SM_CLIPS; i++)
    {
        uint64_t name = kAdSmClip[i].now, got = 0; uint32_t bones = 0; float len = 0;
        uintptr_t c = (uintptr_t)g_rl.get((void*)mgr, &type, &name, &got);
        if (!c || !Rd(g_rl.mod, c + 4u, &bones, 4) || bones != 90 || !Rd(g_rl.mod, c + 8u, &len, 4) || fabsf(len - kAdSmClip[i].length) > 0.002f) return i ? "the fast clip is not loaded (or not ours)" : "the normal clip is not loaded (or not ours)";
    }
    return NULL;
}
static void AdIkFrame(uintptr_t world);         /* ad_ikgrip.h: the left hand in first person (0.2.6) */
/* 0.4.9 (play 12-19: "while shooting, motion is too much up and down, it should be a little back and forth"): per burst, how the gun moved
 * against your Helldiver (its world pose after the scene update, in your body's axes: side / your facing / up), how many up-down swings a
 * second, and how far the muzzle's pitch ran (aiming up or down moves the gun too). Logs only ('fire motion' lines, at most 30). */
static void AdFireProbe(uintptr_t world)
{
    static int said, on, n, swings, lastDir; static float lo[3], hi[3], plo, phi, lastZ; static LARGE_INTEGER t0, qf; static LONG shots0;
    if (!AD_FIRE_PROBE || said >= 30 || !g_heldGun || g_shared || world == 0) return;
    LARGE_INTEGER now; QueryPerformanceCounter(&now); if (!qf.QuadPart) QueryPerformanceFrequency(&qf);
    double since = (double)(now.QuadPart - g_shotAt.QuadPart) / (double)qf.QuadPart;
    uint32_t me = 0; float p[16], g[16];
    if (!RlMachine(world, &me) || !me || !UnitWorld(g_rl.mod, me, p) || !UnitWorld(g_rl.mod, g_adOut.ref, g)) return;
    if (since < 0.3)
    {
        float d[3], w[3] = {g[12] - p[12], g[13] - p[13], g[14] - p[14]}, pitch = asinf(fmaxf(-1.0f, fminf(1.0f, g[6]))) * 57.29578f;   /* g row 1 = the muzzle axis */
        for (int i = 0; i < 3; i++) d[i] = (w[0] * p[4 * i] + w[1] * p[4 * i + 1] + w[2] * p[4 * i + 2]) * 100.0f;   /* cm along your rows: side, facing, up */
        if (!on) { on = 1; n = 0; swings = 0; lastDir = 0; t0 = now; shots0 = g_shotN; plo = phi = pitch; lastZ = d[2]; for (int i = 0; i < 3; i++) lo[i] = hi[i] = d[i]; }
        for (int i = 0; i < 3; i++) { if (d[i] < lo[i]) lo[i] = d[i]; if (d[i] > hi[i]) hi[i] = d[i]; }
        if (pitch < plo) plo = pitch; if (pitch > phi) phi = pitch;
        float dz = d[2] - lastZ; int dir = dz > 0.15f ? 1 : dz < -0.15f ? -1 : 0;
        if (dir && lastDir && dir != lastDir) swings++;
        if (dir) lastDir = dir;
        lastZ = d[2]; n++;
    }
    else if (on && since > 0.6)
    {
        on = 0;
        double s = (double)(g_shotAt.QuadPart - t0.QuadPart) / (double)qf.QuadPart;
        if (s > 0.4 && n > 10)
        {
            said++;
            HF_API(g_rl.mod)->log(g_rl.mod, "fire motion: a %.1f s burst (%ld rounds, %d frames): the gun against your body moved up/down %.1f cm (%.1f swings a second), back/forth %.1f cm, sideways %.1f cm; muzzle pitch ran %.1f deg",
                s, (long)(g_shotN - shots0), n, (double)(hi[2] - lo[2]), s > 0 ? swings / s : 0.0, (double)(hi[1] - lo[1]), (double)(hi[0] - lo[0]), (double)(phi - plo));
        }
    }
}
static void RlScene(void* world, float dt, float x)
{
    g_rl.scenes++;
    if (g_rl.next == NULL) return;
    if (g_rl.ok > 0 && world != NULL)
    {
        const HfApi* hf = HF_API(g_rl.mod); uint32_t unit = 0;
        uintptr_t sm = RlMachine((uintptr_t)world, &unit);
        int want = g_heldGun != 0 && sm != 0 && !g_shared;
        if (g_rl.on && (sm == 0 ? 0 : (sm != g_rl.sm || RlPtr(sm + AD_SM_RESOURCE) != g_rl.copy)))
        { hf->log(g_rl.mod, "reload blend: the game gave your Helldiver another machine: off"); g_rl.on = 0; g_rl.sm = 0; }
        if (g_rl.on && !g_heldGun && sm == g_rl.sm) RlOff("the Auditor left your hands");
        else if (!g_rl.on && want)
        {
            uintptr_t res = RlPtr(sm + AD_SM_RESOURCE); const char* bad = res ? RlSame(res) : "no machine data";
            if (!bad && !g_rl.copy && (g_rl.copy = (uintptr_t)VirtualAlloc(NULL, AD_SM_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) == 0) bad = "no memory for the copy";
            if (bad) { if (g_rl.told++ < 3) hf->log(g_rl.mod, "reload blend: not used (%s): the game's 0.2 s blends stay", bad); g_rl.ok = g_rl.told >= 3 ? -1 : 1; }
            else
            {
                if (g_rl.from != res)
                {
                    memcpy((void*)g_rl.copy, (const void*)res, AD_SM_SIZE);
                    for (int i = 0; i < AD_SM_PATCHES; i++) memcpy((void*)(g_rl.copy + kAdSmBlend[i].at), &kAdSmBlend[i].now, 4);
                    if (AD_HOLD_R_HIP) for (int i = 0; i < AD_SM_TARGETS; i++) memcpy((void*)(g_rl.copy + kAdSmTarget[i].at), &kAdSmTarget[i].now, 4);   /* 0.4.0: hold R keeps the hip hold */
                    if (AD_STEADY_HOLD) for (int i = 0; i < AD_SM_STEADY; i++) memcpy((void*)(g_rl.copy + kAdSmSteady[i].at), &kAdSmSteady[i].now, 4);   /* 0.4.5: firing keeps the raised hip pose */
                    if (AD_NO_FIRE_CLIP) for (int i = 0; i < AD_SM_NOFIRE; i++) memcpy((void*)(g_rl.copy + kAdSmNoFire[i].at), &kAdSmNoFire[i].now, 4);   /* 0.5.0: no per-round arm snap */
                    if (AD_QUIET_KICK) for (int i = 0; i < AD_SM_QUIET; i++) memcpy((void*)(g_rl.copy + kAdSmQuiet[i].at), &kAdSmQuiet[i].now, 8);   /* 0.4.9: no layer-24 body kick per shot */
                    g_rl.from = res;
                }
                {   /* 0.4.0: 590 / 591 play our raised-arm kneel clips when they are loaded, else the game's (checked at every switch) */
                    const char* why = RlOurClips(sm); int ours = why == NULL;
                    for (int i = 0; i < AD_SM_CLIPS; i++) memcpy((void*)(g_rl.copy + kAdSmClip[i].at), ours ? &kAdSmClip[i].now : &kAdSmClip[i].old, 8);
                    { static int said; if (said++ < 10)
                    {
                        if (ours) hf->log(g_rl.mod, "reload: OUR kneel clips (the arms hold the gun clear of the ground): normal %016llX, fast %016llX", (unsigned long long)kAdSmClip[0].now, (unsigned long long)kAdSmClip[1].now);
                        else hf->log(g_rl.mod, "reload: the game's kneel clips: %s", why);
                    } }
                    g_rl.ours = ours;
                }
                if (RlSwitch(sm, res, g_rl.copy) > 0)
                {
                    g_rl.on = 1; g_rl.sm = sm; g_rl.unit = unit;
                    static int lines; if (lines++ < 20) hf->log(g_rl.mod, "reload blend: on (into the kneel %.2f s, back %.2f s; the game's 0.2 / 0.2); hold R %s, firing %s", (double)kAdSmBlend[0].now, (double)kAdSmBlend[2].now, AD_HOLD_R_HIP ? "keeps the hip hold (no weapon-menu pose)" : "plays the game's weapon-menu pose",
                        AD_STEADY_HOLD ? "keeps the raised hip pose (layer 3 stays in aim_high)" : "lowers the arms (the game's exit_aim_high)");
                    if (lines < 20 && AD_NO_FIRE_CLIP) hf->log(g_rl.mod, "reload blend: firing plays no arm clip (%d layer-12 fire links -> its empty state); the kick is ours (%.1f cm back along the barrel)", AD_SM_NOFIRE, (double)(AD_KICK_BACK * 100.0f));
                    if (lines < 20 && AD_QUIET_KICK) hf->log(g_rl.mod, "reload blend: the %d layer-24 kick poses play the neutral pose (no body kick per shot)", AD_SM_QUIET);
                }
                else if (g_rl.told++ < 3) hf->log(g_rl.mod, "reload blend: a layer lay outside the machine: not switched");
            }
        }
    }
    AdMagFrame((uintptr_t)world);
    AdIkFrame((uintptr_t)world);
    if (AD_NO_ARM_KICK && g_heldGun && !g_shared && world != NULL)   /* 0.4.4: no arm kick (layer 24) while the Auditor is in your hands */
    {
        uint32_t u0 = 0; uintptr_t sm0 = RlMachine((uintptr_t)world, &u0), v = sm0 ? RlPtr(sm0 + AD_SM_VARS) : 0; float r = 0;
        if (v && Rd(g_rl.mod, v + 4u * AD_VAR_RECOIL, &r, 4) && isfinite(r))
        {
            static float top; static int said; static LARGE_INTEGER last, qf; LARGE_INTEGER now;
            if (r > top) top = r;
            if (r != 0.0f) *(volatile float*)(v + 4u * AD_VAR_RECOIL) = 0.0f;
            QueryPerformanceCounter(&now); if (!qf.QuadPart) QueryPerformanceFrequency(&qf);
            if (top > 0.0f && said < 20 && now.QuadPart - last.QuadPart > qf.QuadPart * 5)
            { said++; last = now; HF_API(g_rl.mod)->log(g_rl.mod, "arm kick: the game's recoil_amount reached %.3f in the last seconds: held at 0 (no layer-24 kick)", (double)top); top = 0; }
        }
    }
    DrumApply(g_rl.mod, (uintptr_t)world, 0);
    g_rl.next(world, dt, x);
    DrumApply(g_rl.mod, (uintptr_t)world, 1);
    AdFireProbe((uintptr_t)world);
}
static void RlRegister(HfMod* mod, int buildOk)
{
    g_rl.get = hf_fn_ResourceManagerGet(mod);
    const HfApi* hf = HF_API(mod);
    g_rl.mod = mod;
    if (!buildOk) { hf->log(mod, "reload blend: another game build: the game's blends stay"); return; }
    /* 0.2.4: 0 = in, or goes in once the game's code is decoded (*next stays NULL until then: 0.2.2 wrongly took that for a refusal) */
    int r = hf_hook_WorldUpdateScene(mod, RlScene, &g_rl.next, 0);
    g_rl.ok = r == 0 && AD_SMOOTH_RELOAD ? 1 : -1;
    hf->log(mod, "reload blend: %s", r != 0 ? "the scene hook was refused: the game's blends stay, the drum is posed from the update" : !AD_SMOOTH_RELOAD ? "switched off (AD_SMOOTH_RELOAD 0); scene hook asked for, for the drum" : g_rl.next != NULL ? "scene hook in" : "scene hook asked for (it goes in once the game's code is decoded)");
}
