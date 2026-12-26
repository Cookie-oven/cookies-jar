/* The original's top-level code at lines 1759-2062: prepare (the compatibility context), the shared equipment reader,
 * the versioned snapshot JSON, CURRENT, hex, signatures_ok and sample_state (the loadout screen's current equipment).
 *
 * Differences forced by C: context.ffi and context.kernel are nil (the C helpers of dk.h replace them); pairs(CURRENT)
 * runs in the table's written order (manager, session, font, atlas, material) where LuaJIT's hash order was
 * unspecified, which only orders the log lines. */
#include "dk_eq.h"

#include <string.h>

const char* const dk_current_names[5] = {"manager", "session", "font", "atlas", "material"};
static const double kCurrent[5] = {0x3326e68, 0x347cef0, 0x3772268, 0x3772ee8, 0x37c5478};
double dk_current_rva(const char* name)
{
    for (int i = 0; i < 5; i++)
        if (!strcmp(name, dk_current_names[i])) return kCurrent[i];
    tm_error("Unknown CURRENT anchor: %s", name);
}

/* ---- prepare ------------------------------------------------------------------------------------------------------ */
static int PrivateReport(tv env, int argc, const tv* argv, tv* rets)
{
    tv k = ARG(0);
    dk_log_value(env, tm_cstr(tm_isstr(k) ? k : tm_tostring(k)), ARG(1));
    return 0;
}
static int Pause(tv env, int argc, const tv* argv, tv* rets) { tm_yield(); return 0; }

TM_EXPORT(DK_prepare)
{
    tv file = ARG(0);
    double handle = dk_game_base();
    if (handle == 0) tm_error("game.dll missing");
    tv context = T("game", N(handle), "api", DK_read_api());
    tm_sets(context, "private_override", B(0));
    tm_sets(context, "private_multiselect", B(0));
    tm_sets(context, "private_report", tm_fn(PrivateReport, file));
    dk_log_value(file, "compat.status", S("scanning"));
    X1(DK_Compat_resolve, context, tm_fn(PrivateReport, file), tm_fn(Pause, NIL));
    RET1(context);
}

/* ---- read_equipment --------------------------------------------------------------------------------------------- */
/* api.read/pointer/u32 of the api table the caller passed */
typedef struct Eq { tv api, context, watched; double game; } Eq;
static tv ApiRead(Eq* e, double at, double n) { return TM_CALL(tm_gets(e->api, "read"), N(at), N(n)); }
static tv ApiPointer(Eq* e, tv bytes) { return TM_CALL(tm_gets(e->api, "pointer"), bytes); }
static tv ApiPointerAt(Eq* e, tv bytes, double o) { return TM_CALL(tm_gets(e->api, "pointer"), bytes, N(o)); }
static tv ApiU32(Eq* e, tv bytes, double o) { return TM_CALL(tm_gets(e->api, "u32"), bytes, N(o)); }
static double Rva(Eq* e, double n) { return tm_truthy(e->context) ? tm_num(X1(DK_Compat_address, e->context, N(n))) : n; }
static tv Rd(Eq* e, double at, double n)
{
    tv bytes = ApiRead(e, at, n);
    if (tm_truthy(bytes)) tm_push(e->watched, ARR(N(at), N(n), bytes));
    return bytes;
}
static tv Pointer(Eq* e, double at) { return ApiPointer(e, Rd(e, at, 8)); }

