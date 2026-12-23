/* The HellForge editor's pages for the R-40 Sightliner and the P-44 Mist (src/editor_pages.h, tools/geneditor.py): copies
 * of the R-63CS's and P-19 Redeemer's weapon pages on the weapons' own records (their WeaponData, ProjectileWeapon,
 * WeaponMagazine and WeaponReload, their own round and damage), with their icons, in the editor's PRIMARY and
 * SECONDARY lists. The editor's files are not changed: when it opens its editor-catalog.json or game-icons.bin
 * (CreateFileW), the file as the hooks after this one give it (another mod's combined copy, say ARMORY RESTORED's, or
 * the editor's own) is read, these pages and icons are added, and the editor reads that from this session's logs
 * folder. A file of another format, or anything that fails, is passed through unchanged. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "editor_pages.h"

uint32_t sightliner_damage(void);
uint32_t sightliner_round(void);
uint32_t mist_damage(void);
uint32_t mist_round(void);

typedef HANDLE(WINAPI* OpenFn)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static OpenFn g_open;
static const HfApi* g_hf;
static HfMod* g_mod;
static wchar_t g_paths[4][MAX_PATH], g_ours[4][MAX_PATH];   /* [0] editor-catalog.json, [1] game-icons.bin, [2] format 2's last part, [3] its secondary part */
static int g_state[4];                                       /* 0 not yet, 1 ours, -1 passed through */
static wchar_t g_folder[MAX_PATH];
static SRWLOCK g_lock = SRWLOCK_INIT;

static void Normal(const wchar_t* in, wchar_t* out, size_t n)
{
    if (!wcsncmp(in, L"\\\\?\\", 4)) in += 4;
    size_t i = 0;
    for (; in[i] && i + 1 < n; i++) out[i] = in[i] == L'/' ? L'\\' : in[i];
    out[i] = 0;
}

