/* AMW-20 Apex knockdown (2.8.8; 2.8.7's velocity kick and slam did not ragdoll, left unused) (2.8.6, the mod menu's "knockdown when fired standing", off by default): fired standing, the
 * Helldiver is knocked over by an unseen, silent, harmless push.
 *
 *   - The shot: HF_ON_STAT (shots credited to the Apex, checked 10 times a second).
 *   - The stance: the Helldiver's head height over its feet, from its unit's scene graph (world poses: 64-byte
 *     matrices, the translation at +0x30; node 0 the root, 90 the head, 91 head_aim 2 m ahead of the head, in the
 *     avatar unit's node order), found as HellForge's event polls find a unit's root pose for build 25480438 (the
 *     entity manager's descriptor for the unit, the engine's unit registry for its scene graph). Standing it is about
 *     1.6 m, crouched about 1.1 m, prone lower: at STAND_HEAD or more it is standing. Each shot logs the height.
 *   - The push (host only: spawn_explosion): a G-16 Impact blast (explosion 342: its knockback ragdolls Helldivers) half a
 *     metre in front of the chest, so it throws the Helldiver backwards. For the 1.5 s around it its ExplosionSettings
 *     row is muted (no particles, sound, camera shake, crater or surface marks) and shrunk (1 / 1.5 m, so teammates are
 *     not thrown), then put back byte for byte. The row is found once in memory (type 342 at +0, its radii 2.5 / 7 / 8 m
 *     at +0x10, row 343 next) and checked again before each use.
 *   - HF_ON_DAMAGE_PRE: explosion damage within 6 m of the push in the next 0.3 s is cancelled (its push stays). */
#include <math.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
int soa_on_game_thread(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user);

uint64_t apex_entity(void);

#define EX_PUSH 342u
#define ROW_SIZE 152u
#define SHIELD_MS 300u
#define SHIELD_RADIUS 6.0f
#define STAND_HEAD 1.35f
#define MUTE_MS 1500u
#define NODE_HEAD 90u
#define KICK_BACK 5.0f
#define KICK_UP 6.0f
#define SLAM_MS 120u
#define SLAMS 2
#define SLAM_DOWN -25.0f
#define NODE_HEAD_AIM 91u

static HfMod* g_mod;
static volatile LONG g_on;
static uint32_t g_avatar;
static DWORD g_shieldUntil;
static float g_shieldAt[3];
static unsigned g_lines;
static DWORD g_slamAt;
static int g_slams;
static int Log(void) { return g_lines++ < 200; }

/* ---- reads (HellForge's event_polls.c, build 25480438) --------------------------------------------------------- */
#define EVP_ENTITIES 0x346BF98u
#define EVP_ENTITY_MAP 0xF1AEB0u
#define EVP_DESCRIPTORS 0xF32F18u
#define EVP_EXE_UNITS 0x1A100F0u
static int Rd(uintptr_t at, void* out, size_t n) { return HF_API(g_mod)->read(at, out, n) == 0; }
static int Ptr(uintptr_t at, uintptr_t* out)
{
    uint64_t v;
    if (!Rd(at, &v, 8) || v < 0x10000 || (v >> 32) > 0x7FFF) return 0;
    *out = (uintptr_t)v;
    return 1;
}
static int Hash(uintptr_t header, uint32_t key, uint32_t stride, uint32_t valueAt, uint32_t* value)
{
    uint8_t h[20];
    if (key == 0 || !Rd(header, h, sizeof h)) return 0;
    uint64_t buckets; uint32_t capacity, empty, multiplier;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 1048576) return 0;
    uint32_t start = key * multiplier, probes = capacity < 4096 ? capacity : 4096;
    for (uint32_t i = 0; i < probes; i++)
    {
        uintptr_t at = (uintptr_t)(buckets + (uint64_t)((start + i) % capacity) * stride);
        uint32_t k, v;
        if (!Rd(at, &k, 4)) return 0;
        if (k == key) { if (!Rd(at + valueAt, &v, 4) || v == 0xFFFFFFFFu) return 0; *value = v; return 1; }
        if (k == empty) return 0;
    }
    return 0;
}
/* 2.27.12: the records' offset where the game's code addresses them now (the lea at game.dll+0x6F41F4: 49 8D 85, then the
 * offset). HellForge's nightly of 2026-11-22 can move the records behind the Game block for 4096 entities (entity_table.c),
 * and the game's +0xF32F18 then reads stale memory (docs/modding/hooks.md, "Fields a mod moved"). */
