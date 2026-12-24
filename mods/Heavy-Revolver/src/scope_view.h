/* P-3 Triumvir: looking through the scope in first person (0.3.3).
 * The game sets its aim view from two numbers of the gun: the zoom (game.dll+0x759B10; the field of view is divided by it) and the distance from the eye
 * to the sight's aim point (game.dll+0x1278CC0, worked out once per aim: offset + lens size / (tan(half the view) * share of the screen); kept at +0x90 of
 * the aim camera). Both are the Senator's, a gun without a scope: no zoom at all in the 12-23 plays, and an eye set for iron sights.
 * Only a gun with OUR scope on it: 4x where the game says 1x, and the eye where the window fills RV_SCOPE_FILL of the screen's height, at any view setting.
 * The scope is known by where it hangs (its attach_offset joint), so the Fin sight and every other gun keep the game's numbers. */
#ifndef RV_SCOPE_VIEW_H
#define RV_SCOPE_VIEW_H
#include <math.h>
#include "sights.h"
#define SV_ZOOM 0x759B10u                 /* (manager, weapon) -> zoom */
#define SV_ZOOM_PIN "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 3B 15 FB A0 D2 02 8B DA 4C 8B 0D B2 D1 BC 02 74 3C"
#define SV_EYE 0x1278CC0u                 /* (cameras of a player, aim camera or NULL = the newest): sets its eye distance */
#define SV_EYE_PIN "40 55 48 81 EC 30 01 00 00 48 8B 05 40 33 3C 01 48 33 C4 48 89 84 24 D0 00 00 00 48 8B EA 48 85"
#define SV_GAME 0x3326340u                /* +0xAC408: the view setting, degrees up and down */
#define SV_VIEW 0xAC408u
#define SV_CUSTOM 0x3326A38u              /* the worn parts: map +0x278, rows of 0x80 at +0x2A0, the sight's unit +8 */
#define SV_AVATAR 0x3326D20u              /* the players: map +0xF8; rows of 0x1B8, +0x546C1C: how much of the near blur is left */
#define SV_OFFSET_NODE 0x90812728u        /* attach_offset */
typedef float (*SvZoom)(void* manager, uint32_t weapon);
typedef void (*SvEye)(uint8_t* cameras, uint8_t* camera);
typedef const float* (*SvLocal)(uint32_t unit, int node);
static struct { SvZoom zoom; SvEye eye; int active, zooms, eyes, frames, told; uint8_t* camera; } sv;

