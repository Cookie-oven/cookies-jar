/* Utility Slot (cookie.utility-slot) 0.2.9: our own utility slot for Helldivers 2 on HellForge.
 *
 * Key 3 is always the support weapon, key 6 is always the utility (Solo Silo remote, C4 detonator or a copy).
 * The game has one support slot, so the second item is kept the way MajorXAce's Utility Support Slot (MIT) found:
 * the game's attach function puts an entity into slot 3 without detaching the old occupant, which stays parented to
 * the Helldiver (the "stored" item). Everything here is worked out from what the game shows each frame; there is no
 * remembered pair that can go stale, and nothing switches the mod off for the rest of a life. See DESIGN.md.
 *
 * Game thread only (on_game_thread + one event listener). The badge draws on the render thread from two atomics. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "hellforge_mod.h"
#include "hellforge_globals.h"
#include "pins.h"
#include "config.h"
#include "hd2_actions.h"

static const HfApi* hf;
static HfMod* me;

/* ---- memory ----------------------------------------------------------------------------------------------------- */
static uint32_t u32(const void* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t u64(const void* p) { uint64_t v; memcpy(&v, p, 8); return v; }
static int addr_ok(uintptr_t a, size_t n) { return a >= 0x10000 && a < 0x00007fffffff0000ull && n < 0x10000000; }
static int rd(uintptr_t a, void* out, size_t n) { return addr_ok(a, n) && hf->read(a, out, n) == 0; }
static int rdp(uintptr_t a, uintptr_t* out) { return rd(a, out, 8) && addr_ok(*out, 8); }
static int valid_id(uint32_t id) { return id && id != UINT32_MAX; }

/* The game's id -> index hash tables (data, capacity, empty key, multiplier), as USS's lookup(). */
static int lookup(uintptr_t table, uint32_t key, uint32_t* index)
{
    unsigned char h[20], row[8];
    uint32_t cap, empty, mult, p;
    uintptr_t data;
    if (!rd(table, h, 20)) return 0;
    data = (uintptr_t)u64(h); cap = u32(h + 8); empty = u32(h + 12); mult = u32(h + 16);
    if (!cap || cap > 1048576 || (cap & (cap - 1)) || !addr_ok(data, (size_t)cap * 8)) return 0;
    for (p = 0; p < cap && p < 128; ++p) {
        uint32_t bucket = (key * mult + p) & (cap - 1);
        if (!rd(data + (uintptr_t)bucket * 8, row, 8)) return 0;
        if (u32(row) == key) { *index = u32(row + 4); return *index != UINT32_MAX; }
        if (u32(row) == empty) return 0;
    }
    return 0;
}

/* ---- game module, globals and checked entry points --------------------------------------------------------------- */
static uintptr_t game;
static uintptr_t glob[5];        /* entity, player, inventory, held, weapon managers (USS's resolve()) */
static int64_t records;          /* entity records from the EntityManager (HellForge moves them) */
static uintptr_t fn_attach, fn_state, fn_weapon, fn_drop, fn_send;
static int ready, refused;

static int pin_ok(uint32_t rva, const unsigned char* pin, size_t n)
{
    unsigned char buf[400];
    char pattern[1300];
    size_t i;
    if (n > sizeof buf || !rd(game + rva, buf, n)) return 0;
    if (!memcmp(buf, pin, n)) return 1;
    /* SDK 13 code_matches: the code from before any hook (another mod may have hooked one of these). */
    if (hf->size < offsetof(HfApi, code_matches) + sizeof hf->code_matches || !hf->code_matches) return 0;
    for (i = 0; i < n; ++i) snprintf(pattern + i * 3, 4, i + 1 < n ? "%02X " : "%02X", pin[i]);
    return hf->code_matches(game + rva, pattern) != 0;
}

/* 0.2.2 Silo aim: two game calls HellForge's silo countdown makes (mod-loader/abilities.c, build 25480438), checked by
 * their first 32 bytes: the missile a remote is linked to, and an entity's guidance target. */
#define SILO_LINKED_RVA 0x76B410u
#define SILO_GUIDE_RVA 0x919940u
static const unsigned char pin_silo_linked[32] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x48, 0x89, 0x6c, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18,
    0x48, 0x89, 0x7c, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xec, 0x20, 0x8b, 0x05, 0x04, 0x88, 0xd1, 0x02};
static const unsigned char pin_silo_guide[32] = {0x40, 0x55, 0x3b, 0x15, 0xec, 0xa2, 0xb6, 0x02, 0x49, 0x8b, 0xe8, 0x4c, 0x8b, 0x15, 0x86, 0xd2,
    0xa0, 0x02, 0x75, 0x07, 0xb8, 0xff, 0xff, 0xff, 0xff, 0xeb, 0x75, 0x45, 0x8b, 0x8a, 0x48, 0x08};
static uintptr_t fn_linked, fn_guide;
/* 0.2.3 launch guard: the linker's record for a remote (HellForge abilities.c LinkRecord, its pin there). */
#define SILO_RECORD_RVA 0x4FD6F0u
static const unsigned char pin_silo_record[32] = {0x48, 0x83, 0xec, 0x28, 0x4c, 0x8b, 0xd1, 0x48, 0x85, 0xc9, 0x75, 0x07, 0x33, 0xc0, 0x48, 0x83,
    0xc4, 0x28, 0xc3, 0x8b, 0x41, 0x08, 0x3b, 0x05, 0x18, 0x65, 0xf8, 0x02, 0x0f, 0x84, 0x94, 0x00};
static uintptr_t fn_record;
/* 0.2.7: the user (12-01): "make it so the remote cant be used up unless it got at least 1 tag for the missile to start".
 * Log 01794bef: a 0.24 s press whose marks were all 10 km max-range ends (no ground hit), the guard held the launch, and
 * the game used up the remote anyway: the missile stayed in its silo for good. The remote's use ends in the game's
 * DespawnEntity (game.dll+0xFDC310, GAME-CODE-MAP section 0: it queues the entity for removal). While a guarded Solo Silo
 * remote is in hand and its laser has not tagged a place on the map, that call is refused for it (only it, only within
 * 300 ms of the last frame it was seen so, only on a machine that is not a joiner), and the tick puts the remote back in
 * the support slot and in hand. The refusals and the caller's address are logged ("silo keep:" lines). */
#define DESPAWN_RVA 0xFDC310u
static const unsigned char pin_despawn[32] = {0x48, 0x89, 0x5c, 0x24, 0x08, 0x57, 0x48, 0x83, 0xec, 0x30, 0x3b, 0x15, 0x4c, 0x82, 0x4a, 0x02,
    0x8b, 0xda, 0x48, 0x8b, 0xf9, 0x0f, 0x84, 0xd4, 0x00, 0x00, 0x00, 0x8b, 0xca, 0xe8, 0xbe, 0xd7};
typedef void (*DespawnFn)(void*, uint32_t);
static DespawnFn despawn_orig;
static atomic_uint keep_id, keep_refused, keep_caller;
static atomic_ullong keep_until;
static void despawn_detour(void* manager, uint32_t entity)
{
    uint32_t k = atomic_load(&keep_id);
    if (k && entity == k && GetTickCount64() < atomic_load(&keep_until)) {
        atomic_store(&keep_caller, (unsigned)((uintptr_t)__builtin_return_address(0) - game));
        atomic_fetch_add(&keep_refused, 1);
        return;
    }
    despawn_orig(manager, entity);
}
static void keep_off(void) { atomic_store(&keep_until, 0); atomic_store(&keep_id, 0); }

/* 0.2.9 (12-03): log only. 0.2.7's refused delete came from game.dll+0x13BECA0, which REPLACES an entity (spawns a new one,
 * then deletes the old): refusing the delete left a broken copy of the remote. 0x13BECA0 runs from a queue filled by
 * game.dll+0x13BFB40 ("replace entity N"), which 21 game systems call. To find which one uses up a Solo Silo remote (and so
 * where an untagged use can be stopped BEFORE it starts), this hook writes down the call chain of every request for the
 * remote in the support slot. It changes nothing: every call goes through. */
#define REPLACE_RVA 0x13BFB40u
static const unsigned char pin_replace[32] = {0x48, 0x89, 0x5c, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41,
    0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xec, 0x50, 0x44, 0x3b, 0x05, 0xd4, 0x40, 0x0c, 0x02};
