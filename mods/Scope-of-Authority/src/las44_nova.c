/* LAS-44 Nova (HellForge SDK 8+): the Scope of Authority warbond's laser support weapon, back-ported to HellForge's
 * game build. PERSONAL USE: its model, animation, particles, materials and textures are read from your own Steam install
 * (hellforge-data.json, "source": "steam"); nothing of the game's is shipped with this mod.
 *
 *   weapon    a copy of the LAS-99 Quasar Cannon (own_all: shares no record), so it keeps the Quasar's charge, heat and
 *             cooldown abilities, with the Nova's model and the Nova's own values from the newer build's entity tables
 *             (nova_patches.h, written word by word over the Quasar's at each data load): fire rate 30, recoil, spread,
 *             camera shake, heat values, grip and holster, its muzzle flash and charge effects, HUD icon, armory picture,
 *             and its ION SCOPE 4x baked in (its zoom levels 3.5/2.5/1x, zeroing 150/75/25 m). Its sound bank (data/,
 *             tools/splice_nova.py: the Quasar's bank structure, which this build plays, with its ids moved, its events
 *             renamed to the Nova's and the Nova's recordings in its layers; the Nova's own bank crashed the game on
 *             the shot in 0.2.0) and the Nova's sound events.
 *   round     the Nova's own (182 in 01.007.200): 1500 m/s, 8 g, no impact explosion; damage 880 / 880, AP 5/5/5/0,
 *             demolition 17, stagger 20, push 20.
 *   rack      a copy of the Quasar's hellpod rack delivering it; stratagem a copy of the Quasar's, its own name and code.
 *
 * las44-nova.ini: effects = quasar keeps the Quasar's particle effects; sound = quasar the Quasar's sounds (the Nova's
 * bank is not used); sound = shot only its shot sound (the Quasar's handling, heat and charge); scope = quasar the Quasar's own Support Scope instead of the baked-in ION SCOPE;
 * holster = quasar the Quasar's draw and holster animations instead of the Railgun's (2.16.0, Nexus 18107).
 * model     the Nova unit and its animation from "LAS-44 NOVA ScopeFix" (Nexus 17711) in data/cf1acde501ccfa1b.patch_1 (tools/novascope.py).
 *   rack      the Nova sits 0.42 m lower in the hellpod than the Quasar (the newer build's Nova rack: slot offset -0.32).
 * Every write is logged. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */
#include "nova_patches.h"

#define NOVA_VERSION "0.3.0"
#define NOVA_VELOCITY 1500.0f
#define NOVA_MASS 8.0f
#define NOVA_DAMAGE 880
#define NOVA_DURABLE 880
#define NOVA_AP 5u
#define NOVA_DEMOLITION 17u
#define NOVA_STAGGER 20u
#define NOVA_PUSH 20u
#define NOVA_CODE "DDLRU"

#define QUASAR_RACK 0x67AC082FF6D142F3ull          /* weapon_rack_laser_pulse_cannon */
#define PACKAGE_QUASAR 0xCF1ACDE501CCFA1Bull       /* packages/generated/loadout/laser_cannon */
#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define NOVA_UNIT "content/fac_helldivers/equipment/support_weapons/laser_rifle_ion/laser_rifle_ion"
#define NAME "giblett/las44_nova/"
#define NOVA_ICON 0x861192B2399B9F57ull            /* the Nova's stratagem / HUD icon (data spec, from Steam) */

static const char kDescription[] = "A rapid-firing laser that charges each shot. Its concentrated beam punches through "
    "heavy armour and needs no ammunition, only time to cool.";

static HfSet weaponSet[3];
/* its WeaponData record named (own_all gives it one, but the HellForge editor's set_live needs it in the definition) */
static const HfCopy weaponCopy[] = {{HF_ENTITY_LAS99_QUASAR_CANNON, HF_FIELD(WeaponData, recoil_multiplier_horizontal)}, {0}};
static HfEntityDef weapon = {
    .size = sizeof(HfEntityDef),
    .name = NAME "nova",
    .base = HF_ENTITY_LAS99_QUASAR_CANNON,
    .unit = NOVA_UNIT,
    .own_all = 1,
    .copy = weaponCopy,
    .set = weaponSet,
    .title = "Nova",
    .designation = "LAS-44",
    .description = kDescription,
};
static HfSet rackSet[3];
static HfEntityDef rack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "nova_rack",
    .base = QUASAR_RACK,
    .own_all = 1,
    .set = rackSet,
};

