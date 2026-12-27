/* MG-93 Auditor, guidance TEST build 0.1.0 (port\smart-lmg-model: DESIGN.md version 6, NOTES.md).
 *
 * A copy of the MG-206 Heavy Machine Gun (its model and hold for now) under New Stratagems. It locks one enemy near your
 * crosshair whenever it is in your hands and fires our own self-propelled round (a copy of the JAR-5 Dominator's with our
 * damage and the P-33 Missile Pistol's small blast). Each round of ours speeds up in flight and steers itself to the lock,
 * bending round trees, rocks and walls the game's own raycast sees (dodge.h). No lock: it flies straight where you aim.
 *
 * Built on the MLS-5H Hydra 0.7.0 (our-mods\Hydra): the parts marked "from the Hydra" are its code as proven in play
 * (projectile pool, unit poses, cameras, the game's raycast); the lock is its HyLockStepMax with one lock (ad_lock.h).
 * This build also logs what each round ended on, to prove whether the raycast sees trees (the open question).
 * Not in it yet: our model, the working drum, the screen, own sounds, co-op word (the others see straight rounds). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "config.h"
#include "ad_logic.h"
#include "ad_enemies.h"
#include "dodge.h"
#include "ad_lock.h"
#include "ad_frame.h"
#include "hd2_actions.h"       /* the game's own aim and fire, any key or controller button (master: _tools\actions) */
#include "hd2_ground_icon.h"       /* the icons session's helper (icons\\shared): ground marker + HUD weapon panel */

#define HY_LOS AD_LOS
#define HY_LOS_MARGIN AD_LOS_MARGIN

#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define MG206_RACK 0x0FD8B759412815DDull        /* MG-206 Heavy Machine Gun pod (references.json podRacks) */
#define GUN_PACKAGE 0x902C54AFB4ED396Full       /* packages/generated/loadout/heavy_mg */
#define ROUND_BASE HF_PROJECTILE_JAR5_DOMINATOR /* 177 */
#define ROUND_PACKAGE 0x10A7605527187EF5ull
#define BLAST_BASE (AD_BOLT_BLAST ? 388u : HF_EXPLOSION_P33_MISSILE_PISTOL_IMPACT) /* 388 P/40-K Bolt Pistol impact (its effect + sound); 154 P-33 "Smart_Pistol_Missile" */
#define BLAST_PACKAGE (AD_BOLT_BLAST ? 0x9514615D563612F1ull : 0x64C37A90C0D906DEull) /* loadout/pistol_shark ; loadout/pistol_smart_missile */
#define JET_BASE HF_PROJECTILE_P33_MISSILE_PISTOL     /* 152: the trail's source (0.2.7) */
#define JET_PACKAGE 0x64C37A90C0D906DEull            /* loadout/pistol_smart_missile */
static uint32_t g_jetSrc;                            /* our never-fired copy of the P-33's round: its row holds the P-33's look (0.2.8) */
#define BLAST_DAMAGE_BASE 563u                  /* that blast's own damage row (references.json explosions) */

/* the projectile pool (HfProjectileSystem), build 25480438 (from the Hydra) */
#define PS_RUNNING 0x28u
#define PS_COUNTER 0x30u
#define PS_FLAGS 0x203Cu
#define PS_FLIGHT 0x3040u
#define PS_SOURCE 0x3B040u
#define PS_TYPE 0xE5040u
#define PS_SLOTS 2048u

static const char kDescription[] =
    "A heavy machine gun carried at the hip, with 200 guided explosive rounds. It locks onto the enemy nearest your "
    "crosshair and steers round trees and rocks to reach it. Cannot close bug holes or fabricators. All accounts will "
    "be settled.";

static HfRef g_weapon, g_rack;
static uint32_t g_stratagem;
static uint32_t g_dmgDirect, g_dmgBlast, g_blast, g_round;
static uint32_t g_dmgNone, g_carrier;                /* 0.4.7: the dropped drum's carrier round and its zero damage (AD_DRUM_REAL) */
static uint64_t g_payload[2];
static HfEditorEntity g_editorEntities[2];
static HfEntityDef g_weaponDef, g_rackDef;
static volatile LONG g_roundOk;
static int g_dataIn, g_buildOk, g_rowsIn, g_shared;
static ULONGLONG g_lastLook;
static volatile LONG g_heldGun, g_avatar;
typedef struct AdTarget { uint32_t entity, unit; int big; } AdTarget;
static float AdAimUp(uint32_t unit, float rootZ, int big);   /* 0.4.4: metres above the root to aim at (ad_ikgrip.h) */

/* ---- reads (from the Hydra) ------------------------------------------------------------------------------------------- */
static int Rd(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }
/* 0.7.0 ("make some last optimizations"): every checked read is a system call (about 0.16 us, whatever its size up to some
 * hundred bytes). The enemy scan reads hundreds of small things that lie side by side: it reads them through 1 KB blocks,
 * kept for that one scan only (BlocksNew). A block never crosses a page, so it fails exactly where the small read would. */
#define BLOCK 1024u
#define BLOCKS 64u
static struct { uintptr_t at; uint32_t scan; int ok; uint8_t b[BLOCK]; } g_blocks[BLOCKS];
static uint32_t g_scan = 1;
static void BlocksNew(void) { if (++g_scan == 0) { memset(g_blocks, 0, sizeof g_blocks); g_scan = 1; } }
static int RdB(HfMod* mod, uintptr_t a, void* out, size_t n)
{
    uintptr_t at = a & ~(uintptr_t)(BLOCK - 1u);
    if (a < 0x10000) return 0;
    if (a - at + n > BLOCK) return Rd(mod, a, out, n);          /* across two blocks: read as it is */
    uint32_t i = (uint32_t)((at / BLOCK) % BLOCKS);
    if (g_blocks[i].scan != g_scan || g_blocks[i].at != at) { g_blocks[i].at = at; g_blocks[i].scan = g_scan; g_blocks[i].ok = Rd(mod, at, g_blocks[i].b, BLOCK); }
    if (!g_blocks[i].ok) return 0;
    memcpy(out, g_blocks[i].b + (a - at), n);
    return 1;
}
static uint32_t g_update;          /* counts the mod's updates: what is kept for one update only */

/* ---- game functions, unit poses, living entities (from the Hydra) ------------------------------------------------------- */
/* ---- game functions (mapped by HellForge; resolved once the game has loaded) ---------------------------------------- */
static HfFn_EntityDescriptor g_desc;
static HfFn_UnitFromHandle g_unitOf;
static HfFn_UnitWorldPose g_wpose;
static int g_fnState;      /* 0 not asked, 1 positions can be read, -1 not */
static int Resolve(HfMod* mod)
{
    if (g_fnState) return g_fnState > 0;
    g_desc = hf_fn_EntityDescriptor(mod); g_unitOf = hf_fn_UnitFromHandle(mod); g_wpose = hf_fn_UnitWorldPose(mod);
    /* 0.1.1: the loader in use does not map UnitWorldPose (log of 12-09: "not a mapped function"; the Impaler met the same in
     * 0.1.15). On the known build the pose is then read from the unit's scene graph (NodeWorld below). */
    g_fnState = g_desc != NULL && g_unitOf != NULL && (g_wpose != NULL || g_buildOk) ? 1 : -1;
    HF_API(mod)->log(mod, "functions: entity record %s, unit lookup %s, unit world pose %s: %s", g_desc ? "found" : "NOT found", g_unitOf ? "found" : "NOT found",
        g_wpose ? "found" : g_buildOk ? "not mapped, read from the unit's scene graph" : "NOT found",
        g_fnState > 0 ? "positions read" : "no positions: the split has no direction, nothing is steered");
    return g_fnState > 0;
}
/* A node's world pose, 16 floats (rows 0..2 the axes, row 3 the position). HellForge's UnitWorldPose where it is mapped; else,
 * on the known build only, straight from the unit's scene graph as the Impaler's cable and the EXO-K frames read theirs: the
 * unit's table +0xE8 gives the graph, its +0x28 the world matrices, 64 bytes a node. u = the unit object (UnitFromHandle), table = its first 8 bytes. */
typedef uintptr_t (*HyGraphFn)(uintptr_t unit);
static int NodeWorld(HfMod* mod, uint32_t unit, uintptr_t u, uint64_t table, int node, float w[16])
{
    static uint64_t lastTable; static uintptr_t lastGraph; static uint32_t at;      /* every unit shares one table: its entry is read once an update */
    if (g_wpose != NULL) { const float* p = g_wpose(unit, node); return p != NULL && Rd(mod, (uintptr_t)p, w, 64); }
    if (!g_buildOk) return 0;
    uintptr_t graph = 0, sg = 0, worlds = 0;
    if (table < 0x10000) return 0;
    if (table == lastTable && at == g_update && lastGraph != 0) graph = lastGraph;
    else
    {
        if (!Rd(mod, (uintptr_t)table + 0xE8u, &graph, 8) || graph < 0x10000) return 0;
        lastTable = table; lastGraph = graph; at = g_update;
    }
    if ((sg = ((HyGraphFn)graph)(u)) < 0x10000 || !Rd(mod, sg + 0x28u, &worlds, 8) || worlds < 0x10000) return 0;
    return Rd(mod, worlds + (uintptr_t)node * 64u, w, 64);
}
/* An entity's resource and unit handle from its record; 0 when it does not read as that entity. */
static uint64_t EntityOf(HfMod* mod, uint32_t entity, uint32_t* unit)
{
    uint8_t r[16]; uint32_t check; uint64_t resource;       /* +0 resource, +8 entity, +0xC unit */
    if (g_desc == NULL || entity == 0 || entity == 0xFFFFFFFFu) return 0;
    const uint8_t* d = g_desc(entity);
    if (d == NULL || !Rd(mod, (uintptr_t)d, r, sizeof r)) return 0;
    memcpy(&resource, r, 8); memcpy(&check, r + 8, 4);
    if (check != entity) return 0;
    if (unit != NULL) memcpy(unit, r + 12, 4);
    return resource;
}
/* A unit's root: position, and its +Y axis (a gun's forward) when asked. */
static int UnitWorld(HfMod* mod, uint32_t unit, float w[16])
{
    uint8_t head[12]; uint64_t table; uint32_t back;        /* +0 its table, +8 its handle */
    if (g_unitOf == NULL || unit == 0 || unit == 0xFFFFFFFFu) return 0;
    void* u = g_unitOf(unit);
    if (u == NULL || !Rd(mod, (uintptr_t)u, head, sizeof head)) return 0;
    memcpy(&table, head, 8); memcpy(&back, head + 8, 4);
    if (back != unit || !NodeWorld(mod, unit, (uintptr_t)u, table, 0, w)) return 0;
    for (int k = 0; k < 16; k++) if (!isfinite(w[k])) return 0;
    /* read from raw memory (no UnitWorldPose): axes far from one long are not a pose. Wide, so a scaled unit still reads. */
    for (int k = 0; g_wpose == NULL && k < 3; k++)
    {
        float l = sqrtf(w[4 * k] * w[4 * k] + w[4 * k + 1] * w[4 * k + 1] + w[4 * k + 2] * w[4 * k + 2]);
        if (!(l > 0.2f && l < 5.0f)) return 0;
    }
    return !(fabsf(w[12]) > 100000.0f || fabsf(w[13]) > 100000.0f || fabsf(w[14]) > 100000.0f);
}
static int UnitPose(HfMod* mod, uint32_t unit, float pos[3], float fwd[3])
{
    float w[16];
    if (!UnitWorld(mod, unit, w)) return 0;
    pos[0] = w[12]; pos[1] = w[13]; pos[2] = w[14];
    if (fwd != NULL) { fwd[0] = w[4]; fwd[1] = w[5]; fwd[2] = w[6]; if (!HyNorm(fwd)) return 0; }
    return 1;
}
/* Whether an entity handle is alive in the engine (its index's generation). Unknown reads as alive. */
static int AliveBy(HfMod* mod, uint32_t entity, int (*rd)(HfMod*, uintptr_t, void*, size_t))
{
    static uint32_t at, size; static int known; static uint64_t gens;      /* where the index is: looked up once an update */
    uint32_t index = entity & 0x3FFFFFu; uint8_t gen = 0, h[16];
    if (at != g_update || !known)
    {
        HfEngineEntityIndex* ix = hf_global_EngineEntityIndex(mod);
        at = g_update; known = ix != NULL && Rd(mod, (uintptr_t)ix + 0x80, h, sizeof h);      /* +0x80 its size, +0x88 the generations */
        if (known) { memcpy(&size, h, 4); memcpy(&gens, h + 8, 8); }
    }
    if (!known) return 1;
    if (index >= size || !rd(mod, (uintptr_t)gens + index, &gen, 1)) return 0;
    return gen == ((entity >> 22) & 0xFFu);
}
static int EntityAlive(HfMod* mod, uint32_t entity) { return AliveBy(mod, entity, Rd); }

/* ---- the gun's round: the Leadwall's way (the record takes our round once its packages are in) --------------------------- */
static int EnsureRound(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static int noted, model, rateSaid;
    if (model != HF_PACKAGE_RESIDENT) model = hf->load_package(mod, GUN_PACKAGE);
    if (!g_dataIn || g_shared || g_weapon == 0 || g_round == 0) return 0;
    HfProjectileWeapon* gun = hf_record(mod, g_weapon, HfProjectileWeapon);
    if (gun == NULL) return 0;
    if (AD_RPM > 0.0f)
    {
        float was[3] = {gun->fire_rate[0], gun->fire_rate[1], gun->fire_rate[2]}; int changed = 0;
        /* only the middle slot, as the stock guns with one rate: the weapon menu then has no fire rate choice (0.6.3) */
        for (int k = 0; k < 3; k++) { float want = k == 1 ? AD_RPM : 0.0f; if (gun->fire_rate[k] != want) { gun->fire_rate[k] = want; changed = 1; } }
        if (changed && rateSaid++ < 4) hf->log(mod, "%s: fire rate was %.0f / %.0f / %.0f rounds a minute; now %.0f, no choice in the menu", when, (double)was[0], (double)was[1], (double)was[2], (double)AD_RPM);
    }
    if (AD_SMALL_FLASH && hf->load_package(mod, ROUND_PACKAGE) == HF_PACKAGE_RESIDENT)
    {
        const HfProjectileWeapon* dom = hf_record(mod, HF_ENTITY_JAR5_DOMINATOR, HfProjectileWeapon); static int flashSaid;
        if (dom != NULL && gun->muzzle_flash != dom->muzzle_flash)
        {
            uint64_t was = gun->muzzle_flash; uint32_t wasShock = gun->shockwave_type;
            gun->muzzle_flash = dom->muzzle_flash; gun->shockwave_type = dom->shockwave_type; gun->use_faint_shockwave = dom->use_faint_shockwave;
            if (flashSaid++ < 4) hf->log(mod, "%s: muzzle flash %016llX -> the Dominator's %016llX, shockwave %u -> %u (faint %u)", when, (unsigned long long)was,
                (unsigned long long)gun->muzzle_flash, wasShock, gun->shockwave_type, gun->use_faint_shockwave);
        }
    }
    if (gun->projectile == g_round) { InterlockedExchange(&g_roundOk, 1); return 1; }
    int state = hf->load_package(mod, ROUND_PACKAGE), blast = hf->load_package(mod, BLAST_PACKAGE), jet = AD_JET_TRAIL ? hf->load_package(mod, JET_PACKAGE) : HF_PACKAGE_RESIDENT;
    if (state == HF_PACKAGE_RESIDENT && blast == HF_PACKAGE_RESIDENT && jet == HF_PACKAGE_RESIDENT)
    {
        uint32_t was = gun->projectile;
        gun->projectile = g_round;
        InterlockedExchange(&g_roundOk, 1);
        hf->log(mod, "%s: the gun's record fired projectile %u; now our round %u (the gun's package: state %d)", when, was, g_round, model);
        return 1;
    }
    if (noted++ < 8) hf->log(mod, "%s: the round's packages are not resident yet (round %d, blast %d, jet %d, gun %d)", when, state, blast, jet, model);
    return 0;
}

