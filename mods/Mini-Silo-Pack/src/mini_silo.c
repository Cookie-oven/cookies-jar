/* MS-12 Hailstorm (cookie.mini-silo, folder Mini-Silo-Pack; was "Mini-silo pack" until 1.0.0): a backpack silo of 12 laser-guided missiles, aimed with a pointer carried in
 * the Utility Slot (key 6). HellForge, game build 25480438. Design: port\rocket-silo-pack-model\DESIGN.md; numbers: STATS.md v2.
 *
 *   pointer    our copy of the Solo Silo's targeting remote; its two fire modes run two abilities of ours (no base: they do nothing
 *              themselves). We see them start (the game's StartAbility, hooked) and read its laser (the LaserDesignator manager).
 *   pack       our copy of the Recoilless Rifle's backpack: its deposit = the missiles (12), feeding no weapon
 *   rack       our copy of the Recoilless Rifle's two-item hellpod rack: the pointer and the pack in one call-in
 *   missile    own projectile, hit, blast rows (copies of the Recoilless Rifle's, then our own fixed numbers); steered by us each update
 *
 * Firing: M1 (fire mode 0) = one missile a press: while the laser stays on it follows the laser, once it is off it keeps the last mark.
 *         M2 (fire mode 1) = every missile left, 0.2 s apart, onto a 1.2 m ring round the mark.
 * Each leaves the pack straight up, climbs 8 m (15 m to a near mark), turns onto its mark.
 * Co-op (1.1.0, ms_net.h / ms_mates.h): a joined player's missiles are fired and steered by the host, everyone sees everyone's.
 * Nothing of the game's own items is written: every record changed below is checked to be our copy's own first. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_content.h"
#include "hellforge_components.h"
#include "hellforge_globals.h"
#include "config.h"
#include "hd2_ground_icon.h"
#include "ms_enemies.h"

#define MS_VERSION "1.1.5"
#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull      /* the support-weapon hellpod (the Recoilless Rifle's) */
#define RECOILLESS_RACK 0xDDEE9646723E09D3ull      /* weapon_rack_recoilless_rifle: the rifle and its backpack */
#define AVATAR_RESOURCE 0x4D1C334D294DFA97ull      /* a Helldiver */
#define G_LASERS 0x3326960u                        /* LaserDesignator manager: map +0x30; +0x58 instances of 0x38 (+0x2C the point); +0x60 a byte each, on */
#define X_START_ABILITY 0x7CAF40u                  /* StartAbility(abilities, entity, ability, mode, speed): HellForge's kLaunchFunctions */
#define X_START_ABILITY_PIN "4C 8B DC 49 89 5B 18 55 56 57 41 55 41 56 48 81 EC B0 00 00 00 48 8B 05 B4 10 E7 01 48 33 C4 48"
#define X_REPLACE 0x13BFB40u                       /* replace-entity request (mgr, out, old, ...): Utility Slot 0.2.9's probe; its own "nothing queued" exit writes [X_NO_HANDLE] to *out and returns out */
#define X_REPLACE_PIN "48 89 5C 24 18 48 89 54 24 10 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 50 44 3B 05 D4 40 0C 02"
#define X_NO_HANDLE 0x348478Cu
#define X_REMOVE 0xFDC310u                         /* RemoveEntity(world, entity): the SDK's, Utility Slot 0.2.7's pin */
#define X_REMOVE_PIN "48 89 5C 24 08 57 48 83 EC 30 3B 15 4C 82 4A 02 8B DA 48 8B F9 0F 84 D4 00 00 00 8B CA E8 BE D7"
#define PS_RUNNING 0x28u                           /* the projectile pool (hydra.c's offsets, proven in play on build 25480438) */
#define PS_COUNTER 0x30u
#define PS_FLAGS 0x203Cu
#define PS_FLIGHT 0x3040u
#define PS_TYPE 0xE5040u
#define PS_SLOTS 2048u
#define MS_AIR 48                                  /* 1.1.0: four packs' worth (was 24) */
#define MS_RAD 0.017453293f

static const char kDescription[] =
    "A backpack silo of 12 laser-guided missiles, with a pointer for your Utility Slot. Guided: hold fire and one "
    "missile follows your laser. Salvo: everything left lands on your mark at once. Stand well back from your own "
    "mark.";

static HfMod* g_mod;
static HfRef g_pack, g_rack, g_pointer;
static HfEntityDef g_packDef, g_rackDef, g_pointerDef;
static HgiSlot g_iconPack = HGI_SLOT(MS_ICON_PACK, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK), g_iconPointer = HGI_SLOT(MS_ICON_POINTER, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE);
static HgiSlot g_hudPointer = HGI_SLOT(MS_ICON_HUD_POINTER, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE);   /* 0.3.1: user "still has the old solo silo pointer icon in the hud" */
static HfSet g_pointerSet[5];
static HfEditorEntity g_editorEntities[3];
static uint64_t g_payload[2];
static uint32_t g_stratagem, g_ablM1, g_ablM2, g_dmgHit, g_dmgBlast, g_boom, g_missile;
static int g_dataIn, g_buildOk, g_ready;
static uintptr_t g_game;
static volatile LONG g_netRole;              /* 1.1.0: HF_SESSION_...: 0 alone, 1 hosting, 2 joined (ms_net.h keeps it) */
static volatile LONG g_held;                 /* from the weapon event: what you hold */

typedef void (*StartAbilityFn)(void* abilities, uint32_t entity, uint32_t ability, uint32_t mode, float speed);
static StartAbilityFn g_startNext;
static int g_hooked;                         /* StartAbility is hooked: the fire modes are seen */
static volatile LONG g_ablSeen, g_ablEnt, g_ablId, g_ablCalls;   /* the last start of one of ours: a count, its entity and id */

static int Rd(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(g_mod)->read(a, out, n) == 0; }
static float Len3(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static float Dist3(const float a[3], const float b[3]) { float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; return Len3(d); }
static int Finite(const float* p, int n) { for (int i = 0; i < n; i++) if (!isfinite(p[i])) return 0; return 1; }
/* The game's u32 hash maps: {u64 buckets, u32 capacity, u32 empty key, u32 multiplier}, buckets {u32 key, u32 value}. */
static int MapFind(uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20]; uint64_t buckets; uint32_t capacity, empty, multiplier;
    if (!Rd(header, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 1048576u || key == empty) return 0;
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

/* ---- who and what (Backhand's reads, proven in play) ---- */
static uint64_t ResourceOf(uint32_t entity)
{
    uint64_t resource = 0; uint32_t check = 0;
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(g_mod);
    const uint8_t* d = record != NULL && entity != 0 && entity != 0xFFFFFFFFu ? record(entity) : NULL;
    return d != NULL && Rd((uintptr_t)d + 8, &check, 4) && check == entity && Rd((uintptr_t)d, &resource, 8) ? resource : 0;
}
static uint32_t RefOf(uint32_t entity)
{
    uint32_t check = 0, ref = 0;
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(g_mod);
    const uint8_t* d = record != NULL && entity != 0 && entity != 0xFFFFFFFFu ? record(entity) : NULL;
    return d != NULL && Rd((uintptr_t)d + 8, &check, 4) && check == entity && Rd((uintptr_t)d + 0xC, &ref, 4) ? ref : 0;
}
static uint32_t MyHelldiver(void)
{
    const HfApi* hf = HF_API(g_mod);
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(g_mod), user = (uintptr_t)hf_global_LocalUser(g_mod);
    uint64_t local = 0, peer = 0; uint32_t count = 99, life = 2, network = 0x7FFF;
    if (!pm || !user || !Rd(user + 0xB398u, &local, 8) || local == 0 || !Rd(pm + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t i = 0; i < count; i++)
        if (Rd(pm + 0x2C8u + 0x38u * i, &peer, 8) && peer == local)
        {
            if (!Rd(pm + 0x2E0u + 0x38u * i, &life, 4) || life == 2 || !Rd(pm + 0x3A8u + 0x20u * i, &network, 4) || network == 0x7FFF) return 0;
            uint32_t e = hf->entity_of_network(g_mod, network);
            return ResourceOf(e) == AVATAR_RESOURCE ? e : 0;
        }
    return 0;
}
/* Our pack on that Helldiver's back, or 0 */
static uint32_t WornPack(uint32_t avatar)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(g_mod);
    uint64_t records = 0; uint32_t index = 0, pack = 0;
    if (!inv || avatar == 0 || !MapFind(inv + 0x28u, avatar, &index) || index >= 0x10000u || !Rd(inv + 0x50u, &records, 8) ||
        records < 0x10000 || !Rd((uintptr_t)records + (uintptr_t)index * 0x30u + 0x0Cu, &pack, 4)) return 0;
    return g_pack != 0 && ResourceOf(pack) == (uint64_t)g_pack ? pack : 0;
}
/* A pack's missiles (the DepositManager's live amount) and where it stands, or -1 */
static int RoundsIn(uint32_t pack, uintptr_t* where)
{
    uintptr_t dep = (uintptr_t)hf_global_DepositManager(g_mod);
    uint64_t amounts = 0; uint32_t di = 0, have = 0;
    if (!dep || pack == 0 || !MapFind(dep + 0x20u, pack, &di) || di >= 0x10000u || !Rd(dep + 0x50u, &amounts, 8) || amounts < 0x10000 ||
        !Rd(*where = (uintptr_t)amounts + (uintptr_t)di * 8u, &have, 4) || have > 999u) return -1;
    return (int)have;
}
/* An entity's place in the world: its unit's root node (the scene graph's poses, Backhand's way), or 0 */
typedef uintptr_t (*GraphFn)(uintptr_t unit);
static uintptr_t g_exeLo, g_exeHi;
/* 0.3.0: a node's world pose (16 floats: x, y, z axes, then the place at 12..14) from its unit (a unit address), or 0 */
static int UnitNodeWorld(uintptr_t unit, uint32_t node, float w[16])
{
    uintptr_t table = 0, graph = 0, sg, worlds = 0;
    if (!unit || !Rd(unit, &table, 8) || !Rd(table + 0xE8u, &graph, 8) || graph < g_exeLo || graph >= g_exeHi) return 0;
    if ((sg = ((GraphFn)graph)(unit)) < 0x10000 || !Rd(sg + 0x28u, &worlds, 8) || worlds < 0x10000 || !Rd(worlds + (uintptr_t)node * 64u, w, 64) || !Finite(w, 16)) return 0;
    return fabsf(w[12]) < 100000.0f && fabsf(w[13]) < 100000.0f && fabsf(w[14]) < 100000.0f;
}
static int EntityNodeWorld(uint32_t entity, uint32_t node, float w[16])
{
    HfFn_UnitFromHandle unitOf = hf_fn_UnitFromHandle(g_mod);
    uint32_t ref = RefOf(entity), back = 0; uintptr_t unit;
    if (ref == 0 || ref == 0xFFFFFFFFu || unitOf == NULL || (unit = (uintptr_t)unitOf(ref)) == 0 || !Rd(unit + 8, &back, 4) || back != ref) return 0;
    return UnitNodeWorld(unit, node, w);
}
static int PlaceOf(uint32_t entity, float at[3])
{
    float w[16];
    if (!EntityNodeWorld(entity, 0, w)) return 0;
    at[0] = w[12]; at[1] = w[13]; at[2] = w[14];
    return 1;
}

#include "ms_display.h"
#include "ms_sound.h"
#include "ms_text.h"

/* 0.5.5 (play 12-17: "laser on the charger, rocket lands in front"): the mark was a fixed point of the map; the Charger ran on in the
 * second the missile flew, and it hit where the Charger had been (log: every miss ended within 1.3 m of its mark). A dot on a body that
 * is not the static world (g_aimDyn, ms_aim.h) now looks for the enemy it is on: the living enemy (the homing list, ms_enemies.h) of
 * the health records whose unit is the hit's, else the nearest one whose centre is within MS_LOCK_R. The mark then rides on that enemy
 * (its centre + the dot's offset from it, as it was when locked) until the missile ends. */
typedef struct { uint32_t e; float off[3]; } MsLock;     /* off: the dot in the enemy's own frame (it turns with it) */
/* review 0.5.5: the dot against the enemy's root node, in its own axes (a Charger that turns keeps the dot on the same flank) */
static int LocalOf(const float w[16], const float p[3], float off[3])
{
    float d[3] = {p[0] - w[12], p[1] - w[13], p[2] - w[14]};
    for (int a = 0; a < 3; a++) { const float* x = w + 4 * a; float l2 = x[0] * x[0] + x[1] * x[1] + x[2] * x[2]; if (!(l2 > 1e-6f)) return 0; off[a] = (d[0] * x[0] + d[1] * x[1] + d[2] * x[2]) / l2; }
    return Finite(off, 3);
}
static int WorldOf(const float w[16], const float off[3], float p[3])
{
    for (int k = 0; k < 3; k++) p[k] = w[12 + k] + off[0] * w[k] + off[1] * w[4 + k] + off[2] * w[8 + k];
    return Finite(p, 3) && fabsf(p[0]) < 100000.0f && fabsf(p[1]) < 100000.0f && fabsf(p[2]) < 100000.0f;
}
static int LockLocal(uint32_t e, const float p[3], float off[3]) { float w[16]; return EntityNodeWorld(e, 0, w) && LocalOf(w, p, off); }
static int LockWorld(uint32_t e, const float off[3], float p[3]) { float w[16]; return EntityNodeWorld(e, 0, w) && WorldOf(w, off, p); }
static int g_aimLockCam;                     /* 0.5.6: ms_aim.h sets it: the lock point came from the crosshair's ray */
static int LockOn(const float p[3], int dyn, uint32_t hitUnit, MsLock* out)
{
    const HfApi* hf = HF_API(g_mod); HfHealthManager* hm = hf_global_HealthManager(g_mod); uint8_t h[0x40]; uint32_t count = 0; uint64_t descriptors = 0, records = 0;
    static int lines;
    out->e = 0;
    if (!MS_LOCK_ENEMY || !dyn || hm == NULL || !Rd((uintptr_t)hm + 0x1020u, h, sizeof h)) return 0;
    memcpy(&count, h, 4); memcpy(&descriptors, h + 0x28, 8); memcpy(&records, h + 0x38, 8);
    if (count > 65536u || descriptors < 0x10000 || records < 0x10000) return 0;
    uint32_t best = 0, bestUnit = 0; float bestD = MS_LOCK_R, bp[3] = {0}; int byUnit = 0, seen = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t descriptor = 0, resource; uint8_t d[24]; uint32_t entity, unit, life = 9; float r[3];
        if (!Rd((uintptr_t)descriptors + (uintptr_t)i * 8u, &descriptor, 8) || !Rd((uintptr_t)descriptor, d, sizeof d)) continue;
        memcpy(&resource, d, 8); memcpy(&entity, d + 8, 4); memcpy(&unit, d + 12, 4);
        if (!MsIsEnemy(resource)) continue;
        if (!Rd((uintptr_t)records + (uintptr_t)i * 0x1B8u + 0x19Cu, &life, 4) || life >= 2 || !PlaceOf(entity, r)) continue;
        seen++;
        if (hitUnit != 0 && unit == hitUnit) { best = entity; bestUnit = unit; memcpy(bp, r, 12); byUnit = 1; bestD = Dist3(r, p); break; }
        float dd = Dist3(r, p); if (dd < bestD) { bestD = dd; best = entity; bestUnit = unit; memcpy(bp, r, 12); }
    }
    if (best && !LockLocal(best, p, out->off)) best = 0;
    /* 1.0.4 (play 12-19: "i point the laser on [the Charger's] forehead and the missile lands in front of him"; 6 of 19 locked missiles
     * ended 1-2.5 m BELOW the dot): the dot is on the skin, so a missile coming down at it grazes the face and hits the ground under it.
     * The locked point sinks toward the enemy's root, MS_LOCK_SINK at most and never past half way: its last straight run goes in. */
    if (best && MS_LOCK_SINK > 0.0f)
    {
        float l = sqrtf(out->off[0] * out->off[0] + out->off[1] * out->off[1] + out->off[2] * out->off[2]);
        float sink = MS_LOCK_SINK < 0.5f * l ? MS_LOCK_SINK : 0.5f * l;
        if (l > 0.05f) for (int k = 0; k < 3; k++) out->off[k] *= (l - sink) / l;
    }
    if (lines < 40)
    {
        lines++;
        if (best) hf->log(g_mod, "lock: %s is on enemy %u (%s, its centre %.1f m from it; hit unit %08x, its unit %08x; %d enemies alive)", g_aimLockCam ? "the crosshair" : "the dot", best,
            byUnit ? "the hit's own unit" : "the nearest", (double)bestD, hitUnit, bestUnit, seen);
        else hf->log(g_mod, "lock: the dot is on a moving body, no enemy within %.0f m of it (%d alive; hit unit %08x)", (double)MS_LOCK_R, seen, hitUnit);
    }
    if (!best) return 0;
    out->e = best; (void)bp;
    return 1;
}
/* 0.2.0: the pointer's fire mode now, for its M1 / M2 marks: the WeaponDatas row (map +0x30, rows +0x60 of 12 bytes, the mode at +0;
 * SetCurrentFireMode 0x755F90 writes it, the weapon menu's cycle calls it; the Impaler 0.1.17 reads it the same way) against our
 * pointer's two fire-mode slots (its WeaponData record, read at load). -1: unread or another value (then the last press's mode). */
static uint32_t g_ptrModes[2]; static int g_lastMode;
static int PointerMode(uint32_t pointer, uint32_t* raw)
{
    uintptr_t wm = (uintptr_t)hf_global_WeaponDatas(g_mod); uint32_t i = 0, mode = 0; uint64_t rows = 0;
    if (!pointer || !wm || !MapFind(wm + 0x30u, pointer, &i) || i >= 0x10000u || !Rd(wm + 0x60u, &rows, 8) || rows < 0x10000 || !Rd((uintptr_t)rows + (uintptr_t)i * 12u, &mode, 4)) return -1;
    if (raw) *raw = mode;
    return g_ptrModes[0] == g_ptrModes[1] ? -1 : mode == g_ptrModes[1] ? 1 : mode == g_ptrModes[0] ? 0 : -1;
}

/* 0.5.2: the menu's weapon-function switch on our pointer (the Hydra / Impaler read: the WeaponDatas row's function 0 type at
 * [+0x58] + row * 0x3F0 + 0x350, its state ([+0x60] + row * 12 + 4 >> 2) & 3). The raw 12 bytes are logged on change, to learn
 * which bits the detonator's menu moves. -1: no function or unread. */
static int MenuSwitch(uint32_t pointer)
{
    uintptr_t wm = (uintptr_t)hf_global_WeaponDatas(g_mod); uint32_t i = 0, type = 0, row[3]; uint64_t recs = 0, rows = 0;
    if (!pointer || !wm || !MapFind(wm + 0x30u, pointer, &i) || i >= 0x10000u || !Rd(wm + 0x60u, &rows, 8) || rows < 0x10000 || !Rd((uintptr_t)rows + (uintptr_t)i * 12u, row, 12)) return -1;
    if (Rd(wm + 0x58u, &recs, 8) && recs >= 0x10000) Rd((uintptr_t)recs + (uintptr_t)i * 0x3F0u + 0x350u, &type, 4);
    { static uint32_t was[4] = {0xFFFFFFFFu}; static int said;
      if ((row[0] != was[0] || row[1] != was[1] || row[2] != was[2] || type != was[3]) && said++ < 40)
      { HF_API(g_mod)->log(g_mod, "menu: pointer row %08x %08x %08x, function 0 type %u", row[0], row[1], row[2], type); was[0] = row[0]; was[1] = row[1]; was[2] = row[2]; was[3] = type; } }
    if (type == 0u) return -1;
    if (type == 10u) return (int)((row[1] >> 8) & 1u);               /* 0.5.3 (12-17 log: 0x40 -> 0x140 on the switch, then the press ran M2) */
    uint32_t v = (row[1] >> 2) & 3u;
    return v == 0 ? 0 : v == 1 ? 1 : -1;
}

/* ---- the pointer ---- */
/* 0.1.5 (play 12-16 12:59, 0.1.4's log): every draw of the pointer was followed ~0.35 s later by a replace request from
 * game.dll+0x9A9325 <- 0x9AE85C <- 0x9AF0B9 <- 0xA95FE6 <- 0x10A269C <- 0x1151082 <- 0x7C89B1 (the ability manager). 0x10A2630 is
 * ABILITY 98 (dispatcher case 0x115107A): its start plays 0F3D7B91, its state 5 calls 0xA95F30(its entity, 3, 1), which looks the
 * entity up in the INVENTORY manager [game+0x3326738]: it runs on the Helldiver and uses up what he holds. Refusing only the
 * replace left the pointer dropped (Utility Slot: "dropped"). So ability 98 is refused on a Helldiver who carries a pointer of ours
 * (any inventory slot), and our pointer's own Equipment record loses it (pickup / drop ability 98 -> 93, the arsenal weapons'). */
#define MS_USE_UP_ABILITY 98u
#define MS_ARSENAL_PICKUP_ABILITY 93u
static int Carries(uint32_t avatar)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(g_mod); uint64_t records = 0; uint32_t index = 0, slots[4];
    if (!g_pointer || !inv || avatar == 0 || avatar == 0xFFFFFFFFu || !MapFind(inv + 0x28u, avatar, &index) || index >= 0x10000u || !Rd(inv + 0x50u, &records, 8) ||
        records < 0x10000 || !Rd((uintptr_t)records + (uintptr_t)index * 0x30u, slots, sizeof slots)) return 0;
    for (int i = 0; i < 4; i++) if (slots[i] != 0 && slots[i] != 0xFFFFFFFFu && ResourceOf(slots[i]) == (uint64_t)g_pointer) return 1;
    return 0;
}
/* 0.1.2 (play 12-16 12:13: the pointer was used up 63 ms after it was drawn, no fire, link already cleared): the game starts the
 * silo remote's clean-up, ability 2089 (game.dll+0x110F310: at its state 5 it REPLACES its own entity = the remote is gone), on a
 * remote copy too. Our pointer runs only our two fire modes: any other ability started on a pointer of ours is refused here (it
 * never reaches the game), and logged ("pointer: refused ability N"). Other entities and the vanilla remote are untouched. */
