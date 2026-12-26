/* PrivatePatches (original lines 425-486) and Compat (634-806): the game-build resolver. Every native address
 * DiverKit uses is found by code signature (COMPAT_SPEC, the original's embedded JSON) in game.dll's executable
 * sections, never by a remembered offset; the private build recognizes (never installs) two known patches. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "dk_sup.h"

#include <math.h>
#include <string.h>

static double Game(tv context) { return tm_num(tm_gets(context, "game")); }
/* committed executable memory (a hook trampoline another mod placed): VirtualQuery, or the test process's flags */
/* committed, readable, non-executable memory outside the image (a table HellForge moved out of game.dll to make room
 * for mod-added content, with the code's references re-pointed at it): the whole region, as a pseudo section */
static int dk_compat_data_region(double at, double* base, double* size, int* writable)
{
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mbi;
    if (!(at >= 0x10000) || !VirtualQuery((void*)(uintptr_t)at, &mbi, sizeof mbi)) return 0;
    DWORD p = mbi.Protect;
    if (mbi.State != MEM_COMMIT || (p & PAGE_GUARD) || (p & PAGE_NOACCESS)) return 0;
    if (p & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) return 0;
    if (!(p & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY))) return 0;
    *base = (double)(uintptr_t)mbi.BaseAddress, *size = (double)mbi.RegionSize;
    *writable = (p & (PAGE_READWRITE | PAGE_WRITECOPY)) != 0;
    return 1;
#else
    if (!(at >= 0x10000) || !tm_mem_writable_data((uint64_t)at, 8)) return 0;
    *base = at, *size = 4096, *writable = 1; /* tests: the simulated process's writable data */
    return 1;
#endif
}