static const char* Gear(Eq* e, tv result, tv raw)
{
    if (!tm_truthy(raw)) return "fields_unreadable";
    tv catalog = Pointer(e, e->game + Rva(e, 0x33264f8));
    if (!tm_truthy(catalog)) return "catalog_unavailable";
    tv header = Rd(e, catalog.n, 12);
    tv array = ApiPointer(e, header), count = ApiU32(e, header, 8);
    if (!tm_truthy(array) || !tm_truthy(count) || count.n < 1 || count.n > 2048) return "catalog_bounds_rejected";
    /* Keep slot identity from the verified payload layout. A body item in the helmet field must not turn into a second
     * armor match and discard the two healthy slots (for example, a headless cosmetic setup). */
    tv slots = ARR(T("name", S("helmet"), "category", N(1)), T("name", S("cape"), "category", N(2)), T("name", S("armor"), "category", N(0)));
    tv wanted = tm_tab();
    TM_IPAIRS(slots, i, v)
    {
        tm_sets(v, "id", ApiU32(e, raw, (i - 1) * 4));
        tm_sets(v, "bytes", tm_sub(raw, (i - 1) * 4 + 1, i * 4));
        if (!tm_numeq(tm_gets(v, "id"), 0)) tm_set(wanted, tm_gets(v, "id"), B(1));
    }
    tv matched = tm_tab();
    for (double first = 0; first <= count.n - 1; first += 32)
    {
        double n = count.n - first < 32 ? count.n - first : 32;
        tv entries = Rd(e, array.n + first * 8, n * 8);
        if (!tm_truthy(entries)) return "catalog_unreadable";
        for (double i = 0; i <= (double)(tm_slen(entries) / 8) - 1; i++)
        {
            tv item = ApiPointerAt(e, entries, i * 8);
            if (!tm_truthy(item)) return "catalog_item_invalid";
            tv id = ApiU32(e, ApiRead(e, item.n, 4), 0);
            if (!tm_truthy(id)) return "catalog_item_unreadable";
            if (tm_truthy(tm_get(wanted, id)))
            {
                tv descriptor = Rd(e, item.n, 44);
                if (!tm_truthy(descriptor) || !tm_eq(ApiU32(e, descriptor, 0), id)) return "catalog_item_unreadable";
                tv entry = tm_get(matched, id);
                tm_set(matched, id, T("category", ApiU32(e, descriptor, 40), "duplicate", B(!tm_isnil(entry))));
            }
        }
    }
    tm_sets(result, "unavailable_fields", tm_tab());
    TM_IPAIRS(slots, i, v)
    {
        tm_set(tm_gets(result, "gear"), tm_gets(v, "name"), tm_gets(v, "bytes"));
        tv match = tm_isnil(tm_gets(v, "id")) ? NIL : tm_get(matched, tm_gets(v, "id"));
        if (!tm_truthy(match) || tm_truthy(tm_gets(match, "duplicate")) || !tm_eq(tm_gets(match, "category"), tm_gets(v, "category")))
            tm_set(tm_gets(result, "unavailable_fields"), tm_gets(v, "name"), B(1));
    }
    if (!tm_empty(tm_gets(result, "unavailable_fields"))) return "unsupported_gear_slots";
    return "catalog_categories_matched_candidate";
}

static int IsName(tv name)
{
    tv caps[16];
    return tm_isstr(name) && tm_matchc(name, "^[A-Za-z_][A-Za-z0-9_]*$", caps) > 0;
}