static volatile LONG g_refusedAbl, g_refusedN, g_refusedEnt;
static void OnStartAbility(void* abilities, uint32_t entity, uint32_t ability, uint32_t mode, float speed)
{
    if (ability != 0 && (ability == g_ablM1 || ability == g_ablM2))
    {
        /* 1.1.0: in co-op the game starts a teammate's fire modes here too: only the pointer in YOUR hand is your press */
        if (g_netRole == 0 || (LONG)entity == g_held)
        {
            InterlockedExchange(&g_ablEnt, (LONG)entity); InterlockedExchange(&g_ablId, (LONG)ability); InterlockedIncrement(&g_ablSeen);
        }
    }
    else if (ability == MS_USE_UP_ABILITY && Carries(entity))
    {
        InterlockedExchange(&g_refusedAbl, (LONG)ability); InterlockedExchange(&g_refusedEnt, (LONG)entity); InterlockedIncrement(&g_refusedN);
        InterlockedIncrement(&g_ablCalls);
        return;
    }
    else if (g_pointer && entity != 0 && entity != 0xFFFFFFFFu && ResourceOf(entity) == (uint64_t)g_pointer)
    {
        InterlockedExchange(&g_refusedAbl, (LONG)ability); InterlockedExchange(&g_refusedEnt, (LONG)entity); InterlockedIncrement(&g_refusedN);
        InterlockedIncrement(&g_ablCalls);
        return;
    }
    InterlockedIncrement(&g_ablCalls);
    g_startNext(abilities, entity, ability, mode, speed);
}
/* Its laser: on, and the point it marks. 0: it does not read. */
static int Laser(uint32_t pointer, int* on, float p[3])
{
    uintptr_t lasers = 0, ons = 0, points = 0; uint32_t i = 0, fx = 0; uint8_t b = 0, lit = 0;
    if (!g_game || !Rd(g_game + G_LASERS, &lasers, 8) || !lasers || !MapFind(lasers + 0x30, pointer, &i) || i > 65535 || !Rd(lasers + 0x60, &ons, 8) ||
        !Rd(lasers + 0x58, &points, 8) || !Rd(ons + i, &b, 1) || !Rd(points + (uintptr_t)i * 0x38 + 0x2C, p, 12)) return 0;
    *on = b != 0;
    /* 0.3.0: the game's own state of it (the laser update 0x9BF6D0: instance +0 lit once its holder check 0x9BF1F0 passes, +4 how many
     * beam effects it made): why its beam never showed on our pointer, for the next fix */
    if (Rd(points + (uintptr_t)i * 0x38, &lit, 1) && Rd(points + (uintptr_t)i * 0x38 + 4, &fx, 4))
    {
        static uint32_t said = 0xFFFFFFFFu; static int lines; uint32_t now = (uint32_t)b | (uint32_t)lit << 8 | fx << 16;
        if (now != said && lines < 30) { lines++; said = now; HF_API(g_mod)->log(g_mod, "laser (game's own): asked %u, lit %u, beam effects %u", b, lit, fx); }
    }
    return 1;
}
/* A place on a mission map (Utility-Slot's silo_plausible), and not the empty (0, 0, 0) */
static int Plausible(const float p[3])
{
    if (!Finite(p, 3)) return 0;
    if (fabsf(p[0]) < 0.5f && fabsf(p[1]) < 0.5f && fabsf(p[2]) < 0.5f) return 0;
    return fabsf(p[0]) < 20000.0f && fabsf(p[1]) < 20000.0f && p[2] > -500.0f && p[2] < 3000.0f;
}

/* ---- the missiles in the air ---- */
/* review 0.5.1: an M2 scatter offset lies ACROSS the surface the dot is on (n): flat on the ground, upright on a wall. A flat
 * scatter on a wall put half the points in the air in front of it, where a missile would turn back and circle. */
__attribute__((unused)) static void ScatterOn(const float n[3], float a, float r, float out[3])   /* 0.5.4: M2 uses GridOn; kept for the test */
{
    float t1[3] = {-n[1], n[0], 0}, l = sqrtf(t1[0] * t1[0] + t1[1] * t1[1]);                 /* n x up: level, along the surface */
    if (!(l > 0.2f)) { t1[0] = 1; t1[1] = 0; l = 1; }                                       /* ground (or a ceiling): any level axis */
    for (int k = 0; k < 3; k++) t1[k] /= l;
    float t2[3] = {n[1] * t1[2] - n[2] * t1[1], n[2] * t1[0] - n[0] * t1[2], n[0] * t1[1] - n[1] * t1[0]};
    for (int k = 0; k < 3; k++) out[k] = r * (cosf(a) * t1[k] + sinf(a) * t2[k]);
    if (!(isfinite(out[0]) && isfinite(out[1]) && isfinite(out[2]))) out[0] = out[1] = out[2] = 0;
}
/* 0.5.4 (user 12-17: "make the salvo spread out in a rectangle"): M2's missiles land on a MS_M2_COLS x MS_M2_ROWS grid, MS_M2_GAP
 * apart, across the surface the dot is on: its width square to your line of fire (d: you -> the mark), its depth along it (on a wall:
 * width level along the wall, depth up it). The cells go in a spread-out order, so a pack with fewer than 12 still covers the area. */
static void GridOn(const float n[3], const float d[3], int i, float out[3])
{
    static const int order[12] = {5, 2, 11, 0, 8, 3, 9, 6, 1, 10, 4, 7};
    int cells = MS_M2_COLS * MS_M2_ROWS, c = cells == 12 ? order[i % 12] : i % cells, col = c % MS_M2_COLS, row = c / MS_M2_COLS;
    float t1[3] = {n[1] * d[2] - n[2] * d[1], n[2] * d[0] - n[0] * d[2], n[0] * d[1] - n[1] * d[0]}, l = Len3(t1);   /* n x d: across */
    if (!(l > 0.2f * (Len3(d) > 1e-3f ? Len3(d) : 1.0f))) { t1[0] = -n[1]; t1[1] = n[0]; t1[2] = 0; l = Len3(t1); }         /* facing it: level along it */
    if (!(l > 0.2f)) { t1[0] = 1; t1[1] = 0; t1[2] = 0; l = 1; }
    for (int k = 0; k < 3; k++) t1[k] /= l;
    float t2[3] = {t1[1] * n[2] - t1[2] * n[1], t1[2] * n[0] - t1[0] * n[2], t1[0] * n[1] - t1[1] * n[0]};          /* t1 x n: depth */
    float a = ((float)col - 0.5f * (float)(MS_M2_COLS - 1)) * MS_M2_GAP, b = ((float)row - 0.5f * (float)(MS_M2_ROWS - 1)) * MS_M2_GAP;
    for (int k = 0; k < 3; k++) out[k] = a * t1[k] + b * t2[k];
    if (!(isfinite(out[0]) && isfinite(out[1]) && isfinite(out[2]))) out[0] = out[1] = out[2] = 0;
}
/* 0.5.6 (play 12-17: "aimed at my feet, rocket went straight up into oblivion": 4 missiles marked 0.8-1.6 m from you were within
 * MS_COAST_R of their point as they left the tube, stopped steering at once and flew 600 m up, 0 turns): it flies straight on only
 * when it is also heading at its point (within 30 deg): a missile about to pass it, never one that still has to turn round */
