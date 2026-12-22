/* ms_aim.h: 0.3.1 OUR OWN LASER (play 12-16, 0.3.0: "weird lag between rockets, laser is funky", "rocket lands far off from the laser
 * pointer"; "check how the solo silo does it and copy that").
 * The log showed why: the game lights the pointer's laser for about 20 ms after each trigger pull and then turns it off ("laser (game's
 * own): asked 1, lit 1 ... lit 0"); while it is off its point does not move. So most presses found no fresh mark ("the laser marked
 * nothing": nothing left, the lag) and the ones that did aimed at a stale point. The Solo Silo's way, copied: the laser is live
 * while the remote is in hand, the dot sits where you aim, and the missile follows the dot while the laser stays on it.
 * Here: every update with the pointer in hand, a ray from the game's camera through the crosshair (the centre of the screen, the
 * camera's forward) up to MS_AIM_RANGE; the dot is where it hits. The cameras come from the game's own world-to-screen calls (the
 * Auditor's / Hydra's way); the camera's forward axis is learned once: the one pointing at the pointer (until then the engine's +y). The raycast is the game's own (Hydra 0.6.0 / Impaler 0.1.59, thousands of casts in play: helldivers2.exe+0x77DEC0
 * through game.dll's physics query table +0x3326328; port/smart-rocket-launcher-model/RAYCAST.md), with game.dll's own query handles
 * (Game+0x793A5F0 static bodies: ground, rocks, buildings; Game+0x793A588 everything: crates, vehicles, enemies). Both are checked
 * before every use (a mission's end frees them). Game thread only. When anything here does not read, the game's laser is used as
 * before (0.3.0). */
#ifndef MS_AIM_H
#define MS_AIM_H

#define AIM_CAMS 8
#define AIM_CAM_NEAR 10.0f                   /* the camera you aim with is this near your pointer */
#define AIM_RAY_PIN_AT 0x4EDBC9u
static const uint8_t kAimFetchPin[20] = {0x48, 0x8B, 0x45, 0x08, 0x33, 0xD2, 0xB9, 0x2B, 0xB8, 0x26, 0x4C, 0xFF, 0xD0, 0x48, 0x89, 0x05, 0x4B, 0x87, 0xE3, 0x02};
static const uint8_t kAimCastPin[16] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70};
typedef struct AimHit { float pos[3], normal[3], distance; uint32_t unit, actor, material, flags; } AimHit;   /* 0x2C bytes */
_Static_assert(sizeof(AimHit) == 0x2C, "the game writes 0x2C-byte hit records");
typedef uint32_t (*AimCastFn)(uint32_t query, const float* from, const float* dir, float length, uint32_t extra, AimHit* hits, uint32_t max);

static HfFn_CameraWorldToScreen g_aimW2sNext;
static void* volatile g_aimCams[AIM_CAMS];
static volatile LONG g_aimCamN;
static struct { int state, rayState; AimCastFn cast; uintptr_t dll, exe; void* cam; int axis; float sign; int learned, lines, candAxis, candN; float candSign; } g_own;

/* (review 12-16) the cameras seen, in turn over AIM_CAMS slots: a camera in use is seen again every frame, so a new mission's camera
 * always finds a place (old ones are pushed out); the list is emptied outside missions (AimForget) */
static float* AimW2S(float* out, void* camera, const float* position, int32_t width, int32_t s5)
{
    LONG n = g_aimCamN; int known = 0;
    for (LONG i = 0; i < n && i < AIM_CAMS; i++) if (g_aimCams[i] == camera) { known = 1; break; }
    if (!known && camera != NULL) { LONG at = InterlockedIncrement(&g_aimCamN) - 1; g_aimCams[(at % AIM_CAMS + AIM_CAMS) % AIM_CAMS] = camera; }
    return g_aimW2sNext != NULL ? g_aimW2sNext(out, camera, position, width, s5) : out;
}
static void AimForget(void) { if (g_aimCamN) { InterlockedExchange(&g_aimCamN, 0); for (int i = 0; i < AIM_CAMS; i++) g_aimCams[i] = NULL; } g_own.cam = NULL; g_own.candN = 0; }
/* 0.3.3: the field of view of the camera the laser last aimed from (radians), or 0: logged as aiming starts / stops, to learn the game's
 * own aiming zoom (the right mouse button is the aiming signal for now) */
