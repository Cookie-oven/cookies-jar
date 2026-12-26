/* SkinPreviews' nested Probe (original lines 6126-6317) and Native (6318-6356).
 *
 * Probe: the read-only resolver of the thumbnail renderer's code and globals in game.dll, from SPEC (the recorded
 * signatures, dk_json_data("SkinPreviewsSpec")): it reads the PE layout through `read`, scans every executable
 * section in chunks (with an overlap so no signature is split), then validates each match (code in executable
 * sections, globals in read-only data, jump tables, RIP-relative cross references, helper calls).
 * Native: checked accessors and function bindings shared by PreviewBinding and Thumbnails. VirtualQuery and the
 * function-pointer casts of the original become dk_pv_virtual_query and dk_pv_native_fn. */
#include "dk_pv.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/* ---- byte helpers (the original's u16/u32 on strings) ------------------------------------------------------------- */
static const unsigned char* Bytes(tv s) { return (const unsigned char*)tm_cstr(s); }
static double U16(tv s, double o)
{
    /* s:byte(o+1)+s:byte(o+2)*256 (callers check lengths first) */
    size_t n = tm_slen(s);
    if (o < 0 || o + 2 > (double)n) tm_error("attempt to perform arithmetic on a nil value");
    const unsigned char* b = Bytes(s);
    return b[(size_t)o] + b[(size_t)o + 1] * 256.0;
}
static double U32a(tv s, double o, const char* why)
{
    if (!(tm_isstr(s) && o >= 0 && o + 4 <= (double)tm_slen(s))) tm_error("%s", why);
    const unsigned char* b = Bytes(s) + (size_t)o;
    return b[0] + b[1] * 256.0 + b[2] * 65536.0 + b[3] * 16777216.0;
}
static double PU32(tv s, double o) { return U32a(s, o, "short_u32"); }

/* unhex: s:gsub('..', function(v) return string.char(tonumber(v, 16)) end) */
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

/* string.find(data, anchor, at, true) without memmem (absent from the Windows CRT) */
static const unsigned char* Find(const unsigned char* h, size_t hn, const unsigned char* n, size_t nn)
{
    if (nn == 0) return h;
    if (hn < nn) return NULL;
    const unsigned char* end = h + hn - nn;
    for (const unsigned char* p = h; p <= end; p++)
    {
        p = (const unsigned char*)memchr(p, n[0], (size_t)(end - p) + 1);
        if (!p) return NULL;
        if (!memcmp(p, n, nn)) return p;
    }
    return NULL;
}

static int Inside(tv sections, double rva, double size, int want_read, int want_exec)
{
    /* predicate kinds the original used: read and execute (1,1); read and not execute (1,0) */
    TM_IPAIRS(sections, i, s)
    {
        double srva = tm_num(tm_gets(s, "rva")), ssize = tm_num(tm_gets(s, "size"));
        if (rva >= srva && rva + size <= srva + ssize)
        {
            int r = tm_truthy(tm_gets(s, "read")), x = tm_truthy(tm_gets(s, "execute"));
            if (want_exec ? (r && x) : (r && !x)) return 1;
        }
    }
    return 0;
}

TM_EXPORT(DK_Probe_canonical_identity)
{
    tv bytes = ARG(0);
    if (!tm_isstr(bytes) || tm_slen(bytes) < 200 || tm_slen(bytes) > 8192) RET1(NIL);
    const unsigned char* b = Bytes(bytes);
    if (memcmp(b, "MZ", 2) || memcmp(b + 64, "PE\0\0", 4) || U16(bytes, 68) != 0x8664 || U16(bytes, 88) != 0x20b) RET1(NIL);
    double pe = PU32(bytes, 60), count = U16(bytes, 70), optional = U16(bytes, 84);
    if (pe < 64 || pe > 65536 || count < 1 || count > 96 || optional < 112 || optional > 4096 ||
        (double)tm_slen(bytes) != 64 + 24 + optional + 40 * count)
        RET1(NIL);
    RET1(CAT(tm_sub(bytes, 1, 112), SL("\0\0\0\0\0\0\0\0", 8), tm_sub1(bytes, 121)));
}

/* ---- image layout ------------------------------------------------------------------------------------------------- */
typedef struct Image { tv read; double base; } Image;

static tv Get(const Image* im, double o, double n)
{
    tv bytes = tm_call1(im->read, 2, A(N(im->base + o), N(n)));
    if (!(tm_isstr(bytes) && (double)tm_slen(bytes) == n)) tm_error("module_unreadable");
    return bytes;
}

