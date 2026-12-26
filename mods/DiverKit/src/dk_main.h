/* DiverKit's main script (dk_main.c) and its HellForge entry (dk_entry.c). */
#ifndef DK_MAIN_H
#define DK_MAIN_H
#include "tm.h"
typedef struct dk_settings
{
    const char* log_directory;          /* DiverKit.log and its rotation (the session's HellForge logs folder) */
    const char* presets_log_directory;  /* the Bingus loader's log folder: presets are in <it>/../Loadouts */
} dk_settings;
int dk_main_start(const dk_settings* settings);  /* start_presets(); 0 when it failed (logged) */
tv dk_main_cells(void);                          /* start_presets' locals (tests) */
#define DK_STATE_SHIP 3
#endif
