/* FLK-28 Mallet, until 0.1.1 "FLK-28 Flak Cannon" (cookie.flak-cannon): a belt-fed flak cannon as a support-weapon
 * stratagem of its own.
 *
 *   weapon   an own_all copy of the GL-28 Belt-Fed Grenade Launcher: its hold, belt feed and animations. Its firing
 *            record takes our rates and spread, and fires our round instead of the grenade (written into the record
 *            directly once the round's package is resident, never through a field edit: HellForge treats a field edit
 *            of a weapon's projectile as this player's own swap and shows other players the old round; the same
 *            reason and method as Optical Arms' Glaive).
 *   pack     an own_all copy of the GL-28's backpack: the belt, with its own size and resupply.
 *   rack     an own_all copy of the GL-28's hellpod rack (slot 0 the gun, slot 1 the pack).
 *   round    a copy of the SG-225 Breaker's pellet (or the EXO-55 Breakthrough's flak, config.h FLAK_ROUND) dealing a
 *            damage row of its own, so no vanilla weapon changes.
 *   icon     images/flak_cannon.png (hellforge-data.json; red = category colour, green = white).
 *
 *   sound    the Breaker's shot, softer, from a bank of our own (0.1.7); the gun's fire clip and state machine are ours (0.1.6):
 *            the side crank rides back and forth with every shot (port\flak-model\game\crank_ride.py).
 *
 * Gun, backpack, feed belt and spent casing are units of our own (data/, built in port\flak-model\game).
 * Known: like every HellForge-registered support weapon, a gun spilled from a DESTROYED hellpod cannot be picked up
 * (being investigated in our Optical-Arms-Fix diag). */
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "config.h"

#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull  /* the hellpod support weapons come in (payload[1]) */
/* 0.1.7: the shot sound, FNV-1 of "flak_cannon_shot": the SG-225 Breaker's shot 6 dB softer, for our own gun and a teammate's.
 * It is in a bank of our own (cookie/flak_cannon/breaker_shot) that HellForge copies from the player's own game files and
 * changes in place (hellforge-data.json; port\flak-model\sound\edit_bank.py): no game audio is in the mod, the Breaker keeps
 * its own. The bank is in the archive that holds the gun's model. (0.1.6 posted the Breaker's 800CF5A3 itself: too loud.) */
#define FLAK_SHOT 0xC7A49F78u
#define GL28_RACK 0xB7791DA91F13488Cull        /* GL-28 pod rack: slot 0 the gun, slot 1 its backpack (references.json) */
#define BFGL_IMPACT_DAMAGE 30u                 /* DamageInfo row 30, the GL-28 grenade's direct hit: no statuses */
#if FLAK_ROUND == 0
#define ROUND_BASE HF_PROJECTILE_SG225_BREAKER
#define ROUND_PACKAGE 0xC5A05D09369D0670ull    /* the Breaker's loadout package (references.json projectiles) */
#define ROUND_ITEM HF_ITEM_SG225_BREAKER
#else
#define ROUND_BASE 68u                         /* EXO-55 Breakthrough / right_gun */
#define ROUND_PACKAGE 0x7DE417DB7552D9FCull
#define ROUND_ITEM 0u
#endif

static const char kDescription[] =
    "A belt-fed launcher that throws 16 heavy flak fragments with every pull, from a 150-round backpack belt. Made "
    "for swarms and armour at close to medium range. When all you have is a Mallet, every bug is a nail.";

static HfRef g_weapon, g_pack, g_rack;
static uint32_t g_damage, g_round, g_stratagem;
static uint64_t g_payload[2];
static HfEditorEntity g_editorEntities[3]; /* weapon, pack, then {0} */
static HfEntityDef g_weaponDef, g_packDef, g_rackDef;
static volatile LONG g_roundOk;
static int g_dataIn;
static ULONGLONG g_lastLook;

#include "pack_counter.h" /* the belt pack's ammo counter follows its rounds */
#include "feed_swap.h"   /* our feed belt and spent casing */
#include "hd2_ground_icon.h" /* 0.1.4: own HUD and marker icons (copy of icons\shared, owned by the icon session) */

