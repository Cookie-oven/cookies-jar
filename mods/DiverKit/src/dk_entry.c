/* DiverKit for HellForge: the code mod's entry.
 *
 * The Bingus build was a Lua addon the Bingus loader ran in the game's Lua state. HellForge loads this DLL instead;
 * it starts the translated main script (dk_main.c) on the game thread's first frame (the original scheduled itself
 * from the loader the same way) and then, every frame, lets the runtime it shares with other mods run the update hook
 * chain (tm_rt_frame) and draws the overlay.
 *
 * Folders: DiverKit.log (and its rotated copies) go to the session's HellForge logs folder; presets stay where the
 * Bingus build kept them, %LOCALAPPDATA%\CowboyBingus\Helldivers2\Loadouts (beside HD2 Transmog's folder), so existing
 * presets carry over. DK_DIR overrides that base folder (tests). When that folder is read-only to the game (HellForge's
 * sandbox), the session's own LOCALAPPDATA is used and the presets are copied into it once (8.14.35). */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hellforge_mod.h"
#include "dk.h"
#include "dk_main.h"
#include "tm_host.h"
#include "tm_tick.h"
#include "dk_res.h"

static const HfApi* hf;
static HfMod* hmod;
static int slot = -1;

void tm_init_runtime(void) {}

static void HostLog(const char* line) { hf->log(hmod, "%s", line); }

static char logs[MAX_PATH * 3], presetLogs[MAX_PATH * 3];

static void MakeDir(const char* utf8)
{
    wchar_t w[MAX_PATH * 2];
    if (MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, MAX_PATH * 2)) CreateDirectoryW(w, NULL);
}

/* The user's real local application data folder. HellForge runs the game with LOCALAPPDATA pointing at its own copy
 * (userdata\environment\Local), but the presets the Bingus build saved are in the real one: take the folder from the
 * account's profile (userenv's GetUserProfileDirectoryW, which reads the logon token, not the environment), when its
 * CowboyBingus folder exists there. */
typedef BOOL(WINAPI* ProfileDirFn)(HANDLE, LPWSTR, LPDWORD);
typedef BOOL(WINAPI* OpenTokenFn)(HANDLE, DWORD, PHANDLE);
static int RealLocalAppData(char* out, size_t cap)
{
    /* (userenv.dll and advapi32.dll loaded here: the DLL imports only kernel32, user32 and the UCRT) */
    HMODULE userenv = LoadLibraryW(L"userenv.dll");
    HMODULE advapi = LoadLibraryW(L"advapi32.dll");
    if (!userenv || !advapi) return 0;
    ProfileDirFn get = (ProfileDirFn)(void*)GetProcAddress(userenv, "GetUserProfileDirectoryW");
    OpenTokenFn openToken = (OpenTokenFn)(void*)GetProcAddress(advapi, "OpenProcessToken");
    HANDLE token;
    if (!get || !openToken || !openToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return 0;
    wchar_t w[MAX_PATH];
    DWORD n = MAX_PATH;
    BOOL ok = get(token, w, &n);
    CloseHandle(token);
    if (!ok) return 0;
    wchar_t probe[MAX_PATH + 64];
    _snwprintf(probe, MAX_PATH + 64, L"%ls\\AppData\\Local\\CowboyBingus", w);
    probe[MAX_PATH + 63] = 0;
    DWORD attr = GetFileAttributesW(probe);
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    char u[MAX_PATH * 3];
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, NULL, NULL)) return 0;
    snprintf(out, cap, "%s/AppData/Local", u);
    return 1;
}

/* r19: the local application data folder as Windows gives it to a program, when the real profile's has no
 * CowboyBingus folder: LOCALAPPDATA with its %NAME% references expanded (a session's value came as
 * "%USERPROFILE%\AppData\Local", unexpanded); if one is still left, the shell's known folder (shell32 / ole32 loaded
 * here), then the account's profile folder + \AppData\Local, then USERPROFILE + \AppData\Local. */
