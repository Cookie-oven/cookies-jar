/* Lightning Pacifier: where its bolts start and where they go.
 *
 * game.dll+0x13B3910 makes one bolt: (world, position, direction, ArcSettings row, source entity, owner entity, two more, first) and returns
 * its place in the world's 256 bolts. An explosion calls it once for each bolt of the burst, in a random direction, `first` set: that bolt
 * only looks for a target inside the first shot's spread, and lets off the one that is seen. Read on build 25480438, 2026-12-27:
 *   - a bolt whose source is a gun is drawn from that gun's muzzle. The game leaves out arc type 15 (the De-Escalator's) by its number; a
 *     copy has another number, so our lightning began at the muzzle. We do for our arc what the game does for 15: no muzzle node.
 *   - one random direction seldom has an enemy in it. We give each bolt of a burst the direction of an enemy of its own.
 * Everything else, what may be hit, the damage, the jumps, stays the game's. Any arc that is not ours passes through untouched.
 * Every machine does this for itself, as the game does with its random directions. */
#ifndef LP_ARCS_H
#define LP_ARCS_H
#include "lp_enemies.h"

#define AS_BURST 0x60u          /* ArcSettings: bolts a burst */
#define AS_SPARE_OWNER 0x64u    /* bit 0: a bolt never picks or hits its owner */
#define LP_FIRE 0x13B3910u
#define LP_FIRE_PIN "48 8B C4 55 53 56 57 41 54 41 55 41 56 41 57 48 8D A8 B8 FE FF FF 48 81 EC 08 02 00 00"
#define LP_FIRE_15 0x13B415Fu   /* the exception for type 15, and which field it clears */
#define LP_FIRE_15_PIN "41 83 3E 0F"
#define LP_AIM 0x8D5670u        /* (factions, float out[4], entity): the point the game's own arcs aim at on an entity */
#define LP_AIM_PIN "48 89 5C 24 20 41 56 48 83 EC 20"
#define LP_FACTIONS 0x3326CB8u
#define LP_BOLTS 0x130u         /* the world's bolts: 256 of 0x118 bytes */
#define LP_BOLT 0x118u
#define BO_SOURCE 0x38u
#define BO_OWNER 0x3Cu
#define BO_MUZZLE 0xE8u         /* the node it is drawn from, -1: from where it began */
#define LP_NONE 0xFFFFFFFFu

typedef uint64_t (*LpFireFn)(uint8_t* world, const float* pos, const float* dir, const uint32_t* row, uint32_t source, uint32_t owner, uint64_t a7, uint32_t a8, uint8_t first);
typedef void* (*LpAimFn)(uintptr_t factions, float* out, uint32_t entity);

static HfMod* g_lpMod;
static uint32_t g_arc;
static LpFireFn g_fire;         /* the game's own, once hooked */
static LpAimFn g_aim;
static uintptr_t g_dll;
static volatile DWORD g_gameThread;
static int g_lpStat[4];         /* bolts, aimed, none near, kept off the muzzle */
static int g_lpLines;
static HfFn_UnitFromHandle g_unitOf;

