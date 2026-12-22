/* The mark experiment (0.4.0, 2026-11-20): a visible mark on the enemies OUR gas guns hit, and on nothing else.
 *
 * No status row is changed (statuses are shared: 43 with the Dog Breath, 55 with the acid rain; the table has a fixed 71
 * rows and HellForge cannot add one). Instead the mod, which already knows its own victims (gas_rework.h), gives each of
 * them one more status once a second: an untouched vanilla row that carries an attached effect. Which row looks right
 * on an enemy is what the experiment is for: F9 steps through GAS_MARK_LIST (config.h), starting at OFF every session.
 *   F9      next candidate; after the last one, off again. Beeps: N short ones for candidate N, one long low one for off.
 *   log     every change, with the mission time, so "the second one looked good" can be matched afterwards.
 *
 * How it is applied: HellForge's apply_status takes only its own HF_STATUS_ list (fire, stuns, gas, the slow), so the
 * candidates go through the game's own QueueStatusRequest, which the SDK offers by name (hf_fn_QueueStatusRequest,
 * hellforge_functions.h: "call only"). The checks HellForge makes around it are kept:
 *   - host, in a mission, a live local Helldiver, a live target, the reviewed queue code: GmApply is only called for a
 *     target right after HellForge's own apply_status (the slow) succeeded for it, in the same game-thread tick;
 *   - the status queue not near full (CombatQueues.status_count);
 *   - the candidate's row loaded ([game.dll + 0x37C5C50 + 8 * status] points at a row whose id is the status).
 * Build 25480438 only (that address); any other build leaves the mark off. Host only, as every status request is.
 * UNPLAYED: a candidate may do more than look (the experiment says so), or do nothing on an enemy.
 *
 * 0.5.0: the same route carries the guns' Acid Storm linger (ACID_MODE 3, GaApply): status 55 on each enemy our guns
 * hit, for as long as it counts as stripped. Acid Storm's own row is no longer lengthened, so the acid rain is the
 * game's again. The acid rain puts this very status on enemies, so 55 on an enemy is the game's own case. */
#pragma once
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "config.h"

#define GM_BUILD "25480438"
#define GM_STATUS_ROWS 0x37C5C50u   /* game.dll: the status rows by id (HellForge actions.c, apply_status) */
#define GM_QUEUE_ROOM 3000u         /* of 4096 status requests a frame: stay well under */

typedef struct { uint32_t status; const char* name; } GmCandidate;
static const GmCandidate gmList[] = GAS_MARK_LIST;
#define GM_COUNT ((int)(sizeof gmList / sizeof gmList[0]))

static int gmChoice;        /* 0 off, 1 .. GM_COUNT */
static int gmKeyWas, gmBuildOk = -1, gmSaid, gmFirstSaid;   /* said once per candidate: a refusal, the first apply */
static uint32_t gmAvatar;   /* the local Helldiver (HF_ON_WEAPON), the instigator of the mark; 0: none */
static int gmStats[5];      /* applied, row not loaded, queue busy, no function / no Helldiver, (unused: another build) */
#define GA_STATUS 55u       /* Acid Storm */
static int gaStats[5], gaSaid, gaFirstSaid;   /* as gmStats; the last: another game build */

/* ---- platform (the harness swaps these) ---- */
static int GmRealKey(void)
{
    DWORD id = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &id);
    return id == GetCurrentProcessId() && (GetAsyncKeyState(GAS_MARK_KEY) & 0x8000) != 0;
}
static DWORD WINAPI GmBeepThread(LPVOID n)
{
    int count = (int)(INT_PTR)n;
    if (count == 0) Beep(330, 350);
    for (int i = 0; i < count; i++) { Beep(990, 90); Sleep(110); }
    return 0;
}
static void GmRealSignal(int n)
{
    HANDLE t = CreateThread(NULL, 0, GmBeepThread, (LPVOID)(INT_PTR)n, 0, NULL);   /* off the game thread: Beep blocks */
    if (t) CloseHandle(t);
}
static HfFn_QueueStatusRequest GmRealFn(HfMod* mod) { return hf_fn_QueueStatusRequest(mod); }
static int GmRealQueued(HfMod* mod)
{
    HfCombatQueues* q = hf_global_CombatQueues(mod);
    return q ? (int)q->status_count : -1;
}
static int (*GmKey)(void) = GmRealKey;
static void (*GmSignal)(int n) = GmRealSignal;
static HfFn_QueueStatusRequest (*GmFn)(HfMod* mod) = GmRealFn;
static int (*GmQueued)(HfMod* mod) = GmRealQueued;

static void GmResetRun(void)
{
    memset(gmStats, 0, sizeof gmStats); gmSaid = gmFirstSaid = 0;
    memset(gaStats, 0, sizeof gaStats); gaSaid = gaFirstSaid = 0;
}
/* 0.6.1: every Helldiver this machine's player has been (entity ids carry a generation, so an old one never names a
 * new entity): the gas a dead Helldiver's re-apply left behind still ticks in its name. */
static uint32_t gmSelves[4];
static unsigned gmSelfNext;
static int GmWasLocal(uint32_t entity)
{
    if (entity == 0 || entity == 0xFFFFFFFFu) return 0;
    if (entity == gmAvatar) return 1;
    for (int i = 0; i < 4; i++) if (gmSelves[i] == entity) return 1;
    return 0;
}
static void GmLocalAvatar(uint32_t avatar)
{
    if (avatar != 0 && !GmWasLocal(avatar)) gmSelves[gmSelfNext++ % 4] = avatar;
    gmAvatar = avatar;
}

