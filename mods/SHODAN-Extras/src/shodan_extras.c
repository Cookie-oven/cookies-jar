/* SHODAN Extras (cookie.shodan-extras): the SHODAN (SSEO) changes HellForge's stats files cannot reach.
 *
 *   K-9 arc rate        hf_set on the K-9 drone's gun (A0532C3616528CBF, as SSEO named it; not in HellForge's
 *                       mappings), ArcWeaponComponentData.fire_rate (+0x04, SSEO's arc_rpm at the same offset).
 *   Breakthrough arm    hf_set on its left arm (65489809A8181B96), HealthComponentData +0x118 (SSEO's arm_armor at
 *                       +280); HellForge's stats offer only that arm's zone armour.
 *   status strengths    SSEO's status<type>_strength is the strength of whichever slot of the damage row holds that
 *                       status type: the slot is found at run time (get_live), then set (set_live, shared row).
 *                       Cookout 164 / Breaker Incendiary 182 fire (5), CQC-9 550 medium stun (38): rows of build
 *                       25480438 (stats-schema.json).
 *   renames             SSEO replaced the texts by id; HellForge has no text call for vanilla names. The engine's text
 *                       function is a slot in its API table ([[game.dll + 0x3326308] + 0x10] + 1000, const char*(u32,
 *                       void*, void*, void*): HellForge's registry.c), which HellForge points at its own function for
 *                       its mods' names. Once it has, we put ours in front of it and pass every call on; ours swaps
 *                       the answer when it is one of the old names. Never before HellForge's (it refuses to hook a
 *                       slot that is not the game's own, and every mod name would go). */
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"
#include "config.h"

#define K9_GUN 0xA0532C3616528CBFull
#define BREAKTHROUGH_LEFT_ARM 0x65489809A8181B96ull
#define DAMAGE_COOKOUT 164u
#define DAMAGE_BREAKER_INCENDIARY 182u
#define DAMAGE_CQC9 550u
#define STATUS_FIRE 5u
#define STATUS_STUN_SMALL 37u
#define STATUS_STUN_MEDIUM 38u

#define ENGINE_API 0x3326308u /* game.dll 25480438: the engine API pointer (HellForge registry.c REG_ENGINE_API) */
#define TEXT_SLOT 1000u       /* byte offset of the text function in the API's table */

static HfMod* g_mod;

/* ---- status strengths ---------------------------------------------------------------------------------------- */

static int SetStatusStrength(HfMod* mod, uint32_t row, uint32_t status, float strength, const char* what)
{
    const HfApi* hf = HF_API(mod);
    const HfField types[4] = {HF_FIELD(DamageInfo, status_1_type), HF_FIELD(DamageInfo, status_2_type),
        HF_FIELD(DamageInfo, status_3_type), HF_FIELD(DamageInfo, status_4_type)};
    const HfField strengths[4] = {HF_FIELD(DamageInfo, status_1_strength), HF_FIELD(DamageInfo, status_2_strength),
        HF_FIELD(DamageInfo, status_3_strength), HF_FIELD(DamageInfo, status_4_strength)};
    for (int slot = 0; slot < 4; slot++)
    {
        HfLiveValue v;
        if (!hf->get_live(mod, row, &types[slot], &v)) { hf->log(mod, "%s: damage %u not readable (%s)", what, row, hf->last_log(mod)); return 0; }
        uint32_t type = (uint32_t)v.now.number;
        if (type == 0) break; /* slots fill from 1, no gaps */
        if (type != status) continue;
        HfLiveValue was;
        hf->get_live(mod, row, &strengths[slot], &was);
        HfValue value = HF_F32(strength);
        int applies = hf->set_live(mod, row, &strengths[slot], &value, HF_LIVE_SHARED);
        hf->log(mod, "%s: damage %u slot %d (status %u) strength %.2f -> %.2f%s", what, row, slot + 1, status,
            was.now.number, (double)strength, applies ? "" : " REFUSED");
        if (!applies) hf->log(mod, "  %s", hf->last_log(mod));
        return applies != 0;
    }
    hf->log(mod, "%s: damage %u has no status %u slot; left as it is", what, row, status);
    return 0;
}

