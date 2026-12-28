/* 0.3.0: the six shells on the BoomStick's sides follow its spare shells, one by one (user 12-22).
 *
 * Rule: min(6, spare) shells are shown, so the last six spare shells vanish one at a time, front ones first, right then
 * left. Our unit has a node per side shell (names in bs_nodes.h, made by build_boomstick.py); a hidden shell's node is
 * shrunk to nothing with the engine call the game's own reload uses for its chamber shells (game.dll+0x102BDD0:
 * EngineApi+0x18 -> +0x6D0 has node, +0x6D8 node index, +0x58 set local scale).
 * The spare count is read (never written) from the game's rounds table: [game.dll+0x3326CF0], map at +0x28, rows of 20
 * bytes at +0x58, the spare count first (seen at game.dll+0x743D51).
 * Only entities that spawned as OUR weapon are looked at. Another game build: everything here stays off, all six show.
 *
 * 0.3.8: the display on the left shoulder counts the LOADED shells (Cookie 12-28: "its a display , its meant to work").
 * Same row: +4 says which feed is in use, 0 -> the count at +8, 1 -> at +12: the game's own rule (game.dll+0x742B14).
 * All of them are network fields of the game (its list at game.dll+0x77BB81), so a teammate's gun counts too.
 * Seven nodes: the fixed 0, then 2 / 1 / 0, two shells, and "--". The unit itself comes with "02" lit (armory pictures);
 * a count that does not read, or is not 0..2, shows "--" and no shells, and says so in the log: never an old number. */
#ifndef BS_SIDE_SHELLS_H
#define BS_SIDE_SHELLS_H
#include <stddef.h>
#include <math.h>
#include "bs_nodes.h"

#define SS_BUILD "25480438"
#define SS_ENGINE 0x3326308u
#define SS_ROUNDS 0x3326CF0u
#define SS_SCALE_FN 0x102BDD0u     /* the game's node-scale helper: proof that the three engine calls are where we think */
#define SS_SCALE_FN_PIN "40 53 57 41 56 48 83 EC 60 0F 29 74 24 50"
#define SS_SCALE_CALLS 0x102BE03u
#define SS_SCALE_CALLS_PIN "48 8B 48 18 48 8B 81 D8 06 00 00 8B CB FF D0"
#define SS_SCALE_SET 0x102BE32u
#define SS_SCALE_SET_PIN "4C 8B 49 18 8B CB 41 FF 51 58"
#define SS_COUNT_READ 0x743D51u
#define SS_COUNT_READ_PIN "4C 8B 0D 98 2F BE 02 41 8B CE 45 8B 41 30 45 8B 51 38"
#define SS_COUNT_ROW 0x743DA4u
#define SS_COUNT_ROW_PIN "49 8B 41 58 4B 8D 0C 80 48 63 54 88 04"
#define SS_LOADED 0x742B14u        /* the game's own count of loaded rounds: row +4 picks +8 or +12 */
#define SS_LOADED_PIN "48 8D 14 89 49 8B 4A 58 44 8B 44 91 04 45 85 C0 74 17 41 83 F8 01 75 3C 8B 6C 91 0C"
#define SS_LOADED_FIRST 0x742B3Du
#define SS_LOADED_FIRST_PIN "8B 6C 91 08 EB 25"
#define SS_WAIT 30                 /* looks (about a second) a new gun may have no row before the display says "--"; one that was read: 3 */
#define SS_HAND_SHELL 0x9F94A812u  /* the shell in the Helldiver's hand: the reload shows it by itself; at rest it is hidden */
#define SS_MAX 32

typedef uint8_t (*SsHasNode)(uint32_t unit, uint32_t name);
typedef uint32_t (*SsNodeIndex)(uint32_t unit, uint32_t name);
typedef void (*SsSetScale)(uint32_t unit, uint32_t node, const float* scale);
typedef uint8_t* (*SsDescriptor)(uint32_t entity);
typedef struct SsGun { uint32_t entity, unit; int shown, misses, again, disp, blind, dispAgain; } SsGun;
typedef struct SsRow { int32_t spare, feed, loaded[2]; } SsRow;

static const uint32_t kSideShell[BS_SIDE_SHELLS] = BS_SIDE_SHELL_NODES;
static SsGun ssGuns[SS_MAX];
static const uint32_t kDisplay[BS_DISPLAY_PARTS] = BS_DISPLAY_NODES;      /* tens, two, one, zero, shell a, shell b, unread */
static int ssCount, ssState, ssLines, ssDispLines, ssTick, ssDisplayOk;
static uintptr_t ssGame;
static SsDescriptor ssDescriptor;
static HfFn_UnitFromHandle ssUnitOf;

static int SsRead(const HfApi* hf, uintptr_t at, void* out, size_t n) { return at >= 0x10000 && hf->read(at, out, n) == 0; }

