/* The Mod Options Menu global over Vanilla Plus Native's MODS tab (tm_modopts.h). */
#include "tm_modopts.h"
#include "tm_mod.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include "hd2_mod_options.h"

/* the shared bookkeeping, a table in the shared globals (so every mod's runtime copy sees it):
 * { rows = { [id] = { mod = , kind = 'toggle'|'choice', cbs = {fn...} } }, savers = { [mod] = fn } } */
static tv Book(void)
{
    tv g = tm_G();
    tv b = tm_gets(g, "__hd2_modopts");
    if (!tm_istab(b))
    {
        b = T("rows", tm_tab(), "savers", tm_tab());
        tm_sets(g, "__hd2_modopts", b);
    }
    return b;
}

void tm_modopts_saver(const char* mod, tv fn) { tm_sets(tm_gets(Book(), "savers"), mod, fn); }

#ifdef _WIN32
static const Hd2ModOptionsApi* api;

/* what the C callback needs to find the row again (kept in this DLL; the row itself is in the shared table) */
typedef struct Rec { char id[64], mod[64]; int choice; } Rec;
static Rec recs[256];
static int nrecs;

static tv FromMenu(int choice, int32_t v) { return choice ? N((double)v + 1) : B(v != 0); }

static void Changed(void* user, const char* id, int32_t value)
{
    Rec* r = (Rec*)user;
    tv row = tm_get(tm_gets(Book(), "rows"), S(r->id));
    if (!tm_istab(row)) return;
    tv v = FromMenu(r->choice, value);
    tv cbs = tm_gets(row, "cbs"), out[TM_MAXRET];
    int n;
    TM_IPAIRS(cbs, i, fn)
    {
        (void)i;
        if (!tm_pcall(fn, 1, &v, out, &n)) tm_log("Mod Options Menu: a change callback failed for %s: %s", r->id, tm_cstror(tm_tostring(out[0]), "?"));
    }
    tv saver = tm_gets(tm_gets(Book(), "savers"), r->mod);
    if (tm_isfn(saver) && !tm_pcall(saver, 0, NULL, out, &n)) tm_log("Mod Options Menu: saving %s's settings failed: %s", r->mod, tm_cstror(tm_tostring(out[0]), "?"));
}

static int RegisterOption(tv env, int argc, const tv* argv, tv* rets)
{
    tv id = ARG(0), spec = ARG(1);
    if (!tm_isstr(id) || !tm_istab(spec)) RET2(B(0), S("register_option(id, spec): bad arguments"));
    tv type = tm_gets(spec, "type"), mod = tm_gets(spec, "mod"), label = tm_gets(spec, "label");
    int choice = tm_eqs(type, "choice");
    if (!choice && !tm_eqs(type, "toggle")) RET2(B(0), S("unknown option type"));
    if (!tm_isstr(mod) || !tm_isstr(label)) RET2(B(0), S("an option needs a mod and a label"));
    if (tm_slen(id) >= 64 || tm_slen(mod) >= 64) RET2(B(0), S("id or mod name too long"));
    const char* choices[HD2_MOD_OPTION_MAX_CHOICES];
    uint32_t count = 2;
    int32_t value = 0;
    tv def = tm_gets(spec, "default");
    if (choice)
    {
        tv list = tm_gets(spec, "choices");
        count = tm_istab(list) ? (uint32_t)tm_len(list) : 0;
        if (count < 2 || count > HD2_MOD_OPTION_MAX_CHOICES) RET2(B(0), S("a choice needs 2 to 24 choices"));
        for (uint32_t i = 0; i < count; i++)
        {
            tv c = tm_geti(list, i + 1);
            choices[i] = tm_isstr(c) ? tm_cstr(c) : "?";
        }
        double d = tm_isnum(def) ? def.n : 1;
        value = d >= 1 && d <= count ? (int32_t)d - 1 : 0;
    }
    else value = tm_truthy(def) ? 1 : 0;
    tv rows = tm_gets(Book(), "rows");
    tv row = tm_get(rows, id);
    Rec* rec = NULL;
    for (int i = 0; i < nrecs; i++)
        if (!strcmp(recs[i].id, tm_cstr(id)) && !strcmp(recs[i].mod, tm_cstr(mod))) rec = &recs[i];
    if (!rec)
    {
        if (nrecs >= (int)(sizeof recs / sizeof recs[0])) RET2(B(0), S("too many options"));
        rec = &recs[nrecs++];
        snprintf(rec->id, sizeof rec->id, "%s", tm_cstr(id));
        snprintf(rec->mod, sizeof rec->mod, "%s", tm_cstr(mod));
    }
    rec->choice = choice;
    tv desc = tm_gets(spec, "description");
    Hd2ModOption o = {sizeof o, tm_cstr(mod), tm_cstr(id), tm_cstr(label), tm_isstr(desc) ? tm_cstr(desc) : NULL,
                      choice ? HD2_MOD_OPTION_CHOICE : HD2_MOD_OPTION_TOGGLE, count, choices, value, Changed, rec};
    if (!api->register_option(&o)) RET2(B(0), S("the MODS tab refused the option (no room, or a bad value)"));
    if (!tm_istab(row))
    {
        row = T("mod", mod, "kind", S(choice ? "choice" : "toggle"), "cbs", tm_tab());
        tm_set(rows, id, row);
    }
    RET1(B(1));
}

