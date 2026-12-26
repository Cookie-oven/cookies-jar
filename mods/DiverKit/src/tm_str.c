/* Lua 5.1's string patterns (find, match, gmatch, gsub) and string.format, adapted from Lua 5.1's lstrlib.c
 * (Copyright (C) 1994-2012 Lua.org, PUC-Rio, MIT license; see THIRD-PARTY-LICENSES.txt) to this runtime's values. */
#include "tm_internal.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define L_ESC '%'
#define SPECIALS "^$*+?.([%-"
#define MAXCAPTURES 32
#define CAP_UNFINISHED (-1)
#define CAP_POSITION (-2)

typedef struct MatchState
{
    const char* src_init;
    const char* src_end;
    int level;
    struct { const char* init; ptrdiff_t len; } capture[MAXCAPTURES];
    int depth;
} MatchState;

static int check_capture(MatchState* ms, int l)
{
    l -= '1';
    if (l < 0 || l >= ms->level || ms->capture[l].len == CAP_UNFINISHED) tm_error("invalid capture index");
    return l;
}

static int capture_to_close(MatchState* ms)
{
    int level = ms->level;
    for (level--; level >= 0; level--)
        if (ms->capture[level].len == CAP_UNFINISHED) return level;
    tm_error("invalid pattern capture");
}

static const char* classEnd(MatchState* ms, const char* p, const char* pend)
{
    (void)ms;
    switch (*p++)
    {
    case L_ESC:
        if (p >= pend) tm_error("malformed pattern (ends with '%%')");
        return p + 1;
    case '[':
        if (*p == '^') p++;
        do
        {
            if (p >= pend) tm_error("malformed pattern (missing ']')");
            if (*(p++) == L_ESC && p < pend) p++;
        } while (*p != ']');
        return p + 1;
    default: return p;
    }
}

static int match_class(int c, int cl)
{
    int res;
    switch (tolower(cl))
    {
    case 'a': res = isalpha(c); break;
    case 'c': res = iscntrl(c); break;
    case 'd': res = isdigit(c); break;
    case 'l': res = islower(c); break;
    case 'p': res = ispunct(c); break;
    case 's': res = isspace(c); break;
    case 'u': res = isupper(c); break;
    case 'w': res = isalnum(c); break;
    case 'x': res = isxdigit(c); break;
    case 'z': res = (c == 0); break;
    default: return (cl == c);
    }
    if (isupper(cl)) res = !res;
    return res;
}

static int matchbracketclass(int c, const char* p, const char* ec)
{
    int sig = 1;
    if (*(p + 1) == '^') { sig = 0; p++; }
    while (++p < ec)
    {
        if (*p == L_ESC)
        {
            p++;
            if (match_class(c, (unsigned char)*p)) return sig;
        }
        else if (*(p + 1) == '-' && (p + 2 < ec))
        {
            p += 2;
            if ((unsigned char)*(p - 2) <= c && c <= (unsigned char)*p) return sig;
        }
        else if ((unsigned char)*p == c) return sig;
    }
    return !sig;
}

static int singlematch(int c, const char* p, const char* ep)
{
    switch (*p)
    {
    case '.': return 1;
    case L_ESC: return match_class(c, (unsigned char)*(p + 1));
    case '[': return matchbracketclass(c, p, ep - 1);
    default: return ((unsigned char)*p == c);
    }
}

static const char* do_match(MatchState* ms, const char* s, const char* p, const char* pend);

static const char* matchbalance(MatchState* ms, const char* s, const char* p, const char* pend)
{
    if (p + 1 >= pend) tm_error("unbalanced pattern");
    if (*s != *p) return NULL;
    int b = *p, e = *(p + 1), cont = 1;
    while (++s < ms->src_end)
    {
        if (*s == e) { if (--cont == 0) return s + 1; }
        else if (*s == b) cont++;
    }
    return NULL;
}

static const char* max_expand(MatchState* ms, const char* s, const char* p, const char* ep, const char* pend)
{
    ptrdiff_t i = 0;
    while ((s + i) < ms->src_end && singlematch((unsigned char)*(s + i), p, ep)) i++;
    while (i >= 0)
    {
        const char* res = do_match(ms, (s + i), ep + 1, pend);
        if (res) return res;
        i--;
    }
    return NULL;
}

