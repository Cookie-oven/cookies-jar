/* FLK-28 belt pack: drives the ammo counter on its back (2026-11-20; v2 2026-11-21: same behaviour and log, less work).
 *
 * Why: the pack's counter is a cam on the bone `ammo_indicator`, turned by the pack's own animation (33483866bca846ab,
 * layer 3 of state machine 056de1c5e21e723e, a state whose clip position comes from the animation variable
 * `ammo_indicator`, default 0 = belt full). The game never sets that variable: its hash is nowhere in game.dll, and the
 * belt component (DepositComponent, code 0x87F000..0x885000) only knows three displays: up to 20 nodes it scales to 0
 * one per round (record +0x2C), a material variable `progress_bar` / `rounds_remaining` / `ammo_capacity` (record +0x90,
 * +0x94) and animation events (+0x70, +0x78, +0x7C). So the counter stayed on "full" (user, 2026-11-20: the shells do
 * not disappear). This sets the variable from the belt's rounds, the way the game sets animation variables itself.
 *
 * How (read from game.dll build 25480438, offsets are rvas):
 *   belt rounds     the belt manager [game + 0x33265E8]: entity map {+0x20 buckets of {u32 entity, u32 index}, +0x28
 *                   size (a power of two), +0x2C the empty key, +0x30 multiplier; probe (i + entity * multiplier) & (size
 *                   - 1)}, rounds = u32 at [+0x50] + 8 * index. All of it as the game's own 0x880900 reads it; read here
 *                   through hf->read only, nothing is called.
 *   entity -> unit  the game's descriptor lookup 0xFD9D40 (as HellForge's and our Veins Proof's: +0x8 the entity, +0xC
 *                   the unit index, +0x14 bit 0 set).
 *   the variable    the engine's unit table [[game + 0x3326308] + 0x18]: +0x340 has a state machine (unit), +0x3B8 has
 *                   the variable (unit, name), +0x3B0 its index (unit, name), +0x3D0 set (unit, index, float). The same
 *                   four calls, in this order, as the game's own setter 0x808AD0.
 *
 * Cost (v2): game.dll's base and the four engine functions are looked up once a session (they are fixed once the engine
 * runs); the belt table's header is read once a look (every 0.1 s) for all packs, as one read; per pack a look is the
 * descriptor lookup plus about three reads. The four engine calls run only when the rounds changed, and every 2 s as a
 * refresh (as in v1, and as the game's own setter does it: it resolves the variable on every set).
 *
 * Safety: this build only; every piece of game code named above is compared with the bytes read on 2026-11-20 before the
 * first call; every pointer is read through hf->read; the descriptor must name the entity asked for. Any mismatch turns
 * the counter off for the session (the log says why) and leaves the pack as it was: full shells, nothing else changes.
 *
 * NOT YET KNOWN (first play decides): whether the variable is the clip's time in seconds or a 0..1 share of it. The clip
 * is 30 frames (about 1 s), so both read FLAK_COUNTER_SPAN (config.h) almost alike. If the shells barely move, the unit
 * is something else (frames?): read the `counter:` lines in the mod's log. */
#ifndef FLAK_PACK_COUNTER_H
#define FLAK_PACK_COUNTER_H

