/* gas_look.h, 0.10.0 2026-11-21: the weakened look on the whole bug faction (played: works). 0.11.0: every faction, each
 * in colours that stand apart from its own (the user: "go for all the other faction choosing colors that dont mix into
 * their own"): bugs red veins + burn, Illuminate orange veins + burn (their glow is cyan-blue, their veins black),
 * Automatons acid-green lights (their armour shader has no veins or burn; their lights are red). Included by
 * sterilizer_acid.c.
 *
 * The user (after many single-layer tests in Veins Proof): "i want a full bug faction prototype for the sterilizer".
 * Every Terminid our guns weaken (the same hits that strip it) shows the look while it stays weakened, then gets its own
 * look back. It is Veins Proof's proven machinery, generalised:
 *   entity -> unit   the game's descriptor lookup game.dll+0xFD9D40 -> unit index (Veins Proof, seen working)
 *   preparation      the game's OWN body material set again in each body slot through the engine's material call
 *                    (the "light preparation": without it the variables draw nothing; seen 2026-11-20/21)
 *   the look         the game's material variable function game.dll+0x9D7220 with material 0 (every material of the
 *                    unit): blood_color0 / blood_color1 / burn_scorch (config.h GAS_LOOK_*)
 *   back             the variables back to the body's own values, then the body material set again (a fresh copy has
 *                    the file's values: covers bodies whose slots have different ones)
 * Which body: bug_bodies.h, generated from the game files (_tools\enemy_bodies.py; 0.10.0: bug_bodies.py): 0.11.0 161
 * units (bugs 63, Illuminate 27, Automatons 72; one unnamed unit mixes Illuminate and Automaton slots: counted Illuminate).
 * An entity type is matched to a unit by its resource id (true for 25 of the mapped bugs); otherwise by the unit id
 * that UnitComponentData seems to hold at +0 (a guess: the log says, once per type, what was found), and charger_tier2 /
 * entry 1169 by hand (Veins Proof showed charger_bull's body on them). Types with no body found are left alone.
 * The Stalker's own shaders are skipped unless GAS_LOOK_STALKER (0.12.0: 1). Their materials alone have `opacity`
 * (2BBE599C; plus an unnamed 6D7E472E), 1.0 = fully visible in the files: the game lowers it at run time to cloak them.
 * The preparation sets a fresh copy of the body, so a weakened Stalker can at worst show UNcloaked until the game sets
 * its opacity again; the look cannot make one invisible. An invisible Stalker never hit by our guns is not the look.
 * 0.16.0 (the user: "work on both vanilla and terminiddies textures and meshes"): bug_bodies.h also holds the body slots of
 * installed packs' replacement models (Terminiddies: Brood Commander, Alpha Commander, Larva Container), after the vanilla
 * rows. The preparation asks the LOADED model whether it has a slot (the engine's own lookup the game's variable worker
 * 0x9D7220 uses: unit API +0x1A8 mesh count, +0x1B8 mesh i; mesh API [engine+0xE8] +0x10 material index by slot name, -1
 * none) and sets only the slots it has: vanilla, Terminiddies or any other model, never a slot the model lacks.
 * Only this machine's view changes. Build 25480438 only; the game code is compared before the first call; any
 * mismatch turns the look off for the session with one log line. Calls are made from the game-thread tick. */
#pragma once
#include "bug_bodies.h"