static HfRef weaponRef, rackRef;
static uint32_t roundType, damageId, stratagemType;
static int g_quasarEffects, g_quasarSound, g_fireOnly, g_quasarScope, g_quasarHolster;

static void ReadSettings(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\las44-nova.ini", hf->mod_folder(mod));
    FILE* f = fopen(path, "r");
    if (f)
    {
        char line[256];
        while (fgets(line, sizeof line, f))
        {
            char* c = line;
            while (*c == ' ' || *c == '\t') c++;
            if (*c == ';' || *c == '#') continue;
            int q = strchr(c, '=') && strstr(strchr(c, '='), "quasar");
            if (strncmp(c, "effects", 7) == 0 && q) g_quasarEffects = 1;
            if (strncmp(c, "sound", 5) == 0 && q) g_quasarSound = 1;
            if (strncmp(c, "sound", 5) == 0 && strchr(c, '=') && strstr(strchr(c, '='), "shot")) g_fireOnly = 1;
            if (strncmp(c, "scope", 5) == 0 && q) g_quasarScope = 1;
            if (strncmp(c, "holster", 7) == 0 && q) g_quasarHolster = 1;
        }
        fclose(f);
    }
    hf->log(mod, "LAS-44: effects = %s, sound = %s, scope = %s, holster = %s", g_quasarEffects ? "quasar" : "nova",
        g_quasarSound ? "quasar" : g_fireOnly ? "shot (the Nova's shot only, the Quasar's other sounds)" : "nova", g_quasarScope ? "quasar" : "nova (ION SCOPE 4x)",
        g_quasarHolster ? "quasar" : "railgun (the Railgun's draw and holster)");
}

typedef struct { const char* name; uint32_t type, slots, records, stride; } TableShape;
static const TableShape kUnmapped[] = {
    {"EquipmentComponentData", 0x5357A825u, 688, 345, 232},
    {"WieldableComponentData", 0x3BF780F6u, 1010, 505, 32},
    {"InteractableComponentData", 0xFCCA29DBu, 1114, 557, 1104},
    {"EffectReferenceComponentData", 0x604434C9u, 1376, 688, 3912},
    {"WeaponCustomizationComponentData", 0xEBA8F3D0u, 382, 192, 4872},
    {"SpottableComponentData", 0x0A5E53DBu, 1386, 693, 72},
    {"EncyclopediaEntryComponentData", 0x8A40FE2Fu, 1330, 665, 56},
    {NULL, 0, 0, 0, 0}
};

static int FindTableCopies(const HfApi* hf, const TableShape* t, uintptr_t* out, int max)
{
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000;
    int n = 0;
    while (n < max && VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE &&
            mbi.AllocationBase == mbi.BaseAddress && mbi.RegionSize >= 32 + (size_t)t->slots * 16 + (size_t)t->records * t->stride)
        {
            /* the copy's 32 bytes before its index: component index, then the instance header: type, "LDLD", 1, type */
            uint32_t h[5];
            if (hf->read(base, h, sizeof h) == 0 && h[1] == t->type && memcmp(&h[2], "LDLD", 4) == 0 && h[3] == 1 && h[4] == t->type)
                out[n++] = base + 32;
        }
        uintptr_t next = base + mbi.RegionSize;
        if (next <= at) break;
        at = next;
    }
    return n;
}

/* The entity's own records in HellForge's copies of an unmapped table (every copy that has its own row: an older copy
 * from an earlier data load may still be there), or 0. */
