/* SG-22D BoomStick (cookie.boomstick): a new secondary, a double-barrel shotgun on the SG-22 Bushwhacker.
 *
 *   weapon   add_weapon: an own_all copy of the SG-22 Bushwhacker (its handle, hold and animations) with a unit of its
 *            own (cookie/boomstick/gun, built by port\boomstick-model\game\build_boomstick.py). own_all: it shares no
 *            record with the Bushwhacker, so nothing here can change the Bushwhacker and no edit of the Bushwhacker
 *            (our heavy buckshot, SSEO-Tuning's shell counts) changes the BoomStick.
 *   damage   a copy of row 163 (the stock 10g buckshot's: no statuses, demolition 10) with config.h's numbers.
 *   pellet   a copy of the SG-225 Breaker's pellet (179) dealing that damage, flying like the 10g pellet (260). Base
 *            179, as in cookie.sg22-heavy-buckshot: HellForge takes a projectile reference only for types in its
 *            reference catalogue, and loads the Breaker's package with it.
 *   shells   its OWN rounds record: 2 barrels, 2 rounds per reload, 24 spare. Only fields that hold the Bushwhacker's
 *            known values are changed; anything unexpected is logged and left alone.
 *   reload   0.3.0: the Bushwhacker's reload table is left as it is. The game's reload script (ability 2772) names the gun's
 *            clips itself and loads shell by shell (right bore, then left), so a two-shell gun simply stops after two;
 *            0.2.4's swapped table took its closing phase away. What fits the gun are its OWN clips: the unit has its own
 *            state machine with four clips fitted to our bores (reload_clips.py in port\boomstick-model\game).
 *   shells   0.3.0: the six shells on its sides vanish one by one with the last six spare shells (side_shells.h).
 *   display  0.3.8: the number and the two shells on the left shoulder follow the loaded shells (side_shells.h).
 *   feel     0.2.0: its OWN handling record: recoil, spread and ergonomics scaled from the Bushwhacker's (config.h), a
 *            volley of 2. Its OWN firing record: the shot sound (config.h BS_SOUND).
 *   picture  0.3.3: its own gun picture in the weapon panel (hd2_ground_icon.h writes it into the BoomStick's own record only).
 * Nothing vanilla is edited: no hf_set / edit_entity call on any game entity. */
#include <string.h>
#include "hellforge_mod.h"
#include "config.h"
#include "hellforge_functions.h"
#include "side_shells.h"
#include "hd2_ground_icon.h" /* the icon session's helper, a copy of icons\shared */

#define BUCKSHOT_DAMAGE_10G 163u /* DamageInfo row of the stock 10g buckshot (SG-22 and SG-8) */
#define BUSHWHACKER_BARRELS 3u

/* The Bushwhacker bank's shot events (sound\bank_read.py): one barrel, and the volley of all three */
#define BUSHWHACKER_SHOT_EVENT 0x1EB41742u
#define BUSHWHACKER_VOLLEY_EVENT 0xCB21FF8Du

static uint32_t g_damage, g_pellet, g_item;

static const char kDescription[] =
    "A double-barrel built on the SG-22 Bushwhacker. Two shells, twelve heavy pellets each, and together they hit as "
    "hard as all three of the Bushwhacker's barrels. Stand close. Reload often. Apologise never.";

/* Our rows (again after each reload): ours, so writable. */
static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_pellet);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (p == NULL || d == NULL || p->type != g_pellet || d->id != g_damage)
    {
        hf->log(mod, "the BoomStick rows are not readable (projectile %u, damage %u): it fires a Breaker pellet copy unchanged", g_pellet, g_damage);
        return;
    }
    p->pellet_count = BS_PELLETS;
    p->velocity = BS_VELOCITY;
    p->mass = BS_MASS;
    p->drag = BS_DRAG;
    p->gravity = BS_GRAVITY;
    p->penetration_slowdown = BS_PEN_SLOWDOWN;
    d->standard_damage = BS_DAMAGE;
    d->durable_damage = BS_DURABLE;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = BS_AP;
    d->stagger = BS_STAGGER;
    d->push_force = BS_PUSH;
    hf->log(mod, "BoomStick shell %u: %u pellets x %d / %d durable = %d per shell, AP %u, %.0f m/s, drag %.2f; damage id %u", g_pellet,
        p->pellet_count, d->standard_damage, d->durable_damage, (int)p->pellet_count * d->standard_damage, d->armor_penetration[0],
        (double)p->velocity, (double)p->drag, g_damage);
}

typedef struct ReloadSlot { uint32_t type, weapon_event, wielder_event; } ReloadSlot;

