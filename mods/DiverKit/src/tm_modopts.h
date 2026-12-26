/* CowboyBingus's Mod Options Menu for the translated mods, on Vanilla Plus Native's MODS tab (hd2_mod_options.h).
 *
 * Once that menu is running in the process, tm_modopts_poll() (called each frame by the runtime's frame driver) sets
 * the shared global `ModOptionsMenu` the original Lua mods looked for: { api = 1, register_option(id, spec),
 * get(id), on_change(id, fn) }, with the Bingus menu's conventions (a toggle's value is a boolean, a choice's its
 * 1-based number; spec = {type='toggle'|'choice', label, mod, description, choices, default}). The translated code
 * that registered rows with it works unchanged. Without Vanilla Plus Native the global stays nil, as the original's
 * "menu not installed" case.
 *
 * The values are the mod's own: the default a mod registers is its current setting (its .ini), and after every change
 * the mod's saver (tm_modopts_saver) writes it back. */
#ifndef TM_MODOPTS_H
#define TM_MODOPTS_H
#include "tm.h"
void tm_modopts_poll(void);
/* fn() runs after a row of section `mod` (spec.mod) changed and its on_change callbacks ran */
void tm_modopts_saver(const char* mod, tv fn);
/* Rewrites `key = value` lines of an .ini (UTF-8 path) in place, keeping everything else; keys not found are added at
 * the end. Returns 1 when written. */
int tm_ini_update(const char* path, int n, const char* const* keys, const char* const* values);
#endif
