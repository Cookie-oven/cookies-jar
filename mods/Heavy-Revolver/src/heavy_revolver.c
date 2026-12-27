/* P-3 Triumvir: a new secondary, three rounds, an own_all copy of the P-4 Senator with our own unit, clips,
 * bullet and damage. Nothing of the Senator, the P-34 Breacher or any other weapon is changed.
 *   gun      our unit + its own state machine and clips (port\heavy-revolver-model\game)
 *   bullet   a copy of the P-34 Breacher's round (270; the demo was made on it) with config.h's numbers and no explosion
 *   damage   a copy of the Senator's (99) with config.h's numbers and no status effects
 *   rounds   its own record: 3 in the drum. Only fields that hold the Senator's known 6 are changed.
 *   reload   round_reload.h: rounds go in one by one, by hand, on the game's own round-by-round path. The Senator's loader, which
 *            the game would put in the hand, is the record's magazine_unit: cleared on ours, the round is part of the gun's unit.
 *   hands    diver_moves.h: your Helldiver's own reload and thumb-cocking moves, only while this gun is in your hands.
 *   chambers spent_rounds.h: live round, fired case or empty, and the drum rolls the next empty chamber to the hand.
 *   sights   the Fin iron sights (default) and our smart scope, picked in the armory. No flashlight, no underbarrel slot.
 *            sights.h gives them our models and a track, sight_choice.h the armory's Customize button and a memory; delta_carry.h keeps other mods' attachment edits working beside them.
 * Icon: the weapon panel only (user 12-24: "H2 , thats all i want"); the ammo picture stays the Senator's. */
#include <string.h>
#include "hellforge_mod.h"
#include "config.h"
#include "spent_rounds.h"
#include "round_reload.h"
#include "diver_moves.h"
#include "delta_carry.h"
#include "sights.h"
#include "sight_choice.h"
#include "scope_view.h"
#define SENATOR_ROUNDS 6u

static uint32_t g_damage, g_bullet, g_item, g_fin, g_scope;
#include "hit_log.h"
#include "hd2_ground_icon.h"           /* the icon session's helper, a copy of icons\shared: the picture in the weapon panel */
static uintptr_t g_game;
static HfRef g_gun;

static const char kDescription[] = "A three-shot revolver for shots that have to count. Heavy tungsten rounds keep their punch at long range. "
    "Loaded by hand, one round at a time.";

/* Our own customization list. The Senator's default barrel must go (it would hang off our muzzle); the armory reads the list
 * before HF_EVENT_ENTITIES_READY, so it is queued for the data load, and checked again there. No empty pair before a used one. */
#define RV_LIST 20
#define RV_SLOT_OPTICS 2u
static void WantedList(uint32_t defaults[RV_LIST], uint32_t slots[10])
{
    memset(defaults, 0, RV_LIST * sizeof *defaults); memset(slots, 0, 10 * sizeof *slots); int n = 0, m = 0;
    if (g_fin || g_scope) { defaults[n++] = RV_SLOT_OPTICS; defaults[n++] = g_fin ? g_fin : g_scope; slots[m++] = RV_SLOT_OPTICS; }
}
static void QueueList(HfMod* mod, HfRef gun)
{
    const HfApi* hf = HF_API(mod); uint32_t defaults[RV_LIST], slots[10]; int refused = 0;
    if (gun == 0 || hf->size <= offsetof(HfApi, set_field) || hf->set_field == NULL) { hf->log(mod, "attachments: the list cannot be set before the data loads"); return; }
    WantedList(defaults, slots);
    for (unsigned k = 0; k < RV_LIST; k++) { HfField f = HF_FIELD_AT(WeaponCustomization, defaults, k); HfValue v = HF_U32(defaults[k]); refused += hf->set_field(mod, gun, &f, &v) != 0; }
    for (unsigned k = 0; k < 10; k++) { HfField f = HF_FIELD_AT(WeaponCustomization, slots, k); HfValue v = HF_U32(slots[k]); refused += hf->set_field(mod, gun, &f, &v) != 0; }
    hf->log(mod, "attachments: list queued for the data load (%d of 30 refused): sight %08x, nothing else", refused, g_fin);
}

