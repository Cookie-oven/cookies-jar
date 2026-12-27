/* P-3 Triumvir: every chamber shows what is in it, a live round, a fired case or nothing (user 12-23).
 *
 * Our gun has two joints per chamber, rv_live_N (the whole round) and rv_used_N (its fired case), and three more for the way
 * out: rv_shed_N, the same cases on the bones the open clip throws. Those hang on the crane, not on the turning drum, so the
 * cases fall the same way wherever the drum stands: when it swings out, each case changes from its chamber to the throw bone
 * that sits in the same spot (chamber N, counter r -> bone N + r). What does not belong there is shrunk to nothing, with the call the game's own reload uses for casings.
 * Which chamber: a shot turns the game's drum counter (animation variable 0xF1EC0A57 = chamber / 3) back by one, so the
 * i-th round still to come sits in the chamber that will be under the hammer after i more shots: counter r - i.
 * Counter 0, 2, 1 has chamber 1, 2, 3 on top. With `loaded` rounds left the first `loaded` of those are live.
 * The rest are fired, until the open clip has thrown the cases: it leaves them over 2 m from the drum while the gun is
 * open. From then on those chambers are empty, until a round goes in.
 * While the gun is open the hand also turns the drum (joint rv_roll) so that the next empty chamber faces it: it always
 * loads at the same place.
 * Everything is read, nothing in the game is written but our own ten joints, on our own gun only.
 * The round in the hand (rv_hand) is only seen while a reload of ours holds one: the reload script (round_reload.h) reports every frame it runs, on every PC, for
 * every player's gun. A reload broken off left it in the air (0.3.9): the game's "reload done" had no way out of that round's own animation layer, it goes to
 * the gun the player holds THEN (after a switch the next one), and we gave the round its size back when the drum shut.
 * Another game build, or code that does not fit: OFF, all rounds look live. */
#ifndef RV_SPENT_ROUNDS_H
#define RV_SPENT_ROUNDS_H
#include <stddef.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
#include "hellforge_functions.h"
#include "rv_nodes.h"

#define SR_BUILD "25480438"
#define SR_ENGINE 0x3326308u
#define SR_ROUNDS 0x3326CF0u
#define SR_DRUM 0xF1EC0A57u
#define SR_SCALE_CALLS 0x102BE03u
#define SR_SCALE_CALLS_PIN "48 8B 48 18 48 8B 81 D8 06 00 00 8B CB FF D0"
#define SR_SCALE_SET 0x102BE32u
#define SR_SCALE_SET_PIN "4C 8B 49 18 8B CB 41 FF 51 58"
#define SR_DRUM_HAS 0x11BFE6Au     /* the game's own drum counter code: has the variable, its index, its value */
#define SR_DRUM_HAS_PIN "4C 8B 80 B8 03 00 00 41 FF D0 85 C0"
#define SR_DRUM_INDEX 0x11BFEA1u
#define SR_DRUM_INDEX_PIN "48 8B 81 B0 03 00 00 8B CF FF D0"
#define SR_DRUM_VALUE 0x11BFEBBu
#define SR_DRUM_VALUE_PIN "4C 8B 82 C0 03 00 00 8B D0 41 FF D0"
#define SR_LOADED 0x742B14u        /* the game's own count of loaded rounds: row +4 picks +8 or +12 */
#define SR_LOADED_PIN "48 8D 14 89 49 8B 4A 58 44 8B 44 91 04 45 85 C0 74 17 41 83 F8 01 75 3C 8B 6C 91 0C"
#define SR_NODES 0x864AB0u
#define SR_NODES_PIN "4C 8B 82 D0 06 00 00 BA C9 70 55 8C 41 FF D0"
#define SR_MAX 32
#define SR_GONE 2.0f               /* metres from the drum: only a thrown case gets this far */
#define SR_SHUT 0.004f             /* the drum this near its shut place counts as shut */
#define SR_FREE 0.095f             /* metres from the drum: the fired cases are out of their chambers, the palm takes the drum along */
#define SR_ROLL_WAIT 0.072f        /* s after the count: the round is home, the fingers start to pull (clip: 720 ms = 44 ms after it, and the game plays the clips about 28 ms behind its own count) */
#define SR_HAND_AWAY 0.10f         /* metres from the drum: the round in the hand is another one, not the one that just went in */
#define SR_HAND_FROM 130u          /* script frames with a round in the hand: it leaves the belt at 133, is counted at 165, the next move starts at 186 */
#define SR_HAND_TO 188u
#define SR_CLOSING 245u            /* from here on the drum shuts by itself */
#define SR_STOPPED 0.10f           /* s without a frame of the script: that reload is over or broken off */
#define SR_LEFT_OPEN 0.35f         /* s after that with the drum still out: the gun never heard "reload done", so we tell it */
#define SR_DONE 0xC05E089Fu        /* the game's own "reload done" for a gun's animations (0x11C2D90) */
#define SR_ABILITIES 0x3326640u    /* holder -> what it does: map +0x18, rows of 0xE0 at +0x38: ability, +0x10 running */
#define SR_RELOAD 2795u
#define SR_KNOWS 0x11C31B4u        /* the game's own use of the two calls: does this unit know the event, play it */
#define SR_KNOWS_PIN "48 8B 48 18 48 8B 81 50 03 00 00 8B 4B 0C FF D0 85 C0"
#define SR_PLAY 0x11C31D4u
#define SR_PLAY_PIN "8B 4B 0C 4C 8B 40 18 41 FF 90 70 03 00 00"
#define SR_ROLL_TIME 0.26f
#define SR_ROLL_SHUT 0.125f        /* s into shutting: the fastest moment of the swing */