/* 0.6.1: HF_ON_WEAPON does not report a Helldiver that goes while its hands are empty (HellForge event_polls.c: "a new
 * Helldiver holding nothing yet after another held nothing is no change"), so after a death gmAvatar can name one that
 * is gone until the next Helldiver first holds something. HellForge's apply_status finds the Helldiver itself; the
 * game's own function would get our stale id as the instigator. So before each round of requests: still a Helldiver
 * this machine has (limb_state reads its health record by the id)? If not, none until the next weapon event. */
static void GmCheckAvatar(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfLimbState limb;
    if (gmAvatar == 0) return;
    if (hf->size >= offsetof(HfApi, limb_state) + sizeof(void*) && hf->limb_state != NULL && hf->limb_state(mod, gmAvatar, HF_LIMB_HEAD, &limb)) return;
    hf->log(mod, "Helldiver %u is gone: no Acid Storm or mark requests until the next one holds something", gmAvatar);
    gmAvatar = 0;
}

static int GmBuild(HfMod* mod)
{
    if (gmBuildOk < 0) gmBuildOk = !strcmp(HF_API(mod)->build_id(), GM_BUILD);
    return gmBuildOk;
}

/* Game thread, every tick: F9 steps to the next candidate. */
static void GmPoll(HfMod* mod, float now)
{
    if (!GAS_MARK) return;
    int down = GmKey();
    if (down && !gmKeyWas)
    {
        const HfApi* hf = HF_API(mod);
        if (!GmBuild(mod)) hf->log(mod, "mark: game build %s is not " GM_BUILD ": the mark stays off", hf->build_id());
        else
        {
            gmChoice = (gmChoice + 1) % (GM_COUNT + 1);
            gmSaid = gmFirstSaid = 0;
            char text[160];
            if (gmChoice) snprintf(text, sizeof text, "mark %d of %d: status %u \"%s\"", gmChoice, GM_COUNT, gmList[gmChoice - 1].status, gmList[gmChoice - 1].name);
            else snprintf(text, sizeof text, "mark off");
            hf->log(mod, "%s (F9, at %.0f s)", text, (double)now);
            if (hf->size >= offsetof(HfApi, set_status) + sizeof(void*) && hf->set_status) hf->set_status(mod, text);
            GmSignal(gmChoice);
        }
    }
    gmKeyWas = down;
}

/* Whether the status's row is loaded: the game's row pointer for the id points at a row with that id. */
static int GmRowLoaded(HfMod* mod, uint32_t status)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t game = hf->module_base("game.dll", NULL), row = 0;
    uint32_t id = 0;
    return game != 0 && !hf->read(game + GM_STATUS_ROWS + 8u * status, &row, 8) && row != 0 && !hf->read(row, &id, 4) && id == status;
}

/* One status request through the game's own function, with the checks from the top. Only to be called for a target
 * right after HellForge's apply_status succeeded for it in the same game-thread tick.
 * 0 queued, 1 the row is not loaded, 2 the queue is busy or unreadable, 3 no function or no Helldiver, 4 another build. */
static const char* const gmWhy[5] = { "", "its row is not loaded", "the status queue is busy or unreadable",
    "the game's status function is not available, or no local Helldiver", "another game build than " GM_BUILD };
static int GmQueue(HfMod* mod, uint32_t entity, uint32_t status, float buildup)
{
    if (!GmBuild(mod)) return 4;
    HfFn_QueueStatusRequest fn = GmFn(mod);
    int queued = GmQueued(mod);
    if (fn == NULL || gmAvatar == 0) return 3;
    if (queued < 0 || (uint32_t)queued >= GM_QUEUE_ROOM) return 2;
    if (!GmRowLoaded(mod, status)) return 1;
    fn(NULL, status, entity, buildup, gmAvatar, 0);
    return 0;
}

/* The chosen mark candidate on a target (see GmQueue for when). */
static void GmApply(HfMod* mod, uint32_t entity)
{
    if (!GAS_MARK || gmChoice == 0 || !GmBuild(mod)) return;
    const HfApi* hf = HF_API(mod);
    uint32_t status = gmList[gmChoice - 1].status;
    int why = GmQueue(mod, entity, status, GAS_MARK_BUILDUP);
    gmStats[why]++;
    if (why != 0) { if (!gmSaid) { gmSaid = 1; hf->log(mod, "mark: status %u not applied (%s)", status, gmWhy[why]); } }
    else if (!gmFirstSaid++) hf->log(mod, "mark: first status %u \"%s\" on target %u", status, gmList[gmChoice - 1].name, entity);
}

/* ACID_MODE 3: Acid Storm kept on a target our guns hit (see GmQueue for when). Refused: the target keeps only the
 * 1 s of each hit, and the log says why once a mission. */
static void GaApply(HfMod* mod, uint32_t entity)
{
    if (ACID_MODE != 3) return;
    const HfApi* hf = HF_API(mod);
    int why = GmQueue(mod, entity, GA_STATUS, ACID_BUILDUP);
    gaStats[why]++;
    if (why != 0) { if (!gaSaid) { gaSaid = 1; hf->log(mod, "acid: Acid Storm not kept on target %u (%s): only the 1 s of each hit", entity, gmWhy[why]); } }
    else if (!gaFirstSaid++) hf->log(mod, "acid: first Acid Storm kept on target %u", entity);
}