static void RowsReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod); (void)event; (void)user;
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_bullet);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (p == NULL || d == NULL || p->type != g_bullet || d->id != g_damage) { hf->log(mod, "our bullet's rows are not readable (projectile %u, damage %u)", g_bullet, g_damage); return; }
    p->pellet_count = 1; p->velocity = RV_VELOCITY; p->mass = RV_MASS; p->drag = RV_DRAG; p->gravity = RV_GRAVITY;
    p->impact_explosion = 0; p->expiry_explosion = 0;
    d->standard_damage = RV_DAMAGE; d->durable_damage = RV_DURABLE;
    for (int i = 0; i < 4; i++) d->armor_penetration[i] = RV_AP;
    d->demolition = RV_DEMOLITION; d->stagger = RV_STAGGER; d->push_force = RV_PUSH;
    d->status_1_type = d->status_2_type = d->status_3_type = d->status_4_type = 0;
    d->status_1_strength = d->status_2_strength = d->status_3_strength = d->status_4_strength = 0.0f;
    hf->log(mod, "bullet %u: %.0f m/s, %.0f g, drag %.2f, gravity %.2f, lifetime %.2f s; damage %u: %d / %d, AP %u, demolition %u, stagger %u, push %u", g_bullet, (double)p->velocity, (double)p->mass,
        (double)p->drag, (double)p->gravity, (double)p->lifetime, g_damage, d->standard_damage, d->durable_damage, d->armor_penetration[0], d->demolition, d->stagger, d->push_force);
}

/* The script asks this record "which events for kind 3 (two hands) / 4 (one hand)?" at every round. Ours answer with the states
 * our own clips play in; both start themselves again, so each round is a fresh start of the same move. */
static void RoundEvents(const HfApi* hf, HfMod* mod, HfWeaponReload* w)
{
    uint32_t* e = &w->event_type_0;                                                  /* four times {kind, the gun's event, the Helldiver's event} */
    hf->log(mod, "reload: ability %u (expected 2795), duration override %.2f s; events %u:%08x/%08x %u:%08x/%08x %u:%08x/%08x %u:%08x/%08x", w->ability, (double)w->duration, e[0], e[1], e[2], e[3], e[4], e[5], e[6], e[7], e[8], e[9], e[10], e[11]);
    float was = w->duration; w->duration = RV_RELOAD_SECONDS; hf->log(mod, "reload: %.2f s -> %.2f s for the whole script", (double)was, (double)w->duration);
    for (uint32_t kind = 3; kind <= 4; kind++)
    {
        int at = -1;
        for (int i = 0; i < 4 && at < 0; i++) if (e[3 * i] == kind) at = i;
        for (int i = 0; i < 4 && at < 0; i++) if (e[3 * i] == 0) at = i;
        if (at < 0) { hf->log(mod, "reload: WARNING, no place for the round events of kind %u: the hands play the Senator's", kind); continue; }
        e[3 * at] = kind; e[3 * at + 1] = RR_ROUND_EVENT; e[3 * at + 2] = kind == 3 ? RR_HAND_EVENT_TWO : RR_HAND_EVENT_ONE;
    }
}

/* The crosshair of a normal rifle (user 12-27: "senator crosshair instead of the usual one", "the normal rifle"): the AR-23 Liberator's own number, on our record only.
 * 1: set; 0: it was that already; -1: left alone (a record is missing, or ours is not our own). */