#define MAX_COPIES 4
static int UnmappedRecords(HfMod* mod, const char* component, uint64_t entity, uintptr_t* out, uint32_t* stride)
{
    const HfApi* hf = HF_API(mod);
    for (int i = 0; kUnmapped[i].name; i++)
    {
        const TableShape* t = &kUnmapped[i];
        if (strcmp(t->name, component) != 0) continue;
        uintptr_t tables[MAX_COPIES];
        int copies = FindTableCopies(hf, t, tables, MAX_COPIES), found = 0;
        for (int c = 0; c < copies; c++)
        {
            uint32_t slot = (uint32_t)(entity % t->slots);
            for (uint32_t n = 0; n < t->slots; n++)
            {
                uint8_t row[16];
                uint64_t key;
                uint32_t record;
                if (hf->read(tables[c] + (uintptr_t)slot * 16, row, 16) != 0) break;
                memcpy(&key, row, 8);
                memcpy(&record, row + 8, 4);
                if (key == entity)
                {
                    if (record >= t->records) out[found++] = tables[c] + (uintptr_t)t->slots * 16 + (uintptr_t)record * t->stride;
                    hf->log(mod, "LAS-44: %s copy %d: row names record %u%s", component, c, record, record >= t->records ? " (its own)" : " (vanilla: left alone)");
                    break;
                }
                if (key == 0) break;
                slot = slot + 1 == t->slots ? 0 : slot + 1;
            }
        }
        if (!copies) hf->log(mod, "LAS-44: no HellForge copy of %s found", component);
        *stride = t->stride;
        return found;
    }
    return 0;
}

/* The Apex's own values (apex_patches.h, from the newer build's entity tables), word by word into the copy's own
 * records. A word is written only while it still holds the Recoilless's value; a record the copy does not own, or a
 * word holding something else (another mod, a game update), is left alone and logged. */

/* The Nova's own values (nova_patches.h), word by word into the copy's own records. A word is written only while it
 * still holds the Quasar's value; anything else is left alone and logged. */
static void ApplyPatches(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    const char* cachedName = NULL;
    uintptr_t cachedAt[MAX_COPIES];
    int cachedCount = 0;
    uint32_t cachedStride = 0;
    int written = 0, already = 0, skipped = 0;
    const char* lastMissing = NULL;
    for (int i = 0; kNovaPatches[i].component; i++)
    {
        const NovaPatch* p = &kNovaPatches[i];
        if (p->kind == NOVA_AUDIO && g_quasarSound) continue;
        if (p->kind == NOVA_AUDIO && g_fireOnly && strcmp(p->component, "LoadoutPackageComponentData") != 0 &&
            !(strcmp(p->component, "ProjectileWeaponComponentData") == 0 && p->offset == 0x104)) continue;
        if (p->kind == NOVA_SCOPE && g_quasarScope) continue;
        if (p->kind == NOVA_HOLSTER && g_quasarHolster) continue;
        if (p->kind == NOVA_EFFECT && g_quasarEffects) continue;
        uint32_t value = p->value, stride = 0;
        uintptr_t ats[MAX_COPIES];
        int nat = 0;
        uintptr_t at = hf->component_record(p->component, weaponRef, &stride);
        if (at != 0) ats[nat++] = at;
        else
        {
            if (cachedName != p->component)
            {
                cachedName = p->component;
                cachedStride = 0;
                cachedCount = UnmappedRecords(mod, p->component, weaponRef, cachedAt, &cachedStride);
            }
            for (int k = 0; k < cachedCount; k++) ats[nat++] = cachedAt[k];
            stride = cachedStride;
        }
        if (nat == 0 || p->offset + 4u > stride)
        {
            if (lastMissing != p->component)
                hf->log(mod, "LAS-44: no %s record of its own (stride %u): its Nova values are not applied", p->component, stride);
            lastMissing = p->component;
            skipped++;
            continue;
        }
        for (int k = 0; k < nat; k++)
        {
            uint32_t now = 0;
            if (hf->read(ats[k] + p->offset, &now, 4) != 0) { skipped++; continue; }
            if (now == value) { already++; continue; }
            if (now != p->expect)
            {
                hf->log(mod, "LAS-44 %s +0x%03X: holds %08x, not the Quasar's %08x: left alone", p->component, p->offset, now, p->expect);
                skipped++;
                continue;
            }
            if (hf->write(ats[k] + p->offset, &value, 4) == 0) written++;
            else skipped++;
        }
    }
    hf->log(mod, "LAS-44: Nova values: %d words written, %d already set, %d skipped", written, already, skipped);
}