static int LadUnexpanded(const wchar_t* w)
{
    const wchar_t* open = wcschr(w, L'%');
    const wchar_t* close = open ? wcschr(open + 1, L'%') : NULL;
    return close && close > open + 1;
}
static int LadUtf8(const wchar_t* w, const char* suffix, char* out, size_t cap)
{
    char u[MAX_PATH * 6];
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, NULL, NULL) || !u[0]) return 0;
    snprintf(out, cap, "%s%s", u, suffix);
    return 1;
}
static int LadVariable(const wchar_t* name, wchar_t* w, DWORD cap)
{
    wchar_t raw[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(name, raw, MAX_PATH * 2);
    if (n == 0 || n >= MAX_PATH * 2) return 0;
    DWORD k = ExpandEnvironmentStringsW(raw, w, cap);
    return k > 0 && k <= cap && w[0] && !LadUnexpanded(w);
}
typedef BOOL(WINAPI* LadProfileFn)(HANDLE, LPWSTR, LPDWORD);
typedef BOOL(WINAPI* LadTokenFn)(HANDLE, DWORD, PHANDLE);
typedef HRESULT(WINAPI* LadKnownFn)(const GUID*, DWORD, HANDLE, PWSTR*);
typedef void(WINAPI* LadFreeFn)(void*);
static int LadResolve(char* out, size_t cap)
{
    wchar_t w[MAX_PATH * 2];
    if (LadVariable(L"LOCALAPPDATA", w, MAX_PATH * 2)) return LadUtf8(w, "", out, cap);
    HMODULE shell = LoadLibraryW(L"shell32.dll"), ole = LoadLibraryW(L"ole32.dll");
    LadKnownFn known = shell ? (LadKnownFn)(void*)GetProcAddress(shell, "SHGetKnownFolderPath") : NULL;
    LadFreeFn memFree = ole ? (LadFreeFn)(void*)GetProcAddress(ole, "CoTaskMemFree") : NULL;
    if (known && memFree)
    {
        static const GUID localAppData = {0xF1B32785, 0x6FBA, 0x4FCF, {0x9D, 0x55, 0x7B, 0x8E, 0x7F, 0x15, 0x70, 0x91}};
        PWSTR p = NULL;
        int ok = known(&localAppData, 0, NULL, &p) == S_OK && p && p[0] && !LadUnexpanded(p) && LadUtf8(p, "", out, cap);
        if (p) memFree(p);
        if (ok) return 1;
    }
    HMODULE userenv = LoadLibraryW(L"userenv.dll"), advapi = LoadLibraryW(L"advapi32.dll");
    LadProfileFn get = userenv ? (LadProfileFn)(void*)GetProcAddress(userenv, "GetUserProfileDirectoryW") : NULL;
    LadTokenFn openToken = advapi ? (LadTokenFn)(void*)GetProcAddress(advapi, "OpenProcessToken") : NULL;
    HANDLE token;
    if (get && openToken && openToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        DWORD n = MAX_PATH * 2;
        BOOL ok = get(token, w, &n);
        CloseHandle(token);
        if (ok && w[0] && !LadUnexpanded(w)) return LadUtf8(w, "/AppData/Local", out, cap);
    }
    if (LadVariable(L"USERPROFILE", w, MAX_PATH * 2)) return LadUtf8(w, "/AppData/Local", out, cap);
    return 0;
}

/* 8.14.35: HellForge's sandbox runs the game at low integrity. It can read the account's real AppData but not write
 * it, so presets saved there were lost (the Bingus folder existed, every save failed). Writable() tells; when the real
 * folder is read-only the session's own LOCALAPPDATA is used (the sandbox copies it back after the game) and the
 * real folder's presets are copied in once (CopyTree, never over a file already there). */
static int Writable(const char* utf8)
{
    wchar_t w[MAX_PATH * 2 + 32];
    if (!MultiByteToWideChar(CP_UTF8, 0, utf8, -1, w, MAX_PATH * 2)) return 0;
    for (wchar_t* p = w; *p; p++) if (*p == L'/') *p = L'\\';
    wcscat(w, L"\\.write-probe");
    HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    CloseHandle(h);
    return 1;
}

static int CopyTree(const wchar_t* from, const wchar_t* to, int depth)
{
    if (depth > 4) return 0;
    CreateDirectoryW(to, NULL);
    wchar_t pat[MAX_PATH * 2 + 8];
    _snwprintf(pat, MAX_PATH * 2 + 8, L"%ls\\*", from);
    pat[MAX_PATH * 2 + 7] = 0;
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(pat, &fd);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int copied = 0;
    do
    {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L"..") || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        wchar_t a[MAX_PATH * 2 + 8], b[MAX_PATH * 2 + 8];
        _snwprintf(a, MAX_PATH * 2 + 8, L"%ls\\%ls", from, fd.cFileName);
        _snwprintf(b, MAX_PATH * 2 + 8, L"%ls\\%ls", to, fd.cFileName);
        a[MAX_PATH * 2 + 7] = b[MAX_PATH * 2 + 7] = 0;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) copied += CopyTree(a, b, depth + 1);
        else
        {
            size_t len = wcslen(fd.cFileName);
            if (len > 4 && !_wcsicmp(fd.cFileName + len - 4, L".tmp")) continue;
            if (CopyFileW(a, b, TRUE)) copied++;
        }
    } while (FindNextFileW(f, &fd));
    FindClose(f);
    return copied;
}

