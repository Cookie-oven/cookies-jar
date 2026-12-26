#ifndef _WIN32
#define _GNU_SOURCE
#endif
/* The runtime's memory: an allocator of collected objects, a conservative mark-and-sweep collector, errors
 * (pcall/error) and coroutines. See tm.h for the rules the modules follow.
 *
 * Objects live in 64 KiB chunks of fixed-size slots (size classes up to 16 KiB) or, when larger, in their own region.
 * A 16-byte header precedes each payload. The collector marks from: this module's writable data, the current stack
 * (with the callee-saved registers spilled onto it), suspended coroutines' stacks, then the objects those reach. Any
 * aligned word that points into a live object's slot keeps that object. Tables, strings, functions and coroutines are
 * traced precisely; raw blocks and stacks conservatively. */
#include "tm_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#define _GNU_SOURCE
#include <pthread.h>
#include <sys/mman.h>
#include <ucontext.h>
#endif

/* ---- chunks ------------------------------------------------------------------------------------------------------- */
#define CHUNK_SHIFT 16
#define CHUNK_SIZE ((size_t)1 << CHUNK_SHIFT)
#define HDR 16

static const uint32_t kClasses[] = {32, 48, 64, 80, 96, 128, 160, 192, 256, 320, 384, 512, 640, 768, 1024, 1280, 1536,
                                    2048, 3072, 4096, 5440, 8192, 10912, 16384};
#define NCLASSES ((int)(sizeof kClasses / sizeof kClasses[0]))

typedef struct tmi_chunk Chunk;
struct tmi_chunk
{
    uint8_t* base;      /* CHUNK_SIZE aligned (small) or the region's start (large) */
    size_t size;        /* region bytes (large) or CHUNK_SIZE */
    uint32_t slot;      /* slot size (small); 0 for a large object */
    uint32_t slots;
    uint32_t used;
    struct tmi_chunk* nextFree; /* chunks of this class with free slots */
    uint8_t* freeList;  /* free slots (linked through their payload) */
    int inFreeList;
};

/* The state lives in tmi_S (shared by every mod DLL of the process, see tm_rt.c):
 *   ctab        open-addressed: chunk index -> Chunk (one entry per 64 KiB page of a region)
 *   allChunks   every Chunk (unique), for the sweep */
#define ctab (tmi_S->ctab)
#define ctabCap (tmi_S->ctabCap)
#define ctabCount (tmi_S->ctabCount)
#define heapLo (tmi_S->heapLo)
#define heapHi (tmi_S->heapHi)
#define freeChunks (tmi_S->freeChunks)
#define allChunks (tmi_S->allChunks)
#define nAll (tmi_S->nAll)
#define capAll (tmi_S->capAll)
#define bytesSince (tmi_S->bytesSince)
#define bytesLive (tmi_S->bytesLive)
#define bytesTotal (tmi_S->bytesTotal)
#define markStack (tmi_S->markStack)
#define markTop (tmi_S->markTop)
#define markCap (tmi_S->markCap)
#define curCo (tmi_S->curCo)
#define convertedDepth (tmi_S->convertedDepth)
_Static_assert(sizeof kClasses / sizeof kClasses[0] == TMI_NCLASSES, "size classes");

static size_t Hash(uintptr_t idx) { idx ^= idx >> 17; idx *= 0x9E3779B97F4A7C15ull; return (size_t)(idx >> 7); }