#define PC_BUILD "25480438"
#define PC_DESCRIPTOR 0xFD9D40u
#define PC_DESCRIPTOR_PIN "48 83 EC 08 3B 0D 02 9F 4A 02 0F 84 9B 00 00 00 4C 8B 15 41 22 49 02 45 33 C0 48 89 5C 24 10 48"
#define PC_BELT_FN 0x880900u        /* the game's "belt percent": names the manager and the invalid-entity constant */
#define PC_BELT_FN_PIN "48 89 5C 24 10 57 48 83 EC 20 3B 15 10 33 C0 02 48 8B 1D D1 5C AA 02 75 07 B8 FF FF FF FF"
#define PC_BELT_PROBE 0x880950u     /* its map probe */
#define PC_BELT_PROBE_PIN "8B C6 46 8D 04 11 4C 23 C0 43 8B 04 C3 3B C7 74 3D 3B C2 74 3D FF C1 41 3B C9 72 E4"
#define PC_BELT_ROUNDS 0x8809A9u    /* its read of the rounds */
#define PC_BELT_ROUNDS_PIN "48 8B 43 50 0F 57 C0 48 8B 5C 24 38 0F 57 C9 F3 48 0F 2A CA 8B 0C F8"
#define PC_HAS_MACHINE 0x569D5Au
#define PC_HAS_MACHINE_PIN "48 8B 81 40 03 00 00 41 8B CC FF D0 85 C0"
#define PC_HAS_VARIABLE 0x808B5Fu
#define PC_HAS_VARIABLE_PIN "4C 8B 82 B8 03 00 00 8B D7 8B 49 0C 41 FF D0"
#define PC_FIND_VARIABLE 0x808BD9u
#define PC_FIND_VARIABLE_PIN "4C 8B 81 B0 03 00 00"
#define PC_SET_VARIABLE 0x808BEAu
#define PC_SET_VARIABLE_PIN "48 8B 0D 17 D7 B1 02 0F 28 D6 8B D0 4C 8B 49 18 48 8B 4E 60 4C 8B 04 E9 41 8B 48 0C 41 FF 91 D0 03 00 00"
#define PC_ENGINE_API 0x3326308u
#define PC_BELTS 0x33265E8u
#define PC_INVALID_ENTITY 0x3483C20u
#define PC_VARIABLE 0x38F32E97u     /* "ammo_indicator" */
#define PC_MAX 16
#define PC_PERIOD 0.1f              /* seconds between looks */
#define PC_REFRESH 20               /* looks after which an unchanged value is set again (2 s) */
#define PC_SAY 10

typedef const uint8_t* (*PcDescriptorFn)(uint32_t entity);
typedef int (*PcUnitFn)(uint32_t unit);
typedef int (*PcNameFn)(uint32_t unit, uint32_t name);
typedef uint32_t (*PcFindFn)(uint32_t unit, uint32_t name);
typedef void (*PcSetFn)(uint32_t unit, uint32_t index, float value);   /* the float travels in xmm2, as in the game's call */

/* The belt manager from +0x20 to +0x58, read in one go. */
typedef struct
{
    uint64_t buckets;               /* +0x20 {u32 entity, u32 index} */
    uint32_t size, empty, multiplier, _34;
    uint8_t _38[0x18];
    uint64_t amounts;               /* +0x50 {u32 rounds, u32 ?} per index */
} PcBeltHead;

typedef struct { uint32_t entity, rounds; uint8_t set, age, noted; } PcPack;
static PcPack pcPacks[PC_MAX];
static int pcCount, pcOff, pcChecked, pcSaid, pcSpawnSaid;
static float pcSince;
static uintptr_t pcGame;                       /* game.dll, once found */
static PcUnitFn pcHasMachine;                  /* the engine's, once checked (PcGameFits) */
static PcNameFn pcHasVariable;
static PcFindFn pcFind;
static PcSetFn pcSet;
static unsigned pcSets, pcGone, pcSkip[5];   /* skips: no unit yet, not in the belt table, no state machine, no variable, no index */

static int PcStop(HfMod* mod, const char* why)
{
    if (!pcOff) HF_API(mod)->log(mod, "counter OFF for this session: %s. The pack keeps showing a full belt; nothing else changes.", why);
    pcOff = 1;
    return 1;
}

static int PcPointer(const HfApi* hf, uintptr_t at, uint64_t* value)
{
    return !hf->read(at, value, 8) && *value >= 0x10000 && (*value >> 47) == 0;
}
static int PcValid(uint64_t p) { return p >= 0x10000 && (p >> 47) == 0; }

/* The game is the build, and holds the code, this was written against: 1 yes. Asked once a session; on yes the four
 * engine functions are kept. */