static int dk_compat_hooked_target(double at)
{
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION mbi;
    if (!(at >= 0x10000) || !VirtualQuery((void*)(uintptr_t)at, &mbi, sizeof mbi)) return 0;
    return mbi.State == MEM_COMMIT && !(mbi.Protect & PAGE_GUARD) &&
           (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
#else
    return at >= 0x10000 && tm_mem_executable_image((uint64_t)at);
#endif
}

static tv ReadAt(double at, double n) { return dk_read(N(at), n); }

/* ---- PrivatePatches ---------------------------------------------------------------------------------------------- */
/* PRIVATE BUILD ONLY. Recognize the supplied CE patches; never install one. */
static double Signed32(tv s, double at)
{
    int b[4];
    tm_bytes(s, at, at + 3, b, 4);
    double v = b[0] + b[1] * 256.0 + b[2] * 65536.0 + b[3] * 16777216.0;
    return v >= 2147483648.0 ? v - 4294967296.0 : v;
}
static tv Replace(tv s, double at, double n, tv value) { return CAT(tm_sub(s, 1, at), value, tm_sub1(s, at + n + 1)); }
static tv Bytes(const char* hex) { return tm_unhex(S(hex)); }

static void Event(tv context, const char* key, tv name, const char* detail)
{
    tv report = tm_gets(context, "private_report");
    if (!tm_truthy(report)) return;
    tv reported = tm_gets(context, "private_reported");
    if (!tm_truthy(reported)) { reported = tm_tab(); tm_sets(context, "private_reported", reported); }
    tv value = CAT(name, S(":"), S(detail));
    tv k = CAT(S(key), value);
    if (tm_truthy(tm_get(reported, k))) return;
    tm_set(reported, k, B(1));
    tm_call(report, 2, A(S(key), value), NULL);
}

static int Trampoline(tv context, double site, tv hook, tv original)
{
    if (tm_slen(hook) != 7 || tm_byte(hook, 1) != 0xe9 || !tm_eqs(tm_sub1(hook, 6), "\x90\x90")) return 0;
    double target = site + 5 + Signed32(hook, 2);
    tv code = ReadAt(Game(context) + target, 52);
    if (!tm_truthy(code) || tm_slen(code) != 52) return 0;
    /* Exact Unlock All V2/A loop, original displaced load, then return. SIB encodings may commute the two unscaled
     * address registers. */
    tv prefix = tm_concat2(Bytes("5351529cbb"), tm_sub(original, 4, 7));
    tv loop = Bytes("8b4c180485c97413488d0c18ba02000000891181c3b8000000ebe59d5a595b");
    tv actual = tm_sub(code, 10, 40);
    if (tm_byte(actual, 3) == 0x03) actual = Replace(actual, 2, 1, SL("\x18", 1));
    if (tm_byte(actual, 12) == 0x03) actual = Replace(actual, 11, 1, SL("\x18", 1));
    if (!tm_eq(tm_sub(code, 1, 9), prefix) || !tm_eq(actual, loop)) return 0;
    tv restored = tm_sub(code, 41, 47);
    if (tm_byte(restored, 3) == 0x08) restored = Replace(restored, 2, 1, SL("\x01", 1));
    return tm_eq(restored, original) && tm_byte(code, 48) == 0xe9 && target + 52 + Signed32(code, 49) == site + 7;
}

/* cookie.1: 1 when bytes [offset, offset + n) of the two strings agree everywhere but inside the pattern's catalogue
 * references (cat: the spec's "catalogue" list of {offset, kind, k}, 4 bytes each; nil for none) */
static int SameButCatalogue(tv actual, tv expected, double offset, double n, tv cat)
{
    const unsigned char* a = (const unsigned char*)tm_cstr(actual);
    const unsigned char* b = (const unsigned char*)tm_cstr(expected);
    for (double i = offset; i < offset + n; i++)
    {
        if (a[(size_t)i] == b[(size_t)i]) continue;
        int covered = 0;
        if (tm_truthy(cat))
        {
            TM_IPAIRS(cat, ci, c)
            {
                double at = tm_num(tm_gets(c, "offset"));
                if (i >= at && i < at + 4) covered = 1;
            }
        }
        if (!covered) return 0;
    }
    return 1;
}

/* cat: the pattern's catalogue references while matching against the recorded signature (resolve), nil otherwise */
static tv Normalize(tv context, tv name, double rva, tv actual, tv expected, tv cat)
{
    if (!tm_truthy(actual) || tm_slen(actual) != tm_slen(expected)) return NIL;
    if (!tm_eqs(name, "stratagem_available") && !tm_eqs(name, "extra_booster_offer_owned")) return actual;
    double size = tm_eqs(name, "stratagem_available") ? 5 : 7;
    if (!tm_eq(tm_sub(actual, 1, size), tm_sub(expected, 1, size)))
    {
        if (!tm_eq(tm_sub(actual, 1, size), tm_concat2(Bytes("b001c3"), tm_rep(SL("\xcc", 1), (int)size - 3))))
        {
            Event(context, "compat.private_rejected", name, "unknown_entry_patch");
            return NIL;
        }
        actual = Replace(actual, 0, size, tm_sub(expected, 1, size));
        Event(context, "compat.private_patch", name, size == 5 ? "return_true_5" : "return_true_7");
    }
    if (tm_eqs(name, "extra_booster_offer_owned"))
    {
        double offset = 71;
        tv original = tm_sub(expected, offset + 1, offset + 7);
        tv hook = tm_sub(actual, offset + 1, offset + 7);
        /* cookie.1: the game's own instruction with only its catalogue reference re-pointed (HellForge 0.5 moves the
         * progression's item block and rewrites the displacement, see below) differs from the recorded signature in
         * that reference alone: it is no hook, and is kept as this game has it. The proofs (Verify) hold this game's
         * own bytes and are compared whole, as the original did. */
        if (!tm_eq(hook, original) && !SameButCatalogue(actual, expected, offset, 7, cat))
        {
            if (!Trampoline(context, rva + offset, hook, original))
            {
                Event(context, "compat.private_rejected", name, "unrecognized_v2_trampoline");
                return NIL;
            }
            actual = Replace(actual, offset, 7, original);
            Event(context, "compat.private_patch", name, "unlock_all_v2_verified");
        }
    }
    return actual;
}

TM_EXPORT(DK_PrivatePatches_normalize) { RET1(Normalize(ARG(0), ARG(1), tm_num(ARG(2)), ARG(3), ARG(4), NIL)); }

/* ---- Compat ------------------------------------------------------------------------------------------------------- */
static tv Spec(void) { return dk_json_data("CompatSpec"); }
static double U16(tv s, double at) { return tm_byte(s, at + 1) + 256.0 * tm_byte(s, at + 2); }

/* inside(sections, at, size, predicate); predicate 0 none, 1 read-only data, 2 readable non-executable */
static int Inside(tv sections, double at, double size, int predicate)
{
    TM_IPAIRS(sections, i, s)
    {
        double rva = tm_num(tm_gets(s, "rva")), sz = tm_num(tm_gets(s, "size"));
        if (at >= rva && at + size <= rva + sz)
        {
            int r = tm_truthy(tm_gets(s, "read")), w = tm_truthy(tm_gets(s, "write")), x = tm_truthy(tm_gets(s, "execute"));
            if (predicate == 0 || (predicate == 1 && r && !w && !x) || (predicate == 2 && r && !x)) return 1;
        }
    }
    return 0;
}

double dk_compat_address(tv context, double reference)
{
    tv compat = tm_gets(context, "compat");
    tv v = tm_truthy(compat) ? tm_get(tm_gets(compat, "addresses"), N(reference)) : NIL;
    if (!tm_truthy(v)) tm_throw(TM_FORMAT("Unresolved game address: %X", N(reference)));
    return tm_num(v);
}
/* assert(value, message) returns both: the original's callers take the first */
TM_EXPORT(DK_Compat_address) { RET2(N(dk_compat_address(ARG(0), tm_num(ARG(1)))), TM_FORMAT("Unresolved game address: %X", ARG(1))); }

static int HasRelocated(tv sections)
{
    TM_IPAIRS(sections, i, s) if (tm_truthy(tm_gets(s, "relocated"))) return 1;
    return 0;
}

int dk_compat_readonly(tv context, double at, double size)
{
    double offset = at - Game(context);
    tv compat = tm_gets(context, "compat");
    tv sections = tm_gets(compat, "sections");
    if (Inside(sections, offset, size, 1)) return 1;
    /* HellForge difference: once HellForge moved a table out of game.dll (a relocated section), what it points at
     * (a mod stratagem's name) is HellForge's memory: accept readable, non-executable memory outside the image. */
    double image = tm_numor(tm_gets(compat, "image_size"), 0);
    if (!HasRelocated(sections) || (offset >= 0 && offset < image)) return 0;
    double b1, s1, b2, s2;
    int w1, w2;
    return dk_compat_data_region(at, &b1, &s1, &w1) && dk_compat_data_region(at + size - 1, &b2, &s2, &w2);
}
TM_EXPORT(DK_Compat_readonly) { RET1(B(dk_compat_readonly(ARG(0), tm_num(ARG(1)), tm_num(ARG(2))))); }

static tv HeaderRead(double game, double at, double n)
{
    tv b = ReadAt(game + at, n);
    if (!tm_truthy(b)) tm_error("Module header unreadable");
    return b;
}

TM_EXPORT(DK_Compat_headers)
{
    tv context = ARG(0);
    double game = Game(context);
    tv dos = HeaderRead(game, 0, 64);
    TM_ASSERT(tm_eqs(tm_sub(dos, 1, 2), "MZ"), "Invalid module header");
    double pe = tm_num(dk_u32(dos, 60));
    TM_ASSERT(pe >= 64 && pe <= 65536, "Invalid PE offset");
    tv head = HeaderRead(game, pe, 88);
    TM_ASSERT(tm_eq(tm_sub(head, 1, 4), SL("PE\0\0", 4)) && U16(head, 4) == 0x8664 && U16(head, 24) == 0x20b, "Expected x64 PE module");
    double count = U16(head, 6), optional = U16(head, 20);
    double size = tm_num(dk_u32(head, 80));
    TM_ASSERT(count >= 1 && count <= 96 && optional >= 112 && optional <= 4096 && size >= 4096 && size <= 536870912, "Invalid PE layout");
    tv sections = tm_tab();
    for (double i = 0; i <= count - 1; i++)
    {
        tv h = HeaderRead(game, pe + 24 + optional + i * 40, 40);
        double length = tm_num(dk_u32(h, 8)), rva = tm_num(dk_u32(h, 12)), flags = tm_num(dk_u32(h, 36));
        if (length > 0)
        {
            TM_ASSERT(rva >= 4096 && rva + length <= size, "Invalid PE section");
            TM_IPAIRS(sections, j, s)
            {
                double srva = tm_num(tm_gets(s, "rva")), ssize = tm_num(tm_gets(s, "size"));
                TM_ASSERT(rva + length <= srva || rva >= srva + ssize, "Overlapping PE sections");
            }
            uint32_t f = (uint32_t)flags;
            tm_push(sections, T("rva", N(rva), "size", N(length), "read", B((f & 0x40000000u) != 0), "write", B((f & 0x80000000u) != 0),
                                "execute", B((f & 0x20000000u) != 0)));
        }
    }
    RET1(T("sections", sections, "image_size", N(size), "stamp", dk_u32(head, 8)));
}

/* cookie.2: 1 when the two equal-length strings agree everywhere but inside the spec's "hooked" spans ({at, n}: the
 * first instruction another mod's hook may overwrite at any time, also after the startup check) */
static int SameButHooked(tv actual, tv expected, tv hooked)
{
    if (!tm_truthy(actual) || !tm_truthy(hooked) || tm_slen(actual) != tm_slen(expected)) return 0;
    const unsigned char* a = (const unsigned char*)tm_cstr(actual);
    const unsigned char* b = (const unsigned char*)tm_cstr(expected);
    size_t n = tm_slen(actual);
    for (size_t i = 0; i < n; i++)
    {
        if (a[i] == b[i]) continue;
        int covered = 0;
        TM_IPAIRS(hooked, hi, h)
        {
            double at = tm_num(tm_gets(h, "at")), len = tm_num(tm_gets(h, "n"));
            if ((double)i >= at && (double)i < at + len) covered = 1;
        }
        if (!covered) return 0;
    }
    return 1;
}

static int Verify(tv context)
{
    tv compat = tm_gets(context, "compat");
    if (!tm_truthy(compat)) return 0;
    double game = Game(context);
    TM_IPAIRS(tm_gets(compat, "proofs"), i, s)
    {
        tv bytes = tm_gets(s, "bytes");
        double rva = tm_num(tm_gets(s, "rva"));
        tv actual = ReadAt(game + rva, (double)tm_slen(bytes));
        tv normal = Normalize(context, tm_gets(s, "name"), rva, actual, bytes, NIL);
        if (!tm_eq(normal, bytes) && !SameButHooked(normal, bytes, tm_gets(s, "hooked")))
        {
            tv report = tm_gets(context, "private_report");
            if (tm_truthy(report))
            {
                tv name = tm_gets(s, "name");
                tm_call(report, 2, A(S("compat.failure"), tm_truthy(name) ? name : TM_FORMAT("0x%X", N(rva))), NULL);
            }
            return 0;
        }
    }
    return 1;
}
int dk_compat_verify(tv context) { return Verify(context); }
TM_EXPORT(DK_Compat_verify) { RET1(B(Verify(ARG(0)))); }

typedef struct Pat
{
    tv spec, bytes, mask, anchor, matches, actual;
    double found;
    int has_found;
    /* cookie.1, for the report of a signature this game does not have: the candidate that agreed with it the longest
     * (where, its first differing byte, the two values there); refused: the private-patch check turned one down */
    double near_rva, near_at;
    int has_near, near_game, near_want, refused;
} Pat;

/* ---- cookie.1: the progression's item block ---------------------------------------------------------------------- */
/* The player's item catalogue is one block in the progression manager ([game + 0x347cef8]): a count (u32), room for n
 * records of 184 bytes, n index entries of 24 bytes, the 24 category starts and their total (100 bytes), n u32 and two
 * status words. The game has it at +0x1ce0 with n = 4096. HellForge 0.5 moves it past the game state's old end with
 * room for 40960 items, re-points every site of the game's code at the new block and closes the old one, so the
 * offsets DiverKit read it at (0x1ce0, 0x1ce4, 0xb9ce4, at most 4096) and 13 of its signatures no longer held.
 * The signatures now leave their references into the block open (masked; the spec's "catalogue" lists say where each
 * is, which part of the block it names and how far into that part). The resolver reads the block's place and room
 * back from them, requires every one of them to agree with that one layout, and only then publishes it (below). */
#define DK_CAT_GAME_AT 0x1ce0
#define DK_CAT_GAME_ITEMS 4096
static double cat_at = DK_CAT_GAME_AT, cat_items = DK_CAT_GAME_ITEMS;
double dk_cat_count_at(void) { return cat_at; }
double dk_cat_records_at(void) { return cat_at + 4; }
double dk_cat_index_at(void) { return cat_at + 4 + 184 * cat_items; }
double dk_cat_capacity(void) { return cat_items; }

/* what a reference of this kind, k bytes into its part, reads for a block of n items at `at`; 0 for an unknown kind */
static int CatReference(tv kind, double k, double at, double n, double* value)
{
    double records = at + 4, index = records + 184 * n, starts = index + 24 * n, words = starts + 100, status = words + 4 * n;
    if (tm_eqs(kind, "count")) *value = at + k;
    else if (tm_eqs(kind, "record")) *value = records + k;
    else if (tm_eqs(kind, "index")) *value = index + k;
    else if (tm_eqs(kind, "relidx")) *value = index - at + k; /* the index from the count's address */
    else if (tm_eqs(kind, "starts")) *value = starts + k;
    else if (tm_eqs(kind, "u32idx")) *value = words + k;
    else if (tm_eqs(kind, "status")) *value = status + k;
    else return 0;
    return 1;
}

static void Assign(tv addresses, double key, double value)
{
    tv old = tm_get(addresses, N(key));
    TM_ASSERT(!tm_truthy(old) || tm_num(old) == value, "Conflicting game address evidence");
    tm_set(addresses, N(key), N(value));
}

static void Report(tv report, const char* key, tv value) { tm_call(report, 2, A(S(key), value), NULL); }

TM_EXPORT(DK_Compat_resolve)
{
    tv context = ARG(0), report = ARG(1), pause = ARG(2);
    if (!tm_truthy(report)) report = tm_noop_fn();
    if (!tm_truthy(pause)) pause = tm_noop_fn();
    tv layout = X1(DK_Compat_headers, context);
    double game = Game(context);
    tv spec = Spec();
    tv specs = tm_gets(spec, "patterns");
    size_t np = tm_len(specs);
    Pat* pats = (Pat*)tm_raw_new(sizeof(Pat) * (np ? np : 1));
    double overlap = 0;
    for (size_t k = 0; k < np; k++)
    {
        tv s = tm_geti(specs, (double)k + 1);
        Pat* p = &pats[k];
        p->spec = s;
        p->bytes = tm_unhex(tm_gets(s, "hex"));
        p->mask = tm_unhex(tm_gets(s, "mask"));
        p->anchor = tm_unhex(tm_gets(s, "anchor"));
        p->matches = tm_tab();
        overlap = fmax(overlap, (double)tm_slen(p->bytes) - 1);
    }
    tv sections = tm_gets(layout, "sections");
    double executable_bytes = 0;
    TM_IPAIRS(sections, si, section)
    {
        if (!tm_truthy(tm_gets(section, "execute"))) continue;
        TM_ASSERT(tm_truthy(tm_gets(section, "read")), "Executable section is unreadable");
        double ssize = tm_num(tm_gets(section, "size")), srva = tm_num(tm_gets(section, "rva"));
        executable_bytes += ssize;
        TM_ASSERT(executable_bytes <= 134217728, "Executable image too large");
        tv tail = S("");
        for (double offset = 0; offset <= ssize - 1; offset += 262144)
        {
            double n = fmin(262144, ssize - offset);
            tv chunk = ReadAt(game + srva + offset, n);
            if (!tm_truthy(chunk)) tm_error("Executable section unavailable");
            tv data = tm_concat2(tail, chunk);
            double origin = srva + offset - (double)tm_slen(tail);
            const char* d = tm_cstr(data);
            size_t dn = tm_slen(data);
            for (size_t k = 0; k < np; k++)
            {
                Pat* p = &pats[k];
                const char* an = tm_cstr(p->anchor);
                size_t al = tm_slen(p->anchor), bl = tm_slen(p->bytes);
                double anchor_offset = tm_num(tm_gets(p->spec, "anchor_offset"));
                tv name = tm_gets(p->spec, "name");
                size_t at = 0; /* 0-based: the original's at - 1 */
                int candidates = 0;
                for (;;)
                {
                    /* data:find(p.anchor, at, true) */
                    const char* hit = NULL;
                    if (al == 0) hit = at <= dn ? d + at : NULL;
                    else
                        for (size_t q = at; q + al <= dn; q++)
                        {
                            const char* c = (const char*)memchr(d + q, an[0], dn - q - al + 1);
                            if (!c) break;
                            q = (size_t)(c - d);
                            if (!memcmp(c, an, al)) { hit = c; break; }
                        }
                    if (!hit) break;
                    double found = (double)(hit - d) + 1;
                    candidates++;
                    if (!(candidates <= 4096)) tm_throw(CAT(S("Ambiguous signature anchor: "), name));
                    double start = found - anchor_offset;
                    double rva = origin + start - 1;
                    /* matches(p, data, start, rva) */
                    if (!(start < 1 || start + (double)bl - 1 > (double)dn))
                    {
                        tv actual = Normalize(context, name, rva, tm_sub(data, start, start + (double)bl - 1), p->bytes, tm_gets(p->spec, "catalogue"));
                        if (!tm_truthy(actual)) p->refused = 1;
                        if (tm_truthy(actual))
                        {
                            const unsigned char* m = (const unsigned char*)tm_cstr(p->mask);
                            const unsigned char* a = (const unsigned char*)tm_cstr(actual);
                            const unsigned char* b = (const unsigned char*)tm_cstr(p->bytes);
                            int ok = 1;
                            size_t i = 0;
                            for (; i < bl; i++)
                                if (m[i] != 0 && a[i] != b[i]) { ok = 0; break; }
                            if (!ok && (!p->has_near || (double)i > p->near_at))
                                p->has_near = 1, p->near_rva = rva, p->near_at = (double)i, p->near_game = a[i], p->near_want = b[i];
                            if (ok && !tm_truthy(tm_get(p->matches, N(rva))))
                            {
                                if (p->has_found) tm_throw(CAT(S("Ambiguous compatibility signature: "), name));
                                tm_set(p->matches, N(rva), B(1));
                                p->found = rva, p->has_found = 1, p->actual = actual;
                            }
                        }
                    }
                    at = (size_t)found; /* at = found + 1 */
                }
            }
            tail = tm_sub1(data, fmax(1, (double)dn - overlap + 1));
            tm_call(pause, 0, NULL, NULL);
        }
    }
    TM_ASSERT(executable_bytes > 0, "No executable module section");
    /* cookie.1: name every signature this game does not have, with where its nearest candidate first differs. The
     * original stopped at the first one, so each took another launch to learn of. Only the report is new: the errors
     * below are raised as, and in the order, the original raised them. */
    double missing = 0;
    for (size_t k = 0; k < np; k++)
    {
        Pat* p = &pats[k];
        if (p->has_found) continue;
        tv name = tm_gets(p->spec, "name");
        missing++;
        if (p->has_near)
            Report(report, "compat.missing", TM_FORMAT("%s: nearest at game.dll+0x%X differs first at +%d of %d (game %02X, signature %02X)", name, N(p->near_rva),
                                                       N(p->near_at), N((double)tm_slen(p->bytes)), N(p->near_game), N(p->near_want)));
        else
            Report(report, "compat.missing", CAT(name, S(p->refused ? ": a candidate failed the private-patch check" : ": its anchor is nowhere in the game's code")));
    }
    if (missing > 0) Report(report, "compat.missing_count", TM_FORMAT("%d of %d", N(missing), N((double)np)));
    tv addresses = tm_tab(), proofs = tm_tab();
    tm_sets(layout, "addresses", addresses);
    tm_sets(layout, "proofs", proofs);
    double image_size = tm_num(tm_gets(layout, "image_size"));
    for (size_t k = 0; k < np; k++)
    {
        Pat* p = &pats[k];
        tv s = p->spec, name = tm_gets(s, "name");
        if (!p->has_found) tm_throw(CAT(S("Unsupported game layout: "), name));
        Assign(addresses, tm_num(tm_gets(s, "rva")), p->found);
        tm_push(proofs, T("name", name, "rva", N(p->found), "bytes", p->actual, "hooked", tm_gets(s, "hooked")));
        TM_IPAIRS(tm_gets(s, "extracts"), ei, e)
        {
            double eoff = tm_num(tm_gets(e, "offset"));
            int one = tm_numeq(tm_gets(e, "size"), 1);
            tv vv = one ? N(tm_byte(p->actual, eoff + 1)) : dk_u32(p->actual, eoff);
            if (!tm_isnum(vv)) tm_error("attempt to compare nil with number");
            double v = vv.n;
            tv kind = tm_gets(e, "kind");
            if (tm_eqs(kind, "count"))
            {
                TM_ASSERT(v >= 1 && v <= 4096, "Invalid native catalog count");
                tv ename = tm_gets(e, "name");
                tv old = tm_get(layout, ename);
                if (!(!tm_truthy(old) || tm_num(old) == v)) tm_throw(CAT(S("Conflicting catalog size: "), ename));
                tm_set(layout, ename, N(v));
            }
            else
            {
                if (tm_eqs(kind, "relative"))
                {
                    double limit = one ? 256 : 4294967296.0;
                    if (v >= limit / 2) v = v - limit;
                    tv adjust = tm_gets(e, "adjust");
                    v = p->found + tm_num(tm_gets(e, "end")) + v + (tm_truthy(adjust) ? tm_num(adjust) : 0);
                }
                /* cookie.1: an image-relative displacement ("absolute") is signed, as the processor reads it. The
                 * game's own all lie inside the image (so below 2 GB: unchanged); a table HellForge moved to memory
                 * below game.dll has a negative one, which read unsigned was 4 GB too high ("outside module"). */
                else if (!one && v >= 2147483648.0) v = v - 4294967296.0;
                tv symbol = tm_gets(e, "symbol");
                if (!(v >= 0 && v < image_size))
                {
                    /* HellForge difference: under HellForge, other code mods hook game functions, so an unused call
                     * target inside a matched signature (no symbol: only range-checked by the original) can point at
                     * a hook's executable trampoline outside game.dll. Accept exactly that case; anything else fails
                     * as the original did. */
                    int opcode = eoff >= 1 ? tm_byte(p->actual, eoff) : -1;
                    if ((tm_isnil(symbol) || dk_is_null(symbol)) && tm_eqs(kind, "relative") && !one && (opcode == 0xe8 || opcode == 0xe9) &&
                        dk_compat_hooked_target(game + v))
                    {
                        Report(report, "compat.hooked_call", TM_FORMAT("%s+%d", name, N(eoff - 1)));
                        continue;
                    }
                    double rbase, rsize;
                    int rwrite;
                    if (!tm_isnil(symbol) && !dk_is_null(symbol) && dk_compat_data_region(game + v, &rbase, &rsize, &rwrite))
                    {
                        /* HellForge difference: the reference was re-pointed at a relocated table (HellForge grows game
                         * tables for mod content). Accept it as a data section of its own, so the original's later
                         * section checks apply to it unchanged. */
                        double rrva = rbase - game;
                        int known = 0;
                        TM_IPAIRS(sections, ki, ks) if (tm_num(tm_gets(ks, "rva")) == rrva) known = 1;
                        if (!known) tm_push(sections, T("rva", N(rrva), "size", N(rsize), "read", B(1), "write", B(rwrite), "execute", B(0), "relocated", B(1)));
                        Report(report, "compat.relocated", TM_FORMAT("%s+%d -> 0x%X", name, N(eoff), N(game + v)));
                        Assign(addresses, tm_num(symbol), v);
                        continue;
                    }
                    Report(report, "compat.outside_module", TM_FORMAT("%s+%d -> 0x%X (image 0x%X bytes)", name, N(eoff), N(game + v), N(image_size)));
                    tm_throw(CAT(S("Signature points outside module: "), name));
                }
                if (!tm_isnil(symbol) && !dk_is_null(symbol)) Assign(addresses, tm_num(symbol), v);
            }
        }
    }
    TM_ASSERT(tm_numeq(tm_get(addresses, N(0)), 0), "Image-base instruction mismatch");
    TM_IPAIRS(tm_gets(spec, "globals"), gi, key)
    {
        tv at = tm_get(addresses, key);
        if (!tm_truthy(at)) tm_error("Missing catalog address");
        TM_ASSERT(Inside(sections, tm_num(at), 8, 2), "Invalid catalog address");
    }
    /* HellForge difference: mod stratagems extend the relocated tables past the game's own count */
    if (HasRelocated(sections) && tm_truthy(tm_gets(layout, "stratagem_count")) && dk_hf_stratagem_limit > tm_num(tm_gets(layout, "stratagem_count")))
    {
        Report(report, "compat.hellforge_stratagems", TM_FORMAT("%d -> %d", tm_gets(layout, "stratagem_count"), N(dk_hf_stratagem_limit)));
        tm_sets(layout, "game_stratagem_count", tm_gets(layout, "stratagem_count"));
        tm_sets(layout, "stratagem_count", N(dk_hf_stratagem_limit));
    }
    /* 8.14.34: newer HellForge builds raise the count the game itself reports to the mod stratagems' limit, so the
     * difference above never shows: the game's own count is then the lowest mod-added type */
    else if (tm_truthy(tm_gets(layout, "stratagem_count")) && dk_hf_stratagem_first > 0 && dk_hf_stratagem_first < tm_num(tm_gets(layout, "stratagem_count")))
    {
        Report(report, "compat.hellforge_stratagems", TM_FORMAT("game %d, mods up to %d", N(dk_hf_stratagem_first), N(tm_num(tm_gets(layout, "stratagem_count")) - 1)));
        tm_sets(layout, "game_stratagem_count", N(dk_hf_stratagem_first));
    }
    static const char* counts[] = {"stratagem_count", "title_count", "card_count", "booster_count", "pose_count", "emote_count", "voice_count"};
    for (int i = 0; i < 7; i++) TM_ASSERT(tm_truthy(tm_gets(layout, counts[i])), "Catalog size unresolved");
#define CNT(n) tm_num(tm_gets(layout, n))
    double spans[8][2] = {{0x37cb600, CNT("stratagem_count") * 8}, {0x21d4dd0, CNT("stratagem_count") * 8}, {0x32af3e0, CNT("title_count") * 104},
                          {0x32c9960, CNT("card_count") * 24}, {0x32fda90, CNT("booster_count") * 56}, {0x32dbf20, CNT("pose_count") * 56},
                          {0x32fdf40, CNT("emote_count") * 128}, {0x32f9510, CNT("voice_count") * 56}};
#undef CNT
    for (int i = 0; i < 8; i++)
    {
        tv at = tm_get(addresses, N(spans[i][0]));
        /* inside() compares the address with numbers: a missing one raises as in the original */
        if (!tm_isnum(at)) tm_error("attempt to compare nil with number");
        TM_ASSERT(Inside(sections, at.n, spans[i][1], 2), "Catalog exceeds its section");
    }
    /* cookie.1: the progression's item block (see CatReference). The first count reference gives its place, the first
     * index reference its room (the index follows the count and n records); then every reference of every signature
     * must read exactly what that one layout gives it. */
    double block_at = 0, block_index = 0, block_items = 0, block_refs = 0;
    int has_at = 0, has_index = 0;
    for (size_t k = 0; k < np; k++)
    {
        tv cat = tm_gets(pats[k].spec, "catalogue");
        if (!tm_truthy(cat)) continue;
        TM_IPAIRS(cat, ci, c)
        {
            tv v = dk_u32(pats[k].actual, tm_num(tm_gets(c, "offset")));
            if (!tm_isnum(v)) tm_error("Item catalogue reference unreadable");
            tv kind = tm_gets(c, "kind");
            if (!has_at && tm_eqs(kind, "count")) block_at = v.n - tm_num(tm_gets(c, "k")), has_at = 1;
            if (!has_index && tm_eqs(kind, "index")) block_index = v.n - tm_num(tm_gets(c, "k")), has_index = 1;
            block_refs++;
        }
    }
    TM_ASSERT(has_at && has_index, "Item catalogue references missing");
    block_items = (block_index - block_at - 4) / 184;
    /* the game reads these as signed 32-bit displacements: the whole block lies below 2 GB from the manager */
    if (!(block_at >= 0 && block_index > block_at && block_items >= 1 && block_items <= 1048576 && block_items == floor(block_items) &&
          block_index + 28 * block_items + 108 < 2147483648.0))
    {
        if (block_at >= 0 && block_index >= 0) Report(report, "compat.catalogue_mismatch", TM_FORMAT("count at +0x%X, index at +0x%X", N(block_at), N(block_index)));
        tm_error("Item catalogue layout not recognized");
    }
    for (size_t k = 0; k < np; k++)
    {
        tv cat = tm_gets(pats[k].spec, "catalogue");
        if (!tm_truthy(cat)) continue;
        tv name = tm_gets(pats[k].spec, "name");
        TM_IPAIRS(cat, ci, c)
        {
            double offset = tm_num(tm_gets(c, "offset")), at = tm_num(tm_gets(c, "k")), want = 0;
            double got = tm_num(dk_u32(pats[k].actual, offset));
            if (!CatReference(tm_gets(c, "kind"), at, block_at, block_items, &want)) tm_error("Item catalogue reference kind unknown");
            if (got != want)
            {
                Report(report, "compat.catalogue_mismatch", TM_FORMAT("%s+%d (%s+%d) reads 0x%X, a block of %d items at +0x%X has 0x%X", name, N(offset),
                                                                      tm_gets(c, "kind"), N(at), N(got), N(block_items), N(block_at), N(want)));
                tm_throw(CAT(S("Item catalogue reference disagrees: "), name));
            }
        }
    }
    /* No old RVA fallback: publish only after all evidence agrees. */
    TM_ASSERT(Verify(T("compat", layout, "api", tm_gets(context, "api"), "game", tm_gets(context, "game"))), "Game code changed while resolving");
    cat_at = block_at, cat_items = block_items;
    tm_sets(context, "compat", layout);
    Report(report, "compat.catalogue", TM_FORMAT("count at +0x%X, room for %d items, %d references agree%s", N(block_at), N(block_items), N(block_refs),
                                                 S(block_at == DK_CAT_GAME_AT && block_items == DK_CAT_GAME_ITEMS ? " (the game's own)" : " (moved)")));
    Report(report, "compat.status", S("resolved"));
    Report(report, "compat.pe_timestamp", tm_gets(layout, "stamp"));
    Report(report, "compat.stratagem_count", tm_gets(layout, "stratagem_count"));
    Report(report, "compat.title_count", tm_gets(layout, "title_count"));
    Report(report, "compat.card_count", tm_gets(layout, "card_count"));
    Report(report, "compat.booster_count", tm_gets(layout, "booster_count"));
    Report(report, "compat.pose_count", tm_gets(layout, "pose_count"));
    Report(report, "compat.emote_count", tm_gets(layout, "emote_count"));
    Report(report, "compat.voice_count", tm_gets(layout, "voice_count"));
    RET1(layout);
}

/* Stable internal names are the cross-version identity. Enum is only a hint. */
static tv StratagemName(tv context, double e)
{
    tv compat = tm_gets(context, "compat");
    if (e < 1 || e >= tm_num(tm_gets(compat, "stratagem_count"))) return NIL;
    double game = Game(context);
    tv b = ReadAt(game + dk_compat_address(context, 0x21d4dd0) + e * 8, 8);
    tv at = dk_pointer(b, 0);
    if (!tm_truthy(at) || !dk_compat_readonly(context, at.n, 128)) return NIL;
    tv text = ReadAt(at.n, 128);
    tv caps[16];
    tv name = (tm_truthy(text) && tm_matchc(text, "^([^%z]+)%z", caps)) ? caps[0] : NIL;
    name = dk_stratagem_key(context, e, name);
    if (tm_truthy(name) && tm_slen(name) <= 96 && tm_matchc(name, "^[A-Za-z_][A-Za-z0-9_]*$", caps)) return name;
    return NIL;
}
TM_EXPORT(DK_Compat_stratagem_name) { RET1(StratagemName(ARG(0), tm_num(ARG(1)))); }

TM_EXPORT(DK_Compat_remap)
{
    tv context = ARG(0), snapshot = ARG(1), model = ARG(2);
    tv out = tm_call1(tm_gets(model, "copy_snapshot"), 1, &snapshot);
    tv wanted = tm_tab();
    TM_IPAIRS(tm_gets(out, "stratagems"), i, v)
        if (!tm_numeq(tm_gets(v, "enum"), 0)) tm_set(wanted, tm_gets(v, "key"), B(1));
    tv found = tm_tab();
    double count = tm_num(tm_gets(tm_gets(context, "compat"), "stratagem_count"));
    for (double e = 1; e <= count - 1; e++)
    {
        tv name = StratagemName(context, e);
        if (tm_truthy(tm_get(wanted, name)))
        {
            if (tm_truthy(tm_get(found, name))) tm_throw(CAT(S("Ambiguous stratagem name: "), name));
            tm_set(found, name, N(e));
        }
    }
    TM_IPAIRS(tm_gets(out, "stratagems"), j, v)
    {
        if (!tm_numeq(tm_gets(v, "enum"), 0))
        {
            tv e = tm_get(found, tm_gets(v, "key"));
            if (!tm_truthy(e)) tm_throw(CAT(S("Stratagem missing from this game: "), tm_gets(v, "key")));
            tm_sets(v, "enum", e);
        }
    }
    RET1(out);
}
