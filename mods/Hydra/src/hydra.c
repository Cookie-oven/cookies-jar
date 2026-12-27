/* MLS-5H Hydra (cookie.hydra): an expendable launcher with five smart rockets.
 *
 *   weapon    an own_all copy of the MLS-4X Commando (its model, hold and backblast for now). Its fired entity (the
 *             Commando's missile) is taken off; it fires pool projectiles of our own instead, 5 per launcher.
 *   rockets   big     a copy of the EAT-17's rocket (132), a damage row and a blast type of our own (the blast's damage
 *                     is its base's);
 *             carrier the same rocket with a short life: where it ends it sets off a marker blast (no damage);
 *             mini    a copy of the Rocket Sentry's rocket (320), our own rows.
 *   modes     0.0.2 (user: "implement them as fire modes in the gun itself"): the weapon menu's ammo switch (hold
 *             reload), the game's own ProgrammableAmmo weapon function in the place of the Commando's laser guide, as
 *             the Lightning Pacifier and the Impaler use it. No key, no beeps, no fire hook: the game fires the round
 *             the menu shows.
 *             SINGLE TARGET  the big rocket; HellForge's homing rule steers it (watched here, never written);
 *             MULTI TARGET   the carrier; at its marker blast 5 minis are spawned (spawn_projectile, host only) and
 *                            steered by this mod, each to a target of its own: enemies inside a cone of the carrier's
 *                            line. (config.h HY_MINI_SDK_HOMING 1 leaves them to a HellForge homing rule instead.)
 *
 *   Everything it learns goes to the mod's log: every shot of ours in the projectile pool (type, owner, flags), every
 *   blast of ours, the targets picked, each rocket's turning and where it ended, the launcher's rounds, the cameras'
 *   fields of view.
 *
 *   Game-build facts used raw (build 25480438 only, from HellForge's own homing, native/mod-loader/actions.c, and the
 *   Impaler's text slot): the projectile pool's layout, the health records, the engine's text slot. On another build
 *   the carrier still splits (along the launcher's forward); nothing is steered and the menu shows no names. */
#include <math.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "config.h"
#include "hydra_logic.h"
#include "hydra_enemies.h"
#include "hy_sound.h"
#include "hd2_ground_icon.h"       /* the icons session's helper (icons\\shared): ground marker + HUD weapon panel */

#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define COMMANDO_RACK 0xA0E691598F32932Full     /* MLS-4X Commando pod (references.json podRacks) */
#define BIG_BASE HF_PROJECTILE_EAT17_EXPENDABLE_ANTITANK    /* 132 */
#define BIG_PACKAGE 0xDE96CD7CC69628BCull       /* its package (references.json projectiles) */
#define MINI_BASE HF_PROJECTILE_AMLS4X_ROCKET_SENTRY        /* 320 */
#define MINI_PACKAGE 0x11BBDF8CE39E5FC5ull
#define GUN_PACKAGE 0xC0052E5B38E18C33ull       /* the Commando's package: our unit, its textures and materials are patches of it (and the
                                                 * stock Commando's hands, sounds and backblast live there) */
#define FUNCTION_AMMO 8u                        /* WeaponFunctionType ProgrammableAmmo: the weapon menu's ammo switch */
#define ICON_SINGLE 0x3EFFF09CD12FB89Aull       /* firemode_single (the game's; our own icons come from the icons session) */
#define ICON_MULTI 0x081DCAF42DC2ECBBull        /* ammo_he */
#define MARK_BASE 181u                          /* HF_EXPLOSION_DUMMY: the Impaler's hit marker base (no effect of its own) */

/* the projectile pool (HfProjectileSystem), build 25480438 */
#define PS_RUNNING 0x28u
#define PS_COUNTER 0x30u       /* u32: shots fired so far; a shot's slot is its number & 0x7FF */
#define PS_FLAGS 0x203Cu       /* u16 per slot: bit 1 in flight, bit 0 ended */
#define PS_FLIGHT 0x3040u      /* 0x70 per slot: floats 0-2 position, 3-5 velocity, 12 distance flown */
#define PS_SOURCE 0x3B040u     /* 0x24 per slot: +0x0C the firing entity */
#define PS_HIT 0x4D040u        /* 0xC8 per slot: +0 the credited peer, +0xB9 "requested" */
#define PS_TYPE 0xE5040u       /* u32 per slot */
#define PS_SLOTS 2048u

static const char kDescription[] =
    "Five smart rockets, one launcher, no returns. Hold reload to choose: SINGLE TARGET sends one big rocket after "
    "one big enemy, MULTI TARGET splits each rocket into five for the small and medium ones. Look through the sight "
    "to lock.";

static HfRef g_weapon, g_rack;
static uint32_t g_stratagem;
static uint32_t g_dmgBig, g_dmgMini, g_dmgNone, g_boomBig, g_boomMini, g_split, g_big, g_mini, g_carrier;
static uint64_t g_payload[2], g_sources[2];
static HfEditorEntity g_editorEntities[2];
static HfEntityDef g_weaponDef, g_rackDef;
static HfMod* g_mod;
static volatile LONG g_roundOk;
static int g_dataIn, g_buildOk, g_rowsIn;
static ULONGLONG g_lastLook;
static uint32_t g_ruleBig, g_ruleMini;
static volatile LONG g_heldGun, g_avatar;
static float g_bigLife;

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
    static uintptr_t lastUnit, lastWorlds; static uint32_t atUnit;      /* 0.7.2: and a unit's matrices: its head is read right after its root */
    if (node == 0 && table < 0x10000) return 0;
    if (u == lastUnit && atUnit == g_update && lastWorlds != 0) return Rd(mod, lastWorlds + (uintptr_t)node * 64u, w, 64);
    if (table < 0x10000) return 0;
    if (table == lastTable && at == g_update && lastGraph != 0) graph = lastGraph;
    else
    {
        if (!Rd(mod, (uintptr_t)table + 0xE8u, &graph, 8) || graph < 0x10000) return 0;
        lastTable = table; lastGraph = graph; at = g_update;
    }
    if ((sg = ((HyGraphFn)graph)(u)) < 0x10000 || !Rd(mod, sg + 0x28u, &worlds, 8) || worlds < 0x10000) return 0;
    lastUnit = u; lastWorlds = worlds; atUnit = g_update;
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
/* A unit's root: position, and its +Y axis (a launcher's forward) when asked. */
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

/* ---- 0.7.2: where on an enemy to aim ------------------------------------------------------------------------------------
 * Its head bone, found by name with the engine's own two functions (HellForge's UnitHasNode / UnitNode; where the loader does not
 * map them, the same two from the engine's unit table on the known build, as the Auditor takes them), once an enemy. */
#define HY_X_HAS_NODE 0x1FE590u
#define HY_X_NODE 0x1FE5E0u
static HfFn_UnitHasNode g_hasNode;
static HfFn_UnitNode g_nodeOf;
static int g_nodeState;            /* 0 not asked, 1 bones can be found, -1 not */
static int NodeFns(HfMod* mod)
{
    static int waits;
    const HfApi* hf = HF_API(mod);
    if (g_nodeState) return g_nodeState > 0;
    const char* how = "HellForge's";
    g_hasNode = hf_fn_UnitHasNode(mod); g_nodeOf = hf_fn_UnitNode(mod);
    if ((g_hasNode == NULL || g_nodeOf == NULL) && g_buildOk && hf->module_base != NULL)
    {
        uintptr_t dll = hf->module_base("game.dll", NULL), exe = hf->module_base("helldivers2.exe", NULL);
        uint64_t engine = 0, units = 0, two[2] = {0, 0};
        g_hasNode = NULL; g_nodeOf = NULL; how = "the engine's unit table";
        if (exe == 0) exe = (uintptr_t)GetModuleHandleA(NULL);
        if (dll == 0 || !Rd(mod, dll + 0x3326308u, &engine, 8) || engine < 0x10000 || !Rd(mod, (uintptr_t)engine + 0x18u, &units, 8) || units < 0x10000 ||
            !Rd(mod, (uintptr_t)units + 0x6D0u, two, sizeof two) || two[0] == 0 || two[1] == 0) { if (waits++ < 600) return 0; }      /* the game has not filled its table yet: asked again */
        else if (two[0] == exe + HY_X_HAS_NODE && two[1] == exe + HY_X_NODE)
        {
#ifdef HY_TEST_HAS_NODE
            g_hasNode = HY_TEST_HAS_NODE; g_nodeOf = HY_TEST_NODE;
#else
            g_hasNode = (HfFn_UnitHasNode)(uintptr_t)two[0]; g_nodeOf = (HfFn_UnitNode)(uintptr_t)two[1];
#endif
        }
    }
    g_nodeState = g_hasNode != NULL && g_nodeOf != NULL ? 1 : -1;
    hf->log(mod, "aim: %s%s", g_nodeState > 0 ? "enemies are aimed at by their head bone, found with " : "no head bones on this loader and game build: aimed at the middle where it is known, else 1 m above the root", g_nodeState > 0 ? how : "");
    return g_nodeState > 0;
}
/* What is known of an enemy's aim point, kept by entity (its generation is part of the handle). node 0: no head */
typedef struct AimAt { uint32_t entity, unit; int node, big, sure; float sink; const float* body; ULONGLONG at; } AimAt;
#define AIMS 1024u
static AimAt g_aims[AIMS];
static const AimAt* AimFor(HfMod* mod, uint32_t entity, uint32_t unit)
{
    static const struct { uint32_t name; float sink; const char* text; } kHead[2] = {{0x8C5570C9u, 0.0f, "head"}, {0xB9B5A67Fu, HY_SNOUT_SINK, "head1"}};
    static uint64_t said[64]; static uint8_t sure[64]; static int nSaid;
    AimAt* a = &g_aims[entity % AIMS];
    ULONGLONG now = GetTickCount64();
    if (a->entity == entity && a->unit == unit && (a->sure || now - a->at < 2000)) return a;      /* no head found: looked for again (it may still be loading) */
    uint32_t own = 0; uint64_t resource = EntityOf(mod, entity, &own);
    if (resource == 0 || own != unit) return NULL;
    memset(a, 0, sizeof *a);
    a->entity = entity; a->unit = unit; a->at = now; a->big = HyIsEnemy(resource, kHyBig, sizeof kHyBig / sizeof kHyBig[0]);
    const char* what = "nothing known: 1 m above its root";
    for (size_t i = 0; i < sizeof kHyBody / sizeof kHyBody[0]; i++) if (kHyBody[i].resource == resource) { a->body = kHyBody[i].at; a->sure = 1; what = "its middle (it has no head bone)"; }
    if (a->body == NULL && NodeFns(mod))
        for (int i = 0; i < 2 && a->node == 0; i++)
            if (g_hasNode(unit, kHead[i].name))
            {
                uint32_t node = g_nodeOf(unit, kHead[i].name);
                if (node > 0 && node < 4096u) { a->node = (int)node; a->sink = kHead[i].sink; a->sure = 1; what = kHead[i].text; }
            }
    int k = 0;
    while (k < nSaid && said[k] != resource) k++;
    if (k < 64 && (k == nSaid ? a->sure || g_nodeState != 0 : a->sure && !sure[k]))      /* once a type; again when its head is found after all */
    {
        if (k == nSaid) nSaid++;
        said[k] = resource; sure[k] = (uint8_t)a->sure;
        HF_API(mod)->log(mod, "aim: enemy type %016llX (entity %08x, %s): %s%s", (unsigned long long)resource, entity, a->big ? "big" : "small or medium", what,
            a->node == 0 ? "" : a->big ? " bone, aimed at itself" : " bone, aimed at three quarters of the way up to it");
    }
    return a;
}
/* An enemy's root and the point a rocket goes for. 0: its pose does not read. */
static int AimPos(HfMod* mod, uint32_t entity, uint32_t unit, float root[3], float aim[3])
{
    float w[16], n[16]; const float* head = NULL;
    if (!UnitWorld(mod, unit, w)) return 0;
    const AimAt* a = HY_AIM_BODY ? AimFor(mod, entity, unit) : NULL;
    if (a != NULL && a->node > 0)
    {
        void* u = g_unitOf(unit);              /* its matrices are known from the root's read just now (table 0: from nowhere else) */
        if (u != NULL && NodeWorld(mod, unit, (uintptr_t)u, 0, a->node, n)) head = n + 12;
    }
    memcpy(root, w + 12, 12);
    HyAimPoint(w, head, a != NULL && a->big, HY_SMALL_SHARE, a != NULL ? a->sink : 0.0f, a != NULL ? a->body : NULL, HY_AIM_HEIGHT, HY_AIM_MIN, HY_HEAD_MAX, aim);
    return HyFinite3(aim);
}

/* ---- the round: the Leadwall's way (the record takes our rocket once its package is in) ------------------------------- */
static int g_shared;          /* the launcher's records are the stock Commando's own: nothing of them is written */
static int EnsureRound(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static int noted, model;
    /* 0.1.1: the model's package is asked for by this mod as well, held for the session; first of all, so no early return
     * below skips it. 0.1.0 had no model in game (user, 12-09: an empty hellpod): its stratagem row named the EAT-17 as the
     * item whose package it loads, in the place of the Commando, so the game's console log shows package DE96CD7CC69628BC
     * asked for with the Hydra and C0052E5B38E18C33 never. */
    if (model != HF_PACKAGE_RESIDENT) model = hf->load_package(mod, GUN_PACKAGE);
    if (!g_dataIn || g_shared || g_weapon == 0 || g_big == 0) return 0;
    HfProjectileWeapon* gun = hf_record(mod, g_weapon, HfProjectileWeapon);
    if (gun == NULL) return 0;
    if (HY_FIRE_RPM > 0.0f && gun->fire_rate[1] > HY_FIRE_RPM)      /* 0.2.0 (user 12-09: "it should have lower firerate") */
    {
        hf->log(mod, "%s: fire rate was %.0f / %.0f / %.0f rounds a minute; now %.0f in each slot that had one", when, (double)gun->fire_rate[0], (double)gun->fire_rate[1], (double)gun->fire_rate[2], (double)HY_FIRE_RPM);
        for (int k = 0; k < 3; k++) if (gun->fire_rate[k] > HY_FIRE_RPM) gun->fire_rate[k] = HY_FIRE_RPM;
    }
    if (gun->projectile == g_big) { InterlockedExchange(&g_roundOk, 1); return 1; }
    int state = hf->load_package(mod, BIG_PACKAGE), mini = hf->load_package(mod, MINI_PACKAGE);
    if (state == HF_PACKAGE_RESIDENT)
    {
        uint32_t was = gun->projectile;
        gun->projectile = g_big;
        InterlockedExchange(&g_roundOk, 1);
        hf->log(mod, "%s: the launcher's record fired projectile %u; now our big rocket %u (the small rocket's package: state %d; the model's package: state %d)", when, was, g_big, mini, model);
        return 1;
    }
    if (noted++ < 8) hf->log(mod, "%s: the big rocket's package is not resident yet (state %d; the small rocket's %d; the model's %d)", when, state, mini, model);
    return 0;
}

/* ---- homing rules of HellForge's own: the big rocket always, the minis with HY_MINI_SDK_HOMING ---------------------------------- */
static void EnsureRules(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    if (g_big == 0 || g_mini == 0) return;
    if (!HY_BIG_OWN && g_ruleBig == 0)
    {
        HfHoming h = {sizeof h};
        h.projectile = g_big; h.sources = g_sources; h.turn_rate = HY_BIG_TURN; h.cone = HY_BIG_CONE; h.range = HY_BIG_RANGE;
        h.arm_distance = HY_BIG_ARM; h.aim_height = HY_AIM_HEIGHT; h.flags = HF_SHOT_MULTIPLAYER;
        g_ruleBig = hf->homing(mod, &h);
        hf->log(mod, "%s: homing rule for the big rocket %u: %s%s (turn %.0f deg/s, cone %.0f, range %.0f m, arms at %.0f m)", when, g_big, g_ruleBig ? "on" : "REFUSED: ",
            g_ruleBig ? "" : hf->last_log(mod), (double)HY_BIG_TURN, (double)HY_BIG_CONE, (double)HY_BIG_RANGE, (double)HY_BIG_ARM);
    }
    int want = HY_MINI_SDK_HOMING;
    if (want && g_ruleMini == 0)
    {
        HfHoming h = {sizeof h};
        h.projectile = g_mini; h.sources = NULL; h.turn_rate = HY_MINI_TURN; h.cone = HY_MINI_SDK_CONE; h.range = HY_PICK_RANGE;
        h.arm_distance = HY_MINI_ARM; h.aim_height = HY_AIM_HEIGHT; h.flags = HF_SHOT_MULTIPLAYER;
        g_ruleMini = hf->homing(mod, &h);
        hf->log(mod, "%s: HellForge homing rule for the small rockets %u: %s%s", when, g_mini, g_ruleMini ? "on" : "REFUSED: ", g_ruleMini ? "" : hf->last_log(mod));
    }
    else if (!want && g_ruleMini != 0)
    {
        int ok = hf->stop_shots(mod, g_ruleMini);
        hf->log(mod, "%s: HellForge homing rule for the small rockets taken off (%s): this mod steers them", when, ok ? "done" : "it was not there");
        g_ruleMini = 0;
    }
}

typedef struct Target { uint32_t entity, unit; } Target;

/* ---- 0.7.0 co-op: whose a shot or a blast is ---------------------------------------------------------------------------- */
/* Every machine of the lobby flies its own copy of every shot and sets off its own copy of its blasts. The shooter's machine
 * alone decides (steering, the split) and tells the others; the damage a rocket does counts only there too. */
