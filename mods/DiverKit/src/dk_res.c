/* Game textures and materials read from the installation's data folder (dk_res.h).
 *
 * Formats (as filediver documents them, github.com/xypwn/filediver, stingray/slim_edition.go and archive.go):
 *   DSAR container: "DSAR", u32 version, u32 chunk count, u32 header size, u64 uncompressed size, 8 pad; then chunks
 *     {u64 uncompressed offset, u64 file offset, u32 uncompressed size, u32 stored size, u8 compression (0 none,
 *     3 LZ4 block), u8 flags, 6 pad}.
 *   bundles.nxa: a DSAR holding one DSAA index: "DSAA", u32, u32, u32 nxa-name count, u32 archive count, u32; then per
 *     archive {u64 size, u32 name offset, u32 entry count, u64 entry offset}; then the nxa name offsets. An entry
 *     {u32 archive offset, 4 pad, u32 offset in the bundle's uncompressed data, 3 pad, u8 bundle} maps the archive's
 *     bytes from its offset to the next entry's onto a bundle.
 *   Stingray archive (main file): 0x11 00 00 F0, u32 types, u32 files, ...(72-byte header); 32-byte type records;
 *     80-byte file records {u64 name, u64 type, u64 offset[main, stream, gpu], u64, u64, u32 size[3], u32, u32, u32}.
 *   Texture: main data is a 0xC0-byte stream header and a DDS header; the pixels are the rest of main, then stream,
 *     then gpu_resources.
 *   Material: u32 texture count at 64, then from 136 the slots' thin hashes and the textures' u64 names. */
#include "dk_res.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#endif

#define BCDEC_IMPLEMENTATION
#define BCDECDEF static
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#include "third/bcdec.h"
#pragma GCC diagnostic pop

/* ---- small helpers ------------------------------------------------------------------------------------------------- */
static uint32_t U32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t U64(const uint8_t* p) { return (uint64_t)U32(p) | (uint64_t)U32(p + 4) << 32; }

uint64_t dk_res_hex(const char* hex)
{
    if (!hex) return 0;
    uint64_t v = 0;
    int n = 0;
    for (; hex[n]; n++)
    {
        char c = hex[n];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0 || n >= 16) return 0;
        v = v << 4 | (uint64_t)d;
    }
    return n == 16 ? v : 0;
}

int dk_lz4_block(const uint8_t* src, size_t n, uint8_t* dst, size_t cap)
{
    size_t i = 0, o = 0;
    while (i < n)
    {
        unsigned t = src[i++];
        size_t lit = t >> 4;
        if (lit == 15)
        {
            unsigned b;
            do
            {
                if (i >= n) return -1;
                b = src[i++];
                lit += b;
            } while (b == 255);
        }
        if (lit > n - i || lit > cap - o) return -1;
        memcpy(dst + o, src + i, lit);
        i += lit, o += lit;
        if (i >= n) break; /* the last sequence has literals only */
        if (n - i < 2) return -1;
        size_t off = (size_t)src[i] | (size_t)src[i + 1] << 8;
        i += 2;
        if (!off || off > o) return -1;
        size_t ml = t & 15;
        if (ml == 15)
        {
            unsigned b;
            do
            {
                if (i >= n) return -1;
                b = src[i++];
                ml += b;
            } while (b == 255);
        }
        ml += 4;
        if (ml > cap - o) return -1;
        uint8_t* d = dst + o;
        const uint8_t* s = d - off;
        for (size_t k = 0; k < ml; k++) d[k] = s[k];
        o += ml;
    }
    return (int)o;
}

/* ---- files --------------------------------------------------------------------------------------------------------- */
static char dataDir[2048];

/* Data files are opened for reading with every sharing mode allowed (the game has them open), and read at offsets. */
typedef struct RFile RFile;
static unsigned long lastError;

static RFile* OpenData(const char* name)
{
    char path[2600];
    snprintf(path, sizeof path, "%s/%s", dataDir, name);
#ifdef _WIN32
    wchar_t w[2600];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 2600)) return NULL;
    for (wchar_t* q = w; *q; q++) if (*q == L'/') *q = L'\\';
    HANDLE h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { lastError = GetLastError(); return NULL; }
    return (RFile*)h;
#else
    FILE* f = fopen(path, "rb");
    if (!f) lastError = 2;
    return (RFile*)f;
#endif
}

static void CloseData(RFile* f)
{
    if (!f) return;
#ifdef _WIN32
    CloseHandle((HANDLE)f);
#else
    fclose((FILE*)f);
#endif
}

static int ReadAt(RFile* f, uint64_t at, void* out, size_t n)
{
#ifdef _WIN32
    uint8_t* o = (uint8_t*)out;
    while (n)
    {
        OVERLAPPED ov;
        memset(&ov, 0, sizeof ov);
        ov.Offset = (DWORD)at, ov.OffsetHigh = (DWORD)(at >> 32);
        DWORD want = n > (1u << 30) ? (1u << 30) : (DWORD)n, got = 0;
        if (!ReadFile((HANDLE)f, o, want, &got, &ov) || got == 0) { lastError = GetLastError(); return 0; }
        o += got, at += got, n -= got;
    }
    return 1;
#else
    if (fseeko((FILE*)f, (off_t)at, SEEK_SET)) return 0;
    return fread(out, 1, n, (FILE*)f) == n;
#endif
}

