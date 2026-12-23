/* One Truest Flag (cookie.one-truest-flag) 1.1.2-cookie.1: native HellForge port of fooguwu's Lua mod v1.1.2.
 *
 * The One True Flag buffs every Helldiver near it who runs this mod, whoever carries or planted it:
 *   Charging (35 m of a bearer, 1.6 s linger): Unflinching, Peak Physique (melee +80%, ergonomics +30), Servo-Assisted
 *     (throw +30%), Siege-Ready (primary reload +30%), Gunslinger (sidearm reload +30%), Oxygenator (+10% speed,
 *     slides), stamina drain -30% / recovery +30%.
 *   Holding ground (25 m of a planted flag): Democracy Protects, Rock Solid (x0.7), Concussive Padding Reinforced
 *     (half explosive damage, +0.6 armor), impact -30%, crouch/prone recoil -30%; Adreno's revive only with OTF_REVIVE.
 * How: every passive record of the passive manager ([game.dll+0x33264F8]+0x20) gets its modifier and stat arrays
 * replaced by copies with the buff rows on top (folded into rows of the same id), and put back when the buffs end.
 * Other mods' changes to a passive are kept as its new base. Same game.dll globals and layouts as the Lua (build
 * 25480438), same checks: the passive table must agree with the game's own id -> index map before anything is written,
 * every write goes to private data pages only and is read back.
 *
 * Differences from the Lua (bug fixes / HellForge):
 *   - Runs on HellForge's game-thread tick (before the game's update) instead of a Lua update hook.
 *   - Revive (armor slot -> Adreno 19) is off by default (config.h says why).
 *   - Buffs end and passives are put back at mission end and at session end, not only at the game's Lua shutdown.
 *   - The "is this my Helldiver" cache is cleared when a Helldiver leaves the roster (entity ids are reused).
 *   - With no Helldiver of yours, a borrowed armor slot is forgotten (its record is gone) instead of kept forever.
 *   - Replaced arrays are never freed while a record could still point at them (the Lua's GC could free them). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "hellforge_mod.h"
#include "config.h"

#define VERSION "1.1.2-cookie.1"

/* ---- game.dll globals and layouts (build 25480438; the Lua's G table) ---------------------------------------------- */
#define G_AVATARS 0x3326D20u
#define G_AVATAR_MAP 0xF8u
#define G_ENTITIES 0x346BF98u
#define G_ENTITY_MAP 0xF1AEB0u
#define G_ENTITY_RECORDS 0xF32F18u
#define G_NETWORK_MAP 0xF22EC8u
#define G_ENGINE 0x3326308u
#define G_NETWORK 0x347CEF0u
#define G_LOCAL_PEER 0xB398u
#define G_WIELDER 0x3326420u
#define G_WIELDER_MAP 0x30u
#define G_WIELDER_RECORDS 0x60u
#define G_WIELDER_RECORD 0x1D0u
#define G_MOUNTS 5
#define G_MOUNT_SIZE 0x50u
#define G_MELEE 0x3326B78u
#define G_MELEE_MAP 0x18u
#define G_MELEE_RECORDS 0x30u
#define G_ABILITIES 0x3326640u
#define G_ABILITY_MAP 0x18u
#define G_ABILITY_RECORDS 0x38u
#define G_ABILITY_RECORD 0xE0u
#define G_POSITIONS 0x3326440u
#define G_POSITION_MAP 0x28u
#define G_POSITION_RECORDS 0x48u
#define G_POSITION_RECORD 0x3Cu
#define G_PLAYERS 0x33264F8u
#define G_PASSIVES 0x20u
#define G_PASSIVE_COUNT 0x28u
#define G_PASSIVE_INDEX 0x30u
#define G_PLAYER_MAP 0x930u
#define G_PLAYER_LIST 0x3326468u
#define G_LIST_COUNT 0x84u
#define G_LIST_NETS 0x3A8u
#define G_LIST_IDS 0xE8u
#define G_STAMINA 0x547854u
#define G_STAMINA_RECORD 0x78u
#define G_ARMOR_SLOT 0x9A8u
#define G_HELMET_SLOT 0x9A4u

#define FLAG_KEY 0xB0F1B354BA1D38D8ull /* melee_flag: the key of the flag's MeleeWeaponComponentData */
#define INTERACT 93u
#define ADRENO 19u
#define WATCH_EVERY 0.25
#define ROSTER_EVERY 2.0
#define ASK_AGAIN 2.0
#define RECHECK_EVERY 5.0
#define MOD_SIZE 16u
#define STAT_SIZE 12u
#define MAX_ROWS 1024u

static const HfApi* hf;
static HfMod* g_mod;
static uintptr_t g_base;
static double g_elapsed;
static int g_stopped;

static void Log(const char* fmt, ...)
{
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    hf->log(g_mod, "[%7.1fs] %s", g_elapsed, text);
}

static void Status(const char* text)
{
    static char last[192];
    if (strcmp(last, text) == 0) return;
    snprintf(last, sizeof last, "%s", text);
    Log("%s", text);
    if (hf->size >= offsetof(HfApi, set_status) + sizeof(void*)) hf->set_status(g_mod, text);
}

/* ---- reads and guarded writes ------------------------------------------------------------------------------------- */
static int Plausible(uintptr_t p) { return p >= 0x10000 && p < 0x7FFFFFFF0000ull && (p & 3) == 0; }
static int Finite(uint32_t bits) { return (bits & 0x7F800000u) != 0x7F800000u; }
static int Rd(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && hf->read(a, out, n) == 0; }
static int RdU32(uintptr_t a, uint32_t* v) { return Rd(a, v, 4); }
static int RdPtr(uintptr_t a, uintptr_t* v) { uint64_t x = 0; if (!Rd(a, &x, 8)) return 0; *v = (uintptr_t)x; return 1; }

/* Private committed data only (not an image, not a guard page), read-write or read-only (the Lua's rule). */
static int DataPage(uintptr_t a, size_t n)
{
    MEMORY_BASIC_INFORMATION mi;
    if (VirtualQuery((const void*)a, &mi, sizeof mi) == 0) return 0;
    uintptr_t base = (uintptr_t)mi.BaseAddress;
    return mi.State == MEM_COMMIT && mi.Type == MEM_PRIVATE && !(mi.Protect & PAGE_GUARD) &&
        (mi.Protect == PAGE_READWRITE || mi.Protect == PAGE_READONLY) && a + n <= base + mi.RegionSize;
}
static int Wr(uintptr_t a, const void* data, size_t n)
{
    uint8_t back[32];
    if (n > sizeof back || !DataPage(a, n) || hf->write(a, data, n) != 0) return 0;
    return Rd(a, back, n) && memcmp(back, data, n) == 0;
}
/* Executable code of a loaded module (checked before every call into the game). */
static int CodePage(uintptr_t a)
{
    MEMORY_BASIC_INFORMATION mi;
    return a && VirtualQuery((const void*)a, &mi, sizeof mi) != 0 && mi.State == MEM_COMMIT && mi.Type == MEM_IMAGE &&
        (mi.Protect & 0xF0) != 0;
}