#define LK_BUILD "25480438"
#define LK_DESCRIPTOR 0xFD9D40u
#define LK_DESCRIPTOR_PIN "48 83 EC 08 3B 0D 02 9F 4A 02 0F 84 9B 00 00 00 4C 8B 15 41 22 49 02 45 33 C0 48 89 5C 24 10 48"
#define LK_SWAP_CALL 0x9D93D4u
#define LK_SWAP_CALL_PIN "48 8B 05 2D CF 94 02 45 33 C9 4C 8B 46 08 8B CF 41 8B 16 41 B7 01 4C 8B 50 18 41 FF 92 80 01 00 00"
#define LK_VARIABLE 0x9D7220u
#define LK_VARIABLE_PIN "40 53 57 41 56 48 83 EC 70 48 8B 05 E0 4D C6 01 48 33 C4 48 89 44 24 60 48 8B 05 C9 F0 94 02 41 8B D9 49 8B F8 45 33 F6"
#define LK_ENGINE_API 0x3326308u
#define LK_UNIT_API 0x18u
#define LK_SET_MATERIAL 0x180u
#define LK_MESH_COUNT 0x1A8u      /* 0.16.0: unit API: mesh count(unit) */
#define LK_MESH_AT 0x1B8u         /* unit API: mesh(unit, i) */
#define LK_MESH_API 0xE8u         /* [engine+0xE8]: the mesh API */
#define LK_MESH_SLOT 0x10u        /* mesh API: material index by slot name (mesh, name), -1 = the mesh has no such slot */
#define LK_MESHES 128             /* meshes asked per unit at most */
#define LK_BLOOD0 0x8B09DF61u
#define LK_BLOOD1 0x8753C2FEu
#define LK_BURN 0xCD18A390u
#define LK_LIGHT0 0x07661C1Bu   /* light0_color: the Automatons' red eyes and glows */
#define LK_LIGHT1 0x8D81F372u
#define LK_LIGHT2 0x4012B6B4u
#define LK_SSS 0x834E87BAu   /* blood_subsurface */
#define LK_SSI 0xF5C7CCD2u   /* sss_intensity (0.14.0; bugs only) */
#define LK_SHADER_STALKER_A 0x49E1B409u
#define LK_SHADER_STALKER_B 0x818CF042u
#define LK_BUGS 256
#define LK_KINDS 256
#define LK_TRIES 40               /* 0.15.0: no unit this many times (LK_RETRY s apart) before a bug is given up; until then it is tried again */
#define LK_RETRY 0.5f
#define LK_CALLS_PER_TICK 12      /* material + variable rounds per tick at most (a breach gassed at once is spread out) */

typedef void (*LkSetMaterialFn)(uint32_t unit, uint32_t slot, uint64_t material, const char* debugName);
typedef uint32_t (*LkMeshCountFn)(uint32_t unit);
typedef uint64_t (*LkMeshAtFn)(uint32_t unit, uint32_t index);
typedef int32_t (*LkMeshSlotFn)(uint64_t mesh, uint32_t slot);
typedef const uint8_t* (*LkDescriptorFn)(uint32_t entity);
typedef struct { uint32_t name, material, type; float value[4]; } LkVariable;
typedef void (*LkVariableFn)(void* unused, uint64_t unused2, const LkVariable* record, uint32_t unit);
typedef struct { uint64_t unit; uint32_t slot; uint64_t material; uint32_t shader; uint8_t faction; float own[5][3]; } LkBody;   /* 0.13.0: own[3] = blood_subsurface (bots: 0); 0.14.0: own[4] = sss_intensity (bugs only) */
typedef struct { uint64_t resource; int16_t body; } LkKind;            /* body: first row in lkBodies, -1 none found, -2 a Stalker, -3 faction off */
typedef struct { uint32_t entity; int16_t body; uint8_t shown, failed, strong, tries; float until, refresh; } LkBug;   /* strong: 0.13.0 */

static const LkBody lkBodies[BUG_BODY_COUNT] = BUG_BODIES;
static const uint64_t lkByHand[][2] = GAS_LOOK_BY_HAND;
/* per faction (0 Terminids, 1 Illuminate, 2 Automatons): the three variables, their types (2 vec3, 1 vec2), the look */
/* 0.13.0: a 4th variable, blood_subsurface (float); 0.14.0 a 5th, sss_intensity (float, bugs only): set only by the strong
 * look and put back with the rest. A name 0 is skipped (the faction's materials have no such variable). */
static const uint32_t lkNames[3][5] = { { LK_BLOOD0, LK_BLOOD1, LK_BURN, LK_SSS, LK_SSI }, { LK_BLOOD0, LK_BLOOD1, LK_BURN, LK_SSS, 0 }, { LK_LIGHT0, LK_LIGHT1, LK_LIGHT2, 0, 0 } };
static const uint32_t lkTypes[3][5] = { { 2, 2, 1, 0, 0 }, { 2, 2, 1, 0, 0 }, { 2, 2, 2, 0, 0 } };
static const int lkVarCount[3] = { 5, 5, 5 };
static const float lkLook[3][3][3] = { GAS_LOOK_TERMINIDS, GAS_LOOK_ILLUMINATE, GAS_LOOK_AUTOMATONS };
static const float lkStrong[3][5][3] = { GAS_LOOK_STRONG_TERMINIDS, GAS_LOOK_STRONG_ILLUMINATE, GAS_LOOK_STRONG_AUTOMATONS };
static const char* const lkFactionName[3] = { "Terminid", "Illuminate", "Automaton" };
static LkKind lkKinds[LK_KINDS];
static LkBug lkBugs[LK_BUGS];
static int lkKindCount, lkCount, lkOff, lkChecked, lkSaid, lkKindSaid;
static int lkStats[14];  /* shown, back, preparations, variable rounds, gone, no unit (a try), not tracked (full), types with no body, made strong,
                          * 0.15.0: hits on bugs not tracked, given up (no unit after LK_TRIES tries), entity numbers reused,
                          * 0.16.0: slots skipped (not in the loaded model), preparations that found none of our slots */
