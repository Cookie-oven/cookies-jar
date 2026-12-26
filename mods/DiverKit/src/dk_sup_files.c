/* Files (original lines 2497-2613): the preset database files and the log rotation, and Clipboard (2614-2647): the
 * paste-name button. The original called kernel32/user32 through LuaJIT's ffi; this calls them directly. Linux test
 * builds use POSIX files (with the Win32 error codes the original tested: 2 missing file, 3 missing folder, 183
 * already exists) and dk_test_clipboard. */
#include "dk_sup.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

int (*dk_test_clipboard)(const uint16_t** words, size_t* bytes);

/* ---- paths ------------------------------------------------------------------------------------------------------- */
/* Loader versions using os.getenv/CreateDirectoryA can supply Windows ACP bytes. Preserve UTF-8 paths; only invalid
 * UTF-8 falls back to the current Windows ANSI code page (never a hard-coded language-specific code page). */
typedef struct Conv { unsigned codepage; } Conv;

#ifdef _WIN32
typedef wchar_t pchar;
static pchar* Wide(const Conv* c, tv text)
{
    int count = MultiByteToWideChar(c->codepage, 8, tm_cstr(text), (int)tm_slen(text), NULL, 0);
    if (!(count > 0)) tm_throw(CAT(S("Path conversion failed: "), N((double)GetLastError())));
    pchar* value = (pchar*)tm_raw_new(sizeof(pchar) * ((size_t)count + 1));
    if (MultiByteToWideChar(c->codepage, 8, tm_cstr(text), (int)tm_slen(text), value, count) != count) tm_error("Path conversion failed");
    return value;
}
static unsigned LastError(void) { return (unsigned)GetLastError(); }
#else
typedef char pchar;
static int ValidUtf8(const unsigned char* s, size_t n)
{
    for (size_t i = 0; i < n;)
    {
        unsigned c = s[i];
        size_t len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (!len || i + len > n) return 0;
        unsigned cp = len == 1 ? c : len == 2 ? c & 31 : len == 3 ? c & 15 : c & 7;
        for (size_t k = 1; k < len; k++)
        {
            if ((s[i + k] & 0xc0) != 0x80) return 0;
            cp = (cp << 6) | (s[i + k] & 63);
        }
        if ((len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) || (len == 4 && (cp < 0x10000 || cp > 0x10ffff)) || (cp >= 0xd800 && cp <= 0xdfff)) return 0;
        i += len;
    }
    return 1;
}
static pchar* Wide(const Conv* c, tv text)
{
    (void)c;
    if (tm_slen(text) == 0) tm_throw(CAT(S("Path conversion failed: "), N(87)));
    pchar* v = (pchar*)tm_raw_new(tm_slen(text) + 1);
    memcpy(v, tm_cstr(text), tm_slen(text));
    return v;
}
static unsigned lastErr;
static unsigned LastError(void) { return lastErr; }
static unsigned Errno(void) { return errno == ENOENT ? 2 : errno == ENOTDIR ? 3 : errno == EEXIST ? 183 : 5; }
#endif

static tv Converter(tv directory, Conv* c, tv* label)
{
    if (!(tm_isstr(directory) && tm_slen(directory) > 5 && !memchr(tm_cstr(directory), 0, tm_slen(directory)))) tm_error("Invalid directory path");
    c->codepage = 65001;
    *label = S("utf8");
#ifdef _WIN32
    int n = MultiByteToWideChar(65001, 8, tm_cstr(directory), (int)tm_slen(directory), NULL, 0);
    if (n == 0)
    {
        unsigned err = (unsigned)GetLastError();
        if (err != 1113) tm_throw(CAT(S("Path conversion failed: "), N(err)));
        c->codepage = 0;
        *label = S("windows_acp");
        n = MultiByteToWideChar(0, 8, tm_cstr(directory), (int)tm_slen(directory), NULL, 0);
        if (!(n > 0)) tm_throw(CAT(S("Windows path conversion failed: "), N((double)GetLastError())));
    }
#else
    if (!ValidUtf8((const unsigned char*)tm_cstr(directory), tm_slen(directory))) c->codepage = 0, *label = S("windows_acp");
#endif
    return directory;
}