typedef uint8_t (*SrHasNode)(uint32_t unit, uint32_t name);
typedef uint32_t (*SrNodeIndex)(uint32_t unit, uint32_t name);
typedef void (*SrSetScale)(uint32_t unit, uint32_t node, const float* scale);
typedef const float* (*SrWorld)(uint32_t unit, uint32_t node);
typedef int (*SrHasVar)(uint32_t unit, uint32_t name);
typedef uint32_t (*SrVarIndex)(uint32_t unit, uint32_t name);
typedef float (*SrVarValue)(uint32_t unit, uint32_t index);
typedef void (*SrSetPose)(uint32_t unit, int32_t node, const float* pose);
typedef int (*SrKnows)(uint32_t unit, uint32_t event);
typedef void (*SrPlay)(uint32_t unit, uint32_t event);
typedef struct SrGun { uint32_t entity, unit; int mask, want, same, misses, again, known, cases, fresh, freed, stop, thrown, loaded, open, gaps, told, hid, cut, cuts, mended; uint32_t beat, run, holder; float from, goal, age, angle, set, shut, still; } SrGun;
typedef struct SrEngine { SrHasNode has; SrNodeIndex index; SrSetScale scale; SrWorld world; SrHasVar has_var; SrVarIndex var_index; SrVarValue var_value; SrSetPose pose; SrKnows knows; SrPlay play; } SrEngine;

/* drum counter 0..2 and live rounds -> bit N-1 set: chamber N is fired */
static int SrSpent(int r, int loaded)
{
    static const int top[3] = {1, 3, 2};
    int mask = 0;
    for (int i = 0; i < 3; i++) if (i >= loaded) mask |= 1 << (top[((r - i) % 3 + 3) % 3] - 1);
    return mask;
}

/* The drum's own extra turn, degrees about its axis: `loaded` rounds in -> the next empty chamber at the hand. Not a guess:
 * chamber top[(r - loaded) % 3] comes to chamber 2's place at counter 0, whatever r is; full: one step more, like after every round. */
static float SrHand(int loaded) { return 120.0f * (float)(1 - loaded); }
static float SrSmooth(float x) { return x * x * (3.0f - 2.0f * x); }
/* the fingers pull it off (a third of the way), it runs on by itself and drops into its catch */
static float SrPull(float x) { return x < 0.3f ? x * x / 0.3f : 1.0f - (1.0f - x) * (1.0f - x) / 0.7f; }
static float SrEase(float x) { return x <= 0.0f ? 0.0f : x >= 1.0f ? 1.0f : x < 0.85f ? 1.03f * SrPull(x / 0.85f) : 1.03f - 0.03f * SrSmooth((x - 0.85f) / 0.15f); }
static void SrGo(SrGun* g, float goal, float wait)
{
    if (goal == g->goal) return;
    g->from = g->angle; g->goal = goal; g->age = -wait;
}
/* It only turns under a hand (user 12-23: "the drum rolls when reloading, before the helldivers get to touch it"): once under the palm that
 * knocked the cases out, once under the fingers after every round, always one step and always the same way. Three empty chambers look the same
 * a third of a turn on, and so do three full ones, so it never needs a turn by itself. Shutting: back to its place in one frame, in the
 * middle of the swing. free: the cases have left the drum; out: the drum is out of the frame. */