/* An engine map {slots, capacity, empty key, multiplier}: key at (key * multiplier + i) & (capacity - 1). */
static int MapGet(uintptr_t at, uint32_t key, uint32_t* value)
{
    uint32_t head[5];
    if (!at || !Rd(at, head, sizeof head)) return 0;
    uintptr_t slots = (uintptr_t)head[0] | ((uintptr_t)head[1] << 32);
    uint32_t capacity = head[2], empty = head[3], multiplier = head[4];
    if (capacity == 0 || capacity > 1048576u || (capacity & (capacity - 1)) || !Plausible(slots)) return 0;
    uint32_t start = (uint32_t)((uint64_t)key * multiplier);
    for (uint32_t i = 0; i < capacity; i++)
    {
        uint32_t pair[2];
        if (!Rd(slots + (uintptr_t)((start + i) & (capacity - 1)) * 8, pair, 8)) return 0;
        if (pair[0] == key) { if (pair[1] == 0xFFFFFFFFu) return 0; *value = pair[1]; return 1; }
        if (pair[0] == empty) return 0;
    }
    return 0;
}
static uintptr_t Manager(uint32_t global)
{
    uintptr_t m = 0;
    return RdPtr(g_base + global, &m) && Plausible(m) ? m : 0;
}

/* Whether this machine owns `entity`'s network object (1; also when it has none), 0 not, -1 can't be told. */
typedef void* (*SessionFn)(void*);
typedef uint64_t (*OwnerFn)(void*, uint32_t);
static int OwnedHere(uint32_t entity)
{
    uintptr_t em = Manager(G_ENTITIES), engine = 0, sessions = 0, owners = 0, sfn = 0, ofn = 0, net = 0;
    uint32_t slot, network;
    uint64_t peer = 0;
    if (!em || !MapGet(em + G_ENTITY_MAP, entity, &slot) || !RdU32(em + G_ENTITY_RECORDS + (uintptr_t)slot * 24 + 0x10, &network)) return -1;
    if (network == 0x7FFF) return 1;
    if (!RdPtr(g_base + G_ENGINE, &engine) || !Plausible(engine) || !RdPtr(engine + 0x38, &sessions) || !Plausible(sessions) ||
        !RdPtr(engine + 0x40, &owners) || !Plausible(owners) || !RdPtr(sessions + 8, &sfn) || !CodePage(sfn) ||
        !RdPtr(owners + 0x160, &ofn) || !CodePage(ofn) || !RdPtr(g_base + G_NETWORK, &net) || !Plausible(net) ||
        !Rd(net + G_LOCAL_PEER, &peer, 8))
        return -1;
    void* session = ((SessionFn)sfn)((void*)engine);
    return ((OwnerFn)ofn)(session, network) == peer;
}

static int MountsOf(uint32_t entity, uint32_t out[G_MOUNTS])
{
    uintptr_t m = Manager(G_WIELDER), records = 0;
    uint32_t index;
    if (!m || !MapGet(m + G_WIELDER_MAP, entity, &index) || !RdPtr(m + G_WIELDER_RECORDS, &records) || !Plausible(records)) return 0;
    uint8_t buf[G_MOUNTS * G_MOUNT_SIZE];
    if (!Rd(records + (uintptr_t)index * G_WIELDER_RECORD, buf, sizeof buf)) return 0;
    for (int n = 0; n < G_MOUNTS; n++) memcpy(&out[n], buf + (unsigned)n * G_MOUNT_SIZE, 4);
    return 1;
}
static int PositionOf(uint32_t entity, float out[3])
{
    uintptr_t m = Manager(G_POSITIONS), records = 0;
    uint32_t index, bits[3];
    if (!m || !MapGet(m + G_POSITION_MAP, entity, &index) || !RdPtr(m + G_POSITION_RECORDS, &records) ||
        !Rd(records + (uintptr_t)index * G_POSITION_RECORD, bits, 12) || !Finite(bits[0]) || !Finite(bits[1]) || !Finite(bits[2]))
        return 0;
    memcpy(out, bits, 12);
    return 1;
}
static int AbilityOf(uint32_t entity, uint32_t* id, int* active)
{
    uintptr_t m = Manager(G_ABILITIES), records = 0;
    uint32_t index;
    uint8_t buf[0x14];
    if (!m || !MapGet(m + G_ABILITY_MAP, entity, &index) || !RdPtr(m + G_ABILITY_RECORDS, &records) ||
        !Rd(records + (uintptr_t)index * G_ABILITY_RECORD, buf, sizeof buf))
        return 0;
    memcpy(id, buf, 4);
    *active = buf[0x10] != 0;
    return 1;
}
/* 0 not a melee weapon, 1 a melee weapon, 2 a One True Flag. */
static int MeleeKind(uint32_t entity)
{
    uintptr_t m = Manager(G_MELEE), records = 0, record = 0;
    uint32_t index;
    uint64_t key[2];
    if (!m || !MapGet(m + G_MELEE_MAP, entity, &index)) return 0;
    if (!RdPtr(m + G_MELEE_RECORDS, &records) || !Plausible(records) || !RdPtr(records + (uintptr_t)index * 8, &record) ||
        !Plausible(record) || !Rd(record, key, 16))
        return 1;
    return key[0] == FLAG_KEY ? 2 : 1;
}
static float Dist(const float a[3], const float b[3])
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

/* ---- byte buffers ------------------------------------------------------------------------------------------------- */
typedef struct { uint8_t* p; size_t n, cap; } Buf;
static void BufAdd(Buf* b, const void* data, size_t n)
{
    if (b->n + n > b->cap)
    {
        size_t cap = b->cap ? b->cap : 256;
        while (cap < b->n + n) cap *= 2;
        uint8_t* p = (uint8_t*)realloc(b->p, cap);
        if (!p) abort();
        b->p = p; b->cap = cap;
    }
    if (n) memcpy(b->p + b->n, data, n);
    b->n += n;
}
static void BufSet(Buf* b, const void* data, size_t n) { b->n = 0; BufAdd(b, data, n); }
static int BufEq(const Buf* b, const uint8_t* p, size_t n) { return b->n == n && (n == 0 || memcmp(b->p, p, n) == 0); }