/* GetFileAttributesW(path) ~= INVALID_FILE_ATTRIBUTES */
static int Exists(const pchar* p)
{
#ifdef _WIN32
    return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat st;
    if (stat(p, &st) == 0) return 1;
    lastErr = Errno();
    return 0;
#endif
}
static int CopyF(const pchar* from, const pchar* to)
{
#ifdef _WIN32
    return CopyFileW(from, to, 0) != 0;
#else
    FILE* a = fopen(from, "rb");
    if (!a) { lastErr = Errno(); return 0; }
    FILE* b = fopen(to, "wb");
    if (!b) { lastErr = Errno(); fclose(a); return 0; }
    char buf[65536];
    size_t n;
    int ok = 1;
    while ((n = fread(buf, 1, sizeof buf, a)) > 0)
        if (fwrite(buf, 1, n, b) != n) ok = 0;
    fclose(a);
    if (fclose(b) != 0) ok = 0;
    return ok;
#endif
}

TM_EXPORT(DK_Files_rotate_log)
{
    tv directory = ARG(2);
    if (!(tm_isstr(directory) && tm_slen(directory) > 5)) tm_error("Log directory unavailable");
    Conv c;
    tv encoding;
    Converter(directory, &c, &encoding);
    static const char* names[] = {"DiverKit.log", "DiverKit.previous.log", "DiverKit.previous-2.log", "DiverKit.previous-3.log"};
    for (int i = 3 - 1; i >= 0; i--)
    {
        pchar* source = Wide(&c, CAT(directory, S("/"), S(names[i])));
        if (Exists(source))
        {
            if (!CopyF(source, Wide(&c, CAT(directory, S("/"), S(names[i + 1]))))) tm_throw(CAT(S("Cannot preserve "), S(names[i])));
        }
        else if (!(LastError() == 2 || LastError() == 3)) tm_error("Cannot inspect previous log");
    }
    RET1(encoding);
}

/* ---- the preset files --------------------------------------------------------------------------------------------- */
static tv FilePath(tv env, tv name)
{
    if (!(tm_eqs(name, "presets.json") || tm_eqs(name, "presets.json.bak") || tm_eqs(name, "presets.json.tmp"))) tm_error("Invalid local filename");
    Conv c = {(unsigned)tm_num(tm_gets(env, "codepage"))};
    return tm_rawv(Wide(&c, CAT(tm_gets(env, "directory"), S("/"), name)));
}
static const pchar* P(tv path) { return (const pchar*)tm_rawp(path); }

static int FsRead(tv env, int argc, const tv* argv, tv* rets)
{
    tv name = ARG(0);
    const pchar* p = P(FilePath(env, name));
    static char b[262145];
    size_t count;
#ifdef _WIN32
    HANDLE h = CreateFileW(p, 0x80000000, 1, NULL, 3, 128, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        unsigned err = (unsigned)GetLastError();
        RET2(NIL, err == 2 ? S("missing") : CAT(S("read_error_"), N(err)));
    }
    DWORD got = 0;
    BOOL ok = ReadFile(h, b, 262145, &got, NULL);
    CloseHandle(h);
    count = got;
    if (!ok || count > 262144) RET2(NIL, S("read_or_size_error"));
#else
    FILE* f = fopen(p, "rb");
    if (!f)
    {
        unsigned err = Errno();
        RET2(NIL, err == 2 ? S("missing") : CAT(S("read_error_"), N(err)));
    }
    count = fread(b, 1, sizeof b, f);
    int bad = ferror(f);
    fclose(f);
    if (bad || count > 262144) RET2(NIL, S("read_or_size_error"));
#endif
    RET1(SL(b, count));
}

