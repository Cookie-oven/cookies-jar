/* Heavy revolver: your Helldiver's own hands for this gun (user 12-23: "animate the helldiver as well").
 *
 * The Senator's reload gives the gun to the left hand exactly where our big drum swings out, so the hands went through it. Ours keep
 * the gun in the right hand; the left swings the drum out, slaps it off, brings a new one and shuts it; the right thumb works the hammer,
 * after every shot too. Our gun's own clips are made from the same path (diver_clips.py, clips_rv.py): hand and drum move as one.
 * How: the Helldiver's state machine looks a clip up by its name each time it enters a state. While our gun is in YOUR hands, your
 * Helldiver's machine reads a copy of its data in our own memory in which only the 26 names of diver_patch.h differ (the Senator's
 * reload and shot). The way the MG-93 Auditor does it (ad_reload.h, played): the data pointer and each layer's current state move into
 * the copy, no state is entered again, nothing jumps. The game's own data is never written, so the Senator keeps its moves.
 * There are TWO bodies: the whole Helldiver, and the first-person arms (0.3.0; user 12-23: "first person animations are the senators"):
 * a unit of its own with 47 bones, its own controller and its own clips, made by the game beside every Helldiver (game.dll+0x81BE70) and
 * kept in the avatar's record. Both are switched the same way, each for itself: if one cannot, the other still is.
 * Off when the gun leaves your hands, or the game gives your Helldiver another machine. Another player's Helldiver is never touched
 * (theirs plays the Senator's hands on our gun). Another build, other data or a missing clip: OFF, the game's own moves play. */
#ifndef RV_DIVER_MOVES_H
#define RV_DIVER_MOVES_H
#include <windows.h>
#include "spent_rounds.h"
#include "diver_patch.h"
#define DM_MAX_LAYERS 31u
#define DM_AVATARS 0x3326D20u            /* game.dll: -> the avatars; +8 their world, +0xF8 entity -> number (pairs), +0x100 size, +0x104 empty, +0x108 step */
#define DM_ARMS 0x53E9B8u                /* there: the first-person arms' unit, one record of 0x1238 bytes for each avatar */
#define DM_ARMS_STEP 0x1238u
#define DM_UNIT_WORLD 0x18u
#define DM_UNIT_SM 0x178u
#define DM_SM_OWNER 0x00u
#define DM_SM_MANAGER 0x20u              /* the resource manager it looks its clips up in */
#define DM_SM_DATA 0x28u
#define DM_SM_LAYERS 0x48u
#define DM_SM_CURRENT 0x50u              /* one pointer per layer: its current state, inside the data */
#define DM_CLIP_TYPE 0x931E336D7646CC26ull   /* 'animation' */
#define DM_WAIT 8                         /* scene updates with the gun in hand before the switch: another mod's copy (the Auditor's) is given back first */

typedef struct { const char* name; uint32_t size, layers, bones; const uint32_t* header; const DmClipRow* clips; const DmPlaceRow* places; int n; int ok, on, wait, told, lines; uintptr_t sm, from, copy, made; } DmBody;
static struct { HfMod* mod; const HfApi* hf; uintptr_t game; HfFn_WorldUpdateScene next; HfFn_ResourceManagerGet get; HfFn_UnitFromHandle unit_of; SrDescriptor descriptor; } dm;
static DmBody dmB[2] = {{"hands", DM_SIZE, 31, 90, kDmHeader, kDmClip, kDmPlace, DM_PLACES}, {"first-person hands", DM_FP_SIZE, 8, 47, kDmFpHeader, kDmFpClip, kDmFpPlace, DM_FP_PLACES}};
static volatile LONG dmAvatar, dmGun;