static const char* Stratagems(Eq* e, tv result, double owner, double record, double slot, double enum_count)
{
    /* Match the displayed player card to the already identity-checked payload. Its four slot widgets preserve empty
     * slots and user-visible ordering. */
    double card = 0;
    int have = 0;
    for (int index = 0; index <= 3; index++)
    {
        double candidate = owner + 0x53a78 + index * 0x1ee18;
        tv header = Rd(e, candidate + 0x1edf0, 16);
        if (tm_numeq(ApiPointer(e, header), record + 0x10) && tm_numeq(ApiU32(e, header, 12), slot))
        {
            if (have) return "multiple_local_cards";
            card = candidate, have = 1;
        }
    }
    if (!have) return "local_card_unavailable";
    tv count = ApiU32(e, Rd(e, record + 0x798, 4), 0);
    if (!tm_truthy(count) || count.n > 32) return "payload_count_rejected";
    tv available = tm_tab();
    for (double i = 0; i <= count.n - 1; i++)
    {
        tv value = ApiU32(e, Rd(e, record + 0x198 + i * 0x30, 4), 0);
        if (!tm_truthy(value) || value.n >= enum_count) return "payload_enum_rejected";
        tm_set(available, value, N(tm_numor(tm_get(available, value), 0) + 1));
    }
    tv selected = tm_tab();
    for (int i = 0; i <= 3; i++)
    {
        tv handle = ApiU32(e, Rd(e, card + 0x5b78 + 0x8ec0 + 0x128c + i * 0x12a8, 4), 0);
        if (!tm_truthy(handle) || handle.n >= enum_count) return "slot_enum_rejected";
        tv entry = T("slot", N(i + 1), "enum", handle, "status", S("empty"));
        if (handle.n != 0)
        {
            tv have_n = tm_get(available, handle);
            if (!tm_truthy(have_n) || have_n.n < 1) return "slot_payload_mismatch";
            tm_set(available, handle, N(have_n.n - 1));
            tv descriptor = Pointer(e, e->game + Rva(e, 0x37cb600) + handle.n * 8);
            if (!tm_truthy(descriptor)) return "descriptor_unavailable";
            tv en = ApiU32(e, Rd(e, descriptor.n, 4), 0);
            tv flags = Rd(e, descriptor.n + 0x80, 1);
            if (!tm_eq(en, handle) || !tm_truthy(flags) || tm_fmod_lua(tm_floor(tm_byte(flags, 1) / 2.0), 2) != 1) return "descriptor_rejected";
            /* Native debug serializer indexes this read-only name table by enum. */
            tv name_ptr = Pointer(e, e->game + Rva(e, 0x21d4dd0) + handle.n * 8);
            if (!tm_truthy(name_ptr) || (tm_truthy(e->context) && !tm_truthy(X1(DK_Compat_readonly, e->context, name_ptr, N(128)))) ||
                (!tm_truthy(e->context) && (name_ptr.n < e->game + 0x2111000 || name_ptr.n + 128 > e->game + 0x263b98c)))
                return "name_pointer_rejected";
            tv text = Rd(e, name_ptr.n, 128);
            tv caps[16];
            tv name = tm_truthy(text) && tm_matchc(text, "^([^%z]+)%z", caps) > 0 ? caps[0] : NIL;
            name = dk_stratagem_key(e->context, handle.n, name);
            if (!tm_truthy(name) || tm_slen(name) > 96 || !IsName(name)) return "name_rejected";
            tm_sets(entry, "key", name);
            tm_sets(entry, "status", S("candidate"));
        }
        tm_seti(selected, i + 1, entry);
    }
    tm_sets(result, "stratagems", selected);
    return "four_ordered_slots_matched_candidate";
}

static int StableFn(tv env, int argc, const tv* argv, tv* rets)
{
    tv api = tm_geti(env, 1), watched = tm_geti(env, 2);
    TM_IPAIRS(watched, i, span)
    {
        if (!tm_eq(TM_CALL(tm_gets(api, "read"), tm_geti(span, 1), tm_geti(span, 2)), tm_geti(span, 3))) RET1(B(0));
    }
    RET1(B(1));
}

/* read_equipment(api, game, owner, record, slot, context): the shared equipment reader. The adaptive addon supplies a
 * resolved compatibility context; historical probes retain their independently guarded reference layout. */
TM_EXPORT(DK_read_equipment)
{
    tv api = ARG(0), context = ARG(5);
    double game = tm_num(ARG(1)), owner = tm_num(ARG(2)), record = tm_num(ARG(3)), slot = tm_num(ARG(4));
    double enum_count = tm_truthy(context) ? tm_num(tm_gets(tm_gets(context, "compat"), "stratagem_count")) : 150;
    Eq e = {api, context, tm_tab(), game};
    tv result = T("gear_status", S("unavailable"), "stratagem_status", S("unavailable"), "gear", tm_tab(), "stratagems", tm_tab());
    tv raw = Rd(&e, record + 0x134, 12);
    tm_sets(result, "gear_raw", raw);
    tm_sets(result, "gear_status", S(Gear(&e, result, raw)));
    tm_sets(result, "stratagem_status", S(Stratagems(&e, result, owner, record, slot, enum_count)));
    RET2(result, tm_fn(StableFn, ARR(api, e.watched)));
}

