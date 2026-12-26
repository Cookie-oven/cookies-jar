/* The original's generated data modules (compat_spec, catalog_data, catalog labels, stat semantics, passive icon art)
 * are Lua table literals. They are embedded unchanged (gen_data.c) and read here by a data-only parser: tables,
 * strings, numbers, booleans and nil, with [key]= / name= / positional fields. Nothing is executed. */
#include "tm_internal.h"
#include "tm_data.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>


typedef struct P { const char* p; const char* end; } P;

static void Skip(P* s)
{
    for (;;)
    {
        while (s->p < s->end && isspace((unsigned char)*s->p)) s->p++;
        if (s->p + 1 < s->end && s->p[0] == '-' && s->p[1] == '-')
        {
            while (s->p < s->end && *s->p != '\n') s->p++;
            continue;
        }
        return;
    }
}

static tv Value(P* s);

static tv String(P* s)
{
    char q = *s->p++;
    size_t cap = 64, n = 0;
    char* b = (char*)tm_raw_new(cap);
    while (s->p < s->end && *s->p != q)
    {
        char c = *s->p++;
        if (c == '\\')
        {
            char e = *s->p++;
            switch (e)
            {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': c = '\r'; break;
            case 'a': c = '\a'; break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'v': c = '\v'; break;
            case '\n': c = '\n'; break;
            default:
                if (isdigit((unsigned char)e))
                {
                    int v = e - '0';
                    for (int k = 0; k < 2 && isdigit((unsigned char)*s->p); k++) v = v * 10 + (*s->p++ - '0');
                    c = (char)v;
                }
                else c = e;
            }
        }
        if (n + 1 >= cap)
        {
            char* nb = (char*)tm_raw_new(cap * 2);
            memcpy(nb, b, n);
            b = nb;
            cap *= 2;
        }
        b[n++] = c;
    }
    if (s->p >= s->end) tm_error("data: unfinished string");
    s->p++;
    return SL(b, n);
}

static tv Number(P* s)
{
    char* e;
    double d;
    if (s->p + 1 < s->end && s->p[0] == '0' && (s->p[1] == 'x' || s->p[1] == 'X')) d = (double)strtoull(s->p, &e, 16);
    else d = strtod(s->p, &e);
    if (e == s->p) tm_error("data: bad number");
    s->p = e;
    return N(d);
}

static tv Table(P* s)
{
    s->p++; /* { */
    tv t = tm_tab();
    double pos = 1;
    for (;;)
    {
        Skip(s);
        if (s->p >= s->end) tm_error("data: unfinished table");
        if (*s->p == '}') { s->p++; return t; }
        tv key, val;
        if (*s->p == '[')
        {
            s->p++;
            Skip(s);
            key = Value(s);
            Skip(s);
            if (*s->p != ']') tm_error("data: expected ]");
            s->p++;
            Skip(s);
            if (*s->p != '=') tm_error("data: expected =");
            s->p++;
            Skip(s);
            val = Value(s);
            tm_set(t, key, val);
        }
        else if (isalpha((unsigned char)*s->p) || *s->p == '_')
        {
            const char* a = s->p;
            while (s->p < s->end && (isalnum((unsigned char)*s->p) || *s->p == '_')) s->p++;
            P look = *s;
            Skip(&look);
            if (look.p < look.end && *look.p == '=' && !(look.p + 1 < look.end && look.p[1] == '='))
            {
                key = SL(a, (size_t)(s->p - a));
                s->p = look.p + 1;
                Skip(s);
                val = Value(s);
                tm_set(t, key, val);
            }
            else
            {
                s->p = a;
                val = Value(s);
                tm_set(t, N(pos++), val);
            }
        }
        else
        {
            val = Value(s);
            tm_set(t, N(pos++), val);
        }
        Skip(s);
        if (*s->p == ',' || *s->p == ';') s->p++;
    }
}

static tv Value(P* s)
{
    Skip(s);
    if (s->p >= s->end) tm_error("data: unexpected end");
    char c = *s->p;
    if (c == '{') return Table(s);
    if (!strncmp(s->p, "JSON.array(", 11))
    {
        /* DiverKit's data: JSON.array(t) marks t as a JSON array (its metatable) */
        s->p += 11;
        Skip(s);
        tv t;
        if (s->p < s->end && *s->p == ')') t = tm_tab();
        else { t = Value(s); Skip(s); }
        if (s->p >= s->end || *s->p != ')') tm_error("data: expected ) after JSON.array");
        s->p++;
        if (!tm_istab(t)) tm_error("data: JSON.array of a non-table");
        tm_tab_setflags(t, TM_TF_ARRAY);
        return t;
    }
    if (c == '"' || c == '\'') return String(s);
    if (c == '-' || c == '.' || isdigit((unsigned char)c)) return Number(s);
    if (!strncmp(s->p, "true", 4)) { s->p += 4; return B(1); }
    if (!strncmp(s->p, "false", 5)) { s->p += 5; return B(0); }
    if (!strncmp(s->p, "nil", 3)) { s->p += 3; return NIL; }
    tm_error("data: unexpected '%c'", c);
}

tv tm_data_parse(const char* text, size_t len)
{
    P s = {text, text + len};
    Skip(&s);
    if (!strncmp(s.p, "return", 6)) s.p += 6;
    return Value(&s);
}

const tm_blob* tm_blob_find(const tm_blob* blobs, const char* name)
{
    for (int i = 0; blobs[i].name; i++)
        if (!strcmp(blobs[i].name, name)) return &blobs[i];
    tm_error("no data module %s", name);
}

tv tm_data_in(const tm_blob* blobs, tv* cache, int ncache, const char* name)
{
    const tm_blob* b = tm_blob_find(blobs, name);
    int i = (int)(b - blobs);
    if (i >= ncache) tm_error("data cache too small for %s", name);
    if (tm_isnil(cache[i])) cache[i] = tm_data_parse((const char*)b->text, b->len);
    return cache[i];
}

tv tm_blob_text(const tm_blob* blobs, const char* name)
{
    const tm_blob* b = tm_blob_find(blobs, name);
    return SL(b->text, b->len);
}