static int Coasts(const float at[3], const float aim[3], const float vel[3])
{
    float d[3] = {aim[0] - at[0], aim[1] - at[1], aim[2] - at[2]}, dl = Len3(d), vl = Len3(vel);
    if (!(dl < MS_COAST_R)) return 0;
    if (dl < 0.05f) return 1;
    return vl > 1e-3f && (d[0] * vel[0] + d[1] * vel[1] + d[2] * vel[2]) > 0.866f * dl * vl;
}
typedef struct { int slot; float age, flown, from[3], at[3], mark[3], ring[3]; int follow, turned, chk, coast; float p0[3], a0, cmd, loft; uint32_t trackE; float trackOff[3], tPrev[3], tVel[3]; int tHave; uint32_t type; uint64_t peer; } Missile;      /* slot -1: asked for, not seen yet; type: the real missile or the ghost; peer: 0 yours, else that teammate's */
static Missile g_air[MS_AIR]; static int g_airN;
static struct { uintptr_t sys; uint32_t counter; int held, lines; long ended; } g_pool;
static int g_follow;                         /* the press the laser still steers (M1 held), 0 none */
static float g_live[3], g_liveN[3] = {0, 0, 1}; static int g_liveOk;  /* the laser's live point while that press holds */
static MsLock g_liveLock;                    /* 0.5.5: the enemy that live point is on (0 none): the missile rides on it once let go */
#include "ms_aim.h"
static int g_ownAim, g_beamOn; static float g_beamP[3];   /* 0.3.1: our own laser aims this update; what the beam shows */

/* Turns v towards `to` by at most `angle` radians, keeping its length (Backhand's BhTurn) */
static void Turn(float v[3], const float to[3], float angle)
{
    float speed = Len3(v), far_ = Len3(to), a[3], b[3], side[3], c = 0, l;
    if (!(speed > 1e-3f) || !(far_ > 1e-3f) || !(angle > 0)) return;
    for (int k = 0; k < 3; k++) { a[k] = v[k] / speed; b[k] = to[k] / far_; c += a[k] * b[k]; }
    c = c < -1 ? -1 : c > 1 ? 1 : c;
    if (angle >= acosf(c)) { for (int k = 0; k < 3; k++) v[k] = b[k] * speed; return; }
    for (int k = 0; k < 3; k++) side[k] = b[k] - a[k] * c;
    if ((l = Len3(side)) < 1e-3f) { side[0] = 1; side[1] = side[2] = 0; l = 1; }
    for (int k = 0; k < 3; k++) v[k] = (a[k] * cosf(angle) + side[k] / l * sinf(angle)) * speed;
}
/* 0.4.0 hot launch: the speed a missile should have this long after it left (Pool and the offline flight test both use it) */
static int g_noBoost;                        /* the game does not keep a speed we write: every missile leaves at MS_SPEED */
static float BoostSpeed(float age)
{
    if (!MS_HOT_LAUNCH || g_noBoost || age >= MS_BOOST_TIME) return MS_SPEED;
    return MS_SPEED_START + (MS_SPEED - MS_SPEED_START) * (age > 0 ? age / MS_BOOST_TIME : 0);
}
/* 0.4.0: when it may turn: once it climbed MS_CLIMB (MS_CLIMB_NEAR to a near mark), or took too long; once it turned it keeps turning */
static int TurnNow(const float from[3], const float at[3], const float aim[3], float age, int turned)
{
    float dx = aim[0] - from[0], dy = aim[1] - from[1], climb = dx * dx + dy * dy < MS_NEAR_FLAT * MS_NEAR_FLAT ? MS_CLIMB_NEAR : MS_CLIMB;
    return turned || at[2] - from[2] >= climb || age > climb / MS_SPEED + 0.3f + (MS_HOT_LAUNCH ? 0.5f * MS_BOOST_TIME : 0);
}
/* 0.5.0: one step of a missile's flight (Pool, and the offline flight test): v is steered and set to the speed it should have now.
 * turning: 1 once it is past its straight climb. Returns the speed it was given. */
/* revision 12-17: how much of the top-attack loft a mark gets from the surface it is on: flat ground 1 (dives from above), a wall 0
 * (flies straight in), a slope between */
static float LoftOf(const float n[3])
{
    float l = Len3(n); if (!Finite(n, 3) || !(l > 0.5f && l < 1.5f)) return 1.0f;
    float z = (n[2] / l - MS_LOFT_WALL) / (MS_LOFT_FLOOR - MS_LOFT_WALL);
    return z < 0 ? 0 : z > 1 ? 1 : z;
}
static float Steer(float v[3], const float at[3], const float from[3], const float aim[3], float loftScale, float age, int turned, int* turning, float dt)
{
    float have = Len3(v), boost = BoostSpeed(age), want = boost;
    *turning = TurnNow(from, at, aim, age, turned);
    if (*turning)
    {
        float dx = aim[0] - at[0], dy = aim[1] - at[1], flat = sqrtf(dx * dx + dy * dy), loft = MS_LOFT_K * flat;
        if (loft > MS_LOFT_MAX) loft = MS_LOFT_MAX;
        loft *= loftScale;
        float to[3] = {dx, dy, aim[2] + loft - at[2]}, tl = Len3(to), c = 1;
        if (have > 1e-3f && tl > 1e-3f) { c = (v[0] * to[0] + v[1] * to[1] + v[2] * to[2]) / (have * tl); c = c < -1 ? -1 : c > 1 ? 1 : c; }
        float off = acosf(c) / (MS_BLEND_ANGLE * MS_RAD); if (off > 1) off = 1;
        Turn(v, to, (MS_TURN_ALIGNED + (MS_TURN - MS_TURN_ALIGNED) * off) * MS_RAD * dt);
        float cruise = MS_SPEED + (MS_SPEED_TURN - MS_SPEED) * off, step = MS_ACCEL * dt;
        if (cruise > boost) cruise = boost;
        want = have + (cruise - have > step ? step : cruise - have < -step ? -step : cruise - have);
    }
    if (have > 1e-3f && want > 1e-3f) for (int k = 0; k < 3; k++) v[k] *= want / have;
    return want;
}
#include "ms_net.h"
static void Pool(float dt)
{
    const HfApi* hf = HF_API(g_mod); uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(g_mod); uint8_t running = 0; uint32_t counter = 0;
    if (sys == 0 || !Rd(sys + PS_RUNNING, &running, 1) || running != 1 || !Rd(sys + PS_COUNTER, &counter, 4)) return;      /* a passing hiccup: the missiles are kept */
    if (!g_pool.held || g_pool.sys != sys) { g_pool.sys = sys; g_pool.counter = counter; g_pool.held = 1; g_airN = 0; return; }
    uint32_t n = counter - g_pool.counter, from = g_pool.counter; g_pool.counter = counter;
    if (n > PS_SLOTS) n = 0;
    if (n > 256) { from += n - 256; n = 256; }
    for (uint32_t i = 0; i < n && g_airN > 0; i++)                           /* new shots: each takes the ask that left from nearest it */
    {
        int slot = (int)((from + i) & (PS_SLOTS - 1)), k = -1; uint32_t type = 0; float f[14], near_ = 12.0f + MS_SPEED * dt;
        if (!Rd(sys + PS_TYPE + (uintptr_t)slot * 4u, &type, 4) || type == 0 || (type != g_missile && type != g_ghost) || !Rd(sys + PS_FLIGHT + (uintptr_t)slot * 0x70u, f, sizeof f) || !Finite(f, 6)) continue;
        for (int j = 0; j < g_airN; j++) if (g_air[j].slot == -1 && g_air[j].type == type) { float d = Dist3(g_air[j].from, f); if (d < near_) { near_ = d; k = j; } }
        if (k < 0) continue;
        g_air[k].slot = slot; g_air[k].flown = f[12]; g_air[k].age = 0;
        if (g_pool.lines++ < 40) hf->log(g_mod, "missile: in the air (slot %d), %.0f m/s", slot, (double)Len3(f + 3));
    }
    for (int i = 0; i < g_airN;)
    {
        Missile* m = &g_air[i]; uintptr_t flight = sys + PS_FLIGHT + (uintptr_t)m->slot * 0x70u; uint32_t type = 0; uint16_t flags = 0; float f[14], aim[3], v[3];
        m->age += dt;
        if (m->slot < 0)
        {
            if (m->age > 2.0f) { if (g_pool.lines++ < 120) hf->log(g_mod, "missile: one asked for never showed up"); g_air[i] = g_air[--g_airN]; continue; }
            i++; continue;
        }
        if (!Rd(sys + PS_TYPE + (uintptr_t)m->slot * 4u, &type, 4) || type != m->type || !Rd(sys + PS_FLAGS + (uintptr_t)m->slot * 2u, &flags, 2) || !(flags & 2) || (flags & 1) ||
            !Rd(flight, f, sizeof f) || !Finite(f, 6) || !isfinite(f[12]) || f[12] < m->flown)
        {
            g_pool.ended++;
            /* review 12-16: where it ended against its mark (ahead of / short of it along its way, sideways, above / below), to see
             * whether a miss hit something on the way or flew past */
            float dx = m->at[0] - m->mark[0] - m->ring[0], dy = m->at[1] - m->mark[1] - m->ring[1], dz = m->at[2] - m->mark[2] - m->ring[2];
            if (g_pool.lines++ < 200) hf->log(g_mod, "missile: ended after %.2f s, %.0f m flown, %.1f m from its mark (flat %.1f m, %+.1f m up), at (%.1f, %.1f, %.1f), mark (%.1f, %.1f, %.1f), left from (%.1f, %.1f, %.1f)%s, turned %d times (%ld so far)%s",
                (double)m->age, (double)m->flown, (double)Dist3(m->at, m->mark), (double)sqrtf(dx * dx + dy * dy), (double)dz, (double)m->at[0], (double)m->at[1], (double)m->at[2],
                (double)m->mark[0], (double)m->mark[1], (double)m->mark[2], (double)m->from[0], (double)m->from[1], (double)m->from[2], m->follow ? ", following the laser" : m->trackE ? ", riding on an enemy" : "", m->turned, g_pool.ended, m->peer ? m->type == g_missile ? " [a teammate's, fired here]" : " [a teammate's, shown here]" : m->type != g_missile ? " [yours, the host's is the real one]" : "");
            { float r[3]; if (m->trackE && LockWorld(m->trackE, m->trackOff, r) && g_pool.lines++ < 200)          /* 0.5.6: how near the enemy it ended */
                hf->log(g_mod, "missile: its enemy %u's locked point is %.1f m from where it ended (enemy moving %.1f m/s)", m->trackE, (double)Dist3(m->at, r), (double)Len3(m->tVel));
              if (m->peer && m->type == g_missile && m->trackE && LockWorld(m->trackE, m->trackOff, r)) FriendEnded(Dist3(m->at, r) < 2.5f); }
            g_air[i] = g_air[--g_airN]; continue;
        }
        /* debug 12-17: no mod of ours ever wrote a speed other than its row's. Measured by where it goes (0.2 s after the boost): if
         * two missiles fly well under MS_SPEED, the game keeps the row's 20 m/s: the row goes back to MS_SPEED, no more boost. */
        if (MS_HOT_LAUNCH && !g_noBoost && m->chk == 0 && m->age >= MS_BOOST_TIME + 0.1f) { memcpy(m->p0, f, 12); m->a0 = m->age; m->cmd = 0; m->chk = 1; }
        else if (m->chk == 1 && m->age >= m->a0 + 0.2f)
        {
            /* 0.5.0: against the speeds it was given (it slows in hard turns now), not a flat MS_SPEED */
            float flies = Dist3(f, m->p0) / (m->age - m->a0), given = m->cmd / (m->age - m->a0); static int bad, said;
            m->chk = 2;
            if (said++ < 12) hf->log(g_mod, "boost: a missile flies %.0f m/s %.2f s after it left (it was given %.0f)", (double)flies, (double)m->age, (double)given);
            if (flies < 0.6f * given && ++bad >= 2 && !g_noBoost)
            {
                HfProjectileSettings* row = (HfProjectileSettings*)hf->projectile_row(g_missile), *ghost = g_ghost ? (HfProjectileSettings*)hf->projectile_row(g_ghost) : NULL;
                if (ghost != NULL && ghost->type == g_ghost) ghost->velocity = MS_SPEED;
                g_noBoost = 1; if (row != NULL && row->type == g_missile) row->velocity = MS_SPEED;
                hf->log(g_mod, "boost: the game does NOT keep the speed we write (%.0f m/s): OFF, missiles leave at %.0f m/s from now on%s", (double)flies, (double)MS_SPEED,
                    row != NULL && row->type == g_missile ? "" : " (its row does not read: they may stay slow)");
            }
        }
        m->flown = f[12]; memcpy(m->at, f, 12);
        MsMate* mate = m->peer ? MateOf(m->peer) : NULL;                                 /* 1.1.0: a teammate's missile follows THEIR laser */
        if (m->peer && m->follow && mate && m->follow == mate->follow) { memcpy(m->mark, mate->live, 12); m->loft = mate->liveLoft; }
        else if (!m->peer && m->follow && m->follow == g_follow) { if (g_liveOk) { memcpy(m->mark, g_live, 12); m->loft = LoftOf(g_liveN); } }  /* M1 held: the live laser (a frame without it keeps the mark) */
        else
        {
            if (m->follow) { const MsLock* on = m->peer ? mate ? &mate->lock : NULL : &g_liveLock; m->trackE = on ? on->e : 0; if (on) memcpy(m->trackOff, on->off, 12);              /* let go: it keeps the last mark, */
                             if (m->trackE && g_pool.lines++ < 200) hf->log(g_mod, "missile: let go on enemy %u: it rides on it", m->trackE); }   /* on the enemy it was on */
            m->follow = 0;
        }
        if (!m->follow && m->trackE && !m->coast)                                                 /* 0.5.5: the mark rides on its enemy */
        {
            float r[3];
            if (LockWorld(m->trackE, m->trackOff, r))
            {
                /* 0.5.6 (play 12-17: "missed the alpha commander 2 times"; a locked missile fired 7 m away ended 3 m behind the bug): it aims
                 * where the enemy will be when it gets there: the enemy's speed (smoothed over updates, at most 30 m/s) times the time to
                 * it at the missile's own speed, at most MS_LEAD_MAX */
                if (m->tHave && dt > 1e-4f) for (int k = 0; k < 3; k++) { float vk = (r[k] - m->tPrev[k]) / dt; m->tVel[k] = m->tHave > 1 ? 0.7f * m->tVel[k] + 0.3f * vk : vk; }
                memcpy(m->tPrev, r, 12); if (m->tHave < 2) m->tHave++;
                float vl = Len3(m->tVel), sp = Len3(f + 3), t = sp > 5.0f ? Dist3(f, r) / sp : 0.0f;
                if (vl > 30.0f) for (int k = 0; k < 3; k++) m->tVel[k] *= 30.0f / vl;
                if (t > MS_LEAD_MAX) t = MS_LEAD_MAX;
                for (int k = 0; k < 3; k++) m->mark[k] = r[k] + (m->tHave >= 2 ? m->tVel[k] * t : 0.0f);
            }
            else { if (g_pool.lines++ < 200) hf->log(g_mod, "missile: its enemy %u no longer reads: it keeps the last mark", m->trackE); m->trackE = 0; }
        }
        aim[0] = m->mark[0] + m->ring[0]; aim[1] = m->mark[1] + m->ring[1]; aim[2] = m->mark[2] + m->ring[2];
        /* review 0.5.1: within MS_COAST_R of its point it stops steering and flies straight on: a missile that passes its point without
         * touching anything (a scatter point in the air, a dot on a thin branch) goes on and hits what is behind, never circles it */
        if (!m->coast && Coasts(f, aim, f + 3)) { m->coast = 1; if (g_pool.lines++ < 200) hf->log(g_mod, "missile: %.1f m from its point: flies straight on from here", (double)Dist3(f, aim)); }
        if (m->coast) { i++; continue; }
        for (int k = 0; k < 3; k++) v[k] = f[3 + k];
        int turn = 0; float was = Len3(v), want = Steer(v, f, m->from, aim, m->loft, m->age, m->turned, &turn, dt);   /* 0.5.0 Silo-style seeker */
        if (m->chk == 1) m->cmd += want * dt;
        if ((turn || fabsf(was - want) > 0.05f) && Finite(v, 3) && hf->write(flight + 0x0Cu, v, 12) == 0 && turn) m->turned++;
        i++;
    }
}