static uint32_t g_role;             /* HF_SESSION_SOLO / HOST / JOINER, looked up twice a second and at a mission's start */
static uint64_t g_myPeer;           /* this machine's peer id; 0 not known (yet) */
static int g_netOn;                 /* the mod channel is there */
static int g_netLines;
#define LOCAL_PEER 0x347CEF0u       /* game.dll+: the network user, whose peer id is at +0xB398 (HellForge's event_sources.c; build 25480438) */
static void RoleLook(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (!HY_COOP) return;               /* every machine then thinks itself alone, as until 0.6.6 */
    HfSession se; memset(&se, 0, sizeof se);
    if (hf->session != NULL) hf->session(mod, &se);
    uint32_t was = g_role; uint64_t peerWas = g_myPeer, user = 0, peer = 0;
    g_role = se.role;
    uintptr_t dll = g_buildOk && hf->module_base != NULL ? hf->module_base("game.dll", NULL) : 0;
    if (dll != 0 && Rd(mod, dll + LOCAL_PEER, &user, 8) && Rd(mod, (uintptr_t)user + 0xB398u, &peer, 8) && peer != 0) g_myPeer = peer;
    if ((g_role != was || g_myPeer != peerWas) && g_netLines++ < 60)
        hf->log(mod, "co-op: this machine is %s, its peer %016llx%s", g_role == HF_SESSION_JOINER ? "a guest" : g_role == HF_SESSION_HOST ? "the host" : "alone", (unsigned long long)g_myPeer,
            g_netOn ? "" : "; no mod channel: the others are told nothing");
}
static void RoleTick(HfMod* mod, float dt)
{
    static float wait;
    if ((wait -= dt) > 0) return;
    wait = 0.5f;
    RoleLook(mod);
}
/* 1: ours. Alone everything is; else the credited peer says it, and where that is not known, the entity it comes from. */
static int Ours(uint64_t creditor, uint32_t source, uint32_t owner)
{
    if (g_role == HF_SESSION_SOLO) return 1;
    if (creditor != 0 && g_myPeer != 0) return creditor == g_myPeer;
    uint32_t gun = (uint32_t)g_heldGun, me = (uint32_t)g_avatar;
    return (source != 0 && (source == gun || source == me)) || (owner != 0 && owner == me);
}

/* ---- carriers: where each one was last seen and which way it flew (its split's direction) --------------------------- */
typedef struct Launch { ULONGLONG at, since; long long flew; float pos[3], dir[3]; int climb, nl; Target locks[HY_LOCKS]; } Launch;     /* climb (0.6.0): a top-attack carrier; locks (0.7.0): its own */
#define LAUNCHES 8
static Launch g_launch[LAUNCHES];
static int g_launchN;
static ULONGLONG g_shotAt;                /* when a rocket of our launcher last showed in the pool */
static LONG g_shots;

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
        if (!said && g_heldGun != 0) { said = 1; HF_API(mod)->log(mod, "camera: the game has made no world-to-screen call yet (none seen while the Hydra is in hand)"); }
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
            HF_API(mod)->log(mod, "camera %ld of %ld (%p): vertical fov %.4f (%.2f deg if radians), near %.3f far %.1f, %ld calls so far; Hydra %s", (long)i, (long)n, cam, (double)v[3],
                (double)(v[3] * 180.0f / HY_PI), (double)v[0], (double)v[1], (long)g_cameraCalls, g_heldGun != 0 ? "in hand" : "not in hand");
            lastFov[i] = v[3];
        }
    }
}

/* ---- our blasts: the split marker, and the shooter's safety ------------------------------------------------------------ */
typedef struct Blast { float pos[3]; ULONGLONG at; } Blast;
#define BLASTS 8
static Blast g_blasts[BLASTS];
static int g_blastNext;
/* top (0.6.0): its rockets dive onto their targets. peer (0.7.0): 0 ours; else the player whose split it is, prepared by their
 * machine: here it is only shown, its rockets fired in the name of their Helldiver (avatar) */
typedef struct Split { int active, prepared, next, have, own, top, climbed; float pos[3], dir[3]; Target tgt[HY_MINIS]; ULONGLONG at; uint64_t peer; uint32_t avatar; } Split;
#define OWN_SPLITS 4                /* the first ones are ours, the rest the other players': theirs never take our place */
#define SPLITS 10
static Split g_splits[SPLITS];

static void OnExplosion(HfMod* mod, const HfExplosionEvent* e, void* user)
{
    static int lines;
    (void)user;
    if (e == NULL || e->type == 0 || (e->type != g_split && e->type != g_boomBig && e->type != g_boomMini)) return;
    ULONGLONG now = GetTickCount64();
    if (lines++ < 120)
        HF_API(mod)->log(mod, "blast: %s (type %u) at %.2f %.2f %.2f, source %08x owner %08x (our launcher %08x, our Helldiver %08x), %llu ms after the last shot", e->type == g_split ? "SPLIT marker" :
            e->type == g_boomBig ? "big rocket" : "small rocket", e->type, (double)e->position[0], (double)e->position[1], (double)e->position[2], e->source, e->owner,
            (uint32_t)g_heldGun, (uint32_t)g_avatar, (unsigned long long)(g_shotAt ? now - g_shotAt : 0));
    if (e->type != g_split)
    {
        Blast* b = &g_blasts[g_blastNext]; g_blastNext = (g_blastNext + 1) % BLASTS;
        memcpy(b->pos, e->position, sizeof b->pos); b->at = now ? now : 1;
        return;
    }
    /* 0.7.0: another player's carrier: their machine splits it and says where (until 0.6.6 a host fired five rockets of its own here) */
    if (!Ours(e->creditor, e->source, e->owner)) return;
    for (int i = 0; i < OWN_SPLITS; i++)
        if (!g_splits[i].active)
        {
            Split* s = &g_splits[i];
            memset(s, 0, sizeof *s);
            memcpy(s->pos, e->position, sizeof s->pos); s->at = now; s->own = !HY_MINI_SDK_HOMING; s->active = 1;
            return;
        }
    HF_API(mod)->log(mod, "split: %d splits are waiting already: this one is dropped", OWN_SPLITS);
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
        if (!HyOwnBlastSafe(now, b->at, HyLen(d), HY_SAFE_MS, HY_SAFE_M, e->damage.kind)) continue;
        e->cancel = 1;
        if (lines++ < 40) HF_API(mod)->log(mod, "safety: cancelled %d damage on you (kind %u, %.1f m from our blast, %llu ms after it)", e->damage.amount, e->damage.kind, (double)HyLen(d),
            (unsigned long long)(now - b->at));
        return;
    }
}

/* ---- enemies: the living ones of the health records (HellForge's own homing reads them the same way) ------------------ */
#define CANDS 256
static HyCand g_cands[CANDS];
static int g_bySize = HY_BY_SIZE;           /* 0.6.6; the bench turns it off for the tests that are not about size */
static ULONGLONG g_scanAt; static int g_scanN;      /* 0.7.0: when g_cands was filled (0: not usable), and how many */
static int ScanEnemies(HfMod* mod)
{
    HfHealthManager* hm = hf_global_HealthManager(mod);
    uint8_t h[0x40]; uint32_t count; uint64_t descriptors, records;         /* +0x1020 count, +0x1048 descriptors, +0x1058 records */
    int n = 0;
    g_scanAt = 0;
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
        if (AimPos(mod, entity, unit, c->pos, c->aim)) n++;
    }
    g_scanAt = GetTickCount64(); g_scanN = n;
    return n;
}
/* For a log line only: the last scan when it is under 0.1 s old (five small rockets land within a few updates of each other). */
static int RecentEnemies(HfMod* mod) { return g_scanAt != 0 && GetTickCount64() - g_scanAt < 100 ? g_scanN : ScanEnemies(mod); }

/* ---- the projectile pool: our shots as they appear; the minis this mod steers; the others only watched ----------------- */
typedef struct Tracked
{
    int slot; uint32_t type; Target tgt; float distance; ULONGLONG since; int steered, lost;
    float turn, arm;                           /* degrees a second, and the metres it flies before it steers */
    int observe;                               /* 1: watched only (HellForge's rule may steer it): never written */
    int split;                                 /* a carrier whose split has taken its direction already */
    int climb; float up[3], apex[3];           /* 0.6.0: a carrier steered to `apex` (along `up` once past it) to its split (top attack) */
    int haveLast; float first[3], last[3], pos[3], turned;
    /* 0.7.0 */
    uint64_t peer; float start[3];             /* 0: ours; else the player it is credited to (a copy of their shot), and where it began */
    int told;                                  /* a copy whose shooter's word has been taken */
    float life, lifeNow; int lifeOk;           /* its flight's +0x34, first and last read; 1: it was the row's flight time, as the game fills it */
    int nl; Target locks[HY_LOCKS];            /* a carrier of ours: the locks it was fired with */
} Tracked;
#define TRACKED 96
static Tracked g_tracked[TRACKED];
static int g_trackedN;
/* a small rocket asked for (spawn_projectile) and not yet seen in the pool: where and which way it starts, and its target */
typedef struct Expect { Target tgt; ULONGLONG at; int own; uint64_t peer; float pos[3], dir[3]; } Expect;      /* peer (0.7.0): 0 ours, else the player it is shown for */
#define EXPECT 64
static Expect g_expect[EXPECT];
static int g_expectN;
static uintptr_t g_pool;
static uint32_t g_counter;
static int g_poolHeld;
/* 0.2.0 the lock: what LockTick holds now, and what a carrier took with it at its shot */
static HyLockState g_lock;
static HyHear g_hear; static int g_hearAlive;   /* 0.6.3 the sounds' memory; whether a target last heard as locked was among the living at the last scan */
static int g_lockView, g_lockMax = HY_LOCKS;   /* 0.6.3: how LockTick looked this update (0 not at all, 1 the sight, 3 third person, 2 no camera), and the mode's number of locks */
static volatile float g_lockIdle = 99.0f;    /* 0.4.1: seconds since you last looked through the sight (0 while you do) */
static Target g_carLock[HY_LOCKS];
static int g_carLockN;
static ULONGLONG g_carLockAt;
static float g_splitWant = HY_SPLIT_S;
static int32_t g_roundsLeft = -1;

static float Deg(float cosine) { return acosf(fmaxf(-1.0f, fminf(1.0f, cosine))) * 180.0f / HY_PI; }
static const char* TypeName(uint32_t type) { return type == g_big ? "big rocket" : type == g_carrier ? "carrier" : "small rocket"; }
static Tracked* Track(HfMod* mod, int slot, uint32_t type, Target tgt, const float f[14], ULONGLONG now, int observe)
{
    if (g_trackedN >= TRACKED) { HF_API(mod)->log(mod, "track: %d rockets followed already: slot %d flies on unfollowed", TRACKED, slot); return NULL; }
    Tracked* t = &g_tracked[g_trackedN++];
    memset(t, 0, sizeof *t);
    t->slot = slot; t->type = type; t->tgt = tgt; t->distance = f[12]; t->since = now; t->observe = observe;
    t->turn = type == g_big ? HY_BIG_TURN : HY_MINI_TURN; t->arm = type == g_big ? HY_BIG_ARM : HY_MINI_ARM;
    memcpy(t->pos, f, sizeof t->pos); memcpy(t->start, f, sizeof t->start);
    {
        const HfProjectileSettings* row = (const HfProjectileSettings*)HF_API(mod)->projectile_row(type);
        t->life = t->lifeNow = f[13];
        t->lifeOk = row != NULL && row->type == type && f[13] > 0.0f && f[13] > row->lifetime - 0.3f && f[13] < row->lifetime + 0.01f;
    }
    float way[3] = {f[3], f[4], f[5]};
    if (HyFinite3(way) && HyNorm(way)) { memcpy(t->first, way, sizeof way); memcpy(t->last, way, sizeof way); t->haveLast = 1; }
    return t;
}
/* A followed rocket's end: how far its direction changed (the proof of steering, ours or HellForge's) and how near an
 * enemy it ended. */
static void TrackEnd(HfMod* mod, const Tracked* t, ULONGLONG now, const char* end)
{
    static int lines, others;
    if (t->peer != 0 && others++ >= 30) return;        /* 0.7.0: the other players' copies do not use up our lines */
    if (lines++ >= 160) return;
    float yaw = 0, pitch = 0, net = 0, nearD = -1.0f;
    uint32_t nearE = 0;
    char target[40] = "";
    if (t->haveLast)
    {
        yaw = (atan2f(t->last[0], t->last[1]) - atan2f(t->first[0], t->first[1])) * 180.0f / HY_PI;
        if (yaw > 180.0f) yaw -= 360.0f;
        if (yaw < -180.0f) yaw += 360.0f;
        pitch = (asinf(fmaxf(-1.0f, fminf(1.0f, t->last[2]))) - asinf(fmaxf(-1.0f, fminf(1.0f, t->first[2])))) * 180.0f / HY_PI;
        net = Deg(HyDot(t->first, t->last));
    }
    int found = RecentEnemies(mod);
    for (int i = 0; i < found; i++)
    {
        float d[3] = {g_cands[i].aim[0] - t->pos[0], g_cands[i].aim[1] - t->pos[1], g_cands[i].aim[2] - t->pos[2]};
        float l = HyLen(d);
        if (isfinite(l) && (nearD < 0 || l < nearD)) { nearD = l; nearE = g_cands[i].entity; }
    }
    if (t->tgt.entity != 0) wsprintfA(target, ", target %08x", t->tgt.entity);
    HF_API(mod)->log(mod, "%s: slot %d (%s%s) done after %llu ms, %.1f m flown: %s. Direction: %.1f deg off its first (yaw %+.1f, + is right; pitch %+.1f), %.1f deg turned in all; written by this mod %d times%s. Ended at %.1f %.1f %.1f, %.1f m from the nearest living enemy (%08x; %d read; -1: none). Flight time field %.2f -> %.2f%s",
        t->observe ? "watch" : "steer", t->slot, TypeName(t->type), target, (unsigned long long)(now - t->since), (double)t->distance, end, (double)net, (double)yaw, (double)pitch,
        (double)t->turned, t->steered, t->lost ? ", target lost on the way" : "", (double)t->pos[0], (double)t->pos[1], (double)t->pos[2], (double)nearD, nearE, found, (double)t->life, (double)t->lifeNow, t->peer != 0 ? " (another player's)" : "");
}

/* ---- 0.7.0 co-op: the word about a shot, out and in ------------------------------------------------------------------------ */
_Static_assert(HY_NET_TARGETS == HY_MINIS && HY_LOCKS <= HY_NET_TARGETS, "a word holds a target for every small rocket");
typedef struct Word { int used; uint64_t from; ULONGLONG at; HyMsg m; } Word;      /* a word that came before this machine saw its shot */
#define WORDS 8
static Word g_words[WORDS];
static void NetSend(HfMod* mod, HyMsg* m, const Target* tgt, int n)
{
    const HfApi* hf = HF_API(mod);
    static HfFn_EntityToNetwork toNet; static int asked;
    if (!HY_COOP || !g_netOn || g_role == HF_SESSION_SOLO) return;
    if (!asked) { asked = 1; toNet = hf_fn_EntityToNetwork(mod); if (toNet == NULL) hf->log(mod, "co-op: network ids cannot be asked for: the others see your rockets without their targets"); }
    m->magic = HY_NET_MAGIC; m->version = HY_NET_VERSION; m->count = 0;
    for (int k = 0; k < HY_NET_TARGETS; k++) m->net[k] = HY_NET_NONE;
    for (int k = 0; k < n && k < HY_NET_TARGETS; k++)          /* one without an id keeps its place: the small rockets are shared out by place */
        m->net[m->count++] = toNet != NULL && EntityAlive(mod, tgt[k].entity) ? toNet(tgt[k].entity) : HY_NET_NONE;
    int r = hf->send(mod, HF_TO_ALL, m, sizeof *m);
    if (g_netLines++ < 60) hf->log(mod, "co-op: told the others of %s at %.1f %.1f %.1f, %d target(s): %s", m->kind == HY_NET_SPLIT ? "our split" : m->flags & HY_NET_CARRIER ? "our carrier" : "our big rocket",
        (double)m->pos[0], (double)m->pos[1], (double)m->pos[2], m->count, r == 0 ? "sent" : hf->last_log(mod));
}
/* A word's target on this machine: a living enemy of the game's, or none (its rockets then fly straight). */
static int NetTarget(HfMod* mod, uint32_t network, Target* out)
{
    out->entity = out->unit = 0;
    if (network >= HY_NET_NONE) return 0;
    uint32_t entity = HF_API(mod)->entity_of_network(mod, network), unit = 0;
    if (entity == 0 || entity == 0xFFFFFFFFu) return 0;
    uint64_t resource = EntityOf(mod, entity, &unit);
    if (resource == 0 || !HyIsEnemy(resource, kHyEnemies, sizeof kHyEnemies / sizeof kHyEnemies[0]) || !EntityAlive(mod, entity)) return 0;
    out->entity = entity; out->unit = unit;
    return 1;
}
/* Writes a copy's flight time (its flight's +0x34), so a carrier's copy ends where the real one splits. Only where that field
 * held this machine's own row's flight time at the start, as the game fills it (Track): anything else is left alone. */