/* returns the sections; *stamp, *identity */
static tv ImageLayout(const Image* im, double* stamp, tv* identity)
{
    tv dos = Get(im, 0, 64);
    if (memcmp(Bytes(dos), "MZ", 2)) tm_error("invalid_dos");
    double pe = PU32(dos, 60);
    if (!(pe >= 64 && pe <= 65536)) tm_error("invalid_pe_offset");
    tv h = Get(im, pe, 88);
    if (!(!memcmp(Bytes(h), "PE\0\0", 4) && U16(h, 4) == 0x8664 && U16(h, 24) == 0x20b)) tm_error("invalid_pe");
    double count = U16(h, 6), optional = U16(h, 20), size = PU32(h, 80);
    if (!(count >= 1 && count <= 96 && optional >= 112 && optional <= 4096 && size <= 536870912)) tm_error("invalid_layout");
    tv sections = tm_tab();
    tv parts = tm_tab();
    tm_push(parts, dos);
    tm_push(parts, Get(im, pe, 24 + optional));
    for (double i = 0; i <= count - 1; i++)
    {
        tv s = Get(im, pe + 24 + optional + i * 40, 40);
        tm_push(parts, s);
        double rva = PU32(s, 12), length = PU32(s, 8), flags = PU32(s, 36);
        if (length > 0)
        {
            if (!(rva >= 4096 && rva + length <= size)) tm_error("invalid_section");
            TM_IPAIRS(sections, k, other)
            {
                double orva = tm_num(tm_gets(other, "rva")), osize = tm_num(tm_gets(other, "size"));
                if (!(rva + length <= orva || rva >= orva + osize)) tm_error("overlap");
            }
            uint32_t f = (uint32_t)flags;
            tm_push(sections, T("rva", N(rva), "size", N(length), "read", B((f & 0x40000000u) != 0), "execute", B((f & 0x20000000u) != 0)));
        }
    }
    *stamp = PU32(h, 8);
    tv canonical = X1(DK_Probe_canonical_identity, tm_tconcat(parts, "", 1, -1));
    if (!tm_truthy(canonical)) tm_error("invalid_identity");
    *identity = canonical;
    return sections;
}

static const char* kFields[] = {"name", "hex", "mask", "anchor_offset", "anchor", "reference_offset", "target", "count", "count_offset", "stride",
                                "kind", "image_base_offset", "table_offset", "table_count", "call_offset", "callee", "global_reference_offset",
                                "global_target"};
/* pattern_key(spec): unused by the original's resolve, kept for completeness */
static tv PatternKey(tv spec) __attribute__((unused));
static tv PatternKey(tv spec)
{
    tv values = tm_tab();
    for (size_t i = 0; i < sizeof kFields / sizeof kFields[0]; i++) tm_push(values, tm_tostring(tm_gets(spec, kFields[i])));
    return tm_tconcat(values, ":", 1, -1);
}

static tv PatternsNew(double* overlap)
{
    tv spec = dk_json_data("SkinPreviewsSpec");
    tv patterns = tm_tab();
    *overlap = 0;
    TM_IPAIRS(spec, i, s)
    {
        tv p = T("spec", s, "bytes", Unhex(tm_gets(s, "hex")), "mask", Unhex(tm_gets(s, "mask")), "anchor", Unhex(tm_gets(s, "anchor")));
        size_t nb = tm_slen(tm_gets(p, "bytes"));
        if (!(nb > 0 && nb == tm_slen(tm_gets(p, "mask")) && tm_slen(tm_gets(p, "anchor")) > 0)) tm_error("invalid_pattern");
        tm_push(patterns, p);
        if ((double)nb - 1 > *overlap) *overlap = (double)nb - 1;
    }
    return patterns;
}

static double Signed(double d) { return d >= 2147483648.0 ? d - 4294967296.0 : d; }
#define SPEC(p, k) tm_gets(tm_gets((p), "spec"), (k))