static uint32_t Descriptors(uintptr_t game)
{
    static uint32_t at;
    if (at) return at;
    uint8_t code[7];
    uint32_t v;
    if (!Rd(game + 0x6F41F4u, code, sizeof code) || code[0] != 0x49 || code[1] != 0x8D || code[2] != 0x85) return EVP_DESCRIPTORS;
    memcpy(&v, code + 3, 4);
    if (!v || v % 8u) return EVP_DESCRIPTORS;
    at = v;
    if (Log()) HF_API(g_mod)->log(g_mod, "AMW-20: entity records at EntityManager+0x%X%s", v, v == EVP_DESCRIPTORS ? "" : " (moved by HellForge)");
    return at;
}
static uint32_t UnitOf(uint32_t entity)
{
    uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll"), em;
    uint32_t index, named, unit;
    uint8_t d[24];
    if (!game || !entity || !Ptr(game + EVP_ENTITIES, &em) || !Hash(em + EVP_ENTITY_MAP, entity, 8, 4, &index) || index >= 0x100000 ||
        !Rd(em + Descriptors(game) + (uintptr_t)index * 24, d, sizeof d)) return 0;
    memcpy(&named, d + 8, 4);
    if (named != entity) return 0;
    memcpy(&unit, d + 12, 4);
    return unit;
}
/* the unit's world poses (node 0's translation at +0x30) */
static uintptr_t UnitPoses(uint32_t unit)
{
    uintptr_t exe = (uintptr_t)GetModuleHandleW(NULL), registry, gens, objects, object, vtable, method, poses, graph;
    uint32_t index = unit & 0x3FFFFFu, count, named;
    uint8_t gen, code[5];
    if (!unit || !Ptr(exe + EVP_EXE_UNITS, &registry) || !Rd(registry + 0x98, &count, 4) || index >= count ||
        !Ptr(registry + 0xA0, &gens) || !Rd(gens + index, &gen, 1) || gen != ((unit >> 22) & 0xFF) ||
        !Ptr(registry + 0x88, &objects) || !Ptr(objects + (uintptr_t)index * 8, &object) || !Rd(object + 8, &named, 4) || named != unit ||
        !Ptr(object, &vtable) || !Ptr(vtable + 0xE8, &method) || !Rd(method, code, 5)) return 0;
    static const uint8_t level[5] = {0x48, 0x8d, 0x41, 0x48, 0xc3}, plain[5] = {0x48, 0x8d, 0x41, 0x60, 0xc3};
    if (vtable == exe + 0x16770E0u && method == exe + 0x2CAC50u && !memcmp(code, level, 5)) graph = object + 0x48;
    else if (method == exe + 0x2BD870u && !memcmp(code, plain, 5)) graph = object + 0x60;
    else return 0;
    return Ptr(graph + 0x28, &poses) ? poses : 0;
}
static int Node(uintptr_t poses, uint32_t node, float* out)
{
    if (!Rd(poses + (uintptr_t)node * 64 + 0x30, out, 12)) return 0;
    for (int k = 0; k < 3; k++) if (!isfinite(out[k]) || fabsf(out[k]) > 100000.0f) return 0;
    return 1;
}

/* ---- the G-16's row (every copy in memory: the game's and HellForge's) ---------------------------------------- */
#define MAX_ROWS 4
static uintptr_t g_rows[MAX_ROWS];
static int g_nrows;
static uint8_t g_saved[MAX_ROWS][ROW_SIZE];
static int g_muted;
static DWORD g_unmuteAt;
static volatile LONG g_scanning;