/* ---- the cameras (from the Hydra) ------------------------------------------------------------------------------------- */
/* ---- the cameras: seen through the game's own world-to-screen calls (their field of view, for the sight) --------------- */
#define CAMS 8
static HfFn_CameraWorldToScreen g_w2sNext;
static void* volatile g_cams[CAMS];
static volatile LONG g_camN, g_cameraCalls;
static float* W2SHook(float* out, void* camera, const float* position, int32_t width, int32_t s5)
{
    LONG n = g_camN; int known = 0;
    for (LONG i = 0; i < n && i < CAMS; i++) if (g_cams[i] == camera) { known = 1; break; }
    if (!known && n < CAMS && camera != NULL) { LONG at = InterlockedIncrement(&g_camN) - 1; if (at < CAMS) g_cams[at] = camera; }
    g_cameraCalls++;
    return g_w2sNext != NULL ? g_w2sNext(out, camera, position, width, s5) : out;
}
static void CameraTick(HfMod* mod, float dt)
{
    static float wait, lastFov[CAMS]; static int lines, said;
    if (lines >= 120 || (wait -= dt) > 0) return;       /* 0.7.0: its lines are out: nothing left to read for */
    wait = 0.25f;
    LONG n = g_camN;
    if (n > CAMS) n = CAMS;
    if (n == 0)
    {
        if (!said && g_heldGun != 0) { said = 1; HF_API(mod)->log(mod, "camera: the game has made no world-to-screen call yet (none seen while the Auditor is in hand)"); }
        return;
    }
    for (LONG i = 0; i < n; i++)
    {
        void* cam = g_cams[i];
        float v[4] = {0};   /* +0x28 near, +0x2C far, +0x30 projection type (u32), +0x34 vertical fov */
        if (cam == NULL || !Rd(mod, (uintptr_t)cam + 0x28, v, sizeof v) || !isfinite(v[3])) continue;
        if (fabsf(v[3] - lastFov[i]) > 0.02f * fabsf(lastFov[i]) + 1e-4f)
        {
            lines++;
            HF_API(mod)->log(mod, "camera %ld of %ld (%p): vertical fov %.4f (%.2f deg if radians), near %.3f far %.1f, %ld calls so far; Auditor %s", (long)i, (long)n, cam, (double)v[3],
                (double)(v[3] * 180.0f / HY_PI), (double)v[0], (double)v[1], (long)g_cameraCalls, g_heldGun != 0 ? "in hand" : "not in hand");
            lastFov[i] = v[3];
        }
    }
}
static int CameraWorld(HfMod* mod, void* cam, float w[16], float* fov)
{
    uint8_t c[0x20]; uint64_t sg, worlds = 0; int32_t node; float v;      /* +0x18 its scene graph, +0x20 its node, +0x34 the vertical fov */
    if (!g_buildOk || cam == NULL || !Rd(mod, (uintptr_t)cam + 0x18, c, sizeof c)) return 0;
    memcpy(&sg, c, 8); memcpy(&node, c + 8, 4); memcpy(&v, c + 0x1C, 4);
    if (sg < 0x10000 || node < 0 || node > 4096 || !Rd(mod, (uintptr_t)sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !Rd(mod, (uintptr_t)worlds + (uintptr_t)node * 64u, w, 64)) return 0;
    for (int k = 0; k < 16; k++) if (!isfinite(w[k])) return 0;
    for (int k = 0; k < 3; k++)
    {
        float l = sqrtf(w[4 * k] * w[4 * k] + w[4 * k + 1] * w[4 * k + 1] + w[4 * k + 2] * w[4 * k + 2]);
        if (!(l > 0.2f && l < 5.0f)) return 0;
    }
    if (fabsf(w[12]) > 100000.0f || fabsf(w[13]) > 100000.0f || fabsf(w[14]) > 100000.0f) return 0;
    *fov = v;
    return 1;
}

/* ---- line of sight through the game's own raycast (from the Hydra 0.6.0, proven in play: 4757 casts, no crash) ------------ */
/* ---- 0.6.0: line of sight through the game's own raycast (port/smart-rocket-gun-model/RAYCAST.md) ------------------
 * game.dll keeps the engine's physics query table at +0x3326328; its slot +0x68 is the raycast (helldivers2.exe+0x77DEC0),
 * called the way game.dll's own segment check calls it (game.dll+0x1001950). The query handle game.dll made for "closest
 * hit, static bodies, damage_query" is at Game+0x793A5F0: terrain and rocks, not characters. Every address is game build
 * 25480438's: the bytes game.dll fetches the table with and the raycast's first bytes are checked once, and on any other
 * build line of sight stays off (locks as before). Before each scan the handle's record is read back: at a mission's end
 * the game frees the records but leaves the numbers, and a cast with a freed one crashes inside the game. */
typedef struct HyRayHit { float pos[3], normal[3], distance; uint32_t unit, actor, material, flags; } HyRayHit;      /* 0x2C bytes */
_Static_assert(sizeof(HyRayHit) == 0x2C, "the game writes 0x2C-byte hit records");
typedef uint32_t (*HyRaycastFn)(uint32_t query, const float* from, const float* dir, float length, uint32_t extra, HyRayHit* hits, uint32_t max);
#define HY_RAY_HITS 5u              /* as game.dll's own call */
#define HY_LOS_QUERY 0x793A5F0u     /* Game+: closest, statics, damage_query */
#define HY_LOS_RECS 0x27B9440u      /* helldivers2.exe+: the query records, 20 bytes each */
#define HY_LOS_SCENES 0x27BA870u    /* helldivers2.exe+: the 4 physics worlds, 0xB0 bytes each, the scene at +0x20 */
#define HY_LOS_SETTLE 10            /* scans (0.5 s) every check must pass in a row before the first cast: a world just made settles */
#define HY_LOS_CASTS 24             /* casts a scan at most: held locks first, then the enemies nearest the centre */
#ifdef HY_TEST_CAST
static uint32_t HY_TEST_CAST(uint32_t query, const float* from, const float* dir, float length, uint32_t extra, HyRayHit* hits, uint32_t max);
#endif
static HyRaycastFn g_cast;
static uintptr_t g_losDll, g_losExe;
static int g_losState;              /* 0 not set up yet, 1 ready, -1 off (another build) */
static long g_losCasts;
static const uint8_t k_losFetch[20] = {0x48, 0x8B, 0x45, 0x08, 0x33, 0xD2, 0xB9, 0x2B, 0xB8, 0x26, 0x4C, 0xFF, 0xD0, 0x48, 0x89, 0x05, 0x4B, 0x87, 0xE3, 0x02};
static const uint8_t k_losHead[16] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70};
static int LosSetUp(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (g_losState != 0) return g_losState;
    if (!HY_LOS || hf->module_base == NULL) { g_losState = -1; return -1; }
    uintptr_t dll = hf->module_base("game.dll", NULL), exe = hf->module_base("helldivers2.exe", NULL);
    if (dll == 0) return 0;                                   /* not loaded yet: asked again at the next scan */
    if (exe == 0) exe = (uintptr_t)GetModuleHandleA(NULL);
    uint8_t fetch[20], head[16]; uint64_t api = 0, cast = 0;
    if (!Rd(mod, dll + 0x4EDBC9u, fetch, sizeof fetch) || memcmp(fetch, k_losFetch, sizeof fetch) != 0)
    { g_losState = -1; hf->log(mod, "line of sight: game.dll is not build 25480438's where the raycast is fetched: off (enemies behind terrain can be locked, as before)"); return -1; }
    if (!Rd(mod, dll + 0x3326328u, &api, 8) || api < 0x10000) return 0;     /* the game has not fetched its table yet */
    if (!Rd(mod, (uintptr_t)api + 0x68u, &cast, 8) || cast != exe + 0x77DEC0u || !Rd(mod, (uintptr_t)cast, head, sizeof head) || memcmp(head, k_losHead, sizeof head) != 0)
    { g_losState = -1; hf->log(mod, "line of sight: the raycast is not where build 25480438 has it: off (enemies behind terrain can be locked, as before)"); return -1; }
    g_losDll = dll; g_losExe = exe;
#ifdef HY_TEST_CAST
    g_cast = HY_TEST_CAST;
#else
    g_cast = (HyRaycastFn)(uintptr_t)cast;
#endif
    g_losState = 1;
    hf->log(mod, "line of sight: the game's raycast found (helldivers2.exe+0x77DEC0): enemies behind terrain or rocks are not locked");
    return 1;
}
/* The query handle for this scan, or 0 (and why) when a cast is not safe now: no cast is made then. */
static uint32_t LosQuery(HfMod* mod, const char** why)
{
    const HfApi* hf = HF_API(mod);
    int st = LosSetUp(mod);
    if (st != 1) { *why = st < 0 ? "off on this game build" : "the game's raycast is not set up yet"; return 0; }
    if (hf->size < offsetof(HfApi, game_state) + sizeof(void*) || hf->game_state == NULL || hf->game_state(mod) != HF_STATE_MISSION) { *why = "not in a mission"; return 0; }
    uint64_t game = 0, world = 0; uint32_t h = 0, rec[5];
    if (!Rd(mod, g_losDll + 0x3326340u, &game, 8) || game < 0x10000 || !Rd(mod, (uintptr_t)game + 0x10E8u, &world, 8) || world == 0) { *why = "no game world"; return 0; }
    if (!Rd(mod, (uintptr_t)game + HY_LOS_QUERY, &h, 4) || !(h & 0x80000000u) || (h & 0x7FFFFFFFu) >= 4096u) { *why = "no query handle"; return 0; }
    if (!Rd(mod, g_losExe + HY_LOS_RECS + (uintptr_t)(h & 0x7FFFFFFFu) * 20u, rec, sizeof rec) || rec[0] >= 4u || rec[1] != 1u || rec[2] != 3u ||
        rec[3] != 0x393D9518u || rec[4] != 0x80000009u) { *why = "the query is freed (a mission ending)"; return 0; }
    uint64_t scene = 0;           /* review: the cast reads its world's scene (exe+0x27BA870 + world*0xB0 + 0x20) and crashes on none */
    if (!Rd(mod, g_losExe + HY_LOS_SCENES + (uintptr_t)rec[0] * 0xB0u + 0x20u, &scene, 8) || scene < 0x10000) { *why = "the physics world is not up"; return 0; }
    *why = NULL;
    return h;
}
/* 1: static geometry between `from` and `to` (more than HY_LOS_MARGIN before `to`); 0: clear, or not known */
static int LosBlocked(uint32_t h, const float from[3], const float to[3])
{
    float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]}, len = HyLen(d), dir[3];
    if (h == 0 || g_cast == NULL || !HyFinite3(from) || !(len > 0.05f) || !(len < 2000.0f)) return 0;
    for (int k = 0; k < 3; k++) dir[k] = d[k] / len;
    HyRayHit hits[HY_RAY_HITS];
    memset(hits, 0, sizeof hits);
    uint32_t n = g_cast(h, from, dir, len, 0, hits, HY_RAY_HITS);
    g_losCasts++;
    return n > 0 && isfinite(hits[0].distance) && hits[0].distance >= 0.0f && hits[0].distance < len - HY_LOS_MARGIN;
}
/* The query for this update, once every check passed AD_LOS_SETTLE updates in a row (a world just made settles); 0: no cast */
#define AD_LOS_SETTLE 30
static uint32_t g_losH;
static const char* g_losWhy = "(start)";
static const char* LastLog(HfMod* mod) { const char* w = HF_API(mod)->last_log != NULL ? HF_API(mod)->last_log(mod) : NULL; return w != NULL ? w : "(no reason given)"; }
static void LosTick(HfMod* mod)
{
    static int good, lines; static const char* was = "(start)";
    const char* why = NULL; uint32_t h = AD_LOS ? LosQuery(mod, &why) : 0;
    if (!AD_LOS) why = "off in config.h";
    if (h == 0) good = 0;
    else if (good < AD_LOS_SETTLE) { good++; h = 0; why = "the mission's world settling"; }
    g_losH = h; g_losWhy = why;
    if (why != was && lines++ < 60)
        HF_API(mod)->log(mod, why ? "raycast: not used now (%s): locks see through terrain, rounds do not bend round anything" : "raycast: in use for the lock and the rounds%s", why ? why : "");
    was = why;
}
/* dodge.h's look: the first static thing on the line (`user` = the query handle) */
static HyRayHit g_lastHit;
static int DodgeCast(void* user, const float from[3], const float dir[3], float length, float* at)
{
    uint32_t h = *(const uint32_t*)user;
    HyRayHit hits[HY_RAY_HITS];
    if (h == 0 || g_cast == NULL || !HyFinite3(from) || !HyFinite3(dir) || !(length > 0.01f) || !(length < 2000.0f)) return 0;
    memset(hits, 0, sizeof hits);
    uint32_t n = g_cast(h, from, dir, length, 0, hits, HY_RAY_HITS);
    g_losCasts++;
    if (n > 0 && isfinite(hits[0].distance) && hits[0].distance >= 0.0f && hits[0].distance < length)
    {
        g_lastHit = hits[0];
        if (at != NULL) *at = hits[0].distance;
        return 1;
    }
    return 0;
}

