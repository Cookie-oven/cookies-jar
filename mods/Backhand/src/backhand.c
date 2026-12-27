/* B/MLS-6 Backhand (cookie.backhand) 0.3.4: a backpack with a battery of six homing rockets on a folding arm. HellForge, game build 25480438.
 * Made from the B/AR-23 Backtalk 0.4.1's own code; the two live side by side and share nothing. The rockets are guided our Hydra's way.
 *
 * Your backpack action (whatever it is bound to) unfolds it. It locks onto enemies by itself, the ones you look at first, then the rest ahead
 * of you, then behind; each gets as many rockets as it should take. Empty, or with nothing left to do, it folds and fills up from the pack.
 *
 *   pack       our own entity, a copy of the Recoilless Rifle's backpack (no use of its own), own unit: cookie/backhand/pack
 *   rockets    the pack's deposit, 72, the six in the tubes included; it feeds no weapon; the display on the pack shows it
 *   rack       a copy of the Jump Pack's one-item hellpod rack, holding our pack
 *   arm        bh_pose.h (the movement, plain maths), bh_drive.h (the render step), bh_key.h (the switch)
 *   fight      bh_eyes.h (enemies, locks), bh_fire.h (rockets), bh_marks.h (the screen), bh_sound.h (the launch)
 *   co-op      bh_net.h (messages; the host's rockets are real, everyone else sees harmless ghosts), bh_mates.h (your teammates' Backhands)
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
#include "bh_drive.h"
#include "hd2_ground_icon.h"

#define BH_VERSION "0.3.9"
#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define JUMP_RACK 0x61353DF120F27732ull            /* the Jump Pack's hellpod rack: one item */
#define AVATAR_RESOURCE 0x4D1C334D294DFA97ull      /* a Helldiver */

static const char kDescription[] =
    "Six homing rockets on a folding arm, fed from a backpack of 72. Press your backpack key to unfold it. It picks "
    "its own targets, holds fire near your squad and leaves heavy armour to you. Manners, delivered from behind.";

static HfRef g_pack, g_rack;
static HfEntityDef g_packDef, g_rackDef;
static HfEditorEntity g_editorEntities[2];
static uint64_t g_payload[2];
static uint32_t g_stratagem, g_dmgHit, g_dmgBlast;
static int g_dataIn, g_buildOk;
static uint32_t g_wornWas;
static HgiSlot g_iconGround = HGI_SLOT(BH_ICON_GROUND, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK);
static HgiSlot g_iconWorn = HGI_SLOT(BH_ICON_WORN, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK);

