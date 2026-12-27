/* Exo-K Exoskeleton (cookie.exo-k) 0.0.1: PHASE 0 PROTOTYPE, HellForge SDK 16, game build 25480438. 2026-11-18.
 *
 * The smallest thing that proves the idea (PREP.md section 7). Solo. No model, icon or sounds of its own yet.
 *   pack       a new stratagem (EXO_CODE) delivering an own_all copy of the LIFT-850 Jump Pack in an own_all copy of its
 *              hellpod rack. The vanilla Jump Pack is untouched. Its jump is pushed towards straight up: multipliers on
 *              OUR JumppackComponentData record, from the stock values this mod logs first.
 *   toggle     one key (settings file), read with GetAsyncKeyState while the game has focus, a mission runs and OUR
 *              pack is on this machine's Helldiver (the inventory record's backpack entity).
 *   boost      route 1: the Helldiver's jog (and optionally sprint) speed fields x the factor through set_live
 *              (HF_LIVE_SHARED; value NULL undoes). Route 3: add_velocity along the heading each update. Which one
 *              works live is what this prototype measures: the log has the real ground speed with the boost on and off.
 *   battery    a number: drains while on, refills while off, switches off at 0 and needs `restart` % to start again.
 *              Shown as a bar through Cookie Overlay when that mod is on.
 *   sounds     (0.0.7) its own WAV files for switching on and off, a low and an empty battery, ready again, a refused
 *              key and a jump, played through Windows on this machine only. 0.0.18: mixed by the mod itself, so
 *              several play at once; and the exoskeleton is heard: a servo and a step as you move with the boost on
 *              (timed from the ground speed), both legs firing at a jump, the frame taking a landing. Cut from the
 *              game's own combat walker sounds, reworked small (not to be shipped if the mod is published).
 *   measuring  the log also gets: stock and set jump values, every jump (up speed, fall speed, height), the abilities
 *              the Helldiver runs while the pack is worn, damage the Helldiver takes, and every stratagem code with a
 *              warning when one collides with ours.
 * Everything here is unverified in game until the user plays it. */
#include <math.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>   /* the types of waveOut (0.0.18); the functions are looked up when the first sound plays */
#include "hd2_volume.h"      /* 1.0.4: the game's own volume sliders */
#include "hellforge_mod.h"
#include "cookie_overlay.h"
#include "config.h"
#include "exo_core.h"
#include "explosives_library.h"   /* 0.0.27: the slam's own explosion */
#include "exo_squat_pins.h"       /* 0.0.28: the game code the squat calls and delays */

static const HfApi* hf;
static HfMod* g_mod;
static uintptr_t g_game;
static double g_elapsed;

static ExoSettings g_set;
static ExoState g_state;
static float g_sprintSecs;   /* 0.0.91: seconds sprinting with the boost on since the last battery line */
static float g_aimSecs;      /* 0.0.92: seconds moving aimed / shooting / walking with the boost on, the same */
static LONG g_aimSeenN = -1; static double g_aimSeenAt = -10.0;   /* 0.0.92: the locomotion hook's count, when it last moved */
static HfRef g_pack, g_rack;
static uint32_t g_type;
static HfEntityDef g_packDef, g_rackDef;
static uint64_t g_payload[2];
static HfEditorEntity g_editorEntities[2];
static volatile LONG g_jumpDirty;

/* platform (the harness swaps these) */
static int RealKey(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
static int RealFocused(void)
{
    DWORD id = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &id);
    return id == GetCurrentProcessId();
}
static const CoApi* RealOverlay(void)
{
    HMODULE m = GetModuleHandleA("cookie_overlay.dll");
    CoGetApi get = m ? (CoGetApi)(void*)GetProcAddress(m, "cookie_overlay_api") : NULL;
    const CoApi* co = get ? get() : NULL;
    return co && co->version >= 1 && co->size >= sizeof(CoApi) ? co : NULL;
}
static int (*KeyDown)(int vk) = RealKey;
static int (*Focused)(void) = RealFocused;
static const CoApi* (*FindOverlay)(void) = RealOverlay;

static void Log(const char* fmt, ...)
{
    char text[640];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof text, fmt, ap);
    va_end(ap);
    hf->log(g_mod, "[%7.1fs] %s", g_elapsed, text);
}
static void Status(const char* text)
{
    static char last[192];
    if (strcmp(last, text) == 0) return;
    snprintf(last, sizeof last, "%s", text);
    if (hf->size >= offsetof(HfApi, set_status) + sizeof(void*)) hf->set_status(g_mod, text);
}

/* ---- reading the game (read only; layouts from HellForge's own loader, build 25480438) ------------------------------ */
static int Rd(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && hf->read(a, out, n) == 0; }
static uint32_t U32(uintptr_t a, uint32_t fallback) { uint32_t v; return Rd(a, &v, 4) ? v : fallback; }
static int Ptr(uintptr_t a, uintptr_t* out)
{
    uint64_t v = 0;
    if (!Rd(a, &v, 8) || v < 0x10000) return 0;
    *out = (uintptr_t)v;
    return 1;
}
/* The game's u32 hash maps: {u64 buckets, u32 capacity, u32 empty key, u32 multiplier}, buckets {u32 key, u32 value}. */
static int Map(uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20];
    uint64_t buckets; uint32_t capacity, empty, multiplier;
    if (key == 0 || !Rd(header, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 1048576u) return 0;
    uint32_t start = key * multiplier, probes = capacity < 4096u ? capacity : 4096u;
    for (uint32_t i = 0; i < probes; i++)
    {
        uint32_t pair[2];
        if (!Rd((uintptr_t)(buckets + (uint64_t)((start + i) % capacity) * 8), pair, 8)) return 0;
        if (pair[0] == key) { if (pair[1] == 0xFFFFFFFFu) return 0; *value = pair[1]; return 1; }
        if (pair[0] == empty) return 0;
    }
    return 0;
}
static int Finite3(const float* v) { return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]); }

/* ---- an entity's record: the game's own lookup (0.0.46) ---------------------------------------------------------------
 * Up to 0.0.45 a record was read where the game's code keeps it: EntityManager +0xF1AEB0 (the entity map) and +0xF32F18
 * (the records, 24 bytes each). HellForge 0.5 (SDK 20) moves both when it loads, to make room for more entities (its
 * modloader.log: "entity table: 4096 records a world (the game's 2048) and entity maps of 8192 slots, behind the Game
 * block"), and rewrites the game's code to match. The fixed offsets then hold stale data: this mod was handed the right
 * entity (entity_of_network), could not name it, and said "no Helldiver" through five missions on 2026-11-22, while the
 * same 0.0.45 had found it that afternoon under the SDK 16 loader, which leaves the records where they are. The game's
 * own lookup follows the move (HellForge's docs/modding/hooks.md, "Fields a mod moved"); Attach Proof 0.5.2 found the
 * Helldiver and the pack through it in one of those missions. It is the function the lights' fill has called since
 * 0.0.17, compared with the same bytes first. */
#define LF_DESCRIPTOR 0xFD9D40u   /* entity -> its record (+0x0 the resource, +0x8 the entity, +0xC the unit, 0 none yet, +0x14 bit 0: this machine has AUTHORITY over it; until 1.0.4 read as "it has a unit"); proven in game by Veins Proof */
#define LF_DESCRIPTOR_PIN "48 83 EC 08 3B 0D 02 9F 4A 02 0F 84 9B 00 00 00 4C 8B 15 41 22 49 02 45 33 C0 48 89 5C 24 10 48"
typedef const uint8_t* (*LfDescriptorFn)(uint32_t entity);
static LfDescriptorFn EntityRecord;   /* the game's, unless a test puts its own here */
static int g_recordChecked, g_recordOff;
/* An entity's resource (what it is), or 0. */
static uint64_t ResourceOf(uint32_t entity)
{
    uint64_t resource;
    if (entity == 0 || entity == 0xFFFFFFFFu || !g_game) return 0;
    if (!g_recordChecked)   /* once: the bytes there are the function that was read, or nothing is called */
    {
        g_recordChecked = 1;
        g_recordOff = hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL || !hf->code_matches(g_game + LF_DESCRIPTOR, LF_DESCRIPTOR_PIN);
        if (g_recordOff) Log("finding you: OFF for this session: the game's entity lookup (game.dll+0x%X) is not the code read on 2026-11-20, so no entity can be named and no Helldiver is found", LF_DESCRIPTOR);
    }
    if (g_recordOff) return 0;
    const uint8_t* d = (EntityRecord != NULL ? EntityRecord : (LfDescriptorFn)(g_game + LF_DESCRIPTOR))(entity);
    return d != NULL && U32((uintptr_t)d + 0x8u, 0) == entity && Rd((uintptr_t)d, &resource, 8) ? resource : 0;
}
/* This machine's player's Helldiver, spawned, or 0. */
static uint32_t LocalAvatar(void)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(g_mod), user = (uintptr_t)hf_global_LocalUser(g_mod);
    uint64_t local = 0;
    if (!pm || !user || !Rd(user + 0xB398u, &local, 8) || local == 0) return 0;
    uint32_t count = U32(pm + 0x84u, 99);
    if (count > 4) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t peer = 0;
        if (!Rd(pm + 0x2C8u + 0x38u * i, &peer, 8) || peer != local) continue;
        if (U32(pm + 0x2E0u + 0x38u * i, 0) != 3) return 0;   /* lifecycle: 3 spawned */
        uint32_t network = U32(pm + 0x3A8u + 0x20u * i, 0x7FFF);
        if (network == 0x7FFF) return 0;
        uint32_t entity = hf->entity_of_network(g_mod, network);
        return entity != 0xFFFFFFFFu && entity != 0 && ResourceOf(entity) == EXO_AVATAR ? entity : 0;
    }
    return 0;
}
/* 0.0.54: the other players' Helldivers, spawned (up to 3): how many. */
static int OtherAvatars(uint32_t* out, int max)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(g_mod), user = (uintptr_t)hf_global_LocalUser(g_mod);
    uint64_t local = 0;
    int n = 0;
    if (!pm || !user || !Rd(user + 0xB398u, &local, 8) || local == 0) return 0;
    uint32_t count = U32(pm + 0x84u, 99);
    if (count > 4) return 0;
    for (uint32_t i = 0; i < count && n < max; i++)
    {
        uint64_t peer = 0;
        if (!Rd(pm + 0x2C8u + 0x38u * i, &peer, 8) || peer == 0 || peer == local) continue;
        if (U32(pm + 0x2E0u + 0x38u * i, 0) != 3) continue;   /* lifecycle: 3 spawned */
        uint32_t network = U32(pm + 0x3A8u + 0x20u * i, 0x7FFF);
        if (network == 0x7FFF) continue;
        uint32_t entity = hf->entity_of_network(g_mod, network);
        if (entity != 0xFFFFFFFFu && entity != 0 && ResourceOf(entity) == EXO_AVATAR) out[n++] = entity;
    }
    return n;
}
/* 0.0.55: the Helldiver of the player a peer id names (a mod-channel message's sender), or 0. */
static uint32_t AvatarOfPeer(uint64_t peerId)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(g_mod);
    if (!pm || peerId == 0) return 0;
    uint32_t count = U32(pm + 0x84u, 99);
    if (count > 4) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t peer = 0;
        if (!Rd(pm + 0x2C8u + 0x38u * i, &peer, 8) || peer != peerId) continue;
        if (U32(pm + 0x2E0u + 0x38u * i, 0) != 3) return 0;
        uint32_t network = U32(pm + 0x3A8u + 0x20u * i, 0x7FFF);
        if (network == 0x7FFF) return 0;
        uint32_t entity = hf->entity_of_network(g_mod, network);
        return entity != 0xFFFFFFFFu && entity != 0 && ResourceOf(entity) == EXO_AVATAR ? entity : 0;
    }
    return 0;
}
/* The backpack entity on a Helldiver's back (0 none). */
static uint32_t BackpackOf(uint32_t avatar)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(g_mod), records;
    uint32_t index;
    if (!inv || !Map(inv + 0x28u, avatar, &index) || index >= 0x10000u || !Ptr(inv + 0x50u, &records)) return 0;
    return U32(records + (uintptr_t)index * 0x30u + 0x0Cu, 0);
}

#include "exo_key.h"      /* 1.0.3: the switch, the game's own backpack action: KeyHook / KeyPressed */
#include "exo_frames.h"   /* 0.0.48: the frames' driver (Attach Proof's, moved in): FramesInit / FramesTick / FramesOut */
#include "exo_squat_draw.h"   /* 0.0.53: the jump's squat drawn on your bones: SdTick / SdBegin / SdJumped */
static void SquatAnimLaunch(void);   /* 0.0.68: below, after the jump */
static int VelocityOf(uint32_t entity, float v[3])
{
    uintptr_t mm = (uintptr_t)hf_global_MotionManager(g_mod), descriptors, descriptor, records;
    uint32_t index;
    if (!mm || !Map(mm + 0x48A0u, entity, &index) || index >= U32(mm + 0x4880u, 0) || index >= 0x10000u ||
        !Ptr(mm + 0x48B8u, &descriptors) || !Ptr(descriptors + (uintptr_t)index * 8, &descriptor) ||
        U32(descriptor + 8, 0) != entity || !(U32(descriptor + 0x14u, 0) & 1u) || !Ptr(mm + 0x48C8u, &records)) return 0;
    return Rd(records + (uintptr_t)index * 0x84u, v, 12) && Finite3(v);
}
/* 0.0.14: the Helldiver's stamina, 0..1 (read only: where One Truest Flag reads it), to tell a tired Helldiver from a boost that fails. */
static int StaminaOf(uint32_t avatar, float* out)
{
    uintptr_t m;
    uint32_t index;
    float v;
    if (!g_game || !avatar || !Ptr(g_game + 0x3326D20u, &m) || !Map(m + 0xF8u, avatar, &index) || index >= 0x1000u ||
        !Rd(m + 0x547854u + (uintptr_t)index * 0x78u, &v, 4) || !(v >= 0.0f && v <= 1.001f)) return 0;
    *out = v;
    return 1;
}
static int AbilityOf(uint32_t entity, uint32_t* id, int* active)
{
    uintptr_t m, records;
    uint32_t index;
    uint8_t b[0x14];
    if (!g_game || !Ptr(g_game + 0x3326640u, &m) || !Map(m + 0x18u, entity, &index) || index >= 0x100000u || !Ptr(m + 0x38u, &records) ||
        !Rd(records + (uintptr_t)index * 0xE0u, b, sizeof b)) return 0;
    memcpy(id, b, 4);
    *active = b[0x10] != 0;
    return 1;
}

/* ---- the settings file ---------------------------------------------------------------------------------------------- */
static FILETIME g_settingsTime;
static double g_nextSettings;
static int g_settingsSeen;

static int SettingsPath(wchar_t* path, int size)
{
    char utf8[1024];
    snprintf(utf8, sizeof utf8, "%s\\%s", hf->mod_folder(g_mod), EXO_SETTINGS_FILE);
    return MultiByteToWideChar(CP_UTF8, 0, utf8, -1, path, size) > 0;
}
/* Rereads the file when its time changed. 1: the settings changed. */
static int LoadSettings(int first)
{
    wchar_t path[1024];
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!SettingsPath(path, 1024) || !GetFileAttributesExW(path, GetFileExInfoStandard, &info))
    {
        if (first) Log("settings: %s not found in the mod's folder: built-in defaults", EXO_SETTINGS_FILE);
        return 0;
    }
    if (g_settingsSeen && CompareFileTime(&info.ftLastWriteTime, &g_settingsTime) == 0) return 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;   /* the editor is saving: next second */
    static char text[131072];   /* 0.0.63: was 16384, and the file had grown to 17.9 KB: lights, light_fill, log_every, anim_boost past the cut were never read */
    DWORD got = 0;
    BOOL ok = ReadFile(file, text, sizeof text - 1, &got, NULL);
    CloseHandle(file);
    if (!ok) return 0;
    text[got] = 0;
    if (got >= sizeof text - 1) Log("settings: %s is %lu bytes or more: only the first %lu are read (the rest stays at the defaults)", EXO_SETTINGS_FILE, (unsigned long)got, (unsigned long)got);
    g_settingsTime = info.ftLastWriteTime;
    g_settingsSeen = 1;
    const char* body = (got >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) ? text + 3 : text;
    ExoSettings next;
    char bad[200];
    ExoDefaults(&next);
    int unknown = ExoParse(&next, body, bad, sizeof bad);
    if (unknown) Log("settings: %d line(s) not understood (%s)", unknown, bad);
    if (!first && memcmp(&next, &g_set, sizeof next) == 0) return 0;
    g_set = next;
    Log("settings%s: key %s, route %d, speed x%.2f (sprint x%.2f), drain %.1f (sprint x%.2f, aim/walk x%.2f, standing %.1f) / refill %.1f %%/s, restart %.0f%%, spin %.2f s, "
        "jump launch x%.2f takeoff x%.2f sustain x%.2f forward x%.2f, recharge %.1f s, jump cost %.0f%%%s, sounds %s at %.0f%%, steps %d (x%.2f loud, servo x%.2f, pace x%.2f)", first ? "" : " reloaded", g_set.key_name, g_set.route,
        (double)g_set.speed, (double)g_set.sprint_speed, (double)g_set.drain, (double)g_set.drain_sprint, (double)g_set.drain_aim, (double)g_set.drain_idle, (double)g_set.refill, (double)g_set.restart, (double)g_set.spin,
        (double)g_set.jump_launch, (double)g_set.jump_takeoff, (double)g_set.jump_sustain, (double)g_set.jump_forward, (double)g_set.recharge, (double)g_set.jump_cost,
        g_set.jump_needs_on ? " (only while the exo is on)" : "", g_set.sounds ? "on" : "off", (double)(g_set.volume * 100.0f), g_set.steps, (double)g_set.step_volume, (double)g_set.step_servo, (double)g_set.step_rate);
    return 1;
}

/* ---- the pack's own records ----------------------------------------------------------------------------------------- */
static HfJumppack g_jumpStock, g_jumpWrote;
static HfRecharge g_rechargeStock, g_rechargeWrote;
static int g_haveJump, g_haveRecharge, g_entitiesReady;
static int g_holding;   /* 0.0.19: the pack's own cooldown is held (JumpHold) */
static int Probing(void);
static void KdRelease(const char* why);   /* 0.0.21 */
static int g_hudOn;      /* 0.0.53: our recharge record's time is the HUD bar's (ExoHudBar), g_hudT */
static float g_hudT;
static float RechargeTime(void) { return Probing() ? 3.0f : g_hudOn ? g_hudT : g_holding ? EXO_HOLD_SPAN : g_set.recharge > 0.0f ? g_set.recharge : g_rechargeStock.time; }
static int g_jumpBlocked;   /* 0.0.12: not enough battery for a jump */
static float g_jumpLaunch, g_jumpTakeoff;   /* our jump's launch and takeoff hop as set, before any block: what the speed rule measures against */

/* Our pack's jump = the stock values x the settings' multipliers. Stock is what the record holds whenever it is not what
 * we last wrote (the first time, and after the game reloads its data). Packs called in afterwards have it (expected). */
static int g_jumpDumped;
static void FlameTest(HfJumppack* j);
/* 0.0.15: the measuring run of the pack's lights (see Lights): one step a jump. */
typedef struct LightStep { uint32_t at; float value; } LightStep;
#define LIGHT_STEPS 5
static const LightStep g_lightSteps[LIGHT_STEPS] = {{0, 0.0f}, {0x80, 0.5f}, {0x84, 0.5f}, {0x78, 0.5f}, {0x7C, 0.5f}};
static int g_probe = -1;   /* -1 not begun, 0 .. 4 the step, 5 done */
static double g_probeAt;
static int Probing(void) { return g_probe >= 0 && g_probe < LIGHT_STEPS; }
/* 0.0.17 (lights = 3): what the game itself does with the bars, read from game.dll 25480438 at 0x9B4560 (the Jump Pack's
 * light update, for every pack): for each mesh of the pack's unit and each material of the mesh
 *     set_vector3(material, 0xC985395A, colour);  set_vector3(material, 0xA26623EB, colour);
 *     set_scalar(material, the name at record +0x74, the recharge's fraction);
 * colour = the three floats at +0x78 of the jump record (1 1 0) or those at +0x84 (1 0 0, while it recharges). These
 * are the unit's own live materials: the numbers of the material resource, which lights = 2 wrote, are only what a new
 * unit starts from, so nothing showed. Hence: both colours of OUR record are the battery's, and when the mod sets the
 * fill itself (LightFill) the record names a fill no material has, as the pack's body material never had one. */
#define LIGHT_NAME 0xE139131Eu
#define LIGHT_NO_NAME 0x0E0C0B17u
static float g_lightRgb[3];
static int g_lightOwn, g_lightNoFill, g_lightStrange;
static void LightRecord(HfJumppack* j)
{
    uint32_t name;
    if (!g_lightOwn) return;
    memcpy(&name, (const uint8_t*)&g_jumpStock + 0x74, 4);
    if (name != LIGHT_NAME)   /* not the record that was read: nothing of it is touched */
    {
        if (!g_lightStrange) Log("lights: the jump record names %08x at +0x74, not the bars' fill %08x: its colours are left alone", name, LIGHT_NAME);
        g_lightStrange = 1;
        return;
    }
    memcpy((uint8_t*)j + 0x78, g_lightRgb, 12); memcpy((uint8_t*)j + 0x84, g_lightRgb, 12);
    name = g_lightNoFill ? LIGHT_NO_NAME : LIGHT_NAME;
    memcpy((uint8_t*)j + 0x74, &name, 4);
}
/* ---- 0.0.58: the Jump Pack's jet sounds off our pack ------------------------------------------------------------------
 * The user (11-24): "takeoff and landing sounds replaced with fitting ones not the jumppacks sounds". Read in game.dll
 * 25480438: the jump record's ids are abilities the pack runs, each with its sound built in: +0x48 2057 the start (its
 * whoosh), +0x54 2060 the launch (sound 0x83833049, then effects 0xD89F5D3C / 0x85EB23B9), +0x5C 2061 the brake before
 * the ground (sound 0xBAE448CE, the same effects). An id of 0 is skipped (game+0x9B6561). Ability 2055 (0x110DF30) starts
 * the same two effects with no sound: the launch becomes 2055, so whatever it shows stays and jump_detect 3 still sees one
 * launch id. The brake is skipped (0), not 2055: two abilities with one id would count the brake as a second jump (the
 * battery paid twice), and the thruster flame is out of our row already (flames = 0). The start's 2057 is skipped too.
 * The ready (2058) and refused (2059) cues and 2062 (stops the effects, silent) are left. The mod's own jump_*.wav and
 * land_*.wav play as before. Only while the stock record holds the ids this build was read with; OUR record only. */
#define JET_START 2057u
#define JET_LAUNCH 2060u
#define JET_BRAKE 2061u
#define JET_SILENT 2055u
static char g_jetLast[300];   /* the last line said: said again only when it changes */
static void JetSay(const char* line) { if (strcmp(line, g_jetLast) != 0) { snprintf(g_jetLast, sizeof g_jetLast, "%s", line); Log("%s", line); } }
static void JetSounds(HfJumppack* j)
{
    static const struct { uint16_t at; uint32_t stock, quiet; const char* what; } kJet[3] = {
        {0x48, JET_START, 0, "start"}, {0x54, JET_LAUNCH, JET_SILENT, "launch"}, {0x5C, JET_BRAKE, 0, "brake"}};
    char done[160] = "", odd[96] = "";
    if (g_set.jet_sounds) { JetSay("jet sounds: the Jump Pack's own (jet_sounds = 1)"); return; }
    for (int n = 0; n < 3; n++)
    {
        uint32_t stock, quiet = kJet[n].quiet;
        memcpy(&stock, (const uint8_t*)&g_jumpStock + kJet[n].at, 4);
        if (stock != kJet[n].stock) { snprintf(odd + strlen(odd), sizeof odd - strlen(odd), " %s (+0x%02x holds %u)", kJet[n].what, kJet[n].at, stock); continue; }
        memcpy((uint8_t*)j + kJet[n].at, &quiet, 4);
        snprintf(done + strlen(done), sizeof done - strlen(done), " %s %u -> %u", kJet[n].what, stock, quiet);
    }
    char line[300];
    snprintf(line, sizeof line, "jet sounds: off on our pack:%s%s%s", done[0] ? done : " nothing", odd[0] ? "; not as this build read them, left alone:" : "", odd);
    JetSay(line);
}

static void ApplyJump(void)
{
    HfJumppack* j = hf_record(g_mod, g_pack, HfJumppack);
    HfRecharge* r = hf_record(g_mod, g_pack, HfRecharge);
    if (j == NULL) { Log("jump: our pack has no JumppackComponentData record of its own (%s): its jump stays the Jump Pack's", hf->last_log(g_mod)); }
    else
    {
        if (!g_haveJump || memcmp(j, &g_jumpWrote, sizeof *j) != 0)
        {
            g_jumpStock = *j; g_haveJump = 1;
            Log("jump stock: launch %.3f over %.3f s (forward %.3f), sustain thrust %.3f for %.3f s (forward %.3f, delay %.3f, start %.3f, cutoff %.3f), "
                "air control %.3f / max %.3f, takeoff %.3f (alt %.3f, forward %.3f)", (double)j->vertical_launch_velocity, (double)j->launch_duration,
                (double)j->launch_forward_ratio, (double)j->sustain_thrust, (double)j->sustain_duration, (double)j->sustain_forward_ratio,
                (double)j->sustain_start_delay, (double)j->sustain_start_speed, (double)j->sustain_cutoff_speed, (double)j->air_control_acceleration,
                (double)j->air_control_max_speed, (double)j->takeoff_speed, (double)j->takeoff_speed_alternate_stance, (double)j->takeoff_forward_speed);
            if (!g_jumpDumped)   /* once: the whole record, to find what the fields without a name hold (the thruster flames, 0.0.3) */
            {
                g_jumpDumped = 1;
                const uint8_t* b = (const uint8_t*)j;
                for (size_t at = 0; at < sizeof *j; at += 40)
                {
                    char hex[40 * 2 + 1];
                    size_t n = sizeof *j - at < 40 ? sizeof *j - at : 40;
                    for (size_t k = 0; k < n; k++) snprintf(hex + k * 2, 3, "%02x", b[at + k]);
                    Log("jump record +0x%02x: %s", (unsigned)at, hex);
                }
            }
        }
        *j = g_jumpStock;
        j->vertical_launch_velocity *= g_set.jump_launch;
        j->takeoff_speed *= g_set.jump_takeoff;
        j->takeoff_speed_alternate_stance *= g_set.jump_takeoff;
        /* 1.0.1 (the user, 12-22: "jumping broke"): the game hops at this speed instead of takeoff_speed when the Helldiver is hurt or
         * out of breath (game.dll+0xA6441B: the avatar's strain tier, +0x546AE4, 4 or more; 0x834690 sets it from the stamina, and to 5
         * under a health threshold). Stock 1.5 m/s is 0.31 s in the air; the squat holds the jump 0.36 s, so the pack fired with the
         * feet down and nothing rose (log 80a27740: jumps 4 to 9, after two hits of 30). The same hop as a fit Helldiver's. Our row only. */
        if (j->takeoff_speed_alternate_stance < j->takeoff_speed) j->takeoff_speed_alternate_stance = j->takeoff_speed;
        j->sustain_thrust *= g_set.jump_sustain;
        j->air_control_acceleration *= g_set.jump_air;   /* 0.0.27 */
        j->launch_forward_ratio *= g_set.jump_forward;
        j->sustain_forward_ratio *= g_set.jump_forward;
        j->takeoff_forward_speed *= g_set.jump_forward;
        /* 0.0.45: in a jump's first sustain_duration the game switches the flight off when the Helldiver moves slower than
         * sustain_cutoff_speed (game.dll+0x9B56E1..0x9B56FE). The game's own jump has the takeoff kick in hand by then; the
         * squat's held jump starts from standing, and when the kick lands an update late the flight was cut: three jumps of
         * the 50e4ff play paid the battery and stayed on the ground. Our row only. */
        j->sustain_cutoff_speed *= g_set.jump_cutoff;
        /* 0.0.85 (the user, 11-27, the landing smoke: "before touchdown like i still have thrusters", a dust cloud on the
         * ground): the sustain (brake) phase still began with its thrust at 0 (stock: after 1 s, for 1 s). jump_brake 0 = it
         * never begins: no time for it, and a start long after any landing. Our row only. */
        if (!g_set.jump_brake) { j->sustain_duration = 0.0f; j->sustain_start_delay = 600.0f; }
        g_jumpLaunch = j->vertical_launch_velocity; g_jumpTakeoff = j->takeoff_speed;
        if (g_jumpBlocked)   /* 0.0.12: the jump has no push until the battery has enough for one (never changed in mid-air: see Tick) */
        {
            j->vertical_launch_velocity = 0.0f; j->sustain_thrust = 0.0f;
            j->takeoff_speed = 0.0f; j->takeoff_speed_alternate_stance = 0.0f; j->takeoff_forward_speed = 0.0f;
        }
        if (Probing() && g_lightSteps[g_probe].at) memcpy((uint8_t*)j + g_lightSteps[g_probe].at, &g_lightSteps[g_probe].value, 4);
        LightRecord(j);
        int flames = 0;   /* the thruster flame, wherever the stock record names it (0.0.5; unproven until a jump is seen in game) */
        char where[96] = "";
        for (size_t at = 0; at + 8 <= sizeof *j; at += 4)
        {
            uint64_t v;
            memcpy(&v, (const uint8_t*)&g_jumpStock + at, 8);
            if (v != EXO_FLAME) continue;
            flames++;
            snprintf(where + strlen(where), sizeof where - strlen(where), " +0x%02x", (unsigned)at);
            if (!g_set.flames) memset((uint8_t*)j + at, 0, 8);
        }
        if (flames) Log("jump flame: effect %016llx is named at%s of the jump record: %s", (unsigned long long)EXO_FLAME, where, g_set.flames ? "kept (flames = 1)" : "taken out");
        else Log("jump flame: effect %016llx is not named in the jump record, so the flames stay (something else starts them)", (unsigned long long)EXO_FLAME);
        JetSounds(j);   /* 0.0.58 */
        FlameTest(j);
        g_jumpWrote = *j;
        Log("jump set: launch %.3f (forward %.3f), sustain thrust %.3f (forward %.3f), takeoff %.3f (alt %.3f, forward %.3f), cutoff %.3f",
            (double)j->vertical_launch_velocity, (double)j->launch_forward_ratio, (double)j->sustain_thrust, (double)j->sustain_forward_ratio,
            (double)j->takeoff_speed, (double)j->takeoff_speed_alternate_stance, (double)j->takeoff_forward_speed, (double)j->sustain_cutoff_speed);
    }
    if (r == NULL) Log("recharge: our pack has no RechargeComponentData record of its own (%s)", hf->last_log(g_mod));
    else
    {
        if (!g_haveRecharge || memcmp(r, &g_rechargeWrote, sizeof *r) != 0) { g_rechargeStock = *r; g_haveRecharge = 1; Log("recharge stock: %.2f s", (double)r->time); }
        r->time = RechargeTime();
        g_rechargeWrote = *r;
        Log("recharge set: %.2f s", (double)r->time);
    }
}

static void GroundIcon(HfMod* mod);   /* 0.0.48 */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack);
    if (rack != NULL)
    {
        uint64_t was0 = rack->slot0_item, was1 = rack->slot1_item;
        rack->slot0_item = g_pack;
        rack->slot1_item = g_pack;
        hf->log(mod, "rack: slot 0 %016llx -> %016llx, slot 1 %016llx -> %016llx, %u spawn", (unsigned long long)was0,
            (unsigned long long)rack->slot0_item, (unsigned long long)was1, (unsigned long long)rack->slot1_item, rack->spawn_count);
    }
    else hf->log(mod, "the rack has no record of its own (%s): the pod would deliver the vanilla Jump Pack", hf->last_log(mod));
    GroundIcon(mod);   /* 0.0.48 */
    g_entitiesReady = 1;
    InterlockedExchange(&g_jumpDirty, 1);   /* the jump values are set on the game thread */
}

/* ---- the flame experiment (0.0.9) ----------------------------------------------------------------------------------- */
/* The second and third tests showed the flame effect is not named in the jump record. Its unnamed fields are a number
 * (59), six ids in a row (2057 .. 2062: abilities, by their range) and two 32-bit name hashes. `flame_test` zeroes any of
 * them in OUR record only, to see in game which one starts the flames (and what else it takes with it). A field is only
 * touched while the stock record holds the value this build was read with. */
static const struct { uint16_t at; uint32_t expect; } kFlameFields[9] = {
    {0x44, 59}, {0x48, 2057}, {0x4C, 2058}, {0x50, 2059}, {0x54, 2060}, {0x58, 0x4CCB322Cu}, {0x5C, 2061}, {0x60, 2062}, {0x74, 0xE139131Eu}};
static void FlameTest(HfJumppack* j)
{
    char done[200] = "", skipped[120] = "";
    for (int n = 1; n <= 9; n++)
    {
        if (!(g_set.flame_test & (1 << n))) continue;
        uint32_t stock;
        memcpy(&stock, (const uint8_t*)&g_jumpStock + kFlameFields[n - 1].at, 4);
        if (stock != kFlameFields[n - 1].expect) { snprintf(skipped + strlen(skipped), sizeof skipped - strlen(skipped), " %d", n); continue; }
        memset((uint8_t*)j + kFlameFields[n - 1].at, 0, 4);
        snprintf(done + strlen(done), sizeof done - strlen(done), " %d (+0x%02x, was %u)", n, kFlameFields[n - 1].at, stock);
    }
    if (g_set.flame_test) Log("flame test: zeroed in OUR jump record:%s%s%s", done[0] ? done : " nothing", skipped[0] ? "; not as expected, left alone:" : "", skipped);
}

/* And a search of the game's memory for the flame effect's id, once, on a slow worker thread, when the pack is first
 * worn: where it is named tells what starts it. Reads through ReadProcessMemory, so a page that goes away is skipped.
 * File mappings are left out (reading them would pull the game's archives off the disk). The worker never logs. */
#define HUNT_MAX 24
typedef struct HuntHit { uintptr_t at, base; uint32_t kind; uint8_t around[112]; } HuntHit;   /* around: 48 bytes before, the id, 56 after */
static HuntHit g_hunt[HUNT_MAX];
static volatile LONG g_huntHits, g_huntDone;
static uint64_t g_huntBytes;
static DWORD g_huntMs;
static uint8_t g_huntBuf[(1u << 20) + 8];
static int g_huntStarted;

/* 0.0.12: the fourth test's search found the flame effect in a table nobody has named: two entries (one per thruster)
 * 80 bytes apart, the same bytes twice in one block of memory. One copy is the Jump Pack's row, the other the row
 * HellForge made for our pack. Which is ours is PROVEN before anything is written: a component table is index rows
 * {entity id, row number, flags} followed by the rows, so our entity's index row and the Jump Pack's, found just before
 * the copies, must give row numbers whose distance divides the distance between the copies into one sane row size,
 * with the rows starting right where the index ends. Exactly one answer, or nothing is touched. */
#define FLAME_OURS_MAX 4
#define FLAME_ROWS 256
typedef struct FlameProof
{
    int state;   /* 0 not searched, 1 proven, -1 no two copies in one block, -2 no index rows that fit, -3 more than one answer, -4 the row changed */
    int count, pairs, rowsOurs, rowsStock, fits;
    uintptr_t ours[FLAME_OURS_MAX], stock[FLAME_OURS_MAX], rowOurs, rowStock;
    uint8_t after[FLAME_OURS_MAX][48];   /* what follows the id in our row: checked again before every write */
    uint32_t recOurs, recStock, stride;
} FlameProof;
static FlameProof g_flame;
static uint64_t g_huntOurs, g_huntStock;   /* the two entity ids, set on the game thread before the search starts */
typedef struct FlameRow { uintptr_t at; uint32_t rec; } FlameRow;
static FlameRow g_flameRows[2][FLAME_ROWS];