static int SsReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (ssState) return ssState > 0;
    ssState = -1;
    const char* why = NULL;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL || hf->build_id == NULL || hf->module_base == NULL) why = "this HellForge is too old";
    else if (strcmp(hf->build_id(), SS_BUILD) != 0) why = "another game build";
    else if ((ssGame = hf->module_base("game.dll", NULL)) == 0) why = "game.dll not found";
    else if (!hf->code_matches(ssGame + SS_SCALE_FN, SS_SCALE_FN_PIN) || !hf->code_matches(ssGame + SS_SCALE_CALLS, SS_SCALE_CALLS_PIN) ||
             !hf->code_matches(ssGame + SS_SCALE_SET, SS_SCALE_SET_PIN)) why = "the game's node-scale code is not the known one";
    else if (!hf->code_matches(ssGame + SS_COUNT_READ, SS_COUNT_READ_PIN) || !hf->code_matches(ssGame + SS_COUNT_ROW, SS_COUNT_ROW_PIN)) why = "the game's rounds table is not the known one";
    else if ((ssDescriptor = (SsDescriptor)hf_fn_EntityDescriptor(mod)) == NULL) why = "no entity lookup";
    else if ((ssUnitOf = hf_fn_UnitFromHandle(mod)) == NULL) why = "no unit lookup";
    else ssState = 1;
    ssDisplayOk = ssState > 0 && hf->code_matches(ssGame + SS_LOADED, SS_LOADED_PIN) && hf->code_matches(ssGame + SS_LOADED_FIRST, SS_LOADED_FIRST_PIN);
    if (why != NULL) hf->log(mod, "side shells: OFF for this session (%s): all six stay on the gun", why);
    else hf->log(mod, "side shells: the game's code fits (5 checks): %d shells follow the spare shells", BS_SIDE_SHELLS);
    if (why != NULL) hf->log(mod, "display: OFF for this session (%s): it cannot be switched and stays as the model has it, \"02\"", why);
    else if (!ssDisplayOk) hf->log(mod, "display: the game's count of loaded shells is not the known one: it shows \"--\"");
    else hf->log(mod, "display: the game's code fits (2 checks): it shows the loaded shells");
    return ssState > 0;
}

/* The rounds row of a gun: 1 with *row; 0 the game has none for it (yet). */
static int SsRounds(const HfApi* hf, uint32_t entity, SsRow* row)
{
    struct { uint64_t buckets; uint32_t size, empty, multiplier; } map;
    uint64_t manager = 0, rows = 0;
    if (!SsRead(hf, ssGame + SS_ROUNDS, &manager, 8) || !SsRead(hf, (uintptr_t)manager + 0x28, &map, 20) || !SsRead(hf, (uintptr_t)manager + 0x58, &rows, 8)) return 0;
    if (map.size == 0 || map.size > (1u << 20) || (map.size & (map.size - 1)) != 0 || map.buckets < 0x10000 || rows < 0x10000 || entity == map.empty) return 0;
    for (uint32_t i = 0; i < map.size && i < 512; i++)
    {
        uint32_t pair[2];
        if (!SsRead(hf, (uintptr_t)map.buckets + 8u * (size_t)((i + map.multiplier * entity) & (map.size - 1)), pair, 8)) return 0;
        if (pair[0] == map.empty) return 0;
        if (pair[0] != entity) continue;
        return pair[1] < (1u << 20) && SsRead(hf, (uintptr_t)rows + 0x14u * (size_t)pair[1], row, sizeof *row) && row->spare >= 0 && row->spare < 10000;
    }
    return 0;
}

/* The gun's unit handle, when the entity still exists and its unit is alive; else 0. */
static uint32_t SsUnit(const HfApi* hf, uint32_t entity)
{
    uint8_t* d = ssDescriptor(entity);
    uint32_t e = 0, ref = 0, back = 0;
    if (d == NULL || !SsRead(hf, (uintptr_t)d + 0x8, &e, 4) || e != entity || !SsRead(hf, (uintptr_t)d + 0xC, &ref, 4) || ref == 0 || ref == 0xFFFFFFFFu) return 0;
    void* u = ssUnitOf(ref);
    if (u == NULL || !SsRead(hf, (uintptr_t)u + 0x8, &back, 4) || back != ref) return 0;
    return ref;
}

/* What the display shows for a row: 2, 1, 0, or -1 = it does not read. */
static int SsLoaded(const SsRow* row)
{
    if (!ssDisplayOk || (row->feed != 0 && row->feed != 1)) return -1;
    int n = row->loaded[row->feed];
    return n >= 0 && n <= 2 ? n : -1;
}

