/* Armory (original lines 4783-4877): read-only native Armory observation. Never invoke setters or reuse a hidden
 * deployment payload. Registration/commit/profile layouts have native proofs.
 * Also the group's shared helpers (dk_ar.h). */
#include "dk_ar.h"

#include <string.h>

/* ---- group helpers ------------------------------------------------------------------------------------------------ */
tv dk_ar_reason(tv value) { return tm_gsub(tm_tostring(value), S("^.-:%d+: "), S(""), -1, NULL); }
tv dk_ar_ident(tv value) { return CAT(S("armor:"), tm_lower(tm_sub1(value, 3))); }
double dk_ar_global(tv context, double rva) { return tm_num(tm_gets(context, "game")) + tm_num(X1(DK_Compat_address, context, N(rva))); }
int dk_ar_compat_ok(tv context) { return tm_truthy(X1(DK_Compat_verify, context)); }

/* ---- readers(context) --------------------------------------------------------------------------------------------- */
/* spans: an array of {at, n, bytes} */
static tv Read(tv spans, double at, double n)
{
    tv b = dk_read(N(at), n);
    if (!tm_truthy(b)) tm_error("Armory data unavailable");
    if (!((double)tm_slen(b) == n)) tm_error("Incomplete Armory data");
    tm_push(spans, ARR(N(at), N(n), b));
    return b;
}
static double U32(tv spans, double at)
{
    tv v = dk_u32(Read(spans, at, 4), 0);
    if (!tm_truthy(v)) tm_error("Armory value unavailable");
    return v.n;
}
static double Ptr(tv spans, double at)
{
    tv v = dk_pointer(Read(spans, at, 8), 0);
    if (!tm_truthy(v)) tm_error("Armory pointer unavailable");
    return v.n;
}
static void Check(tv spans)
{
    TM_IPAIRS(spans, i, s)
    {
        if (!tm_eq(dk_read(tm_geti(s, 1), tm_num(tm_geti(s, 2))), tm_geti(s, 3))) tm_error("Armory selection changed; retry");
    }
}
static int SameU32(tv bytes, double offset, double value)
{
    tv v = dk_u32(bytes, offset);
    return tm_isnum(v) && v.n == value;
}

/* ---- M.identity --------------------------------------------------------------------------------------------------- */
static int IdentityBody(tv context, int argc, const tv* argv, tv* rets)
{
    tv spans = tm_tab();
    double menu = Ptr(spans, dk_ar_global(context, 0x347ce28));
    tv state = Read(spans, menu + 0x4294, 32);
    if (!SameU32(state, 0, 5)) return 0;
    double depth = tm_num(dk_u32(state, 28));
    if (depth < 1 || depth > 5 || !SameU32(state, 8 + (depth - 1) * 4, 5)) return 0;
    double manager = Ptr(spans, dk_ar_global(context, DK_AR_CURRENT_MANAGER));
    double count = U32(spans, manager + 0x166c);
    if (!(count >= 1 && count <= 64)) tm_error("Armory registry unavailable");
    tv rows = Read(spans, manager + 0x1670, count * 16);
    tv owner = NIL, owner_bytes = NIL;
    for (double i = 0; i <= count - 1; i++)
        if (SameU32(rows, i * 16 + 8, 0xe0))
        {
            if (tm_truthy(owner)) tm_error("Ambiguous Armory controller");
            owner = dk_pointer(rows, i * 16);
            owner_bytes = tm_sub(rows, i * 16 + 1, i * 16 + 8);
            if (!tm_truthy(owner)) tm_error("Armory controller unavailable");
        }
    if (!tm_truthy(owner)) return 0;
    double profile = Ptr(spans, dk_ar_global(context, 0x347cdd8));
    double session = Ptr(spans, dk_ar_global(context, DK_AR_CURRENT_SESSION));
    tv peer = Read(spans, session + 0xb398, 8);
    if (tm_eq(peer, SL("\0\0\0\0\0\0\0\0", 8))) tm_error("Local Armory player unavailable");
    double players = Ptr(spans, dk_ar_global(context, 0x3326468));
    if (!(U32(spans, players + 0x88) >= 1)) tm_error("Local Armory player unavailable");
    double player = U32(spans, Ptr(spans, players + 0xe8) + 8);
    if (player == 0xffffffff) tm_error("Invalid Armory player");
    Check(spans);
    tv a = Read(spans, dk_ar_global(context, 0x347cdd8), 8);
    tv b = Read(spans, dk_ar_global(context, DK_AR_CURRENT_SESSION), 8);
    tv c = Read(spans, players + 0xe8, 8);
    RET2(CAT(owner_bytes, a, b, peer, c), T("owner", owner, "profile", N(profile), "player", N(player), "menu", N(menu)));
}

TM_EXPORT(DK_Armory_identity)
{
    tv r[TM_MAXRET];
    int n;
    if (tm_pcall(tm_fn(IdentityBody, ARG(0)), 0, NULL, r, &n)) RET2(n > 0 ? r[0] : NIL, n > 1 ? r[1] : NIL);
    return 0;
}

