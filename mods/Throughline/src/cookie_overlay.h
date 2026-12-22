/* Cookie Overlay (cookie.overlay): a small drawing API other HellForge mods use to put shapes and text over the game.
 * Copy this header into a mod's src/. The overlay is optional: find it at run time and do without it when it is off.
 *
 *     HMODULE m = GetModuleHandleA("cookie_overlay.dll");
 *     CoGetApi get = m ? (CoGetApi)(void*)GetProcAddress(m, "cookie_overlay_api") : NULL;
 *     const CoApi* co = get ? get() : NULL;
 *     if (co && co->version >= 1 && co->size >= sizeof(CoApi)) co->set_layer("mymod", shapes, count);
 *
 * Shapes are in the game's back-buffer pixels, (0, 0) top left. A layer keeps showing until its owner replaces it, so
 * set it again only when it changes, and clear it (count 0) when it should go. Every function is safe from any thread. */
#ifndef COOKIE_OVERLAY_H
#define COOKIE_OVERLAY_H
#include <stdint.h>

#define COOKIE_OVERLAY_VERSION 2
#define CO_MAX_SHAPES 512   /* per layer */
#define CO_TEXT_MAX 64

enum
{
    CO_RECT = 1,      /* filled rectangle x, y, w, h */
    CO_TRIANGLE = 2,  /* filled triangle (x, y) (x2, y2) (x3, y3) */
    CO_TEXT = 3,      /* text in the box x, y, w, h; size = pixel height; flags below */
};
#define CO_CENTER_X 1u  /* centred across w (else from x) */
#define CO_CENTER_Y 2u  /* centred in h (else from y) */
#define CO_FIT 4u       /* shrunk to fit in w */

typedef struct CoShape
{
    uint32_t kind;
    uint32_t color;   /* 0xAARRGGBB */
    uint32_t flags;
    float x, y, w, h;
    float x2, y2, x3, y3;
    float size;
    char text[CO_TEXT_MAX];
} CoShape;

typedef struct CoApi
{
    uint32_t version; /* COOKIE_OVERLAY_VERSION */
    uint32_t size;    /* sizeof(CoApi) of the overlay */
    /* Replaces the owner's layer (owner: up to 47 characters). count 0 clears it. 0 done, 1 refused (too many shapes or
     * layers, or the overlay is off). */
    int (*set_layer)(const char* owner, const CoShape* shapes, uint32_t count);
    /* The game's back-buffer size in pixels: 1 and filled once the overlay has seen a frame, else 0. */
    int (*screen)(float* width, float* height);
    /* 1 while the overlay can draw, 0 when it is off (failed or not hooked). */
    int (*ready)(void);
    /* Version 2 (1.1.0; check size >= offsetof(CoApi, captures) + sizeof(void*)): a screenshot of the next frame the game
     * presents (its HUD in, overlay layers out), written as shot-NNN-<tag>.jpg into the session's logs folder. tag: up to
     * 47 characters, anything not a letter, digit, - + . becomes _. 0 asked, 1 refused (one in flight already, the
     * session's 400 used, or the overlay off). The log says when it is written. */
    int (*capture)(const char* tag);
    int (*captures)(void);   /* shots written so far this session */
} CoApi;

typedef const CoApi* (*CoGetApi)(void);

#endif