static const char* min_expand(MatchState* ms, const char* s, const char* p, const char* ep, const char* pend)
{
    for (;;)
    {
        const char* res = do_match(ms, s, ep + 1, pend);
        if (res != NULL) return res;
        else if (s < ms->src_end && singlematch((unsigned char)*s, p, ep)) s++;
        else return NULL;
    }
}

static const char* start_capture(MatchState* ms, const char* s, const char* p, const char* pend, int what)
{
    int level = ms->level;
    if (level >= MAXCAPTURES) tm_error("too many captures");
    ms->capture[level].init = s;
    ms->capture[level].len = what;
    ms->level = level + 1;
    const char* res = do_match(ms, s, p, pend);
    if (res == NULL) ms->level--;
    return res;
}

static const char* end_capture(MatchState* ms, const char* s, const char* p, const char* pend)
{
    int l = capture_to_close(ms);
    ms->capture[l].len = s - ms->capture[l].init;
    const char* res = do_match(ms, s, p, pend);
    if (res == NULL) ms->capture[l].len = CAP_UNFINISHED;
    return res;
}

static const char* match_capture(MatchState* ms, const char* s, int l)
{
    l = check_capture(ms, l);
    size_t len = (size_t)ms->capture[l].len;
    if ((size_t)(ms->src_end - s) >= len && memcmp(ms->capture[l].init, s, len) == 0) return s + len;
    return NULL;
}

static const char* do_match(MatchState* ms, const char* s, const char* p, const char* pend)
{
    if (++ms->depth > 200) tm_error("pattern too complex");
init:
    if (p >= pend) { ms->depth--; return s; }
    switch (*p)
    {
    case '(':
    {
        const char* r = (*(p + 1) == ')') ? start_capture(ms, s, p + 2, pend, CAP_POSITION) : start_capture(ms, s, p + 1, pend, CAP_UNFINISHED);
        ms->depth--;
        return r;
    }
    case ')': { const char* r = end_capture(ms, s, p + 1, pend); ms->depth--; return r; }
    case L_ESC:
        switch (*(p + 1))
        {
        case 'b':
            s = matchbalance(ms, s, p + 2, pend);
            if (s == NULL) { ms->depth--; return NULL; }
            p += 4;
            goto init;
        case 'f':
        {
            p += 2;
            if (*p != '[') tm_error("missing '[' after '%%f' in pattern");
            const char* ep = classEnd(ms, p, pend);
            int previous = (s == ms->src_init) ? '\0' : (unsigned char)*(s - 1);
            int current = (s < ms->src_end) ? (unsigned char)*s : '\0';
            if (matchbracketclass(previous, p, ep - 1) || !matchbracketclass(current, p, ep - 1)) { ms->depth--; return NULL; }
            p = ep;
            goto init;
        }
        default:
            if (isdigit((unsigned char)*(p + 1)))
            {
                s = match_capture(ms, s, (unsigned char)*(p + 1));
                if (s == NULL) { ms->depth--; return NULL; }
                p += 2;
                goto init;
            }
            goto dflt;
        }
    case '$':
        if ((p + 1) == pend) { ms->depth--; return (s == ms->src_end) ? s : NULL; }
        goto dflt;
    default:
    dflt:
    {
        const char* ep = classEnd(ms, p, pend);
        int m = s < ms->src_end && singlematch((unsigned char)*s, p, ep);
        switch (*ep)
        {
        case '?':
        {
            const char* res;
            if (m && ((res = do_match(ms, s + 1, ep + 1, pend)) != NULL)) { ms->depth--; return res; }
            p = ep + 1;
            goto init;
        }
        case '*': { const char* r = max_expand(ms, s, p, ep, pend); ms->depth--; return r; }
        case '+': { const char* r = (m ? max_expand(ms, s + 1, p, ep, pend) : NULL); ms->depth--; return r; }
        case '-': { const char* r = min_expand(ms, s, p, ep, pend); ms->depth--; return r; }
        default:
            if (!m) { ms->depth--; return NULL; }
            s++;
            p = ep;
            goto init;
        }
    }
    }
}