static int lkMissSaid, lkModelSaid;
static LkDescriptorFn lkDescriptorFn;     /* NULL: the game's (a test puts its own) */
static LkVariableFn lkVariableFn;
static LkSetMaterialFn lkSetMaterialFn;

static void LkReset(void)
{
    lkCount = 0; lkSaid = 0; lkMissSaid = 0; lkModelSaid = 0;
    memset(lkStats, 0, sizeof lkStats);
}

static int LkStop(HfMod* mod, const char* why)
{
    if (!lkOff) HF_API(mod)->log(mod, "look: OFF for this session: %s", why);
    lkOff = 1;
    return 1;
}

static int LkPointer(const HfApi* hf, uintptr_t at, uint64_t* value)
{
    return !hf->read(at, value, 8) && *value >= 0x10000 && (*value >> 47) == 0;
}

/* The first row of `unit` in lkBodies (rows of one unit are together), or -1. */
static int LkFirstRow(uint64_t unit)
{
    for (int i = 0; i < BUG_BODY_COUNT; i++) if (lkBodies[i].unit == unit) return i;
    return -1;
}

static int LkStalker(int row)
{
    for (int i = row; i < BUG_BODY_COUNT && lkBodies[i].unit == lkBodies[row].unit; i++)
        if (lkBodies[i].shader == LK_SHADER_STALKER_A || lkBodies[i].shader == LK_SHADER_STALKER_B) return 1;
    return 0;
}

/* The body of an entity type: its resource is the unit, or a hand match, or UnitComponentData +0 (logged once a type). */
static int LkBodyOf(HfMod* mod, uint64_t resource)
{
    const HfApi* hf = HF_API(mod);
    for (int i = 0; i < lkKindCount; i++) if (lkKinds[i].resource == resource) return lkKinds[i].body;
    uint64_t unit = resource, viaRecord = 0;
    const char* how = "its own unit";
    int row = LkFirstRow(unit);
    for (int h = 0; row < 0 && h < (int)(sizeof lkByHand / sizeof lkByHand[0]); h++)
        if (lkByHand[h][0] == resource) { unit = lkByHand[h][1]; row = LkFirstRow(unit); how = "matched by hand"; }
    if (row < 0 && hf->component_record != NULL)
    {
        uint32_t stride = 0;
        uintptr_t rec = hf->component_record("UnitComponentData", resource, &stride);
        if (rec != 0 && !hf->read(rec, &viaRecord, 8)) { unit = viaRecord; row = LkFirstRow(unit); how = "UnitComponentData +0"; }
    }
    int body = row < 0 ? -1 : !GAS_LOOK_STALKER && LkStalker(row) ? -2 : !(GAS_LOOK_FACTIONS & (1 << lkBodies[row].faction)) ? -3 : row;
    /* a type with no body is worth a log line only when it can be hurt (projectiles, effects and the like are not) */
    uint32_t hs = 0;
    int creature = body != -1 || (hf->component_record != NULL && hf->component_record("HealthComponentData", resource, &hs) != 0);
    if (body == -1 && creature) lkStats[7]++;
    if (creature && lkKindSaid < GAS_LOOK_SAY_TYPES)
    {
        lkKindSaid++;
        hf->log(mod, "look: type 0x%016llX: %s%s%s (UnitComponentData +0 reads 0x%016llX)", (unsigned long long)resource,
            body >= 0 ? (LkStalker(body) ? "Terminid Stalker" : lkFactionName[lkBodies[body].faction]) : "", body >= 0 ? ", " : "",
            body >= 0 ? how : body == -2 ? "a Stalker body, skipped (GAS_LOOK_STALKER 0)" : body == -3 ? "its faction is off (GAS_LOOK_FACTIONS)" : "no body found, left alone",
            (unsigned long long)viaRecord);
    }
    if (lkKindCount < LK_KINDS) lkKinds[lkKindCount++] = (LkKind){ resource, (int16_t)body };
    return body;
}