static void SrRoll(SrGun* g, int free, int out, int loaded, float dt)
{
    if (free)
    {
        if (!g->open) g->from = g->goal = g->angle = loaded <= 0 ? 240.0f : 0.0f;
        SrGo(g, SrHand(loaded), g->open ? SR_ROLL_WAIT : 0.0f);
        g->gaps += g->open && g->shut > 0.0f; g->open = 1; g->shut = 0.0f;
    }
    else if (g->open)
    {
        g->shut += dt;          /* a frame or two without the reading is not shutting: the turn goes on (it began again: "2nd shell flickers") */
        if (!out || g->shut >= SR_ROLL_SHUT) { g->from = g->goal = g->angle = 0.0f; g->open = 0; }
    }
    g->age += dt; g->angle = g->from + (g->goal - g->from) * SrEase(g->age / SR_ROLL_TIME);
}
/* What to show: bits 0..2 a live round, bits 3..5 a fired case in its chamber, bits 6..8 a case on its way out (drum out). */
static int SrShed(int cases, int r) { int m = 0; for (int n = 0; n < 3; n++) if (cases >> n & 1) m |= 1 << (n + r) % 3; return m; }
static int SrStep(SrGun* g, int r, int loaded, int open, int free, int out)
{
    /* The cases are COUNTED: a shot leaves one, the open drum throws them out. The joints we look at run a frame or more behind the count, so a shot straight out of a reload still finds the
     * drum "open": its case is fresh and stays until the drum has been seen shut (0.3.9 threw it away at once: no case fell at the next reload, user 12-27). The newest shots are always the last places of the count.
     * free: the cases have left their chambers. From there they are gone, also when the reload is broken off while they still fall (0.3.10 .. 0.3.14 waited until they were 2 m away: broken off in those 0.7 s
     * they were back in the drum and fell once more at the next opening, user 12-27 "still needs some work based on how many bullets are , what gets loaded and fired and when the reload starts again"). */
    int fired = SrSpent(r, loaded), shots = g->known && loaded < g->loaded ? g->loaded - loaded : 0, most = loaded < 3 ? 3 - loaded : 0, cases;
    if (!g->known) { g->known = 1; g->cases = most; g->fresh = g->freed = 0; }
    if (g->freed && !free) { g->cases = g->fresh; g->freed = 0; }                                      /* the drum went home without them */
    if (!out) g->fresh = 0;
    g->cases += shots; if (out) g->fresh += shots;
    if (free) g->freed = 1; else g->thrown = g->cases < most ? g->cases : most;                        /* thrown: how many the next (or this) opening throws, for its sound */
    if (open) g->cases = g->fresh;
    if (g->cases > most) g->cases = most;
    if (g->fresh > most) g->fresh = most;
    g->loaded = loaded; cases = SrSpent(r, 3 - g->cases) & fired;
    if (g->freed && g->fresh) return (~fired & 7) | (SrSpent(r, 3 - g->fresh) & fired) << 3;           /* fired out of the open drum: that case sits in its chamber, the old ones are out */
    return (~fired & 7) | (out ? SrShed(cases, r) << 6 : cases << 3);
}

static int SrRead(const HfApi* hf, uintptr_t at, void* out, size_t n) { return at >= 0x10000 && hf->read(at, out, n) == 0; }

static int SrEngineOf(const HfApi* hf, uintptr_t game, SrEngine* e)
{
    static const uint16_t at[9] = {0x6D0, 0x6D8, 0x58, 0x88, 0x3B8, 0x3B0, 0x3C0, 0x350, 0x370};
    uint64_t engine = 0, table = 0, f[9];
    if (!SrRead(hf, game + SR_ENGINE, &engine, 8) || !SrRead(hf, (uintptr_t)engine + 0x18, &table, 8)) return 0;
    for (int i = 0; i < 9; i++) if (!SrRead(hf, (uintptr_t)table + at[i], &f[i], 8) || f[i] < 0x10000) { if (i < 7) return 0; f[7] = f[8] = 0; }      /* the last two only tidy up: never needed */
    *e = (SrEngine){(SrHasNode)(uintptr_t)f[0], (SrNodeIndex)(uintptr_t)f[1], (SrSetScale)(uintptr_t)f[2], (SrWorld)(uintptr_t)f[3], (SrHasVar)(uintptr_t)f[4], (SrVarIndex)(uintptr_t)f[5], (SrVarValue)(uintptr_t)f[6], NULL, f[8] != 0 ? (SrKnows)(uintptr_t)f[7] : NULL, f[7] != 0 ? (SrPlay)(uintptr_t)f[8] : NULL};
    return 1;
}