/* The index rows of the two entities in the 32 MB before `a` (the same block only), the nearest FLAME_ROWS of each. */
static void FlameRows(HANDLE self, uintptr_t base, uintptr_t a, int count[2])
{
    const uint64_t ids[2] = {g_huntOurs, g_huntStock};
    uintptr_t lo = a - base > ((uintptr_t)32 << 20) ? a - ((uintptr_t)32 << 20) : base;
    count[0] = count[1] = 0;
    for (uintptr_t at = lo & ~(uintptr_t)7; at + 16 <= a; at += (1u << 20) - 16)   /* chunks overlap by a row */
    {
        size_t n = a - at < (1u << 20) ? (size_t)(a - at) : (1u << 20);
        SIZE_T got = 0;
        if (!ReadProcessMemory(self, (void*)at, g_huntBuf, n, &got) || got != n) continue;
        for (size_t p = 0; p + 16 <= n; p += 8)
        {
            uint64_t v; memcpy(&v, g_huntBuf + p, 8);
            for (int w = 0; w < 2; w++)
            {
                if (v != ids[w] || ids[w] == 0) continue;
                FlameRow* rows = g_flameRows[w];
                if (count[w] > 0 && rows[(count[w] - 1) % FLAME_ROWS].at == at + p) continue;   /* seen in the overlap */
                rows[count[w] % FLAME_ROWS].at = at + p;
                memcpy(&rows[count[w] % FLAME_ROWS].rec, g_huntBuf + p + 8, 4);
                count[w]++;
            }
        }
    }
}
static void FlameProve(HANDLE self)
{
    FlameProof* f = &g_flame;
    memset(f, 0, sizeof *f);
    LONG n = g_huntHits, pa = -1, pb = -1;
    uint32_t stride = 0;
    for (LONG i = 0; i < n; i++)
        for (LONG k = 0; k < n; k++)
        {
            const HuntHit *a = &g_hunt[i], *b = &g_hunt[k];
            if (b->base != a->base || b->at <= a->at || memcmp(a->around, b->around, sizeof a->around) != 0) continue;
            f->pairs++;
            int count[2];
            FlameRows(self, a->base, a->at, count);
            f->rowsOurs += count[0]; f->rowsStock += count[1];
            uint64_t d = b->at - a->at;
            for (int x = 0; x < count[0] && x < FLAME_ROWS; x++)
                for (int y = 0; y < count[1] && y < FLAME_ROWS; y++)
                {
                    const FlameRow *o = &g_flameRows[0][x], *s = &g_flameRows[1][y];
                    uintptr_t first = o->at < s->at ? o->at : s->at, last = o->at < s->at ? s->at : o->at;
                    if ((last - first) % 16 != 0 || last - first > 16u * 131072u || o->rec <= s->rec) continue;
                    uint64_t rows = o->rec - s->rec;
                    if (d % rows != 0) continue;
                    uint64_t size = d / rows;
                    if (size < 64 || size > 65536 || size % 4 != 0 || (uint64_t)s->rec * size >= a->at - a->base) continue;
                    uintptr_t top = a->at - (uintptr_t)((uint64_t)s->rec * size);   /* the rows start at or before here, less than one row before */
                    if (last + 16 > top || first + 16u * 131072u + size <= top) continue;
                    if (f->fits > 0 && ((uint32_t)size != stride || pa != i)) { if ((uint32_t)size != stride) { f->state = -3; return; } continue; }
                    if (f->fits++ == 0) { stride = (uint32_t)size; pa = i; pb = k; f->rowOurs = o->at; f->rowStock = s->at; f->recOurs = o->rec; f->recStock = s->rec; }
                }
        }
    if (f->pairs == 0) { f->state = -1; return; }
    if (f->fits == 0) { f->state = -2; return; }
    f->stride = stride;
    uint64_t d = g_hunt[pb].at - g_hunt[pa].at;
    for (LONG i = 0; i < n && f->count < FLAME_OURS_MAX; i++)   /* every copy of the id in our row: the same bytes, the same distance on */
        for (LONG k = 0; k < n; k++)
        {
            if (g_hunt[k].base != g_hunt[pa].base || g_hunt[i].base != g_hunt[pa].base || g_hunt[i].at - g_hunt[k].at != d || g_hunt[i].at <= g_hunt[k].at ||
                memcmp(g_hunt[i].around, g_hunt[k].around, sizeof g_hunt[i].around) != 0) continue;
            f->ours[f->count] = g_hunt[i].at; f->stock[f->count] = g_hunt[k].at;
            memcpy(f->after[f->count], g_hunt[i].around + 56, 48);
            f->count++;
            break;
        }
    f->state = f->count > 0 ? 1 : -2;
}
/* On the game thread: the flame effect in OUR row follows `flames` (0: none). The row is checked before every write. */
static int g_flameLines;
static void FlameApply(void)
{
    if (g_flame.state != 1) return;
    HANDLE self = GetCurrentProcess();
    const uint64_t id = EXO_FLAME, none = 0, want = g_set.flames ? id : none;
    int changed = 0, odd = 0, stockOk = 0;
    uint64_t have[FLAME_OURS_MAX];
    for (int i = 0; i < g_flame.count; i++)   /* first all of it is checked: one place that is not what it was, and nothing is written */
    {
        uint8_t now[56];
        SIZE_T got = 0;
        have[i] = 1;
        if (!ReadProcessMemory(self, (void*)g_flame.ours[i], now, sizeof now, &got) || got != sizeof now) { odd++; continue; }
        memcpy(&have[i], now, 8);
        if ((have[i] != id && have[i] != none) || memcmp(now + 8, g_flame.after[i], 48) != 0) odd++;
    }
    if (odd) { g_flame.state = -4; if (g_flameLines++ < 40) Log("flames: our pack's row is not what it was (%d of %d place(s)): left alone from here on", odd, g_flame.count); return; }
    for (int i = 0; i < g_flame.count; i++)
    {
        uint64_t s = 0;
        SIZE_T got = 0;
        if (have[i] != want && WriteProcessMemory(self, (void*)g_flame.ours[i], &want, 8, &got) && got == 8) changed++;
        if (ReadProcessMemory(self, (void*)g_flame.stock[i], &s, 8, &got) && got == 8 && s == id) stockOk++;
    }
    if (changed && g_flameLines++ < 40) Log("flames: %s in our pack's own row, %d place(s); the Jump Pack's row still names the effect in %d of %d",
        g_set.flames ? "put back" : "taken out", changed, stockOk, g_flame.count);
    /* 0.0.85 (the landing smoke, "before touchdown like i still have thrusters"): each thruster entry in our row starts
     * with two floats, 1.0 and 10.0, 40 bytes before the flame id: read as a ground-effect range (dust within 10 m). The
     * second is set to fx_ground (10 = the game's). Checked first: 1.0 and (10.0 or ours), else left alone. */
    float want2 = g_set.fx_ground;
    int set2 = 0, odd2 = 0;
    for (int i = 0; i < g_flame.count; i++)
    {
        float fl[2] = {0, 0};
        SIZE_T got = 0;
        uintptr_t at = g_flame.ours[i] - 40;
        if (!ReadProcessMemory(self, (void*)at, fl, sizeof fl, &got) || got != sizeof fl || fl[0] != 1.0f || (fl[1] != 10.0f && fl[1] != want2)) { odd2++; continue; }
        if (fl[1] != want2 && WriteProcessMemory(self, (void*)(at + 4), &want2, 4, &got) && got == 4) set2++;
    }
    static int odd2Said;
    if ((set2 || (odd2 && !odd2Said++)) && g_flameLines++ < 40) Log("fx_ground: the thrusters' second float (10 m stock) set to %.1f in %d place(s) of our row%s", (double)want2, set2,
        odd2 ? " (some places not as read: left alone)" : "");
}

static DWORD WINAPI HuntThread(void* unused)
{
    (void)unused;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    HANDLE self = GetCurrentProcess();
    HMODULE mine = NULL;
    GetModuleHandleExA(0x4 /* from address */ | 0x2 /* unchanged refcount */, (LPCSTR)(void*)&g_hunt, &mine);
    const uint64_t id = EXO_FLAME;
    DWORD start = GetTickCount();
    MEMORY_BASIC_INFORMATION mi;
    int local = 0;
    void* stack = VirtualQuery(&local, &mi, sizeof mi) == sizeof mi ? mi.AllocationBase : NULL;   /* this thread's own stack holds the id too */
    for (uintptr_t at = 0x10000; at < (uintptr_t)0x7FFFFFFE0000ull && VirtualQuery((void*)at, &mi, sizeof mi) == sizeof mi; at = (uintptr_t)mi.BaseAddress + mi.RegionSize)
    {
        if (GetTickCount() - start > 30000u || g_huntHits >= HUNT_MAX) break;
        if (mi.State != MEM_COMMIT || mi.Type == MEM_MAPPED || (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS | PAGE_WRITECOMBINE)) || (HMODULE)mi.AllocationBase == mine || mi.AllocationBase == stack) continue;
        uintptr_t base = (uintptr_t)mi.BaseAddress;
        int joined = 0;   /* the 8 bytes before the buffer are the end of the chunk before */
        for (size_t off = 0; off < mi.RegionSize; off += 1u << 20)
        {
            size_t n = mi.RegionSize - off < (1u << 20) ? mi.RegionSize - off : (1u << 20);
            SIZE_T got = 0;
            if (GetTickCount() - start > 30000u) break;
            if (!ReadProcessMemory(self, (void*)(base + off), g_huntBuf + 8, n, &got) || got != n) { joined = 0; continue; }
            g_huntBytes += n;
            for (size_t p = joined ? 4 : 8; p + 8 <= n + 8; p += 4)
            {
                uint64_t v; memcpy(&v, g_huntBuf + p, 8);
                if (v != id || g_huntHits >= HUNT_MAX) continue;
                HuntHit* h = &g_hunt[g_huntHits];
                h->at = base + off + p - 8; h->base = (uintptr_t)mi.AllocationBase; h->kind = mi.Type;
                memset(h->around, 0, sizeof h->around);
                ReadProcessMemory(self, (void*)(h->at - 48), h->around, sizeof h->around, &got);
                InterlockedIncrement(&g_huntHits);
            }
            memcpy(g_huntBuf, g_huntBuf + n, 8);
            joined = 1;
        }
    }
    FlameProve(self);
    g_huntMs = GetTickCount() - start;
    InterlockedExchange(&g_huntDone, 1);
    return 0;
}
static void RealHunt(void)
{
    HANDLE thread = CreateThread(NULL, 0, HuntThread, NULL, 0, NULL);
    if (thread) CloseHandle(thread); else Log("flame hunt: the search could not be started (error %lu)", GetLastError());
}
static void (*StartHunt)(void) = RealHunt;
static int g_flameRehunts, g_huntRunning;
/* On the game thread: starts the search (0.0.12: ten seconds after the game's data is ready, on the ship, so the flames
 * are out before the first pack is called in), and writes what it found. */
static void Hunt(void)
{
    if (g_entitiesReady && g_elapsed >= 12.0 && !g_huntStarted)
    {
        g_huntStarted = 1;
        g_huntHits = 0; g_huntBytes = 0; g_huntOurs = g_pack; g_huntStock = HF_ENTITY_LIFT850_JUMP_PACK;
        uint32_t stride = 0;
        Log("flame hunt: searching the game's memory for effect %016llx (our jump record is at %p, the Jump Pack's at %p)", (unsigned long long)EXO_FLAME,
            (void*)hf_record(g_mod, g_pack, HfJumppack), (void*)hf->component_record("JumppackComponentData", HF_ENTITY_LIFT850_JUMP_PACK, &stride));
        g_huntRunning = 1;
        StartHunt();
    }
    if (!InterlockedExchange(&g_huntDone, 0)) return;
    g_huntRunning = 0;
    Log("flame hunt: %ld place(s) in %llu MB, %.1f s", (long)g_huntHits, (unsigned long long)(g_huntBytes >> 20), (double)g_huntMs / 1000.0);
    for (LONG i = 0; i < g_huntHits; i++)
    {
        const HuntHit* h = &g_hunt[i];
        char hex[2][56 * 2 + 16];
        for (int half = 0; half < 2; half++)
            for (int k = 0; k < 56; k++) snprintf(hex[half] + k * 2 + k / 4, 4, "%02x ", h->around[half * 56 + k]);
        Log("flame hunt %ld: at %p (block %p +0x%llx, %s)", (long)i + 1, (void*)h->at, (void*)h->base, (unsigned long long)(h->at - h->base),
            h->kind == MEM_IMAGE ? "a module" : "heap");
        Log("flame hunt %ld: -48 %s", (long)i + 1, hex[0]);
        Log("flame hunt %ld:  +8 %s", (long)i + 1, hex[1]);
    }
    const FlameProof* f = &g_flame;
    if (f->state == 1) Log("flames: PROVEN, our pack's own row: %d place(s), the first at %p (the Jump Pack's at %p); rows of %u bytes, ours number %u (index row %p), "
        "the Jump Pack's number %u (index row %p)", f->count, (void*)f->ours[0], (void*)f->stock[0], f->stride, f->recOurs, (void*)f->rowOurs, f->recStock, (void*)f->rowStock);
    else Log("flames: our pack's own row is NOT proven, so nothing is touched and the flames stay (%s; %d pair(s) of copies, index rows seen: ours %d, the Jump Pack's %d, fitting %d)",
        f->state == -1 ? "no two copies in one block" : f->state == -2 ? "no index rows that fit" : f->state == -3 ? "more than one answer" : "not searched",
        f->pairs, f->rowsOurs, f->rowsStock, f->fits);
    FlameApply();
}

/* ---- the boost ------------------------------------------------------------------------------------------------------ */
typedef struct SpeedField { HfField field; const char* name; float stock, factor; int have, set; double retryAt; } SpeedField;
static SpeedField g_jog = {HF_FIELD(Avatar, jog), "jog", 0, 0, 0, 0, 0};
static SpeedField g_sprint = {HF_FIELD(Avatar, sprint), "sprint", 0, 0, 0, 0, 0};
/* 0.0.14: the speed of a Helldiver out of stamina is a field of its own: without it the boost would end with the stamina. */
static SpeedField g_tired = {HF_FIELD(Avatar, sprint_exhausted), "exhausted sprint", 0, 0, 0, 0, 0};
static SpeedField g_aim = {HF_FIELD(Avatar, aim), "aiming", 0, 0, 0, 0, 0};    /* 0.0.29: moving while aiming down the sights */
static SpeedField g_walk = {HF_FIELD(Avatar, walk), "walk", 0, 0, 0, 0, 0};    /* 0.0.29: the slower pace (shooting from the hip slows to it, as far as the names say) */
static SpeedField g_crouchAim = {HF_FIELD(Avatar, crouch_aim), "crouched aiming", 0, 0, 0, 0, 0};
static int g_boosting;
static double g_boostSince = -100.0, g_boostEndedAt = -100.0;

static void SpeedUndo(SpeedField* f)
{
    if (!f->set) return;
    if (!hf->set_live(g_mod, EXO_AVATAR, &f->field, NULL, HF_LIVE_SHARED)) Log("boost: the %s speed could not be put back: %s", f->name, hf->last_log(g_mod));
    f->set = 0;
}
static void SpeedSet(SpeedField* f, float factor)
{
    if (factor <= 1.0001f) { SpeedUndo(f); return; }
    if ((f->set && f->factor == factor) || g_elapsed < f->retryAt) return;
    f->retryAt = g_elapsed + 5.0;   /* a refusal is tried again in 5 s, not every update */
    if (!f->have)
    {
        HfLiveValue now;
        if (!hf->get_live(g_mod, EXO_AVATAR, &f->field, &now)) { Log("boost: the Helldiver's %s speed does not read: %s", f->name, hf->last_log(g_mod)); return; }
        f->stock = (float)now.now.number;
        f->have = 1;
    }
    HfValue value = HF_F32(f->stock * factor);
    int when = hf->set_live(g_mod, EXO_AVATAR, &f->field, &value, HF_LIVE_SHARED);
    if (!when) { Log("boost: the %s speed was refused: %s", f->name, hf->last_log(g_mod)); return; }
    f->set = 1; f->factor = factor; f->retryAt = 0;
    Log("boost: %s %.2f -> %.2f m/s; HellForge says it applies %s", f->name, (double)f->stock, (double)(f->stock * factor),
        when == HF_APPLIES_NOW ? "NOW" : when == HF_APPLIES_RESPAWN ? "at the next RESPAWN (watch the measured speed)" : "at the next MISSION");
}
/* 0.0.47: route 2: the game's bonus lookup answers your Helldiver's jog and sprint keys with these (0: the game's own answer) */
static volatile float g_kitJogF, g_kitSprintF;
static volatile float g_locoF;   /* 0.0.62: the locomotion hook's factor while the boost is on, 0 off (LocoDetour) */
static volatile float g_locoTop; /* 1.0.7: the boosted sprint, m/s: what the hook's factor may ask for at most (LocoDetour) */
static volatile int g_locoHooked;
static volatile LONG g_kitJogN, g_kitSprintN;   /* the asks answered this boost stretch */
static volatile int g_kitHooked;                /* the lookup is hooked (AttrHook) */
static int g_kitSaid;                           /* what the log said last: 0 nothing, 1 through the lookup, 2 route 2 without the hook */
static void BiteStretch(int on);
/* 0.0.60 diagnostic (the user: "speed boost not activating all the time when aiming"). Read in game.dll 25480438: the
 * locomotion code (0x9CA2E2..) picks a speed tier from a table of 32-byte rows in a record at +0x08 (8 rows) or +0x108
 * (4 rows; which one by a stance flag); a row's +0x18 is the key it asks the attribute reader for (0x9CABB1: 0 = asked
 * nothing, so route 2 has nothing to answer). Which record that is, and which row is aiming, is not proven: this logs
 * the Helldiver's AvatarComponentData from +0x00 to +0x220 once, in 32-byte rows from +0x08, as words and as floats. */
static int g_avDumped;
static void AvatarDump(void)
{
    if (g_avDumped || !hf->component_record) return;
    g_avDumped = 1;
    uint32_t stride = 0;
    uintptr_t r = hf->component_record("AvatarComponentData", EXO_AVATAR, &stride);
    uint32_t head[2];
    if (!r || !Rd(r, head, 8)) { Log("avatar dump: the Helldiver's AvatarComponentData does not read (%s)", hf->last_log(g_mod)); return; }
    Log("avatar dump: the Helldiver's AvatarComponentData at %p (record %u bytes); +0x00 %08x %08x; then 32-byte rows (a speed tier's row, if the "
        "locomotion code reads this record: +0x08 a float?, +0x18 the key it asks)", (void*)r, stride, head[0], head[1]);
    for (unsigned at = 0x08; at + 32 <= 0x228; at += 32)
    {
        uint32_t u[8]; float f[8];
        if (!Rd(r + at, u, 32)) { Log("avatar +0x%03x: does not read", at); break; }
        memcpy(f, u, 32);
        Log("avatar +0x%03x: %08x %08x %08x %08x %08x %08x %08x %08x | %.3g %.3g %.3g %.3g %.3g %.3g %.3g %.3g", at, u[0], u[1], u[2], u[3], u[4], u[5], u[6], u[7],
            (double)f[0], (double)f[1], (double)f[2], (double)f[3], (double)f[4], (double)f[5], (double)f[6], (double)f[7]);
    }
}
/* Route 1 follows the boost; route 2 (0.0.47) too, but jog and sprint go through the game's bonus lookup for your Helldiver
 * (AttrDetour) instead of the speed fields every Helldiver shares; with any other route the speed fields are put back. */
static void Boost(int on)
{
    if (on) AvatarDump();   /* 0.0.60: once, before the boost's own edits */
    if (!on && g_boosting) BiteStretch(0);   /* the stretch's verdict while the fields still read as it had them */
    int fields = on && (g_set.route == 1 || g_set.route == 2);
    int kit = fields && g_set.route == 2 && g_kitHooked;   /* the lookup not hooked: jog and sprint as route 1 */
    float o = g_state.over ? g_set.over_speed : 1.0f;   /* 0.0.39: overloaded, the boost is faster */
    int loco = kit && g_locoHooked && g_set.aim_hook;   /* 0.0.62: aim / walk / crouched / exhausted bands through the locomotion hook */
    if (fields)
    {
        if (kit) { SpeedUndo(&g_jog); SpeedUndo(&g_sprint); }
        else { SpeedSet(&g_jog, g_set.speed * o); SpeedSet(&g_sprint, g_set.sprint_speed * o); }
        if (loco) { SpeedUndo(&g_tired); SpeedUndo(&g_aim); SpeedUndo(&g_walk); SpeedUndo(&g_crouchAim); }   /* shared, respawn-timed: never again */
        else
        {
            SpeedSet(&g_tired, g_set.sprint_speed * o);
            SpeedSet(&g_aim, g_set.aim_speed * o); SpeedSet(&g_walk, g_set.aim_speed * o); SpeedSet(&g_crouchAim, g_set.aim_speed * o);
        }
    }
    else { SpeedUndo(&g_jog); SpeedUndo(&g_sprint); SpeedUndo(&g_tired); SpeedUndo(&g_aim); SpeedUndo(&g_walk); SpeedUndo(&g_crouchAim); }
    g_locoTop = (g_sprint.stock > 0.5f ? g_sprint.stock : 5.5f) * g_set.sprint_speed * o;   /* 1.0.7: before the factor that needs it */
    g_locoF = loco ? g_set.aim_speed * o : 0.0f;
    g_kitJogF = kit ? g_set.speed * o : 0.0f;
    g_kitSprintF = kit ? g_set.sprint_speed * o : 0.0f;
    int say = kit ? 1 : fields && g_set.route == 2 ? 2 : 0;
    if (say != g_kitSaid)
    {
        g_kitSaid = say;
        if (say == 1) Log("boost: jog x%.2f and sprint x%.2f through the game's bonus lookup, for your Helldiver only (route 2)", (double)g_kitJogF, (double)g_kitSprintF);
        else if (say == 2) Log("boost: route 2, but the game's bonus lookup is NOT hooked: jog and sprint go through the shared speed fields, as route 1");
    }
    if (on != g_boosting) { if (on) { g_boostSince = g_elapsed; BiteStretch(1); } else g_boostEndedAt = g_elapsed; }
    g_boosting = on;
}
static float SpeedNow(const SpeedField* f)
{
    HfLiveValue now;
    return hf->get_live(g_mod, EXO_AVATAR, &f->field, &now) ? (float)now.now.number : -1.0f;
}
static void SpeedAgain(SpeedField* f)
{
    if (!f->set) return;
    float factor = f->factor;
    SpeedUndo(f); f->retryAt = 0;
    SpeedSet(f, factor);
}
/* Route 3: a push along the heading, on the ground, never past push_cap. */
static void Push(const float v[3])
{
    float h = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (fabsf(v[2]) > 1.5f || h < 1.0f || h >= g_set.push_cap) return;
    float add = (g_set.speed - 1.0f) * h;
    if (add > g_set.push_cap - h) add = g_set.push_cap - h;
    if (add <= 0.01f) return;
    float delta[3] = {v[0] / h * add, v[1] / h * add, 0.0f};
    static int refused;
    if (!hf->add_velocity(g_mod, delta) && refused++ < 5) Log("push refused: %s", hf->last_log(g_mod));
}

/* ---- the bar -------------------------------------------------------------------------------------------------------- */
#define BAR_LAYER "exo-k-battery"
static const CoApi* g_co;
static double g_nextOverlay;
static int g_barShown;
static char g_barKey[120];
static float g_overBeepWait = 0.5f;   /* 0.0.67: seconds to the next overload warning beep */
static double g_overPhase;   /* 0.0.39: the overload pulse's cycles so far */

static void BarHide(void)
{
    if (g_barShown && g_co) g_co->set_layer(BAR_LAYER, NULL, 0);
    g_barShown = 0; g_barKey[0] = 0;
}
static CoShape* BarRect(CoShape* s, float x, float y, float w, float h, uint32_t color)
{
    memset(s, 0, sizeof *s);
    s->kind = CO_RECT; s->color = color; s->x = x; s->y = y; s->w = w; s->h = h;
    return s + 1;
}
/* 0.0.81 (the user, 11-25, screenshot: the battery bar stays on over the ESCAPE MENU): the game's menu stack, as Utility
 * Slot 0.1.1 reads it (from MajorXAce's USS, build 25480438): ui = [game+0x347CE28]; 24 bytes at ui+0x429C; the escape
 * menu is open when the depth (u32 +20) is 1..5 and the first entry (u32 +0) is 1. Unreadable = not open (the bar stays). */
#define UI_ROOT 0x347CE28u
static int g_escSaid;
static int EscapeOpen(void)
{
    uintptr_t ui = 0; uint32_t st[6];
    if (!g_game || !Ptr(g_game + UI_ROOT, &ui) || !ui || !Rd(ui + 0x429C, st, sizeof st)) return 0;
    int open = st[5] >= 1u && st[5] <= 5u && st[0] == 1u;
    if (open && !g_escSaid) { g_escSaid = 1; Log("bar: hidden while the escape menu is open (menu depth %u)", st[5]); }
    return open;
}
static void Bar(int worn)
{
    if (!g_set.bar || !worn || EscapeOpen()) { BarHide(); return; }
    if (!g_co && g_elapsed >= g_nextOverlay) { g_nextOverlay = g_elapsed + 2.0; g_co = FindOverlay(); }
    float sw = 0, sh = 0;
    if (!g_co || !g_co->ready() || !g_co->screen(&sw, &sh) || sw < 64.0f || sh < 64.0f) { g_barShown = 0; g_barKey[0] = 0; return; }
    int percent = (int)(g_state.charge + 0.5f);
    float ofill = ExoOverFill(&g_state, &g_set);   /* 0.0.39: overloaded, cooling or burnt: the red bar instead */
    uint32_t ocolor = ofill >= 0.0f ? ExoOverColor(&g_state, &g_set, g_overPhase) : 0;
    char key[120];
    snprintf(key, sizeof key, "%.0fx%.0f|%d|%d|%d|%d|%.4f|%.4f|%.4f|%.4f|%d|%08x", (double)sw, (double)sh, percent, g_state.on, g_state.locked, g_set.bar_text,
        (double)g_set.bar_x, (double)g_set.bar_y, (double)g_set.bar_w, (double)g_set.bar_h, (int)(ofill * 200.0f), ocolor);
    if (g_barShown && strcmp(key, g_barKey) == 0) return;
    /* whole pixels: the brackets are one and two pixels thick and would blur between them */
    float x = roundf(g_set.bar_x * sw), y = roundf(g_set.bar_y * sh), w = roundf(g_set.bar_w * sw), h = roundf(g_set.bar_h * sh), k = sh / 1080.0f;
    if (h < 1.0f) h = 1.0f;
    uint32_t fill = ExoBarColor(g_state.charge, g_state.on, g_state.locked);   /* green, yellow, red; grey while locked */
    static CoShape shapes[10];
    CoShape* s = shapes;
    /* 0.0.12: the stamina bar's own manner, measured from the user's screenshot (1920x1080: the bar 380 x 4 px between
     * two white brackets 9 px tall, 2 px thick, with 3 px feet), and placed 14 px above it: a faint light track, a flat
     * fill, a bracket at each end, no words (bar_text = 1 brings the words back). */
    s = BarRect(s, x, y, w, h, 0x38FFFFE6u);
    if (ofill >= 0.0f) { if (ofill > 0.0f) s = BarRect(s, x, y, w * ofill, h, ocolor); }
    else if (percent > 0) s = BarRect(s, x, y, w * g_state.charge / 100.0f, h, fill);
    {
        float t = roundf(k) < 1.0f ? 1.0f : roundf(k), stroke = 2.0f * t, foot = 3.0f * t, top = y - 3.0f * t, tall = h + 5.0f * t;
        const uint32_t edge = 0xFFFFFFE6u;
        s = BarRect(s, x - foot, top, stroke, tall, edge);
        s = BarRect(s, x - foot, top, foot, t, edge);
        s = BarRect(s, x - foot, top + tall - t, foot, t, edge);
        s = BarRect(s, x + w + t, top, stroke, tall, edge);
        s = BarRect(s, x + w, top, foot, t, edge);
        s = BarRect(s, x + w, top + tall - t, foot, t, edge);
    }
    if (g_set.bar_text)
    {
        memset(s, 0, sizeof *s);
        s->kind = CO_TEXT; s->color = fill | 0xFF000000u; s->flags = CO_CENTER_Y;
        s->size = 12.0f * k; s->x = x; s->y = y - 17.0f * k; s->w = w * 2.0f; s->h = 15.0f * k;
        snprintf(s->text, sizeof s->text, "EXO-K %d%%%s", percent, g_state.locked ? " EMPTY" : g_state.on ? " ON" : "");
        s++;
    }
    if (g_co->set_layer(BAR_LAYER, shapes, (uint32_t)(s - shapes)) != 0) { g_barShown = 0; return; }
    g_barShown = 1;
    snprintf(g_barKey, sizeof g_barKey, "%s", key);
}

/* ---- sounds (0.0.7; 0.0.18: mixed) ---------------------------------------------------------------------------------- */
/* Our own WAV files (the mod folder's sounds/<name>.wav; _tools/exo-sound-sketches/make_cue_takes.py makes the cues
 * (0.0.20: motors and latches from the game's walker; the beeps of _tools/make_exo_sounds.py are gone),
 * _tools/exo-sound-sketches/make_walker_clips.py the movement), played through Windows and not through the game's sound
 * engine: only this machine hears them, they have no place in the world, and the game's mixer does not carry
 * them: 1.0.4 reads its sliders (hd2_volume.h) and `volume` in the settings counts on top. 0.0.18: Windows' PlaySound played one at a time; now a worker thread mixes up to
 * EXO_MIX_VOICES of them (exo_core.h) into one waveOut stream, 20 ms at a time. The game thread only puts a line in a
 * queue and never waits for a sound. */
typedef MMRESULT (WINAPI* ExoWaveOpen)(HWAVEOUT* out, UINT device, const WAVEFORMATEX* format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags);
typedef MMRESULT (WINAPI* ExoWaveHeader)(HWAVEOUT out, WAVEHDR* header, UINT size);
#define EXO_PLAY_QUEUE 64
#define EXO_MIX_BUFFERS 3
static ExoClip g_clips[EXO_SOUND_COUNT];
static HANDLE g_soundWake;
static ExoPlay g_plays[EXO_PLAY_QUEUE];
static volatile LONG g_playHead, g_playTail;   /* the game thread moves the head, the mixer the tail */
static volatile LONG g_soundVolume;            /* the volume wanted, in 1/1000 */
static volatile LONG g_soundResult;            /* for the log: 1 + the files found, or -1: no sound output */
static volatile LONG g_soundRefused;           /* for the log: Windows would not take a buffer */
static volatile LONG g_soundBuffers;           /* buffers handed to Windows so far (the bench looks at it) */
static wchar_t g_soundFolder[1024];
static int g_soundLines, g_soundFailed, g_soundFull;
static int16_t g_mixOut[EXO_MIX_BUFFERS][EXO_MIX_BLOCK];

static void WavLoad(ExoClip* c, const char* name)
{
    wchar_t path[1200], wide[32];
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 32);
    _snwprintf(path, 1200, L"%ls\\sounds\\%ls.wav", g_soundFolder, wide);
    path[1199] = 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(file, NULL), got = 0;
    unsigned char* data = size >= 44 && size <= 8u * 1024u * 1024u ? malloc(size) : NULL;
    size_t at = 0, bytes = 0;
    int channels = 0, rate = 0;
    if (data && ReadFile(file, data, size, &got, NULL) && got == size && ExoWavData(data, size, &at, &bytes) && ExoWavFormat(data, size, &channels, &rate))
    {   /* kept for the session: the mixer plays straight from it */
        c->stride = 2 * channels; c->frames = (uint32_t)(bytes / (size_t)c->stride); c->rate = (float)rate / (float)EXO_MIX_RATE; c->data = data + at;
    }
    else free(data);
    CloseHandle(file);
}
static int SoundLoad(void)
{
    int found = 0;
    for (int i = 0; i < EXO_SOUND_COUNT; i++) { if (!g_clips[i].data) WavLoad(&g_clips[i], kExoSoundNames[i]); found += g_clips[i].data != NULL; }
    return found;
}
static DWORD WINAPI SoundThread(void* unused)
{
    (void)unused;
    static ExoVoice voices[EXO_MIX_VOICES];
    static WAVEHDR headers[EXO_MIX_BUFFERS];
    HMODULE winmm = LoadLibraryA("winmm.dll");
    ExoWaveOpen open = winmm ? (ExoWaveOpen)(void*)GetProcAddress(winmm, "waveOutOpen") : NULL;
    ExoWaveHeader prepare = winmm ? (ExoWaveHeader)(void*)GetProcAddress(winmm, "waveOutPrepareHeader") : NULL;
    ExoWaveHeader write = winmm ? (ExoWaveHeader)(void*)GetProcAddress(winmm, "waveOutWrite") : NULL;
    HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL);
    HWAVEOUT out = NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, EXO_MIX_RATE, EXO_MIX_RATE * 2, 2, 16, 0};
    int ready = open && prepare && write && done && open(&out, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR;
    for (int i = 0; ready && i < EXO_MIX_BUFFERS; i++)
    {
        headers[i].lpData = (LPSTR)g_mixOut[i]; headers[i].dwBufferLength = sizeof g_mixOut[i];
        ready = prepare(out, &headers[i], sizeof headers[i]) == MMSYSERR_NOERROR;
    }
    for (int i = 0; i < EXO_MIX_VOICES; i++) voices[i].clip = -1;
    InterlockedExchange(&g_soundResult, ready ? 1 + SoundLoad() : -1);
    if (!ready) return 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);   /* a late buffer is a click */
    int active = 0;
    for (;;)
    {
        HANDLE events[2] = {g_soundWake, done};
        WaitForMultipleObjects(2, events, FALSE, INFINITE);
        for (LONG tail = g_playTail; tail != g_playHead; )
        {
            if (ExoVoiceStart(voices, EXO_MIX_VOICES, g_clips, EXO_SOUND_COUNT, &g_plays[tail]) >= 0) active = 1;
            tail = (tail + 1) % EXO_PLAY_QUEUE;
            InterlockedExchange(&g_playTail, tail);
        }
        for (int i = 0; active && i < EXO_MIX_BUFFERS; i++)
        {
            if (headers[i].dwFlags & WHDR_INQUEUE) continue;
            active = ExoMix(voices, EXO_MIX_VOICES, g_clips, g_mixOut[i], EXO_MIX_BLOCK, (float)g_soundVolume / 1000.0f * Hd2Volume()) > 0;
            if (write(out, &headers[i], sizeof headers[i]) != MMSYSERR_NOERROR) InterlockedExchange(&g_soundRefused, 1);
            else InterlockedIncrement(&g_soundBuffers);
        }
    }
}
static void RealPlay(const ExoPlay* play)
{
    if (g_soundFailed) return;
    if (!g_soundWake)
    {
        HANDLE thread = NULL;
        if (MultiByteToWideChar(CP_UTF8, 0, hf->mod_folder(g_mod), -1, g_soundFolder, 1024) > 0 && (g_soundWake = CreateEventW(NULL, FALSE, FALSE, NULL)) != NULL)
            thread = CreateThread(NULL, 0, SoundThread, NULL, 0, NULL);
        if (!thread) { g_soundFailed = 1; Log("sounds: the player could not be started (error %lu): no sounds this session", GetLastError()); return; }
        CloseHandle(thread);
    }
    LONG head = g_playHead, next = (head + 1) % EXO_PLAY_QUEUE;
    if (next == g_playTail) { g_soundFull++; return; }   /* the mixer is not taking them (no sound device?): this one is not heard */
    g_plays[head] = *play;
    InterlockedExchange(&g_soundVolume, (LONG)(g_set.volume * 1000.0f + 0.5f));
    InterlockedExchange(&g_playHead, next);
    SetEvent(g_soundWake);
}
static void (*PlayNow)(const ExoPlay* play) = RealPlay;
static ExoSteps g_steps = EXO_STEPS_START;
static void Sound(int id)
{
    if (id < 0 || id >= EXO_SOUND_COUNT || !g_set.sounds || g_set.volume <= 0.0f) return;
    ExoPlay play = {id, 1.0f, 1.0f, 0, 0};
    if (id == EXO_SOUND_JUMP) { play = ExoJumpPlay(&g_steps); play.gain *= g_set.launch_volume; }   /* one of the jump's variations; 0.0.63: louder */
    if (id == EXO_SOUND_WARN || id == EXO_SOUND_ALARM) { play.gain *= g_set.beep_volume; PlayNow(&play); return; }   /* 0.0.67: every second or faster, kept out of the log */
    if (g_soundLines++ < 300) Log("sound: %s", kExoSoundNames[play.id]);
    PlayNow(&play);
}
/* What the worker found, said once in the log (the worker itself never logs). */
static void SoundReport(void)
{
    LONG result = InterlockedExchange(&g_soundResult, 0);
    if (result < 0) Log("sounds: Windows' sound output could not be opened: no sounds this session");
    else if (result > 0) Log("sounds: %ld of %d files found in the mod's sounds folder%s; the mixer runs (%d voices, %d Hz)", result - 1, EXO_SOUND_COUNT,
        result - 1 < EXO_SOUND_COUNT ? " (a missing one stays silent)" : "", EXO_MIX_VOICES, EXO_MIX_RATE);
    if (InterlockedExchange(&g_soundRefused, 0) && g_soundLines < 300) Log("sounds: Windows would not play one (no sound device?)");
}