static int Rd(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }
/* What an entity is a copy of, through the game's own record lookup, or 0. */
static uint64_t ResourceOf(HfMod* mod, uint32_t entity)
{
    uint64_t resource = 0; uint32_t check = 0;
    HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod);
    const uint8_t* d = record != NULL && entity != 0 && entity != 0xFFFFFFFFu ? record(entity) : NULL;
    return d != NULL && Rd(mod, (uintptr_t)d + 8, &check, 4) && check == entity && Rd(mod, (uintptr_t)d, &resource, 8) ? resource : 0;
}
/* The Helldiver of the i-th player while it is alive, or 0 */
static uint32_t HelldiverAt(HfMod* mod, uintptr_t pm, uint32_t i)
{
    uint32_t life = 2, network = 0x7FFF;
    if (!Rd(mod, pm + 0x2E0u + 0x38u * i, &life, 4) || life == 2 || !Rd(mod, pm + 0x3A8u + 0x20u * i, &network, 4) || network == 0x7FFF) return 0;
    uint32_t e = HF_API(mod)->entity_of_network(mod, network);
    return ResourceOf(mod, e) == AVATAR_RESOURCE ? e : 0;
}
/* Your Helldiver while it is alive (Attach Proof 0.5.2's way), or 0. Lifecycle 2 = dead, waiting to be reinforced. */
static uint32_t MyHelldiver(HfMod* mod)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod), user = (uintptr_t)hf_global_LocalUser(mod);
    uint64_t local = 0, peer = 0; uint32_t count = 99;
    if (!pm || !user || !Rd(mod, user + 0xB398u, &local, 8) || local == 0 || !Rd(mod, pm + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t i = 0; i < count; i++) if (Rd(mod, pm + 0x2C8u + 0x38u * i, &peer, 8) && peer == local) return HelldiverAt(mod, pm, i);
    return 0;
}
/* The Backhand on that Helldiver's back (its entity), or 0. */
static uint32_t WornPack(HfMod* mod, uint32_t avatar)
{
    uintptr_t inv = (uintptr_t)hf_global_InventoryManager(mod);
    uint64_t records = 0; uint32_t index = 0, pack = 0;
    if (!inv || avatar == 0 || !BhMap(inv + 0x28u, avatar, &index) || index >= 0x10000u || !Rd(mod, inv + 0x50u, &records, 8) ||
        records < 0x10000 || !Rd(mod, (uintptr_t)records + (uintptr_t)index * 0x30u + 0x0Cu, &pack, 4)) return 0;
    return g_pack != 0 && ResourceOf(mod, pack) == (uint64_t)g_pack ? pack : 0;
}
/* A pack's rounds (the DepositManager's live amounts) and where they stand, or -1. */
static int RoundsIn(HfMod* mod, uint32_t pack, uintptr_t* where)
{
    uintptr_t dep = (uintptr_t)hf_global_DepositManager(mod);
    uint64_t amounts = 0; uint32_t di = 0, have = 0;
    if (!dep || pack == 0 || !BhMap(dep + 0x20u, pack, &di) || di >= 0x10000u || !Rd(mod, dep + 0x50u, &amounts, 8) || amounts < 0x10000 ||
        !Rd(mod, *where = (uintptr_t)amounts + (uintptr_t)di * 8u, &have, 4) || have > 999u) return -1;
    return (int)have;
}
#include "bh_mates.h"
/* 1 while this pack, on your back, leans as when you lie, dive or are thrown about (the render step reads its place). Asked every update,
 * switched on or not, so the answer is never an old one. */
static int Lying(uint32_t pack, float dt)
{
    static int lying; static float since; float up; ULONGLONG at; uint32_t whose;
    AcquireSRWLockShared(&g_bhLock); up = g_bhPackPose.r[2][2]; at = g_bhPackAt; whose = g_bhPackEnt; ReleaseSRWLockShared(&g_bhLock);
    if (pack == 0 || whose != pack || at == 0 || GetTickCount64() - at > 500) { since = 0; return lying = 0; }
    since = (lying ? up > cosf(BH_STAND_AT * BH_RAD) : up < cosf(BH_LIE_AT * BH_RAD)) ? since + (dt > 0 && dt < 1.0f ? dt : 0) : 0;
    if (since > (lying ? BH_STAND_S : BH_LIE_S)) { lying = !lying; since = 0; }
    return lying;
}
/* 1 while you sit in a vehicle: at once when you climb in, until a moment after you are out. A manned emplacement is none, nor is a
 * row that names something that is gone (0.3.6: a vehicle that vanished must not keep the pack folded). */