/* ---- equipment_json --------------------------------------------------------------------------------------------- */
static tv Quote(tv value)
{
    if (tm_isnil(value)) return S("null");
    /* Only internally validated ASCII tokens/hex/status strings are serialized. */
    tv caps[16];
    if (!(tm_isstr(value) ? tm_matchc(value, "^[A-Za-z0-9_]+$", caps) > 0 : (tm_error("attempt to index a %s value", tm_typename(value)), 0)))
        tm_error("assertion failed!");
    return CAT(S("\""), value, S("\""));
}
static tv Id(tv hex, tv value) { return tm_truthy(value) ? Quote(TM_CALL(hex, value)) : S("null"); }

/* A versioned, build-scoped snapshot. Unknown values stay null; empty stratagem slots stay in place. This is an
 * observation, never an instruction to apply IDs. */
TM_EXPORT(DK_equipment_json)
{
    tv ids = ARG(0), extra = ARG(1), hex = ARG(2), context = ARG(3);
    tv gear = tm_gets(extra, "gear"), strats = tm_gets(extra, "stratagems");
    int complete = tm_truthy(tm_gets(gear, "armor")) && tm_truthy(tm_gets(gear, "helmet")) && tm_truthy(tm_gets(gear, "cape")) && tm_len(strats) == 4;
    static const char* names[3] = {"primary", "secondary", "throwable"};
    tv zero4 = dk_eq_zero(4);
    for (int i = 0; i < 3; i++)
        if (!tm_truthy(tm_gets(ids, names[i])) || tm_eq(tm_gets(ids, names[i]), zero4)) complete = 0;
    tv entries = tm_tab();
    for (int i = 1; i <= 4; i++)
    {
        tv item = tm_geti(strats, i);
        if (!tm_truthy(item) || !tm_truthy(tm_gets(item, "key"))) complete = 0;
        tv key = tm_truthy(item) ? tm_gets(item, "key") : item;
        tv en = tm_truthy(item) ? tm_tostring(tm_gets(item, "enum")) : S("null");
        tv status = tm_truthy(item) ? tm_or(tm_gets(item, "status"), S("unresolved")) : S("unresolved");
        tm_seti(entries, i, CAT(S("{\"slot\":"), N(i), S(",\"key\":"), Quote(key), S(",\"enum\":"), en, S(",\"status\":"), Quote(status), S("}")));
    }
    tv version = tm_truthy(context) ? CAT(S("\"schema_version\":3,\"source_version\":\"pe_"), tm_gets(tm_gets(context, "compat"), "stamp"), S("\""))
                                    : S("\"schema_version\":2,\"game_build\":25327279");
    tv unsupported = tm_tab();
    static const char* gnames[3] = {"armor", "helmet", "cape"};
    tv uf = tm_gets(extra, "unavailable_fields");
    for (int i = 0; i < 3; i++)
        if (tm_truthy(uf) && tm_truthy(tm_gets(uf, gnames[i]))) tm_push(unsupported, CAT(Quote(S(gnames[i])), S(":true")));
    RET1(CAT(S("{"), version, S(",\"status\":"), Quote(S(complete ? "complete_candidate" : "incomplete_candidate")), S(",\"primary\":"),
             Id(hex, tm_gets(ids, "primary")), S(",\"pistol\":"), Id(hex, tm_gets(ids, "secondary")), S(",\"grenade\":"),
             Id(hex, tm_gets(ids, "throwable")), S(",\"armor\":"), Id(hex, tm_gets(gear, "armor")), S(",\"cape\":"), Id(hex, tm_gets(gear, "cape")),
             S(",\"helmet\":"), Id(hex, tm_gets(gear, "helmet")), S(",\"unavailable_fields\":{"), tm_tconcat(unsupported, ",", 1, -1),
             S("}"), S(",\"gear_status\":"), Quote(tm_gets(extra, "gear_status")), S(",\"stratagem_status\":"),
             Quote(tm_gets(extra, "stratagem_status")), S(",\"stratagems\":["), tm_tconcat(entries, ",", 1, -1), S("]}")));
}