/* ---- enemies: the living ones of the health records (from the Hydra, without its size split) ----------------------------- */
#define CANDS 256
static HyCand g_cands[CANDS];
static ULONGLONG g_scanAt, g_scanTry; static int g_scanN;
static int ScanEnemies(HfMod* mod)
{
    HfHealthManager* hm = hf_global_HealthManager(mod);
    uint8_t h[0x40]; uint32_t count; uint64_t descriptors, records;
    int n = 0;
    g_scanAt = 0; g_scanTry = GetTickCount64();
    if (!g_buildOk || hm == NULL || !Rd(mod, (uintptr_t)hm + 0x1020, h, sizeof h)) return -1;
    memcpy(&count, h, 4); memcpy(&descriptors, h + 0x28, 8); memcpy(&records, h + 0x38, 8);
    if (count > 65536u) return -1;
    BlocksNew();
    for (uint32_t i = 0; i < count && n < CANDS; i++)
    {
        uint64_t descriptor = 0, resource; uint8_t d[24]; uint32_t entity, unit, life = 9;
        if (!RdB(mod, (uintptr_t)descriptors + (uintptr_t)i * 8, &descriptor, 8) || !RdB(mod, (uintptr_t)descriptor, d, sizeof d)) continue;
        memcpy(&resource, d, 8); memcpy(&entity, d + 8, 4); memcpy(&unit, d + 12, 4);
        if (!HyIsEnemy(resource, kHyEnemies, sizeof kHyEnemies / sizeof kHyEnemies[0])) continue;
        if (!Rd(mod, (uintptr_t)records + (uintptr_t)i * 0x1B8 + 0x19C, &life, 4) || life >= 2 || !AliveBy(mod, entity, RdB)) continue;
        HyCand* c = &g_cands[n];
        c->entity = entity; c->unit = unit; c->big = HyIsEnemy(resource, kHyBig, sizeof kHyBig / sizeof kHyBig[0]);
        if (UnitPose(mod, unit, c->pos, NULL)) n++;
    }
    g_scanAt = GetTickCount64(); g_scanN = n;
    return n;
}
/* the last scan if it is under 0.1 s old (a failed one too: no rescan for every round that ends in one update) */
static int RecentEnemies(HfMod* mod) { return g_scanTry != 0 && GetTickCount64() - g_scanTry < 100 ? (g_scanAt != 0 ? g_scanN : -1) : ScanEnemies(mod); }

/* ---- our blasts, and the shooter's safety (the Hydra's rule) ----------------------------------------------------------- */
typedef struct Blast { float pos[3]; ULONGLONG at; } Blast;
#define BLASTS 16
static Blast g_blasts[BLASTS];
static int g_blastNext;
static void OnExplosion(HfMod* mod, const HfExplosionEvent* e, void* user)
{
    (void)mod; (void)user;
    if (e == NULL || e->type == 0 || e->type != g_blast) return;
    Blast* b = &g_blasts[g_blastNext]; g_blastNext = (g_blastNext + 1) % BLASTS;
    memcpy(b->pos, e->position, sizeof b->pos); b->at = GetTickCount64();
    if (b->at == 0) b->at = 1;
}
static void OnDamagePre(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    static int lines;
    (void)user;
    uint32_t me = (uint32_t)g_avatar;
    if (e == NULL || me == 0 || e->damage.target != me) return;
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < BLASTS; i++)
    {
        const Blast* b = &g_blasts[i];
        if (b->at == 0) continue;
        float d[3] = {e->damage.position[0] - b->pos[0], e->damage.position[1] - b->pos[1], e->damage.position[2] - b->pos[2]};
        if (!HyOwnBlastSafe(now, b->at, HyLen(d), AD_SAFE_MS, AD_SAFE_M, e->damage.kind)) continue;
        e->cancel = 1;
        if (lines++ < 40) HF_API(mod)->log(mod, "safety: cancelled %d damage on you (kind %u, %.1f m from our blast)", e->damage.amount, e->damage.kind, (double)HyLen(d));
        return;
    }
}

/* ---- the lock: one enemy, always while the gun is in hand ------------------------------------------------------------ */
static HyLockState g_lock;
static struct { int locked; float build, range; } g_ledLock;   /* 0.3.0: what the gun's screen shows of the lock (ad_ledger.h) */
typedef struct Hud { int show, locked, have; float dx, dy, t; ULONGLONG at; int red; float gx, gy, ga; } Hud;      /* 0.6.7: red; the circle where the gun points: place, 0..1 */
static Hud g_hudState;
static SRWLOCK g_hudLock = SRWLOCK_INIT;
static int g_screen;
static volatile LONG g_screenClosed, g_hudDraws, g_hudHidden;   /* 0.4.5: 1 game not in front, 2 a menu (cursor shows): told by the update */
static void HudSet(const Hud* h) { AcquireSRWLockExclusive(&g_hudLock); g_hudState = *h; ReleaseSRWLockExclusive(&g_hudLock); }
/* The target a round fired now takes: the lock when it is locked and alive, else none (it flies straight) */
static AdTarget LockedTarget(HfMod* mod)
{
    AdTarget t = {0, 0, 0};
    if (g_lock.n == 1 && g_lock.l[0].locked && EntityAlive(mod, g_lock.l[0].entity)) { t.entity = g_lock.l[0].entity; t.unit = g_lock.l[0].unit; t.big = g_lock.l[0].big; }
    return t;
}
/* 0.6.7: what your Helldiver's body does, from the layers the scene hook reads each frame (AdMagFrame): offsets of their states */
static struct { ULONGLONG at; uint32_t l[4]; } g_body;
static void BodySee(uint32_t l0, uint32_t l8, uint32_t l9, uint32_t l10) { g_body.l[0] = l0; g_body.l[1] = l8; g_body.l[2] = l9; g_body.l[3] = l10; g_body.at = GetTickCount64(); }
static AdFrame g_frame = {1e7f, 0, 0, 0, 0};
/* 0.6.7: the display once the lock is done with this update. `h`: the frame as it is drawn when gun and camera agree; `view`: the camera's, or NULL */
static void FrameSay(HfMod* mod, Hud* h, int agree, const HyView* view, const float gf[3], float dt)
{
    static Hud good; static int was = -1, lines; static float busySaid;
    const HfApi* hf = HF_API(mod); float x = 0, y = 0; int may = 0, doing = 0, seen = view != NULL && AdFrameCircle(view, gf, AD_LOCK_HALF_W, AD_LOCK_HALF_H, &x, &y);
    int fresh = g_body.at != 0 && GetTickCount64() - g_body.at < 200, body = fresh && AdBodyFree(g_body.l[0], g_body.l[1], g_body.l[2], g_body.l[3]);
    if (!agree && AD_RED_FRAME)
    {
        uint32_t me = (uint32_t)g_avatar;
        may = seen && body;
        doing = may && ((GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0 || (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0 || HdAimHeld(hf, mod, me) == 1 || HdFireHeld(hf, mod, me) == 1);
    }
    AdFrameOut o = AdFrameStep(&g_frame, agree, may, doing, x, y, dt, AD_RED_HOLD_S, AD_RED_LINGER_S);
    if (o.show == 1) { good = *h; good.ga = 0; }
    else if (o.show == 3) *h = good;
    else memset(h, 0, sizeof *h);
    if (o.show) { h->show = 1; h->at = GetTickCount64(); h->red = o.show == 2; if (seen && o.show != 3) { h->gx = o.gx; h->gy = o.gy; h->ga = o.ga; } }
    HudSet(h);
    if (o.show != 3 && o.show != was && lines < 80)
    {
        if (o.show == 2) { lines++; hf->log(mod, "frame: red, the gun points off the camera (%s; circle at %.0f %.0f)", doing ? "you aim or fire" : "it just swung off", (double)x, (double)y); }
        else if (o.show == 1 && was == 2) { lines++; hf->log(mod, "frame: green again (circle from %.0f %.0f)", (double)x, (double)y); }
        else if (o.show == 0 && was == 2) { lines++; hf->log(mod, "frame: hidden (%s; layers 0 / 8 / 9 / 10 at +%X / +%X / +%X / +%X)", !seen ? "no camera to draw it in" : !fresh ? "the body's state does not read" : body ? "neither aiming nor firing" : "the body is busy", g_body.l[0], g_body.l[1], g_body.l[2], g_body.l[3]); }
        was = o.show;
    }
    /* red was called for and the body says no: which layer (a state we do not know would show here) */
    static int busyLines; busySaid = !agree && seen && !body && g_frame.out < AD_RED_LINGER_S ? busySaid + dt : 0;
    if (busySaid > 0.3f && busyLines < 25) { busySaid = -5.0f; busyLines++; hf->log(mod, "frame: not red, %s (layers 0 / 8 / 9 / 10 at +%X / +%X / +%X / +%X)", fresh ? "the body is busy" : "the body's state does not read", g_body.l[0], g_body.l[1], g_body.l[2], g_body.l[3]); }
}
static void LockTick(HfMod* mod, float dt)
{
    static float wait, acc, away; static uint32_t lastGun; static HySeen seen[CANDS]; static int nSeen, mode = -9, lines, lines2, lastLocked = -1; static float sideSaid;
    static HyView view, picture; static LONG camAt; static void* camGood;      /* 0.6.7: the camera the gun last pointed along, and its picture now */
    const HfApi* hf = HF_API(mod);
    Hud h; memset(&h, 0, sizeof h);
    uint32_t gun = (uint32_t)g_heldGun, unit = 0; float gw[16];
    if (g_screen > 0 && InterlockedExchange(&g_screenClosed, 0)) hf->screen_show(mod, g_screen, 1);
    if (gun != lastGun) { lastGun = gun; g_lock.n = 0; acc = 0; wait = 0; away = 0; camGood = NULL; AdFrameNew(&g_frame); }
    if (!g_buildOk || gun == 0 || EntityOf(mod, gun, &unit) == 0 || !UnitWorld(mod, unit, gw)) { g_lock.n = 0; nSeen = 0; g_ledLock.locked = 0; g_ledLock.build = 0; HudSet(&h); return; }
    if (!(dt > 0.0f)) dt = 0.0f;
    if (dt > 0.1f) dt = 0.1f;
    float gf[3] = {gw[4], gw[5], gw[6]};
    int active = 0, cams = 0, pictured = 0; float nearest = -1.0f, off = -2.0f;
    LONG n = g_camN;
    if (n > CAMS) n = CAMS;
    if (!HyNorm(gf)) n = 0;
    if (camAt >= n) camAt = 0;
    for (LONG j = 0; j < n && !active; j++)          /* the camera we aimed with last time first */
    {
        LONG i = j == 0 ? camAt : j <= camAt ? j - 1 : j;
        float cw[16], fov = 0;
        if (!CameraWorld(mod, g_cams[i], cw, &fov)) continue;
        cams++;
        float d[3] = {cw[12] - gw[12], cw[13] - gw[13], cw[14] - gw[14]}, l = HyLen(d);
        if (nearest < 0 || l < nearest) nearest = l;
        HyView v;
        if (l > AD_CAM_M || !HyViewCam(cw, fov, &v)) continue;
        if (HyAlong(&v, gf)) { active = 1; camAt = i; view = picture = v; camGood = g_cams[i]; pictured = 1; }
        else { off = HyDot(v.fwd, gf); if (g_cams[i] == camGood) { picture = v; pictured = 1; } }
    }
    if (active != mode && lines++ < 120)
    {
        mode = active;
        hf->log(mod, active ? "lock: on (a camera %.2f m from the gun looks along it; %d camera(s) read)" : "lock: off, no camera near the gun looks along it (the nearest %.2f m; %d camera(s) read)", (double)nearest, cams);
    }
    /* a gun that seems to point far aside for long while you hold it: said in the log, should a camera ever look along another axis */
    sideSaid = !active && off > -1.5f && cams > 0 && nearest >= 0 && nearest <= AD_CAM_M ? sideSaid + dt : 0;
    if (sideSaid > 5.0f && lines2 < 20) { sideSaid = -20.0f; lines2++; hf->log(mod, "lock: off for 5 s: the gun points %.0f deg off where the camera looks", (double)(acosf(fmaxf(-1.0f, fminf(1.0f, off))) * 57.29578f)); }
    if (!active)
    {
        if ((away += dt) > AD_GRACE_S) { g_lock.n = 0; g_ledLock.locked = 0; g_ledLock.build = 0; }      /* 0.6.7: the gun's own screen went on saying LOCKED */
        FrameSay(mod, &h, 0, pictured ? &picture : NULL, gf, dt);
        return;
    }
    away = 0; acc += dt;
    if ((wait -= dt) <= 0)
    {
        wait = 0.05f;
        int found = ScanEnemies(mod);
        if (found < 0) { if (acc > 0.1f) acc = 0.1f; }
        else
        {
            static int hidLines, hidWas = -1;
            int hidden = 0;
            nSeen = 0;
            for (int i = 0; i < found && nSeen < CANDS; i++)
            {
                float p[3] = {g_cands[i].pos[0], g_cands[i].pos[1], g_cands[i].pos[2] + AdAimUp(g_cands[i].unit, g_cands[i].pos[2], g_cands[i].big)}, dx, dy, depth;
                HySeen* e = &seen[nSeen++];
                e->entity = g_cands[i].entity; e->unit = g_cands[i].unit; e->in = 0; e->keep = 0; e->off = 1e9f; e->big = g_cands[i].big;
                if (HyProject(&view, p, &dx, &dy, &depth) && depth <= AD_RANGE)
                {
                    e->off = sqrtf(dx * dx + dy * dy);
                    e->in = fabsf(dx) <= AD_LOCK_HALF_W && fabsf(dy) <= AD_LOCK_HALF_H;
                    e->keep = fabsf(dx) <= AD_KEEP_HALF_W && fabsf(dy) <= AD_KEEP_HALF_H;
                }
            }
            /* line of sight, nearest the centre first and the held lock always; it stops once the held one and the best
             * clear one in the lock area are known (DESIGN: "asked nearest first and stops at the first clear one") */
            if (g_losH != 0)
            {
                int order[CANDS], no = 0, clearIn = 0, heldDone = g_lock.n == 0;
                for (int i = 0; i < nSeen; i++) if (seen[i].in || seen[i].keep) order[no++] = i;
                for (int a = 1; a < no; a++)
                {
                    int x = order[a], b = a - 1;
                    for (; b >= 0 && seen[order[b]].off > seen[x].off; b--) order[b + 1] = order[b];
                    order[b + 1] = x;
                }
                for (int a = 0, casts = 0; a < no && casts < 16 && !(clearIn && heldDone); a++)
                {
                    HySeen* e = &seen[order[a]];
                    int held = g_lock.n == 1 && e->entity == g_lock.l[0].entity;
                    if (!e->in && !held) continue;
                    float p[3] = {g_cands[order[a]].pos[0], g_cands[order[a]].pos[1], g_cands[order[a]].pos[2] + AdAimUp(g_cands[order[a]].unit, g_cands[order[a]].pos[2], g_cands[order[a]].big)};
                    casts++;
                    if (LosBlocked(g_losH, view.pos, p)) { e->in = 0; e->keep = 0; hidden++; }
                    else if (e->in) clearIn = 1;
                    if (held) heldDone = 1;
                }
            }
            if (hidden != hidWas && hidLines++ < 80) hf->log(mod, "line of sight: %d enemy(ies) near the crosshair behind terrain or rocks (%ld casts so far)", hidden, g_losCasts);
            hidWas = hidden;
            int locked = AdLockStep(&g_lock, seen, nSeen, acc, AD_LOCK_S, AD_GRACE_S, AD_SWITCH);
            acc = 0;
            if (locked != lastLocked && lines2++ < 120)
            {
                if (locked) hf->log(mod, "lock: locked %08x (%d living enemies read)", g_lock.l[0].entity, nSeen);
                else hf->log(mod, "lock: none (%d living enemies read)", nSeen);
            }
            lastLocked = locked;
        }
    }
    g_ledLock.locked = 0; g_ledLock.build = 0;
    if (g_lock.n == 1 && EntityAlive(mod, g_lock.l[0].entity))
    {
        float p[3], dx, dy, depth;
        if (UnitPose(mod, g_lock.l[0].unit, p, NULL))
        {
            float r3[3] = {p[0] - gw[12], p[1] - gw[13], p[2] - gw[14]};
            g_ledLock.range = HyLen(r3); g_ledLock.locked = g_lock.l[0].locked; g_ledLock.build = g_lock.l[0].locked ? 1.0f : fminf(1.0f, g_lock.l[0].t / AD_LOCK_S);
            p[2] += AdAimUp(g_lock.l[0].unit, p[2], g_lock.l[0].big);
            if (HyProject(&view, p, &dx, &dy, &depth)) { h.have = 1; h.dx = dx; h.dy = dy; h.locked = g_lock.l[0].locked; h.t = g_lock.l[0].locked ? 1.0f : fminf(1.0f, g_lock.l[0].t / AD_LOCK_S); }
        }
    }
    FrameSay(mod, &h, 1, pictured ? &picture : NULL, gf, dt);
}

/* ---- the display: the lock area's corners and a small green M4 chevron on the lock (overlay thread) ---------------------- */
static void HudBar(const HfDraw* d, float x0, float y0, float x1, float y1, HfColour c) { d->rect(x0, y0, x1, y1, c, 0, 0.0f); }
static void HudChevron(const HfDraw* d, float x, float y, float r, HfColour c, HfColour fill, float th)
{
    /* M4: a V opening upward under the target's point, a small diamond above it (sketch\R1_sheet_marker.png) */
    HfPoint v[3] = {{x - r, y - r * 0.15f}, {x, y + r * 0.75f}, {x + r, y - r * 0.15f}};
    HfPoint dm[4] = {{x, y - r * 0.95f}, {x + r * 0.32f, y - r * 0.6f}, {x, y - r * 0.25f}, {x - r * 0.32f, y - r * 0.6f}};
    if (d->lines == NULL || d->polygon == NULL) { d->rect(x - r * 0.5f, y - r * 0.5f, x + r * 0.5f, y + r * 0.5f, fill, c, th); return; }
    d->lines(v, 3, HF_RGBA(0, 18, 6, 220), th + 2.5f, 0);       /* a dark outline so it reads on bright ground */
    d->lines(v, 3, c, th, 0);
    d->polygon(dm, 4, fill);
    d->lines(dm, 4, c, 1.5f, 1);
}
static int HudDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    Hud h;
    (void)user; (void)dt;
    if (in != NULL && in->closing) { InterlockedExchange(&g_screenClosed, 1); return 0; }
    if (d == NULL || d->size < offsetof(HfDraw, text_width) || d->rect == NULL) return 1;
    AcquireSRWLockShared(&g_hudLock); h = g_hudState; ReleaseSRWLockShared(&g_hudLock);
    if (!h.show || GetTickCount64() - h.at > 300) return 1;
    if (AD_HUD_MENU_HIDE)   /* 0.4.5 (user 12-18: "crosshair stays on in escape menu"): nothing drawn while a menu is up (the mouse cursor shows) or the game is not in front */
    {
        static volatile LONG said; DWORD pid = 0; CURSORINFO ci; memset(&ci, 0, sizeof ci); ci.cbSize = sizeof ci;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        int away = pid != GetCurrentProcessId(), menu = GetCursorInfo(&ci) && (ci.flags & CURSOR_SHOWING) && ci.hCursor != NULL;
        if (away || menu)
        {
            if (InterlockedIncrement(&said) <= 5) g_hudHidden = away ? 1 : 2;   /* logged by the update (not from the draw) */
            return 1;
        }
    }
    InterlockedIncrement(&g_hudDraws);
    const HfColour green = HF_RGBA(70, 255, 120, 245), greenFill = HF_RGBA(70, 255, 120, 200), faint = HF_RGBA(70, 255, 120, 110), dim = HF_RGBA(160, 230, 180, 150), corner = h.red ? HF_RGBA(255, 58, 44, 245) : faint;
    float cx = d->width * 0.5f, cy = 540.0f, a = AD_FRAME_ARM;
    for (int k = 0; k < 4; k++)            /* the lock area's corners (AD_LOCK_HALF_W / H) */
    {
        float sx = k & 1 ? 1.0f : -1.0f, sy = k & 2 ? 1.0f : -1.0f, px = cx + sx * AD_LOCK_HALF_W, py = cy + sy * AD_LOCK_HALF_H;
        HudBar(d, fminf(px, px - sx * a), py - 0.8f, fmaxf(px, px - sx * a), py + 0.8f, corner);
        HudBar(d, px - 0.8f, fminf(py, py - sy * a), px + 0.8f, fmaxf(py, py - sy * a), corner);
    }
    if (h.ga > 0.0f && d->circle != NULL)          /* 0.6.7: where the gun points */
    {
        uint32_t al = (uint32_t)(235.0f * fminf(h.ga, 1.0f)); HfColour c = h.red ? HF_RGBA(255, 58, 44, al) : HF_RGBA(70, 255, 120, al);
        d->circle(cx + h.gx, cy + h.gy, AD_GUN_R, 0, c, 1.7f); d->circle(cx + h.gx, cy + h.gy, 1.5f, c, 0, 0.0f);
    }
    if (h.have)
    {
        float x = cx + h.dx, y = cy + h.dy;
        if (h.locked) HudChevron(d, x, y, AD_MARK_R, green, greenFill, 2.5f);
        else HudChevron(d, x, y, AD_MARK_R * (1.6f - 0.6f * h.t), dim, 0, 1.5f);
    }
    return 1;
}
static void HudRegister(HfMod* mod)
{
    static HfScreen screen;
    const HfApi* hf = HF_API(mod);
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || hf->add_screen == NULL || hf->screen_show == NULL)
    { hf->log(mod, "lock display: this loader has no overlay screens: locks work, nothing is drawn"); return; }
    screen.size = sizeof screen; screen.name = "Auditor lock"; screen.draw = HudDraw;
    g_screen = hf->add_screen(mod, &screen);
    if (g_screen <= 0) { hf->log(mod, "lock display: the screen was refused (%s): locks work, nothing is drawn", LastLog(mod)); return; }
    hf->screen_show(mod, g_screen, 1);
    hf->log(mod, "lock display: screen %d, drawn while the Auditor is in your hands", g_screen);
}