void soa_video_swap(HfMod* mod, uint32_t type, uint64_t video, const char* who);
void soa_icon_watch(const HfApi* hf, HfMod* mod, uint32_t type, uint64_t icon, const char* who);
static void Entities(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    ApplyPatches(mod);
    HfField f = HF_FIELD(StratagemSettings, icon);
    HfValue v = HF_U64(NOVA_ICON);
    int r = hf->set_live(mod, (HfRef)stratagemType, &f, &v, 0);
    hf->log(mod, "LAS-44 stratagem %u: icon %016llx %s", stratagemType, (unsigned long long)NOVA_ICON, r ? "set" : "refused");
    soa_icon_watch(hf, mod, stratagemType, NOVA_ICON, "LAS-44");   /* 2.27.8: kept (soa_icons.c) */
    /* 2.25.2: its preview video, the live Nova's (data/e4d793e60c63aa56.patch_0) in place of the Quasar's */
    soa_video_swap(mod, stratagemType, 0x998C824A618D8F15ull, "LAS-44");
    /* The newer build's Nova rack holds its slots 0.42 m lower than the Quasar's (+0x10 of each slot: 0.1 -> -0.32), so the
     * longer Nova does not stick out of the hellpod's top. */
    {
        uint32_t stride = 0;
        uintptr_t at = hf->component_record("HellpodRackComponentData", rackRef, &stride);
        const float from = 0.1f, to = -0.32f;
        for (int slot = 0; at && slot < 2; slot++)
        {
            float now = 0;
            uintptr_t w = at + 0x40u * slot + 0x10;
            if (hf->read(w, &now, 4) != 0) continue;
            if (now == from && hf->write(w, &to, 4) == 0) hf->log(mod, "LAS-44 rack slot %d: height %.2f -> %.2f", slot, (double)from, (double)to);
            else if (now != to) hf->log(mod, "LAS-44 rack slot %d: height holds %.3f, not the Quasar's: left alone", slot, (double)now);
        }
        if (!at) hf->log(mod, "LAS-44 rack: no HellpodRack record of its own");
    }
    const HfProjectileWeapon* pw = hf_record(mod, weaponRef, HfProjectileWeapon);
    const HfHellpodRack* rk = hf_record(mod, rackRef, HfHellpodRack);
    if (pw) hf->log(mod, "LAS-44: round %u, rate %.0f, shot event %08x", pw->projectile, (double)pw->fire_rate[1], pw->fire_single_audio_event);
    if (rk) hf->log(mod, "LAS-44 rack: slot 0 %016llx, slot 1 %016llx (weapon %016llx)", (unsigned long long)rk->slot0_item,
        (unsigned long long)rk->slot1_item, (unsigned long long)weaponRef);
}

/* 2.24.0: held until the game has logged in (soa_defer.c) */
typedef void (*SoaEventFn)(HfMod* mod, HfEvent event, void* user);
void soa_defer(SoaEventFn fn, HfMod* mod, HfEvent event, void* user, const char* name);
static void EntitiesHeld(HfMod* mod, HfEvent event, void* user) { soa_defer(Entities, mod, event, user, "LAS-44 Nova"); }