/* 1.1.0: SSEO's CQC-9 line is "status38_strength=10", but in build 25480438 the CQC-9 melee row (550) carries small
 * stun (37) at 5, so a medium-stun slot was never there to find. The user's pick (11-25): make it medium stun 10, i.e.
 * turn the small-stun slot into medium stun and give it that strength. Already medium (a re-apply): strength only. */
static int MakeStatus(HfMod* mod, uint32_t row, uint32_t from, uint32_t to, float strength, const char* what)
{
    const HfApi* hf = HF_API(mod);
    const HfField types[4] = {HF_FIELD(DamageInfo, status_1_type), HF_FIELD(DamageInfo, status_2_type),
        HF_FIELD(DamageInfo, status_3_type), HF_FIELD(DamageInfo, status_4_type)};
    for (int slot = 0; slot < 4; slot++)
    {
        HfLiveValue v;
        if (!hf->get_live(mod, row, &types[slot], &v)) { hf->log(mod, "%s: damage %u not readable (%s)", what, row, hf->last_log(mod)); return 0; }
        uint32_t type = (uint32_t)v.now.number;
        if (type == 0) break;
        if (type == to) return SetStatusStrength(mod, row, to, strength, what);
        if (type != from) continue;
        HfValue value = HF_U32(to);
        if (!hf->set_live(mod, row, &types[slot], &value, HF_LIVE_SHARED))
        {
            hf->log(mod, "%s: damage %u slot %d status %u -> %u REFUSED (%s); left as it is", what, row, slot + 1, from, to, hf->last_log(mod));
            return 0;
        }
        hf->log(mod, "%s: damage %u slot %d status %u -> %u", what, row, slot + 1, from, to);
        return SetStatusStrength(mod, row, to, strength, what);
    }
    hf->log(mod, "%s: damage %u has no status %u or %u slot; left as it is", what, row, from, to);
    return 0;
}

static void ApplySoa(HfMod* mod);

static void ProjectilesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    ApplySoa(mod);
    SetStatusStrength(mod, DAMAGE_COOKOUT, STATUS_FIRE, COOKOUT_FIRE, "SG-451 Cookout fire");
    SetStatusStrength(mod, DAMAGE_BREAKER_INCENDIARY, STATUS_FIRE, BREAKER_INCENDIARY_FIRE, "SG-225IE Breaker Incendiary fire");
    MakeStatus(mod, DAMAGE_CQC9, STATUS_STUN_SMALL, STATUS_STUN_MEDIUM, CQC9_STUN, "CQC-9 medium stun");
}

/* ---- renames ------------------------------------------------------------------------------------------------- */

typedef const char* (*TextFn)(uint32_t id, void* a, void* b, void* c);
static TextFn g_next;
static uintptr_t g_slot, g_exe;
static size_t g_exeSize;
static float g_waited;
static int g_hooked, g_gaveUp;
static volatile long g_logged;

typedef struct Swap { const char* from; const char* to; } Swap;
static const Swap kSwaps[] = {
    {"Liberator Concussive", LIBERATOR_NAME},
    {"LIBERATOR CONCUSSIVE", "LIBERATOR EXPLOSIVE"},
    /* the designation, on its own and in the combined label */
    {"AR-23C", LIBERATOR_DESIGNATION},
    {"AR-23C Liberator Concussive", LIBERATOR_DESIGNATION " " LIBERATOR_NAME},
    {"AR-23C LIBERATOR CONCUSSIVE", LIBERATOR_DESIGNATION " LIBERATOR EXPLOSIVE"},
};

