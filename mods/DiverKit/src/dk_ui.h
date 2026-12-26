/* The ui group's extra declarations (Icons, Panel; dk_ui_icons.c, dk_ui_panel.c). */
#ifndef DK_UI_H
#define DK_UI_H
#include "dk.h"
#include "dk_sup.h"

/* Icons.draw for C callers: position (x, y, layer z) and size (w, h) as the original's Vector3/Vector2. Raises the
 * original's errors (unknown resource icon, material unavailable). DK_Icons_draw takes position/size as tables
 * {x=, y=, z=} / {x=, y=} (or arrays {x, y, z}), the way the original took Vector3/Vector2. */
void dk_icons_draw(tv gui, tv icon, double x, double y, double z, double w, double h, uint32_t color);
tv dk_icons_factions(void);              /* Icons.factions */
#define DK_ICONS_MATERIAL "c0f3797849262087" /* Icons.material */

/* engine.Application.can_get(kind, IdString64.from_hex(hash)) for Icons.read. The overlay cannot load game
 * resources, so it answers false (NULL hook); offline tests set it to exercise the original's other paths. */
extern int (*dk_ui_can_get)(const char* kind, const char* hash);
extern int dk_ui_pop; /* stronger fills, outlines and text shadows over the game (dk_ui_panel.c) */
/* available(kind, hash): the hook when set, else the game-archive index (dk_res.h) */
int dk_icons_available(const char* kind, const char* hash);

#endif
