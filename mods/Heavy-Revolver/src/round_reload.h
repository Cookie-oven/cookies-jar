/* P-3 Triumvir: every reload loads its rounds one by one, by hand (user 12-23).
 *
 * The Senator's reload script (ability 2795, game.dll+0x1141AC0, one call per 1/60 s frame) already can: with under 6 spare
 * rounds it goes round by round, frame 125 (the hand's move) .. 165 (one round added) .. 186 (more fits: back to 125), and
 * its counting is right for any drum. With 6 or more spares it would take the Senator's six-round loader instead.
 * So, only while that script runs for OUR gun: more than 5 spares are reported as 5 (nothing is written, the script only
 * asks "under 6?"), and its step of the drum counter after each round is left out, because our own drum roll
 * (spent_rounds.h) brings the next chamber round. Everybody else's calls, the Senator's included, pass straight through.
 * Which gun is ours is read from the gun itself (its entity descriptor: +0 the resource, +8 the entity), never from a list.
 * The hooks could not go in: RrActive is 0 and the mod keeps the spares under 6, which is the same path. */
#ifndef RV_ROUND_RELOAD_H
#define RV_ROUND_RELOAD_H
#include "spent_rounds.h"
#define RR_SCRIPT 0x1141AC0u
#define RR_SCRIPT_PIN "48 89 5C 24 08 57 48 83 EC 40 48 8B D9 85 D2 75 7C"
#define RR_SPARE 0x11C4D60u               /* (context, 2) -> the held gun's spare rounds */
#define RR_SPARE_PIN "48 89 5C 24 20 55 56 57 48 83 EC 20 8B 41 08 8B DA 83 FA 04 75 7F"
#define RR_TURN 0x11BFDB0u                /* (context, slot, variable, step): the drum counter one chamber on */
#define RR_TURN_PIN "48 89 5C 24 18 56 57 41 56 48 83 EC 50 8B 59 08 41 8B F0 44 0F 29 44 24 20"
#define RR_HELD 0x786920u                 /* (wielders, &gun, holder, slot, 1): what the two above ask who holds what */
#define RR_HELD_PIN "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 44 3B 05 E3 D2 CF"
#define RR_WIELDERS 0x3326420u
#define RR_SOUND 0x11C4300u               /* (context, frame, sound, node): the script plays a sound at the held gun */
#define RR_SOUND_PIN "48 89 5C 24 18 89 54 24 10 56 57 41 56 48 83 EC 30 41 8B D9 C6 44 24 20 01"
#define RR_NAME 0x12556E0u                /* (sound) -> the Wwise event of that name, asked by the one above */
#define RR_NAME_PIN "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 44 8B 05 0A 73 21 02 33 C0"
#define RR_SOUND_NODE 0x9B115563u         /* where the Senator's own reload sounds play */
#define RR_LOADER_SPARES 6u
#define RR_ROUND_EVENT 0x67C31A4Bu        /* our gun's controller: one round (state 4, which starts itself again) */
#define RR_HAND_EVENT_TWO 0x2C8BAA03u     /* the Helldiver's states 346 / 730 and 347 / 731: ours play "insert" there and start themselves again */
#define RR_HAND_EVENT_ONE 0x392A8C2Bu
typedef uint32_t (*RrScript)(void* context, uint64_t frame);
typedef uint64_t (*RrSpare)(void* context, int kind);
typedef uint64_t (*RrTurn)(void* context, uint32_t slot, uint32_t variable, float step);
typedef void (*RrSound)(void* context, uint32_t frame, uint32_t sound, uint32_t node);
typedef uint32_t (*RrName)(uint32_t sound);
typedef void* (*RrHeld)(void* wielders, uint32_t* gun, uint32_t holder, uint32_t slot, uint8_t deep);

static struct { HfMod* mod; const HfApi* hf; uintptr_t game; RrScript script; RrSpare spare; RrTurn turn; RrHeld held; RrSound sound; RrName name; int sounds, told; SrDescriptor descriptor; uint64_t resource; int active, lines; } rr;
static __thread uint32_t rrGun;           /* the gun of ours whose script is running on this thread, else 0 */