static tv get_onecapture(MatchState* ms, int i, const char* s, const char* e)
{
    if (i >= ms->level)
    {
        if (i == 0) return SL(s, (size_t)(e - s));
        tm_error("invalid capture index");
    }
    ptrdiff_t l = ms->capture[i].len;
    if (l == CAP_UNFINISHED) tm_error("unfinished capture");
    if (l == CAP_POSITION) return N((double)(ms->capture[i].init - ms->src_init + 1));
    return SL(ms->capture[i].init, (size_t)l);
}

static int push_captures(MatchState* ms, const char* s, const char* e, tv* caps)
{
    int nlevels = (ms->level == 0 && s) ? 1 : ms->level;
    for (int i = 0; i < nlevels && i < 16; i++) caps[i] = get_onecapture(ms, i, s, e);
    return nlevels > 16 ? 16 : nlevels;
}

static ptrdiff_t posrelat(ptrdiff_t pos, size_t len)
{
    if (pos < 0) pos += (ptrdiff_t)len + 1;
    return (pos >= 0) ? pos : 0;
}

static const char* lmemfind(const char* s1, size_t l1, const char* s2, size_t l2)
{
    if (l2 == 0) return s1;
    if (l2 > l1) return NULL;
    l2--;
    l1 = l1 - l2;
    while (l1 > 0)
    {
        const char* init = (const char*)memchr(s1, *s2, l1);
        if (init == NULL) return NULL;
        init++;
        if (memcmp(init, s2 + 1, l2) == 0) return init - 1;
        l1 -= (size_t)(init - s1);
        s1 = init;
    }
    return NULL;
}

static int str_find_aux(tv sv, tv pv, double initd, int plain, int find, double* start, double* endp, tv* caps, int* ncaps)
{
    size_t l1 = tm_slen(sv), l2 = tm_slen(pv);
    const char* s = sv.s->s;
    const char* p = pv.s->s;
    ptrdiff_t init = posrelat((ptrdiff_t)initd, l1) - 1;
    if (init < 0) init = 0;
    else if ((size_t)init > l1) init = (ptrdiff_t)l1;
    if (ncaps) *ncaps = 0;
    if (find && (plain || strpbrk(p, SPECIALS) == NULL))
    {
        const char* s2 = lmemfind(s + init, l1 - (size_t)init, p, l2);
        if (s2)
        {
            *start = (double)(s2 - s + 1);
            *endp = (double)(s2 - s + (ptrdiff_t)l2);
            return 1;
        }
        return 0;
    }
    MatchState ms;
    int anchor = (*p == '^') && (p++, 1);
    const char* pend = pv.s->s + l2;
    const char* s1 = s + init;
    ms.src_init = s;
    ms.src_end = s + l1;
    do
    {
        const char* res;
        ms.level = 0;
        ms.depth = 0;
        if ((res = do_match(&ms, s1, p, pend)) != NULL)
        {
            if (find)
            {
                *start = (double)(s1 - s + 1);
                *endp = (double)(res - s);
                if (caps && ms.level > 0)
                {
                    int n = push_captures(&ms, NULL, NULL, caps);
                    if (ncaps) *ncaps = n;
                }
                return 1;
            }
            int n = push_captures(&ms, s1, res, caps);
            if (ncaps) *ncaps = n;
            return n;
        }
    } while (s1++ < ms.src_end && !anchor);
    return 0;
}

int tm_find(tv s, tv pattern, double init, int plain, double* start, double* end, tv* caps, int* ncaps)
{
    double a = 0, b = 0;
    int r = str_find_aux(s, pattern, init, plain, 1, start ? start : &a, end ? end : &b, caps, ncaps);
    return r;
}

int tm_match(tv s, tv pattern, double init, tv* caps)
{
    tv local[16];
    int n = 0;
    str_find_aux(s, pattern, init, 0, 0, NULL, NULL, caps ? caps : local, &n);
    return n;
}

int tm_matchc(tv s, const char* pattern, tv* caps)
{
    if (!tm_isstr(s)) tm_error("bad argument to 'match' (string expected, got %s)", tm_typename(s));
    return tm_match(s, S(pattern), 1, caps);
}

void tm_gmatch_init(tm_gmatch* g, tv s, tv p)
{
    tm_slen(s);
    tm_slen(p);
    g->s = s, g->p = p, g->pos = 0, g->done = 0;
}