static const char* TextDetour(uint32_t id, void* a, void* b, void* c)
{
    const char* s = g_next(id, a, b, c);
    if (s == NULL || s[0] == 0) return s;
    const char* out = NULL;
    for (size_t i = 0; i < sizeof kSwaps / sizeof kSwaps[0] && out == NULL; i++) if (strcmp(s, kSwaps[i].from) == 0) out = kSwaps[i].to;
    /* the Liberator Concussive's description: a long text naming it */
    if (out == NULL && strlen(s) > 40 && strstr(s, "oncussive") != NULL && strstr(s, "Liberator") != NULL) out = LIBERATOR_DESC;
    if (out != NULL && g_logged < 12) { g_logged++; HF_API(g_mod)->log(g_mod, "renamed text %08x: \"%.60s\" -> \"%.60s\"", id, s, out); }
    return out != NULL ? out : s;
}

/* Waits for HellForge's own text hook (the slot leaves helldivers2.exe), then goes in front of it. */
static void TextTick(HfMod* mod, float dt)
{
    if (!RENAMES || g_hooked || g_gaveUp) return;
    const HfApi* hf = HF_API(mod);
    if (g_slot == 0)
    {
        size_t gameSize = 0;
        uintptr_t game = hf->module_base("game.dll", &gameSize), api = 0, table = 0;
        if (game == 0 || g_exe == 0) return;
        if (hf->read(game + ENGINE_API, &api, 8) || api == 0 || hf->read(api + 0x10, &table, 8) || table == 0) return;
        g_slot = table + TEXT_SLOT;
    }
    uintptr_t current = 0;
    if (hf->read(g_slot, &current, 8) || current == 0) return;
    int hellforgeIn = current < g_exe || current >= g_exe + g_exeSize;
    g_waited += dt;
    if (!hellforgeIn && g_waited < 600.0f) return; /* HellForge hooks once its mods' texts are set up */
    g_next = (TextFn)current;
    void* detour = (void*)TextDetour;
    if (hf->write(g_slot, &detour, 8)) { g_gaveUp = 1; hf->log(mod, "renames: the text slot could not be written; names stay"); return; }
    g_hooked = 1;
    hf->log(mod, "renames: in front of the %s text function (after %.0f s)", hellforgeIn ? "HellForge" : "game's own", (double)g_waited);
}


/* ---- Scope of Authority backport's weapons (giblett.scope-of-authority) --------------------------------------- *
 * SSEO edited these on the live game; here they are SoA's own content: the Mist and Sightliner entities carry the live
 * game's resource ids (SoA's add_weapon), their rounds and damage rows are SoA's (found by the names SoA gave them).
 * SoA writes its rows itself (each data load), so these are live edits, re-checked every few seconds and put back when
 * they differ. Skipped: the Apex's demolition (SSEO 25 was a buff over the old 15; SoA has the live game's 30 now). */
#define SOA_MIST 0x027DEC442CC26A90ull
#define SOA_SIGHTLINER 0x41F2DEF484634B59ull

typedef struct Want
{
    const char* label;
    uint64_t target;       /* an entity resource, or 0: found by name */
    uint32_t kind;         /* HF_KIND_DAMAGE / HF_KIND_PROJECTILE when found by name */
    const char* name;
    HfField field;
    HfValue value;
    int state;             /* 0 not yet, 1 applied, 2 refused */
} Want;