static float AimFov(void) { float f = 0; if (g_own.cam == NULL || !Rd((uintptr_t)g_own.cam + 0x34, &f, 4) || !(f > 0.05f && f < 3.0f)) return 0; return f; }
/* a camera's world pose (16 floats), or 0 */
static int AimCamWorld(void* cam, float w[16])
{
    uint8_t c[0x20]; uint64_t sg, worlds = 0; int32_t node;
    if (cam == NULL || !Rd((uintptr_t)cam + 0x18, c, sizeof c)) return 0;
    memcpy(&sg, c, 8); memcpy(&node, c + 8, 4);
    if (sg < 0x10000 || node < 0 || node > 4096 || !Rd((uintptr_t)sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !Rd((uintptr_t)worlds + (uintptr_t)node * 64u, w, 64) || !Finite(w, 16)) return 0;
    for (int k = 0; k < 3; k++) { float l = sqrtf(w[4 * k] * w[4 * k] + w[4 * k + 1] * w[4 * k + 1] + w[4 * k + 2] * w[4 * k + 2]); if (!(l > 0.2f && l < 5.0f)) return 0; }
    return fabsf(w[12]) < 100000.0f && fabsf(w[13]) < 100000.0f && fabsf(w[14]) < 100000.0f;
}
/* Once, from Ready(): the camera hook and the raycast. */
static void AimReady(const HfApi* hf)
{
    if (g_own.state) return;
    g_own.state = -1;
    if (!MS_OWN_AIM) { hf->log(g_mod, "aim: our own laser is switched off (MS_OWN_AIM 0): the game's laser aims, as in 0.3.0"); return; }
    if (hf_hook_CameraWorldToScreen(g_mod, AimW2S, &g_aimW2sNext, 0) != 0) { hf->log(g_mod, "aim: the camera hook was refused: the game's laser aims, as in 0.3.0"); return; }
    g_own.state = 1;
    hf->log(g_mod, "aim: our own laser: a ray from the camera through the crosshair while the pointer is in hand (camera hook asked for)");
}
static int AimRaySetUp(void)
{
    const HfApi* hf = HF_API(g_mod); uint8_t fetch[20], head[16]; uint64_t api = 0, cast = 0; uintptr_t dll, exe;
    if (g_own.rayState != 0) return g_own.rayState;
    if (hf->size < offsetof(HfApi, module_base) + sizeof(void*) || hf->module_base == NULL || hf->build_id == NULL || strcmp(hf->build_id(), "25480438") != 0) goto off;
    dll = hf->module_base("game.dll", NULL); exe = hf->module_base("helldivers2.exe", NULL);
    if (dll == 0 || exe == 0) return 0;
    if (!Rd(dll + AIM_RAY_PIN_AT, fetch, sizeof fetch) || memcmp(fetch, kAimFetchPin, sizeof fetch) != 0) goto off;
    if (!Rd(dll + 0x3326328u, &api, 8) || api < 0x10000) return 0;                 /* the game has not fetched its table yet */
    if (!Rd((uintptr_t)api + 0x68u, &cast, 8) || cast != exe + 0x77DEC0u || !Rd((uintptr_t)cast, head, sizeof head) || memcmp(head, kAimCastPin, sizeof head) != 0) goto off;
    g_own.dll = dll; g_own.exe = exe; g_own.cast = (AimCastFn)(uintptr_t)cast; g_own.rayState = 1;
    hf->log(g_mod, "aim: the game's raycast found (helldivers2.exe+0x77DEC0)");
    return 1;
off:
    g_own.rayState = -1; hf->log(g_mod, "aim: no raycast (not game build 25480438's bytes): the game's laser aims, as in 0.3.0");
    return -1;
}
/* a query handle of game.dll's that is safe to cast with now, or 0 */
static uint32_t AimQuery(uint32_t at, uint32_t types, uint32_t filter)
{
    const HfApi* hf = HF_API(g_mod); uint64_t game = 0, world = 0, scene = 0; uint32_t h = 0, rec[5];
    if (AimRaySetUp() != 1 || hf->size < offsetof(HfApi, game_state) + sizeof(void*) || hf->game_state == NULL || hf->game_state(g_mod) != HF_STATE_MISSION) return 0;
    if (!Rd(g_own.dll + 0x3326340u, &game, 8) || game < 0x10000 || !Rd((uintptr_t)game + 0x10E8u, &world, 8) || world == 0 ||
        !Rd((uintptr_t)game + at, &h, 4) || !(h & 0x80000000u) || (h & 0x7FFFFFFFu) >= 4096u) return 0;
    if (!Rd(g_own.exe + 0x27B9440u + (uintptr_t)(h & 0x7FFFFFFFu) * 20u, rec, sizeof rec) || rec[0] >= 4u || rec[1] != 1u || rec[2] != types || rec[3] != filter || rec[4] != 0x80000009u ||
        !Rd(g_own.exe + 0x27BA870u + (uintptr_t)rec[0] * 0xB0u + 0x20u, &scene, 8) || scene < 0x10000) return 0;
    return h;
}
static int AimCast(uint32_t h, const float from[3], const float dir[3], float length, AimHit* out)
{
    AimHit hits[5]; memset(hits, 0, sizeof hits);
    if (h == 0 || g_own.cast == NULL || !Finite(from, 3) || !Finite(dir, 3) || !(length > 0.01f) || !(length < 1000.0f)) return 0;
    if (g_own.cast(h, from, dir, length, 0, hits, 5) == 0) return 0;
    *out = hits[0];
    return Finite(out->pos, 3) && isfinite(out->distance) && out->distance >= 0.0f && out->distance <= length + 0.01f;
}
/* 0.5.0 (play 12-17: "aiming at the ground tags a spot way too far forward"; user: "look deeper into how the solo silo does it"):
 * the Solo Silo's laser (laser update game.dll+0x9BF6D0, decompiled 12-17) does not aim with the camera. It takes the Helldiver's
 * own aim point for the remote, the one every weapon aims at: [WielderManager +0x60] + instance * 0x1D0 + slot * 0x50 + 8 (3 floats),
 * the slot whose +0 holds the remote (instance from the map at +0x30: keys +0x30, size +0x38, empty key +0x3C, step +0x40), and
 * casts from the remote's laser node toward it with the game's raycast; the first surface is the dot. Done the same here. */
static int AimGamePoint(uint32_t me, uint32_t item, float t[3])
{
    uintptr_t m = (uintptr_t)hf_global_WielderManager(g_mod); uint64_t keys = 0, slots = 0; uint32_t cap = 0, empty = 0, mult = 0, inst = 0xFFFFFFFFu;
    if (m == 0 || me == 0 || !Rd(m + 0x30, &keys, 8) || !Rd(m + 0x38, &cap, 4) || !Rd(m + 0x3C, &empty, 4) || !Rd(m + 0x40, &mult, 4) || !Rd(m + 0x60, &slots, 8) ||
        cap == 0 || (cap & (cap - 1)) != 0 || cap > 65536u || keys < 0x10000 || slots < 0x10000) return 0;
    for (uint32_t i = 0; i < cap; i++)
    {
        uint32_t kv[2]; if (!Rd((uintptr_t)keys + (uintptr_t)((i + mult * me) & (cap - 1)) * 8u, kv, 8)) return 0;
        if (kv[0] == me) { inst = kv[1]; break; }
        if (kv[0] == empty) return 0;
    }
    if (inst >= 65536u) return 0;
    for (uint32_t s = 0; s < 5; s++)
    {
        uintptr_t r = (uintptr_t)slots + (uintptr_t)inst * 0x1D0u + s * 0x50u; uint32_t e = 0;
        if (!Rd(r, &e, 4)) return 0;
        if (e == item) return Rd(r + 8, t, 12) && Plausible(t);
    }
    return 0;
}
/* the nearest surface along a ray: static bodies (ground, rocks, buildings) from `from`, everything else from `skip` metres on (not you) */
static float g_aimNrm[3] = {0, 0, 1};       /* revision 12-17: the surface the dot is on (its normal; straight up when unknown) */
/* 0.5.5: what the dot is on: 1 a body that is not the static world (an enemy, a friend, a prop) and the hit's unit */
static int g_aimDyn, g_rayDyn; static uint32_t g_aimUnit, g_rayUnit;
/* 0.5.6 (play 12-17: two presses on an Alpha Commander never locked: the pointer's line from the hand passed beside the bug the
 * crosshair was on): the lock takes the pointer's hit when it is on a moving body, else the crosshair's own (camera ray) hit; the point
 * on that body is g_aimLockP (the dot stays where the pointer's line ends) */
static float g_aimLockP[3]; static int g_aimLockCam;
static int AimRay(const uint32_t q[2], const float from[3], const float dir[3], float len, float skip, float p[3], float n[3])
{
    AimHit h; float bestD = 1e9f; int got = 0;
    n[0] = n[1] = 0; n[2] = 1; g_rayDyn = 0; g_rayUnit = 0;
    if (q[0] && AimCast(q[0], from, dir, len, &h)) { memcpy(p, h.pos, 12); memcpy(n, h.normal, 12); bestD = h.distance; got = 1; }
    float s2[3] = {from[0] + dir[0] * skip, from[1] + dir[1] * skip, from[2] + dir[2] * skip};
    if (q[1] && len > skip && AimCast(q[1], s2, dir, len - skip, &h) && h.distance + skip < bestD) { memcpy(p, h.pos, 12); memcpy(n, h.normal, 12); got = 1; g_rayDyn = 1; g_rayUnit = h.unit; }
    if (!got) for (int k = 0; k < 3; k++) p[k] = from[k] + dir[k] * len;
    float l = Len3(n); if (!Finite(n, 3) || !(l > 0.5f && l < 1.5f)) { n[0] = n[1] = 0; n[2] = 1; }
    return got;
}
/* The crosshair's point: 1 a surface was hit (p), 0 nothing within range (the sky), -1 our aim does not read (use the game's laser). */
static int AimOwn(uint32_t me, uint32_t pointer, float p[3])
{
    const HfApi* hf = HF_API(g_mod); float pw[16], best = 1e9f; void* cam = NULL; float cw[16];
    if (g_own.state != 1 || !EntityNodeWorld(pointer, 10, pw)) return -1;
    LONG n = g_aimCamN; if (n > AIM_CAMS) n = AIM_CAMS;
    for (LONG i = 0; i < n; i++)                                    /* the camera nearest the pointer */
    {
        float w[16]; if (!AimCamWorld(g_aimCams[i], w)) continue;
        float d = sqrtf((w[12] - pw[12]) * (w[12] - pw[12]) + (w[13] - pw[13]) * (w[13] - pw[13]) + (w[14] - pw[14]) * (w[14] - pw[14]));
        if (d < best) { best = d; cam = g_aimCams[i]; memcpy(cw, w, 64); }
    }
    if (cam == NULL || best > AIM_CAM_NEAR)
    {
        if (g_own.lines < 20 && g_own.cam != (void*)1) { g_own.lines++; g_own.cam = (void*)1; hf->log(g_mod, "aim: no camera near the pointer (%ld seen, the nearest %.1f m): the game's laser aims", (long)n, (double)(cam ? best : -1.0f)); }
        return -1;
    }
    /* the camera's forward axis (review 12-16: not from the pointer's nose, which hangs down in hand and could match the camera's down
     * axis): the axis that points from the camera at the pointer, within 50 degrees, the same one for 10 frames in a row. Until then
     * the engine's +y (Stingray's cameras look along +y). */
    if (!g_own.learned)
    {
        float to[3] = {pw[12] - cw[12], pw[13] - cw[13], pw[14] - cw[14]}, tl = sqrtf(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
        int ax = -1; float bestd = 0.64f, sg = 1.0f;
        for (int a = 0; tl > 0.3f && a < 3; a++)
        {
            float l = sqrtf(cw[4 * a] * cw[4 * a] + cw[4 * a + 1] * cw[4 * a + 1] + cw[4 * a + 2] * cw[4 * a + 2]);
            float d = (cw[4 * a] * to[0] + cw[4 * a + 1] * to[1] + cw[4 * a + 2] * to[2]) / (l * tl);
            if (fabsf(d) > bestd) { bestd = fabsf(d); ax = a; sg = d < 0 ? -1.0f : 1.0f; }
        }
        if (ax >= 0 && ax == g_own.candAxis && sg == g_own.candSign) g_own.candN++;
        else { g_own.candAxis = ax; g_own.candSign = sg; g_own.candN = ax >= 0; }
        if (g_own.candN >= 10)
        {
            g_own.axis = ax; g_own.sign = sg; g_own.learned = 1;
            hf->log(g_mod, "aim: the camera looks along its %c%c axis (it points at the pointer, %.0f deg off, 10 frames in a row)%s", sg < 0 ? '-' : '+', "xyz"[ax],
                (double)(acosf(bestd) * 57.29578f), ax == 1 && sg > 0 ? "" : " <- NOT the engine's +y");
        }
        else if (g_own.sign == 0) { g_own.axis = 1; g_own.sign = 1.0f; }
    }
    if (cam != g_own.cam) { g_own.cam = cam; if (g_own.lines < 20) { g_own.lines++; hf->log(g_mod, "aim: the camera %p, %.1f m from the pointer, aims", cam, (double)best); } }
    float f[3], fl; int a = g_own.axis;
    for (int k = 0; k < 3; k++) f[k] = cw[4 * a + k] * g_own.sign;
    fl = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); if (!(fl > 1e-3f)) return -1;
    for (int k = 0; k < 3; k++) f[k] /= fl;
    /* review 12-17: the camera ray used to START 1 m past the pointer (~4 m out): aimed steeply down, that start was under the ground and
     * the ray went through it from below, marking far beyond. Now static bodies are cast from the camera itself, the rest (you) skipped. */
    float t0 = (pw[12] - cw[12]) * f[0] + (pw[13] - cw[13]) * f[1] + (pw[14] - cw[14]) * f[2];
    t0 = (t0 > 0 ? t0 : 0) + 1.0f;
    float from[3] = {cw[12] + f[0] * 0.3f, cw[13] + f[1] * 0.3f, cw[14] + f[2] * 0.3f}, camP[3], camN[3];
    uint32_t q[2] = {AimQuery(0x793A5F0u, 3u, 0x393D9518u), AimQuery(0x793A588u, 5u, 0x2315515Du)};
    if (!q[0] && !q[1]) return -1;
    int camGot = AimRay(q, from, f, MS_AIM_RANGE, t0, camP, camN), camDyn = g_rayDyn; uint32_t camUnit = g_rayUnit;
    /* 0.5.0: the Solo Silo's way: from the pointer's laser node toward the Helldiver's own aim point */
    float gt[3], o[3] = {pw[12], pw[13], pw[14]}, d[3], dl;
    for (int k = 0; k < 3; k++) d[k] = 0;
    int game = MS_GAME_AIM && AimGamePoint(me, pointer, gt);
    if (game) { for (int k = 0; k < 3; k++) d[k] = gt[k] - o[k]; dl = Len3(d); game = dl > 0.5f && dl < MS_AIM_RANGE + 100.0f; if (game) for (int k = 0; k < 3; k++) d[k] /= dl; }
    if (game && d[0] * f[0] + d[1] * f[1] + d[2] * f[2] < 0.5f) game = 0;       /* over 60 deg off the view: not trusted */
    { static int was = -1, said; if (game != was && said++ < 20) { hf->log(g_mod, "aim: %s", game ? "the Helldiver's own aim point (the Solo Silo's laser way)" : "the camera ray (the game's aim point does not read here)"); was = game; } }
    if (!game) { memcpy(p, camP, 12); memcpy(g_aimNrm, camN, 12); g_aimDyn = camDyn; g_aimUnit = camUnit; memcpy(g_aimLockP, camP, 12); g_aimLockCam = 0; return camGot; }
    float o2[3] = {o[0] + d[0] * 0.3f, o[1] + d[1] * 0.3f, o[2] + d[2] * 0.3f}, gp[3], gn[3];
    int got = AimRay(q, o2, d, MS_AIM_RANGE, 1.0f, gp, gn), gDyn = g_rayDyn; uint32_t gUnit = g_rayUnit;           /* you and your arms are not the dot */
    /* review 0.5.1 (play 12-17: 4 presses where the pointer's ray stopped on grass / your own side 3.5-6.5 m out while the crosshair
     * was 10-23 m away; with no range lock that is a missile at your feet): a dot well short of the aim point is the pointer's line
     * blocked near you: the crosshair's own point instead */
    int blocked = got && Dist3(o, gp) < Dist3(o, gt) - MS_AIM_BLOCKED && Dist3(gp, gt) > MS_AIM_BLOCKED;
    { static int said; if (blocked && said++ < 12) hf->log(g_mod, "aim: the pointer's line is blocked %.1f m out (the aim point is %.1f m): the crosshair's point instead", (double)Dist3(o, gp), (double)Dist3(o, gt)); }
    if (blocked) { if (camGot) { memcpy(gp, camP, 12); memcpy(gn, camN, 12); gDyn = camDyn; gUnit = camUnit; } else { memcpy(gp, gt, 12); gn[0] = gn[1] = 0; gn[2] = 1; gDyn = 0; gUnit = 0; } }
    { static ULONGLONG at; static int said; ULONGLONG now = GetTickCount64();
      if (said < 30 && now - at > 1500) { at = now; said++; hf->log(g_mod, "aim: game aim point (%.1f, %.1f, %.1f) %.1f m out; laser dot (%.1f, %.1f, %.1f)%s; the camera ray's (%.1f, %.1f, %.1f), %.1f m from the dot",
          (double)gt[0], (double)gt[1], (double)gt[2], (double)Dist3(gt, o), (double)gp[0], (double)gp[1], (double)gp[2], got ? "" : " (nothing hit)", (double)camP[0], (double)camP[1], (double)camP[2], (double)Dist3(gp, camP));
          if (said <= 6) hf->log(g_mod, "aim: the dot's surface faces (%.2f, %.2f, %.2f)", (double)gn[0], (double)gn[1], (double)gn[2]); } }
    memcpy(p, gp, 12); memcpy(g_aimNrm, gn, 12); g_aimDyn = gDyn; g_aimUnit = gUnit; memcpy(g_aimLockP, gp, 12); g_aimLockCam = 0;
    if (!gDyn && camGot && camDyn) { g_aimDyn = 1; g_aimUnit = camUnit; memcpy(g_aimLockP, camP, 12); g_aimLockCam = 1; }   /* 0.5.6: the crosshair is on it */
    return got;
}
#endif