static uint32_t RowId(const uint8_t* row) { uint32_t v; memcpy(&v, row, 4); return v; }
static uint32_t RowKind(const uint8_t* row, uint32_t size) { uint32_t v; if (size == STAT_SIZE) return 2; memcpy(&v, row + 4, 4); return v; }
static int NoStack(uint32_t id) { return id == 0x21A7BA64u; } /* a second radar interval would scan half as often */
static int AdrenoLeftOut(uint32_t id) { return id == 0x4BDF39C4u || id == 0x8933E7F4u || id == 0x93EB16A7u; }

/* Folds `extra` into `row` (same id and kind): multipliers multiply, added values add (stat rows' +4 too), a set value
 * takes extra's. The row keeps its text hash. */
static void Fold(uint8_t* row, const uint8_t* extra, uint32_t size)
{
    float v, e, v1, e1;
    memcpy(&v, row + 8, 4); memcpy(&e, extra + 8, 4);
    uint32_t kind = RowKind(row, size);
    if (kind == 2) v *= e; else if (kind == 1 || kind == 3) v += e; else v = e;
    memcpy(row + 8, &v, 4);
    if (size == STAT_SIZE) { memcpy(&v1, row + 4, 4); memcpy(&e1, extra + 4, 4); v1 += e1; memcpy(row + 4, &v1, 4); }
}
/* `own` with `buffs` on top: a buff whose id `own` has (same kind) is folded into its first row, unless it doesn't
 * stack; the others go first. Every other row of `own` stays as it was, in order. */
static void Layered(Buf* out, const Buf* buffs, const uint8_t* own, size_t ownBytes, uint32_t size)
{
    static Buf rows;
    BufSet(&rows, own, ownBytes);
    size_t nrows = ownBytes / size;
    out->n = 0;
    for (size_t b = 0; b + size <= buffs->n; b += size)
    {
        const uint8_t* buff = buffs->p + b;
        size_t i = 0;
        while (i < nrows && RowId(rows.p + i * size) != RowId(buff)) i++;
        if (i == nrows) BufAdd(out, buff, size);
        else if (!(size == MOD_SIZE && NoStack(RowId(buff))) && RowKind(rows.p + i * size, size) == RowKind(buff, size))
            Fold(rows.p + i * size, buff, size);
    }
    BufAdd(out, rows.p, rows.n);
}
static void Silent(Buf* out, const uint8_t* mods, size_t bytes) /* no text hash (the armory's description can't overflow) */
{
    out->n = 0;
    for (size_t o = 0; o + MOD_SIZE <= bytes; o += MOD_SIZE)
    {
        uint8_t row[MOD_SIZE];
        memcpy(row, mods + o, 12);
        memset(row + 12, 0, 4);
        BufAdd(out, row, MOD_SIZE);
    }
}

/* ---- the buffs ---------------------------------------------------------------------------------------------------- */
typedef struct { uint32_t id, kind; float value; } ModRow;
static const ModRow kCharging[] = {
    {0x73734D67u, 0, 0.0f}, {0xAFAE3B47u, 1, 0.5f}, {0x21A7BA64u, 3, 2.0f}, {0x2559B40Du, 2, 1.8f}, {0xC8CCB6FAu, 1, 30.0f},
    {0x0DFF0E42u, 0, 1.0f}, {0x26C969A1u, 2, 1.3f}, {0xCC530B21u, 2, 1.3f}, {0xB4F88129u, 2, 1.3f}, {0xCD79A687u, 2, 1.1f},
    {0xF6D67313u, 2, 1.1f}, {0x6938BD56u, 0, 0.0f},
};
static const struct { uint32_t stat; float value; } kChargingStats[] = {{11, 0.05f}, {13, 1.3f}, {15, 1.3f}};
static const ModRow kHolding[] = {
    {0xCB814D05u, 2, 1.5f}, {0xA68930C2u, 2, 0.0f}, {0x11A3C04Cu, 2, 0.7f}, {0x1F98D152u, 2, 0.5f}, {0xAFAE3B47u, 1, 0.6f},
    {0x25A59469u, 2, 0.7f}, {0xC36935A9u, 2, 0.7f},
};

/* ---- passives ----------------------------------------------------------------------------------------------------- */
typedef struct
{
    uintptr_t address;
    uint32_t id;
    int64_t base[4];   /* modifier pointer, count, stat pointer, count: the game's or another mod's */
    Buf mods, stats;   /* copies of the base arrays */
    int hasWrote;
    int64_t wrote[4];
    Buf key;           /* the arrays last built for it */
    int hasTarget;
    int64_t target[4];
    void* bufs[2];     /* arrays it points at now (ours) */
    void* retired[2];  /* the ones before: freed at the next change, unless the record still points at them */
    int seen;
} Passive;
#define MAX_PASSIVES 512
static Passive g_pass[MAX_PASSIVES];
static int g_npass;
static int g_byId[256];   /* index + 1 */

typedef struct { uint32_t id; int64_t d[4]; } Desc;
static int Descriptors(uintptr_t address, Desc* out)
{
    uint8_t rec[48];
    int64_t q[6];
    if (!Rd(address, rec, sizeof rec)) return 0;
    memcpy(q, rec, sizeof q);
    memcpy(&out->id, rec, 4);
    if (out->id > 255 || q[3] < 0 || q[3] > (int64_t)MAX_ROWS || q[5] < 0 || q[5] > (int64_t)MAX_ROWS) return 0;
    out->d[0] = q[2]; out->d[1] = q[3]; out->d[2] = q[4]; out->d[3] = q[5];
    return 1;
}
static int Same(const int64_t a[4], const int64_t b[4]) { return memcmp(a, b, 32) == 0; }
/* One of its arrays (now) is neither its base nor what we wrote: another mod's. */
static int Foreign(const Desc* now, const Passive* p)
{
    for (int k = 0; k < 4; k += 2)
    {
        int base = now->d[k] == p->base[k] && now->d[k + 1] == p->base[k + 1];
        int ours = p->hasWrote && now->d[k] == p->wrote[k] && now->d[k + 1] == p->wrote[k + 1];
        if (!base && !ours) return 1;
    }
    return 0;
}
static int ReadArray(int64_t ptr, int64_t count, uint32_t size, Buf* out)
{
    out->n = 0;
    if (count == 0) return 1;
    size_t bytes = (size_t)count * size;
    if (count < 0 || count > (int64_t)MAX_ROWS || !Plausible((uintptr_t)ptr)) return 0;
    uint8_t* tmp = (uint8_t*)malloc(bytes);
    if (!tmp) return 0;
    int ok = Rd((uintptr_t)ptr, tmp, bytes);
    if (ok) BufSet(out, tmp, bytes);
    free(tmp);
    return ok;
}