/* ---- DSAR ---------------------------------------------------------------------------------------------------------- */
typedef struct Chunk { uint64_t uoff, coff; uint32_t usz, csz; uint8_t comp; } Chunk;
typedef struct Dsar
{
    char name[64];
    RFile* f;
    Chunk* c;
    uint32_t n;
    int state; /* 0 not loaded, 1 loaded, -1 failed */
} Dsar;

static int DsarLoad(Dsar* d)
{
    if (d->state) return d->state > 0;
    d->state = -1;
    d->f = OpenData(d->name);
    if (!d->f) return 0;
    uint8_t h[32];
    if (!ReadAt(d->f, 0, h, 32) || memcmp(h, "DSAR", 4)) return 0;
    uint32_t n = U32(h + 8);
    if (n == 0 || n > 50000000) return 0;
    uint8_t* raw = (uint8_t*)malloc((size_t)n * 32);
    if (!raw) return 0;
    if (!ReadAt(d->f, 32, raw, (size_t)n * 32)) { free(raw); return 0; }
    d->c = (Chunk*)malloc(sizeof(Chunk) * n);
    if (!d->c) { free(raw); return 0; }
    for (uint32_t i = 0; i < n; i++)
    {
        const uint8_t* p = raw + (size_t)i * 32;
        d->c[i].uoff = U64(p), d->c[i].coff = U64(p + 8), d->c[i].usz = U32(p + 16), d->c[i].csz = U32(p + 20), d->c[i].comp = p[24];
    }
    free(raw);
    d->n = n;
    d->state = 1;
    return 1;
}

/* a few decompressed chunks, most recent first */
typedef struct Cached { Dsar* d; uint32_t i; uint8_t* data; uint32_t n; } Cached;
static Cached cache[8];

static const uint8_t* ChunkData(Dsar* d, uint32_t i, uint32_t* n)
{
    for (int k = 0; k < 8; k++)
        if (cache[k].data && cache[k].d == d && cache[k].i == i)
        {
            Cached hit = cache[k];
            memmove(&cache[1], &cache[0], sizeof(Cached) * (size_t)k);
            cache[0] = hit;
            *n = hit.n;
            return hit.data;
        }
    const Chunk* c = &d->c[i];
    if (c->usz > 64u << 20 || c->csz > 64u << 20) return NULL;
    uint8_t* out = (uint8_t*)malloc(c->usz ? c->usz : 1);
    if (!out) return NULL;
    if (c->comp == 0)
    {
        if (c->csz != c->usz || !ReadAt(d->f, c->coff, out, c->usz)) { free(out); return NULL; }
    }
    else if (c->comp == 3)
    {
        uint8_t* in = (uint8_t*)malloc(c->csz ? c->csz : 1);
        if (!in || !ReadAt(d->f, c->coff, in, c->csz) || dk_lz4_block(in, c->csz, out, c->usz) != (int)c->usz)
        {
            free(in), free(out);
            return NULL;
        }
        free(in);
    }
    else { free(out); return NULL; }
    free(cache[7].data);
    memmove(&cache[1], &cache[0], sizeof(Cached) * 7);
    cache[0].d = d, cache[0].i = i, cache[0].data = out, cache[0].n = c->usz;
    *n = c->usz;
    return out;
}

/* the DSAR's uncompressed bytes [at, at + n) */
static int DsarRead(Dsar* d, uint64_t at, uint8_t* out, size_t n)
{
    if (!DsarLoad(d)) return 0;
    /* the last chunk starting at or before `at` */
    uint32_t lo = 0, hi = d->n;
    while (hi - lo > 1)
    {
        uint32_t mid = (lo + hi) / 2;
        if (d->c[mid].uoff <= at) lo = mid;
        else hi = mid;
    }
    uint32_t i = lo;
    while (n)
    {
        if (i >= d->n || d->c[i].uoff > at) return 0;
        uint32_t len;
        const uint8_t* data = ChunkData(d, i, &len);
        if (!data) return 0;
        uint64_t in = at - d->c[i].uoff;
        if (in >= len) { i++; continue; }
        size_t take = (size_t)(len - in) < n ? (size_t)(len - in) : n;
        memcpy(out, data + in, take);
        out += take, at += take, n -= take;
        i++;
    }
    return 1;
}

/* ---- the DSAA index (bundles.nxa) and the archives ------------------------------------------------------------------ */
static uint8_t* dsaa;      /* the decompressed index */
static size_t dsaaSize;
static Dsar* bundles;      /* bundles.NN.nxa */
static uint32_t nBundles;

enum { A_NXA = 1, A_PATCH = 2, A_SINGLE = 3 };
typedef struct Archive
{
    int kind;
    int item[3];       /* A_NXA: DSAA archive items (-1 none) */
    char file[3][64];  /* A_PATCH: plain files; A_SINGLE: DSAR files ("" none) */
    Dsar* single[3];
} Archive;
static Archive* archives;
static uint32_t nArchives, capArchives;

static int ItemRead(int item, uint64_t off, uint8_t* out, size_t n)
{
    const uint8_t* rec = dsaa + 24 + (size_t)item * 24;
    uint64_t size = U64(rec);
    uint32_t count = U32(rec + 12);
    uint64_t eo = U64(rec + 16);
    if (off + n > size || eo + (uint64_t)count * 16 > dsaaSize || !count) return 0;
    const uint8_t* e = dsaa + eo;
    uint32_t lo = 0, hi = count;
    while (hi - lo > 1)
    {
        uint32_t mid = (lo + hi) / 2;
        if (U32(e + (size_t)mid * 16) <= off) lo = mid;
        else hi = mid;
    }
    uint32_t k = lo;
    while (n)
    {
        if (k >= count) return 0;
        const uint8_t* ent = e + (size_t)k * 16;
        uint64_t start = U32(ent), end = k + 1 < count ? U32(ent + 16) : size;
        if (off < start) return 0;
        if (off >= end) { k++; continue; }
        size_t take = (size_t)(end - off) < n ? (size_t)(end - off) : n;
        uint32_t b = ent[15];
        if (b >= nBundles) return 0;
        if (!DsarRead(&bundles[b], (uint64_t)U32(ent + 8) + (off - start), out, take)) return 0;
        out += take, off += take, n -= take;
        k++;
    }
    return 1;
}