static tv Validate(const Image* im, tv sections, double stamp, tv identity, tv patterns)
{
    tv targets = tm_tab(), codes = tm_tab();
    TM_IPAIRS(patterns, i, p)
    {
        tv rva = tm_gets(p, "rva"), actual = tm_gets(p, "actual");
        if (!tm_truthy(rva)) tm_throw(CAT(S("unsupported_signature:"), SPEC(p, "name")));
        if (!Inside(sections, rva.n, (double)tm_slen(actual), 1, 1)) tm_error("invalid_code_proof");
        if (tm_eqs(SPEC(p, "kind"), "code"))
        {
            if (tm_truthy(SPEC(p, "table_offset")))
            {
                /* The indexed displacement is an image RVA, not a structure offset. Resolve it from the matching current
                 * code. */
                double reference = tm_num(SPEC(p, "image_base_offset"));
                double disp = Signed(PU32(actual, reference + 3));
                if (!(rva.n + reference + 7 + disp == 0)) tm_error("invalid_image_base_reference");
                double table_rva = PU32(actual, tm_num(SPEC(p, "table_offset")));
                tv count = SPEC(p, "table_count");
                if (!(tm_truthy(count) && count.n >= 1 && count.n <= 256 && Inside(sections, table_rva, count.n * 4, 1, 1))) tm_error("invalid_jump_table");
            }
            tm_set(codes, SPEC(p, "name"), rva);
        }
        else
        {
            double reference = tm_num(SPEC(p, "reference_offset"));
            double displacement = Signed(PU32(actual, reference + 3));
            double target = rva.n + reference + 7 + displacement;
            if (!Inside(sections, target, 8, 1, 0)) tm_error("invalid_global");
            tv role = tm_or(SPEC(p, "target"), S("manager"));
            tv known = tm_get(targets, role);
            if (!(!tm_truthy(known) || tm_numeq(known, target))) tm_throw(CAT(S("conflicting_"), role));
            tm_sets(p, "count", SPEC(p, "count"));
            if (tm_truthy(SPEC(p, "count_offset")))
            {
                double o = tm_num(SPEC(p, "count_offset"));
                tv mask = tm_gets(p, "mask");
                /* This proven loop uses cmp edx, sign-extended imm8 (83 FA). Only its bound varies; never accept a changed
                 * instruction or infer the extent by reading until an empty record. */
                if (!(o >= 2 && o < (double)tm_slen(actual) && tm_eq(tm_sub(actual, o - 1, o), SL("\203\372", 2)) && tm_byte(mask, o - 1) == 255 &&
                      tm_byte(mask, o) == 255 && tm_byte(mask, o + 1) == 0))
                    tm_error("invalid_count_instruction");
                tm_sets(p, "count", N(tm_byte(actual, o + 1)));
                double c = tm_num(tm_gets(p, "count"));
                if (!(c > 0 && c < 128)) tm_error("invalid_table_count");
            }
            double span = tm_numor(tm_or(tm_gets(p, "count"), N(1)), 1) * tm_numor(tm_or(SPEC(p, "stride"), N(8)), 8);
            if (!(span >= 8 && span <= 65536 && Inside(sections, target, span, 1, 0))) tm_error("invalid_target_span");
            tm_set(targets, role, N(target));
        }
        if (!tm_eq(Get(im, rva.n, (double)tm_slen(actual)), actual)) tm_error("code_changed");
    }
    TM_IPAIRS(patterns, j, p)
    {
        tv actual = tm_gets(p, "actual");
        double rva = tm_num(tm_gets(p, "rva"));
        if (tm_truthy(SPEC(p, "global_reference_offset")))
        {
            double o = tm_num(SPEC(p, "global_reference_offset"));
            double d = Signed(PU32(actual, o + 3));
            if (!tm_numeq(tm_get(targets, SPEC(p, "global_target")), rva + o + 7 + d)) tm_error("helper_global_mismatch");
        }
        if (tm_truthy(SPEC(p, "call_offset")))
        {
            double o = tm_num(SPEC(p, "call_offset"));
            if (tm_byte(actual, o + 1) != 0xe8) tm_error("invalid_helper_call");
            double d = Signed(PU32(actual, o + 1));
            if (!tm_numeq(tm_get(codes, SPEC(p, "callee")), rva + o + 5 + d)) tm_error("helper_call_mismatch");
        }
    }
    tv manager = tm_gets(targets, "thumbnail");
    if (!tm_truthy(manager)) tm_error("assertion failed!");
    return T("base", N(im->base), "manager", manager, "proofs", patterns, "stamp", N(stamp), "identity", identity, "targets", targets, "codes", codes);
}