int tm_gmatch_next(tm_gmatch* g, tv* caps)
{
    if (g->done) return 0;
    MatchState ms;
    const char* s = g->s.s->s;
    size_t ls = g->s.s->len;
    const char* p = g->p.s->s;
    const char* pend = p + g->p.s->len;
    ms.src_init = s;
    ms.src_end = s + ls;
    for (const char* src = s + g->pos; src <= ms.src_end; src++)
    {
        ms.level = 0;
        ms.depth = 0;
        const char* e = do_match(&ms, src, p, pend);
        if (e != NULL)
        {
            size_t newstart = (size_t)(e - s);
            if (e == src) newstart++; /* empty match: go at least one position */
            g->pos = newstart;
            return push_captures(&ms, src, e, caps);
        }
    }
    g->done = 1;
    return 0;
}

/* gsub */
typedef struct Buf { char* p; size_t n, cap; } Buf;
static void BufAdd(Buf* b, const char* s, size_t n)
{
    if (b->n + n + 1 > b->cap)
    {
        size_t cap = b->cap ? b->cap * 2 : 256;
        while (cap < b->n + n + 1) cap *= 2;
        char* np = (char*)tm_raw_new(cap);
        if (b->n) memcpy(np, b->p, b->n);
        b->p = np;
        b->cap = cap;
    }
    memcpy(b->p + b->n, s, n);
    b->n += n;
}

static void add_s(MatchState* ms, Buf* b, const char* s, const char* e, tv repl)
{
    size_t l = repl.s->len;
    const char* news = repl.s->s;
    for (size_t i = 0; i < l; i++)
    {
        if (news[i] != L_ESC) BufAdd(b, news + i, 1);
        else
        {
            i++;
            if (!isdigit((unsigned char)news[i])) BufAdd(b, news + i, 1);
            else if (news[i] == '0') BufAdd(b, s, (size_t)(e - s));
            else
            {
                tv cap = get_onecapture(ms, news[i] - '1', s, e);
                tv str = cap.t == TV_NUM ? tm_tostring(cap) : cap;
                BufAdd(b, str.s->s, str.s->len);
            }
        }
    }
}

static void add_value(MatchState* ms, Buf* b, const char* s, const char* e, tv repl)
{
    tv value;
    if (repl.t == TV_FN)
    {
        tv caps[16];
        int n = push_captures(ms, s, e, caps);
        value = tm_call1(repl, n, caps);
    }
    else if (repl.t == TV_TAB) value = tm_get(repl, get_onecapture(ms, 0, s, e));
    else { add_s(ms, b, s, e, repl); return; }
    if (!tm_truthy(value)) { BufAdd(b, s, (size_t)(e - s)); return; }
    if (value.t == TV_NUM) value = tm_tostring(value);
    if (value.t != TV_STR) tm_error("invalid replacement value (a %s)", tm_typename(value));
    BufAdd(b, value.s->s, value.s->len);
}

tv tm_gsub(tv sv, tv pv, tv repl, int max_s, int* count)
{
    size_t srcl = tm_slen(sv);
    const char* src = sv.s->s;
    const char* p = tm_cstr(pv);
    const char* pend = p + pv.s->len;
    if (repl.t == TV_NUM) repl = tm_tostring(repl);
    if (!(repl.t == TV_STR || repl.t == TV_TAB || repl.t == TV_FN)) tm_error("bad argument to 'gsub' (string/function/table expected)");
    int anchor = (*p == '^') && (p++, 1);
    int n = 0;
    MatchState ms;
    Buf b = {0};
    ms.src_init = src;
    ms.src_end = src + srcl;
    if (max_s < 0) max_s = (int)srcl + 1;
    while (n < max_s)
    {
        ms.level = 0;
        ms.depth = 0;
        const char* e = do_match(&ms, src, p, pend);
        if (e)
        {
            n++;
            add_value(&ms, &b, src, e, repl);
        }
        if (e && e > src) src = e;
        else if (src < ms.src_end) BufAdd(&b, src++, 1);
        else break;
        if (anchor) break;
    }
    BufAdd(&b, src, (size_t)(ms.src_end - src));
    if (count) *count = n;
    return SL(b.p, b.n);
}