/* ---- measuring ------------------------------------------------------------------------------------------------------ */
static uint32_t g_avatar, g_packEntity;
static uint32_t g_burntPack;   /* 0.0.41: the pack that burnt out, by entity; 0 none */
static int g_worn, g_keyWas;
static double g_nextWorn, g_nextLine;
static float g_sumSpeed, g_maxSpeed;
static int g_samples;
static int g_air, g_airLines, g_abilityLines, g_damageLines;
static float g_airUp, g_airDown, g_airTime, g_airCalm, g_airRise, g_airTop;
static int g_airPaid;
static float g_frameSum, g_frameMax;   /* frame times, to tell whether the pack costs frames (0.0.3) */
static int g_frames;
static double g_nextFrameLine;
static int g_frameLines;
static double g_landedAt = -100.0;
static uint32_t g_ability;
static int g_abilityActive;

static int g_codesDone, g_codesTries;
static double g_nextCodes;
static int DumpCodes(void);
static float g_prevVz;   /* the vertical speed one update ago (0 when it did not read) */
static int g_launchLines;
static void Report(int what);
static double g_lastLaunchAt = -100.0, g_refusedAt = -200.0;   /* the pack's last launch; the last one the battery was too low for */
static double g_blockHold;   /* no block before this: a pack on its way down must not be born without its jump */
static double g_launchOpen = -100.0;   /* a launch the speed has not shown yet: the next rise within 1.5 s is its own */
/* 0.0.47: a paid jump the speed never shows gets its battery back (log 8d269bbe, 375.1 s: 45% paid, and the Helldiver rose
 * 0.4 m on the squat's own kick). A jump is paid when the pack's launch ability starts, 0.1 s before the rise shows (the
 * logs, with the squat: the ability starts after the crouch). Nothing past the launch sign (5 m/s up, as MeasureAir) in
 * EXO_LAUNCH_WAIT: the cost goes back. A launch that still comes within EXO_LAUNCH_LATE of the pay is paid after all. */
#define EXO_LAUNCH_WAIT 0.75
#define EXO_LAUNCH_LATE 1.5
#define EXO_LAUNCH_SIGN 5.0f
static double g_paidAt = -100.0;    /* the paid jump being watched (< 0: none) */
static int g_paidClean, g_paidBack;   /* the whole cost was taken and nothing else happened; it was given back */
static float g_paidCost, g_paidTop;   /* what it took; the fastest rise since */
static int JumpExoOff(void) { return g_set.jump_needs_on && !g_state.on; }
static int g_packAbilityReads;   /* the pack entity has an ability record: its launch ability is the jump signal */
static uint32_t LaunchAbility(void) { uint32_t id = 0; if (g_haveJump) memcpy(&id, (const uint8_t*)&g_jumpWrote + 0x54, 4); return id; }
static int PayJump(float* took)
{
    float before = g_state.charge;
    int what = ExoSpend(&g_state, g_set.jump_cost);
    if (g_set.jump_cost > 0.0f) Log("jump: battery %.0f%% -> %.0f%%", (double)before, (double)g_state.charge);
    Report(what);
    Sound(ExoSoundFor(what, &g_state, before, 1));
    if (took) *took = before - g_state.charge;
    return what;   /* 0.0.47 */
}
/* 0.0.47: each update, after a pay: the launch shows, or the cost goes back (see g_paidAt). */
static void LaunchWatch(int haveV, const float v[3])
{
    if (g_paidAt < 0.0) return;
    double since = g_elapsed - g_paidAt;
    if (haveV && v[2] > g_paidTop) g_paidTop = v[2];
    if (g_paidTop > EXO_LAUNCH_SIGN)
    {
        if (g_paidBack)
        {
            float before = g_state.charge;
            int what = ExoSpend(&g_state, g_paidCost);
            Log("jump: it launched after all, %.2f s after it began: paid again, battery %.0f%% -> %.0f%%", since, (double)before, (double)g_state.charge);
            Report(what);
            Sound(ExoSoundFor(what, &g_state, before, 0));
        }
        g_paidAt = -100.0;
        return;
    }
    if (!g_paidBack && since >= EXO_LAUNCH_WAIT - 1e-6)
    {
        float top = g_paidTop > 0.0f ? g_paidTop : 0.0f;
        if (!g_worn || !g_paidClean)
        {
            g_paidAt = -100.0;
            Log("jump: no launch showed in %.2f s (you rose at most %.1f m/s), but nothing is given back: %s", EXO_LAUNCH_WAIT, (double)top,
                !g_worn ? "the pack left your back" : "the jump took the last of the battery");
            return;
        }
        float before = g_state.charge;
        ExoRefund(&g_state, g_paidCost);
        g_paidBack = 1;
        Log("jump: no launch showed in %.2f s (you rose at most %.1f m/s): its %.0f%% given back, battery %.0f%% -> %.0f%%", EXO_LAUNCH_WAIT, (double)top,
            (double)g_paidCost, (double)before, (double)g_state.charge);
    }
    if (since >= EXO_LAUNCH_LATE) g_paidAt = -100.0;
}
/* 0.0.18: the exoskeleton's own movement sounds (exo_core.h says how a step is timed and layered). */
static int g_stepLines, g_stepsWalk, g_stepsRun, g_landHeard;
static double g_stepTold;
static int StepSounds(void) { return g_set.sounds && g_set.volume > 0.0f && g_set.steps && g_set.step_volume > 0.0f; }
static void Steps(const float v[3], float dt)
{
    float speed = sqrtf(v[0] * v[0] + v[1] * v[1]);
    int kind = ExoStepTick(&g_steps, speed, dt, StepSounds() && (g_set.steps == 2 || g_state.on) && !g_air, g_set.step_rate);
    if (kind)
    {
        ExoPlay plays[3];
        int n = ExoStepPlays(&g_steps, kind, g_set.step_volume, g_set.step_servo, g_set.step_density, plays);
        for (int i = 0; i < n; i++) PlayNow(&plays[i]);
        if (kind == 2) g_stepsRun++; else g_stepsWalk++;
    }
    if (g_elapsed < g_stepTold) g_stepTold = g_elapsed;
    if (g_elapsed - g_stepTold >= 10.0)
    {
        if ((g_stepsWalk || g_stepsRun) && g_stepLines++ < 120)
            Log("steps: %d walking, %d running in 10 s (now %.1f m/s: %.1f steps a second)%s", g_stepsWalk, g_stepsRun, (double)speed, (double)ExoCadence(speed, g_set.step_rate),
                g_soundFull ? "; the mixer did not take some sounds" : "");
        g_stepTold = g_elapsed; g_stepsWalk = 0; g_stepsRun = 0; g_soundFull = 0;
    }
}
/* ---- 0.0.27: the slam. The pack's jump lands hard (the landing brake is out: jump_sustain = 0) and the landing sets
 * off a shockwave: our own explosion (a private copy through Explosives Library, with our own damage row), at the
 * Helldiver's feet. The landing's own hits and the shockwave's hit on the Helldiver are taken away (DamagePre). ---- */
#define SLAM_DAMAGE_BASE ExoSlamDamageBase(g_set.slam_look)   /* 0.0.30: the look's own row (0.0.27 .. 0.0.29: 428, the stun blast's); ours is a copy with its own numbers */
#define SLAM_STANDARD 60
#define SLAM_DURABLE 30
#define SLAM_PUSH 20u           /* under the 25 that knocks a Helldiver down: the wave staggers enemies, it does not throw divers */
static const ElApi* (*FindLibrary)(void) = ElFind;
static uint32_t g_slamDamage, g_slamExplosion, g_slamShot;
static int g_slamDamageSet, g_slamSaid, g_slamLines, g_slamWant, g_slamCount, g_airFromHave, g_slamShotSet, g_slamPlaced;
static int g_slamRing, g_slamFired;   /* 0.0.37: the ring's blasts (0: one at the feet), fixed with the damage row; how many of this landing's went */
static int g_slamDrop;                /* 0.0.47: the ring's shots are fired down to the ground (slam_drop), fixed with the shot's row */
static float g_slamRingD;             /* 0.0.37: how far out they sit */
static double g_slamNext, g_slamAt = -100.0, g_slamGuardUntil = -100.0, g_slamShotAt;
static float g_slamDown;   /* 1.0.6: how fast this landing was, for the message */
static float g_slamPos[3], g_airFrom[3], g_airMove[3], g_airWent, g_slamFlown[3];
/* 0.0.29: our shot's row: slow, short-lived, its impact and expiry explosion ours. 1 when it is set. */
static void SlamShot(void)
{
    if (g_slamShotSet || !g_slamShot || !g_slamExplosion) return;
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_slamShot);
    if (p == NULL || p->type != g_slamShot)
    {
        if (!(g_slamSaid & 8)) { g_slamSaid |= 8; Log("slam: our shot %u has no row yet", g_slamShot); }
        return;
    }
    g_slamDrop = g_slamRing && g_set.slam_drop;   /* 0.0.47: 0.0.38's drop threw up dust where each shot struck the ground ("landing dust") */
    p->velocity = g_slamDrop ? EXO_SLAM_DROP_SPEED : 1.0f; p->gravity = 0.0f; p->drag = 0.0f; p->lifetime = g_slamDrop ? EXO_SLAM_DROP_LIFE : 0.05f;   /* 0.0.38 */
    p->pellet_count = 1; p->damage = g_slamDamage;
    p->impact_explosion = g_slamExplosion; p->expiry_explosion = g_slamExplosion;
    if (g_set.slam_quiet) { p->spawn_effect = 0; p->flight_effect = 0; }   /* 0.0.31: nothing to see of the shot either */
    g_slamShotSet = 1;
    Log("slam: shockwave ready: our shot %u (a copy of the Liberator Concussive's round, %.0f m/s, %.2f s%s) goes off as explosion %u", g_slamShot, (double)p->velocity,
        (double)p->lifetime, g_slamDrop ? ", fired down from 2.5 m over your feet: it goes off on the ground (slam_drop 1: each strike throws up dust)" :
        g_slamRing ? ", made 0.4 m over your feet's height round you: it goes off there, nothing strikes the ground (slam_drop 0)" : "", g_slamExplosion);
    /* 0.0.35 (the user: "landing explosion still visible" with the explosion's effect, shake and sound cleared): the shot's whole
     * row, ours and the game's 310, in two halves each, to find a hit effect the shot may still carry (unmapped: +0x50..+0x6F,
     * +0x78..+0x8F, +0x94..+0x9B, +0xA0..+0x10F). */
    const uint8_t* rows[2] = {(const uint8_t*)p, (const uint8_t*)hf->projectile_row(310)};
    char hex[136 * 2 + 1];
    for (int k = 0; k < 2; k++)
    {
        if (rows[k] == NULL) { Log("slam: the game's shot 310 row does not read"); continue; }
        for (size_t half = 0; half < 2; half++)
        {
            for (size_t i = 0; i < 136; i++) snprintf(hex + i * 2, 3, "%02x", rows[k][half * 136 + i]);
            Log("slam: %s row, bytes %u..%u: %s", k ? "the game's shot 310" : "our shot's", (unsigned)(half * 136), (unsigned)(half * 136 + 135), hex);
        }
    }
}

/* Where an entity is: the game's position records (game.dll+0x3326440, as our One Truest Flag port reads them). */
static int PositionOf(uint32_t entity, float out[3])
{
    uintptr_t m, records;
    uint32_t index;
    if (!g_game || !entity || !Ptr(g_game + 0x3326440u, &m) || !Map(m + 0x28u, entity, &index) || index >= 0x10000u || !Ptr(m + 0x48u, &records)) return 0;
    return Rd(records + (uintptr_t)index * 0x3Cu, out, 12) && Finite3(out);
}
/* Once: our damage row gets its numbers, then the library makes our explosion. Tried again every second until both are there. */
static void SlamMute(uint32_t id); static void XRowDump(void);   /* 0.0.33 */
static void SlamSetup(void)
{
    if (g_slamExplosion && !g_slamShotSet && g_elapsed >= g_slamNext) { g_slamNext = g_elapsed + 1.0; SlamShot(); }
    if (g_slamExplosion || !g_slamDamage || !g_entitiesReady || g_elapsed < g_slamNext) return;
    g_slamNext = g_elapsed + 1.0;
    if (!g_slamDamageSet)
    {
        HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_slamDamage);
        if (d == NULL || d->id != g_slamDamage)
        {
            if (!(g_slamSaid & 1)) { g_slamSaid |= 1; Log("slam: our damage row %u does not read yet", g_slamDamage); }
            return;
        }
        g_slamRing = g_set.slam_ring >= 3 ? g_set.slam_ring : 0;   /* 0.0.37: fixed from here on: the row and the explosion are made for it */
        d->standard_damage = ExoSlamRingDamage(SLAM_STANDARD, g_slamRing); d->durable_damage = ExoSlamRingDamage(SLAM_DURABLE, g_slamRing); d->push_force = SLAM_PUSH;
        d->status_1_strength = d->status_2_strength = d->status_3_strength = d->status_4_strength = 0.0f;
        g_slamDamageSet = 1;
        Log("slam: damage row %u (a copy of %u): %d / %d, stagger %u, push %u, no status", g_slamDamage, SLAM_DAMAGE_BASE, d->standard_damage,
            d->durable_damage, d->stagger, d->push_force);
    }
    const ElApi* el = FindLibrary();
    if (el == NULL)
    {
        if (g_elapsed > 30.0 && !(g_slamSaid & 2)) { g_slamSaid |= 2; Log("slam: Explosives Library (hade.explosives-library) is not there: hard landings have no shockwave"); }
        return;
    }
    ElExplosion x;
    memset(&x, 0, sizeof x);
    x.size = sizeof x; x.base = (uint32_t)g_set.slam_look; x.damage = g_slamDamage; /* 0.0.31 (the user: "landing explosion is visible and plays a sound"): no particle effect, no camera shake (Explosives
     * Library 0.3.0-cookie.6 flags). Whether the blast's sound rides on its effect is not known: the row is logged below. */
    x.flags = EL_RADII | (g_set.slam_quiet ? EL_NO_EFFECT | EL_NO_SHAKE : 0u) | (g_set.slam_mute ? EL_NO_SOUND : 0u); /* 0.0.34: Explosives Library
     * 0.3.0-cookie.7 (installed) clears +0x40, the audio event id (filediver's field names), with EL_NO_SOUND; SlamMute below stays as the check */
    x.name = g_slamRing ? (g_set.slam_quiet ? "cookie/exo_k/slam_ring" : "cookie/exo_k/slam_ring_loud") : g_set.slam_quiet ? "cookie/exo_k/slam_quiet" : "cookie/exo_k/slam";
    if (g_slamRing)
    {   /* 0.0.37: a ring blast: its damage reaches its edge (an enemy at your side is at the edge of the nearest two) */
        float blast;
        ExoSlamRingShape(g_set.slam_radius, g_slamRing, g_set.slam_clear, &blast, &g_slamRingD);
        x.inner_radius = blast * 0.5f; x.outer_radius = blast; x.shockwave_radius = blast;
    }
    else { x.inner_radius = g_set.slam_radius * 0.35f; x.outer_radius = g_set.slam_radius * 0.7f; x.shockwave_radius = g_set.slam_radius; }
    uint32_t id = el->register_explosion(&x);
    if (id == 0)
    {
        if (g_elapsed > 30.0 && !(g_slamSaid & 4)) { g_slamSaid |= 4; Log("slam: Explosives Library refuses our shockwave so far (%s); still trying", el->status ? el->status() : "?"); }
        return;
    }
    g_slamExplosion = id;
    Log("slam: explosion %u made (our own copy of the game's %d%s), radii %.1f / %.1f / %.1f m, damage row %u", id, g_set.slam_look,
        g_set.slam_quiet ? ", no effect, no shake" : "", (double)x.inner_radius, (double)x.outer_radius, (double)x.shockwave_radius, g_slamDamage);
    if (g_slamRing) Log("slam: the shockwave is %d of them in a ring %.1f m out: none reaches within %.1f m of you (slam_ring, slam_clear)", g_slamRing, (double)g_slamRingD,
        (double)(g_slamRingD - x.shockwave_radius));
    else Log("slam: the shockwave is one blast at your feet (slam_ring 0): it flinches you");
    HfExplosionSettings row;   /* 0.0.31: the whole row once, to find the sound's field if it is still heard */
    if (el->copy_explosion && el->copy_explosion(id, &row))
    {
        char hex[sizeof row * 2 + 1];
        for (size_t i = 0; i < sizeof row; i++) snprintf(hex + i * 2, 3, "%02x", ((const uint8_t*)&row)[i]);
        Log("slam: our explosion's row (%u bytes): %s", (unsigned)sizeof row, hex);
    }
    SlamMute(id);   /* 0.0.33 */
    XRowDump();     /* 0.0.33 */
    SlamShot();
}
/* 0.0.33: the explosion rows. The game's table: 423 pointers at game+0x37CC920, each row's first u32 its own id.
 * Explosives Library moves the table into a block of its own (native rows + 64 private ones) and repoints the game's
 * references, among them `lea rdx, [rip+disp]` at game+0x13C54DF: read there, it names the table the game uses now. */
#define XR_NATIVE 0x37CC920u
#define XR_COUNT 423u
#define XR_LEA 0x13C54DFu
static uintptr_t XRow(uint32_t id)
{
    uint8_t op[3]; int32_t disp; uintptr_t table, row;
    if (!Rd(g_game + XR_LEA, op, 3) || op[0] != 0x48 || op[1] != 0x8D || op[2] != 0x15 || !Rd(g_game + XR_LEA + 3, &disp, 4)) return 0;
    table = g_game + XR_LEA + 7 + (intptr_t)disp;
    if (!Ptr(table + (uintptr_t)id * 8u, &row) || U32(row, 0) != id) return 0;
    return row;
}
static int g_xrDumped;
static void XRowDump(void)   /* once a game: the native rows, for the log (152 bytes each) */
{
    uint8_t b[152]; char hex[sizeof b * 2 + 1]; uintptr_t row; int n = 0;
    if (g_xrDumped) return;
    g_xrDumped = 1;
    for (uint32_t id = 1; id < XR_COUNT; id++)
    {
        if (!Ptr(g_game + XR_NATIVE + (uintptr_t)id * 8u, &row) || !Rd(row, b, sizeof b) || U32(row, 0) != id) continue;
        for (size_t i = 0; i < sizeof b; i++) snprintf(hex + i * 2, 3, "%02x", b[i]);
        Log("xrow %u %s", id, hex);
        n++;
    }
    Log("slam: %d native explosion rows logged (\"xrow\" lines), to find a silent, unseen one", n);
}
/* slam_mute: our own row's +0x40 zeroed (the copy is ours alone: no other explosion changes). */
static void SlamMute(uint32_t id)
{
    uintptr_t row = XRow(id);
    uint32_t was, zero = 0;
    if (!g_set.slam_mute) return;
    if (row == 0 || !Rd(row + 0x40, &was, 4))
    {
        uint8_t op[3] = {0}; int32_t disp = 0; uintptr_t at = 0;
        Rd(g_game + XR_LEA, op, 3); Rd(g_game + XR_LEA + 3, &disp, 4);
        Ptr(g_game + XR_LEA + 7 + (intptr_t)disp + (uintptr_t)id * 8u, &at);
        Log("slam: our explosion's row was not found in the game's table (code %02X %02X %02X, table entry %u: %p, its id %u): the sound stays",
            op[0], op[1], op[2], id, (void*)at, at ? U32(at, 0) : 0u);
        return;
    }
    if (U32(row + 4, 0) != g_slamDamage) { Log("slam: the row at %p is not ours (damage %u): left alone", (void*)row, U32(row + 4, 0)); return; }
    if (was == 0) { Log("slam: our explosion has no sound event (+0x40 is 0: the library's EL_NO_SOUND)"); return; }   /* 0.0.34 */
    if (hf->write(row + 0x40, &zero, 4) != 0 || U32(row + 0x40, 1) != 0) { Log("slam: our explosion's +0x40 could not be written"); return; }
    Log("slam: our explosion's +0x40 (0x%08X, the sound we think) zeroed (slam_mute 1)", was);
}
static int OwnJump(void) { return g_elapsed - g_lastLaunchAt < (double)g_airTime + 1.0; }
static int SlamGuard(void) { return g_set.slam && g_worn && ((g_air && OwnJump()) || g_elapsed < g_slamGuardUntil); }
/* The shockwave (0.0.29). The first play of 0.0.27 never had one: HellForge's spawn_explosion takes only the game's own
 * explosions ("no explosion 459", as the Fire Mortar found), not the library's copy. So the slam is our own projectile
 * (a copy of the Liberator Concussive's round, 1 m/s, no gravity, 0.05 s of life) whose impact and expiry explosion is
 * our copy: fired straight down from 0.4 m above the feet, it goes off where it is made. And the place: the game's
 * position record did not follow the flight (30 to 47 m off at the landing), so the shot waits up to 0.4 s for the
 * game's place to come within 4 m of where the flight went, and goes where the flight went if it never does. */
#define SLAM_SETTLE 0.4
#define SLAM_LIFT 0.4f
static const float kSlamDown[3] = {0.0f, 0.0f, -1.0f};
/* ---- 0.0.86: landing dust (the user, 11-28: "now i want dust when i land, when my feet impact the ground") -----------
 * One burst at the feet when a slam landing is placed: our own copy of a dusty game explosion (Explosives Library: its
 * effect kept, no shake, no sound, radii 0.1 m) on a zero-damage, zero-push row, carried by our own shot fired straight
 * down from 2.5 m at 40 m/s, as the slam's ring is. Four looks are made at the start; dust_look picks one live. */
static const uint32_t kDustLooks[4] = {203u, 10u, 183u, 352u};
static const char* const kDustNames[4] = {"cookie/exo_k/dust_tentacle", "cookie/exo_k/dust_rupture", "cookie/exo_k/dust_hellpod", "cookie/exo_k/dust_titan"};
static const char* const kDustSay[4] = {"Impaler tentacle ground burst (203)", "Rupture Charger dirt spray (10)", "hellpod landing (183)", "Bile Titan crash (352)"};
static uint32_t g_dustDamage, g_dustShot, g_dustExpl[4];
static int g_dustDamageSet, g_dustReady, g_dustFired, g_dustSaid, g_dustLines;
static double g_dustNext;
static void DustSetup(void)
{
    if (g_dustReady || !g_set.dust || !g_dustDamage || !g_dustShot || !g_entitiesReady || g_elapsed < g_dustNext) return;
    g_dustNext = g_elapsed + 1.0;
    if (!g_dustDamageSet)
    {
        HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_dustDamage);
        if (d == NULL || d->id != g_dustDamage) return;
        d->standard_damage = 0; d->durable_damage = 0; d->push_force = 0; d->stagger = 0;
        d->status_1_strength = d->status_2_strength = d->status_3_strength = d->status_4_strength = 0.0f;
        g_dustDamageSet = 1;
    }
    const ElApi* el = FindLibrary();
    if (el == NULL) return;
    for (int i = 0; i < 4; i++)
    {
        if (g_dustExpl[i]) continue;
        ElExplosion x;
        memset(&x, 0, sizeof x);
        x.size = sizeof x; x.base = kDustLooks[i]; x.damage = g_dustDamage; x.name = kDustNames[i];
        x.flags = EL_RADII | EL_NO_SHAKE | EL_NO_SOUND;
        x.inner_radius = 0.05f; x.outer_radius = 0.1f; x.shockwave_radius = 0.1f;
        g_dustExpl[i] = el->register_explosion(&x);
        if (!g_dustExpl[i]) { if (!(g_dustSaid & 1)) { g_dustSaid |= 1; Log("dust: the library refuses look %u so far (%s)", kDustLooks[i], el->status ? el->status() : "?"); } return; }
    }
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_dustShot);
    if (p == NULL || p->type != g_dustShot) return;
    p->velocity = EXO_SLAM_DROP_SPEED; p->gravity = 0.0f; p->drag = 0.0f; p->lifetime = EXO_SLAM_DROP_LIFE;
    p->pellet_count = 1; p->damage = g_dustDamage; p->spawn_effect = 0; p->flight_effect = 0;
    p->impact_explosion = g_dustExpl[0]; p->expiry_explosion = g_dustExpl[0];
    g_dustReady = 1;
    Log("dust: ready: shot %u, looks %u %u %u %u (zero damage, no push, no shake, no sound); dust_look %d = %s", g_dustShot,
        g_dustExpl[0], g_dustExpl[1], g_dustExpl[2], g_dustExpl[3], g_set.dust_look, kDustSay[(g_set.dust_look - 1) & 3]);
}
/* The shockwave's blasts round a place (0.0.37: the ring, one shot after another), from the first that has not gone yet:
 * HF_ACT_DONE all went, HF_ACT_WAITING its effect still loads (call again), 0 refused. */
static int SlamRing(const float pos[3], int* fired)
{
    int n = g_slamRing ? g_slamRing : 1;
    while (*fired < n)
    {
        float at[3];
        ExoSlamRingPoint(pos, g_slamRing, g_slamRingD, *fired, at);
        if (g_slamDrop) at[2] += EXO_SLAM_DROP_FROM - SLAM_LIFT;   /* 0.0.38: from over the feet, down to the ground (0.0.47: slam_drop 1 only) */
        int r = hf->spawn_projectile(g_mod, g_slamShot, at, kSlamDown);
        if (r != (int)HF_ACT_DONE && r != (int)HF_ACT_REQUESTED && r != (int)HF_ACT_QUEUED) return r == (int)HF_ACT_WAITING ? r : 0;
        (*fired)++;
    }
    return HF_ACT_DONE;
}
/* The steps of the jump's squat, as animation events of the avatar's state machine (what they are: at SaFire, below). */
#define SA_FALL 0x7ACD1186u
#define SA_LAND_LIGHT 0xFE265687u
#define SA_LAND_MEDIUM 0x47F619C5u
#define SA_HOVER 0x086C5672u
enum { SA_STEP_SQUAT = 1, SA_STEP_FALL, SA_STEP_LIGHT, SA_STEP_HOVER };   /* 1.0.8: said between machines: never renumber */
static const struct { uint32_t name; const char* what; } kSaStep[5] = {{0, "nothing"}, {SA_LAND_MEDIUM, "the squat (land_medium)"},
    {SA_FALL, "the light dip (fall)"}, {SA_LAND_LIGHT, "the light dip (land_light)"}, {SA_HOVER, "the launch (hover)"}};
static int SaFire(uint32_t unit, uint32_t name);
static int SaStep(uint32_t unit, int step) { return SaFire(unit, kSaStep[step].name); }
#include "exo_fire.h"  /* 1.0.9: the log follows the burnt pack's fire to your health */
#include "exo_net.h"   /* 1.0.6: co-op: the host does a joined wearer's shockwave; 1.0.8: the others see your squat */
/* At the slam's placed spot (the feet, 0.4 m up). Its own retries (DustTick) while its effect loads, up to half a second:
 * it never holds the shockwave back. */
static float g_dustPos[3];
static double g_dustArmedAt;
static int g_dustPending;
static void DustArm(const float feet[3]) { if (g_dustFired || g_dustPending) return; memcpy(g_dustPos, feet, 12); g_dustArmedAt = g_elapsed; g_dustPending = 1; }
static int DustFire(const float feet[3], double since)
{
    if (g_dustFired || !g_set.dust || !g_dustReady) return 1;
    int look = (g_set.dust_look - 1) & 3;
    int r = DustShoot(feet, g_avatar);
    if (r == (int)HF_ACT_WAITING && since < 0.5) return 0;
    g_dustFired = 1;
    if (g_dustLines++ < 60) Log("dust: %s (%s)", r == (int)HF_ACT_DONE || r == (int)HF_ACT_REQUESTED || r == (int)HF_ACT_QUEUED ? "a burst at your feet" :
        r == (int)HF_ACT_WAITING ? "skipped: its effect was still loading after half a second" : "not made", kDustSay[look]);
    return 1;
}
static void DustTick(void) { if (g_dustPending && DustFire(g_dustPos, g_elapsed - g_dustArmedAt)) g_dustPending = 0; }
static void SlamDrive(void)
{
    if (!g_slamWant) return;
    if (!g_slamShotSet)
    {
        g_slamWant = 0;
        if (g_slamLines++ < 200) Log("slam: no shockwave (our shot is not made: see the slam lines at the start of the log)");
        return;
    }
    if (!g_slamPlaced)
    {
        float read[3] = {0, 0, 0};
        int haveRead = PositionOf(g_avatar, read), place = ExoSlamPlace(haveRead, read, g_airFromHave, g_slamFlown);
        if (place != 1 && g_elapsed - g_slamAt < SLAM_SETTLE) return;   /* the game's place may still be catching up */
        float dx = read[0] - g_slamFlown[0], dy = read[1] - g_slamFlown[1], dz = read[2] - g_slamFlown[2];
        if (!place)
        {
            g_slamWant = 0;
            if (g_slamLines++ < 200) Log("slam: where you are does not read: no shockwave");
            return;
        }
        memcpy(g_slamPos, place == 1 ? read : g_slamFlown, 12);
        g_slamPos[2] += SLAM_LIFT; g_slamPlaced = 1; g_slamShotAt = g_elapsed;
        if (g_slamLines++ < 200) Log("slam: shockwave at %.1f, %.1f, %.1f, %.2f s after the landing (%s; the two are %.1f m apart)", (double)g_slamPos[0], (double)g_slamPos[1],
            (double)g_slamPos[2], g_elapsed - g_slamAt, place == 1 ? "where the game says you are" : haveRead ? "where the flight took you: the game's place stayed off" :
            "where the flight took you: the game's place does not read", haveRead && g_airFromHave ? (double)sqrtf(dx * dx + dy * dy + dz * dz) : 0.0);
        int told = NetLandTell(g_slamPos, g_slamDown);   /* 1.0.6: nothing alone */
        if (NetJoined())   /* the shockwave is the host's to set off; the dust here is drawn here */
        {
            DustArm(g_slamPos); DustTick();
            g_slamWant = 0;
            if (g_slamLines++ < 200) Log("slam: shockwave %s", told ? "asked of the host" : "not asked of the host: none");
            return;
        }
    }
    DustArm(g_slamPos); DustTick();   /* 0.0.86 */
    int n = g_slamRing ? g_slamRing : 1;   /* 0.0.37: the ring, one shot after another (a shot still loading: the rest next update) */
    int r = SlamRing(g_slamPos, &g_slamFired);
    if (r == (int)HF_ACT_WAITING && g_elapsed - g_slamShotAt < 0.5) return;
    if (r != (int)HF_ACT_DONE)
    {
        g_slamWant = 0;
        if (g_slamLines++ < 200) Log("slam: shockwave %s (%d of %d blast(s) went)", r == (int)HF_ACT_WAITING ? "skipped: its effect was still loading after half a second" : hf->last_log(g_mod), g_slamFired, n);
        return;
    }
    g_slamWant = 0;
    if (g_slamLines++ < 200)
    {
        if (g_slamRing) Log("slam: shockwave set off: %d blasts in a ring %.1f m out", n, (double)g_slamRingD);
        else Log("slam: shockwave set off");
    }
}
/* A landing (MeasureAir): after the pack's own jump the guard stays up a moment longer, and a fast one is a slam. */
static double g_slamSoundAt = -100.0, g_cushionAt = -100.0;   /* 0.0.89 */
static void Slam(float down)
{
    if (!g_set.slam || !g_worn || !OwnJump()) return;
    g_slamGuardUntil = g_elapsed + 0.6;
    if (down < g_set.slam_speed) return;
    for (int i = 0; i < 3; i++) g_slamFlown[i] = g_airFrom[i] + g_airMove[i];
    g_slamDown = down;
    g_slamAt = g_elapsed; g_slamWant = 1; g_slamPlaced = 0; g_slamFired = 0; g_slamCount++; g_dustFired = 0; g_dustPending = 0;
    if (g_slamLines++ < 200) Log("slam: landed at %.1f m/s", (double)down);
    SlamDrive();
}
/* Damage about to land on the Helldiver: the landing's own and our shockwave's are taken away; every hit in those moments is logged. */
static void DamagePre(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    (void)mod; (void)user;
    HfDamageEvent* d = &e->damage;
    if (!g_worn || g_avatar == 0 || d->target != g_avatar) return;
    /* 0.0.79: any fall's impact, worn (fall_guard), with or without the slam: before, a plain drop was left on, and slam 0 lost the landing's guard too */
    int fall = ExoFallCancels(g_set.fall_guard, g_worn, g_state.on, g_air, g_elapsed - g_landedAt, d->kind);
    int guard = g_set.slam && SlamGuard(), shock = g_set.slam && g_elapsed - g_slamAt < SLAM_SETTLE + 0.8 + (NetJoined() ? NET_WAVE_LATE : 0.0);   /* 0.0.29: the shot may wait for the place */
    if (!guard && !shock && !fall) return;
    int why = ExoSlamCancels(guard, shock, d->kind, d->amount, SLAM_STANDARD);
    if (!why && fall) why = 3;
    if (g_slamLines++ < 200) Log("slam: a hit on you (kind %u, element %u, amount %d, dealer %u): %s", d->kind, d->element, d->amount, d->dealer,
        why == 2 ? "our own shockwave, taken away" : why == 1 ? "the landing's own, taken away" : why == 3 ? "a fall's, taken away (fall_guard)" : "not the landing's: left");
    if (why) e->cancel = 1;
    if (why == 3 && g_set.trigger_sounds && g_elapsed - g_slamSoundAt > 1.0 && g_elapsed - g_cushionAt > 1.0) { g_cushionAt = g_elapsed; Sound(EXO_SOUND_CUSHION); }   /* 0.0.89 */
}

static void SquatLand(void);   /* 0.0.28 */
/* ---- 0.0.29: the flight kept to its shape --------------------------------------------------------------------------- */
/* Straight up, as the user first asked ("jumping now works more horizontally than vertically"), and the same landing
 * every time ("landing isnt consistent at all"): sideways speed over jump_drift fades, a fall faster than jump_fall is
 * held there (ExoFlightTrim). Only in the pack's own flight, only our Helldiver (add_velocity is the local one). */
static float g_trimSide, g_trimFall, g_carry[2], g_carryGiven;
static int g_trimLines;
static double g_carryAt = -100.0;
/* 0.0.30: the ground speed now, as the run the next jump carries. */
static void CarryTake(void)
{
    float hv[3] = {0, 0, 0};
    if (!g_avatar || !VelocityOf(g_avatar, hv)) hv[0] = hv[1] = 0.0f;
    g_carry[0] = hv[0]; g_carry[1] = hv[1]; g_carryAt = g_elapsed; g_carryGiven = 0.0f;
}
static void FlightShape(const float v[3], float dt)
{
    float push[3];
    if (!g_air || !OwnJump() || g_landHeard) return;
    float carried = ExoCarrySpeed(g_carry, g_set.jump_carry);
    /* 0.0.30: the run given back in the first 0.6 s of the flight, once the Helldiver is off the ground (on it, walking
     * resets sideways speed every update); the squat's crouch had slowed him to a crawl by the time the jump started. */
    if (g_elapsed - g_lastLaunchAt < 0.6 && v[2] > 1.0f && ExoCarry(v, g_carry, g_set.jump_carry, push))
    {
        if (!hf->add_velocity(g_mod, push)) { if (g_trimLines++ < 5) Log("flight: the push was refused: %s", hf->last_log(g_mod)); return; }
        g_carryGiven += sqrtf(push[0] * push[0] + push[1] * push[1]);
        return;
    }
    if (!ExoFlightTrim(v, ExoDriftLimit(g_set.jump_drift, carried), g_set.jump_fall, dt, push)) return;
    if (!hf->add_velocity(g_mod, push)) { if (g_trimLines++ < 5) Log("flight: the push was refused: %s", hf->last_log(g_mod)); return; }
    g_trimSide += sqrtf(push[0] * push[0] + push[1] * push[1]);
    if (push[2] > g_trimFall) g_trimFall = push[2];
}
static void FlightShapeSay(void)
{
    if (g_carryGiven > 0.0f && g_trimLines++ < 200) Log("flight: your run carried in: %.1f m/s at the key, %.1f m/s given back after the crouch (jump_carry %.2f)",
        (double)ExoCarrySpeed(g_carry, 1.0f), (double)g_carryGiven, (double)g_set.jump_carry);
    g_carryGiven = 0.0f;
    if (g_trimSide <= 0.0f && g_trimFall <= 0.0f) return;
    if (g_trimLines++ < 200) Log("flight: %.1f m/s of sideways speed taken away (over %.1f m/s: jump_drift or your run); the fall held at %.0f m/s (%.1f m/s at most in one update)",
        (double)g_trimSide, (double)ExoDriftLimit(g_set.jump_drift, ExoCarrySpeed(g_carry, g_set.jump_carry)), (double)g_set.jump_fall, (double)g_trimFall);
    g_trimSide = 0.0f; g_trimFall = 0.0f;
}