static RFile* plainFiles[3];
static char plainName[3][64];

static int ArchiveRead(const Archive* a, int typ, uint64_t off, uint8_t* out, size_t n)
{
    if (n == 0) return 1;
    if (a->kind == A_NXA) return a->item[typ] >= 0 && ItemRead(a->item[typ], off, out, n);
    if (a->kind == A_SINGLE) return a->single[typ] && DsarRead(a->single[typ], off, out, n);
    if (!a->file[typ][0]) return 0;
    /* plain patch files: one open file per data type, reopened when another archive is read */
    if (!plainFiles[typ] || strcmp(plainName[typ], a->file[typ]))
    {
        if (plainFiles[typ]) CloseData(plainFiles[typ]);
        plainFiles[typ] = OpenData(a->file[typ]);
        snprintf(plainName[typ], sizeof plainName[typ], "%s", a->file[typ]);
        if (!plainFiles[typ]) return 0;
    }
    return ReadAt(plainFiles[typ], off, out, n);
}

static Archive* NewArchive(int kind)
{
    if (nArchives == capArchives)
    {
        capArchives = capArchives ? capArchives * 2 : 1024;
        archives = (Archive*)realloc(archives, sizeof(Archive) * capArchives);
    }
    Archive* a = &archives[nArchives++];
    memset(a, 0, sizeof *a);
    a->kind = kind;
    a->item[0] = a->item[1] = a->item[2] = -1;
    return a;
}

/* ---- the resource table ---------------------------------------------------------------------------------------------- */
typedef struct Ent
{
    uint64_t name;
    uint64_t off[3];
    uint32_t size[3];
    uint32_t arch;
    uint32_t type; /* 1 texture, 2 material; 0 empty */
} Ent;
static Ent* table;
static size_t tableCap, tableCount;

static size_t Slot(uint64_t name, uint32_t type)
{
    uint64_t h = (name ^ (type * 0x9e3779b97f4a7c15ull)) * 0xff51afd7ed558ccdull;
    return (size_t)(h >> 17) & (tableCap - 1);
}

static Ent* Lookup(uint64_t name, uint32_t type)
{
    if (!tableCap) return NULL;
    for (size_t i = Slot(name, type);; i = (i + 1) & (tableCap - 1))
    {
        if (!table[i].type) return NULL;
        if (table[i].name == name && table[i].type == type) return &table[i];
    }
}

static void Put(const Ent* e, int replace)
{
    if ((tableCount + 1) * 2 > tableCap)
    {
        size_t oldCap = tableCap;
        Ent* old = table;
        tableCap = tableCap ? tableCap * 2 : 1 << 16;
        table = (Ent*)calloc(tableCap, sizeof(Ent));
        tableCount = 0;
        for (size_t i = 0; i < oldCap; i++)
            if (old[i].type) Put(&old[i], 1);
        free(old);
    }
    size_t i = Slot(e->name, e->type);
    for (;; i = (i + 1) & (tableCap - 1))
    {
        if (!table[i].type) break;
        if (table[i].name == e->name && table[i].type == e->type)
        {
            if (replace) table[i] = *e;
            return;
        }
    }
    table[i] = *e;
    tableCount++;
}

/* reads an archive's file table and records its textures and materials */
static int ScanArchive(uint32_t index, int replace)
{
    const Archive* a = &archives[index];
    uint8_t h[72];
    if (!ArchiveRead(a, 0, 0, h, 72) || U32(h) != 0xF0000011u) return 0;
    uint32_t types = U32(h + 4), files = U32(h + 8);
    if (types > 4096 || files > 4000000) return 0;
    size_t n = 32 * (size_t)types + 80 * (size_t)files;
    uint8_t* t = (uint8_t*)malloc(n ? n : 1);
    if (!t) return 0;
    if (!ArchiveRead(a, 0, 72, t, n)) { free(t); return 0; }
    for (uint32_t i = 0; i < files; i++)
    {
        const uint8_t* f = t + 32 * (size_t)types + 80 * (size_t)i;
        uint64_t type = U64(f + 8);
        if (type != DK_RES_TEXTURE && type != DK_RES_MATERIAL) continue;
        Ent e;
        e.name = U64(f), e.type = type == DK_RES_TEXTURE ? 1 : 2, e.arch = index;
        for (int k = 0; k < 3; k++) e.off[k] = U64(f + 16 + 8 * k), e.size[k] = U32(f + 56 + 4 * k);
        Put(&e, replace);
    }
    free(t);
    return 1;
}

/* ---- building ------------------------------------------------------------------------------------------------------- */
static volatile int readyState;          /* 0 building, 1 ready, -1 failed */
static volatile unsigned generation;
static char status[512];
static char cachePath[2048];

int dk_res_ready(void) { return readyState; }
unsigned dk_res_generation(void) { return generation; }

