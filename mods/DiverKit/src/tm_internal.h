/* Runtime internals shared by tm_gc.c, tm_val.c, tm_str.c and tm_os.c. Modules include tm.h only. */
#ifndef TM_INTERNAL_H
#define TM_INTERNAL_H
#include "tm.h"

enum { TMI_STR = 1, TMI_TAB, TMI_FN, TMI_CO, TMI_RAW, TMI_TVARR, TMI_NOSCAN };

typedef struct tmi_hdr
{
    uint32_t size; /* payload bytes */
    uint8_t type;
    uint8_t mark;
    uint8_t used;
    uint8_t pad;
    uint64_t spare;
} tmi_hdr;

typedef struct { uintptr_t w[8]; } jmp_buf_regs;

#ifdef _WIN32
/* Windows: the CRT's setjmp/longjmp, which unwinds through the frames' unwind data (SEH) */
#include <setjmp.h>
#define TMI_SETJMP(b) setjmp(b)
#define TMI_LONGJMP(b) longjmp((b), 1)
typedef jmp_buf tmi_jmpbuf;
#else
#define TMI_SETJMP(b) __builtin_setjmp(b)
#define TMI_LONGJMP(b) __builtin_longjmp((b), 1)
typedef void* tmi_jmpbuf[5];
#endif

typedef struct tmi_try
{
    tmi_jmpbuf buf;
    struct tmi_try* prev;
    tv err;
} tmi_try;

/* The runtime's state. One instance per process: the first mod DLL to start creates it and publishes its address; any
 * later DLL built with the same runtime ABI adopts it, so every mod's values live in one heap with one collector and
 * can be handed between mods (see tm_rt.c). */
#define TMI_ABI "tmrt2"
#define TMI_NCLASSES 24
#define TMI_MAXIMAGES 16
#define TMI_MAXMODS 16
typedef struct tmi_chunk tmi_chunk;
typedef struct tmi_state
{
    uint64_t magic;
    char abi[16];
    uint32_t size;          /* sizeof(tmi_state) */
    uint32_t pid;
    /* allocator / collector (tm_gc.c) */
    tmi_chunk** ctab;
    size_t ctabCap, ctabCount;
    uintptr_t heapLo, heapHi;
    tmi_chunk* freeChunks[TMI_NCLASSES];
    tmi_chunk** allChunks;
    size_t nAll, capAll;
    size_t bytesSince, bytesLive, bytesTotal;
    uint8_t** markStack;
    size_t markTop, markCap;
    /* errors and coroutines */
    tmi_try* cur_try;
    tm_coobj* curCo;
    int convertedDepth;
    /* the writable data of every DLL (or executable) using this state: collector roots */
    int nImages;
    uintptr_t images[TMI_MAXIMAGES];
    /* shared values (scanned: this block is a root) */
    tv globals;             /* tm_G() */
    tv updater;             /* the coroutine that runs G.update once per frame */
    tv base_update;
    tv gui_root;            /* the overlay's values */
    tv spare[12];
    /* the frame driver (tm_rt_frame) */
    int nMods;
    char modNames[TMI_MAXMODS][48];
    int driver;
    uint64_t runs;
    uint64_t seen[TMI_MAXMODS];
    int stale[TMI_MAXMODS];
    int reachedBase;
    double dt;
    /* the overlay (tm_gui.c): the provider DLL's functions */
    const void* gui;
} tmi_state;
extern tmi_state* tmi_S;
void tmi_attach(void);
uintptr_t tmi_this_image(void); /* this DLL's image base (Windows), 1 elsewhere */       /* find or create the process's state (idempotent) */
#define tmi_cur_try (tmi_S->cur_try)
/* memory for the runtime's own bookkeeping, from the process heap (shared by every DLL) */
void* tmi_sys_calloc(size_t n, size_t size);
void* tmi_sys_realloc(void* p, size_t size);
void tmi_sys_free(void* p);

struct tm_strobj
{
    uint32_t len;
    uint32_t hash;
    char s[1]; /* len bytes + NUL */
};

typedef struct tmi_ent { tv key, val; } tmi_ent;
struct tm_tabobj
{
    tv* arr;          /* TMI_TVARR: arr[0..acap) holds t[1..acap] */
    uint32_t acap, alen;
    tmi_ent* ents;    /* TMI_TVARR viewed as entries, insertion order (deleted: val nil) */
    uint32_t ecap, ecount, live;
    int32_t* index;   /* TMI_NOSCAN: open-addressed indices into ents (-1 empty), icap a power of two */
    uint32_t icap;
    uint32_t flags;   /* TM_TF_* */
    tv index_fn;      /* a function __index (tm_tab_setindex), or nil */
};

struct tm_fnobj
{
    tm_cfunction f;
    tv env;
    int32_t params;   /* tm_fn_arity: declared parameters + 1 (0: not declared) */
    int32_t vararg;
};

void* tmi_alloc(size_t size, int type);
void tmi_mark_value(tv v);
void tmi_tab_trace(tm_tabobj* t);
void tmi_co_trace(tm_coobj* co);
tv tmi_str_new(size_t len, char** bytes); /* an uninitialised string of len bytes (fill, then tmi_str_seal) */
void tmi_str_seal(tv s);

#endif