static void MeasureAir(const float v[3], float dt)
{
    if (!g_air)
    {
        if (fabsf(v[2]) <= 2.5f) return;
        g_air = 1; g_airUp = 0; g_airDown = 0; g_airTime = 0; g_airCalm = 0; g_airRise = 0; g_airTop = 0; g_airPaid = 0; g_landHeard = 0;
        g_airMove[0] = g_airMove[1] = g_airMove[2] = 0; g_airFromHave = PositionOf(g_avatar, g_airFrom); g_airWent = -1.0f;   /* 0.0.27 */
    }
    /* 0.0.18: a fall that just stopped is the landing (the air itself only ends 0.3 s later, too late for a sound).
     * Heard after the pack's own jump, and after any fall while the exoskeleton is heard. */
    if (!g_landHeard && g_airTime >= 0.2f && ExoLanding(g_prevVz, v[2], g_airDown))
    {
        g_landHeard = 1;
        g_airWent = sqrtf(g_airMove[0] * g_airMove[0] + g_airMove[1] * g_airMove[1]);   /* 0.0.27: the flight ends here, what follows is walking */
        Slam(-g_airDown);
        SquatLand();   /* 0.0.28 */
        if (StepSounds() && (g_set.steps == 2 || g_state.on || g_elapsed - g_lastLaunchAt < (double)g_airTime + 1.0))
        {
            int slam = g_set.trigger_sounds && g_worn && OwnJump() && -g_airDown >= g_set.slam_speed;   /* 0.0.89 */
            ExoPlay play = slam ? ExoSlamPlay(&g_steps, g_airDown, g_set.step_volume) : ExoLandPlay(&g_steps, g_airDown, g_set.step_volume);
            if (slam) g_slamSoundAt = g_elapsed;
            if (g_soundLines++ < 300) Log("sound: %s (a landing at %.1f m/s)", kExoSoundNames[play.id], (double)-g_airDown);
            PlayNow(&play);
        }
    }
    /* Rising faster than 5 m/s is a jump: it costs battery, once. (0.0.3 only looked at the first moment in the air, when
     * the launch had not built up yet: the second test's jumps cost nothing.) */
    if (!g_airPaid && v[2] > 5.0f)
    {
        g_airPaid = 1;
        /* 0.0.11: only the pack's own launch, which builds up; a blast that throws you is free and silent. */
        float launch = g_haveJump ? g_jumpLaunch : 0.0f, takeoff = g_haveJump ? g_jumpTakeoff : 0.0f;
        if (g_set.jump_detect == 3 && g_packAbilityReads && LaunchAbility() != 0)
        {
            /* 0.0.12: the pack's own launch ability decides; MeasurePackAbility counted the jump when it began. */
            int launched = g_elapsed - g_launchOpen < 1.5, refused = launched && g_refusedAt == g_launchOpen;
            g_launchOpen = -100.0;
            if (g_launchLines++ < 200) Log("launch: %+.1f m/s in one update of %.0f ms; the pack's launch ability %s: %s", (double)(v[2] - g_prevVz), (double)(dt * 1000.0f),
                launched ? "ran" : "did not run", refused ? "a jump the battery was too low for, and it happened all the same (the block did not hold)" :
                launched ? "a jump, counted when it began" : "not the pack, you were thrown: no cost");
            if (refused) PayJump(NULL);
        }
        else
        {
            int rule = g_set.jump_detect == 1 ? 1 : 2;
            int ours = ExoIsJump(g_prevVz, v[2], dt, launch, takeoff, rule);
            if (g_launchLines++ < 200) Log("launch: %+.1f m/s in one update of %.0f ms (the pack's thrust: at most %.1f; jump_detect %d): %s", (double)(v[2] - g_prevVz),
                (double)(dt * 1000.0f), (double)ExoJumpStep(dt, launch), rule, ours ? "a jump" : "not the pack, you were thrown: no cost");
            if (ours) { g_lastLaunchAt = g_elapsed; PayJump(NULL); }
        }
    }
    for (int i = 0; i < 3; i++) g_airMove[i] += v[i] * dt;   /* 0.0.27: where the flight goes */
    g_airTime += dt;
    g_airRise += v[2] * dt;   /* the height, by adding up the vertical speed (the position record 0.0.2 read did not follow the jump) */
    if (g_airRise > g_airTop) g_airTop = g_airRise;
    if (v[2] > g_airUp) g_airUp = v[2];
    if (v[2] < g_airDown) g_airDown = v[2];
    if (fabsf(v[2]) >= 0.5f) { g_airCalm = 0; return; }
    if ((g_airCalm += dt) < 0.3f) return;   /* still for 0.3 s: on the ground (the top of a jump passes faster) */
    g_air = 0; g_landedAt = g_elapsed;
    FlightShapeSay();   /* 0.0.29 */
    if (g_airLines++ >= 400) return;
    Log("air: %.2f s, up %.1f m/s, down %.1f m/s, rose %.1f m, ended %+.1f m from the start%s", (double)g_airTime, (double)g_airUp,
        (double)-g_airDown, (double)g_airTop, (double)g_airRise, g_boosting ? " (boost on)" : "");
    Log("flight: %.1f m over the ground", (double)(g_airWent >= 0.0f ? g_airWent : sqrtf(g_airMove[0] * g_airMove[0] + g_airMove[1] * g_airMove[1])));   /* 0.0.27 */
}
/* 0.0.14: does the boost bite? (Fifth test: after the battery ran empty the speed fields were set as before, and the
 * Helldiver ran no faster than without.) The measure is the speed held with the boost off: a status window where the
 * average is within 7% of the top. With the boost on for a second or more, a window that runs at that speed and no
 * faster is a boost that does not bite: the log says what the fields, the stamina and the abilities read, and the
 * fields are put back and set again, once every 6 s. Jump landings and the air are left out of both. */
static float g_plainTop, g_pSum, g_pMax, g_bSum, g_bMax, g_bTime;
static int g_pN, g_bN, g_biteState, g_biteLines, g_plainLines, g_reasserts;
static double g_biteAt = -100.0, g_emptyAt = -100.0, g_abilityAt = -100.0;
static uint32_t g_avatarNow;
static uint32_t g_packAbility;
/* 0.0.47: the verdict on the samples with the boost on so far (BiteCheck ran only at the status line, with the boost still
 * on, and the user always switched it off before: it never fired in a play). Too few yet: they carry over. `on`: the boost
 * is still on (the fields may be set again). */
#define EXO_BITE_MIN 20
#define EXO_BITE_TIME 0.5f
static void BiteJudge(const char* when, int on)
{
    if (g_bN < EXO_BITE_MIN || g_bTime < EXO_BITE_TIME) return;
    int route = g_set.route, verdict = route == 1 || route == 2 ? ExoBiteVerdict(g_bN, g_bSum, g_bMax, g_plainTop, EXO_BITE_MIN) : 0;
    if (verdict > 0)
    {
        if (g_biteState < 0) Log("boost bites again: %.2f m/s (without it %.2f); the fields were set again %d time(s)", (double)g_bMax, (double)g_plainTop, g_reasserts);
        g_biteState = 1;
    }
    else if (verdict < 0)
    {
        g_biteState = -1;
        float stamina = -0.01f;
        StaminaOf(g_avatarNow, &stamina);
        if (g_biteLines++ < 120) Log("boost NOT biting (%s, %d samples, route %d): %.2f m/s at most with the boost on, %.2f without. The fields read jog %.2f, sprint %.2f, "
            "exhausted sprint %.2f (before the boost %.2f, %.2f, %.2f); the bonus lookup answered %ld jog and %ld sprint ask(s) this stretch%s; stamina %.0f%%; "
            "ability %u, pack ability %u; %.0f s since the battery ran empty, %.0f s since a refused jump, %.0f s since a jump, %.0f s since the Helldiver's ability changed",
            when, g_bN, route, (double)g_bMax, (double)g_plainTop, (double)SpeedNow(&g_jog), (double)SpeedNow(&g_sprint), (double)SpeedNow(&g_tired),
            (double)g_jog.stock, (double)g_sprint.stock, (double)g_tired.stock, (long)g_kitJogN, (long)g_kitSprintN, g_kitHooked ? "" : " (it is not hooked)",
            (double)(stamina * 100.0f), g_ability, g_packAbility, g_elapsed - g_emptyAt, g_elapsed - g_refusedAt, g_elapsed - g_lastLaunchAt, g_elapsed - g_abilityAt);
        if (on && g_elapsed - g_biteAt >= 6.0)
        {
            g_biteAt = g_elapsed; g_reasserts++;
            Log("boost: set again (%d): the fields are put back and set anew", g_reasserts);
            SpeedAgain(&g_jog); SpeedAgain(&g_sprint); SpeedAgain(&g_tired);
        }
    }
    g_bSum = 0; g_bMax = 0; g_bN = 0; g_bTime = 0;
}
/* At each status line: the measure without the boost, and the verdict so far while it is on. */
static void BiteCheck(void)
{
    float plain = g_pN ? g_pSum / (float)g_pN : 0.0f;
    if (g_pN >= 40 && plain >= 0.93f * g_pMax && plain > g_plainTop + 0.05f)
    {
        g_plainTop = plain;
        if (g_plainLines++ < 12) Log("speed without the boost: %.2f m/s held (what the boost is checked against)", (double)plain);
    }
    if (g_boosting) BiteJudge("while on", 1);
    g_pSum = 0; g_pMax = 0; g_pN = 0;
}
/* 0.0.47: the boost switched on or off (Boost): a stretch ends with its verdict, a new one starts with nothing. */
static void BiteStretch(int on)
{
    if (!on) BiteJudge("at the switch-off", 0);
    g_bSum = 0; g_bMax = 0; g_bN = 0; g_bTime = 0;
    if (on) { g_kitJogN = 0; g_kitSprintN = 0; }
}
/* ---- the pack's lights (0.0.15) --------------------------------------------------------------------------------------
 * The Jump Pack's light bars are material BE2862C3AC0EFEF8. Its file holds 204 bytes of numbers; the one named
 * 0xE139131E (at +0xB4, 1.0 in the file) is the charge the bars show, and our jump record names that very hash at
 * +0x74, followed by four numbers nobody has named (1, 1, 0, 1 at +0x78 .. +0x84). Nothing in HellForge changes a
 * material while the game runs, so this build MEASURES: it finds every place in memory that holds those 204 bytes (the
 * file's copy, and with luck one per pack in the world), and logs each change the game makes to them. Read only.
 * The search runs on the worker thread once the pack has been on the back for two seconds, once per pack. */
#define LIGHT_MAX 16
#define LIGHT_SIZE 0xCCu
#define LIGHT_SIG 0x3F8000003F7FF2E5ull   /* the bar's colour (0.9998, 1.0, ...) at +0x7C: what the search looks for */
#define LIGHT_SIG_AT 0x7Cu
#define LIGHT_VALUE 0xB4u
/* 0.0.16: our pack has a material of its own (cookie/exo_k/lights, _tools\build_exo_pack.py): the same numbers, but for the
 * grey at +0x88, which is one, two and three last-digit steps off the Jump Pack's. A place that holds THAT is our pack's
 * and nobody else's, so with lights = 2 the battery is written there: the charge, and the bar's two colours. */
#define LIGHT_OURS 0x3E7A786E3E7A786Dull
#define LIGHT_OURS_AT 0x88u
#define LIGHT_COLOUR_A 0x7Cu
#define LIGHT_COLOUR_B 0xB8u
typedef struct LightPlace { uintptr_t at, base; uint32_t kind; uint8_t now[LIGHT_SIZE]; float low, high, logged; int gone, ours, wrote; float last[7]; } LightPlace;
static LightPlace g_light[LIGHT_MAX];
static volatile LONG g_lightHits, g_lightDone;
static int g_lightRunning, g_lightSearches, g_lightLines, g_lightCount;
static uint32_t g_lightFor;
static uint64_t g_lightBytes;
static DWORD g_lightMs;
static double g_wornAt;

/* The material's numbers, but for the ones the game may change. */
static int LightFits(const uint8_t* b, int ours)
{
    static const struct { uint32_t at, bits; } is[] = {{0x28, 0x40400000u}, {0xA0, 0x40800000u}, {0xC8, 0x3F000000u},
        {0x7C, 0x3F7FF2E5u}, {0x80, 0x3F800000u}, {0x84, 0u}, {0x88, 0x3E7A786Cu}, {0x8C, 0x3E7A786Cu}, {0x90, 0x3E7A786Cu}, {0xB8, 0x3F800000u}, {0xBC, 0x3F800000u}, {0xC0, 0u}};
    static const struct { uint32_t at, bits; } own[] = {{0x88, 0x3E7A786Du}, {0x8C, 0x3E7A786Eu}, {0x90, 0x3E7A786Fu}};
    for (size_t i = 0; i < (ours ? 3u : sizeof is / sizeof is[0]); i++) { uint32_t v; memcpy(&v, b + is[i].at, 4); if (v != is[i].bits) return 0; }
    if (ours) for (size_t i = 0; i < 3; i++) { uint32_t v; memcpy(&v, b + own[i].at, 4); if (v != own[i].bits) return 0; }
    float s; memcpy(&s, b + LIGHT_VALUE, 4);
    return s > -100.0f && s < 100.0f;
}
static float LightValue(const uint8_t* b) { float s; memcpy(&s, b + LIGHT_VALUE, 4); return s; }

static DWORD WINAPI LightThread(void* unused)
{
    (void)unused;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    HANDLE self = GetCurrentProcess();
    HMODULE mine = NULL;
    GetModuleHandleExA(0x4 /* from address */ | 0x2 /* unchanged refcount */, (LPCSTR)(void*)&g_light, &mine);
    DWORD start = GetTickCount();
    MEMORY_BASIC_INFORMATION mi;
    int local = 0;
    void* stack = VirtualQuery(&local, &mi, sizeof mi) == sizeof mi ? mi.AllocationBase : NULL;
    for (uintptr_t at = 0x10000; at < (uintptr_t)0x7FFFFFFE0000ull && VirtualQuery((void*)at, &mi, sizeof mi) == sizeof mi; at = (uintptr_t)mi.BaseAddress + mi.RegionSize)
    {
        if (GetTickCount() - start > 30000u || g_lightHits >= LIGHT_MAX) break;
        if (mi.State != MEM_COMMIT || mi.Type == MEM_MAPPED || (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS | PAGE_WRITECOMBINE)) || (HMODULE)mi.AllocationBase == mine || mi.AllocationBase == stack) continue;
        uintptr_t base = (uintptr_t)mi.BaseAddress;
        int joined = 0;
        for (size_t off = 0; off < mi.RegionSize; off += 1u << 20)
        {
            size_t n = mi.RegionSize - off < (1u << 20) ? mi.RegionSize - off : (1u << 20);
            SIZE_T got = 0;
            if (GetTickCount() - start > 30000u) break;
            if (!ReadProcessMemory(self, (void*)(base + off), g_huntBuf + 8, n, &got) || got != n) { joined = 0; continue; }
            g_lightBytes += n;
            for (size_t p = joined ? 4 : 8; p + 8 <= n + 8; p += 4)
            {
                uint64_t v; memcpy(&v, g_huntBuf + p, 8);
                if ((v != LIGHT_SIG && v != LIGHT_OURS) || g_lightHits >= LIGHT_MAX) continue;
                int ours = v == LIGHT_OURS;
                uintptr_t block = base + off + p - 8 - (ours ? LIGHT_OURS_AT : LIGHT_SIG_AT);
                LightPlace* l = &g_light[g_lightHits];
                if (!ReadProcessMemory(self, (void*)block, l->now, LIGHT_SIZE, &got) || got != LIGHT_SIZE || !LightFits(l->now, ours)) continue;
                l->at = block; l->base = (uintptr_t)mi.AllocationBase; l->kind = mi.Type; l->gone = 0; l->ours = ours; l->wrote = 0;
                InterlockedIncrement(&g_lightHits);
            }
            memcpy(g_huntBuf, g_huntBuf + n, 8);
            joined = 1;
        }
    }
    g_lightMs = GetTickCount() - start;
    InterlockedExchange(&g_lightDone, 1);
    return 0;
}
static void RealLightHunt(void)
{
    HANDLE thread = CreateThread(NULL, 0, LightThread, NULL, 0, NULL);
    if (thread) CloseHandle(thread); else { Log("lights: the search could not be started (error %lu)", GetLastError()); g_lightRunning = 0; }
}
static void (*StartLightHunt)(void) = RealLightHunt;

/* lights = 2: the battery into our own material's numbers. The charge in half per cents, the colour as the HUD bar has it
 * (red, yellow, green; grey while locked), in the linear numbers a material holds. Checked to be ours at every update. */
static int g_lightWrites, g_lightBack, g_lightSaid;
static double g_lightTold;
static void LightWrite(LightPlace* l, int place)
{
    float want[7], now[7];
    uint32_t c = ExoBarColor(roundf(g_state.charge), 1, g_state.locked);
    want[0] = roundf(g_state.charge * 2.0f) / 200.0f;
    for (int k = 0; k < 3; k++) want[1 + k] = want[4 + k] = powf((float)((c >> (16 - 8 * k)) & 0xFFu) / 255.0f, 2.2f);
    memcpy(&now[0], l->now + LIGHT_VALUE, 4); memcpy(&now[1], l->now + LIGHT_COLOUR_A, 12); memcpy(&now[4], l->now + LIGHT_COLOUR_B, 12);
    if (l->wrote && memcmp(now, l->last, sizeof now) != 0) g_lightBack++;   /* something else wrote there since: the game drives it too */
    if (memcmp(now, want, sizeof now) == 0) { l->wrote = 1; memcpy(l->last, want, sizeof want); return; }
    HANDLE self = GetCurrentProcess();
    SIZE_T put = 0;
    if (!WriteProcessMemory(self, (void*)(l->at + LIGHT_VALUE), &want[0], 4, &put) || !WriteProcessMemory(self, (void*)(l->at + LIGHT_COLOUR_A), &want[1], 12, &put) ||
        !WriteProcessMemory(self, (void*)(l->at + LIGHT_COLOUR_B), &want[4], 12, &put))
    { l->gone = 1; Log("lights %d: could not be written (error %lu): left alone from here on", place, GetLastError()); return; }
    memcpy(l->now + LIGHT_VALUE, &want[0], 4); memcpy(l->now + LIGHT_COLOUR_A, &want[1], 12); memcpy(l->now + LIGHT_COLOUR_B, &want[4], 12);
    memcpy(l->last, want, sizeof want); l->logged = want[0];
    g_lightWrites++;
    if (!l->wrote) Log("lights %d: our pack's own material: its charge and its colours follow the battery from now on (lights = 2); the first: charge %.3f, colour %.3f %.3f %.3f",
        place, (double)want[0], (double)want[1], (double)want[2], (double)want[3]);
    l->wrote = 1;
}
static void LightStepBegin(void)
{
    const LightStep* s = &g_lightSteps[g_probe];
    g_probeAt = g_elapsed;
    for (int i = 0; i < g_lightCount; i++) g_light[i].low = g_light[i].high = LightValue(g_light[i].now);
    if (s->at) Log("light probe %d of %d: +0x%02x of our jump record is %.2f now (the others as the Jump Pack has them), the cooldown 3 s: jump once", g_probe + 1, LIGHT_STEPS, s->at, (double)s->value);
    else Log("light probe %d of %d: nothing changed but the cooldown, 3 s: jump once", g_probe + 1, LIGHT_STEPS);
    InterlockedExchange(&g_jumpDirty, 1);
}
/* ---- lights = 3 (0.0.17): the fill, by the engine call the game makes ------------------------------------------------ */
#define LF_BUILD "25480438"
/* LF_DESCRIPTOR (entity -> its descriptor), its pin and LfDescriptorFn: above, with ResourceOf, which calls it too since 0.0.46 */
#define LF_CODE 0x9B462Du         /* the game's own walk over the pack's meshes and materials, and its three calls */
#define LF_CODE_PIN "48 8B 05 D4 1C 97 02 0F 28 F0 33 FF 48 8B 48 18 48 8B 81 A8 01 00 00 41 8B 4E 0C FF D0 85 C0 0F 84 0A 01 00 00 48 89 AC 24 B0 00 00 00 " \
    "48 89 74 24 60 90 48 8B 05 A1 1C 97 02 8B D7 48 8B 48 18 48 8B 81 B8 01 00 00 41 8B 4E 0C FF D0 48 8B 0D 87 1C 97 02 48 8B E8 33 F6 48 8B 91 E8 00 00 00 " \
    "48 8B C8 4C 8B 42 08 41 FF D0 85 C0 0F 84 8E 00 00 00 90 48 8B 05 61 1C 97 02 8B D6 48 8B 88 E8 00 00 00 48 8B 41 18 48 8B CD FF D0 48 8B 0D 48 1C 97 02 " \
    "4C 8D 44 24 30 BA 5A 39 85 C9 48 8B D8 4C 8B 49 28 48 8B C8 41 FF 51 10 48 8B 0D 29 1C 97 02 4C 8D 44 24 30 BA EB 23 66 A2 4C 8B 49 28 48 8B CB 41 FF 51 10 " \
    "48 8B 0D 0D 1C 97 02 0F 28 D6 41 8B 57 74 4C 8B 41 28 48 8B CB 41 FF 10"
#define LF_ENGINE 0x3326308u      /* [game.dll + this] = the engine's API: +0x18 units, +0xE8 meshes, +0x28 materials */
typedef uint32_t (*LfUnitCountFn)(uint32_t unit);
typedef void* (*LfUnitMeshFn)(uint32_t unit, uint32_t index);
typedef uint32_t (*LfMeshCountFn)(void* mesh);
typedef void* (*LfMeshMaterialFn)(void* mesh, uint32_t index);
typedef void (*LfScalarFn)(void* material, uint32_t name, float value);
static LfDescriptorFn LightDescriptor;   /* the game's, unless a test puts its own here */
static int g_fillOff, g_fillChecked, g_fillSaid, g_fillCalls, g_fillSets, g_fillSkips, g_fillTold;
static uint32_t g_fillFor;
static float g_fillValue = -1.0f;
static double g_fillAt, g_fillToldAt;
/* Off for the session, said once. The record names the game's own fill again at the next update (LightDrive). */
static int FillStop(const char* why)
{
    if (!g_fillOff) Log("lights: the mod's own fill is OFF for this session: %s. The bars keep the game's fill (the cooldown); their colour still follows the battery", why);
    g_fillOff = 1;
    return 0;
}
static int FillFits(void)
{
    if (g_fillChecked) return !g_fillOff;
    g_fillChecked = 1;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL || hf->build_id == NULL) return FillStop("this HellForge cannot compare game code");
    if (strcmp(hf->build_id(), LF_BUILD) != 0) return FillStop("the game build is not " LF_BUILD);
    if (!hf->code_matches(g_game + LF_DESCRIPTOR, LF_DESCRIPTOR_PIN)) return FillStop("the entity descriptor lookup is not the code read on 2026-11-20");
    if (!hf->code_matches(g_game + LF_CODE, LF_CODE_PIN)) return FillStop("the game's own light update is not the code read on 2026-11-20");
    Log("lights: the game code fits (descriptor lookup at game.dll+0x%X, the Jump Pack's light update at game.dll+0x%X)", LF_DESCRIPTOR, LF_CODE);
    return 1;
}
/* How full the bars of the pack on the back are, 0 .. 1: the game's own call, on that pack's unit only. 1 set. */
static int LightFill(float value)
{
    uintptr_t engine, units, meshes, materials, f[5];
    uint8_t probe;
    if (g_fillOff || !g_game || !g_packEntity || !FillFits()) return 0;
    if (!Ptr(g_game + LF_ENGINE, &engine) || !Ptr(engine + 0x18u, &units) || !Ptr(engine + 0xE8u, &meshes) || !Ptr(engine + 0x28u, &materials) ||
        !Ptr(units + 0x1A8u, &f[0]) || !Ptr(units + 0x1B8u, &f[1]) || !Ptr(meshes + 0x8u, &f[2]) || !Ptr(meshes + 0x18u, &f[3]) || !Ptr(materials, &f[4]))
        return FillStop("the engine's tables do not read");
    for (int i = 0; i < 5; i++) if (!Rd(f[i], &probe, 1)) return FillStop("an engine function does not read");
    const uint8_t* d = (LightDescriptor != NULL ? LightDescriptor : (LfDescriptorFn)(g_game + LF_DESCRIPTOR))(g_packEntity);
    if (d == NULL || U32((uintptr_t)d + 0x8u, 0) != g_packEntity) { g_fillSkips++; return 0; }
    uint32_t unit = U32((uintptr_t)d + 0xCu, 0);
    if (unit == 0 || unit == 0xFFFFFFFFu) { g_fillSkips++; return 0; }   /* no unit (yet): asked again later. 1.0.5: not +0x14 bit 0, which a pack a friend called in does not have here */
    int say = g_fillSaid < 2, set = 0;
    if (say)   /* before the calls, so the log names the step should the game stop in it */
    {
        g_fillSaid++;
        Log("lights: setting the fill %.3f on entity %u (unit %u) with the engine's own calls (meshes %p, mesh %p, materials %p, material %p, set %p)",
            (double)value, g_packEntity, unit, (void*)f[0], (void*)f[1], (void*)f[2], (void*)f[3], (void*)f[4]);
    }
    uint32_t count = ((LfUnitCountFn)f[0])(unit);
    if (count > 64) return FillStop("the pack's unit reports more than 64 meshes");
    for (uint32_t i = 0; i < count; i++)
    {
        void* mesh = ((LfUnitMeshFn)f[1])(unit, i);
        if (mesh == NULL) continue;
        uint32_t n = ((LfMeshCountFn)f[2])(mesh);
        if (n > 64) return FillStop("a mesh of the pack reports more than 64 materials");
        for (uint32_t k = 0; k < n; k++)
        {
            void* material = ((LfMeshMaterialFn)f[3])(mesh, k);
            if (material == NULL) continue;
            ((LfScalarFn)f[4])(material, LIGHT_NAME, value);
            set++;
        }
    }
    g_fillCalls++; g_fillSets += set;
    if (say) Log("lights: the calls returned: %u mesh(es), the fill set on %d material(s)", count, set);
    return 1;
}
/* lights = 3, each update: the battery's colour into our jump record, its level into the bars. */
static void LightDrive(void)
{
    float rgb[3], top = 0.0f;
    uint32_t c = ExoBarColor(roundf(g_state.charge), 1, g_state.locked);
    int dim = g_state.locked;   /* kept dim, not brought up to full brightness */
    if (g_state.burnt) { c = EXO_BURNT_COLOR; dim = 1; }
    else if (g_state.over)   /* 0.0.63: overloaded: blinking red, faster as the heat climbs (the overload pulse's phase) */
    {
        int lit = g_overPhase - floor(g_overPhase) < 0.5;
        c = lit ? 0xFFFF2A1Au : 0xFF3A0806u; dim = !lit;
    }
    for (int k = 0; k < 3; k++) { rgb[k] = powf((float)((c >> (16 - 8 * k)) & 0xFFu) / 255.0f, 2.2f); if (rgb[k] > top) top = rgb[k]; }
    if (!dim && top > 0.0f) for (int k = 0; k < 3; k++) rgb[k] /= top;   /* a light: as bright as the game's own 1 1 0; the locked grey stays dim */
    int noFill = g_set.light_fill && !g_fillOff;
    if (!g_lightOwn || noFill != g_lightNoFill || memcmp(rgb, g_lightRgb, sizeof rgb) != 0)
    {
        int first = !g_lightOwn;
        memcpy(g_lightRgb, rgb, sizeof rgb); g_lightOwn = 1; g_lightNoFill = noFill;
        HfJumppack* j = g_haveJump ? hf_record(g_mod, g_pack, HfJumppack) : NULL;
        if (j != NULL && memcmp(j, &g_jumpWrote, sizeof *j) == 0) { LightRecord(j); g_jumpWrote = *j; }   /* the record is as we left it: only the lights' part changes */
        else InterlockedExchange(&g_jumpDirty, 1);
        if (first) Log("lights: the bars' two colours in our jump record follow the battery from now on (lights = 3): %.2f %.2f %.2f now; %s",
            (double)rgb[0], (double)rgb[1], (double)rgb[2], noFill ? "the record names no fill, the mod sets it" : "the fill stays the game's (the cooldown)");
    }
    if (!g_set.light_fill || g_fillOff || !g_worn || !g_packEntity) return;
    float want = g_state.over || g_state.burnt ? 1.0f : roundf(g_state.charge * 2.0f) / 200.0f;   /* 0.0.66: overloaded / burnt: full bars, so the blinking red shows (0.0.65 blinked empty bars) */
    if (g_packEntity == g_fillFor && want == g_fillValue && g_elapsed - g_fillAt < 1.0) return;   /* again once a second: a unit may get its materials anew */
    if (LightFill(want)) { g_fillFor = g_packEntity; g_fillValue = want; g_fillAt = g_elapsed; }
    if (g_fillCalls != g_fillTold && g_elapsed - g_fillToldAt >= 10.0)
    {
        g_fillToldAt = g_elapsed; g_fillTold = g_fillCalls;
        Log("lights: the fill was set %d time(s) so far (%d material(s) in all), %.3f now; %d time(s) the pack had no unit", g_fillCalls, g_fillSets, (double)g_fillValue, g_fillSkips);
    }
}
/* On the game thread, each update of a mission. */
static void Lights(void)
{
    if (g_set.lights != 3 && g_lightOwn) { g_lightOwn = 0; g_lightNoFill = 0; InterlockedExchange(&g_jumpDirty, 1); Log("lights: our jump record has the Jump Pack's colours and fill again"); }
    if (g_set.lights == 3)
    {
        if (Probing()) { g_probe = LIGHT_STEPS; InterlockedExchange(&g_jumpDirty, 1); }
        LightDrive();
        return;
    }
    if (!g_set.lights)
    {
        if (Probing()) { g_probe = LIGHT_STEPS; InterlockedExchange(&g_jumpDirty, 1); }
        return;
    }
    if (g_worn && g_packEntity && g_packEntity != g_lightFor && !g_lightRunning && !g_huntRunning && g_elapsed - g_wornAt >= 2.0 && g_lightSearches < 4)
    {
        g_lightFor = g_packEntity; g_lightSearches++;
        g_lightHits = 0; g_lightCount = 0; g_lightBytes = 0; g_lightRunning = 1;
        Log("lights: searching the game's memory for the numbers of the pack's light bars (search %d)", g_lightSearches);
        StartLightHunt();
    }
    if (InterlockedExchange(&g_lightDone, 0))
    {
        g_lightRunning = 0; g_lightCount = (int)g_lightHits;
        Log("lights: %d place(s) hold the light bars' numbers, %llu MB in %.1f s", g_lightCount, (unsigned long long)(g_lightBytes >> 20), (double)g_lightMs / 1000.0);
        for (int i = 0; i < g_lightCount; i++)
        {
            LightPlace* l = &g_light[i];
            l->low = l->high = l->logged = LightValue(l->now);
            Log("lights %d: at %p (block %p +0x%llx, %s), %s, the charge reads %.3f", i + 1, (void*)l->at, (void*)l->base, (unsigned long long)(l->at - l->base),
                l->kind == MEM_IMAGE ? "a module" : "heap", l->ours ? "OUR pack's own material" : "the Jump Pack's material", (double)l->logged);
        }
    }
    if (g_lightRunning) return;
    for (int i = 0; i < g_lightCount; i++)
    {
        LightPlace* l = &g_light[i];
        uint8_t b[LIGHT_SIZE];
        if (l->gone) continue;
        if (!Rd(l->at, b, LIGHT_SIZE) || !LightFits(b, l->ours)) { l->gone = 1; Log("lights %d: the place no longer holds the numbers (the pack is gone, or it was a copy in passing)", i + 1); continue; }
        if (memcmp(b, l->now, LIGHT_SIZE) == 0) { if (l->ours && g_set.lights == 2) LightWrite(l, i + 1); continue; }
        for (uint32_t at = 0; at < LIGHT_SIZE; at += 4)
        {
            float was, is;
            memcpy(&was, l->now + at, 4); memcpy(&is, b + at, 4);
            if (memcmp(l->now + at, b + at, 4) == 0) continue;
            if (at == LIGHT_VALUE)
            {
                if (is < l->low) l->low = is;
                if (is > l->high) l->high = is;
                if (fabsf(is - l->logged) < 0.05f && is > 0.001f && is < 0.999f) continue;   /* a ramp: every twentieth, and both ends */
                was = l->logged; l->logged = is;
            }
            if (g_lightLines++ < 500) Log("lights %d: +0x%02x %.3f -> %.3f (%.2f s after the pack's launch, pack ability %u%s)", i + 1, at, (double)was, (double)is,
                g_elapsed - g_lastLaunchAt, g_packAbility, g_air ? ", in the air" : "");
        }
        memcpy(l->now, b, LIGHT_SIZE);
        if (l->ours && g_set.lights == 2) LightWrite(l, i + 1);
    }
    if (g_lightWrites != g_lightSaid && g_elapsed - g_lightTold >= 10.0)
    {
        g_lightTold = g_elapsed; g_lightSaid = g_lightWrites;
        Log("lights: %d write(s) of the battery into our pack's material so far; other numbers were found there %d time(s) (the game writing its own)", g_lightWrites, g_lightBack);
    }
    /* The measuring run: five jumps, each with a 3 s cooldown so a ramp can be seen, the first as the Jump Pack has it
     * and each of the next with one of the four unnamed numbers at 0.5. Our own record only; put back when it ends. */
    if (!g_set.light_probe) { if (Probing()) { g_probe = LIGHT_STEPS; Log("light probe: stopped by the settings"); InterlockedExchange(&g_jumpDirty, 1); } return; }
    if (g_probe < 0 && g_lightCount > 0 && g_worn && !g_air && ExoCanJump(&g_state, &g_set)) { g_probe = 0; LightStepBegin(); }
    if (!Probing() || !g_worn) return;
    if (!(g_lastLaunchAt > g_probeAt) || g_air || !(g_landedAt > g_lastLaunchAt) || g_elapsed - g_landedAt < 4.5) return;
    for (int i = 0; i < g_lightCount; i++)
    {
        const LightPlace* l = &g_light[i];
        if (l->gone) continue;
        Log("light probe %d of %d: place %d went as low as %.3f and as high as %.3f, and reads %.3f now", g_probe + 1, LIGHT_STEPS, i + 1, (double)l->low, (double)l->high, (double)LightValue(l->now));
    }
    if (++g_probe < LIGHT_STEPS) LightStepBegin();
    else { Log("light probe: done, the jump record is as before"); InterlockedExchange(&g_jumpDirty, 1); }
}

static void Measure(const float v[3], float dt)
{
    if (g_boosting && g_set.route == 3) Push(v);
    float h = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (fabsf(v[2]) < 1.5f && h > 0.5f)
    {
        g_sumSpeed += h; g_samples++; if (h > g_maxSpeed) g_maxSpeed = h;
        if (!g_air && g_elapsed - g_landedAt > 1.0)   /* 0.0.14: the two measures of BiteCheck */
        {
            if (g_boosting && g_elapsed - g_boostSince > 1.0) { g_bSum += h; g_bN++; g_bTime += dt; if (h > g_bMax) g_bMax = h; }
            else if (!g_boosting && g_elapsed - g_boostEndedAt > 2.0) { g_pSum += h; g_pN++; if (h > g_pMax) g_pMax = h; }
        }
    }
    MeasureAir(v, dt);
    g_prevVz = v[2];
    if (g_elapsed < g_nextLine) return;
    g_nextLine = g_elapsed + g_set.log_every;
    char tired[32] = "";
    float stamina;
    if (StaminaOf(g_avatarNow, &stamina)) snprintf(tired, sizeof tired, " | stamina %.0f%%", (double)(stamina * 100.0f));
    char sprint[96] = "";   /* 0.0.91, 0.0.92 */
    int sn = 0;
    if (g_sprintSecs > 0.0f) sn = snprintf(sprint, sizeof sprint, " | sprint %.1f s (drain x%.2f)", (double)g_sprintSecs, (double)g_set.drain_sprint);
    if (g_aimSecs > 0.0f && sn >= 0 && sn < (int)sizeof sprint) snprintf(sprint + sn, sizeof sprint - (size_t)sn, " | aim/walk %.1f s (drain x%.2f)", (double)g_aimSecs, (double)g_set.drain_aim);
    g_sprintSecs = 0.0f; g_aimSecs = 0.0f;
    if (g_samples > 0) Log("battery %3.0f%% %s | ground speed avg %.2f, max %.2f m/s (%d samples, route %d) | frames avg %.1f ms, worst %.1f ms%s%s", (double)g_state.charge,
        g_boosting ? "BOOST ON " : g_state.on ? "spinning " : g_state.locked ? "EMPTY    " : "boost off", (double)(g_sumSpeed / (float)g_samples),
        (double)g_maxSpeed, g_samples, g_set.route, (double)(g_frames ? g_frameSum / (float)g_frames * 1000.0f : 0.0f), (double)(g_frameMax * 1000.0f), tired, sprint);
    BiteCheck();
    g_sumSpeed = 0; g_maxSpeed = 0; g_samples = 0;
    g_frameSum = 0; g_frameMax = 0; g_frames = 0;
}
static void MeasureAbility(uint32_t avatar)
{
    uint32_t id; int active;
    if (!AbilityOf(avatar, &id, &active) || (id == g_ability && active == g_abilityActive)) return;
    g_ability = id; g_abilityActive = active; g_abilityAt = g_elapsed;
    if (g_abilityLines++ < 300) Log("ability %u %s%s", id, active ? "running" : "idle", g_air ? " (in the air)" : "");
}

