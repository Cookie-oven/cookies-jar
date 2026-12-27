/* B/AR-23 Backtalk (cookie.backtalk) 0.5.6: a backpack with a self-aiming Liberator on a folding arm. HellForge, game build 25480438.
 *
 * DESIGN.md stage 4: the arm unfolds when you use your backpack (the game's own action, any key), picks the nearest enemy all around you that it can see, follows it,
 * marks it with an orange rhombus and fires short bursts at it. With nothing to aim at it looks round. Empty or lying down: it folds.
 *
 *   pack       our own entity, a copy of the Recoilless Rifle's backpack (no use of its own), own unit cookie/backtalk/pack
 *   rounds     the pack's deposit, 420; it feeds no weapon; the display on the pack shows it
 *   rack       a copy of the Jump Pack's one-item hellpod rack, holding our pack
 *   arm        bt_pose.h (the movement) and bt_aim.h (following a target), plain maths; bt_drive.h (the render step)
 *   eyes       bt_eyes.h: the enemies, the line of sight, the rhombus
 *   gun        bt_fire.h: the bursts, our own round, the flash, teammates; bt_sound.h: its shots
 *   co-op      bt_net.h: messages, the host fires for everybody, the others see harmless rounds; bt_mates.h: the teammates' packs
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
#include "bt_drive.h"
#include "hd2_ground_icon.h"

#define BT_VERSION "0.5.6"
#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define JUMP_RACK 0x61353DF120F27732ull            /* the Jump Pack's hellpod rack: one item */
#define PACK_PACKAGE 0x15EB7241C3616351ull         /* the Recoilless Rifle Backpack's package: our unit and materials are a patch in it (data/) */
#define AVATAR_RESOURCE 0x4D1C334D294DFA97ull      /* a Helldiver */

static const char kDescription[] =
    "A Liberator on a folding arm, fed from a 420-round backpack. Press your backpack key to unfold it. It watches "
    "every side of you, marks its target and answers in short bursts. It always gets the last word.";

static HfRef g_pack, g_rack;
static HfEntityDef g_packDef, g_rackDef;
static HfEditorEntity g_editorEntities[2];
static uint64_t g_payload[2];
static uint32_t g_stratagem;
static int g_dataIn, g_buildOk;
static uint32_t g_wornWas, g_damage;
static HgiSlot g_iconGround = HGI_SLOT(BT_ICON_GROUND, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK);
static HgiSlot g_iconWorn = HGI_SLOT(BT_ICON_WORN, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK);