static char storageNote[MAX_PATH * 7];

static int Folders(void)
{
    /* the Bingus base folder (its loader made it; create it when this is the first mod to use it) */
    char base[MAX_PATH * 3];
    const char* override = getenv("DK_DIR");
    if (override && *override) snprintf(base, sizeof base, "%s", override);
    else if (RealLocalAppData(base, sizeof base))
    {
        char real[MAX_PATH * 3];
        snprintf(real, sizeof real, "%s", base);
        snprintf(base, sizeof base, "%s/CowboyBingus/Helldivers2", real);
        MakeDir(base);
        char u[MAX_PATH * 6];
        if (!Writable(base) && LadResolve(u, sizeof u))
        {
            char shared[MAX_PATH * 3];
            snprintf(shared, sizeof shared, "%s", base);
            snprintf(base, sizeof base, "%s/CowboyBingus", u);
            MakeDir(base);
            snprintf(base, sizeof base, "%s/CowboyBingus/Helldivers2", u);
            MakeDir(base);
            wchar_t a[MAX_PATH * 2], b[MAX_PATH * 2];
            int copied = 0;
            char from[MAX_PATH * 3 + 16], to[MAX_PATH * 3 + 16];
            snprintf(from, sizeof from, "%s/Loadouts", shared);
            snprintf(to, sizeof to, "%s/Loadouts", base);
            if (MultiByteToWideChar(CP_UTF8, 0, from, -1, a, MAX_PATH * 2) && MultiByteToWideChar(CP_UTF8, 0, to, -1, b, MAX_PATH * 2))
            {
                for (wchar_t* p = a; *p; p++) if (*p == L'/') *p = L'\\';
                for (wchar_t* p = b; *p; p++) if (*p == L'/') *p = L'\\';
                copied = CopyTree(a, b, 0);
            }
            snprintf(storageNote, sizeof storageNote,
                "storage: %s is read-only to the game (HellForge's sandbox); presets are saved in %s instead, %d preset file(s) copied from it",
                shared, base, copied);
        }
    }
    else
    {
        char u[MAX_PATH * 6];
        if (!LadResolve(u, sizeof u)) return 0; /* (LOCALAPPDATA expanded: r19) */
        snprintf(base, sizeof base, "%s/CowboyBingus", u);
        MakeDir(base);
        snprintf(base, sizeof base, "%s/CowboyBingus/Helldivers2", u);
    }
    MakeDir(base);
    snprintf(presetLogs, sizeof presetLogs, "%s/logs", base);
    const char* l = hf->size >= offsetof(HfApi, logs_folder) + sizeof(void*) && hf->logs_folder ? hf->logs_folder(hmod) : "";
    if (l && *l) snprintf(logs, sizeof logs, "%s", l);
    else snprintf(logs, sizeof logs, "%s", presetLogs), MakeDir(presetLogs);
    for (char* p = logs; *p; p++) if (*p == '\\') *p = '/';
    for (char* p = presetLogs; *p; p++) if (*p == '\\') *p = '/';
    return 1;
}