/* Loaded rounds of a gun (and its spares), as the game counts them; -1: no row (yet). */
static int SrCounts(const HfApi* hf, uintptr_t game, uint32_t entity, int* spare)
{
    struct { uint64_t buckets; uint32_t size, empty, multiplier; } map;
    uint64_t manager = 0, rows = 0;
    if (!SrRead(hf, game + SR_ROUNDS, &manager, 8) || !SrRead(hf, (uintptr_t)manager + 0x28, &map, 20) || !SrRead(hf, (uintptr_t)manager + 0x58, &rows, 8)) return -1;
    if (map.size == 0 || map.size > (1u << 20) || (map.size & (map.size - 1)) != 0 || map.buckets < 0x10000 || rows < 0x10000 || entity == map.empty) return -1;
    for (uint32_t i = 0; i < map.size && i < 512; i++)
    {
        uint32_t pair[2];
        int32_t row[5];
        if (!SrRead(hf, (uintptr_t)map.buckets + 8u * (size_t)((i + map.multiplier * entity) & (map.size - 1)), pair, 8) || pair[0] == map.empty) return -1;
        if (pair[0] != entity) continue;
        if (pair[1] >= (1u << 20) || !SrRead(hf, (uintptr_t)rows + 0x14u * (size_t)pair[1], row, 20) || (row[1] != 0 && row[1] != 1)) return -1;
        int n = row[1] == 0 ? row[2] : row[3];
        if (n < 0 || n >= 1000) return -1;
        if (spare) *spare = row[0];
        return n;
    }
    return -1;
}

static int SrPlace(const SrEngine* e, uint32_t unit, uint32_t name, float out[3])
{
    if (!e->has(unit, name)) return 0;
    const float* p = e->world(unit, e->index(unit, name));
    if (p == NULL || !isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2])) return 0;
    out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
    return 1;
}
static float SrFar(const float* a, const float* b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return sqrtf(x * x + y * y + z * z); }

/* ---- which guns are being reloaded right now: written by the script's hook, read once a frame ---- */
static struct { volatile uint32_t gun, holder, frame, beat; } srRun[8]; static uint32_t srNext; static int srRuns = 1;      /* srRuns 0: no hook, nobody reports */
static void SrRunning(uint32_t gun, uint32_t holder, uint32_t frame)
{
    int k = -1; for (int i = 0; i < 8; i++) if (srRun[i].gun == gun) { k = i; break; }
    if (k < 0) { k = (int)(srNext++ % 8u); srRun[k].gun = gun; }
    srRun[k].holder = holder; srRun[k].frame = frame; srRun[k].beat++;
}
/* Where a gun new on our list begins: what an older gun of the same number did is over. */
static uint32_t SrBeat(uint32_t gun) { for (int i = 0; i < 8; i++) if (srRun[i].gun == gun) return srRun[i].beat; return 0; }
/* The player is still at a reload (it only stands still for a moment), or we cannot tell. */
static int SrBusy(const HfApi* hf, uintptr_t game, uint32_t holder)
{
    struct { uint64_t buckets; uint32_t size, empty, multiplier; } map; uint64_t manager = 0, rows = 0; uint32_t pair[2], id = 0; uint8_t on = 0;
    if (!SrRead(hf, game + SR_ABILITIES, &manager, 8) || !SrRead(hf, (uintptr_t)manager + 0x18, &map, 20) || !SrRead(hf, (uintptr_t)manager + 0x38, &rows, 8)) return 1;
    if (map.size == 0 || map.size > (1u << 20) || (map.size & (map.size - 1)) != 0 || map.buckets < 0x10000 || rows < 0x10000) return 1;
    for (uint32_t i = 0; i < map.size && i < 512; i++)
    {
        if (!SrRead(hf, (uintptr_t)map.buckets + 8u * (size_t)((i + map.multiplier * holder) & (map.size - 1)), pair, 8)) return 1;
        if (pair[0] == map.empty) return 0;
        if (pair[0] != holder) continue;
        if (pair[1] >= (1u << 20) || !SrRead(hf, (uintptr_t)rows + 0xE0u * (size_t)pair[1], &id, 4) || !SrRead(hf, (uintptr_t)rows + 0xE0u * (size_t)pair[1] + 0x10u, &on, 1)) return pair[1] < (1u << 20);
        return on != 0 && id == SR_RELOAD;
    }
    return 0;
}
/* g->run: the script's frame + 1, 0 while no reload of this gun runs; g->cut: it stopped before the drum began to shut. */
static void SrRunTick(const HfApi* hf, uintptr_t game, SrGun* g, float dt)
{
    int k = -1; for (int i = 0; i < 8; i++) if (srRun[i].gun == g->entity && srRun[i].beat != 0) { k = i; break; }
    if (k >= 0 && srRun[k].beat != g->beat) { g->beat = srRun[k].beat; g->run = srRun[k].frame + 1; g->holder = srRun[k].holder; g->still = 0.0f; g->cut = 0; return; }
    if (g->run == 0 && !g->cut) return;
    g->still += dt < 0.05f ? dt : 0.05f;      /* one long frame is not a stop */
    if (g->run != 0 && g->still > SR_STOPPED) { g->cut = g->run - 1 < SR_CLOSING; g->cuts += g->cut; g->stop = (int)g->run - 1; g->run = 0; }
    if (g->cut && SrBusy(hf, game, g->holder)) g->still = SR_STOPPED;
}