static __thread uint32_t rrPlay;          /* our own event while the game plays it on this thread, else 0 */

static int RrOurs(uint32_t gun)
{
    uint64_t resource = 0; uint32_t entity = 0; uint8_t* d = gun != 0 && gun != 0xFFFFFFFFu && rr.resource != 0 ? rr.descriptor(gun) : NULL;
    return d != NULL && SrRead(rr.hf, (uintptr_t)d + 8, &entity, 4) && entity == gun && SrRead(rr.hf, (uintptr_t)d, &resource, 8) && resource == rr.resource;
}
static uint32_t RrOurGun(void* context)
{
    uint32_t holder = 0, gun = 0; uint64_t wielders = 0;
    if (!SrRead(rr.hf, (uintptr_t)context + 8, &holder, 4) || !SrRead(rr.hf, rr.game + RR_WIELDERS, &wielders, 8) || wielders < 0x10000) return 0;
    rr.held((void*)(uintptr_t)wielders, &gun, holder, 0, 1);
    if (!RrOurs(gun)) return 0;
    sr.seen = gun;                        /* the spent rounds pick it up if they do not know it */
    return gun;
}
/* The reload's sounds (sound/make_reload.py): the script is called once for every 1/60 s frame, so each one starts on the frame of its movement. Frames: 0 open, 125 a round
 * (again for each), 245 close. Files begin 150 / 140 / 100 script ms into their clip. */
static uint32_t RrSoundAt(uint32_t frame, int fired)
{
    switch (frame)
    {
    case 9: return hf_wwise_id("triumvir_open");
    case 51: return hf_wwise_id("triumvir_knock");
    case 91: return fired <= 0 ? 0 : hf_wwise_id(fired == 1 ? "triumvir_case1" : fired == 2 ? "triumvir_case2" : "triumvir_case3");      /* as many cases on the ground as were fired */
    case 133: return hf_wwise_id("triumvir_round");
    case 251: return hf_wwise_id("triumvir_close");
    default: return 0;
    }
}
static uint32_t RrNameHook(uint32_t sound) { return rrPlay != 0 ? rrPlay : rr.name(sound); }
/* the Senator's own reload sounds stay out of our gun's reload; every other gun's pass */
static void RrSoundHook(void* context, uint32_t frame, uint32_t sound, uint32_t node) { if (rrGun == 0 || !rr.sounds) rr.sound(context, frame, sound, node); }
static void RrPlaySound(void* context, uint32_t frame)
{
    if (!rr.sounds) return;
    int spare = 0, n = frame == 91 ? SrCounts(rr.hf, rr.game, rrGun, &spare) : 0, fired = n >= 0 && n <= RV_ROUNDS ? RV_ROUNDS - n : RV_ROUNDS;      /* the first new round is counted at 165 */
    int cases = frame == 91 ? SrThrown(rrGun) : -1; if (cases >= 0 && cases < fired) fired = cases;      /* a reload broken off before has emptied some chambers already: no brass from those */
    uint32_t event = RrSoundAt(frame, fired);
    if (event == 0) return;
    rrPlay = event; rr.sound(context, frame, event, RR_SOUND_NODE); rrPlay = 0;
    if (rr.told < 12) { rr.told++; rr.hf->log(rr.mod, "reload sound: frame %u, event %08x%s", frame, event, frame == 91 ? (fired == 1 ? " (1 case)" : fired == 2 ? " (2 cases)" : " (3 cases)") : ""); }
}
static uint32_t RrScriptHook(void* context, uint64_t frame)
{
    uint32_t before = rrGun, r; int n0 = -1, s0 = -1, n1 = -1, s1 = -1;
    rrGun = RrOurGun(context);
    int note = rrGun != 0 && (uint32_t)frame == 0xA5 && rr.lines < 30;
    if (note) n0 = SrCounts(rr.hf, rr.game, rrGun, &s0);
    if (rrGun != 0) { uint32_t holder = 0; SrRead(rr.hf, (uintptr_t)context + 8, &holder, 4); SrRunning(rrGun, holder, (uint32_t)frame); RrPlaySound(context, (uint32_t)frame); }
    r = rr.script(context, frame);
    if (note) { n1 = SrCounts(rr.hf, rr.game, rrGun, &s1); rr.lines++; rr.hf->log(rr.mod, "reload: a round in: loaded %d -> %d, spare %d -> %d", n0, n1, s0, s1); }
    rrGun = before;
    return r;
}
static uint64_t RrSpareHook(void* context, int kind)
{
    uint64_t n = rr.spare(context, kind);
    return rrGun != 0 && kind == 2 && (uint32_t)n >= RR_LOADER_SPARES ? RR_LOADER_SPARES - 1u : n;
}
static uint64_t RrTurnHook(void* context, uint32_t slot, uint32_t variable, float step) { return rrGun != 0 && variable == SR_DRUM ? 0 : rr.turn(context, slot, variable, step); }