static void CtabPut(uintptr_t idx, Chunk* c);
static void CtabGrow(void)
{
    size_t old = ctabCap;
    Chunk** o = ctab;
    ctabCap = old ? old * 2 : 4096;
    ctab = (Chunk**)tmi_sys_calloc(ctabCap, sizeof(Chunk*) * 2);
    ctabCount = 0;
    for (size_t i = 0; i < old; i++)
        if (o[i * 2]) CtabPut((uintptr_t)o[i * 2 + 1] /* idx stored as pointer-sized */, o[i * 2]);
    tmi_sys_free(o);
}
/* entries: [chunk, idx] pairs */
static void CtabPut(uintptr_t idx, Chunk* c)
{
    if ((ctabCount + 1) * 2 > ctabCap) CtabGrow();
    size_t m = ctabCap - 1, h = Hash(idx) & m;
    while (ctab[h * 2]) h = (h + 1) & m;
    ctab[h * 2] = c;
    ctab[h * 2 + 1] = (Chunk*)idx;
    ctabCount++;
}
static Chunk* CtabGet(uintptr_t idx)
{
    if (!ctabCap) return NULL;
    size_t m = ctabCap - 1, h = Hash(idx) & m;
    while (ctab[h * 2])
    {
        if ((uintptr_t)ctab[h * 2 + 1] == idx) return ctab[h * 2];
        h = (h + 1) & m;
    }
    return NULL;
}
static void CtabDel(uintptr_t idx)
{
    size_t m = ctabCap - 1, h = Hash(idx) & m;
    while (ctab[h * 2] && (uintptr_t)ctab[h * 2 + 1] != idx) h = (h + 1) & m;
    if (!ctab[h * 2]) return;
    ctab[h * 2] = NULL;
    ctabCount--;
    /* re-insert the cluster after it */
    size_t j = (h + 1) & m;
    while (ctab[j * 2])
    {
        Chunk* c = ctab[j * 2];
        uintptr_t i = (uintptr_t)ctab[j * 2 + 1];
        ctab[j * 2] = NULL;
        ctabCount--;
        CtabPut(i, c);
        j = (j + 1) & m;
    }
}

