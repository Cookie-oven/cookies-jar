/* S-11 Speargun Gas + HE, code version (cookie.speargun-gas-he-code) 0.3.0, HellForge SDK 16. 2026-11-18.
 *
 * Why code: the reload-menu ammo switch (WeaponData.weapon_function_left = 8, ProgrammableAmmo) shows each mode's text
 * and icon from the FIRED PROJECTILE's settings row (+4 / +8 / +12 label ids, +16 u64 icon). Vanilla rows are read-only
 * to code and stats have no field for those bytes, so this mod adds two spears of its own and dresses THEIR rows, the
 * same way cookie.liberator-explosive does for its HE / FLAK rounds (works in game).
 *
 *   GAS spear = copy of 125 (stock gas expiry 97 kept), Lua 0.4.4's GAS label ids, icon firemode_smoke (no gas icon
 *               exists in the game)
 *   HE spear  = copy of 300 (sticks, native delay), Recoilless HE shell labels, icon ammo_he; its blast: see below
 *   S-11      = fires the GAS spear; Programmable ammo fires the HE spear
 *
 * 0.3.0, nothing shared with another weapon:
 *   - the HE blast is the compact one of our pre-EAC Lua mod again (config.h: 800 / 800 AP5, radii 3 / 4 / 5 m), as a
 *     private explosion from Explosives Library with a damage row of our own (a copy of the G-12's row 357, set to
 *     config.h's numbers). The G-12 grenade and its rows are not touched and a G-12 change does not reach the spear.
 *     Until the library has it, or without the library: the full G-12 detonation SG_HE_BLAST, as 0.2.x.
 *   - SSEO-Tuning no longer has Speargun rows; this mod alone sets the ammo switch.
 * HellForge's set_field refuses explosion ids outside its catalogue, so the private blast is written raw into our own
 * spear row, as the library's example and cookie.liberator-explosive do, and checked again every second.
 * Label / icon ids: our Lua mod Speargun Gas-HE 0.4.4 (gas_labels, gas_icon, he_labels, he_icon). */
#include <string.h>
#include "hellforge_mod.h"
#include "explosives_library.h"
#include "config.h"

#define SG_VERSION "0.3.1"
#define SPEARGUN HF_ENTITY_S11_SPEARGUN
#define GAS_SPEAR 125u   /* HF_PROJECTILE_S11_SPEARGUN */
#define SPARE_SPEAR 300u /* the Speargun's spare twin: the Lua mod's alternate spear */
#define FUNCTION_PROGRAMMABLE_AMMO 8u
#define PS_NAME 0x04u
#define PS_DESC 0x08u
#define PS_LABEL 0x0Cu
#define PS_ICON 0x10u

typedef struct { uint32_t name, desc, label; uint64_t icon; const char* tag; } Look;
static const Look GAS = {3985944090u, 2494963809u, 3985944090u, 0x163CE78C0E1DA6ABull, "GAS"}; /* firemode_smoke */
static const Look HE = {0xD5A3729Fu, 0xCB119C6Du, 0x4920EB9Fu, 0x081DCAF42DC2ECBBull, "HE"};   /* ammo_he */

static uint32_t g_gas, g_he, g_damage, g_blast;
static HfSet g_set[4];
static HfEditDef g_edit;
static int g_ready, g_damageSet, g_waitLogged, g_rewrites;
static float g_waited, g_retry;
static const ElApi* g_lib;

static int Dress(HfMod* mod, uint32_t type, const Look* look)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(type);
    if (p == NULL || p->type != type) { hf->log(mod, "%s spear %u has no row: label and icon not written", look->tag, type); return 1; }
    uint8_t* r = (uint8_t*)p;
    memcpy(r + PS_NAME, &look->name, 4);
    memcpy(r + PS_DESC, &look->desc, 4);
    memcpy(r + PS_LABEL, &look->label, 4);
    memcpy(r + PS_ICON, &look->icon, 8);
    hf->log(mod, "%s spear %u: label %08X, icon %016llX, damage %u, expiry blast %u", look->tag, type, look->label,
        (unsigned long long)look->icon, p->damage, p->expiry_explosion);
    return 0;
}