static int PcGameFits(HfMod* mod, uintptr_t game)
{
    const HfApi* hf = HF_API(mod);
    static const struct { uint32_t at; const char* pin; const char* what; } pins[] = {
        {PC_DESCRIPTOR, PC_DESCRIPTOR_PIN, "the entity descriptor lookup"}, {PC_BELT_FN, PC_BELT_FN_PIN, "the belt lookup"},
        {PC_BELT_PROBE, PC_BELT_PROBE_PIN, "the belt map probe"}, {PC_BELT_ROUNDS, PC_BELT_ROUNDS_PIN, "the belt's rounds read"},
        {PC_HAS_MACHINE, PC_HAS_MACHINE_PIN, "the state machine check"}, {PC_HAS_VARIABLE, PC_HAS_VARIABLE_PIN, "the variable check"},
        {PC_FIND_VARIABLE, PC_FIND_VARIABLE_PIN, "the variable lookup"}, {PC_SET_VARIABLE, PC_SET_VARIABLE_PIN, "the variable set"}};
    uint64_t engine = 0, units = 0, belts = 0, fn[4] = {0, 0, 0, 0};
    if (pcChecked) return !pcOff;
    pcChecked = 1;
    if (strcmp(hf->build_id(), PC_BUILD)) return !PcStop(mod, "the game build is not " PC_BUILD);
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL) return !PcStop(mod, "this HellForge cannot compare game code (code_matches)");
    for (unsigned i = 0; i < sizeof pins / sizeof pins[0]; i++)
        if (!hf->code_matches(game + pins[i].at, pins[i].pin))
        {
            hf->log(mod, "counter: %s at game.dll+0x%X is not the code read on 2026-11-20", pins[i].what, pins[i].at);
            return !PcStop(mod, "game code differs");
        }
    if (!PcPointer(hf, game + PC_ENGINE_API, &engine) || !PcPointer(hf, (uintptr_t)engine + 0x18, &units)) return !PcStop(mod, "the engine's unit table does not read");
    if (!PcPointer(hf, (uintptr_t)units + 0x340, &fn[0]) || !PcPointer(hf, (uintptr_t)units + 0x3B8, &fn[1]) || !PcPointer(hf, (uintptr_t)units + 0x3B0, &fn[2]) ||
        !PcPointer(hf, (uintptr_t)units + 0x3D0, &fn[3]))
        return !PcStop(mod, "an engine animation function does not read");
    if (!PcPointer(hf, game + PC_BELTS, &belts)) return !PcStop(mod, "the belt manager does not read");
    pcHasMachine = (PcUnitFn)(uintptr_t)fn[0]; pcHasVariable = (PcNameFn)(uintptr_t)fn[1]; pcFind = (PcFindFn)(uintptr_t)fn[2]; pcSet = (PcSetFn)(uintptr_t)fn[3];
    hf->log(mod, "counter: game code fits (8 pins); the belt pack's `ammo_indicator` follows its rounds, span %.2f", (double)FLAK_COUNTER_SPAN);
    return 1;
}

/* The belt table's header and the invalid-entity id, once a look. 0 read, 1 the table is empty, 2 it does not read. */
static int PcBeltTable(const HfApi* hf, uintptr_t game, PcBeltHead* t, uint32_t* invalid)
{
    uint64_t belts = 0;
    if (!PcPointer(hf, game + PC_BELTS, &belts) || hf->read(game + PC_INVALID_ENTITY, invalid, 4) || hf->read((uintptr_t)belts + 0x20, t, sizeof *t)) return 2;
    if (t->size == 0) return 1;
    if (t->size > (1u << 20) || (t->size & (t->size - 1)) != 0 || !PcValid(t->buckets) || !PcValid(t->amounts)) return 2;
    return 0;
}

/* The rounds in an entity's belt, from a header PcBeltTable read. 0 with *rounds, 1 it has no belt (yet), 2 the table
 * does not read. */
static int PcRounds(const HfApi* hf, const PcBeltHead* t, uint32_t invalid, uint32_t entity, uint32_t* rounds)
{
    uint32_t pair[2] = {0, 0}, index = 0xFFFFFFFFu, start = t->multiplier * entity;
    if (entity == invalid) return 1;
    for (uint32_t i = 0; i < t->size && i < 512; i++)
    {
        uint32_t slot = (i + start) & (t->size - 1);
        if (hf->read((uintptr_t)t->buckets + 8ull * slot, pair, 8)) return 2;
        if (pair[0] == entity) { index = pair[1]; break; }
        if (pair[0] == t->empty) return 1;
    }
    if (index == 0xFFFFFFFFu) return 1;
    if (index >= (1u << 20)) return 2;
    return hf->read((uintptr_t)t->amounts + 8ull * index, rounds, 4) ? 2 : 0;
}

static void FsBeltLate(HfMod* mod);   /* feed_swap.h: belt swap retry (11-28) */
/* A belt pack of ours spawned: watch it. */
static void PcTrack(HfMod* mod, uint32_t entity)
{
    FsBeltLate(mod);
    if (!FLAK_COUNTER || entity == 0 || entity == 0xFFFFFFFFu) return;
    for (int i = 0; i < pcCount; i++) if (pcPacks[i].entity == entity) return;
    if (pcCount == PC_MAX) { memmove(&pcPacks[0], &pcPacks[1], sizeof pcPacks[0] * (PC_MAX - 1)); pcCount--; }   /* the oldest goes */
    pcPacks[pcCount++] = (PcPack){entity, 0, 0, 0, 0};
    if (pcSpawnSaid++ < 6) HF_API(mod)->log(mod, "counter: a belt pack spawned (entity %u); %d watched", entity, pcCount);
}