static int Riding(HfMod* mod, uint32_t me, float dt)
{
    static int riding, lines; static float since; uint32_t in = HvSeat(mod, me); uint64_t kind = in ? ResourceOf(mod, in) : 0;
    if (kind && !HvEmplacement(kind)) { if (!riding && lines++ < 40) HF_API(mod)->log(mod, "seats: you sit in %u, a %016llx%s", in, (unsigned long long)kind, HvKindOf(kind) ? "" : " (not one of the vehicles known here)"); since = 0; return riding = 1; }
    if (riding && (since += dt > 0 && dt < 1.0f ? dt : 0) > BH_SEAT_S) riding = 0;
    return riding;
}
/* Every game update. presses: how often your backpack action was used since the last one (-1: ask the game). Split from Tick for the offline test. */
static void Update(HfMod* mod, int mission, int presses, float dt)
{
    const HfApi* hf = HF_API(mod);
    static int unread, lines, whyWas, whys;
    InterlockedExchange64(&g_bhBeat, (LONG64)GetTickCount64());
    if (!mission || !g_dataIn || !BhReady(mod, g_buildOk))
    {
        InterlockedExchange(&g_bhLive, 0); InterlockedExchange(&g_bhOn, 0); InterlockedExchange(&g_bhOut, 0); InterlockedExchange64(&g_bhShare, 0); InterlockedExchange64(&g_bhShot, 0); g_wornWas = 0;
        BhEyesShut(); BhFireForget(); g_bhAirN = 0; g_pool.held = 0; g_bhMe = 0; BhKeyPresses(0); BhNetForget(); BhMatesForget();
        return;
    }
    uint32_t me = MyHelldiver(mod); if (me) g_bhMe = me;
    uint32_t pack = WornPack(mod, me); uintptr_t where = 0;
    int rounds = pack ? RoundsIn(mod, pack, &where) : -1, why = 0, used = BhKeyPresses(me);
    if (presses < 0) presses = used;
    if (pack != g_wornWas)                  /* put on, taken off, swapped, died: it always starts switched off */
    {
        InterlockedExchange(&g_bhOn, 0); InterlockedExchange(&g_bhOut, 0); InterlockedExchange64(&g_bhShare, BhShare(pack, rounds));
        if (pack) hf->log(mod, "on your back: Backhand %u, %d rockets. Use your backpack to unfold it", pack, rounds);
        else hf->log(mod, "Backhand %u left your back", g_wornWas);
        g_wornWas = pack; g_iconWorn.next = g_iconGround.next = 0.0; presses = 0;
        if (pack) BhSoundStart(mod);
    }
    if (pack && rounds < 0 && unread++ < 4) hf->log(mod, "Backhand %u: its count does not read: the display stays as it is, no rocket leaves", pack);
    InterlockedExchange(&g_bhLive, 1);
    int riding = Riding(mod, me, dt);
    if (riding) presses = 0;                /* in a vehicle the key is not for the pack */
    if (pack && presses & 1)
    {
        LONG on = !g_bhOn;
        InterlockedExchange(&g_bhOn, on);
        if (lines++ < 60) hf->log(mod, "switched %s by your backpack action", on ? "ON" : "OFF");
    }
    int lying = Lying(pack, dt);
    if (pack && g_bhOn) why = riding ? 3 : rounds == 0 ? 1 : lying ? 2 : 0;      /* switched on, but folded for now */
    if (why != whyWas && pack && g_bhOn && whys++ < 100) hf->log(mod, "%s", why == 1 ? "empty: it folds until a supply box fills it" : why == 3 ? "you sit in a vehicle: it folds" : why ? "you lie down or are thrown about: it folds" : "it may come out again");
    whyWas = why;
    int out = pack != 0 && g_bhOn && !why;
    BhNetClock(mod, dt); BhMatesTick(mod, g_bhMe, dt);
    BhPool(mod, dt); BhEyes(out, me, dt); rounds = BhFire(mod, out, pack, rounds, where, dt);
    BhNetState(mod, pack, out, g_bhOrder.fill, g_bhOrder.have ? g_bhOrder.t.ent : 0, rounds, dt);
    InterlockedExchange64(&g_bhShare, BhShare(pack, rounds));
    InterlockedExchange(&g_bhOut, out);
}
/* For the log: which package the call-in names (once), and whether our model is loaded (when that changes). */
static void ModelLog(HfMod* mod, int mission, float dt)
{
    static float next; static int here = -1, lines, told; const HfApi* hf = HF_API(mod); uint64_t package = 0;
    if (!mission) { here = -1; next = 0; return; }
    if ((next -= dt) > 0 || lines >= 20) return;
    next = 2.0f;
    uintptr_t row = !told && g_stratagem && hf->stratagem_row != NULL ? hf->stratagem_row(g_stratagem) : 0;
    if (row && Rd(mod, row + 0xA8u, &package, 8)) { told = 1; hf->log(mod, "call-in: it brings package %016llx (%s)", (unsigned long long)package, package == BH_PACK_PACKAGE ? "our model's" : "NOT our model's"); }
    HfFn_CanGetResource has = hf_fn_CanGetResource(mod);
    if (has == NULL || hf->resource_hash == NULL) return;
    int now = has(0xE0A48D0BE9A7453Full, hf->resource_hash(BH_PACK_UNIT)) != 0;                /* the type "unit" */
    if (now != here) { lines++; hf->log(mod, "model: %s", now ? "loaded" : "not loaded (as it should be while nobody has picked the Backhand)"); }
    here = now;
}
static void Tick(HfMod* mod, float dt, void* user)
{
    static double clock;
    (void)user;
    if (dt > 0.0f && dt < 5.0f) clock += dt;
    Update(mod, HF_API(mod)->game_state(mod) == HF_STATE_MISSION, -1, dt);
    BhMarkKeep(mod); BhSoundTell(mod); ModelLog(mod, HF_API(mod)->game_state(mod) == HF_STATE_MISSION, dt);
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
            rounds->start_amount, rounds->refill_amount, (unsigned long long)rounds->assisted_reload_weapon, BH_FULL, BH_REFILL);
        rounds->capacity = BH_FULL; rounds->start_amount = (int32_t)BH_FULL; rounds->refill_amount = BH_REFILL;
        rounds->assisted_reload_weapon = 0;                        /* as the Maxigun's pack: nobody reloads a launcher out of it */
    }
    else hf->log(mod, "WARNING: the pack has no deposit record of its own: it keeps the Recoilless pack's count");
}