static int started;

/* The game's data folder (the HellForge copy's game\\data) for the icon art (dk_res.h): the first of the game
 * executable's folder's ../data, game.dll's folder's ../data, the working folder's data and the installation's
 * game\\data (from this mod's folder) that holds bundles.nxa. HellForge decodes game.dll itself, so its module path
 * may not be in the game's folder. */
static int DataFolderFrom(const wchar_t* file, const wchar_t* rel, char* out, size_t cap)
{
    wchar_t w[MAX_PATH * 2];
    _snwprintf(w, MAX_PATH * 2, L"%ls", file);
    w[MAX_PATH * 2 - 1] = 0;
    wchar_t* slash = wcsrchr(w, L'\\');
    if (!slash) return 0;
    *slash = 0;
    wchar_t probe[MAX_PATH * 2 + 64];
    _snwprintf(probe, MAX_PATH * 2 + 64, L"%ls\\%ls\\bundles.nxa", w, rel);
    probe[MAX_PATH * 2 + 63] = 0;
    if (GetFileAttributesW(probe) == INVALID_FILE_ATTRIBUTES) return 0;
    wchar_t dir[MAX_PATH * 2 + 64];
    _snwprintf(dir, MAX_PATH * 2 + 64, L"%ls\\%ls", w, rel);
    dir[MAX_PATH * 2 + 63] = 0;
    return WideCharToMultiByte(CP_UTF8, 0, dir, -1, out, (int)cap, NULL, NULL) > 0;
}

static void StartResources(void)
{
    char data[MAX_PATH * 3 + 64];
    wchar_t w[MAX_PATH * 2];
    int found = 0;
    DWORD n = GetModuleFileNameW(NULL, w, MAX_PATH * 2);
    if (n && n < MAX_PATH * 2) found = DataFolderFrom(w, L"..\\data", data, sizeof data);
    HMODULE game = GetModuleHandleW(L"game.dll");
    if (!found && game && (n = GetModuleFileNameW(game, w, MAX_PATH * 2)) && n < MAX_PATH * 2) found = DataFolderFrom(w, L"..\\data", data, sizeof data);
    if (!found && GetCurrentDirectoryW(MAX_PATH * 2 - 8, w))
    {
        wcscat(w, L"\\x");
        found = DataFolderFrom(w, L"data", data, sizeof data);
    }
    if (!found)
    {
        /* <installation>\\mods\\<mod> -> <installation>\\game\\data */
        char folder[MAX_PATH * 3];
        snprintf(folder, sizeof folder, "%s", hf->mod_folder(hmod));
        wchar_t mf[MAX_PATH * 2];
        if (MultiByteToWideChar(CP_UTF8, 0, folder, -1, mf, MAX_PATH * 2))
        {
            for (wchar_t* q = mf; *q; q++) if (*q == L'/') *q = L'\\';
            size_t len = wcslen(mf);
            while (len && mf[len - 1] == L'\\') mf[--len] = 0;
            wcscat(mf, L"\\x");
            found = DataFolderFrom(mf, L"..\\..\\game\\data", data, sizeof data);
        }
    }
    if (!found) { hf->log(hmod, "icons: the game's data folder (bundles.nxa) was not found; game icon art is off"); return; }
    for (char* p = data; *p; p++) if (*p == '\\') *p = '/';
    char cache[MAX_PATH * 3 + 64];
    snprintf(cache, sizeof cache, "%s/../DiverKit-icon-index.bin", presetLogs);
    hf->log(hmod, "icons: reading game art from %s", data);
    dk_res_start(data, cache, NULL);
}