static int Rd(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }
/* The game's u32 hash maps: {u64 buckets, u32 capacity, u32 empty key, u32 multiplier}, buckets {u32 key, u32 value}. */
static int Map(HfMod* mod, uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20];
    uint64_t buckets; uint32_t capacity, empty, multiplier;
    if (key == 0 || !Rd(mod, header, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 1048576u) return 0;
    uint32_t start = key * multiplier, probes = capacity < 4096u ? capacity : 4096u;
    for (uint32_t i = 0; i < probes; i++)
    {
        uint32_t pair[2];
        if (!Rd(mod, (uintptr_t)(buckets + (uint64_t)((start + i) % capacity) * 8), pair, 8)) return 0;
        if (pair[0] == key) { if (pair[1] == 0xFFFFFFFFu) return 0; *value = pair[1]; return 1; }
        if (pair[0] == empty) return 0;
    }
    return 0;
}
/* What an entity is a copy of, through the game's own record lookup, or 0. */
static uint64_t ResourceOf(HfMod* mod, uint32_t entity)
{
    uint64_t resource = 0; uint32_t check = 0;
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod);
    const uint8_t* d = record != NULL && entity != 0 && entity != 0xFFFFFFFFu ? record(entity) : NULL;
    return d != NULL && Rd(mod, (uintptr_t)d + 8, &check, 4) && check == entity && Rd(mod, (uintptr_t)d, &resource, 8) ? resource : 0;
}
/* Player i's Helldiver while it is alive (Attach Proof 0.5.2's way), or 0. Lifecycle 2 = dead, waiting to be reinforced. */
static uint32_t HelldiverAt(HfMod* mod, uintptr_t pm, uint32_t i)
{
    uint32_t life = 2, network = 0x7FFF;
    if (!Rd(mod, pm + 0x2E0u + 0x38u * i, &life, 4) || life == 2 || !Rd(mod, pm + 0x3A8u + 0x20u * i, &network, 4) || network == 0x7FFF) return 0;
    uint32_t e = HF_API(mod)->entity_of_network(mod, network);
    return ResourceOf(mod, e) == AVATAR_RESOURCE ? e : 0;
}
/* Yours, or 0 */
static uint32_t MyHelldiver(HfMod* mod)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod), user = (uintptr_t)hf_global_LocalUser(mod);
    uint64_t local = 0, peer = 0; uint32_t count = 99;
    if (!pm || !user || !Rd(mod, user + 0xB398u, &local, 8) || local == 0 || !Rd(mod, pm + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t i = 0; i < count; i++) if (Rd(mod, pm + 0x2C8u + 0x38u * i, &peer, 8) && peer == local) return HelldiverAt(mod, pm, i);
    return 0;
}
/* The Backtalk on that Helldiver's back (its entity), or 0. */
static uint32_t WornPack(HfMod* mod, uint32_t avatar)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(mod);
    uint64_t records = 0; uint32_t index = 0, pack = 0;
    if (!inv || avatar == 0 || !Map(mod, inv + 0x28u, avatar, &index) || index >= 0x10000u || !Rd(mod, inv + 0x50u, &records, 8) ||
        records < 0x10000 || !Rd(mod, (uintptr_t)records + (uintptr_t)index * 0x30u + 0x0Cu, &pack, 4)) return 0;
    return g_pack != 0 && ResourceOf(mod, pack) == (uint64_t)g_pack ? pack : 0;
}
/* A pack's rounds (the DepositManager's live amounts) and where they stand, or -1. */
static int RoundsIn(HfMod* mod, uint32_t pack, uintptr_t* where)
{
    uintptr_t dep = (uintptr_t)hf_global_DepositManager(mod);
    uint64_t amounts = 0; uint32_t di = 0, have = 0;
    if (!dep || pack == 0 || !Map(mod, dep + 0x20u, pack, &di) || di >= 0x10000u || !Rd(mod, dep + 0x50u, &amounts, 8) || amounts < 0x10000 ||
        !Rd(mod, *where = (uintptr_t)amounts + (uintptr_t)di * 8u, &have, 4) || have > 999u) return -1;
    return (int)have;
}
#include "bt_mates.h"
/* Switched on, nothing keeps it folded, and still it does not move: say once a pack what each part of the mod sees. */
static void StuckTell(HfMod* mod, uint32_t pack, int out, int rounds, float dt)
{
    static float since; static uint32_t said; static int lines;
    if (!out || g_btStage > 1) { since = 0; return; }                       /* 1: folded, more: it moves */
    since += dt > 0 && dt < 1.0f ? dt : 0;
    if (since < 1.5f || said == pack || lines >= 10) return;
    said = pack; lines++;
    uint32_t ref = BtRefOf(pack);
    HF_API(mod)->log(mod, "STUCK: Backtalk %u is switched on and stays folded: %s; its unit %08x %s, %d rounds, %d looks without our nodes", pack, g_btStage ? "it is driven" : "it is not driven", ref, BtUnitOf(ref) ? "is alive" : "does not read", rounds, g_btBadTries);
}
/* 1 while the pack on your back leans as when you lie, dive or are thrown about (the render step reads its place). */
static int Lying(uint32_t mine, float dt)
{
    static int lying; static float since; float up; ULONGLONG at; uint32_t whose;
    AcquireSRWLockShared(&g_btLock); up = g_btPackPose.r[2][2]; at = g_btPackAt; whose = g_btPackEnt; ReleaseSRWLockShared(&g_btLock);
    if (whose != mine || at == 0 || GetTickCount64() - at > 500) { since = 0; return lying = 0; }
    since = (lying ? up > cosf(BT_STAND_AT * BT_RAD) : up < cosf(BT_LIE_AT * BT_RAD)) ? since + (dt > 0 && dt < 1.0f ? dt : 0) : 0;
    if (since > (lying ? BT_STAND_S : BT_LIE_S)) { lying = !lying; since = 0; }
    return lying;
}
/* 1 while you sit in a vehicle: at once when you climb in, until a moment after you are out. A manned emplacement is none, nor is a
 * row that names something that is gone (0.5.3: a vehicle that vanished must not keep the pack folded). */