/* 0.3.0: only read, for the log: the table stays the Bushwhacker's (see the head of this file). */
static void ReloadTable(HfMod* mod, const HfWeaponReload* reload)
{
    const HfApi* hf = HF_API(mod);
    const ReloadSlot* slot = (const ReloadSlot*)(const void*)&reload->event_type_0;
    hf->log(mod, "reload: ability %u, duration override %.2f s, move %u; slots %u:%08x %u:%08x %u:%08x %u:%08x, left as they are", reload->ability,
        (double)reload->duration, (unsigned)reload->allow_move, slot[0].type, slot[0].weapon_event, slot[1].type, slot[1].weapon_event, slot[2].type,
        slot[2].weapon_event, slot[3].type, slot[3].weapon_event);
}

static HfRef g_gun;      /* our weapon's entity resource, once the entities are in */
static void Spawned(HfMod* mod, const HfSpawnEvent* e, void* user) { (void)user; if (BS_SIDE_SHELLS_LIVE && g_gun != 0 && e->resource == g_gun) SsTrack(mod, e->entity); }
static HgiSlot g_hudGun = HGI_SLOT("cookie/boomstick/icons/hud_gun", HF_ENTITY_SG22_BUSHWHACKER);
static double g_iconClock;
static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    g_iconClock += dt;
    if (g_gun != 0) hgi_hud_set(mod, &g_hudGun, (uint64_t)g_gun, g_iconClock);
    SsUpdate(mod);
}

/* The BoomStick's own records (own_all copies of the Bushwhacker's): two barrels, its pellet, its shell counts, its
 * reloads, its handling, its shot. Values are taken from the record as first read, so a second run changes nothing. */