/* The abilities the pack itself runs, if the game keeps a record for it: the firm jump signal, if there is one (0.0.11). */
static uint32_t g_packAbility;
static int g_packAbilityActive, g_packAbilityLines;
static void MeasurePackAbility(void)
{
    uint32_t id; int active;
    if (!g_packEntity || !AbilityOf(g_packEntity, &id, &active)) return;
    g_packAbilityReads = 1;
    if (id == g_packAbility && active == g_packAbilityActive) return;
    uint32_t before = g_packAbility;
    g_packAbility = id; g_packAbilityActive = active;
    if (g_packAbilityLines++ < 300) Log("pack ability %u %s%s", id, active ? "running" : "idle", g_air ? " (in the air)" : "");
    if (g_set.jump_detect != 3 || !ExoAbilityJump(before, id, LaunchAbility())) return;
    g_lastLaunchAt = g_launchOpen = g_elapsed;   /* 0.0.12: the pack's own launch: this is the jump */
    if (g_elapsed - g_carryAt > 1.5) CarryTake();   /* 0.0.30: a jump the squat did not hold: the run as it is now */
    if (ExoJumpAllowed(&g_state, &g_set))
    {
        float took = 0.0f;
        int what = PayJump(&took);
        g_paidAt = g_elapsed; g_paidBack = 0; g_paidTop = -100.0f; g_paidCost = took;   /* 0.0.47: LaunchWatch */
        g_paidClean = what == 0 && took > 0.0f && fabsf(took - g_set.jump_cost) < 0.01f && g_state.charge > 0.0f;
        return;
    }
    g_refusedAt = g_elapsed;
    if (JumpExoOff()) Log("jump refused: the exo is off, and the jump needs it on (jump_needs_on; the battery has %.0f%%)%s", (double)g_state.charge,
        g_jumpBlocked || g_holding ? "" : " (the block was not in place yet)");   /* 0.0.47 */
    else Log("jump refused: the battery has %.0f%%, a jump costs %.0f%%%s", (double)g_state.charge, (double)g_set.jump_cost, g_jumpBlocked ? "" : " (the block was not in place yet)");
    Sound(EXO_SOUND_REFUSED);
}

/* ---- 0.0.19: a jump the battery cannot pay for is refused by the game itself ----------------------------------------- */
/* Until 0.0.18 such a jump only lost its push: the game still ran the whole jump (its abilities, its animation, three
 * seconds of it on the spot), and a jump asked for in the moment before the push was taken away went through and
 * emptied the battery (eighth session, 287.0 s). The game has a gate of its own: a Jump Pack that is recharging does
 * not jump at all. Read in game.dll 25480438: the recharge manager [game+0x3326768] has a map entity -> index at
 * +0x20 and, at [+0x48], a float a pack: the seconds of cooldown left. "Ready" (game+0x9ED530) is that number <= 0;
 * the progress shown is 1 - seconds / the recharge record's time. So while the battery has less than a jump costs the
 * worn pack's seconds are written every update (ExoHoldTime) and our own recharge record's time is EXO_HOLD_SPAN; with
 * enough battery again the seconds are 0 and the record's time is the setting's. Only the worn pack's own number and
 * our own record: the Jump Pack is not touched. If the code is not the code read, the old way (no push) stays. */
#define JH_READY 0x9ED530u
#define JH_READY_PIN "48 83 EC 08 3B 15 12 67 A9 02 4C 8B 15 27 92 93 02 75 07 B8 FF FF FF FF EB 65 45 8B 4A 28 33 C9 45 8B 5A 30 48 89 5C 24 10 48 89 74 24 18 44 0F AF DA 41 8D 71 FF 48 89 3C 24 45 85 C9 74 2D 49 8B 5A 20 41 8B 7A 2C 66 0F 1F 84 00 00 00 00 00 8B C6 46 8D 04 19 4C 23 C0 42 8B 04 C3 3B C7 74 33 3B C2 74 33 FF C1 41 3B C9 72 E4 B8 FF FF FF FF 48 8B 74 24 18 48 8B 5C 24 10 48 8B 3C 24 8B C8 0F 57 C0 49 8B 42 48 0F 2F 04 88 0F 93 C0 48 83 C4 08 C3 3B C2 75 D4 42 8B 44 C3 04 EB D2"
#define JH_MANAGER 0x3326768u
static int g_holdChecked, g_holdOff, g_holdMisses, g_holdLines;
static long g_holdWrites;
static int HoldStop(const char* why)
{
    g_holdOff = 1;
    Log("jump hold is OFF for this session: %s; a jump the battery cannot pay for has no push instead (as before 0.0.19)", why);
    return 0;
}
static int HoldFits(void)
{
    if (g_holdChecked) return !g_holdOff;
    g_holdChecked = 1;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL || hf->build_id == NULL || hf->write == NULL) return HoldStop("this HellForge cannot compare game code");
    if (strcmp(hf->build_id(), LF_BUILD) != 0) return HoldStop("the game build is not " LF_BUILD);
    if (!hf->code_matches(g_game + JH_READY, JH_READY_PIN)) return HoldStop("the game's own check of a pack's cooldown is not the code read on 2026-11-21");
    Log("jump hold: the game code fits (the cooldown check at game.dll+0x%X)", JH_READY);
    return 1;
}
/* The worn pack's seconds of cooldown, as the game counts them: read into *was, then set. 1 written. */
static int HoldSet(float seconds, float* was)
{
    uintptr_t manager, times; uint32_t index; float now;
    if (!g_packEntity || !Ptr(g_game + JH_MANAGER, &manager) || !Map(manager + 0x20, g_packEntity, &index) || index >= 65536u ||
        !Ptr(manager + 0x48, &times) || !Rd(times + (uintptr_t)index * 4, &now, 4) || !isfinite(now) || now > 3600.0f || now < -3600.0f) return 0;
    if (was) *was = now;
    return hf->write(times + (uintptr_t)index * 4, &seconds, 4) == 0;
}
/* Our own recharge record's time, in place (ApplyJump writes the same when it next runs). */
static void HoldRecord(void)
{
    HfRecharge* r = g_haveRecharge ? hf_record(g_mod, g_pack, HfRecharge) : NULL;
    if (r && memcmp(r, &g_rechargeWrote, sizeof *r) == 0) { r->time = RechargeTime(); g_rechargeWrote = *r; }
    else InterlockedExchange(&g_jumpDirty, 1);
}
/* One update. 1: the hold is what stops a jump (the push stays as it is). */
static int g_hudSaid = -1;
static int JumpHold(void)
{
    int can = g_set.jump_block == 2 && g_worn && g_haveRecharge && !Probing() && HoldFits();
    int bar = can && g_set.hud_bar > 0, allowed = ExoJumpAllowed(&g_state, &g_set);   /* 0.0.53: the HUD bar shows the battery */
    if (can && (!allowed || bar))
    {
        float was = 0.0f, hold, T = EXO_HOLD_SPAN;
        int off = JumpExoOff(), ours = 0;   /* 0.0.47: the exo off: held full, nothing to fill (hud_bar 0) */
        if (bar) ours = ExoHudBar(g_state.over || g_state.burnt ? 100.0f : g_state.charge, allowed, g_set.hud_bar, EXO_HOLD_SPAN, &hold, &T);   /* 0.0.66: overloaded: a full bar, in the blinking red */
        else hold = off ? EXO_HOLD_SPAN : ExoHoldTime(g_state.charge, g_set.jump_cost, EXO_HOLD_SPAN);
        if (!HoldSet(hold, &was))
        {
            if (++g_holdMisses < 120) return 1;
            if (g_holding || g_hudOn) { g_holding = 0; g_hudOn = 0; HoldRecord(); }
            return HoldStop("the worn pack's cooldown did not read for 120 updates");
        }
        g_holdMisses = 0; g_holdWrites++;
        if (ours != g_hudOn || (ours && fabsf(T - g_hudT) > 0.005f * fabsf(T))) { g_hudOn = ours; g_hudT = T; HoldRecord(); }
        if (bar && g_hudSaid != g_set.hud_bar && g_holdLines++ < 200)
        {
            g_hudSaid = g_set.hud_bar;
            Log("hud bar: the pack's HUD bar shows the battery (hud_bar %d: %s)", g_set.hud_bar,
                g_set.hud_bar >= 2 ? "always; with a jump ready too, an experiment: if it shows full or wrong then, hud_bar = 1" : "while a jump is held back; full when one is ready");
        }
        if (allowed)
        {
            if (g_holding)
            {
                g_holding = 0; HoldRecord();
                if (g_holdLines++ < 200) Log("jump free again: the battery has %.0f%% (a jump costs %.0f%%; the cooldown was held %ld time(s)); the bar shows the battery",
                    (double)g_state.charge, (double)g_set.jump_cost, g_holdWrites);
            }
            return 1;
        }
        if (!g_holding)
        {
            g_holding = 1; HoldRecord();
            if (g_holdLines++ < 200)
            {
                if (off) Log("jump held: the exo is off, and the jump needs it on (jump_needs_on; the battery has %.0f%%; the pack's own cooldown is kept running; it had %.2f s left)",
                    (double)g_state.charge, (double)was);
                else Log("jump held: the battery has %.0f%%, a jump costs %.0f%% (the pack's own cooldown is kept running; it had %.2f s left)",
                    (double)g_state.charge, (double)g_set.jump_cost, (double)was);
            }
        }
        return 1;
    }
    if (g_hudOn) { g_hudOn = 0; HoldRecord(); }   /* 0.0.53 */
    if (g_holding)
    {
        g_holding = 0; HoldRecord();
        int freed = HoldSet(0.0f, NULL);
        if (g_holdLines++ < 200) Log("jump free again: the battery has %.0f%% (a jump costs %.0f%%; the cooldown was held %ld time(s))%s", (double)g_state.charge, (double)g_set.jump_cost,
            g_holdWrites, freed ? "" : "; its last seconds run out by themselves");
    }
    return can;
}

/* ---- 0.0.21: harder to knock down while the pack works --------------------------------------------------------------- */
/* Read in game.dll 25480438: when a hit is made ready (game+0x129C9F0 and its neighbours) the game asks game+0x93FD50
 * "does this push knock the target down": the hit's push force, times the armor's knock-down multiplier (the passive
 * key 0x11A3C04C: Rock-Solid and Blunt-Force Mitigation, x0.7), against a threshold of the target's entity TYPE: the
 * type's record (game+0x500A50: [EntityManager + 0xF12970] is 388 buckets {u64 type, u32 index} probed from
 * type % 388, then the records, 0x12E4 bytes each), a flag at +0x12C4 (can it be knocked down at all) and the
 * threshold, a float, at +0x12DC. While the pack works the Helldiver type's threshold is the game's x `knockdown`;
 * otherwise it is the game's own again. The type is every Helldiver's on this machine (as the boost's speed fields
 * are); no enemy and no other mod's rows. Knock-downs that do not come from a hit's push (a fall, being run over) are
 * not this check and stay as they are. */
#define KD_CHECK 0x93FD50u
#define KD_CHECK_PIN "48 89 5C 24 08 57 48 83 EC 20 8B CA 8B DA E8 DD 9F 69 00 48 85 C0 0F 84 85 00 00 00 48 8B 08 E8 DC 0C BC FF 48 8B F8 48 85 C0 74 75 F3 0F 10 0D EC 6F A8 01 BA 4C C0 A3 11 41 B8 03 00 00 00 8B CB E8 5A A0 89 00 48 8B C8 48 85 C0 74 30 8B 50 04 85 D2 75 07 F3 0F 10 48 08 EB 22 8D 42 FF A9 FD FF FF FF 74 0C 83 FA 02 75 13 F3 0F 10 49 08 EB 0C F3 0F 10 41 08 F3 0F 58 C1 0F 28 C8 80 BF C4 12 00 00 00 74 1A F3 0F 59 CA 0F 2F 8F DC 12 00 00 72 0D B0 01 48 8B 5C 24 30 48 83 C4 20 5F C3 48 8B 5C 24 30 32 C0 48 83 C4 20 5F C3"
#define KD_RECORD 0x500A50u
#define KD_RECORD_PIN "48 85 C9 74 71 48 8B 05 3C B5 F6 02 44 8B C1 4C 8B 90 70 29 F1 00 48 B8 D1 51 81 2F AE 7E D0 51 48 F7 E1 48 8B C1 48 2B C2 48 D1 E8 48 03 C2 48 C1 E8 08 69 C0 84 01 00 00 44 2B C0 45 33 C9 90 41 8B C0 48 C1 E0 04 49 03 C2 48 8B 10 48 3B D1 74 27 48 85 D2 74 1F 41 8B C0 41 8D 50 01 45 33 C0 41 FF C1 3D 83 01 00 00 44 0F 45 C2 41 81 F9 84 01 00 00 72 CA 33 C0 C3 48 85 C0 74 F8 8B 48 08 48 69 C1 E4 12 00 00 48 05 40 18 00 00 49 03 C2 C3"
#define KD_TYPES 0xF12970u
#define KD_BUCKETS 388u
#define KD_STRIDE 0x12E4u
#define KD_FLAG 0x12C4u
#define KD_THRESHOLD 0x12DCu
static int g_kdChecked, g_kdOff, g_kdOn, g_kdLines, g_kdMisses, g_kdTries;
static uintptr_t g_kdAt;            /* where the raised threshold is */
static float g_kdStock, g_kdWrote;  /* the game's own, and what the mod left there */
static double g_kdNext;
static int KdStop(const char* why)
{
    g_kdOff = 1;
    Log("knock-down resistance is OFF for this session: %s; a Helldiver falls as the game has it", why);
    return 0;
}
static int KdFits(void)
{
    if (g_kdChecked) return !g_kdOff;
    g_kdChecked = 1;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL || hf->build_id == NULL || hf->write == NULL) return KdStop("this HellForge cannot compare game code");
    if (strcmp(hf->build_id(), LF_BUILD) != 0) return KdStop("the game build is not " LF_BUILD);
    if (!hf->code_matches(g_game + KD_CHECK, KD_CHECK_PIN) || !hf->code_matches(g_game + KD_RECORD, KD_RECORD_PIN)) return KdStop("the game's knock-down check is not the code read on 2026-11-21");
    Log("knock-down: the game code fits (the check at game.dll+0x%X, the type record at game.dll+0x%X)", KD_CHECK, KD_RECORD);
    return 1;
}
/* Where the game keeps the Helldiver type's knock-down threshold; 0 while it does not read or the type has none. */
static uintptr_t KdFind(void)
{
    uintptr_t em = (uintptr_t)hf_global_EntityManager(g_mod), table;
    if (!em || !Ptr(em + KD_TYPES, &table)) return 0;
    uint32_t at = (uint32_t)(EXO_AVATAR % KD_BUCKETS);
    for (uint32_t i = 0; i < KD_BUCKETS; i++, at = at == KD_BUCKETS - 1 ? 0 : at + 1)
    {
        uint64_t key; uint32_t index; uint8_t flag;
        if (!Rd(table + (uintptr_t)at * 16, &key, 8) || key == 0) return 0;
        if (key != EXO_AVATAR) continue;
        if (!Rd(table + (uintptr_t)at * 16 + 8, &index, 4) || index >= KD_BUCKETS) return 0;
        uintptr_t record = table + KD_BUCKETS * 16 + (uintptr_t)index * KD_STRIDE;
        return Rd(record + KD_FLAG, &flag, 1) && flag ? record + KD_THRESHOLD : 0;
    }
    return 0;
}
/* The game's own threshold back, if what is there is still what the mod left. 0.0.23: while it does not read (the
 * game is making its records anew) it is not forgotten: looked at again four times a second, for as long as it
 * takes. Forgetting it would let the next raise take the mod's own number for the game's and multiply it again. */
static void KdRelease(const char* why)
{
    float now;
    if (!g_kdOn || (g_kdTries && g_elapsed < g_kdNext)) return;
    uintptr_t at = KdFind();
    if (!at || !Rd(at, &now, 4))
    {
        g_kdNext = g_elapsed + 0.25;
        if (++g_kdTries == 40) Log("knock-down: the threshold has not read for ten seconds (%s): the mod keeps looking and puts the game's own back when it does", why);
        return;
    }
    g_kdOn = 0; g_kdTries = 0;
    if (at == g_kdAt && now == g_kdWrote && hf->write(g_kdAt, &g_kdStock, 4) == 0)
    {
        if (g_kdLines++ < 200) Log("knock-down: the game's own again (a push of %.0f knocks a Helldiver down): %s", (double)g_kdStock, why);
    }
    else Log("knock-down: the threshold is no longer where or what the mod left it (%s): nothing written", why);
}
/* One update; the game is looked at four times a second. */
static void Knockdown(void)
{
    float now, value;
    int working = g_worn && (g_set.knockdown_when == 2 || g_state.on);
    if (g_set.knockdown <= 1.0f || !working || g_kdOff) { KdRelease(!working ? "the pack is not working" : "the setting"); return; }
    if (g_elapsed < g_kdNext) return;
    g_kdNext = g_elapsed + 0.25;
    if (!KdFits()) return;
    uintptr_t at = KdFind();
    if (!at || !Rd(at, &now, 4) || !isfinite(now) || now <= 0.0f || now > 1.0e7f)
    {
        if (++g_kdMisses >= 40) KdStop("a Helldiver's knock-down threshold did not read for ten seconds");
        return;
    }
    g_kdMisses = 0; g_kdTries = 0;
    int ours = g_kdOn && at == g_kdAt && now == g_kdWrote;   /* else: the game made the record anew, what is there is its own */
    float stock = ours ? g_kdStock : now;
    value = stock * g_set.knockdown;
    if (ours && value == g_kdWrote) return;
    if (hf->write(at, &value, 4) != 0 || !Rd(at, &now, 4) || now != value) { KdStop("the threshold could not be written"); return; }
    g_kdOn = 1; g_kdAt = at; g_kdStock = stock; g_kdWrote = value;
    if (g_kdLines++ < 200) Log("knock-down: a push of %.0f knocked a Helldiver down, now it takes %.0f (x%.1f, %s)", (double)stock, (double)value, (double)g_set.knockdown,
        g_set.knockdown_when == 2 ? "while the pack is worn" : "while the boost is on");
}

/* ---- 0.0.28: the squat ------------------------------------------------------------------------------------------------ */
/* The user: "not the sudden liftoff without a squatting motion like jumping, and no slow landing, a hard thud into the
 * same squat position". Read in game.dll 25480438: the Jump Pack has no wind-up of its own (the logs: its launch
 * ability starts in the update the key goes down). The avatar's use-backpack code (game+0xA63B10..) asks "may this
 * pack jump" (game+0x9B3F00) and then switches its flight on: game+0x9B3420 (manager, pack, on, flag), which the
 * pack's update also calls with on = 0 when a flight ends. That call is hooked. For the worn EXO-K a switch-on is
 * held back, the Helldiver crouches by the game's own crouch (game+0xA4A480, where the crouch key ends up: the state
 * flags, the stance, the animation and the network sync stay the game's), and squat_windup seconds later the mod has
 * the game stand the Helldiver up (game+0xA4A4C0) and makes the held call itself, if the game would still start the
 * jump. When the pack's own jump has landed the same crouch is asked for squat_land seconds. Everything else goes
 * straight through the hook: the end of a flight, other packs, other players' packs. Our own Helldiver only.
 * (The pack's ability 2058, which earlier notes took for a wind-up, is its "ready again" cue: game+0x9B45C0.) */
typedef unsigned char (*StanceFn)(const uint32_t* who);
typedef unsigned char (*SqCanFn)(void* manager, uint32_t pack);
typedef uintptr_t (*SqStartFn)(void* manager, uint32_t pack, uint8_t on, uint8_t flag);
static StanceFn StanceCrouch, StanceStand;   /* the game's, unless a test puts its own here */
static SqCanFn SquatCan;
static SqStartFn g_sqOriginal;               /* the game's own start (the next in the hook's chain): always called through this */
static ExoSquat g_squat;
static int g_stChecked, g_stOff, g_sqChecked, g_sqOff, g_sqArmed, g_sqLines, g_sqSaid;
static int g_sqDrawn;   /* 0.0.56: the held jump waits on the drawn squat alone (the game's crouch is not asked) */
static int g_sqRun;     /* 0.0.73: the held jump waits on the running dip alone (squat_run_crouch 0: no game crouch) */
static volatile LONG g_sqAsked, g_sqNew;
static void* g_sqMgr;
static uint32_t g_sqPack;
static uint8_t g_sqFlag;
static double g_sqAskedAt;
static ULONGLONG g_sqAskedTick;
static long g_sqJumps, g_sqHeld;
static int StanceStop(const char* why)
{
    if (!g_stOff) Log("squat: OFF for this session: %s. The jump and the landing are as before", why);
    g_stOff = 1; g_sqArmed = 0;
    return 0;
}
static int StanceFits(void)
{
    static const struct { uint32_t at; const char* pin; const char* what; } k[] = {
        {ST_IS, ST_IS_PIN, "the game's \"is it crouching\""}, {ST_TRY, ST_TRY_PIN, "the game's crouch and stand-up calls"}, {ST_CAN, ST_CAN_PIN, "the game's \"may it crouch\""},
        {ST_CROUCH, ST_CROUCH_PIN, "the game's own crouch"}, {ST_STAND, ST_STAND_PIN, "the game's own stand-up"}};
    static char why[160];
    if (g_stChecked) return !g_stOff;
    if (!g_game) return 0;
    g_stChecked = 1;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL || hf->build_id == NULL) return StanceStop("this HellForge cannot compare game code");
    if (strcmp(hf->build_id(), LF_BUILD) != 0) return StanceStop("the game build is not " LF_BUILD);
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++)
        if (!hf->code_matches(g_game + k[i].at, k[i].pin))
        {
            snprintf(why, sizeof why, "%s (game.dll+0x%X) is not the code read on 2026-11-21", k[i].what, k[i].at);
            return StanceStop(why);
        }
    Log("squat: the game code fits (its crouch call at game.dll+0x%X, its stand-up call at game.dll+0x%X)", ST_TRY, ST_TRY + 0x40u);
    return 1;
}
/* 0.0.32: the crouch camera. The game's crouch (game+0xA4ABF0) calls, for the Helldiver, a state refresh (0x836060),
 * the stance setter (0x68BC70, stance 1) and an animation event (0x831CD0); the camera follows one of them (the user:
 * "jumping zooms in the camera as the player gets into squat position"). All three are hooked; the ones squat_skip names
 * are swallowed while the mod's own crouch call runs on this thread for our Helldiver, and nowhere else. */
typedef uintptr_t (*CamFn)(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d);
static CamFn g_camOrig[3];
static volatile LONG g_camInside;
static DWORD g_camThread;
static long g_camSkipped[3], g_camSeen[3];
static volatile LONG g_camStance;   /* 0.0.80: the next crouch keeps its stance (squat_run_crouch 3), one call only */
static int g_camChecked, g_camOff, g_camLines;
static const char* const kCamWhat[3] = {"the stance", "the state refresh", "the animation event"};
/* 0.0.80: every animation event the game sends your Helldiver (0x831CD0) round a flight, for the log; land_soft's swap */
#define LS_RING 64
typedef struct { double t; uint32_t name, to; uint8_t air, done; } LsEvent;
static LsEvent g_lsRing[LS_RING];
static volatile LONG g_lsHead; static LONG g_lsTail; static int g_lsLines; static long g_lsSwapped;
static void LsDrain(void)
{
    while (g_lsTail < g_lsHead)
    {
        LsEvent* e = &g_lsRing[g_lsTail % LS_RING];
        if (!__atomic_load_n(&e->done, __ATOMIC_ACQUIRE)) break;
        if (g_lsLines++ < 150) Log("anim event on you: %08X%s%s (%s, %.2f s after the last landing)", e->name, e->to != e->name ? " SWAPPED for land_light " : "",
            e->to != e->name ? "(land_soft)" : "", e->air ? "in the air" : "on the ground", e->t - g_landedAt);
        e->done = 0; g_lsTail++;
    }
}
static uintptr_t CamPass(int i, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    if (i == 2 && g_avatar && (uint32_t)b == g_avatar && g_worn)   /* 0.0.80 */
    {
        int air = g_air; double since = g_elapsed - g_landedAt;
        uint32_t name = (uint32_t)c, to = ExoLandSoft(g_set.land_soft, g_worn, air, since, g_camInside && GetCurrentThreadId() == g_camThread, name);
        if (to != name) { c = (c & ~(uintptr_t)0xFFFFFFFFu) | to; g_lsSwapped++; }
        if (g_set.fx_log && (air || (since >= 0.0 && since < 1.5)))
        {
            LONG at = InterlockedIncrement(&g_lsHead) - 1; LsEvent* e = &g_lsRing[at % LS_RING];
            e->t = g_elapsed; e->name = name; e->to = to; e->air = (uint8_t)air; __atomic_store_n(&e->done, 1, __ATOMIC_RELEASE);
        }
    }
    if (g_camInside && (uint32_t)b == g_avatar && GetCurrentThreadId() == g_camThread)
    {
        g_camSeen[i]++;
        int skip = g_set.squat_skip & ~(g_camStance ? 1 : 0);   /* 0.0.80 */
        if ((skip >> i) & 1) { g_camSkipped[i]++; return 0; }
    }
    return g_camOrig[i](a, b, c, d);
}
static uintptr_t CamStance(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) { return CamPass(0, a, b, c, d); }
static uintptr_t CamRefresh(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) { return CamPass(1, a, b, c, d); }
static uintptr_t CamAnim(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) { return CamPass(2, a, b, c, d); }
static void CamFits(void)
{
    static const struct { uint32_t at; const char* pin; void* detour; } k[3] = {
        {CAM_STANCE, CAM_STANCE_PIN, (void*)CamStance}, {CAM_REFRESH, CAM_REFRESH_PIN, (void*)CamRefresh}, {CAM_ANIM, CAM_ANIM_PIN, (void*)CamAnim}};
    if (g_camChecked) return;
    g_camChecked = 1;
    for (int i = 0; i < 3; i++)
        if (!hf->code_matches(g_game + k[i].at, k[i].pin)) { g_camOff = 1; Log("squat: the camera cannot be kept still: %s (game.dll+0x%X) is not the code read", kCamWhat[i], k[i].at); return; }
    for (int i = 0; i < 3; i++)
        if (hf->hook(g_mod, g_game + k[i].at, k[i].detour, (void**)&g_camOrig[i]) != 0 || g_camOrig[i] == NULL)
        {
            g_camOff = 1;   /* the ones hooked before stay hooked: they pass everything through while g_camInside is 0 */
            Log("squat: the camera cannot be kept still: %s could not be hooked: %s", kCamWhat[i], hf->last_log(g_mod));
            return;
        }
    Log("squat: the crouch's stance, state refresh and animation event are hooked; squat_skip %d leaves out what it names", g_set.squat_skip);
}
/* The game's crouch for our Helldiver, without what squat_skip names. */
static void CamCrouch(StanceFn f, uintptr_t who)
{
    long before[3] = {g_camSkipped[0], g_camSkipped[1], g_camSkipped[2]};
    int on = !g_camOff && g_camChecked && g_camOrig[2] != NULL;
    if (on) { g_camThread = GetCurrentThreadId(); InterlockedExchange(&g_camInside, 1); }
    f((const uint32_t*)who);
    LONG kept = InterlockedExchange(&g_camStance, 0);   /* 0.0.80 */
    if (!on) return;
    InterlockedExchange(&g_camInside, 0);
    if (kept && g_camLines < 6) Log("squat: this crouch kept its stance (squat_run_crouch 3: a running jump)");
    int left = 0;
    for (int i = 0; i < 3; i++) left += g_camSkipped[i] != before[i];
    if (g_camLines++ < 6) Log("squat: the crouch went without %s%s%s%s (squat_skip %d; seen so far: stance %ld, refresh %ld, animation %ld)",
        left ? "" : "nothing", (g_camSkipped[0] != before[0]) ? "the stance " : "", (g_camSkipped[1] != before[1]) ? "the state refresh " : "",
        (g_camSkipped[2] != before[2]) ? "the animation event" : "", g_set.squat_skip, g_camSeen[0], g_camSeen[1], g_camSeen[2]);
}
/* 0.0.33: squat_skip 8: the crouch's animation only. The game's crouch and stand-up end with an animation event
 * (game+0x831CD0: avatar manager, entity, hash): crouch 0xB65540AB, or 0xB013CA6F with bit 46 or 47 of the flag word at
 * +0x53E880; stand 0xF2F926AB, or 0x2E3F3C44 with those bits. Sent alone: no crouch flag, no stance, no state refresh. */
static CamFn AnimCall;   /* the game's, unless a test puts its own here */
static int g_animDown, g_animLines;
static int AnimMode(void) { return g_set.squat_skip == 8 && g_camChecked && !g_camOff; }
static void AnimSend(int down, uintptr_t who)
{
    uintptr_t m; uint64_t f0 = 0;
    if (!Ptr(g_game + ST_AVATARS, &m)) return;
    Rd(who - ST_WHO + ST_FLAGS - 8u, &f0, 8);
    int alt = (f0 & (3ull << 46)) != 0;
    uint32_t hash = down ? (alt ? 0xB013CA6Fu : 0xB65540ABu) : (alt ? 0x2E3F3C44u : 0xF2F926ABu);
    (AnimCall != NULL ? AnimCall : (CamFn)(g_game + CAM_ANIM))(m, g_avatar, hash, 0);
    g_animDown = down;
    if (g_animLines++ < 8) Log("squat: the %s animation only (0x%08X; squat_skip 8)", down ? "crouch" : "stand-up", hash);
}
/* Our Helldiver's record in the avatar manager: the pointer the game's stance calls take, and whether it crouches. */
static int StanceRead(uintptr_t* who, int* crouching)
{
    uintptr_t m; uint32_t index; uint64_t flags;
    if (!g_avatar || !g_game || !Ptr(g_game + ST_AVATARS, &m) || !Map(m + ST_MAP, g_avatar, &index) || index >= 64u) return 0;
    *who = m + ST_WHO + (uintptr_t)index * ST_STRIDE;
    if (U32(*who, 0) != g_avatar || !Rd(m + ST_FLAGS + (uintptr_t)index * ST_STRIDE, &flags, 8)) return 0;
    *crouching = (int)((flags >> 13) & 1u);
    return 1;
}
static void StanceAsk(int crouch, uintptr_t who)
{
    StanceFn f = crouch ? (StanceCrouch != NULL ? StanceCrouch : (StanceFn)(g_game + ST_TRY)) : (StanceStand != NULL ? StanceStand : (StanceFn)(g_game + ST_TRY + 0x40u));
    int bit = crouch ? 1 : 2;
    if (!(g_sqSaid & bit))   /* before the call, so the log names the step should the game stop in it */
    {
        g_sqSaid |= bit;
        Log("squat: asking the game to %s (your Helldiver %u, its record at %p)", crouch ? "crouch" : "stand up", g_avatar, (void*)who);
    }
    if (crouch ? AnimMode() : g_animDown != 0)   /* 0.0.33; 0.0.34: the animation's crouch is stood up by its animation even when squat_skip changed since */
    {
        AnimSend(crouch, who);
        if (crouch || !(U32(who - ST_WHO + ST_FLAGS, 0) & (1u << 13))) return;   /* 0.0.34: a real crouch under it is stood up too */
    }
    if (crouch) CamCrouch(f, who); else f((const uint32_t*)who);   /* 0.0.32 */
}
/* The hook: the game switches a Jump Pack's flight on or off. The worn EXO-K's switch-on waits for the crouch. */
static uintptr_t JumpStart(void* manager, uint32_t pack, uint8_t on, uint8_t flag)
{
    if (on && g_sqArmed && pack != 0 && pack == g_packEntity)
    {
        ULONGLONG tick = GetTickCount64();
        if (g_sqAsked && tick - g_sqAskedTick > 3000u)   /* asked 3 s ago and never started: the mod's update is not running */
        {
            InterlockedExchange(&g_sqAsked, 0); InterlockedExchange(&g_sqNew, 0);
            return g_sqOriginal(manager, pack, on, flag);
        }
        if (!InterlockedCompareExchange(&g_sqAsked, 1, 0))
        {
            g_sqMgr = manager; g_sqPack = pack; g_sqFlag = flag; g_sqAskedTick = tick;
            InterlockedExchange(&g_sqNew, 1);
        }
        g_sqHeld++;
        return 0;
    }
    return g_sqOriginal(manager, pack, on, flag);
}
static int WindStop(const char* why)
{
    if (!g_sqOff) Log("squat: no crouch before the jump this session: %s. The jump starts at once, as before; the landing's crouch stays", why);
    g_sqOff = 1; g_sqArmed = 0;
    return 0;
}
static int WindFits(void)
{
    if (g_sqChecked) return !g_sqOff;
    if (!StanceFits()) return 0;
    g_sqChecked = 1;
    if (hf->hook == NULL) return WindStop("this HellForge cannot hook game code");
    if (!hf->code_matches(g_game + SQ_START, SQ_START_PIN)) return WindStop("the Jump Pack's flight switch is not the code read on 2026-11-21");
    if (!hf->code_matches(g_game + SQ_CAN, SQ_CAN_PIN)) return WindStop("the Jump Pack's \"may it jump\" is not the code read on 2026-11-21");
    if (hf->hook(g_mod, g_game + SQ_START, (void*)JumpStart, (void**)&g_sqOriginal) != 0 || g_sqOriginal == NULL) return WindStop(hf->last_log(g_mod));
    Log("squat: the Jump Pack's flight switch is hooked (game.dll+0x%X): the worn EXO-K's jump waits %.2f s for the crouch", SQ_START, (double)g_set.squat_windup);
    CamFits();   /* 0.0.32 */
    return 1;
}
/* The jump that was held back, started now if the game would still start it. */
static void JumpNow(const char* how)
{
    if (!InterlockedExchange(&g_sqAsked, 0)) return;
    void* manager = g_sqMgr; uint32_t pack = g_sqPack;
    if (!g_worn || pack != g_packEntity)
    {
        if (g_sqLines++ < 200) Log("squat: the jump is dropped: the pack left your back while you crouched");
        return;
    }
    SqCanFn can = SquatCan != NULL ? SquatCan : (SqCanFn)(g_game + SQ_CAN);
    if (!can(manager, pack))
    {
        if (g_sqLines++ < 200) Log("squat: the jump is dropped: the game would no longer start it (%s)", how);
        return;
    }
    int kicked = 0;
    if (g_elapsed - g_sqAskedAt >= 0.1 && g_jumpTakeoff > 0.0f && !g_jumpBlocked)   /* 0.0.45: the kick first, as in the game's own jump */
    {
        float kick[3] = {0.0f, 0.0f, g_jumpTakeoff};
        kicked = hf->add_velocity(g_mod, kick) ? 1 : -1;
    }
    g_sqOriginal(manager, pack, 1, g_sqFlag);
    g_sqJumps++;
    SdJumped();   /* 0.0.53: the squat drawn on your bones comes up */
    SquatAnimLaunch();   /* 0.0.68 */
    /* 0.0.29: the game gives the takeoff kick (the record's takeoff_speed, 2.8 m/s) from the avatar's own code when the key
     * goes down (game+0xA64400..0xA645F2), not from the flight switch: held back, that kick was spent on the ground (all six
     * jumps of the first play rose at 8.0 m/s, the 0.0.26 ones at 10.8). So the mod gives it again, upward only. */
    if (kicked && g_sqLines++ < 200) Log("squat: the takeoff kick again, %.1f m/s up%s", (double)g_jumpTakeoff, kicked > 0 ? "" : ": refused");
    if (g_sqLines++ < 200) Log("squat: the jump starts %.2f s after the key (%s; jump %ld, %ld call(s) held back so far)", g_elapsed - g_sqAskedAt, how, g_sqJumps, g_sqHeld);
}
/* 0.0.68: the jump's squat as your Helldiver's OWN animation (agentPose RE 11-24). Drawn bone writes (squat_pose, 0.0.53+)
 * moved the frames but never the visible body: the armour pieces take their pose before the render step. An animation
 * event goes through the avatar's state machine, so the armour follows, as in every landing. The engine's unit API
 * [[game+0x3326308]+0x18]: +0x350 has event(unit, name) -> 1/0, +0x370 trigger(unit, name) (Dual-Wield 0.2.0's poke,
 * played 11-21: visibly moved the body). Events of the avatar's state machine 4D1C334D294DFA97, layer 8 (full body):
 * land_medium 47F619C5 from every state, a 1.65 s landing crouch that ends by itself; fall 7ACD1186 then land_light
 * FE265687 = the game's own pair, an additive 0.63 s dip; hover 086C5672 from every state (the pack's flight pose). */