/* ---- our rounds in the projectile pool: speed up, steer to the lock, bend round what is in the way ------------------------ */
typedef struct Tracked
{
    int slot; AdTarget tgt; float distance; ULONGLONG since; int steered, boosted, braked, lost, retook;
    DgState dg; int haveLast; float first[3], last[3], pos[3], turned, topSpeed, life;
    int haveT; float tpos[3];          /* the target where it was last seen (a round that kills it still counts as a hit) */
    float dir[3], sp, step;              /* the way and speed WRITTEN last update, and that update's length */
    int mate, waiting; uint32_t gunNet; /* 0.6.5: a teammate's round; still waiting for their word of its target; its gun's network id */
} Tracked;
#define TRACKED 48
static Tracked g_tracked[TRACKED];
static int g_trackedN;
/* 0.6.5: teammates' rounds in a list, casts and log lines of their own, so theirs never take anything from yours (ad_mates.h) */
#define MATE_TRACKED 96             /* three teammates, 5 rounds a second, 6 s each: 90 */
#define MATE_LINES 40                /* a mission */
static Tracked g_mateTracked[MATE_TRACKED];
static int g_mateTrackedN;
static struct { long seen, steered, enemy, ended, told, late, gone, straight, full; int lines; } g_mateShots;      /* this mission */
static int MateShot(HfMod* mod, int slot, uint32_t source, const float f[14], ULONGLONG now);
static void MateWord(HfMod* mod, Tracked* t, ULONGLONG now);
static void MateShotsSay(HfMod* mod);
static uintptr_t g_pool;
static uint32_t g_counter;
static int g_poolHeld;
static long g_shots;
/* what the rounds ended on: the proof of whether the raycast sees trees (DESIGN "UNTESTED in game") */
enum { END_ENEMY, END_STATIC, END_UNSEEN, END_EXPIRED, END_OTHER, END_KINDS };
static const char* const kEnd[END_KINDS] = {"at an enemy", "on terrain / rock / wall the raycast sees", "on something the raycast does NOT see (a tree? a body? a teammate?)", "expired in the air", "not known (no raycast now)"};
static long g_ends[END_KINDS];
static int g_endCasts;               /* casts by TrackEnd this update: at most 8 */

