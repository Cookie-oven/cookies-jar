/* The original's data modules, parsed once (see tm_data.c):
 *   tm_data("CompatSpec")          compat_spec.lua: UI signature facts (array of {name,hex,mask,anchor,anchor_offset,extracts,optional})
 *   tm_data("CatalogCompat")       the catalog resolver's signature facts (same shape)
 *   tm_data("CatalogData")         catalog_data.lua: {source_commit, kits={[item_id]=kit}, passives={[enum]=passive}, ...}
 *   tm_data("CatalogLabels")       armor_display.lua: {strings={[loc]=text}, ...}
 *   tm_data("ArmorStatSemantics")  the stat formula recipes
 *   tm_data("PassiveIconGeometry") passive icon art {sample, icons={[hash]={palette,rectangles}}}
 * The tables are shared: treat them as read-only (copy before changing, as the original did with copy()). */
#ifndef TM_DATA_H
#define TM_DATA_H
#include "tm.h"
/* Embedded data (generated files): a table of named blobs ending with {0}. */
typedef struct { const char* name; const unsigned char* text; size_t len; } tm_blob;
tv tm_data_parse(const char* text, size_t len);   /* a Lua table literal (also DiverKit's JSON.array(...) marks) */
const tm_blob* tm_blob_find(const tm_blob* blobs, const char* name);
tv tm_data_in(const tm_blob* blobs, tv* cache, int ncache, const char* name);  /* parsed once into cache[index] */
tv tm_blob_text(const tm_blob* blobs, const char* name);                       /* the blob as a string value */
/* HD2 Transmog's data modules (its gen_data.c and tm_data_tm.c) */
tv tm_data(const char* name);
#endif