typedef uintptr_t (*SaEventFn)(uintptr_t unit, uintptr_t name, uintptr_t c, uintptr_t d, uintptr_t a5, uintptr_t a6);
static int InCode(uintptr_t p);
static volatile uint32_t g_asUnit;   /* set by AnimTick, below */
static volatile float g_asGround;    /* the same: your speed over the ground, m/s */
static int g_saPending, g_saFired, g_saLines;
static int SaFire(uint32_t unit, uint32_t name)
{
    uintptr_t engine, units, has = 0, trigger = 0;
    if (!unit || unit == 0xFFFFFFFFu || !g_game || !Ptr(g_game + 0x3326308u, &engine) || !Ptr(engine + 0x18, &units) ||
        !Ptr(units + 0x350, &has) || !Ptr(units + 0x370, &trigger) || !InCode(has) || !InCode(trigger)) return -1;
    uint32_t answer = (uint32_t)((SaEventFn)has)(unit, name, 0, 0, 0, 0);
    if (answer == 0 || answer == 0xFFFFFFFFu) return 0;
    ((SaEventFn)trigger)(unit, name, 0, 0, 0, 0);
    return 1;
}
/* On your own Helldiver; 1.0.8: what fired is told to the others, whose machines the event does not reach. */
static int SaMine(int step)
{
    int r = SaStep(g_asUnit, step);
    if (r > 0) NetAnimTell(step);
    return r;
}
static const char* SaSaid(int r) { return r > 0 ? "fired" : r == 0 ? "your Helldiver has no such event" : "the engine's event calls do not read"; }
/* The squat's start (the jump held back for it). */
static void SquatAnimStart(void)
{
    g_saPending = 0; g_saFired = 0;
    if (!g_set.squat_anim) return;
    uint32_t u = g_asUnit;
    int mode = g_set.squat_anim == 3 ? (g_asGround > g_set.squat_run_speed ? 2 : 1) : g_set.squat_anim;   /* 0.0.70: auto; 0.0.73: squat_run_speed */
    int r = SaMine(mode == 1 ? SA_STEP_SQUAT : SA_STEP_FALL);
    g_saFired = r > 0; g_saPending = r > 0 && mode == 2;
    if (g_saLines++ < 60) Log("squat anim %d%s: %s (%08X) on unit %u at %.1f m/s: %s", mode, g_set.squat_anim == 3 ? " (auto)" : "", mode == 1 ? "land_medium" : "fall",
        mode == 1 ? SA_LAND_MEDIUM : SA_FALL, u, (double)g_asGround, SaSaid(r));
}
/* Each update: mode 2's land_light comes one update after fall, as the game spaces them. */
static void SquatAnimTick(void)
{
    if (!g_saPending) return;
    g_saPending = 0;
    int r = SaMine(SA_STEP_LIGHT);
    if (g_saLines++ < 60) Log("squat anim 2: land_light (%08X): %s", SA_LAND_LIGHT, SaSaid(r));
}
/* The jump starts: out of the landing clip into the flight pose. */
static void SquatAnimLaunch(void)
{
    if (!g_saFired) return;
    g_saFired = 0; g_saPending = 0;
    int r = SaMine(SA_STEP_HOVER);
    if (g_saLines++ < 60) Log("squat anim: launch: hover (%08X): %s", SA_HOVER, SaSaid(r));
}
/* ---- 0.0.81: the running jump's squat, blended in slowly ---------------------------------------------------------------
 * The user (0.0.80): "still no jumping animation when boosting and jumping". The log: the crouch with its stance went
 * through (B65540AB at the key, F2F926AB 0.33 s on), but at a boosted sprint the crouch run reads as a run. The squat that
 * shows is the standing jump's land_medium, whose 0.1 s blend from the run read as "slamming my ass to the ground"
 * (0.0.68 / 0.0.71). squat_run_crouch 4: land_medium with its layer-8 transitions' blend raised to squat_run_blend for that
 * one event, then put back. The blends live in the loaded state machine resource: found once by a scan of the game's memory
 * (a background thread, ReadProcessMemory on ourselves so a page freed meanwhile is a failed read, not a crash), checked
 * by reading it as that layout (ExoSmBlends: 332 transitions at 0.1 s in the 11-25 data). Not found: the game's 0.1 s. */
#define SM_MAX_COPIES 4
#define SM_MAX_BLENDS 512
static volatile LONG g_smState;   /* 0 not looked for, 1 looking, 2 found, 3 not found */
static uintptr_t g_smAt[SM_MAX_COPIES]; static int g_smCopies;
static uint32_t g_smOff[SM_MAX_BLENDS]; static int g_smN;
static float g_smWas = 0.1f; static double g_smRestoreAt = -1.0, g_smSecs, g_smGB; static int g_smSaid; static long g_smRegions;
#define SM_MAX_TARGETS 8192
static uint32_t g_smTOff[SM_MAX_TARGETS], g_smTWas[SM_MAX_TARGETS]; static int g_smTN, g_smLandOn, g_smLandLines;   /* 0.0.83: land_soft */
static const uint32_t kSmHeavy[3] = {309, 310, 313};   /* land_heavy's two picks, land_medium */
#define SM_LIGHT 312u
static int SmRead(uintptr_t a, void* out, size_t n) { SIZE_T got = 0; return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)a, out, n, &got) && got == n; }
static int SmWrite(uintptr_t a, const void* in, size_t n) { SIZE_T put = 0; return WriteProcessMemory(GetCurrentProcess(), (LPVOID)a, in, n, &put) && put == n; }
static DWORD WINAPI SmThread(LPVOID unused)
{
    (void)unused;
    LARGE_INTEGER f, t0, t1; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
    const size_t CH = (size_t)4 << 20, KEEP = 0x60, RES = (size_t)16 << 20;
    uint8_t* buf = (uint8_t*)VirtualAlloc(NULL, CH + KEEP, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    uint8_t* res = (uint8_t*)VirtualAlloc(NULL, RES, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    static const uint8_t head[12] = {0x16, 0, 0, 0, 0x1F, 0, 0, 0, 0x50, 0, 0, 0};
    static uint32_t offs[SM_MAX_BLENDS];
    MEMORY_BASIC_INFORMATION mi; uintptr_t a = 0x10000;
    double bytes = 0;
    while (buf && res && g_smCopies < SM_MAX_COPIES && VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi)
    {
        uintptr_t base = (uintptr_t)mi.BaseAddress, end = base + mi.RegionSize;
        if (end <= a) break;
        DWORD pr = mi.Protect & 0xFF;
        int ok = mi.State == MEM_COMMIT && mi.Type != MEM_IMAGE && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
                 (pr == PAGE_READWRITE || pr == PAGE_READONLY || pr == PAGE_WRITECOPY) && mi.RegionSize >= ((size_t)1 << 20) &&
                 !(base <= (uintptr_t)buf && (uintptr_t)buf < end) && !(base <= (uintptr_t)res && (uintptr_t)res < end);
        if (ok)
        {
            g_smRegions++;
            for (uintptr_t p = base; p < end && g_smCopies < SM_MAX_COPIES; p += CH)
            {
                size_t n = (size_t)(end - p) < CH + KEEP ? (size_t)(end - p) : CH + KEEP;
                if (!SmRead(p, buf, n)) continue;
                bytes += (double)n;
                for (size_t i = 0; i + 12 <= n && i < CH; i += 16)
                {
                    if (buf[i] != 0x16 || memcmp(buf + i, head, 12) != 0) continue;
                    uintptr_t at = p + i;
                    size_t want = (size_t)(end - at) < RES ? (size_t)(end - at) : RES;
                    size_t got = 0;   /* read as far as it reads, a page at a time */
                    while (got < want) { size_t step = want - got < 4096 ? want - got : 4096; if (!SmRead(at + got, res + got, step)) break; got += step; }
                    int c = ExoSmBlends(res, got, 8, 0x47F619C5u, 313, offs, SM_MAX_BLENDS);
                    if (c < 100 || c > SM_MAX_BLENDS) continue;
                    float bl; memcpy(&bl, res + offs[0], 4);
                    if (bl < 0.05f || bl > 0.2f) continue;
                    static uint32_t toff[SM_MAX_TARGETS], twas[SM_MAX_TARGETS];   /* 0.0.83 */
                    int tn = ExoSmTargets(res, got, 8, kSmHeavy, 3, toff, twas, SM_MAX_TARGETS);
                    if (tn > SM_MAX_TARGETS) tn = 0;
                    if (g_smCopies == 0) { memcpy(g_smOff, offs, sizeof(uint32_t) * (size_t)c); g_smN = c; g_smWas = bl; if (tn > 0) { memcpy(g_smTOff, toff, sizeof(uint32_t) * (size_t)tn); memcpy(g_smTWas, twas, sizeof(uint32_t) * (size_t)tn); g_smTN = tn; } }
                    else if (c != g_smN || (tn > 0 ? tn : 0) != g_smTN) continue;
                    g_smAt[g_smCopies++] = at;
                }
            }
        }
        a = end;
    }
    if (buf) VirtualFree(buf, 0, MEM_RELEASE);
    if (res) VirtualFree(res, 0, MEM_RELEASE);
    QueryPerformanceCounter(&t1);
    g_smSecs = (double)(t1.QuadPart - t0.QuadPart) / (double)f.QuadPart; g_smGB = bytes / 1073741824.0;
    InterlockedExchange(&g_smState, g_smCopies ? 2 : 3);
    return 0;
}
static int SmSet(float secs)
{
    int n = 0;
    for (int c = 0; c < g_smCopies; c++) for (int i = 0; i < g_smN; i++) n += SmWrite(g_smAt[c] + g_smOff[i], &secs, 4);
    return n;
}
/* 0.0.83: land_soft: the heavy and medium landings pointed at the light one (on), or back to what they were (off). */
static int SmLand(int on)
{
    int n = 0;
    for (int c = 0; c < g_smCopies; c++)
        for (int i = 0; i < g_smTN; i++) { uint32_t v = on ? SM_LIGHT : g_smTWas[i]; n += SmWrite(g_smAt[c] + g_smTOff[i], &v, 4); }
    return n;
}
/* Each update: start the look once the running squat wants it, say what it found, put the blends back when it is time. */
static void SmTick(void)
{
    if (g_smState == 0 && g_worn && ((g_set.squat_run_crouch == 4 && fabsf(g_set.squat_run_blend - 0.10f) > 0.01f) || g_set.land_soft))   /* 0.0.84: only when needed (the scan never finished in the 0.0.83 play) */
    {
        InterlockedExchange(&g_smState, 1);
        HANDLE th = CreateThread(NULL, 0, SmThread, NULL, 0, NULL);
        if (th) { CloseHandle(th); Log("squat: looking for your Helldiver's state machine in memory (for squat_run_blend)"); }
        else { InterlockedExchange(&g_smState, 3); Log("squat: no thread to look for the state machine: running squats keep the game's 0.1 s blend"); }
    }
    if (!g_smSaid && g_smState >= 2)
    {
        g_smSaid = 1;
        if (g_smState == 2) Log("squat: the state machine found (%d cop%s, first at %p): %d land_medium blend(s) at %.2f s, %d heavy / medium landing transition(s) for land_soft; %.1f GB in %ld region(s) read in %.1f s",
                                g_smCopies, g_smCopies == 1 ? "y" : "ies", (void*)g_smAt[0], g_smN, (double)g_smWas, g_smTN, g_smGB, g_smRegions, g_smSecs);
        else Log("squat: the state machine was NOT found (%.1f GB in %ld region(s), %.1f s): running squats keep the game's 0.1 s blend", g_smGB, g_smRegions, g_smSecs);
    }
    if (g_smRestoreAt > 0.0 && g_elapsed >= g_smRestoreAt) { g_smRestoreAt = -1.0; SmSet(g_smWas); }
    /* 0.0.83: falling while worn (0.15 s in the air, so a step down does not count), and 0.5 s after the landing: the light landing */
    double since = g_elapsed - g_landedAt;
    int want = g_smState == 2 && g_smTN > 0 && g_set.land_soft && g_worn && ((g_air && g_airTime > 0.15f && g_prevVz < -1.0f) || (since >= 0.0 && since < 0.5));   /* the owner, 11-25: the data is every Helldiver's, so the window is the fall and 0.5 s after it, no more */
    if (want != g_smLandOn)
    {
        g_smLandOn = want; int n = SmLand(want);
        if (g_smLandLines++ < 60) Log("land_soft: %s (%d write(s))", want ? "in the air: the heavy and medium landings now play the light one" : "back to the game's own landings", n);
    }
}
/* 0.0.83: everything written into the shared state machine put back (mission end, no Helldiver, another one, unload) */
static void SmRestoreAll(void)
{
    if (g_smState != 2) return;
    if (g_smRestoreAt > 0.0) { g_smRestoreAt = -1.0; SmSet(g_smWas); }
    if (g_smLandOn) { g_smLandOn = 0; SmLand(0); }
}
static void SquatDrop(void) { SmRestoreAll(); g_sqRun = 0; g_saFired = 0; g_saPending = 0; g_sqDrawn = 0; g_animDown = 0; ExoSquatAbort(&g_squat); InterlockedExchange(&g_sqAsked, 0); InterlockedExchange(&g_sqNew, 0); g_sqArmed = 0; }
/* The pack's own jump has landed (MeasureAir). */
/* 0.0.56: the drawn squat is live (squat_pose, squat_dip, and not switched off for the session): the game's crouch is left out */
/* bug check 11-24: and only while the frames' render step runs (it draws the squat): Attach Proof loaded, the frames'
 * code not fitting or out of a mission, the game's crouch is the squat again, not nothing */
static int SqDrawn(void) { return g_set.squat_pose != 0 && g_set.squat_dip > 0.0f && !g_sdOff && !g_frOff && g_frLive; }
static void SquatLand(void)
{
    uintptr_t who = 0; int c = 0;
    if (!g_set.squat || g_set.squat_land <= 0.0f || !g_worn || !OwnJump() || g_sqAsked || !StanceFits() || !StanceRead(&who, &c)) return;
    if (SqDrawn() && g_squat.state == EXO_SQ_IDLE)   /* 0.0.56: the landing is the drawn squat only: no game crouch, no camera zoom */
    {
        if (c) return;   /* crouching by your own doing: left alone, as before */
        if (!(g_sqSaid & 8) && g_sqLines++ < 200) { g_sqSaid |= 8; Log("squat: the landing: the drawn squat alone (no game crouch, no camera zoom), %.2f s", (double)g_set.squat_land); }
        SdBegin(2);
        return;
    }
    if (ExoSquatBegin(&g_squat, EXO_SQ_LANDING, g_elapsed, g_set.squat_land, c)) SdBegin(2);   /* 0.0.53 */
}
/* On the game thread, each update of a mission. */
static void SquatDrive(void)
{
    uintptr_t who = 0; int c = 0;
    g_sqArmed = g_set.squat && g_set.squat_windup > 0.0f && g_worn && g_packEntity != 0 && StanceFits() && WindFits();
    LsDrain();   /* 0.0.80 */
    SmTick();    /* 0.0.81 */
    SquatAnimTick();   /* 0.0.68 */
    if (InterlockedExchange(&g_sqNew, 0))   /* the hook held a jump back since the last update */
    {
        g_sqAskedAt = g_elapsed; g_sqDrawn = 0; g_sqRun = 0;
        CarryTake();   /* 0.0.30: the run as it is at the key, before the crouch */
        if (!StanceRead(&who, &c)) JumpNow("your stance does not read");
        else if (g_set.squat_anim == 3 && (g_set.squat_run_crouch == 2 || g_set.squat_run_crouch == 3) && !c && g_squat.state == EXO_SQ_IDLE && g_asGround > g_set.squat_run_speed)   /* 0.0.75; 0.0.80: 3 */
        {   /* a running jump: a short half crouch (the user, 11-24, after 0.0.73's dip read as none and 0.0.72's full crouch
             * "slamming my ass to the ground": "Short half crouch"). The game's own crouch alone, no landing anim on top, let
             * go squat_run_rise s before liftoff so the body turns back up before it is deep; no drawn frames dip. */
            g_squat.lead = g_set.squat_run_rise;
            InterlockedExchange(&g_camStance, g_set.squat_run_crouch == 3);   /* 0.0.80: cleared by the crouch call itself */
            if (!ExoSquatBegin(&g_squat, EXO_SQ_WINDUP, g_elapsed, g_set.squat_run_windup, c)) { InterlockedExchange(&g_camStance, 0); JumpNow("you were crouching already"); }
            else if (!(g_sqSaid & 64) && g_sqLines++ < 200) { g_sqSaid |= 64; Log("squat: a running jump (over %.1f m/s): a half crouch, the game's crouch for %.2f s then up %.2f s before liftoff, no landing anim", (double)g_set.squat_run_speed, (double)(g_set.squat_run_windup - g_set.squat_run_rise), (double)g_set.squat_run_rise); }
        }
        else if (g_set.squat_anim == 3 && g_set.squat_run_crouch == 4 && !c && g_squat.state == EXO_SQ_IDLE && g_asGround > g_set.squat_run_speed)   /* 0.0.81 */
        {   /* a running jump: the standing jump's squat (land_medium), blended in over squat_run_blend s, no game crouch */
            int soft = g_smState == 2 && SmSet(g_set.squat_run_blend) > 0;
            if (soft) g_smRestoreAt = g_elapsed + 0.15;   /* 0.0.83: shorter (the data is every Helldiver's) */
            g_saPending = 0; g_saFired = SaMine(SA_STEP_SQUAT) > 0;
            if (!g_saFired && soft) { g_smRestoreAt = -1.0; SmSet(g_smWas); }
            g_sqRun = 1;
            if (g_sqLines++ < 200) Log("squat: a running jump (%.1f m/s): land_medium %s, blend %.2f s%s, the jump waits %.2f s", (double)g_asGround, g_saFired ? "fired" : "NOT taken",
                soft ? (double)g_set.squat_run_blend : (double)g_smWas, soft ? "" : (g_smState == 2 ? " (the game's: not written)" : " (the game's: state machine not found yet)"), (double)g_set.squat_run_windup);
        }
        else if (g_set.squat_anim == 3 && !g_set.squat_run_crouch && !c && g_squat.state == EXO_SQ_IDLE && g_asGround > g_set.squat_run_speed)   /* 0.0.73 */
        {   /* a running jump: the light dip over the run alone, no game crouch (too deep, "slamming my ass to the ground"), a shorter wait */
            g_sqRun = 1; SquatAnimStart();
            if (!(g_sqSaid & 32) && g_sqLines++ < 200) { g_sqSaid |= 32; Log("squat: a running jump (over %.1f m/s): the light dip alone, no game crouch, the jump waits %.2f s (squat_run_windup)", (double)g_set.squat_run_speed, (double)g_set.squat_run_windup); }
        }
        else if (SqDrawn() && g_squat.state == EXO_SQ_IDLE)   /* 0.0.56: the drawn squat alone: no crouch asked of the game, the key's wait is ours */
        {
            if (c) JumpNow("you were crouching already");
            else
            {
                g_sqDrawn = 1; SdBegin(1); SquatAnimStart();
                if (!(g_sqSaid & 4) && g_sqLines++ < 200) { g_sqSaid |= 4; Log("squat: the drawn squat alone (no game crouch, no camera zoom): the jump waits %.2f s", (double)g_set.squat_windup); }
            }
        }
        else { g_squat.lead = g_set.squat_rise; if (!ExoSquatBegin(&g_squat, EXO_SQ_WINDUP, g_elapsed, g_set.squat_windup, c)) JumpNow("you were crouching already"); else { SdBegin(1); SquatAnimStart(); } }   /* 0.0.36: lead; 0.0.53: drawn */
        if (g_sqAsked && g_set.trigger_sounds) Sound(EXO_SOUND_WINDUP);   /* 0.0.89: the jump is held for its squat: the pistons load */
    }
    if (g_sqRun)   /* 0.0.73: waiting on the running dip */
    {
        if (!g_sqAsked) g_sqRun = 0;   /* dropped elsewhere */
        else { if (g_elapsed - g_sqAskedAt >= (double)g_set.squat_run_windup) { g_sqRun = 0; JumpNow("the running dip's wait is over"); } return; }
    }
    if (g_sqDrawn)   /* 0.0.56: waiting on the drawn squat */
    {
        if (!g_sqAsked) g_sqDrawn = 0;   /* dropped elsewhere */
        else if (SqDrawn())
        {
            if (!StanceRead(&who, &c)) { g_sqDrawn = 0; JumpNow("your stance stopped reading"); }
            else if (g_elapsed - g_sqAskedAt >= (double)g_set.squat_windup) { g_sqDrawn = 0; JumpNow("the drawn squat's wait is over"); }
            return;
        }
        else   /* the draw went off mid-wait: on with the game's crouch for what is left of the wait */
        {
            double left = (double)g_set.squat_windup - (g_elapsed - g_sqAskedAt);
            g_sqDrawn = 0;
            if (!(g_sqSaid & 16) && g_sqLines++ < 200) { g_sqSaid |= 16; Log("squat: the drawn squat is off: the game's crouch takes over the wait"); }
            if (left <= 0.0 || !StanceRead(&who, &c)) { JumpNow("the drawn squat went off"); return; }
            g_squat.lead = g_set.squat_rise;
            if (!ExoSquatBegin(&g_squat, EXO_SQ_WINDUP, g_elapsed, (float)left, c)) { JumpNow("you were crouching already"); return; }
        }
    }
    if (g_squat.state == EXO_SQ_IDLE) { JumpNow("nothing to wait for"); return; }
    if (!StanceRead(&who, &c)) { g_animDown = 0; ExoSquatAbort(&g_squat); JumpNow("your stance stopped reading"); return; }
    c = c || g_animDown;   /* 0.0.33: the animation alone sets no crouch flag: the mod's own word; 0.0.34: or'd with the real flag (squat_skip changed mid-squat) */
    int why = g_squat.why, act = ExoSquatStep(&g_squat, g_elapsed, c);
    if (act & (EXO_SQ_CROUCH | EXO_SQ_STAND)) StanceAsk((act & EXO_SQ_CROUCH) != 0, who);
    if (g_squat.state == EXO_SQ_IDLE) InterlockedExchange(&g_camStance, 0);   /* 0.0.80: never left for a later crouch */
    if (act & EXO_SQ_JUMP) JumpNow(act & EXO_SQ_REFUSED ? "the game did not take the crouch" : act & EXO_SQ_BROKEN ? "the crouch was broken off" : "crouched first");
    if (g_sqLines >= 200) return;
    if (act & EXO_SQ_WENT_DOWN) { g_sqLines++; Log("squat: down (%s)", why == EXO_SQ_WINDUP ? "before the jump" : "the landing"); }
    if (act & EXO_SQ_RISING) { g_sqLines++; Log("squat: standing up %.2f s before liftoff (squat_rise)", (double)g_squat.hold); }   /* 0.0.36 */
    if ((act & EXO_SQ_REFUSED) && why == EXO_SQ_LANDING) { g_sqLines++; Log("squat: the game did not take the crouch after the landing (asked for %.1f s)", EXO_SQ_TRY_LANDING); }
    if ((act & EXO_SQ_BROKEN) && why == EXO_SQ_LANDING) { g_sqLines++; Log("squat: up before the mod asked (you, or the game)"); }
    if (act & EXO_SQ_STUCK) { g_sqLines++; Log("squat: the game did not stand you up in %.0f s: the crouch key does it; the next landing asks again", EXO_SQ_TRY_UP); }
    if (act & EXO_SQ_DONE) { g_sqLines++; Log("squat: up again"); }
}

/* ---- 0.0.56: a flight left on after a launch the ground cut short ------------------------------------------------------
 * The user (11-24): "sprinting up a hill and jumping just stops the jump", "it bugs jumping until drop and pick-up".
 * Read in game.dll 25480438: "may this pack jump" (0x9B3F00, pinned as SQ_CAN) refuses while the pack manager's
 * [game+0x3326BB8] "flight on" byte is set (map +0x20 -> index; [+0x50] + index * 5; the next byte: braking), and only a
 * flight switch-off (0x9B3420 with on 0) clears it. The game switches a flight off when it brakes for the ground or its
 * launch window ends in the air; a launch cut short by a slope did neither, so the byte stayed set and every key press was
 * refused (the pack's 2059 cue) until the pack was picked up again, whose code (game+0xA5825B) does: byte set ->
 * 0x9B3420(manager, pack, 0, 0). The mod now does what the pick-up does, for the worn EXO-K only: its flight byte still
 * set, not braking, the Helldiver 1 s on the ground, no jump of ours held or started in the last 1.5 s. */
#define FS_MANAGER 0x3326BB8u
static double g_fsSince = -1.0;
static int g_fsLines;
static long g_fsFixed;
static int FlightFlags(uint32_t pack, uintptr_t* manager, uint8_t f[2])
{
    uintptr_t flags; uint32_t index;
    return Ptr(g_game + FS_MANAGER, manager) && Map(*manager + 0x20, pack, &index) && index < 65536u && Ptr(*manager + 0x50, &flags) &&
           Rd(flags + (uintptr_t)index * 5u, f, 2);
}
static void FlightUnstick(int haveV, const float v[3])
{
    uintptr_t manager = 0; uint8_t f[2] = {0, 0};
    int ground = haveV && !g_air && fabsf(v[2]) < 1.0f;
    int stuck = ground && g_worn && g_packEntity && g_sqOriginal != NULL && !g_sqAsked && g_elapsed - g_sqAskedAt >= 1.5 &&
                FlightFlags(g_packEntity, &manager, f) && (f[0] != 0 || f[1] != 0);   /* 0.0.64: a stuck braking byte too (the user: "jumps then stops", after an overload, on a slope) */
    if (!stuck) { g_fsSince = -1.0; return; }   /* the clock runs only while the flight byte is set with you on the ground */
    if (g_fsSince < 0.0) { g_fsSince = g_elapsed; return; }
    if (g_elapsed - g_fsSince < 1.0) return;
    g_sqOriginal((void*)manager, g_packEntity, 0, 0);
    g_fsFixed++; g_fsSince = -1.0;
    if (g_fsLines++ < 40)
        Log("jump unstuck: the pack's flight was still %s with you 1 s back on the ground (flight byte %u, braking byte %u): "
            "switched off the way a pick-up does, so it jumps again (%ld time(s) this session)", f[0] && f[1] ? "on and braking" : f[0] ? "switched on" : "braking", f[0], f[1], g_fsFixed);
}

/* ---- 0.0.40: the pack's own icon, in the HUD and on the ground ------------------------------------------------------ */
/* Read in game.dll 25480438: 0x1827690 finds an entity's icon (sprite) by its resource: a loadout item's (0x11E78E0),
 * else the stratagem whose payload names the entity (0x11F2D00: row +0x98 / +0xA0, then the row's +0xB0 icon), else the
 * entity's encyclopedia record (0x4F8A50: component 76, [EntityManager + 0xF126D8]: 1330 buckets {u64 entity, u32 index}
 * probed from entity % 1330, then 56-byte records; +0x30 the icon). Our pack is in no payload (the rack is), so it showed
 * its encyclopedia record's icon: the Jump Pack's, copied with the record. HellForge gave the pack a record of its own
 * (its text, HfEntityDef.title), so the mod writes the EXO-K stratagem's icon into it, and puts it back whenever the game
 * makes the record again. A record shared with the Jump Pack is never written. */
#define INFO_TABLE 0xF126D8u
#define INFO_BUCKETS 1330u
static uint64_t g_iconWant;
static int g_iconLines, g_iconMiss;   /* write lines; problem lines (counted only when said) */
static double g_iconNext;
static uintptr_t InfoRecord(uint64_t resource)
{
    uintptr_t em = (uintptr_t)hf_global_EntityManager(g_mod), table;
    if (!em || !Ptr(em + INFO_TABLE, &table)) return 0;
    for (uint32_t n = 0, at = (uint32_t)(resource % INFO_BUCKETS); n < INFO_BUCKETS; n++, at = at + 1 == INFO_BUCKETS ? 0 : at + 1)
    {
        uint64_t r;
        uint32_t index;
        if (!Rd(table + (uintptr_t)at * 16, &r, 8) || r == 0) return 0;
        if (r != resource) continue;
        if (!Rd(table + (uintptr_t)at * 16 + 8, &index, 4) || index >= 0x10000u) return 0;
        return table + (uintptr_t)INFO_BUCKETS * 16 + (uintptr_t)index * 0x38;
    }
    return 0;
}
static void IconFix(void)
{
    if (!g_set.hud_icon || !g_entitiesReady || !g_pack || g_elapsed < g_iconNext) return;
    g_iconNext = g_elapsed + 2.0;
    /* 0.0.41: the icon's id computed as HellForge does (the first play: get_live does not read a new stratagem's icon) */
    if (!g_iconWant) g_iconWant = ExoMurmur64(EXO_ICON, strlen(EXO_ICON));
    uintptr_t ours = InfoRecord(g_pack), jump = InfoRecord(HF_ENTITY_LIFT850_JUMP_PACK);
    if (!ours) { if (g_iconMiss < 3 && ++g_iconMiss) Log("icon: the pack's encyclopedia record does not read yet"); return; }
    if (ours == jump) { if (g_iconMiss < 6 && ++g_iconMiss) Log("icon: the pack shares the Jump Pack's encyclopedia record: not written (it would change the Jump Pack's icon)"); g_iconNext = g_elapsed + 60.0; return; }
    uint64_t now, base = 0;
    if (!Rd(ours + 0x30, &now, 8) || now == g_iconWant) return;
    if (jump) Rd(jump + 0x30, &base, 8);
    if (hf->write(ours + 0x30, &g_iconWant, 8) != 0) { if (g_iconMiss < 6 && ++g_iconMiss) Log("icon: the pack's record could not be written"); return; }
    if (g_iconLines < 20 && ++g_iconLines) Log("icon: the pack's HUD and ground icon %016llx (the Jump Pack's %016llx) -> %016llx, the EXO-K stratagem's",
        (unsigned long long)now, (unsigned long long)base, (unsigned long long)g_iconWant);
}

/* ---- 0.0.50: the icon over a pack lying on the ground / in its pod ---------------------------------------------------
 * The 11-24 plays: the ground still showed the Jump Pack's icon. Read in game.dll 25480438, the HUD function 0x18B1884
 * (its pickup marker case, type 0x1D): first a second per-entity table, 0x4FE440 = [EntityManager + 0xF12860], 1386
 * buckets {u64 entity, u32 index} probed from entity % 1386, then 72-byte records; record +0x38 = a GUI material id, whose
 * "image" slot (0x3AA8B87E, through [[game+0x3326308]+0x28]+0xD8) gives the icon. Only when that is empty does it take the
 * encyclopedia record's icon (IconFix), else the Jump Pack's hard-coded 16B157CC1F15AF35. Our own_all copy carries the
 * Jump Pack's material, so it won. The EXO-K stratagem's icon is "a texture and a GUI material of that name" (HellForge),
 * so the material id is the same hash as the icon: written into our record (never a record shared with the Jump Pack). */
#define MARK_TABLE 0xF12860u
#define MARK_BUCKETS 1386u
static int g_markLines, g_markMiss;
static double g_markNext;
static uintptr_t MarkRecord(uint64_t resource)
{
    uintptr_t em = (uintptr_t)hf_global_EntityManager(g_mod), table;
    if (!em || !Ptr(em + MARK_TABLE, &table)) return 0;
    for (uint32_t n = 0, at = (uint32_t)(resource % MARK_BUCKETS); n < MARK_BUCKETS; n++, at = at + 1 == MARK_BUCKETS ? 0 : at + 1)
    {
        uint64_t r;
        uint32_t index;
        if (!Rd(table + (uintptr_t)at * 16, &r, 8) || r == 0) return 0;
        if (r != resource) continue;
        if (!Rd(table + (uintptr_t)at * 16 + 8, &index, 4) || index >= 0x10000u) return 0;
        return table + (uintptr_t)MARK_BUCKETS * 16 + (uintptr_t)index * 0x48;
    }
    return 0;
}
static uint64_t g_groundWant;   /* 0.0.90: the ground marker's own icon */
static void MarkerFix(void)
{
    if (!g_set.hud_icon || !g_entitiesReady || !g_pack || g_elapsed < g_markNext) return;
    g_markNext = g_elapsed + 2.0;
    if (!g_groundWant) g_groundWant = ExoMurmur64(EXO_ICON_GROUND, strlen(EXO_ICON_GROUND));
    uintptr_t ours = MarkRecord(g_pack), jump = MarkRecord(HF_ENTITY_LIFT850_JUMP_PACK);
    if (!ours) { if (g_markMiss < 3 && ++g_markMiss) Log("marker icon: the pack has no marker record (yet): the ground takes the encyclopedia icon"); g_markNext = g_elapsed + 10.0; return; }
    if (ours == jump) { if (g_markMiss < 6 && ++g_markMiss) Log("marker icon: the pack shares the Jump Pack's marker record: not written (it would change the Jump Pack's)"); g_markNext = g_elapsed + 60.0; return; }
    uint64_t now, base = 0;
    if (!Rd(ours + 0x38, &now, 8) || now == g_groundWant) return;
    if (jump) Rd(jump + 0x38, &base, 8);
    if (hf->write(ours + 0x38, &g_groundWant, 8) != 0) { if (g_markMiss < 6 && ++g_markMiss) Log("marker icon: the pack's marker record could not be written"); return; }
    if (g_markLines < 20 && ++g_markLines) Log("marker icon: the pack's ground marker material %016llx (the Jump Pack's %016llx) -> %016llx, the EXO-K ground icon (white skeleton)",
        (unsigned long long)now, (unsigned long long)base, (unsigned long long)g_groundWant);
}

/* What a toggle did, for the log. */
static void Report(int what)
{
    if (what & EXO_SWITCHED_ON) Log("toggle: ON at %.0f%%", (double)g_state.charge);
    if (what & EXO_RAN_EMPTY)
    {
        g_emptyAt = g_elapsed;
        Log("battery EMPTY: boost off until it has %.0f%% again%s", (double)g_set.restart, g_set.refill_empty > 0.0f ? " (the quick recharge runs)" : "");
    }
    else if (what & EXO_SWITCHED_OFF) Log("toggle: OFF at %.0f%%", (double)g_state.charge);
    if (what & EXO_REFUSED) Log("toggle: refused, the battery is empty (%.0f%%, needs %.0f%%)", (double)g_state.charge, (double)g_set.restart);
    if (what & EXO_UNLOCKED) Log("battery back at %.0f%%: it can be switched on again", (double)g_state.charge);
    /* 0.0.39: the overload */
    if (what & EXO_OVERLOAD) Log("OVERLOAD: the battery is empty with the boost on: it runs on, x%.2f faster; %.1f s safe, then degrading, burn-out at %.1f s",
        (double)g_set.over_speed, (double)g_set.over_safe, (double)(g_set.over_safe + g_set.over_burn));
    if (what & EXO_DEGRADING) Log("overload: the bar is fully red, the pack is degrading: switch off within %.1f s", (double)g_set.over_burn);
    if (what & EXO_BURNT) g_burntPack = g_packEntity;   /* 0.0.41: this pack stays burnt */
    if (what & EXO_BURNT) Log("BURN-OUT: the pack is burnt; it sets you on fire until you drop it (fire every %.1f s, buildup %.0f)", (double)g_set.over_fire, (double)g_set.over_flame);
    if (what & EXO_COOLING) Log("overload over: cooling for %.1f s, then recharging; it switches on again at %.0f%%", (double)g_state.cool, (double)g_set.over_restart);
    if (what & EXO_COOLED) Log("overload: cooled down, recharging");
    if (what & EXO_DROPPED_BURNT) Log("the burnt pack left your back: the fire stops");
}

/* ---- 0.0.39: the burnt pack's fire ------------------------------------------------------------------------------------ */
static double g_burnNext;
static int g_burnLines;
/* 0.0.41: the burnt pack, by entity (picked up again it is still burnt), and the fire on the pack itself. */
static double g_packFireNext;
static int g_packFireLines, g_packFireRefused;
static void BurnPack(void)
{
    if (NetJoined()) return;   /* 1.0.6: the host's, by NetBurnTell */
    if (!g_burntPack || !g_set.over_pack_fire || g_packFireRefused >= 3 || g_elapsed < g_packFireNext) return;
    g_packFireNext = g_elapsed + g_set.over_fire;
    if (hf->size < offsetof(HfApi, apply_status) + sizeof(void*) || !hf->apply_status) return;
    if (hf->apply_status(g_mod, g_burntPack, HF_STATUS_FIRE, g_set.over_flame)) { if (g_packFireLines < 1 && ++g_packFireLines) Log("burn-out: fire on the pack itself (entity %u): taken", g_burntPack); }
    else if (++g_packFireRefused <= 3) Log("burn-out: fire on the pack itself (entity %u) refused (%s)%s", g_burntPack, hf->last_log(g_mod), g_packFireRefused == 3 ? ": no more tries" : "");
}
static void Burn(uint32_t avatar)
{
    if (!g_state.burnt || !g_worn || !avatar) { g_burnNext = 0; return; }
    if (g_elapsed < g_burnNext) return;
    g_burnNext = g_elapsed + g_set.over_fire;
    if (NetJoined()) { NetSelfFire(avatar); return; }   /* 1.0.8: joined: your own machine's, as alone; the host's does arrive, but its hits are refused (exo_net.h) */
    if (hf->size < offsetof(HfApi, apply_status) + sizeof(void*) || !hf->apply_status) { if (g_burnLines++ < 1) Log("burn-out: this HellForge has no apply_status: no fire"); return; }
    if (!hf->apply_status(g_mod, avatar, HF_STATUS_FIRE, g_set.over_flame) && g_burnLines++ < 5) Log("burn-out: the fire was refused (%s); it is the host's", hf->last_log(g_mod));
}

/* ---- 0.0.42: a burnt pack can't be picked up --------------------------------------------------------------------------- */
/* Read in game.dll 25480438: 0x978AC0(unused, entity, interaction type, enable) is the game's own switch for an entity's
 * interactions (the pod rack turns a backpack's pickup, type 29, on with it at 0x936971; 0x978C20 asks the same state).
 * Interactable manager [game+0x3326D68]: map +0x14050 of {u32 entity, u32 index} (capacity +0x14058, empty key +0x1405C,
 * multiplier +0x14060, probe from entity * multiplier), records +0x14070 (0x370 bytes: +0x340 the slot count, slot i's
 * type at +0x44 + 0x68 * i), states +0x14078 (16 bytes: +0 one "on" bit per slot). After a change the game passes the state
 * on itself (0xFD97E0 with the component's id 0x788B9753). While the burnt pack is off your back the mod switches off every
 * interaction it has on, and again whenever the game turns one back on. Solo / host: a joined player's copy is not ours. */
#define IA_SET 0x978AC0u
#define IA_MGR 0x3326D68u
static const char kIaPin[] = "40 53 41 54 41 57 48 83 EC 20 3B 15 50 B1 B0 02 45 0F B6 F9 48 8B 1D 8D E2 9A 02 45 8B E0";
typedef void (*IaSetFn)(uintptr_t unused, uint32_t entity, uint32_t type, uint8_t enable);
static IaSetFn IaSet;   /* the game's, unless a test puts its own here */
static int g_iaChecked, g_iaOff, g_iaLines;
static int IaFits(void)
{
    if (g_iaChecked) return !g_iaOff;
    if (!g_game) return 0;
    g_iaChecked = 1;
    const char* why = NULL;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || hf->code_matches == NULL || hf->build_id == NULL) why = "this HellForge cannot compare game code";
    else if (strcmp(hf->build_id(), LF_BUILD) != 0) why = "the game build is not " LF_BUILD;
    else if (!hf->code_matches(g_game + IA_SET, kIaPin)) why = "the game's interaction switch (game.dll+0x978AC0) is not the code read on 2026-11-21";
    if (why) { g_iaOff = 1; Log("burnt pack lock: OFF for this session: %s (a burnt pack can still be picked up)", why); return 0; }
    if (!IaSet) IaSet = (IaSetFn)(g_game + IA_SET);
    return 1;
}
static int IaFind(uint32_t entity, uintptr_t* record, uintptr_t* state)
{
    uintptr_t m, buckets, records, states;
    if (!Ptr(g_game + IA_MGR, &m) || !Ptr(m + 0x14050, &buckets) || !Ptr(m + 0x14070, &records) || !Ptr(m + 0x14078, &states)) return 0;
    uint32_t cap = U32(m + 0x14058, 0), empty = U32(m + 0x1405C, 0), mult = U32(m + 0x14060, 0);
    if (cap == 0 || (cap & (cap - 1)) != 0 || cap > (1u << 20)) return 0;
    for (uint32_t i = 0, start = entity * mult; i < cap; i++)
    {
        uint32_t b[2];
        if (!Rd(buckets + (uintptr_t)((start + i) & (cap - 1)) * 8, b, 8)) return 0;
        if (b[0] == entity)
        {
            if (b[1] >= 0x100000u) return 0;
            *record = records + (uintptr_t)b[1] * 0x370; *state = states + (uintptr_t)b[1] * 16;
            return 1;
        }
        if (b[0] == empty) return 0;
    }
    return 0;
}
static void BurntLock(void)
{
    if (!g_burntPack || !g_set.over_lock || (g_worn && g_packEntity == g_burntPack) || !IaFits()) return;
    uintptr_t record, state;
    uint32_t mask, after, count, done[32];
    int n = 0;
    char types[128] = "";
    size_t used = 0;
    if (!IaFind(g_burntPack, &record, &state) || !Rd(state, &mask, 4) || mask == 0) return;
    count = U32(record + 0x340, 0);
    if (count > 32) count = 32;
    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t type;
        int seen = 0;
        if (!(mask & (1u << i)) || !Rd(record + 0x44 + (uintptr_t)i * 0x68, &type, 4)) continue;
        for (int k = 0; k < n; k++) seen |= done[k] == type;
        if (seen) continue;
        done[n++] = type;
        IaSet(0, g_burntPack, type, 0);
        if (used + 16 < sizeof types) used += (size_t)snprintf(types + used, sizeof types - used, n > 1 ? ", %u" : "%u", type);
    }
    after = mask; Rd(state, &after, 4);
    if (g_iaLines >= 6) return;
    g_iaLines++;
    if (after == 0) Log("the burnt pack can't be picked up any more (entity %u: interaction types %s switched off)", g_burntPack, types);
    else Log("the burnt pack (entity %u): interaction types %s switched off, but the state is still %08x (was %08x, %u slots)", g_burntPack, types, after, mask, count);
}