static int RifleCrosshair(HfWeaponData* ours, const HfWeaponData* senator, const HfWeaponData* rifle)
{
    if (ours == NULL || senator == NULL || rifle == NULL || ours == senator || ours == rifle) return -1;
    if (ours->crosshair_type == rifle->crosshair_type) return 0;
    ours->crosshair_type = rifle->crosshair_type; return 1;
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod); (void)event; (void)user;
    HfRef gun = hf->weapon_entity(g_item);
    if (gun == 0 || gun == HF_ENTITY_P4_SENATOR) { hf->log(mod, "our gun has no entity of its own (item %08x): nothing set", g_item); return; }
    g_gun = gun; rr.resource = (uint64_t)gun;
    HfWeaponRounds* r = hf_record(mod, gun, HfWeaponRounds);
    if (r != NULL)
    {
        float a = r->feed_capacity_1, b = r->feed_capacity_2; uint32_t spare = r->spare_rounds, supply = r->rounds_from_supply, start = r->starting_rounds, step = r->rounds_per_reload, shot = r->primary_projectile;
        uint32_t cap = rr.active ? 0xFFFFu : RR_LOADER_SPARES - 1u;                  /* without the hooks: never 6 spares */
        if (a == (float)SENATOR_ROUNDS) r->feed_capacity_1 = (float)RV_ROUNDS;
        if (b == (float)SENATOR_ROUNDS) r->feed_capacity_2 = (float)RV_ROUNDS;
        r->rounds_per_reload = 1; if (g_bullet) r->primary_projectile = g_bullet;
        r->spare_rounds = RV_SPARE_MAX < cap ? RV_SPARE_MAX : cap; r->rounds_from_supply = RV_SPARE_MAX < cap ? RV_SPARE_MAX : cap; r->starting_rounds = RV_SPARE_START < cap ? RV_SPARE_START : cap;
        hf->log(mod, "rounds: feed %.0f / %.0f -> %.0f / %.0f, spare %u -> %u, supply %u -> %u, start %u -> %u, per step %u -> 1, bullet %u -> %u", (double)a, (double)b, (double)r->feed_capacity_1, (double)r->feed_capacity_2,
            spare, r->spare_rounds, supply, r->rounds_from_supply, start, r->starting_rounds, step, shot, r->primary_projectile);
        if (r->feed_capacity_1 != (float)RV_ROUNDS) hf->log(mod, "rounds: WARNING, the feed was not the Senator's known %u: the drum count is not ours", SENATOR_ROUNDS);
    }
    else hf->log(mod, "rounds: WARNING, no record of its own");
    HfProjectileWeapon* f = hf_record(mod, gun, HfProjectileWeapon);
    if (f != NULL)
    {
        hf->log(mod, "firing: %.0f / %.0f / %.0f rpm -> %.0f, shot sound %08x", (double)f->fire_rate[0], (double)f->fire_rate[1], (double)f->fire_rate[2], (double)RV_RPM, f->fire_single_audio_event);
        for (int i = 0; i < 3; i++) if (f->fire_rate[i] > 0.0f) f->fire_rate[i] = RV_RPM;
#if RV_OWN_SOUND
        /* our own shot (sound/build_bank.py, in our data beside the model): only this gun's record, the Senator keeps its own */
        uint32_t stock = f->fire_single_audio_event, ours = hf_wwise_id("triumvir_shot"); uint32_t* more[] = { &f->fire_single_audio_event_mode4, &f->fire_single_audio_event_mode7, &f->silenced_fire_single_audio_event }; int also = 0;
        if (stock != 0) { f->fire_single_audio_event = ours; for (int i = 0; i < 3; i++) if (*more[i] == stock) { *more[i] = ours; also++; } }
        hf->log(mod, "shot sound: %08x -> %08x (and %d more fields with the same sound)", stock, f->fire_single_audio_event, also);
#endif
    }
    HfWeaponCustomization* c = hf_record(mod, gun, HfWeaponCustomization);
    if (c != NULL)
    {
        hf->log(mod, "loader in the hand: unit %016llx -> none; slots %u %u %u %u %u %u, optic unit %016llx, muzzle unit %016llx", (unsigned long long)c->magazine_unit, c->slots[0], c->slots[1], c->slots[2], c->slots[3], c->slots[4], c->slots[5],
            (unsigned long long)c->optics_unit, (unsigned long long)c->muzzle_unit);
        uint32_t defaults[RV_LIST], slots[10]; WantedList(defaults, slots);
        int kept = memcmp(c->defaults, defaults, sizeof defaults) == 0 && memcmp(c->slots, slots, sizeof slots) == 0;
        if (!kept) { hf->log(mod, "attachments: found %u:%08x %u:%08x %u:%08x, set to ours now", c->defaults[0], c->defaults[1], c->defaults[2], c->defaults[3], c->defaults[4], c->defaults[5]); memcpy(c->defaults, defaults, sizeof defaults); memcpy(c->slots, slots, sizeof slots); }
        else hf->log(mod, "attachments: our list is in");
        c->magazine_unit = 0; c->muzzle_unit = 0;
    }
    HfWeaponReload* w = hf_record(mod, gun, HfWeaponReload);
    if (w != NULL) RoundEvents(hf, mod, w);
    HfWeaponData* a = hf_record(mod, gun, HfWeaponData);
    if (a != NULL) hf->log(mod, "handling (the Senator's, left): recoil %.2f / %.2f / %.2f / %.2f, spread %.1f / %.1f, ergonomics %.0f, sway %.2f", (double)a->recoil_drift_horizontal, (double)a->recoil_drift_vertical, (double)a->recoil_climb_horizontal,
        (double)a->recoil_climb_vertical, (double)a->horizontal_spread, (double)a->vertical_spread, (double)a->ergonomics, (double)a->sway);
    const HfWeaponData *senator = hf_record(mod, HF_ENTITY_P4_SENATOR, HfWeaponData), *rifle = hf_record(mod, HF_ENTITY_AR23_LIBERATOR, HfWeaponData); int had = a != NULL ? (int)a->crosshair_type : -1, set = RifleCrosshair(a, senator, rifle);
    hf->log(mod, "crosshair: Senator type %d, Liberator type %d, ours %d -> %d (%s)", senator != NULL ? (int)senator->crosshair_type : -1, rifle != NULL ? (int)rifle->crosshair_type : -1, had, a != NULL ? (int)a->crosshair_type : -1,
        set > 0 ? "the rifle's, on our record only" : set == 0 ? "it was the rifle's already" : "WARNING, left alone: a record is missing or shared");
}