/* type 342 at +0, a damage id at +4, the radii 2.5 / 7 / 8 m at +0x10 (as the stats snapshot reads them), no shrapnel */
static int RowValid(uintptr_t row, int muted)
{
    uint32_t t[2], shrapnel;
    float r[3];
    if (!row || !Rd(row, t, 8) || !Rd(row + 0x10, r, 12) || !Rd(row + 0x50, &shrapnel, 4)) return 0;
    if (t[0] != EX_PUSH || t[1] == 0 || t[1] > 65535 || shrapnel != 0) return 0;
    return muted ? 1 : (r[0] == 2.5f && r[1] == 7.0f && r[2] == 8.0f);
}
static int Writable(DWORD p) { return p == PAGE_READWRITE || p == PAGE_WRITECOPY || p == PAGE_EXECUTE_READWRITE; }
static DWORD WINAPI ScanThread(LPVOID unused)
{
    (void)unused;
    static uint8_t chunk[1 << 20];
    static const float want[3] = {2.5f, 7.0f, 8.0f};
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000, found[MAX_ROWS];
    int n = 0;
    while (n < MAX_ROWS && VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress, end = base + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && Writable(mbi.Protect) && !(mbi.Protect & PAGE_GUARD))
            for (uintptr_t c = base; c < end && n < MAX_ROWS; c += sizeof chunk - 64)
            {
                size_t len = end - c < sizeof chunk ? end - c : sizeof chunk;
                if (!Rd(c, chunk, len)) break;
                for (size_t i = 0x10; i + 12 <= len && n < MAX_ROWS; i += 4)
                    if (!memcmp(chunk + i, want, 12) && RowValid(c + i - 0x10, 0)) found[n++] = c + i - 0x10;
            }
        if (end <= at) break;
        at = end;
    }
    for (int i = 0; i < n; i++)
    {
        uint64_t particle = 0; uint32_t audio = 0;
        Rd(found[i] + 0x38, &particle, 8); Rd(found[i] + 0x40, &audio, 4);
        HF_API(g_mod)->log(g_mod, "Apex knockdown: G-16 explosion row %d at %p (particles %016llx, sound %08x)", i, (void*)found[i],
            (unsigned long long)particle, audio);
        g_rows[i] = found[i];
    }
    g_nrows = n;
    if (!n) HF_API(g_mod)->log(g_mod, "Apex knockdown: the G-16's explosion row not found: the push is not muted");
    InterlockedExchange(&g_scanning, 0);
    return 0;
}
static void FindRows(void)
{
    if ((g_nrows && RowValid(g_rows[0], g_muted)) || InterlockedCompareExchange(&g_scanning, 1, 0)) return;
    g_nrows = 0;
    HANDLE h = CreateThread(NULL, 0, ScanThread, NULL, 0, NULL);
    if (h) CloseHandle(h); else InterlockedExchange(&g_scanning, 0);
}

/* muted: no particles (+0x38), sound (+0x40), camera shake (+0x20, its list +0x28/+0x30), crater (+0x44), surface
 * marks (+0x74 bit 1: disable_default_surface_impact); radii 1 / 1.5 / 1.5 m. 1 when every row found is muted. */
static int Mute(void)
{
    const HfApi* hf = HF_API(g_mod);
    if (g_muted) { g_unmuteAt = GetTickCount() + MUTE_MS; return 1; }
    int done = 0;
    for (int i = 0; i < g_nrows; i++)
    {
        if (!RowValid(g_rows[i], 0) || !Rd(g_rows[i], g_saved[i], ROW_SIZE)) continue;
        uint8_t row[ROW_SIZE];
        memcpy(row, g_saved[i], ROW_SIZE);
        float radii[3] = {1.0f, 1.5f, 1.5f}, zero = 0;
        uint64_t none = 0;
        memcpy(row + 0x10, radii, 12);
        memcpy(row + 0x20, &zero, 4);
        memcpy(row + 0x30, &none, 8);
        memcpy(row + 0x38, &none, 8);
        memcpy(row + 0x40, &none, 4);
        row[0x44] = 0;
        row[0x74] |= 0x2;
        if (hf->write(g_rows[i] + 0x10, row + 0x10, 0x78 - 0x10) == 0) done++;
    }
    if (!done) return 0;
    g_muted = done;
    g_unmuteAt = GetTickCount() + MUTE_MS;
    return 1;
}
static void Unmute(void)
{
    if (!g_muted) return;
    for (int i = 0; i < g_nrows; i++)
    {
        uint32_t type = 0;
        if (Rd(g_rows[i], &type, 4) && type == EX_PUSH) HF_API(g_mod)->write(g_rows[i] + 0x10, g_saved[i] + 0x10, 0x78 - 0x10);
    }
    g_muted = 0;
}

/* the local Helldiver's feet (its root) and head, for cos.c's Stationary Shroud: 1 when readable */
int soa_local_pose(float* feet, float* head)
{
    uintptr_t poses = UnitPoses(UnitOf(g_avatar));
    return poses && Node(poses, 0, feet) && Node(poses, NODE_HEAD, head) && head[2] - feet[2] > -0.5f && head[2] - feet[2] < 2.5f;
}

/* ---- events ----------------------------------------------------------------------------------------------------- */
int apex_kd_apply(int on)
{
    InterlockedExchange(&g_on, on ? 1 : 0);
    if (on) FindRows();
    HF_API(g_mod)->log(g_mod, "Apex knockdown: %s", on ? "on" : "off");
    return 1;
}