TM_EXPORT(DK_Probe_resolve)
{
    Image im = {ARG(0), tm_num(ARG(1))};
    tv pause = ARG(2), chunk_v = ARG(3);
    if (!tm_truthy(pause)) pause = tm_noop_fn();
    if (!tm_truthy(chunk_v)) chunk_v = N(262144);
    if (!(tm_isnum(chunk_v) && chunk_v.n == floor(chunk_v.n) && chunk_v.n >= 4096 && chunk_v.n <= 262144)) tm_error("invalid_chunk_size");
    double chunk = chunk_v.n;
    double stamp;
    tv identity;
    tv sections = ImageLayout(&im, &stamp, &identity);
    double overlap;
    tv patterns = PatternsNew(&overlap);
    double total = 0;
    TM_IPAIRS(sections, i, s)
    {
        if (tm_truthy(tm_gets(s, "execute")))
        {
            total += tm_num(tm_gets(s, "size"));
            if (!(tm_truthy(tm_gets(s, "read")) && total <= 134217728)) tm_error("invalid_code_section");
        }
    }
    double scanned = 0;
    TM_IPAIRS(sections, k, s)
    {
        if (!tm_truthy(tm_gets(s, "execute"))) continue;
        double srva = tm_num(tm_gets(s, "rva")), ssize = tm_num(tm_gets(s, "size"));
        tv tail = S("");
        for (double offset = 0; offset <= ssize - 1; offset += chunk)
        {
            double len = fmin(chunk, ssize - offset);
            tv data = tm_concat2(tail, Get(&im, srva + offset, len));
            double origin = srva + offset - (double)tm_slen(tail);
            const unsigned char* d = Bytes(data);
            size_t dn = tm_slen(data);
            TM_IPAIRS(patterns, q, p)
            {
                tv anchor = tm_gets(p, "anchor"), bytes = tm_gets(p, "bytes"), mask = tm_gets(p, "mask");
                size_t an = tm_slen(anchor), bn = tm_slen(bytes);
                const unsigned char *ab = Bytes(anchor), *bb = Bytes(bytes), *mb = Bytes(mask);
                double anchor_offset = tm_num(SPEC(p, "anchor_offset"));
                size_t at = 0; /* 0-based (the original's at - 1) */
                int candidates = 0;
                for (;;)
                {
                    const unsigned char* f = at <= dn ? Find(d + at, dn - at, ab, an) : NULL;
                    if (!f) break;
                    double found = (double)(f - d) + 1;
                    candidates++;
                    if (candidates > 4096) tm_error("too_many_candidates");
                    double start = found - anchor_offset;
                    int ok = start >= 1 && start + (double)bn - 1 <= (double)dn;
                    if (ok)
                        for (size_t b = 0; b < bn; b++)
                            if (mb[b] != 0 && d[(size_t)start - 1 + b] != bb[b]) { ok = 0; break; }
                    if (ok)
                    {
                        double rva = origin + start - 1;
                        tv prev = tm_gets(p, "rva");
                        if (!(!tm_truthy(prev) || prev.n == rva)) tm_throw(CAT(S("ambiguous_signature:"), SPEC(p, "name")));
                        tm_sets(p, "rva", N(rva));
                        tm_sets(p, "actual", tm_sub(data, start, start + (double)bn - 1));
                    }
                    at = (size_t)found; /* at = found + 1 (1-based) */
                }
            }
            scanned += len;
            tail = tm_sub1(data, fmax(1, (double)tm_slen(data) - overlap + 1));
            tm_call(pause, 2, A(N(scanned), N(total)), NULL);
        }
    }
    tv missing = tm_tab();
    TM_IPAIRS(patterns, m, p) { if (!tm_truthy(tm_gets(p, "rva"))) tm_push(missing, SPEC(p, "name")); }
    if (tm_len(missing) != 0) tm_throw(CAT(S("unsupported_signature:"), tm_tconcat(missing, ",", 1, -1)));
    RET1(Validate(&im, sections, stamp, identity, patterns));
}

/* ---- Native --------------------------------------------------------------------------------------------------------- */
TM_EXPORT(DK_Native_u32) { RET1(N(U32a(ARG(0), tm_num(ARG(1)), "native_short_read"))); }

TM_EXPORT(DK_Native_pack)
{
    double n = tm_num(ARG(0));
    if (!(n >= 0 && n < 4294967296.0 && n == floor(n))) tm_error("native_integer");
    unsigned char s[4];
    for (int i = 0; i < 4; i++) { s[i] = (unsigned char)tm_fmod_lua(n, 256); n = floor(n / 256); }
    RET1(SL(s, 4));
}