/* ---- 0.0.39: the attribute reader, logging only ------------------------------------------------------------------------ */
/* game.dll 0x11D9DF0(ecx entity, edx key, r8d 3) returns the kit's bonus record for the key, or NULL (RESEARCH-2026-11-21.md
 * parts 2 and 3: recoil 0x68B3DC, melee 0x7D26BF, move speed 0x9CABCC ask it). The detour hands back the game's answer
 * unchanged and only counts which keys are asked for your Helldiver. One play says which bonuses a later build can give. */
#define ATTR_READER 0x11D9DF0u
static const char kAttrPin[] = "48 89 5C 24 10 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 83 EC 20 33 FF 45 8B E0 3B 0D";
typedef void* (*AttrFn)(uint32_t entity, uint32_t key, uint32_t mode);
static AttrFn g_attrOriginal;
static ExoAttr g_attr[EXO_ATTR_SLOTS];
static volatile uint32_t g_attrWho;   /* your Helldiver, or 0 */
static volatile int g_attrCtx;        /* 0 pack off, 1 worn, 2 boost on */
static int g_attrTried, g_attrLines;
static double g_attrNext;
/* 0.0.47: route 2's answers, one record a key, as the game's own are laid out: +0 the key, +4 the op (2: multiply), +8 the value.
 * The game may read them from any thread: the value is stored whole (one 32-bit store). */
typedef struct KitRecord { uint32_t key, op, value_bits; uint32_t rest[13]; } KitRecord;
static KitRecord g_kitJog = {EXO_KEY_JOG, 2, 0, {0}}, g_kitSprint = {EXO_KEY_SPRINT, 2, 0, {0}};
static void* AttrDetour(uint32_t entity, uint32_t key, uint32_t mode)
{
    void* answer = g_attrOriginal(entity, key, mode);
    uint32_t who = g_attrWho;
    if (who == 0 || entity != who) return answer;
    if (g_set.attr_log) ExoAttrCount(g_attr, key, g_attrCtx, answer);
    if (key == EXO_KEY_JOG || key == EXO_KEY_SPRINT)   /* 0.0.47: route 2 */
    {
        int jog = key == EXO_KEY_JOG;
        float factor = jog ? g_kitJogF : g_kitSprintF, value;
        uint32_t op, bits;
        if (!ExoSpeedBonus(answer, factor, &op, &value)) return answer;
        KitRecord* r = jog ? &g_kitJog : &g_kitSprint;
        memcpy(&bits, &value, 4);
        __atomic_store_n(&r->value_bits, bits, __ATOMIC_RELAXED);
        InterlockedIncrement(jog ? &g_kitJogN : &g_kitSprintN);
        return r;
    }
    return answer;
}
static void AttrHook(void)
{
    if (g_attrTried || !(g_set.attr_log || g_set.route == 2) || !g_game || !hf->hook || hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || !hf->code_matches) return;
    g_attrTried = 1;
    if (!hf->code_matches(g_game + ATTR_READER, kAttrPin)) { Log("attr: the attribute reader is not the code read (game.dll+0x%X): nothing hooked", ATTR_READER); return; }
    if (hf->hook(g_mod, g_game + ATTR_READER, (void*)AttrDetour, (void**)&g_attrOriginal) != 0) { Log("attr: the hook was refused: %s", hf->last_log(g_mod)); return; }
    g_kitHooked = 1;   /* 0.0.47 */
    if (g_set.route == 2) Log("attr: the attribute reader is hooked (route 2: it answers your jog and sprint keys while the boost is on%s)", g_set.attr_log ? "; and it logs" : "");
    else Log("attr: the attribute reader is hooked (logging only: it changes nothing; route 2 would answer your jog and sprint keys)");
}
/* ---- 0.0.87: no slows on you while the exoskeleton is on -------------------------------------------------------------------
 * Read in game.dll 25480438: 0x699E40 ApplyStatus(rcx the status manager [game+0x3326620], edx the entity, r8d the status id,
 * r9d, then on the stack a float amount, a u32 (the entity whose kit bonuses it asks: the same entity) and a pointer) puts one status on one entity; 31 callers (the queue, the
 * terrain, hits). For your Helldiver only, a slowing status (ExoSlowBlocked: slow_guard / slow_when) is not passed on, so the
 * game never adds it; a slow already on you runs out by itself (0.1 .. 4 s). Everyone else, enemies included, as the game. */
#define STATUS_APPLY 0x699E40u
static const char kStatusPin[] = "40 55 53 57 41 55 41 57 48 8D 6C 24 D0 48 81 EC 30 01 00 00 48 8B 05";
typedef void (*StatusFn)(uintptr_t mgr, uint32_t entity, uint32_t status, uint32_t a4, float amount, uint32_t a6, uintptr_t a7);
static StatusFn g_statusOriginal;
static int g_statusTried, g_statusHooked, g_slowLines;
static volatile LONG g_slowN[72];
static LONG g_slowSaid[72];
static void StatusDetour(uintptr_t mgr, uint32_t entity, uint32_t status, uint32_t a4, float amount, uint32_t a6, uintptr_t a7)
{
    uint32_t who = g_attrWho;
    if (who && entity == who && status == HF_STATUS_FIRE) InterlockedIncrement(&g_netFireOnYou);   /* 1.0.6: counted only, for the co-op log */
    if (who && entity == who && ExoSlowBlocked(g_set.slow_guard, g_set.slow_when, g_attrCtx, status))
    {
        InterlockedIncrement(&g_slowN[status < 72u ? status : 0u]);
        return;
    }
    FireSeen fire;
    int seen = who && entity == who && status == HF_STATUS_FIRE && FireBefore(&fire, who, a4, amount, a6, a7, (uintptr_t)__builtin_return_address(0));   /* 1.0.9: read only */
    g_statusOriginal(mgr, entity, status, a4, amount, a6, a7);
    if (seen) FireDone(&fire, who);
}
static void StatusHook(void)
{
    if (g_statusTried || !g_game || !hf->hook || hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || !hf->code_matches) return;
    g_statusTried = 1;
    if (!hf->code_matches(g_game + STATUS_APPLY, kStatusPin)) { Log("slow guard: the status code is not the code read (game.dll+0x%X): slows stay as the game has them", STATUS_APPLY); return; }
    if (hf->hook(g_mod, g_game + STATUS_APPLY, (void*)StatusDetour, (void**)&g_statusOriginal) != 0) { Log("slow guard: the hook was refused: %s", hf->last_log(g_mod)); return; }
    g_statusHooked = 1;
    Log("slow guard: the game's status code is hooked: slows (slow_guard %d) are refused on your Helldiver %s", g_set.slow_guard,
        g_set.slow_when == 2 ? "whenever the pack is worn" : "while the exoskeleton is on");
}
/* the game thread: what the guard refused since the last word, by status */
static void StatusReport(void)
{
    if (!g_statusHooked || g_slowLines >= 200) return;
    char buf[256]; int n = 0, any = 0;
    for (int i = 0; i < 72 && n < (int)sizeof buf - 24; i++)
    {
        LONG now = g_slowN[i];
        if (now == g_slowSaid[i]) continue;
        n += snprintf(buf + n, sizeof buf - (size_t)n, "%s%d x%ld", any ? ", " : "", i, (long)(now - g_slowSaid[i]));
        g_slowSaid[i] = now; any = 1;
    }
    if (any) { g_slowLines++; Log("slow guard: refused on you: %s (status x times; 8 Slowed, 10 Acid Splash, 15 Sand, 16 Mud, 17 Snow, 19 Thornbush, 21 Barbwire, 22/23 bushes, 53 Sandstorm, 54 Blizzard, 67 FlamerSlowed)", buf); }
}
/* ---- 0.0.62: the boost while aiming, walking, crouched: the locomotion update, after it ran ----------------------------
 * The user (11-24): "speed boost not activating all the time when aiming". Read in game.dll 25480438 (RE agent, checked
 * here): 0x9C94C0 LocomotionUpdate(rcx manager [game+0x3326CF8], edx index, r8b flag) works out one Helldiver's speed this
 * frame. Its record: [mgr+0x50] + index*0xA0; who: [[mgr+0x38] + index*8] + 8 (the entity it asks the bonus lookup for).
 * At 0x9CAB88 it sets +0x48 (the final speed) = +0x70 (the band's speed) and +0x4C = 1.0; only when the band's row has a
 * bonus key (jog, sprint) does it ask the lookup and multiply: route 2's answer. The aim, walk and crouched bands have no
 * key (no other key ever asked for you comes from a row), so route 2 never reached them, and the shared Avatar fields 0.0.29
 * set apply only at the next respawn (HellForge's own word) and to every Helldiver. Now: after the update, for your
 * Helldiver only, a band the lookup did not multiply (+0x4C still 1.0) is multiplied by aim_speed, as route 2 leaves the
 * jog. Same frame, nothing shared. Early-out frames ([rec+0x08] == -1) recompute nothing and are left alone.
 * 1.0.7: letting go of a sprint gave a short push (the play of 12-27: 9.68 -> 10.54 m/s in one frame, the animation told
 * 17.43). Read in game.dll 25480438: +0x4C is what moves you, its one reader (0x9C8392) makes your velocity = the base
 * speed, smoothed x [rec+0x4C]; +0x48 only reaches the animation. With no speed row +0x70 is that velocity's length, so
 * it carries last frame's +0x4C already. Leaving a sprint (x1.5, x1.65 with the kit) the band has no key at once while the
 * base still blends down from the sprint's: aim_speed's x1.8 on it was faster than the sprint. Now the speed asked (the
 * band without last frame's +0x4C, x aim_speed) is never more than the boosted sprint or the speed you came in with. A walk,
 * aim or crouch is far below both and keeps its whole aim_speed. */
#define LOCO_UPDATE 0x9C94C0u
static const char kLocoPin[] = "4C 8B DC 55 41 56 41 57 49 8D AB 88 FE FF FF 48 81 EC 60 02 00 00";
typedef void (*LocoFn)(uintptr_t mgr, uint32_t index, uint32_t flag);
static LocoFn g_locoOriginal;
static int g_locoTried;
static volatile LONG g_locoN;               /* frames boosted */
static volatile int32_t g_locoSet;          /* the last boosted frame: [rec+0x08] (the locomotion set), the band speed, the speed made */
static volatile float g_locoBand, g_locoOut, g_locoMul;
static int32_t g_locoSaidSet = -2; static float g_locoSaidBand = -1.0f; static int g_locoLines;
/* Your Helldiver's record at this index while the boost is on; NULL: another's, or no boost. */
static uint8_t* LocoMine(uintptr_t mgr, uint32_t index)
{
    uint32_t who = g_attrWho;
    if (!(g_locoF > 1.0001f) || !who || !mgr) return NULL;
    uintptr_t handles = *(volatile uintptr_t*)(mgr + 0x38), recs = *(volatile uintptr_t*)(mgr + 0x50);
    if (!handles || !recs) return NULL;
    uintptr_t h = *(volatile uintptr_t*)(handles + (uintptr_t)index * 8u);
    if (!h || *(volatile uint32_t*)(h + 8u) != who) return NULL;
    return (uint8_t*)(recs + (uintptr_t)index * 0xA0u);
}
static void LocoDetour(uintptr_t mgr, uint32_t index, uint32_t flag)
{
    uint8_t* rec = LocoMine(mgr, index);
    float last = rec ? *(volatile float*)(rec + 0x4C) : 0.0f;   /* 1.0.7: what your speed of now was multiplied by */
    g_locoOriginal(mgr, index, flag);
    float f = g_locoF, top = g_locoTop;
    rec = LocoMine(mgr, index);
    if (!rec || !(f > 1.0001f)) return;
    int32_t set = *(volatile int32_t*)(rec + 0x08);
    if (set == -1) return;
    float* sp = (float*)(rec + 0x48);
    float* mu = (float*)(rec + 0x4C);
    float speed = *sp, band = *(volatile float*)(rec + 0x70);
    if (*mu != 1.0f || !(speed > 0.0f) || !(speed < 50.0f)) return;   /* the lookup multiplied it (route 2's jog / sprint, a kit) */
    float mul = f, out = speed * f;
    if (!(last > 0.5f && last < 5.0f)) last = 1.0f;
    if (speed > top) top = speed;   /* 1.0.7: the boosted sprint, or the speed you came in with */
    if (speed / last * f > top) mul = top * last / speed;
    if (out > top) out = top;
    *sp = out; *mu = mul;
    g_locoSet = set; g_locoBand = band; g_locoOut = out; g_locoMul = mul;
    InterlockedIncrement(&g_locoN);
}
static void LocoHook(void)
{
    if (g_locoTried || !g_set.aim_hook || g_set.route != 2 || !g_game || !hf->hook || hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || !hf->code_matches) return;
    g_locoTried = 1;
    if (!hf->code_matches(g_game + LOCO_UPDATE, kLocoPin)) { Log("aim boost: the locomotion update is not the code read (game.dll+0x%X): aiming / walking go through the shared fields, as before", LOCO_UPDATE); return; }
    if (hf->hook(g_mod, g_game + LOCO_UPDATE, (void*)LocoDetour, (void**)&g_locoOriginal) != 0) { Log("aim boost: the hook was refused: %s", hf->last_log(g_mod)); return; }
    g_locoHooked = 1;
    Log("aim boost: the locomotion update is hooked: while the boost is on, your Helldiver's aim / walk / crouched bands get aim_speed the same frame (yours only)");
}
/* the game thread: what the hook did, when it changes (the set and band speed boosted) */
static void LocoReport(void)
{
    int32_t set = g_locoSet;
    float band = g_locoBand;
    if (!g_locoN || g_locoLines >= 40 || (set == g_locoSaidSet && fabsf(band - g_locoSaidBand) < 0.05f)) return;
    g_locoSaidSet = set; g_locoSaidBand = band; g_locoLines++;
    Log("aim boost: set %d, band %.2f m/s -> %.2f m/s (what the animation is told; you move at x%.2f; %ld frame(s) boosted so far)", (int)set, (double)band, (double)g_locoOut, (double)g_locoMul, (long)g_locoN);
}

/* ---- 0.0.71: the landing-smoke hunt: the game's named effects on your Helldiver and our pack -------------------------
 * The user (11-24, 0.0.69): "smoke before landing still isnt fixed" ("yes, it needs to be fixed"). Ruled out: our slam's
 * dust (slam_drop 0 kept it), the brake ability (2061, skipped since 0.0.58), the launch's jet effects (ability 2062
 * stops them 0.5 s after the launch, 2.5 s before the ground). Read in game.dll 25480438: abilities start effects BY NAME
 * on an entity: 0x8AB570 start(rcx manager [game+0x3326570], edx entity, r8d name32, r9d, stack: a dword, two pointers)
 * (ability 2055 at 0x110DF30 via 0x11BF070: D89F5D3C, 85EB23B9) and 0x8ABB20 (rcx manager, edx entity, r8d name32,
 * r9d, [rsp+20] dword, [rsp+28] byte: 46 callers, 1544 calls; 2062 calls it with all zeros: the stop, we think). Both
 * returns are thrown away by the callers read. Here: every call on your Helldiver or our pack is logged (fx_log), with
 * the flight's time; a name in fx_block is never STARTED (0x8AB570) on those two (a stop is never blocked). Effects the
 * engine makes by resource (a surface's dust) do not pass here: if the smoke is one, no line names it. */
