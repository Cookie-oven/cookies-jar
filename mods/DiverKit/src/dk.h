/* DiverKit for HellForge: what every translated module shares (beyond tm.h / tm_mod.h / dk_modules.h).
 *
 * The original is one LuaJIT script (mods/codex/loadouts, DiverKit Alpha 8.14.31): modules written as
 * `local Name=(function() ... return M end)()` plus top-level helpers. Each module becomes dk_<group>_*.c with its
 * functions named DK_<Module>_<function> (dk_modules.h). See PORTING-DK.md. */
#ifndef DK_H
#define DK_H
#include "tm_mod.h"
#include "tm_data.h"
#include "tm_gui.h"
#include "dk_modules.h"

#define DK_MODULE "mods/codex/loadouts"
#define DK_LOG_NAME "DiverKit.log"
#define DK_BUILD "diverkit-alpha8.14.31-transmog-compatibility-20261015"
#define DK_TITLE "DiverKit Alpha 8.14.31 - Transmog Compatibility Fix"

/* ---- embedded data (dk_gen_data.c, dk_support.c) -------------------------------------------------------------------- */
/* JSON texts the original decoded at load: "Locales", "FactionIcons", "MinistryIcon", "DefenseIcon", "CompatSpec",
 * "SkinPreviewsSpec". dk_json_data(name) is JSON.decode(text), decoded once (shared: treat it as read-only, as the
 * original's module-level tables were). */
tv dk_text(const char* name);
tv dk_json_data(const char* name);
/* Lua table literals: "ResourceIcons" (with JSON.array marks), "GameIcons", "PreviewBindingProof"; parsed once. */
tv dk_data(const char* name);

/* ---- JSON (dk_support_json.c) ------------------------------------------------------------------------------------- */
tv dk_json_null(void);                    /* JSON.null: one unique table */
int dk_is_null(tv v);                     /* v == JSON.null */
tv dk_json_array(tv t);                   /* JSON.array(t) (t nil: a new table); returns t */
int dk_is_array(tv t);                    /* JSON.is_array(t) */
tv dk_json_table(void);                   /* the JSON module as a table {null, array, is_array, encode, decode} */
tv dk_json_encode(tv v);                  /* JSON.encode (raises as the original) */
tv dk_json_decode(tv text);               /* JSON.decode (raises as the original) */

/* ---- module tables ------------------------------------------------------------------------------------------------ */
/* HD2 Transmog inspects and wraps DiverKit's Model and Apply (Model.validate_snapshot, copy_snapshot, compose,
 * Apply.new) by replacing fields of these tables, as it replaced fields of the Lua module tables. So every call the
 * original made through those table fields goes through the table here too: */
tv dk_model_table(void);                  /* Model's M (dk_model.c) */
tv dk_apply_table(void);                  /* Apply's M (dk_apply.c) */
#define DK_MODEL_FN(name) tm_gets(dk_model_table(), (name))
#define DK_APPLY_FN(name) tm_gets(dk_apply_table(), (name))
/* Model.copy_snapshot(s) etc. through the table: DK_CALLT(dk_model_table(), "copy_snapshot", s) */
#define DK_CALLT(table, name, ...) tm_call1(tm_gets((table), (name)), NARGS(__VA_ARGS__), A(__VA_ARGS__))

/* ---- the top-level helpers (original lines 2-99; dk_support.c) ------------------------------------------------------ */
tv dk_safe_tostring(tv value);            /* safe_tostring: tostring, or '<tostring failed>' */
/* A log file (the original's loader.open_log(LOG_NAME) handle): write_line/log_value append "key=value\n" and flush.
 * NIL is "no file" (the original's nil file): the calls do nothing. */
tv dk_open_log(const char* directory);    /* DiverKit.log in directory (UTF-8), or NIL */
void dk_write_line(tv file, tv line);
void dk_log_value(tv file, const char* key, tv value);
void dk_close_log(tv file);
tv dk_pointer_text(tv pointer);           /* pointer_text: '<nil>' or '0x%X' */

/* read_api(ffi, kernel): the original's memory reader. Addresses are Lua numbers here (the original's uint8_t* cdata;
 * every user-mode address is exact in a double). */
/* api.read(address, size) -> bytes | nil, status ('ok', 'invalid_request', 'read_failed', 'partial_read'), count, error */
int dk_read4(tv address, double size, tv* bytes, tv* status, double* count, double* error_code);
tv dk_read(tv address, double size);      /* the first result of api.read */
tv dk_pointer(tv bytes, double offset);   /* api.pointer(bytes, offset): a number in [0x10000, 0x800000000000) or nil */
tv dk_u32(tv bytes, double offset);       /* api.u32(bytes, offset): a number or nil */
tv DK_read_api(void);                     /* the api table {read, pointer, u32} of function values (same semantics) */