static int g_passivesFound, g_dirty, g_managerNote;
static double g_nextRefresh;

/* Re-reads the passive manager: new records are added; a record whose arrays another mod replaced (not with ours)
 * gets them as its new base. Returns whether any passives are known; *changed when the set changed. */
static int RefreshPassives(int* changed)
{
    uintptr_t m = Manager(G_PLAYERS), array = 0;
    uint32_t count = 0;
    static uint32_t idMap[256];
    static uint64_t pointers[512];
    *changed = 0;
    if (!m || !RdU32(m + G_PASSIVE_COUNT, &count) || !RdPtr(m + G_PASSIVES, &array)) return 0;
    if (count == 0 || count > 512 || !Plausible(array) || !Rd(array, pointers, count * 8) || !Rd(m + G_PASSIVE_INDEX, idMap, sizeof idMap)) return 0;
    static Desc now[512];
    static int ok[512];
    uint32_t valid = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        ok[i] = Plausible((uintptr_t)pointers[i]) && Descriptors((uintptr_t)pointers[i], &now[i]) && idMap[now[i].id] == i;
        valid += (uint32_t)ok[i];
    }
    if (valid < (count / 2 > 16 ? count / 2 : 16))
    {
        if (!g_managerNote) { g_managerNote = 1; Log("the passive manager does not match (%u of %u records check out; game update?): left alone", valid, count); }
        return 0;
    }
    for (int j = 0; j < g_npass; j++) g_pass[j].seen = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        if (!ok[i]) continue;
        uintptr_t address = (uintptr_t)pointers[i];
        int j = 0;
        while (j < g_npass && g_pass[j].address != address) j++;
        Passive* p = j < g_npass ? &g_pass[j] : NULL;
        if (p) p->seen = 1;
        if (p && !Foreign(&now[i], p)) continue;
        /* per array: still ours or unchanged -> keep its base; else another mod's -> its new base */
        int64_t base[4];
        Buf arrays[2] = {{0}, {0}};
        int good = 1;
        for (int a = 0; a < 2; a++)
        {
            int k = a * 2;
            uint32_t size = a == 0 ? MOD_SIZE : STAT_SIZE;
            int ours = p && p->hasWrote && now[i].d[k] == p->wrote[k] && now[i].d[k + 1] == p->wrote[k + 1];
            int unchanged = p && now[i].d[k] == p->base[k] && now[i].d[k + 1] == p->base[k + 1];
            if (ours || unchanged)
            {
                base[k] = p->base[k]; base[k + 1] = p->base[k + 1];
                const Buf* src = a == 0 ? &p->mods : &p->stats;
                BufSet(&arrays[a], src->p, src->n);
            }
            else
            {
                base[k] = now[i].d[k]; base[k + 1] = now[i].d[k + 1];
                good = good && ReadArray(now[i].d[k], now[i].d[k + 1], size, &arrays[a]);
            }
        }
        if (!good) { free(arrays[0].p); free(arrays[1].p); continue; }
        if (!p)
        {
            if (g_npass >= MAX_PASSIVES) { free(arrays[0].p); free(arrays[1].p); continue; }
            p = &g_pass[g_npass++];
            memset(p, 0, sizeof *p);
            p->address = address;
            p->seen = 1;
        }
        else Log("passive %u was changed by another mod: building on it", now[i].id);
        p->id = now[i].id;
        memcpy(p->base, base, sizeof base);
        /* a base that is one of our own arrays (another mod changed only a count on it) is never freed */
        for (int r = 0; r < 2; r++)
            for (int k = 0; k < 4; k += 2)
            {
                if (p->bufs[r] && (int64_t)(uintptr_t)p->bufs[r] == base[k]) p->bufs[r] = NULL;
                if (p->retired[r] && (int64_t)(uintptr_t)p->retired[r] == base[k]) p->retired[r] = NULL;
            }
        free(p->mods.p); free(p->stats.p);
        p->mods = arrays[0]; p->stats = arrays[1];
        p->hasTarget = 0; p->key.n = 0;   /* our arrays (bufs) stay allocated: a record may still point at them */
        *changed = 1;
    }
    for (int j = 0; j < g_npass; )
    {
        if (g_pass[j].seen) { j++; continue; }
        free(g_pass[j].mods.p); free(g_pass[j].stats.p); free(g_pass[j].key.p); /* bufs leak on purpose */
        g_pass[j] = g_pass[--g_npass];
        *changed = 1;
    }
    if (*changed)
    {
        memset(g_byId, 0, sizeof g_byId);
        for (int j = 0; j < g_npass; j++) if (!g_byId[g_pass[j].id]) g_byId[g_pass[j].id] = j + 1;
    }
    return g_npass > 0;
}

/* ---- the state ---------------------------------------------------------------------------------------------------- */
static int g_charging, g_holding;
static uint32_t g_player;           /* your Helldiver, or 0 */
static uint32_t g_helmet, g_armor, g_borrowed;
static Buf g_applied;               /* the signature last applied */

static void BuffRows(Buf* mods, Buf* stats)
{
    mods->n = 0; stats->n = 0;
    for (int which = 0; which < 2; which++)
    {
        if (!(which == 0 ? g_charging : g_holding)) continue;
        const ModRow* rows = which == 0 ? kCharging : kHolding;
        size_t n = which == 0 ? sizeof kCharging / sizeof kCharging[0] : sizeof kHolding / sizeof kHolding[0];
        for (size_t r = 0; r < n; r++)
        {
            uint8_t row[MOD_SIZE] = {0};
            memcpy(row, &rows[r].id, 4); memcpy(row + 4, &rows[r].kind, 4); memcpy(row + 8, &rows[r].value, 4);
            size_t i = 0, count = mods->n / MOD_SIZE;
            while (i < count && RowId(mods->p + i * MOD_SIZE) != rows[r].id) i++;
            if (i == count) BufAdd(mods, row, MOD_SIZE);
            else if (RowKind(mods->p + i * MOD_SIZE, MOD_SIZE) == rows[r].kind) Fold(mods->p + i * MOD_SIZE, row, MOD_SIZE);
        }
        if (which == 0)
            for (size_t r = 0; r < sizeof kChargingStats / sizeof kChargingStats[0]; r++)
            {
                uint8_t row[STAT_SIZE] = {0};
                memcpy(row, &kChargingStats[r].stat, 4); memcpy(row + 8, &kChargingStats[r].value, 4);
                BufAdd(stats, row, STAT_SIZE);
            }
    }
    /* your helmet passive's rows of the same ids folded in (the game reads the armor's first, so a buff row there would
     * hide the helmet's) */
    if (g_helmet && g_helmet != g_armor && g_helmet < 256 && g_byId[g_helmet] && mods->n)
    {
        const Passive* h = &g_pass[g_byId[g_helmet] - 1];
        for (size_t i = 0; i + MOD_SIZE <= mods->n; i += MOD_SIZE)
        {
            uint8_t* row = mods->p + i;
            for (size_t o = 0; o + MOD_SIZE <= h->mods.n; o += MOD_SIZE)
                if (RowId(h->mods.p + o) == RowId(row))
                {
                    if (!NoStack(RowId(row)) && RowKind(h->mods.p + o, MOD_SIZE) == RowKind(row, MOD_SIZE)) Fold(row, h->mods.p + o, MOD_SIZE);
                    break;
                }
        }
    }
}

