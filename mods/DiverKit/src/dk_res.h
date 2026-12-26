/* Game resources read from the installation's data folder, for the icons the original drew through the game's Gui
 * (title, stratagem, faction and player-card art). The game keeps its archives in DirectStorage containers
 * (bundles.nxa: the index of every archive, bundles.NN.nxa: LZ4 chunks); mods add plain `<archive>.patch_<n>` files.
 * Only textures and materials are indexed. Nothing here touches the game's memory or files: the folder is read only.
 *
 * dk_res_start() builds the index on a background thread (or loads it from the cache file); until it is ready every
 * lookup answers "absent", as engine.Application.can_get did for a resource not yet loaded. */
#ifndef DK_RES_H
#define DK_RES_H
#include <stddef.h>
#include <stdint.h>

#define DK_RES_TEXTURE 0xcd4238c6a0c69e32ull
#define DK_RES_MATERIAL 0xeac0b497876adedfull

/* data_dir: the game's data folder (UTF-8); cache: a file the index may be saved in (NULL: none). log: optional. */
void dk_res_start(const char* data_dir, const char* cache, void (*log)(const char* line));
const char* dk_res_status(void);        /* a report line once ready ("" before) */
int dk_res_ready(void);                     /* 1 once the index is usable, -1 failed, 0 building */
unsigned dk_res_generation(void);           /* changes when the index becomes ready */
int dk_res_has(uint64_t type, uint64_t name);
/* A material's texture in a slot (thin hash, the high 32 bits of the slot name's hash); slot 0: the first. 0: none. */
uint64_t dk_res_material_texture(uint64_t material, uint32_t slot);

/* A texture's pixels (RGBA8, top-down rows), at the smallest mip level whose region [u0,u1]x[v0,v1] (0..1, top-down)
 * still spans `min_px` pixels on both sides (or the largest level). Returns malloc'd pixels, NULL on failure.
 * *channels: 1 for single-channel formats (BC4, R8), 2 for BC5, 4 otherwise; *alpha: the format has an alpha channel. */
uint8_t* dk_res_texture_rgba(uint64_t name, double u0, double v0, double u1, double v1, int min_px, int* w, int* h,
                             int* channels, int* alpha);

extern char dk_res_last_format[128];       /* the last texture's format (diagnostics) */
/* Exposed for tests. */
int dk_lz4_block(const uint8_t* src, size_t n, uint8_t* dst, size_t cap);
uint64_t dk_res_hex(const char* hex);       /* "c0f3797849262087" -> 0xc0f3797849262087 (0 if not 16 hex digits) */
#endif