static int LifeSet(HfMod* mod, const Tracked* t, float life)
{
    uint16_t flags = 0; uint32_t type = 0;
    if (!g_poolHeld || !t->lifeOk || !isfinite(life) || life < 0.0f) return 0;
    uintptr_t sys = g_pool;
    if (!Rd(mod, sys + PS_TYPE + (uintptr_t)t->slot * 4, &type, 4) || type != t->type || !Rd(mod, sys + PS_FLAGS + (uintptr_t)t->slot * 2, &flags, 2) || !(flags & 2) || (flags & 1)) return 0;
    return HF_API(mod)->write(sys + PS_FLIGHT + (uintptr_t)t->slot * 0x70 + 0x34, &life, 4) == 0;
}
/* The shooter's word meets this machine's copy of their shot: it follows what theirs follows. */
static void WordTake(HfMod* mod, Tracked* t, const HyMsg* m, ULONGLONG now)
{
    Target tgt = {0, 0}; int life = 0;
    t->told = 1;
    if (m->flags & HY_NET_CARRIER)
    {
        float way[3] = {m->dir[0] - t->pos[0], m->dir[1] - t->pos[1], m->dir[2] - t->pos[2]}, left = m->life - (float)(now - t->since) / 1000.0f;
        if ((m->flags & HY_NET_TOP) && HyNorm(way))
        { t->climb = 1; t->observe = 0; memcpy(t->up, way, sizeof way); memcpy(t->apex, m->dir, sizeof t->apex); t->turn = HY_CAR_TURN; t->arm = HY_CAR_ARM; }
        life = LifeSet(mod, t, left > 0.0f ? left : 0.0f);
    }
    else if (m->count > 0 && NetTarget(mod, m->net[0], &tgt)) { t->tgt = tgt; t->observe = 0; }
    if (g_netLines++ < 60) HF_API(mod)->log(mod, "co-op: slot %d is peer %016llx's %s: %s%s", t->slot, (unsigned long long)t->peer, TypeName(t->type),
        t->climb ? "it climbs" : tgt.entity ? "it follows their lock" : "it flies straight", life ? ", and ends with theirs" : "");
}
static int WordFits(const Tracked* t, uint64_t from, const HyMsg* m)
{
    float d[3] = {t->start[0] - m->pos[0], t->start[1] - m->pos[1], t->start[2] - m->pos[2]};
    return !t->told && t->peer == from && t->type == (m->flags & HY_NET_CARRIER ? g_carrier : g_big) && HyLen(d) <= HY_COOP_NEAR;
}
/* This machine just saw the copy: the word may have come first. */
static void WordLook(HfMod* mod, Tracked* t, ULONGLONG now)
{
    int best = -1;
    for (int i = 0; i < WORDS; i++)
    {
        if (g_words[i].used && now - g_words[i].at > HY_COOP_WAIT_MS) g_words[i].used = 0;
        if (g_words[i].used && WordFits(t, g_words[i].from, &g_words[i].m) && (best < 0 || g_words[i].at < g_words[best].at)) best = i;      /* the oldest: shots and words keep their order */
    }
    if (best >= 0) { g_words[best].used = 0; WordTake(mod, t, &g_words[best].m, now); }
}
/* The Helldiver of the player a peer id names, or 0 (the Impaler's and the EXO-K's AvatarOfPeer). */
static uint32_t AvatarOfPeer(HfMod* mod, uint64_t peerId)
{
    uintptr_t pm = g_buildOk ? (uintptr_t)hf_global_PlayerManager(mod) : 0; uint32_t count = 99;
    if (!pm || peerId == 0 || !Rd(mod, pm + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t peer = 0; uint32_t state = 0, network = HY_NET_NONE;
        if (!Rd(mod, pm + 0x2C8u + 0x38u * i, &peer, 8) || peer != peerId) continue;
        if (!Rd(mod, pm + 0x2E0u + 0x38u * i, &state, 4) || state != 3 || !Rd(mod, pm + 0x3A8u + 0x20u * i, &network, 4) || network >= HY_NET_NONE) return 0;
        uint32_t entity = HF_API(mod)->entity_of_network(mod, network);
        return entity != 0xFFFFFFFFu ? entity : 0;
    }
    return 0;
}
static void SplitShown(HfMod* mod, uint64_t from, const HyMsg* m, ULONGLONG now)
{
    const HfApi* hf = HF_API(mod);
    int best = -1, here = 0; float bestD = 1e9f;
    for (int i = 0; i < g_trackedN; i++)      /* this machine's copy of that carrier ends now: of two in the air the one nearest the split (a later one with a near lock splits first) */
    {
        const Tracked* t = &g_tracked[i];
        float d[3] = {t->pos[0] - m->pos[0], t->pos[1] - m->pos[1], t->pos[2] - m->pos[2]};
        if (t->type == g_carrier && t->peer == from && !t->split && HyLen(d) < bestD) { best = i; bestD = HyLen(d); }
    }
    if (best >= 0) { g_tracked[best].split = 1; g_tracked[best].told = 1; LifeSet(mod, &g_tracked[best], 0.0f); }
    uint32_t avatar = AvatarOfPeer(mod, from);
    if (avatar == 0) { if (g_netLines++ < 60) hf->log(mod, "co-op: peer %016llx split a carrier, but their Helldiver is not found here: not shown", (unsigned long long)from); return; }
    for (int i = OWN_SPLITS; i < SPLITS; i++)
    {
        Split* s = &g_splits[i];
        if (s->active) continue;
        memset(s, 0, sizeof *s);
        memcpy(s->pos, m->pos, sizeof s->pos); memcpy(s->dir, m->dir, sizeof s->dir); HyNorm(s->dir);
        s->at = now; s->own = 1; s->prepared = 1; s->top = (m->flags & HY_NET_TOP) != 0; s->peer = from; s->avatar = avatar; s->have = m->count;
        for (int k = 0; k < s->have; k++) here += NetTarget(mod, m->net[k], &s->tgt[k]);
        s->active = 1;
        if (g_netLines++ < 60) hf->log(mod, "co-op: peer %016llx's carrier split at %.1f %.1f %.1f: %d target(s), %d of them here", (unsigned long long)from, (double)m->pos[0], (double)m->pos[1], (double)m->pos[2], s->have, here);
        return;
    }
    if (g_netLines++ < 60) hf->log(mod, "co-op: too many splits of other players at once: one is not shown");
}
static ULONGLONG g_netSecond; static int g_netTaken;       /* the messages taken in this second */
static void OnMessage(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)event;
    HyMsg m; ULONGLONG now = GetTickCount64();
    (void)user;
    if (e == NULL || e->info.kind != HF_ON_MESSAGE || e->bytes < 8 || e->bytes > HF_MESSAGE_MAX) return;
    memset(&m, 0, sizeof m); memcpy(&m, e->data, e->bytes < sizeof m ? e->bytes : sizeof m);
    if (m.magic == HY_NET_MAGIC && m.version != HY_NET_VERSION)
    { if (g_netLines++ < 60) HF_API(mod)->log(mod, "co-op: peer %016llx has another version of the Hydra (message version %u, ours %u): everyone needs the same one", (unsigned long long)e->from, m.version, HY_NET_VERSION); return; }
    if (!HyMsgOk(&m, e->bytes)) { if (g_netLines++ < 60) HF_API(mod)->log(mod, "co-op: a message from peer %016llx does not read as one of ours (%u bytes): ignored", (unsigned long long)e->from, e->bytes); return; }
    if (!g_buildOk || !g_poolHeld || e->from == 0 || e->from == g_myPeer) return;          /* no mission here, or our own word */
    if (now - g_netSecond >= 1000) { g_netSecond = now; g_netTaken = 0; }
    if (g_netTaken++ >= HY_COOP_RATE) return;
    g_update++;                         /* messages come before this mod's update: nothing kept from the last one is used */
    if (m.kind == HY_NET_SPLIT) { SplitShown(mod, e->from, &m, now); return; }
    int best = -1, at = 0;
    for (int i = 0; i < g_trackedN; i++)
        if (WordFits(&g_tracked[i], e->from, &m) && now - g_tracked[i].since <= HY_COOP_WAIT_MS && (best < 0 || g_tracked[i].since < g_tracked[best].since)) best = i;
    if (best >= 0) { WordTake(mod, &g_tracked[best], &m, now); return; }
    for (int i = 0; i < WORDS; i++)         /* its copy is not here yet: kept; the oldest goes when all are taken */
    {
        if (!g_words[i].used) { at = i; break; }
        if (g_words[i].at < g_words[at].at) at = i;
    }
    g_words[at].used = 1; g_words[at].from = e->from; g_words[at].at = now; g_words[at].m = m;
}
/* One small rocket through the game's own fire call, on this machine only: for a guest's own split (spawn_projectile is the
 * host's alone) and for showing another player's. Its damage counts only on the machine that owns `entity` (the game checks
 * that itself), so a shown one does none. 1 fired, 0 not (why), -1 its package is loading. */
static int FireHere(HfMod* mod, uint32_t entity, const float p[3], const float d[3], const char** why)
{
    static HfFn_FireProjectile fire; static int asked;
    const HfApi* hf = HF_API(mod);
    uint8_t running = 0;
    if (!g_buildOk) { *why = "another game build"; return 0; }
    if (!asked) { asked = 1; fire = hf_fn_FireProjectile(mod); }
    if (fire == NULL) { *why = "the game's fire call is not mapped"; return 0; }
    if (hf->game_state == NULL || hf->game_state(mod) != HF_STATE_MISSION) { *why = "not in a mission"; return 0; }
    uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(mod);
    if (sys == 0 || !Rd(mod, sys + PS_RUNNING, &running, 1) || running != 1) { *why = "projectiles are not running"; return 0; }
    if (!HyFinite3(p) || fabsf(p[0]) > 100000.0f || fabsf(p[1]) > 100000.0f || fabsf(p[2]) > 100000.0f || !HyFinite3(d) || fabsf(HyLen(d) - 1.0f) > 0.01f) { *why = "a bad position or direction"; return 0; }
    if (EntityOf(mod, entity, NULL) == 0 || !EntityAlive(mod, entity)) { *why = "its Helldiver is gone"; return 0; }
    const HfProjectileSettings* row = (const HfProjectileSettings*)hf->projectile_row(g_mini);
    if (row == NULL || row->type != g_mini) { *why = "its row does not read"; return 0; }
    int pkg = hf->load_package(mod, MINI_PACKAGE);
    if (pkg == HF_PACKAGE_LOADING) return -1;
    if (pkg != HF_PACKAGE_RESIDENT) { *why = "its package did not load"; return 0; }
    fire((void*)sys, g_mini, p, d, entity, 0, 0);
    return 1;
}

static void NewShot(HfMod* mod, uintptr_t sys, int slot, uint32_t type, ULONGLONG now)
{
    static int lines;
    uint16_t flags = 0; float f[14] = {0}; uint64_t creditor = 0; uint8_t requested = 0xEE; uint32_t source = 0, f50 = 0xEEEEEEEEu;
    uintptr_t flight = sys + PS_FLIGHT + (uintptr_t)slot * 0x70, hit = sys + PS_HIT + (uintptr_t)slot * 0xC8;
    Rd(mod, sys + PS_FLAGS + (uintptr_t)slot * 2, &flags, 2);
    int fOk = Rd(mod, flight, f, sizeof f) && HyFinite3(f) && HyFinite3(f + 3) && HyLen(f + 3) > 1.0f;     /* 0.6.0 review: the climb needs it */
    Rd(mod, flight + 0x50, &f50, 4);
    Rd(mod, hit, &creditor, 8);
    Rd(mod, hit + 0xB9, &requested, 1);
    Rd(mod, sys + PS_SOURCE + (uintptr_t)slot * 0x24 + 0x0C, &source, 4);
    uint64_t resource = EntityOf(mod, source, NULL);
    const char* who = source != 0 && source == (uint32_t)g_heldGun ? "our launcher in hand" : resource != 0 && resource == (uint64_t)g_weapon ? "a Hydra" :
        source != 0 && source == (uint32_t)g_avatar ? "your Helldiver" : "something else";
    /* HellForge's own test of a new shot (actions.c ActShotOurs), the credited peer aside: only then can a homing rule take it */
    int taken = (flags & 2) && requested == 0 && f50 == 0;
    if (g_role != HF_SESSION_SOLO && g_myPeer == 0 && creditor != 0 && source != 0 && source == (uint32_t)g_heldGun) g_myPeer = creditor;      /* 0.7.0: the game's own place for it did not read: learnt */
    uint64_t peer = Ours(creditor, source, 0) ? 0 : creditor != 0 ? creditor : 1;      /* 0 ours; 1: somebody's, not known whose */
    if (lines++ < 160)
        HF_API(mod)->log(mod, "pool: new %s in slot %d: flags %04x, credited peer %016llx, requested %u, flight+0x50 %u, source %08x (%s, resource %016llx), at %.2f %.2f %.2f, speed %.1f m/s (%.2f %.2f %.2f), flown %.2f m. HellForge's homing %s (the credited peer aside; a rule with sources also needs the source to be one of them)",
            TypeName(type), slot, flags, (unsigned long long)creditor, (unsigned)requested, f50, source, who, (unsigned long long)resource, (double)f[0], (double)f[1], (double)f[2],
            (double)HyLen(f + 3), (double)f[3], (double)f[4], (double)f[5], (double)f[12], taken ? "can take it" : "can NOT take it");
    if (type != g_mini)
    {
        /* the launcher's own shot. The big rocket: is HellForge's rule turning it? The carrier: its line is the split's */
        Target tgt = {0, 0};
        g_shotAt = now; g_shots++;
        if (peer != 0)           /* 0.7.0: another player's: followed, and steered once their machine has said where to */
        {
            Tracked* t = Track(mod, slot, type, tgt, f, now, 1);
            if (t != NULL) { t->peer = peer; WordLook(mod, t, now); }
            return;
        }
        HyMsg say; memset(&say, 0, sizeof say); say.kind = HY_NET_SHOT; memcpy(say.pos, f, sizeof say.pos);
        int mine = source != 0 && source == (uint32_t)g_heldGun;      /* another player's Hydra never takes your locks */
        int aimed = mine && g_lockIdle <= HY_LOCK_FIRE_S;              /* 0.4.1: fired through the sight, or just after: hip fire later takes none */
        if (mine && type == g_big && HY_BIG_OWN) /* 0.2.0: it follows your first lock; none = it flies straight, watched only */
        {
            for (int k = 0; aimed && k < g_lock.n; k++) if (g_lock.l[k].locked && (!g_bySize || HySizeFits(0, g_lock.l[k].big)) && EntityAlive(mod, g_lock.l[k].entity)) { tgt.entity = g_lock.l[k].entity; tgt.unit = g_lock.l[k].unit; break; }
            if (lines < 160) HF_API(mod)->log(mod, tgt.entity ? "lock: the big rocket in slot %d follows your first lock, %08x" : "lock: the big rocket in slot %d was fired with no lock (%08x): it flies straight", slot, tgt.entity);
            if (fOk) NetSend(mod, &say, &tgt, tgt.entity != 0);      /* with no lock too: every shot has its word, so none is taken for another's */
        }
        if (type == g_carrier)
        {
            const HfProjectileSettings* row = (const HfProjectileSettings*)HF_API(mod)->projectile_row(g_carrier);
            say.flags = HY_NET_CARRIER; say.life = row != NULL && row->type == g_carrier ? row->lifetime : HY_SPLIT_S;
        }
        if (mine && type == g_carrier)          /* its locks go with it to the split */
        {
            g_carLockN = 0; g_carLockAt = now;
            for (int k = 0; aimed && k < g_lock.n; k++) if (g_lock.l[k].locked && (!g_bySize || HySizeFits(1, g_lock.l[k].big)) && EntityAlive(mod, g_lock.l[k].entity)) { g_carLock[g_carLockN].entity = g_lock.l[k].entity; g_carLock[g_carLockN].unit = g_lock.l[k].unit; g_carLockN++; }
            if (lines < 160) HF_API(mod)->log(mod, "lock: the carrier in slot %d takes %d lock(s) to its split", slot, g_carLockN);
            /* 0.6.0 top attack: up towards the point above its locks' centre */
            float centre[3] = {0, 0, 0}, apex[3], way[3]; int m = 0;
            for (int k = 0; k < g_carLockN; k++)
            {
                float q[3];
                if (UnitPose(mod, g_carLock[k].unit, q, NULL)) { centre[0] += q[0]; centre[1] += q[1]; centre[2] += q[2]; m++; }
            }
            if (m > 0 && fOk)
            {
                for (int k = 0; k < 3; k++) centre[k] /= (float)m;
                if (HyTopApex(f, centre, HY_TOP_SHARE, HY_TOP_RISE, HY_TOP_RISE_MIN, HY_TOP_RISE_MAX, apex))
                {
                    for (int k = 0; k < 3; k++) way[k] = apex[k] - f[k];
                    if (HyNorm(way))
                    {
                        Tracked* t = Track(mod, slot, type, tgt, f, now, 0);
                        if (t != NULL) { t->climb = 1; memcpy(t->up, way, sizeof way); memcpy(t->apex, apex, sizeof apex); t->turn = HY_CAR_TURN; t->arm = HY_CAR_ARM; t->nl = g_carLockN; memcpy(t->locks, g_carLock, sizeof t->locks); }
                        say.flags |= HY_NET_TOP; memcpy(say.dir, apex, sizeof say.dir); NetSend(mod, &say, NULL, 0);
                        if (t != NULL && lines < 160) HF_API(mod)->log(mod, "top attack: the carrier in slot %d climbs to %.1f %.1f %.1f (%.0f m up, %.0f deg above level) over its %d lock(s), centre %.1f %.1f %.1f",
                            slot, (double)apex[0], (double)apex[1], (double)apex[2], (double)(apex[2] - f[2]), (double)(asinf(fmaxf(-1.0f, fminf(1.0f, way[2]))) * 180.0f / HY_PI), m,
                            (double)centre[0], (double)centre[1], (double)centre[2]);
                        return;
                    }
                }
            }
        }
        Tracked* t = Track(mod, slot, type, tgt, f, now, tgt.entity == 0);
        if (type == g_carrier)
        {
            if (t != NULL && mine) { t->nl = g_carLockN; memcpy(t->locks, g_carLock, sizeof t->locks); }
            if (fOk) NetSend(mod, &say, NULL, 0);
        }
        return;
    }
    /* which asked-for rocket this is: one that starts near it (it has flown one update already), the one flying most
     * its way (the fan's rockets start 6 degrees apart) */
    int best = -1; float bestDot = -2.0f, way[3] = {f[3], f[4], f[5]}, reach = fmaxf(5.0f, HyLen(f + 3) * 0.3f);
    int moving = HyFinite3(way) && HyNorm(way);
    for (int i = 0; i < g_expectN; i++)
    {
        float d[3] = {f[0] - g_expect[i].pos[0], f[1] - g_expect[i].pos[1], f[2] - g_expect[i].pos[2]};
        float dot = moving ? HyDot(way, g_expect[i].dir) : 0.0f;
        if (g_expect[i].peer != 0 ? creditor != 0 && creditor != g_expect[i].peer : peer != 0) continue;      /* 0.7.0: ours and the other players' are not mixed up */
        if (HyFinite3(d) && HyLen(d) <= reach && dot > bestDot) { best = i; bestDot = dot; }
    }
    if (best < 0) { if (lines < 160) HF_API(mod)->log(mod, "pool: small rocket in slot %d was not expected (no split asked for one within %.0f m of it): left alone", slot, (double)reach); return; }
    Expect x = g_expect[best]; g_expect[best] = g_expect[--g_expectN];
    if (bestDot < 0.995f && lines < 160) HF_API(mod)->log(mod, "pool: slot %d flies %.1f deg off the direction it was asked with", slot, (double)Deg(bestDot));
    if (!x.own) { Track(mod, slot, type, (Target){0, 0}, f, now, 1); return; }           /* HY_MINI_SDK_HOMING: is HellForge's rule turning it? */
    if (x.tgt.entity == 0) { if (lines < 160) HF_API(mod)->log(mod, "steer: slot %d has no target: it flies straight", slot); return; }
    Tracked* t = Track(mod, slot, type, x.tgt, f, now, 0);
    if (t != NULL) t->peer = x.peer;
}
static void Steer(HfMod* mod, uintptr_t sys, float dt, ULONGLONG now)
{
    static int lines;
    const HfApi* hf = HF_API(mod);
    for (int i = 0; i < g_trackedN;)
    {
        Tracked* t = &g_tracked[i];
        uintptr_t flight = sys + PS_FLIGHT + (uintptr_t)t->slot * 0x70;
        uint16_t flags = 0; uint32_t type = 0; float f[14];
        const char* end = NULL;
        if (now - t->since > HY_MINI_LIFE_MS) end = "too old";
        else if (!Rd(mod, sys + PS_TYPE + (uintptr_t)t->slot * 4, &type, 4) || type != t->type) end = "its slot holds another shot";
        else if (!Rd(mod, sys + PS_FLAGS + (uintptr_t)t->slot * 2, &flags, 2) || !(flags & 2) || (flags & 1)) end = "it ended (hit or expired)";
        else if (!Rd(mod, flight, f, sizeof f) || !HyFinite3(f) || !HyFinite3(f + 3) || !isfinite(f[12])) end = "its flight does not read";
        else if (f[12] < t->distance) end = "its slot was used again";
        if (end != NULL)
        {
            Tracked done = *t;
            *t = g_tracked[--g_trackedN];
            if (done.type == g_carrier && done.haveLast && !done.split && done.peer == 0)      /* 0.7.0: ours only: a split here is ours */
            {
                if (g_launchN == LAUNCHES) { g_launchN--; memmove(g_launch, g_launch + 1, (size_t)g_launchN * sizeof g_launch[0]); }
                Launch* l = &g_launch[g_launchN++];
                l->at = now; l->flew = (long long)(now - done.since); memcpy(l->pos, done.pos, sizeof l->pos); memcpy(l->dir, done.last, sizeof l->dir); l->climb = done.climb; l->since = done.since; l->nl = done.nl; memcpy(l->locks, done.locks, sizeof l->locks);
            }
            TrackEnd(mod, &done, now, end);
            continue;
        }
        t->distance = f[12]; t->lifeNow = f[13];
        memcpy(t->pos, f, sizeof t->pos);
        float way[3] = {f[3], f[4], f[5]};
        if (HyNorm(way))
        {
            if (t->haveLast) { float a = Deg(HyDot(way, t->last)); if (a > 0.05f) t->turned += a; }
            else memcpy(t->first, way, sizeof way);
            memcpy(t->last, way, sizeof way); t->haveLast = 1;
        }
        float aim[3], root[3];
        if (t->climb)              /* 0.6.0: a carrier going up to its split: along its direction, no target */
        {
            float v[3] = {f[3], f[4], f[5]};
            if (f[12] >= t->arm && HyLen(v) >= 1.0f)
            {
                float to[3] = {t->apex[0] - f[0], t->apex[1] - f[1], t->apex[2] - f[2]};
                const float* along = HyDot(to, t->up) > 3.0f ? to : t->up;      /* at the point while it is ahead: no turning back */
                HyTurn(v, along, t->turn * HY_PI / 180.0f * (dt > 0 && dt < 0.25f ? dt : 1.0f / 60.0f));
                if (HyFinite3(v) && hf->write(flight + 0x0C, v, 12) == 0 && t->steered++ == 0 && lines++ < 120)
                    hf->log(mod, "top attack: slot %d starts its climb, %.1f m flown", t->slot, (double)f[12]);
            }
        }
        else if (!t->observe && f[12] >= t->arm && HyLen(f + 3) >= 1.0f)
        {
            if (EntityAlive(mod, t->tgt.entity) && AimPos(mod, t->tgt.entity, t->tgt.unit, root, aim))
            {
                float to[3] = {aim[0] - f[0], aim[1] - f[1], aim[2] - f[2]}, v[3] = {f[3], f[4], f[5]};
                HyTurn(v, to, HyCloseTurn(v, to, t->turn, HY_CLOSE_M, HY_CLOSE_TURN) * HY_PI / 180.0f * (dt > 0 && dt < 0.25f ? dt : 1.0f / 60.0f));
                if (HyFinite3(v) && hf->write(flight + 0x0C, v, 12) == 0)
                {
                    if (t->steered++ == 0 && lines++ < 120)
                        hf->log(mod, "steer: slot %d starts turning to target %08x at %.1f %.1f %.1f (%.1f m away), %.1f m flown", t->slot, t->tgt.entity, (double)aim[0], (double)aim[1], (double)aim[2],
                            (double)HyLen(to), (double)f[12]);
                }
            }
            else t->lost = 1;      /* its target is gone: it flies on straight */
        }
        i++;
    }
}
static void PoolTick(HfMod* mod, float dt)
{
    uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(mod);
    uint8_t ph[PS_COUNTER + 4 - PS_RUNNING]; uint32_t counter = 0;
    int up = g_buildOk && sys != 0 && Rd(mod, sys + PS_RUNNING, ph, sizeof ph) && ph[0] == 1;
    if (up) memcpy(&counter, ph + (PS_COUNTER - PS_RUNNING), 4);
    if (!up)
    { g_poolHeld = 0; g_trackedN = 0; g_expectN = 0; return; }
    if (!g_poolHeld || g_pool != sys) { g_pool = sys; g_counter = counter; g_poolHeld = 1; g_trackedN = 0; g_expectN = 0; return; }
    uint32_t n = counter - g_counter, from = g_counter;
    g_counter = counter;
    ULONGLONG now = GetTickCount64();
    if (n > 0 && n <= PS_SLOTS && g_big != 0)
    {
        if (n > 64) { from += n - 64; n = 64; }
        for (uint32_t i = 0; i < n; i++)
        {
            int slot = (int)((from + i) & (PS_SLOTS - 1)); uint32_t type = 0;
            if (!Rd(mod, sys + PS_TYPE + (uintptr_t)slot * 4, &type, 4)) continue;
            if (type == g_big || type == g_carrier || type == g_mini) NewShot(mod, sys, slot, type, now);
        }
    }
    for (int i = 0; i < g_expectN;)      /* an asked-for rocket that never showed in the pool */
    {
        if (now - g_expect[i].at <= 2000) { i++; continue; }
        HF_API(mod)->log(mod, "pool: a small rocket asked for %llu ms ago never showed in the pool (asked at %.1f %.1f %.1f)", (unsigned long long)(now - g_expect[i].at),
            (double)g_expect[i].pos[0], (double)g_expect[i].pos[1], (double)g_expect[i].pos[2]);
        g_expect[i] = g_expect[--g_expectN];
    }
    Steer(mod, sys, dt, now);
}

