/* JSON (original lines 101-206): the encoder and decoder every preset file, snapshot and data module goes through.
 * Arrays are tables marked with the module's array metatable (here the table flag TM_TF_ARRAY); objects encode with
 * sorted keys. Error messages are the original's assert messages. */
#include "dk.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static tv jsonNull, jsonTable;

tv dk_json_null(void)
{
    if (!tm_istab(jsonNull)) jsonNull = tm_tab();
    return jsonNull;
}
int dk_is_null(tv v) { return tm_istab(v) && tm_eq(v, dk_json_null()); }

tv dk_json_array(tv t)
{
    if (!tm_truthy(t)) t = tm_tab();
    if (!tm_istab(t)) tm_error("bad argument #1 to 'setmetatable' (table expected, got %s)", tm_typename(t));
    tm_tab_setflags(t, TM_TF_ARRAY);
    return t;
}
int dk_is_array(tv t) { return tm_istab(t) && (tm_tab_flags(t) & TM_TF_ARRAY); }

TM_EXPORT(DK_JSON_array) { RET1(dk_json_array(ARG(0))); }
TM_EXPORT(DK_JSON_is_array) { RET1(B(dk_is_array(ARG(0)))); }

/* ---- encode ------------------------------------------------------------------------------------------------------- */
typedef struct Buf { char* p; size_t n, cap; } Buf;
static void Put(Buf* b, const char* s, size_t n)
{
    if (b->n + n + 1 > b->cap)
    {
        size_t cap = b->cap ? b->cap : 256;
        while (b->n + n + 1 > cap) cap *= 2;
        char* np = (char*)tm_raw_new(cap);
        if (b->n) memcpy(np, b->p, b->n);
        b->p = np, b->cap = cap;
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
}
static void PutS(Buf* b, const char* s) { Put(b, s, strlen(s)); }

static int KeyLess(tv a, tv b, void* u) { (void)u; return tm_lt(a, b); }

static void Enc(Buf* b, tv v, int depth)
{
    if (!(depth < 24)) tm_error("JSON nesting limit");
    if (dk_is_null(v)) { PutS(b, "null"); return; }
    if (tm_isbool(v)) { PutS(b, v.b ? "true" : "false"); return; }
    if (tm_isnum(v))
    {
        if (!(v.n == v.n && fabs(v.n) < HUGE_VAL)) tm_error("Invalid number");
        tv s = tm_tostring(v);
        Put(b, tm_cstr(s), tm_slen(s));
        return;
    }
    if (tm_isstr(v))
    {
        Put(b, "\"", 1);
        const unsigned char* p = (const unsigned char*)tm_cstr(v);
        size_t n = tm_slen(v);
        for (size_t i = 0; i < n; i++)
        {
            unsigned char c = p[i];
            if (c == '"' || c == '\\') { char e[2] = {'\\', (char)c}; Put(b, e, 2); }
            else if (c <= 31) { char e[8]; snprintf(e, sizeof e, "\\u%04x", c); PutS(b, e); }
            else Put(b, (const char*)&p[i], 1);
        }
        Put(b, "\"", 1);
        return;
    }
    if (!tm_istab(v)) tm_error("Unsupported JSON type");
    if (dk_is_array(v))
    {
        Put(b, "[", 1);
        size_t n = tm_len(v);
        for (size_t i = 1; i <= n; i++)
        {
            if (i > 1) Put(b, ",", 1);
            Enc(b, tm_geti(v, (double)i), depth + 1);
        }
        Put(b, "]", 1);
        return;
    }
    tv keys = tm_tab();
    TM_PAIRS(v, k, val)
    {
        (void)val;
        if (!tm_isstr(k)) tm_error("Object key required");
        tm_push(keys, k);
    }
    tm_sort(keys, KeyLess, NULL);
    Put(b, "{", 1);
    int first = 1;
    TM_IPAIRS(keys, i, k)
    {
        if (!first) Put(b, ",", 1);
        first = 0;
        Enc(b, k, depth + 1);
        Put(b, ":", 1);
        Enc(b, tm_get(v, k), depth + 1);
    }
    Put(b, "}", 1);
}

tv dk_json_encode(tv v)
{
    Buf b = {0};
    Enc(&b, v, 0);
    return SL(b.p ? b.p : "", b.n);
}
TM_EXPORT(DK_JSON_encode) { RET1(dk_json_encode(ARG(0))); }

/* ---- decode ------------------------------------------------------------------------------------------------------- */
typedef struct D { const unsigned char* t; size_t at, n; } D; /* at is 0-based (the original's at - 1) */

static void Skip(D* d)
{
    while (d->at < d->n && (d->t[d->at] == ' ' || d->t[d->at] == '\r' || d->t[d->at] == '\n' || d->t[d->at] == '\t')) d->at++;
}
static int At(D* d, size_t i) { return i < d->n ? d->t[i] : -1; } /* text:sub(i, i) ('' past the end) */

static void Utf8(Buf* b, unsigned long c)
{
    char o[4];
    if (c < 128) { o[0] = (char)c; Put(b, o, 1); }
    else if (c < 2048) { o[0] = (char)(192 + c / 64), o[1] = (char)(128 + c % 64); Put(b, o, 2); }
    else if (c < 65536) { o[0] = (char)(224 + c / 4096), o[1] = (char)(128 + (c / 64) % 64), o[2] = (char)(128 + c % 64); Put(b, o, 3); }
    else
    {
        o[0] = (char)(240 + c / 262144), o[1] = (char)(128 + (c / 4096) % 64), o[2] = (char)(128 + (c / 64) % 64), o[3] = (char)(128 + c % 64);
        Put(b, o, 4);
    }
}
static int IsHex(int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
static int Hex4(D* d, unsigned long* out)
{
    if (d->at + 4 > d->n) return 0;
    unsigned long v = 0;
    for (int i = 0; i < 4; i++)
    {
        int c = d->t[d->at + i];
        if (!IsHex(c)) return 0;
        v = v * 16 + (unsigned long)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
    }
    *out = v;
    return 1;
}

static tv Str(D* d)
{
    if (At(d, d->at) != '"') tm_error("Expected string");
    d->at++;
    Buf b = {0};
    while (d->at < d->n)
    {
        int c = d->t[d->at++];
        if (c == '"') return SL(b.p ? b.p : "", b.n);
        if (!(c >= 32)) tm_error("Control character in string");
        if (c == '\\')
        {
            c = At(d, d->at);
            d->at++;
            if (c == 'u')
            {
                unsigned long cp, low;
                if (!Hex4(d, &cp)) tm_error("Invalid Unicode escape");
                d->at += 4;
                if (cp >= 0xd800 && cp <= 0xdbff)
                {
                    if (!(At(d, d->at) == '\\' && At(d, d->at + 1) == 'u')) tm_error("Missing low surrogate");
                    d->at += 2;
                    if (!Hex4(d, &low)) tm_error("Invalid low surrogate");
                    if (!(low >= 0xdc00 && low <= 0xdfff)) tm_error("Invalid low surrogate");
                    cp = 0x10000 + (cp - 0xd800) * 1024 + low - 0xdc00;
                    d->at += 4;
                }
                else if (!(cp < 0xdc00 || cp > 0xdfff)) tm_error("Orphan surrogate");
                Utf8(&b, cp);
                continue;
            }
            char e;
            switch (c)
            {
            case '"': e = '"'; break;
            case '\\': e = '\\'; break;
            case '/': e = '/'; break;
            case 'b': e = '\b'; break;
            case 'f': e = '\f'; break;
            case 'n': e = '\n'; break;
            case 'r': e = '\r'; break;
            case 't': e = '\t'; break;
            default: tm_error("Invalid escape");
            }
            Put(&b, &e, 1);
            continue;
        }
        char ch = (char)c;
        Put(&b, &ch, 1);
    }
    tm_error("Unterminated string");
}

static size_t Digits(D* d, size_t from)
{
    size_t i = from;
    while (i < d->n && d->t[i] >= '0' && d->t[i] <= '9') i++;
    return i - from;
}

static tv Value(D* d, int depth)
{
    if (!(depth < 24)) tm_error("JSON nesting limit");
    Skip(d);
    int c = At(d, d->at);
    if (c == '"') return Str(d);
    if (c == '{' || c == '[')
    {
        int arr = c == '[';
        tv result = arr ? dk_json_array(NIL) : tm_tab();
        d->at++;
        Skip(d);
        int close = arr ? ']' : '}';
        if (At(d, d->at) == close) { d->at++; return result; }
        for (;;)
        {
            Skip(d);
            tv k = arr ? N((double)tm_len(result) + 1) : Str(d);
            if (!arr)
            {
                Skip(d);
                if (At(d, d->at) != ':') tm_error("Expected colon");
                d->at++;
                if (!tm_isnil(tm_get(result, k))) tm_error("Duplicate key");
            }
            tm_set(result, k, Value(d, depth + 1));
            Skip(d);
            int sep = At(d, d->at);
            d->at++;
            if (sep == close) return result;
            if (sep != ',') tm_error("Expected comma");
        }
    }
    static const char* tokens[3] = {"true", "false", "null"};
    for (int i = 0; i < 3; i++)
    {
        size_t len = strlen(tokens[i]);
        if (d->at + len <= d->n && !memcmp(d->t + d->at, tokens[i], len))
        {
            d->at += len;
            return i == 0 ? B(1) : i == 1 ? B(0) : dk_json_null();
        }
    }
    size_t begin = d->at;
    if (At(d, d->at) == '-') d->at++;
    size_t integer = Digits(d, d->at);
    if (!integer || (integer > 1 && d->t[d->at] == '0')) tm_error("Invalid JSON value");
    d->at += integer;
    if (At(d, d->at) == '.')
    {
        d->at++;
        size_t digits = Digits(d, d->at);
        if (!digits) tm_error("Missing fractional digits");
        d->at += digits;
    }
    int e = At(d, d->at);
    if (e == 'e' || e == 'E')
    {
        d->at++;
        int sign = At(d, d->at);
        if (sign == '+' || sign == '-') d->at++;
        size_t digits = Digits(d, d->at);
        if (!digits) tm_error("Missing exponent digits");
        d->at += digits;
    }
    tv number = tm_tonumber(SL(d->t + begin, d->at - begin));
    if (!(tm_isnum(number) && number.n == number.n && fabs(number.n) < HUGE_VAL)) tm_error("Invalid number");
    return number;
}

tv dk_json_decode(tv text)
{
    if (!(tm_isstr(text) && tm_slen(text) <= 262144)) tm_error("JSON size limit");
    D d = {(const unsigned char*)tm_cstr(text), 0, tm_slen(text)};
    tv result = Value(&d, 0);
    Skip(&d);
    if (!(d.at >= d.n)) tm_error("Trailing JSON data");
    return result;
}
TM_EXPORT(DK_JSON_decode) { RET1(dk_json_decode(ARG(0))); }

tv dk_json_table(void)
{
    if (tm_istab(jsonTable)) return jsonTable;
    jsonTable = tm_tab();
    tm_sets(jsonTable, "null", dk_json_null());
    tm_sets(jsonTable, "array", tm_fn_arity(tm_export_fn(DK_JSON_array), 1, 0));
    tm_sets(jsonTable, "is_array", tm_fn_arity(tm_export_fn(DK_JSON_is_array), 1, 0));
    tm_sets(jsonTable, "encode", tm_fn_arity(tm_export_fn(DK_JSON_encode), 1, 0));
    tm_sets(jsonTable, "decode", tm_fn_arity(tm_export_fn(DK_JSON_decode), 1, 0));
    return jsonTable;
}