/* ---- the game process ----------------------------------------------------------------------------------------------- */
double dk_game_base(void);                /* GetModuleHandleA('game.dll') as a number (0 when absent) */
double dk_tick(void);                     /* kernel.GetTickCount64() */
/* A native game function called as the original's ffi.cast('<ret> (*)(<args>)', address)(...): every argument is an
 * integer, pointer or bool (Microsoft x64), passed as uint64_t; the raw 64-bit result is returned (narrow it to the
 * declared return type: (uint32_t), & 0xff for bool). Offline tests set dk_native_hook to receive every call. */
uint64_t dk_native(double fn, int n, const uint64_t* args);
#define DK_NATIVE(fn, ...) dk_native((fn), (int)(sizeof((uint64_t[]){__VA_ARGS__}) / sizeof(uint64_t)), (uint64_t[]){__VA_ARGS__})
#define DK_NATIVE0(fn) dk_native((fn), 0, NULL)
extern uint64_t (*dk_native_hook)(double fn, int n, const uint64_t* args);
/* ffi.cast('<T> *', address)[0] = value: writes n bytes of game memory. 1 ok, 0 when the address is not writable data
 * (the original would have crashed there; here the caller raises the error it raises for a failed write). */
int dk_write(double address, const void* bytes, size_t n);
static inline uint64_t dk_u64(tv number) { return (uint64_t)tm_num(number); } /* an address argument */

/* ---- HellForge content (dk_sup_compat.c) ------------------------------------------------------------------------------ */
/* HellForge differences: mods add stratagems (HellForge grows the game's stratagem tables, outside game.dll, and their
 * debug names are HellForge's identities, e.g. with '/', '.' or '-').
 *   dk_hf_stratagem_limit: 1 + the highest stratagem type a mod added (0 when none), from the loader's content list.
 *   dk_stratagem_key(context, enum, name): for a stratagem type past the game's own count, the preset key of a stratagem's debug name: the name itself when the original accepted it
 *   (^[A-Za-z_][A-Za-z0-9_]*$, at most 96 bytes); otherwise the same name with every other byte replaced by '_' (and
 *   '_' in front of a leading digit), cut to 96 bytes; nil for an empty name. Every reader of the name table uses it, so
 *   keys stay consistent between saving, randomizing and applying. */
extern double dk_hf_stratagem_limit;
/* 8.14.34: the lowest stratagem type a mod added (0 when none): the game's own count when HellForge already raised the
 * count the game reports (newer HellForge builds patch it, so stratagem_count is the limit and no difference shows) */
extern double dk_hf_stratagem_first;
tv dk_stratagem_key(tv context, double stratagem, tv name); /* only a mod-added stratagem's name is rewritten */

/* cookie.1 (2026-11-23), HellForge 0.5 difference: HellForge moves the progression's item block (its count, the 184-byte
 * records, the 24-byte index entries and what follows them) past the game state's old end for 40960 items instead of
 * 4096, and re-points every site of the game's code at the new place; the old place is never written again. The
 * resolver (dk_sup_compat.c) reads the block's place and size out of the matched signatures and checks every one of
 * their references against it, so these are the game's own values on a game that was not changed and the moved ones
 * under HellForge 0.5. Offsets from the progression manager ([game + 0x347cef8]); before the resolver published a
 * layout they are the game's own (0x1ce0, 0x1ce4, 0xb9ce4, 4096). The login state at +0xddcf8 does not move. */
double dk_cat_count_at(void);   /* the item count (u32) */
double dk_cat_records_at(void); /* the 184-byte records: +0x14 status, +0xb0 amount, +0xb4 disabled, +0xb5 revoked */
double dk_cat_index_at(void);   /* the 24-byte index entries: +0 record index, +4 offer, +8 item */
double dk_cat_capacity(void);   /* items the block has room for */

/* ---- the engine ------------------------------------------------------------------------------------------------------ */
/* The original received Stingray's Lua API as `engine` (rawget(_G, 'stingray')). In C there is none: modules keep the
 * parameter (pass NIL) and draw with tm_gui.h. Engine features the overlay cannot provide (Gui.material,
 * Material.set_*, Application.can_get, IdString64, Lua userdata) are ABSENT: code that checked for them takes the
 * original's branch for a missing feature, and code that asserted them raises the original's message. */
static inline uint32_t dk_color(double a, double r, double g, double b) { return tm_argb((int)a, (int)r, (int)g, (int)b); } /* engine.Color(a, r, g, b) */

#endif