static int LpRd(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(g_lpMod)->read(a, out, n) == 0; }
/* the first shot's spread, in our own row */
static void LpCone(HfMod* mod, float spread)
{
    HfArcSettings* a = (HfArcSettings*)HF_API(mod)->arc_row(g_arc);
    if (a != NULL && *(uint32_t*)a == g_arc) a->max_angle_spread_first_shot = spread;
}
static int LpIsEnemy(uint64_t resource)
{
    size_t lo = 0, hi = sizeof kLpEnemies / sizeof kLpEnemies[0], count = hi;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (kLpEnemies[mid] < resource) lo = mid + 1; else hi = mid; }
    return lo < count && kLpEnemies[lo] == resource;
}
/* The point the game aims its arcs at on an entity; 0 when it has none, or its unit is gone. */
static int LpAimPoint(uintptr_t factions, uint32_t entity, float out[3])
{
    uint32_t t[4]; uint64_t slots, list, rec; uint32_t at = LP_NONE;
    if (!LpRd(factions + 0x12050, &slots, 8) || !LpRd(factions + 0x12058, t, 12) || t[0] == 0 || (t[0] & (t[0] - 1)) != 0 || t[0] > 65536u) return 0;   /* size, empty key, multiplier */
    for (uint32_t i = 0; i < t[0]; i++)
    {
        uint32_t s[2];
        if (!LpRd((uintptr_t)slots + (uintptr_t)((i + t[2] * entity) & (t[0] - 1)) * 8, s, 8)) return 0;
        if (s[0] == entity) { at = s[1]; break; }
        if (s[0] == t[1]) break;
    }
    uint32_t r[2];
    if (at == LP_NONE || !LpRd(factions + 0x12068, &list, 8) || !LpRd((uintptr_t)list + (uintptr_t)at * 8, &rec, 8) || !LpRd((uintptr_t)rec + 8, r, 8)) return 0;
    if (r[0] != entity || r[1] == 0 || r[1] == LP_NONE || g_unitOf(r[1]) == NULL) return 0;
    float p[4] = {0, 0, 0, 0};
    g_aim(factions, p, entity);
    if (!isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2])) return 0;
    memcpy(out, p, 12);
    return 1;
}
typedef struct LpTarget { uint32_t entity; float at[3], d; } LpTarget;
/* The living enemies a bolt from `pos` can reach, best first: the nearest, with the one the bullet struck last. -1: they cannot be read. */
static int LpTargets(const float pos[3], uint32_t owner, LpTarget best[LP_ARCS])
{
    uint8_t h[0x40], ix[16]; uint32_t count, gens; uint64_t descriptors, records, genAt, factions;
    int n = 0;
    uintptr_t hm = (uintptr_t)hf_global_HealthManager(g_lpMod), index = (uintptr_t)hf_global_EngineEntityIndex(g_lpMod);
    if (hm == 0 || index == 0 || !LpRd(hm + 0x1020, h, sizeof h) || !LpRd(index + 0x80, ix, sizeof ix) || !LpRd(g_dll + LP_FACTIONS, &factions, 8) || factions < 0x10000) return -1;
    memcpy(&count, h, 4); memcpy(&descriptors, h + 0x28, 8); memcpy(&records, h + 0x38, 8);
    memcpy(&gens, ix, 4); memcpy(&genAt, ix + 8, 8);
    if (count > 65536u) return -1;
    uint64_t some[64];
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t resource; uint8_t d[16], gen; uint32_t life; LpTarget t;
        if (i % 64 == 0) { uint32_t m = count - i < 64 ? count - i : 64; if (!LpRd((uintptr_t)descriptors + (uintptr_t)i * 8, some, m * 8)) return -1; }   /* 64 at a time: every read is a system call */
        if (!LpRd((uintptr_t)some[i % 64], d, sizeof d)) continue;
        memcpy(&resource, d, 8); memcpy(&t.entity, d + 8, 4);
        if (t.entity == owner || !LpIsEnemy(resource)) continue;
        if (!LpRd((uintptr_t)records + (uintptr_t)i * 0x1B8 + 0x19C, &life, 4) || life >= 2) continue;
        uint32_t slot = t.entity & 0x3FFFFFu;
        if (slot >= gens || !LpRd((uintptr_t)genAt + slot, &gen, 1) || gen != ((t.entity >> 22) & 0xFFu)) continue;
        if (!LpAimPoint((uintptr_t)factions, t.entity, t.at)) continue;
        float x = t.at[0] - pos[0], y = t.at[1] - pos[1], z = t.at[2] - pos[2];
        t.d = sqrtf(x * x + y * y + z * z);
        if (!(t.d > 0.05f) || !(t.d < LP_ARC_RANGE)) continue;
        if (t.d < LP_NEAR) t.d += LP_ARC_RANGE;             /* the one that was struck: after all the others */
        int k = n < LP_ARCS ? n : LP_ARCS;
        while (k > 0 && best[k - 1].d > t.d) { if (k < LP_ARCS) best[k] = best[k - 1]; k--; }
        if (k < LP_ARCS) best[k] = t;
        if (n < LP_ARCS) n++;
    }
    return n;
}
/* The direction for the next bolt of this burst: 1 aimed, 0 no enemy near, -1 cannot tell. */
static int LpNext(const float pos[3], uint32_t source, uint32_t owner, float dir[3])
{
    static float at[3]; static uint32_t from; static int fired = LP_ARCS, n; static LpTarget t[LP_ARCS];
    if (g_gameThread == 0 || GetCurrentThreadId() != g_gameThread) return -1;
    if (fired >= LP_ARCS || from != source || memcmp(at, pos, sizeof at) != 0) { memcpy(at, pos, sizeof at); from = source; fired = 0; n = LpTargets(pos, owner, t); }
    int k = fired++;
    if (n <= 0) return n;
    const LpTarget* a = &t[k % n];
    float v[3] = {a->at[0] - pos[0], a->at[1] - pos[1], a->at[2] - pos[2]}, len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    for (int i = 0; i < 3; i++) dir[i] = v[i] / len;
    return 1;
}
static uint64_t LpFire(uint8_t* world, const float* pos, const float* dir, const uint32_t* row, uint32_t source, uint32_t owner, uint64_t a7, uint32_t a8, uint8_t first)
{
    if (row == NULL || g_arc == 0 || *row != g_arc) return g_fire(world, pos, dir, row, source, owner, a7, a8, first);
    float to[4] = {dir[0], dir[1], dir[2], 0};
    if (first)
    {
        int aimed = LpNext(pos, source, owner, to);
        g_lpStat[0]++;
        if (aimed == 1) g_lpStat[1]++; else if (aimed == 0) g_lpStat[2]++;
        LpCone(g_lpMod, aimed < 0 ? LP_CONE_LOOSE : LP_CONE_AIMED);
        if (g_lpLines > 0)
        {
            g_lpLines--;
            HF_API(g_lpMod)->log(g_lpMod, "bolt from (%.1f %.1f %.1f): %s (%.2f %.2f %.2f), source %u owner %u", (double)pos[0], (double)pos[1], (double)pos[2],
                aimed == 1 ? "to an enemy" : aimed == 0 ? "no enemy near, the game's own way" : "enemies not readable, the game's own way", (double)to[0], (double)to[1], (double)to[2], source, owner);
        }
    }
    uint64_t i = g_fire(world, pos, to, row, source, owner, a7, a8, first);
    if (i < 256)
    {
        uint8_t* b = world + LP_BOLTS + i * LP_BOLT;
        uint32_t was; memcpy(&was, b + BO_MUZZLE, 4);
        if (*(uint32_t*)(b + BO_SOURCE) == source && *(uint32_t*)(b + BO_OWNER) == owner && was != LP_NONE)
        {
            uint32_t none = LP_NONE;
            memcpy(b + BO_MUZZLE, &none, 4);
            g_lpStat[3]++;
        }
    }
    return i;
}
/* Once: on the build this was read on, and only over the exact code. Else the bolts keep the game's random directions and a wide spread. */
static void LpHook(HfMod* mod)
{
    static int tried;
    const HfApi* hf = HF_API(mod);
    const char* why = NULL;
    if (g_fire != NULL || tried >= 3) return;
    tried++;
    if (hf->build_id == NULL || strcmp(hf->build_id(), LP_GAME_BUILD) != 0) why = "another game build";
    else if ((g_dll = hf->module_base("game.dll", NULL)) == 0) why = "game.dll not found";
    else if (!hf->code_matches(g_dll + LP_FIRE, LP_FIRE_PIN) || !hf->code_matches(g_dll + LP_FIRE_15, LP_FIRE_15_PIN)) why = "the bolt's code is not the code read on 2026-12-27";
    else if (!hf->code_matches(g_dll + LP_AIM, LP_AIM_PIN)) why = "the aim point's code is not the code read on 2026-12-27";
    else if ((g_unitOf = hf_fn_UnitFromHandle(mod)) == NULL) why = "no unit lookup";
    else
    {
        g_aim = (LpAimFn)(g_dll + LP_AIM);
        if (hf->hook(mod, g_dll + LP_FIRE, (void*)LpFire, (void**)&g_fire) != 0 || g_fire == NULL) { g_fire = NULL; why = "the hook was refused"; }
    }
    if (why != NULL) hf->log(mod, "the lightning is not aimed (%s): the bolts leave in the game's random directions", why);
    else hf->log(mod, "the lightning is aimed: it starts at the hit, each bolt for an enemy of its own");
}
static void LpMissionStart(void) { memset(g_lpStat, 0, sizeof g_lpStat); g_lpLines = 12; }
#endif