/* HF_ON_SPAWN: bugs with a body are tracked from birth (their type is known only here). */
static void LkSpawn(HfMod* mod, uint32_t entity, uint64_t resource)
{
    if (!GAS_LOOK || lkOff || entity == 0 || entity == 0xFFFFFFFFu) return;
    int body = LkBodyOf(mod, resource);
    if (body < 0) return;
    /* 0.15.0: a number seen before is a NEW bug (the game reuses entity numbers; one that died with no kill event stayed
     * here): it starts fresh. Until 0.14.0 only its body changed, so a new bug could inherit `failed` and never show the look. */
    for (int i = 0; i < lkCount; i++) if (lkBugs[i].entity == entity) { lkBugs[i] = (LkBug){ entity, (int16_t)body, 0, 0, 0, 0, 0, 0 }; lkStats[11]++; return; }
    if (lkCount == LK_BUGS)
    {
        int free = -1;
        for (int i = 0; i < lkCount && free < 0; i++) if (!lkBugs[i].shown && lkBugs[i].until <= 0) free = i;
        if (free < 0) { lkStats[6]++; return; }
        lkBugs[free] = lkBugs[--lkCount];
    }
    lkBugs[lkCount++] = (LkBug){ entity, (int16_t)body, 0, 0, 0, 0, 0, 0 };
}

static LkBug* LkFind(uint32_t entity)   /* 0.15.0: for the Re-Educator's diag lines */
{
    for (int i = 0; i < lkCount; i++) if (lkBugs[i].entity == entity) return &lkBugs[i];
    return NULL;
}

static void LkForget(uint32_t entity)
{
    for (int i = 0; i < lkCount; i++) if (lkBugs[i].entity == entity) { lkBugs[i] = lkBugs[--lkCount]; return; }
}

/* One of our guns weakened it: the look until `until`; `strong` (0.13.0): the strong look until the look ends. */
static void LkTouch(HfMod* mod, uint32_t entity, float until, int strong)
{
    if (!GAS_LOOK || lkOff) return;
    for (int i = 0; i < lkCount; i++)
        if (lkBugs[i].entity == entity)
        {
            if (lkBugs[i].failed && lkMissSaid < GAS_LOOK_SAY_MISS) { lkMissSaid++; HF_API(mod)->log(mod, "look: a hit on entity %u: given up earlier (no unit in %d tries)", entity, LK_TRIES); }
            if (until > lkBugs[i].until) lkBugs[i].until = until;
            if (strong && !lkBugs[i].strong) { lkBugs[i].strong = 1; lkStats[8]++; lkBugs[i].refresh = 0; }   /* shown at the next tick */
            return;
        }
    lkStats[9]++;   /* not a tracked bug: no body known for its type, a type off, or spawned before the mission start */
    if (lkMissSaid < GAS_LOOK_SAY_MISS) { lkMissSaid++; HF_API(mod)->log(mod, "look: a hit on entity %u: not a tracked bug (its type has no body, or it was not seen spawning)", entity); }
}