/* ---- firing ---- */
static struct { uint32_t pointer; int on, wasOn, have, presses, haveMark, everMode, refusals, salvoSaid; float offFor; uint32_t seen; ULONGLONG pressAt, lastFire; int pressMode, pressOpen; float last[3], before[3], lastN[3];
                int salvoLeft, salvoN, salvoI; float salvoMark[3], salvoNrm[3], salvoDir[3], salvoWait, m1Wait; int lines;
                int lastDyn; uint32_t lastUnit; MsLock salvoLock; float lastLockP[3]; } g_aim;
#define AIM_LOG(...) do { if (g_aim.lines < 150) { g_aim.lines++; HF_API(g_mod)->log(g_mod, __VA_ARGS__); } } while (0)

/* One missile up out of the pack. 1: it left. */
/* 0.1.4 (user 12-16: "backblast from the pack ... down at the helldivers feet, just visual effect"): a copy of the GR-8 Recoilless
 * Rifle's backblast explosion (307, BackblastLarge) dealing our own copy of a backblast damage row with everything 0 (damage,
 * demolition, stagger, push, statuses): smoke and flash, nobody is hurt or pushed. At most one per MS_BACKBLAST_GAP. */
static uint32_t g_bbDamage, g_bbBlast, g_tfBlast;
static ULONGLONG g_bbLast;
static uint32_t g_puff; static int g_bbSafe, g_puffQuiet;
/* 1.0.3 (play 12-19: 1.0.2's Explosives Library copy was refused by spawn_explosion: "not one HellForge's catalogue knows the packages
 * of"): HellForge's own copy of the dust burst (add_explosion, its packages known, as the cones were), made quiet on its OWN row as
 * the library does it: +40..+55 the camera-shake list, +64 the audio event (library.cpp, 0.3.0-cookie.7). It shows only once quiet. */
static void PuffQuiet(const HfApi* hf)
{
    uint8_t row[0x48]; uint32_t id = 0;
    if (g_puffQuiet || !g_puff || hf->explosion_row == NULL) return;
    uintptr_t r = hf->explosion_row(g_puff);
    if (!r || hf->read(r, row, sizeof row) != 0) { hf->log(g_mod, "launch puff: its row does not read: no puff"); g_puffQuiet = -1; return; }
    memcpy(&id, row, 4);
    if (id != g_puff) { hf->log(g_mod, "launch puff: row %u is not ours (%u): no puff", id, g_puff); g_puffQuiet = -1; return; }
    uint8_t zero[16] = {0}; uint32_t ev = 0; memcpy(&ev, row + 64, 4);
    if (hf->write(r + 40, zero, 16) != 0 || hf->write(r + 64, zero, 4) != 0) { hf->log(g_mod, "launch puff: its row cannot be written: no puff"); g_puffQuiet = -1; return; }
    g_puffQuiet = 1;
    hf->log(g_mod, "launch puff: type %u (a copy of %u, zero damage) made quiet: camera shake off, sound %08x off", g_puff, MS_PUFF_LOOK, ev);
}
static void Puff(const float at[3])
{
    const HfApi* hf = HF_API(g_mod); static int said; ULONGLONG now = GetTickCount64();
    if (g_puffQuiet != 1 || !g_bbSafe || hf->spawn_explosion == NULL || now - g_bbLast < (ULONGLONG)(MS_BACKBLAST_GAP * 1000.0f)) return;
    int got = hf->spawn_explosion(g_mod, g_puff, at);
    if (got == HF_ACT_DONE || got == HF_ACT_REQUESTED || got == HF_ACT_QUEUED) { g_bbLast = now; if (!said) { said = 1; hf->log(g_mod, "launch puff: the first one is out"); } }
    else if (got != HF_ACT_WAITING) { g_puffQuiet = -1; hf->log(g_mod, "launch puff: refused (%d: %s): no puff from now on (user 12-19: keep the launch as it looks now)", got, hf->last_log(g_mod)); }
}
/* 0.4.0 hot launch (user 12-17 picked the clip): the motor lights in the tube: a flash and a soot puff at the mouth, every missile
 * (a copy of the Commando's backblast on the same all-zero damage row: nobody is hurt or pushed) */
static void TubeFlash(const float at[3])
{
    const HfApi* hf = HF_API(g_mod); static int said, waits;
    if (!MS_TUBE_FLASH || !g_tfBlast || hf->spawn_explosion == NULL) return;
    int got = hf->spawn_explosion(g_mod, g_tfBlast, at);
    if (got == HF_ACT_WAITING) { if (waits++ < 3) hf->log(g_mod, "tube flash: its packages are loading (this one is skipped)"); }
    else if (got != HF_ACT_DONE && got != HF_ACT_REQUESTED && got != HF_ACT_QUEUED && said++ < 5) hf->log(g_mod, "tube flash: refused (%d: %s)", got, hf->last_log(g_mod));
}
static void Backblast(uint32_t me)
{
    const HfApi* hf = HF_API(g_mod); float feet[3]; ULONGLONG now = GetTickCount64(); static int said;
    if (!MS_BACKBLAST || !g_bbBlast || hf->spawn_explosion == NULL || now - g_bbLast < (ULONGLONG)(MS_BACKBLAST_GAP * 1000.0f) || !PlaceOf(me, feet)) return;
    feet[2] += MS_BACKBLAST_DOWN;
    int got = hf->spawn_explosion(g_mod, g_bbBlast, feet);
    if (got == HF_ACT_DONE || got == HF_ACT_REQUESTED || got == HF_ACT_QUEUED) g_bbLast = now;
    else if (got != HF_ACT_WAITING && said++ < 5) hf->log(g_mod, "backblast: refused (%d: %s)", got, hf->last_log(g_mod));
}
static int Launch(uint32_t me, uint32_t pack, const float mark[3], const float nrm[3], const float ring[3], int follow, const MsLock* lock, int* rounds, uintptr_t where)
{
    const HfApi* hf = HF_API(g_mod); float at[3], up[3] = {0, 0, 1}, feet[3], vent[3]; int haveVent = 0;
    static int told;
    if (*rounds <= 0 || g_airN >= MS_AIR || !g_missile) return 0;
    /* 0.3.0 (play 12-16: "rockets dont fly from the pack"; they left 2.07 m over the feet): out of the tube top of the cell that
     * empties (cell 0 first, its lid opens as the count drops), along the pack's own up, MS_TUBE_CLEAR over the mouth */
    float w13[16]; int cell = (int)MS_FULL - *rounds; cell = cell < 0 ? 0 : cell >= MS_PACK_LIDS ? MS_PACK_LIDS - 1 : cell;
    if (EntityNodeWorld(pack, 13, w13))
    {
        float ul = sqrtf(w13[8] * w13[8] + w13[9] * w13[9] + w13[10] * w13[10]);
        if (ul > 0.5f && ul < 2.0f && w13[10] / ul > 0.3f) for (int j = 0; j < 3; j++) up[j] = w13[8 + j] / ul;
        for (int j = 0; j < 3; j++) at[j] = w13[12 + j] + kPackTubeTop[cell][0] * w13[j] + kPackTubeTop[cell][1] * w13[4 + j] + kPackTubeTop[cell][2] * w13[8 + j] + up[j] * MS_TUBE_CLEAR;
        if (MS_VENT_FLASH)                                                     /* 0.5.8: the flash leaves from a port under the pack */
        {
            float sx = (cell & 1) ? -MS_VENT_X : MS_VENT_X;
            for (int j = 0; j < 3; j++) vent[j] = w13[12 + j] + sx * w13[j] + MS_VENT_Y * w13[4 + j] + MS_VENT_Z * w13[8 + j];
            haveVent = 1;
        }
    }
    else if (PlaceOf(pack, at)) at[2] += MS_LAUNCH_UP;
    else if (PlaceOf(me, at)) at[2] += 2.1f;
    else { if (g_aim.refusals++ < 10) AIM_LOG("fire: neither the pack nor you can be found in the world: nothing leaves"); return 0; }
    if (!told++ && PlaceOf(me, feet)) hf->log(g_mod, "fire: the first missile leaves cell %d's tube, %.2f m over your feet, heading (%.2f, %.2f, %.2f)", cell, (double)(at[2] - feet[2]), (double)up[0], (double)up[1], (double)up[2]);
    /* 1.1.0: joined to a friend, the host fires the real one (it is told, it answers); here flies a ghost of it that hurts nothing */
    int joined = NetJoined(), flies = 1, got;
    if (joined)
    {
        if (!NetHostFires()) { if (g_aim.refusals++ < 10) AIM_LOG("fire: the host's Hailstorm does not answer: nothing leaves, no missile is spent"); return 0; }
        if (!NetShot(me, pack, at, up, mark, LoftOf(nrm), ring, follow, lock, *rounds - 1, cell)) { if (g_aim.refusals++ < 10) AIM_LOG("fire: the host could not be told: nothing leaves"); return 0; }
        if (!(flies = GhostFire(at, up, me)) && !g_net.ghostSaid++) NET_LOG("co-op: your own missile could not be shown here (the host still fires it)");
        got = HF_ACT_DONE;
    }
    else got = hf->spawn_projectile(g_mod, g_missile, at, up);
    if (got == HF_ACT_WAITING) return 2;                                      /* its packages are loading: ask again */
    if (got != HF_ACT_DONE && got != HF_ACT_REQUESTED && got != HF_ACT_QUEUED) { if (g_aim.refusals++ < 10) AIM_LOG("fire: refused (%d: %s)", got, hf->last_log(g_mod)); return 0; }
    if (flies)
    {
    Missile* m = &g_air[g_airN++]; memset(m, 0, sizeof *m); m->slot = -1; m->type = joined ? g_ghost : g_missile; memcpy(m->from, at, 12); memcpy(m->at, at, 12); memcpy(m->mark, mark, 12); m->loft = LoftOf(nrm);
    memcpy(m->ring, ring, 12); m->follow = follow;
    if (lock != NULL && lock->e) { m->trackE = lock->e; memcpy(m->trackOff, lock->off, 12); }
    }
    uint32_t left = (uint32_t)(*rounds - 1);
    if (hf->write(where, &left, 4) != 0) AIM_LOG("fire: the pack's count cannot be written");
    *rounds = (int)left;
    if (!joined) NetShot(me, pack, at, up, mark, LoftOf(nrm), ring, follow, lock, (int)left, cell);      /* hosting: the others see it (alone: nothing is sent) */
    if (haveVent) { static int said; if (!said++ && PlaceOf(me, feet)) hf->log(g_mod, "fire: the launch flash leaves the port under the pack, %.2f m over your feet (the tube mouth is %.2f m)", (double)(vent[2] - feet[2]), (double)(at[2] - feet[2])); }
    if (joined) {}                                                              /* 1.1.0: explosions are the host's to spawn; asked here, one refusal would end the puff for good */
    else if (MS_PUFF) Puff(haveVent ? vent : at);                              /* 1.0.2: a round puff, not the cones */
    else { TubeFlash(haveVent ? vent : at); Backblast(me); }
    { static unsigned clip; MsSound((int)(clip++ % MSS_CLIPS), 1.0f); }    /* 0.3.1: the launch heard (ms_sound.h) */
    return 1;
}
#include "ms_mates.h"
/* Every game update with the pointer in hand (pointer 0: not in hand). */
#include "ms_input.h"
/* 0.3.3 (play 12-16: "laser pointer is on all the time"): you aim = the right mouse button held while the game's window is in front.
 * The beam and dot show only then; a press from the hip still fires at the crosshair. */
static int AimHeld(void) { return KeyHeld(VK_RBUTTON); }
/* 0.5.1 (play 12-17: "laser pointer kept tracking as long as right click was held instead of left click"): as the Solo Silo's remote,
 * the missile follows the laser while FIRE is held (left mouse, or 1.1.1 your Fire action: ms_input.h); the laser shows while you aim or hold fire */