static Want g_wants[] = {
    {"P-44 Mist magazine 85", SOA_MIST, 0, NULL, HF_FIELD(WeaponMagazine, capacity), HF_U32(MIST_CAPACITY), 0},
    {"P-44 Mist spare magazines 10", SOA_MIST, 0, NULL, HF_FIELD(WeaponMagazine, max_magazines), HF_U32(MIST_MAGS_MAX), 0},
    {"P-44 Mist magazines from supply 10", SOA_MIST, 0, NULL, HF_FIELD(WeaponMagazine, magazines_from_supply), HF_U32(MIST_MAGS_SUPPLY), 0},
    {"P-44 Mist starting magazines 7", SOA_MIST, 0, NULL, HF_FIELD(WeaponMagazine, starting_magazines), HF_U32(MIST_MAGS_START), 0},
    {"P-44 Mist durable 20", 0, HF_KIND_DAMAGE, "giblett/p44_mist/damage", HF_FIELD(DamageInfo, durable_damage), HF_I32(MIST_DURABLE), 0},
    {"R-40 Sightliner damage 480", 0, HF_KIND_DAMAGE, "giblett/r40_sightliner/damage", HF_FIELD(DamageInfo, standard_damage), HF_I32(SIGHTLINER_DAMAGE), 0},
    {"R-40 Sightliner durable 300", 0, HF_KIND_DAMAGE, "giblett/r40_sightliner/damage", HF_FIELD(DamageInfo, durable_damage), HF_I32(SIGHTLINER_DURABLE), 0},
    {"R-40 Sightliner crosshair 0", SOA_SIGHTLINER, 0, NULL, HF_FIELD(WeaponData, crosshair_type), HF_U32(SIGHTLINER_CROSSHAIR), 0},
    {"AMW-20 Apex round drag 0", 0, HF_KIND_PROJECTILE, "giblett/amw20_apex/apex_round", HF_FIELD(ProjectileSettings, drag), HF_F32(APEX_DRAG), 0},
};

static uint64_t WantTarget(const HfApi* hf, const Want* w)
{
    if (w->target != 0) return w->target;
    uint64_t id = hf->find(w->kind, w->name);
    if (id == 0)
    {
        char full[160];
        snprintf(full, sizeof full, "giblett.scope-of-authority:%s", w->name);
        id = hf->find(w->kind, full);
    }
    return id;
}

static void ApplySoa(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (!SOA_VALUES) return;
    for (size_t i = 0; i < sizeof g_wants / sizeof g_wants[0]; i++)
    {
        Want* w = &g_wants[i];
        if (w->state == 2) continue;
        uint64_t target = WantTarget(hf, w);
        if (target == 0) continue; /* SoA off, or not set up yet */
        HfLiveValue now;
        if (!hf->get_live(mod, target, &w->field, &now)) continue; /* not loaded yet */
        double d = now.now.number - w->value.number;
        if (d > -1e-4 && d < 1e-4) continue;
        int applies = hf->set_live(mod, target, &w->field, &w->value, HF_LIVE_SHARED);
        if (!applies) { w->state = 2; hf->log(mod, "SoA: %s REFUSED: %s", w->label, hf->last_log(mod)); continue; }
        if (w->state == 0) hf->log(mod, "SoA: %s (was %g)", w->label, now.now.number);
        w->state = 1;
    }
}

static float g_soaTimer;

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    TextTick(mod, dt);
    g_soaTimer += dt;
    if (g_soaTimer >= 5.0f) { g_soaTimer = 0; ApplySoa(mod); }
}

/* ---- set-up -------------------------------------------------------------------------------------------------- */

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    g_mod = mod;

    int k9 = hf_set(mod, K9_GUN, ArcWeapon, fire_rate, HF_F32(K9_ARC_RPM));
    hf->log(mod, "K-9 arc gun %016llx fire rate %.0f rpm: %s", (unsigned long long)K9_GUN, (double)K9_ARC_RPM,
        k9 ? "REFUSED (no such entity or component in this build?)" : "queued");
    int arm = hf_set(mod, BREAKTHROUGH_LEFT_ARM, Health, armor_118, HF_U32(BREAKTHROUGH_LEFT_ARM_ARMOR));
    hf->log(mod, "EXO-55 Breakthrough left arm armour %u: %s", BREAKTHROUGH_LEFT_ARM_ARMOR, arm ? "REFUSED" : "queued");

    hf->on(mod, HF_EVENT_PROJECTILES_READY, ProjectilesReady, NULL);

    g_exe = hf->module_base("helldivers2.exe", &g_exeSize);
    if (!hf->on_game_thread(mod, Tick, NULL)) hf->log(mod, "no game-thread tick: no renames, SoA values only at data load");
    return 0;
}