/* ---- the split: 5 small rockets where the carrier ended ----------------------------------------------------------------- */
static void SplitTick(HfMod* mod)
{
    static int lines;
    const HfApi* hf = HF_API(mod);
    ULONGLONG now = GetTickCount64();
    for (int i = 0; i < SPLITS; i++)
    {
        Split* s = &g_splits[i];
        if (!s->active) continue;
        if (now - s->at > 3000) { hf->log(mod, "split: given up after 3 s with %d of %d small rockets out", s->next, HY_MINIS); s->active = 0; continue; }
        if (!s->prepared)
        {
            const char* from = "its carrier's flight";
            int have = 0, li = -1, ti = -1;
            long long splitAge = -1; ULONGLONG fired = 0; int nl = 0; Target locked[HY_LOCKS] = {{0, 0}};        /* 0.7.0: when its carrier left, and with which locks */
            float bestD = 20.0f;             /* the carrier was last seen up to an update before it ended: 10 m at 10 updates a second */
            /* its carrier: the one last seen nearest this blast (one that hit something never split, and waits here) */
            while (g_launchN > 0 && now - g_launch[0].at > 3000) { g_launchN--; memmove(g_launch, g_launch + 1, (size_t)g_launchN * sizeof g_launch[0]); }
            for (int k = 0; k < g_trackedN; k++)        /* still followed: the blast came before the pool showed its end */
            {
                const Tracked* t = &g_tracked[k];
                float d[3] = {t->pos[0] - s->pos[0], t->pos[1] - s->pos[1], t->pos[2] - s->pos[2]};
                if (t->type != g_carrier || t->peer != 0 || !t->haveLast || t->split || !(HyLen(d) < bestD)) continue;
                bestD = HyLen(d); memcpy(s->dir, t->last, sizeof s->dir); have = 1; ti = k; splitAge = (long long)(now - t->since); s->climbed = t->climb; fired = t->since; nl = t->nl; memcpy(locked, t->locks, sizeof locked);
            }
            for (int k = 0; k < g_launchN; k++)
            {
                float d[3] = {g_launch[k].pos[0] - s->pos[0], g_launch[k].pos[1] - s->pos[1], g_launch[k].pos[2] - s->pos[2]};
                if (!(HyLen(d) < bestD)) continue;
                bestD = HyLen(d); memcpy(s->dir, g_launch[k].dir, sizeof s->dir); have = 1; li = k; ti = -1; splitAge = g_launch[k].flew; s->climbed = g_launch[k].climb; fired = g_launch[k].since; nl = g_launch[k].nl; memcpy(locked, g_launch[k].locks, sizeof locked);
            }
            if (ti >= 0) g_tracked[ti].split = 1;      /* its end leaves no entry for a later split to take */
            if (li >= 0) { g_launchN--; memmove(g_launch + li, g_launch + li + 1, (size_t)(g_launchN - li) * sizeof g_launch[0]); }
            if (have && !HyNorm(s->dir)) have = 0;
            float seenD = have ? bestD : -1.0f;
            if (!have)
            {
                uint32_t unit = 0; float p[3];
                if (EntityOf(mod, (uint32_t)g_heldGun, &unit) != 0 && UnitPose(mod, unit, p, s->dir)) { have = 1; from = "the launcher's forward now (its carrier was not seen in the pool)"; }
            }
            if (!have) { hf->log(mod, "split at %.1f %.1f %.1f: no direction (its carrier was not seen in the pool, the launcher's pose does not read): nothing spawned", (double)s->pos[0], (double)s->pos[1], (double)s->pos[2]); s->active = 0; continue; }
            int found = 0, picked[HY_MINIS], locks = 0;
            s->have = 0;
            if (s->own && nl > 0 && fired != g_carLockAt)      /* 0.7.0: another carrier has left since (1.5 s apart, up to 2 s in the air): this one's own locks, not the newer one's */
            {
                for (int k = 0; k < nl && s->have < HY_MINIS; k++) if (EntityAlive(mod, locked[k].entity)) s->tgt[s->have++] = locked[k];
                locks = nl;
            }
            else if (s->own && (fired == 0 || fired == g_carLockAt) && g_carLockN > 0 && now - g_carLockAt < 3000)       /* 0.2.0: the locks its carrier was fired with */
            {
                for (int k = 0; k < g_carLockN && s->have < HY_MINIS; k++) if (EntityAlive(mod, g_carLock[k].entity)) s->tgt[s->have++] = g_carLock[k];
                locks = g_carLockN; g_carLockN = 0;
            }
            if (s->have > 1)                    /* left to right, as the fan leaves (HyAssign): no rocket crosses another's path */
            {
                float right[3], up[3], side[HY_MINIS];
                HyBasis(s->dir, right, up);
                for (int k = 0; k < s->have; k++)
                {
                    float q[3] = {0, 0, 0};
                    side[k] = UnitPose(mod, s->tgt[k].unit, q, NULL) ? (q[0] - s->pos[0]) * right[0] + (q[1] - s->pos[1]) * right[1] + (q[2] - s->pos[2]) * right[2] : 0.0f;
                }
                for (int a = 1; a < s->have; a++)
                    for (int b = a; b > 0 && side[b] < side[b - 1]; b--)
                    { float f = side[b]; side[b] = side[b - 1]; side[b - 1] = f; Target t = s->tgt[b]; s->tgt[b] = s->tgt[b - 1]; s->tgt[b - 1] = t; }
            }
            int cone = s->have == 0;
            s->top = !cone || s->climbed;              /* 0.6.0: locks, or a carrier that climbed: the rockets dive; else the fan along its flight as before */
            if (cone && s->climbed)       /* 0.6.0: a carrier that climbed: the cone looks ahead and down from up there */
            {
                float hz = sqrtf(s->dir[0] * s->dir[0] + s->dir[1] * s->dir[1]);
                if (hz > 1e-3f) { s->dir[0] /= hz; s->dir[1] /= hz; s->dir[2] = -0.5f; HyNorm(s->dir); }
                else { s->dir[0] = 0; s->dir[1] = 0; s->dir[2] = -1.0f; }
            }
            if (cone)                           /* fired with no lock, or every lock died on the way: the enemies ahead of the split, as before */
            {
                found = s->own ? ScanEnemies(mod) : 0;
                if (found > 0 && g_bySize)       /* 0.6.6: the swarm's are the small and medium ones; only big ones ahead: it flies on straight */
                {
                    int fit = HyFitting(g_cands, found, 1); g_scanAt = 0;      /* the list is cut down in place: no longer the scan's */
                    if (fit < found) hf->log(mod, "split: %d big one(s) left to SINGLE TARGET", found - fit);
                    found = fit;
                }
                s->have = found > 0 ? HyPick(g_cands, found, s->pos, s->dir, HY_PICK_CONE, HY_PICK_RANGE, HY_MINIS, picked) : 0;
                for (int k = 0; k < s->have; k++) { s->tgt[k].entity = g_cands[picked[k]].entity; s->tgt[k].unit = g_cands[picked[k]].unit; }
            }
            if (locks) hf->log(mod, "split: fired with %d lock(s), %d still alive%s", locks, cone ? 0 : s->have, cone ? ": the enemies ahead are taken instead" : ": the small rockets are shared between them, left to right");
            s->prepared = 1;
            if (s->own)         /* 0.7.0: the others show it too */
            {
                HyMsg say; memset(&say, 0, sizeof say); say.kind = HY_NET_SPLIT; say.flags = s->top ? HY_NET_TOP : 0;
                memcpy(say.pos, s->pos, sizeof say.pos); memcpy(say.dir, s->dir, sizeof say.dir);
                NetSend(mod, &say, s->tgt, s->have);
            }
            hf->log(mod, "split at %.1f %.1f %.1f, direction %.2f %.2f %.2f (from %s; its carrier was followed %lld ms and last seen %.1f m from here, -1: not seen): %s; %d living enemies read, %d inside %.0f deg and %.0f m taken as targets",
                (double)s->pos[0], (double)s->pos[1], (double)s->pos[2], (double)s->dir[0], (double)s->dir[1], (double)s->dir[2], from, splitAge, (double)seenD,
                s->own ? "this mod steers the small rockets" : "HellForge's homing rule is left to steer them", found, s->have, (double)HY_PICK_CONE, (double)HY_PICK_RANGE);
            for (int k = 0; cone && k < s->have; k++)
            {
                const HyCand* c = &g_cands[picked[k]];
                float to[3] = {c->pos[0] - s->pos[0], c->pos[1] - s->pos[1], c->pos[2] - s->pos[2]};
                hf->log(mod, "split: target %d = entity %08x at %.1f %.1f %.1f (%.1f m, %.1f deg off the line)", k, c->entity, (double)c->pos[0], (double)c->pos[1], (double)c->pos[2], (double)HyLen(to),
                    (double)(acosf(fmaxf(-1.0f, fminf(1.0f, HyDot(to, s->dir) / fmaxf(HyLen(to), 1e-3f)))) * 180.0f / HY_PI));
            }
        }
        float right[3], up[3];
        HyBasis(s->dir, right, up);
        while (s->next < HY_MINIS)
        {
            float d[3], p[3], side = ((float)s->next - (HY_MINIS - 1) * 0.5f) * 0.25f;
            HyFan(s->dir, s->next, HY_MINIS, HY_FAN_DEG, HY_FAN_LIFT_DEG, d);
            for (int k = 0; k < 3; k++) p[k] = s->pos[k] + right[k] * side + s->dir[k] * 0.5f;
            {   /* 0.6.0: a small rocket with a target leaves mostly towards it (from above: a dive), the rest along its fan */
                int w = HyAssign(s->next, HY_MINIS, s->have); float q[3], root[3];
                if (s->top && w >= 0 && s->tgt[w].entity != 0 && AimPos(mod, s->tgt[w].entity, s->tgt[w].unit, root, q))
                {
                    float to[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]}, e[3];
                    if (HyNorm(to))
                    {
                        for (int k = 0; k < 3; k++) e[k] = to[k] * HY_TOP_DIVE + d[k] * (1.0f - HY_TOP_DIVE);
                        if (HyNorm(e)) memcpy(d, e, sizeof e);
                    }
                }
            }
            const char* why = NULL; int r;
            if (s->peer == 0 && g_role != HF_SESSION_JOINER) r = hf->spawn_projectile(mod, g_mini, p, d);
            else       /* 0.7.0: a guest's own split, or another player's shown here */
            {
                int out = FireHere(mod, s->peer != 0 ? s->avatar : (uint32_t)g_avatar, p, d, &why);
                r = out < 0 ? (int)HF_ACT_WAITING : out > 0 ? (int)HF_ACT_DONE : 0;
            }
            if (r == (int)HF_ACT_WAITING) break;                     /* its packages are loading: again next update */
            if (r == 0)
            {
                hf->log(mod, "split: small rocket %d%s was REFUSED (%s): the split stops here", s->next, s->peer != 0 ? " of another player" : "", why != NULL ? why : hf->last_log(mod));
                s->next = HY_MINIS;
                break;
            }
            int which = HyAssign(s->next, HY_MINIS, s->have);
            if (g_poolHeld && g_expectN < EXPECT)       /* the pool watch pairs it with its shot */
            {
                Expect* x = &g_expect[g_expectN++];
                x->tgt = which >= 0 ? s->tgt[which] : (Target){0, 0}; x->at = now; x->own = s->own; x->peer = s->peer;
                memcpy(x->pos, p, sizeof x->pos); memcpy(x->dir, d, sizeof x->dir);
            }
            if (s->peer == 0 && lines++ < 120) hf->log(mod, "split: small rocket %d out (result %d), direction %.2f %.2f %.2f, target %d", s->next, r, (double)d[0], (double)d[1], (double)d[2], which);
            s->next++;
        }
        if (s->next >= HY_MINIS) s->active = 0;
    }
}