static void GameLoaded(HfMod* mod, HfEvent event, void* user) { (void)event; (void)user; RrInstall(mod); DmInstall(mod); if (g_fin || g_scope) { StInstall(mod, g_item, g_fin, g_scope); ScInstall(); SvInstall(); } const HfApi* hf = HF_API(mod); if (hf->build_id != NULL && strcmp(hf->build_id(), CA_BUILD) == 0) g_game = hf->module_base("game.dll", NULL); }
static void Held(HfMod* mod, const HfWeaponEvent* e, void* user) { (void)mod; (void)user; HlHeld(e, (uint64_t)g_gun); DmHeld(e, (uint64_t)g_gun); }
static void Spawned(HfMod* mod, const HfSpawnEvent* e, void* user) { (void)mod; (void)user; if (g_gun != 0 && e->resource == g_gun) SrTrack(e->entity); }
static HgiSlot g_hudGun = HGI_SLOT("cookie/heavy-revolver/icons/hud_gun", HF_ENTITY_P4_SENATOR);
static double g_iconClock;
static void Tick(HfMod* mod, float dt, void* user) { (void)user; g_iconClock += dt; if (g_gun) hgi_hud_set(mod, &g_hudGun, (uint64_t)g_gun, g_iconClock); SrUpdate(mod, dt); if (g_fin || g_scope) { CaTick(mod, dt, g_game); StTick(dt); ScTick(dt); } }

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    HfDamage damage = {sizeof damage}; damage.base = HF_DAMAGE_P4_SENATOR; damage.name = "cookie/heavy-revolver/damage";
    g_damage = hf->add_damage(mod, &damage);
    HfProjectile bullet = {sizeof bullet}; bullet.base = HF_PROJECTILE_P34_BREACHER; bullet.name = "cookie/heavy-revolver/bullet"; bullet.damage = g_damage;
    g_bullet = g_damage != 0 ? hf->add_projectile(mod, &bullet) : 0;
    if (g_bullet == 0) { hf->log(mod, "our bullet was not added (damage %u): the gun is not added either", g_damage); return 1; }
    HfWeapon gun = {sizeof gun};
    gun.base = HF_ITEM_P4_SENATOR; gun.unit = "cookie/heavy-revolver/gun"; gun.designation = RV_DESIGNATION; gun.name = RV_NAME; gun.description = kDescription; gun.projectile = g_bullet; gun.own_all = 1;
    g_item = hf->add_weapon(mod, &gun);
    if (g_item == 0) { hf->log(mod, "the gun was not added"); return 1; }
    if (RV_SIGHTS && hf->size >= offsetof(HfApi, add_attachment) + sizeof(void*) && hf->add_attachment != NULL)
    {
        static uint32_t weapons[1]; weapons[0] = g_item;
        static const struct { uint32_t base, *item; const char *id, *unit, *name, *text; } sights[2] = {
            {RV_IRON_BASE, &g_fin, "cookie/heavy-revolver/sight-fin", "cookie/heavy-revolver/fin", "Fin Iron Sights", "A square notch and a finned front blade."},
            {RV_SCOPE_BASE, &g_scope, "cookie/heavy-revolver/sight-scope", "cookie/heavy-revolver/scope", "Smart Scope 4x", "A magnified sight with an amber front lens, for long range."}};
        for (int i = 0; i < 2; i++)
        {
            HfAttachment s = {sizeof s}; s.base = sights[i].base; s.name = sights[i].id; s.unit = hf->resource_hash(sights[i].unit); s.name_text = sights[i].name; s.description = sights[i].text; s.weapons = weapons; s.weapon_count = 1;
            *sights[i].item = hf->add_attachment(mod, &s); hf->log(mod, "sight %s: item %08x%s", sights[i].name, *sights[i].item, *sights[i].item ? "" : " (refused)");
        }
    }
    QueueList(mod, hf->weapon_entity(g_item) != 0 ? hf->weapon_entity(g_item) : hf->resource_hash("cookie/heavy-revolver/gun"));
    hf->on(mod, HF_EVENT_GAME_LOADED, GameLoaded, NULL);
    if (hf_on_weapon(mod, Held, NULL, 0) != 0) hf->log(mod, "no weapon event: your Helldiver keeps the Senator's hands");
    if (hf_on_damage(mod, HlDamage, NULL, 0) != 0 || hf_on_stat(mod, HlStat, NULL, 0) != 0) hf->log(mod, "no damage event: hits are not logged");
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, RowsReady, NULL);
    if (hf_on_spawn(mod, Spawned, NULL, 0) != 0) hf->log(mod, "no spawn event: fired rounds show only after a gun's first reload");
    if (hf_on_game_thread(mod, Tick, NULL) != 0) hf->log(mod, "no tick event: fired rounds never show, other mods' attachment edits are not carried over");
    hf->log(mod, "%s %s %s: item %08x, bullet %u, damage %u", RV_DESIGNATION, RV_NAME, RV_VERSION, g_item, g_bullet, g_damage);
    return 0;
}