static int WriteDescriptors(Passive* p, const int64_t v[4])
{
    if (!Wr(p->address + 16, v, 16) || !Wr(p->address + 32, v + 2, 16)) return 0;
    Desc now;
    return Descriptors(p->address, &now) && Same(now.d, v);
}
static void* NewArray(const Buf* b)
{
    if (b->n == 0) return NULL;
    void* p = malloc(b->n);
    if (p) memcpy(p, b->p, b->n);
    return p;
}

/* Every record: its base with the buffs on top (Adreno's also carries your armor passive while the revive is granted).
 * A record with nothing to add gets its base back. Arrays are rebuilt only when their content changes. */
static void ApplyPassives(int force)
{
    static Buf mods, stats, sig, silentMods, ownMods, ownStats, m, s, key;
    BuffRows(&mods, &stats);
    sig.n = 0;
    BufAdd(&sig, mods.p, mods.n); BufAdd(&sig, "|", 1); BufAdd(&sig, stats.p, stats.n);
    BufAdd(&sig, &g_borrowed, 4); BufAdd(&sig, &g_helmet, 4);
    if (!force && !g_dirty && BufEq(&g_applied, sig.p, sig.n)) return;
    Silent(&silentMods, mods.p, mods.n);
    int failed = 0, conflicts = 0;
    for (int j = 0; j < g_npass; j++)
    {
        Passive* p = &g_pass[j];
        const Passive* borrowed = p->id == ADRENO && g_borrowed && g_borrowed < 256 && g_byId[g_borrowed] ? &g_pass[g_byId[g_borrowed] - 1] : NULL;
        if (borrowed)
        {
            Silent(&ownMods, borrowed->mods.p, borrowed->mods.n);
            for (size_t o = 0; o + MOD_SIZE <= p->mods.n; o += MOD_SIZE)
                if (!AdrenoLeftOut(RowId(p->mods.p + o))) BufAdd(&ownMods, p->mods.p + o, MOD_SIZE);
            BufSet(&ownStats, borrowed->stats.p, borrowed->stats.n);
            BufAdd(&ownStats, p->stats.p, p->stats.n);
        }
        else { BufSet(&ownMods, p->mods.p, p->mods.n); BufSet(&ownStats, p->stats.p, p->stats.n); }
        Layered(&m, &silentMods, ownMods.p, ownMods.n, MOD_SIZE);
        Layered(&s, &stats, ownStats.p, ownStats.n, STAT_SIZE);
        key.n = 0; BufAdd(&key, m.p, m.n); BufAdd(&key, "|", 1); BufAdd(&key, s.p, s.n);
        int64_t target[4];
        int mSame = BufEq(&m, p->mods.p, p->mods.n), sSame = BufEq(&s, p->stats.p, p->stats.n);
        if (mSame && sSame) memcpy(target, p->base, sizeof target);
        else if (p->hasTarget && BufEq(&p->key, key.p, key.n)) memcpy(target, p->target, sizeof target);
        else
        {
            void* nm = mSame ? NULL : NewArray(&m);
            void* ns = sSame ? NULL : NewArray(&s);
            if ((!mSame && m.n && !nm) || (!sSame && s.n && !ns)) { free(nm); free(ns); failed++; continue; }
            target[0] = mSame ? p->base[0] : (int64_t)(uintptr_t)nm; target[1] = (int64_t)(m.n / MOD_SIZE);
            target[2] = sSame ? p->base[2] : (int64_t)(uintptr_t)ns; target[3] = (int64_t)(s.n / STAT_SIZE);
            /* the arrays two changes back: freed only if the record no longer points at them (else kept for good) */
            Desc cur;
            int haveCur = Descriptors(p->address, &cur);
            for (int r = 0; r < 2; r++)
            {
                void* old = p->retired[r];
                if (old && haveCur && cur.d[0] != (int64_t)(uintptr_t)old && cur.d[2] != (int64_t)(uintptr_t)old) free(old);
                p->retired[r] = p->bufs[r];
            }
            p->bufs[0] = nm; p->bufs[1] = ns;
            BufSet(&p->key, key.p, key.n);
            memcpy(p->target, target, sizeof target);
            p->hasTarget = 1;
        }
        Desc now;
        int have = Descriptors(p->address, &now);
        if (have && Same(now.d, target)) { p->hasWrote = !Same(target, p->base); if (p->hasWrote) memcpy(p->wrote, target, 32); }
        else if (have && Foreign(&now, p)) conflicts++;   /* another mod got there since the last refresh: build on it next */
        else if (WriteDescriptors(p, target)) { p->hasWrote = !Same(target, p->base); if (p->hasWrote) memcpy(p->wrote, target, 32); }
        else failed++;
    }
    BufSet(&g_applied, sig.p, sig.n);
    g_dirty = failed + conflicts > 0;
    if (failed) Log("%d passive records could not be written", failed);
}

/* ---- Helldivers and flags ----------------------------------------------------------------------------------------- */
#define MAX_AV 64
#define MAX_FLAGS 32
#define MAX_KINDS 256
static uint32_t g_roster[MAX_AV];
static int g_nroster;
static double g_nextRoster, g_nextWatch, g_nextGone, g_nextPlayer, g_staminaIndexAt;
static struct { uint32_t entity; int owned; double askAt; } g_owned[MAX_AV];
static int g_nowned;
static struct { uint32_t entity; int kind; } g_kinds[MAX_KINDS];
static int g_nkinds;
static struct { uint32_t entity; int have; float pos[3]; } g_pos[MAX_AV];
static int g_npos;
static struct { uint32_t entity; double time; int have; float pos[3]; } g_plant[MAX_AV];
static int g_nplant;
enum { F_NONE, F_BEARER, F_PLANTED, F_LEFT, F_CARRIED };
typedef struct { uint32_t flag; int mode; uint32_t who; float at[3]; double left; } Flag;
static Flag g_flags[MAX_FLAGS];
static int g_nflags;
static struct { uint32_t flag, entity; } g_pickups[MAX_FLAGS];
static int g_npickups;

