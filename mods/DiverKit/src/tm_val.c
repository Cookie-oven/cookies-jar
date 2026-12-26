/* Values: strings, tables, functions, numbers and the conversions Lua defines for them. */
#include "tm_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const tv NIL = {TV_NIL, 0, {0}};

const char* tm_typename(tv v)
{
    switch (v.t)
    {
    case TV_NIL: return "nil";
    case TV_BOOL: return "boolean";
    case TV_NUM: return "number";
    case TV_STR: return "string";
    case TV_TAB: return "table";
    case TV_FN: return "function";
    case TV_CO: return "thread";
    default: return "userdata";
    }
}

/* ---- strings ------------------------------------------------------------------------------------------------------ */
static uint32_t HashBytes(const char* p, size_t n)
{
    uint32_t h = 2166136261u ^ (uint32_t)n;
    for (size_t i = 0; i < n; i++) h = (h ^ (uint8_t)p[i]) * 16777619u;
    return h;
}

tv tmi_str_new(size_t len, char** bytes)
{
    tm_strobj* s = (tm_strobj*)tmi_alloc(sizeof(tm_strobj) + len, TMI_STR);
    s->len = (uint32_t)len;
    s->s[len] = 0;
    if (bytes) *bytes = s->s;
    tv v;
    v.t = TV_STR, v._pad = 0, v.s = s;
    return v;
}
void tmi_str_seal(tv v) { v.s->hash = HashBytes(v.s->s, v.s->len); }

tv SL(const void* bytes, size_t len)
{
    char* p;
    tv v = tmi_str_new(len, &p);
    if (len) memcpy(p, bytes, len);
    tmi_str_seal(v);
    return v;
}
tv S(const char* c) { return SL(c, c ? strlen(c) : 0); }
tv SF(const char* format, ...)
{
    char small[512];
    va_list ap;
    va_start(ap, format);
    int n = vsnprintf(small, sizeof small, format, ap);
    va_end(ap);
    if (n < 0) return S("");
    if ((size_t)n < sizeof small) return SL(small, (size_t)n);
    char* p;
    tv v = tmi_str_new((size_t)n, &p);
    va_start(ap, format);
    vsnprintf(p, (size_t)n + 1, format, ap);
    va_end(ap);
    tmi_str_seal(v);
    return v;
}

const char* tm_cstr(tv s)
{
    if (s.t != TV_STR) tm_error("string expected, got %s", tm_typename(s));
    return s.s->s;
}
size_t tm_slen(tv s)
{
    if (s.t != TV_STR) tm_error("attempt to get length of a %s value", tm_typename(s));
    return s.s->len;
}
const char* tm_cstror(tv s, const char* fallback) { return s.t == TV_STR ? s.s->s : fallback; }
uint32_t tm_strhash(tv s) { return tm_isstr(s) ? s.s->hash : 0; }

static void NumberText(double n, char* out, size_t cap)
{
    if (n != n) snprintf(out, cap, signbit(n) ? "-nan" : "nan");
    else if (isinf(n)) snprintf(out, cap, n < 0 ? "-inf" : "inf");
    else snprintf(out, cap, "%.14g", n);
}

tv tm_tostring(tv v)
{
    char b[64];
    switch (v.t)
    {
    case TV_NIL: return S("nil");
    case TV_BOOL: return S(v.b ? "true" : "false");
    case TV_NUM: NumberText(v.n, b, sizeof b); return S(b);
    case TV_STR: return v;
    default: snprintf(b, sizeof b, "%s: %p", tm_typename(v), v.raw); return S(b);
    }
}

static tv ConcatPart(tv v)
{
    if (v.t == TV_STR) return v;
    if (v.t == TV_NUM) return tm_tostring(v);
    tm_error("attempt to concatenate a %s value", tm_typename(v));
}

tv tm_concatn(int n, const tv* parts)
{
    tv conv[64];
    tv* c = n <= 64 ? conv : (tv*)tm_raw_new(sizeof(tv) * (size_t)n);
    size_t total = 0;
    for (int i = 0; i < n; i++) { c[i] = ConcatPart(parts[i]); total += c[i].s->len; }
    char* p;
    tv out = tmi_str_new(total, &p);
    for (int i = 0; i < n; i++) { memcpy(p, c[i].s->s, c[i].s->len); p += c[i].s->len; }
    tmi_str_seal(out);
    return out;
}
tv tm_concat2(tv a, tv b) { tv parts[2] = {a, b}; return tm_concatn(2, parts); }

