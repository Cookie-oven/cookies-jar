/* The original's top-level helpers (lines 2-99: safe_tostring, write_line, log_value, open_log, read_api,
 * pointer_text), its embedded data, and the game-process primitives the modules share (dk.h). */
#include "dk.h"
#include "tm_host.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

/* ---- data --------------------------------------------------------------------------------------------------------- */
extern const tm_blob dk_blobs[];
static tv dataCache[16], jsonCache[16];
tv dk_text(const char* name) { return tm_blob_text(dk_blobs, name); }
tv dk_data(const char* name) { return tm_data_in(dk_blobs, dataCache, 16, name); }
tv dk_json_data(const char* name)
{
    const tm_blob* b = tm_blob_find(dk_blobs, name);
    int i = (int)(b - dk_blobs);
    if (tm_isnil(jsonCache[i])) jsonCache[i] = dk_json_decode(SL(b->text, b->len));
    return jsonCache[i];
}

/* ---- safe_tostring / logs ------------------------------------------------------------------------------------------ */
static int ToStr(tv env, int argc, const tv* argv, tv* rets) { (void)env; RET1(tm_tostring(ARG(0))); }
tv dk_safe_tostring(tv value)
{
    tv r[TM_MAXRET];
    int n;
    if (tm_pcall(tm_fn(ToStr, NIL), 1, &value, r, &n)) return r[0];
    return S("<tostring failed>");
}

typedef struct LogFile { FILE* f; } LogFile;

tv dk_open_log(const char* directory)
{
    if (!directory || !*directory) return NIL;
    char path[4096];
    snprintf(path, sizeof path, "%s/%s", directory, DK_LOG_NAME);
#ifdef _WIN32
    wchar_t w[4096];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 4096)) return NIL;
    FILE* f = _wfopen(w, L"wb");
#else
    FILE* f = fopen(path, "wb");
#endif
    if (!f) return NIL;
    LogFile* lf = (LogFile*)tm_raw_new(sizeof(LogFile));
    lf->f = f;
    return tm_rawv(lf);
}

void dk_write_line(tv file, tv line)
{
    if (file.t != TV_RAW) return;
    LogFile* lf = (LogFile*)tm_rawp(file);
    if (!lf->f || !tm_isstr(line)) return;
    fwrite(tm_cstr(line), 1, tm_slen(line), lf->f);
    fputc('\n', lf->f);
    fflush(lf->f);
}

void dk_log_value(tv file, const char* key, tv value)
{
    if (file.t != TV_RAW) return;
    dk_write_line(file, CAT(S(key), S("="), dk_safe_tostring(value)));
}

void dk_close_log(tv file)
{
    if (file.t != TV_RAW) return;
    LogFile* lf = (LogFile*)tm_rawp(file);
    if (lf->f) fclose(lf->f);
    lf->f = NULL;
}

tv dk_pointer_text(tv pointer)
{
    if (!tm_truthy(pointer)) return S("<nil>");
    return TM_FORMAT("0x%X", pointer);
}

/* ---- read_api -------------------------------------------------------------------------------------------------------- */
int dk_read4(tv address, double size, tv* bytes, tv* status, double* count, double* error_code)
{
    *bytes = NIL, *count = 0, *error_code = 0;
    if (!tm_truthy(address) || size < 1 || size > 262144) { *status = S("invalid_request"); return 0; }
    double at = tm_num(address);
    size_t n = (size_t)size;
    char* buf = (char*)tm_raw_new(n);
    if (!(at >= 0) || !tm_mem_readc((uint64_t)at, buf, n))
    {
        /* ReadProcessMemory failed: ERROR_PARTIAL_COPY (or ERROR_NOACCESS) with what it copied; reads here are all
         * or nothing, so nothing was copied */
        *status = S("read_failed");
        *error_code = 299;
        return 0;
    }
    *bytes = SL(buf, n);
    *status = S("ok");
    *count = (double)n;
    return 1;
}

tv dk_read(tv address, double size)
{
    tv b, s;
    double c, e;
    dk_read4(address, size, &b, &s, &c, &e);
    return b;
}

tv dk_pointer(tv bytes, double offset)
{
    if (!tm_truthy(bytes) || offset < 0 || offset + 8 > (double)tm_slen(bytes)) return NIL;
    uint64_t v = tm_su64(bytes, (size_t)offset);
    if (v < 0x10000 || v >= 0x800000000000ull) return NIL;
    return N((double)v);
}

