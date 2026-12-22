/* PLAS-60 Throughline 0.1.11: looking through the sight or not (user 12-17: "crosshair still shows in first person as well the
 * purple charging ring"). The game's cameras are learnt from its own world-to-screen calls (the Hydra's 0.5.0 way, proven
 * there: the eye sits ~0.3 m from the launcher in the sight, 1 m or more in third person). A camera within TL_FP_HIDE_M of
 * our gun = the sight: the charge ring stays off. Included once by throughline.c after tl_fx.h (FxWorld, SameBuild, Rd). */
#pragma once

#define TL_CAMS 8
static HfFn_CameraWorldToScreen g_w2sNext;
static void* volatile g_cams[TL_CAMS];
static volatile LONG g_camN;

static float* TlW2SHook(float* out, void* camera, const float* position, int32_t width, int32_t s5)
{
    LONG n = g_camN; int known = 0;
    for (LONG i = 0; i < n && i < TL_CAMS; i++) if (g_cams[i] == camera) { known = 1; break; }
    if (!known && n < TL_CAMS && camera != NULL) { LONG at = InterlockedIncrement(&g_camN) - 1; if (at < TL_CAMS) g_cams[at] = camera; }
    return g_w2sNext != NULL ? g_w2sNext(out, camera, position, width, s5) : out;
}

/* a camera's world pose: +0x18 its scene graph, +0x20 its node (this build's layout; read through the loader, never raw) */
static int TlCamWorld(HfMod* mod, void* cam, float w[16])
{
    uint8_t c[0x10]; uint64_t sg, worlds = 0; int32_t node;
    if (!SameBuild(HF_API(mod)) || cam == NULL || !Rd(mod, (uintptr_t)cam + 0x18, c, sizeof c)) return 0;
    memcpy(&sg, c, 8); memcpy(&node, c + 8, 4);
    if (sg < 0x10000 || node < 0 || node > 4096 || !Rd(mod, (uintptr_t)sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !Rd(mod, (uintptr_t)worlds + (uintptr_t)node * 64u, w, 64)) return 0;
    for (int k = 0; k < 16; k++) if (!isfinite(w[k])) return 0;
    if (fabsf(w[12]) > 100000.0f || fabsf(w[13]) > 100000.0f || fabsf(w[14]) > 100000.0f) return 0;
    return 1;
}

/* 1: a game camera sits within TL_FP_HIDE_M of our gun (looking through the sight); 0: third person, or nothing readable */
static int TlInSight(HfMod* mod, uint32_t ref)
{
    static int was = -1, lines; float g[16], c[16], nearest = -1.0f;
    if (ref == 0 || !FxWorld(mod, ref, TL_BOSS, g)) return 0;
    LONG n = g_camN; if (n > TL_CAMS) n = TL_CAMS;
    for (LONG i = 0; i < n; i++)
    {
        if (!TlCamWorld(mod, g_cams[i], c)) continue;
        float dx = c[12] - g[12], dy = c[13] - g[13], dz = c[14] - g[14], l = sqrtf(dx * dx + dy * dy + dz * dz);
        if (nearest < 0.0f || l < nearest) nearest = l;
    }
    int in = nearest >= 0.0f && nearest <= TL_FP_HIDE_M;
    if (in != was && lines++ < 40) HF_API(mod)->log(mod, "view: %s (nearest camera %.2f m from the gun, %ld camera(s) known)", in ? "through the sight: no charge ring" : "third person", (double)nearest, (long)n);
    was = in;
    return in;
}

static void TlViewRegister(HfMod* mod)
{
    HF_API(mod)->log(mod, "camera hook: %s", hf_hook_CameraWorldToScreen(mod, TlW2SHook, &g_w2sNext, 0) == 0 ? "asked for (the charge ring hides in the sight)" : "refused: the ring also shows in the sight");
}
static void TlViewReset(void) { InterlockedExchange(&g_camN, 0); }   /* a new mission: the cameras are learnt afresh */