static int FireHeld(void) { return g_in.fire; }
static void Aim(uint32_t me, uint32_t pack, uint32_t pointer, float dt)
{
    const HfApi* hf = HF_API(g_mod); ULONGLONG now = GetTickCount64(); uintptr_t where = 0; float p[3] = {0}, feet[3]; int on = 0, reads;
    int rounds = pack ? RoundsIn(pack, &where) : -1;
    if (pointer != g_aim.pointer)
    {
        if (pointer) AIM_LOG("pointer %u in your hand (%s on your back, %d missiles)", pointer, pack ? "the pack" : "NO pack", rounds);
        else if (g_aim.pointer) AIM_LOG("pointer %u left your hand", g_aim.pointer);
        g_aim.pointer = pointer; g_aim.pressOpen = 0; g_aim.wasOn = 0; g_aim.have = 0; g_aim.haveMark = 0; g_follow = 0; g_liveOk = 0; g_aim.seen = (uint32_t)g_ablSeen;
    }
    g_aim.m1Wait -= dt; g_aim.salvoWait -= dt;
    if (g_aim.salvoLeft > 0 && NetJoined() && !NetHostFires()) { AIM_LOG("M2: salvo stopped, the host's Hailstorm does not answer: %d missile(s) stay in the pack", rounds); g_aim.salvoLeft = 0; }
    /* an M2 salvo goes on while the pointer is out of hand too: it was ordered */
    if (g_aim.salvoLeft > 0 && g_aim.salvoWait <= 0 && pack && rounds > 0)
    {
        /* 0.5.4: each onto its cell of the rectangle (GridOn); 0.5.1's random 1.5 m scatter before */
        float ring[3], r[3]; GridOn(g_aim.salvoNrm, g_aim.salvoDir, g_aim.salvoI, ring);
        if (g_aim.salvoLock.e && LockWorld(g_aim.salvoLock.e, g_aim.salvoLock.off, r)) memcpy(g_aim.salvoMark, r, 12);   /* 0.5.5: on its enemy */
        if (Launch(me, pack, g_aim.salvoMark, g_aim.salvoNrm, ring, 0, &g_aim.salvoLock, &rounds, where) == 1) { g_aim.salvoI++; g_aim.salvoLeft--; g_aim.salvoWait = MS_M2_EVERY; if (!g_aim.salvoLeft) AIM_LOG("M2: salvo out, %d left", rounds); }
        else g_aim.salvoWait = 0.15f;
    }
    if (g_aim.salvoLeft > 0 && (!pack || rounds <= 0)) { AIM_LOG("M2: salvo stopped, %s", pack ? "the pack is empty" : "the pack left your back"); g_aim.salvoLeft = 0; }
    g_beamOn = 0;
    if (!pointer) return;
    /* 0.3.1: our own laser (ms_aim.h) while it reads; else the game's, as in 0.3.0 */
    int own = AimOwn(me, pointer, p);
    if (own >= 0) { reads = 1; on = own == 1; if (!g_ownAim) AIM_LOG("pointer: our own laser aims (the crosshair)"); g_ownAim = 1; }
    else { if (g_ownAim) AIM_LOG("pointer: our own laser does not read: the game's laser aims"); g_ownAim = 0; reads = Laser(pointer, &on, p); }
    InLook(me);
    int aiming = MS_LASER_WHILE_AIMING ? AimHeld() : 1, firing = FireHeld(), shows = MS_LASER_ON_CLICK ? firing : (aiming || firing);
    { static int was = -1, said; if (aiming != was) { if (said++ < 40) AIM_LOG("pointer: %s (camera fov %.3f)", aiming ? "aiming: the laser shows" : "not aiming: the laser hidden", (double)AimFov()); was = aiming; } }
    /* 1.0.2 (play 12-19: "gun too close in the face", no reticle): where the game's eye really is, in the pointer's own frame (node 10:
     * x across, y forward, z up; our sight node 12 is meant at (0, MS_SIGHT_Y, 0.186)), 0.4 s after aiming starts or stops, and the
     * camera's forward there: the next sight move is measured, not guessed */
    {
        static ULONGLONG since; static int last = -1, said; ULONGLONG t = GetTickCount64();
        if (aiming != last) { last = aiming; since = t; }
        if (since && t - since > 400 && said < 24)
        {
            float cw[16], pw[16], sw[16], d[3], e[3] = {0, 0, 0}, f[3] = {0, 0, 0}, sl[3] = {0, 0, 0}; since = 0;
            if (g_own.cam != NULL && AimCamWorld(g_own.cam, cw) && EntityNodeWorld(pointer, 10, pw))
            {
                int hs = EntityNodeWorld(pointer, 12, sw);
                for (int k = 0; k < 3; k++)
                {
                    float l = sqrtf(pw[4 * k] * pw[4 * k] + pw[4 * k + 1] * pw[4 * k + 1] + pw[4 * k + 2] * pw[4 * k + 2]); if (l < 1e-6f) l = 1;
                    for (int j = 0; j < 3; j++) d[j] = cw[12 + j] - pw[12 + j];
                    e[k] = (d[0] * pw[4 * k] + d[1] * pw[4 * k + 1] + d[2] * pw[4 * k + 2]) / (l * l);
                    int a = g_own.axis >= 0 && g_own.axis < 3 ? g_own.axis : 1; float sg = g_own.sign != 0 ? g_own.sign : 1;
                    float cl = sqrtf(cw[4 * a] * cw[4 * a] + cw[4 * a + 1] * cw[4 * a + 1] + cw[4 * a + 2] * cw[4 * a + 2]); if (cl < 1e-6f) cl = 1;
                    f[k] = sg * (cw[4 * a] * pw[4 * k] + cw[4 * a + 1] * pw[4 * k + 1] + cw[4 * a + 2] * pw[4 * k + 2]) / (l * cl);
                    if (hs) { for (int j = 0; j < 3; j++) d[j] = sw[12 + j] - pw[12 + j]; sl[k] = (d[0] * pw[4 * k] + d[1] * pw[4 * k + 1] + d[2] * pw[4 * k + 2]) / (l * l); }
                }
                said++;
                hf->log(g_mod, "eye probe (%s, fov %.3f): the camera sits at (%.3f, %.3f, %.3f) m in the pointer's frame, looking (%.2f, %.2f, %.2f); our sight node at (%.3f, %.3f, %.3f)%s",
                    aiming ? "aiming" : "not aiming", (double)AimFov(), (double)e[0], (double)e[1], (double)e[2], (double)f[0], (double)f[1], (double)f[2], (double)sl[0], (double)sl[1], (double)sl[2], hs ? "" : " (does not read)");
            }
            else if (said++ < 3) hf->log(g_mod, "eye probe: %s", g_own.cam == NULL ? "no camera yet" : "the camera or the pointer does not read");
        }
    }
    if (reads && on && shows && Plausible(p)) { g_beamOn = 1; memcpy(g_beamP, p, 12); }
    if (!reads && g_aim.lines < 400 && !g_aim.have) { AIM_LOG("pointer %u: its laser does not read", pointer); g_aim.have = -1; }
    if (reads && g_aim.have < 0) g_aim.have = 0;
    /* a press: one of our abilities started on this pointer, or its laser came on */
    LONG seen = g_ablSeen; int mode = -1;
    if ((uint32_t)seen != g_aim.seen) { g_aim.seen = (uint32_t)seen; if ((uint32_t)g_ablEnt == pointer) mode = (uint32_t)g_ablId == g_ablM2 ? 1 : 0; else AIM_LOG("pointer: an ability of ours started on entity %u, not on the pointer in hand", (uint32_t)g_ablEnt); }
    int rise = reads && on && !g_aim.wasOn;
    if (mode >= 0) { uint32_t raw = 0xFFFFFFFFu; int live = PointerMode(pointer, &raw); g_lastMode = mode; g_aim.everMode = 1;
                     AIM_LOG("pointer: fire mode %d (M%d) started; the display's live mode reads %d (value %u)%s", mode, mode + 1, live, raw, live >= 0 && live != mode ? " <- DIFFERS" : ""); }
    if (rise) { g_aim.haveMark = 0; AIM_LOG("pointer: laser on"); }
    /* the laser coming on is a press of its own only while no fire mode was ever seen (the hook missing, or the game not starting our
     * abilities): once one is seen, the fire modes alone are presses */
    int risePress = rise && !g_ownAim && !(g_hooked && g_aim.everMode);   /* 0.3.1: our own laser is always on: only fire modes press */
    if (g_ownAim && !g_hooked) { static int said; if (!said++) AIM_LOG("WARNING: the fire-mode hook is not in: with our own laser no press is seen (set MS_OWN_AIM 0)"); }
    if (g_aim.salvoLeft > 0 && (mode >= 0 || risePress)) { if (!g_aim.salvoSaid++) AIM_LOG("press: a salvo is still leaving: not taken"); mode = -1; risePress = 0; }
    if (!g_aim.pressOpen && (mode >= 0 || risePress) && now - g_aim.pressAt > MS_PRESS_MERGE_MS)
    { g_aim.pressOpen = 1; g_aim.pressAt = now; g_aim.pressMode = mode; memcpy(g_aim.before, g_aim.last, 12); g_aim.presses++; }
    else if (g_aim.pressOpen && mode >= 0 && g_aim.pressMode < 0) g_aim.pressMode = mode;
    /* the mark: a new place on the map while the laser is on; a jump of over 1 km out and not 100 m down, while it stays on, is the skyline */
    int took = 0;
    if (reads && on && Plausible(p))
    {
        if (g_aim.haveMark && Dist3(p, g_aim.last) > MS_SKY_JUMP && p[2] > g_aim.last[2] - 100.0f)
        { static ULONGLONG said; if (now - said > 1000) { said = now; AIM_LOG("pointer: laser point (%.0f, %.0f, %.0f) jumps out and up: the skyline, not taken", (double)p[0], (double)p[1], (double)p[2]); } }
        else { memcpy(g_aim.last, p, 12); g_aim.haveMark = 1; took = 1;
               if (g_ownAim) memcpy(g_aim.lastN, g_aimNrm, 12); else { g_aim.lastN[0] = g_aim.lastN[1] = 0; g_aim.lastN[2] = 1; }
               g_aim.lastDyn = g_ownAim ? g_aimDyn : 0; g_aim.lastUnit = g_ownAim ? g_aimUnit : 0; memcpy(g_aim.lastLockP, g_ownAim ? g_aimLockP : p, 12); }
    }
    /* M1 held: the live laser steers the press's missile; let go once the laser has been off a moment (a one-frame blip is not a release) */
    /* 0.3.3: only the dot you see steers (play 12-16: 4 of 12 missed 3-18 m, all still following our always-on laser after you looked away) */
    g_aim.offFor = reads && on && firing ? 0 : g_aim.offFor + dt;
    g_liveOk = g_follow && took && firing;
    if (g_liveOk) { static ULONGLONG lockAt; memcpy(g_liveN, g_aim.lastN, 12);
                    if (now - lockAt >= 100u) { lockAt = now; LockOn(g_aim.lastLockP, g_aim.lastDyn, g_aim.lastUnit, &g_liveLock); }   /* 0.5.5: 10 times a second */
                    memcpy(g_live, g_liveLock.e && g_aim.lastDyn ? g_aim.lastLockP : g_aim.last, 12); }   /* 0.5.6: held on an enemy: its point, not the dot behind it */
    else if (g_follow && g_aim.offFor > 0.15f) { AIM_LOG("M1: fire let go: the missile keeps its last mark (%.0f, %.0f, %.0f)", (double)g_aim.last[0], (double)g_aim.last[1], (double)g_aim.last[2]); g_follow = 0; }
    g_aim.wasOn = reads && on;
    if (!g_aim.pressOpen) return;
    /* the press fires once the laser has marked a fresh place on the map */
    int fresh = took || (g_aim.haveMark && memcmp(g_aim.last, g_aim.before, 12) != 0);
    if (!fresh)
    {
        if (now - g_aim.pressAt > MS_MARK_WAIT_MS) { AIM_LOG("press %d: the laser marked nothing (laser %s): nothing leaves", g_aim.presses, reads ? on ? "on" : "off" : "unread"); g_aim.pressOpen = 0; }
        return;
    }
    if (now - g_aim.pressAt < (g_hooked ? 300u : 60u) && g_aim.pressMode < 0) return;     /* a moment for the fire mode to show */
    g_aim.pressOpen = 0;
    int sw = MenuSwitch(pointer), m2 = g_aim.pressMode == 1 || sw == 1;      /* 0.5.2: the fire mode, or the menu's function switch */
    if (!pack) { AIM_LOG("press %d (M%d): the pack is not on your back", g_aim.presses, m2 + 1); return; }
    if (rounds <= 0) { AIM_LOG("press %d (M%d): the pack is %s", g_aim.presses, m2 + 1, rounds == 0 ? "empty" : "unread"); return; }
    if (!PlaceOf(me, feet)) { AIM_LOG("press %d: where you stand does not read: nothing leaves", g_aim.presses); return; }
    /* 0.5.0 (user 12-17: "ditch the safety lock on range completely"): no nearest mark any more; a mark inside the blast is your call */
    if (Dist3(feet, g_aim.last) < MS_BLAST_OUTER) AIM_LOG("press %d: the mark is %.1f m from you, inside the blast (%.0f m): it fires anyway", g_aim.presses, (double)Dist3(feet, g_aim.last), (double)MS_BLAST_OUTER);
    if (NetJoined() && !NetHostFires()) { AIM_LOG("press %d: the host's Hailstorm %s: nothing leaves, no missile is spent", g_aim.presses, g_net.hostAt ? "cannot fire for you right now" : "has not answered (does the host have this version?)"); return; }
    if (m2)
    {
        if (g_aim.salvoLeft > 0) return;
        memcpy(g_aim.salvoMark, g_aim.last, 12); memcpy(g_aim.salvoNrm, g_aim.lastN, 12); for (int k = 0; k < 3; k++) g_aim.salvoDir[k] = g_aim.last[k] - feet[k];
        LockOn(g_aim.lastLockP, g_aim.lastDyn, g_aim.lastUnit, &g_aim.salvoLock); g_aim.salvoN = g_aim.salvoLeft = rounds; g_aim.salvoSaid = 0; g_aim.salvoI = 0; g_aim.salvoWait = 0;
        AIM_LOG("press %d (M2%s): salvo of %d onto (%.1f, %.1f, %.1f), a %d x %d rectangle %.1f m apart", g_aim.presses, g_aim.pressMode < 0 ? ", no fire mode seen: laser only" : "", rounds,
            (double)g_aim.last[0], (double)g_aim.last[1], (double)g_aim.last[2], MS_M2_COLS, MS_M2_ROWS, (double)MS_M2_GAP);
        return;
    }
    if (g_aim.m1Wait > 0) { AIM_LOG("press %d (M1): too soon after the last one", g_aim.presses); return; }
    static const float noRing[3] = {0, 0, 0};
    MsLock lock; LockOn(g_aim.lastLockP, g_aim.lastDyn, g_aim.lastUnit, &lock);
    int left = Launch(me, pack, g_aim.last, g_aim.lastN, noRing, g_aim.presses, &lock, &rounds, where);
    if (left == 2) { g_aim.pressOpen = 1; return; }                          /* loading: this press again next update (until MS_MARK_WAIT_MS) */
    if (left == 1)
    {
        g_aim.m1Wait = MS_M1_EVERY; g_follow = g_aim.presses; g_liveLock = lock; g_aim.lastFire = now; memcpy(g_live, g_aim.last, 12); memcpy(g_liveN, g_aim.lastN, 12); g_liveOk = reads && on;
        AIM_LOG("press %d (M1%s): one missile onto (%.1f, %.1f, %.1f), %d left", g_aim.presses, g_aim.pressMode < 0 ? ", no fire mode seen: laser only" : "",
            (double)g_aim.last[0], (double)g_aim.last[1], (double)g_aim.last[2], rounds);
    }
}

/* ---- the game thread ---- */
static volatile LONG64 g_heldResource;
static void OnWeapon(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    (void)user;
    if (e == NULL) return;
    InterlockedExchange(&g_held, (LONG)e->entity); InterlockedExchange64(&g_heldResource, (LONG64)e->resource);
    if (g_pointer && (e->resource == (uint64_t)g_pointer || e->previous_resource == (uint64_t)g_pointer))
        HF_API(mod)->log(mod, "hand: %u (%016llx, selection %u) after %u (%016llx, selection %u)", e->entity, (unsigned long long)e->resource, e->selection,
            e->previous, (unsigned long long)e->previous_resource, e->previous_selection);
}
/* 0.1.3 (play 12-16 12:28, 0.1.2: no ability refused, yet the pointer was gone 70 ms after a draw): what ends a remote is a
 * replace request (0x13BFB40: the used remote swapped for another entity) or a plain removal (RemoveEntity 0xFDC310). A replace
 * of a pointer of ours is answered as the game answers a request it drops ("nothing queued": the no-entity handle), so the
 * pointer stays; a removal is only logged, with its callers (refusing a removal mid-replace made Utility Slot 0.2.7's broken
 * duplicate remote). Both log the game.dll call chain ("pointer: ... from game.dll+..."), so the next play names the system. */