/* ---- M.capture ---------------------------------------------------------------------------------------------------- */
static tv Id(double value) { return TM_FORMAT("0x%08X", N(value)); }

TM_EXPORT(DK_Armory_capture)
{
    tv context = ARG(0);
    if (!dk_ar_compat_ok(context)) tm_error("Game compatibility evidence changed");
    tv r[TM_MAXRET];
    XN(DK_Armory_identity, r, context);
    tv token = r[0], info = r[1];
    if (!tm_truthy(token)) tm_error("Open the Armory first");
    tv spans = tm_tab();
    double profile = tm_num(tm_gets(info, "profile")), owner = tm_num(tm_gets(info, "owner"));
    tv snapshot = T("schema_version", N(4), "source_version", CAT(S("armory_"), tm_tostring(tm_gets(tm_gets(context, "compat"), "stamp"))),
                    "stratagems", dk_json_array(NIL), "booster", S("0x00000000"));
    /* Native Armory commit copies +90/+94/+98 to profile +40/+44/+48. */
    static const char* weapons[3] = {"primary", "pistol", "grenade"};
    for (int i = 1; i <= 3; i++)
    {
        double value = U32(spans, profile + 0x3c + i * 4);
        if (!(value != 0 && value == U32(spans, owner + 0x8c + i * 4))) tm_error("Armory weapon selection is still updating");
        tm_sets(snapshot, weapons[i - 1], Id(value));
    }
    /* +38 is committed appearance; +64 is the candidate block. Do not save a pending selection or a transient hover
     * preview instead of equipped gear. */
    tv character = Read(spans, profile + 0x14c, 44);
    if (!(tm_eq(character, Read(spans, owner + 0x38, 44)) && tm_eq(character, Read(spans, owner + 0x64, 44))))
        tm_error("Armory appearance is still updating");
    static const struct { const char* key; double offset; } fields[8] = {{"body_type", 0}, {"helmet", 4}, {"cape", 8}, {"armor", 12},
                                                                       {"voice_pack", 20}, {"victory_pose", 24}, {"player_card", 28}, {"title", 36}};
    for (int i = 0; i < 8; i++) tm_sets(snapshot, fields[i].key, Id(tm_num(dk_u32(character, fields[i].offset))));
    int random = tm_byte(character, 41);
    if (!(random <= 1)) tm_error("Invalid voice selection");
    if (random == 1) tm_sets(snapshot, "voice_pack", S("random"));
    /* Preserve unsupported accessory states using the existing per-field mask. */
    double catalog = Ptr(spans, dk_ar_global(context, 0x33264f8));
    double entries = Ptr(spans, catalog), n = U32(spans, catalog + 8);
    if (!(n >= 1 && n <= 2048)) tm_error("Armory equipment catalog unavailable");
    tv wanted = tm_tab();
    static const char* gear[3] = {"armor", "helmet", "cape"};
    for (int i = 0; i < 3; i++) tm_set(wanted, tm_gets(snapshot, gear[i]), B(1));
    tv found = tm_tab();
    for (double i = 0; i <= n - 1; i++)
    {
        double at = Ptr(spans, entries + i * 8);
        tv key = Id(U32(spans, at));
        if (tm_truthy(tm_get(wanted, key)))
        {
            if (tm_truthy(tm_get(found, key))) tm_error("Ambiguous Armory equipment");
            tm_set(found, key, T("category", N(U32(spans, at + 40))));
        }
    }
    for (int i = 0; i < 3; i++)
    {
        tv item = tm_get(found, tm_gets(snapshot, gear[i]));
        if (!tm_truthy(item) || !tm_numeq(tm_gets(item, "category"), i))
        {
            if (!tm_truthy(tm_gets(snapshot, "unavailable_fields"))) tm_sets(snapshot, "unavailable_fields", tm_tab());
            tm_sets(tm_gets(snapshot, "unavailable_fields"), gear[i], B(1));
        }
    }
    /* The profile skin block is written by the native paint commit. Its layout is already independently covered by
     * DiverKit's vehicle-skin proofs. */
    tv skins = Read(spans, profile + 0xba4, 52);
    if (!SameU32(skins, 0, 12)) tm_error("Vehicle skins are still updating");
    tv vs = dk_json_array(NIL);
    tm_sets(snapshot, "vehicle_skins", vs);
    for (int i = 1; i <= 12; i++) tm_seti(vs, i, Id(tm_num(dk_u32(skins, i * 4))));
    tv strat = tm_gets(snapshot, "stratagems");
    for (int i = 1; i <= 4; i++) tm_seti(strat, i, T("slot", N(i), "enum", N(0), "key", dk_json_null()));
    Check(spans);
    if (!tm_eq(X1(DK_Armory_identity, context), token)) tm_error("Armory closed or player changed");
    RET1(DK_CALLT(dk_model_table(), "copy_snapshot", snapshot));
}