static Flag* FindFlag(uint32_t flag) { for (int i = 0; i < g_nflags; i++) if (g_flags[i].flag == flag) return &g_flags[i]; return NULL; }
static const float* PosOf(uint32_t entity) { for (int i = 0; i < g_npos; i++) if (g_pos[i].entity == entity && g_pos[i].have) return g_pos[i].pos; return NULL; }
static int Kind(uint32_t entity)
{
    for (int i = 0; i < g_nkinds; i++) if (g_kinds[i].entity == entity) return g_kinds[i].kind;
    int k = MeleeKind(entity);
    if (g_nkinds < MAX_KINDS) { g_kinds[g_nkinds].entity = entity; g_kinds[g_nkinds].kind = k; g_nkinds++; }
    return k;
}
static void ForgetKind(uint32_t entity)
{
    for (int i = 0; i < g_nkinds; i++) if (g_kinds[i].entity == entity) { g_kinds[i] = g_kinds[--g_nkinds]; return; }
}

static int ReadRoster(void)
{
    uintptr_t m = Manager(G_AVATARS);
    uint32_t head[5];
    if (!m || !Rd(m + G_AVATAR_MAP, head, sizeof head)) return 0;
    uintptr_t slots = (uintptr_t)head[0] | ((uintptr_t)head[1] << 32);
    uint32_t capacity = head[2], empty = head[3];
    if (capacity == 0 || capacity > 65536 || (capacity & (capacity - 1)) || !Plausible(slots)) return 0;
    uint32_t* buf = (uint32_t*)malloc((size_t)capacity * 8);
    if (!buf) return 0;
    int ok = Rd(slots, buf, (size_t)capacity * 8);
    if (ok)
    {
        g_nroster = 0;
        for (uint32_t i = 0; i < capacity * 2 && g_nroster < MAX_AV; i += 2)
            if (buf[i] != empty && buf[i + 1] != 0xFFFFFFFFu) g_roster[g_nroster++] = buf[i];
    }
    free(buf);
    return ok;
}

static void UpdateRoster(void)
{
    if (g_elapsed >= g_nextRoster)
    {
        g_nextRoster = g_elapsed + ROSTER_EVERY;
        ReadRoster();
        g_nkinds = 0;
        /* forget ownership answers for Helldivers no longer in the roster (ids are reused) */
        for (int i = 0; i < g_nowned; )
        {
            int in = 0;
            for (int r = 0; r < g_nroster; r++) in |= g_roster[r] == g_owned[i].entity;
            if (in) i++; else g_owned[i] = g_owned[--g_nowned];
        }
    }
    uintptr_t m = Manager(G_AVATARS);
    uint32_t player = 0, live[MAX_AV], v;
    int nlive = 0;
    for (int r = 0; r < g_nroster; r++)
    {
        uint32_t e = g_roster[r];
        if (!m || !MapGet(m + G_AVATAR_MAP, e, &v)) continue;
        live[nlive++] = e;
        int i = 0;
        while (i < g_nowned && g_owned[i].entity != e) i++;
        if (i == g_nowned && g_nowned < MAX_AV) { g_owned[i].entity = e; g_owned[i].owned = -1; g_owned[i].askAt = 0; g_nowned++; }
        if (i < g_nowned)
        {
            if (g_owned[i].owned < 0 && g_elapsed >= g_owned[i].askAt) { g_owned[i].owned = OwnedHere(e); g_owned[i].askAt = g_elapsed + ASK_AGAIN; }
            if (g_owned[i].owned == 1) player = e;
        }
    }
    memcpy(g_roster, live, sizeof(uint32_t) * (size_t)nlive);
    g_nroster = nlive;
    if (player != g_player)
    {
        g_player = player; g_staminaIndexAt = 0;
        if (player) Log("your Helldiver: %X", player); else Log("no Helldiver of yours");
    }
}

/* Every frame while a flag is planted: a Helldiver near it interacting within PICKUP_RANGE picks it up. */
static void Pickups(void)
{
    int any = 0;
    for (int f = 0; f < g_nflags; f++) any |= g_flags[f].mode == F_PLANTED;
    if (!any) return;
    for (int r = 0; r < g_nroster; r++)
    {
        const float* last = PosOf(g_roster[r]);
        int close = 0;
        if (!last) continue;
        for (int f = 0; f < g_nflags; f++) if (g_flags[f].mode == F_PLANTED && Dist(last, g_flags[f].at) <= OTF_NEAR_FLAG) close = 1;
        if (!close) continue;
        uint32_t id; int active; float p[3];
        if (!AbilityOf(g_roster[r], &id, &active) || id != INTERACT || !active || !PositionOf(g_roster[r], p)) continue;
        for (int f = 0; f < g_nflags; f++)
            if (g_flags[f].mode == F_PLANTED && Dist(p, g_flags[f].at) <= OTF_PICKUP_RANGE)
            {
                int k = 0;
                while (k < g_npickups && g_pickups[k].flag != g_flags[f].flag) k++;
                if (k == g_npickups && g_npickups < MAX_FLAGS) g_npickups++;
                if (k < MAX_FLAGS) { g_pickups[k].flag = g_flags[f].flag; g_pickups[k].entity = g_roster[r]; }
            }
    }
}

static void SetBuffs(int charging, int holding)
{
    if (charging == g_charging && holding == g_holding) return;
    g_charging = charging; g_holding = holding;
    Log("buffs: %s", charging && holding ? "charging and holding ground" : charging ? "charging" : holding ? "holding ground" : "none");
}