static void PcNote(HfMod* mod, PcPack* p, int why, const char* text)
{
    pcSkip[why]++;
    if (!(p->noted & (1u << why))) { p->noted |= (uint8_t)(1u << why); HF_API(mod)->log(mod, "counter: entity %u: %s", p->entity, text); }
}

/* Every game update, on the game thread. */
static void PcTick(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod);
    PcBeltHead table;
    uint32_t invalid = 0;
    if (!FLAK_COUNTER || pcOff || pcCount == 0) return;
    pcSince += dt;
    if (pcSince < PC_PERIOD) return;
    pcSince = 0;
    if (pcGame == 0 && (pcGame = hf->module_base("game.dll", NULL)) == 0) return;
    if (!PcGameFits(mod, pcGame)) return;
    int tab = PcBeltTable(hf, pcGame, &table, &invalid);
    if (tab == 2) { PcStop(mod, "the belt table does not read"); return; }

    for (int i = 0; i < pcCount;)
    {
        PcPack* p = &pcPacks[i];
        uint32_t d[4] = {0, 0, 0, 0}, rounds = 0;   /* descriptor +0x8 entity, +0xC unit, +0x10, +0x14 flags */
        const uint8_t* descriptor = ((PcDescriptorFn)(pcGame + PC_DESCRIPTOR))(p->entity);
        if (descriptor == NULL) { pcGone++; pcPacks[i] = pcPacks[--pcCount]; continue; }   /* the entity is gone */
        i++;
        if (hf->read((uintptr_t)descriptor + 0x8, d, sizeof d)) { PcStop(mod, "an entity descriptor does not read"); return; }
        uint32_t unit = d[1];
        if (d[0] != p->entity || !(d[3] & 1) || unit == 0) { PcNote(mod, p, 0, "no unit yet"); continue; }
        int got = tab == 1 ? 1 : PcRounds(hf, &table, invalid, p->entity, &rounds);
        if (got == 2) { PcStop(mod, "the belt table does not read"); return; }
        if (got == 1) { PcNote(mod, p, 1, "not in the belt table (yet)"); continue; }
        if (p->set && p->rounds == rounds && ++p->age < PC_REFRESH) continue;

        float left = (float)rounds / (float)FLAK_BELT;
        if (left > 1.0f) left = 1.0f;
        float value = (1.0f - left) * FLAK_COUNTER_SPAN;
        if (!pcHasMachine(unit)) { PcNote(mod, p, 2, "its unit has no animation state machine"); continue; }
        if (!pcHasVariable(unit, PC_VARIABLE)) { PcNote(mod, p, 3, "its state machine has no `ammo_indicator` variable"); continue; }
        uint32_t index = pcFind(unit, PC_VARIABLE);
        if (index == 0xFFFFFFFFu) { PcNote(mod, p, 4, "the variable has no index"); continue; }
        int say = pcSaid < PC_SAY && (!p->set || p->rounds != rounds);
        /* before the call, so the log names the step should the game stop in it */
        if (say) { pcSaid++; hf->log(mod, "counter: entity %u, unit %u, %u of %u rounds -> variable %u = %.3f", p->entity, unit, rounds, (unsigned)FLAK_BELT, index, (double)value); }
        pcSet(unit, index, value);
        if (say) hf->log(mod, "counter: the call returned (entity %u)", p->entity);
        p->rounds = rounds; p->set = 1; p->age = 0;
        pcSets++;
    }
}

static void PcMissionEnd(HfMod* mod)
{
    if (!FLAK_COUNTER) return;
    HF_API(mod)->log(mod, "counter, mission end: %u sets, %d pack(s) still watched, %u gone; skips: %u no unit, %u no belt, %u no state machine, %u no variable, %u no index%s",
        pcSets, pcCount, pcGone, pcSkip[0], pcSkip[1], pcSkip[2], pcSkip[3], pcSkip[4], pcOff ? "; OFF" : "");
    pcSets = 0; pcGone = 0; pcSaid = 0; pcSpawnSaid = 0; memset(pcSkip, 0, sizeof pcSkip);
}

#endif