static void Range(size_t len, double i, double j, size_t* from, size_t* to)
{
    long long l = (long long)len;
    long long a = (long long)i, b = (long long)j;
    if (a < 0) a = l + a + 1;
    if (b < 0) b = l + b + 1;
    if (a < 1) a = 1;
    if (b > l) b = l;
    *from = (size_t)a;
    *to = b < a ? (size_t)a - 1 : (size_t)b;
}

tv tm_sub(tv s, double i, double j)
{
    size_t len = tm_slen(s), a, b;
    Range(len, i, j, &a, &b);
    if (b < a) return S("");
    if (a == 1 && b == len) return s;
    return SL(s.s->s + a - 1, b - a + 1);
}

int tm_byte(tv s, double i)
{
    size_t len = tm_slen(s);
    long long k = (long long)i;
    if (k < 0) k = (long long)len + k + 1;
    if (k < 1 || k > (long long)len) return -1;
    return (uint8_t)s.s->s[k - 1];
}

int tm_bytes(tv s, double i, double j, int* out, int max)
{
    size_t len = tm_slen(s), a, b;
    Range(len, i, j, &a, &b);
    int n = 0;
    for (size_t k = a; k <= b && n < max; k++) out[n++] = (uint8_t)s.s->s[k - 1];
    return n;
}

tv tm_char(int n, const int* bytes)
{
    char* p;
    tv v = tmi_str_new((size_t)n, &p);
    for (int i = 0; i < n; i++)
    {
        if (bytes[i] < 0 || bytes[i] > 255) tm_error("bad argument to 'char' (invalid value)");
        p[i] = (char)bytes[i];
    }
    tmi_str_seal(v);
    return v;
}

tv tm_rep(tv s, int n)
{
    size_t len = tm_slen(s);
    if (n <= 0 || len == 0) return S("");
    char* p;
    tv v = tmi_str_new(len * (size_t)n, &p);
    for (int i = 0; i < n; i++) memcpy(p + len * (size_t)i, s.s->s, len);
    tmi_str_seal(v);
    return v;
}

static tv MapBytes(tv s, int mode)
{
    size_t len = tm_slen(s);
    char* p;
    tv v = tmi_str_new(len, &p);
    for (size_t i = 0; i < len; i++)
    {
        unsigned char c = (unsigned char)s.s->s[i];
        if (mode == 0) p[i] = (char)(c >= 'A' && c <= 'Z' ? c + 32 : c);
        else if (mode == 1) p[i] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c);
        else p[i] = s.s->s[len - 1 - i];
    }
    tmi_str_seal(v);
    return v;
}
tv tm_lower(tv s) { return MapBytes(s, 0); }
tv tm_upper(tv s) { return MapBytes(s, 1); }
tv tm_reverse(tv s) { return MapBytes(s, 2); }

/* ---- numbers ------------------------------------------------------------------------------------------------------ */
double tm_num(tv v)
{
    if (v.t == TV_NUM) return v.n;
    if (v.t == TV_STR)
    {
        tv n = tm_tonumber(v);
        if (n.t == TV_NUM) return n.n;
    }
    tm_error("attempt to perform arithmetic on a %s value", tm_typename(v));
}
double tm_numor(tv v, double fallback) { return v.t == TV_NUM ? v.n : fallback; }
int tm_isint(tv v) { return v.t == TV_NUM && v.n == floor(v.n) && isfinite(v.n); }
double tm_floor(double x) { return floor(x); }
double tm_fmod_lua(double a, double b) { return a - floor(a / b) * b; }