static void Watch(void)
{
    if (g_elapsed < g_nextWatch) return;
    g_nextWatch = g_elapsed + WATCH_EVERY;
    UpdateRoster();
    struct { uint32_t flag, entity; } held[MAX_AV], carried[MAX_FLAGS + MAX_AV];
    int nheld = 0, ncarried = 0;
    for (int k = 0; k < g_npickups; k++) { carried[ncarried].flag = g_pickups[k].flag; carried[ncarried].entity = g_pickups[k].entity; ncarried++; }
    g_npickups = 0;
    g_npos = 0;
    for (int r = 0; r < g_nroster; r++)
    {
        uint32_t e = g_roster[r], mounts[G_MOUNTS] = {0};
        int haveMounts = MountsOf(e, mounts);
        for (int n = 1; haveMounts && n < G_MOUNTS; n++)
            if (mounts[n] && FindFlag(mounts[n]) && ncarried < MAX_FLAGS + MAX_AV) { carried[ncarried].flag = mounts[n]; carried[ncarried].entity = e; ncarried++; }
        g_pos[g_npos].entity = e;
        g_pos[g_npos].have = PositionOf(e, g_pos[g_npos].pos);
        g_npos++;
        uint32_t hand = haveMounts ? mounts[0] : 0;
        if (hand && Kind(hand) == 2)
        {
            held[nheld].flag = hand; held[nheld].entity = e; nheld++;
            uint32_t id; int active;
            if (AbilityOf(e, &id, &active) && (id == 20 || id == 21))
            {
                int i = 0;
                while (i < g_nplant && g_plant[i].entity != e) i++;
                if (i == g_nplant && g_nplant < MAX_AV) g_nplant++;
                if (i < MAX_AV)
                {
                    g_plant[i].entity = e; g_plant[i].time = g_elapsed;
                    g_plant[i].have = g_pos[g_npos - 1].have;
                    memcpy(g_plant[i].pos, g_pos[g_npos - 1].pos, 12);
                }
            }
        }
    }
    for (int h = 0; h < nheld; h++)
    {
        Flag* f = FindFlag(held[h].flag);
        if (!f || f->mode != F_BEARER || f->who != held[h].entity)
            Log("flag %X in the hands of %s%X", held[h].flag, held[h].entity == g_player ? "you, " : "", held[h].entity);
        if (!f && g_nflags < MAX_FLAGS) f = &g_flags[g_nflags++];
        if (f) { memset(f, 0, sizeof *f); f->flag = held[h].flag; f->mode = F_BEARER; f->who = held[h].entity; }
    }
    if (g_elapsed >= g_nextGone)
    {
        g_nextGone = g_elapsed + 1;
        for (int i = 0; i < g_nflags; )
        {
            int isHeld = 0;
            for (int h = 0; h < nheld; h++) isHeld |= held[h].flag == g_flags[i].flag;
            if (!isHeld) { ForgetKind(g_flags[i].flag); if (Kind(g_flags[i].flag) != 2) { Log("flag %X is gone", g_flags[i].flag); g_flags[i] = g_flags[--g_nflags]; continue; } }
            i++;
        }
    }
    for (int i = 0; i < g_nflags; i++)
    {
        Flag* f = &g_flags[i];
        uint32_t by = 0;
        for (int c = 0; c < ncarried; c++) if (carried[c].flag == f->flag) by = carried[c].entity;
        int isHeld = 0;
        for (int h = 0; h < nheld; h++) isHeld |= held[h].flag == f->flag;
        if (f->mode == F_PLANTED && by)
        {
            f->mode = F_CARRIED; f->who = by;
            Log("flag %X picked up by %X", f->flag, by);
        }
        else if (f->mode == F_BEARER && !isHeld)
        {
            int p = 0;
            while (p < g_nplant && g_plant[p].entity != f->who) p++;
            if (p < g_nplant && g_elapsed - g_plant[p].time <= OTF_PLANT_WINDOW && g_plant[p].have)
            {
                f->mode = F_PLANTED;
                memcpy(f->at, g_plant[p].pos, 12);
                Log("flag %X planted at (%.1f, %.1f, %.1f)", f->flag, f->at[0], f->at[1], f->at[2]);
            }
            else
            {
                f->mode = F_LEFT; f->left = g_elapsed;
                Log("flag %X put away or dropped by %X", f->flag, f->who);
            }
        }
    }
    /* in range? */
    const float* me = g_player ? PosOf(g_player) : NULL;
    int charging = 0, holding = 0;
    if (me)
        for (int i = 0; i < g_nflags; i++)
        {
            const Flag* f = &g_flags[i];
            uint32_t bearer = f->mode == F_BEARER ? f->who : (f->mode == F_LEFT && g_elapsed - f->left <= OTF_LINGER ? f->who : 0);
            const float* at = bearer ? (PosOf(bearer) ? PosOf(bearer) : (bearer == g_player ? me : NULL)) : NULL;
            if (at && Dist(me, at) <= OTF_CHARGE_RANGE) charging = 1;
            if (f->mode == F_PLANTED && Dist(me, f->at) <= OTF_HOLD_RANGE) holding = 1;
        }
    SetBuffs(charging, holding);
}

/* ---- your player record (passive slots) --------------------------------------------------------------------------- */
static uintptr_t YourPlayerRecord(uint32_t entity)
{
    uintptr_t list = 0, em = Manager(G_ENTITIES), pm = Manager(G_PLAYERS);
    uint32_t count = 0;
    if (!RdPtr(g_base + G_PLAYER_LIST, &list) || !Plausible(list) || !em || !pm || !RdU32(list + G_LIST_COUNT, &count) || count > 64) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t net, slot, e, id, index;
        uintptr_t player = 0;
        if (!RdU32(list + G_LIST_NETS + (uintptr_t)i * 0x20, &net) || net == 0x7FFF || !MapGet(em + G_NETWORK_MAP, net, &slot)) continue;
        if (!RdU32(em + G_ENTITY_RECORDS + 8 + (uintptr_t)slot * 24, &e) || e != entity) continue;
        if (!RdPtr(list + G_LIST_IDS + (uintptr_t)i * 8, &player) || !Plausible(player) || !RdU32(player + 8, &id)) return 0;
        return MapGet(pm + G_PLAYER_MAP, id, &index) && index < 64 ? pm + (uintptr_t)index * 0x44 : 0;
    }
    return 0;
}

static void ReleasePlayer(void)
{
    if (!g_borrowed) return;
    uintptr_t record = g_player ? YourPlayerRecord(g_player) : 0;
    uint32_t armor;
    if (record && RdU32(record + G_ARMOR_SLOT, &armor) && armor == ADRENO) Wr(record + G_ARMOR_SLOT, &g_borrowed, 4);
    g_borrowed = 0;
}