/* Nodes by name on a live unit; -1 when the engine's table does not read, else how many were set. */
static int SsScaleMask(const HfApi* hf, uint32_t unit, const uint32_t* names, int n, uint32_t mask)
{
    uint64_t engine = 0, table = 0, has = 0, index = 0, set = 0;
    if (!SsRead(hf, ssGame + SS_ENGINE, &engine, 8) || !SsRead(hf, (uintptr_t)engine + 0x18, &table, 8) || !SsRead(hf, (uintptr_t)table + 0x6D0, &has, 8) ||
        !SsRead(hf, (uintptr_t)table + 0x6D8, &index, 8) || !SsRead(hf, (uintptr_t)table + 0x58, &set, 8) || has < 0x10000 || index < 0x10000 || set < 0x10000) return -1;
    int done = 0;
    for (int i = 0; i < n; i++)
    {
        if (!((SsHasNode)(uintptr_t)has)(unit, names[i])) continue;
        float s = mask >> i & 1u ? 1.0f : 0.0f, v[3] = {s, s, s};
        ((SsSetScale)(uintptr_t)set)(unit, ((SsNodeIndex)(uintptr_t)index)(unit, names[i]), v);
        done++;
    }
    return done;
}

/* names[0] goes first, so with `shown` left the ones from n - shown on stay */
static int SsScale(const HfApi* hf, uint32_t unit, const uint32_t* names, int n, int shown)
{
    return SsScaleMask(hf, unit, names, n, ((1u << n) - 1u) & ~((1u << (n - shown)) - 1u));
}

/* loaded: 2, 1, 0; -1 "--" */
static int SsDisplay(HfMod* mod, SsGun* g, uint32_t unit, int loaded)
{
    static const uint32_t part[4] = {1u << 6, 1u << 0 | 1u << 3, 1u << 0 | 1u << 2 | 1u << 4, 1u << 0 | 1u << 1 | 1u << 4 | 1u << 5};
    const HfApi* hf = HF_API(mod);
    if (loaded == g->disp && ++g->dispAgain < 8) return 1;      /* set again every 16 frames: a unit the game put back must not show an old number */
    g->dispAgain = 0;
    int set = SsScaleMask(hf, unit, kDisplay, BS_DISPLAY_PARTS, part[loaded + 1]);
    if (set < 0) return 0;
    if (loaded != g->disp && ssDispLines++ < 60)
    {
        if (loaded < 0) hf->log(mod, "display: gun %u: its loaded shells do not read: \"--\" (%d nodes set)", g->entity, set);
        else hf->log(mod, "display: gun %u has %d loaded: \"0%d\", %d shell(s) lit (%d nodes set)", g->entity, loaded, loaded, loaded, set);
    }
    g->disp = loaded;
    return 1;
}

static void SsTrack(HfMod* mod, uint32_t entity)
{
    if (entity == 0 || entity == 0xFFFFFFFFu) return;
    for (int i = 0; i < ssCount; i++) if (ssGuns[i].entity == entity) { ssGuns[i] = (SsGun){entity, 0, -1, 0, 0, -2, 0, 0}; return; }
    if (ssCount == SS_MAX) { memmove(&ssGuns[0], &ssGuns[1], sizeof ssGuns[0] * (SS_MAX - 1)); ssCount--; }
    ssGuns[ssCount++] = (SsGun){entity, 0, -1, 0, 0, -2, 0, 0};
    if (ssLines++ < 40) HF_API(mod)->log(mod, "side shells: a BoomStick spawned (entity %u), %d watched", entity, ssCount);
}

static void SsUpdate(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (ssCount == 0 || ++ssTick % 2 != 0 || !SsReady(mod)) return;
    for (int i = 0; i < ssCount; i++)
    {
        SsGun* g = &ssGuns[i];
        SsRow row;
        uint32_t unit = SsUnit(hf, g->entity);
        if (unit == 0)                                      /* not built yet, or gone: forget it after a while */
        {
            if (++g->misses > 1800) { ssGuns[i--] = ssGuns[--ssCount]; }
            continue;
        }
        g->misses = 0;
        if (unit != g->unit)
        {
            const uint32_t hand = SS_HAND_SHELL;
            g->unit = unit; g->shown = -1; g->disp = -2; g->blind = 0;
            SsScale(hf, unit, &hand, 1, 0);
        }
        int read = SsRounds(hf, g->entity, &row), loaded = read ? SsLoaded(&row) : -1;
        g->blind = loaded < 0 ? g->blind + 1 : 0;
        if ((loaded >= 0 || g->blind > (g->disp == -2 ? SS_WAIT : 3)) && !SsDisplay(mod, g, unit, loaded)) { ssState = -1; hf->log(mod, "side shells and display: OFF, the engine's table does not read"); return; }
        if (!read) continue;
        int spare = row.spare, shown = spare < BS_SIDE_SHELLS ? spare : BS_SIDE_SHELLS;
        if (shown == g->shown && ++g->again < 120) continue;       /* set again now and then: cheap, and heals a unit the game rebuilt */
        g->again = 0;
        int set = SsScale(hf, unit, kSideShell, BS_SIDE_SHELLS, shown);
        if (set < 0) { ssState = -1; hf->log(mod, "side shells: OFF, the engine's table does not read"); return; }
        if (shown != g->shown && ssLines++ < 40)
            hf->log(mod, "side shells: gun %u has %d spare shells: %d of %d shown (%d nodes set)", g->entity, spare, shown, BS_SIDE_SHELLS, set);
        g->shown = shown;
    }
}
#endif