static int LoadDsaa(void)
{
    Dsar idx;
    memset(&idx, 0, sizeof idx);
    snprintf(idx.name, sizeof idx.name, "bundles.nxa");
    if (!DsarLoad(&idx)) return 0;
    uint64_t total = 0;
    for (uint32_t i = 0; i < idx.n; i++) total = idx.c[i].uoff + idx.c[i].usz > total ? idx.c[i].uoff + idx.c[i].usz : total;
    if (total < 24 || total > (512u << 20)) return 0;
    dsaa = (uint8_t*)malloc((size_t)total);
    dsaaSize = (size_t)total;
    int ok = dsaa && DsarRead(&idx, 0, dsaa, dsaaSize) && !memcmp(dsaa, "DSAA", 4);
    for (int k = 0; k < 8; k++)
        if (cache[k].d == &idx) { free(cache[k].data); cache[k].data = NULL; cache[k].d = NULL; }
    CloseData(idx.f), free(idx.c);
    if (!ok) return 0;
    uint32_t nx = U32(dsaa + 12), na = U32(dsaa + 16);
    if ((uint64_t)24 + (uint64_t)na * 24 + (uint64_t)nx * 4 > dsaaSize || nx > 4096) return 0;
    bundles = (Dsar*)calloc(nx ? nx : 1, sizeof(Dsar));
    nBundles = nx;
    const uint8_t* names = dsaa + 24 + (size_t)na * 24;
    for (uint32_t i = 0; i < nx; i++)
    {
        uint32_t o = U32(names + 4 * i);
        if (o >= dsaaSize) return 0;
        snprintf(bundles[i].name, sizeof bundles[i].name, "%.*s", (int)strnlen((const char*)dsaa + o, dsaaSize - o), dsaa + o);
    }
    return 1;
}

static const char* ItemName(uint32_t i, size_t* len)
{
    uint32_t o = U32(dsaa + 24 + (size_t)i * 24 + 8);
    if (o >= dsaaSize) { *len = 0; return ""; }
    *len = strnlen((const char*)dsaa + o, dsaaSize - o);
    return (const char*)dsaa + o;
}

static int TypeOfExt(const char* ext)
{
    if (!*ext) return 0;
    if (!strcmp(ext, ".stream")) return 1;
    if (!strcmp(ext, ".gpu_resources")) return 2;
    return -1;
}

/* the data folder's own files: patches (<hash>.patch_<n>[.stream|.gpu_resources]) and single-archive DSARs */
typedef struct DirFile { char name[64]; uint64_t size, mtime; } DirFile;
static DirFile* dirFiles;
static int nDirFiles;