static HgiSlot g_icoGun  = HGI_SLOT("cookie/flak_cannon/icons/ground_gun",  HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER);
static HgiSlot g_icoPack = HGI_SLOT("cookie/flak_cannon/icons/ground_pack", HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK); /* also the worn-pack HUD slot */
static HgiSlot g_icoHud  = HGI_SLOT("cookie/flak_cannon/icons/hud_gun",     HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER);
static double g_icoClock;

/* Writes our round into the gun's firing record once its package is resident. 1 when the record names it. */
static int EnsureRound(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static int noted;
    if (!g_dataIn || g_weapon == 0 || g_round == 0) return 0;
    HfProjectileWeapon* gun = hf_record(mod, g_weapon, HfProjectileWeapon);
    if (gun == NULL) return 0;
    if (gun->projectile == g_round) { InterlockedExchange(&g_roundOk, 1); return 1; }
    int state = hf->load_package(mod, ROUND_PACKAGE);
    if (state == HF_PACKAGE_RESIDENT)
    {
        uint32_t was = gun->projectile;
        gun->projectile = g_round;
        InterlockedExchange(&g_roundOk, 1);
        hf->log(mod, "%s: the gun fired projectile %u; now our flak (%u)", when, was, g_round);
        return 1;
    }
    if (noted++ < 8) hf->log(mod, "%s: the round's package is not resident yet (state %d); the gun still fires %u", when, state, gun->projectile);
    return 0;
}

/* 0.1.6: the gun's shot posts FLAK_SHOT. The game posts +0x10C / +0x110 (fire modes 4 / 7), else +0x104, per shot, and in
 * automatic fire only while the loop start (+0xFC) is empty; +0x218 replaces it on a silenced gun. So every field that names
 * the GL-28's shot gets ours, and a loop, if there is one, is emptied. Belt, casing and reload sounds are not touched. */
static void ShotSound(HfMod* mod, HfProjectileWeapon* gun)
{
#ifdef FLAK_SHOT
    const HfApi* hf = HF_API(mod);
    const uint32_t was = gun->fire_single_audio_event, loop = gun->fire_loop_start_audio_event;
    uint32_t* const more[3] = { &gun->fire_single_audio_event_mode4, &gun->fire_single_audio_event_mode7, &gun->silenced_fire_single_audio_event };
    int also = 0;
    if (was == FLAK_SHOT) return;
    gun->fire_single_audio_event = FLAK_SHOT;
    for (int i = 0; i < 3; i++) if (*more[i] != 0) { *more[i] = FLAK_SHOT; also++; }
    gun->fire_loop_start_audio_event = gun->fire_loop_stop_audio_event = 0;
    gun->silenced_fire_loop_start_audio_event = gun->silenced_fire_loop_stop_audio_event = 0;
    hf->log(mod, "shot sound: %08x -> %08x (%d more fields, loop was %08x, with the round %08x, MIDI %u)", was, FLAK_SHOT, also, loop,
        gun->audio_event_108, gun->use_midi_event_system);
    gun->use_midi_event_system = 0;
#else
    (void)mod; (void)gun;
#endif
}