static int LkGameFits(HfMod* mod, uintptr_t game)
{
    const HfApi* hf = HF_API(mod);
    uint64_t engine = 0, api = 0, fn = 0;
    if (lkChecked) return !lkOff;
    lkChecked = 1;
    if (strcmp(hf->build_id(), LK_BUILD)) return !LkStop(mod, "the game build is not " LK_BUILD);
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL) return !LkStop(mod, "this HellForge cannot compare game code");
    if (!hf->code_matches(game + LK_DESCRIPTOR, LK_DESCRIPTOR_PIN)) return !LkStop(mod, "the entity descriptor lookup is not the code read on 2026-11-20");
    if (!hf->code_matches(game + LK_SWAP_CALL, LK_SWAP_CALL_PIN)) return !LkStop(mod, "the game's material swap is not the code read on 2026-11-20");
    if (!hf->code_matches(game + LK_VARIABLE, LK_VARIABLE_PIN)) return !LkStop(mod, "the game's material variable function is not the code read on 2026-11-20");
    if (!LkPointer(hf, game + LK_ENGINE_API, &engine) || !LkPointer(hf, (uintptr_t)engine + LK_UNIT_API, &api) || !LkPointer(hf, (uintptr_t)api + LK_SET_MATERIAL, &fn))
        return !LkStop(mod, "the engine's material function does not read");
    uint64_t meshApi = 0, f1 = 0, f2 = 0, f3 = 0;   /* 0.16.0 */
    if (!LkPointer(hf, (uintptr_t)api + LK_MESH_COUNT, &f1) || !LkPointer(hf, (uintptr_t)api + LK_MESH_AT, &f2)
        || !LkPointer(hf, (uintptr_t)engine + LK_MESH_API, &meshApi) || !LkPointer(hf, (uintptr_t)meshApi + LK_MESH_SLOT, &f3))
        return !LkStop(mod, "the engine's mesh functions do not read");
    hf->log(mod, "look: game code fits (descriptor +0x%X, material call +0x%X, variables +0x%X); %d body slots known", LK_DESCRIPTOR, LK_SWAP_CALL, LK_VARIABLE, BUG_BODY_COUNT);
    return 1;
}

/* The bug's unit index: 0 with *unit, 1 off, 2 gone, 3 no unit. */
static int LkUnit(HfMod* mod, LkBug* b, uintptr_t game, uint32_t* unit)
{
    const HfApi* hf = HF_API(mod);
    uint32_t owner = 0, flags = 0;
    LkDescriptorFn lookup = lkDescriptorFn != NULL ? lkDescriptorFn : (LkDescriptorFn)(game + LK_DESCRIPTOR);
    const uint8_t* d = lookup(b->entity);
    if (d == NULL) { lkStats[4]++; return 2; }
    if (hf->read((uintptr_t)d + 0x8, &owner, 4) || hf->read((uintptr_t)d + 0xC, unit, 4) || hf->read((uintptr_t)d + 0x14, &flags, 4)) return LkStop(mod, "an entity descriptor does not read");
    if (owner != b->entity || !(flags & 1))
    {
        lkStats[5]++;
        if (lkMissSaid < GAS_LOOK_SAY_MISS) { lkMissSaid++; hf->log(mod, "look: entity %u has no unit yet (descriptor names %u, flags 0x%X), try %d of %d", b->entity, owner, flags, b->tries + 1, LK_TRIES); }
        return 3;
    }
    return 0;
}

/* Sets the bug's body material(s) again (preparation, and the way back). 0.16.0: only the slots the loaded model has. */
static int LkPrepare(HfMod* mod, LkBug* b, uintptr_t game, uint32_t unit)
{
    const HfApi* hf = HF_API(mod);
    uint64_t engine = 0, api = 0, fn = 0, meshApi = 0, fc = 0, fa = 0, fs = 0;
    if (!LkPointer(hf, game + LK_ENGINE_API, &engine) || !LkPointer(hf, (uintptr_t)engine + LK_UNIT_API, &api) || !LkPointer(hf, (uintptr_t)api + LK_SET_MATERIAL, &fn))
        return LkStop(mod, "the engine's material function does not read");
    if (!LkPointer(hf, (uintptr_t)api + LK_MESH_COUNT, &fc) || !LkPointer(hf, (uintptr_t)api + LK_MESH_AT, &fa)
        || !LkPointer(hf, (uintptr_t)engine + LK_MESH_API, &meshApi) || !LkPointer(hf, (uintptr_t)meshApi + LK_MESH_SLOT, &fs))
        return LkStop(mod, "the engine's mesh functions do not read");
    LkSetMaterialFn set = lkSetMaterialFn != NULL ? lkSetMaterialFn : (LkSetMaterialFn)(uintptr_t)fn;
    LkMeshSlotFn slotOf = (LkMeshSlotFn)(uintptr_t)fs;
    uint64_t meshes[LK_MESHES];
    uint32_t nm = ((LkMeshCountFn)(uintptr_t)fc)(unit);
    if (nm > LK_MESHES) nm = LK_MESHES;
    for (uint32_t m = 0; m < nm; m++) meshes[m] = ((LkMeshAtFn)(uintptr_t)fa)(unit, m);
    int rows = 0, set_ = 0;
    for (int i = b->body; i < BUG_BODY_COUNT && lkBodies[i].unit == lkBodies[b->body].unit; i++)
    {
        int has = 0;
        rows++;
        for (uint32_t m = 0; m < nm && !has; m++) has = meshes[m] != 0 && slotOf(meshes[m], lkBodies[i].slot) != -1;
        if (!has) { lkStats[12]++; continue; }
        set(unit, lkBodies[i].slot, lkBodies[i].material, NULL);
        set_++;
    }
    if (set_ == 0) lkStats[13]++;
    if (set_ < rows && lkModelSaid < GAS_LOOK_SAY_MISS)
    {
        lkModelSaid++;
        hf->log(mod, "look: body 0x%016llX: the loaded model has %d of our %d slots (%u meshes)%s", (unsigned long long)lkBodies[b->body].unit, set_, rows, nm,
            set_ == 0 ? ": none, so only the colours are tried" : "");
    }
    lkStats[2]++;
    return 0;
}