typedef void* (*ReplaceFn)(void*, uint32_t*, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef void (*RemoveFn)(void*, uint32_t);
static ReplaceFn g_replaceNext; static RemoveFn g_removeNext;
#define MS_CHAIN 10
static volatile LONG g_chainN; static uint32_t g_chainEnt, g_chainKind, g_chain[MS_CHAIN], g_chainLen;
static void Chain(uint32_t entity, uint32_t kind)
{
    void* fr[MS_CHAIN]; USHORT n = RtlCaptureStackBackTrace(2, MS_CHAIN, fr, NULL); uint32_t k = 0;
    for (USHORT i = 0; i < n; i++) { uintptr_t a = (uintptr_t)fr[i]; g_chain[k++] = a > g_game && a - g_game < 0x4000000u ? (uint32_t)(a - g_game) : 0xFFFFFFFFu; }
    g_chainLen = k; g_chainEnt = entity; g_chainKind = kind; InterlockedIncrement(&g_chainN);
}
static int Ours(uint32_t entity) { return g_pointer && entity != 0 && entity != 0xFFFFFFFFu && ResourceOf(entity) == (uint64_t)g_pointer; }
static void* OnReplace(void* mgr, uint32_t* out, uint64_t old, uint64_t p4, uint64_t p5, uint64_t p6, uint64_t p7, uint64_t p8, uint64_t p9, uint64_t p10, uint64_t p11)
{
    if (out != NULL && Ours((uint32_t)old))
    {
        Chain((uint32_t)old, 1);
        uint32_t none = 0xFFFFFFFFu; Rd(g_game + X_NO_HANDLE, &none, 4); *out = none;
        return out;
    }
    return g_replaceNext(mgr, out, old, p4, p5, p6, p7, p8, p9, p10, p11);
}
static void OnRemove(void* world, uint32_t entity)
{
    if (Ours(entity)) Chain(entity, 2);
    g_removeNext(world, entity);
}
static void ChainLog(HfMod* mod)
{
    static LONG said; static int lines;
    if (g_chainN == said || lines >= 30) return;
    said = g_chainN; lines++;
    char buf[MS_CHAIN * 10 + 4]; size_t o = 0;
    for (uint32_t i = 0; i < g_chainLen && o + 11 < sizeof buf; i++) o += (size_t)snprintf(buf + o, sizeof buf - o, g_chain[i] == 0xFFFFFFFFu ? " ?" : " %X", g_chain[i]);
    buf[o] = 0;
    HF_API(mod)->log(mod, g_chainKind == 1 ? "pointer: the game asked to REPLACE pointer %u (used up): refused, it stays; called from game.dll+%s (%ld so far)"
        : "pointer: the game REMOVES pointer %u; called from game.dll+%s (%ld so far)", g_chainEnt, buf, (long)said);
}
static int Ready(void)
{
    const HfApi* hf = HF_API(g_mod); const char* why = NULL;
    if (g_ready) return g_ready > 0;
    g_ready = -1;
    int pins = hf->size >= offsetof(HfApi, hook_ex) + sizeof(void*) && hf->code_matches != NULL && hf->hook_ex != NULL && hf->module_base != NULL;
    uintptr_t exe = g_buildOk && pins ? hf->module_base("helldivers2.exe", NULL) : 0;
    g_game = g_buildOk && pins ? hf->module_base("game.dll", NULL) : 0;
    if (!exe || !g_game) why = "another game build, or a loader that cannot check code";
    else if (hf_fn_UnitFromHandle(g_mod) == NULL || hf_fn_EntityDescriptor(g_mod) == NULL) why = "the loader does not know the unit or entity lookup";
    else
    {
        g_exeLo = exe; g_exeHi = exe + ((IMAGE_NT_HEADERS64*)(exe + (uintptr_t)((IMAGE_DOS_HEADER*)exe)->e_lfanew))->OptionalHeader.SizeOfImage;
        g_ready = 1;
        if (!hf->code_matches(g_game + X_START_ABILITY, X_START_ABILITY_PIN)) hf->log(g_mod, "pointer: the game's StartAbility is not where it was read: fire modes unseen, the laser alone fires (M1)");
        else if (hf->hook_ex(g_mod, g_game + X_START_ABILITY, (void*)OnStartAbility, (void**)&g_startNext, 0) != 0) hf->log(g_mod, "pointer: StartAbility could not be hooked: the laser alone fires (M1)");
        else { g_hooked = 1; hf->log(g_mod, "pointer: its fire modes are seen where the game starts them"); }
        if (!hf->code_matches(g_game + X_REPLACE, X_REPLACE_PIN) || hf->hook_ex(g_mod, g_game + X_REPLACE, (void*)OnReplace, (void**)&g_replaceNext, 0) != 0 || !g_replaceNext)
            hf->log(g_mod, "pointer: the game's replace request is not hooked (%s): a use-up is not stopped", hf->last_log ? hf->last_log(g_mod) : "?");
        else hf->log(g_mod, "pointer: a replace (use-up) of the pointer is refused");
        if (!hf->code_matches(g_game + X_REMOVE, X_REMOVE_PIN) || hf->hook_ex(g_mod, g_game + X_REMOVE, (void*)OnRemove, (void**)&g_removeNext, 0) != 0 || !g_removeNext)
            hf->log(g_mod, "pointer: removals are not watched (%s)", hf->last_log ? hf->last_log(g_mod) : "?");
        else hf->log(g_mod, "pointer: removals of the pointer are logged with their callers");
        DsReady(hf, exe, g_game);
        MsSoundStart(g_mod);
    }
    hf->log(g_mod, "fire: %s%s", why == NULL ? "ready" : "OFF this session: ", why == NULL ? "" : why);
    return g_ready > 0;
}
/* ---- 0.1.1: the pointer is no silo remote (play 12-16 11:44: it vanished 3 s after the pickup, when the emptied rack went) ----
 * The game's silo clean-up (SiloRemoteCleanup 0x76BC70, ability 2089) removes a remote once it is out of hand and its rack is gone,
 * but only while its WeaponLinker record says a silo link (+4 0x06212002). HellForge's silo countdown marks a remote "no link" (0)
 * the same way; the link is also what makes a vanilla remote's laser launch a silo missile, which ours never has. Our pointer owns
 * its records (own_all), so clearing ours leaves the Solo Silo remote alone. At load: our resource record. Live, every 0.25 s:
 * every linker copy of a pointer of ours (the copies of instances this machine has authority over). */
#define MS_SILO_LINK 0x06212002u
static int g_linkLines;
static void UnlinkResource(const HfApi* hf, HfMod* mod)
{
    static const char* const names[] = {"WeaponLinkerComponentData", "WeaponLinkerComponent", "WeaponLinker"};
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++)
    {
        uint32_t stride = 0, magic = 0, zero = 0;
        uintptr_t r = hf->component_record ? hf->component_record(names[i], (uint64_t)g_pointer, &stride) : 0;
        if (!r) continue;
        if (stride < 8 || !Rd(r + 4, &magic, 4)) { hf->log(mod, "pointer link: %s record %u bytes, unread; left alone", names[i], stride); return; }
        if (magic == MS_SILO_LINK && hf->write(r + 4, &zero, 4) == 0) hf->log(mod, "pointer link: our %s record said silo link (%08x): now no link, so the silo clean-up leaves the pointer alone", names[i], magic);
        else hf->log(mod, "pointer link: our %s record says %08x; left alone", names[i], magic);
        return;
    }
    hf->log(mod, "pointer link: no linker record of our own found by name; the live check below still clears each pointer's copy");
}
static void UnlinkLive(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t linkers = (uintptr_t)hf_global_WeaponLinkerManager(mod), descriptors = 0;
    HfFn_LinkerRecord recordOf = hf_fn_LinkerRecord(mod);
    uint8_t h[20]; uint64_t buckets; uint32_t capacity, empty;
    if (!linkers || !recordOf || !Rd(linkers + 0x38, &descriptors, 8) || descriptors < 0x10000 || !Rd(linkers + 0x20, h, sizeof h)) return;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 65536u) return;
    for (uint32_t i = 0; i < capacity; i++)
    {
        uint32_t pair[2], magic = 0, zero = 0; uint64_t descriptor = 0;
        if (!Rd((uintptr_t)(buckets + (uint64_t)i * 8), pair, 8)) return;
        if (pair[0] == empty || pair[1] == 0xFFFFFFFFu || pair[1] > 65535u || ResourceOf(pair[0]) != (uint64_t)g_pointer) continue;
        if (!Rd(descriptors + (uintptr_t)pair[1] * 8, &descriptor, 8) || descriptor < 0x10000) continue;
        uint8_t* rec = recordOf((void*)(uintptr_t)descriptor);
        if (rec == NULL || !Rd((uintptr_t)rec + 4, &magic, 4) || magic != MS_SILO_LINK) continue;
        if (hf->write((uintptr_t)rec + 4, &zero, 4) == 0 && g_linkLines++ < 20) hf->log(mod, "pointer link: pointer %u had a silo link: now no link (kept from the silo clean-up)", pair[0]);
    }
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static uint32_t wornWas;
    static double clock;
    (void)user;
    if (!(dt > 0 && dt < 1.0f)) dt = 1.0f / 60.0f;
    clock += dt;
    if (g_dataIn)                                       /* our icons: pack on the ground and worn (one record), pointer on the ground */
    { if (g_pack) hgi_set(mod, &g_iconPack, (uint64_t)g_pack, clock); if (g_pointer) hgi_set(mod, &g_iconPointer, (uint64_t)g_pointer, clock); if (g_pointer) hgi_hud_set(mod, &g_hudPointer, (uint64_t)g_pointer, clock); }
    ChainLog(mod); MsSoundTell(mod); MsTextTick(mod, dt);
    static LONG refusedSaid; static int refusedLines;
    if (g_refusedN != refusedSaid && refusedLines < 40)
    { refusedSaid = g_refusedN; refusedLines++; HF_API(mod)->log(mod, "pointer: refused ability %ld on %ld (it would use the pointer up); %ld refusal(s) so far", (long)g_refusedAbl, (long)g_refusedEnt, (long)refusedSaid); }
    static double linkCheck;
    if (g_dataIn && g_pointer && HF_API(mod)->game_state(mod) == HF_STATE_MISSION && clock >= linkCheck) { linkCheck = clock + 0.25; UnlinkLive(mod); }
    if (HF_API(mod)->game_state(mod) != HF_STATE_MISSION || !g_dataIn || !g_missile || !Ready())
    { g_airN = 0; g_pool.held = 0; g_follow = 0; memset(&g_aim, 0, sizeof g_aim); memset(&g_liveLock, 0, sizeof g_liveLock); g_aim.seen = (uint32_t)g_ablSeen; wornWas = 0; g_lastMode = 0; DsOff(); AimForget(); g_ownAim = 0; g_beamOn = 0; NetForget(); return; }
    uint32_t me = MyHelldiver(), pack = WornPack(me), held = (uint32_t)g_held, pointer = held && (uint64_t)g_heldResource == (uint64_t)g_pointer && ResourceOf(held) == (uint64_t)g_pointer ? held : 0;
    static int packLines;
    if (pack != wornWas)
    {
        if (packLines++ < 100)
        { uintptr_t where; int r = pack ? RoundsIn(pack, &where) : -1;
        HF_API(mod)->log(mod, pack ? "pack %u on your back, %d missiles" : "the pack %u left your back", pack ? pack : wornWas, r); }
        wornWas = pack;
    }
    NetClock(dt);                                                              /* 1.1.0: alone, hosting or joined */
    Pool(dt);
    MatesTick(me, pack, dt);
    Aim(me, pack, pointer, dt);
    NetLive(g_follow, g_liveOk, g_live, LoftOf(g_liveN), &g_liveLock, dt);
    /* 0.2.0: the live counters: the pack on your back shows its missiles, the pointer in your hand the same + its fire mode */
    {
        uintptr_t where = 0; uint32_t raw = 0; int rounds = pack ? RoundsIn(pack, &where) : -1, mode = pointer ? PointerMode(pointer, &raw) : -1;
        int sw = pointer ? MenuSwitch(pointer) : -1; if (sw >= 0) mode = sw;      /* 0.5.2: the menu's function switch, when it has one */
        static uint32_t rawSaid = 0xFFFFFFFFu; static int modeLines;
        if (pointer && raw != rawSaid && modeLines < 30) { modeLines++; rawSaid = raw; HF_API(mod)->log(mod, "display: pointer fire mode value %u (our slots %u / %u) = %s", raw, g_ptrModes[0], g_ptrModes[1], mode == 1 ? "M2" : mode == 0 ? "M1" : "unknown: the last press's mode shows"); }
        DsShare(pack, pack ? (rounds < 0 ? DS_UNKNOWN : rounds) : -1, pointer, pack ? (rounds < 0 ? DS_UNKNOWN : rounds) : -1, mode >= 0 ? mode : g_lastMode);
        DsShareLaser(pointer && g_beamOn, g_beamP);
        NetState(pack, rounds, dt);
        for (int i = 0; i < MS_SEATS; i++) DsShareMate(i, g_mates[i].pack, MateShows(&g_mates[i]));      /* 1.1.0: teammates' packs: digits and lids */
    }
}