/* ---- hex / signatures_ok ----------------------------------------------------------------------------------------- */
tv dk_hex(tv bytes)
{
    if (!tm_truthy(bytes)) return S("<unreadable>");
    size_t n = tm_slen(bytes);
    const unsigned char* p = (const unsigned char*)tm_cstr(bytes);
    char* out = (char*)tm_raw_new(2 * n + 3);
    static const char d[] = "0123456789ABCDEF";
    out[0] = '0', out[1] = 'x';
    for (size_t i = 0; i < n; i++) out[2 + 2 * i] = d[p[n - 1 - i] >> 4], out[3 + 2 * i] = d[p[n - 1 - i] & 15];
    return SL(out, 2 * n + 2);
}
TM_EXPORT(DK_hex) { RET1(dk_hex(ARG(0))); }
TM_EXPORT(DK_signatures_ok) { RET1(X1(DK_Compat_verify, ARG(1))); }

/* ---- sample_state ------------------------------------------------------------------------------------------------ */
static tv SRead(tv file, double at, double size, tv key)
{
    tv bytes, status;
    double count, code;
    dk_read4(N(at), size, &bytes, &status, &count, &code);
    if (!tm_truthy(bytes))
    {
        dk_log_value(file, tm_cstr(CAT(key, S(".read_status"))), status);
        dk_log_value(file, tm_cstr(CAT(key, S(".bytes_read"))), N(count));
        dk_log_value(file, tm_cstr(CAT(key, S(".win32_error"))), N(code));
    }
    return bytes;
}
static int HexFn(tv env, int argc, const tv* argv, tv* rets) { RET1(dk_hex(ARG(0))); }
static int CaptureCall(tv env, int argc, const tv* argv, tv* rets) { return tm_call(tm_geti(env, 1), 2, A(tm_geti(env, 2), tm_geti(env, 3)), rets); }