static int Riding(HfMod* mod, uint32_t me, float dt)
{
    static int riding, lines; static float since; uint32_t in = HvSeat(mod, me); uint64_t kind = in ? ResourceOf(mod, in) : 0;
    if (kind && !HvEmplacement(kind)) { if (!riding && lines++ < 40) HF_API(mod)->log(mod, "seats: you sit in %u, a %016llx%s", in, (unsigned long long)kind, HvKindOf(kind) ? "" : " (not one of the vehicles known here)"); since = 0; return riding = 1; }
    if (riding && (since += dt > 0 && dt < 1.0f ? dt : 0) > BT_SEAT_S) riding = 0;
    return riding;
}
/* Every game update. `presses`: how often you used your backpack, -1 = ask the game (Tick); the offline test gives its own. */
static void Update(HfMod* mod, int mission, int presses, float dt)
{
    const HfApi* hf = HF_API(mod);
    static int unread, lines, whyWas, whys;
    if (!mission || !g_dataIn || !BtReady(mod, g_buildOk))
    { InterlockedExchange(&g_btLive, 0); InterlockedExchange(&g_btPack, 0); InterlockedExchange(&g_btOn, 0); InterlockedExchange(&g_btOut, 0); InterlockedExchange(&g_btRounds, -1); g_wornWas = 0; BtKeyPresses(0); BtEyes(0, dt); BtFireForget(); BtNetForget(); BtMatesForget(); g_btMe = 0; return; }
    uint32_t me = MyHelldiver(mod), pack = WornPack(mod, me); if (me) g_btMe = me; uintptr_t where = 0;
    int rounds = pack ? RoundsIn(mod, pack, &where) : -1, why = 0, left, used = BtKeyPresses(me);
    if (presses < 0) presses = used;
    if (pack != g_wornWas)                  /* put on, taken off, swapped, died: it always starts switched off */
    {
        InterlockedExchange(&g_btOn, 0);
        if (pack) hf->log(mod, "on your back: Backtalk %u, %d rounds. Use your backpack to unfold it", pack, rounds);
        else hf->log(mod, "Backtalk %u left your back", g_wornWas);
        g_wornWas = pack; g_iconWorn.next = g_iconGround.next = 0.0;
        presses = 0;                        /* a press from before it was on does not count */
        if (pack) BtSoundStart(mod); else BtFxStop();
    }
    if (pack && rounds < 0 && unread++ < 4) hf->log(mod, "Backtalk %u: its count does not read: the display stays as it is", pack);
    if (pack) BtFxLoad(mod, dt);
    InterlockedExchange(&g_btPack, (LONG)pack); InterlockedExchange(&g_btLive, 1);
    int riding = Riding(mod, me, dt);
    if (riding) presses = 0;                /* in a vehicle the key is not for the pack */
    if (pack && presses & 1)
    {
        LONG on = !g_btOn;
        InterlockedExchange(&g_btOn, on);
        if (lines++ < 60) hf->log(mod, "switched %s by your backpack action", on ? "ON" : "OFF");
    }
    if (pack && g_btOn) why = riding ? 3 : rounds == 0 ? 1 : Lying(pack, dt) ? 2 : 0;       /* switched on, but folded for now */
    if (why != whyWas && whys++ < 100) hf->log(mod, "%s", why == 1 ? "empty: it folds until a supply box fills it" : why == 3 ? "you sit in a vehicle: it folds" : why ? "you lie down or are thrown about: it folds" : "it may come out again");
    whyWas = why;
    int out = pack != 0 && g_btOn && !why;
    BtNetClock(mod, dt); BtMatesTick(mod, g_btMe, dt);
    BtEyes(out, dt);
    left = BtFire(mod, out, me, g_eye.hidden > 0 ? 0 : g_eye.t.ent, rounds, dt);
    if (left != rounds)
    {
        uint32_t now = (uint32_t)left;
        if (hf->write(where, &now, 4) == 0) rounds = left;
        else if (!g_gun.off) { g_gun.off = 1; hf->log(mod, "fire: the pack's count cannot be written: it holds fire for this mission"); }
    }
    BtNetState(mod, pack, out, g_eye.t.ent, rounds, dt); StuckTell(mod, pack, out, rounds, dt);
    InterlockedExchange(&g_btRounds, rounds); InterlockedExchange(&g_btOut, out);
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static double clock;
    (void)user;
    if (dt > 0.0f && dt < 5.0f) clock += dt;
    Update(mod, HF_API(mod)->game_state(mod) == HF_STATE_MISSION, -1, dt);
    BtMarkKeep(mod); BtSoundTell(mod);
    if (g_dataIn && g_pack != 0) hgi_set(mod, g_wornWas ? &g_iconWorn : &g_iconGround, (uint64_t)g_pack, clock);
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    g_dataIn = 1;
    g_iconWorn.next = g_iconGround.next = 0.0;                     /* the tables are rebuilt: look again at once */
    HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack); const HfHellpodRack* theirs = hf_record(mod, JUMP_RACK, HfHellpodRack);
    if (rack != NULL && (const HfHellpodRack*)rack != theirs)
    {
        hf->log(mod, "rack: its slots held %016llx and %016llx (%u to spawn); now our pack", (unsigned long long)rack->slot0_item, (unsigned long long)rack->slot1_item, rack->spawn_count);
        rack->slot0_item = g_pack; rack->slot1_item = g_pack;
    }
    else hf->log(mod, "WARNING: the rack has no record of its own: the hellpod brings a Jump Pack");
    HfDeposit* rounds = hf_record(mod, g_pack, HfDeposit); const HfDeposit* stock = hf_record(mod, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK, HfDeposit);
    if (rounds != NULL && (const HfDeposit*)rounds != stock)
    {
        hf->log(mod, "pack: the Recoilless pack holds %u (start %d, a supply box adds %u, feeds %016llx); ours %u, a supply box adds %u, feeds nothing", rounds->capacity,
            rounds->start_amount, rounds->refill_amount, (unsigned long long)rounds->assisted_reload_weapon, BT_FULL, BT_REFILL);
        rounds->capacity = BT_FULL; rounds->start_amount = (int32_t)BT_FULL; rounds->refill_amount = BT_REFILL;
        rounds->assisted_reload_weapon = 0;                        /* as the Maxigun's pack: nobody reloads a launcher out of it */
    }
    else hf->log(mod, "WARNING: the pack has no deposit record of its own: it keeps the Recoilless pack's count");
}