static int IsSpace(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

tv tm_tonumber(tv v)
{
    if (v.t == TV_NUM) return v;
    if (v.t != TV_STR) return NIL;
    const char* s = v.s->s;
    char* end;
    double d = strtod(s, &end);
    if (end == s) return NIL;
    /* Lua 5.1 accepts hexadecimal through strtoul */
    if (*end == 'x' || *end == 'X') { d = (double)strtoul(s, &end, 16); }
    while (IsSpace((unsigned char)*end)) end++;
    if (*end != 0 || (size_t)(end - s) != v.s->len) return NIL;
    return N(d);
}

tv tm_tonumber_base(tv v, int base)
{
    if (base == 10) return tm_tonumber(v);
    if (v.t != TV_STR && v.t != TV_NUM) return NIL;
    tv s = v.t == TV_STR ? v : tm_tostring(v);
    const char* p = s.s->s;
    while (IsSpace((unsigned char)*p)) p++;
    char* end;
    unsigned long long n = strtoull(p, &end, base);
    if (end == p) return NIL;
    while (IsSpace((unsigned char)*end)) end++;
    if (*end != 0) return NIL;
    return N((double)n);
}

/* ---- comparison --------------------------------------------------------------------------------------------------- */
int tm_eq(tv a, tv b)
{
    if (a.t != b.t) return 0;
    switch (a.t)
    {
    case TV_NIL: return 1;
    case TV_BOOL: return a.b == b.b;
    case TV_NUM: return a.n == b.n;
    case TV_STR: return a.s == b.s || (a.s->len == b.s->len && a.s->hash == b.s->hash && !memcmp(a.s->s, b.s->s, a.s->len));
    default: return a.raw == b.raw;
    }
}
int tm_eqs(tv a, const char* c)
{
    if (a.t != TV_STR) return 0;
    size_t n = strlen(c);
    return a.s->len == n && !memcmp(a.s->s, c, n);
}
static int StrCmp(tv a, tv b)
{
    size_t n = a.s->len < b.s->len ? a.s->len : b.s->len;
    int c = memcmp(a.s->s, b.s->s, n);
    if (c) return c;
    return a.s->len < b.s->len ? -1 : a.s->len > b.s->len ? 1 : 0;
}
int tm_lt(tv a, tv b)
{
    if (a.t == TV_NUM && b.t == TV_NUM) return a.n < b.n;
    if (a.t == TV_STR && b.t == TV_STR) return StrCmp(a, b) < 0;
    tm_error("attempt to compare %s with %s", tm_typename(a), tm_typename(b));
}
int tm_le(tv a, tv b)
{
    if (a.t == TV_NUM && b.t == TV_NUM) return a.n <= b.n;
    if (a.t == TV_STR && b.t == TV_STR) return StrCmp(a, b) <= 0;
    tm_error("attempt to compare %s with %s", tm_typename(a), tm_typename(b));
}

/* ---- tables ------------------------------------------------------------------------------------------------------- */
static tm_tabobj* Tab(tv t, const char* what)
{
    if (t.t != TV_TAB) tm_error("attempt to %s a %s value", what, tm_typename(t));
    return t.tab;
}

void tmi_tab_trace(tm_tabobj* t)
{
    tv a;
    a.t = TV_RAW, a._pad = 0;
    if (t->arr) { a.raw = t->arr; tmi_mark_value(a); }
    if (t->ents) { a.raw = t->ents; tmi_mark_value(a); }
    if (t->index) { a.raw = t->index; tmi_mark_value(a); }
    tmi_mark_value(t->index_fn);
}

tv tm_tabn(int narray, int nhash)
{
    tm_tabobj* t = (tm_tabobj*)tmi_alloc(sizeof(tm_tabobj), TMI_TAB);
    if (narray > 0)
    {
        t->arr = (tv*)tmi_alloc(sizeof(tv) * (size_t)narray, TMI_TVARR);
        t->acap = (uint32_t)narray;
    }
    (void)nhash;
    tv v;
    v.t = TV_TAB, v._pad = 0, v.tab = t;
    return v;
}
tv tm_tab(void) { return tm_tabn(0, 0); }

static uint32_t KeyHash(tv k)
{
    switch (k.t)
    {
    case TV_STR: return k.s->hash;
    case TV_NUM:
    {
        double d = k.n == 0 ? 0 : k.n;
        uint64_t u;
        memcpy(&u, &d, 8);
        u ^= u >> 29;
        u *= 0xBF58476D1CE4E5B9ull;
        return (uint32_t)(u ^ (u >> 32));
    }
    case TV_BOOL: return k.b ? 0x9E3779B9u : 0x7F4A7C15u;
    default:
    {
        uint64_t u = (uint64_t)(uintptr_t)k.raw;
        u ^= u >> 33;
        u *= 0xFF51AFD7ED558CCDull;
        return (uint32_t)(u ^ (u >> 32));
    }
    }
}

static int ArrayIndex(tv k, uint32_t* out)
{
    if (k.t != TV_NUM) return 0;
    double d = k.n;
    if (!(d >= 1 && d < 4294967295.0) || d != floor(d)) return 0;
    *out = (uint32_t)d;
    return 1;
}

static int32_t FindEnt(tm_tabobj* t, tv k, uint32_t h)
{
    if (!t->icap) return -1;
    uint32_t m = t->icap - 1, i = h & m;
    for (;;)
    {
        int32_t e = t->index[i];
        if (e < 0) return -1;
        if (tm_eq(t->ents[e].key, k)) return e;
        i = (i + 1) & m;
    }
}

static int32_t FindEntC(tm_tabobj* t, const char* key, size_t n, uint32_t h)
{
    if (!t->icap) return -1;
    uint32_t m = t->icap - 1, i = h & m;
    for (;;)
    {
        int32_t e = t->index[i];
        if (e < 0) return -1;
        tv k = t->ents[e].key;
        if (k.t == TV_STR && k.s->hash == h && k.s->len == n && !memcmp(k.s->s, key, n)) return e;
        i = (i + 1) & m;
    }
}

static void Reindex(tm_tabobj* t, uint32_t icap)
{
    t->index = (int32_t*)tmi_alloc(sizeof(int32_t) * icap, TMI_NOSCAN);
    t->icap = icap;
    memset(t->index, 0xFF, sizeof(int32_t) * icap);
    uint32_t m = icap - 1;
    for (uint32_t e = 0; e < t->ecount; e++)
    {
        uint32_t i = KeyHash(t->ents[e].key) & m;
        while (t->index[i] >= 0) i = (i + 1) & m;
        t->index[i] = (int32_t)e;
    }
}

static void Compact(tm_tabobj* t)
{
    uint32_t w = 0;
    for (uint32_t e = 0; e < t->ecount; e++)
        if (t->ents[e].val.t != TV_NIL) t->ents[w++] = t->ents[e];
    for (uint32_t e = w; e < t->ecount; e++) t->ents[e].key = t->ents[e].val = NIL;
    t->ecount = w;
    t->live = w;
}

static void AddEnt(tm_tabobj* t, tv k, tv v)
{
    if (t->ecount == t->ecap)
    {
        if (t->ecount > 8 && t->live * 2 < t->ecount) Compact(t);
        if (t->ecount == t->ecap)
        {
            uint32_t cap = t->ecap ? t->ecap * 2 : 4;
            tmi_ent* e = (tmi_ent*)tmi_alloc(sizeof(tmi_ent) * cap, TMI_TVARR);
            if (t->ecount) memcpy(e, t->ents, sizeof(tmi_ent) * t->ecount);
            t->ents = e;
            t->ecap = cap;
        }
        uint32_t icap = 8;
        while (icap < t->ecap * 2) icap *= 2;
        Reindex(t, icap);
    }
    uint32_t e = t->ecount++;
    t->ents[e].key = k;
    t->ents[e].val = v;
    t->live++;
    uint32_t m = t->icap - 1, i = KeyHash(k) & m;
    while (t->index[i] >= 0) i = (i + 1) & m;
    t->index[i] = (int32_t)e;
}

static void ArrayGrow(tm_tabobj* t, uint32_t need)
{
    if (need <= t->acap) return;
    uint32_t cap = t->acap ? t->acap : 4;
    while (cap < need) cap *= 2;
    tv* a = (tv*)tmi_alloc(sizeof(tv) * cap, TMI_TVARR);
    if (t->alen) memcpy(a, t->arr, sizeof(tv) * t->alen);
    t->arr = a;
    t->acap = cap;
}

tv tm_get(tv tt, tv k)
{
    tm_tabobj* t = Tab(tt, "index");
    uint32_t i;
    if (ArrayIndex(k, &i) && i <= t->alen) return t->arr[i - 1];
    if (k.t == TV_NIL) return NIL;
    int32_t e = FindEnt(t, k, KeyHash(k));
    if ((e < 0 || t->ents[e].val.t == TV_NIL) && t->index_fn.t == TV_FN) return tm_call1(t->index_fn, 2, (tv[]){tt, k});
    return e < 0 ? NIL : t->ents[e].val;
}

void tm_set(tv tt, tv k, tv v)
{
    tm_tabobj* t = Tab(tt, "index");
    if (k.t == TV_NIL) tm_error("table index is nil");
    if (k.t == TV_NUM && k.n != k.n) tm_error("table index is NaN");
    uint32_t i;
    if (ArrayIndex(k, &i))
    {
        if (i <= t->alen)
        {
            t->arr[i - 1] = v;
            if (v.t == TV_NIL && i == t->alen)
                while (t->alen > 0 && t->arr[t->alen - 1].t == TV_NIL) t->alen--;
            return;
        }
        if (i == t->alen + 1 && v.t != TV_NIL)
        {
            /* a key already in the hash part moves to the array */
            int32_t old = FindEnt(t, k, KeyHash(k));
            if (old >= 0 && t->ents[old].val.t != TV_NIL) { t->ents[old].val = NIL; t->ents[old].key._pad = 1; t->live--; }
            ArrayGrow(t, t->alen + 1);
            t->arr[t->alen++] = v;
            for (;;)
            {
                tv nk = N((double)t->alen + 1);
                int32_t e = FindEnt(t, nk, KeyHash(nk));
                if (e < 0 || t->ents[e].val.t == TV_NIL) break;
                ArrayGrow(t, t->alen + 1);
                t->arr[t->alen++] = t->ents[e].val;
                t->ents[e].val = NIL;
                t->ents[e].key._pad = 1; /* moved to the array part (tm_next) */
                t->live--;
            }
            return;
        }
    }
    uint32_t h = KeyHash(k);
    int32_t e = FindEnt(t, k, h);
    if (e >= 0)
    {
        if (t->ents[e].val.t == TV_NIL && v.t != TV_NIL) t->live++;
        else if (t->ents[e].val.t != TV_NIL && v.t == TV_NIL) t->live--;
        t->ents[e].val = v;
        if (v.t != TV_NIL) t->ents[e].key._pad = 0;
        return;
    }
    if (v.t == TV_NIL) return;
    AddEnt(t, k, v);
}

tv tm_gets(tv tt, const char* key)
{
    tm_tabobj* t = Tab(tt, "index");
    size_t n = strlen(key);
    int32_t e = FindEntC(t, key, n, HashBytes(key, n));
    if ((e < 0 || t->ents[e].val.t == TV_NIL) && t->index_fn.t == TV_FN) return tm_call1(t->index_fn, 2, (tv[]){tt, SL(key, n)});
    return e < 0 ? NIL : t->ents[e].val;
}

void tm_sets(tv tt, const char* key, tv v)
{
    tm_tabobj* t = Tab(tt, "index");
    size_t n = strlen(key);
    uint32_t h = HashBytes(key, n);
    int32_t e = FindEntC(t, key, n, h);
    if (e >= 0)
    {
        if (t->ents[e].val.t == TV_NIL && v.t != TV_NIL) t->live++;
        else if (t->ents[e].val.t != TV_NIL && v.t == TV_NIL) t->live--;
        t->ents[e].val = v;
        return;
    }
    if (v.t == TV_NIL) return;
    AddEnt(t, SL(key, n), v);
}

tv tm_geti(tv t, double i) { return tm_get(t, N(i)); }
void tm_seti(tv t, double i, tv v) { tm_set(t, N(i), v); }
size_t tm_len(tv tt)
{
    if (tt.t == TV_STR) return tt.s->len;
    tm_tabobj* t = Tab(tt, "get length of");
    return t->alen;
}
void tm_push(tv t, tv v) { tm_seti(t, (double)tm_len(t) + 1, v); }

void tm_insert(tv t, double pos, tv v)
{
    size_t n = tm_len(t);
    if (pos < 1 || pos > (double)n + 1) tm_error("bad argument to 'insert' (position out of bounds)");
    for (size_t i = n; i >= (size_t)pos; i--) tm_seti(t, (double)i + 1, tm_geti(t, (double)i));
    tm_seti(t, pos, v);
}

tv tm_remove(tv t, double pos)
{
    size_t n = tm_len(t);
    if (n == 0) return NIL;
    if (pos == 0) pos = (double)n;
    tv v = tm_geti(t, pos);
    for (size_t i = (size_t)pos; i < n; i++) tm_seti(t, (double)i, tm_geti(t, (double)i + 1));
    tm_seti(t, (double)n, NIL);
    return v;
}

tv tm_tget(tv t, const char* key) { return t.t == TV_TAB ? tm_gets(t, key) : NIL; }

tv tm_path(tv t, ...)
{
    va_list ap;
    va_start(ap, t);
    const char* k;
    while ((k = va_arg(ap, const char*)) != NULL)
    {
        if (t.t != TV_TAB) { t = NIL; break; }
        t = tm_gets(t, k);
    }
    va_end(ap);
    return t;
}

int tm_next(tv tt, tv* key, tv* value)
{
    tm_tabobj* t = Tab(tt, "traverse");
    uint32_t start = 0;  /* array position to look from (0-based) */
    int32_t from = -1;   /* entry to look after */
    int inArray = 1;
    if (key->t != TV_NIL)
    {
        uint32_t i;
        if (ArrayIndex(*key, &i) && i <= t->alen) start = i;
        else
        {
            int32_t e = FindEnt(t, *key, KeyHash(*key));
            if (e < 0 || t->ents[e].key._pad == 1) /* not in the hash part, or a slot left when the key moved to the array */
            {
                if (ArrayIndex(*key, &i)) from = -1, inArray = 0; /* the array shrank during the traversal */
                else tm_error("invalid key to 'next'");
            }
            else from = e, inArray = 0;
        }
    }
    if (inArray)
        for (uint32_t i = start; i < t->alen; i++)
            if (t->arr[i].t != TV_NIL) { *key = N((double)i + 1); *value = t->arr[i]; return 1; }
    for (uint32_t e = (uint32_t)(from + 1); e < t->ecount; e++)
        if (t->ents[e].val.t != TV_NIL) { *key = t->ents[e].key; *value = t->ents[e].val; return 1; }
    *key = NIL;
    *value = NIL;
    return 0;
}

int tm_count(tv t)
{
    int n = 0;
    TM_PAIRS(t, k, v) n++;
    return n;
}
int tm_empty(tv t)
{
    tv k = NIL, v;
    return !tm_next(t, &k, &v);
}

tv tm_keys(tv t)
{
    tv out = tm_tab();
    TM_PAIRS(t, k, v) tm_push(out, k);
    return out;
}

static int LuaLess(tv a, tv b, void* u) { (void)u; return tm_lt(a, b); }
tv tm_sorted_keys(tv t)
{
    tv k = tm_keys(t);
    tm_sort(k, NULL, NULL);
    return k;
}

tv tm_copy(tv t)
{
    tv out = tm_tab();
    TM_PAIRS(t, k, v) tm_set(out, k, v);
    return out;
}

/* table.sort: a stable merge sort (Lua's is unstable; ties keep their order here) */
static void Merge(tv* a, tv* tmp, size_t n, tm_less less, void* user)
{
    if (n < 2) return;
    size_t h = n / 2;
    Merge(a, tmp, h, less, user);
    Merge(a + h, tmp, n - h, less, user);
    size_t i = 0, j = h, k = 0;
    while (i < h && j < n) tmp[k++] = less(a[j], a[i], user) ? a[j++] : a[i++];
    while (i < h) tmp[k++] = a[i++];
    while (j < n) tmp[k++] = a[j++];
    memcpy(a, tmp, n * sizeof(tv));
}
void tm_sort(tv tt, tm_less less, void* user)
{
    size_t n = tm_len(tt);
    if (n < 2) return;
    tv* a = (tv*)tm_raw_new(n * sizeof(tv));
    tv* tmp = (tv*)tm_raw_new(n * sizeof(tv));
    for (size_t i = 0; i < n; i++) a[i] = tm_geti(tt, (double)i + 1);
    Merge(a, tmp, n, less ? less : LuaLess, user);
    for (size_t i = 0; i < n; i++) tm_seti(tt, (double)i + 1, a[i]);
}
static int FnLess(tv a, tv b, void* user)
{
    tv fn = *(tv*)user;
    return tm_truthy(tm_call1(fn, 2, (tv[]){a, b}));
}
void tm_sortv(tv t, tv comparator)
{
    if (tm_isnil(comparator)) { tm_sort(t, NULL, NULL); return; }
    tv* box = (tv*)tm_raw_new(sizeof(tv));
    *box = comparator;
    tm_sort(t, FnLess, box);
}

tv tm_tconcat(tv t, const char* sep, double i, double j)
{
    if (j < 0) j = (double)tm_len(t);
    if (i < 1) i = 1;
    if (j < i) return S("");
    size_t n = (size_t)(j - i + 1);
    size_t seplen = sep ? strlen(sep) : 0;
    size_t total = 0;
    tv* parts = (tv*)tm_raw_new(n * sizeof(tv));
    for (size_t k = 0; k < n; k++)
    {
        tv v = tm_geti(t, i + (double)k);
        if (v.t == TV_NUM) v = tm_tostring(v);
        else if (v.t != TV_STR) tm_error("invalid value (at index %d) in table for 'concat'", (int)(i + (double)k));
        parts[k] = v;
        total += v.s->len;
    }
    total += seplen * (n - 1);
    char* p;
    tv out = tmi_str_new(total, &p);
    for (size_t k = 0; k < n; k++)
    {
        if (k && seplen) { memcpy(p, sep, seplen); p += seplen; }
        memcpy(p, parts[k].s->s, parts[k].s->len);
        p += parts[k].s->len;
    }
    tmi_str_seal(out);
    return out;
}

tv tm_tlit(const char* key, ...)
{
    tv t = tm_tab();
    va_list ap;
    va_start(ap, key);
    while (key)
    {
        tv v = va_arg(ap, tv);
        tm_sets(t, key, v);
        key = va_arg(ap, const char*);
    }
    va_end(ap);
    return t;
}

tv tm_alit(int n, const tv* items)
{
    tv t = tm_tabn(n, 0);
    for (int i = 0; i < n; i++) tm_seti(t, (double)i + 1, items[i]);
    return t;
}

/* ---- functions ---------------------------------------------------------------------------------------------------- */
tv tm_fn(tm_cfunction f, tv env)
{
    tm_fnobj* o = (tm_fnobj*)tmi_alloc(sizeof(tm_fnobj), TMI_FN);
    o->f = f;
    o->env = env;
    tv v;
    v.t = TV_FN, v._pad = 0, v.fn = o;
    return v;
}

int tm_call(tv fn, int argc, const tv* argv, tv* rets)
{
    if (fn.t != TV_FN) tm_error("attempt to call a %s value", tm_typename(fn));
    tv local[TM_MAXRET];
    tv* out = rets ? rets : local;
    for (int i = 0; i < TM_MAXRET; i++) out[i] = NIL;
    int n = fn.fn->f(fn.fn->env, argc, argv, out);
    if (n < 0) n = 0;
    if (n > TM_MAXRET) n = TM_MAXRET;
    return n;
}

tv tm_call1(tv fn, int argc, const tv* argv)
{
    tv r[TM_MAXRET];
    tm_call(fn, argc, argv, r);
    return r[0];
}

int tm_method(tv obj, const char* name, int argc, const tv* argv, tv* rets)
{
    if (obj.t != TV_TAB) tm_error("attempt to call method '%s' on a %s value", name, tm_typename(obj));
    tv fn = tm_gets(obj, name);
    if (fn.t != TV_FN) tm_error("attempt to call method '%s' (a %s value)", name, tm_typename(fn));
    tv args[17];
    if (argc > 16) argc = 16;
    args[0] = obj;
    for (int i = 0; i < argc; i++) args[i + 1] = argv[i];
    return tm_call(fn, argc + 1, args, rets);
}

tv tm_method1(tv obj, const char* name, int argc, const tv* argv)
{
    tv r[TM_MAXRET];
    tm_method(obj, name, argc, argv, r);
    return r[0];
}

/* ---- errors ------------------------------------------------------------------------------------------------------- */
void tm_error(const char* format, ...)
{
    char b[1024];
    va_list ap;
    va_start(ap, format);
    vsnprintf(b, sizeof b, format, ap);
    va_end(ap);
    tm_throw(S(b));
}

tv tm_assert(tv v, tv message)
{
    if (tm_truthy(v)) return v;
    if (tm_isnil(message)) tm_throw(S("assertion failed!"));
    tm_throw(message);
}

/* ---- binary helpers ----------------------------------------------------------------------------------------------- */
int tm_has(tv s, size_t offset, size_t n) { return s.t == TV_STR && (size_t)s.s->len >= offset + n; }
static const uint8_t* At(tv s, size_t offset, size_t n)
{
    if (!tm_has(s, offset, n)) tm_error("binary read out of range (%u+%u)", (unsigned)offset, (unsigned)n);
    return (const uint8_t*)s.s->s + offset;
}
uint32_t tm_su8(tv s, size_t o) { return *At(s, o, 1); }
uint32_t tm_su16(tv s, size_t o) { const uint8_t* p = At(s, o, 2); return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
uint32_t tm_su32(tv s, size_t o)
{
    const uint8_t* p = At(s, o, 4);
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
uint64_t tm_su64(tv s, size_t o) { return (uint64_t)tm_su32(s, o) | ((uint64_t)tm_su32(s, o + 4) << 32); }
int32_t tm_si32(tv s, size_t o) { return (int32_t)tm_su32(s, o); }
double tm_sf32(tv s, size_t o)
{
    if (!tm_has(s, o, 4)) return NAN;
    uint32_t n = tm_su32(s, o);
    uint32_t e = (n >> 23) & 255, m = n & 0x7FFFFF;
    if (e == 255) return NAN;
    double sign = (n >> 31) ? -1 : 1;
    return sign * (e == 0 ? m * ldexp(1, -149) : (1 + m / 8388608.0) * ldexp(1, (int)e - 127));
}
uint64_t tm_sptr(tv s, size_t o)
{
    if (!tm_has(s, o, 8)) return 0;
    uint32_t lo = tm_su32(s, o), hi = tm_su32(s, o + 4);
    if (hi >= 32768) return 0;
    uint64_t n = (uint64_t)lo | ((uint64_t)hi << 32);
    return n >= 65536 ? n : 0;
}
tv tm_hex(tv b)
{
    static const char d[] = "0123456789abcdef";
    size_t n = tm_slen(b);
    char* p;
    tv out = tmi_str_new(n * 2, &p);
    for (size_t i = 0; i < n; i++)
    {
        uint8_t c = (uint8_t)b.s->s[i];
        p[i * 2] = d[c >> 4];
        p[i * 2 + 1] = d[c & 15];
    }
    tmi_str_seal(out);
    return out;
}
static int HexDigit(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
tv tm_unhex(tv h)
{
    /* Lua: (h:gsub('%x%x', function(v) return string.char(tonumber(v,16)) end)) - pairs of hex digits are replaced,
     * anything else is kept as it is */
    size_t n = tm_slen(h);
    char* buf = (char*)tm_raw_new(n + 1);
    size_t w = 0;
    for (size_t i = 0; i < n;)
    {
        int a = HexDigit((uint8_t)h.s->s[i]), b = i + 1 < n ? HexDigit((uint8_t)h.s->s[i + 1]) : -1;
        if (a >= 0 && b >= 0) { buf[w++] = (char)(a * 16 + b); i += 2; }
        else buf[w++] = h.s->s[i++];
    }
    return SL(buf, w);
}
tv tm_le_u32(uint32_t v) { uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; return SL(b, 4); }
tv tm_le_u64(uint64_t v) { uint8_t b[8]; for (int i = 0; i < 8; i++) b[i] = (uint8_t)(v >> (8 * i)); return SL(b, 8); }
tv tm_le_f32(float v) { uint32_t u; memcpy(&u, &v, 4); return tm_le_u32(u); }
