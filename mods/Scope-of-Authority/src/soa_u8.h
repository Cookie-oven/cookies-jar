/* soa_u8.h (2.24.2): file paths as UTF-8.
 *
 * HellForge hands mods their folder and the session's logs folder as UTF-8 (hellforge_mod.h: mod_folder, logs_folder).
 * The Windows "A" calls and fopen read a path in the PC's ANSI code page instead, so on a PC whose user folder has a
 * letter outside ASCII (C:\Users\<user>\Documents\HellForge) every path built from HellForge's names pointed
 * nowhere: the account sync was "not there" (the warbond and the Pale Prosecutor locked), the session's
 * registered-items.json "not found" (no armour, capes, title, cards or emote in the armory), the ini files unread.
 *
 * Included after <stdio.h> and <windows.h>, this turns those calls into their wide forms with the path read as UTF-8
 * (a path that is not valid UTF-8, such as one the A calls returned, is read in the ANSI code page as before), and the
 * strings Windows hands back (environment values, found file names) into UTF-8. Every buffer is on the stack: safe in
 * the crash note's exception handler. */
#ifndef SOA_U8_H
#define SOA_U8_H
#include <stdio.h>
#include <string.h>
#include <windows.h>

#define SOA_U8_WMAX 1024

/* path (UTF-8, else ANSI) into w; 0 when it does not fit */
static inline int soa_u8_w(const char* s, wchar_t* w, int cap)
{
    if (!s) { w[0] = 0; return 1; }
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, w, cap);
    if (n <= 0) n = MultiByteToWideChar(CP_ACP, 0, s, -1, w, cap);
    if (n <= 0) { w[0] = 0; return 0; }
    return 1;
}
/* w into UTF-8 out (size bytes); the length written (no terminator), or 0 */
static inline DWORD soa_u8_a(const wchar_t* w, char* out, DWORD size)
{
    if (!out || !size) return 0;
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)size, NULL, NULL);
    if (n <= 0) { out[0] = 0; return 0; }
    return (DWORD)(n - 1);
}

static inline FILE* soa_u8_fopen(const char* path, const char* mode)
{
    wchar_t wp[SOA_U8_WMAX], wm[16];
    if (!soa_u8_w(path, wp, SOA_U8_WMAX) || !soa_u8_w(mode, wm, 16)) return NULL;
    return _wfopen(wp, wm);
}
static inline HANDLE soa_u8_CreateFile(const char* path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD creation, DWORD flags, HANDLE templ)
{
    wchar_t wp[SOA_U8_WMAX];
    if (!soa_u8_w(path, wp, SOA_U8_WMAX)) { SetLastError(ERROR_FILENAME_EXCED_RANGE); return INVALID_HANDLE_VALUE; }
    return CreateFileW(wp, access, share, sa, creation, flags, templ);
}
static inline DWORD soa_u8_GetFileAttributes(const char* path)
{
    wchar_t wp[SOA_U8_WMAX];
    if (!soa_u8_w(path, wp, SOA_U8_WMAX)) return INVALID_FILE_ATTRIBUTES;
    return GetFileAttributesW(wp);
}
static inline BOOL soa_u8_DeleteFile(const char* path)
{
    wchar_t wp[SOA_U8_WMAX];
    return soa_u8_w(path, wp, SOA_U8_WMAX) && DeleteFileW(wp);
}
static inline BOOL soa_u8_MoveFileEx(const char* from, const char* to, DWORD flags)
{
    wchar_t wf[SOA_U8_WMAX], wt[SOA_U8_WMAX];
    return soa_u8_w(from, wf, SOA_U8_WMAX) && soa_u8_w(to, wt, SOA_U8_WMAX) && MoveFileExW(wf, wt, flags);
}
static inline void soa_u8_finddata(const WIN32_FIND_DATAW* w, WIN32_FIND_DATAA* a)
{
    memset(a, 0, sizeof *a);
    a->dwFileAttributes = w->dwFileAttributes;
    a->ftCreationTime = w->ftCreationTime, a->ftLastAccessTime = w->ftLastAccessTime, a->ftLastWriteTime = w->ftLastWriteTime;
    a->nFileSizeHigh = w->nFileSizeHigh, a->nFileSizeLow = w->nFileSizeLow;
    soa_u8_a(w->cFileName, a->cFileName, sizeof a->cFileName);
}
static inline HANDLE soa_u8_FindFirstFile(const char* pattern, WIN32_FIND_DATAA* a)
{
    wchar_t wp[SOA_U8_WMAX];
    WIN32_FIND_DATAW w;
    if (!soa_u8_w(pattern, wp, SOA_U8_WMAX)) return INVALID_HANDLE_VALUE;
    HANDLE h = FindFirstFileW(wp, &w);
    if (h != INVALID_HANDLE_VALUE) soa_u8_finddata(&w, a);
    return h;
}
static inline BOOL soa_u8_FindNextFile(HANDLE h, WIN32_FIND_DATAA* a)
{
    WIN32_FIND_DATAW w;
    if (!FindNextFileW(h, &w)) return FALSE;
    soa_u8_finddata(&w, a);
    return TRUE;
}
static inline DWORD soa_u8_ExpandEnvironmentStrings(const char* src, char* out, DWORD size)
{
    wchar_t ws[SOA_U8_WMAX], wo[SOA_U8_WMAX];
    if (!soa_u8_w(src, ws, SOA_U8_WMAX)) { if (size) out[0] = 0; return 0; }
    DWORD n = ExpandEnvironmentStringsW(ws, wo, SOA_U8_WMAX);
    if (!n || n > SOA_U8_WMAX) { if (size) out[0] = 0; return 0; }
    DWORD k = soa_u8_a(wo, out, size);
    return k ? k + 1 : 0;   /* as the A call: the length with the terminator */
}
static inline DWORD soa_u8_GetEnvironmentVariable(const char* name, char* out, DWORD size)
{
    wchar_t wn[256], wv[SOA_U8_WMAX];
    if (!soa_u8_w(name, wn, 256)) return 0;
    DWORD n = GetEnvironmentVariableW(wn, wv, SOA_U8_WMAX);
    if (!n || n >= SOA_U8_WMAX) return 0;
    char tmp[SOA_U8_WMAX * 3];
    DWORD k = soa_u8_a(wv, tmp, sizeof tmp);
    if (!k) return 0;
    if (k + 1 > size) return k + 1;   /* as the A call: too small, the size needed */
    memcpy(out, tmp, (size_t)k + 1);
    return k;
}

#define fopen soa_u8_fopen
#define CreateFileA soa_u8_CreateFile
#define GetFileAttributesA soa_u8_GetFileAttributes
#define DeleteFileA soa_u8_DeleteFile
#define MoveFileExA soa_u8_MoveFileEx
#define FindFirstFileA soa_u8_FindFirstFile
#define FindNextFileA soa_u8_FindNextFile
#define ExpandEnvironmentStringsA soa_u8_ExpandEnvironmentStrings
#define GetEnvironmentVariableA soa_u8_GetEnvironmentVariable
#endif