/* Our rocket, its hit and its blast: copies of the Rocket Sentry's, then our own fixed numbers. The log says what the copies held. */
static int DamageRow(HfMod* mod, const char* what, uint32_t id, int hit, int durable)
{
    HfDamageInfo* d = id ? (HfDamageInfo*)HF_API(mod)->damage_row(id) : NULL;
    if (d == NULL || d->id != id) { HF_API(mod)->log(mod, "rocket: the row of its %s does not read: it keeps the Rocket Sentry's", what); return 0; }
    HF_API(mod)->log(mod, "rocket: %s was %d / %d durable, AP %u %u %u %u, demolition %u, stagger %u, push %u; ours %d / %d, AP %u", what, d->standard_damage, d->durable_damage, d->armor_penetration[0],
        d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3], d->demolition, d->stagger, d->push_force, hit, durable, BH_AP);
    d->standard_damage = hit; d->durable_damage = durable;
    for (int k = 0; k < 3; k++) d->armor_penetration[k] = BH_AP;             /* the fourth, a flat graze, stays the copy's */
    return 1;
}
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod); (void)event; (void)user;
    HfProjectileSettings* p = g_bhRocket ? (HfProjectileSettings*)hf->projectile_row(g_bhRocket) : NULL;
    DamageRow(mod, "hit", g_dmgHit, BH_DAMAGE, BH_DURABLE); DamageRow(mod, "blast", g_dmgBlast, BH_BLAST, BH_BLAST_DURABLE);
    HfProjectileSettings* g = g_bhGhost ? (HfProjectileSettings*)hf->projectile_row(g_bhGhost) : NULL;
    HfExplosionSettings* puff = g_bhGhostBoom ? (HfExplosionSettings*)hf->explosion_row(g_bhGhostBoom) : NULL;
    if (g != NULL && g->type == g_bhGhost) { g->velocity = BH_ROCKET_SPEED; if (g->expiry_explosion) g->expiry_explosion = g_bhGhostBoom; }      /* a rocket has a second blast, for the end of its time: a copy keeps the Rocket Sentry's */
    if (puff != NULL) puff->shrapnel_count = 0;
    HfDamageInfo* none = g_bhGhostDamage ? (HfDamageInfo*)hf->damage_row(g_bhGhostDamage) : NULL;
    if (none != NULL && none->id == g_bhGhostDamage)                         /* the ghosts' row: nothing but the real rocket's penetration */
    {
        /* 0.3.7: a joined player's hit marker, hit sound and sparks come from their own ghost, by its penetration against the armour, never by its
         * damage: with 0 here every armoured enemy showed a ricochet. The real hit and the real blast penetrate alike, so one row does for both. */
        uint32_t graze = none->armor_penetration[3];
        memset((uint8_t*)none + 4, 0, sizeof *none - 4);
        for (int k = 0; k < 3; k++) none->armor_penetration[k] = BH_AP;
        none->armor_penetration[3] = graze;                                  /* the copy's, as the real rocket's */
    }
    if (g != NULL && g->type == g_bhGhost)
    {
        /* A rocket goes off where it strikes, unless it strikes flatter than its fuse takes (+0x88, degrees off straight on): one of 0 damage then
         * bounces off an enemy that the real one goes off on. With a fuse that takes every angle nothing needs changing, and nothing is. */
        float fuse = 0; uint32_t was = g->ricochets; memcpy(&fuse, (const uint8_t*)g + 0x88, 4);
        if (!(fuse >= 90.0f)) g->ricochets = 0;
        hf->log(mod, "co-op: the harmless copy: its fuse takes hits up to %.0f degrees, bounces %u -> %u (hits flatter than %.0f, faster than %.0f m/s), arming %.1f m, penetration %u", (double)fuse, was, g->ricochets,
            (double)g->ricochet_angle, (double)g->ricochet_min_speed, (double)g->arming_distance, none != NULL ? none->armor_penetration[0] : 0u);
    }
    hf->log(mod, "co-op: %s", BhHarmless(mod) ? "rockets are shown to joined players by a copy that does no damage (it penetrates as the real one, for their hit marker)" : "the harmless copy of the rocket is not there: teammates' rockets stay unseen");
    if (p == NULL || p->type != g_bhRocket) { hf->log(mod, "rocket: its row does not read: it flies as the Rocket Sentry's"); return; }
    hf->log(mod, "rocket: was %.0f m/s, gravity %.2f, lives %.1f s, blast %u; ours %.0f m/s, blast %u, %.1f to %.1f m", (double)p->velocity, (double)p->gravity, (double)p->lifetime, p->impact_explosion, (double)BH_ROCKET_SPEED, g_bhBoom, (double)BH_BLAST_INNER, (double)BH_BLAST_OUTER);
    p->velocity = BH_ROCKET_SPEED;
    if (p->expiry_explosion && p->expiry_explosion != g_bhBoom) { hf->log(mod, "rocket: out of time it would go off as blast %u, the Rocket Sentry's; now as ours", p->expiry_explosion); p->expiry_explosion = g_bhBoom; }
}