static float Deg(float cosine) { return acosf(fmaxf(-1.0f, fminf(1.0f, cosine))) * 180.0f / HY_PI; }
static Tracked* Track(HfMod* mod, Tracked* list, int* count, int most, int slot, AdTarget tgt, const float f[14], ULONGLONG now)
{
    if (*count >= most) { HF_API(mod)->log(mod, "track: %d rounds followed already: slot %d flies on unfollowed", most, slot); return NULL; }
    Tracked* t = &list[(*count)++];
    memset(t, 0, sizeof *t);
    t->slot = slot; t->tgt = tgt; t->distance = f[12]; t->since = now; t->life = f[13];
    DgInit(&t->dg);
    memcpy(t->pos, f, sizeof t->pos);
    float way[3] = {f[3], f[4], f[5]};
    t->topSpeed = HyLen(way);
    if (HyFinite3(way) && HyNorm(way)) { memcpy(t->first, way, sizeof way); memcpy(t->last, way, sizeof way); memcpy(t->dir, way, sizeof way); t->haveLast = 1; }
    t->sp = t->topSpeed; t->step = 1.0f / 60.0f;
    return t;
}
/* the distance from p to the segment a..b */
static float SegDist(const float p[3], const float a[3], const float b[3])
{
    float ab[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, ap[3] = {p[0] - a[0], p[1] - a[1], p[2] - a[2]}, l2 = HyDot(ab, ab);
    float k = l2 > 1e-9f ? HyDot(ap, ab) / l2 : 0.0f; k = k < 0 ? 0 : k > 1 ? 1 : k;
    float q[3] = {ap[0] - ab[0] * k, ap[1] - ab[1] * k, ap[2] - ab[2] * k};
    return HyLen(q);
}
static void TrackEnd(HfMod* mod, const Tracked* t, ULONGLONG now, const char* end)
{
    static int lines;
    const HfApi* hf = HF_API(mod);
    /* where it ended: it was last read at pos and flew at most one more update along the way we wrote (dir) */
    float reach = fminf(25.0f, fmaxf(4.0f, t->sp * t->step * 1.5f)), tip[3], nearD = -1.0f, staticAt = -1.0f, blastD = -1.0f; uint32_t nearE = 0;
    HyRayHit hit; memset(&hit, 0, sizeof hit);
    for (int k = 0; k < 3; k++) tip[k] = t->pos[k] + t->dir[k] * reach;
    int nearBig = 0;
    if (t->haveT)                                    /* its own target, alive or just killed by it */
    {
        float q[3] = {t->tpos[0], t->tpos[1], t->tpos[2] + AdAimUp(t->tgt.unit, t->tpos[2], t->tgt.big)}, d = SegDist(q, t->pos, tip);
        if (isfinite(d)) { nearD = d; nearE = t->tgt.entity; nearBig = t->tgt.big; }
    }
    int found = RecentEnemies(mod);
    for (int i = 0; i < found; i++)
    {
        float q[3] = {g_cands[i].pos[0], g_cands[i].pos[1], g_cands[i].pos[2] + AdAimUp(g_cands[i].unit, g_cands[i].pos[2], g_cands[i].big)}, d = SegDist(q, t->pos, tip);
        if (isfinite(d) && (nearD < 0 || d < nearD)) { nearD = d; nearE = g_cands[i].entity; nearBig = g_cands[i].big; }
    }
    for (int i = 0; i < BLASTS; i++)                 /* our blast this moment near its last stretch: it hit something */
    {
        const Blast* b = &g_blasts[i];
        if (b->at == 0 || now - b->at > 250) continue;
        float d = SegDist(b->pos, t->pos, tip);
        if (isfinite(d) && (blastD < 0 || d < blastD)) blastD = d;
    }
    uint32_t h = g_losH; float at = 0;
    if (h != 0 && t->haveLast && g_endCasts < 8) { g_endCasts++; if (DodgeCast(&h, t->pos, t->dir, reach, &at)) { staticAt = at; hit = g_lastHit; } }
    float flew = (float)(now - t->since) / 1000.0f;
    int kind = strcmp(end, "it ended (hit or expired)") != 0 ? END_OTHER : t->life > 0 && flew >= t->life - 0.15f ? END_EXPIRED :
        nearD >= 0 && nearD < (nearBig ? 7.0f : 2.5f) ? END_ENEMY : staticAt >= 0 ? END_STATIC : h == 0 ? END_OTHER : END_UNSEEN;
    if (t->mate)
    {
        g_mateShots.ended++; g_mateShots.enemy += kind == END_ENEMY;
        if (g_mateShots.lines++ < MATE_LINES)
            hf->log(mod, "co-op: a teammate's round in slot %d done after %.2f s, %.1f m flown, steered %d updates; ended %s (%s), nearest enemy %.1f m (%08x)", t->slot, (double)flew, (double)t->distance, t->steered, kEnd[kind], end, (double)nearD, nearE);
        return;
    }
    g_ends[kind]++;
    if (lines++ < 200)
        hf->log(mod, "round: slot %d%s done after %.2f s, %.1f m flown, top speed %.0f m/s (boosted %d, braked %d updates), steered %d updates, turned %.0f deg in all; dodges %d, nowhere clear %d, casts %d; ended %s (%s): "
            "nearest enemy %.1f m from its last %.1f m (%08x%s), our blast %.1f m from it (-1: none), static hit %.1f m ahead (-1: none; unit %08x actor %08x material %08x flags %x)",
            t->slot, t->tgt.entity ? "" : " (no lock)", (double)flew, (double)t->distance, (double)t->topSpeed, t->boosted, t->braked, t->steered, (double)t->turned, t->dg.dodges, t->dg.stuck, t->dg.casts,
            kEnd[kind], end, (double)nearD, (double)reach, nearE, nearBig ? ", big" : "", (double)blastD, (double)staticAt, hit.unit, hit.actor, hit.material, hit.flags);
    long all = 0; for (int k = 0; k < END_KINDS; k++) all += g_ends[k];
    if (all % 20 == 0)
        hf->log(mod, "rounds so far: %ld; %ld at enemies, %ld on things the raycast sees, %ld on things it does NOT see, %ld expired, %ld not known",
            all, g_ends[END_ENEMY], g_ends[END_STATIC], g_ends[END_UNSEEN], g_ends[END_EXPIRED], g_ends[END_OTHER]);
}
static void NewShot(HfMod* mod, uintptr_t sys, int slot, ULONGLONG now)
{
    static int lines;
    float f[14] = {0}; uint32_t source = 0;
    uintptr_t flight = sys + PS_FLIGHT + (uintptr_t)slot * 0x70;
    uint16_t flags = 0;
    if (!Rd(mod, sys + PS_FLAGS + (uintptr_t)slot * 2, &flags, 2) || !(flags & 2) || (flags & 1)) return;     /* already over: not followed */
    if (!Rd(mod, flight, f, sizeof f) || !HyFinite3(f) || !HyFinite3(f + 3) || HyLen(f + 3) < 1.0f) return;
    Rd(mod, sys + PS_SOURCE + (uintptr_t)slot * 0x24 + 0x0C, &source, 4);
    uint32_t gun = (uint32_t)g_heldGun;
    if ((gun == 0 || source != gun) && MateShot(mod, slot, source, f, now)) return;
    if (gun == 0 || source != gun) { if (lines++ < 40) HF_API(mod)->log(mod, "pool: a round of ours in slot %d from %08x, not the gun in your hands (%08x): left alone", slot, source, gun); return; }
    g_shots++;
    AdTarget tgt = LockedTarget(mod);
    Tracked* t = Track(mod, g_tracked, &g_trackedN, TRACKED, slot, tgt, f, now);
    if (t != NULL && lines++ < 60)
    {
        if (tgt.entity) HF_API(mod)->log(mod, "pool: round %ld in slot %d follows the lock %08x, leaves at %.0f m/s", g_shots, slot, tgt.entity, (double)HyLen(f + 3));
        else HF_API(mod)->log(mod, "pool: round %ld in slot %d has no lock: flies straight, leaves at %.0f m/s", g_shots, slot, (double)HyLen(f + 3));
    }
}
/* A round whose target died takes the enemy most in line ahead of it (within 30 deg, 150 m) from the last scan */
static int Retake(HfMod* mod, Tracked* t, const float f[3], const float dir[3])
{
    int out[1], found = RecentEnemies(mod);
    if (found <= 0) return 0;
    if (HyPick(g_cands, found, f, dir, 30.0f, 150.0f, 1, out) != 1) return 0;
    t->tgt.entity = g_cands[out[0]].entity; t->tgt.unit = g_cands[out[0]].unit; t->tgt.big = g_cands[out[0]].big; t->retook++; t->haveT = 0;
    t->dg.side = 0; t->dg.have = 0;              /* a new way round; its counts (shown at its end) go on */
    return 1;
}
/* one list of rounds, one update: yours, or (mate) the teammates' */
static void SteerList(HfMod* mod, uintptr_t sys, float dt, ULONGLONG now, Tracked* list, int* count, int mate)
{
    static int own;
    int* const lines = mate ? &g_mateShots.lines : &own; const int most = mate ? MATE_LINES : 120;
    const HfApi* hf = HF_API(mod);
    DgBudget budget; DgBudgetSet(&budget, AD_CASTS);
    uint32_t h = g_losH;
    float step = dt > 0 && dt < 0.25f ? dt : 1.0f / 60.0f;
    for (int i = 0; i < *count;)
    {
        Tracked* t = &list[i];
        uintptr_t flight = sys + PS_FLIGHT + (uintptr_t)t->slot * 0x70;
        uint16_t flags = 0; uint32_t type = 0; float f[14];
        const char* end = NULL;
        if (now - t->since > AD_LIFE_MS) end = "too old";
        else if (!Rd(mod, sys + PS_TYPE + (uintptr_t)t->slot * 4, &type, 4) || type != g_round) end = "its slot holds another shot";
        else if (!Rd(mod, sys + PS_FLAGS + (uintptr_t)t->slot * 2, &flags, 2) || !(flags & 2) || (flags & 1)) end = "it ended (hit or expired)";
        else if (!Rd(mod, flight, f, sizeof f) || !HyFinite3(f) || !HyFinite3(f + 3) || !isfinite(f[12])) end = "its flight does not read";
        else if (f[12] < t->distance) end = "its slot was used again";
        if (end != NULL)
        {
            Tracked done = *t;
            *t = list[--*count];
            TrackEnd(mod, &done, now, end);
            continue;
        }
        t->distance = f[12];
        if (t->waiting) MateWord(mod, t, now);
        memcpy(t->pos, f, sizeof t->pos);
        float v[3] = {f[3], f[4], f[5]}, way[3] = {f[3], f[4], f[5]}, sp = HyLen(v);
        if (sp > t->topSpeed) t->topSpeed = sp;
        if (HyNorm(way))
        {
            if (t->haveLast) { float a = Deg(HyDot(way, t->last)); if (a > 0.05f) t->turned += a; }
            else memcpy(t->first, way, sizeof way);
            memcpy(t->last, way, sizeof way); t->haveLast = 1;
        }
        if (!(sp >= 1.0f)) { i++; continue; }
        int write = 0, lined = 1; float cap = 1e9f;
        if (t->tgt.entity != 0 && f[12] >= AD_ARM)
        {
            float aim[3];
            if (!(EntityAlive(mod, t->tgt.entity) && UnitPose(mod, t->tgt.unit, aim, NULL)) && !(Retake(mod, t, f, way) && UnitPose(mod, t->tgt.unit, aim, NULL)))
            { if (!t->lost && (*lines)++ < most) hf->log(mod, "steer: slot %d lost its target, nothing ahead to take: flies straight", t->slot); t->lost = 1; t->tgt.entity = 0; }
            else
            {
                memcpy(t->tpos, aim, sizeof t->tpos); t->haveT = 1;
                aim[2] += AdAimUp(t->tgt.unit, aim[2], t->tgt.big);
                float want[3] = {aim[0] - f[0], aim[1] - f[1], aim[2] - f[2]}, reach = HyLen(want);
                if (AD_DODGE && h != 0) DgWant(&t->dg, &budget, DodgeCast, &h, f, aim, AD_LOOK, want);
                {
                    float wn[3] = {want[0], want[1], want[2]};
                    if (HyNorm(wn) && HyDot(wn, way) < 0.94f)   /* over 20 deg off: no speed-up yet, and the speed its turning circle allows */
                    {
                        float c = fmaxf(-1.0f, fminf(1.0f, HyDot(wn, way))), sn = sqrtf(fmaxf(0.0f, 1.0f - c * c)), w = AD_TURN * HY_PI / 180.0f;
                        lined = 0; cap = AD_REACH * w * reach / (2.0f * fmaxf(sn, 1e-4f));
                        if (c < 0.0f) cap = fminf(cap, AD_REACH * w * reach * 0.5f);
                    }
                }
                HyTurn(v, want, AD_TURN * HY_PI / 180.0f * step);
                write = 1;
                if (t->steered == 0 && mate) g_mateShots.steered++;
                if (t->steered++ == 0 && (*lines)++ < most) hf->log(mod, "steer: slot %d starts turning to %08x, %.1f m away, %.1f m flown", t->slot, t->tgt.entity, (double)HyLen(want), (double)f[12]);
            }
        }
        /* speed-up only when it points at its target (or has none): at 350 m/s a 360 deg/s turn is a 56 m circle, so a near
         * target to the side would be circled (review 12-15); at 120 m/s it is a 19 m circle */
        if (AD_BOOST && lined && sp < AD_SPEED_MAX)
        {
            float s2 = fminf(AD_SPEED_MAX, sp + AD_ACCEL * step), l = HyLen(v);
            if (l > 1e-3f) for (int k = 0; k < 3; k++) v[k] *= s2 / l;
            write = 1; t->boosted++;
        }
        /* 0.2.1: brake while the target is too far to the side to reach at this speed (sim_wide.py) */
        if (!lined && cap < sp && sp > AD_SPEED_MIN)
        {
            float s2 = fmaxf(AD_SPEED_MIN, fmaxf(cap, sp - AD_BRAKE * step)), l = HyLen(v);
            if (l > 1e-3f && s2 < l) { for (int k = 0; k < 3; k++) v[k] *= s2 / l; write = 1; t->braked++; }
        }
        if (write && HyFinite3(v) && hf->write(flight + 0x0C, v, 12) != 0 && (*lines)++ < most) hf->log(mod, "steer: slot %d: the write was refused", t->slot);
        { float w[3] = {v[0], v[1], v[2]}, l = HyLen(w); if (HyFinite3(w) && HyNorm(w)) { memcpy(t->dir, w, sizeof w); t->sp = l; } t->step = step; }
        i++;
    }
    static int budgetLines;
    if (budget.refused > 0 && !mate && budgetLines++ < 40) hf->log(mod, "dodge: %d round(s) found this update's %d casts spent: they keep their last way", budget.refused, AD_CASTS);
}
static void Steer(HfMod* mod, uintptr_t sys, float dt, ULONGLONG now)
{
    g_endCasts = 0;
    SteerList(mod, sys, dt, now, g_tracked, &g_trackedN, 0);
    if (g_mateTrackedN > 0) SteerList(mod, sys, dt, now, g_mateTracked, &g_mateTrackedN, 1);
}
static void PoolTick(HfMod* mod, float dt)
{
    uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(mod);
    uint8_t ph[PS_COUNTER + 4 - PS_RUNNING]; uint32_t counter = 0;
    int up = g_buildOk && g_round != 0 && sys != 0 && Rd(mod, sys + PS_RUNNING, ph, sizeof ph) && ph[0] == 1;
    if (up) memcpy(&counter, ph + (PS_COUNTER - PS_RUNNING), 4);
    if (!up) { g_poolHeld = 0; g_trackedN = 0; g_mateTrackedN = 0; return; }
    if (!g_poolHeld || g_pool != sys) { g_pool = sys; g_counter = counter; g_poolHeld = 1; g_trackedN = 0; g_mateTrackedN = 0; return; }
    uint32_t n = counter - g_counter, from = g_counter;
    g_counter = counter;
    ULONGLONG now = GetTickCount64();
    if (n > 0 && n <= PS_SLOTS)
    {
        if (n > 64) { from += n - 64; n = 64; }
        for (uint32_t i = 0; i < n; i++)
        {
            int slot = (int)((from + i) & (PS_SLOTS - 1)); uint32_t type = 0;
            if (Rd(mod, sys + PS_TYPE + (uintptr_t)slot * 4, &type, 4) && type == g_round) NewShot(mod, sys, slot, now);
        }
    }
    Steer(mod, sys, dt, now);
}

/* ---- own icons (icons session 12-15, user pick C1): the stratagem's is its definition's (s.icon); the marker over the gun on
 * the ground and the HUD's weapon panel come from two game tables (hd2_ground_icon.h; our own record only, never the MG-206's) */
static HgiSlot g_ground = HGI_SLOT("cookie/auditor/icons/ground_gun", HF_ENTITY_MG206_HEAVY_MACHINE_GUN);
static HgiSlot g_hud = HGI_SLOT("cookie/auditor/icons/hud_strip", HF_ENTITY_MG206_HEAVY_MACHINE_GUN);
static double g_iconClock;
static void IconTick(HfMod* mod, float dt)
{
    if (dt > 0 && dt < 5.0f) g_iconClock += (double)dt;
    if (!AD_OWN_ICONS || !g_buildOk || g_shared || g_weapon == 0) return;
    hgi_set(mod, &g_ground, g_weapon, g_iconClock);
    hgi_hud_set(mod, &g_hud, g_weapon, g_iconClock);
}

/* ---- the gun in your hands ------------------------------------------------------------------------------------------- */
static void HeldChanged(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    static int lines;
    (void)user;
    if (e == NULL) return;
    InterlockedExchange(&g_avatar, (LONG)e->avatar);
    uint32_t gun = e->entity != 0 && e->resource == (uint64_t)g_weapon ? e->entity : 0;
    uint32_t before = (uint32_t)InterlockedExchange(&g_heldGun, (LONG)gun);
    if (before != gun && gun) InterlockedExchange(&g_camN, 0);
    if (before != gun && lines++ < 40)
    {
        if (gun) HF_API(mod)->log(mod, "in hand: Auditor %08x (your Helldiver %08x)", gun, e->avatar);
        else HF_API(mod)->log(mod, "the Auditor left your hands");
    }
}

/* 0.7.0: what this mod's update costs in the real game, every 20 s with a Auditor in hand or a rocket in the air. */
static void SpeedSay(HfMod* mod, LARGE_INTEGER from)
{
    static double sum, worst; static long count; static LARGE_INTEGER since, freq; static int lines;
    LARGE_INTEGER to;
    if (lines >= 60 || (g_heldGun == 0 && g_trackedN == 0 && g_mateTrackedN == 0)) { count = 0; return; }
    QueryPerformanceCounter(&to);
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    if (count == 0) { since = to; sum = worst = 0; }
    double us = (double)(to.QuadPart - from.QuadPart) * 1e6 / (double)freq.QuadPart;
    sum += us; count++; if (us > worst) worst = us;
    if (to.QuadPart - since.QuadPart < 20 * freq.QuadPart) return;
    lines++;
    HF_API(mod)->log(mod, "speed: %ld updates, %.1f us each on average, the worst %.0f us", count, sum / (double)count, worst);
    count = 0;
}
#include "ad_drive.h"
#include "ad_equip.h"
#include "ad_reload.h"
#include "ad_ikgrip.h"
#include "ad_probe.h"
#include "ad_mates.h"
/* the drum of the Auditor in your hands: its unit from its record, checked alive, then ad_drive.h */
static void DrumTick(HfMod* mod, float dt)
{
    uint32_t gun = (uint32_t)g_heldGun, ref = 0, back = 0;
    if (!AD_OWN_MODEL || gun == 0 || g_shared || g_unitOf == NULL || !AdDrumReady(mod, g_buildOk) || EntityOf(mod, gun, &ref) == 0 || ref == 0) return;
    uintptr_t u = (uintptr_t)g_unitOf(ref);
    if (u == 0 || !Rd(mod, u + 0x8u, &back, 4) || back != ref) return;
    g_seat[0].led.locked = g_ledLock.locked; g_seat[0].led.build = g_ledLock.build; g_seat[0].led.range = g_ledLock.range;
    AdDrumTick(mod, &g_seat[0], gun, ref, u, AdRounds(mod, gun), dt);
}
/* 0.2.4 (play 12-16: "bullets lag behind in the drum while moving"): the poses go in every frame just before the world's scene
 * update (EXO-K's proven way) and the unit is updated again right after it, so the rounds move with the gun in the same frame */
static void DrumApply(HfMod* mod, uintptr_t world, int after)      /* world: the one whose scene is updated (0: any) */
{
    if (g_unitOf == NULL) return;
    for (int k = 0; k < AD_SEATS; k++)
    {
        AdSeat* s = &g_seat[k]; uint32_t back = 0;
        if (!s->out.ready || (uintptr_t)g_unitOf(s->out.ref) != s->out.unit || !Rd(mod, s->out.unit + 0x8u, &back, 4) || back != s->out.ref) continue;
        if (k > 0 && world != 0 && !g_mateAnyWorld && RlPtr(s->out.unit + 0x18u) != world) continue;      /* a teammate's: once a frame, with the world it stands in */
        LARGE_INTEGER a, b; if (k > 0) QueryPerformanceCounter(&a);
        AdDrumSend(s, after);
        if (k > 0) { QueryPerformanceCounter(&b); g_mateCost += b.QuadPart - a.QuadPart; g_mateSends++; }
    }
}
/* 0.4.7: fires the dropped drum's carrier round where the drum left the gun (AD_DRUM_REAL) */
/* 0.4.9: the dropped drum as a unit of its own in the world (AD_DRUM_UNIT, config.h): spawned once, posed from here, parked between */
static uintptr_t DdObject(HfMod* mod, const AdSeat* s)
{
    uint32_t back = 0; uintptr_t u = s->dd.handle && g_unitOf != NULL ? (uintptr_t)g_unitOf(s->dd.handle) : 0;
    return u && Rd(mod, u + 8u, &back, 4) && back == s->dd.handle ? u : 0;
}
static void DrumUnitTick(HfMod* mod, AdSeat* s)
{
    static int lines; static LARGE_INTEGER hz;
    const HfApi* hf = HF_API(mod);
    if (!AD_DRUM_UNIT || g_ad.state <= 0 || g_ad.world == NULL || (s->drop.state != 1 && !s->dd.lying)) return;
    uintptr_t world = g_ad.world();
    if (!hz.QuadPart) QueryPerformanceFrequency(&hz);
    if (s->drop.state == 1)
    {
        uintptr_t o = world && world == s->dd.world ? DdObject(mod, s) : 0;
        uint64_t res = hf->resource_hash("cookie/auditor/drum_unit");
        if (!o && world)
        {
            HfFn_WorldSpawnUnit spawn = hf_fn_WorldSpawnUnit(mod);
            uint64_t none = 0; uint32_t h = 0;
            float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, s->drop.pos[0], s->drop.pos[1], s->drop.pos[2], 1};   /* rows x, y, z, then the position */
            void* u = spawn != NULL ? spawn((void*)world, &res, &none, m, 0, 0, 1, 0) : NULL;
            if (u != NULL) Rd(mod, (uintptr_t)u + 8u, &h, 4);
            s->dd.handle = h; s->dd.world = world; o = DdObject(mod, s);
            if (lines++ < 20) hf->log(mod, "drum unit: %s (resource %016llX, handle %08x)", o ? "spawned" : spawn == NULL ? "no spawn function: the held drum shows" : "the engine made nothing: the held drum shows", (unsigned long long)res, h);
        }
        s->dd.lying = o != 0;
        InterlockedCompareExchange(&s->drop.state, o ? 2 : 3, 1);
        if (o && lines++ < 20) hf->log(mod, "drum unit: falls from %.2f %.2f %.2f (ground %.2f)", (double)s->drop.pos[0], (double)s->drop.pos[1], (double)s->drop.pos[2], (double)s->move.ground);
    }
    if (!s->dd.lying) return;
    uintptr_t o = world && world == s->dd.world ? DdObject(mod, s) : 0;
    if (!o) { s->dd.lying = 0; if (lines++ < 20) hf->log(mod, "drum unit: gone with its world (mission over?)"); return; }
    LARGE_INTEGER now; QueryPerformanceCounter(&now);
    float u = (float)((double)(now.QuadPart - s->move.at.QuadPart) / (double)hz.QuadPart), q[16];
    AdXf rest, wd, root;
    AdXfFromPose(kAdDrumRest, &rest);
    if (!AdSpentWorld(u, &s->move.gun0, s->move.ground, &rest, &wd))
    {   /* sunk: parked far under the map till the next reload */
        memset(&root, 0, sizeof root); root.R[0][0] = root.R[1][1] = root.R[2][2] = 1.0f;
        root.t[0] = s->move.gun0.t[0]; root.t[1] = s->move.gun0.t[1]; root.t[2] = s->move.gun0.t[2] - 500.0f; s->dd.lying = 0;
        if (lines++ < 20) hf->log(mod, "drum unit: has sunk away (parked till the next reload)");
    }
    else
    {   /* the unit's root sits at the drum's middle (kAdDrumPivot); au_spent's node at its rest (kAdDrumRest) */
        root = wd;
        for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) root.t[j] += (kAdDrumPivot[k] - rest.t[k]) * wd.R[k][j];
    }
    AdXfToPose(&root, kAdDrumRest, q);
    g_ad.pose(s->dd.handle, 0, q); g_ad.update(world, o);
}
static void DrumDropTick(HfMod* mod, AdSeat* s)
{
    static int lines;
    if (AD_DRUM_UNIT) { DrumUnitTick(mod, s); return; }
    if (!AD_DRUM_REAL || s->drop.state != 1) return;
    const HfApi* hf = HF_API(mod);
    int r = hf->size >= offsetof(HfApi, spawn_projectile) + sizeof(void*) && hf->spawn_projectile != NULL ? hf->spawn_projectile(mod, g_carrier, s->drop.pos, s->drop.dir) : 0;
    if (r == (int)HF_ACT_WAITING && s->drop.tries++ < 30) return;       /* its packages are loading: again next update (ad_drive.h gives up after AD_DRUM_REAL_WAIT) */
    LONG to = r == (int)HF_ACT_DONE || r == (int)HF_ACT_REQUESTED || r == (int)HF_ACT_QUEUED ? 2 : 3;
    InterlockedCompareExchange(&s->drop.state, to, 1);
    if (lines++ < 20) hf->log(mod, "drum: real drop %s (carrier %u at %.2f %.2f %.2f, answer %d after %d wait(s))%s", to == 2 ? "fired" : "refused", g_carrier,
        (double)s->drop.pos[0], (double)s->drop.pos[1], (double)s->drop.pos[2], r, s->drop.tries, to == 2 ? "" : ": the held drum shows instead (a client, or not in a mission?)");
}
static void Tick(HfMod* mod, float dt, void* user)
{
    LARGE_INTEGER from;
    (void)user;
    g_update++;
    if (!g_dataIn) return;
    QueryPerformanceCounter(&from);
    Resolve(mod);
    LosTick(mod);
    PoolTick(mod, dt);
    LockTick(mod, dt);            /* after PoolTick: a round seen this update took the lock as it was */
    CameraTick(mod, dt);
    IconTick(mod, dt);
    g_adOut.ready = 0;
    DrumTick(mod, dt);
    /* 0.3.0 debug: the gun left your hands mid-drop (weapon switch): its last poses go out once more with the drop off, so the drum is not
     * left hidden on your back (g_mag is off by now: the scene hook saw no Auditor in your hands) */
    MatesTick(mod, dt);
    for (int k = 0; k < AD_SEATS; k++)
    {
        AdSeat* s = &g_seat[k];
        if (!s->out.ready && s->out.dropped && s->out.ref && !s->mag.on) { if (AdTaken(s)) s->out.dropped = 0; else s->out.ready = 1; }
    }
    { static uint32_t lastScenes; if (g_rl.scenes == lastScenes) DrumApply(mod, 0, 1); lastScenes = g_rl.scenes; }   /* no scene hook running: the old route */
    for (int k = 0; k < AD_SEATS; k++) DrumDropTick(mod, &g_seat[k]);
    SpeedSay(mod, from);
    { LONG why = InterlockedExchange(&g_hudHidden, 0); if (why) HF_API(mod)->log(mod, "hud: lock marks hidden (%s)", why == 1 ? "the game is not in front" : "a menu is up: the mouse cursor shows"); }
}