/* ---- data ---- */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    g_dataIn = 1;
    HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack); const HfHellpodRack* theirs = hf_record(mod, RECOILLESS_RACK, HfHellpodRack);
    if (rack != NULL && (const HfHellpodRack*)rack != theirs)
    {
        int packFirst = rack->slot0_item == HF_ENTITY_RECOILLESS_RIFLE_BACKPACK;
        hf->log(mod, "rack: its slots held %016llx and %016llx (%u to spawn); now %s", (unsigned long long)rack->slot0_item, (unsigned long long)rack->slot1_item,
            rack->spawn_count, packFirst ? "our pack and our pointer" : "our pointer and our pack");
        rack->slot0_item = packFirst ? g_pack : g_pointer; rack->slot1_item = packFirst ? g_pointer : g_pack;
    }
    else hf->log(mod, "WARNING: the rack has no record of its own: the hellpod brings a Recoilless Rifle");
    HfDeposit* rounds = hf_record(mod, g_pack, HfDeposit); const HfDeposit* stock = hf_record(mod, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK, HfDeposit);
    if (rounds != NULL && (const HfDeposit*)rounds != stock)
    {
        hf->log(mod, "pack: the Recoilless pack holds %u (start %d, a supply box adds %u, feeds %016llx); ours %u, a supply box adds %u, feeds nothing", rounds->capacity,
            rounds->start_amount, rounds->refill_amount, (unsigned long long)rounds->assisted_reload_weapon, MS_FULL, MS_REFILL);
        rounds->capacity = MS_FULL; rounds->start_amount = (int32_t)MS_FULL; rounds->refill_amount = MS_REFILL; rounds->assisted_reload_weapon = 0;
    }
    else hf->log(mod, "WARNING: the pack has no deposit record of its own: it keeps the Recoilless pack's count");
    HfAbilityWeapon* aw = hf_record(mod, g_pointer, HfAbilityWeapon);
    if (aw != NULL && aw != hf_record(mod, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE, HfAbilityWeapon))
        hf->log(mod, "pointer: fire modes %u / %u (ours %u / %u), spends a round %u / %u, always %u / %u", aw->mode0_ability, aw->mode1_ability, g_ablM1, g_ablM2,
            aw->mode0_spends_round, aw->mode1_spends_round, aw->mode0_always, aw->mode1_always);
    else hf->log(mod, "WARNING: the pointer has no fire-mode record of its own");
    /* 0.5.3 (play 12-17: "no icons for the 2 fire modes"): with weapon function 10 (the detonator's) the weapon menu takes each entry's
     * icon from the AbilityWeapon record (game.dll+0x75A447: [record + (entry & 1) * 0x28 + 0x18]) and its name from the u32 8 bytes
     * before (0x1829110). The Silo remote's copy has none. Ours get two stock icons; the names are only logged. */
    if (aw != NULL && aw != hf_record(mod, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE, HfAbilityWeapon))
    {
        uint8_t* a = (uint8_t*)aw;
        hf->log(mod, "menu: pointer entries: name %08x icon %016llx / name %08x icon %016llx", *(const uint32_t*)(a + 0x10), *(const unsigned long long*)(a + 0x18),
            *(const uint32_t*)(a + 0x38), *(const unsigned long long*)(a + 0x40));
        if (MS_MENU_NAMES) { MsTextIds(hf); *(uint32_t*)(a + 0x10) = g_txtId[0]; *(uint32_t*)(a + 0x38) = g_txtId[1];
            hf->log(mod, "menu: pointer names now %08x ('%s') / %08x ('%s'), served by our text hook", g_txtId[0], MS_TXT_M1, g_txtId[1], MS_TXT_M2); }
        if (MS_MENU_ICONS) { *(unsigned long long*)(a + 0x18) = MS_ICON_M1; *(unsigned long long*)(a + 0x40) = MS_ICON_M2;
            hf->log(mod, "menu: pointer icons now %016llx (M1) / %016llx (M2)", *(const unsigned long long*)(a + 0x18), *(const unsigned long long*)(a + 0x40)); }
    }
    UnlinkResource(hf, mod);
    HfWeaponData* wd = hf_record(mod, g_pointer, HfWeaponData);      /* 0.2.0: its fire-mode slots, for the M1 / M2 marks */
    /* 0.3.0 (play 12-16: "no fire mods on the remote"): its record had one fire mode (2 2/0/0: semi only), so the weapon menu offered
     * no second. The second slot gets the other kind (1 automatic / 2 semi, the Optical Arms' and Leadwall's values): its fire mode 1
     * starts our M2 (AbilityWeapon mode1_ability). Only our own record (own_all), never the Silo remote's. */
    if (wd != NULL && wd == hf_record(mod, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE, HfWeaponData)) { hf->log(mod, "WARNING: the pointer shares the Silo remote's WeaponData record: its fire modes are left alone"); wd = NULL; }
    /* 0.5.2 (play 12-17: "no fire modes in game"; user: "c4 does it, so look into that"): the C4 Charge Detonator is, like our
     * pointer, an in-hand pickup from a pack's rack that switches modes in the weapon menu. Its records are logged against the Silo
     * remote's (what differs = what makes the menu offer a mode) and its fire-mode slots and weapon functions copied onto ours. The
     * functions only when the detonator has no ProjectileWeapon record (ours has none: a function needing one could break the menu). */
    int fromC4 = 0;
    { const HfWeaponData* cd = hf_record(mod, MS_C4_DETONATOR, HfWeaponData), *rd = hf_record(mod, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE, HfWeaponData);
      const HfAbilityWeapon* ca = hf_record(mod, MS_C4_DETONATOR, HfAbilityWeapon);
      int cPw = hf_record(mod, MS_C4_DETONATOR, HfProjectileWeapon) != NULL, cMg = hf_record(mod, MS_C4_DETONATOR, HfWeaponMagazine) != NULL, pPw = hf_record(mod, g_pointer, HfProjectileWeapon) != NULL;
      if (cd == NULL) hf->log(mod, "c4: the detonator's WeaponData does not read (%s): the menu stays as it is", hf->last_log(mod));
      else
      {
          hf->log(mod, "c4: detonator fire modes %u / %u / %u, functions left %u right %u, burst %u, crosshair %u, +0x1CC %u, fire ability %u / %u / %u; it has ProjectileWeapon %d, WeaponMagazine %d (our pointer: ProjectileWeapon %d)",
              cd->fire_modes[0], cd->fire_modes[1], cd->fire_modes[2], cd->weapon_function_left, cd->weapon_function_right, cd->burst_rounds, cd->crosshair_type,
              *(const uint32_t*)((const uint8_t*)cd + 0x1CC), cd->fire_ability, cd->fire_ability_2, cd->fire_ability_function, cPw, cMg, pPw);
          if (ca != NULL) hf->log(mod, "c4: detonator abilities: mode 0 %u (spends %u, always %u), mode 1 %u (spends %u, always %u)", ca->mode0_ability, ca->mode0_spends_round, ca->mode0_always,
              ca->mode1_ability, ca->mode1_spends_round, ca->mode1_always);
          else hf->log(mod, "c4: the detonator has no AbilityWeapon record");
          if (rd != NULL)                                              /* every dword where the detonator differs from the Silo remote */
          {
              char line[400]; int n = 0, k = 0; line[0] = 0;
              for (uint32_t o = 0; o + 4 <= sizeof(HfWeaponData) && k < 120; o += 4)
              {
                  uint32_t a = *(const uint32_t*)((const uint8_t*)cd + o), b = *(const uint32_t*)((const uint8_t*)rd + o);
                  if (a == b) continue;
                  k++; n += snprintf(line + n, sizeof line - (size_t)n, " +%03X %08x/%08x", o, a, b);
                  if (n > 300) { hf->log(mod, "c4: WeaponData detonator/remote:%s", line); n = 0; line[0] = 0; }
              }
              if (n) hf->log(mod, "c4: WeaponData detonator/remote:%s", line);
              hf->log(mod, "c4: %d dword(s) differ%s", k, k >= 120 ? " (first 120 shown)" : "");
          }
          if (wd != NULL && MS_MENU_FROM_C4 && (cd->fire_modes[1] != 0u || cd->weapon_function_left != 0u || cd->weapon_function_right != 0u))
          {
              uint32_t was[5] = {wd->fire_modes[0], wd->fire_modes[1], wd->fire_modes[2], wd->weapon_function_left, wd->weapon_function_right};
              memcpy(wd->fire_modes, cd->fire_modes, sizeof wd->fire_modes);
              if (!cPw || pPw) { wd->weapon_function_left = cd->weapon_function_left; wd->weapon_function_right = cd->weapon_function_right; }
              fromC4 = 1;
              hf->log(mod, "c4: our pointer now has the detonator's menu: fire modes %u/%u/%u -> %u/%u/%u, functions %u/%u -> %u/%u%s", was[0], was[1], was[2], wd->fire_modes[0], wd->fire_modes[1], wd->fire_modes[2],
                  was[3], was[4], wd->weapon_function_left, wd->weapon_function_right, cPw && !pPw ? " (functions NOT copied: the detonator's need a ProjectileWeapon, ours has none)" : "");
          }
          else if (wd != NULL) hf->log(mod, "c4: the detonator has one fire mode and no function: nothing to copy");
      } }
    if (wd != NULL && MS_TWO_MODES && !fromC4 && (wd->fire_modes[1] == 0u || wd->fire_modes[1] == wd->fire_modes[0]))
    {
        uint32_t was = wd->fire_modes[1];
        if (wd->fire_modes[0] == 0u) wd->fire_modes[0] = 2u;
        wd->fire_modes[1] = wd->fire_modes[0] == 1u ? 2u : 1u; wd->fire_modes[2] = 0u;
        hf->log(mod, "pointer: a second fire mode for M2: slot 2 %u -> %u (1 automatic, 2 semi: the weapon menu names them so)", was, wd->fire_modes[1]);
    }
    if (wd != NULL) { g_ptrModes[0] = wd->fire_modes[0]; g_ptrModes[1] = wd->fire_modes[1]; hf->log(mod, "display: the pointer's fire modes %u / %u / %u (M1 / M2 / -)", wd->fire_modes[0], wd->fire_modes[1], wd->fire_modes[2]); }
    else hf->log(mod, "display: the pointer has no WeaponData record: its M1 / M2 marks follow the presses");
    /* 0.3.3 (play 12-16: "doesnt stay in utility slot, keeps dropping"): on every weapon switch the game (0xA93B79) reads the held
     * item's WeaponData +0x1CC and, when it is not 0, drops what is in slot 3 (0x9AF090 -> 0x9AE6E0 -> drop 0x9A8840): the Silo remote
     * is thrown away when put down. Our refusal of that REPLACE kept the pointer only while the Utility Slot was idle to put it back.
     * Our own record only. */
    if (wd != NULL && MS_KEEP_ON_SWITCH)
    {
        uint32_t* away = (uint32_t*)((uint8_t*)wd + 0x1CC), was = *away;
        if (was != 0u) *away = 0u;
        hf->log(mod, "pointer: 'thrown away when put down' (WeaponData +0x1CC) %u -> 0: it stays in the slot on a weapon switch", was);
    }
    HfWieldable* wi = hf_record(mod, g_pointer, HfWieldable);
    if (MS_FIRST_PERSON && wi != NULL && wi != hf_record(mod, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE, HfWieldable))
    { uint8_t was = wi->allow_ads; wi->allow_ads = 1; hf->log(mod, "pointer: aiming down sights (first person) %u -> 1", was); }
    else if (MS_FIRST_PERSON) hf->log(mod, "pointer: %s: first person stays as the game has it", wi ? "the Wieldable record is the Silo remote's" : "no Wieldable record");
    HfWeaponCustomization* wc = hf_record(mod, g_pointer, HfWeaponCustomization);
    if (MS_NO_STOCK_OPTIC && wc != NULL && wc != hf_record(mod, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE, HfWeaponCustomization))
    {
        int cleared = 0; unsigned long long was = (unsigned long long)wc->optics_unit;
        for (int k = 0; k + 1 < 20; k += 2)
            if (wc->defaults[k] == 2u) { hf->log(mod, "pointer: default optic attachment %08x removed", wc->defaults[k + 1]); wc->defaults[k] = 0; wc->defaults[k + 1] = 0; cleared++; }
        wc->optics_unit = 0;
        hf->log(mod, "pointer: optic unit %016llx -> none, %d default optic(s) removed (slots %u %u %u %u, muzzle %016llx, magazine %016llx): only our own sight is drawn",
            was, cleared, wc->slots[0], wc->slots[1], wc->slots[2], wc->slots[3], (unsigned long long)wc->muzzle_unit, (unsigned long long)wc->magazine_unit);
    }
    else if (MS_NO_STOCK_OPTIC) hf->log(mod, "pointer: %s: its optic stays", wc ? "the customization record is the Silo remote's" : "no customization record");
    HfEquipment* eq = hf_record(mod, g_pointer, HfEquipment);
    if (eq != NULL && eq != hf_record(mod, HF_ENTITY_SOLO_SILO_TARGETING_REMOTE, HfEquipment))
    {
        hf->log(mod, "pointer: pickup ability %u, drop ability %u%s", eq->pickup_ability, eq->drop_ability,
            eq->pickup_ability == MS_USE_UP_ABILITY || eq->drop_ability == MS_USE_UP_ABILITY ? ": the use-up ability 98 becomes 93 (an arsenal weapon's pickup)" : "");
        if (eq->pickup_ability == MS_USE_UP_ABILITY) eq->pickup_ability = MS_ARSENAL_PICKUP_ABILITY;
        if (eq->drop_ability == MS_USE_UP_ABILITY) eq->drop_ability = 0;
    }
    else hf->log(mod, "pointer: no Equipment record of its own: its pickup ability is left alone (ability 98 is still refused live)");
    /* what the call-in loads (row +0xA8 its package: the rack's, so the Recoilless pack's archive with our pack model; +0xF8 the item whose
     * package it also loads: the Solo Silo remote's, for the pointer). A pack that shows as the stock one, or not at all, starts here. */
    uintptr_t row = hf->stratagem_row != NULL && g_stratagem ? hf->stratagem_row(g_stratagem) : 0; uint64_t pkg = 0; uint32_t item = 0;
    if (row && hf->read(row + 0xA8, &pkg, 8) == 0 && hf->read(row + 0xF8, &item, 4) == 0)
        hf->log(mod, "stratagem: loads package %016llx and item %08x's package (the Silo remote %08x)", (unsigned long long)pkg, item, HF_ITEM_SOLO_SILO_TARGETING_REMOTE);
    else hf->log(mod, "stratagem: its row does not read yet");
}
static int DamageRow(const char* what, uint32_t id, int hit, int durable, unsigned ap)
{
    HfDamageInfo* d = id ? (HfDamageInfo*)HF_API(g_mod)->damage_row(id) : NULL;
    if (d == NULL || d->id != id) { HF_API(g_mod)->log(g_mod, "missile: the row of its %s does not read: it keeps the Recoilless Rifle's", what); return 0; }
    HF_API(g_mod)->log(g_mod, "missile: %s was %d / %d durable, AP %u %u %u %u, demolition %u, stagger %u, push %u; ours %d / %d, AP %u (demolition, stagger, push kept)", what, d->standard_damage, d->durable_damage,
        d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3], d->demolition, d->stagger, d->push_force, hit, durable, ap);
    d->standard_damage = hit; d->durable_damage = durable;
    for (int k = 0; k < 3; k++) d->armor_penetration[k] = ap;
    return 1;
}
/* 1.1.2: the game draws a rocket's streak as long as speed x this time (row +0x58, 0.01 s: 2.5 m for the Recoilless Rifle's 250 m/s). Ours leaves
 * its tube at 20 m/s: 0.2 m long and 0.8 m wide, the "square particles" at a launch. The time that gives our speed the same 2.5 m. */
