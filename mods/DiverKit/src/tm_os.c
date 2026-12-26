/* os.* and the game-process memory access the original did through LuaJIT's FFI (ReadProcessMemory, VirtualQuery and
 * WriteProcessMemory on the game's own process). Tests replace the memory functions with a simulated process. */
#include "tm_internal.h"
#include "tm_host.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/time.h>
#endif

tm_host_hooks tm_host;

void tm_log(const char* format, ...)
{
    char b[2048];
    va_list ap;
    va_start(ap, format);
    vsnprintf(b, sizeof b, format, ap);
    va_end(ap);
    if (tm_host.log) tm_host.log(b);
    else fprintf(stderr, "%s\n", b);
}

double tm_clock(void)
{
    if (tm_host.clock) return tm_host.clock();
#ifdef _WIN32
    static LARGE_INTEGER f;
    LARGE_INTEGER c;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + t.tv_nsec / 1e9;
#endif
}

double tm_now_ms(void)
{
    if (tm_host.now_ms) return tm_host.now_ms();
#ifdef _WIN32
    return (double)GetTickCount64();
#else
    return tm_clock() * 1000.0;
#endif
}

double tm_time(void) { return (double)time(NULL); }

tv tm_date_utc(const char* format)
{
    time_t t = time(NULL);
    struct tm g;
#ifdef _WIN32
    gmtime_s(&g, &t);
#else
    gmtime_r(&t, &g);
#endif
    char b[128];
    if (format[0] == '!') format++;
    size_t n = strftime(b, sizeof b, format, &g);
    return SL(b, n);
}

/* ---- memory ------------------------------------------------------------------------------------------------------- */
#define USER_END 140737488355328.0 /* 2^47 */

int tm_mem_readc(uint64_t at, void* out, size_t n)
{
    if (at < 65536 || (double)at + (double)n >= USER_END || n == 0) return 0;
    if (tm_host.read) return tm_host.read(at, out, n);
#ifdef _WIN32
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (const void*)(uintptr_t)at, out, n, &got) && got == n;
#else
    return 0;
#endif
}

tv tm_mem_read(double at, double n)
{
    if (!(at >= 65536 && at == (double)(uint64_t)at && n >= 1 && n <= 262144 && n == (double)(uint64_t)n && at + n < USER_END))
        return NIL;
    char* p;
    tv s = tmi_str_new((size_t)n, &p);
    if (!tm_mem_readc((uint64_t)at, p, (size_t)n)) return NIL;
    tmi_str_seal(s);
    return s;
}

int tm_mem_writable_data(uint64_t at, size_t n)
{
    if (at < 65536 || (double)at + (double)n >= USER_END) return 0;
    if (tm_host.writable) return tm_host.writable(at, n);
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION m;
    if (VirtualQuery((const void*)(uintptr_t)at, &m, sizeof m) != sizeof m) return 0;
    uint64_t base = (uint64_t)(uintptr_t)m.BaseAddress, size = m.RegionSize;
    return at >= base && at + n <= base + size && m.State == MEM_COMMIT && (m.Protect == PAGE_READWRITE || m.Protect == PAGE_WRITECOPY);
#else
    return 0;
#endif
}

int tm_mem_executable_image(uint64_t at)
{
    if (tm_host.executable) return tm_host.executable(at);
#ifdef _WIN32
    MEMORY_BASIC_INFORMATION m;
    if (VirtualQuery((const void*)(uintptr_t)at, &m, sizeof m) != sizeof m) return 0;
    return m.State == MEM_COMMIT && m.Type == MEM_IMAGE &&
           (m.Protect == PAGE_EXECUTE || m.Protect == PAGE_EXECUTE_READ || m.Protect == PAGE_EXECUTE_READWRITE || m.Protect == PAGE_EXECUTE_WRITECOPY);
#else
    (void)at;
    return 0;
#endif
}

int tm_mem_write(uint64_t at, const void* data, size_t n)
{
    if (!tm_mem_writable_data(at, n)) return 0;
    if (tm_host.write) return tm_host.write(at, data, n);
#ifdef _WIN32
    SIZE_T done = 0;
    return WriteProcessMemory(GetCurrentProcess(), (void*)(uintptr_t)at, data, n, &done) && done == n;
#else
    return 0;
#endif
}

uint64_t tm_module_base(const char* name, size_t* size)
{
    if (tm_host.module_base) return tm_host.module_base(name, size);
#ifdef _WIN32
    HMODULE m = GetModuleHandleA(name);
    if (!m) return 0;
    if (size)
    {
        IMAGE_DOS_HEADER* d = (IMAGE_DOS_HEADER*)m;
        IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)((uint8_t*)m + d->e_lfanew);
        *size = nt->OptionalHeader.SizeOfImage;
    }
    return (uint64_t)(uintptr_t)m;
#else
    (void)name, (void)size;
    return 0;
#endif
}