/* ---- data -------------------------------------------------------------------------------------------------------------- */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    if (!g_ik.state) AdIkRegister(mod, g_buildOk);   /* 0.3.1 (0.2.7 + 0.3.0 plays: 'not the code it was made for' = checked at init, before the game's code was decoded) */
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (g_weapon == 0) return;
    g_dataIn = 1;
    g_ground.next = 0; g_hud.next = 0;                 /* the game's tables are rebuilt with its data */
    InterlockedExchange(&g_roundOk, 0);
    void* fire = hf_record(mod, g_weapon, HfProjectileWeapon);
    void* data = hf_record(mod, g_weapon, HfWeaponData);
    HfWeaponMagazine* mag = hf_record(mod, g_weapon, HfWeaponMagazine);
    {
        /* the copy's records must be its own (own_all): were they the stock MG-206's, every write below would change it */
        void* sFire = hf_record(mod, HF_ENTITY_MG206_HEAVY_MACHINE_GUN, HfProjectileWeapon); void* sData = hf_record(mod, HF_ENTITY_MG206_HEAVY_MACHINE_GUN, HfWeaponData);
        void* sMag = hf_record(mod, HF_ENTITY_MG206_HEAVY_MACHINE_GUN, HfWeaponMagazine);
        g_shared = (fire != NULL && fire == sFire) || (data != NULL && data == sData) || (mag != NULL && (void*)mag == sMag);
        if (g_shared) { hf->log(mod, "gun: its records are the stock MG-206's own (the copy did not take): nothing is written, the Auditor stays a plain MG-206"); return; }
    }
    if (mag != NULL)
    {
        HfWeaponMagazine was = *mag;
        mag->capacity = AD_CAPACITY; mag->starting_magazines = AD_SPARE_MAGS; mag->max_magazines = AD_SPARE_MAGS; mag->magazines_from_supply = AD_SPARE_MAGS;
        hf->log(mod, "gun: magazine type %u, first round %u, pattern %u; capacity %u -> %u, spare magazines at the start %u -> %u, most carried %u -> %u, from a resupply %u -> %u (the last three are unverified in the SDK)",
            was.magazine_type, was.first_projectile, was.pattern[0], was.capacity, mag->capacity, was.starting_magazines, mag->starting_magazines, was.max_magazines, mag->max_magazines,
            was.magazines_from_supply, mag->magazines_from_supply);
    }
    else hf->log(mod, "gun: no magazine record of its own: it keeps the MG-206's magazine");
    /* 0.2.0: the parts the game puts on the gun (sight, magazine, muzzle) are logged as they were; the magazine unit, drawn at
     * attach_mag on the gun and in the reload, becomes a copy that draws nothing when it is one we made (the Throughline's way) */
    AdHold(mod, g_weapon, g_buildOk);
    {
        const HfWeaponReload* rl = hf_record(mod, g_weapon, HfWeaponReload);
        if (rl != NULL) hf->log(mod, "reload events for your Helldiver: %08x / %08x (0.2.4 lengthens the blends of 2ba5f912 -> 590 and 1b0e4317 -> 591)", rl->wielder_event_0, rl->wielder_event_1);
    }
    if (AD_NO_ADS)      /* 0.3.1: no first-person aiming with the Auditor (our own record only) */
    {
        HfWieldable* w = hf_record(mod, g_weapon, HfWieldable);
        if (w != NULL) { uint8_t was = w->allow_ads; w->allow_ads = 0; hf->log(mod, "first person: aiming down sights %u -> 0 (the Auditor aims over the shoulder only)", was); }
        else hf->log(mod, "first person: our wieldable record does not read: aiming down sights stays as the game has it");
    }
    if (AD_PROBE_WIELDABLE)   /* 0.4.0: which entities have a Wieldable record (the only switch for first person), logs only */
    {
        static int done; int n = 0;
        for (int i = 0; !done && i < (int)(sizeof kAdProbe / sizeof kAdProbe[0]); i++)
        {
            const HfWieldable* w = hf_record(mod, kAdProbe[i].ref, HfWieldable);
            if (w != NULL && n++ < 60) hf->log(mod, "probe: %s has a Wieldable record: aim down sights %u, taken in hand %08x / put away %08x, its own %08x / %08x", kAdProbe[i].name, w->allow_ads, w->wielder_enter_event, w->wielder_exit_event, w->self_enter_event, w->self_exit_event);
        }
        if (!done) hf->log(mod, "probe: %d of %d named entities have a Wieldable record", n, (int)(sizeof kAdProbe / sizeof kAdProbe[0]));
        done = 1;
    }
    if (data != NULL)
    {
        HfWeaponData* wd = (HfWeaponData*)data; uint32_t was = wd->crosshair_type;
        if (AD_NO_CROSSHAIR) wd->crosshair_type = 1;
        hf->log(mod, "crosshair: type %u -> %u (1: none; the game's own crosshair leaves, our lock marker stays)", was, wd->crosshair_type);
        const HfWeaponData* mg = hf_record(mod, HF_ENTITY_MG206_HEAVY_MACHINE_GUN, HfWeaponData); const HfWeaponData* mx = hf_record(mod, HF_ENTITY_M1000_MAXIGUN, HfWeaponData);
        const HfWeaponData* rows[2] = {mg, mx}; const char* rowName[2] = {"MG-206", "Maxigun"};
        for (int i = 0; i < 2; i++) if (rows[i] != NULL) hf->log(mod, "recoil: %s (game): drift %.2f %.2f, climb %.2f %.2f, multipliers %.2f %.2f, sway %.2f, firing motion %u / %u / %u", rowName[i],
            (double)rows[i]->recoil_drift_horizontal, (double)rows[i]->recoil_drift_vertical, (double)rows[i]->recoil_climb_horizontal, (double)rows[i]->recoil_climb_vertical,
            (double)rows[i]->recoil_multiplier_horizontal, (double)rows[i]->recoil_multiplier_vertical, (double)rows[i]->sway, rows[i]->fire_ability, rows[i]->fire_ability_2, rows[i]->fire_ability_function);
        if (mg != NULL && AD_RECOIL > 0.0f && AD_RECOIL < 1.0f)
        {
            wd->recoil_drift_horizontal = mg->recoil_drift_horizontal * AD_RECOIL; wd->recoil_drift_vertical = mg->recoil_drift_vertical * AD_RECOIL;
            wd->recoil_climb_horizontal = mg->recoil_climb_horizontal * AD_RECOIL; wd->recoil_climb_vertical = mg->recoil_climb_vertical * AD_RECOIL;
        }
        if (AD_MAXIGUN_KICK && mx != NULL)
        {
            wd->fire_ability = mx->fire_ability;
            if (mx->recoil_drift_horizontal < wd->recoil_drift_horizontal) wd->recoil_drift_horizontal = mx->recoil_drift_horizontal;
            if (mx->recoil_drift_vertical < wd->recoil_drift_vertical) wd->recoil_drift_vertical = mx->recoil_drift_vertical;
        }
        if (mx != NULL) { if (wd->recoil_drift_horizontal > mx->recoil_drift_horizontal * 0.5f) wd->recoil_drift_horizontal = mx->recoil_drift_horizontal * 0.5f;
                          if (wd->recoil_drift_vertical > mx->recoil_drift_vertical * 0.5f) wd->recoil_drift_vertical = mx->recoil_drift_vertical * 0.5f; }   /* 0.3.1: half the Maxigun's drift at most */
        if (mx != NULL) { float cap = mx->recoil_drift_horizontal * AD_DRIFT_CAP, capv = mx->recoil_drift_vertical * AD_DRIFT_CAP;   /* 0.4.0: a quarter of the Maxigun's */
                          if (wd->recoil_drift_horizontal > cap) wd->recoil_drift_horizontal = cap; if (wd->recoil_drift_vertical > capv) wd->recoil_drift_vertical = capv; }
        if (AD_FIRE_MOTION_NONE) wd->fire_ability = 0;   /* 0.3.1: no firing motion ("gun still jumps too high when shooting") */
        if (AD_ZERO_RECOIL)   /* 0.4.3: no aim kick at all (the arms bounced the gun at the hip) */
        {
            /* 0.01, not 0: no vanilla gun is known to run with 0 here; the multipliers (unverified fields) are left as they are */
            wd->recoil_drift_horizontal = wd->recoil_drift_vertical = wd->recoil_climb_horizontal = wd->recoil_climb_vertical = 0.01f;
        }
        hf->log(mod, "recoil: Auditor now: drift %.2f %.2f, climb %.2f %.2f (the MG-206's times %.2f, the Maxigun's drift where lower; firing motion %u, the Maxigun's 2708 when AD_MAXIGUN_KICK)", (double)wd->recoil_drift_horizontal, (double)wd->recoil_drift_vertical,
            (double)wd->recoil_climb_horizontal, (double)wd->recoil_climb_vertical, (double)AD_RECOIL, wd->fire_ability);
    }
    if (fire != NULL && AD_CASELESS)   /* 0.4.3: caseless rounds (the Cerberus' three fields, cerberus.c) */
    {
        HfProjectileWeapon* pw = (HfProjectileWeapon*)fire; uint64_t ce = pw->casing_effect, le = pw->link_effect; uint32_t au = pw->casing_audio_event;
        pw->casing_effect = 0; pw->link_effect = 0; pw->casing_audio_event = 0;
        hf->log(mod, "casings: none (caseless rounds): casing effect %016llx, link effect %016llx, casing sound %08x -> 0", (unsigned long long)ce, (unsigned long long)le, au);
    }
    if (fire != NULL && AD_NO_FIRE_SHAKE)   /* 0.4.0 (play 12-16: "gun still too bouncy when shooting"): no camera shake while firing (our own record) */
    {
        HfProjectileWeapon* pw = (HfProjectileWeapon*)fire; uint64_t was = pw->fire_loop_camera_shake;
        pw->fire_loop_camera_shake = 0;
        if (sizeof(HfProjectileWeapon) >= AD_RAW_SHOT_SHAKES + 24u)   /* 0.4.3 (debug pass): the shake played on EVERY shot was never off (Cerberus' CERB_STEADY, played) */
        {
            uint64_t s[3]; memcpy(s, (const uint8_t*)pw + AD_RAW_SHOT_SHAKES, sizeof s); memset((uint8_t*)pw + AD_RAW_SHOT_SHAKES, 0, sizeof s);
            hf->log(mod, "recoil: camera shake a shot (world / shooter / holder) %016llx / %016llx / %016llx -> none", (unsigned long long)s[0], (unsigned long long)s[1], (unsigned long long)s[2]);
        }
        hf->log(mod, "recoil: camera shake while firing %016llx -> none (radius %.1f / %.1f)", (unsigned long long)was, (double)pw->fire_loop_camera_shake_radius[0], (double)pw->fire_loop_camera_shake_radius[1]);
    }
    HfWeaponCustomization* cu = hf_record(mod, g_weapon, HfWeaponCustomization);
    if (cu != NULL)
    {
        hf->log(mod, "parts: optic unit %016llx, magazine unit %016llx / %016llx, muzzle unit %016llx, underbarrel %016llx",
            (unsigned long long)cu->optics_unit, (unsigned long long)cu->magazine_unit, (unsigned long long)cu->magazine_secondary_unit,
            (unsigned long long)cu->muzzle_unit, (unsigned long long)cu->underbarrel_entity);
        hf->log(mod, "parts: default attachments {slot item}: {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u} {%u %u}",
            cu->defaults[0], cu->defaults[1], cu->defaults[2], cu->defaults[3], cu->defaults[4], cu->defaults[5], cu->defaults[6], cu->defaults[7], cu->defaults[8],
            cu->defaults[9], cu->defaults[10], cu->defaults[11], cu->defaults[12], cu->defaults[13], cu->defaults[14], cu->defaults[15], cu->defaults[16],
            cu->defaults[17], cu->defaults[18], cu->defaults[19]);
        static const uint64_t kGone[] = {0xB7CD35E0EDC15CD7ull, 0x45BE635FB904F4DCull, 0x085C1EDB038EC24Eull};
        int swapped = 0;
        for (int k = 0; AD_OWN_MODEL && AD_HIDE_STOCK_MAG && k < 3 && !swapped; k++)
            for (int w = 0; w < 2 && !swapped; w++)
            {
                uint64_t* slot = w == 0 ? &cu->magazine_unit : &cu->magazine_secondary_unit;
                if (*slot != kGone[k]) continue;
                char nm[64]; snprintf(nm, sizeof nm, "cookie/auditor/gone_%016llX", (unsigned long long)kGone[k]);
                uint64_t was = *slot; *slot = hf->resource_hash(nm); swapped = 1;
                hf->log(mod, "parts: magazine unit %016llx -> %016llx (%s: draws nothing)", (unsigned long long)was, (unsigned long long)*slot, nm);
            }
        if (AD_NO_STOCK_OPTIC)   /* the Impaler's way (0.1.2, proven): drop slot 2 from the defaults and the menu slots, no optic unit */
        {
            int out = 0, taken = 0;
            for (int k = 0; k < 10; k++)
            {
                uint32_t sl = cu->defaults[2 * k], it = cu->defaults[2 * k + 1];
                if (sl == 2) { taken++; continue; }
                cu->defaults[2 * out] = sl; cu->defaults[2 * out + 1] = it; out++;
            }
            for (; out < 10; out++) cu->defaults[2 * out] = cu->defaults[2 * out + 1] = 0;
            hf->log(mod, "parts: menu slots before: %u %u %u %u %u %u %u %u %u %u", cu->slots[0], cu->slots[1], cu->slots[2], cu->slots[3], cu->slots[4],
                cu->slots[5], cu->slots[6], cu->slots[7], cu->slots[8], cu->slots[9]);
            for (int k = 0; k < 10; k++) if (cu->slots[k] == 2) cu->slots[k] = 0;
            cu->optics_unit = 0;
            hf->log(mod, "parts: the MG-206's scope is off the Auditor (%d default optic attachment(s) taken out, optic unit 0)", taken);
        }
        if (AD_OWN_MODEL && AD_HIDE_STOCK_MAG && !swapped && cu->magazine_unit != 0)
            hf->log(mod, "parts: the magazine unit is none we made a copy of: the MG-206's magazine still shows on the Auditor");
    }
    else hf->log(mod, "parts: no customization record of its own: the MG-206's magazine and sight stay");
    if (g_rack != 0)
    {
        HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack);
        if (rack != NULL) { rack->slot0_item = g_weapon; rack->slot1_item = g_weapon; }
        else hf->log(mod, "the rack has no record of its own: it would deliver the MG-206");
        if (rack != NULL && AD_RACK_SHIFT && (const void*)rack != (const void*)hf_record(mod, MG206_RACK, HfHellpodRack))
            for (int sl = 0; sl < 2; sl++)
            {
                uint8_t* q = (uint8_t*)rack + 64 * sl; float o[3], t[3]; memcpy(o, q + 0x0C, 12); memcpy(t, q + 0x18, 12);
                /* only the layout the probe read: MG-206 offset 0 -0.6 -0.1, turn 0 90 0 (a second call finds it moved and leaves it) */
                if (fabsf(o[0]) < 1e-4f && fabsf(o[1] + 0.6f) < 1e-4f && fabsf(o[2] + 0.1f) < 1e-4f && fabsf(t[0]) < 1e-3f && fabsf(t[1] - 90.0f) < 1e-3f && fabsf(t[2]) < 1e-3f)
                {
                    o[0] += AD_RACK_DX; o[1] += AD_RACK_DY; o[2] += AD_RACK_DZ; memcpy(q + 0x0C, o, 12);
                    hf->log(mod, "rack: slot %d offset 0.00 -0.60 -0.10 -> %.2f %.2f %.2f (our gun's bulk against the MG-206's)", sl, (double)o[0], (double)o[1], (double)o[2]);
                }
                else hf->log(mod, "rack: slot %d is not the layout read (offset %.3f %.3f %.3f, turn %.1f %.1f %.1f): left as it is", sl, (double)o[0], (double)o[1], (double)o[2], (double)t[0], (double)t[1], (double)t[2]);
            }
        if (rack != NULL && AD_RACK_PROBE)   /* 0.4.3 (play 12-17: "gun offset in pod"): the slots' 56 unknown bytes, ours against two vanilla racks, as floats */
        {
            static const struct { uint64_t id; const char* nm; } kR[3] = {{0, "ours"}, {MG206_RACK, "MG-206"}, {0x73B63D637973C7A4ull, "Maxigun"}};
            for (int i = 0; i < 3; i++)
            {
                const uint8_t* r = (const uint8_t*)(i ? hf_record(mod, kR[i].id, HfHellpodRack) : (void*)rack);
                if (r == NULL) { hf->log(mod, "rack probe: %s has no rack record", kR[i].nm); continue; }
                for (int sl = 0; sl < 2; sl++)
                {
                    char t[640]; int n = 0; const uint8_t* q = r + 64 * sl;
                    for (int k = 8; k < 64; k += 4) { float f; uint32_t u; memcpy(&f, q + k, 4); memcpy(&u, q + k, 4); n += snprintf(t + n, sizeof t - n, " %08X(%.3g)", u, (double)f); }
                    hf->log(mod, "rack probe: %s slot %d item %016llx:%s", kR[i].nm, sl, (unsigned long long)*(const uint64_t*)q, t);
                }
            }
        }
    }
    EnsureRound(mod, "entities ready");
}
static void LogRow(HfMod* mod, const char* what, const HfProjectileSettings* r)
{
    HF_API(mod)->log(mod, "row %s (%u): speed %.1f m/s, mass %.1f, drag %.3f, gravity %.3f, lifetime %.2f s (+- %.2f), damage %u, impact blast %u, expiry blast %u, arming distance %.1f m",
        what, r->type, (double)r->velocity, (double)r->mass, (double)r->drag, (double)r->gravity, (double)r->lifetime, (double)r->lifetime_variance, r->damage, r->impact_explosion,
        r->expiry_explosion, (double)r->arming_distance);
}
/* our damage rows' numbers (copies of vanilla ones; BoomStick's and the Hydra's way, proven in game). Absolute values. */
static void DamageRow(HfMod* mod, const char* what, uint32_t id, uint32_t base, int standard, int durable, uint32_t ap)
{
    const HfApi* hf = HF_API(mod);
    HfDamageInfo* d = id != 0 && hf->damage_row != NULL ? (HfDamageInfo*)hf->damage_row(id) : NULL;
    const HfDamageInfo* v = hf->damage_row != NULL ? (const HfDamageInfo*)hf->damage_row(base) : NULL;
    if (v != NULL && v->id == base) hf->log(mod, "damage: %s's base %u as the game has it: %d / %d durable, AP %u %u %u %u", what, base,
        v->standard_damage, v->durable_damage, v->armor_penetration[0], v->armor_penetration[1], v->armor_penetration[2], v->armor_penetration[3]);
    if (d == NULL || d->id != id || d->standard_damage <= 0 || d->standard_damage > 100000 || d->armor_penetration[0] > 10)
    { hf->log(mod, "damage: %s's row (%u) does not read as one: it keeps its base's damage", what, id); return; }
    int s0 = d->standard_damage, d0 = d->durable_damage; uint32_t a0 = d->armor_penetration[0], m0 = d->demolition;
    d->standard_damage = standard; d->durable_damage = durable; d->demolition = AD_DEMOLITION;
    for (int k = 0; ap != 0 && k < 3; k++) d->armor_penetration[k] = ap;
    hf->log(mod, "damage: %s %d / %d durable AP %u -> %d / %d AP %u, demolition %u -> %u", what, s0, d0, a0, d->standard_damage, d->durable_damage, d->armor_penetration[0], m0, d->demolition);
}
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    g_rowsIn = 0;
    DamageRow(mod, "direct hit", g_dmgDirect, HF_DAMAGE_JAR5_DOMINATOR, AD_DIRECT_DMG, AD_DIRECT_DUR, AD_DIRECT_AP);
    DamageRow(mod, "blast", g_dmgBlast, BLAST_DAMAGE_BASE, AD_BLAST_DMG, AD_BLAST_DUR, AD_BLAST_AP);
    if (AD_DRUM_REAL && g_carrier != 0)
    {   /* 0.4.7: the dropped drum's carrier: harmless, nearly still, gone at once; its spawn effect (the drum) is ours */
        DamageRow(mod, "drum carrier", g_dmgNone, HF_DAMAGE_JAR5_DOMINATOR, 0, 0, 0);
        HfProjectileSettings* c = (HfProjectileSettings*)hf->projectile_row(g_carrier);
        if (c != NULL && c->type == g_carrier)
        {
            uint64_t fe = c->flight_effect; uint32_t ie = c->impact_explosion, ee = c->expiry_explosion;
            c->velocity = 0.1f; c->gravity = 0.0f; c->drag = 0.0f; c->lifetime = 0.5f; c->lifetime_variance = 0.0f;   /* 0.4.8: 0.05 s -> 0.5 s, in case the effect died with the round */
            c->flight_effect = 0; c->impact_explosion = 0; c->expiry_explosion = 0; c->ricochets = 0;
            hf->log(mod, "row: drum carrier %u: spawn effect %016llX (ours %016llX), flight effect %016llX -> 0, blasts %u / %u -> 0, 0.1 m/s for 0.5 s",
                g_carrier, (unsigned long long)c->spawn_effect, (unsigned long long)hf->resource_hash("cookie/auditor/drum_drop_fx"), (unsigned long long)fe, ie, ee);
        }
        else { hf->log(mod, "row: the drum carrier's row does not read: no real dropped drum (the held one shows)"); g_carrier = 0; }
    }
    HfProjectileSettings* r = (HfProjectileSettings*)hf->projectile_row(g_round);
    if (r == NULL || r->type != g_round) { hf->log(mod, "row: our round's row does not read (%p): it keeps the Dominator's numbers", (void*)r); return; }
    LogRow(mod, "round as copied", r);
    r->velocity = AD_SPEED0; r->gravity = 0.0f; r->drag = 0.0f; r->lifetime = AD_LIFE; r->lifetime_variance = 0.0f;
    if (AD_NO_RICOCHET)
    {
        uint32_t ric = r->ricochets; float ang = r->ricochet_angle, arm = r->arming_distance;
        r->ricochets = 0; r->ricochet_angle = 360.0f; r->arming_distance = 0.0f;
        hf->log(mod, "row: no ricochets (bounces %u -> 0, angle %.0f -> 360, arming distance %.1f -> 0 m)", ric, (double)ang, (double)arm);
    }
    if (!AD_IMPACT_BLAST) { r->impact_explosion = 0; hf->log(mod, "row: no impact blast (user: bullet impact only): the round hits like a heavy MG round"); }
    {   /* 0.5.0 (user 12-19: "bullet explosion dust cloud could be smaller"): which particle effect our blast draws (ExplosionSettings +0x38,
         * as the Explosives Library's EL_NO_EFFECT clears it), so its dust can be shrunk in our own copy next */
        uintptr_t xr = hf->size >= offsetof(HfApi, explosion_row) + sizeof(void*) && hf->explosion_row != NULL && g_blast ? hf->explosion_row(g_blast) : 0; uint64_t fx = 0; float r3[3] = {0};
        if (xr && Rd(mod, xr + 0x38u, &fx, 8) && Rd(mod, xr + 0x10u, r3, 12)) hf->log(mod, "row: blast %u draws particle effect %016llX (radii %.2f / %.2f / %.2f)", g_blast, (unsigned long long)fx, (double)r3[0], (double)r3[1], (double)r3[2]);
        else hf->log(mod, "row: blast %u: its row could not be read (effect unknown)", g_blast);
        if (AD_SMALL_DUST && xr && fx == 0x7F1D4867936C1A2Dull)   /* 0.5.2: our copy of the Bolt Pistol pop with its dust at half size (port\smart-lmg-model\dust\dust_fx.py) */
        {
            uint64_t ours = hf->resource_hash("cookie/auditor/blast_fx");
            int ok = hf->write(xr + 0x38u, &ours, 8) == 0 && Rd(mod, xr + 0x38u, &fx, 8) && fx == ours;
            hf->log(mod, "row: blast %u: %s (dust clouds at a quarter size)", g_blast, ok ? "now draws our own pop cookie/auditor/blast_fx" : "our pop could NOT be set: the game's stays");
        }
        else if (AD_SMALL_DUST) hf->log(mod, "row: blast %u: not the Bolt Pistol pop we copied (%016llX): left alone", g_blast, (unsigned long long)fx);
    }
    if (AD_JET_TRAIL)
    {
        const HfProjectileSettings* jr = g_jetSrc ? (const HfProjectileSettings*)hf->projectile_row(g_jetSrc) : NULL;
        if (jr != NULL && jr->type == g_jetSrc)
        {
            hf->log(mod, "row: jet trail: effects %016llX / %016llX -> the P-33 missile's %016llX / %016llX", (unsigned long long)r->spawn_effect, (unsigned long long)r->flight_effect,
                (unsigned long long)jr->spawn_effect, (unsigned long long)jr->flight_effect);
            /* 0.3.1 (play 12-16: the jet as spawn effect stayed lying in the air where rounds ended; user picked "Jet as flight effect"): the round
             * keeps its own tracer as spawn effect; the jet rides as the flight effect, which the game ends with the round */
            r->flight_effect = jr->spawn_effect;
            hf->log(mod, "row: jet trail: now spawn %016llX (the round's own tracer) / flight %016llX (the P-33's jet)", (unsigned long long)r->spawn_effect, (unsigned long long)r->flight_effect);
        }
        else hf->log(mod, "row: jet trail: the P-33 missile's row does not read: the Dominator's look stays");
    }
    LogRow(mod, "round", r);
    g_rowsIn = 1;
}
static void MissionStarted(HfMod* mod, const HfStateEvent* e, void* user)
{
    (void)e; (void)user;
    EnsureRound(mod, "mission start");
    MateShotsSay(mod);
    g_poolHeld = 0; g_trackedN = 0; g_mateTrackedN = 0; g_scanAt = 0; g_scanTry = 0; g_lock.n = 0; g_update++;
    for (int i = 0; i < BLASTS; i++) g_blasts[i].at = 0;
    HF_API(mod)->log(mod, "mission start: steering %s, bending round obstacles %s, speed-up %s", "on", AD_DODGE ? "on" : "OFF", AD_BOOST ? "on" : "OFF");
}
static void StateChanged(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "state change"); }
static void PlayerSpawned(HfMod* mod, const HfPlayerEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "a player dropped in"); }
static void StratagemCalled(HfMod* mod, const HfStratagemEvent* e, void* user) { (void)user; if (e != NULL && e->type == g_stratagem) EnsureRound(mod, "stratagem called"); }
static void EntitySpawned(HfMod* mod, const HfSpawnEvent* e, void* user)
{
    (void)user;
    if (e->resource == (uint64_t)g_weapon) HF_API(mod)->log(mod, "an Auditor spawned (entity %08x)%s", e->entity, g_roundOk ? "" : " before its round was set: set at the next check");
    if (g_roundOk) return;
    ULONGLONG now = GetTickCount64();
    if (now - g_lastLook < 1000) return;
    g_lastLook = now;
    EnsureRound(mod, "spawn");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, add_explosion) + sizeof(void*)) return 1;
    g_buildOk = hf->build_id != NULL && strcmp(hf->build_id(), AD_GAME_BUILD) == 0;

    /* damage -> blast -> round -> gun */
    HfDamage dDirect = {sizeof dDirect}; dDirect.base = HF_DAMAGE_JAR5_DOMINATOR; dDirect.name = "cookie/auditor/direct_damage";
    HfDamage dBlast = {sizeof dBlast}; dBlast.base = BLAST_DAMAGE_BASE; dBlast.name = "cookie/auditor/blast_damage";
    g_dmgDirect = hf->add_damage(mod, &dDirect); g_dmgBlast = hf->add_damage(mod, &dBlast);
    HfExplosion x = {sizeof x}; x.base = BLAST_BASE; x.name = "cookie/auditor/blast"; x.damage = g_dmgBlast;
    x.inner_radius = AD_BLAST_FULL; x.outer_radius = AD_BLAST_GONE; x.shockwave_radius = AD_BLAST_GONE;      /* config.h */
    g_blast = g_dmgBlast != 0 ? hf->add_explosion(mod, &x) : 0;
    if (g_dmgDirect == 0 || g_dmgBlast == 0 || g_blast == 0)
    { hf->log(mod, "rows refused (damage %u %u, blast %u): %s. Nothing is added.", g_dmgDirect, g_dmgBlast, g_blast, LastLog(mod)); return 1; }
    HfProjectile p = {sizeof p}; p.base = ROUND_BASE; p.name = "cookie/auditor/round"; p.damage = g_dmgDirect; p.impact_explosion = g_blast;
    g_round = hf->add_projectile(mod, &p);
    if (g_round == 0) { hf->log(mod, "the round was refused: %s. Nothing is added.", LastLog(mod)); return 1; }
    if (AD_DRUM_REAL)   /* 0.4.7: the dropped drum's carrier (config.h) */
    {
        HfDamage dn = {sizeof dn}; dn.base = HF_DAMAGE_JAR5_DOMINATOR; dn.name = "cookie/auditor/no_damage";
        g_dmgNone = hf->add_damage(mod, &dn);
        HfProjectile c = {sizeof c}; c.base = ROUND_BASE; c.name = "cookie/auditor/drum_carrier"; c.damage = g_dmgNone;
        c.spawn_effect = hf->resource_hash("cookie/auditor/drum_drop_fx");
        g_carrier = g_dmgNone != 0 ? hf->add_projectile(mod, &c) : 0;
        if (g_carrier == 0) hf->log(mod, "drum: the carrier round was refused (%s): the held drum shows as before", LastLog(mod));
    }
    if (AD_JET_TRAIL)   /* 0.2.8: projectile_row reads only rows a mod added, so the P-33's look is read from a copy of it that never flies */
    {
        HfProjectile j = {sizeof j}; j.base = JET_BASE; j.name = "cookie/auditor/jet_source";
        g_jetSrc = hf->add_projectile(mod, &j);
        if (g_jetSrc == 0) hf->log(mod, "jet trail: the P-33 copy was refused (%s): the Dominator's look stays", LastLog(mod));
    }

    g_weaponDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/auditor/weapon", .base = HF_ENTITY_MG206_HEAVY_MACHINE_GUN, .own_all = 1,
        .unit = AD_OWN_MODEL ? "cookie/auditor/gun" : NULL,      /* 0.2.0: our model (data/902c54afb4ed396f.patch_0) */
        .title = AD_TITLE, .designation = AD_DESIGNATION, .description = kDescription};
    g_weapon = hf->register_entity(mod, &g_weaponDef);
    if (g_weapon != 0)
    {
        g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/auditor/rack", .base = MG206_RACK, .own_all = 1,
            .title = AD_TITLE, .designation = AD_DESIGNATION, .description = kDescription};
        g_rack = hf->register_entity(mod, &g_rackDef);
    }
    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (section == 0) hf->log(mod, "the \"%s\" heading was refused: the Auditor stays under the support weapons", NEW_HEADING_TITLE);
    if (g_rack != 0)
    {
        g_payload[0] = g_rack; g_payload[1] = SUPPORT_HELLPOD;
        HfStratagem s = {sizeof s};
        s.base = HF_STRATAGEM_MG206_HEAVY_MACHINE_GUN; s.name = "cookie/auditor/stratagem"; s.title = AD_TITLE; s.description = kDescription;
        s.code = AD_CODE; s.cooldown = AD_COOLDOWN; s.payload = g_payload; s.payload_count = 2;
        s.selection_category = section; s.selection_order = AD_ORDER;
        s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD;
        if (AD_OWN_ICONS) s.icon = "cookie/auditor/icons/auditor";   /* images/auditor.png (hellforge-data.json); NULL: the MG-206's */
        g_editorEntities[0].entity = g_weapon; g_editorEntities[0].like = HF_ENTITY_MG206_HEAVY_MACHINE_GUN;
        s.editor_like = HF_STRATAGEM_MG206_HEAVY_MACHINE_GUN; s.editor_entities = g_editorEntities;
        g_stratagem = hf->add_stratagem(mod, &s);
    }
    hf->log(mod, "MG-93 Auditor 0.6.7 (own model %s, drum %s): weapon %016llx, rack %016llx, stratagem type %u (0: not added, code " AD_CODE "); round %u, blast %u, damage %u / %u; game build %s",
        AD_OWN_MODEL ? "on" : "off", AD_DRUM ? "on" : "off", (unsigned long long)g_weapon, (unsigned long long)g_rack, g_stratagem, g_round, g_blast, g_dmgDirect, g_dmgBlast,
        g_buildOk ? "as expected: rounds are steered" : "NOT " AD_GAME_BUILD ": nothing is steered, the rounds fly straight");
    if (g_stratagem == 0) return 1;

    int refused = hf_on_mission_start(mod, MissionStarted, NULL, 0) + hf_on_state(mod, StateChanged, NULL, 0) + hf_on_player_spawn(mod, PlayerSpawned, NULL, 0)
        + hf_on_stratagem(mod, StratagemCalled, NULL, 0) + hf_on_spawn(mod, EntitySpawned, NULL, 0);
    if (refused) hf->log(mod, "%d of the 5 round re-checks could not be subscribed", refused);
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->log(mod, "held weapon: %s", hf_on_weapon(mod, HeldChanged, NULL, 0) == 0 ? "watched" : "NOT watched: no lock, nothing steered");
    hf->log(mod, "blasts: %s", hf_on_explosion(mod, OnExplosion, NULL, 0) == 0 ? "heard" : "NOT heard: the safety does nothing");
    hf->log(mod, "safety: %s", hf_on_damage_pre(mod, OnDamagePre, NULL, 0) == 0 ? "our blasts spare you" : "NOT on: our blasts hurt you");
    hf->log(mod, "camera hook: %s", hf_hook_CameraWorldToScreen(mod, W2SHook, &g_w2sNext, 0) == 0 ? "asked for" : "refused: no lock");
    RlRegister(mod, g_buildOk);
    NetInit(mod);
    /* 0.3.1: the first-person grip registers once the entities are ready (see EntitiesReady): at init the game's code is still packed */
    if (hf->on_game_thread(mod, Tick, NULL) == 0) hf->log(mod, "no game-thread hook: no lock, nothing steered");
    else HudRegister(mod);
    return 0;
}