static void* RegionAlloc(size_t size)
{
#ifdef _WIN32
    return VirtualAlloc(NULL, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); /* 64 KiB aligned by Windows */
#else
    /* over-allocate and align to CHUNK_SIZE */
    size_t total = size + CHUNK_SIZE;
    uint8_t* p = (uint8_t*)mmap(NULL, total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return NULL;
    uintptr_t a = ((uintptr_t)p + CHUNK_SIZE - 1) & ~(uintptr_t)(CHUNK_SIZE - 1);
    if (a > (uintptr_t)p) munmap(p, a - (uintptr_t)p);
    uintptr_t end = a + size, pend = (uintptr_t)p + total;
    if (pend > end) munmap((void*)end, pend - end);
    return (void*)a;
#endif
}
static void RegionFree(void* p, size_t size)
{
#ifdef _WIN32
    (void)size;
    VirtualFree(p, 0, MEM_RELEASE);
#else
    munmap(p, size);
#endif
}

static void Track(Chunk* c)
{
    if (nAll == capAll) { capAll = capAll ? capAll * 2 : 256; allChunks = (Chunk**)tmi_sys_realloc(allChunks, capAll * sizeof(Chunk*)); }
    allChunks[nAll++] = c;
    for (size_t off = 0; off < c->size; off += CHUNK_SIZE) CtabPut(((uintptr_t)c->base + off) >> CHUNK_SHIFT, c);
    if ((uintptr_t)c->base < heapLo) heapLo = (uintptr_t)c->base;
    if ((uintptr_t)c->base + c->size > heapHi) heapHi = (uintptr_t)c->base + c->size;
}

static int ClassOf(size_t total)
{
    for (int i = 0; i < NCLASSES; i++)
        if (total <= kClasses[i]) return i;
    return -1;
}

__attribute__((noreturn)) static void OutOfMemory(void)
{
    tm_log("transmog: out of memory");
#ifdef _WIN32
    RaiseException(0xE0000001u, EXCEPTION_NONCONTINUABLE, 0, NULL);
#endif
    abort();
}

/* A zeroed object with `size` payload bytes. */
void* tmi_alloc(size_t size, int type)
{
    if (!tmi_S) tmi_attach();
    size_t total = size + HDR;
    int cls = ClassOf(total);
    uint8_t* slot;
    if (cls < 0)
    {
        size_t rs = (total + CHUNK_SIZE - 1) & ~(CHUNK_SIZE - 1);
        uint8_t* r = (uint8_t*)RegionAlloc(rs);
        if (!r) OutOfMemory();
        Chunk* c = (Chunk*)tmi_sys_calloc(1, sizeof(Chunk));
        c->base = r, c->size = rs, c->slot = 0, c->slots = 1, c->used = 1;
        Track(c);
        slot = r;
        bytesSince += rs, bytesTotal += rs;
    }
    else
    {
        Chunk* c = freeChunks[cls];
        if (!c)
        {
            uint8_t* r = (uint8_t*)RegionAlloc(CHUNK_SIZE);
            if (!r) OutOfMemory();
            c = (Chunk*)tmi_sys_calloc(1, sizeof(Chunk));
            c->base = r, c->size = CHUNK_SIZE, c->slot = kClasses[cls], c->slots = (uint32_t)(CHUNK_SIZE / kClasses[cls]);
            for (uint32_t i = c->slots; i-- > 0;)
            {
                uint8_t* s = r + (size_t)i * c->slot;
                *(uint8_t**)(s + HDR) = c->freeList;
                c->freeList = s;
            }
            Track(c);
            c->nextFree = NULL;
            c->inFreeList = 1;
            freeChunks[cls] = c;
        }
        slot = c->freeList;
        c->freeList = *(uint8_t**)(slot + HDR);
        c->used++;
        if (!c->freeList)
        {
            freeChunks[cls] = c->nextFree;
            c->nextFree = NULL;
            c->inFreeList = 0;
        }
        memset(slot, 0, c->slot);
        bytesSince += c->slot, bytesTotal += c->slot;
    }
    tmi_hdr* h = (tmi_hdr*)slot;
    h->size = (uint32_t)(size > 0xFFFFFFFFu ? 0xFFFFFFFFu : size);
    h->type = (uint8_t)type;
    h->used = 1;
    return slot + HDR;
}

/* The object a word points into (its payload), or NULL. */
static uint8_t* Resolve(uintptr_t p, tmi_hdr** hdr)
{
    if (p < heapLo || p >= heapHi) return NULL;
    Chunk* c = CtabGet(p >> CHUNK_SHIFT);
    if (!c) return NULL;
    uint8_t* slot;
    size_t span;
    if (c->slot == 0) slot = c->base, span = c->size;
    else
    {
        size_t i = (p - (uintptr_t)c->base) / c->slot;
        if (i >= c->slots) return NULL;
        slot = c->base + i * c->slot, span = c->slot;
    }
    tmi_hdr* h = (tmi_hdr*)slot;
    if (!h->used) return NULL;
    if (p < (uintptr_t)slot + HDR || p >= (uintptr_t)slot + span) return NULL;
    *hdr = h;
    return slot + HDR;
}

/* ---- marking ------------------------------------------------------------------------------------------------------ */

static void PushObj(uint8_t* payload, tmi_hdr* h)
{
    if (h->mark) return;
    h->mark = 1;
    if (markTop == markCap)
    {
        markCap = markCap ? markCap * 2 : 4096;
        markStack = (uint8_t**)tmi_sys_realloc(markStack, markCap * sizeof(uint8_t*));
    }
    markStack[markTop++] = payload;
}

static void MarkWord(uintptr_t w)
{
    tmi_hdr* h;
    uint8_t* o = Resolve(w, &h);
    if (o) PushObj(o, h);
}

static void ScanRange(const void* from, const void* to)
{
    uintptr_t a = ((uintptr_t)from + 7) & ~(uintptr_t)7, b = (uintptr_t)to & ~(uintptr_t)7;
    for (; a < b; a += 8) MarkWord(*(const uintptr_t*)a);
}

void tmi_mark_value(tv v)
{
    switch (v.t)
    {
    case TV_STR: case TV_TAB: case TV_FN: case TV_CO: case TV_RAW: MarkWord((uintptr_t)v.raw); break;
    default: break;
    }
}

static void Trace(uint8_t* o)
{
    tmi_hdr* h = (tmi_hdr*)(o - HDR);
    switch (h->type)
    {
    case TMI_STR:
    case TMI_NOSCAN: break;
    case TMI_TAB: tmi_tab_trace((tm_tabobj*)o); break;
    case TMI_FN: { tm_fnobj* f = (tm_fnobj*)o; tmi_mark_value(f->env); break; }
    case TMI_CO: tmi_co_trace((tm_coobj*)o); break;
    case TMI_TVARR: { const tv* a = (const tv*)o; size_t n = h->size / sizeof(tv); for (size_t i = 0; i < n; i++) tmi_mark_value(a[i]); break; }
    case TMI_RAW:
    default: ScanRange(o, o + h->size); break;
    }
}

static void Drain(void)
{
    while (markTop) Trace(markStack[--markTop]);
}

/* the writable sections of every image (mod DLL, or the test executable) using this state, and the state itself */
#ifdef _WIN32
static void ScanImage(uintptr_t at)
{
    uint8_t* base = (uint8_t*)at;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
    IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if ((s[i].Characteristics & IMAGE_SCN_MEM_WRITE) && !(s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE))
        {
            size_t len = s[i].Misc.VirtualSize;
            ScanRange(base + s[i].VirtualAddress, base + s[i].VirtualAddress + len);
            Drain();
        }
}
uintptr_t tmi_this_image(void)
{
    extern IMAGE_DOS_HEADER __ImageBase;
    return (uintptr_t)&__ImageBase;
}
#else
uintptr_t tmi_this_image(void) { return 1; }
static void ScanImage(uintptr_t at)
{
    (void)at;
    extern char __data_start, end;
    ScanRange(&__data_start, &end);
    Drain();
}
#endif
static void ScanModuleData(void)
{
    for (int i = 0; i < tmi_S->nImages; i++) ScanImage(tmi_S->images[i]);
    ScanRange(tmi_S, (uint8_t*)tmi_S + sizeof *tmi_S);
    Drain();
}

/* ---- errors ------------------------------------------------------------------------------------------------------- */

__attribute__((noreturn)) void tm_throw(tv message)
{
    if (!tmi_S) tmi_attach();
    tmi_try* t = tmi_cur_try;
    if (!t)
    {
        tm_log("transmog: an error escaped every handler: %s", tm_isstr(message) ? tm_cstr(message) : tm_typename(message));
#ifdef _WIN32
        RaiseException(0xE0000002u, EXCEPTION_NONCONTINUABLE, 0, NULL);
#endif
        abort();
    }
    t->err = message;
    TMI_LONGJMP(t->buf);
}

int tm_pcall(tv fn, int argc, const tv* argv, tv* rets, int* nret)
{
    tmi_try t;
    tv local[TM_MAXRET];
    tv* volatile out = rets ? rets : local;
    if (!tmi_S) tmi_attach();
    t.prev = tmi_cur_try;
    t.err = NIL;
    tmi_cur_try = &t;
    if (TMI_SETJMP(t.buf) == 0)
    {
        int n = tm_call(fn, argc, argv, out);
        tmi_cur_try = t.prev;
        if (nret) *nret = n;
        return 1;
    }
    tmi_cur_try = t.prev;
    out[0] = t.err;
    if (nret) *nret = 1;
    return 0;
}

int tm_pcallc(void (*fn)(void* user), void* user, tv* err)
{
    tmi_try t;
    if (!tmi_S) tmi_attach();
    t.prev = tmi_cur_try;
    t.err = NIL;
    tmi_cur_try = &t;
    if (TMI_SETJMP(t.buf) == 0)
    {
        fn(user);
        tmi_cur_try = t.prev;
        return 1;
    }
    tmi_cur_try = t.prev;
    if (err) *err = t.err;
    return 0;
}

/* ---- coroutines --------------------------------------------------------------------------------------------------- */
enum { CO_SUSPENDED, CO_RUNNING, CO_NORMAL, CO_DEAD };

struct tm_coobj
{
    tv fn;
    int status;
    int started;
    int ntransfer;
    int failed;
    tv transfer[TM_MAXRET];
    tmi_try* tryChain;      /* the coroutine's handlers while it is suspended */
    struct tm_coobj* parent;
    void* stackLow;         /* the stack pointer when it last yielded */
    void* stackBase;
    jmp_buf_regs regs;      /* callee-saved registers spilled at the last yield (scanned) */
#ifdef _WIN32
    void* fiber;
    void* callerFiber;
#else
    ucontext_t ctx, caller;
    void* stackMem;
    size_t stackSize;
#endif
};


static void SaveRegs(jmp_buf_regs* r)
{
#if defined(__x86_64__)
    __asm__ volatile(
        "mov %%rbx, 0(%0)\n\tmov %%rbp, 8(%0)\n\tmov %%rsi, 16(%0)\n\tmov %%rdi, 24(%0)\n\t"
        "mov %%r12, 32(%0)\n\tmov %%r13, 40(%0)\n\tmov %%r14, 48(%0)\n\tmov %%r15, 56(%0)\n\t"
        :
        : "r"(r->w)
        : "memory");
#else
    (void)r;
#endif
}

static void* StackPointer(void)
{
    void* sp;
#if defined(__x86_64__)
    __asm__ volatile("mov %%rsp, %0" : "=r"(sp));
#else
    sp = __builtin_frame_address(0);
#endif
    return sp;
}

void tmi_co_trace(tm_coobj* co)
{
    tmi_mark_value(co->fn);
    for (int i = 0; i < TM_MAXRET; i++) tmi_mark_value(co->transfer[i]);
    if (co->status == CO_SUSPENDED && co->started && co->stackLow && co->stackBase)
    {
        ScanRange(co->regs.w, co->regs.w + 8);
        ScanRange(co->stackLow, co->stackBase);
    }
    /* a coroutine that resumed this one (CO_NORMAL) is on a stack being scanned already */
}

static void CoBody(tm_coobj* co)
{
#ifdef _WIN32
    co->stackBase = ((NT_TIB*)NtCurrentTeb())->StackBase;
#endif
    tv args[TM_MAXRET];
    int n = co->ntransfer;
    for (int i = 0; i < n; i++) args[i] = co->transfer[i];
    tv rets[TM_MAXRET];
    int nret = 0;
    int ok = tm_pcall(co->fn, n, args, rets, &nret);
    for (int i = 0; i < TM_MAXRET; i++) co->transfer[i] = i < nret ? rets[i] : NIL;
    co->ntransfer = nret;
    co->failed = !ok;
    co->status = CO_DEAD;
}

#ifdef _WIN32
static void WINAPI FiberEntry(void* p)
{
    tm_coobj* co = (tm_coobj*)p;
    CoBody(co);
    SwitchToFiber(co->callerFiber);
}
#else
static void CtxEntry(unsigned lo, unsigned hi)
{
    tm_coobj* co = (tm_coobj*)(((uintptr_t)hi << 32) | lo);
    CoBody(co);
    swapcontext(&co->ctx, &co->caller);
}
#endif

tv tm_co_new(tv fn)
{
    if (!tm_isfn(fn)) tm_error("bad argument to coroutine.create (function expected)");
    tm_coobj* co = (tm_coobj*)tmi_alloc(sizeof(tm_coobj), TMI_CO);
    co->fn = fn;
    co->status = CO_SUSPENDED;
    tv v;
    v.t = TV_CO, v._pad = 0, v.co = co;
    return v;
}

const char* tm_co_status(tv v)
{
    if (v.t != TV_CO) tm_error("bad argument to coroutine.status");
    switch (v.co->status)
    {
    case CO_SUSPENDED: return "suspended";
    case CO_RUNNING: return "running";
    case CO_NORMAL: return "normal";
    default: return "dead";
    }
}

int tm_co_running(void) { return tmi_S && curCo != NULL; }

static void CoRelease(tm_coobj* co)
{
#ifdef _WIN32
    if (co->fiber) { DeleteFiber(co->fiber); co->fiber = NULL; }
#else
    if (co->stackMem) { munmap(co->stackMem, co->stackSize); co->stackMem = NULL; }
#endif
}

int tm_co_resume(tv v, int argc, const tv* argv, tv* rets, int* nret)
{
    tv local[TM_MAXRET];
    if (!rets) rets = local;
    if (v.t != TV_CO) tm_error("bad argument to coroutine.resume");
    if (!tmi_S) tmi_attach();
    tm_coobj* co = v.co;
    if (co->status != CO_SUSPENDED)
    {
        rets[0] = S(co->status == CO_DEAD ? "cannot resume dead coroutine" : "cannot resume non-suspended coroutine");
        if (nret) *nret = 1;
        return 0;
    }
    if (argc > TM_MAXRET) argc = TM_MAXRET;
    for (int i = 0; i < TM_MAXRET; i++) co->transfer[i] = i < argc ? argv[i] : NIL;
    co->ntransfer = argc;
    tm_coobj* parent = curCo;
    if (parent) parent->status = CO_NORMAL;
    co->parent = parent;
    tmi_try* savedTry = tmi_cur_try;
    tmi_cur_try = co->tryChain;
    co->status = CO_RUNNING;
    curCo = co;
#ifdef _WIN32
    void* me;
    int converted = 0;
    if (!IsThreadAFiber())
    {
        me = ConvertThreadToFiber(NULL);
        if (!me) tm_error("coroutines unavailable (%lu)", GetLastError());
        converted = 1;
        convertedDepth++;
    }
    else me = GetCurrentFiber();
    co->callerFiber = me;
    if (!co->started)
    {
        co->started = 1;
        co->fiber = CreateFiberEx(64 * 1024, 1024 * 1024, FIBER_FLAG_FLOAT_SWITCH, FiberEntry, co);
        if (!co->fiber)
        {
            curCo = parent;
            if (parent) parent->status = CO_RUNNING;
            tmi_cur_try = savedTry;
            co->status = CO_DEAD;
            if (converted) { ConvertFiberToThread(); convertedDepth--; }
            tm_error("coroutine stack unavailable (%lu)", GetLastError());
        }
    }
    SwitchToFiber(co->fiber);
    if (converted) { ConvertFiberToThread(); convertedDepth--; }
#else
    if (!co->started)
    {
        co->started = 1;
        co->stackSize = 1024 * 1024;
        co->stackMem = mmap(NULL, co->stackSize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        getcontext(&co->ctx);
        co->ctx.uc_stack.ss_sp = co->stackMem;
        co->ctx.uc_stack.ss_size = co->stackSize;
        co->ctx.uc_link = NULL;
        co->stackBase = (uint8_t*)co->stackMem + co->stackSize;
        uintptr_t p = (uintptr_t)co;
        makecontext(&co->ctx, (void (*)(void))CtxEntry, 2, (unsigned)(p & 0xFFFFFFFFu), (unsigned)(p >> 32));
    }
    swapcontext(&co->caller, &co->ctx);
#endif
    curCo = parent;
    if (parent) parent->status = CO_RUNNING;
    co->tryChain = tmi_cur_try;
    tmi_cur_try = savedTry;
    int n = co->ntransfer;
    for (int i = 0; i < n && i < TM_MAXRET; i++) rets[i] = co->transfer[i];
    if (nret) *nret = n;
    if (co->status == CO_DEAD)
    {
        CoRelease(co);
        if (co->failed)
        {
            rets[0] = co->transfer[0];
            if (nret) *nret = 1;
            return 0;
        }
    }
    else co->status = CO_SUSPENDED;
    return 1;
}

int tm_co_yield(int argc, const tv* argv, tv* rets)
{
    if (!tmi_S) tmi_attach();
    tm_coobj* co = curCo;
    if (!co) tm_error("attempt to yield from outside a coroutine");
    if (argc > TM_MAXRET) argc = TM_MAXRET;
    for (int i = 0; i < TM_MAXRET; i++) co->transfer[i] = i < argc ? argv[i] : NIL;
    co->ntransfer = argc;
    co->tryChain = tmi_cur_try;
    SaveRegs(&co->regs);
    co->stackLow = StackPointer();
#ifdef _WIN32
    SwitchToFiber(co->callerFiber);
#else
    swapcontext(&co->ctx, &co->caller);
#endif
    /* resumed: tm_co_resume set transfer/status/curCo */
    tmi_cur_try = co->tryChain;
    co->stackLow = NULL;
    int n = co->ntransfer;
    if (rets) for (int i = 0; i < n; i++) rets[i] = co->transfer[i];
    return n;
}

/* ---- the collection ----------------------------------------------------------------------------------------------- */
static void Sweep(void)
{
    size_t live = 0;
    size_t w = 0;
    for (size_t i = 0; i < nAll; i++)
    {
        Chunk* c = allChunks[i];
        if (c->slot == 0)
        {
            tmi_hdr* h = (tmi_hdr*)c->base;
            if (h->used && !h->mark)
            {
                if (h->type == TMI_CO) CoRelease((tm_coobj*)(c->base + HDR));
                for (size_t off = 0; off < c->size; off += CHUNK_SIZE) CtabDel(((uintptr_t)c->base + off) >> CHUNK_SHIFT);
                RegionFree(c->base, c->size);
                bytesTotal -= c->size;
                tmi_sys_free(c);
                continue;
            }
            h->mark = 0;
            live += c->size;
            allChunks[w++] = c;
            continue;
        }
        for (uint32_t s = 0; s < c->slots; s++)
        {
            uint8_t* slot = c->base + (size_t)s * c->slot;
            tmi_hdr* h = (tmi_hdr*)slot;
            if (!h->used) continue;
            if (h->mark) { h->mark = 0; live += c->slot; continue; }
            if (h->type == TMI_CO) CoRelease((tm_coobj*)(slot + HDR));
            h->used = 0;
            *(uint8_t**)(slot + HDR) = c->freeList;
            c->freeList = slot;
            c->used--;
            bytesTotal -= c->slot;
            if (!c->inFreeList)
            {
                int cls = ClassOf(c->slot);
                c->nextFree = freeChunks[cls];
                freeChunks[cls] = c;
                c->inFreeList = 1;
            }
        }
        allChunks[w++] = c;
    }
    nAll = w;
    bytesLive = live;
    bytesSince = 0;
}

static __attribute__((noinline)) void CollectFrom(void* stackLow, void* stackHigh)
{
    ScanModuleData();
    ScanRange(stackLow, stackHigh);
    Drain();
    Sweep();
}

void tm_gc_full(void)
{
    if (!tmi_S || curCo) return; /* only from the game thread's own stack */
    jmp_buf_regs regs;
    SaveRegs(&regs);
    void* sp = StackPointer();
    void* base;
#ifdef _WIN32
    base = ((NT_TIB*)NtCurrentTeb())->StackBase;
#else
    pthread_attr_t a;
    void* addr;
    size_t size;
    pthread_getattr_np(pthread_self(), &a);
    pthread_attr_getstack(&a, &addr, &size);
    pthread_attr_destroy(&a);
    base = (uint8_t*)addr + size;
#endif
    ScanRange(regs.w, regs.w + 8);
    CollectFrom(sp, base);
}

void tm_gc_step(void)
{
    if (!tmi_S) return;
    size_t threshold = bytesLive > (16u << 20) ? bytesLive : (16u << 20);
    if (bytesSince >= threshold) tm_gc_full();
}

size_t tm_gc_bytes(void) { return tmi_S ? bytesTotal : 0; }

/* ---- raw blocks --------------------------------------------------------------------------------------------------- */
void* tm_raw_new(size_t size) { return tmi_alloc(size ? size : 8, TMI_RAW); }
tv tm_rawv(void* block)
{
    tv v;
    v.t = TV_RAW, v._pad = 0, v.raw = block;
    return v;
}
void* tm_rawp(tv v)
{
    if (v.t != TV_RAW) tm_error("raw block expected, got %s", tm_typename(v));
    return v.raw;
}
