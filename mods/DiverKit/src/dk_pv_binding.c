/* SkinPreviews' nested PreviewBinding (original lines 6365-6520): the optional bridge that binds the game's native
 * thumbnail atlas to a material of DiverKit's own Lua GUI, through the recorded Lua C wrapper of Material.set_resource
 * (PreviewBindingProof, dk_data("PreviewBindingProof")).
 *
 * probe/resolve are translated in full (they only read and query memory). Two steps need the Stingray Lua state, which
 * a HellForge C mod does not have: locate() reads the C address of the engine's Material.set_resource closure
 * (jit.util.funcinfo(...).addr); here a function value has no such address, so it raises the original's
 * 'binding_c_function_missing'. bind() needs the Lua userdata of a GUI material (e.Gui.material(...)); there is no
 * Lua userdata, so it raises 'binding_gui_material_missing' (no Gui.material) or 'binding_gui_material_type'. */
#include "dk_pv.h"

#include <math.h>
#include <string.h>

static double U32(tv s, double o) { return tm_num(X1(DK_Native_u32, s, N(o))); }
static double Signed(double n) { return n >= 2147483648.0 ? n - 4294967296.0 : n; }
static double Address(tv n)
{
    if (!(tm_isnum(n) && n.n == floor(n.n) && n.n >= 65536 && n.n < 140737488355328.0)) tm_error("binding_pointer");
    return n.n;
}
static double Ptr(tv s, double o) { return Address(N(U32(s, o) + U32(s, o + 4) * 4294967296.0)); }

static tv Unhex(tv s)
{
    size_t n = tm_slen(s);
    const char* p = tm_cstr(s);
    char* out = (char*)tm_raw_new(n / 2 + 2);
    size_t w = 0;
    for (size_t i = 0; i + 1 < n; i += 2)
    {
        tv v = tm_tonumber_base(SL(p + i, 2), 16);
        if (!tm_isnum(v)) tm_error("bad argument #1 to 'char' (number expected, got nil)");
        out[w++] = (char)(int)v.n;
    }
    if (n % 2) out[w++] = p[n - 1];
    return SL(out, w);
}

/* ---- probe: the closures get/pointer/executable over (n, query) ---------------------------------------------------- */
static int PGet(tv env, int argc, const tv* argv, tv* rets)
{
    double len = tm_num(ARG(1));
    if (!(len > 0 && len <= 512)) tm_error("binding_read_bound");
    tv n = tm_gets(env, "n");
    tv s = tm_call1(tm_gets(n, "get"), 2, A(N(Address(ARG(0))), N(len)));
    if (!((double)tm_slen(s) == len)) tm_error("binding_short_read");
    RET1(s);
}
static tv EGet(tv env, double at, double len) { return tm_call1(tm_gets(env, "get"), 2, A(N(at), N(len))); }
static int PPointer(tv env, int argc, const tv* argv, tv* rets) { RET1(N(Ptr(EGet(env, tm_num(ARG(0)), 8), 0))); }
static double EPointer(tv env, double at) { return Ptr(EGet(env, at, 8), 0); }
static int PExecutable(tv env, int argc, const tv* argv, tv* rets)
{
    double at = tm_num(ARG(0)), len = tm_num(ARG(1));
    tv s = dk_pv_virtual_query(at);
    if (!tm_isstr(s)) tm_error("binding_query_failed");
    double base = Ptr(s, 0), owner = Ptr(s, 8), span = U32(s, 24) + U32(s, 28) * 4294967296.0;
    double protect = U32(s, 36);
    if (!(U32(s, 32) == 0x1000 && (protect == 0x10 || protect == 0x20 || protect == 0x40 || protect == 0x80) && at >= base && at + len <= base + span))
        tm_error("binding_not_executable");
    RET1(N(owner));
}
static double EExec(tv env, double at, double len) { return tm_num(tm_call1(tm_gets(env, "executable"), 2, A(N(at), N(len)))); }