static int Get(tv env, int argc, const tv* argv, tv* rets)
{
    tv id = ARG(0);
    tv row = tm_isstr(id) ? tm_get(tm_gets(Book(), "rows"), id) : NIL;
    if (!tm_istab(row)) RET1(NIL);
    int32_t v;
    if (!api->get(tm_cstr(tm_gets(row, "mod")), tm_cstr(id), &v)) RET1(NIL);
    RET1(FromMenu(tm_eqs(tm_gets(row, "kind"), "choice"), v));
}

static int OnChange(tv env, int argc, const tv* argv, tv* rets)
{
    tv id = ARG(0), fn = ARG(1);
    tv row = tm_isstr(id) ? tm_get(tm_gets(Book(), "rows"), id) : NIL;
    if (!tm_istab(row) || !tm_isfn(fn)) RET1(B(0));
    tm_push(tm_gets(row, "cbs"), fn);
    RET1(B(1));
}
#endif

void tm_modopts_poll(void)
{
#ifdef _WIN32
    static int done;
    if (done) return;
    tv g = tm_G();
    if (!tm_isnil(tm_gets(g, "ModOptionsMenu"))) { done = 1; return; } /* another mod's runtime made it */
    api = hd2_mod_options();
    if (!api) return;
    done = 1;
    tm_sets(g, "ModOptionsMenu", T("api", N(1), "register_option", tm_fn(RegisterOption, NIL), "get", tm_fn(Get, NIL), "on_change", tm_fn(OnChange, NIL)));
    tm_log("Mod Options Menu: Vanilla Plus Native's MODS tab found; the mods' options are listed there");
#endif
}

/* ---- the .ini rewrite ------------------------------------------------------------------------------------------------ */
static FILE* Open(const char* path, const char* mode)
{
#ifdef _WIN32
    wchar_t w[1024], m[8];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1024) || !MultiByteToWideChar(CP_UTF8, 0, mode, -1, m, 8)) return NULL;
    return _wfopen(w, m);
#else
    return fopen(path, mode);
#endif
}

int tm_ini_update(const char* path, int n, const char* const* keys, const char* const* values)
{
    FILE* f = Open(path, "rb");
    char* text = NULL;
    size_t len = 0;
    if (f)
    {
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (size < 0 || size > (1 << 22)) { fclose(f); return 0; }
        text = (char*)malloc((size_t)size + 1);
        len = text ? fread(text, 1, (size_t)size, f) : 0;
        fclose(f);
        if (!text) return 0;
        text[len] = 0;
    }
    size_t cap = len + 256;
    for (int i = 0; i < n; i++) cap += strlen(keys[i]) + strlen(values[i]) + 8;
    char* out = (char*)malloc(cap);
    char* done = (char*)calloc((size_t)(n ? n : 1), 1);
    if (!out || !done) { free(text), free(out), free(done); return 0; }
    size_t w = 0;
    const char* p = text ? text : "";
    const char* nl = strstr(p, "\r\n") ? "\r\n" : "\n";
    while (*p)
    {
        const char* e = strchr(p, '\n');
        size_t linelen = e ? (size_t)(e - p + 1) : strlen(p);
        /* "key = value": the key is the text before '=' without spaces, on a line that isn't a comment */
        const char* s = p;
        while (s < p + linelen && (*s == ' ' || *s == '\t')) s++;
        int replaced = 0;
        if (s < p + linelen && *s != '#' && *s != ';')
        {
            const char* eq = memchr(s, '=', (size_t)(p + linelen - s));
            if (eq)
            {
                const char* ke = eq;
                while (ke > s && (ke[-1] == ' ' || ke[-1] == '\t')) ke--;
                for (int i = 0; i < n && !replaced; i++)
                {
                    size_t kl = strlen(keys[i]);
                    if ((size_t)(ke - s) == kl && !strncmp(s, keys[i], kl))
                    {
                        w += (size_t)snprintf(out + w, cap - w, "%.*s = %s%s", (int)(ke - p), p, values[i], e ? nl : "");
                        done[i] = 1, replaced = 1;
                    }
                }
            }
        }
        if (!replaced) memcpy(out + w, p, linelen), w += linelen;
        p += linelen;
    }
    for (int i = 0; i < n; i++)
        if (!done[i]) w += (size_t)snprintf(out + w, cap - w, "%s%s = %s%s", (w && out[w - 1] != '\n') ? nl : "", keys[i], values[i], nl);
    free(text), free(done);
    char tmp[1100];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = Open(tmp, "wb");
    if (!f) { free(out); return 0; }
    int ok = fwrite(out, 1, w, f) == w;
    ok = fclose(f) == 0 && ok;
    free(out);
    if (!ok) return 0;
#ifdef _WIN32
    wchar_t a[1100], b[1100];
    if (!MultiByteToWideChar(CP_UTF8, 0, tmp, -1, a, 1100) || !MultiByteToWideChar(CP_UTF8, 0, path, -1, b, 1100)) return 0;
    return MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(tmp, path) == 0;
#endif
}