/* ---- the weapon menu's text: the two rounds' names ------------------------------------------------------------------- */
/* The SDK has no text call for a projectile row, so this is the Impaler's way (impaler.c ImpTextTick, live since its
 * 0.1.22): the engine API's text slot (game.dll+0x3326308 -> +0x10 -> +1000) answers our ids and passes every other id
 * on. It goes in only AFTER HellForge's own detour (the slot no longer points into helldivers2.exe): HellForge refuses
 * to hook a slot that is not the exe's, so going first would hide every mod's text. */
#define TXT_N 6
static uint32_t g_txtId[TXT_N];
static const char* const g_txtText[TXT_N] = {HY_TXT_BIG_NAME, HY_TXT_BIG_DESC, HY_TXT_BIG_LABEL, HY_TXT_MULTI_NAME, HY_TXT_MULTI_DESC, HY_TXT_MULTI_LABEL};
typedef const char* (*TextFn)(uint32_t id, void* a, void* b, void* c);
static TextFn g_txtNext;
static const char* TextDetour(uint32_t id, void* a, void* b, void* c)
{
    for (int i = 0; id != 0 && i < TXT_N; i++) if (g_txtId[i] == id) return g_txtText[i];
    return g_txtNext != NULL ? g_txtNext(id, a, b, c) : "";
}
static void TextIds(const HfApi* hf)
{
    static const char* const keys[TXT_N] = {"cookie/hydra/text/single_name", "cookie/hydra/text/single_desc", "cookie/hydra/text/single_label",
        "cookie/hydra/text/multi_name", "cookie/hydra/text/multi_desc", "cookie/hydra/text/multi_label"};
    for (int i = 0; i < TXT_N; i++) { g_txtId[i] = (uint32_t)(hf->resource_hash(keys[i]) >> 32); if (g_txtId[i] == 0) g_txtId[i] = 0x2D0u + (uint32_t)i; }
}
static void TextTick(HfMod* mod, float dt)
{
    static int done, lines; static float wait; static ULONGLONG since;
    if (done || !g_buildOk || g_txtId[0] == 0 || (wait -= dt) > 0.0f) return;
    wait = 1.0f;
    const HfApi* hf = HF_API(mod);
    if (since == 0) since = GetTickCount64();
    uintptr_t game = hf->module_base != NULL ? hf->module_base("game.dll", NULL) : 0;
    uint64_t api = 0, table = 0, current = 0;
    if (!game || !Rd(mod, game + 0x3326308u, &api, 8) || api < 0x10000 || !Rd(mod, (uintptr_t)api + 0x10u, &table, 8) || table < 0x10000 ||
        !Rd(mod, (uintptr_t)table + 1000u, &current, 8) || current == 0) return;
    if (current == (uint64_t)(uintptr_t)TextDetour) { done = 1; return; }
    uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if (current >= exe && current < exe + nt->OptionalHeader.SizeOfImage)
    {
        /* HellForge's own text detour is not in yet: wait for it (after 60 s, say so once and keep waiting) */
        if (GetTickCount64() - since > 60000u && lines++ == 0) hf->log(mod, "menu text: HellForge's text hook is not in after 60 s; the weapon menu shows no names for our rounds yet");
        return;
    }
    g_txtNext = (TextFn)(uintptr_t)current;
    void* detour = (void*)TextDetour;
    if (hf->write((uintptr_t)table + 1000u, &detour, 8) != 0) { if (lines++ < 3) hf->log(mod, "menu text: the text slot could not be written; retrying"); return; }
    done = 1;
    hf->log(mod, "menu text: our round names are served ('%s' / '%s'), chained after the text hook already there (%016llx)", HY_TXT_BIG_LABEL, HY_TXT_MULTI_LABEL, (unsigned long long)current);
}

/* ---- own icons (icons session, 2026-12-08; user: "mode icons and weapon icon as well") ------------------------------- */
/* The stratagem's icon is its definition's (s.icon), the two rounds' are in their rows (ProjectilesReady). The marker over
 * the launcher on the ground and the HUD's weapon panel come from two game tables (hd2_ground_icon.h; checked reads, our
 * own record only, never the Commando's); their places in the entity manager are this game build's. */
static HgiSlot g_ground = HGI_SLOT("cookie/hydra/icons/hydra", HF_ENTITY_MLS4X_COMMANDO);
static HgiSlot g_hud = HGI_SLOT("cookie/hydra/icons/hud_gun", HF_ENTITY_MLS4X_COMMANDO);
static double g_iconClock;
static void IconTick(HfMod* mod, float dt)
{
    if (dt > 0 && dt < 5.0f) g_iconClock += (double)dt;
    if (!HY_OWN_ICONS || !g_buildOk || g_shared || g_weapon == 0) return;
    hgi_set(mod, &g_ground, g_weapon, g_iconClock);
    hgi_hud_set(mod, &g_hud, g_weapon, g_iconClock);
}

/* ---- the launcher's rounds ------------------------------------------------------------------------------------------- */
static void SayStatus(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (hf->size < offsetof(HfApi, set_status) + sizeof(void*) || hf->set_status == NULL) return;
    hf->set_status(mod, "Look through the sight to lock (SINGLE one big enemy, MULTI up to 5 smaller ones). The weapon menu (hold reload) switches " HY_TXT_BIG_LABEL " / " HY_TXT_MULTI_LABEL ".");
}
static void RoundsTick(HfMod* mod, float dt)
{
    static float wait; static int32_t last = -99; static uint32_t lastGun; static int lines;
    if ((wait -= dt) > 0) return;
    wait = 0.1f;
    static HfFn_MagazineRounds rounds; static int asked;
    uint32_t gun = (uint32_t)g_heldGun;
    if (!asked && g_fnState != 0) { asked = 1; rounds = hf_fn_MagazineRounds(mod); }
    void* weapons = hf_global_WeaponManager(mod);
    if (gun == 0 || rounds == NULL || weapons == NULL) { lastGun = 0; g_roundsLeft = -1; return; }
    int32_t now = rounds(weapons, gun);
    g_roundsLeft = now;
    if ((gun != lastGun || now != last) && lines++ < 80)
        HF_API(mod)->log(mod, "rounds: launcher %08x holds %d%s", gun, now, gun != lastGun ? " (just taken in hand)" : "");
    lastGun = gun; last = now;
}

static void HeldChanged(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    static int lines;
    (void)user;
    if (e == NULL) return;
    InterlockedExchange(&g_avatar, (LONG)e->avatar);
    uint32_t gun = e->entity != 0 && e->resource == (uint64_t)g_weapon ? e->entity : 0;
    uint32_t before = (uint32_t)InterlockedExchange(&g_heldGun, (LONG)gun);
    if (before != gun && gun) InterlockedExchange(&g_camN, 0);       /* the cameras are learnt afresh: the game's next world-to-screen calls name them */
    if (before != gun && lines++ < 40)
    {
        if (gun) HF_API(mod)->log(mod, "in hand: Hydra %08x (your Helldiver %08x)", gun, e->avatar);
        else HF_API(mod)->log(mod, "the Hydra left your hand");
    }
}

/* ---- 0.4.0 which round the weapon menu's ammo switch holds ----------------------------------------------------------- */
/* An engine hash map (header: buckets u64, capacity u32, empty key u32, multiplier u32; buckets of {key, value} u32 pairs),
 * read only, with checked reads (the Impaler's Map). */
static int Map(HfMod* mod, uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20]; uint64_t buckets; uint32_t capacity, empty, multiplier;
    if (key == 0 || !Rd(mod, header, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 1048576u) return 0;
    uint32_t start = key * multiplier, probes = capacity < 4096u ? capacity : 4096u;
    for (uint32_t i = 0; i < probes; i++)
    {
        uint32_t pair[2];
        if (!Rd(mod, (uintptr_t)(buckets + (uint64_t)((start + i) % capacity) * 8), pair, 8)) return 0;
        if (pair[0] == key) { if (pair[1] == 0xFFFFFFFFu) return 0; *value = pair[1]; return 1; }
        if (pair[0] == empty) return 0;
    }
    return 0;
}
/* The launcher's ammo switch: 0 SINGLE TARGET (the record's own round), 1 MULTI TARGET; -1 not known (then the lock works
 * as in 0.3: up to five). The Impaler's read, proven in game (its logs: "ammo switch 0 = STANDARD" / "1 = OVERLOAD"):
 * WeaponDatas +0x30 maps the gun to its row; weapon function 0's type at [+0x58] + row * 0x3F0 + 0x350 must be 8 (the
 * ammo switch); its value is ([+0x60] + row * 12 + 4 >> 2) & 3. Only on the known build. */
static int AmmoMode(HfMod* mod, uint32_t gun)
{
    uint32_t i = 0, type = 0, bits = 0; uint64_t recs = 0, rows = 0;
    if (!g_buildOk || gun == 0) return -1;
    uintptr_t wm = (uintptr_t)hf_global_WeaponDatas(mod);
    if (!wm || !Map(mod, wm + 0x30u, gun, &i) || i >= 0x10000u || !Rd(mod, wm + 0x58u, &recs, 8) || recs < 0x10000 ||
        !Rd(mod, (uintptr_t)recs + (uintptr_t)i * 0x3F0u + 0x350u, &type, 4) || type != FUNCTION_AMMO ||
        !Rd(mod, wm + 0x60u, &rows, 8) || rows < 0x10000 || !Rd(mod, (uintptr_t)rows + (uintptr_t)i * 12u + 4u, &bits, 4)) return -1;
    uint32_t v = (bits >> 2) & 3u;
    return v == 0 ? 0 : v == 1 ? 1 : -1;
}

/* ---- 0.2.0 the lock: targets taken through the sight, and their markers ------------------------------------------------- */
/* User 12-09, first play with the model: "scope just looks like a prop, no actual guided lock on system like the spear ...
 * no visual locks on the enemies". While you look through the sight, enemies inside its glass are locked one after the other
 * (hydra_logic.h HyLockStep); SINGLE TARGET follows the first lock, MULTI TARGET shares its small rockets between all of
 * them. Looking through the sight = a camera of the game's within HY_ADS_M of the launcher that looks along it. A camera's
 * pose: +0x18 its unit's scene graph, +0x20 its node (hellforge_functions.h CameraWorldToScreen), the graph's world poses
 * as for a unit (NodeWorld). The game is never called for it. No line-of-sight test: a lock goes through cover. */
/* 0.5.0 third-person aiming = the right mouse button held while the game's window is in front (Dual-Wield's check). The
 * bench swaps these two. 0.7.9: or the game's own aim action, on any key or controller button (hy_aim.h). */