/* One gun, once a frame. 1: fine (or nothing to do yet); 0: this is not our unit. */
static int SrGunTick(const HfApi* hf, uintptr_t game, const SrEngine* e, SrGun* g, float dt)
{
    static const uint32_t live[3] = RV_LIVE_NODES, used[3] = RV_USED_NODES, shed[3] = RV_SHED_NODES;
    float drum[3], fall[3], muzzle[3], hand[3];
    if (!e->has(g->unit, live[0]) || !e->has(g->unit, used[2]) || !e->has(g->unit, shed[2])) return 0;
    static const float none[3] = {0.0f, 0.0f, 0.0f}; int held = srRuns ? g->run > SR_HAND_FROM && g->run <= SR_HAND_TO + 1u : 1, node = e->has(g->unit, RV_NODE_HAND) != 0;
    if (!held) g->hid = 1;                                                           /* nobody holds a round now */
    if (g->hid && node) e->scale(g->unit, e->index(g->unit, RV_NODE_HAND), none);    /* every frame: its clip may still run and set it again */
    int loaded = SrCounts(hf, game, g->entity, NULL);
    if (loaded < 0 || !e->has_var(g->unit, SR_DRUM) || !SrPlace(e, g->unit, RV_NODE_DRUM, drum) || !SrPlace(e, g->unit, RV_FALL_NODE, fall) || !SrPlace(e, g->unit, RV_NODE_MUZZLE, muzzle)) return 1;
    float v = e->var_value(g->unit, e->var_index(g->unit, SR_DRUM));
    if (!isfinite(v) || fabsf(v) > 1000.0f) return 1;
    int r = ((int)lroundf(v * 3.0f) % 3 + 3) % 3, out = fabsf(SrFar(drum, muzzle) - RV_SHUT_MUZZLE) > SR_SHUT, open = out && SrFar(drum, fall) > SR_GONE, free = out && SrFar(drum, fall) > SR_FREE, want = SrStep(g, r, loaded, open, free, out);
    if (g->cut && !out) g->cut = 0;                                                  /* it heard, and is shut */
    if (g->cut && g->still > SR_LEFT_OPEN) { g->cut = 0; if (e->knows != NULL && e->play != NULL && e->knows(g->unit, SR_DONE)) { e->play(g->unit, SR_DONE); g->mended++; } }
    SrRoll(g, free, out, loaded, dt);
    if (e->pose != NULL && e->has(g->unit, RV_NODE_ROLL) && (g->angle != g->set || g->again >= 59))
    {
        float a = g->angle * 0.01745329f, c = cosf(a), s = sinf(a), pose[16] = {c, 0, -s, 0, 1, 0, s, 0, c, 0, 0, 0, 1, 1, 1, 0};
        e->pose(g->unit, (int32_t)e->index(g->unit, RV_NODE_ROLL), pose); g->set = g->angle;
    }
    /* the clip hides the hand's round only some frames after the count, and the drum has begun to turn by then: two rounds, one sliding out of the other (0.3.3 "bullets shifting
     * with the cylinder"). So WE hide it, in the very frame the chamber gets its own, until the hand is back at the belt, and never give it back to a drum that is shut. */
    if (g->hid && held && out && SrPlace(e, g->unit, RV_NODE_HAND, hand) && SrFar(drum, hand) > SR_HAND_AWAY)
    {
        static const float one[3] = {1.0f, 1.0f, 1.0f};
        e->scale(g->unit, e->index(g->unit, RV_NODE_HAND), one); g->hid = 0;
    }
    g->same = want == g->want ? g->same + 1 : 0;                                   /* the count and the counter may change a frame apart */
    g->want = want;
    int more = open && g->mask >= 0 && (want & 7) != (g->mask & 7) && (want & g->mask & 7) == (g->mask & 7);      /* a round just went in: shown at once, in place of the hand's own */
    if ((g->same < 1 && !more) || (want == g->mask && ++g->again < 60)) return 1;             /* set again now and then: heals a unit the game rebuilt */
    g->again = 0; g->mask = want;
    if (more && node)
    {
        e->scale(g->unit, e->index(g->unit, RV_NODE_HAND), none); g->hid = 1;
    }
    for (int i = 0; i < 3; i++)
    {
        float s = want >> i & 1 ? 1.0f : 0.0f, t = want >> (i + 3) & 1 ? 1.0f : 0.0f, o = want >> (i + 6) & 1 ? 1.0f : 0.0f, a[3] = {s, s, s}, b[3] = {t, t, t}, c[3] = {o, o, o};
        e->scale(g->unit, e->index(g->unit, live[i]), a); e->scale(g->unit, e->index(g->unit, used[i]), b); e->scale(g->unit, e->index(g->unit, shed[i]), c);
    }
    return 1;
}