static int64_t SvFind(uintptr_t map, uint32_t key)
{
    struct { uint64_t buckets; uint32_t size, empty, multiplier; } m;
    if (!StRd(map, &m, 20) || m.size == 0 || m.size > (1u << 20) || (m.size & (m.size - 1)) != 0 || key == m.empty) return -1;
    for (uint32_t i = 0; i < m.size && i < 512; i++)
    {
        uint32_t pair[2]; if (!StRd((uintptr_t)m.buckets + 8u * (size_t)((i + m.multiplier * key) & (m.size - 1)), pair, 8) || pair[0] == m.empty) return -1;
        if (pair[0] == key) return pair[1] < (1u << 20) ? (int64_t)pair[1] : -1;
    }
    return -1;
}
/* Our scope sits on this gun. */
static int SvScope(uint32_t weapon)
{
    static const float hang[3] = RV_SCOPE_HANG; uint64_t custom = 0, rows = 0, engine = 0, table = 0, f = 0; uint32_t unit = 0; SrEngine e; float p[3];
    if (weapon == 0 || weapon == 0xFFFFFFFFu || !StRd(st.game + SV_CUSTOM, &custom, 8) || custom < 0x10000) return 0;
    int64_t row = SvFind((uintptr_t)custom + 0x278, weapon);
    if (row < 0 || !StRd((uintptr_t)custom + 0x2A0, &rows, 8) || !StRd((uintptr_t)rows + (uint64_t)row * 0x80 + 8, &unit, 4) || unit == 0 || unit == 0xFFFFFFFFu) return 0;
    if (!SrEngineOf(st.hf, st.game, &e) || !e.has(unit, SV_OFFSET_NODE)) return 0;
    if (!StRd(st.game + SR_ENGINE, &engine, 8) || !StRd((uintptr_t)engine + 0x18, &table, 8) || !StRd((uintptr_t)table, &f, 8) || f < 0x10000) return 0;
    if (!StRd((uintptr_t)((SvLocal)(uintptr_t)f)(unit, e.index(unit, SV_OFFSET_NODE)), p, 12)) return 0;
    return fabsf(p[0] - hang[0]) < 0.0005f && fabsf(p[1] - hang[1]) < 0.0005f && fabsf(p[2] - hang[2]) < 0.0005f;
}
/* From the eye to the reticle, for the window to fill our share of the screen's height; 0: the setting makes no sense. */
static float SvDistance(float view, float zoom)
{
    if (!(view > 20.0f && view < 150.0f) || !(zoom >= 1.0f && zoom < 20.0f)) return 0.0f;
    float d = RV_SCOPE_WINDOW / (tanf(view / zoom * 0.5f * 0.0174532925f) * RV_SCOPE_FILL);
    return d < 0.06f ? 0.06f : d > 0.40f ? 0.40f : d;
}
static float SvZoomHook(void* manager, uint32_t weapon)
{
    float z = sv.zoom(manager, weapon);
    if (z > 1.01f || !SvScope(weapon)) return z;
    if (sv.zooms++ == 0) st.hf->log(st.mod, "scope view: gun %u: the game's zoom %.2f -> %.1f", weapon, (double)z, (double)RV_SCOPE_ZOOM);
    if (sv.camera != NULL && sv.told < 10 && ++sv.frames == 60)          /* asked every frame of an aim: what the picture really does, half a second in */
    {
        float angle = 0.0f, eye = 0.0f; uint8_t busy = 0;
        uint16_t kind = 0; uint32_t gun = 0;                       /* the game moves its cameras about: only if it is still this gun's */
        if (StRd((uintptr_t)sv.camera, &kind, 2) && kind == 6 && StRd((uintptr_t)sv.camera + 8, &gun, 4) && gun == weapon && StRd((uintptr_t)sv.camera + 0x84, &angle, 4) && StRd((uintptr_t)sv.camera + 0x90, &eye, 4) && StRd((uintptr_t)sv.camera + 0x8F, &busy, 1)) st.hf->log(st.mod, "scope view: in the aim: the picture is %.1f degrees high, eye %.3f m, %s", (double)angle * 57.29578, (double)eye, busy ? "the gun is busy (no zoom)" : "free");
        sv.told++; sv.camera = NULL;
    }
    return RV_SCOPE_ZOOM;
}
static void SvEyeHook(uint8_t* cameras, uint8_t* camera)
{
    sv.eye(cameras, camera);
    if (cameras == NULL) return;
    if (camera == NULL)
    {
        uint32_t ends[2]; if (!StRd((uintptr_t)cameras + 0x1F8, ends, 8)) return;
        camera = ends[0] == ends[1] ? cameras + 0x1F00 : cameras + 0x200 + (size_t)((ends[1] - 1u) & 0x1Fu) * 0xE8u;
    }
    uint16_t kind = 0; uint32_t who[2]; uint64_t game = 0, avatar = 0; float view = 0.0f, was = 0.0f;
    if (!StRd((uintptr_t)camera, &kind, 2) || kind != 6 || !StRd((uintptr_t)camera + 4, who, 8) || !SvScope(who[1])) return;
    if (!StRd(st.game + SV_GAME, &game, 8) || !StRd((uintptr_t)game + SV_VIEW, &view, 4) || !StRd((uintptr_t)camera + 0x90, &was, 4)) return;
    float zoom = SvZoomHook(NULL, who[1]), d = SvDistance(view, zoom); if (d <= 0.0f) return;
    int ok = st.hf->write((uintptr_t)camera + 0x90, &d, 4) == 0; sv.camera = camera; sv.frames = 0;
    /* the game softens what is close to the eye, less the closer the sight is: its own rule, for our distance */
    int64_t row = StRd(st.game + SV_AVATAR, &avatar, 8) ? SvFind((uintptr_t)avatar + 0xF8, who[0]) : -1; float near_ = 0.0f, t = (d - 0.25f) / -0.15f;
    t = 1.0f - 0.8f * (t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t);
    uintptr_t blur = (uintptr_t)avatar + 0x546C1Cu + (uintptr_t)(row < 0 ? 0 : row) * 0x1B8u;
    if (row >= 0 && StRd(blur, &near_, 4) && near_ >= 0.0f && near_ <= 1.0f) st.hf->write(blur, &t, 4);
    if (sv.eyes++ < 6) st.hf->log(st.mod, "scope view: view setting %.1f, zoom %.2f, eye to reticle %.3f -> %.3f m, near blur %.2f -> %.2f%s", (double)view, (double)zoom, (double)was, (double)d, (double)near_, (double)t, ok ? "" : " (REFUSED)");
}
/* After StInstall. */
static void SvInstall(void)
{
    const HfApi* hf = st.hf; const char* why = NULL; if (st.game == 0 || sv.active) return;
    if (!hf->code_matches(st.game + SV_ZOOM, SV_ZOOM_PIN) || !hf->code_matches(st.game + SV_EYE, SV_EYE_PIN)) why = "the aim view's code is not the known one";
    if (!why && hf->hook(st.mod, st.game + SV_ZOOM, (void*)SvZoomHook, (void**)&sv.zoom) != 0) why = "the zoom hook was refused";
    if (!why && hf->hook(st.mod, st.game + SV_EYE, (void*)SvEyeHook, (void**)&sv.eye) != 0) why = "the eye hook was refused (the zoom stays on)";
    sv.active = !why; hf->log(st.mod, "scope view: %s%s", why ? "the game's own: " : "4x, eye far enough back to see the hammer", why ? why : "");
}
#endif