static void LkVars(LkBug* b, uintptr_t game, uint32_t unit, int on)
{
    const LkBody* own = &lkBodies[b->body];
    int f = own->faction;
    LkVariableFn fn = lkVariableFn != NULL ? lkVariableFn : (LkVariableFn)(game + LK_VARIABLE);
    int n = on && !b->strong ? 3 : lkVarCount[f];   /* the plain look leaves blood_subsurface alone; back: all put back */
    for (int k = 0; k < n; k++)
    {
        if (lkNames[f][k] == 0) continue;
        const float* v = !on ? own->own[k] : b->strong ? lkStrong[f][k] : lkLook[f][k];
        LkVariable r = { lkNames[f][k], 0, lkTypes[f][k], { v[0], lkTypes[f][k] >= 1 ? v[1] : 0, lkTypes[f][k] == 2 ? v[2] : 0, 0 } };
        fn(NULL, 0, &r, unit);   /* material 0: every material of the unit that has the variable */
    }
    lkStats[3]++;
}

static void LkTick(HfMod* mod, float dt, float t, int inMission)
{
    if (!GAS_LOOK || lkOff || !inMission || lkCount == 0) return;
    const HfApi* hf = HF_API(mod);
    uintptr_t game = 0;
    int calls = 0;
    for (int i = 0; i < lkCount && calls < LK_CALLS_PER_TICK; )
    {
        LkBug* b = &lkBugs[i];
        int want = b->until > t;
        if (b->failed || (want == b->shown && !(want && t >= b->refresh))) { i++; continue; }
        if (game == 0)
        {
            game = hf->module_base("game.dll", NULL);
            if (game == 0) { LkStop(mod, "game.dll is not loaded"); return; }
            if (!LkGameFits(mod, game)) return;
        }
        uint32_t unit = 0;
        int did = LkUnit(mod, b, game, &unit);
        if (did == 1) return;
        if (did == 2) { lkBugs[i] = lkBugs[--lkCount]; continue; }
        if (did == 3)   /* 0.15.0: tried again LK_RETRY s later, given up only after LK_TRIES (until 0.14.0: at once, for good) */
        {
            if (++b->tries >= LK_TRIES) { b->failed = 1; lkStats[10]++; } else b->refresh = t + LK_RETRY;
            calls++; i++; continue;
        }
        b->tries = 0;
        calls++;
        int say = lkSaid < GAS_LOOK_SAY;
        if (want && !b->shown)
        {
            if (say) { lkSaid++; hf->log(mod, "look: on for entity %u (%s, unit %u, body 0x%016llX, prepared, then the %s look)", b->entity, LkStalker(b->body) ? "Terminid Stalker" : lkFactionName[lkBodies[b->body].faction], unit, (unsigned long long)lkBodies[b->body].unit, b->strong ? "STRONG" : "plain"); }
            if (LkPrepare(mod, b, game, unit)) return;
            LkVars(b, game, unit, 1);
            b->shown = 1; lkStats[0]++;
        }
        else if (want) LkVars(b, game, unit, 1);   /* kept up, should the game set its own */
        else
        {
            if (say) { lkSaid++; hf->log(mod, "look: back for entity %u", b->entity); }
            LkVars(b, game, unit, 0);
            if (LkPrepare(mod, b, game, unit)) return;
            b->shown = 0; b->until = 0; b->strong = 0; lkStats[1]++;
        }
        b->refresh = t + GAS_LOOK_REFRESH;
        i++;
    }
    (void)dt;
}