static void OnWeapon(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    g_avatar = ((const HfWeaponEvent*)info)->avatar;
}

static void OnStat(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)user;
    const HfStatEvent* s = (const HfStatEvent*)info;
    if (!g_on || s->stat != HF_STAT_SHOTS) return;
    uint64_t apex = apex_entity();
    int ours = 0;
    for (uint32_t i = 0; i < s->count && i < HF_STAT_SOURCES; i++) if (apex && s->sources[i].resource == apex) ours = 1;
    if (!ours) return;
    const HfApi* hf = HF_API(mod);
    uintptr_t poses = UnitPoses(UnitOf(g_avatar));
    float feet[3], head[3], aim[3];
    if (!poses || !Node(poses, 0, feet) || !Node(poses, NODE_HEAD, head) || !Node(poses, NODE_HEAD_AIM, aim))
    {
        if (Log()) hf->log(mod, "Apex knockdown: the Helldiver's pose is not readable: no knockdown");
        return;
    }
    float height = head[2] - feet[2], fx = aim[0] - head[0], fy = aim[1] - head[1], ahead = sqrtf(fx * fx + fy * fy);
    float dx = head[0] - feet[0], dy = head[1] - feet[1];
    if (height < -0.5f || height > 2.5f || dx * dx + dy * dy > 1.5f * 1.5f || ahead < 0.5f || ahead > 3.0f)
    {
        if (Log()) hf->log(mod, "Apex knockdown: the pose does not look like a Helldiver's (head %.2f m up, aim %.2f m ahead): no knockdown",
            (double)height, (double)ahead);
        return;
    }
    int standing = height >= STAND_HEAD;
    if (Log()) hf->log(mod, "Apex knockdown: head %.2f m over the feet: %s", (double)height, standing ? "standing" : "crouched or prone, no knockdown");
    if (!standing) return;
    float at[3] = {head[0] + fx / ahead * 0.5f, head[1] + fy / ahead * 0.5f, head[2] - 0.45f};
    if (!Mute()) { FindRows(); if (Log()) hf->log(mod, "Apex knockdown: the G-16's row is not muted yet: no push this shot"); return; }
    g_shieldUntil = GetTickCount() + SHIELD_MS;
    memcpy(g_shieldAt, at, 12);
    int r = hf->spawn_explosion(mod, EX_PUSH, at);
    if (Log()) hf->log(mod, "Apex knockdown: push %s", r == HF_ACT_REQUESTED ? "set off" : r == HF_ACT_WAITING ? "loading (the next shot)" : "not set off (not the host?)");
}

static void OnDamagePre(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)user;
    HfDamagePreEvent* d = (HfDamagePreEvent*)info;
    if (d->damage.kind != 4 || GetTickCount() >= g_shieldUntil) return;
    float dx = d->damage.position[0] - g_shieldAt[0], dy = d->damage.position[1] - g_shieldAt[1], dz = d->damage.position[2] - g_shieldAt[2];
    if (dx * dx + dy * dy + dz * dz > SHIELD_RADIUS * SHIELD_RADIUS) return;
    d->cancel = 1;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)dt; (void)user;
    if (g_muted && (LONG)(GetTickCount() - g_unmuteAt) >= 0) Unmute();
    if (g_slams && (LONG)(GetTickCount() - g_slamAt) >= 0)
    {
        static const float down[3] = {0, 0, SLAM_DOWN};
        int r = HF_API(mod)->add_velocity(mod, down);
        if (Log()) HF_API(mod)->log(mod, "Apex knockdown: slammed down %s", r ? "" : "(refused)");
        g_slams--;
        g_slamAt = GetTickCount() + 80;
    }
}

static void OnMission(HfMod* mod, const HfEventInfo* info, void* user)
{
    (void)mod; (void)info; (void)user;
    Unmute();
    g_slams = 0;
    if (g_on) FindRows();
}

void apex_kd_init(const HfApi* hf, HfMod* mod)
{
    g_mod = mod;
    hf->subscribe(mod, HF_ON_WEAPON, OnWeapon, NULL, 0);
    hf->subscribe(mod, HF_ON_STAT, OnStat, NULL, 0);
    hf->subscribe(mod, HF_ON_DAMAGE_PRE, OnDamagePre, NULL, 100);
    hf->subscribe(mod, HF_ON_MISSION_START, OnMission, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, OnMission, NULL, 0);
    soa_on_game_thread(hf, mod, Tick, NULL);
}