static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    Dress(mod, g_gas, &GAS);
    Dress(mod, g_he, &HE);
    g_ready = 1;
    /* 0.2.1: the HE spear is a copy of 300, so it has 300's damage row; config.h counts on the main spear's (125's,
     * stock 650 / 275). Both rows are this mod's own: the HE spear is given the GAS spear's damage row. */
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* gas = (HfProjectileSettings*)hf->projectile_row(g_gas);
    HfProjectileSettings* he = (HfProjectileSettings*)hf->projectile_row(g_he);
    if (!SG_HE_SAME_DAMAGE || gas == NULL || he == NULL || gas->type != g_gas || he->type != g_he || gas->damage == 0) return;
    if (he->damage == gas->damage) { hf->log(mod, "HE spear: same damage row as the GAS spear (%u)", gas->damage); return; }
    hf->log(mod, "HE spear: damage row %u -> %u (the GAS spear's)", he->damage, gas->damage);
    he->damage = gas->damage;
}

/* Our copy of the G-12's damage row 357 gets config.h's numbers; the fields config.h does not name stay 357's. */
static int SetDamage(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (d == NULL || d->id != g_damage) return 0;
    d->standard_damage = SG_HE_STANDARD;
    d->durable_damage = SG_HE_DURABLE;
    for (int i = 0; i < 3; i++) d->armor_penetration[i] = SG_HE_AP;
    d->demolition = SG_HE_DEMOLITION;
    d->stagger = SG_HE_STAGGER;
    d->push_force = SG_HE_PUSH;
    hf->log(mod, "HE blast damage %u (own copy of %u): %d/%d AP %u/%u/%u/%u, demolition %u, stagger %u, push %u", g_damage,
        SG_HE_DAMAGE_BASE, d->standard_damage, d->durable_damage, d->armor_penetration[0], d->armor_penetration[1],
        d->armor_penetration[2], d->armor_penetration[3], d->demolition, d->stagger, d->push_force);
    return 1;
}

/* Puts g_blast into the HE spear's expiry_explosion if it is not there (the row is this mod's own). A data reload puts
 * the deferred SG_HE_BLAST back; this sets ours again within a second. */