static void Frame(HfMod* mod, float dt, void* user)
{
    (void)mod, (void)user;
    if (!started)
    {
        started = 1;
        if (!Folders()) { hf->log(hmod, "LOCALAPPDATA is unavailable; DiverKit is off"); started = 2; return; }
        if (storageNote[0]) hf->log(hmod, "%s", storageNote);
        dk_settings s = {logs, presetLogs};
        if (!dk_main_start(&s)) started = 2;
        else hf->log(hmod, "DiverKit started: log %s/" DK_LOG_NAME ", presets %s/../Loadouts", logs, presetLogs);
        if (started == 1) { extern char dk_icons_dump_dir[1024]; snprintf(dk_icons_dump_dir, sizeof dk_icons_dump_dir, "%s", logs); StartResources(); }
    }
    static int resReported;
    if (!resReported && dk_res_ready()) resReported = 1, hf->log(hmod, "%s", dk_res_status());
    /* the hook chain runs once per frame whichever mod's callback comes first; other mods' hooks keep running even
     * when DiverKit itself did not start */
    tm_rt_frame(slot, (double)dt);
    tm_gui_present();
}

/* Mod-added stratagems (complete once every mod's init ran): the stratagem types past the game's own */
static void ContentStratagems(void)
{
    if (hf->size < offsetof(HfApi, content) + sizeof(void*) || !hf->content) return;
    double limit = 0, first = 0;
    int count = 0;
    for (uint32_t i = 0;; i++)
    {
        HfContent c;
        memset(&c, 0, sizeof c);
        c.size = sizeof c;
        if (!hf->content(hmod, i, &c)) break;
        if (c.kind == 3u /* HF_KIND_STRATAGEM */ && (double)c.id + 1 > limit) limit = (double)c.id + 1;
        if (c.kind == 3u) { count++; if (first == 0 || (double)c.id < first) first = (double)c.id; }
    }
    dk_hf_stratagem_limit = limit;
    dk_hf_stratagem_first = first;
    if (count) hf->log(hmod, "%d mod-added stratagems (types up to %.0f)", count, limit - 1);
}

static void GameLoaded(HfMod* mod, HfEvent event, void* user)
{
    (void)event, (void)user;
    ContentStratagems();
    /* one HellForge game-thread slot shared with the author's other mods (tm_tick.h) */
    if (!tm_tick_join(hf, mod, Frame, NULL, "DiverKit")) hf->log(mod, "no game-thread tick yet; DiverKit starts when the shared tick gets HellForge's slot");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api, hmod = mod;
    if (api->version < 7 || api->size < offsetof(HfApi, game_state) + sizeof(void*))
    {
        api->log(mod, "DiverKit needs HellForge's mod SDK 7 or newer (this loader has %u)", api->version);
        return 1;
    }
    tm_host.log = HostLog;
    slot = tm_rt_attach("giblett.diverkit");
    if (tm_rt_shared()) api->log(mod, "sharing the runtime another mod started (interop with HD2 Transmog available)");
    /* the game's typeface: the HellForge editor ships FS Sinclair in <installation>\mods\hellforge-editor */
    char folder[MAX_PATH * 3];
    snprintf(folder, sizeof folder, "%s", api->mod_folder(mod));
    for (char* q = folder; *q; q++) if (*q == '/') *q = '\\';
    char lower[MAX_PATH * 3];
    snprintf(lower, sizeof lower, "%s", folder);
    for (char* q = lower; *q; q++) *q = (char)tolower((unsigned char)*q);
    char* at = strstr(lower, "\\mods\\");
    if (at) folder[at - lower + 5] = 0;
    else { char* slash = strrchr(folder, '\\'); if (slash) *slash = 0; }
    char fonts[MAX_PATH * 3 + 32];
    snprintf(fonts, sizeof fonts, "%s\\hellforge-editor", folder);
    tm_gui_start(fonts);
    api->log(mod, "%s (HellForge port of the Bingus build %s)", DK_TITLE, DK_BUILD);
    return api->on(mod, HF_EVENT_GAME_LOADED, GameLoaded, NULL);
}