static void ListDir(void)
{
    int cap = 0;
#ifdef _WIN32
    char pat[2100];
    snprintf(pat, sizeof pat, "%s/*", dataDir);
    wchar_t w[2100];
    if (!MultiByteToWideChar(CP_UTF8, 0, pat, -1, w, 2100)) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(w, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do
    {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        char name[260];
        if (!WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, name, sizeof name, NULL, NULL) || strlen(name) >= 64) continue;
        if (nDirFiles == cap) cap = cap ? cap * 2 : 512, dirFiles = (DirFile*)realloc(dirFiles, sizeof(DirFile) * (size_t)cap);
        DirFile* f = &dirFiles[nDirFiles++];
        snprintf(f->name, sizeof f->name, "%s", name);
        f->size = (uint64_t)fd.nFileSizeHigh << 32 | fd.nFileSizeLow;
        f->mtime = (uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32 | fd.ftLastWriteTime.dwLowDateTime;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
#else
    DIR* d = opendir(dataDir);
    if (!d) return;
    struct dirent* de;
    while ((de = readdir(d)))
    {
        if (strlen(de->d_name) >= 64 || de->d_name[0] == '.') continue;
        char path[2200];
        snprintf(path, sizeof path, "%s/%s", dataDir, de->d_name);
        struct stat st;
        if (stat(path, &st) || !S_ISREG(st.st_mode)) continue;
        if (nDirFiles == cap) cap = cap ? cap * 2 : 512, dirFiles = (DirFile*)realloc(dirFiles, sizeof(DirFile) * (size_t)cap);
        DirFile* f = &dirFiles[nDirFiles++];
        snprintf(f->name, sizeof f->name, "%s", de->d_name);
        f->size = (uint64_t)st.st_size, f->mtime = (uint64_t)st.st_mtime;
    }
    closedir(d);
#endif
}

static int IsHash(const char* s) { return strlen(s) >= 16 && dk_res_hex((char[17]){s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7], s[8], s[9], s[10], s[11], s[12], s[13], s[14], s[15], 0}) != 0; }

static int ByName(const void* a, const void* b) { return strcmp(((const DirFile*)a)->name, ((const DirFile*)b)->name); }

/* the patch number of "<16 hex>.patch_<n>" (no further extension), or -1 */
static long PatchNumber(const char* name)
{
    if (!IsHash(name) || strncmp(name + 16, ".patch_", 7)) return -1;
    const char* p = name + 23;
    if (!*p) return -1;
    long n = 0;
    for (; *p; p++)
    {
        if (*p < '0' || *p > '9') return -1;
        n = n * 10 + (*p - '0');
        if (n > 1000000) return -1;
    }
    return n;
}

static int FileExists(const char* name)
{
    for (int i = 0; i < nDirFiles; i++)
        if (!strcmp(dirFiles[i].name, name)) return 1;
    return 0;
}

static uint64_t Signature(void)
{
    uint64_t h = 1469598103934665603ull;
#define MIX(v) (h = (h ^ (uint64_t)(v)) * 1099511628211ull)
    for (int i = 0; i < nDirFiles; i++)
    {
        const DirFile* f = &dirFiles[i];
        int relevant = !strcmp(f->name, "bundles.nxa") || PatchNumber(f->name) >= 0 || (IsHash(f->name) && !f->name[16]);
        if (!relevant) continue;
        for (const char* c = f->name; *c; c++) MIX((unsigned char)*c);
        MIX(f->size), MIX(f->mtime);
    }
#undef MIX
    return h;
}

typedef struct PatchRef { uint32_t archive; long number; char base[17]; } PatchRef;
static int ByPatch(const void* a, const void* b)
{
    const PatchRef *x = (const PatchRef*)a, *y = (const PatchRef*)b;
    int c = strcmp(x->base, y->base);
    return c ? c : (x->number > y->number) - (x->number < y->number);
}

/* cache file: "DKRES1\0\0", u64 signature, u32 archives, u32 entries, archives {kind, item[3], file[3][64]}, entries */
static int SaveCache(uint64_t sig)
{
    if (!cachePath[0]) return 0;
#ifdef _WIN32
    wchar_t w[2100];
    if (!MultiByteToWideChar(CP_UTF8, 0, cachePath, -1, w, 2100)) return 0;
    FILE* f = _wfopen(w, L"wb");
#else
    FILE* f = fopen(cachePath, "wb");
#endif
    if (!f) return 0;
    uint32_t na = nArchives, ne = (uint32_t)tableCount;
    int ok = fwrite("DKRES1\0\0", 1, 8, f) == 8 && fwrite(&sig, 8, 1, f) == 1 && fwrite(&na, 4, 1, f) == 1 && fwrite(&ne, 4, 1, f) == 1;
    for (uint32_t i = 0; ok && i < na; i++)
    {
        const Archive* a = &archives[i];
        int32_t v[4] = {a->kind, a->item[0], a->item[1], a->item[2]};
        ok = fwrite(v, 4, 4, f) == 4 && fwrite(a->file, 64, 3, f) == 3;
    }
    for (size_t i = 0; ok && i < tableCap; i++)
        if (table[i].type) ok = fwrite(&table[i], sizeof(Ent), 1, f) == 1;
    ok = fclose(f) == 0 && ok;
    return ok;
}

static int LoadCache(uint64_t sig)
{
    if (!cachePath[0]) return 0;
#ifdef _WIN32
    wchar_t w[2100];
    if (!MultiByteToWideChar(CP_UTF8, 0, cachePath, -1, w, 2100)) return 0;
    FILE* f = _wfopen(w, L"rb");
#else
    FILE* f = fopen(cachePath, "rb");
#endif
    if (!f) return 0;
    char magic[8];
    uint64_t s;
    uint32_t na, ne;
    int ok = fread(magic, 1, 8, f) == 8 && !memcmp(magic, "DKRES1\0\0", 8) && fread(&s, 8, 1, f) == 1 && s == sig &&
             fread(&na, 4, 1, f) == 1 && fread(&ne, 4, 1, f) == 1 && na < 1000000 && ne < 20000000;
    for (uint32_t i = 0; ok && i < na; i++)
    {
        int32_t v[4];
        Archive* a = NewArchive(0);
        ok = fread(v, 4, 4, f) == 4 && fread(a->file, 64, 3, f) == 3;
        if (!ok) break;
        a->kind = v[0], a->item[0] = v[1], a->item[1] = v[2], a->item[2] = v[3];
        for (int k = 0; k < 3; k++)
        {
            a->file[k][63] = 0;
            if (a->item[k] >= (int32_t)U32(dsaa + 16)) ok = 0;
            if (a->kind == A_SINGLE && a->file[k][0])
            {
                a->single[k] = (Dsar*)calloc(1, sizeof(Dsar));
                snprintf(a->single[k]->name, sizeof a->single[k]->name, "%s", a->file[k]);
            }
        }
        if (a->kind < A_NXA || a->kind > A_SINGLE) ok = 0;
    }
    for (uint32_t i = 0; ok && i < ne; i++)
    {
        Ent e;
        ok = fread(&e, sizeof e, 1, f) == 1 && e.arch < na && (e.type == 1 || e.type == 2);
        if (ok) Put(&e, 1);
    }
    fclose(f);
    if (!ok)
    {
        free(table), table = NULL, tableCap = tableCount = 0;
        nArchives = 0;
    }
    return ok;
}

static double Now(void)
{
#ifdef _WIN32
    return (double)GetTickCount64();
#else
    return 0;
#endif
}

static void Build(void)
{
    double t0 = Now();
    if (!LoadDsaa())
    {
        snprintf(status, sizeof status, "icons.archives=unreadable (%s/bundles.nxa, error %lu)", dataDir, lastError);
        readyState = -1;
        return;
    }
    ListDir();
    qsort(dirFiles, (size_t)nDirFiles, sizeof(DirFile), ByName);
    uint64_t sig = Signature();
    if (LoadCache(sig))
    {
        snprintf(status, sizeof status, "icons.archives=%u icons.resources=%zu icons.index=cache", nArchives, tableCount);
        readyState = 1, generation++;
        return;
    }
    uint32_t na = U32(dsaa + 16);
    /* the nxa archives: one per name, its .stream and .gpu_resources items alongside */
    uint32_t mainCount = 0, failed = 0;
    {
        /* items are sorted by name, so an archive's three items are neighbours; match them by base name anyway */
        for (uint32_t i = 0; i < na; i++)
        {
            size_t len;
            const char* name = ItemName(i, &len);
            if (len != 16) continue;
            Archive* a = NewArchive(A_NXA);
            a->item[0] = (int)i;
            for (uint32_t j = i > 3 ? i - 3 : 0; j < na && j <= i + 3; j++)
            {
                size_t l2;
                const char* n2 = ItemName(j, &l2);
                if (j == i || l2 <= 16 || memcmp(n2, name, 16)) continue;
                char ext[48];
                snprintf(ext, sizeof ext, "%.*s", (int)(l2 - 16), n2 + 16);
                int t = TypeOfExt(ext);
                if (t > 0) a->item[t] = (int)j;
            }
            mainCount++;
        }
    }
    for (uint32_t i = 0; i < nArchives; i++)
        if (!ScanArchive(i, 0)) failed++;
    /* single-archive DSAR files in the folder */
    for (int i = 0; i < nDirFiles; i++)
    {
        const DirFile* f = &dirFiles[i];
        if (!IsHash(f->name) || f->name[16]) continue;
        RFile* fp = OpenData(f->name);
        char magic[4] = {0};
        int dsar = fp && ReadAt(fp, 0, magic, 4) && !memcmp(magic, "DSAR", 4);
        CloseData(fp);
        if (!dsar) continue;
        Archive* a = NewArchive(A_SINGLE);
        static const char* ext[3] = {"", ".stream", ".gpu_resources"};
        for (int k = 0; k < 3; k++)
        {
            char nm[64];
            snprintf(nm, sizeof nm, "%s%s", f->name, ext[k]);
            if (!FileExists(nm)) continue;
            snprintf(a->file[k], 64, "%s", nm);
            a->single[k] = (Dsar*)calloc(1, sizeof(Dsar));
            snprintf(a->single[k]->name, sizeof a->single[k]->name, "%s", nm);
        }
        if (!ScanArchive(nArchives - 1, 0)) failed++;
    }
    /* patches, in their load order (by number), each replacing what came before */
    PatchRef* refs = (PatchRef*)malloc(sizeof(PatchRef) * (size_t)(nDirFiles ? nDirFiles : 1));
    int nRefs = 0;
    for (int i = 0; i < nDirFiles; i++)
    {
        long num = PatchNumber(dirFiles[i].name);
        if (num < 0) continue;
        Archive* a = NewArchive(A_PATCH);
        snprintf(a->file[0], 64, "%s", dirFiles[i].name);
        char nm[64];
        snprintf(nm, sizeof nm, "%s.stream", dirFiles[i].name);
        if (FileExists(nm)) snprintf(a->file[1], 64, "%s", nm);
        snprintf(nm, sizeof nm, "%s.gpu_resources", dirFiles[i].name);
        if (FileExists(nm)) snprintf(a->file[2], 64, "%s", nm);
        refs[nRefs].archive = nArchives - 1, refs[nRefs].number = num;
        memcpy(refs[nRefs].base, dirFiles[i].name, 16), refs[nRefs].base[16] = 0;
        nRefs++;
    }
    qsort(refs, (size_t)nRefs, sizeof(PatchRef), ByPatch);
    for (int i = 0; i < nRefs; i++)
        if (!ScanArchive(refs[i].archive, 1)) failed++;
    free(refs);
    for (int k = 0; k < 3; k++)
        if (plainFiles[k]) CloseData(plainFiles[k]), plainFiles[k] = NULL;
    int saved = SaveCache(sig);
    snprintf(status, sizeof status, "icons.archives=%u icons.archives_main=%u icons.patches=%d icons.unreadable=%u icons.resources=%zu icons.index=%s icons.index_ms=%.0f",
             nArchives, mainCount, nRefs, failed, tableCount, saved ? "built+saved" : "built", Now() - t0);
    readyState = tableCount ? 1 : -1;
    generation++;
}

#ifdef _WIN32
static DWORD WINAPI BuildThread(void* unused)
{
    (void)unused;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    Build();
    return 0;
}
#endif

void dk_res_start(const char* data_dir, const char* cache_file, void (*log)(const char* line))
{
    static int started;
    if (started || !data_dir) return;
    started = 1;
    (void)log;
    snprintf(dataDir, sizeof dataDir, "%s", data_dir);
    snprintf(cachePath, sizeof cachePath, "%s", cache_file ? cache_file : "");
#ifdef _WIN32
    HANDLE t = CreateThread(NULL, 0, BuildThread, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else Build();
#else
    Build();
#endif
}

const char* dk_res_status(void) { return readyState ? status : ""; }

char dk_res_last_format[128];

/* ---- lookups (game thread, after ready) ----------------------------------------------------------------------------- */
int dk_res_has(uint64_t type, uint64_t name)
{
    if (readyState != 1) return 0;
    return Lookup(name, type == DK_RES_TEXTURE ? 1 : type == DK_RES_MATERIAL ? 2 : 0) != NULL;
}

static uint8_t* ReadPart(const Ent* e, int typ, uint64_t at, size_t n)
{
    if (at + n > e->size[typ]) return NULL;
    uint8_t* b = (uint8_t*)malloc(n ? n : 1);
    if (b && !ArchiveRead(&archives[e->arch], typ, e->off[typ] + at, b, n)) { free(b); return NULL; }
    return b;
}

uint64_t dk_res_material_texture(uint64_t material, uint32_t slot)
{
    if (readyState != 1) return 0;
    const Ent* e = Lookup(material, 2);
    if (!e || e->size[0] < 140) return 0;
    uint8_t* m = ReadPart(e, 0, 0, e->size[0]);
    if (!m) return 0;
    uint64_t out = 0;
    uint32_t n = U32(m + 64);
    if (n && n < 256 && 136 + (size_t)n * 12 <= e->size[0])
        for (uint32_t i = 0; i < n; i++)
            if (!slot || U32(m + 136 + 4 * i) == slot) { out = U64(m + 136 + 4 * (size_t)n + 8 * i); break; }
    free(m);
    return out;
}

/* bytes of [at, at + n) of the texture's pixel data: main from `base`, then stream, then gpu */
static uint8_t* PixelBytes(const Ent* e, uint64_t base, uint64_t at, size_t n)
{
    uint8_t* out = (uint8_t*)malloc(n ? n : 1);
    if (!out) return NULL;
    uint64_t seg[3] = {e->size[0] > base ? e->size[0] - base : 0, e->size[1], e->size[2]};
    uint64_t start[3] = {base, 0, 0};
    uint64_t pos = 0;
    size_t done = 0;
    for (int k = 0; k < 3 && done < n; k++)
    {
        uint64_t s0 = pos, s1 = pos + seg[k];
        pos = s1;
        uint64_t want0 = at + done;
        if (want0 >= s1) continue;
        if (want0 < s0) { free(out); return NULL; }
        size_t take = (size_t)(s1 - want0) < n - done ? (size_t)(s1 - want0) : n - done;
        if (!ArchiveRead(&archives[e->arch], k, e->off[k] + start[k] + (want0 - s0), out + done, take)) { free(out); return NULL; }
        done += take;
    }
    if (done < n) { free(out); return NULL; }
    return out;
}

enum { F_NONE, F_BC1, F_BC2, F_BC3, F_BC4, F_BC5, F_BC7, F_RGBA8, F_BGRA8, F_BGRX8, F_R8, F_A8 };

static int Format(const uint8_t* dds, int dx10, uint32_t dxgi, int* block, int* bpp)
{
    *block = 0, *bpp = 0;
    int f = F_NONE;
    if (dx10)
    {
        switch (dxgi)
        {
        case 70: case 71: case 72: f = F_BC1; break;
        case 73: case 74: case 75: f = F_BC2; break;
        case 76: case 77: case 78: f = F_BC3; break;
        case 79: case 80: case 81: f = F_BC4; break;
        case 82: case 83: case 84: f = F_BC5; break;
        case 97: case 98: case 99: f = F_BC7; break;
        case 27: case 28: case 29: f = F_RGBA8; break;
        case 87: case 91: f = F_BGRA8; break;
        case 88: case 93: f = F_BGRX8; break;
        case 60: case 61: case 62: case 63: case 64: f = F_R8; break;
        case 65: f = F_A8; break;
        default: return F_NONE;
        }
    }
    else
    {
        uint32_t pfFlags = U32(dds + 80), cc = U32(dds + 84), bits = U32(dds + 88);
        if (pfFlags & 4)
        {
            if (!memcmp(dds + 84, "DXT1", 4)) f = F_BC1;
            else if (!memcmp(dds + 84, "DXT2", 4) || !memcmp(dds + 84, "DXT3", 4)) f = F_BC2;
            else if (!memcmp(dds + 84, "DXT4", 4) || !memcmp(dds + 84, "DXT5", 4)) f = F_BC3;
            else if (!memcmp(dds + 84, "ATI1", 4) || !memcmp(dds + 84, "BC4U", 4)) f = F_BC4;
            else if (!memcmp(dds + 84, "ATI2", 4) || !memcmp(dds + 84, "BC5U", 4)) f = F_BC5;
            else return F_NONE;
            (void)cc;
        }
        else if (bits == 32) f = U32(dds + 92) == 0xff ? F_RGBA8 : F_BGRA8;
        else if (bits == 8) f = (pfFlags & 2) && !(pfFlags & 0x40) ? F_A8 : F_R8;
        else return F_NONE;
    }
    if (f == F_BC1 || f == F_BC4) *block = 8;
    else if (f >= F_BC2 && f <= F_BC7) *block = 16;
    else *bpp = (f == F_R8 || f == F_A8) ? 1 : 4;
    return f;
}

static size_t LevelSize(int w, int h, int block, int bpp)
{
    if (block) return (size_t)((w + 3) / 4) * (size_t)((h + 3) / 4) * (size_t)block;
    return (size_t)w * (size_t)h * (size_t)bpp;
}

uint8_t* dk_res_texture_rgba(uint64_t name, double u0, double v0, double u1, double v1, int min_px, int* ow, int* oh,
                             int* channels, int* alpha)
{
    if (readyState != 1) return NULL;
    const Ent* e = Lookup(name, 1);
    if (!e || e->size[0] < 0xC0 + 128) return NULL;
    uint8_t* hdr = ReadPart(e, 0, 0xC0, e->size[0] - 0xC0 < 148 ? e->size[0] - 0xC0 : 148);
    if (!hdr) return NULL;
    if (memcmp(hdr, "DDS ", 4) || U32(hdr + 4) != 124) { free(hdr); return NULL; }
    int H = (int)U32(hdr + 12), W = (int)U32(hdr + 16);
    int mips = (int)U32(hdr + 28);
    if (mips < 1) mips = 1;
    int dx10 = !memcmp(hdr + 84, "DX10", 4) && (U32(hdr + 80) & 4);
    if (dx10 && e->size[0] - 0xC0 < 148) { free(hdr); return NULL; }
    uint32_t dxgi = dx10 ? U32(hdr + 128) : 0;
    int block, bpp;
    int f = Format(hdr, dx10, dxgi, &block, &bpp);
    snprintf(dk_res_last_format, sizeof dk_res_last_format, "%dx%d mips=%d dx10=%d dxgi=%u fourcc=%.4s fmt=%d", W, H, mips, dx10, dxgi, (const char*)hdr + 84, f);
    free(hdr);
    if (f == F_NONE || W < 1 || H < 1 || W > 16384 || H > 16384 || mips > 16) return NULL;
    uint64_t base = 0xC0 + 128 + (dx10 ? 20 : 0);
    if (u0 < 0) u0 = 0;
    if (v0 < 0) v0 = 0;
    if (u1 > 1) u1 = 1;
    if (v1 > 1) v1 = 1;
    if (!(u1 > u0 && v1 > v0)) return NULL;
    /* the smallest level that keeps the region at least min_px wide and tall */
    int level = 0;
    uint64_t offset = 0;
    for (int L = 0; L + 1 < mips; L++)
    {
        int nw = W >> (L + 1), nh = H >> (L + 1);
        if (nw < 1) nw = 1;
        if (nh < 1) nh = 1;
        if ((u1 - u0) * nw < min_px || (v1 - v0) * nh < min_px) break;
        int cw = W >> L, ch = H >> L;
        offset += LevelSize(cw < 1 ? 1 : cw, ch < 1 ? 1 : ch, block, bpp);
        level = L + 1;
    }
    int lw = W >> level, lh = H >> level;
    if (lw < 1) lw = 1;
    if (lh < 1) lh = 1;
    int x0 = (int)(u0 * lw), y0 = (int)(v0 * lh), x1 = (int)(u1 * lw + 0.999), y1 = (int)(v1 * lh + 0.999);
    if (x1 > lw) x1 = lw;
    if (y1 > lh) y1 = lh;
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    int rw = x1 - x0, rh = y1 - y0;
    uint8_t* out = (uint8_t*)calloc((size_t)rw * (size_t)rh, 4);
    if (!out) return NULL;
    *channels = (f == F_BC4 || f == F_R8 || f == F_A8) ? 1 : f == F_BC5 ? 2 : 4;
    *alpha = f == F_BC2 || f == F_BC3 || f == F_BC7 || f == F_RGBA8 || f == F_BGRA8 || f == F_A8 || f == F_BC1;
    if (block)
    {
        int bw = (lw + 3) / 4;
        int by0 = y0 / 4, by1 = (y1 + 3) / 4, bx0 = x0 / 4, bx1 = (x1 + 3) / 4;
        /* only the block rows the region covers */
        size_t rowBytes = (size_t)bw * (size_t)block;
        size_t n = rowBytes * (size_t)(by1 - by0);
        uint8_t* data = PixelBytes(e, base, offset + rowBytes * (size_t)by0, n);
        if (!data) { free(out); return NULL; }
        uint8_t px[4 * 4 * 4];
        for (int by = by0; by < by1; by++)
            for (int bx = bx0; bx < bx1; bx++)
            {
                const uint8_t* b = data + rowBytes * (size_t)(by - by0) + (size_t)bx * (size_t)block;
                memset(px, 0, sizeof px);
                switch (f)
                {
                case F_BC1: bcdec_bc1(b, px, 16); break;
                case F_BC2: bcdec_bc2(b, px, 16); break;
                case F_BC3: bcdec_bc3(b, px, 16); break;
                case F_BC7: bcdec_bc7(b, px, 16); break;
                case F_BC4:
                {
                    uint8_t r[16];
                    bcdec_bc4(b, r, 4);
                    for (int i = 0; i < 16; i++) px[i * 4] = r[i], px[i * 4 + 3] = 255;
                    break;
                }
                case F_BC5:
                {
                    uint8_t rg[32];
                    bcdec_bc5(b, rg, 8);
                    for (int i = 0; i < 16; i++) px[i * 4] = rg[i * 2], px[i * 4 + 1] = rg[i * 2 + 1], px[i * 4 + 3] = 255;
                    break;
                }
                default: break;
                }
                for (int yy = 0; yy < 4; yy++)
                {
                    int y = by * 4 + yy;
                    if (y < y0 || y >= y1) continue;
                    for (int xx = 0; xx < 4; xx++)
                    {
                        int x = bx * 4 + xx;
                        if (x < x0 || x >= x1) continue;
                        memcpy(out + ((size_t)(y - y0) * (size_t)rw + (size_t)(x - x0)) * 4, px + (yy * 4 + xx) * 4, 4);
                    }
                }
            }
        free(data);
    }
    else
    {
        size_t row = (size_t)lw * (size_t)bpp;
        uint8_t* data = PixelBytes(e, base, offset + row * (size_t)y0, row * (size_t)rh);
        if (!data) { free(out); return NULL; }
        for (int y = 0; y < rh; y++)
            for (int x = 0; x < rw; x++)
            {
                const uint8_t* s = data + row * (size_t)y + (size_t)(x0 + x) * (size_t)bpp;
                uint8_t* d = out + ((size_t)y * (size_t)rw + (size_t)x) * 4;
                switch (f)
                {
                case F_RGBA8: memcpy(d, s, 4); break;
                case F_BGRA8: d[0] = s[2], d[1] = s[1], d[2] = s[0], d[3] = s[3]; break;
                case F_BGRX8: d[0] = s[2], d[1] = s[1], d[2] = s[0], d[3] = 255; break;
                case F_R8: d[0] = s[0], d[3] = 255; break;
                case F_A8: d[0] = d[1] = d[2] = 255, d[3] = s[0]; break;
                default: break;
                }
            }
        free(data);
    }
    *ow = rw, *oh = rh;
    return out;
}