static void Point(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_he);
    if (p == NULL || p->type != g_he || p->expiry_explosion == g_blast) return;
    uint32_t was = p->expiry_explosion;
    p->expiry_explosion = g_blast;
    if (g_rewrites++ < 6) hf->log(mod, "HE spear %u: expiry blast %u (was %u)", g_he, g_blast, was);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (!g_ready || g_damage == 0) return;
    if (g_blast == 0) g_waited += dt;
    g_retry -= dt;
    if (g_retry > 0) return;
    g_retry = g_blast != 0 || !g_waitLogged ? 1.0f : 5.0f;   /* once it has said the library is missing: every 5 s */
    const HfApi* hf = HF_API(mod);

    if (g_blast != 0)
    {
        /* 0.3.1: a data reload may rebuild our damage row from the G-12's: its numbers are checked every second too */
        HfDamageInfo* row = (HfDamageInfo*)hf->damage_row(g_damage);
        if (row != NULL && row->id == g_damage && (row->armor_penetration[0] != SG_HE_AP || row->stagger != SG_HE_STAGGER || row->standard_damage != SG_HE_STANDARD))
        {
            hf->log(mod, "HE blast damage %u lost its numbers (%d, AP %u, stagger %u): a data reload? written again", g_damage,
                row->standard_damage, row->armor_penetration[0], row->stagger);
            SetDamage(mod);
        }
        Point(mod);
        return;
    }

    if (g_lib == NULL) g_lib = ElFind();
    if (g_lib != NULL && !g_damageSet) g_damageSet = SetDamage(mod);
    if (g_lib != NULL && g_damageSet)
    {
        ElExplosion def;
        memset(&def, 0, sizeof def);
        def.size = sizeof def;
        def.base = SG_HE_BLAST;
        def.damage = g_damage;
        def.flags = EL_RADII;
        def.name = SG_HE_KEY;
        def.package = SG_HE_PACKAGE;
        def.inner_radius = SG_HE_INNER;
        def.outer_radius = SG_HE_OUTER;
        def.shockwave_radius = SG_HE_SHOCKWAVE;
        uint32_t id = g_lib->register_explosion(&def);
        if (id != 0)
        {
            g_blast = id;
            hf->log(mod, "compact HE blast %u: look of explosion %u, own damage %u, radii %.1f / %.1f / %.1f m (after %.0f s)", id,
                SG_HE_BLAST, g_damage, (double)SG_HE_INNER, (double)SG_HE_OUTER, (double)SG_HE_SHOCKWAVE, (double)g_waited);
            Point(mod);
            return;
        }
    }
    if (!g_waitLogged && g_waited >= SG_LIBRARY_WAIT)
    {
        g_waitLogged = 1;
        hf->log(mod, "no compact blast yet (%s): the HE spear keeps the full G-12 detonation %u; still trying",
            g_lib == NULL ? "Explosives Library not loaded" : !g_damageSet ? "damage row not ready" : g_lib->status(), SG_HE_BLAST);
    }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    HfProjectile gas = {sizeof gas};
    gas.base = GAS_SPEAR;
    gas.name = "gas_spear";
    g_gas = hf->add_projectile(mod, &gas);
    HfProjectile he = {sizeof he};
    he.base = SPARE_SPEAR;
    he.name = "he_spear";
    g_he = g_gas ? hf->add_projectile(mod, &he) : 0;
    if (g_gas == 0 || g_he == 0) { hf->log(mod, "the spears were not added (%u, %u): %s", g_gas, g_he, hf->last_log(mod)); return 1; }
    /* deferred, so HellForge loads the G-12 blast's package: the fallback, and the look our private blast borrows */
    if (hf_set(mod, g_he, ProjectileSettings, expiry_explosion, HF_U32(SG_HE_BLAST)) != 0)
    {
        hf->log(mod, "the HE blast %u was refused on spear %u: %s", SG_HE_BLAST, g_he, hf->last_log(mod));
        return 1;
    }
    if (SG_HE_COMPACT)
    {
        HfDamage blast = {sizeof blast};
        blast.base = SG_HE_DAMAGE_BASE;
        blast.name = "cookie/speargun/he_blast_damage";
        g_damage = hf->add_damage(mod, &blast);
        if (g_damage == 0) hf->log(mod, "the compact blast's damage row was not added (%s): the HE spear keeps blast %u", hf->last_log(mod), SG_HE_BLAST);
        else if (!hf->on_game_thread(mod, Tick, NULL)) { hf->log(mod, "no game-thread hook: the HE spear keeps blast %u", SG_HE_BLAST); g_damage = 0; }
    }

    g_set[0] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(g_gas)};
    g_set[1] = (HfSet){HF_FIELD(ProjectileWeapon, weapon_function_projectile_type), HF_U32(g_he)};
    g_set[2] = (HfSet){HF_FIELD(WeaponData, weapon_function_left), HF_U32(FUNCTION_PROGRAMMABLE_AMMO)};
    memset(&g_set[3], 0, sizeof g_set[3]);
    g_edit.size = sizeof g_edit;
    g_edit.entity = SPEARGUN;
    g_edit.set = g_set;
    if (hf->edit_entity(mod, &g_edit) != 0) { hf->log(mod, "the Speargun edit was refused: %s", hf->last_log(mod)); return 1; }
    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);
    hf->log(mod, "Speargun Gas+HE " SG_VERSION ": GAS spear %u, HE spear %u (%s), ammo switch on the S-11", g_gas, g_he,
        g_damage ? "compact private blast once Explosives Library is ready" : "full G-12 blast");
    return 0;
}