TM_EXPORT(DK_PreviewBinding_probe)
{
    tv api = ARG(0), context = ARG(1), entry_v = ARG(2), exports = ARG(3);
    tv n = X1(DK_Native_new, api, context);
    tm_call(tm_gets(n, "verify"), 0, NULL, NULL);
    double entry = Address(entry_v);
    /* env: the closures of probe share it (n, and the closures themselves) */
    tv env = T("n", n);
    tm_sets(env, "get", tm_fn(PGet, env));
    tm_sets(env, "pointer", tm_fn(PPointer, env));
    tm_sets(env, "executable", tm_fn(PExecutable, env));
    tv p = dk_data("PreviewBindingProof");
    tv expected = Unhex(tm_gets(p, "hex")), mask = Unhex(tm_gets(p, "mask"));
    double owner = EExec(env, entry, (double)tm_slen(expected));
    tv actual = EGet(env, entry, (double)tm_slen(expected));
    for (double i = 1; i <= (double)tm_slen(expected); i++)
        if (!(tm_byte(mask, i) == 0 || tm_byte(actual, i) == tm_byte(expected, i))) tm_error("binding_wrapper_changed");
    tv imports = tm_tab();
    TM_IPAIRS(tm_gets(p, "imports"), k, v)
    {
        double offset = tm_num(tm_gets(v, "offset"));
        double slot = entry + offset + 6 + Signed(U32(actual, offset + 2));
        double target = EPointer(env, slot);
        tv name = tm_gets(v, "name");
        tv expect = tm_get(exports, name);
        if (!(tm_truthy(expect) && tm_numeq(expect, target))) tm_throw(CAT(S("binding_import_changed:"), name));
        tm_push(imports, T("slot", N(slot), "target", N(target)));
    }
#define CALL(o) Address(N(entry + (o) + 5 + Signed(U32(actual, (o) + 1))))
    tv hash = tm_gets(p, "hash_calls");
    if (!(CALL(tm_num(tm_geti(hash, 1))) == CALL(tm_num(tm_geti(hash, 2))))) tm_error("binding_hash_crosslink");
    double setter = CALL(tm_num(tm_gets(p, "setter_call")));
#undef CALL
    if (!(EExec(env, setter, 32) == owner)) tm_error("binding_setter_image_changed");
    /* Separate entry used by the native thumbnail widget via MaterialAPI. Live 0.8.7 proves a plain E9 tail jump to the
     * Lua setter, with no ABI conversion. The engine global is already resolved by three existing code proofs. */
    tv engine_rva = tm_path(context, "targets", "engine", NULL);
    if (!tm_truthy(engine_rva)) tm_error("binding_engine_proof_missing");
    double root_at = tm_num(tm_gets(context, "base")) + tm_num(engine_rva);
    double engine = EPointer(env, root_at);
    double material_api = EPointer(env, engine + 0x28);
    double api_setter = EPointer(env, material_api + 0x80);
    if (!(EExec(env, api_setter, 32) == owner)) tm_error("binding_native_image_changed");
    RET1(T("entry", N(entry), "setter", N(setter), "api_setter", N(api_setter), "owner", N(owner), "actual", actual, "imports", imports,
           "root_at", N(root_at), "engine", N(engine), "material_api", N(material_api), "get", tm_gets(env, "get"), "pointer",
           tm_gets(env, "pointer"), "executable", tm_gets(env, "executable")));
}

/* ---- resolve and bind ------------------------------------------------------------------------------------------------ */
/* env of bind: api, context, p (the probe result), link_code, setter_code, invoke */
static void ContractCurrent(tv env)
{
    tv api = tm_gets(env, "api"), p = tm_gets(env, "p");
    tm_call(tm_gets(api, "check"), 0, NULL, NULL);
    double entry = tm_num(tm_gets(p, "entry")), setter = tm_num(tm_gets(p, "setter")), api_setter = tm_num(tm_gets(p, "api_setter"));
    double owner = tm_num(tm_gets(p, "owner"));
    tv actual = tm_gets(p, "actual"), link_code = tm_gets(env, "link_code");
    if (!(tm_eq(EGet(p, entry, (double)tm_slen(actual)), actual) && tm_eq(EGet(p, setter, 32), tm_gets(env, "setter_code"))))
        tm_error("binding_code_changed");
    if (!(EExec(p, entry, (double)tm_slen(actual)) == owner && EExec(p, setter, 32) == owner)) tm_error("binding_image_changed");
    if (tm_truthy(link_code))
        if (!(EExec(p, api_setter, 5) == owner && tm_eq(EGet(p, api_setter, 5), link_code))) tm_error("binding_native_link_changed");
    TM_IPAIRS(tm_gets(p, "imports"), i, v)
    {
        if (!(EPointer(p, tm_num(tm_gets(v, "slot"))) == tm_num(tm_gets(v, "target")))) tm_error("binding_import_changed");
    }
    double root_at = tm_num(tm_gets(p, "root_at")), engine = tm_num(tm_gets(p, "engine")), material_api = tm_num(tm_gets(p, "material_api"));
    if (!(EPointer(p, root_at) == engine && EPointer(p, engine + 0x28) == material_api && EPointer(p, material_api + 0x80) == api_setter))
        tm_error("binding_api_changed");
}