static int FsWriteAtomic(tv env, int argc, const tv* argv, tv* rets)
{
    tv name = ARG(0), text = ARG(1);
    if (!(tm_eqs(name, "presets.json") && tm_slen(text) <= 262144)) tm_error("Preset size limit");
    const pchar* tmp = P(FilePath(env, S("presets.json.tmp")));
    int ok;
#ifdef _WIN32
    HANDLE h = CreateFileW(tmp, 0x40000000, 1, NULL, 2, 128, NULL);
    if (h == INVALID_HANDLE_VALUE) RET2(B(0), CAT(S("open_"), N((double)GetLastError())));
    DWORD count = 0;
    ok = WriteFile(h, tm_cstr(text), (DWORD)tm_slen(text), &count, NULL) != 0 && count == tm_slen(text);
    if (ok) ok = FlushFileBuffers(h) != 0;
    CloseHandle(h);
#else
    FILE* f = fopen(tmp, "wb");
    if (!f) RET2(B(0), CAT(S("open_"), N(Errno())));
    ok = fwrite(tm_cstr(text), 1, tm_slen(text), f) == tm_slen(text);
    if (ok) ok = fflush(f) == 0;
    if (fclose(f) != 0) ok = 0;
#endif
    if (!ok) RET2(B(0), S("write_failed"));
    const pchar* target = P(FilePath(env, name));
    if (Exists(target))
    {
        if (!CopyF(target, P(FilePath(env, S("presets.json.bak"))))) RET2(B(0), S("backup_failed"));
    }
    else if (LastError() != 2) RET2(B(0), S("existing_file_check_failed"));
#ifdef _WIN32
    if (MoveFileExW(tmp, target, 9) == 0) RET2(B(0), S("replace_failed"));
#else
    if (rename(tmp, target) != 0) RET2(B(0), S("replace_failed"));
#endif
    RET1(B(1));
}

TM_EXPORT(DK_Files_new)
{
    tv directory = ARG(2);
    if (!(tm_isstr(directory) && tm_slen(directory) > 5)) tm_error("Preset directory unavailable");
    Conv c;
    tv encoding;
    Converter(directory, &c, &encoding);
    pchar* d = Wide(&c, directory);
#ifdef _WIN32
    if (CreateDirectoryW(d, NULL) == 0 && GetLastError() != 183) tm_error("Cannot create preset directory");
#else
    if (mkdir(d, 0777) != 0 && Errno() != 183) tm_error("Cannot create preset directory");
#endif
    tv env = T("directory", directory, "codepage", N(c.codepage));
    tv fs = T("directory", directory, "path_encoding", encoding);
    tm_sets(fs, "read", tm_fn_arity(tm_fn(FsRead, env), 1, 0));
    tm_sets(fs, "write_atomic", tm_fn_arity(tm_fn(FsWriteAtomic, env), 2, 0));
    RET1(fs);
}

/* Continue using either generation's files in place; never merge, migrate, overwrite or silently bypass an
 * unreadable existing database. */
static int Present(tv fs)
{
    static const char* names[] = {"presets.json", "presets.json.bak"};
    for (int i = 0; i < 2; i++)
    {
        tv r[TM_MAXRET];
        tm_call(tm_gets(fs, "read"), 1, A(S(names[i])), r);
        if (!tm_isnil(r[0]) || !tm_eqs(r[1], "missing")) return 1;
    }
    return 0;
}

TM_EXPORT(DK_Files_select)
{
    tv logs = ARG(2);
    tv standard = tm_concat2(logs, S("/../Loadouts"));
    tv legacy = tm_concat2(logs, S("/../DiverKitUnlockMultiSelect"));
    tv primary = X1(DK_Files_new, ARG(0), ARG(1), standard);
    if (Present(primary)) RET3(primary, standard, S("standard"));
    tv old = X1(DK_Files_new, ARG(0), ARG(1), legacy);
    if (Present(old)) RET3(old, legacy, S("legacy_private"));
    RET3(primary, standard, S("new"));
}