/* The entity data is in (again after each reload): our records take the concept's numbers. */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (g_weapon == 0) return;
    g_dataIn = 1;
    InterlockedExchange(&g_roundOk, 0);

    HfProjectileWeapon* gun = hf_record(mod, g_weapon, HfProjectileWeapon);
    if (gun != NULL)
    {
        gun->fire_rate[0] = FLAK_RPM_LOW; /* above 0: a 0 here lost the selector (2026-11-16); slot 2 may be 0 (config.h) */
        gun->fire_rate[1] = FLAK_RPM;
        gun->fire_rate[2] = FLAK_RPM_HIGH;
        ShotSound(mod, gun);
    }
    else hf->log(mod, "no firing record of its own: the rates stay the GL-28's");
    HfWeaponData* data = hf_record(mod, g_weapon, HfWeaponData);
    if (data != NULL) { data->horizontal_spread = FLAK_SPREAD; data->vertical_spread = FLAK_SPREAD; }
    else hf->log(mod, "no weapon-data record of its own: the spread stays the GL-28's");

    if (g_pack != 0)
    {
        HfDeposit* belt = hf_record(mod, g_pack, HfDeposit);
        if (belt != NULL)
        {
            belt->capacity = FLAK_BELT;
            belt->start_amount = FLAK_BELT_START;
            belt->refill_amount = FLAK_BELT_RESUPPLY;
        }
        else hf->log(mod, "the pack has no deposit record of its own: its belt stays the GL-28's");
    }
    if (g_rack != 0)
    {
        HfHellpodRack* rack = hf_record(mod, g_rack, HfHellpodRack);
        if (rack != NULL)
        {
            uint64_t was0 = rack->slot0_item, was1 = rack->slot1_item;
            /* FLAK_POD_TEST 1 (config.h): slot 0 holds the vanilla GL-28, to tell a copied-rack fault from a
             * copied-item fault when the pod is broken before pickup */
            rack->slot0_item = FLAK_POD_TEST == 1 ? HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER : g_weapon;
            if (FLAK_POD_TEST == 1) hf->log(mod, "POD TEST 1: slot 0 holds the vanilla GL-28 (the Flak gun is not delivered)");
            if (FLAK_POD_TEST == 2) hf->log(mod, "POD TEST 2: gun copy WITHOUT own unit (own_all), pack copy WITH own unit, own_all OFF");
            if (g_pack != 0) rack->slot1_item = g_pack;
            hf->log(mod, "rack: slot 0 %016llx -> %016llx, slot 1 %016llx -> %016llx", (unsigned long long)was0,
                (unsigned long long)rack->slot0_item, (unsigned long long)was1, (unsigned long long)rack->slot1_item);
        }
        else hf->log(mod, "the rack has no record of its own: it would deliver the GL-28");
    }
    FeedSwap(mod, g_weapon, g_pack); /* our belt (C3 rounds) and the E3 casing, src/feed_swap.h */
    EnsureRound(mod, "entities ready");
}

/* Our rows (again after each reload): the pellets and their damage. */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (FLAK_POD_TEST)
    {
        /* read-only probe for the SHODAN port (2026-11-16): which status slot holds fire (5) / medium stun (38), and the
         * base hits of the rows being ported. Cookout 164, Breaker Incendiary 182, CQC-9 550, Patriot rocket 239 / its
         * blast 395, De-Escalator arc 201. */
        static const uint32_t probe[] = {164, 182, 550, 239, 395, 201};
        for (unsigned i = 0; i < sizeof probe / sizeof probe[0]; i++)
        {
            const HfDamageInfo* r = (const HfDamageInfo*)hf->damage_row(probe[i]);
            if (r == NULL || r->id != probe[i]) { hf->log(mod, "PROBE damage %u: not readable", probe[i]); continue; }
            hf->log(mod, "PROBE damage %u: %d / %d durable, AP %u/%u/%u/%u, status [%u %.2f] [%u %.2f] [%u %.2f] [%u %.2f]",
                probe[i], r->standard_damage, r->durable_damage, r->armor_penetration[0], r->armor_penetration[1],
                r->armor_penetration[2], r->armor_penetration[3], r->status_1_type, (double)r->status_1_strength,
                r->status_2_type, (double)r->status_2_strength, r->status_3_type, (double)r->status_3_strength,
                r->status_4_type, (double)r->status_4_strength);
        }
    }
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_round);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (p == NULL || d == NULL || p->type != g_round || d->id != g_damage)
    {
        hf->log(mod, "the round's rows are not readable (projectile %u, damage %u)", g_round, g_damage);
        return;
    }
    p->pellet_count = FLAK_PELLETS;
    if (FLAK_DRAG > 0.0f) p->drag = FLAK_DRAG;
    d->standard_damage = FLAK_DAMAGE;
    d->durable_damage = FLAK_DURABLE;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = FLAK_AP;
    d->demolition = FLAK_DEMOLITION;
    d->stagger = FLAK_STAGGER;
    d->push_force = FLAK_PUSH;
    hf->log(mod, "round %u: %u pellets x %d / %d durable, AP %u, %.0f m/s; damage id %u", g_round, p->pellet_count,
        d->standard_damage, d->durable_damage, d->armor_penetration[0], (double)p->velocity, g_damage);
}