static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* round = (HfProjectileSettings*)hf->projectile_row(roundType);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(damageId);
    if (!round || !d || round->type != roundType || d->id != damageId)
    {
        hf->log(mod, "LAS-44: its round or damage row is not readable");
        return;
    }
    /* the Nova's damage row (394 in 01.007.200): nothing else set, no statuses */
    memset((uint8_t*)d + 4, 0, sizeof(HfDamageInfo) - 4);
    d->standard_damage = NOVA_DAMAGE;
    d->durable_damage = NOVA_DURABLE;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = NOVA_AP;
    d->armor_penetration[3] = 0;
    d->demolition = NOVA_DEMOLITION;
    d->stagger = NOVA_STAGGER;
    d->push_force = NOVA_PUSH;
    /* the Nova's round (182): the Quasar's but 1500 m/s, 8 g and no impact explosion */
    round->velocity = NOVA_VELOCITY;
    round->mass = NOVA_MASS;
    round->impact_explosion = 0;
    round->damage = damageId;
    hf->log(mod, "LAS-44 round %u: %.0f m/s, %.0f g, explosion %u, damage %u: %d / %d, AP %u/%u/%u/%u, demolition %u, stagger %u, push %u",
        round->type, (double)round->velocity, (double)round->mass, round->impact_explosion, d->id, d->standard_damage,
        d->durable_damage, d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3],
        d->demolition, d->stagger, d->push_force);
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    int state = hf->load_package(mod, PACKAGE_QUASAR);
    hf->log(mod, "mission: Quasar package (holds the Nova data) state %d", state);
}

int nova_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 8) return 1;
    ReadSettings(mod);
    HfDamage damage = {sizeof damage};
    damage.base = 383u;   /* the Quasar's direct hit: every field is set at PROJECTILES_READY; a base of its own lets the editor
                           * find this copy for the Nova page's damage rows */
    damage.name = NAME "nova_damage";
    damageId = hf->add_damage(mod, &damage);
    if (!damageId) return 1;
    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_LAS99_QUASAR_CANNON;
    round.name = NAME "nova_round";
    round.damage = damageId;
    roundType = hf->add_projectile(mod, &round);
    if (!roundType) return 1;

    weaponSet[0] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(roundType)};
    /* the Nova's charge rate (the newer build's: 63 a second to 100, about 1.6 s), named so the mod menu can change it live */
    weaponSet[1] = (HfSet){HF_FIELD(WeaponHeat, charge_gain_per_second), HF_F32(63.0f)};
    weaponSet[2] = (HfSet){0};
    weaponRef = hf->register_entity(mod, &weapon);
    if (!weaponRef) return 1;
    rackSet[0] = (HfSet){HF_FIELD(HellpodRack, slot0_item), HF_U64(weaponRef)};
    rackSet[1] = (HfSet){HF_FIELD(HellpodRack, slot1_item), HF_U64(weaponRef)};
    rackSet[2] = (HfSet){0};
    rackRef = hf->register_entity(mod, &rack);
    if (!rackRef) return 1;

    static uint64_t payload[2];
    payload[0] = rackRef;
    payload[1] = SUPPORT_HELLPOD;
    static HfEditorEntity editor[3];
    editor[0] = (HfEditorEntity){weaponRef, HF_ENTITY_LAS99_QUASAR_CANNON};
    editor[1] = (HfEditorEntity){rackRef, QUASAR_RACK};
    editor[2] = (HfEditorEntity){0};
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_LAS99_QUASAR_CANNON;
    st.name = NAME "nova";
    st.title = "Nova";
    st.description = kDescription;
    st.code = NOVA_CODE;
    st.payload = payload;
    st.payload_count = 2;
    st.package = PACKAGE_QUASAR;
    st.editor_entities = editor;
    st.category = HF_CATEGORY_SUPPLY;
    st.editor_like = 146u;   /* the Quasar's page without its armory traits (src/editor_pages.h; no vanilla stratagem has this type) */
    st.icon = NAME "icon";   /* the editor's icon (icons/nova.png, hellforge-data.json); in game the Steam icon below */
    stratagemType = hf->add_stratagem(mod, &st);
    if (!stratagemType) return 1;

    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesHeld, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->log(mod, "LAS-44 Nova " NOVA_VERSION ": stratagem %u, round %u, damage %u, weapon %016llx", stratagemType, roundType,
        damageId, (unsigned long long)weaponRef);
    return 0;
}

/* for the Universal Mod Menu page (soa_menu.c) */
uint64_t nova_entity(void) { return weaponRef; }
uint32_t nova_damage(void) { return damageId; }
uint32_t nova_round(void) { return roundType; }
