/* The eq group's declarations: Extras, Character, VehicleSkins, WeaponMods (their DK_<Module>_* functions are in
 * dk_modules.h) and the original's top-level code at lines 1759-2062 (prepare, read_equipment, equipment_json,
 * CURRENT, hex, signatures_ok, sample_state). */
#ifndef DK_EQ_H
#define DK_EQ_H
#include "dk.h"

/* ---- top-level code (dk_eq_sample.c) ----------------------------------------------------------------------------- */
/* prepare(file): the compatibility context ({game, api, private_override=false, private_multiselect=false,
 * private_report, compat}); Compat.resolve yields through tm_yield, so call it from a coroutine as the original did. */
TM_DECL(DK_prepare);
/* read_equipment(api, game, owner, record, slot, context) -> result, stable() */
TM_DECL(DK_read_equipment);
/* equipment_json(ids, extra, hex, context) -> JSON text */
TM_DECL(DK_equipment_json);
/* hex(bytes) -> '0x' .. bytes reversed in %02X ('<unreadable>' for nil) */
TM_DECL(DK_hex);
tv dk_hex(tv bytes);
/* signatures_ok(file, context) -> Compat.verify(context) */
TM_DECL(DK_signatures_ok);
/* sample_state(file, context) -> the encoded snapshot JSON, or nothing */
TM_DECL(DK_sample_state);
/* CURRENT={manager=0x3326e68,session=0x347cef0,font=0x3772268,atlas=0x3772ee8,material=0x37c5478}: the rva of a name
 * (raises for an unknown name); the names in this order: */
double dk_current_rva(const char* name);
extern const char* const dk_current_names[5];

/* ---- module fields other modules read ------------------------------------------------------------------------------ */
tv dk_extras_fields(void);     /* Extras.fields {'title','player_card','booster'} (shared table) */
tv dk_extras_specs(void);      /* Extras.specs {title={base,stride,count,offset,profile}, player_card=..., booster=...} */
tv dk_character_fields(void);  /* Character.fields {'body_type','victory_pose','voice_pack'} */
tv dk_character_specs(void);   /* Character.specs {body_type={offset,profile}, ...} */
#define DK_VEHICLE_SKIN_COUNT 12 /* VehicleSkins.count */
#define DK_WEAPONMODS_SLOT_COUNT 3     /* WeaponMods.slot_count */
#define DK_WEAPONMODS_CAPACITY 512     /* WeaponMods.capacity */
#define DK_WEAPONMODS_STRIDE 0x94      /* WeaponMods.stride */
#define DK_WEAPONMODS_STORAGE_OFFSET 0x178a4ec /* WeaponMods.storage_offset */

/* ---- the group's shared readers (dk_eq_common.c) ------------------------------------------------------------------- */
/* The original's per-module `readers(context, watched)` closures: read(at, n) asserts `unavailable` (and `partial`
 * when set), records {at, n, bytes} in spans (when spans is a table), u32/pointer assert their messages, check()
 * re-reads every span and asserts `changed`. */
typedef struct dk_eq_rd
{
    tv context, spans;
    const char *unavailable, *partial, *invalid, *pointer, *changed;
} dk_eq_rd;
tv dk_eq_read(dk_eq_rd* r, double at, double n);
double dk_eq_u32(dk_eq_rd* r, double at);
double dk_eq_ptr(dk_eq_rd* r, double at);
void dk_eq_check(dk_eq_rd* r);
tv dk_eq_id(double n);         /* string.format('0x%08X', n) */
double dk_eq_global(tv context, double rva); /* context.game + Compat.address(context, rva) */
tv dk_eq_zero(int n);          /* string.rep('\0', n) */
/* Lua `tonumber(value:sub(3),16)` (nil when not a number) */
tv dk_eq_hexnum(tv value);
/* call a value of a native table: native[name](args...) -> first result */
tv dk_eq_native(tv native, const char* name, int argc, const tv* argv);
#define DK_EQ_NATIVE(native, name, ...) dk_eq_native((native), (name), NARGS(__VA_ARGS__), A(__VA_ARGS__))

#endif