tv dk_u32(tv bytes, double offset)
{
    if (!tm_truthy(bytes) || offset < 0 || offset + 4 > (double)tm_slen(bytes)) return NIL;
    return N((double)tm_su32(bytes, (size_t)offset));
}

static int ApiRead(tv env, int argc, const tv* argv, tv* rets)
{
    (void)env;
    tv size = ARG(1);
    tv b, s;
    double c, e;
    /* `size < 1` on a non-number raises in Lua */
    dk_read4(ARG(0), tm_isnil(ARG(0)) ? 0 : tm_num(size), &b, &s, &c, &e);
    RET4(b, s, N(c), N(e));
}
static int ApiPointer(tv env, int argc, const tv* argv, tv* rets) { (void)env; RET1(dk_pointer(ARG(0), tm_numor(ARG(1), 0))); }
static int ApiU32(tv env, int argc, const tv* argv, tv* rets) { (void)env; RET1(dk_u32(ARG(0), tm_num(ARG(1)))); }
tv DK_read_api(void)
{
    return T("read", tm_fn(ApiRead, NIL), "pointer", tm_fn(ApiPointer, NIL), "u32", tm_fn(ApiU32, NIL));
}

/* ---- the process ---------------------------------------------------------------------------------------------------- */
double dk_game_base(void) { return (double)tm_module_base("game.dll", NULL); }
double dk_tick(void) { return tm_now_ms(); }

uint64_t (*dk_native_hook)(double fn, int n, const uint64_t* args);

uint64_t dk_native(double fn, int n, const uint64_t* a)
{
    if (dk_native_hook) return dk_native_hook(fn, n, a);
#ifdef _WIN32
    uintptr_t f = (uintptr_t)fn;
    if (!f) tm_error("native function unavailable");
    typedef uint64_t (*F0)(void);
    typedef uint64_t (*F1)(uint64_t);
    typedef uint64_t (*F2)(uint64_t, uint64_t);
    typedef uint64_t (*F3)(uint64_t, uint64_t, uint64_t);
    typedef uint64_t (*F4)(uint64_t, uint64_t, uint64_t, uint64_t);
    typedef uint64_t (*F5)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    typedef uint64_t (*F6)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    typedef uint64_t (*F7)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    typedef uint64_t (*F8)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
    switch (n)
    {
    case 0: return ((F0)f)();
    case 1: return ((F1)f)(a[0]);
    case 2: return ((F2)f)(a[0], a[1]);
    case 3: return ((F3)f)(a[0], a[1], a[2]);
    case 4: return ((F4)f)(a[0], a[1], a[2], a[3]);
    case 5: return ((F5)f)(a[0], a[1], a[2], a[3], a[4]);
    case 6: return ((F6)f)(a[0], a[1], a[2], a[3], a[4], a[5]);
    case 7: return ((F7)f)(a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    case 8: return ((F8)f)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    default: tm_error("native call with %d arguments", n);
    }
#else
    (void)fn, (void)n, (void)a;
    tm_error("native call without a test hook");
#endif
}

int dk_write(double address, const void* bytes, size_t n)
{
    if (!(address >= 0x10000)) return 0;
    return tm_mem_write((uint64_t)address, bytes, n);
}

/* ---- HellForge content (dk.h) --------------------------------------------------------------------------------------- */
double dk_hf_stratagem_limit;
double dk_hf_stratagem_first;

tv dk_stratagem_key(tv context, double stratagem, tv name)
{
    tv caps[16];
    tv own = tm_istab(context) ? tm_path(context, "compat", "game_stratagem_count", NULL) : NIL;
    double game_count = tm_isnum(own) ? own.n : dk_hf_stratagem_first; /* 8.14.34: the first mod type when the count was already raised */
    if (!(game_count > 0) || stratagem < game_count) return name; /* the game's own: unchanged (the original's checks apply) */
    if (!tm_isstr(name) || tm_slen(name) == 0) return NIL;
    if (tm_slen(name) <= 96 && tm_matchc(name, "^[A-Za-z_][A-Za-z0-9_]*$", caps)) return name;
    char b[100];
    size_t n = 0;
    const char* s = tm_cstr(name);
    size_t len = tm_slen(name);
    if (s[0] >= '0' && s[0] <= '9') b[n++] = '_';
    for (size_t i = 0; i < len && n < 96; i++)
    {
        char c = s[i];
        b[n++] = ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') ? c : '_';
    }
    return SL(b, n);
}