TM_EXPORT(DK_sample_state)
{
    tv file = ARG(0), context = ARG(1);
    double game = tm_num(tm_gets(context, "game"));
    if (dk_game_base() != game) tm_error("module changed");
    tv manager = NIL, session = NIL;
    for (int k = 0; k < 5; k++)
    {
        const char* name = dk_current_names[k];
        tv key = CAT(S("anchor."), S(name));
        tv bytes = SRead(file, game + tm_num(X1(DK_Compat_address, context, N(kCurrent[k]))), 8, key);
        dk_log_value(file, tm_cstr(CAT(key, S(".raw_u64"))), dk_hex(bytes));
        if (!strcmp(name, "font") || !strcmp(name, "atlas")) dk_log_value(file, tm_cstr(CAT(key, S(".kind"))), S("resource_id64"));
        else
        {
            tv pointer = dk_pointer(bytes, 0);
            dk_log_value(file, tm_cstr(CAT(key, S(".pointer"))), dk_pointer_text(pointer));
            if (tm_truthy(pointer))
                dk_log_value(file, tm_cstr(CAT(key, S(".target_readable"))), B(tm_truthy(SRead(file, pointer.n, 8, CAT(key, S(".target"))))));
            if (!strcmp(name, "manager")) manager = pointer;
            if (!strcmp(name, "session")) session = pointer;
        }
    }
    if (!tm_truthy(manager)) { dk_log_value(file, "loadout.status", S("manager_unavailable")); RET0(); }
    /* Current on_enter registers owner/type 0xE5 at manager+0x62A8, with count at +0x62A0. The next bucket starts at
     * +0x62B8: capacity is one. */
    tv bucket = SRead(file, manager.n + 0x62a0, 24, S("loadout.registry"));
    if (!tm_truthy(bucket)) { dk_log_value(file, "loadout.status", S("registry_unreadable")); RET0(); }
    tv count = dk_u32(bucket, 0), kind = dk_u32(bucket, 16);
    dk_log_value(file, "loadout.registry.count", count);
    dk_log_value(file, "loadout.registry.kind", kind);
    if (tm_numeq(count, 0)) { dk_log_value(file, "loadout.status", S("not_registered")); RET0(); }
    if (!tm_numeq(count, 1) || !tm_numeq(kind, 0xe5)) { dk_log_value(file, "loadout.status", S("layout_rejected")); RET0(); }
    tv owner = dk_pointer(bucket, 8);
    if (!tm_truthy(owner)) { dk_log_value(file, "loadout.status", S("owner_invalid")); RET0(); }
    /* No peer identifiers or arbitrary object dumps. These two flag spans are explicitly read/written by the current
     * MenuScreenLoadout on_enter code. */
    tv flags = SRead(file, owner.n + 0x27f8, 8, S("loadout.flags"));
    tv state = SRead(file, owner.n + 0x2808, 8, S("loadout.state"));
    tv slot_bytes = SRead(file, owner.n + 0x27d0, 4, S("loadout.local_slot"));
    tv slot = dk_u32(slot_bytes, 0);
    const char* local_status = "slot_or_session_unavailable";
    tv ids = NIL, extra = NIL, additional = NIL;
    static const char* fnames[3] = {"primary", "secondary", "throwable"};
    static const double foffs[3] = {0x10, 0x70, 0xd0};
    if (tm_truthy(session) && tm_truthy(slot) && slot.n < 4)
    {
        /* Current update compares this record's peer to session+0xB398. Peer values are used for equality only and
         * are never logged. */
        tv peer = SRead(file, session.n + 0xb398, 8, S("local.peer"));
        double record = owner.n + slot.n * 0x9f0;
        tv record_peer = SRead(file, record + 0x9f8, 8, S("local.record_peer"));
        if (tm_truthy(peer) && !tm_eq(peer, dk_eq_zero(8)) && tm_eq(record_peer, peer))
        {
            ids = tm_tab();
            for (int i = 0; i < 3; i++) tm_sets(ids, fnames[i], SRead(file, record + foffs[i], 4, CAT(S("local."), S(fnames[i]))));
            tv er[TM_MAXRET];
            XN(DK_read_equipment, er, tm_gets(context, "api"), N(game), owner, N(record), slot, context);
            extra = er[0];
            tv stable = er[1];
            tv xr[TM_MAXRET];
            XN(DK_Extras_capture, xr, context, N(record + 0x10));
            additional = xr[0];
            tv extra_stable = xr[1];
            int same_equipment = tm_truthy(TM_CALL0(stable));
            int same_ids = 1;
            for (int i = 0; i < 3; i++)
                if (!tm_truthy(tm_gets(ids, fnames[i])) || !tm_eq(dk_read(N(record + foffs[i]), 4), tm_gets(ids, fnames[i]))) same_ids = 0;
            tv session_bytes = dk_read(N(game + tm_num(X1(DK_Compat_address, context, N(kCurrent[1])))), 8);
            if (!same_equipment || !same_ids || !tm_truthy(TM_CALL0(extra_stable)) || !tm_eq(dk_pointer(session_bytes, 0), session) ||
                !tm_eq(dk_read(N(owner.n + 0x27d0), 4), slot_bytes) || !tm_eq(dk_read(N(session.n + 0xb398), 8), peer) ||
                !tm_eq(dk_read(N(record + 0x9f8), 8), peer))
            {
                ids = NIL;
                local_status = "changed_or_unreadable";
            }
            else local_status = "local_slot_matched_candidate_fields";
        }
        else local_status = "local_identity_unmatched";
    }
    tv manager_bytes = dk_read(N(game + tm_num(X1(DK_Compat_address, context, N(kCurrent[0])))), 8);
    int same_manager = tm_eq(dk_pointer(manager_bytes, 0), manager);
    int same_bucket = tm_eq(dk_read(N(manager.n + 0x62a0), 24), bucket);
    if (!same_manager || !same_bucket) { dk_log_value(file, "loadout.status", S("changed_during_sample")); RET0(); }
    dk_log_value(file, "loadout.owner", dk_pointer_text(owner));
    dk_log_value(file, "loadout.flags_27f8", dk_hex(flags));
    dk_log_value(file, "loadout.state_2808", dk_hex(state));
    dk_log_value(file, "loadout.status", S(tm_truthy(flags) && tm_truthy(state) ? "registered_owner_readable" : "owner_unreadable"));
    dk_log_value(file, "local.status", S(local_status));
    if (!tm_truthy(ids)) RET0();
    dk_log_value(file, "local.slot", slot);
    for (int i = 0; i < 3; i++)
        dk_log_value(file, tm_cstr(CAT(S("local."), S(fnames[i]), S("_id32_candidate"))), dk_hex(tm_gets(ids, fnames[i])));
    dk_log_value(file, "local.gear.status", tm_gets(extra, "gear_status"));
    tv gear_raw = tm_gets(extra, "gear_raw");
    for (int i = 0; i <= 2; i++)
        if (tm_truthy(gear_raw))
            dk_log_value(file, tm_cstr(CAT(S("local.gear.field_"), TM_FORMAT("%X", N(0x134 + i * 4)))), dk_hex(tm_sub(gear_raw, i * 4 + 1, i * 4 + 4)));
    static const char* gnames[3] = {"armor", "cape", "helmet"};
    for (int i = 0; i < 3; i++)
        if (tm_truthy(tm_gets(tm_gets(extra, "gear"), gnames[i])))
            dk_log_value(file, tm_cstr(CAT(S("local."), S(gnames[i]), S("_id32_candidate"))), dk_hex(tm_gets(tm_gets(extra, "gear"), gnames[i])));
    dk_log_value(file, "local.stratagems.status", tm_gets(extra, "stratagem_status"));
    tv snapshot = dk_json_decode(X1(DK_equipment_json, ids, extra, tm_fn(HexFn, NIL), context));
    tm_sets(snapshot, "schema_version", N(4));
    TM_IPAIRS(dk_extras_fields(), i, name) { tm_set(snapshot, name, tm_get(additional, name)); }
    double payload = owner.n + slot.n * 0x9f0 + 0x10;
    tv cr[TM_MAXRET];
    int n;
    int character_ok = tm_pcall(tm_fn(CaptureCall, ARR(tm_export_fn(DK_Character_capture), context, N(payload))), 0, NULL, cr, &n);
    tm_sets(context, "character_error", character_ok ? NIL : tm_tostring(cr[0]));
    if (character_ok) TM_IPAIRS(dk_character_fields(), i, name) { tm_set(snapshot, name, tm_get(cr[0], name)); }
    /* A temporarily unavailable optional skin block must not disable saving ordinary equipment. Applying a saved skin
     * selection still fails closed. */
    tv sr[TM_MAXRET];
    int skins_ok = tm_pcall(tm_fn(CaptureCall, ARR(tm_export_fn(DK_VehicleSkins_capture), context, N(payload))), 0, NULL, sr, &n);
    tm_sets(context, "vehicle_skins_error", skins_ok ? NIL : tm_tostring(sr[0]));
    if (skins_ok) tm_sets(snapshot, "vehicle_skins", sr[0]);
    else dk_log_value(file, "local.vehicle_skins_unavailable", tm_tostring(sr[0]));
    tv encoded = dk_json_encode(snapshot);
    dk_log_value(file, "loadout.snapshot_json", encoded);
    RET1(encoded);
}
