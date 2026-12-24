#ifndef PLASMA_MENU_H
#define PLASMA_MENU_H
#include <stddef.h>
#include "hellforge_mod.h"
void PlasmaMenuInit(HfMod* mod,const wchar_t* settings_override);
void PlasmaMenuTick(float dt);
int PlasmaMortarModeSet(int overcharged);
int PlasmaMortarOvercharged(void);
/* Versioned Lua bridge: accepts only a choice, never addresses or damage data. */
HF_MOD_EXPORT int plasma_mortar_menu_get(unsigned version);
HF_MOD_EXPORT int plasma_mortar_menu_set(unsigned version,unsigned choice);
HF_MOD_EXPORT int plasma_barrage_menu_get(unsigned version);
HF_MOD_EXPORT int plasma_barrage_menu_set(unsigned version,unsigned choice);
HF_MOD_EXPORT int plasma_balance_menu_get(unsigned version);
HF_MOD_EXPORT int plasma_balance_menu_set(unsigned version,unsigned choice);
#endif
