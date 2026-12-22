/* SEAF Artillery Loadout (cookie.seaf-artillery-loadout): tuning. */
#pragma once

#define SEAF_LOOK_SECONDS 0.25f   /* how often the artillery's racks are read */
/* Where the strip is drawn, as shares of the screen: its centre across, its top down. Top centre, under the compass. */
#define SEAF_CENTER_X 0.5f
#define SEAF_TOP_Y 0.105f
#define SEAF_BOX 18.0f            /* a shell's square, pixels at 1080p (scaled with the screen height) */
#define SEAF_GAP 5.0f
#define SEAF_TEXT 15.0f           /* text height */
#define SEAF_SHOW_NAMES 1         /* 1: the next shell's name beside the strip */
#define SEAF_DIAG 1               /* 1: log the raw racks whenever they change (set 0 once checked in game) */