static void UpdatePlayer(void)
{
    if (!g_player) { g_borrowed = 0; return; }   /* its record went with it */
    if (g_elapsed < g_nextPlayer) return;
    g_nextPlayer = g_elapsed + 0.25;
    uintptr_t record = YourPlayerRecord(g_player);
    uint32_t armor, helmet;
    if (!record || !RdU32(record + G_ARMOR_SLOT, &armor) || !RdU32(record + G_HELMET_SLOT, &helmet) || armor > 255 || helmet > 255) return;
    g_helmet = helmet;
    int want = OTF_REVIVE && g_holding;
    if (want)
    {
        if (armor == ADRENO) { g_armor = g_borrowed ? g_borrowed : ADRENO; return; }
        g_armor = armor; g_borrowed = armor;
        ApplyPassives(1);
        uint32_t a = ADRENO;
        if (Wr(record + G_ARMOR_SLOT, &a, 4)) Log("revive: on (armor passive %u kept)", armor);
    }
    else
    {
        g_armor = armor != ADRENO ? armor : (g_borrowed ? g_borrowed : armor);
        if (g_borrowed)
        {
            if (armor == ADRENO) Wr(record + G_ARMOR_SLOT, &g_borrowed, 4);
            Log("revive: off (armor passive %u again)", g_borrowed);
            g_borrowed = 0;
        }
    }
}

/* ---- stamina, every frame while charging -------------------------------------------------------------------------- */
static uint32_t g_staminaIndex;
static int g_haveStaminaIndex, g_haveStaminaPrev;
static float g_staminaPrev;
static void Stamina(void)
{
    if (!g_charging || !g_player) { g_haveStaminaPrev = 0; return; }
    uintptr_t m = Manager(G_AVATARS);
    if (!m) return;
    if (g_elapsed >= g_staminaIndexAt)
    {
        g_staminaIndexAt = g_elapsed + 1;
        g_haveStaminaIndex = MapGet(m + G_AVATAR_MAP, g_player, &g_staminaIndex);
    }
    if (!g_haveStaminaIndex) return;
    uintptr_t at = m + G_STAMINA + (uintptr_t)g_staminaIndex * G_STAMINA_RECORD;
    uint32_t bits;
    float v;
    if (!RdU32(at, &bits) || !Finite(bits)) { g_haveStaminaPrev = 0; return; }
    memcpy(&v, &bits, 4);
    if (v < 0.0f || v > 1.001f) { g_haveStaminaPrev = 0; return; }
    float target = v;
    if (g_haveStaminaPrev && v < g_staminaPrev) target = g_staminaPrev + (v - g_staminaPrev) * (1.0f - OTF_STAMINA_DRAIN);
    else if (g_haveStaminaPrev && v > g_staminaPrev)
    {
        target = g_staminaPrev + (v - g_staminaPrev) * (1.0f + OTF_STAMINA_RECOVERY);
        if (target > 1.0f) target = 1.0f;
    }
    if (target != v && Wr(at, &target, 4)) v = target;
    g_staminaPrev = v; g_haveStaminaPrev = 1;
}

/* ---- main loop ---------------------------------------------------------------------------------------------------- */
static void UpdateStatus(void)
{
    char text[160];
    if (!g_passivesFound) { Status("waiting: passives not found yet"); return; }
    snprintf(text, sizeof text, "ready: %s; %d flag%s known", g_charging && g_holding ? "charging and holding ground" : g_charging ? "charging" :
        g_holding ? "holding ground" : "no flag in range", g_nflags, g_nflags == 1 ? "" : "s");
    Status(text);
}

/* Buffs off, armor slot back, every record back on its base. */
static void Restore(const char* why)
{
    int had = g_charging || g_holding || g_borrowed;
    ReleasePlayer();
    g_charging = g_holding = 0;
    g_nflags = 0; g_npickups = 0;
    if (g_passivesFound) ApplyPassives(1);
    if (had) Log("passives put back (%s)", why);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    if (g_stopped) return;
    if (dt > 0.0f && dt < 10.0f) g_elapsed += dt;
    if (!g_base) return;
    if (!g_passivesFound || g_elapsed >= g_nextRefresh || g_dirty)
    {
        g_nextRefresh = g_elapsed + (g_passivesFound ? RECHECK_EVERY : 1.0);
        int changed = 0, found = RefreshPassives(&changed);
        if (found && !g_passivesFound) Log("passives: %d records in the passive manager", g_npass);
        g_passivesFound = found || g_passivesFound;
        g_dirty = changed;
    }
    Pickups();
    Watch();
    UpdatePlayer();
    if (g_passivesFound) ApplyPassives(0);
    Stamina();
    UpdateStatus();
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)mod; (void)event; (void)user;
    Restore("mission end");
}

/* The game is quitting or the launcher stops the session: records back on the game's own arrays (plain writes only). */
static void SessionEnd(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)event; (void)user;
    g_stopped = 1;
    if (g_borrowed && g_player) { uintptr_t r = YourPlayerRecord(g_player); uint32_t a; if (r && RdU32(r + G_ARMOR_SLOT, &a) && a == ADRENO) Wr(r + G_ARMOR_SLOT, &g_borrowed, 4); }
    for (int j = 0; j < g_npass; j++)
        if (g_pass[j].hasWrote) { Desc now; if (Descriptors(g_pass[j].address, &now) && Same(now.d, g_pass[j].wrote)) WriteDescriptors(&g_pass[j], g_pass[j].base); }
}

static void GameLoaded(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    size_t size = 0;
    g_base = hf->module_base("game.dll", &size);
    if (!g_base || size < G_NETWORK + 0x100) { Status("off: game.dll not found"); g_stopped = 1; return; }
    Log("game.dll at %p", (void*)g_base);
    (void)mod;
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api; g_mod = mod;
    if (api->version < 16 || api->size < offsetof(HfApi, set_status) + sizeof(void*))
    { api->log(mod, "One Truest Flag needs HellForge mod SDK 16"); return 1; }
    if (strcmp(api->build_id(), "25480438") != 0) { api->log(mod, "One Truest Flag: made for game build 25480438, not %s", api->build_id()); return 1; }
    Log("One Truest Flag %s (native port of fooguwu's v1.1.2); revive %s", VERSION, OTF_REVIVE ? "on" : "off (config.h)");
    api->on(mod, HF_EVENT_GAME_LOADED, GameLoaded, NULL);
    api->on(mod, HF_EVENT_SESSION_END, SessionEnd, NULL);
    if (!api->on_game_thread(mod, Tick, NULL)) { Log("the game thread could not be hooked: off"); return 1; }
    api->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    Status("waiting: starting");
    return 0;
}

/* Taken out while the game runs: HellForge puts our writes back itself; just stop. */
HF_MOD_EXPORT int hellforge_mod_unload(const HfApi* api, HfMod* mod, uint32_t reason)
{
    (void)api; (void)mod; (void)reason;
    g_stopped = 1;
    return 0;
}
