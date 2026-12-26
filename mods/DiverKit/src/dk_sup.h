/* The sup group's extra declarations (beyond dk.h / dk_modules.h): the data modules' values, I18n's fields, C forms
 * of Compat.address/verify/readonly, and the test hooks of the Win32-backed modules. */
#ifndef DK_SUP_H
#define DK_SUP_H
#include "dk.h"

/* ---- data modules (the values the original's modules returned) ---------------------------------------------------- */
tv dk_resource_icons(void);   /* ResourceIcons: a JSON array of {id, label, kind, layers=JSON.array{...}} */
tv dk_game_icons(void);       /* GameIcons: an array of {id, label, kind, category, layers} */
tv dk_faction_icons(void);    /* FactionIcons: JSON.decode of the faction art (a JSON array) */
double dk_ministry_icon_aspect(void);          /* MinistryIcon.aspect */
double dk_ministry_icon_triangle_count(void);  /* MinistryIcon.triangle_count */
double dk_defense_icon_aspect(void);           /* DefenseIcon.aspect */
double dk_defense_icon_triangle_count(void);   /* DefenseIcon.triangle_count */

/* ---- I18n's module fields ------------------------------------------------------------------------------------------ */
tv dk_i18n_language(void);    /* I18n.language (a string) */
double dk_i18n_revision(void);/* I18n.revision */
tv dk_i18n_text(tv value);    /* I18n.text(value) */
tv dk_i18n_label(tv item);    /* I18n.label(item) */

/* ---- Compat in C ---------------------------------------------------------------------------------------------------- */
double dk_compat_address(tv context, double reference); /* Compat.address (raises 'Unresolved game address: %X') */
int dk_compat_verify(tv context);                       /* Compat.verify */
int dk_compat_readonly(tv context, double at, double size); /* Compat.readonly */

/* ---- test hooks (Linux tests; NULL on Windows means the real API) --------------------------------------------------- */
/* Pointer: the foreground-window check and cursor. Return 0 when GetForegroundWindow is ours-less (no window or not
 * this process: focused() is nil); else 1 with *api_ok (GetCursorPos/ScreenToClient/GetClientRect all succeeded),
 * the client cursor (x, y), the client size (w, h) and the left button. */
extern int (*dk_test_pointer)(int* api_ok, int* x, int* y, int* w, int* h, int* down);
/* PadHotkeys: XInputGetState(index); 0 = ERROR_SUCCESS with the state filled; -1 = no XInput library at all. */
extern int (*dk_test_xinput)(int index, int* buttons, int* lt, int* rt, int* rx, int* ry);
/* Clipboard: -1 OpenClipboard failed; 0 no CF_UNICODETEXT data; 1 data (*words, *bytes = GlobalSize). */
extern int (*dk_test_clipboard)(const uint16_t** words, size_t* bytes);

#endif