/* Once the game's code is there. 1: round by round with any number of spares. */
static int RrInstall(HfMod* mod)
{
    const HfApi* hf = HF_API(mod); const char* why = NULL;
    rr.mod = mod; rr.hf = hf;
    if (hf->build_id == NULL || strcmp(hf->build_id(), SR_BUILD) != 0) why = "another game build";
    else if ((rr.game = hf->module_base("game.dll", NULL)) == 0) why = "game.dll not found";
    else if (!hf->code_matches(rr.game + RR_SCRIPT, RR_SCRIPT_PIN) || !hf->code_matches(rr.game + RR_SPARE, RR_SPARE_PIN) || !hf->code_matches(rr.game + RR_TURN, RR_TURN_PIN) || !hf->code_matches(rr.game + RR_HELD, RR_HELD_PIN) || !hf->code_matches(rr.game + SR_LOADED, SR_LOADED_PIN)) why = "the reload code is not the known one";
    else if ((rr.descriptor = (SrDescriptor)hf_fn_EntityDescriptor(mod)) == NULL) why = "no entity lookup";
    else
    {
        rr.held = (RrHeld)(rr.game + RR_HELD);
        /* the script last: without its hook the other two change nothing */
        if (hf->hook(mod, rr.game + RR_SPARE, (void*)RrSpareHook, (void**)&rr.spare) != 0 || hf->hook(mod, rr.game + RR_TURN, (void*)RrTurnHook, (void**)&rr.turn) != 0 || hf->hook(mod, rr.game + RR_SCRIPT, (void*)RrScriptHook, (void**)&rr.script) != 0) why = "a hook was refused";
    }
    rr.active = why == NULL; srRuns = rr.active;      /* without the hook nobody reports a reload: the hand's round follows its clip */
#if RV_OWN_SOUND
    if (rr.active)
    {
        if (!hf->code_matches(rr.game + RR_SOUND, RR_SOUND_PIN) || !hf->code_matches(rr.game + RR_NAME, RR_NAME_PIN)) hf->log(mod, "reload sounds: the game's sound call is not the known one, the Senator's stay");
        else if (hf->hook(mod, rr.game + RR_NAME, (void*)RrNameHook, (void**)&rr.name) != 0 || hf->hook(mod, rr.game + RR_SOUND, (void*)RrSoundHook, (void**)&rr.sound) != 0) hf->log(mod, "reload sounds: a hook was refused, the Senator's stay");
        else { rr.sounds = 1; hf->log(mod, "reload sounds: ours, on the frame of each movement (2 hooks)"); }
    }
#endif
    if (why) hf->log(mod, "reload: our hooks are OFF (%s): at most %u spare rounds, so it still loads one by one", why, RR_LOADER_SPARES - 1); else hf->log(mod, "reload: one round at a time (3 hooks, our gun only)");
    return rr.active;
}
#endif