/* the whole file, as the hook chain after this one opens it */
static char* ReadChain(const wchar_t* path, size_t* size)
{
    HANDLE f = g_open(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER n;
    char* data = NULL;
    if (GetFileSizeEx(f, &n) && n.QuadPart > 0 && n.QuadPart < (256ll << 20) && (data = (char*)malloc((size_t)n.QuadPart + 1)))
    {
        DWORD got = 0;
        if (!ReadFile(f, data, (DWORD)n.QuadPart, &got, NULL) || got != (DWORD)n.QuadPart) { free(data); data = NULL; }
        else { data[got] = 0; *size = got; }
    }
    CloseHandle(f);
    return data;
}

typedef struct { const void* p; size_t n; } Part;
static int WriteParts(const wchar_t* path, const Part* parts, int count)
{
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int ok = 1;
    for (int i = 0; i < count && ok; i++)
    {
        DWORD put = 0;
        ok = !parts[i].n || (WriteFile(f, parts[i].p, (DWORD)parts[i].n, &put, NULL) && put == parts[i].n);
    }
    CloseHandle(f);
    return ok;
}

/* our objects with this run's projectile and damage ids */
static char* Objects(size_t* n)
{
    char ids[4][16];
    snprintf(ids[0], 16, "%u", sightliner_round());
    snprintf(ids[1], 16, "%u", sightliner_damage());
    snprintf(ids[2], 16, "%u", mist_round());
    snprintf(ids[3], 16, "%u", mist_damage());
    static const char* const keys[4] = {"@PROJ_SL@", "@DMG_SL@", "@PROJ_MI@", "@DMG_MI@"};
    char* out = (char*)malloc(sizeof kEdObjects + 64);
    if (!out) return NULL;
    size_t o = 0;
    for (const char* p = kEdObjects; *p;)
    {
        int hit = -1;
        for (int k = 0; k < 4 && hit < 0; k++) if (!strncmp(p, keys[k], strlen(keys[k]))) hit = k;
        if (hit >= 0) { size_t l = strlen(ids[hit]); memcpy(out + o, ids[hit], l); o += l; p += strlen(keys[hit]); }
        else out[o++] = *p++;
    }
    out[o] = 0;
    *n = o;
    return out;
}

/* Editor 0.4.2 (catalogue format 2): editor-catalog.json is an index ("files": one file per section, read in that
 * order) and the editor makes the pages of mods' arsenal weapons itself (the Sightliner's and the Mist's: copies of the
 * R-63CS's and P-19 Redeemer's on their own records). Only the stratagem templates the Apex's and Nova's pages are copied
 * from (stratagem types 148 and 146, which no vanilla page has) are added, in the last file, so a vanilla
 * page is always found first for the vanilla entities their rows name. */
static int TemplatesEnd(const char* text)
{
    const char* mine = strstr(text, ",{\"id\":\"mod/scope-of-authority/");
    return mine ? (int)(mine - text) : -1;
}
static int HasWord(const char* p, size_t n, const char* w)
{
    size_t l = strlen(w);
    for (size_t i = 0; i + l <= n; i++) if (!memcmp(p + i, w, l)) return 1;
    return 0;
}
static int Index(const char* text)
{
    const char* files = strstr(text, "\"files\"");
    const char* open = files ? strchr(files, '[') : NULL;
    const char* close = open ? strchr(open, ']') : NULL;
    if (!close) return 0;
    const char* last = NULL, *end = NULL;
    for (const char* q = open; q && q < close; )
    {
        const char* a = strchr(q, '"');
        if (!a || a >= close) break;
        const char* b = strchr(a + 1, '"');
        if (!b || b > close) break;
        last = a + 1, end = b;
        q = b + 1;
    }
    /* 2.27.10: the part with the SECONDARY pages (the P-19 Redeemer's), for the Mist's template (SecondaryPart) */
    for (const char* q = open; q && q < close; )
    {
        const char* a = strchr(q, '"');
        if (!a || a >= close) break;
        const char* b = strchr(a + 1, '"');
        if (!b || b > close) break;
        if (b - a - 1 > 5 && b - a - 1 < 120 && HasWord(a + 1, (size_t)(b - a - 1), "secondary"))
        {
            wchar_t nm[128], t2[MAX_PATH];
            int k = MultiByteToWideChar(CP_UTF8, 0, a + 1, (int)(b - a - 1), nm, 127);
            if (k > 0) { nm[k] = 0; swprintf(t2, MAX_PATH, L"%ls\\%ls", g_folder, nm); Normal(t2, g_paths[3], MAX_PATH); g_state[3] = 0; }
        }
        q = b + 1;
    }
    if (!last || end - last <= 5 || end - last >= 120) return 0;
    wchar_t name[128], tmp[MAX_PATH];
    int n = MultiByteToWideChar(CP_UTF8, 0, last, (int)(end - last), name, 127);
    if (n <= 0) return 0;
    name[n] = 0;
    if (wcschr(name, L'\\') || wcschr(name, L'/')) return 0;
    swprintf(tmp, MAX_PATH, L"%ls\\%ls", g_folder, name);
    Normal(tmp, g_paths[2], MAX_PATH);
    return 1;
}
static int BuildPart(void)
{
    size_t n = 0, on = 0;
    char* text = ReadChain(g_paths[2], &n);
    if (!text) return 0;
    int ok = 0;
    char* objs = strstr(text, "\"objects\"");
    char* open = objs ? strchr(objs, '[') : NULL;
    if (!open) g_hf->log(g_mod, "SoA editor: the catalogue's last part lists no objects: no Apex or Nova pages");
    else if (strstr(text, "\"scope-of-authority/template/")) g_hf->log(g_mod, "SoA editor: the catalogue has the templates already");
    else
    {
        char* ours = Objects(&on);
        int cut = ours ? TemplatesEnd(ours) : -1;
        size_t head = (size_t)(open + 1 - text);
        const char* rest = open + 1;
        while (*rest == ' ' || *rest == '\n' || *rest == '\r' || *rest == '\t') rest++;
        /* 2.27.11: and this mod's own Mist page (its own records, round, damage, magazine and reload): the editor's copy of
         * the Redeemer's page cannot reach its damage (the Redeemer fires round 0 until an ammunition choice names one),
         * so that copy comes from the hidden template (SecondaryPart) and stays hidden with it, and this page is the one
         * listed */
        const char* mist = ours ? strstr(ours, "{\"id\":\"mod/scope-of-authority/mist\"") : NULL;
        size_t mistLen = 0;
        if (mist)
        {
            int depth = 0, inString = 0;
            const char* b = mist;
            for (; *b; b++)
            {
                if (inString) { if (*b == '\\') b++; else if (*b == '"') inString = 0; continue; }
                if (*b == '"') inString = 1;
                else if (*b == '{') depth++;
                else if (*b == '}' && --depth == 0) break;
            }
            if (*b) mistLen = (size_t)(b + 1 - mist);
        }
        if (cut > 0)
        {
            Part parts[6] = {{text, head}, {ours, (size_t)cut}, {",", mistLen ? 1u : 0u}, {mist, mistLen}, {",", *rest == ']' ? 0u : 1u}, {open + 1, n - head}};
            ok = WriteParts(g_ours[2], parts, 6);
            if (ok && mistLen) g_hf->log(g_mod, "SoA editor: the P-44 Mist's own page added (its round, damage, magazine and reload)");
        }
        free(ours);
        if (ok) g_hf->log(g_mod, "SoA editor: the Apex's and Nova's page templates added to the editor's catalogue (format 2; the editor "
            "makes the Sightliner's and Mist's pages itself)");
    }
    free(text);
    return ok;
}

/* 2.27.10: the Mist's editor page. The editor copies a mod weapon's page from its base's, and the P-19 Redeemer's has
 * its projectile, damage and magazine only behind its ammunition and magazine choices (attachments), which a copy leaves
 * out: the Mist's page had 18 fields. So the part with the SECONDARY pages gets, before the Redeemer's, a template of
 * the Redeemer's entity with those fields as plain rows (this mod's own Mist page, pointed at the Redeemer's entity, its
 * round 291 and damage 73): the editor takes the first page naming the base's entity, so the Mist's copy comes from
 * this one, with its own records, round and damage. The template's section (soa-template) is not listed. */
static void Replace(char** text, size_t* n, const char* from, const char* to)
{
    size_t fl = strlen(from), tl = strlen(to), count = 0;
    for (char* q = *text; (q = strstr(q, from)); q += fl) count++;
    if (!count) return;
    char* out = (char*)malloc(*n + count * (tl > fl ? tl - fl : 0) + 1);
    if (!out) return;
    size_t o = 0;
    for (char* q = *text; *q;)
        if (!strncmp(q, from, fl)) { memcpy(out + o, to, tl); o += tl; q += fl; }
        else out[o++] = *q++;
    out[o] = 0;
    free(*text);
    *text = out, *n = o;
}
static char* MistTemplate(size_t* n)
{
    const char* a = strstr(kEdObjects, "{\"id\":\"mod/scope-of-authority/mist\"");
    if (!a) return NULL;
    int depth = 0, inString = 0;
    const char* b = a;
    for (; *b; b++)
    {
        if (inString) { if (*b == '\\') b++; else if (*b == '"') inString = 0; continue; }
        if (*b == '"') inString = 1;
        else if (*b == '{') depth++;
        else if (*b == '}' && --depth == 0) break;
    }
    if (!*b) return NULL;
    *n = (size_t)(b + 1 - a);
    char* t = (char*)malloc(*n + 1);
    if (!t) return NULL;
    memcpy(t, a, *n), t[*n] = 0;
    static const char* const kSwap[][2] = {
        {"\"id\":\"mod/scope-of-authority/mist\"", "\"id\":\"scope-of-authority/template/p19\""},
        {"\"name\":\"P-44 Mist\"", "\"name\":\"Scope of Authority template P-19\""},
        {"\"category\":\"secondary\"", "\"category\":\"soa-template\""},
        {"\"cat\":\"mod:giblett.scope-of-authority\"", "\"cat\":\"soa-template\""},
        {"\"target\":\"P-44 Mist\"", "\"target\":\"scope-of-authority/template/p19\""},
        {"0x027DEC442CC26A90", "0x3575AABC5F1F9326"}, {"@PROJ_MI@", "0"}, {"@DMG_MI@", "73"}, {"\"mod|", "\"tpl|"}};
    for (unsigned k = 0; k < sizeof kSwap / sizeof kSwap[0]; k++) Replace(&t, n, kSwap[k][0], kSwap[k][1]);
    return t;
}
static int SecondaryPart(void)
{
    size_t n = 0, tn = 0;
    char* text = ReadChain(g_paths[3], &n);
    if (!text) return 0;
    int ok = 0;
    char* objs = strstr(text, "\"objects\"");
    char* open = objs ? strchr(objs, '[') : NULL;
    char* tpl = open && !strstr(text, "scope-of-authority/template/p19") ? MistTemplate(&tn) : NULL;
    if (tpl)
    {
        size_t head = (size_t)(open + 1 - text);
        const char* rest = open + 1;
        while (*rest == ' ' || *rest == '\n' || *rest == '\r' || *rest == '\t') rest++;
        Part parts[4] = {{text, head}, {tpl, tn}, {",", *rest == ']' ? 0u : 1u}, {open + 1, n - head}};
        ok = WriteParts(g_ours[3], parts, 4);
        if (ok) g_hf->log(g_mod, "SoA editor: the Mist's page template (the Redeemer's fields as plain rows) added before the Redeemer's page");
    }
    else g_hf->log(g_mod, "SoA editor: the SECONDARY part has no objects or has the template already: the Mist's page is the editor's own copy");
    free(tpl);
    free(text);
    return ok;
}

static int BuildCatalog(void)
{
    size_t n = 0, on = 0;
    char* text = ReadChain(g_paths[0], &n);
    if (!text) return 0;
    int ok = 0;
    char* objs = strstr(text, "\"objects\"");
    char* open = objs ? strchr(objs, '[') : NULL;
    if (!sightliner_round() || !mist_round()) g_hf->log(g_mod, "SoA editor: the weapons' rounds are not registered: no pages");
    else if (strstr(text, "\"format\": 2") || strstr(text, "\"format\":2"))
    {
        if (!Index(text)) g_hf->log(g_mod, "SoA editor: the catalogue's index lists no files: no pages");
        else g_state[2] = 0;   /* its last file gets the templates when the editor opens it; the index is passed through */
    }
    else if (!strstr(text, "\"format\": 1") && !strstr(text, "\"format\":1")) g_hf->log(g_mod, "SoA editor: the catalogue is of another format: no pages");
    else if (!open) g_hf->log(g_mod, "SoA editor: the catalogue lists no objects: no pages");
    else if (strstr(text, "\"mod/scope-of-authority/")) g_hf->log(g_mod, "SoA editor: the catalogue has the pages already");
    else
    {
        char* ours = Objects(&on);
        size_t head = (size_t)(open + 1 - text);
        const char* rest = open + 1;
        while (*rest == ' ' || *rest == '\n' || *rest == '\r' || *rest == '\t') rest++;
        Part parts[4] = {{text, head}, {ours, on}, {",", *rest == ']' ? 0u : 1u}, {open + 1, n - head}};
        ok = ours && WriteParts(g_ours[0], parts, 4);
        free(ours);
        if (ok) g_hf->log(g_mod, "SoA editor: R-40 Sightliner and P-44 Mist pages added to the editor's catalogue");
    }
    free(text);
    return ok;
}

static int BuildIcons(void)
{
    size_t n = 0;
    char* data = ReadChain(g_paths[1], &n);
    if (!data) return 0;
    int ok = 0;
    uint32_t version = 0, count = 0;
    if (n >= 12 && !memcmp(data, "HFIC", 4)) { memcpy(&version, data + 4, 4); memcpy(&count, data + 8, 4); }
    if (version != 2) g_hf->log(g_mod, "SoA editor: game-icons.bin is of another format: no icons");
    else
    {
        count += ED_ICON_COUNT;
        memcpy(data + 8, &count, 4);
        Part parts[2] = {{data, n}, {kEdIcons, sizeof kEdIcons}};
        ok = WriteParts(g_ours[1], parts, 2);
        if (ok) g_hf->log(g_mod, "SoA editor: the Sightliner's and Mist's icons added (%u icons)", count);
    }
    free(data);
    return ok;
}

static HANDLE WINAPI OpenDetour(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD creation, DWORD flags, HANDLE templ)
{
    if (path && (access & GENERIC_READ) && !(access & GENERIC_WRITE) && creation == OPEN_EXISTING)
    {
        const wchar_t* tail = wcsrchr(path, L'\\');
        const wchar_t* tail2 = wcsrchr(path, L'/');
        if (tail2 > tail) tail = tail2;
        tail = tail ? tail + 1 : path;
        int which = !_wcsicmp(tail, L"editor-catalog.json") ? 0 : !_wcsicmp(tail, L"game-icons.bin") ? 1
                  : !_wcsnicmp(tail, L"editor-catalog-", 15) ? 2 : -1;
        if (which >= 0)
        {
            wchar_t p[MAX_PATH];
            Normal(path, p, MAX_PATH);
            if (which == 2 && g_paths[3][0] && !_wcsicmp(p, g_paths[3])) which = 3;
            if (g_paths[which][0] && !_wcsicmp(p, g_paths[which]))
            {
                AcquireSRWLockExclusive(&g_lock);
                if (!g_state[which]) g_state[which] = (which == 3 ? SecondaryPart() : which == 2 ? BuildPart() : which ? BuildIcons() : BuildCatalog()) ? 1 : -1;
                int mine = g_state[which] == 1;
                ReleaseSRWLockExclusive(&g_lock);
                if (mine) return g_open(g_ours[which], access, share, sa, creation, flags, templ);
            }
        }
    }
    return g_open(path, access, share, sa, creation, flags, templ);
}

void soa_editor_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf;
    g_mod = mod;
    if (hf->size <= offsetof(HfApi, hook_ex) || !hf->hook_ex || hf->size <= offsetof(HfApi, mods) || !hf->mods || !hf->logs_folder) return;
    char folder[MAX_PATH] = "";
    for (uint32_t i = 0; i < 512; i++)
    {
        HfModInfo info = {sizeof info};
        if (!hf->mods(mod, i, &info)) break;
        if (info.id && info.folder && !strcmp(info.id, "hellforge.editor")) { snprintf(folder, sizeof folder, "%s", info.folder); break; }
    }
    if (!folder[0]) { hf->log(mod, "SoA editor: the HellForge editor is not enabled: no editor pages"); return; }
    wchar_t wf[MAX_PATH], wl[MAX_PATH], tmp[MAX_PATH];
    MultiByteToWideChar(CP_UTF8, 0, folder, -1, wf, MAX_PATH);
    Normal(wf, g_folder, MAX_PATH);
    MultiByteToWideChar(CP_UTF8, 0, hf->logs_folder(mod), -1, wl, MAX_PATH);
    static const wchar_t* const names[2] = {L"editor-catalog.json", L"game-icons.bin"};
    for (int k = 0; k < 2; k++)
    {
        swprintf(tmp, MAX_PATH, L"%ls\\%ls", wf, names[k]);
        Normal(tmp, g_paths[k], MAX_PATH);
        swprintf(g_ours[k], MAX_PATH, L"%ls\\soa-%ls", wl, names[k]);
    }
    swprintf(g_ours[2], MAX_PATH, L"%ls\\soa-editor-catalog-part.json", wl);
    swprintf(g_ours[3], MAX_PATH, L"%ls\\soa-editor-catalog-secondary.json", wl);
    g_state[3] = -1;   /* until a format 2 index names its SECONDARY file */
    g_state[2] = -1;   /* until a format 2 index names its last file */
    uintptr_t target = (uintptr_t)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "CreateFileW");
    /* before other mods' redirects (ARMORY RESTORED's is 100): it reads their combined file through them */
    if (!target || hf->hook_ex(mod, target, (void*)OpenDetour, (void**)&g_open, 110)) { hf->log(mod, "SoA editor: CreateFileW could not be hooked: no editor pages"); return; }
    hf->log(mod, "SoA editor: pages for the R-40 Sightliner and P-44 Mist prepared for the editor (%s)", folder);
}
