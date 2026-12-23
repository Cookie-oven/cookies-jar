/* Crash note: when the game faults (access violation or illegal instruction), before HellForge writes its dump (which
 * can take long enough that its own note is never written), the fault is written to <session logs>/soa-crash.txt:
 * where (module+offset), what it read or wrote, the registers (with the module each points into) and the return
 * addresses on the stack. Only Win32 calls on a fixed buffer; the fault is then passed on unchanged. */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */

static char g_path[MAX_PATH];
static volatile LONG g_done;

static int Where(uintptr_t at, char* out, size_t n)
{
    HMODULE m = NULL;
    char name[MAX_PATH];
    MEMORY_BASIC_INFORMATION mbi;
    if (!at || VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) != sizeof mbi || mbi.State != MEM_COMMIT || mbi.Type != MEM_IMAGE) return 0;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &m) || !m) return 0;
    DWORD len = GetModuleFileNameA(m, name, sizeof name);
    const char* base = name;
    for (DWORD i = 0; i < len; i++) if (name[i] == '\\' || name[i] == '/') base = name + i + 1;
    snprintf(out, n, "%s+0x%llx", base, (unsigned long long)(at - (uintptr_t)m));
    return 1;
}

static LONG CALLBACK Fault(EXCEPTION_POINTERS* info)
{
    DWORD code = info->ExceptionRecord->ExceptionCode;
    if ((code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION) || !g_path[0] || InterlockedIncrement(&g_done) > 1)
        return EXCEPTION_CONTINUE_SEARCH;
    static char text[8192];
    char w[200];
    CONTEXT* c = info->ContextRecord;
    uintptr_t at = (uintptr_t)info->ExceptionRecord->ExceptionAddress;
    SYSTEMTIME t;
    GetLocalTime(&t);
    int n = snprintf(text, sizeof text, "%02u:%02u:%02u.%03u fault %08lx on thread %lu at %s (%p), %s %p\r\n", t.wHour, t.wMinute, t.wSecond,
        t.wMilliseconds, code, GetCurrentThreadId(), Where(at, w, sizeof w) ? w : "no module", (void*)at,
        info->ExceptionRecord->ExceptionInformation[0] == 1 ? "writing" : info->ExceptionRecord->ExceptionInformation[0] == 8 ? "executing" : "reading",
        (void*)(info->ExceptionRecord->NumberParameters > 1 ? info->ExceptionRecord->ExceptionInformation[1] : 0));
    const struct { const char* r; DWORD64 v; } regs[] = {{"rax", c->Rax}, {"rbx", c->Rbx}, {"rcx", c->Rcx}, {"rdx", c->Rdx}, {"rsi", c->Rsi},
        {"rdi", c->Rdi}, {"rbp", c->Rbp}, {"rsp", c->Rsp}, {"r8", c->R8}, {"r9", c->R9}, {"r10", c->R10}, {"r11", c->R11}, {"r12", c->R12},
        {"r13", c->R13}, {"r14", c->R14}, {"r15", c->R15}};
    for (size_t k = 0; k < sizeof regs / sizeof regs[0] && n < (int)sizeof text - 300; k++)
        n += snprintf(text + n, sizeof text - n, "  %s %016llx%s%s\r\n", regs[k].r, (unsigned long long)regs[k].v,
            Where((uintptr_t)regs[k].v, w, sizeof w) ? " " : "", Where((uintptr_t)regs[k].v, w, sizeof w) ? w : "");
    n += snprintf(text + n, sizeof text - n, "  stack:");
    uintptr_t stack[512];
    SIZE_T got = 0;
    int listed = 0;
    if (ReadProcessMemory(GetCurrentProcess(), (LPCVOID)c->Rsp, stack, sizeof stack, &got))
        for (size_t k = 0; k < got / 8 && listed < 40 && n < (int)sizeof text - 220; k++)
            if (Where(stack[k], w, sizeof w)) { n += snprintf(text + n, sizeof text - n, " %s", w); listed++; }
    n += snprintf(text + n, sizeof text - n, "\r\n");
    HANDLE f = CreateFileA(g_path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f != INVALID_HANDLE_VALUE)
    {
        DWORD put = 0;
        WriteFile(f, text, (DWORD)n, &put, NULL);
        FlushFileBuffers(f);
        CloseHandle(f);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void soa_crash_init(const HfApi* hf, HfMod* mod)
{
    const char* logs = hf->size > offsetof(HfApi, logs_folder) && hf->logs_folder ? hf->logs_folder(mod) : NULL;
    if (!logs || !logs[0]) { hf->log(mod, "SoA crash note: no logs folder"); return; }
    snprintf(g_path, sizeof g_path, "%s\\soa-crash.txt", logs);
    AddVectoredExceptionHandler(1, Fault);   /* first: written before the dump is taken */
    hf->log(mod, "SoA crash note: a fault is written to %s", g_path);
}