/* ---- the guns of ours in the world (every player's), a look a frame ---- */
typedef uint8_t* (*SrDescriptor)(uint32_t entity);
static struct { SrGun guns[SR_MAX]; int count, state, lines, cutLines; volatile uint32_t seen; int tells; uintptr_t game; SrDescriptor descriptor; HfFn_UnitFromHandle unit_of; SrSetPose pose; } sr;

static int SrOurs(uint32_t entity) { for (int i = 0; i < sr.count; i++) if (sr.guns[i].entity == entity) return 1; return 0; }

/* cases that fall out at this opening; -1: we do not know this gun yet */
static int SrThrown(uint32_t entity) { for (int i = 0; i < sr.count; i++) if (sr.guns[i].entity == entity && sr.guns[i].known) return sr.guns[i].thrown; return -1; }
static int SrReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (sr.state) return sr.state > 0;
    sr.state = -1;
    const char* why = NULL;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL || hf->build_id == NULL || hf->module_base == NULL) why = "this HellForge is too old";
    else if (strcmp(hf->build_id(), SR_BUILD) != 0) why = "another game build";
    else if ((sr.game = hf->module_base("game.dll", NULL)) == 0) why = "game.dll not found";
    else if (!hf->code_matches(sr.game + SR_SCALE_CALLS, SR_SCALE_CALLS_PIN) || !hf->code_matches(sr.game + SR_SCALE_SET, SR_SCALE_SET_PIN) || !hf->code_matches(sr.game + SR_NODES, SR_NODES_PIN)) why = "the node code is not the known one";
    else if (!hf->code_matches(sr.game + SR_DRUM_HAS, SR_DRUM_HAS_PIN) || !hf->code_matches(sr.game + SR_DRUM_INDEX, SR_DRUM_INDEX_PIN) || !hf->code_matches(sr.game + SR_DRUM_VALUE, SR_DRUM_VALUE_PIN)) why = "the drum counter code is not the known one";
    else if (!hf->code_matches(sr.game + SR_LOADED, SR_LOADED_PIN)) why = "the rounds table is not the known one";
    else if ((sr.descriptor = (SrDescriptor)hf_fn_EntityDescriptor(mod)) == NULL || (sr.unit_of = hf_fn_UnitFromHandle(mod)) == NULL) why = "no entity or unit lookup";
    else sr.state = 1;
    sr.pose = (SrSetPose)hf_fn_UnitSetLocalPose(mod);
    sr.tells = why == NULL && hf->code_matches(sr.game + SR_KNOWS, SR_KNOWS_PIN) && hf->code_matches(sr.game + SR_PLAY, SR_PLAY_PIN);
    if (why) hf->log(mod, "chambers: OFF (%s): all rounds look live", why); else hf->log(mod, "chambers: on, drum roll %s, a reload broken off is %s", sr.pose != NULL ? "on" : "OFF (no pose call)", sr.tells ? "tidied up" : "only cleared of its round (event call not the known one)");
    return sr.state > 0;
}
static uint32_t SrUnit(const HfApi* hf, uint32_t entity)
{
    uint8_t* d = sr.descriptor(entity);
    uint32_t e = 0, ref = 0, back = 0;
    if (d == NULL || !SrRead(hf, (uintptr_t)d + 0x8, &e, 4) || e != entity || !SrRead(hf, (uintptr_t)d + 0xC, &ref, 4) || ref == 0 || ref == 0xFFFFFFFFu) return 0;
    void* u = sr.unit_of(ref);
    return u != NULL && SrRead(hf, (uintptr_t)u + 0x8, &back, 4) && back == ref ? ref : 0;
}
static void SrTrack(uint32_t entity)
{
    SrGun g = {.entity = entity, .mask = -1, .want = -1, .set = 999.0f, .beat = SrBeat(entity)};
    if (entity == 0 || entity == 0xFFFFFFFFu) return;
    for (int i = 0; i < sr.count; i++) if (sr.guns[i].entity == entity) { sr.guns[i] = g; return; }
    if (sr.count == SR_MAX) { memmove(&sr.guns[0], &sr.guns[1], sizeof g * (SR_MAX - 1)); sr.count--; }
    sr.guns[sr.count++] = g;
}
static void SrUpdate(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod); SrEngine e;
    uint32_t seen = sr.seen;
    if (seen != 0) { sr.seen = 0; if (!SrOurs(seen)) SrTrack(seen); }
    if (sr.count == 0 || !SrReady(mod)) return;
    if (!SrEngineOf(hf, sr.game, &e)) return;
    e.pose = sr.pose; if (!sr.tells) e.knows = NULL;
    for (int i = 0; i < sr.count; i++)
    {
        SrGun* g = &sr.guns[i]; uint32_t unit = SrUnit(hf, g->entity); int was = g->mask, cuts = g->cuts, mended = g->mended;
        SrRunTick(hf, sr.game, g, dt);
        if (unit == 0) { if (++g->misses > 900) sr.guns[i--] = sr.guns[--sr.count]; continue; }      /* not built yet, or gone */
        g->misses = 0;
        if (unit != g->unit) { g->unit = unit; g->mask = g->want = was = -1; g->known = g->open = 0; g->again = 0; g->from = g->goal = g->angle = 0.0f; g->set = 999.0f; }
        if (!SrGunTick(hf, sr.game, &e, g, dt) && g->again++ == 0 && sr.lines < 40) { sr.lines++; hf->log(mod, "chambers: gun %u has a unit without our joints: left alone", g->entity); }
        if ((g->cuts != cuts || g->mended != mended) && sr.cutLines < 120) { sr.cutLines++; hf->log(mod, "chambers: gun %u: %s (frame %d, %d loaded, %d case(s) in the drum)", g->entity, g->mended != mended ? "the drum was still out, told it the reload is done" : "a reload was broken off, no round in the hand any more", g->stop, g->loaded, g->cases); }
        if (g->gaps != g->told && sr.lines < 40) { g->told = g->gaps; sr.lines++; hf->log(mod, "chambers: gun %u: the drum reading was missing for a moment (%d so far), the turn went on", g->entity, g->gaps); }
        if (g->mask != was && sr.lines < 300) { sr.lines++; hf->log(mod, "chambers: gun %u: %d loaded, live %d%d%d, fired cases %d%d%d, thrown %d%d%d%s", g->entity, g->loaded, g->mask & 1, g->mask >> 1 & 1, g->mask >> 2 & 1, g->mask >> 3 & 1, g->mask >> 4 & 1, g->mask >> 5 & 1, g->mask >> 6 & 1, g->mask >> 7 & 1, g->mask >> 8 & 1, g->open ? " (open)" : ""); }
    }
}
#endif