/* Re-checks, so the record is right before a gun spawns (the package may only become resident in the mission). */
static void MissionStarted(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "mission start"); }
static void StateChanged(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "state change"); }
static void PlayerSpawned(HfMod* mod, const HfPlayerEvent* e, void* user) { (void)e; (void)user; EnsureRound(mod, "a player dropped in"); }
static void StratagemCalled(HfMod* mod, const HfStratagemEvent* e, void* user)
{
    (void)user;
    if (e->type == g_stratagem) EnsureRound(mod, "stratagem called");
}
static void EntitySpawned(HfMod* mod, const HfSpawnEvent* e, void* user)
{
    (void)user;
    if (g_pack != 0 && e->resource == g_pack) PcTrack(mod, e->entity);
    if (e->resource == g_weapon && !g_roundOk) HF_API(mod)->log(mod, "a Flak Cannon spawned before its round was set: it fires the grenade until the next one");
    if (g_roundOk) return;
    ULONGLONG now = GetTickCount64();
    if (now - g_lastLook < 1000) return;
    g_lastLook = now;
    EnsureRound(mod, "spawn");
}

/* 0.1.4: the HUD's gun icon and the markers over the dropped gun / pack; each looks again every 2 s (the tables are rebuilt per mission) */
static void IconTick(HfMod* mod, float dt)
{
    g_icoClock += dt;
    hgi_set(mod, &g_icoGun, (uint64_t)g_weapon, g_icoClock);
    hgi_set(mod, &g_icoPack, (uint64_t)g_pack, g_icoClock);
    hgi_hud_set(mod, &g_icoHud, (uint64_t)g_weapon, g_icoClock);
}
static void CounterTick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (FLAK_COUNTER) PcTick(mod, dt);
    if (FLAK_ICONS) IconTick(mod, dt);
}
static void MissionEnded(HfMod* mod, const HfStateEvent* e, void* user) { (void)e; (void)user; PcMissionEnd(mod); }

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;

    HfDamage damage = {sizeof damage};
    damage.base = BFGL_IMPACT_DAMAGE;
    damage.name = "flak_damage";
    g_damage = hf->add_damage(mod, &damage);
    HfProjectile round = {sizeof round};
    round.base = ROUND_BASE;
    round.name = "flak_round";
    round.damage = g_damage;
    g_round = g_damage != 0 ? hf->add_projectile(mod, &round) : 0;
    if (g_round == 0)
    {
        hf->log(mod, "the flak round was not added (damage %u); nothing else is", g_damage);
        return 1;
    }

    g_weaponDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/flak_cannon/weapon",
        .base = HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER,
        /* hot rod paint (data spec); FLAK_POD_TEST 2: no own unit (the GL-28's), to test the unit copy */
        .unit = FLAK_POD_TEST == 2 ? NULL : "cookie/flak_cannon/gun",
        .own_all = 1, .title = "Mallet", .designation = "FLK-28",
        .description = kDescription};
    g_weapon = hf->register_entity(mod, &g_weaponDef);
    if (g_weapon != 0)
    {
        g_packDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/flak_cannon/backpack",
            .base = HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK, .unit = "cookie/flak_cannon/pack", /* hot rod paint */
            .own_all = FLAK_POD_TEST == 2 ? 0 : 1, /* FLAK_POD_TEST 2: shares the GL-28 pack's records */ .title = "Mallet Belt Pack",
            .designation = "FLK-28", .description = kDescription};
        g_pack = hf->register_entity(mod, &g_packDef);
        if (g_pack == 0) hf->log(mod, "the belt pack was not registered: the hellpod brings the GL-28's backpack");
        g_rackDef = (HfEntityDef){.size = sizeof(HfEntityDef), .name = "cookie/flak_cannon/rack", .base = GL28_RACK,
            .own_all = 1, .title = "Mallet", .designation = "FLK-28", .description = kDescription};
        g_rack = hf->register_entity(mod, &g_rackDef);
    }
    /* Our own heading in the selection screen, shared with our Optical Arms fork: same fully qualified name and identical
     * definition in every mod that registers it (config.h). 0 if refused: the stratagem then stays in its vanilla section. */
    HfStratagemCategory heading = {sizeof heading, .name = NEW_HEADING_NAME, .title = NEW_HEADING_TITLE, .sort_order = NEW_HEADING_ORDER};
    uint32_t section = hf->add_stratagem_category(mod, &heading);
    if (section == 0) hf->log(mod, "the \"%s\" heading was refused: the Flak Cannon stays under the support weapons", NEW_HEADING_TITLE);
    if (g_rack != 0)
    {
        g_payload[0] = g_rack;
        g_payload[1] = SUPPORT_HELLPOD;
        HfStratagem s = {sizeof s};
        s.base = HF_STRATAGEM_GL28_BELTFED_GRENADE_LAUNCHER; /* its package loads too: the gun's and pack's units */
        s.name = "cookie/flak_cannon/stratagem";
        s.title = FLAK_TITLE;
        s.description = kDescription;
        s.code = FLAK_CODE;
        s.icon = "cookie/flak_cannon/icons/flak_cannon";
        s.cooldown = FLAK_COOLDOWN;
        s.payload = g_payload;
        s.payload_count = 2;
        s.loads_item = ROUND_ITEM; /* the round's package for the mission (0 for the Breakthrough's: loaded by EnsureRound) */
        s.selection_category = section;
        s.selection_order = 1;
        /* Set the way Optical Arms' Thresher does (a copy of the Maxigun + backpack + its own rack copy, which sits beside
         * the Maxigun in the picker): explicit traits and its editor page. With these left at 0 the Flak took the BFGL's
         * spot in the picker (2026-11-16, cause unknown); this matches the pattern that works. */
        s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK | HF_TRAIT_ARMOR_PIERCING | HF_TRAIT_CROWD_CONTROL;
        g_editorEntities[0].entity = g_weapon;
        g_editorEntities[0].like = HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER;
        g_editorEntities[1].entity = g_pack;
        g_editorEntities[1].like = HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK;
        s.editor_like = HF_STRATAGEM_GL28_BELTFED_GRENADE_LAUNCHER;
        s.editor_entities = g_editorEntities;
        g_stratagem = hf->add_stratagem(mod, &s);
    }
    hf->log(mod, "FLK-28 Flak Cannon: weapon %016llx, pack %016llx, rack %016llx, stratagem type %u (0: not added), round %u, damage %u",
        (unsigned long long)g_weapon, (unsigned long long)g_pack, (unsigned long long)g_rack, g_stratagem, g_round, g_damage);
    if (g_stratagem == 0) return 1;

    int refused = hf_on_mission_start(mod, MissionStarted, NULL, 0) + hf_on_state(mod, StateChanged, NULL, 0)
        + hf_on_player_spawn(mod, PlayerSpawned, NULL, 0) + hf_on_stratagem(mod, StratagemCalled, NULL, 0)
        + hf_on_spawn(mod, EntitySpawned, NULL, 0);
    if (refused) hf->log(mod, "%d of the 5 round re-checks could not be subscribed", refused);
    if ((FLAK_COUNTER || FLAK_ICONS) && g_pack != 0)
    {
        hf_on_mission_end(mod, MissionEnded, NULL, 0);
        if (hf_on_game_thread(mod, CounterTick, NULL) != 0) hf->log(mod, "no game-thread tick: the pack's ammo counter stays on full and the icons stay the GL-28's");
    }
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    return 0;
}