#define FX_START 0x8AB570u
#define FX_SWITCH 0x8ABB20u
static const char kFxStartPin[] = "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 54 41 55 41 56 41 57 48 8D 6C 24 F0 48 81 EC 10 01 00 00";
static const char kFxSwitchPin[] = "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 41 56 41 57 48 83 EC 40 33 ED 41 8B F1";
typedef uintptr_t (*FxFn)(uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t a4, uintptr_t a5, uintptr_t a6, uintptr_t a7, uintptr_t a8, uintptr_t a9, uintptr_t a10);
static FxFn g_fxStart, g_fxSwitch;
static int g_fxTried, g_fxLines;
static volatile uint32_t g_fxPack;   /* our pack's entity, for the hooks */
#define FX_RING 256
typedef struct { double t; uintptr_t from; uint32_t name, who, arg4, arg5, arg6, ent; uint8_t kind, air, blocked, done; } FxEvent;   /* kind 1 start, 2 switch; who 1 you, 2 the pack */
static FxEvent g_fxRing[FX_RING];
static char g_fxOther[40];   /* 0.0.78 */
static volatile LONG g_fxHead; static LONG g_fxTail;
static void FxNote(int kind, uint32_t entity, uint32_t name, uintptr_t a4, uintptr_t a5, uintptr_t a6, uintptr_t from, int blocked)
{
    uint32_t you = g_attrWho, pack = g_fxPack;
    int who = entity && entity == you ? 1 : entity && entity == pack ? 2 : 0;
    /* 0.0.78 (the user, 11-25: the landing smoke "still smoking" at 7 m/s, with the game's landing hit gone): any entity's
     * named effect from 1 s after our launch through 0.6 s after the landing is logged too (who 3), to find who makes it */
    if (!who && g_set.fx_log >= 2)
    {
        double up = g_elapsed - g_lastLaunchAt, down = g_elapsed - g_landedAt;
        if ((g_air && up > 1.0 && up < 15.0) || (down >= 0.0 && down < 0.6 && up < 15.0)) who = 3;
    }
    if (!who || !g_set.fx_log) return;
    LONG at = InterlockedIncrement(&g_fxHead) - 1;
    FxEvent* e = &g_fxRing[at % FX_RING];
    e->done = 0; e->t = g_elapsed; e->name = name; e->who = (uint32_t)who; e->arg4 = (uint32_t)a4; e->arg5 = (uint32_t)a5; e->arg6 = (uint32_t)(a6 & 0xFF); e->from = from; e->ent = entity;
    e->kind = (uint8_t)kind; e->air = (uint8_t)g_air; e->blocked = (uint8_t)blocked;
    __atomic_store_n(&e->done, 1, __ATOMIC_RELEASE);
}
static int FxBlocked(uint32_t entity, uint32_t name)
{
    if (!entity || (entity != g_attrWho && entity != g_fxPack)) return 0;
    for (int i = 0; i < g_set.fx_blocks && i < 8; i++) if (g_set.fx_block[i] == name) return 1;
    return 0;
}
static uintptr_t FxStartDetour(uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t a4, uintptr_t a5, uintptr_t a6, uintptr_t a7, uintptr_t a8, uintptr_t a9, uintptr_t a10)
{
    int blocked = FxBlocked((uint32_t)a2, (uint32_t)a3);
    FxNote(1, (uint32_t)a2, (uint32_t)a3, a4, a5, a6, (uintptr_t)__builtin_return_address(0), blocked);
    if (blocked) return 0;
    return g_fxStart(a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
}
static uintptr_t FxSwitchDetour(uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t a4, uintptr_t a5, uintptr_t a6, uintptr_t a7, uintptr_t a8, uintptr_t a9, uintptr_t a10)
{
    /* 0.0.72: the 0.0.71 play's log: at every touchdown, with the landing sound, the game switches our pack's two jet
     * effects again (D89F5D3C, 85EB23B9), 2.9 s after the launch and 2.4 s after ability 2062 switched them off: no other
     * named effect anywhere near the ground. That second switch, on our pack only, more than 1 s after its launch, is
     * skipped. A stop they no longer need, or the smoke: either way nothing is left running. */
    uint32_t ent = (uint32_t)a2, nm = (uint32_t)a3;
    int skip = g_set.fx_land && ent && (nm == 0xD89F5D3Cu || nm == 0x85EB23B9u) &&
        (ent == g_fxPack ? g_elapsed - g_lastLaunchAt > 1.0 : NetTouchdown(ent));   /* 1.0.8: a teammate's too */
    FxNote(2, ent, nm, a4, a5, a6, (uintptr_t)__builtin_return_address(0), skip);
    if (skip) return 0;
    return g_fxSwitch(a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);
}
static void FxHook(void)
{
    if (g_fxTried || !g_game || !hf->hook || hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || !hf->code_matches) return;
    g_fxTried = 1;
    int a = hf->code_matches(g_game + FX_START, kFxStartPin), b = hf->code_matches(g_game + FX_SWITCH, kFxSwitchPin);
    if (a && hf->hook(g_mod, g_game + FX_START, (void*)FxStartDetour, (void**)&g_fxStart) != 0) { Log("fx: the effect-start hook was refused: %s", hf->last_log(g_mod)); a = 0; }
    if (b && hf->hook(g_mod, g_game + FX_SWITCH, (void*)FxSwitchDetour, (void**)&g_fxSwitch) != 0) { Log("fx: the effect-switch hook was refused: %s", hf->last_log(g_mod)); b = 0; }
    Log("fx: named effects on your Helldiver and our pack: start (game.dll+0x%X) %s, switch (+0x%X) %s; fx_log %d, %d name(s) blocked",
        FX_START, a ? "hooked" : "NOT the code read, left alone", FX_SWITCH, b ? "hooked" : "NOT the code read, left alone", g_set.fx_log, g_set.fx_blocks);
}
/* the game thread: what the hooks saw, timed against the last launch and landing */
static void FxReport(void)
{
    g_fxPack = g_packEntity;
    LONG head = g_fxHead;
    if (head - g_fxTail > FX_RING) g_fxTail = head - FX_RING;
    while (g_fxTail < head)
    {
        FxEvent* e = &g_fxRing[g_fxTail % FX_RING];
        if (!__atomic_load_n(&e->done, __ATOMIC_ACQUIRE)) break;
        g_fxTail++;
        if (g_fxLines >= 500) continue;
        g_fxLines++;
        double sinceUp = e->t - g_lastLaunchAt, sinceDown = e->t - g_landedAt;
        Log("fx: %s %08X on %s (%u, %u, %u; from game.dll+0x%llX)%s: %s, %.2f s after the last launch, %.2f s after the last landing", e->kind == 1 ? "START" : "switch", e->name,
            e->who == 1 ? "you" : e->who == 2 ? "the pack" : (g_fxOther[0] = 0, snprintf(g_fxOther, sizeof g_fxOther, "entity %u (not yours)", e->ent), g_fxOther), e->arg4, e->arg5, e->arg6, (unsigned long long)(e->from > g_game ? e->from - g_game : 0),
            e->blocked ? (e->kind == 1 ? " BLOCKED (fx_block)" : " SKIPPED (fx_land: the touchdown smoke)") : "", e->air ? "in the air" : "on the ground",
            sinceUp < 0 || sinceUp > 600 ? -1.0 : sinceUp, sinceDown < 0 || sinceDown > 600 ? -1.0 : sinceDown);
    }
}
/* Every key asked for you since the last report, with its totals. */
static void AttrReport(const char* when)
{
    int said = 0;
    for (int i = 0; i < EXO_ATTR_SLOTS && g_attrLines < 600; i++)
    {
        ExoAttr* a = &g_attr[i];
        uint32_t key = __atomic_load_n(&a->key, __ATOMIC_ACQUIRE);
        if (key == 0) continue;
        int32_t n0 = __atomic_load_n(&a->asked[0], __ATOMIC_RELAXED), n1 = __atomic_load_n(&a->asked[1], __ATOMIC_RELAXED), n2 = __atomic_load_n(&a->asked[2], __ATOMIC_RELAXED);
        int32_t total = n0 + n1 + n2;
        if (total == a->told) continue;
        a->told = total;
        const char* name = ExoAttrName(key);
        char kit[48];
        if (__atomic_load_n(&a->found, __ATOMIC_RELAXED) > 0) snprintf(kit, sizeof kit, "op %u value %.2f", a->op, (double)a->value); else snprintf(kit, sizeof kit, "no record");
        if (!said++) { g_attrLines++; Log("attr: keys the game asked for you (%s):", when); }
        g_attrLines++;
        Log("attr: %08x (%s) asked %d: pack off %d, worn %d, boost on %d; the kit: %s", key, name[0] ? name : "not cracked", (int)total, (int)n0, (int)n1, (int)n2, kit);
    }
}

/* ---- 0.0.43: who asks for the pack's encyclopedia record (logging only) ------------------------------------------------ */
/* 0.0.42's play: the pack's own record carried the EXO-K icon all session, yet the HUD and the ground showed the Jump
 * Pack's. 0x4F8A50(resource) is the game's lookup of an entity's encyclopedia record (67 callers; the icon lookup
 * 0x1827690 has no static callers). The detour hands back the game's answer unchanged and counts, by caller, the asks for
 * our pack and for the Jump Pack, worn or not: the next play says which code draws the HUD icon and with which entity. */
#define INFO_LOOKUP 0x4F8A50u
static const char kInfoPin[] = "48 85 C9 74 71 48 8B 05 3C 35 F7 02 44 8B C1 4C 8B 90 D8 26 F1 00";
typedef uintptr_t (*InfoFn)(uint64_t resource);
static InfoFn g_infoOriginal;
#define ICON_ASK_SLOTS 48
static int64_t g_iconAskKey[ICON_ASK_SLOTS];   /* (who | worn << 2) << 32 | caller rva (0xFFFFFFFF outside game.dll); 0 free */
static int32_t g_iconAskCount[ICON_ASK_SLOTS], g_iconAskTold[ICON_ASK_SLOTS];
static uint64_t g_iconAskOurs, g_iconAskJump;
static int g_iconAskTried, g_iconAskLines;
static void IconAskCount(int64_t key)
{
    for (int i = 0; i < ICON_ASK_SLOTS; i++)
    {
        int64_t k = __atomic_load_n(&g_iconAskKey[i], __ATOMIC_ACQUIRE);
        if (k == 0)
        {
            int64_t want = 0;
            if (!__atomic_compare_exchange_n(&g_iconAskKey[i], &want, key, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) k = want; else k = key;
        }
        if (k == key) { __atomic_fetch_add(&g_iconAskCount[i], 1, __ATOMIC_RELAXED); return; }
    }
}
static uintptr_t InfoDetour(uint64_t resource)
{
    if (resource != 0 && (resource == g_iconAskOurs || resource == g_iconAskJump))
    {
        uintptr_t from = (uintptr_t)__builtin_return_address(0);
        uint32_t rva = g_game && from > g_game && from - g_game < 0x10000000u ? (uint32_t)(from - g_game) : 0xFFFFFFFFu;
        int64_t who = (resource == g_iconAskOurs ? 1 : 2) | (g_worn ? 4 : 0);
        IconAskCount((who << 32) | rva);
    }
    return g_infoOriginal(resource);
}
static void IconAskHook(void)
{
    if (g_iconAskTried || !g_set.icon_log || !g_game || !g_pack || !hf->hook || hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || !hf->code_matches) return;
    g_iconAskTried = 1;
    g_iconAskOurs = g_pack; g_iconAskJump = HF_ENTITY_LIFT850_JUMP_PACK;
    if (!hf->code_matches(g_game + INFO_LOOKUP, kInfoPin)) { Log("icon asks: the encyclopedia lookup is not the code read (game.dll+0x%X): nothing hooked", INFO_LOOKUP); return; }
    if (hf->hook(g_mod, g_game + INFO_LOOKUP, (void*)InfoDetour, (void**)&g_infoOriginal) != 0) { Log("icon asks: the hook was refused: %s", hf->last_log(g_mod)); return; }
    Log("icon asks: the encyclopedia lookup is hooked (logging only: it changes nothing)");
}
static void IconAskReport(const char* when)
{
    for (int i = 0; i < ICON_ASK_SLOTS && g_iconAskLines < 300; i++)
    {
        int64_t key = __atomic_load_n(&g_iconAskKey[i], __ATOMIC_ACQUIRE);
        int32_t n = __atomic_load_n(&g_iconAskCount[i], __ATOMIC_RELAXED);
        if (key == 0 || n == g_iconAskTold[i]) continue;
        g_iconAskTold[i] = n; g_iconAskLines++;
        uint32_t who = (uint32_t)(key >> 32), rva = (uint32_t)key;
        char from[40];
        if (rva == 0xFFFFFFFFu) snprintf(from, sizeof from, "from outside game.dll"); else snprintf(from, sizeof from, "from game.dll+0x%X", rva);
        Log("icon asks (%s): %s, %s, %s: %d", when, (who & 3) == 1 ? "our pack" : "the Jump Pack", (who & 4) ? "worn" : "off your back", from, (int)n);
    }
}

/* ---- 0.0.44: who loads the Jump Pack's icon (logging only) ------------------------------------------------------------- */
/* 0.0.43's play: no code that reads the pack's encyclopedia record reads its icon; the HUD takes the icon elsewhere. Every
 * icon draw read so far ends in one of two engine calls with the icon's 64-bit id in rcx: material by id
 * ([[game+0x3326308]+0x28]+0xD8, rdx 0x3AA8B87E; 0x18B1AFE, 0x18277FF) and texture size ([[game+0x3326308]+0xD0]+0x338;
 * 0x18B1BAC, 0x1827841). Both are hooked where the table points (inside helldivers2.exe or game.dll only); the detours hand
 * every call through unchanged and count, by caller, the calls for the Jump Pack's icon 16B157CC1F15AF35 and the EXO-K's.
 * The caller of the Jump Pack's icon while you wear the EXO-K is the HUD code to change. */
#define ICON_JUMP 0x16B157CC1F15AF35ull
typedef uintptr_t (*EngFn)(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d);
static EngFn g_engGet, g_engSize;
static uintptr_t g_exe; static size_t g_exeSize;
static int g_iconLoadTried, g_iconLoadLines;
static double g_iconLoadNext;
#define ICON_LOAD_SLOTS 64
static int64_t g_iconLoadKey[ICON_LOAD_SLOTS];   /* (who | worn << 2 | exe << 3 | size << 4) << 32 | caller rva; 0 free */
static int32_t g_iconLoadCount[ICON_LOAD_SLOTS], g_iconLoadTold[ICON_LOAD_SLOTS];
static void IconLoadCount(uint64_t id, int size, uintptr_t from)
{
    uint64_t ours = g_iconWant ? g_iconWant : ExoMurmur64(EXO_ICON, strlen(EXO_ICON));
    if (id != ICON_JUMP && id != ours) return;
    int64_t who = (id == ours ? 1 : 2) | (g_worn ? 4 : 0) | (size ? 16 : 0);
    uint32_t rva = 0xFFFFFFFFu;
    if (g_game && from > g_game && from - g_game < 0x10000000u) rva = (uint32_t)(from - g_game);
    else if (g_exe && from > g_exe && from - g_exe < g_exeSize) { rva = (uint32_t)(from - g_exe); who |= 8; }
    int64_t key = (who << 32) | rva;
    for (int i = 0; i < ICON_LOAD_SLOTS; i++)
    {
        int64_t k = __atomic_load_n(&g_iconLoadKey[i], __ATOMIC_ACQUIRE);
        if (k == 0) { int64_t want = 0; k = __atomic_compare_exchange_n(&g_iconLoadKey[i], &want, key, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE) ? key : want; }
        if (k == key) { __atomic_fetch_add(&g_iconLoadCount[i], 1, __ATOMIC_RELAXED); return; }
    }
}
static uintptr_t EngGetDetour(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    IconLoadCount((uint64_t)a, 0, (uintptr_t)__builtin_return_address(0));
    return g_engGet(a, b, c, d);
}
static uintptr_t EngSizeDetour(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    IconLoadCount((uint64_t)a, 1, (uintptr_t)__builtin_return_address(0));
    return g_engSize(a, b, c, d);
}
static int InCode(uintptr_t p) { return (g_exe && p > g_exe && p - g_exe < g_exeSize) || (g_game && p > g_game && p - g_game < 0x10000000u); }
static void IconLoadHook(void)
{
    if (g_iconLoadTried || !g_set.icon_log || !g_game || !hf->hook || g_elapsed < g_iconLoadNext) return;
    if (!g_exe) g_exe = hf->module_base("helldivers2.exe", &g_exeSize);
    uintptr_t engine, mat, tex, get = 0, size = 0;
    if (!Ptr(g_game + 0x3326308u, &engine) || !Ptr(engine + 0x28, &mat) || !Ptr(engine + 0xD0, &tex) || !Ptr(mat + 0xD8, &get) || !Ptr(tex + 0x338, &size))
    { g_iconLoadNext = g_elapsed + 5.0; return; }   /* the engine's tables are not up yet */
    g_iconLoadTried = 1;
    if (!InCode(get) || !InCode(size)) { Log("icon loads: the engine's icon calls are not where expected (%p, %p): nothing hooked", (void*)get, (void*)size); return; }
    if (hf->hook(g_mod, get, (void*)EngGetDetour, (void**)&g_engGet) != 0) { Log("icon loads: the material call's hook was refused: %s", hf->last_log(g_mod)); return; }
    if (hf->hook(g_mod, size, (void*)EngSizeDetour, (void**)&g_engSize) != 0) Log("icon loads: the texture size call's hook was refused: %s", hf->last_log(g_mod));
    Log("icon loads: the engine's icon calls are hooked (helldivers2.exe+0x%llX, +0x%llX; logging only: they change nothing)",
        (unsigned long long)(get - g_exe), (unsigned long long)(size - g_exe));
}
static void IconLoadReport(const char* when)
{
    for (int i = 0; i < ICON_LOAD_SLOTS && g_iconLoadLines < 300; i++)
    {
        int64_t key = __atomic_load_n(&g_iconLoadKey[i], __ATOMIC_ACQUIRE);
        int32_t n = __atomic_load_n(&g_iconLoadCount[i], __ATOMIC_RELAXED);
        if (key == 0 || n == g_iconLoadTold[i]) continue;
        g_iconLoadTold[i] = n; g_iconLoadLines++;
        uint32_t who = (uint32_t)(key >> 32), rva = (uint32_t)key;
        char from[48];
        if (rva == 0xFFFFFFFFu) snprintf(from, sizeof from, "from outside the game");
        else if (who & 8) snprintf(from, sizeof from, "from the game itself (helldivers2.exe+0x%X)", rva);
        else snprintf(from, sizeof from, "from game.dll+0x%X", rva);
        Log("icon loads (%s): %s, %s, %s, %s: %d", when, (who & 3) == 1 ? "the EXO-K icon" : "the Jump Pack's icon", (who & 16) ? "size" : "material",
            (who & 4) ? "worn" : "off your back", from, (int)n);
    }
}

/* ---- 0.0.48: the icon of the pack lying on the ground --------------------------------------------------------------- */
/* The 11-24 play: the ground still showed the Jump Pack's icon although the pack's encyclopedia record (IconFix) held the
 * EXO-K's, and no engine icon call loaded the Jump Pack's icon for it (0.0.44's logging). HellForge's reference names a
 * field for it: EquipmentComponentData +0x98 drop_icon, "the HUD icon of a dropped one". The pack owns all its records
 * (own_all), so its copy is written; only when it holds exactly the Jump Pack's icon id (ICON_JUMP, the id IconFix saw in
 * the encyclopedia record), which says it is the same kind of id as the stratagem icon written over it. Anything else is
 * logged and left alone. Before any pack spawns (ENTITIES_READY); hud_icon = 0 leaves it stock. */
static void GroundIcon(HfMod* mod)
{
    HfEquipment* eq = hf_record(mod, g_pack, HfEquipment);
    uint32_t stride = 0;
    uintptr_t jump = hf->component_record ? hf->component_record("EquipmentComponentData", HF_ENTITY_LIFT850_JUMP_PACK, &stride) : 0;
    uint64_t jumpIcon = 0, want = ExoMurmur64(EXO_ICON, strlen(EXO_ICON));
    char base[48] = "unread";
    if (jump && stride >= sizeof(HfEquipment) && Rd(jump + offsetof(HfEquipment, drop_icon), &jumpIcon, 8)) snprintf(base, sizeof base, "%016llx", (unsigned long long)jumpIcon);
    if (!g_set.hud_icon) { hf->log(mod, "ground icon: hud_icon = 0, the pack's drop icon stays stock"); return; }
    if (eq == NULL) { hf->log(mod, "ground icon: the pack has no equipment record of its own (%s): the ground keeps the Jump Pack's icon", hf->last_log(mod)); return; }
    uint64_t was = eq->drop_icon;
    if (was == want) { hf->log(mod, "ground icon: the pack's drop icon is already the EXO-K's (%016llx)", (unsigned long long)want); return; }
    if (was != ICON_JUMP)
    {
        hf->log(mod, "ground icon: the pack's drop icon is %016llx, not the Jump Pack's icon id %016llx (the Jump Pack's record: %s): left alone",
            (unsigned long long)was, (unsigned long long)ICON_JUMP, base);
        return;
    }
    eq->drop_icon = want;
    hf->log(mod, "ground icon: the pack's drop icon %016llx (the Jump Pack's; its record: %s) -> %016llx, the EXO-K stratagem's",
        (unsigned long long)was, base, (unsigned long long)want);
}

/* ---- 0.0.51: the run animation keeps up with the boost ---------------------------------------------------------------
 * The 11-24 plays: with the boost on you moved x1.8 but the legs ran the stock jog ("a walking animation"). Dual-Wield's
 * probe (F7 snapshots) read the Helldiver's animation variable #42 at 3.2 while jogging: the jog speed in m/s, what the
 * state machine picks and paces the run by; the boost never reached it. The engine's set_variable (unit API
 * [[game+0x3326308]+0x18]+0x3D0: unit, index, value) is hooked; for our Helldiver's unit and index anim_var, while the
 * boost is on, the value is multiplied by the boost (sprint_speed above halfway between stock jog and sprint, else
 * speed). Every other unit, index and moment passes through untouched. Log: "anim speed:" lines once a second. */
#define AS_ENGINE 0x3326308u
typedef uintptr_t (*AsSetFn)(uintptr_t unit, uintptr_t index, float value, uintptr_t d, uintptr_t a5, uintptr_t a6);
static AsSetFn g_asSet;
static int g_asTried, g_asLines, g_asLinesOn;
static double g_asNext, g_asLogNext;
static volatile uint32_t g_asUnit;            /* our Helldiver's engine unit while the EXO-K is worn; 0 none */
static volatile int g_asOn, g_asIndex = 42;
static volatile float g_asJog = 1.0f, g_asSprint = 1.0f, g_asSplit = 4.35f, g_asGame, g_asOut;
/* 0.0.52: the 11-24 play of 0.0.51: without the boost the game's #42 IS your ground speed (3.20 at 3.20 m/s, 2.00 at
 * 2.00), but with the boost it gives 1.80 at 5.76 m/s (below the walk's 2.00): x1.8 made 3.24, and a boosted sprint still
 * walked. So with anim_boost = 2 the animation is told the speed you really move at, measured each update. */
static volatile float g_asGround;            /* your horizontal speed, m/s, this update (0: not known) */
static volatile int g_asMode;                /* anim_boost: 2 ground speed, 1 x the boost */
static volatile LONG g_asCalls, g_asScaled;
static uintptr_t AsSetDetour(uintptr_t unit, uintptr_t index, float value, uintptr_t d, uintptr_t a5, uintptr_t a6)
{
    uint32_t mine = g_asUnit;
    if (mine && (uint32_t)unit == mine && (int)(uint32_t)index == g_asIndex)
    {
        g_asGame = value;
        if (g_asOn && value > 0.05f && isfinite(value))
        {
            float gnd = g_asGround;
            if (g_asMode == 2 && gnd > 0.3f && gnd < 20.0f && isfinite(gnd)) value = gnd;   /* 0.0.52 */
            else value *= value >= g_asSplit ? g_asSprint : g_asJog;
            InterlockedIncrement(&g_asScaled);
        }
        g_asOut = value;
        InterlockedIncrement(&g_asCalls);
    }
    return g_asSet(unit, index, value, d, a5, a6);
}
static uint32_t AsRefOf(uint32_t entity)   /* your Helldiver's engine unit (+0x14 bit 0, authority: always yours) */
{
    if (!entity || !g_game) return 0;
    const uint8_t* d = (EntityRecord != NULL ? EntityRecord : (LfDescriptorFn)(g_game + LF_DESCRIPTOR))(entity);
    if (d == NULL || U32((uintptr_t)d + 0x8u, 0) != entity || !(U32((uintptr_t)d + 0x14u, 0) & 1u)) return 0;
    return U32((uintptr_t)d + 0xCu, 0);
}
static void AsHook(void)
{
    if (g_asTried || !g_game || g_elapsed < g_asNext) return;
    if (!g_set.anim_boost) { g_asTried = 1; Log("anim speed: anim_boost = 0, the run animation is the game's own"); return; }
    uintptr_t engine, units, set = 0, base = (uintptr_t)hf->module_base("helldivers2.exe", NULL);
    if (!Ptr(g_game + AS_ENGINE, &engine) || !Ptr(engine + 0x18, &units) || !Ptr(units + 0x3D0, &set)) { g_asNext = g_elapsed + 5.0; return; }
    g_asTried = 1;
    if (!base || set < base || set - base > 0x8000000u) { Log("anim speed: the engine's set_variable is not where expected (%p): not hooked", (void*)set); return; }
    if (hf->hook(g_mod, set, (void*)AsSetDetour, (void**)&g_asSet) != 0) { Log("anim speed: the hook was refused (%s)", hf->last_log(g_mod)); return; }
    Log("anim speed: the engine's set_variable is hooked (helldivers2.exe+0x%llX): variable #%d x the boost while it is on", (unsigned long long)(set - base), g_set.anim_var);
}
static void AnimTick(uint32_t avatar, int worn)
{
    AsHook();
    g_asIndex = g_set.anim_var;
    g_asJog = g_set.speed; g_asSprint = g_set.sprint_speed;
    if (g_jog.stock > 0.5f && g_sprint.stock > g_jog.stock) g_asSplit = 0.5f * (g_jog.stock + g_sprint.stock);
    g_asUnit = worn && avatar ? AsRefOf(avatar) : 0;
    g_asOn = g_set.anim_boost && worn && g_state.on;
    g_asMode = g_set.anim_boost;
    float hv[3] = {0, 0, 0};
    g_asGround = g_asUnit && VelocityOf(avatar, hv) ? sqrtf(hv[0] * hv[0] + hv[1] * hv[1]) : 0.0f;   /* 0.0.52 */
    /* 0.0.52: the lines go to the boost: up to 90 with it on, 15 with it off (0.0.51 spent all 60 before the boosted sprints) */
    if (!g_asUnit || g_elapsed < g_asLogNext || (g_state.on ? g_asLinesOn >= 90 : g_asLines >= 15)) return;
    g_asLogNext = g_elapsed + 1.0;
    float game = g_asGame, out = g_asOut;
    if (g_asGround <= 0.0f || game < 0.05f) return;
    if (g_state.on) g_asLinesOn++; else g_asLines++;
    Log("anim speed: #%d the game's %.2f -> %.2f (boost %s, ground %.2f m/s, %ld calls, %ld scaled)", g_asIndex, (double)game, (double)out,
        g_state.on ? "on" : "off", (double)g_asGround, (long)g_asCalls, (long)g_asScaled);
}

/* No mission, or no Helldiver: boost off, the battery refills. */
static void Idle(float dt, const char* status)
{
    Report(ExoStep(&g_state, &g_set, 0, 0, dt));
    if (g_boosting || g_jog.set || g_sprint.set || g_tired.set || g_aim.set || g_walk.set || g_crouchAim.set) Boost(0);
    KdRelease("no Helldiver of yours");   /* 0.0.23 */
    BarHide();
    g_worn = 0; g_keyWas = 0; g_air = 0;
    g_attrWho = 0;   /* 0.0.39 */
    g_paidAt = -100.0;   /* 0.0.47: nothing to give back off a mission */
    SquatDrop();   /* 0.0.28 */
    Status(status);
}

static double g_nextOthers;   /* 0.0.54 */
static int g_otherPlayers;    /* 0.0.55 */
static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    g_elapsed += dt;
    if (g_elapsed >= g_nextSettings)
    {
        g_nextSettings = g_elapsed + 1.0;
        if (LoadSettings(0)) { InterlockedExchange(&g_jumpDirty, 1); g_barKey[0] = 0; }
    }
    if (!g_game) g_game = hf->module_base("game.dll", NULL);   /* 0.0.33: before SlamSetup (its row is found through game code), not only in a mission */
    if (g_entitiesReady && InterlockedExchange(&g_jumpDirty, 0)) { ApplyJump(); FlameApply(); }
    SlamSetup();   /* 0.0.27 */
    DustSetup();   /* 0.0.86 */
    AttrHook();    /* 0.0.39 */
    LocoHook();    /* 0.0.62 */
    KeyHook();     /* 1.0.3 */
    StatusHook();  /* 0.0.87 */
    FxHook();      /* 0.0.71 */
    IconAskHook(); /* 0.0.43 */
    IconLoadHook(); /* 0.0.44 */
    IconFix();     /* 0.0.40 */
    MarkerFix();   /* 0.0.50 */
    Hunt();
    { int inMission = hf->game_state(mod) == HF_STATE_MISSION; SdTick(inMission ? g_avatar : 0, inMission ? g_otherPlayers : 0); }   /* 0.0.53: the link log; what hangs on the Helldivers; 0.0.55: + players */
    if (hf->game_state(mod) != HF_STATE_MISSION) { KeyPressed(0); FramesOut(); AnimTick(0, 0); Idle(dt, "EXO-K: waiting for a mission"); return; }

    uint32_t avatar = LocalAvatar();
    int action = KeyPressed(avatar);   /* 1.0.3: heard every update, so nothing waits for later */
    NetDrive();   /* 1.0.6 */
    if (g_elapsed >= g_nextOthers)   /* 0.0.54: the EXO-K on the other players' backs, for their frames */
    {
        uint32_t av[FR_OTHERS], pk[FR_OTHERS];
        int n = OtherAvatars(av, FR_OTHERS);
        g_otherPlayers = n;   /* 0.0.55: your squat is told to them */
        for (int k = 0; k < n; k++) { uint32_t p = BackpackOf(av[k]); pk[k] = p != 0 && ResourceOf(p) == g_pack ? p : 0; }
        FramesOthers(av, pk, n);
        g_nextOthers = g_elapsed + 0.25;
    }
    if (avatar != g_avatar)
    {
        g_avatar = avatar; g_nextWorn = 0; g_air = 0;
        SquatDrop();   /* 0.0.28: another Helldiver: nothing held, nothing owed */
        if (avatar) Log("your Helldiver: entity %u", avatar); else Log("no Helldiver of yours");
    }
    if (!avatar) { FramesTick(0, 0); AnimTick(0, 0); Idle(dt, "EXO-K: no Helldiver"); return; }   /* 0.0.48: the frames fold onto the pack */
    g_frameSum += dt; g_frames++; if (dt > g_frameMax) g_frameMax = dt;
    if (g_elapsed >= g_nextWorn)
    {
        g_nextWorn = g_elapsed + 0.25;
        uint32_t pack = BackpackOf(avatar);
        int worn = pack != 0 && ResourceOf(pack) == g_pack;
        if (worn != g_worn || (worn && pack != g_packEntity))
        {
            if (worn) Log("the EXO-K is on your back (entity %u), battery %.0f%%: %s toggles the boost", pack, (double)g_state.charge, g_set.key ? g_set.key_name : "your backpack key");
            else Log("the EXO-K left your back");
            g_packAbility = 0; g_packAbilityActive = 0; g_packAbilityReads = 0;   /* another pack, another ability record */
            g_wornAt = g_elapsed;
        }
        g_worn = worn; g_packEntity = worn ? pack : 0;
        if (worn && g_burntPack && pack == g_burntPack && !g_state.burnt)   /* 0.0.41 */
        {
            g_state.burnt = 1; g_state.on = 0; g_state.over = 0; g_state.locked = 1; g_state.charge = 0.0f; g_state.cool = 0.0f;
            Log("this is the burnt pack (entity %u): dead, and it sets you on fire until you drop it", pack);
        }
        else if (worn && g_state.dead && pack != g_burntPack) g_state.dead = 0;   /* 0.0.43: another pack: its battery recharges */
    }
    FramesTick(avatar, g_worn ? g_packEntity : 0);   /* 0.0.48: the frames follow you while the EXO-K is on your back */
    AnimTick(avatar, g_worn);   /* 0.0.51 */

    int down = g_set.key != 0 && g_worn && Focused() && KeyDown(g_set.key);   /* a fixed key, if the settings name one */
    int pressed = g_set.key != 0 ? down && !g_keyWas : g_worn && action;
    g_keyWas = down;
    float v[3] = {0, 0, 0};
    int haveV = g_worn && VelocityOf(avatar, v);
    /* Standing still, the boost costs drain_idle (0.0.6); so does the time in the air (0.0.12: the jump has its own price,
     * and nobody steers a fall). Unreadable counts as moving. */
    g_state.moving = (!haveV || v[0] * v[0] + v[1] * v[1] > 1.0f) && !g_air;
    {   /* 0.0.91: a sprint costs drain x drain_sprint (the user: "more sprint energy consumption 1.8x") */
        float line = ExoSprintLine(&g_set, g_jog.stock, g_sprint.stock);
        g_state.sprinting = g_state.moving && haveV && v[0] * v[0] + v[1] * v[1] >= line * line;
        if (g_state.sprinting && g_state.on) g_sprintSecs += dt;
        /* 0.0.92 (the user: "power on aiming walking and shooting should take up less power"): the locomotion hook boosts
         * only the aim / walk / crouched bands (moving while aiming or shooting, walking), so it counting up = one of those.
         * Held 0.2 s so a skipped frame never flickers it back to the full drain. */
        LONG n = g_locoN;
        if (n != g_aimSeenN) { g_aimSeenN = n; g_aimSeenAt = g_elapsed; }
        g_state.aiming = g_state.moving && !g_state.sprinting && g_locoHooked && g_elapsed - g_aimSeenAt < 0.2;
        if (g_state.aiming && g_state.on) g_aimSecs += dt;
    }
    float before = g_state.charge;
    int what = ExoStep(&g_state, &g_set, g_worn, pressed, dt);
    Report(what);
    if (g_worn || (what & EXO_SWITCHED_OFF)) Sound(ExoSoundFor(what, &g_state, before, 0));   /* 0.0.10: off your back it only says goodbye */
    SoundReport();
    {   /* 0.0.12: with less battery than a jump costs the pack's jump has no push. Never taken away in mid-air. */
        /* Only on the pack you wear, and not while a new one is on its way down (25 s from the call): if the game copies
         * the jump's numbers when a pack is made, a pack made during a block would never jump. */
        /* 0.0.19: the game's own cooldown is held instead where its code is the code read (JumpHold); this is the
         * fallback. And the push is no longer kept while the mod merely thinks you are in the air (a slope, a hop: the
         * eighth session's jump at 44%), only while the pack's own thrust can still be running (2.6 s from a launch). */
        int held = JumpHold();
        int want = !held && g_set.jump_block && g_worn && g_elapsed >= g_blockHold && !ExoJumpAllowed(&g_state, &g_set);
        if (want != g_jumpBlocked && (!want || g_elapsed - g_lastLaunchAt > 2.6))
        {
            g_jumpBlocked = want;
            if (want && JumpExoOff()) Log("jump blocked: the exo is off, and the jump needs it on (jump_needs_on; the battery has %.0f%%)", (double)g_state.charge);   /* 0.0.47 */
            else Log(want ? "jump blocked: the battery has %.0f%%, a jump costs %.0f%%" : "jump free again: the battery has %.0f%% (a jump costs %.0f%%)", (double)g_state.charge, (double)g_set.jump_cost);
            InterlockedExchange(&g_jumpDirty, 1);
        }
    }
    if (!g_codesDone && g_elapsed >= g_nextCodes)   /* 0.0.10: with a Helldiver on the ground, and again if nothing read */
    {
        if (DumpCodes() > 0 || ++g_codesTries >= 3) g_codesDone = 1; else g_nextCodes = g_elapsed + 20.0;
    }
    Boost(ExoBoost(&g_state, &g_set));
    FireTick(g_state.burnt && g_worn && avatar, avatar);   /* 1.0.9: before the first fire */
    Burn(avatar);   /* 0.0.39 */
    BurnPack();     /* 0.0.41 */
    NetBurnTell(avatar);   /* 1.0.6 */
    BurntLock();    /* 0.0.42 */
    if (g_state.over) g_overPhase += (double)(ExoOverPulse(&g_state, &g_set) * dt); else g_overPhase = 0.0;
    { int beep = ExoOverBeep(&g_state, &g_set, &g_overBeepWait, dt); if (beep >= 0) Sound(beep); }   /* 0.0.67 */
    g_attrCtx = !g_worn ? 0 : g_boosting ? 2 : 1; g_attrWho = avatar;
    if (g_elapsed >= g_attrNext) { if (g_attrNext > 0) { AttrReport("the last minute"); IconAskReport("the last minute"); IconLoadReport("the last minute"); } g_attrNext = g_elapsed + 60.0; }
    LocoReport();   /* 0.0.62 */
    StatusReport(); /* 0.0.87 */
    FxReport();     /* 0.0.71 */
    Knockdown();   /* 0.0.21 */
    SlamDrive();   /* 0.0.27 */
    DustTick();    /* 0.0.86 */
    SquatDrive();  /* 0.0.28 */
    if (!haveV) g_prevVz = 0.0f;
    Lights();   /* 0.0.15 */
    LaunchWatch(haveV, v);   /* 0.0.47 */
    FlightUnstick(haveV, v); /* 0.0.56 */
    if (g_worn) { g_avatarNow = avatar; if (haveV) { Measure(v, dt); Steps(v, dt); FlightShape(v, dt); } MeasureAbility(avatar); MeasurePackAbility(); }   /* the pack off: nothing to measure, a quiet log */
    else
    {
        g_air = 0; g_samples = 0; g_sumSpeed = 0; g_maxSpeed = 0;
        if (g_elapsed >= g_nextFrameLine)   /* the same frame numbers with the pack off, to compare */
        {
            if (g_nextFrameLine > 0 && g_frames > 0 && g_frameLines++ < 60) Log("pack off | frames avg %.1f ms, worst %.1f ms (%d frames)",
                (double)(g_frameSum / (float)g_frames * 1000.0f), (double)(g_frameMax * 1000.0f), g_frames);
            g_nextFrameLine = g_elapsed + 10.0;
            g_frameSum = 0; g_frameMax = 0; g_frames = 0;
        }
    }
    Bar(g_worn);
    Status(!g_worn ? "EXO-K: call it in and put it on" : g_state.over ? "EXO-K: OVERLOAD" : g_state.on ? "EXO-K: boost on" : g_state.burnt ? "EXO-K: BURNT OUT, drop it" :
        g_state.cool > 0.0f ? "EXO-K: cooling" : g_state.locked ? "EXO-K: battery empty" : "EXO-K: worn, boost off");
}

/* ---- events --------------------------------------------------------------------------------------------------------- */
static int DumpCodes(void)
{
    HfField codeField = HF_FIELD(StratagemSettings, code), lengthField = HF_FIELD(StratagemSettings, code_length);
    int read = 0, clashes = 0;
    char line[400];
    line[0] = 0;
    for (uint32_t type = 1; type <= 260; type++)
    {
        HfLiveValue code, length;
        uint32_t dirs[16];
        char text[17];
        if (type == g_type || !hf->get_live(g_mod, type, &codeField, &code) || !hf->get_live(g_mod, type, &lengthField, &length)) continue;
        uint32_t count = (uint32_t)length.now.number;
        uint64_t at = code.now.u64 ? code.now.u64 : (uint64_t)code.now.number;
        if (count < 1 || count > 16 || !Rd((uintptr_t)at, dirs, (size_t)count * 4) || !ExoCodeText(dirs, count, text, sizeof text)) continue;
        read++;
        if (ExoClash(text, EXO_CODE)) { clashes++; Log("CODE CLASH: stratagem type %u has code %s, ours is %s", type, text, EXO_CODE); }
        size_t n = strlen(line);
        snprintf(line + n, sizeof line - n, "%u:%s ", type, text);
        if (strlen(line) > 300) { Log("codes: %s", line); line[0] = 0; }
    }
    if (line[0]) Log("codes: %s", line);
    Log("codes: %d stratagems read, %d collide with ours (%s)%s", read, clashes, EXO_CODE, read == 0 ? ": the stratagem rows did not read, nothing is proven" : "");
    if (read == 0)   /* why: what the Jump Pack's own row answers */
    {
        HfLiveValue code = {0}, length = {0};
        int a = hf->get_live(g_mod, HF_STRATAGEM_LIFT850_JUMP_PACK, &codeField, &code);
        const char* why = a ? "" : hf->last_log(g_mod);
        int b = hf->get_live(g_mod, HF_STRATAGEM_LIFT850_JUMP_PACK, &lengthField, &length);
        Log("codes: the Jump Pack's row (type %u): code %s (%016llx / %.0f) %s, length %s (%.0f) %s", (unsigned)HF_STRATAGEM_LIFT850_JUMP_PACK, a ? "reads" : "does not read",
            (unsigned long long)code.now.u64, code.now.number, why, b ? "reads" : "does not read", length.now.number, b ? "" : hf->last_log(g_mod));
    }
    return read;
}

static void MissionStart(HfMod* mod, const HfStateEvent* e, void* user)
{
    (void)mod; (void)e; (void)user;
    HfSession session = {0};
    hf->session(g_mod, &session);
    ExoReset(&g_state);
    NetReset();   /* 1.0.6 */
    FireReset();   /* 1.0.9 */
    g_burntPack = 0; g_packFireRefused = 0; g_packFireLines = 0; g_packFireNext = 0;   /* 0.0.41 */
    g_iaLines = 0;   /* 0.0.42 */
    g_jog.have = 0; g_sprint.have = 0; g_tired.have = 0; g_aim.have = 0; g_walk.have = 0; g_crouchAim.have = 0;
    g_lightFor = 0; g_lightSearches = 0; g_lightLines = 0; g_lightCount = 0;   /* 0.0.15: a new mission, new packs */
    g_lightWrites = 0; g_lightBack = 0; g_lightSaid = 0; g_lightTold = 0;
    g_fillFor = 0; g_fillValue = -1.0f; g_fillAt = 0; g_fillSaid = 0; g_fillCalls = 0; g_fillSets = 0; g_fillSkips = 0; g_fillTold = 0; g_fillToldAt = 0;   /* 0.0.17 */
    if (Probing()) { g_probe = -1; InterlockedExchange(&g_jumpDirty, 1); }
    g_plainTop = 0; g_biteState = 0; g_biteLines = 0; g_plainLines = 0; g_reasserts = 0; g_biteAt = -100.0; g_emptyAt = -100.0;
    g_pSum = 0; g_pMax = 0; g_pN = 0; g_bSum = 0; g_bMax = 0; g_bN = 0; g_bTime = 0;
    g_airLines = 0; g_abilityLines = 0; g_packAbilityLines = 0; g_launchLines = 0; g_damageLines = 0; g_nextLine = 0; g_frameLines = 0; g_nextFrameLine = 0;
    Log("mission: stratagem %u (%s), pack %016llx, rack %016llx, %s; battery full", g_type, EXO_CODE, (unsigned long long)g_pack,
        (unsigned long long)g_rack, session.role == HF_SESSION_SOLO ? "solo" : session.role == HF_SESSION_HOST ? "HOSTING (mostly checked solo)" :
        "JOINED (mostly checked solo)");
    if (!g_codesDone) g_nextCodes = g_elapsed + 5.0;
    g_lastLaunchAt = -100.0; g_refusedAt = -200.0; g_launchOpen = -100.0; g_blockHold = 0.0;
    g_stepLines = 0; g_stepsWalk = 0; g_stepsRun = 0; g_stepTold = 0; g_landHeard = 0;   /* 0.0.18 */
    g_holdMisses = 0; g_holdLines = 0; g_holdWrites = 0;   /* 0.0.19 */
    g_kdLines = 0; g_kdMisses = 0; g_kdNext = 0; g_kdTries = 0;   /* 0.0.21 */
    g_slamLines = 0; g_slamWant = 0; g_slamAt = -100.0; g_slamGuardUntil = -100.0;   /* 0.0.27 */
    g_slamPlaced = 0; g_trimSide = 0; g_trimFall = 0; g_trimLines = 0;   /* 0.0.29 */
    g_sqLines = 0; g_sqSaid = 0; SquatDrop();   /* 0.0.28 */
    FlameApply();   /* 0.0.12: still out? And if the game moved its tables, search once more */
    if (g_flame.state == -4 && g_flameRehunts < 3 && g_huntStarted && !g_huntRunning) { g_flameRehunts++; g_huntStarted = 0; }
}
static void MissionEnd(HfMod* mod, const HfStateEvent* e, void* user)
{
    (void)mod; (void)e; (void)user;
    Boost(0);
    KdRelease("the mission is over");   /* 0.0.21 */
    SquatDrop();   /* 0.0.28 */
    BarHide();
    Log("mission over: boost off, speed fields put back");
    AttrReport("the mission");   /* 0.0.39 */
    IconAskReport("the mission");   /* 0.0.43 */
    IconLoadReport("the mission");   /* 0.0.44 */
    g_attrWho = 0;
    g_burntPack = 0;   /* 0.0.41 */
    NetReset();   /* 1.0.6 */
    FireReset();   /* 1.0.9 */
}
static void Spawned(HfMod* mod, const HfSpawnEvent* e, void* user)
{
    (void)mod; (void)user;
    if (e->resource != g_pack) return;
    if (!g_worn) { g_state.charge = 100.0f; g_state.dead = 0; }   /* a fresh pack is full (one battery in this prototype); 0.0.43: after a burnt one too */
    Log("an EXO-K spawned: entity %u, network %u, %s", e->entity, e->network, e->authority ? "ours to simulate" : "another machine's");
}
static void Called(HfMod* mod, const HfStratagemEvent* e, void* user)
{
    (void)mod; (void)user;
    if (e->type != g_type) return;
    Log("EXO-K called in at %.1f, %.1f, %.1f", (double)e->position[0], (double)e->position[1], (double)e->position[2]);
    g_blockHold = g_elapsed + 25.0;
}
static void Damaged(HfMod* mod, const HfDamageEvent* e, void* user)
{
    (void)mod; (void)user;
    if (g_avatar != 0 && e->target == g_avatar) FireHit(e->kind, e->element, e->amount);   /* 1.0.9 */
    if (!g_worn || g_avatar == 0 || e->target != g_avatar || g_damageLines++ >= 300) return;
    Log("damage to you: kind %u, element %u, amount %d%s", e->kind, e->element, e->amount,
        g_air ? " (in the air)" : g_elapsed - g_landedAt < 0.5 ? " (just landed)" : "");
}

/* 0.0.83: the state machine writes are ours, not the API's: put back when the mod is taken out or replaced */
HF_MOD_EXPORT int hellforge_mod_unload(const HfApi* api, HfMod* mod, uint32_t reason)
{
    (void)api; (void)mod; (void)reason;
    SmRestoreAll();
    return 0;
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api; g_mod = mod;
    if (hf->version < 16 || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*))
    { hf->log(mod, "off: needs HellForge mod SDK 16 (this one is %u)", hf->version); return 1; }
    ExoDefaults(&g_set);
    ExoReset(&g_state);
    LoadSettings(1);
    FramesInit();   /* 0.0.48 */
    g_frAfter = SdAfterFrames;   /* 0.0.65: the body's own bones given back after the frames read them */
    g_frBefore = SdBeforeFrames;   /* 0.0.53: the squat on your bones, in the render step before the frames; 0.0.61: + the armour-piece test */
    SdInit();              /* 0.0.55: the other players' squats */

    static const char kDescription[] = "A powered frame built on the LIFT-850's lift unit. A battery drives a servo-assisted run, "
        "a straight-up jump and a crushing landing. Can be pushed past empty; the warranty cannot.";
    g_packDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = EXO_NAME "pack", .base = HF_ENTITY_LIFT850_JUMP_PACK, .unit = EXO_MODEL, .own_all = 1,
        .title = EXO_CALLED, .designation = "EXO-K", .description = kDescription};
    g_pack = hf->register_entity(mod, &g_packDef);
    if (!g_pack) { hf->log(mod, "the pack was refused: %s", hf->last_log(mod)); return 1; }
    g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = EXO_NAME "rack", .base = EXO_JUMP_RACK, .own_all = 1,
        .title = EXO_CALLED, .designation = "EXO-K", .description = kDescription};
    g_rack = hf->register_entity(mod, &g_rackDef);
    if (!g_rack) { hf->log(mod, "the rack was refused: %s", hf->last_log(mod)); return 1; }

    g_payload[0] = g_rack;
    g_payload[1] = EXO_SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_LIFT850_JUMP_PACK;
    s.name = EXO_NAME "exo_k";
    s.title = EXO_TITLE;
    s.description = kDescription;
    s.icon = EXO_ICON;   /* images/exo_k.png, built by hellforge-data.json (red = category colour, green = white) */
    s.code = EXO_CODE;
    s.payload = g_payload;
    s.payload_count = 2;
    /* 0.0.2: under our "New Stratagems" heading. 0.0.1 left it in the vanilla section, where the user could not find it.
     * Explicit traits and an editor page as well: our Flak Cannon, with these left at 0, took its base's spot in the picker. */
    HfStratagemCategory heading = {sizeof heading, .name = EXO_HEADING_NAME, .title = EXO_HEADING_TITLE, .sort_order = EXO_HEADING_ORDER};
    s.selection_category = hf->add_stratagem_category(mod, &heading);
    s.selection_order = EXO_PICKER_ORDER;
    if (!s.selection_category) hf->log(mod, "the \"%s\" heading was refused (%s): the EXO-K stays in the vanilla section, beside the backpacks",
        EXO_HEADING_TITLE, hf->last_log(mod));
    s.flags = HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK;
    g_editorEntities[0].entity = g_pack;
    g_editorEntities[0].like = HF_ENTITY_LIFT850_JUMP_PACK;
    s.editor_like = HF_STRATAGEM_LIFT850_JUMP_PACK;
    s.editor_entities = g_editorEntities;
    g_type = hf->add_stratagem(mod, &s);
    if (g_type == 0) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }

    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf_on_mission_start(mod, MissionStart, NULL, 0);
    hf_on_mission_end(mod, MissionEnd, NULL, 0);
    hf_on_spawn(mod, Spawned, NULL, 0);
    hf_on_stratagem(mod, Called, NULL, 0);
    hf_on_damage(mod, Damaged, NULL, 0);
    hf_on_damage_pre(mod, DamagePre, NULL, 0);   /* 0.0.27 */
    {
        HfDamage slam = {sizeof slam};
        slam.base = SLAM_DAMAGE_BASE; slam.name = EXO_NAME "slam";
        g_slamDamage = hf->add_damage(mod, &slam);
        if (!g_slamDamage) hf->log(mod, "the slam's damage row was refused (%s): hard landings have no shockwave", hf->last_log(mod));
        HfProjectile shot = {sizeof shot};   /* 0.0.29: what carries the shockwave (spawn_explosion refuses the library's copy) */
        shot.base = 310u; shot.name = "slam_shot"; shot.damage = g_slamDamage;
        g_slamShot = g_slamDamage && hf->add_projectile && hf->spawn_projectile && hf->projectile_row ? hf->add_projectile(mod, &shot) : 0;
        if (g_slamDamage && !g_slamShot) hf->log(mod, "the slam's shot was refused (%s): hard landings have no shockwave", hf->last_log(mod));
        HfDamage dust = {sizeof dust};   /* 0.0.86: the landing dust's row (zeroed in DustSetup) and shot */
        dust.base = SLAM_DAMAGE_BASE; dust.name = EXO_NAME "dust";
        g_dustDamage = hf->add_damage(mod, &dust);
        HfProjectile dshot = {sizeof dshot};
        dshot.base = 310u; dshot.name = "dust_shot"; dshot.damage = g_dustDamage;
        g_dustShot = g_dustDamage && hf->add_projectile && hf->spawn_projectile && hf->projectile_row ? hf->add_projectile(mod, &dshot) : 0;
        if (!g_dustShot) hf->log(mod, "the landing dust's shot was refused (%s): no dust", hf->last_log(mod));
    }
    if (hf_on_game_thread(mod, Tick, NULL) != 0)
        hf->log(mod, "the game thread could not be hooked: the pack is a plain Jump Pack copy, without boost, battery or measuring");
    hf->log(mod, "EXO-K %s: stratagem %u (%s, picker heading %u), pack %016llx, rack %016llx, toggle %s", EXO_VERSION, g_type, EXO_CODE, s.selection_category,
        (unsigned long long)g_pack, (unsigned long long)g_rack, g_set.key ? g_set.key_name : "your backpack key");
    Status("EXO-K: waiting for a mission");
    return 0;
}