#include "hy_aim.h"
static int HyRealKey(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
static int HyRealFocused(void) { DWORD id = 0; GetWindowThreadProcessId(GetForegroundWindow(), &id); return id == GetCurrentProcessId(); }
static int (*HyKeyDown)(int vk) = HyRealKey;
static int (*HyFocused)(void) = HyRealFocused;
typedef struct Mark { float dx, dy, half, t; int state; } Mark;      /* state 1: being locked (t 0..1); 2: locked; 3: the first lock */
typedef struct Hud { int show, locked, rounds, n, max, ammo, tp; float hw, hh, r, gx, gy, ga; int red; ULONGLONG at; Mark m[HY_LOCKS]; } Hud;     /* 0.5.0: tp third person, hw/hh its lock window */     /* 0.4.0: max locks, ammo: 0 SINGLE, 1 MULTI, -1 not known */     /* at: when the game thread left it */     /* 0.7.12: red the launcher does not point along the camera; gx, gy, ga the circle where it points, and how strong */
static Hud g_lockHud;
static SRWLOCK g_lkLock = SRWLOCK_INIT;
static int g_screen;
static volatile LONG g_screenClosed, g_hudDraws;
static void HudSet(const Hud* h) { AcquireSRWLockExclusive(&g_lkLock); g_lockHud = *h; ReleaseSRWLockExclusive(&g_lkLock); }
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
/* ---- 0.6.0: line of sight through the game's own raycast (port/smart-rocket-launcher-model/RAYCAST.md) ------------------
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

/* 0.7.12 the red frame: how long the launcher has been out, how long no camera read, the third-person frame shown last, and the
 * circle on its way back */
static struct { float out, lost, still, back, x, y; int arm, lines; Hud last; } g_red;
static void RedNone(void) { g_red.out = g_red.lost = 0; g_red.arm = 0; g_red.last.show = 0; }
/* Aiming, a third-person camera there (v), and the launcher not along it. h: what is shown, or nothing yet */
static void RedOut(HfMod* mod, const HyView* v, const float way[3], float dt, int maxLocks, int ammo, float ring, Hud* h)
{
    float x, y;
    if ((g_red.out += dt) < HY_RED_AFTER_S)
    {
        if (g_red.last.show && !g_red.last.red) { *h = g_red.last; h->at = GetTickCount64(); }
        return;
    }
    if (!HyGunMark(v, way, HY_TP_HALF_W, HY_TP_HALF_H, &x, &y)) return;
    if (!g_red.arm && g_red.lines++ < 40) HF_API(mod)->log(mod, "frame: red, the launcher points %.0f deg away from the camera", (double)(acosf(fmaxf(-1.0f, fminf(1.0f, HyDot(way, v->fwd)))) * 180.0f / HY_PI));
    g_red.arm = 1; g_red.still = g_red.back = 0; g_red.x = x; g_red.y = y;
    h->show = h->red = h->tp = 1; h->rounds = g_roundsLeft; h->max = maxLocks; h->ammo = ammo; h->hw = HY_TP_HALF_W; h->hh = HY_TP_HALF_H; h->r = ring;
    h->gx = x; h->gy = y; h->ga = 1.0f; h->at = GetTickCount64(); g_red.last = *h;
}
/* Along it again: the circle runs to the middle and fades there, or where the launcher comes to rest */
static void RedBack(HfMod* mod, const HyView* v, const float way[3], float dt, Hud* h)
{
    float x, y;
    g_red.out = 0;
    if (!g_red.arm) return;
    if (!HyGunMark(v, way, HY_TP_HALF_W, HY_TP_HALF_H, &x, &y)) { g_red.arm = 0; return; }
    float mx = x - g_red.x, my = y - g_red.y, far_ = sqrtf(x * x + y * y);
    g_red.back += dt;
    if (mx * mx + my * my > 36.0f) { g_red.x = x; g_red.y = y; g_red.still = 0; } else g_red.still += dt;
    float over = fmaxf(g_red.still - HY_GUN_STILL_S, g_red.back - HY_GUN_BACK_S), a = fminf(1.0f, far_ / HY_GUN_FADE);
    if (over > 0) a *= 1.0f - over / 0.2f;
    if (!(a > 0.05f))
    {
        g_red.arm = 0;
        if (g_red.lines++ < 40) HF_API(mod)->log(mod, "frame: back after %.2f s, the launcher %.0f units (%.1f deg) from the middle", (double)g_red.back, (double)far_, (double)(atanf(far_ / v->k) * 180.0f / HY_PI));
        return;
    }
    h->gx = x; h->gy = y; h->ga = a;
}

static void LockTick(HfMod* mod, float dt)
{
    static float wait, acc, idle, blind; static uint32_t lastGun; static int lastAmmo = -9, lines3, lines4, goodAmmo = -1; static float unknownFor; static HySeen seen[CANDS]; static int nSeen, mode = -9, lastLocked = -1, lines, lines2, saidDraw; static HyView view;
    const HfApi* hf = HF_API(mod);
    Hud h; memset(&h, 0, sizeof h);
    uint32_t gun = (uint32_t)g_heldGun, unit = 0; float gw[16];
    g_lockView = 0;
    if (g_screen > 0 && InterlockedExchange(&g_screenClosed, 0)) hf->screen_show(mod, g_screen, 1);     /* the overlay closed it: open again */
    if (!saidDraw && g_hudDraws > 0) { saidDraw = 1; hf->log(mod, "lock display: the overlay draws it"); }
    if (gun != lastGun) { RedNone(); lastGun = gun; g_lock.n = 0; g_hear.n = 0; acc = 0; wait = 0; goodAmmo = -1; unknownFor = 0; }     /* 0.3.1: locks are the launcher's they were taken with */
    if (!g_buildOk || gun == 0 || EntityOf(mod, gun, &unit) == 0 || !UnitWorld(mod, unit, gw))
    { g_lock.n = 0; nSeen = 0; idle = 0; blind = 0; g_lockIdle = 99.0f; g_splitWant = HY_SPLIT_S; RedNone(); HudSet(&h); return; }
    if (!(dt > 0.0f)) dt = 0.0f;
    if (dt > 0.1f) dt = 0.1f;            /* a hitch is not lock time */
    /* 0.4.0: SINGLE TARGET one lock, MULTI TARGET five. A switch takes effect at once and keeps what is held: down to one, the
     * first lock stays as it is; up to five, further ones are taken after it */
    int ammo = AmmoMode(mod, gun);
    if (ammo >= 0) { goodAmmo = ammo; unknownFor = 0; }          /* a read that fails for a moment keeps the last mode half a second */
    else if (goodAmmo >= 0 && (unknownFor += dt) < 0.5f) ammo = goodAmmo;
    else goodAmmo = -1;
    int maxLocks = ammo == 0 ? 1 : HY_LOCKS;
    g_lockMax = maxLocks;
    float firstS = ammo == 1 ? HY_MULTI_LOCK_S : HY_LOCK_FIRST_S, nextS = ammo == 1 ? HY_MULTI_LOCK_S : HY_LOCK_NEXT_S;
    int wants = g_bySize ? ammo : -1, unfit = HyLockRefit(&g_lock, &g_hear, wants);      /* 0.6.6, before the cut to one */
    if (unfit > 0 && lines4++ < 40) hf->log(mod, "lock: %d lock(s) dropped: not this mode's size", unfit);
    if (unfit > 0 && g_lock.n == 0) g_splitWant = HY_SPLIT_S;        /* the split time was theirs */
    if (g_lock.n > maxLocks) g_lock.n = maxLocks;
    if (ammo != lastAmmo && lines3++ < 60)
        hf->log(mod, "lock: the ammo switch reads %s: up to %d lock(s), %.2f s for the first", ammo == 0 ? "SINGLE TARGET" : ammo == 1 ? "MULTI TARGET" : "nothing (not known)", maxLocks, (double)firstS);
    lastAmmo = ammo;
    float gf[3] = {gw[4], gw[5], gw[6]}, nearest = -1.0f;
    int active = 0, cams = 0, tpOk = 0;
    int aiming = !HY_TP_LOCK || !HyFocused() ? AIM_NONE : HyKeyDown(VK_RBUTTON) ? AIM_MOUSE : AimAction(mod, (uint32_t)g_avatar);       /* 0.5.0: aiming in third person; 0.7.9: AIM_.., how */
    const char* how = aiming == AIM_MOUSE ? "right mouse button held" : aiming == AIM_HELD ? "your aim button held" : aiming == AIM_TOGGLED ? "your aim button pressed, set to toggle" : "no aim button";
    float tpNear = 0, offNear = 0; HyView tpView, offView; int offOk = 0, close = 0;      /* 0.7.12: off: a third-person camera the launcher does not point along; close: one at the sight's place */
    LONG n = g_camN;
    if (n > CAMS) n = CAMS;
    if (!HyNorm(gf)) n = 0;
    static LONG sightCam;                   /* 0.7.0: the camera that was the sight last time is asked first: the others are then not read */
    if (sightCam >= n) sightCam = 0;
    for (LONG j = 0; j < n && active != 1; j++)
    {
        LONG i = j == 0 ? sightCam : j <= sightCam ? j - 1 : j;
        float cw[16], fov = 0;
        if (!CameraWorld(mod, g_cams[i], cw, &fov)) continue;
        cams++;
        float d[3] = {cw[12] - gw[12], cw[13] - gw[13], cw[14] - gw[14]}, l = HyLen(d);
        if (nearest < 0 || l < nearest) nearest = l;
        HyView cv; int along = HyViewCam(cw, fov, &cv) ? HyDot(cv.fwd, gf) > 0.8f ? 1 : 0 : -1;      /* 0.7.12: along where the camera LOOKS (37 deg), not along any axis of it */
        if (l <= HY_ADS_M) { close = 1; if (along == 1) { view = cv; active = 1; sightCam = i; } }
        else if (!aiming || l > HY_TP_M || along < 0) continue;
        else if (along) { if (!tpOk || l < tpNear) { tpOk = 1; tpNear = l; tpView = cv; } }
        else if (!offOk || l < offNear) { offOk = 1; offNear = l; offView = cv; }
    }
    if (!active && tpOk) { view = tpView; active = 3; }       /* the sight wins over the third-person camera */
    float hw = active == 3 ? HY_TP_HALF_W : HY_LOCK_HALF_W, hh = active == 3 ? HY_TP_HALF_H : HY_LOCK_HALF_H;     /* where a lock is kept */
    float takeR = ammo == 1 ? HY_TP_LOCK_R_MULTI : HY_TP_LOCK_R;      /* 0.6.1: third person, where a lock is taken */
    if (active || cams > 0) blind = 0; else blind += dt;
    if (!active && cams == 0 && blind > 1.0f)   /* for a second no camera read (their layout is another, or the game names none): the
                                                 * launcher's own sight line, whenever it is in hand */
    {
        float ew[16];
        memcpy(ew, gw, sizeof ew);
        for (int k = 0; k < 3; k++) ew[12 + k] = gw[12 + k] + gw[k] * HY_EYE_X + gw[4 + k] * HY_EYE_Y + gw[8 + k] * HY_EYE_Z;
        if (HyViewFrom(ew, gf, HY_PI * 0.5f, &view)) active = 2;
    }
    if (active != mode && lines++ < 200)      /* 0.5.0: each right-button press is a change now */
    {
        mode = active;
        hf->log(mod, "lock: %s (%d of %ld camera(s) read, the nearest %.2f m from the launcher, -1: none; through the sight = within %.1f m and looking along it; %s)",
            active == 1 ? "looking through the sight: locking" : active == 3 ? "aiming in third person: locking in the smaller window" : active == 2 ? "no camera could be read: locking along the launcher's own sight line whenever it is in hand (the markers are only right through the sight)" :
            aiming ? "aiming, but no camera near the launcher looks along it: no lock" : "not looking through the sight (or aiming in third person): no lock", cams, (long)n, (double)nearest, (double)HY_ADS_M, how);
    }
    if (!active)
    {
        /* 0.4.1: the locks are kept HY_LOCK_KEEP_S out of the sight: the weapon menu (hold reload) may take you out of it while
         * you switch SINGLE / MULTI, and a glance away and back keeps them. A shot only takes them within HY_LOCK_FIRE_S (NewShot). */
        if ((idle += dt) > HY_LOCK_KEEP_S && g_lock.n > 0)
        {
            if (lines4++ < 40) hf->log(mod, "lock: %.1f s out of the sight: %d lock(s) dropped", (double)idle, g_lock.n);
            g_lock.n = 0; g_splitWant = HY_SPLIT_S;
        }
        g_lockIdle = idle;
        if (idle > HY_LOCK_FIRE_S) g_splitWant = HY_SPLIT_S;     /* past the window a carrier takes no locks: the plain split time */
        if (cams > 0) g_red.lost = 0;
        if (offOk && !close) RedOut(mod, &offView, gf, dt, maxLocks, ammo, takeR, &h);
        else if (aiming && cams == 0 && g_red.last.show && (g_red.lost += dt) < HY_RED_AFTER_S) { h = g_red.last; h.at = GetTickCount64(); }      /* the camera did not read this time: no blink */
        else RedNone();
        HudSet(&h);
        return;
    }
    if (idle > 0.4f && g_lock.n > 0 && lines4++ < 40) hf->log(mod, "lock: back in the sight after %.1f s: %d lock(s) kept", (double)idle, g_lock.n);
    idle = 0; g_lockIdle = 0; acc += dt; g_lockView = active;
    if ((wait -= dt) <= 0)
    {
        wait = 0.05f;
        int found = ScanEnemies(mod);
        /* 0.3.1: the enemies did not read this time: the locks stay as they are and stay on screen (the markers below need no
         * scan), and at most 0.1 s of lock time is earned for the time the list could not be read */
        if (found < 0) { if (acc > 0.1f) acc = 0.1f; }
        else {
        nSeen = 0;
        static const char* losWas = "(start)"; static int losLines, hidLines, hidWas = -1;
        static int losGood;
        const char* losWhy = NULL; uint32_t losH = HY_LOS ? LosQuery(mod, &losWhy) : 0; int hidden = 0, capped = 0;
        int other = 0; static int otherWas = -1, otherLines;
        if (losH == 0) losGood = 0;
        else if (losGood < HY_LOS_SETTLE) { losGood++; losH = 0; losWhy = "the mission's world settling"; }
        if (HY_LOS && losWhy != losWas && losLines++ < 60)
            hf->log(mod, losWhy ? "line of sight: not checked (%s): locks see through terrain for now" : "line of sight: checked for every enemy in the window%s", losWhy ? losWhy : "");
        losWas = losWhy;
        for (int i = 0; i < found && nSeen < CANDS; i++)
        {
            const float* p = g_cands[i].aim; float dx, dy, depth;
            HySeen* e = &seen[nSeen++];
            e->entity = g_cands[i].entity; e->unit = g_cands[i].unit; e->in = 0; e->off = 1e9f; e->big = g_cands[i].big;
            e->keep = 0;
            if (HyProject(&view, p, &dx, &dy, &depth) && depth <= HY_LOCK_RANGE)
            {
                e->off = sqrtf(dx * dx + dy * dy); e->keep = fabsf(dx) <= hw && fabsf(dy) <= hh;
                e->in = active == 3 ? e->off <= takeR : e->keep;      /* 0.6.0: third person takes locks only inside the circle */
                if (!HySizeFits(wants, e->big)) { other += e->in; e->in = e->keep = 0; }      /* 0.6.6, before the line of sight: no cast for them */
            }
        }
        /* 0.6.0 line of sight: behind terrain, out of the window. At most HY_LOS_CASTS casts a scan: held locks first, then the
         * nearest the centre; one past the cap is not taken this scan (a held one past it is kept, as it is cast first anyway) */
        if (losH != 0)
        {
            int order[CANDS], no = 0;
            for (int i = 0; i < nSeen; i++) if (seen[i].in || seen[i].keep) order[no++] = i;
            for (int a = 1; a < no; a++)          /* insertion sort: held first, then by distance from the centre */
            {
                int x = order[a], b = a - 1, xh = 0;
                for (int k = 0; k < g_lock.n; k++) xh |= g_lock.l[k].entity == seen[x].entity;
                for (; b >= 0; b--)
                {
                    int yh = 0;
                    for (int k = 0; k < g_lock.n; k++) yh |= g_lock.l[k].entity == seen[order[b]].entity;
                    if (yh > xh || (yh == xh && seen[order[b]].off <= seen[x].off)) break;
                    order[b + 1] = order[b];
                }
                order[b + 1] = x;
            }
            for (int a = 0; a < no; a++)
            {
                HySeen* e = &seen[order[a]];
                if (a >= HY_LOS_CASTS) { e->in = 0; capped++; continue; }
                if (LosBlocked(losH, view.pos, g_cands[order[a]].aim)) { e->in = 0; e->keep = 0; hidden++; }
            }
        }
        if (other != otherWas && otherLines++ < 80) hf->log(mod, "lock: %d enemy(ies) in the window are %s: not locked in this mode", other, ammo == 0 ? "small or medium" : "big");
        otherWas = other;
        if (hidden != hidWas && hidLines++ < 120) hf->log(mod, "line of sight: %d enemy(ies) in the window behind terrain or rocks: not locked (%ld casts so far; %d past this scan's cap)", hidden, g_losCasts, capped);
        hidWas = hidden;
        int locked = HyLockStepMax(&g_lock, 1, seen, nSeen, acc, firstS, nextS, HY_LOCK_GRACE_S, maxLocks);
        acc = 0;
        g_hearAlive = 0;            /* 0.6.3: a corpse stays an entity for a while: the living are those this scan read */
        for (int i = 0; i < nSeen && !g_hearAlive; i++) for (int k = 0; k < g_hear.n; k++) g_hearAlive |= g_hear.had[k] == seen[i].entity;
        if (locked != lastLocked && lines2++ < 80)
        {
            int in = 0;
            for (int i = 0; i < nSeen; i++) in += seen[i].in;
            hf->log(mod, "lock: %d locked, %d held in all (%d living enemies read, %d inside the sight's window)", locked, g_lock.n, nSeen, in);
        }
        lastLocked = locked;
        }
    }
    /* the markers, every update (the targets move), and how far the nearest lock is: the carrier's split time */
    float nearLock = -1.0f, centre[3] = {0, 0, 0}; int first = 1, nLocked = 0;
    for (int i = 0; i < g_lock.n && h.n < HY_LOCKS; i++)
    {
        const HyLock* l = &g_lock.l[i]; float p[3], root[3], dx, dy, depth;
        if (!EntityAlive(mod, l->entity)) continue;     /* 0.3.1: dead since the last scan (or reads failing): not drawn, not counted */
        int isFirst = l->locked && first;
        if (l->locked) { h.locked++; first = 0; }
        if (!AimPos(mod, l->entity, l->unit, root, p)) continue;
        float d[3] = {p[0] - gw[12], p[1] - gw[13], p[2] - gw[14]}, away = HyLen(d);
        if (l->locked && (nearLock < 0 || away < nearLock)) nearLock = away;
        if (l->locked) { centre[0] += root[0]; centre[1] += root[1]; centre[2] += root[2]; nLocked++; }
        if (HyProject(&view, p, &dx, &dy, &depth))
        {
            Mark* k = &h.m[h.n++];
            k->dx = dx; k->dy = dy; k->half = fmaxf(18.0f, fminf(110.0f, 1.2f / depth * view.k));
            k->state = !l->locked ? 1 : isFirst ? 3 : 2;
            k->t = l->locked ? 1.0f : fminf(1.0f, l->t / (i == 0 ? firstS : nextS));
        }
    }
    g_splitWant = nearLock > 0 ? fmaxf(HY_SPLIT_MIN_S, fminf(HY_SPLIT_MAX_S, HY_SPLIT_SHARE * nearLock / HY_CAR_SPEED)) : HY_SPLIT_S;
    if (nLocked > 0)            /* 0.6.0 top attack: the time to the point above the locks, from the launcher as it points now */
    {
        float apex[3], from[3] = {gw[12], gw[13], gw[14]};
        for (int k = 0; k < 3; k++) centre[k] /= (float)nLocked;
        if (HyTopApex(from, centre, HY_TOP_SHARE, HY_TOP_RISE, HY_TOP_RISE_MIN, HY_TOP_RISE_MAX, apex))
            g_splitWant = HyTopTime(from, apex, gf, HY_CAR_SPEED, HY_CAR_TURN, HY_CAR_ARM, HY_SPLIT_MIN_S, HY_TOP_MAX_S);
    }
    h.show = 1; h.rounds = g_roundsLeft; h.max = maxLocks; h.ammo = ammo; h.tp = active == 3; h.hw = hw; h.hh = hh; h.r = takeR; h.at = GetTickCount64();     /* tp: hw/hh the keep zone */
    if (active == 3) { g_red.lost = 0; RedBack(mod, &view, gf, dt, &h); g_red.last = h; } else RedNone();
    HudSet(&h);
}
/* 0.6.3 the lock's sounds (hy_sound.h), from what LockTick left this update */
static void SoundTick(HfMod* mod, float dt)
{
    static int lines;
    const HfApi* hf = HF_API(mod);
    int locked = 0;
    for (int i = 0; i < g_lock.n; i++) locked += g_lock.l[i].locked != 0;
    int hit = HyHearStep(&g_hear, g_lockView, HyFocused(), &g_lock, g_lockMax, g_hearAlive, dt > 0.1f ? 0.1f : dt);
    HySound(hf, mod, g_hear.loop, hit);
    HySoundReport(hf, mod);
    if (hit >= 0 && lines++ < 60) hf->log(mod, "lock sound: %s (%d of %d locked)", kHySounds[hit], locked, g_lockMax);
}
/* The carrier's flight time before it splits (its row's lifetime): nearer locks, earlier split. Looked up each time. */
static void SplitTimeTick(HfMod* mod, float dt)
{
    static float wait; static int lines;
    if ((wait -= dt) > 0 || !g_rowsIn || g_carrier == 0) return;
    wait = 0.1f;
    HfProjectileSettings* row = (HfProjectileSettings*)HF_API(mod)->projectile_row(g_carrier);
    if (row == NULL || row->type != g_carrier || !(fabsf(row->lifetime - g_splitWant) > 0.004f)) return;
    for (int i = 0; i < g_trackedN; i++) if (g_tracked[i].type == g_carrier && g_tracked[i].peer == 0) return;       /* one is in flight: its time stays as it was fired */
    if (lines++ < 60) HF_API(mod)->log(mod, "split time: the carrier now flies %.2f s before it splits (was %.2f; %.0f m at %.0f m/s)", (double)g_splitWant, (double)row->lifetime, (double)(g_splitWant * HY_CAR_SPEED), (double)HY_CAR_SPEED);
    row->lifetime = g_splitWant;
}
/* The display, on the overlay's render thread: only what LockTick left in g_lockHud. 0.3.0, in the FAF-14 Spear's manner:
 * a white frame for the sight's lock window and a small centre cross; on each target a small triangle, yellow and closing in
 * while it is taken, green once locked; the mode's name, the count (LOCK n/1 or n/5) and the rockets left below. Third person
 * (0.6.2): the corners are the keep zone, a broken ring the lock zone, a small mark the centre. */
static void HudBar(const HfDraw* d, float x0, float y0, float x1, float y1, HfColour c) { d->rect(x0, y0, x1, y1, c, 0, 0.0f); }
static void HudTri(const HfDraw* d, float x, float y, float r, HfColour fill, HfColour line, float th)
{
    HfPoint p[3] = {{x, y - r}, {x + r * 0.866f, y + r * 0.5f}, {x - r * 0.866f, y + r * 0.5f}};      /* point up, centred on the target */
    if (d->lines == NULL || d->polygon == NULL) { d->rect(x - r * 0.7f, y - r * 0.7f, x + r * 0.7f, y + r * 0.7f, fill, line, th); return; }
    if (fill) d->polygon(p, 3, fill);
    if (line) d->lines(p, 3, line, th, 1);
}
/* A broken ring: four arcs of HY_ARC_DEG each, centred on the diagonals. No lines in the draw table: nothing (no full circle). */
static void HudArcs(const HfDraw* d, float x, float y, float r, HfColour c)
{
    HfPoint p[HY_ARC_POINTS];
    if (d->lines == NULL) return;
    for (int k = 0; k < 4; k++)
    {
        for (int i = 0; i < HY_ARC_POINTS; i++)
        {
            float a = (45.0f + 90.0f * (float)k + HY_ARC_DEG * ((float)i / (float)(HY_ARC_POINTS - 1) - 0.5f)) * HY_PI / 180.0f;
            p[i].x = x + r * cosf(a); p[i].y = y + r * sinf(a);
        }
        d->lines(p, HY_ARC_POINTS, c, 2.0f, 0);
    }
}
static int HudDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    Hud h; char txt[32];
    (void)user; (void)dt;
    if (in != NULL && in->closing) { InterlockedExchange(&g_screenClosed, 1); return 0; }
    if (d == NULL || d->size < offsetof(HfDraw, text_width) || d->rect == NULL || d->circle == NULL || d->text == NULL) return 1;
    AcquireSRWLockShared(&g_lkLock); h = g_lockHud; ReleaseSRWLockShared(&g_lkLock);
    if (!h.show || GetTickCount64() - h.at > 300) return 1;       /* nothing to show, or the game stopped updating (a loading screen) */
    InterlockedIncrement(&g_hudDraws);
    const HfColour amber = HF_RGBA(255, 190, 40, 235), yellow = HF_RGBA(255, 214, 0, 240), green = HF_RGBA(70, 235, 90, 245),
        greenFill = HF_RGBA(70, 235, 90, 70), white = HF_RGBA(255, 255, 255, 190), frame = h.red ? HF_RGBA(255, 58, 44, 245) : white, dim = HF_RGBA(255, 255, 255, 120);
    float cx = d->width * 0.5f, cy = 540.0f, a = 34.0f;
    float fw = h.hw > 1.0f && h.hw <= 900.0f ? h.hw : HY_LOCK_HALF_W, fh = h.hh > 1.0f && h.hh <= 500.0f ? h.hh : HY_LOCK_HALF_H;
    for (int k = 0; k < 4; k++)            /* the lock window's corners: a target inside them can be locked */
    {
        float sx = k & 1 ? 1.0f : -1.0f, sy = k & 2 ? 1.0f : -1.0f, px = cx + sx * fw, py = cy + sy * fh;
        HudBar(d, fminf(px, px - sx * a), py - 1.0f, fmaxf(px, px - sx * a), py + 1.0f, frame);
        HudBar(d, px - 1.0f, fminf(py, py - sy * a), px + 1.0f, fmaxf(py, py - sy * a), frame);
    }
    /* 0.6.2 (user: "mainly the ugly circle", picked "A, broken ring"): third person, the lock circle as four short arcs on the
     * diagonals, both modes, and a small centre mark; the game's Spear ring is no longer asked for (HY_SPEAR_CROSSHAIR 0) */
    if (h.tp && h.r > 1.0f && h.r <= 500.0f) HudArcs(d, cx, cy, h.r, frame);
    if (h.tp && HY_TP_CENTRE)
    {
        d->circle(cx, cy, 2.2f, frame, 0, 0.0f);
        HudBar(d, cx - 14.0f, cy - 0.8f, cx - 7.0f, cy + 0.8f, frame); HudBar(d, cx + 7.0f, cy - 0.8f, cx + 14.0f, cy + 0.8f, frame);
        HudBar(d, cx - 0.8f, cy + 7.0f, cx + 0.8f, cy + 14.0f, frame);
    }
    if (h.tp && h.ga > 0.05f && fabsf(h.gx) <= 900.0f && fabsf(h.gy) <= 500.0f)      /* 0.7.12: where the launcher points */
    {
        int al = (int)(245.0f * fminf(1.0f, h.ga)); HfColour c = h.red ? HF_RGBA(255, 58, 44, al) : HF_RGBA(255, 255, 255, al);
        d->circle(cx + h.gx, cy + h.gy, HY_GUN_R, 0, c, 2.6f); d->circle(cx + h.gx, cy + h.gy, 2.4f, c, 0, 0.0f);
    }
    if (!h.tp)          /* the sight's centre cross */
    {
        HudBar(d, cx - 16.0f, cy - 1.0f, cx - 6.0f, cy + 1.0f, white); HudBar(d, cx + 6.0f, cy - 1.0f, cx + 16.0f, cy + 1.0f, white);
        HudBar(d, cx - 1.0f, cy - 16.0f, cx + 1.0f, cy - 6.0f, white); HudBar(d, cx - 1.0f, cy + 6.0f, cx + 1.0f, cy + 16.0f, white);
    }
    for (int i = 0; i < h.n && i < HY_LOCKS; i++)
    {
        const Mark* m = &h.m[i];
        float x = cx + m->dx, y = cy + m->dy, r = HY_TRI_R;
        if (m->state == 1) { HudTri(d, x, y, r * (HY_TRI_FROM - (HY_TRI_FROM - 1.0f) * m->t), 0, yellow, 2.0f); continue; }
        HudTri(d, x, y, r, greenFill, green, 2.5f);
    }
    if (h.ammo == 0 || h.ammo == 1) d->text(cx - 167.0f, cy + 236.0f, h.ammo ? "MULTI TARGET" : "SINGLE TARGET", 16.0f, HF_FACE_TITLE, HF_ALIGN_LEFT, white);
    wsprintfA(txt, "LOCK %d/%d", h.locked, h.max >= 1 && h.max <= HY_LOCKS ? h.max : HY_LOCKS);
    d->text(cx + 170.0f, cy + 262.0f, txt, 22.0f, HF_FACE_TITLE, HF_ALIGN_RIGHT, h.locked > 0 ? green : dim);
    for (int i = 0; i < (int)HY_CAPACITY; i++)
        d->circle(cx - 160.0f + (float)i * 26.0f, cy + 262.0f, 7.0f, h.rounds > i ? amber : 0, amber, 2.0f);
    return 1;
}
static void HudRegister(HfMod* mod)
{
    static HfScreen screen;
    const HfApi* hf = HF_API(mod);
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || hf->add_screen == NULL || hf->screen_show == NULL)
    { hf->log(mod, "lock display: this loader has no overlay screens (SDK 17): locks work, nothing is drawn"); return; }
    screen.size = sizeof screen; screen.name = "Hydra lock"; screen.draw = HudDraw;
    g_screen = hf->add_screen(mod, &screen);
    if (g_screen <= 0) { hf->log(mod, "lock display: the screen was refused (%s): locks work, nothing is drawn", hf->last_log(mod)); return; }
    hf->screen_show(mod, g_screen, 1);
    hf->log(mod, "lock display: screen %d, always open, drawn while you look through the sight or aim in third person", g_screen);
}