static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    HfRef gun = hf->weapon_entity(g_item);
    if (gun == 0) { hf->log(mod, "the BoomStick has no entity yet (item %08x): nothing set", g_item); return; }
    if (gun == HF_ENTITY_SG22_BUSHWHACKER) { hf->log(mod, "the BoomStick entity is the Bushwhacker's own: nothing set"); return; }
    g_gun = gun;

    HfWeaponMagazine* mag = hf_record(mod, gun, HfWeaponMagazine);
    if (mag != NULL)
    {
        uint32_t was = mag->capacity;
        if (was == BUSHWHACKER_BARRELS) mag->capacity = BS_SHELLS;
        hf->log(mod, "magazine: capacity %u -> %u (spare magazines %u / %u / %u, chambered %u)", was, mag->capacity,
            mag->starting_magazines, mag->magazines_from_supply, mag->max_magazines, (unsigned)mag->chambered);
    }
    else hf->log(mod, "magazine: none (as the Bushwhacker: its shells are in the rounds record)");

    HfWeaponRounds* rounds = hf_record(mod, gun, HfWeaponRounds);
    if (rounds != NULL)
    {
        float f1 = rounds->feed_capacity_1, f2 = rounds->feed_capacity_2;
        uint32_t wasRound = rounds->primary_projectile, wasSpare = rounds->spare_rounds, wasStep = rounds->rounds_per_reload;
        if (f1 == (float)BUSHWHACKER_BARRELS) rounds->feed_capacity_1 = (float)BS_SHELLS;
        if (f2 == (float)BUSHWHACKER_BARRELS) rounds->feed_capacity_2 = (float)BS_SHELLS;
        if (wasStep == BUSHWHACKER_BARRELS) rounds->rounds_per_reload = BS_SHELLS;
        if (g_pellet != 0) rounds->primary_projectile = g_pellet;
        rounds->spare_rounds = BS_SPARE_SHELLS;
        rounds->rounds_from_supply = BS_SPARE_SHELLS;
        rounds->starting_rounds = BS_SPARE_SHELLS;
        hf->log(mod, "rounds: feed %.0f / %.0f -> %.0f / %.0f, projectile %u -> %u, spare %u -> %u, per reload step %u -> %u", (double)f1, (double)f2,
            (double)rounds->feed_capacity_1, (double)rounds->feed_capacity_2, wasRound, rounds->primary_projectile, wasSpare, rounds->spare_rounds,
            wasStep, rounds->rounds_per_reload);
    }
    else hf->log(mod, "rounds: no record of its own (the BoomStick keeps the Bushwhacker's shells and round)");

    HfWeaponReload* reload = hf_record(mod, gun, HfWeaponReload);
    if (reload != NULL) ReloadTable(mod, reload);
    else hf->log(mod, "reload: no record of its own (the Bushwhacker's reloads stay)");

    HfWeaponData* data = hf_record(mod, gun, HfWeaponData);
    if (data != NULL)
    {
        static float recoil[4], spread[2], ergonomics;
        static uint32_t burst;
        static int have;
        float* r[4] = {&data->recoil_drift_horizontal, &data->recoil_drift_vertical, &data->recoil_climb_horizontal, &data->recoil_climb_vertical};
        if (!have)
        {
            for (int i = 0; i < 4; i++) recoil[i] = *r[i];
            spread[0] = data->horizontal_spread; spread[1] = data->vertical_spread; ergonomics = data->ergonomics; burst = data->burst_rounds;
            have = 1;
        }
        for (int i = 0; i < 4; i++) *r[i] = recoil[i] * BS_RECOIL_SCALE;
        data->horizontal_spread = spread[0] * BS_SPREAD_SCALE;
        data->vertical_spread = spread[1] * BS_SPREAD_SCALE;
        data->ergonomics = ergonomics * BS_ERGONOMICS_SCALE;
        if (burst == BUSHWHACKER_BARRELS) data->burst_rounds = BS_SHELLS;
        hf->log(mod, "handling: recoil drift %.2f / %.2f, climb %.2f / %.2f, all x %.2f; spread %.1f / %.1f -> %.1f / %.1f mrad; ergonomics %.0f -> %.0f",
            (double)recoil[0], (double)recoil[1], (double)recoil[2], (double)recoil[3], (double)BS_RECOIL_SCALE, (double)spread[0], (double)spread[1],
            (double)data->horizontal_spread, (double)data->vertical_spread, (double)ergonomics, (double)data->ergonomics);
        hf->log(mod, "handling: volley %u -> %u rounds, fire modes %u / %u / %u, sway %.2f, recoil multipliers %.2f / %.2f", burst, data->burst_rounds,
            data->fire_modes[0], data->fire_modes[1], data->fire_modes[2], (double)data->sway, (double)data->recoil_multiplier_horizontal,
            (double)data->recoil_multiplier_vertical);
    }
    else hf->log(mod, "handling: no record of its own (the Bushwhacker's recoil and spread stay)");

    HfProjectileWeapon* fire = hf_record(mod, gun, HfProjectileWeapon);
    if (fire != NULL)
    {
        static uint32_t single;
        static int have;
        if (!have) { single = fire->fire_single_audio_event; have = 1; }
        hf->log(mod, "firing: %.0f / %.0f / %.0f rpm, projectile %u; sound events loop %08x / %08x, single %08x, 108 %08x, mode4 %08x, mode7 %08x",
            (double)fire->fire_rate[0], (double)fire->fire_rate[1], (double)fire->fire_rate[2], fire->projectile, fire->fire_loop_start_audio_event,
            fire->fire_loop_stop_audio_event, single, fire->audio_event_108, fire->fire_single_audio_event_mode4, fire->fire_single_audio_event_mode7);
        fire->fire_single_audio_event = single;
        if (BS_SOUND == 1 && single == BUSHWHACKER_SHOT_EVENT)
        {
            fire->fire_single_audio_event = BUSHWHACKER_VOLLEY_EVENT;
            hf->log(mod, "firing: each shell sounds as the Bushwhacker's three-barrel volley (%08x -> %08x)", single, fire->fire_single_audio_event);
        }
        else if (BS_SOUND == 1) hf->log(mod, "firing: the single shot event is not the Bushwhacker's known one (%08x), the sound stays", BUSHWHACKER_SHOT_EVENT);
    }
    else hf->log(mod, "firing: no record of its own (the Bushwhacker's sounds stay)");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;

    HfDamage damage = {sizeof damage};
    damage.base = BUCKSHOT_DAMAGE_10G;
    damage.name = "cookie/boomstick/damage";
    g_damage = hf->add_damage(mod, &damage);
    HfProjectile pellet = {sizeof pellet};
    pellet.base = HF_PROJECTILE_SG225_BREAKER;
    pellet.name = "cookie/boomstick/buckshot";
    pellet.damage = g_damage;
    g_pellet = g_damage != 0 ? hf->add_projectile(mod, &pellet) : 0;
    if (g_pellet == 0) hf->log(mod, "the BoomStick shell was not added (damage %u): it would fire the Bushwhacker's round", g_damage);

    HfWeapon gun = {sizeof gun};
    gun.base = HF_ITEM_SG22_BUSHWHACKER;
    gun.unit = "cookie/boomstick/gun";
    gun.designation = BS_DESIGNATION;
    gun.name = BS_NAME;
    gun.description = kDescription;
    gun.projectile = g_pellet;
    gun.own_all = 1;
    g_item = hf->add_weapon(mod, &gun);
    if (g_item == 0)
    {
        hf->log(mod, "the BoomStick was not added");
        return 1;
    }
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    if (g_pellet != 0) hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    if (BS_SIDE_SHELLS_LIVE && hf_on_spawn(mod, Spawned, NULL, 0) != 0) hf->log(mod, "side shells: no spawn event: all six stay on the gun");
    if (hf_on_game_thread(mod, Tick, NULL) != 0) hf->log(mod, "no tick event: the side shells stay and the panel shows the Bushwhacker's picture");
    hf->log(mod, "%s %s 0.3.8 is loadout item %08x: pellet type %u (a copy of 179), damage id %u (a copy of 163)", BS_DESIGNATION, BS_NAME,
        g_item, g_pellet, g_damage);
    return 0;
}