typedef void* (*ReplaceFn)(void*, void*, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static ReplaceFn replace_orig;
static atomic_uint probe_id, probe_seq;
static atomic_ullong probe_until;
#define PROBE_FRAMES 12
static uint32_t probe_rva[PROBE_FRAMES], probe_n, probe_entity, probe_p4, probe_p5, probe_p9, probe_p6;
static unsigned probe_logged;
static void* replace_detour(void* mgr, void* out, uint64_t old, uint64_t p4, uint64_t p5, uint64_t p6, uint64_t p7, uint64_t p8,
    uint64_t p9, uint64_t p10, uint64_t p11)
{
    uint32_t w = atomic_load(&probe_id);
    if (w && (uint32_t)old == w && GetTickCount64() < atomic_load(&probe_until)) {
        void* fr[PROBE_FRAMES + 1];
        USHORT n = RtlCaptureStackBackTrace(1, PROBE_FRAMES, fr, NULL);
        uint32_t k = 0;
        for (USHORT i = 0; i < n && k < PROBE_FRAMES; ++i) {
            uintptr_t a = (uintptr_t)fr[i];
            probe_rva[k++] = (a > game && a - game < 0x4000000) ? (uint32_t)(a - game) : 0xFFFFFFFFu;
        }
        probe_n = k; probe_entity = (uint32_t)old; probe_p4 = (uint32_t)p4; probe_p5 = (uint32_t)p5; probe_p9 = (uint32_t)p9;
        probe_p6 = (uint32_t)p6;
        atomic_fetch_add(&probe_seq, 1);
    }
    return replace_orig(mgr, out, old, p4, p5, p6, p7, p8, p9, p10, p11);
}
static void probe_report(void)
{
    unsigned q = atomic_load(&probe_seq);
    if (q == probe_logged) return;
    probe_logged = q;
    char buf[PROBE_FRAMES * 12 + 8]; size_t o = 0;
    for (uint32_t i = 0; i < probe_n && o + 12 < sizeof buf; ++i)
        o += (size_t)snprintf(buf + o, sizeof buf - o, probe_rva[i] == 0xFFFFFFFFu ? " ?" : " %X", probe_rva[i]);
    buf[o] = 0;
    float t; memcpy(&t, &probe_p6, 4);
    hf->log(me, "silo probe: the game asked to replace remote %u (request %u; args %u, %u, delay %.2f s, flags %X); called from game.dll+%s",
        probe_entity, q, probe_p4, probe_p5, (double)t, probe_p9, buf);
}

static int setup(void)
{
    static const uint32_t rvas[] = {0x518C2A, 0x3A4BDE, 0x3A9E00, 0x4AABCA, 0xC30B8};
    static const uint32_t targets[] = {0x3326B90, 0x3326468, 0x3326738, 0x3326420, 0x3326DC0};
    static const unsigned char lea_a[4] = {0x4c, 0x8d, 0x3c, 0xcd}, lea_b[3] = {0x48, 0x8d, 0x80};
    unsigned char ins[8], b[7];
    size_t size = 0;
    int32_t da, db;
    unsigned i;
    if (ready || refused) return ready;
    game = hf->module_base("game.dll", &size);
    if (!game || size < 0x3484570) { refused = 1; hf->log(me, "game.dll not found; off"); return 0; }
    for (i = 0; i < 5; ++i) {
        int32_t disp;
        if (!rd(game + rvas[i], ins, 7)) { refused = 1; break; }
        memcpy(&disp, ins + 3, 4);
        if ((int64_t)rvas[i] + 7 + disp != targets[i]) { refused = 1; break; }
        glob[i] = game + targets[i];
    }
    if (refused) { hf->log(me, "manager pin %u differs from build 25480438; off", i); return 0; }
    /* Where HellForge put the entity records, from the two instructions that use them (as USS cookie.1). */
    if (!rd(game + 0xA3C29E + 102, ins, 8) || !rd(game + 0xFD9D40 + 155, b, 7) || memcmp(ins, lea_a, 4) || memcmp(b, lea_b, 3)) {
        refused = 1; hf->log(me, "entity-records instructions not found; off"); return 0;
    }
    memcpy(&da, ins + 4, 4); memcpy(&db, b + 3, 4);
    if ((da & 7) || (int64_t)da != (int64_t)db * 8) { refused = 1; hf->log(me, "entity-records offsets disagree; off"); return 0; }
    records = da;
    if (pin_ok(PIN_ATTACH_RVA, pin_attach, sizeof pin_attach)) fn_attach = game + PIN_ATTACH_RVA;
    if (pin_ok(PIN_SELECT_STATE_RVA, pin_select_state, sizeof pin_select_state)) fn_state = game + PIN_SELECT_STATE_RVA;
    if (pin_ok(PIN_SELECT_WEAPON_RVA, pin_select_weapon, sizeof pin_select_weapon)) fn_weapon = game + PIN_SELECT_WEAPON_RVA;
    if (pin_ok(PIN_DROP_ENTITY_RVA, pin_drop_entity, sizeof pin_drop_entity)) fn_drop = game + PIN_DROP_ENTITY_RVA;
    if (pin_ok(PIN_SEND_INVENTORY_RVA, pin_send_inventory, sizeof pin_send_inventory)) fn_send = game + PIN_SEND_INVENTORY_RVA;
    hf->log(me, "ready: records %+lld; attach %s, select %s/%s, drop %s, send %s", (long long)records,
        fn_attach ? "ok" : "OFF", fn_state ? "ok" : "OFF", fn_weapon ? "ok" : "OFF", fn_drop ? "ok" : "OFF", fn_send ? "ok" : "OFF");
    if (pin_ok(SILO_LINKED_RVA, pin_silo_linked, sizeof pin_silo_linked) && pin_ok(SILO_GUIDE_RVA, pin_silo_guide, sizeof pin_silo_guide)) {
        fn_linked = game + SILO_LINKED_RVA; fn_guide = game + SILO_GUIDE_RVA;
    }
    if (pin_ok(SILO_RECORD_RVA, pin_silo_record, sizeof pin_silo_record)) fn_record = game + SILO_RECORD_RVA;
    if (US_SILO_KEEP && US_SILO_GUARD && fn_record) {
        if (!pin_ok(DESPAWN_RVA, pin_despawn, sizeof pin_despawn)) hf->log(me, "silo keep: OFF (the game's DespawnEntity differs from the reviewed bytes)");
        else if (hf->hook(me, game + DESPAWN_RVA, (void*)despawn_detour, (void**)&despawn_orig) != 0 || !despawn_orig) {
            despawn_orig = NULL; hf->log(me, "silo keep: OFF (the DespawnEntity hook was refused: %s)", hf->last_log ? hf->last_log(me) : "?");
        } else hf->log(me, "silo keep: on (a Solo Silo remote is not used up before its laser tags a place on the map)");
    }
    if (fn_record) {
        if (!pin_ok(REPLACE_RVA, pin_replace, sizeof pin_replace)) hf->log(me, "silo probe: OFF (the game's replace request differs from the reviewed bytes)");
        else if (hf->hook(me, game + REPLACE_RVA, (void*)replace_detour, (void**)&replace_orig) != 0 || !replace_orig) {
            replace_orig = NULL; hf->log(me, "silo probe: OFF (the hook was refused: %s)", hf->last_log ? hf->last_log(me) : "?");
        } else hf->log(me, "silo probe: on (log only: where the game uses up a Solo Silo remote)");
    }
    hf->log(me, "silo launch guard: %s", !US_SILO_GUARD ? "off (US_SILO_GUARD 0)" : fn_record ? "on (a Solo Silo remote launches only at a place on the map)"
                                                       : "OFF (the linker record code differs from the reviewed bytes)");
    hf->log(me, "silo aim: %s", fn_linked ? (US_SILO_AIM ? "on (a used remote's missile is steered to where its laser pointed)" : "log only (US_SILO_AIM 0)")
                                         : "OFF (the game's link / guidance code differs from the reviewed bytes)");
    if (!fn_attach || !fn_state || !fn_weapon) { refused = 1; hf->log(me, "a swap function differs from the reviewed bytes; off"); return 0; }
    ready = 1;
    return 1;
}

/* ---- the local Helldiver's inventory ------------------------------------------------------------------------------ */
typedef struct Inv {
    uintptr_t inventory;          /* InventoryManager (attach / select / drop take it) */
    uintptr_t row_address;
    unsigned char row[48];        /* +0 primary, +4 secondary, +8 support, +12 backpack, +24, +28 selector, +40 meta */
    uint32_t avatar, slot[4], selector, held;
} Inv;

static int read_inv(Inv* o)
{
    uintptr_t roots[5], owned, rows, held_rows;
    uint32_t unit, oi, ii, hi;
    unsigned char header[24], arrays[24], descriptor[24];
    unsigned k;
    memset(o, 0, sizeof *o);
    for (k = 0; k < 5; ++k) if (!rdp(glob[k], &roots[k])) return 0;
    if (!rd(roots[1] + 0x3A8, &unit, 4) || !valid_id(unit) || !lookup(roots[0] + 0xF21A88, unit, &oi) || oi > 1048576 ||
        !rd((uintptr_t)((int64_t)roots[0] + records - 0x1440) + (uintptr_t)oi * 24, header, 24)) return 0;
    o->avatar = u32(header + 8);
    if (!valid_id(o->avatar) || !lookup(roots[2] + 40, o->avatar, &ii) || ii > 4096 || !rd(roots[2] + 64, arrays, 24)) return 0;
    rows = (uintptr_t)u64(arrays + 16);
    if (!rdp((uintptr_t)u64(arrays) + (uintptr_t)ii * 8, &owned) || !rd(owned, descriptor, 24) || memcmp(descriptor, header, 24) ||
        !rd(rows + (uintptr_t)ii * 48, o->row, 48)) return 0;
    o->row_address = rows + (uintptr_t)ii * 48;
    o->inventory = roots[2];
    for (k = 0; k < 4; ++k) o->slot[k] = u32(o->row + k * 4);
    o->selector = u32(o->row + 28);
    if (!lookup(roots[3] + 0x30, o->avatar, &hi) || hi >= 16384 || !rdp(roots[3] + 0x60, &held_rows) ||
        !rd(held_rows + (uintptr_t)hi * 0x1D0, &o->held, 4)) return 0;
    return 1;
}

/* ---- weapons ------------------------------------------------------------------------------------------------------ */
enum { CLS_NONE = 0, CLS_UTILITY, CLS_ORDINARY };
typedef struct Weapon { uint32_t entity, parent, kind; unsigned char identity[8]; int cls; } Weapon;

/* Utilities by weapon identity (8-byte resource id, memory order), from USS's weapon_policy.h. */
static const unsigned char utility_ids[][8] = {
    {0xaa, 0x79, 0xca, 0x92, 0x05, 0x46, 0x13, 0xfc}, /* Solo Silo remote */
    {0x3d, 0x2f, 0xf5, 0x21, 0x63, 0x0d, 0xf5, 0x51}, /* C4 detonator */
    {0x0d, 0x3d, 0x59, 0x28, 0xb6, 0xf9, 0x41, 0xa5}, /* Compendium Shredder remote (a Silo copy) */
};
static unsigned char derived_ids[32][8]; /* mod-made copies of a utility (content list, at ENTITIES_READY) */
static unsigned derived_count;
/* Identities the game itself put in the support slot (kind 0 copies of support weapons still count). */
static unsigned char support_seen[16][8];
static unsigned support_seen_count, support_seen_next;

static int is_utility(const unsigned char id[8])
{
    unsigned i;
    for (i = 0; i < sizeof utility_ids / 8; ++i) if (!memcmp(id, utility_ids[i], 8)) return 1;
    for (i = 0; i < derived_count; ++i) if (!memcmp(id, derived_ids[i], 8)) return 1;
    return 0;
}
static int seen_support(const unsigned char id[8])
{
    unsigned i;
    for (i = 0; i < support_seen_count; ++i) if (!memcmp(id, support_seen[i], 8)) return 1;
    return 0;
}
static void note_support(const unsigned char id[8])
{
    if (seen_support(id)) return;
    memcpy(support_seen[support_seen_next], id, 8);
    support_seen_next = (support_seen_next + 1) % 16;
    if (support_seen_count < 16) ++support_seen_count;
}

/* The weapon manager: +0x20 id table, +12 count, +56 unit pointers (descriptor: +0 identity, +8 entity), +64 rows of
 * 48 bytes (+4 parent, +12 kind: 2 support). */
static int weapon_at(uintptr_t manager, const unsigned char* header, uint32_t index, Weapon* w)
{
    uintptr_t unit;
    unsigned char d[24], row[16];
    if (!rdp((uintptr_t)u64(header + 56) + (uintptr_t)index * 8, &unit) || !rd(unit, d, 24) ||
        !rd((uintptr_t)u64(header + 64) + (uintptr_t)index * 48, row, 16)) return 0;
    w->entity = u32(d + 8); w->parent = u32(row + 4); w->kind = u32(row + 12);
    memcpy(w->identity, d, 8);
    w->cls = is_utility(w->identity) ? CLS_UTILITY : (w->kind == 2 || seen_support(w->identity)) ? CLS_ORDINARY : CLS_NONE;
    (void)manager;
    return 1;
}
static int weapon_info(uint32_t entity, Weapon* w)
{
    uintptr_t manager;
    unsigned char header[72];
    uint32_t index;
    memset(w, 0, sizeof *w);
    if (!valid_id(entity) || !rdp(glob[4], &manager) || !rd(manager, header, 72) || !lookup(manager + 0x20, entity, &index) ||
        index >= u32(header + 12) || index >= 16384) return 0;
    return weapon_at(manager, header, index, w) && w->entity == entity;
}

/* Every support-class weapon parented to the avatar that is in no slot and not held: what we keep. */
#define MAX_STORED 4
static unsigned scan_stored(const Inv* inv, Weapon* out)
{
    static unsigned char rows[64 * 48];
    uintptr_t manager;
    unsigned char header[72];
    uint32_t count, i, j, chunk;
    unsigned n = 0;
    if (!rdp(glob[4], &manager) || !rd(manager, header, 72)) return 0;
    count = u32(header + 12);
    if (!count || count > 16384 || count > u32(header)) return 0;
    for (i = 0; i < count && n < MAX_STORED; i += chunk) {
        chunk = count - i < 64 ? count - i : 64;
        if (!rd((uintptr_t)u64(header + 64) + (uintptr_t)i * 48, rows, (size_t)chunk * 48)) return n;
        for (j = 0; j < chunk && n < MAX_STORED; ++j) {
            Weapon w;
            if (u32(rows + j * 48 + 4) != inv->avatar) continue;
            if (!weapon_at(manager, header, i + j, &w) || w.cls == CLS_NONE) continue;
            if (w.entity == inv->slot[0] || w.entity == inv->slot[1] || w.entity == inv->slot[2] || w.entity == inv->slot[3] ||
                w.entity == inv->held) continue;
            out[n++] = w;
        }
    }
    return n;
}

/* The pickup interaction's state (USS's member_fields): [game+0x3326D68] +0x14050 id table, +24 unit pointers, +32 rows of
 * 0x370 (+0xA8 zone, +0xC9 gate). The game's attach accepts an item only in USS's "admissible" state. */
static int attach_admissible(uint32_t entity)
{
    uintptr_t manager, unit;
    unsigned char header[40], d[24];
    uint32_t index, zone;
    unsigned char gate;
    if (!rdp(game + 0x3326D68, &manager) || !rd(manager + 0x14050, header, 40) || !lookup(manager + 0x14050, entity, &index) ||
        index >= 16384 || !rdp((uintptr_t)u64(header + 24) + (uintptr_t)index * 8, &unit) || !rd(unit, d, 24) || u32(d + 8) != entity)
        return 0;
    if (!rd((uintptr_t)u64(header + 32) + (uintptr_t)index * 0x370 + 0xA8, &zone, 4) ||
        !rd((uintptr_t)u64(header + 32) + (uintptr_t)index * 0x370 + 0xC9, &gate, 1)) return 0;
    return (gate == 0 || gate == 1) && (zone == UINT32_MAX || gate == 0);
}

/* Chat box and escape menu (USS's player_sdk_ui_detail): [game+0x347CE28] +0x10 chat (non-zero: open),
 * +0x429C a 24-byte menu stack (+20 depth 1..5 and +0 == 1: escape menu). 0 when unreadable. */
static int ui_busy(unsigned* chat, unsigned* escape)
{
    uintptr_t ui;
    unsigned char c[8], stack[24];
    *chat = *escape = 0;
    if (!rdp(game + 0x347CE28, &ui) || !rd(ui + 0x10, c, 8) || !rd(ui + 0x429C, stack, 24)) return 0;
    *chat = u64(c) != 0;
    *escape = u32(stack + 20) >= 1 && u32(stack + 20) <= 5 && u32(stack) == 1;
    return 1;
}

/* ---- game calls --------------------------------------------------------------------------------------------------- */
typedef void (*AttachFn)(void*, uint32_t, uint32_t, uint32_t);
typedef void (*StateFn)(void*, uint32_t, uint32_t);
typedef void (*WeaponFn)(void*, uint32_t, uint32_t);
typedef void (*DropFn)(void*, uint32_t, uint32_t, uint8_t, void*, uint8_t);
typedef void (*SendFn)(int64_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint64_t);

/* The avatar's action-state record (select_state's first argument), as USS's action_record(). */
static uintptr_t action_record(uint32_t avatar)
{
    uintptr_t manager, context, record;
    uint32_t count, index, who;
    if (!rdp(game + 0x3326D20, &manager) || !rd(manager + 0x70, &count, 4) || !count || count > 4096 ||
        !lookup(manager + 0xF8, avatar, &index) || index >= count || !rdp(manager + 0x110 + (uintptr_t)index * 8, &context) ||
        !rd(context + 8, &who, 4) || who != avatar) return 0;
    record = manager + 0x53DCD0 + (uintptr_t)index * 0x1238;
    return rd(record, &who, 4) && who == avatar ? record : 0;
}
static int select_slot(const Inv* inv, uint32_t slot)
{
    uintptr_t record = action_record(inv->avatar);
    if (!record || slot < 1 || slot > 3 || !valid_id(inv->slot[slot - 1])) return 0;
    ((StateFn)fn_state)((void*)record, slot, 0);
    ((WeaponFn)fn_weapon)((void*)inv->inventory, inv->avatar, slot);
    return 1;
}
static void send_inventory(void)
{
    Inv inv;
    HfSession s = {0};
    if (!US_NET_SEND || !fn_send) return;
    hf->session(me, &s);
    if (s.role == HF_SESSION_SOLO || !read_inv(&inv)) return;
    ((SendFn)fn_send)(-2, inv.avatar, u32(inv.row), u32(inv.row + 4), u32(inv.row + 8), u32(inv.row + 12), u32(inv.row + 24),
        u64(inv.row + 40));
}

/* ---- the HUD's weapon-change notice: [game+0x346D538]+0x394CD8, 40 bytes (USS's HUD record) ------------------------
 * +0 10, +4 display (12), +16 count, +20 pending, +24 count, +28 current, +32 previous. 0.1.0 logs it around our swaps
 * and, after our own attach only, clears a pending notice for our target. */
static struct { uint32_t target; uint64_t until; unsigned logs, cleared; } quiet;
static void hud_quiet_tick(uint64_t now)
{
    uintptr_t root;
    unsigned char rec[40];
    if (!quiet.target) return;
    if (now > quiet.until) { quiet.target = 0; return; }
    if (!rdp(game + 0x346D538, &root) || !rd(root + 0x394CD8, rec, 40) || u32(rec) != 10) return;
    if (quiet.logs < 3) {
        ++quiet.logs;
        hf->log(me, "hud record: count %u pending %u count2 %u current %u previous %u (target %u)",
            u32(rec + 16), u32(rec + 20), u32(rec + 24), u32(rec + 28), u32(rec + 32), quiet.target);
    }
    if (US_HUD_QUIET && !quiet.cleared && u32(rec + 28) == quiet.target && (u32(rec + 20) != 0 || u32(rec + 32) != quiet.target)) {
        uint32_t zero = 0, t = quiet.target;
        hf->write(root + 0x394CD8 + 20, &zero, 4);
        hf->write(root + 0x394CD8 + 32, &t, 4);
        quiet.cleared = 1;
        hf->log(me, "hud: our swap's notice cleared (was pending %u previous %u)", u32(rec + 20), u32(rec + 32));
    }
}

/* ---- badge state (render thread reads) ---------------------------------------------------------------------------- */
static atomic_uint badge_kind; /* 0 none, 1 Silo, 2 C4 */
#include "bindings.h"
#include "badge.h"

/* ---- the controller ----------------------------------------------------------------------------------------------- */
enum { OP_IDLE = 0, OP_TO_PRIMARY, OP_SETTLE, OP_VERIFY };
static struct {
    int stage;
    uint32_t target, avatar, final_slot, away_slot;
    uint64_t started, stage_at;
    const char* why;
} op;
static uint32_t last_avatar, last_support;
static uint64_t pause_until, last_scan;
static uint64_t op_times[8];
static unsigned op_time_next;
static Weapon stored[MAX_STORED];
static unsigned stored_count;
static unsigned key6_was, key3_was;
static uint32_t watch_was;
static uint64_t watch_until;
static int died;
static uint32_t kept_remote;      /* 0.2.7: a remote whose use we refused, going back into the support slot */
static uint32_t kept_final = 3;   /* 0.3.1: the slot drawn after it is back (the Mini-Silo pointer: the weapon you swapped to) */
static uint64_t kept_at;
static unsigned keep_seen, kept_tries;
/* 0.2.1: a utility that left the support slot on its own (Silo fired, C4 used up). While the spent remote is still on
 * the Helldiver we leave him alone (no weapon switch, no attach): switching away mid-launch may be what lost the
 * Silo's rocket. A spent remote is never counted as stored again. */
#define US_SPENT_MAX_MS 10000
static uint32_t spent_id, spent_ignore[4], prev_slot3;
static unsigned char prev_ident[8]; /* 0.3.0: the utility that was in slot 3 last tick */
static unsigned spent_ignore_next, prev_util;
static uint64_t spent_since, util_stored_at;
static void stored_forget_spent(void)
{
    unsigned i, j, n = 0;
    for (i = 0; i < stored_count; ++i) {
        int skip = stored[i].entity == spent_id;
        for (j = 0; j < 4; ++j) if (spent_ignore[j] && stored[i].entity == spent_ignore[j]) skip = 1;
        if (!skip) stored[n++] = stored[i];
    }
    stored_count = n;
}
static void spent_end(const char* how, int keep_ignoring, uint64_t now)
{
    hf->log(me, "spent utility %u: %s after %llu ms", spent_id, how, (unsigned long long)(now - spent_since));
    if (keep_ignoring) { spent_ignore[spent_ignore_next] = spent_id; spent_ignore_next = (spent_ignore_next + 1) % 4; }
    spent_id = 0;
}

static uint64_t now_ms(void) { return GetTickCount64(); }

static int foreground(void)
{
    DWORD pid = 0;
    HWND w = GetForegroundWindow();
    if (!w) return 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

static void op_begin(const Inv* inv, uint32_t target, uint32_t final_slot, const char* why, uint64_t now)
{
    unsigned i, recent = 0;
    for (i = 0; i < 8; ++i) if (op_times[i] && now - op_times[i] < 10000) ++recent;
    if (recent >= 6) { pause_until = now + 5000; hf->log(me, "6 swaps in 10 s: resting 5 s (%s)", why); return; }
    op_times[op_time_next] = now; op_time_next = (op_time_next + 1) % 8;
    memset(&op, 0, sizeof op);
    op.target = target; op.avatar = inv->avatar; op.final_slot = final_slot; op.why = why;
    op.started = op.stage_at = now;
    op.away_slot = valid_id(inv->slot[0]) ? 1 : 2;
    if (inv->selector == 3) {
        if (!select_slot(inv, op.away_slot)) { hf->log(me, "swap (%s): could not draw slot %u", why, op.away_slot); pause_until = now + 1000; return; }
        op.stage = OP_TO_PRIMARY;
    } else op.stage = OP_SETTLE;
    hf->log(me, "swap start (%s): %u into the support slot (was %u), then slot %u", why, target, inv->slot[2], final_slot);
}
static void op_abort(const char* reason, uint64_t now)
{
    hf->log(me, "swap stopped (%s): %s; trying again shortly", op.why ? op.why : "?", reason);
    op.stage = OP_IDLE;
    pause_until = now + 700;
}
static void op_tick(const Inv* inv, uint64_t now)
{
    Weapon t;
    if (inv->avatar != op.avatar) { op_abort("Helldiver changed", now); return; }
    if (now - op.started > 3000) { op_abort("took over 3 s", now); return; }
    if (op.stage == OP_TO_PRIMARY) {
        if (inv->selector == op.away_slot && inv->held == inv->slot[op.away_slot - 1]) { op.stage = OP_SETTLE; op.stage_at = now; }
        return;
    }
    if (op.stage == OP_SETTLE) {
        if (now - op.stage_at < US_SETTLE_MS) return;
        if (inv->selector == 3) { op_abort("support slot drawn again", now); return; }
        if (!weapon_info(op.target, &t)) { op_abort("target gone", now); return; }
        if (t.parent && t.parent != inv->avatar) { op_abort("target belongs to someone else", now); return; }
        if (inv->slot[2] == op.target) { op.stage = OP_VERIFY; op.stage_at = now; return; }
        if (!attach_admissible(op.target)) {
            if (now - op.stage_at > 1000) op_abort("target not in a pickable state", now);
            return;
        }
        quiet.target = op.target; quiet.until = now + 1500; quiet.logs = 0; quiet.cleared = 0;
        ((AttachFn)fn_attach)((void*)inv->inventory, inv->avatar, op.target, 3);
        op.stage = OP_VERIFY; op.stage_at = now;
        return;
    }
    if (op.stage == OP_VERIFY) {
        if (inv->slot[2] != op.target) {
            if (now - op.stage_at > 600) op_abort("slot 3 did not take it", now);
            return;
        }
        send_inventory();
        if (op.final_slot == 3 && inv->selector != 3) select_slot(inv, 3);
        hf->log(me, "swap done (%s): slot 3 = %u in %llu ms", op.why, op.target, (unsigned long long)(now - op.started));
        last_support = op.target; watch_was = 0;
        op.stage = OP_IDLE;
        pause_until = now + 250;
    }
}

/* ---- 0.2.2: Silo aim -----------------------------------------------------------------------------------------------
 * The user (11-26): a quick tap of fire with the Solo Silo remote makes the rocket miss completely. HellForge's reading
 * of the Silo (abilities.c): the remote's laser launches its missile on the first frame it MARKS a point and sets the
 * missile's guidance target to it; the remote's own fire can send the missile off too, and a missile that leaves with
 * no point marked keeps whatever guidance it has (HellForge guards its own copies against flying to (0, 0, 0)). So:
 * while the remote is in hand we keep the point its laser marks (or, until it marks one, where it points, once that
 * point is seen to move: a live aim, not a stale record); when the remote is used and its missile flies, and the laser
 * had NOT launched it while the remote was still in hand, we set that point as its guidance target for
 * US_SILO_GUIDE_MS. Everything is logged ("silo:" lines), so the next play also shows which path a quick tap takes.
 * Managers (HellForge's): LaserDesignator [game+0x3326960] map +0x30, +0x58 instances of 0x38 (+0x2C the point), +0x60
 * a byte each (laser on); SeekingMissile [game+0x3326DF0] map +0x20, +0x50 instances of 0x38 (+0x35 engine, +0x36
 * launched); WeaponLinker [game+0x33267F8] map +0x20; guidance [game+0x3326BD8] map +0x840; no-entity u32 game+0x3483C34. */
typedef uint32_t* (*SiloLinkFn)(void*, uint32_t*, uint32_t);
typedef void (*SiloGuideFn)(void*, uint32_t, const float*);
static struct {
    uint32_t remote, missile;
    uint64_t drawn_at, first_on, fired_at, last_hold;
    unsigned ticks, on_ticks, moves, guided, link_tries;
    int have_on, flew_in_hand, said_gone, joiner;
    unsigned steered;          /* 0.2.5: frames we set the flying missile's target to the laser's point */
    unsigned sky_logs;
    uint64_t steer_log, sky_log;
    float point[3], on_point[3], steer_point[3];
} silo;

static uintptr_t manager_at(uint32_t rva) { uintptr_t m; return rdp(game + rva, &m) ? m : 0; }
static int silo_laser(uint32_t remote, int* on, float p[3])
{
    uintptr_t lasers = manager_at(0x3326960), ons, points;
    uint32_t i;
    unsigned char b;
    if (!lasers || !lookup(lasers + 0x30, remote, &i) || i > 65535 || !rdp(lasers + 0x60, &ons) || !rdp(lasers + 0x58, &points) ||
        !rd(ons + i, &b, 1) || !rd(points + (uintptr_t)i * 0x38 + 0x2C, p, 12)) return 0;
    *on = b != 0;
    return 1;
}
static int silo_flies(uint32_t missile, int* flies)
{
    uintptr_t missiles = manager_at(0x3326DF0), inst;
    uint32_t i;
    unsigned char b[2];
    if (!missiles || !lookup(missiles + 0x20, missile, &i) || i > 65535 || !rdp(missiles + 0x50, &inst) ||
        !rd(inst + (uintptr_t)i * 0x38 + 0x35, b, 2)) return 0;
    *flies = b[0] || b[1];
    return 1;
}
static uint32_t silo_missile_of(uint32_t remote)
{
    uintptr_t linkers = manager_at(0x33267F8);
    uint32_t none, missile, link;
    if (!fn_linked || !linkers || !rd(game + 0x3483C34, &none, 4) || !lookup(linkers + 0x20, remote, &link)) return 0;
    missile = none;
    ((SiloLinkFn)fn_linked)((void*)linkers, &missile, remote);
    return missile != none && valid_id(missile) ? missile : 0;
}
/* A place on a mission map (HellForge's PlausiblePoint), and not the empty (0, 0, 0). */
static int silo_plausible(const float p[3])
{
    int k;
    for (k = 0; k < 3; ++k) if (!(p[k] == p[k]) || p[k] > 1e9f || p[k] < -1e9f) return 0;
    if (p[0] > -0.5f && p[0] < 0.5f && p[1] > -0.5f && p[1] < 0.5f && p[2] > -0.5f && p[2] < 0.5f) return 0;
    return p[0] > -20000.0f && p[0] < 20000.0f && p[1] > -20000.0f && p[1] < 20000.0f && p[2] > -500.0f && p[2] < 3000.0f;
}
/* 0.2.6: the user's throw 11-30 12:14: after real points the laser went past the skyline and its max-range end,
 * (-4193.7, 8712.2, 1830.8), still passed silo_plausible, so the missile was steered 9 km into the sky. A new point more
 * than 1 km from the last steered one is taken only when it is LOWER by 100 m or more (the laser coming down from the
 * sky onto the ground); a jump out and up is the skyline, skipped (logged a few times). */
static int silo_sky_jump(uint64_t now)
{
    float dx, dy, dz;
    if (!silo.steered) return 0;
    dx = silo.point[0] - silo.steer_point[0]; dy = silo.point[1] - silo.steer_point[1]; dz = silo.point[2] - silo.steer_point[2];
    if (dx * dx + dy * dy + dz * dz <= 1000.0f * 1000.0f || dz <= -100.0f) return 0;
    if (silo.sky_logs++ < 3 || now - silo.sky_log >= 1000) {
        silo.sky_log = now;
        hf->log(me, "silo: laser point (%.1f, %.1f, %.1f) is %.0f m out and %.0f m up from the target: the skyline, not steered",
            (double)silo.point[0], (double)silo.point[1], (double)silo.point[2], (double)sqrtf(dx * dx + dy * dy + dz * dz), (double)dz);
    }
    return 1;
}
/* Each frame the Silo remote is in hand. */
static void silo_hold(uint32_t remote, uint64_t now)
{
    int on, flies;
    float p[3];
    if (silo.remote != remote || silo.fired_at || now - silo.last_hold > 250) { /* a new draw */
        HfSession ses = {0};
        memset(&silo, 0, sizeof silo);
        silo.remote = remote; silo.drawn_at = now;
        hf->session(me, &ses);
        silo.joiner = ses.role == HF_SESSION_JOINER;
    }
    silo.last_hold = now;
    if (!silo.missile && silo.link_tries++ % 15 == 0 && (silo.missile = silo_missile_of(remote)) != 0) /* 4 tries a second */
        hf->log(me, "silo: remote %u in hand, linked to missile %u", remote, silo.missile);
    if (silo_laser(remote, &on, p)) {
        if (silo.ticks++ && memcmp(p, silo.point, 12)) ++silo.moves;
        memcpy(silo.point, p, 12);
        if (on) {
            if (!silo.have_on) {
                silo.first_on = now;
                hf->log(me, "silo: laser on %llu ms after the draw, at (%.1f, %.1f, %.1f)", (unsigned long long)(now - silo.drawn_at),
                    (double)p[0], (double)p[1], (double)p[2]);
            }
            silo.have_on = 1; ++silo.on_ticks; memcpy(silo.on_point, p, 12);
        }
    }
    if (silo.missile && !silo.flew_in_hand && silo_flies(silo.missile, &flies) && flies) {
        silo.flew_in_hand = 1;
        hf->log(me, "silo: missile %u left while the remote is in hand (the laser launched it, %llu ms after the draw)", silo.missile,
            (unsigned long long)(now - silo.drawn_at));
    }
    /* 0.2.5: the user (11-28) held the trigger and moved the laser; the missile came down where the laser first touched
     * the ground. So while the remote is still in hand and its missile flies, every new laser point that is a place on
     * the map becomes the missile's guidance target (0x919940, as the remote's link does). Sky / garbage points are
     * skipped: the missile keeps the last real point. A joiner's missile is the host's: left alone. */
    if (silo.flew_in_hand && US_SILO_AIM && fn_guide && !silo.joiner && silo.ticks && silo_plausible(silo.point) &&
        (!silo.steered || memcmp(silo.point, silo.steer_point, 12)) && !silo_sky_jump(now)) {
        uint32_t g;
        if (lookup(manager_at(0x3326BD8) + 0x840, silo.missile, &g)) {
            ((SiloGuideFn)fn_guide)(NULL, silo.missile, silo.point);
            memcpy(silo.steer_point, silo.point, 12);
            if (!silo.steered++ || now - silo.steer_log >= 1000) {
                silo.steer_log = now;
                hf->log(me, "silo: missile %u steered to the laser (%.1f, %.1f, %.1f), %u time(s)", silo.missile,
                    (double)silo.point[0], (double)silo.point[1], (double)silo.point[2], silo.steered);
            }
        }
    }
}
/* ---- 0.2.3: launch guard ------------------------------------------------------------------------------------------
 * The user (11-28): a quick tap still misses. Log 86623ce9: the laser marked (-946.6, 9843.9, -920.6), about 10 km off and
 * 900 m under the map, 1172 ms after the draw, launched the missile there, and the remote was gone 125 ms later, so nothing
 * corrected it (a tap 2.4 s or more after the draw has always hit). So while a Solo Silo remote is in the support slot its
 * link is marked "no link" (HellForge's MarkLink: the remote's own linker record +4, 0x06212002 -> 0), and its laser
 * launches nothing. When the laser marks a point that is a place on the map, the link goes back and the laser launches the
 * missile as the game does. A garbage mark launches nothing: the remote stays in hand, tap again. Only the vanilla Solo
 * Silo, only a record this machine owns (a shared co-op record is left alone), and the link always goes back when the
 * remote leaves the slot or the Helldiver goes down. */
#define SILO_LINK_MAGIC 0x06212002u
static const unsigned char solo_silo_id[8] = {0xaa, 0x79, 0xca, 0x92, 0x05, 0x46, 0x13, 0xfc};
typedef uint8_t* (*SiloRecordFn)(uint8_t*);
static struct { uint32_t remote; int marked, released, have_last, said_wait; unsigned held_logs; uintptr_t rec; uint64_t junk_since, junk_last; float last[3]; } guard;

/* The remote's linker record: this machine's copy, or (0.2.4) the table's record its resource shares, which HellForge's
 * MarkShared marks too (0.2.3 took only a copy, and a solo remote had none: "no own record", the guard never acted).
 * *why: what failed (0: found); *shared: the table's record. */
static uintptr_t silo_link_record(uint32_t remote, const char** why, int* shared)
{
    uintptr_t linkers = manager_at(0x33267F8), descs, desc, copies = 0, rec;
    uint32_t link, count = 0;
    *why = 0; *shared = 0;
    if (!fn_record) { *why = "record call off"; return 0; }
    if (!linkers) { *why = "no linker manager"; return 0; }
    if (!lookup(linkers + 0x20, remote, &link) || link > 65535) { *why = "remote not in the linker map"; return 0; }
    if (!rdp(linkers + 0x38, &descs) || !rdp(descs + (uintptr_t)link * 8, &desc)) { *why = "no linker descriptor"; return 0; }
    rec = (uintptr_t)((SiloRecordFn)fn_record)((uint8_t*)desc);
    if (!rec || !addr_ok(rec, 12)) { *why = "the record call gave none"; return 0; }
    rd(linkers + 0x90, &count, 4);
    *shared = !(rdp(linkers + 0x98, &copies) && count <= 65535 && rec >= copies && rec + 12 <= copies + (uintptr_t)count * 12);
    return rec;
}
static void guard_release(const char* why)
{
    uintptr_t rec;
    uint32_t magic = 0, back = SILO_LINK_MAGIC;
    const char* fail;
    int shared;
    if (!guard.marked) return;
    guard.marked = 0;
    /* the record looked up again (copies move when one goes); a shared record is the same table entry we marked */
    rec = silo_link_record(guard.remote, &fail, &shared);
    if (!rec) rec = guard.rec;
    if (rec && rd(rec + 4, &magic, 4) && magic == 0) hf->write(rec + 4, &back, 4);
    hf->log(me, "silo guard: remote %u's link back (%s)", guard.remote, why);
}
static void silo_guard_tick(const Inv* inv, const Weapon* support, uint64_t now)
{
    uint32_t remote = support->cls == CLS_UTILITY && !memcmp(support->identity, solo_silo_id, 8) ? inv->slot[2] : 0;
    float p[3];
    int on;
    if (guard.remote && guard.remote != remote) {
        guard_release("the remote left the support slot");
        memset(&guard, 0, sizeof guard);
    }
    if (!remote || !US_SILO_GUARD || !fn_record) return;
    if (guard.remote != remote) {
        memset(&guard, 0, sizeof guard);
        guard.remote = remote;
        if (silo_laser(remote, &on, guard.last)) guard.have_last = 1;
    }
    if (replace_orig) { atomic_store(&probe_id, remote); atomic_store(&probe_until, (unsigned long long)(now + 3000)); }
    if (guard.released) return;
    if (!guard.marked) {
        const char* fail;
        int shared;
        uintptr_t rec = silo_link_record(remote, &fail, &shared);
        uint32_t magic = 0, zero = 0;
        if (!rec || !rd(rec + 4, &magic, 4) || magic != SILO_LINK_MAGIC) {
            /* not linked yet (a fresh pickup links a moment later): look again each frame, say it once */
            if (!guard.said_wait++) hf->log(me, "silo guard: remote %u not guarded yet (%s%s, magic %08X); looking again each frame", remote,
                rec ? "record not a silo link" : fail, rec ? (shared ? ", shared record" : ", own record") : "", magic);
            return;
        }
        hf->write(rec + 4, &zero, 4);
        guard.marked = 1; guard.rec = rec;
        hf->log(me, "silo guard: remote %u in the support slot (%s record); it launches only at a place on the map", remote, shared ? "shared" : "own");
    }
    /* 0.2.7: in hand and not tagged yet: the game may not use it up (refreshed each frame, 300 ms) */
    if (despawn_orig && inv->held == remote && !(silo.remote == remote && silo.joiner)) {
        atomic_store(&keep_id, remote);
        atomic_store(&keep_until, (unsigned long long)(now + 300));
    }
    if (!silo_laser(remote, &on, p)) return;
    /* 0.2.5: the laser's point moves only while the trigger is held. A garbage point from a TAP launches nothing (0.2.3);
     * a trigger HELD past US_SILO_HOLD_MS (the user, 11-28: pointing at the sky first launched 2.5 s late) launches at once,
     * as the game does, and the in-hand steering then puts the missile on the laser's real points. Held = the left mouse
     * button down, or the point still moving (a controller). */
    if (guard.have_last && memcmp(p, guard.last, 12)) {
        if (silo_plausible(p)) {
            hf->log(me, "silo guard: the laser marked (%.1f, %.1f, %.1f), a place on the map", (double)p[0], (double)p[1], (double)p[2]);
            guard_release("the laser launches it there");
            guard.released = 1;
            keep_off(); /* 0.2.7: tagged: the remote may be used up now */
        } else {
            if (!guard.junk_since || now - guard.junk_last > 150) guard.junk_since = now; /* a new press */
            guard.junk_last = now;
            if (guard.held_logs++ < 3)
                hf->log(me, "silo guard: the laser marked (%.1f, %.1f, %.1f), no place on the map: held back until it tags the ground",
                    (double)p[0], (double)p[1], (double)p[2]);
        }
    }
    if (US_SILO_HOLD_LAUNCH && !guard.released && guard.junk_since) {
        int held = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) || HdFireHeld(hf, me, inv->avatar) == 1 || now - guard.junk_last <= 100; /* 0.3.4: the game's fire action too: a controller trigger held still */
        if (!held) guard.junk_since = 0;
        else if (now - guard.junk_since >= US_SILO_HOLD_MS) {
            hf->log(me, "silo guard: trigger held %llu ms on no place on the map: launched now, the laser steers it",
                (unsigned long long)(now - guard.junk_since));
            guard_release("held trigger");
            guard.released = 1;
            keep_off();
        }
    }
    memcpy(guard.last, p, 12); guard.have_last = 1;
}

/* The remote left the support slot on its own (used). */
static void silo_used(uint32_t remote, uint64_t now)
{
    if (silo.remote != remote || silo.fired_at) return;
    silo.fired_at = now;
    hf->log(me, "silo: remote %u used %llu ms after the draw; laser on in %u of %u frame(s)%s; aim (%.1f, %.1f, %.1f) moved %u time(s); missile %u%s",
        remote, (unsigned long long)(now - silo.drawn_at), silo.on_ticks, silo.ticks, silo.have_on ? "" : " (never seen on)",
        (double)silo.point[0], (double)silo.point[1], (double)silo.point[2], silo.moves, silo.missile,
        silo.flew_in_hand ? ", already launched by the laser" : "");
    if (!silo.missile) silo.fired_at = 0;
}
/* After a use: steer the missile once it flies (unless the laser launched it in hand). */
static void silo_guide_tick(uint64_t now)
{
    const float* p;
    int flies;
    uint32_t g;
    HfSession s = {0};
    if (!silo.fired_at) return;
    if (now - silo.fired_at > US_SILO_GUIDE_MS) {
        if (!silo.guided && !silo.flew_in_hand && !silo.said_gone) hf->log(me, "silo: missile %u did not fly within %u ms; left alone", silo.missile, US_SILO_GUIDE_MS);
        silo.fired_at = 0; return;
    }
    if (silo.flew_in_hand) {
        uint32_t g;
        if (silo.steered && fn_guide && lookup(manager_at(0x3326BD8) + 0x840, silo.missile, &g)) {
            ((SiloGuideFn)fn_guide)(NULL, silo.missile, silo.steer_point);
            hf->log(me, "silo: missile %u: launched by the laser, steered %u time(s); final target (%.1f, %.1f, %.1f)", silo.missile,
                silo.steered, (double)silo.steer_point[0], (double)silo.steer_point[1], (double)silo.steer_point[2]);
        } else
            hf->log(me, "silo: missile %u: the game aimed it (laser launch, never steered); left alone", silo.missile);
        silo.fired_at = 0; return;
    }
    if (!silo_flies(silo.missile, &flies)) {
        if (!silo.said_gone++) hf->log(me, "silo: missile %u not found after the use", silo.missile);
        return;
    }
    if (!flies) return;
    p = silo.have_on ? silo.on_point : silo.moves ? silo.point : NULL;
    hf->session(me, &s);
    if (!US_SILO_AIM || !fn_guide || !p || !silo_plausible(p) || s.role == HF_SESSION_JOINER ||
        !lookup(manager_at(0x3326BD8) + 0x840, silo.missile, &g)) {
        hf->log(me, "silo: missile %u flies; not steered (%s)", silo.missile, !US_SILO_AIM ? "US_SILO_AIM 0" : !fn_guide ? "guidance call off" :
            !p ? "the laser never marked or moved" : !silo_plausible(p) ? "its point is no place on a map" :
            s.role == HF_SESSION_JOINER ? "a joiner: the host's game flies it" : "it has no guidance record");
        silo.fired_at = 0; return;
    }
    ((SiloGuideFn)fn_guide)(NULL, silo.missile, p);
    if (!silo.guided++)
        hf->log(me, "silo: missile %u flies %llu ms after the use: steered to the laser's %s point (%.1f, %.1f, %.1f)", silo.missile,
            (unsigned long long)(now - silo.fired_at), silo.have_on ? "marked" : "aimed", (double)p[0], (double)p[1], (double)p[2]);
}

static const Weapon* stored_of(int cls)
{
    unsigned i;
    for (i = 0; i < stored_count; ++i) if (stored[i].cls == cls) return &stored[i];
    return NULL;
}
static void drop_stored(const Inv* inv, const Weapon* w, const char* why)
{
    if (!fn_drop) { hf->log(me, "drop of %u (%s) skipped: drop function differs", w->entity, why); return; }
    ((DropFn)fn_drop)((void*)inv->inventory, inv->avatar, w->entity, 0, NULL, 1);
    hf->log(me, "dropped stored %u (%s)", w->entity, why);
}

/* 0.3.2: the Helldiver's health record (HealthManager +0x1020 count, +0x1048 descriptors {resource, entity +8}, +0x1058
 * records of 0x1B8, state at +0x19C: 0 / 1 alive, 2 and up dead; the Mini-Silo's enemy lock reads the same). -1: not found. */
static void death_drop(const Inv* inv, const char* why);
static int avatar_life(uint32_t avatar)
{
    static uint32_t hint = UINT32_MAX;
    HfHealthManager* hm = hf_global_HealthManager(me);
    unsigned char h[0x40];
    uint32_t count, i, k, life;
    uintptr_t descriptors, records;
    if (hm == NULL || !rd((uintptr_t)hm + 0x1020u, h, sizeof h)) return -1;
    count = u32(h); descriptors = (uintptr_t)u64(h + 0x28); records = (uintptr_t)u64(h + 0x38);
    if (count == 0 || count > 65536u || !addr_ok(descriptors, 8) || !addr_ok(records, 8)) return -1;
    for (k = 0; k <= count; ++k) {
        uintptr_t d; unsigned char dd[16];
        i = k == 0 ? hint : k - 1;
        if (i >= count || (k > 0 && i == hint)) continue;
        if (!rdp(descriptors + (uintptr_t)i * 8u, &d) || !rd(d, dd, sizeof dd) || u32(dd + 8) != avatar) continue;
        if (!rd(records + (uintptr_t)i * 0x1B8u + 0x19Cu, &life, 4)) return -1;
        hint = i; return (int)life;
    }
    return -1;
}
static void death_watch(const Inv* inv, uint64_t now)
{
    static uint64_t last; static uint32_t who; static int was = -2, said;
    int life;
    if (!US_DEATH_WATCH || !US_DEATH_DROP || died || now - last < 100) return;
    last = now;
    life = avatar_life(inv->avatar);
    if (inv->avatar != who) { who = inv->avatar; was = -2; }
    if (life != was) {
        if (said++ < 40) hf->log(me, "death watch: Helldiver %u health state %d (%s)", inv->avatar, life, life < 0 ? "no record" : life >= 2 ? "dead" : "alive");
        /* only a change from alive (0 / 1, seen before) to dead drops: a first reading never does */
        if (life >= 2 && was >= 0 && was < 2) { was = life; death_drop(inv, "Helldiver down (its health record)"); return; }
        was = life;
    }
}

static void tick(HfMod* mod, float dt, void* user)
{
    Inv inv;
    Weapon support = {0};
    uint64_t now = now_ms();
    unsigned fg, k6, k3, press6, press3, chat, escape;
    (void)mod; (void)dt; (void)user;
    if (hf->game_state(me) != HF_STATE_MISSION || !setup()) {
        atomic_store(&badge_kind, 0); op.stage = OP_IDLE; last_avatar = 0; keep_off(); kept_remote = 0; return;
    }
    if (!read_inv(&inv)) { atomic_store(&badge_kind, 0); return; }
    if (inv.avatar != last_avatar) {
        if (last_avatar) hf->log(me, "new Helldiver %u", inv.avatar);
        last_avatar = inv.avatar; last_support = inv.slot[2]; watch_was = 0; stored_count = 0; died = 0; op.stage = OP_IDLE; last_scan = 0;
        prev_slot3 = inv.slot[2]; prev_util = 0; spent_id = 0; util_stored_at = 0;
        memset(spent_ignore, 0, sizeof spent_ignore);
    }
    hud_quiet_tick(now);
    death_watch(&inv, now);                       /* 0.3.2: before any swap: a death clears the slots */
    if (died) { last_support = inv.slot[2]; kept_remote = 0; return; }
    if (now - last_scan >= 100 || op.stage != OP_IDLE) { stored_count = scan_stored(&inv, stored); last_scan = now; stored_forget_spent(); }
    if (valid_id(inv.slot[2]) && weapon_info(inv.slot[2], &support)) {
        if (support.kind == 2 || support.kind == 0) note_support(support.identity);
        if (support.cls == CLS_NONE) support.cls = CLS_ORDINARY; /* the game put it in the support slot */
    }
    /* 0.2.1: the utility left slot 3 on its own (not our swap, not a pickup): it was used. */
    if (inv.slot[2] != prev_slot3) {
        if (prev_util && valid_id(prev_slot3) && !valid_id(inv.slot[2]) && op.stage == OP_IDLE && !died) {
            Weapon r;
            int alive = weapon_info(prev_slot3, &r);
            /* 0.3.1 (Mini-Silo play 12-16: "swapping weapons drops the laser pointer"): the game asks to use the pointer up on a weapon
             * swap; the Mini-Silo refuses that in its own hook (first in the chain, so ours never sees it) and the pointer is left on the
             * ground. It is never spent: while it exists it goes back into the support slot like a kept remote. */
            int mini = US_MINI_KEEP && badge_kind_of(prev_ident) == BADGE_MINISILO;
            if (!US_MINI_KEEP && badge_kind_of(prev_ident) == BADGE_MINISILO && alive)
                hf->log(me, "mini-silo: pointer %u left the support slot (parent %u%s, selector %u): left where it is", prev_slot3, r.parent, r.parent ? "" : ", on the ground: dropped", inv.selector);
            if ((atomic_load(&keep_refused) != keep_seen || mini) && alive) {
                /* 0.2.7: the game tried to use it up with no tag; we refused: it goes back */
                keep_seen = atomic_load(&keep_refused);
                kept_remote = prev_slot3; kept_at = now; kept_tries = 0; kept_final = mini && inv.selector >= 1 && inv.selector <= 2 ? inv.selector : 3;
                if (mini) hf->log(me, "mini-silo keep: pointer %u left the support slot (a weapon swap: the game wanted it used up, the Mini-Silo refused): parent %u; back in the slot",
                    kept_remote, r.parent);
                else hf->log(me, "silo keep: the game tried to use up remote %u before any tag (called from game.dll+0x%X, refused %u time(s)): kept, parent %u; back in your hands",
                    kept_remote, atomic_load(&keep_caller), keep_seen, r.parent);
                prev_slot3 = inv.slot[2];
                goto slot_seen;
            }
            if (spent_id) spent_end("replaced by a newer one", 1, now);
            spent_id = prev_slot3; spent_since = now;
            hf->log(me, "utility %u left the support slot on its own: %s, parent %u, held %u, selector %u; waiting while it is on the Helldiver",
                spent_id, alive ? "still exists" : "gone", alive ? r.parent : 0, inv.held, inv.selector);
            if (badge_kind_of(prev_ident) == BADGE_SILO) silo_used(spent_id, now); /* 0.2.2; 0.3.0: not for the Mini-Silo pointer */
        }
        prev_slot3 = inv.slot[2];
    }
slot_seen:
    probe_report(); /* 0.2.9 */
    if (atomic_load(&keep_refused) != keep_seen) {
        /* a refusal the slot change did not show (the remote still in the slot, or seen gone first) */
        keep_seen = atomic_load(&keep_refused);
        hf->log(me, "silo keep: a use of remote %u refused (called from game.dll+0x%X, %u in all); slot 3 = %u", atomic_load(&keep_id),
            atomic_load(&keep_caller), keep_seen, inv.slot[2]);
        if (!kept_remote && atomic_load(&keep_id) != inv.slot[2]) { kept_remote = atomic_load(&keep_id); kept_at = now; kept_tries = 0; kept_final = 3; }
        if (spent_id && spent_id == kept_remote) spent_id = 0;
    }
    prev_util = support.cls == CLS_UTILITY;
    if (prev_util) memcpy(prev_ident, support.identity, 8);
    silo_guard_tick(&inv, &support, now); /* 0.2.3 */
    /* 0.2.2 Silo aim: watch the remote's laser while it is in hand; steer its missile after a use. */
    if (support.cls == CLS_UTILITY && inv.held == inv.slot[2] && badge_kind_of(support.identity) == BADGE_SILO) silo_hold(inv.slot[2], now);
    silo_guide_tick(now);
    if (spent_id) {
        Weapon r;
        int alive = weapon_info(spent_id, &r);
        if (!alive) spent_end("gone", 0, now);
        else if (r.parent != inv.avatar) spent_end(r.parent ? "taken by someone else" : "dropped", 0, now);
        else if (now - spent_since > US_SPENT_MAX_MS) spent_end("still on the Helldiver at 10 s; ignoring it from now on", 1, now);
        if (!spent_id) stored_forget_spent();
    }
    {
        const Weapon* su = stored_of(CLS_UTILITY);
        if (!su) util_stored_at = 0;
        else if (!util_stored_at) util_stored_at = now;
    }
    ui_busy(&chat, &escape);
    /* Badge: the utility we carry, stored or in slot 3; hidden in the escape menu (0.1.1). */
    {
        const Weapon* u = stored_of(CLS_UTILITY);
        const unsigned char* id = u ? u->identity : support.cls == CLS_UTILITY ? support.identity : NULL;
        atomic_store(&badge_kind, id && !escape ? badge_kind_of(id) : 0);
    }
    badge_watch(now); /* 0.2.6 */
    fg = foreground() && !chat && !escape; /* 0.1.1: a 6 or 3 typed in chat or pressed in a menu does nothing */
    k6 = utility_key_down(fg, now); /* 0.2.0: the Megapack binding (key 6 until it is used) */
    k3 = fg && (GetAsyncKeyState(US_SUPPORT_KEY) & 0x8000) ? 1 : 0;
    press6 = k6 && !key6_was; press3 = k3 && !key3_was;
    key6_was = k6; key3_was = k3;

    if (op.stage != OP_IDLE) { op_tick(&inv, now); return; }
    if (died) { last_support = inv.slot[2]; kept_remote = 0; return; }
    if (now < pause_until) { last_support = inv.slot[2]; return; }
    /* 0.2.7: a kept remote goes back into the support slot, in hand */
    if (kept_remote) {
        Weapon r;
        if (inv.slot[2] == kept_remote) {
            hf->log(me, "silo keep: remote %u is back in the support slot after %llu ms: tag the ground to launch", kept_remote, (unsigned long long)(now - kept_at));
            kept_remote = 0;
            if (kept_final == 3 && inv.selector != 3) select_slot(&inv, 3);
            last_support = inv.slot[2];
            return;
        }
        if (!weapon_info(kept_remote, &r)) { hf->log(me, "silo keep: remote %u is gone after all (%llu ms)", kept_remote, (unsigned long long)(now - kept_at)); kept_remote = 0; }
        else if (now - kept_at > 4000 || kept_tries >= 4) {
            hf->log(me, "silo keep: remote %u could not go back into the support slot (%u tries, parent %u); it stays on you, key %c draws it", kept_remote, kept_tries,
                r.parent, (char)US_UTILITY_KEY);
            kept_remote = 0;
        } else {
            ++kept_tries;
            last_support = inv.slot[2]; watch_was = 0;
            op_begin(&inv, kept_remote, kept_final, kept_final == 3 ? "remote kept" : "mini-silo pointer kept", now);
            return;
        }
    }

    /* 1. A pickup: slot 3 changed and, within 0.6 s, the old occupant lies on the ground (parent 0). Different
     *    classes: keep both (a kept item of the new one's class drops: the new one replaces it). */
    if (inv.slot[2] != last_support) {
        if (valid_id(last_support)) { watch_was = last_support; watch_until = now + 600; }
        last_support = inv.slot[2];
    }
    if (watch_was) {
        Weapon old;
        if (now > watch_until || inv.slot[2] == watch_was || !weapon_info(watch_was, &old)) watch_was = 0;
        else if (old.parent == 0) {
            uint32_t was = watch_was;
            watch_was = 0;
            if (old.cls != CLS_NONE && support.cls != CLS_NONE && old.cls != support.cls) {
                const Weapon* same = stored_of(support.cls);
                hf->log(me, "pickup: %s %u replaced %s %u in slot 3; keeping both",
                    support.cls == CLS_UTILITY ? "utility" : "support", inv.slot[2], old.cls == CLS_UTILITY ? "utility" : "support", was);
                if (same) drop_stored(&inv, same, "replaced by the new pickup");
                op_begin(&inv, was, inv.selector == 3 ? 3 : 0, "pickup", now);
                return;
            }
        } else if (old.parent != inv.avatar) watch_was = 0; /* someone else has it */
    }

    /* 2. Key 6: the utility. */
    if (press6) {
        const Weapon* u = stored_of(CLS_UTILITY);
        if (support.cls == CLS_UTILITY) {
            if (inv.selector != 3) { select_slot(&inv, 3); return; }
            if (bind_pad) { /* 0.3.4: a controller has no key 3: the same button gives the support weapon back */
                const Weapon* o = stored_of(CLS_ORDINARY);
                if (o) op_begin(&inv, o->entity, 3, "controller button", now);
            }
            return;
        }
        if (u) {
            hf->log(me, "utility %u drawn after %llu s stored", u->entity, (unsigned long long)(util_stored_at ? (now - util_stored_at) / 1000 : 0));
            op_begin(&inv, u->entity, 3, "key 6", now);
            return;
        }
    }
    /* 3. Key 3 while the utility is in hand: back to the support weapon. */
    if (press3 && support.cls == CLS_UTILITY && inv.selector == 3) {
        const Weapon* o = stored_of(CLS_ORDINARY);
        if (o) { op_begin(&inv, o->entity, 3, "key 3", now); return; }
    }
    /* 4. Keep key 3 = support weapon: utility in slot 3 but not in hand, or slot 3 empty (spent / dropped). */
    if (support.cls == CLS_UTILITY && inv.selector != 3 && inv.held != inv.slot[2]) {
        const Weapon* o = stored_of(CLS_ORDINARY);
        if (o) { op_begin(&inv, o->entity, 0, "utility put away", now); return; }
    }
    if (spent_id && press3) spent_end("key 3 pressed", 1, now);
    if (!valid_id(inv.slot[2]) && stored_count && !spent_id) {
        const Weapon* o = stored_of(CLS_ORDINARY);
        op_begin(&inv, (o ? o : &stored[0])->entity, 0, "support slot empty", now);
        return;
    }
}

/* Death: drop what we keep, as the game drops the slots. */
static void death_drop(const Inv* inv, const char* why)
{
    unsigned i;
    if (died) return;
    died = 1; op.stage = OP_IDLE;
    guard_release(why); memset(&guard, 0, sizeof guard); keep_off();
    stored_count = scan_stored(inv, stored);
    hf->log(me, "%s: %u kept item(s) to drop", why, stored_count);
    for (i = 0; i < stored_count; ++i) drop_stored(inv, &stored[i], why);
    stored_count = 0;
}
static void on_down(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfPlayerEvent* e = (const HfPlayerEvent*)event;
    Inv inv;
    (void)mod; (void)user;
    if (!ready || !e->local || !US_DEATH_DROP || !read_inv(&inv)) return;
    death_drop(&inv, "Helldiver down (HellForge's event)");
}

/* Mod-made copies of a utility: an added entity whose base is a known utility. */
static void on_entities(HfMod* mod, HfEvent event, void* user)
{
    uint32_t i;
    HfContent c;
    (void)event; (void)user;
    if (!hf->content || hf->size < offsetof(HfApi, content) + sizeof hf->content) return;
    for (i = 0; derived_count < 32; ++i) {
        unsigned char base[8], id[8];
        memset(&c, 0, sizeof c); c.size = sizeof c;
        if (!hf->content(mod, i, &c)) break;
        if (c.kind != HF_KIND_ENTITY || !c.base || !c.id) continue;
        memcpy(base, &c.base, 8); memcpy(id, &c.id, 8);
        if (is_utility(base) && !is_utility(id)) {
            memcpy(derived_ids[derived_count++], id, 8);
            hf->log(me, "utility copy %016llx (%s)", (unsigned long long)c.id, c.name ? c.name : "?");
            if (c.name && strstr(c.name, "cookie/mini-silo/pointer")) {
                memcpy(minisilo_id, id, 8); have_minisilo = 1;
                hf->log(me, "utility copy %016llx is the Mini-Silo pointer: its own tile, no Silo remote handling", (unsigned long long)c.id);
            }
        }
    }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    const char* build;
    hf = api; me = mod;
    if (api->version < 17) return 1;
    build = api->build_id ? api->build_id() : NULL;
    if (!build || strcmp(build, "25480438")) { api->log(mod, "game build %s is not 25480438; off", build ? build : "?"); return 1; }
    if (!api->on_game_thread(mod, tick, NULL)) { api->log(mod, "game thread not hooked; off"); return 1; }
    api->subscribe(mod, HF_ON_PLAYER_DOWN, on_down, NULL, 0);
    api->on(mod, HF_EVENT_ENTITIES_READY, on_entities, NULL);
    badge_register();
    api->log(mod, "Utility Slot 0.3.5: utility = binding / key %c, key %c = support weapon", (char)US_UTILITY_KEY, (char)US_SUPPORT_KEY);
    return 0;
}