/* 0.7.0: what this mod's update costs in the real game, every 20 s with a Hydra in hand or a rocket in the air. */
static void SpeedSay(HfMod* mod, LARGE_INTEGER from)
{
    static double sum, worst; static long count; static LARGE_INTEGER since, freq; static int lines;
    LARGE_INTEGER to;
    if (lines >= 60 || (g_heldGun == 0 && g_trackedN == 0)) { count = 0; return; }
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
static void Tick(HfMod* mod, float dt, void* user)
{
    LARGE_INTEGER from;
    (void)user;
    g_update++;
    if (!g_dataIn) return;
    QueryPerformanceCounter(&from);
    Resolve(mod);
    RoleTick(mod, dt);            /* before PoolTick: whose a shot is */
    TextTick(mod, dt);
    PoolTick(mod, dt);
    SplitTick(mod);
    RoundsTick(mod, dt);
    LockTick(mod, dt);            /* after PoolTick: a shot seen this update took the locks as they were */
    SoundTick(mod, dt);
    SplitTimeTick(mod, dt);
    CameraTick(mod, dt);
    IconTick(mod, dt);
    SpeedSay(mod, from);
}

/* ---- 0.1.0, the model: no laser guide, no stock sight (both the Leadwall's way, in game since 2026-11) ----------------------- */
/* A component own_all copies but HellForge's SDK does not map (component_record returns 0). HellForge copies such a table
 * once per data load into a VirtualAlloc'd block: the 32 bytes before the table (component index, then type, "LDLD", 1, type,
 * its size), the index rows (resource u64, record u32, u32), the vanilla records, then the copies' records. Shape from build
 * 25480438. */
typedef struct TableShape { const char* name; uint32_t type, slots, records, stride; } TableShape;
static const TableShape kLaser = {"LaserDesignatorComponentData", 0x32528174u, 8, 4, 64};
#define LASER_RANGE_BITS 0x443B8000u   /* 750.0f, the Commando's designator range (record +0) */
#define MAX_COPIES 64                  /* one copy per data load stays behind */

/* The Hydra's own records in HellForge's copies of table t (an older copy from an earlier load may remain). */
static int OwnUnmappedRecords(const HfApi* hf, const TableShape* t, uint64_t entity, uintptr_t* out, int max)
{
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000;
    const uint32_t vanillaBytes = t->slots * 16u + t->records * t->stride;
    int n = 0;
    while (n < max && VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress, end = base + mbi.RegionSize;
        uint32_t h[6];
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE &&
            mbi.AllocationBase == mbi.BaseAddress && mbi.RegionSize >= 32u + vanillaBytes + t->stride &&
            hf->read(base, h, sizeof h) == 0 && h[1] == t->type && memcmp(&h[2], "LDLD", 4) == 0 && h[3] == 1 &&
            h[4] == t->type && h[5] >= vanillaBytes && (h[5] - t->records * t->stride) % 16u == 0 &&
            (h[5] - t->records * t->stride) / 16u <= 8192u && mbi.RegionSize >= 32u + (uintptr_t)h[5] + t->stride)
        {
            /* the size gives the slot count: the build's own, or more where HellForge grew the index */
            const uint32_t slots = (h[5] - t->records * t->stride) / 16u;
            uintptr_t index = base + 32;
            for (uint32_t s = 0; s < slots; s++)
            {
                uint8_t row[16];
                uint64_t key;
                uint32_t record;
                if (hf->read(index + (uintptr_t)s * 16, row, 16) != 0) break;
                memcpy(&key, row, 8);
                memcpy(&record, row + 8, 4);
                if (key != entity) continue;
                uintptr_t rec = index + (uintptr_t)slots * 16 + (uintptr_t)record * t->stride;
                if (record >= t->records && rec + t->stride <= end) out[n++] = rec;   /* its own, never a vanilla one */
                break;
            }
        }
        if (end <= at) break;
        at = end;
    }
    return n;
}

/* The laser guide's range 750 m -> 0 in the Hydra's own records: no beam, no dot. A record holding anything else is left whole. */
static int NoLaser(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t recs[MAX_COPIES];
    int n = OwnUnmappedRecords(hf, &kLaser, g_weapon, recs, MAX_COPIES), good = 0;
    if (n == 0) { hf->log(mod, "laser: no record of its own found in HellForge's copy: left as the Commando's"); return 0; }
    for (int r = 0; r < n; r++)
    {
        uint32_t now = 1, zero = 0;
        if (hf->read(recs[r], &now, 4) != 0) continue;
        if (now == 0) { good++; continue; }
        if (now != LASER_RANGE_BITS) { hf->log(mod, "laser: a record's range holds %08x, not the Commando's (%08x): left alone", now, LASER_RANGE_BITS); continue; }
        if (hf->write(recs[r], &zero, 4) == 0) good++;
    }
    hf->log(mod, "laser: range 750 m -> 0 in %d of %d own record(s)", good, n);
    return good;
}

/* The model carries its own sight (the big window on the left). The Commando's optic is a unit of its own spawned at
 * attach_optic (WeaponCustomizationComponentData +0x78, or an optics default attachment): both go, in this weapon's record only. */
static void NoStockSight(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfWeaponCustomization* wc = hf_record(mod, g_weapon, HfWeaponCustomization);
    if (wc == NULL) { hf->log(mod, "sight: no customization record of its own; the Commando's sight stays"); return; }
    if ((void*)wc == (void*)hf_record(mod, HF_ENTITY_MLS4X_COMMANDO, HfWeaponCustomization)) { hf->log(mod, "sight: the customization record is the stock Commando's own: left alone"); return; }
    uint64_t unitWas = wc->optics_unit;
    uint32_t kept[20] = {0};
    int n = 0, gone = 0, slotsGone = 0;
    for (int i = 0; i < 10; i++)
    {
        uint32_t slot = wc->defaults[2 * i], item = wc->defaults[2 * i + 1];
        if (slot == 0 && item == 0) continue;
        if (slot == 2) { hf->log(mod, "sight: default optic %08x removed", item); gone++; continue; }
        kept[2 * n] = slot; kept[2 * n + 1] = item; n++;
    }
    memcpy(wc->defaults, kept, sizeof kept);
    for (int i = 0; i < 10; i++)
        if (wc->slots[i] == 2) { wc->slots[i] = 0; slotsGone++; }
    wc->optics_unit = 0;
    hf->log(mod, "sight: optics unit %016llx -> none, %d default optic(s) and %d armory optics slot(s) removed (the model's own sight stays)",
        (unsigned long long)unitWas, gone, slotsGone);
}

/* ---- data ------------------------------------------------------------------------------------------------------------------ */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (g_weapon == 0) return;
    g_dataIn = 1;
    g_ground.next = 0; g_hud.next = 0;                 /* the game's tables are rebuilt with its data */
    InterlockedExchange(&g_roundOk, 0);
    uint8_t* fire = (uint8_t*)hf_record(mod, g_weapon, HfProjectileWeapon);
    uint8_t* data = (uint8_t*)hf_record(mod, g_weapon, HfWeaponData);
    HfWeaponMagazine* mag = hf_record(mod, g_weapon, HfWeaponMagazine);
    {
        /* the copy's records must be its own (own_all): were they the stock Commando's, every write below would change the
         * Commando itself, and our other Commando copies with it */
        void* sFire = hf_record(mod, HF_ENTITY_MLS4X_COMMANDO, HfProjectileWeapon); void* sData = hf_record(mod, HF_ENTITY_MLS4X_COMMANDO, HfWeaponData);
        void* sMag = hf_record(mod, HF_ENTITY_MLS4X_COMMANDO, HfWeaponMagazine);
        g_shared = (fire != NULL && (void*)fire == sFire) || (data != NULL && (void*)data == sData) || (mag != NULL && (void*)mag == sMag);
        if (g_shared) { hf->log(mod, "launcher: its records are the stock Commando's own (the copy did not take): nothing is written, the Hydra stays a plain Commando"); return; }
    }
    if (fire != NULL && sizeof(HfProjectileWeapon) >= 48)
    {
        /* the fired entity (ProjectileWeapon +40, u64): the Commando's missile 0x5273F149D5F24C47 -> none, as the Leadwall */
        uint32_t was[2], none[2] = {0, 0};
        memcpy(was, fire + 40, 8);
        if (was[0] != 3589452743u || was[1] != 1383362761u) hf->log(mod, "launcher: the fired entity held %u %u (the Commando's is 3589452743 1383362761); taken off anyway", was[0], was[1]);
        memcpy(fire + 40, none, 8);
    }
    else hf->log(mod, "launcher: no ProjectileWeapon record of its own: it would fire the Commando's missile");
    if (mag != NULL && sizeof(HfWeaponMagazine) >= 140)
    {
        uint32_t was, want = HY_CAPACITY;
        memcpy(&was, (uint8_t*)mag + 136, 4); memcpy((uint8_t*)mag + 136, &want, 4);
        hf->log(mod, "launcher: capacity %u -> %u", was, want);
    }
    if (data != NULL && sizeof(HfWeaponData) >= 252)
    {
        /* fire nodes: 12 name hashes at WeaponData +204 (the Commando fills 4). The 5th rocket leaves from our unit's own fifth
         * node, the centre tube (the game shrinks a fired node, which takes that tube's rocket model away); without our
         * model, from the 1st node again. */
        uint32_t node[12];
        memcpy(node, data + 204, sizeof node);
        hf->log(mod, "launcher: fire nodes %u %u %u %u | %u %u %u %u | %u %u %u %u", node[0], node[1], node[2], node[3], node[4], node[5], node[6], node[7], node[8], node[9], node[10], node[11]);
        uint32_t fifth = HY_OWN_MODEL && HY_FIFTH_OWN && HY_FIFTH_NODE != 0u ? HY_FIFTH_NODE : node[0];
        if (node[0] != 0 && node[3] != 0 && (node[4] == 0 || node[4] == fifth))
        {
            memcpy(data + 220, &fifth, 4);
            hf->log(mod, "launcher: 5th fire node = %u (%s)", fifth, fifth == node[0] ? "the 1st again" : "our own, the centre tube");
        }
        else hf->log(mod, "launcher: the fire nodes are not 4 filled and the 5th empty: left as they are");
    }
    if (data != NULL && fire != NULL)
    {
        /* the fire modes: the weapon menu's ammo switch in the place of the Commando's laser guide (left function 6).
         * The record's own round is SINGLE TARGET (EnsureRound sets it), the switched one MULTI TARGET's carrier. */
        HfWeaponData* wd = (HfWeaponData*)data; HfProjectileWeapon* pw = (HfProjectileWeapon*)fire;
        uint32_t left = wd->weapon_function_left, right = wd->weapon_function_right, other = pw->weapon_function_projectile_type;
        wd->weapon_function_left = FUNCTION_AMMO; pw->weapon_function_projectile_type = g_carrier;
        hf->log(mod, "launcher: weapon functions were left %u right %u, switched round %u (the Commando's left is 6, its laser guide); left is now %u, the ammo switch: %s <-> %s (round %u)%s",
            left, right, other, FUNCTION_AMMO, HY_TXT_BIG_LABEL, HY_TXT_MULTI_LABEL, g_carrier, right == FUNCTION_AMMO ? ". The right function was the ammo switch already" : "");
    }
    else hf->log(mod, "launcher: no records of its own for the ammo switch: it has one fire mode");
    if (data != NULL)
    {
        /* 0.3.0 (off since 0.6.2, HY_SPEAR_CROSSHAIR 0: only logged): the FAF-14 Spear's crosshair (as the Impaler takes the Railgun's): its type number copied into OUR record only.
         * The Spear's own lock marker is drawn by the game from its lock component, which the Hydra does not have: our overlay
         * draws the locks instead, in the Spear's manner. */
        HfWeaponData* wd = (HfWeaponData*)data;
        const HfWeaponData* sp = hf_record(mod, HF_ENTITY_FAF14_SPEAR, HfWeaponData);
        const HfWeaponData* co = hf_record(mod, HF_ENTITY_MLS4X_COMMANDO, HfWeaponData);
        hf->log(mod, "crosshair: Spear type %d, Commando type %d, ours %u", sp != NULL ? (int)sp->crosshair_type : -1, co != NULL ? (int)co->crosshair_type : -1, wd->crosshair_type);
        if (HY_SPEAR_CROSSHAIR && sp != NULL && (const void*)sp != (const void*)wd)
        {
            wd->crosshair_type = sp->crosshair_type;
            hf->log(mod, "crosshair: ours now %u (the Spear's; applies to launchers that come down from now on)", wd->crosshair_type);
        }
    }
    if (HY_OWN_MODEL) { NoLaser(mod); NoStockSight(mod); }
    if (g_rack != 0)
    {
        HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack);
        if (rack != NULL) { rack->slot0_item = g_weapon; rack->slot1_item = g_weapon; }
        else hf->log(mod, "the rack has no record of its own: it would deliver the Commando");
    }
    EnsureRound(mod, "entities ready");
}