static void StreakTime(HfMod* mod, const char* what, HfProjectileSettings* p)
{
    float was = 0, now = MS_STREAK / MS_SPEED; int ours = p->spawn_effect == HF_API(mod)->resource_hash(MS_LAUNCH_FX); memcpy(&was, p->_unknown_50 + 8, 4);
    int fits = was > 0.005f && was < 0.02f; if (fits) memcpy(p->_unknown_50 + 8, &now, 4);
    HF_API(mod)->log(mod, "glow: %s draws %s; streak time was %.4f s, %s %.4f s", what, ours ? "our own launch glow" : "the game's glow (ours was not taken)", (double)was, fits ? "now" : "not the value we know, left at", (double)(fits ? now : was));
}
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod); (void)event; (void)user;
    if (g_bbDamage)
    {
        HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_bbDamage);
        if (d != NULL && d->id == g_bbDamage)
        {
            hf->log(mod, "backblast: its damage row %u (own copy of %u) was %d / %d, demolition %u, stagger %u, push %u: all 0 now, a visual only", g_bbDamage,
                HF_DAMAGE_MLS4X_COMMANDO_BACKBLAST, d->standard_damage, d->durable_damage, d->demolition, d->stagger, d->push_force);
            d->standard_damage = d->durable_damage = 0; d->demolition = d->stagger = d->push_force = 0;
            d->status_1_strength = d->status_2_strength = d->status_3_strength = d->status_4_strength = 0.0f; g_bbSafe = 1; PuffQuiet(hf);
        }
        else { hf->log(mod, "backblast: its damage row does not read: OFF (it could hurt), tube flash too"); g_bbBlast = 0; g_tfBlast = 0; }
    }
    DamageRow("hit", g_dmgHit, MS_HIT, MS_HIT_DURABLE, MS_HIT_AP); DamageRow("blast", g_dmgBlast, MS_BLAST, MS_BLAST_DURABLE, MS_BLAST_AP);
    /* 1.1.0: the ghost others see: flies as the real one, hurts nothing (its damage row all zeros but for its penetration, 1.1.3) */
    HfProjectileSettings* g = g_ghost ? (HfProjectileSettings*)hf->projectile_row(g_ghost) : NULL; HfExplosionSettings* ge = g_ghostBoom ? (HfExplosionSettings*)hf->explosion_row(g_ghostBoom) : NULL;
    HfDamageInfo* gd = g_ghostDamage ? (HfDamageInfo*)hf->damage_row(g_ghostDamage) : NULL;
    if (g != NULL && g->type == g_ghost) { g->velocity = BoostSpeed(0); g->gravity = 0; g->drag = 0; g->lifetime = MS_LIFE; g->lifetime_variance = 0; if (g->expiry_explosion) g->expiry_explosion = g_ghostBoom; StreakTime(mod, "the copy others see", g); }
    if (ge != NULL && ge->damage == g_ghostDamage) ge->shrapnel_count = 0;
    if (gd != NULL && gd->id == g_ghostDamage)
    {   /* 1.1.3, as the Backhand's 0.3.7: a joined player's hit marker, hit sound and sparks come from their own ghost, by its penetration against the
         * armour, never by its damage: with 0 here every armoured enemy showed a ricochet. The direct hit's number (the blast shows no marker). */
        uint32_t graze = gd->armor_penetration[3];
        memset((uint8_t*)gd + 4, 0, sizeof *gd - 4);
        for (int k = 0; k < 3; k++) gd->armor_penetration[k] = MS_HIT_AP;
        gd->armor_penetration[3] = graze;                                    /* the copy's, as the real missile's */
    }
    if (g != NULL && g->type == g_ghost)
    {   /* struck flatter than its fuse takes (+0x88, degrees off straight on), a missile of 0 damage bounces off an enemy the real one goes off on */
        float fuse = 0; uint32_t was = g->ricochets; memcpy(&fuse, (const uint8_t*)g + 0x88, 4);
        if (!(fuse >= 90.0f)) g->ricochets = 0;
        hf->log(mod, "co-op: the harmless copy: its fuse takes hits up to %.0f degrees, bounces %u -> %u, penetration %u", (double)fuse, was, g->ricochets, gd != NULL ? gd->armor_penetration[0] : 0u);
    }
    hf->log(mod, "co-op: %s", Harmless() ? "missiles of others are shown by a copy that does no damage" : "the harmless copy of the missile is not there: missiles of others stay unseen");
    HfProjectileSettings* p = g_missile ? (HfProjectileSettings*)hf->projectile_row(g_missile) : NULL;
    if (p == NULL || p->type != g_missile) { hf->log(mod, "missile: its row does not read: it flies as the Recoilless Rifle's"); return; }
    hf->log(mod, "missile: was %.0f m/s, gravity %.2f, drag %.3f, lives %.1f s, arms at %.1f m, blast %u / out of time %u; ours %.0f m/s out of the tube (%.0f m/s after %.2f s), no gravity or drag, %.0f s, blast %u",
        (double)p->velocity, (double)p->gravity, (double)p->drag, (double)p->lifetime, (double)p->arming_distance, p->impact_explosion, p->expiry_explosion,
        (double)BoostSpeed(0), (double)MS_SPEED, (double)(MS_HOT_LAUNCH ? MS_BOOST_TIME : 0), (double)MS_LIFE, g_boom);
    p->velocity = BoostSpeed(0); p->gravity = 0; p->drag = 0; p->lifetime = MS_LIFE; p->lifetime_variance = 0;
    if (p->expiry_explosion) p->expiry_explosion = g_boom;                   /* a copy keeps the Recoilless Rifle's otherwise */
    StreakTime(mod, "the missile", p);
}

HF_MOD_EXPORT int hellforge_mod_unload(const HfApi* hf, HfMod* mod, uint32_t reason)
{
    (void)hf; (void)mod; (void)reason;
    MsTextUnhook();                                                  /* review 0.5.5: the text slot back, when it is still ours */
    return 0;
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    g_mod = mod;
    if (hf->version < 17 || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*) || hf->entity_of_network == NULL || hf->add_ability == NULL)
    { hf->log(mod, "off: needs HellForge mod SDK 17 (this one is %u)", hf->version); return 1; }
    g_buildOk = hf->build_id != NULL && strcmp(hf->build_id(), MS_GAME_BUILD) == 0;

    HfAbility m1 = {sizeof m1}, m2 = {sizeof m2};                            /* no base, no hold: they only tell us the fire mode */
    g_ablM1 = hf->add_ability(mod, &m1); g_ablM2 = hf->add_ability(mod, &m2);
    if (!g_ablM1 || !g_ablM2) hf->log(mod, "the fire modes' abilities were refused (%s): the laser alone fires (M1)", hf->last_log(mod));
    int n = 0;
    if (g_ablM1) g_pointerSet[n++] = (HfSet){HF_FIELD(AbilityWeapon, mode0_ability), HF_U32(g_ablM1)};
    if (g_ablM2) g_pointerSet[n++] = (HfSet){HF_FIELD(AbilityWeapon, mode1_ability), HF_U32(g_ablM2)};
    g_pointerSet[n++] = (HfSet){HF_FIELD(AbilityWeapon, mode0_spends_round), HF_U8(0)};   /* the remote is used up when it fires: not ours (unproven) */
    g_pointerSet[n++] = (HfSet){HF_FIELD(AbilityWeapon, mode1_spends_round), HF_U8(0)};
    g_pointerSet[n] = (HfSet){0};
    g_pointerDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/mini-silo/pointer", .base = HF_ENTITY_SOLO_SILO_TARGETING_REMOTE, .unit = MS_POINTER_UNIT, .own_all = 1,
        .set = g_pointerSet, .title = MS_POINTER_TITLE, .designation = MS_DESIGNATION, .description = kDescription};
    g_pointer = hf->register_entity(mod, &g_pointerDef);
    if (!g_pointer) { hf->log(mod, "the pointer was refused: %s", hf->last_log(mod)); return 1; }
    g_packDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/mini-silo/backpack", .base = HF_ENTITY_RECOILLESS_RIFLE_BACKPACK, .unit = MS_PACK_UNIT, .own_all = 1,
        .title = MS_PACK_TITLE, .designation = MS_DESIGNATION, .description = kDescription};
    g_pack = hf->register_entity(mod, &g_packDef);
    if (!g_pack) { hf->log(mod, "the pack was refused: %s", hf->last_log(mod)); return 1; }
    g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/mini-silo/rack", .base = RECOILLESS_RACK, .own_all = 1,
        .title = MS_PACK_TITLE, .designation = MS_DESIGNATION, .description = kDescription};
    g_rack = hf->register_entity(mod, &g_rackDef);
    if (!g_rack) { hf->log(mod, "the rack was refused: %s", hf->last_log(mod)); return 1; }

    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    g_payload[0] = g_rack; g_payload[1] = SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_GR8_RECOILLESS_RIFLE;
    s.name = "cookie/mini-silo/stratagem";
    s.title = MS_TITLE;
    s.description = kDescription;
    s.code = MS_CODE;
    s.icon = MS_ICON;
    s.cooldown = MS_COOLDOWN;
    s.payload = g_payload;
    s.payload_count = 2;
    s.loads_item = HF_ITEM_SOLO_SILO_TARGETING_REMOTE;                         /* the remote's package; the rack's brings the Recoilless pack's */
    s.selection_category = section;
    s.selection_order = MS_ORDER;
    g_editorEntities[0] = (HfEditorEntity){g_pack, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK};
    g_editorEntities[1] = (HfEditorEntity){g_rack, RECOILLESS_RACK};
    s.editor_like = HF_STRATAGEM_GR8_RECOILLESS_RIFLE;
    s.editor_entities = g_editorEntities;
    g_stratagem = hf->add_stratagem(mod, &s);
    if (!g_stratagem) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }

    if (hf->size >= offsetof(HfApi, spawn_projectile) + sizeof(void*) && hf->spawn_projectile != NULL && hf->add_explosion != NULL)
    {
        HfDamage hit = {sizeof hit}; hit.base = HF_DAMAGE_GR8_RECOILLESS_RIFLE; hit.name = "cookie/mini-silo/hit";
        HfDamage burst = {sizeof burst}; burst.base = MS_BLAST_DYNAMITE ? HF_DAMAGE_TED63_DYNAMITE_DETONATION : HF_DAMAGE_GR8_RECOILLESS_RIFLE_IMPACT; burst.name = "cookie/mini-silo/burst";
        g_dmgHit = hf->add_damage(mod, &hit); g_dmgBlast = hf->add_damage(mod, &burst);
        HfExplosion boom = {sizeof boom}; boom.base = HF_EXPLOSION_GR8_RECOILLESS_RIFLE_IMPACT; boom.name = "cookie/mini-silo/blast"; boom.damage = g_dmgBlast;
        boom.inner_radius = MS_BLAST_INNER; boom.outer_radius = MS_BLAST_OUTER; boom.shockwave_radius = MS_BLAST_OUTER + 2.0f;
        g_boom = g_dmgBlast ? hf->add_explosion(mod, &boom) : 0;
        HfProjectile missile = {sizeof missile}; missile.base = HF_PROJECTILE_GR8_RECOILLESS_RIFLE; missile.name = "cookie/mini-silo/missile";
        missile.damage = g_dmgHit; missile.impact_explosion = g_boom; missile.spawn_effect = hf->resource_hash(MS_LAUNCH_FX);   /* 1.1.2; the ghost below copies it */
        g_missile = g_dmgHit && g_boom ? hf->add_projectile(mod, &missile) : 0;
        HfDamage none = {sizeof none}; none.base = HF_DAMAGE_GR8_RECOILLESS_RIFLE; none.name = "cookie/mini-silo/nothing"; g_ghostDamage = hf->add_damage(mod, &none);
        HfExplosion ghostBoom = boom; ghostBoom.name = "cookie/mini-silo/ghost_blast"; ghostBoom.damage = g_ghostDamage; g_ghostBoom = g_ghostDamage ? hf->add_explosion(mod, &ghostBoom) : 0;
        HfProjectile ghost = missile; ghost.name = "cookie/mini-silo/ghost"; ghost.damage = g_ghostDamage; ghost.impact_explosion = g_ghostBoom; g_ghost = g_ghostBoom && g_missile ? hf->add_projectile(mod, &ghost) : 0;
        if (MS_BACKBLAST)
        {
            HfDamage bbd = {sizeof bbd}; bbd.base = HF_DAMAGE_MLS4X_COMMANDO_BACKBLAST; bbd.name = "cookie/mini-silo/backblast_damage";
            g_bbDamage = hf->add_damage(mod, &bbd);
            HfExplosion bb = {sizeof bb}; bb.base = HF_EXPLOSION_GR8_RECOILLESS_RIFLE_BACKBLAST; bb.name = "cookie/mini-silo/backblast"; bb.damage = g_bbDamage;
            g_bbBlast = g_bbDamage ? hf->add_explosion(mod, &bb) : 0;
            if (!g_bbBlast) hf->log(mod, "backblast: refused (%s): launches without it", hf->last_log(mod));
            HfExplosion tf = {sizeof tf}; tf.base = HF_EXPLOSION_MLS4X_COMMANDO_BACKBLAST; tf.name = "cookie/mini-silo/tube_flash"; tf.damage = g_bbDamage;
            g_tfBlast = MS_TUBE_FLASH && g_bbDamage ? hf->add_explosion(mod, &tf) : 0;
            if (MS_TUBE_FLASH && !g_tfBlast) hf->log(mod, "tube flash: refused (%s): launches without it", hf->last_log(mod));
            HfExplosion pf = {sizeof pf}; pf.base = MS_PUFF_LOOK; pf.name = "cookie/mini-silo/launch_puff"; pf.damage = g_bbDamage;
            pf.inner_radius = 0.05f; pf.outer_radius = 0.1f; pf.shockwave_radius = 0.1f;          /* 1.0.3: the round puff (MS_PUFF) */
            g_puff = MS_PUFF && g_bbDamage ? hf->add_explosion(mod, &pf) : 0;
            if (MS_PUFF && !g_puff) hf->log(mod, "launch puff: refused (%s): launches without it", hf->last_log(mod));
        }
    }
    if (!g_missile) hf->log(mod, "the missile was refused (%s): the pointer aims but nothing leaves", hf->last_log(mod));
    if (hf_on_weapon(mod, OnWeapon, NULL, 0) != 0) hf->log(mod, "no weapon events: the pointer in your hand is not seen, nothing leaves");
    g_net.on = hf->send != NULL && hf->session != NULL && hf->load_package != NULL && hf->subscribe != NULL && hf->subscribe(mod, HF_ON_MESSAGE, NetOnMessage, NULL, 0) == 1;
    if (!g_net.on) hf->log(mod, "co-op: no messages between machines: it fires only when you host or play alone, and teammates do not see your missiles");
    if (g_net.on && hf_on_damage(mod, NetOnDamage, NULL, 0) != 0) { g_friendOwns = 0; hf->log(mod, "co-op: damage is not heard: teammates' missiles are fired in the host's name"); }
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    AimReady(hf);                                                              /* 0.3.1: the camera hook, asked for at load as the Auditor does */
    if (hf_on_game_thread(mod, Tick, NULL) != 0) hf->log(mod, "no game-thread hook: nothing fires");
    hf->log(mod, "MS-12 Hailstorm " MS_VERSION ": stratagem %u, code " MS_CODE ", pointer %016llx, pack %016llx, rack %016llx, fire modes %u / %u, missile %u; game build %s",
        g_stratagem, (unsigned long long)g_pointer, (unsigned long long)g_pack, (unsigned long long)g_rack, g_ablM1, g_ablM2, g_missile,
        g_buildOk ? "as expected" : "NOT " MS_GAME_BUILD ": nothing fires");
    return 0;
}