/* ---- Clipboard ---------------------------------------------------------------------------------------------------- */
/* WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, ...): the UTF-8 length (0 for an unpaired surrogate) */
static size_t Utf8Of(const uint16_t* w, size_t n, char* out)
{
#ifdef _WIN32
    int r = WideCharToMultiByte(65001, 128, (const wchar_t*)w, (int)n, out, out ? 96 : 0, NULL, NULL);
    return r > 0 ? (size_t)r : 0;
#else
    size_t len = 0;
    for (size_t i = 0; i < n; i++)
    {
        uint32_t c = w[i];
        if (c >= 0xd800 && c <= 0xdbff)
        {
            if (i + 1 >= n || w[i + 1] < 0xdc00 || w[i + 1] > 0xdfff) return 0;
            c = 0x10000 + ((c - 0xd800) << 10) + (w[++i] - 0xdc00);
        }
        else if (c >= 0xdc00 && c <= 0xdfff) return 0;
        char b[4];
        size_t k = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
        if (k == 1) b[0] = (char)c;
        else if (k == 2) b[0] = (char)(0xc0 | (c >> 6)), b[1] = (char)(0x80 | (c & 63));
        else if (k == 3) b[0] = (char)(0xe0 | (c >> 12)), b[1] = (char)(0x80 | ((c >> 6) & 63)), b[2] = (char)(0x80 | (c & 63));
        else b[0] = (char)(0xf0 | (c >> 18)), b[1] = (char)(0x80 | ((c >> 12) & 63)), b[2] = (char)(0x80 | ((c >> 6) & 63)), b[3] = (char)(0x80 | (c & 63));
        if (out) memcpy(out + len, b, k);
        len += k;
    }
    return len;
#endif
}

typedef struct ClipState { const uint16_t* words; size_t size; tv result; } ClipState;

/* the original's pcall'd body, after GetClipboardData/GlobalSize/GlobalLock */
static void ClipBody(void* u)
{
    ClipState* st = (ClipState*)u;
    size_t size = st->size;
    if (!(size >= 2 && size <= 4096)) tm_error("Copy only a short name");
    const uint16_t* words = st->words;
    if (!words) tm_error("Cannot read clipboard name");
    size_t count = 0;
    while (count < size / 2 && words[count] != 0) count++;
    if (!(count < size / 2 && count > 0)) tm_error("Empty or invalid name");
    size_t n = Utf8Of(words, count, NULL);
    if (!(n > 0 && n <= 96)) tm_error("Name exceeds 96 UTF-8 bytes");
    char buf[96];
    if (Utf8Of(words, count, buf) != n) tm_error("Cannot read clipboard name");
    tv caps[16];
    tm_matchc(SL(buf, n), "^%s*(.-)%s*$", caps);
    st->result = caps[0];
}

/* Invoked only by the explicitly labeled paste-name button. */
TM_EXPORT(DK_Clipboard_read_name)
{
    ClipState st = {NULL, 0, NIL};
    tv err = NIL;
    int ok;
#ifdef _WIN32
    if (!dk_test_clipboard)
    {
        if (OpenClipboard(NULL) == 0) RET2(NIL, S("Clipboard is busy"));
        HANDLE handle = GetClipboardData(13);
        void* locked = NULL;
        if (handle == NULL) { ok = 0; err = S("Copy a name to the clipboard first"); }
        else
        {
            st.size = GlobalSize(handle);
            if (st.size >= 2 && st.size <= 4096)
            {
                locked = GlobalLock(handle);
                if (locked == NULL) { CloseClipboard(); RET2(NIL, S("Cannot read clipboard name")); }
            }
            st.words = (const uint16_t*)locked;
            ok = tm_pcallc(ClipBody, &st, &err);
        }
        if (locked != NULL) GlobalUnlock(handle);
        CloseClipboard();
        if (ok) RET2(st.result, NIL);
        RET2(NIL, tm_tostring(err));
    }
#endif
    if (!dk_test_clipboard) RET2(NIL, S("Clipboard is busy"));
    const uint16_t* words = NULL;
    size_t bytes = 0;
    int r = dk_test_clipboard(&words, &bytes);
    if (r < 0) RET2(NIL, S("Clipboard is busy"));
    if (r == 0) RET2(NIL, S("Copy a name to the clipboard first"));
    st.words = words, st.size = bytes;
    ok = tm_pcallc(ClipBody, &st, &err);
    if (ok) RET2(st.result, NIL);
    RET2(NIL, tm_tostring(err));
}
