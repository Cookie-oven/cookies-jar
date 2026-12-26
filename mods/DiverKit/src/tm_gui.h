/* The screen GUI the original drew with Stingray's Lua Gui (World.create_screen_gui, Gui.rect/text/text_extents/
 * bitmap, Gui.resolution). HellForge mods have no Lua Gui, so the same retained GUIs are drawn by this module into a
 * transparent, click-through window laid over the game's window (as Vehicle Self-Destruct's HellForge port does).
 *
 * Coordinates are the original's: Gui units with the origin at the BOTTOM-LEFT of the game's viewport, x right, y up;
 * Gui.resolution is the game window's client size, so one unit is one client pixel. `layer` orders primitives (higher
 * draws on top) across every GUI. Colours are 0xAARRGGBB (the original's engine.Color(a, r, g, b)).
 *
 * Text is drawn in the game's own typeface (FS Sinclair, read from the HellForge editor's folder in the installation)
 * or, when that is missing, a Windows font. `size` is the font's pixel height as passed to Gui.text. The position is
 * the text's baseline start, as Stingray's; text_extents returns the ink box relative to that position.
 *
 * Game materials and textures (armor thumbnails, a material-bound icon) cannot be drawn outside the game's renderer:
 * tm_gui_bitmap refuses them (returns 0), and the original's callers already treat a refused image as unavailable.
 * Passive icons are drawn from the original's own sampled art (PassiveIconDraw) as rectangles.
 *
 * Everything here runs on the game thread except the window, which has its own thread and receives a copy of the
 * primitives at tm_gui_present(). */
#ifndef TM_GUI_H
#define TM_GUI_H
#include "tm.h"

static inline uint32_t tm_argb(int a, int r, int g, int b)
{
    return ((uint32_t)(a & 255) << 24) | ((uint32_t)(r & 255) << 16) | ((uint32_t)(g & 255) << 8) | (uint32_t)(b & 255);
}

/* World.create_screen_gui(world, 'scale', 1, 1): a new, empty retained GUI (a handle value). */
tv tm_gui_create(void);
/* World.destroy_gui: removes its primitives from the screen. A destroyed handle ignores later calls. */
void tm_gui_destroy(tv gui);
int tm_gui_alive(tv gui);
/* Gui.rect(gui, Vector3(x, y, layer), Vector2(w, h), color) */
void tm_gui_rect(tv gui, double x, double y, double layer, double w, double h, uint32_t argb);
/* Gui.text(gui, text, font, size, material, Vector3(x, y, layer), color); text is UTF-8 */
void tm_gui_text(tv gui, tv text, double size, double x, double y, double layer, uint32_t argb);
/* Gui.text_extents(gui, text, font, size) -> min, max (relative to the text's position) */
void tm_gui_text_extents(tv text, double size, double* min_x, double* min_y, double* max_x, double* max_y);
/* Gui.triangle(gui, Vector3(x1, 0, y1), Vector3(x2, 0, y2), Vector3(x3, 0, y3), layer, color) (DiverKit's art) */
void tm_gui_triangle(tv gui, double x1, double y1, double x2, double y2, double x3, double y3, double layer, uint32_t argb);
/* Gui.bitmap / bitmap_uv of a game material: unavailable here, returns 0. */
int tm_gui_bitmap(tv gui, tv material, double x, double y, double layer, double w, double h, uint32_t argb);
/* A picture made by a mod (a game texture it decoded): premultiplied BGRA, top-down rows. Images live for the process
 * (frames keep pointers to them), so callers cache and reuse them. */
typedef struct tm_image { int w, h; uint32_t px[]; } tm_image;
tm_image* tm_image_new(int w, int h);    /* zeroed (transparent); NULL when too big or out of memory */
void tm_image_free(tm_image* img);       /* only an image never passed to tm_gui_image */
/* Gui.bitmap of a picture: drawn scaled into the rectangle, tinted by argb. 0 when the overlay in use can't draw
 * pictures (an older mod's overlay). */
int tm_gui_image(tv gui, const tm_image* img, double x, double y, double layer, double w, double h, uint32_t argb);
/* Gui.resolution(): the game window's client size (0, 0 when the window is unknown). */
void tm_gui_resolution(double* w, double* h);

/* Host side (tm_main.c): start/stop the overlay window, and hand it this frame's GUIs after a frame. */
void tm_gui_start(const char* font_folder);
void tm_gui_present(void);
void tm_gui_stop(void);
int tm_gui_provider(void);               /* this DLL's overlay draws every mod's GUIs */

/* Offline: render every live GUI into pixels (BGRA, premultiplied alpha, top-down rows); returns the primitive count. */
int ui_gui_render(uint32_t* pixels, int w, int h);
void ui_gui_reset(void);                 /* destroy every GUI (tests) */
extern char ui_gui_font_path[1024];      /* the font in use */
/* Test hooks: a fixed Gui.resolution, a replaced text measurement, and a trace of every rect/text/triangle call
 * (type 1 rect, 2 text, 3 triangle, 4 image: x, y = first corner, w, h = second corner). */
typedef void (*ui_resolution_fn)(double* w, double* h);
extern ui_resolution_fn ui_test_resolution;
typedef double (*ui_text_measure_fn)(const char* text, int len, double size);
extern ui_text_measure_fn ui_text_measure;
typedef void (*ui_gui_trace_fn)(int type, double x, double y, double layer, double w, double h, double size, uint32_t argb,
                                const char* text, int len);
extern ui_gui_trace_fn ui_gui_trace;

#endif