/* ---- string.format ------------------------------------------------------------------------------------------------- */
#define FMT_FLAGS "-+ #0"

static void addquoted(Buf* b, tv s)
{
    size_t l = s.s->len;
    const char* p = s.s->s;
    BufAdd(b, "\"", 1);
    while (l--)
    {
        switch (*p)
        {
        case '"': case '\\': case '\n': BufAdd(b, "\\", 1); BufAdd(b, p, 1); break;
        case '\r': BufAdd(b, "\\r", 2); break;
        case '\0': BufAdd(b, "\\000", 4); break;
        default: BufAdd(b, p, 1); break;
        }
        p++;
    }
    BufAdd(b, "\"", 1);
}

tv tm_format(const char* fmt, int argc, const tv* argv)
{
    Buf b = {0};
    int arg = 0;
    const char* strfrmt = fmt;
    const char* strfrmt_end = fmt + strlen(fmt);
    while (strfrmt < strfrmt_end)
    {
        if (*strfrmt != L_ESC) { BufAdd(&b, strfrmt++, 1); continue; }
        if (*++strfrmt == L_ESC) { BufAdd(&b, strfrmt++, 1); continue; }
        char form[32], buff[512];
        const char* p = strfrmt;
        while (*p != '\0' && strchr(FMT_FLAGS, *p) != NULL) p++;
        if ((size_t)(p - strfrmt) >= sizeof(FMT_FLAGS)) tm_error("invalid format (repeated flags)");
        if (isdigit((unsigned char)*p)) p++;
        if (isdigit((unsigned char)*p)) p++;
        if (*p == '.')
        {
            p++;
            if (isdigit((unsigned char)*p)) p++;
            if (isdigit((unsigned char)*p)) p++;
        }
        if (isdigit((unsigned char)*p)) tm_error("invalid format (width or precision too long)");
        form[0] = '%';
        size_t fl = (size_t)(p - strfrmt + 1);
        memcpy(form + 1, strfrmt, fl);
        form[fl + 1] = 0;
        strfrmt = p + 1;
        if (arg >= argc) tm_error("bad argument #%d to 'format' (no value)", arg + 2);
        tv a = argv[arg++];
        switch (*p)
        {
        case 'c': snprintf(buff, sizeof buff, form, (int)tm_num(a)); BufAdd(&b, buff, strlen(buff)); break;
        case 'd': case 'i':
        {
            size_t l = strlen(form);
            char f2[40];
            memcpy(f2, form, l - 1);
            f2[l - 1] = 'l', f2[l] = 'l', f2[l + 1] = form[l - 1], f2[l + 2] = 0;
            snprintf(buff, sizeof buff, f2, (long long)tm_num(a));
            BufAdd(&b, buff, strlen(buff));
            break;
        }
        case 'o': case 'u': case 'x': case 'X':
        {
            size_t l = strlen(form);
            char f2[40];
            memcpy(f2, form, l - 1);
            f2[l - 1] = 'l', f2[l] = 'l', f2[l + 1] = form[l - 1], f2[l + 2] = 0;
            double d = tm_num(a);
            unsigned long long u = d < 0 ? (unsigned long long)(long long)d : (unsigned long long)d;
            snprintf(buff, sizeof buff, f2, u);
            BufAdd(&b, buff, strlen(buff));
            break;
        }
        case 'e': case 'E': case 'f': case 'g': case 'G':
            snprintf(buff, sizeof buff, form, tm_num(a));
            BufAdd(&b, buff, strlen(buff));
            break;
        case 'q':
            if (a.t != TV_STR) a = tm_tostring(a);
            addquoted(&b, a);
            break;
        case 's':
        {
            tv s = a.t == TV_STR ? a : tm_tostring(a);
            if (!strchr(form, '.') && s.s->len >= 100) BufAdd(&b, s.s->s, s.s->len);
            else
            {
                snprintf(buff, sizeof buff, form, s.s->s);
                BufAdd(&b, buff, strlen(buff));
            }
            break;
        }
        default: tm_error("invalid option '%%%c' to 'format'", *p);
        }
    }
    return SL(b.p ? b.p : "", b.n);
}