static void Current(tv env, tv s)
{
    tv p = tm_gets(env, "p"), context = tm_gets(env, "context");
    tv thumbnail = tm_path(context, "targets", "thumbnail", NULL);
    if (!tm_truthy(thumbnail)) tm_error("assertion failed!");
    double m = EPointer(p, tm_num(tm_gets(context, "base")) + tm_num(thumbnail));
    if (!(tm_numeq(tm_gets(s, "manager"), m) && tm_numeq(tm_gets(s, "resource"), EPointer(p, m + 0x2b68)))) tm_error("binding_atlas_changed");
    tv item = tm_gets(s, "preview");
    if (!tm_truthy(item)) tm_error("binding_preview_missing");
    tv group = tm_gets(item, "group"), index = tm_gets(item, "index");
    if (!(tm_isnum(group) && group.n == floor(group.n) && group.n >= 0 && group.n < 6 && tm_isnum(index) && index.n == floor(index.n) && index.n >= 0 &&
          index.n < 15))
        tm_error("binding_slot_bounds");
    tv descriptor = EGet(p, tm_num(tm_gets(item, "at")), 0x58);
    if (!(U32(descriptor, 8) == 3 && U32(descriptor, 0x3c) == group.n && U32(descriptor, 0x40) == index.n)) tm_error("binding_descriptor_changed");
    double g = m + group.n * 0x718;
    tv header = EGet(p, g + 0x728, 8);
    if (!(U32(header, 0) == 8 && U32(header, 4) > index.n && U32(header, 4) <= 15)) tm_error("binding_group_not_ready");
    tv token = EGet(p, g + index.n * 0x78 + 0x38, 8);
    if (tm_eq(token, CAT(X1(DK_Native_pack, N(4294967295.0)), X1(DK_Native_pack, N(0))))) tm_error("binding_slot_invalid");
    if (tm_truthy(tm_gets(item, "token")) && !tm_eq(token, tm_gets(item, "token"))) tm_error("binding_slot_replaced");
    EGet(p, tm_num(tm_gets(s, "resource")), 8); /* readability only; no dereferencing via FFI */
}

/* self:bind(e, gui, material, s) */
static int Bind(tv env, int argc, const tv* argv, tv* rets)
{
    tv e = ARG(1), gui = ARG(2), material = ARG(3), s = ARG(4);
    ContractCurrent(env);
    Current(env, s);
    /* Only obtain a material from the GUI supplied by our display. The Lua C wrapper uses lua_touserdata(arg1). */
    tv instance = NIL;
    tv getter = tm_istab(e) && tm_istab(tm_gets(e, "Gui")) ? tm_gets(tm_gets(e, "Gui"), "material") : NIL;
    if (tm_isfn(getter)) instance = tm_call1(getter, 2, A(gui, material));
    if (!tm_truthy(instance)) tm_error("binding_gui_material_missing");
    /* assert(type(instance)=='userdata'): this runtime has no Lua userdata, so no GUI material can be bound; the
     * remaining steps of the original (read the material, invoke the setter, read back its resource rows) never run. */
    tm_error("binding_gui_material_type");
}

TM_EXPORT(DK_PreviewBinding_resolve)
{
    tv api = ARG(0), context = ARG(1);
    tv p = X1(DK_PreviewBinding_probe, api, context, ARG(2), ARG(3));
    double setter = tm_num(tm_gets(p, "setter")), api_setter = tm_num(tm_gets(p, "api_setter"));
    tv link_code = NIL;
    if (api_setter != setter)
    {
        link_code = EGet(p, api_setter, 5);
        if (!(tm_byte(link_code, 1) == 0xe9 && api_setter + 5 + Signed(U32(link_code, 1)) == setter))
            tm_throw(TM_FORMAT("binding_native_api_crosslink: Lua=%X native=%X", N(setter), N(api_setter)));
    }
    tv setter_code = EGet(p, setter, 32);
    tv invoke = dk_pv_native_fn(setter, "void (*)(void *,uint32_t,void *)");
    tv self = T("entry", tm_gets(p, "entry"), "setter", N(setter), "api_setter", N(api_setter), "link",
                S(tm_truthy(link_code) ? "verified_tail_jump" : "same_entry"));
    tv env = T("api", api, "context", context, "p", p, "link_code", link_code, "setter_code", setter_code, "invoke", invoke);
    tm_sets(self, "bind", tm_fn(Bind, env));
    RET1(self);
}

TM_EXPORT(DK_PreviewBinding_locate)
{
    tv e = ARG(1);
    if (!tm_istab(e)) tm_error("attempt to index local 'e' (a %s value)", tm_typename(e));
    tv material = tm_gets(e, "Material");
    if (!tm_istab(material)) tm_error("attempt to index field 'Material' (a %s value)", tm_typename(material));
    tv set_resource = tm_assert(tm_gets(material, "set_resource"), NIL);
    (void)set_resource;
    /* jit.util.funcinfo(fn).addr: the C address of a Lua C function. No function value here has one. */
    tm_error("binding_c_function_missing");
}

TM_EXPORT(DK_PreviewBinding_new)
{
    tv r[TM_MAXRET];
    XN(DK_PreviewBinding_locate, r, ARG(0), ARG(2));
    RET1(X1(DK_PreviewBinding_resolve, ARG(0), ARG(1), r[0], r[1]));
}