/* The loader takes the mod out while the game runs: the render step touches nothing from here on. */
HF_MOD_EXPORT int hellforge_mod_unload(const HfApi* hf, HfMod* mod, uint32_t reason)
{
    (void)hf; (void)mod; (void)reason;
    InterlockedExchange(&g_bhLive, 0); InterlockedExchange(&g_bhOut, 0); InterlockedExchange64(&g_bhShare, 0); InterlockedExchange64(&g_bhShot, 0); BhKeyPresses(0);
    return 0;
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*) || hf->entity_of_network == NULL)
    { hf->log(mod, "off: needs HellForge mod SDK 17 (this one is %u)", hf->version); return 1; }
    g_buildOk = hf->build_id != NULL && strcmp(hf->build_id(), BH_GAME_BUILD) == 0;
    g_packDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/backhand/backpack", .base = HF_ENTITY_RECOILLESS_RIFLE_BACKPACK, .unit = BH_PACK_UNIT, .own_all = 1,
        .title = BH_PACK_TITLE, .designation = BH_DESIGNATION, .description = kDescription};
    g_pack = hf->register_entity(mod, &g_packDef);
    if (!g_pack) { hf->log(mod, "the pack was refused: %s", hf->last_log(mod)); return 1; }
    g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/backhand/rack", .base = JUMP_RACK, .own_all = 1,
        .title = BH_PACK_TITLE, .designation = BH_DESIGNATION, .description = kDescription};
    g_rack = hf->register_entity(mod, &g_rackDef);
    if (!g_rack) { hf->log(mod, "the rack was refused: %s", hf->last_log(mod)); return 1; }

    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (!section) hf->log(mod, "the \"%s\" heading was refused: the Backhand stays beside the backpacks", NEW_HEADING_TITLE);
    g_payload[0] = g_rack; g_payload[1] = SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_LIFT850_JUMP_PACK;
    s.name = "cookie/backhand/stratagem";
    s.title = BH_TITLE;
    s.description = kDescription;
    s.icon = BH_ICON;
    s.code = BH_CODE;
    s.cooldown = BH_COOLDOWN;
    s.payload = g_payload;
    s.payload_count = 2;
    /* The two packages a call-in brings, paired as the Recoilless Rifle's own row pairs them. Up to 0.3.3 the first was left out, so the loader took the
     * Jump Pack's (our rack is a copy of its rack) and our model came in only when another mod had asked for its package: else a purple question mark. */
    s.package = BH_PACK_PACKAGE;                                   /* our model */
    s.loads_item = HF_ITEM_GR8_RECOILLESS_RIFLE;                   /* the launcher's package (6CA87637EAEB5923): none of our model is in it; kept as it always was */
    s.selection_category = section;
    s.selection_order = BH_ORDER;
    s.flags = HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK;
    g_editorEntities[0].entity = g_pack; g_editorEntities[0].like = HF_ENTITY_RECOILLESS_RIFLE_BACKPACK;
    s.editor_like = HF_STRATAGEM_LIFT850_JUMP_PACK;
    s.editor_entities = g_editorEntities;
    g_stratagem = hf->add_stratagem(mod, &s);
    if (!g_stratagem) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }

    if (hf->size >= offsetof(HfApi, spawn_projectile) + sizeof(void*) && hf->spawn_projectile != NULL && hf->add_explosion != NULL)
    {
        HfDamage hit = {sizeof hit}; hit.base = HF_DAMAGE_AMLS4X_ROCKET_SENTRY; hit.name = "cookie/backhand/hit";
        HfDamage burst = {sizeof burst}; burst.base = HF_DAMAGE_AMLS4X_ROCKET_SENTRY_AND_1_OTHER; burst.name = "cookie/backhand/burst";
        g_dmgHit = hf->add_damage(mod, &hit); g_dmgBlast = hf->add_damage(mod, &burst);
        HfExplosion boom = {sizeof boom}; boom.base = HF_EXPLOSION_AMLS4X_ROCKET_SENTRY_IMPACT; boom.name = "cookie/backhand/blast"; boom.damage = g_dmgBlast;
        boom.inner_radius = BH_BLAST_INNER; boom.outer_radius = BH_BLAST_OUTER; boom.shockwave_radius = BH_BLAST_OUTER;
        g_bhBoom = g_dmgBlast ? hf->add_explosion(mod, &boom) : 0;
        HfProjectile rocket = {sizeof rocket}; rocket.base = HF_PROJECTILE_AMLS4X_ROCKET_SENTRY; rocket.name = "cookie/backhand/rocket"; rocket.damage = g_dmgHit; rocket.impact_explosion = g_bhBoom;
        g_bhRocket = g_dmgHit && g_bhBoom ? hf->add_projectile(mod, &rocket) : 0;
        HfDamage none = {sizeof none}; none.base = HF_DAMAGE_AMLS4X_ROCKET_SENTRY; none.name = "cookie/backhand/nothing"; g_bhGhostDamage = hf->add_damage(mod, &none);
        HfExplosion puff = boom; puff.name = "cookie/backhand/ghost_blast"; puff.damage = g_bhGhostDamage; g_bhGhostBoom = g_bhGhostDamage ? hf->add_explosion(mod, &puff) : 0;
        HfProjectile ghost = rocket; ghost.name = "cookie/backhand/ghost"; ghost.damage = g_bhGhostDamage; ghost.impact_explosion = g_bhGhostBoom; g_bhGhost = g_bhGhostBoom ? hf->add_projectile(mod, &ghost) : 0;
    }
    if (!g_bhRocket) hf->log(mod, "the rocket was refused (%s): it aims but does not fire", hf->last_log(mod));
    g_bhSafe = g_bhBoom && hf_on_explosion(mod, BhOnBlast, NULL, 0) == 0 && hf_on_damage_pre(mod, BhOnHurt, NULL, 0) == 0;
    if (g_bhRocket && !g_bhSafe) hf->log(mod, "safety: our blasts could not be kept off you: it aims but does not fire");
    g_net.on = hf->send != NULL && hf->session != NULL && hf->load_package != NULL && hf->subscribe != NULL && hf->subscribe(mod, HF_ON_MESSAGE, BhOnMessage, NULL, 0) == 1;
    if (!g_net.on) hf->log(mod, "co-op: no messages between machines: it fires only when you host or play alone, and teammates do not see it move");
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    if (hf_on_game_thread(mod, Tick, NULL) != 0) hf->log(mod, "no game-thread hook: the pack can be worn, the arm stays folded");
    BhMarkSetUp(mod);
    hf->log(mod, "B/MLS-6 Backhand " BH_VERSION " (live fire: it locks on, marks and fires): stratagem %u, code " BH_CODE ", pack %016llx, rack %016llx; game build %s", g_stratagem,
        (unsigned long long)g_pack, (unsigned long long)g_rack, g_buildOk ? "as expected" : "NOT " BH_GAME_BUILD ": the arm stays folded");
    return 0;
}