/* Our round and its damage: copies of the Liberator's, then our own fixed numbers. The log says what the copies held. */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod); (void)event; (void)user;
    HfProjectileSettings* g = g_btGhost ? (HfProjectileSettings*)hf->projectile_row(g_btGhost) : NULL; HfDamageInfo* none = g_btGhostDamage ? (HfDamageInfo*)hf->damage_row(g_btGhostDamage) : NULL;
    if (g != NULL && g->type == g_btGhost) { g->velocity = BT_BULLET_SPEED; g->impact_explosion = g->expiry_explosion = 0; g->ricochets = 0; }
    if (none != NULL && none->id == g_btGhostDamage)                    /* the ghosts' row: nothing but the real round's penetration */
    {
        /* 0.5.4: a joined player's hit marker, hit sound and sparks come from their own ghost, by its penetration against the armour, never by its damage: with
         * 0 here every armoured enemy showed a ricochet. A hit of 0 damage also bounces off whatever stops it, unless the row never bounces (above). */
        uint32_t graze = none->armor_penetration[3];
        memset((uint8_t*)none + 4, 0, sizeof *none - 4);
        for (int k = 0; k < 3; k++) none->armor_penetration[k] = BT_AP;
        none->armor_penetration[3] = graze;                             /* the copy's, as the real round's */
    }
    hf->log(mod, "co-op: %s", BtHarmless(mod) ? "rounds are shown to joined players by a copy that does no damage (it penetrates as the real one, for their hit marker)" : "the harmless copy of the round is not there: teammates' rounds stay unseen");
    HfProjectileSettings* p = g_btRound ? (HfProjectileSettings*)hf->projectile_row(g_btRound) : NULL; HfDamageInfo* d = g_damage ? (HfDamageInfo*)hf->damage_row(g_damage) : NULL;
    if (p == NULL || d == NULL || p->type != g_btRound || d->id != g_damage) { hf->log(mod, "round: its rows do not read: it fires the Liberator's as it is"); return; }
    hf->log(mod, "round: the Liberator's: %d / %d durable, AP %u %u %u %u, demolition %u, stagger %u, push %u, %.0f m/s, %.2f g, drag %.2f, drop %.2f, lives %.1f s, explosion %u", d->standard_damage, d->durable_damage,
        d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3], d->demolition, d->stagger, d->push_force, (double)p->velocity, (double)p->mass, (double)p->drag, (double)p->gravity, (double)p->lifetime, p->impact_explosion);
    d->standard_damage = BT_DAMAGE; d->durable_damage = BT_DURABLE;
    for (int k = 0; k < 3; k++) d->armor_penetration[k] = BT_AP;        /* the fourth, a flat graze, stays the copy's */
    p->velocity = BT_BULLET_SPEED;
    hf->log(mod, "round: ours (type %u, damage %u): %d / %d durable, AP %u, %.0f m/s, %.0f a minute in bursts of about %d", g_btRound, g_damage, BT_DAMAGE, BT_DURABLE, BT_AP, (double)BT_BULLET_SPEED, (double)BT_RPM, BT_BURST);
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*) || hf->entity_of_network == NULL)
    { hf->log(mod, "off: needs HellForge mod SDK 17 (this one is %u)", hf->version); return 1; }
    g_buildOk = hf->build_id != NULL && strcmp(hf->build_id(), BT_GAME_BUILD) == 0;
    g_packDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/backtalk/backpack", .base = HF_ENTITY_RECOILLESS_RIFLE_BACKPACK, .unit = BT_PACK_UNIT, .own_all = 1,
        .title = BT_PACK_TITLE, .designation = BT_DESIGNATION, .description = kDescription};
    g_pack = hf->register_entity(mod, &g_packDef);
    if (!g_pack) { hf->log(mod, "the pack was refused: %s", hf->last_log(mod)); return 1; }
    g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/backtalk/rack", .base = JUMP_RACK, .own_all = 1,
        .title = BT_PACK_TITLE, .designation = BT_DESIGNATION, .description = kDescription};
    g_rack = hf->register_entity(mod, &g_rackDef);
    if (!g_rack) { hf->log(mod, "the rack was refused: %s", hf->last_log(mod)); return 1; }

    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (!section) hf->log(mod, "the \"%s\" heading was refused: the Backtalk stays beside the backpacks", NEW_HEADING_TITLE);
    g_payload[0] = g_rack; g_payload[1] = SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_LIFT850_JUMP_PACK;
    s.name = "cookie/backtalk/stratagem";
    s.title = BT_TITLE;
    s.description = kDescription;
    s.icon = BT_ICON;
    s.code = BT_CODE;
    s.cooldown = BT_COOLDOWN;
    s.payload = g_payload;
    s.payload_count = 2;
    /* 0.5.1: a row brings two packages: its own (+0xA8) and its item's (+0xF8). Until 0.5.0 the first was the base's, the Jump Pack's (3E78581FDAB81A73:
     * HellForge finds none for our rack), and the second is the launcher's (6CA87637EAEB5923), never its backpack's: our model came only when something
     * else had loaded it. The Jump Pack's holds its own model, sounds and flame, and no rack: nothing of ours is in it. */
    s.package = PACK_PACKAGE;
    s.loads_item = HF_ITEM_GR8_RECOILLESS_RIFLE;
    s.selection_category = section;
    s.selection_order = BT_ORDER;
    s.flags = HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK;
    g_editorEntities[0].entity = g_pack; g_editorEntities[0].like = HF_ENTITY_RECOILLESS_RIFLE_BACKPACK;
    s.editor_like = HF_STRATAGEM_LIFT850_JUMP_PACK;
    s.editor_entities = g_editorEntities;
    g_stratagem = hf->add_stratagem(mod, &s);
    if (!g_stratagem) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }

    if (hf->size >= offsetof(HfApi, spawn_projectile) + sizeof(void*) && hf->spawn_projectile != NULL)
    {
        HfDamage hurt = {sizeof hurt}; hurt.base = HF_DAMAGE_AR23_LIBERATOR_AND_3_OTHERS; hurt.name = "cookie/backtalk/damage";
        HfProjectile round = {sizeof round}; round.base = HF_PROJECTILE_AR23_LIBERATOR; round.name = "cookie/backtalk/round";
        g_damage = hf->add_damage(mod, &hurt); round.damage = g_damage; g_btRound = g_damage ? hf->add_projectile(mod, &round) : 0;
        HfDamage none = {sizeof none}; none.base = HF_DAMAGE_AR23_LIBERATOR_AND_3_OTHERS; none.name = "cookie/backtalk/nothing"; g_btGhostDamage = hf->add_damage(mod, &none);
        HfProjectile ghost = {sizeof ghost}; ghost.base = HF_PROJECTILE_AR23_LIBERATOR; ghost.name = "cookie/backtalk/ghost"; ghost.damage = g_btGhostDamage; g_btGhost = g_btGhostDamage ? hf->add_projectile(mod, &ghost) : 0;
    }
    if (!g_btRound) hf->log(mod, "the round was refused (%s): it aims but does not fire", hf->last_log(mod));
    g_net.on = g_btRound && hf->send != NULL && hf->session != NULL && hf->load_package != NULL && hf->subscribe != NULL && hf->subscribe(mod, HF_ON_MESSAGE, BtOnMessage, NULL, 0) == 1;
    if (!g_net.on) hf->log(mod, "co-op: no messages between machines: it fires only when you host or play alone, and teammates do not see it move");
    else if (hf_on_damage_pre(mod, BtOnHurt, NULL, 0) != 0) hf->log(mod, "co-op: a joined player's rounds could not be kept off that player's own body");
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    if (hf_on_game_thread(mod, Tick, NULL) != 0) hf->log(mod, "no game-thread hook: the pack can be worn, the arm stays folded");
    BtMarkSetUp(mod);
    hf->log(mod, "B/AR-23 Backtalk " BT_VERSION " (it aims, marks its target and fires): stratagem %u, code " BT_CODE ", pack %016llx, rack %016llx; game build %s", g_stratagem,
        (unsigned long long)g_pack, (unsigned long long)g_rack, g_buildOk ? "as expected" : "NOT " BT_GAME_BUILD ": the arm stays folded");
    return 0;
}