static void LogRow(HfMod* mod, const char* what, const HfProjectileSettings* r)
{
    HF_API(mod)->log(mod, "row %s (%u): speed %.1f m/s, mass %.1f, drag %.3f, gravity %.3f, lifetime %.2f s (+- %.2f), damage %u, impact blast %u, expiry blast %u, arming distance %.1f m",
        what, r->type, (double)r->velocity, (double)r->mass, (double)r->drag, (double)r->gravity, (double)r->lifetime, (double)r->lifetime_variance, r->damage, r->impact_explosion,
        r->expiry_explosion, (double)r->arming_distance);
}
/* 0.5.0: a row's speed, its gravity scaled with the square of the speed (the same drop over the same distance). A speed of 0
 * leaves the row alone; a row whose speed does not read sensibly gets the speed and keeps its gravity. Run again, it changes
 * nothing more (the ratio is then 1). */
static void RowSpeed(HfMod* mod, const char* what, HfProjectileSettings* r, float speed)
{
    float was = r->velocity, g = r->gravity;
    if (!(speed > 0.0f)) return;
    if (was > 1.0f && was < 5000.0f && isfinite(g)) r->gravity = g * (speed / was) * (speed / was);
    r->velocity = speed;
    if (fabsf(was - speed) > 0.01f) HF_API(mod)->log(mod, "speed: %s %.0f -> %.0f m/s, gravity %.3f -> %.3f", what, (double)was, (double)speed, (double)g, (double)r->gravity);
}
/* 0.6.1: our damage types' numbers, written into their rows (copies of vanilla ones: BoomStick's way, proven in game). Absolute
 * values, so a data reload writes the same again; ap 0 leaves the base's armour penetration */
static void DamageRow(HfMod* mod, const char* what, uint32_t id, uint32_t base, int standard, int durable, uint32_t ap)
{
    const HfApi* hf = HF_API(mod);
    HfDamageInfo* d = id != 0 && hf->damage_row != NULL ? (HfDamageInfo*)hf->damage_row(id) : NULL;
    const HfDamageInfo* v = hf->damage_row != NULL ? (const HfDamageInfo*)hf->damage_row(base) : NULL;
    if (v != NULL && v->id == base) hf->log(mod, "damage: %s's base %u as the game has it: %d / %d durable, AP %u %u %u %u, demolition %u, stagger %u, push %u", what, base,
        v->standard_damage, v->durable_damage, v->armor_penetration[0], v->armor_penetration[1], v->armor_penetration[2], v->armor_penetration[3], v->demolition, v->stagger, v->push_force);
    if (d == NULL || d->id != id || d->standard_damage <= 0 || d->standard_damage > 100000 || d->armor_penetration[0] > 10)
    { hf->log(mod, "damage: %s's row (%u) does not read as one: it keeps its base's damage", what, id); return; }
    int s0 = d->standard_damage, d0 = d->durable_damage; uint32_t a0 = d->armor_penetration[0];
    d->standard_damage = standard; d->durable_damage = durable;
    for (int k = 0; ap != 0 && k < 3; k++) d->armor_penetration[k] = ap;
    hf->log(mod, "damage: %s %d / %d durable AP %u -> %d / %d AP %u", what, s0, d0, a0, d->standard_damage, d->durable_damage, d->armor_penetration[0]);
}
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    g_rowsIn = 0;
    DamageRow(mod, "big rocket", g_dmgBig, HF_DAMAGE_EAT17_EXPENDABLE_ANTITANK, HY_BIG_DMG, HY_BIG_DUR, 0);
    DamageRow(mod, "small rocket", g_dmgMini, HF_DAMAGE_AMLS4X_ROCKET_SENTRY, HY_MINI_DMG, HY_MINI_DUR, HY_MINI_AP);
    HfProjectileSettings* big = (HfProjectileSettings*)hf->projectile_row(g_big);
    HfProjectileSettings* carrier = (HfProjectileSettings*)hf->projectile_row(g_carrier);
    HfProjectileSettings* mini = (HfProjectileSettings*)hf->projectile_row(g_mini);
    if (big == NULL || carrier == NULL || mini == NULL || big->type != g_big || carrier->type != g_carrier || mini->type != g_mini)
    { hf->log(mod, "rows: our projectile rows do not read (big %p, carrier %p, mini %p): the weapon menu shows no names and MULTI TARGET does not split", (void*)big, (void*)carrier, (void*)mini); return; }
    g_bigLife = big->lifetime;
    RowSpeed(mod, "big rocket", big, HY_BIG_SPEED); RowSpeed(mod, "carrier", carrier, HY_CAR_SPEED); RowSpeed(mod, "small rocket", mini, HY_MINI_SPEED);
    LogRow(mod, "big rocket", big); LogRow(mod, "small rocket", mini);
    carrier->lifetime = HY_SPLIT_S; carrier->lifetime_variance = 0.0f;
    if (carrier->expiry_explosion != g_split) { hf->log(mod, "row carrier: its expiry blast was %u, not our marker %u: set", carrier->expiry_explosion, g_split); carrier->expiry_explosion = g_split; }
    LogRow(mod, "carrier", carrier);
    /* the weapon menu's two rounds (row +0x04 name, +0x08 description, +0x0C label, +0x10 icon: the Lightning Pacifier's layout) */
    TextIds(hf);
    uint64_t icons[2] = {ICON_SINGLE, ICON_MULTI};
    if (HY_OWN_ICONS)
    {
        uint64_t own[2] = {hf->resource_hash("cookie/hydra/icons/ammo_single"), hf->resource_hash("cookie/hydra/icons/ammo_multi")};
        if (own[0] != 0 && own[1] != 0) { icons[0] = own[0]; icons[1] = own[1]; }
    }
    if (!g_buildOk) hf->log(mod, "menu: another game build, the names could not be served: the two rounds keep their base's names and icons");
    else for (int k = 0; k < 2; k++)
    {
        uint8_t* row = (uint8_t*)(k == 0 ? big : carrier);
        memcpy(row + 0x04, &g_txtId[k * 3], 4); memcpy(row + 0x08, &g_txtId[k * 3 + 1], 4); memcpy(row + 0x0C, &g_txtId[k * 3 + 2], 4); memcpy(row + 0x10, &icons[k], 8);
    }
    if (g_buildOk) hf->log(mod, "menu: %s (text ids %08x %08x %08x, icon %016llx) / %s (text ids %08x %08x %08x, icon %016llx); %s icons", HY_TXT_BIG_LABEL, g_txtId[0], g_txtId[1], g_txtId[2],
        (unsigned long long)icons[0], HY_TXT_MULTI_LABEL, g_txtId[3], g_txtId[4], g_txtId[5], (unsigned long long)icons[1], icons[0] == ICON_SINGLE ? "the game's" : "our own");
    g_rowsIn = 1;
    EnsureRules(mod, "rows ready");
}

static void MissionStarted(HfMod* mod, const HfStateEvent* e, void* user)
{
    (void)e; (void)user;
    EnsureRound(mod, "mission start"); EnsureRules(mod, "mission start"); SayStatus(mod);
    g_poolHeld = 0; g_trackedN = 0; g_expectN = 0; g_launchN = 0; g_carLockN = 0; g_scanAt = 0; g_update++; memset(g_aims, 0, sizeof g_aims);      /* 0.7.2: the next mission's enemies are new ones */
    for (int i = 0; i < SPLITS; i++) g_splits[i].active = 0;
    for (int i = 0; i < WORDS; i++) g_words[i].used = 0;
    RoleLook(mod);
    HF_API(mod)->log(mod, "mission start: the weapon menu switches %s / %s%s", HY_TXT_BIG_LABEL, HY_TXT_MULTI_LABEL, HY_MINI_SDK_HOMING ? " (small rockets left to HellForge's homing)" : "");
}
static void StateChanged(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "state change"); }
static void PlayerSpawned(HfMod* mod, const HfPlayerEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "a player dropped in"); }
static void StratagemCalled(HfMod* mod, const HfStratagemEvent* e, void* user)
{
    (void)user;
    if (e->type == g_stratagem) EnsureRound(mod, "stratagem called");
}
static void EntitySpawned(HfMod* mod, const HfSpawnEvent* e, void* user)
{
    (void)user;
    if (e->resource == (uint64_t)g_weapon)
        HF_API(mod)->log(mod, "a Hydra spawned (entity %08x)%s", e->entity, g_roundOk ? "" : " before its round was set: the record is set at the next check");
    if (g_roundOk) return;
    ULONGLONG now = GetTickCount64();
    if (now - g_lastLook < 1000) return;
    g_lastLook = now;
    EnsureRound(mod, "spawn");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, add_explosion) + sizeof(void*)) return 1;   /* add_explosion, homing, spawn_projectile, hook_function */
    g_mod = mod;
    g_buildOk = hf->build_id != NULL && strcmp(hf->build_id(), HY_GAME_BUILD) == 0;

    /* damage -> explosions -> projectiles -> weapon */
    HfDamage dBig = {sizeof dBig}; dBig.base = HF_DAMAGE_EAT17_EXPENDABLE_ANTITANK; dBig.name = "cookie/hydra/big_damage";
    HfDamage dMini = {sizeof dMini}; dMini.base = HF_DAMAGE_AMLS4X_ROCKET_SENTRY; dMini.name = "cookie/hydra/mini_damage";
    HfDamage dNone = {sizeof dNone}; dNone.base = HF_DAMAGE_EAT17_EXPENDABLE_ANTITANK; dNone.name = "cookie/hydra/marker_damage"; dNone.scale = 0.0001f;
    g_dmgBig = hf->add_damage(mod, &dBig); g_dmgMini = hf->add_damage(mod, &dMini); g_dmgNone = hf->add_damage(mod, &dNone);
    HfExplosion xBig = {sizeof xBig}; xBig.base = HF_EXPLOSION_EAT17_EXPENDABLE_ANTITANK_IMPACT; xBig.name = "cookie/hydra/big_blast";
    HfExplosion xMini = {sizeof xMini}; xMini.base = HF_EXPLOSION_AMLS4X_ROCKET_SENTRY_IMPACT; xMini.name = "cookie/hydra/mini_blast";
    HfExplosion xMark = {sizeof xMark}; xMark.base = MARK_BASE; xMark.name = "cookie/hydra/split_marker"; xMark.damage = g_dmgNone;
    xMark.inner_radius = xMark.outer_radius = xMark.shockwave_radius = 0.05f;
    g_boomBig = hf->add_explosion(mod, &xBig); g_boomMini = hf->add_explosion(mod, &xMini); g_split = g_dmgNone != 0 ? hf->add_explosion(mod, &xMark) : 0;
    if (g_dmgBig == 0 || g_dmgMini == 0 || g_boomBig == 0 || g_boomMini == 0 || g_split == 0)
    {
        hf->log(mod, "rows refused (damage %u %u %u, blasts %u %u %u): %s. Nothing is added.", g_dmgBig, g_dmgMini, g_dmgNone, g_boomBig, g_boomMini, g_split, hf->last_log(mod));
        return 1;
    }
    HfProjectile pBig = {sizeof pBig}; pBig.base = BIG_BASE; pBig.name = "cookie/hydra/big_rocket"; pBig.damage = g_dmgBig; pBig.impact_explosion = g_boomBig;
    HfProjectile pCar = pBig; pCar.name = "cookie/hydra/carrier"; pCar.expiry_explosion = g_split;
    HfProjectile pMini = {sizeof pMini}; pMini.base = MINI_BASE; pMini.name = "cookie/hydra/mini_rocket"; pMini.damage = g_dmgMini; pMini.impact_explosion = g_boomMini;
    g_big = hf->add_projectile(mod, &pBig); g_carrier = hf->add_projectile(mod, &pCar); g_mini = hf->add_projectile(mod, &pMini);
    if (g_big == 0 || g_carrier == 0 || g_mini == 0)
    {
        hf->log(mod, "rockets refused (big %u, carrier %u, mini %u): %s. Nothing is added.", g_big, g_carrier, g_mini, hf->last_log(mod));
        return 1;
    }

    g_weaponDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/hydra/weapon", .base = HF_ENTITY_MLS4X_COMMANDO, .own_all = 1,
        .unit = HY_OWN_MODEL ? HY_UNIT : NULL,              /* the model: take A5 on the Commando's skeleton (data\c0052e5b38e18c33.patch_0) */
        .title = HY_TITLE, .designation = HY_DESIGNATION, .description = kDescription};
    g_weapon = hf->register_entity(mod, &g_weaponDef);
    if (g_weapon != 0)
    {
        g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/hydra/rack", .base = COMMANDO_RACK, .own_all = 1,
            .title = HY_TITLE, .designation = HY_DESIGNATION, .description = kDescription};
        g_rack = hf->register_entity(mod, &g_rackDef);
    }
    g_sources[0] = g_weapon; g_sources[1] = 0;
    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (section == 0) hf->log(mod, "the \"%s\" heading was refused: the Hydra stays under the support weapons", NEW_HEADING_TITLE);
    if (g_rack != 0)
    {
        g_payload[0] = g_rack;
        g_payload[1] = SUPPORT_HELLPOD;
        HfStratagem s = {sizeof s};
        s.base = HF_STRATAGEM_MLS4X_COMMANDO;
        s.name = "cookie/hydra/stratagem";
        s.title = HY_TITLE;
        s.description = kDescription;
        s.code = HY_CODE;
        s.cooldown = HY_COOLDOWN;
        s.payload = g_payload;
        s.payload_count = 2;
        /* loads_item stays the Commando's (0: the base's, as the Leadwall leaves it: the console logs of its sessions show
         * C0052E5B38E18C33 asked for with its stratagem): that item's package is the model's. The rockets' packages are asked
         * for by EnsureRound. (0.1.0 named the EAT-17 here and the mission never loaded the Commando's package.) */
        if (HY_OWN_ICONS) s.icon = "cookie/hydra/icons/hydra";   /* images/hydra.png (hellforge-data.json); NULL: the Commando's */
        s.selection_category = section;
        s.selection_order = HY_ORDER;
        s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_EXPENDABLE | HF_TRAIT_EXPLOSIVE | HF_TRAIT_ANTI_TANK;
        g_editorEntities[0].entity = g_weapon;
        g_editorEntities[0].like = HF_ENTITY_MLS4X_COMMANDO;
        s.editor_like = HF_STRATAGEM_MLS4X_COMMANDO;
        s.editor_entities = g_editorEntities;
        g_stratagem = hf->add_stratagem(mod, &s);
    }
    hf->log(mod, "MLS-5H Hydra (model %s): weapon %016llx, rack %016llx, stratagem type %u (0: not added); rockets big %u carrier %u mini %u; blasts big %u mini %u marker %u; game build %s",
        HY_OWN_MODEL ? HY_UNIT : "the Commando's", (unsigned long long)g_weapon, (unsigned long long)g_rack, g_stratagem, g_big, g_carrier, g_mini, g_boomBig, g_boomMini, g_split,
        g_buildOk ? "as expected: the pool is read, small rockets are steered" : "NOT " HY_GAME_BUILD ": the pool is not read, nothing is steered by this mod");
    if (g_stratagem == 0) return 1;

    int refused = hf_on_mission_start(mod, MissionStarted, NULL, 0) + hf_on_state(mod, StateChanged, NULL, 0)
        + hf_on_player_spawn(mod, PlayerSpawned, NULL, 0) + hf_on_stratagem(mod, StratagemCalled, NULL, 0)
        + hf_on_spawn(mod, EntitySpawned, NULL, 0);
    if (refused) hf->log(mod, "%d of the 5 round re-checks could not be subscribed", refused);
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->log(mod, "held weapon: %s", hf_on_weapon(mod, HeldChanged, NULL, 0) == 0 ? "watched" : "NOT watched: the safety does nothing");
    hf->log(mod, "blasts: %s", hf_on_explosion(mod, OnExplosion, NULL, 0) == 0 ? "heard" : "NOT heard: the carrier never splits");
    hf->log(mod, "safety: %s", hf_on_damage_pre(mod, OnDamagePre, NULL, 0) == 0 ? "our blasts spare you" : "NOT on: our blasts hurt you");
    hf->log(mod, "camera hook: %s", hf_hook_CameraWorldToScreen(mod, W2SHook, &g_w2sNext, 0) == 0 ? "asked for" : "refused: no field-of-view lines");
    g_netOn = HY_COOP && hf->size >= offsetof(HfApi, send) + sizeof(void*) && hf->send != NULL && hf->entity_of_network != NULL && hf->subscribe(mod, HF_ON_MESSAGE, OnMessage, NULL, 0) != 0;
    hf->log(mod, "co-op: %s", g_netOn ? "the mod channel is open: the other players see your rockets steer and split, and you theirs (everyone needs this same version)" : "NO mod channel: your rockets work for you, the others see them fly straight");
    if (hf->on_game_thread(mod, Tick, NULL) == 0) hf->log(mod, "no game-thread hook: no split, no steering, no menu names");
    else HudRegister(mod);
    SayStatus(mod);
    return 0;
}