static uintptr_t DmPtr(uintptr_t a) { uint64_t v = 0; return SrRead(dm.hf, a, &v, 8) && v >= 0x10000 ? (uintptr_t)v : 0; }
/* every layer's current state moved from one copy of the data to the other; nothing is written unless all of them lie inside `from` */
static int DmSwitch(const DmBody* b, uintptr_t sm, uintptr_t from, uintptr_t to)
{
    uint64_t p[DM_MAX_LAYERS]; uint32_t n = 0; uintptr_t cur = DmPtr(sm + DM_SM_CURRENT);
    if (DmPtr(sm + DM_SM_DATA) != from || !SrRead(dm.hf, sm + DM_SM_LAYERS, &n, 4) || n != b->layers || cur == 0 || !SrRead(dm.hf, cur, p, 8 * b->layers)) return 0;
    for (uint32_t i = 0; i < b->layers; i++) if (p[i] != 0 && (p[i] < from || p[i] >= from + b->size)) return 0;
    for (uint32_t i = 0; i < b->layers; i++) if (p[i] != 0) p[i] = p[i] - from + to;
    *(volatile uint64_t*)(sm + DM_SM_DATA) = to;
    memcpy((void*)cur, p, 8 * b->layers);
    return 1;
}
/* NULL: this is the data the patch was made from, and all of it can be read */
static const char* DmData(const DmBody* b, uintptr_t data)
{
    uint32_t head[19]; MEMORY_BASIC_INFORMATION m;
    if (!SrRead(dm.hf, data, head, sizeof head) || memcmp(head, b->header, sizeof head) != 0) return "the animation data is not the known one";
    for (uintptr_t a = data; a < data + b->size; a = (uintptr_t)m.BaseAddress + m.RegionSize)
        if (!VirtualQuery((void*)a, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return "the animation data is not all in memory";
    for (int i = 0; i < b->n; i++) { uint64_t v = 0; if (!SrRead(dm.hf, data + b->places[i].at, &v, 8) || v != b->places[i].old) return "a clip name in it is not the known one"; }
    return NULL;
}
/* NULL: our four clips are loaded, with this body's bones and their own lengths (a missing one gives the engine's stand-in, not NULL) */
static const char* DmClips(const DmBody* b, uintptr_t sm)
{
    uintptr_t manager = DmPtr(sm + DM_SM_MANAGER); uint64_t type = DM_CLIP_TYPE;
    if (dm.get == NULL) dm.get = hf_fn_ResourceManagerGet(dm.mod);      /* not known until the game's code is decoded */
    if (dm.get == NULL || manager == 0) return "the engine's resource lookup is not known";
    for (int i = 0; i < DM_CLIPS; i++)
    {
        uint64_t name = b->clips[i].name, got = 0; uint32_t bones = 0; float length = 0.0f;
        uintptr_t c = (uintptr_t)dm.get((void*)manager, &type, &name, &got);
        if (!SrRead(dm.hf, c + 4, &bones, 4) || !SrRead(dm.hf, c + 8, &length, 4) || bones != b->bones || fabsf(length - b->clips[i].length) > 0.002f) return "our clips are not loaded";
    }
    return NULL;
}
/* the first-person arms the game made for this avatar; 0 = none */
static uint32_t DmArms(uint32_t avatar)
{
    uintptr_t m = dm.game != 0 ? DmPtr(dm.game + DM_AVATARS) : 0, pairs = m != 0 ? DmPtr(m + 0xF8) : 0; uint32_t h[3], pair[2], unit = 0;      /* size, empty, step */
    if (pairs == 0 || !SrRead(dm.hf, m + 0x100, h, sizeof h) || h[0] == 0 || h[0] > 4096 || (h[0] & (h[0] - 1)) != 0 || avatar == h[1]) return 0;
    for (uint32_t k = 0; k < h[0]; k++)
    {
        if (!SrRead(dm.hf, pairs + 8ull * ((k + h[2] * avatar) & (h[0] - 1)), pair, sizeof pair) || pair[0] == h[1]) return 0;
        if (pair[0] == avatar) return pair[1] < 64 && SrRead(dm.hf, m + DM_ARMS + (uintptr_t)DM_ARMS_STEP * pair[1], &unit, 4) && unit != 0xFFFFFFFFu ? unit : 0;
    }
    return 0;
}
/* your Helldiver's (or its first-person arms') machine, when it lives in this world; else 0 */
static uintptr_t DmMachine(uintptr_t world, int arms)
{
    uint32_t avatar = (uint32_t)dmAvatar, r[4], back = 0, unit; uintptr_t o, sm;
    uint8_t* d = avatar != 0 && avatar != 0xFFFFFFFFu ? dm.descriptor(avatar) : NULL;     /* +0 resource, +8 entity, +0xC unit */
    if (d == NULL || !SrRead(dm.hf, (uintptr_t)d, r, sizeof r) || r[2] != avatar) return 0;
    unit = arms ? DmArms(avatar) : r[3];
    if (unit == 0 || unit == 0xFFFFFFFFu || (o = (uintptr_t)dm.unit_of(unit)) == 0 || !SrRead(dm.hf, o + 8, &back, 4) || back != unit || DmPtr(o + DM_UNIT_WORLD) != world) return 0;
    sm = DmPtr(o + DM_UNIT_SM);
    return sm != 0 && DmPtr(sm + DM_SM_OWNER) == o ? sm : 0;
}
static const char* DmOn(DmBody* b, uintptr_t sm)
{
    uintptr_t data = DmPtr(sm + DM_SM_DATA); const char* why = data != 0 ? DmData(b, data) : "no animation data";
    if (why == NULL) why = DmClips(b, sm);
    if (why == NULL && b->copy == 0 && (b->copy = (uintptr_t)VirtualAlloc(NULL, b->size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)) == 0) why = "no memory for the copy";
    if (why != NULL) return why;
    if (b->made != data)                                 /* 11 MB: once, not at every draw of the gun (the data itself never changes, DmData looked at it) */
    {
        memcpy((void*)b->copy, (const void*)data, b->size); b->made = data;
        for (int i = 0; i < b->n; i++) memcpy((void*)(b->copy + b->places[i].at), &b->clips[b->places[i].clip].name, 8);
    }
    if (!DmSwitch(b, sm, data, b->copy)) return "a layer's state lies outside the data";
    b->on = 1; b->sm = sm; b->from = data;
    return NULL;
}
static void DmFrame(DmBody* b, uintptr_t world)
{
    uintptr_t sm = world != 0 ? DmMachine(world, b != dmB) : 0;
    if (sm == 0) return;                                  /* another world of this frame, or no Helldiver */
    if (b->on && (sm != b->sm || DmPtr(sm + DM_SM_DATA) != b->copy))
    { b->on = 0; b->wait = 0; if (b->lines++ < 20) dm.hf->log(dm.mod, "%s: your Helldiver has another machine or data now: ours are off", b->name); }
    if (!b->on && b->copy != 0 && b->from != 0 && DmPtr(sm + DM_SM_DATA) == b->copy && DmData(b, b->from) == NULL) { b->on = 1; b->sm = sm; }      /* a machine left on our copy is yours again */
    if (dmGun == 0)
    {
        b->wait = 0;
        if (!b->on) return;
        if (!DmSwitch(b, sm, b->copy, b->from)) return;     /* tried again next frame: never half a switch */
        b->on = 0; if (b->lines++ < 20) dm.hf->log(dm.mod, "%s: the game's own again (the gun left your hands)", b->name);
        return;
    }
    if (b->on || b->ok <= 0 || ++b->wait < DM_WAIT) return;
    const char* why = DmOn(b, sm);
    b->wait = 0;
    if (why == NULL) { b->told = 0; if (b->lines++ < 20) dm.hf->log(dm.mod, "%s: ours for this gun (%d clips in %d places of our copy)", b->name, DM_CLIPS, b->n); }
    else { if (b->told++ < 5) dm.hf->log(dm.mod, "%s: the Senator's, WARNING they do not fit our drum (%s)", b->name, why); if (b->told >= 5) b->ok = -1; else b->wait = -240; }
}
static void DmScene(void* world, float dt, float x)
{
    if (dm.next == NULL) return;
    DmFrame(&dmB[0], (uintptr_t)world); DmFrame(&dmB[1], (uintptr_t)world);
    dm.next(world, dt, x);
}
/* what you hold changed: is it our gun? */
static void DmHeld(const HfWeaponEvent* e, uint64_t ours)
{
    if (e == NULL) return;
    InterlockedExchange(&dmAvatar, (LONG)e->avatar);
    InterlockedExchange(&dmGun, ours != 0 && e->entity != 0 && e->resource == ours ? (LONG)e->entity : 0);
}
static void DmInstall(HfMod* mod)
{
    dm.mod = mod; dm.hf = HF_API(mod);
    dm.descriptor = (SrDescriptor)hf_fn_EntityDescriptor(mod); dm.unit_of = hf_fn_UnitFromHandle(mod); dm.get = hf_fn_ResourceManagerGet(mod); dm.game = dm.hf->module_base != NULL ? dm.hf->module_base("game.dll", NULL) : 0;
    const char* why = dm.hf->build_id == NULL || strcmp(dm.hf->build_id(), SR_BUILD) != 0 ? "another game build" : dm.descriptor == NULL || dm.unit_of == NULL ? "no entity or unit lookup" : NULL;
    if (why == NULL && hf_hook_WorldUpdateScene(mod, DmScene, &dm.next, 0) != 0) why = "the scene hook was refused";
    dmB[0].ok = dmB[1].ok = why == NULL ? 1 : -1;
    if (why) dm.hf->log(mod, "hands: the Senator's, WARNING they do not fit our drum (%s)", why); else dm.hf->log(mod, "hands: our own moves are ready, first-person arms too");
}
#endif