int (*dk_pv_query_hook)(double at, unsigned char out[48]);
tv dk_pv_virtual_query(double at)
{
    unsigned char b[48];
    memset(b, 0, sizeof b);
    int got = 0;
    if (dk_pv_query_hook) got = dk_pv_query_hook(at, b);
#ifdef _WIN32
    else
    {
        MEMORY_BASIC_INFORMATION m;
        if (at >= 0 && VirtualQuery((const void*)(uintptr_t)at, &m, sizeof m) == sizeof m)
        {
            memcpy(b, &m, 48);
            got = 48;
        }
    }
#endif
    return got == 48 ? SL(b, 48) : NIL;
}

static int NativeFnCall(tv env, int argc, const tv* argv, tv* rets)
{
    double at = tm_num(tm_gets(env, "at"));
    uint64_t a[8];
    if (argc > 8) argc = 8;
    for (int i = 0; i < argc; i++)
    {
        tv v = argv[i];
        a[i] = tm_isnil(v) ? 0 : tm_isbool(v) ? (uint64_t)(v.b ? 1 : 0) : tm_isnum(v) ? (uint64_t)(int64_t)v.n : 0;
    }
    uint64_t r = dk_native(at, argc, a);
    const char* decl = tm_cstr(tm_gets(env, "decl"));
    if (!strncmp(decl, "void (", 6)) return 0;
    if (!strncmp(decl, "int (", 5)) RET1(N((double)(int32_t)(uint32_t)r));
    if (!strncmp(decl, "uint32_t (", 10)) RET1(N((double)(uint32_t)r));
    if (!strncmp(decl, "bool (", 6)) RET1(B((r & 0xff) != 0));
    RET1(N((double)r)); /* a pointer */
}
tv dk_pv_native_fn(double at, const char* decl) { return tm_fn(NativeFnCall, T("at", N(at), "decl", S(decl))); }

/* Native.new(api, context): self.get/ptr/verify/fn */
static int NGet(tv env, int argc, const tv* argv, tv* rets)
{
    tv api = tm_gets(env, "api");
    tv r = tm_call1(tm_gets(api, "read"), 2, A(ARG(0), ARG(1)));
    /* return assert(api.read(at, n), 'native_unreadable'): assert returns its arguments */
    RET2(tm_assert(r, S("native_unreadable")), S("native_unreadable"));
}
static int NPtr(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = tm_gets(env, "self");
    tv s = tm_call1(tm_gets(self, "get"), 2, A(ARG(0), N(8)));
    double n = U32a(s, 0, "native_short_read") + U32a(s, 4, "native_short_read") * 4294967296.0;
    if (!(n >= 65536 && n < 140737488355328.0)) tm_error("native_pointer");
    RET1(N(n));
}
static int NVerify(tv env, int argc, const tv* argv, tv* rets)
{
    tv api = tm_gets(env, "api"), context = tm_gets(env, "context"), self = tm_gets(env, "self");
    tm_call(tm_gets(api, "check"), 0, NULL, NULL);
    double base = tm_num(tm_gets(context, "base"));
    TM_IPAIRS(tm_gets(context, "proofs"), i, p)
    {
        tv actual = tm_gets(p, "actual");
        tv got = tm_call1(tm_gets(self, "get"), 2, A(N(base + tm_num(tm_gets(p, "rva"))), N((double)tm_slen(actual))));
        if (!tm_eq(got, actual)) tm_error("native_code_changed");
    }
    return 0;
}
static int NFn(tv env, int argc, const tv* argv, tv* rets)
{
    tv context = tm_gets(env, "context");
    tv name = ARG(0), decl = ARG(1);
    tv code = tm_get(tm_gets(context, "codes"), name);
    if (!tm_truthy(code)) tm_throw(CAT(S("native_proof_missing:"), name));
    double at = tm_num(tm_gets(context, "base")) + tm_num(code);
    tv s = dk_pv_virtual_query(at);
    if (!tm_isstr(s)) tm_error("native_query_failed");
    double state = U32a(s, 32, "native_short_read"), protect = U32a(s, 36, "native_short_read");
    if (!(state == 0x1000 && (protect == 0x10 || protect == 0x20 || protect == 0x40 || protect == 0x80))) tm_error("native_not_executable");
    RET1(dk_pv_native_fn(at, tm_cstr(decl)));
}

TM_EXPORT(DK_Native_new)
{
    tv api = ARG(0), context = ARG(1);
    tv self = tm_tab();
    tv env = T("api", api, "context", context, "self", self);
    tm_sets(self, "get", tm_fn(NGet, env));
    tm_sets(self, "ptr", tm_fn(NPtr, env));
    tm_sets(self, "verify", tm_fn(NVerify, env));
    tm_sets(self, "fn", tm_fn(NFn, env));
    RET1(self);
}
