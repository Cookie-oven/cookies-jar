/* AMW-20 Apex (HellForge SDK 8+): the Scope of Authority warbond's backpack-fed anti-materiel rifle, back-ported to
 * HellForge's game build. PERSONAL USE: its model, animations, textures and sound bank are read from your own Steam
 * install (hellforge-data.json, "source": "steam"); nothing of the game's is shipped with this mod.
 *
 *   model     the Apex's own unit, physics, bones, state machine, 10 animations, materials, textures, particles and
 *             sound bank from the Steam build (sniper_rifle_duo, sniper_rifle_duo_backpack), plus the one shared texture
 *             (0x0D371130BA00ADDB) its materials use that HellForge's build lacks. They ride in the GR-8 Recoilless
 *             Rifle's and its backpack's archives, so they load whenever the Recoilless's packages do.
 *   weapon    a copy of the GR-8 Recoilless Rifle (own_all: shares no record), so it keeps the Recoilless's backpack feed
 *             and assisted (team) reload, with the Apex's model, its own round (below), and the Apex's own values from
 *             the newer build's entity tables (apex_patches.h, written word by word over the Recoilless's at each data
 *             load): its firing, casing, muzzle flash and camera shake; its 5-round magazine fed from the backpack; its
 *             handling, recoil, scope node and crosshair (the AMR's family); its sound bank (LoadoutPackage +0x10, the
 *             Recoilless's otherwise); its gun animation events (reload, reload_fast) with the AMR's Helldiver poses
 *             (draw/holster/reload_sniperrifle: the Apex's own Helldiver clips are newer than this build); its grip,
 *             carry offsets and equip sounds; its assisted-reload zone and hand points; no backblast.
 *   damage    the Apex's own row from the newer build: 1550 standard / 930 durable, AP 5/5/5/0, demolition 30,
 *             stagger 40, push 25; its round 20 mm, 1500 m/s, 70 g, drag 0.1, gravity 0.35, penetration slowdown 0.1.
 *             (2.17.0, the live game's 29 October 2026 update: demolition 15 -> 30, round 60 -> 20 mm, and its stratagem
 *             Anti-Tank instead of Armor Piercing, with the live trait labels.)
 *   backpack  a copy of the Recoilless's backpack with the Apex's model and its Deposit (4 magazines, its ammo-box nodes).
 *   rack      a copy of the Recoilless's hellpod rack delivering both.
 *   stratagem a copy of the Recoilless's (beacon, hellpod, cooldown, support slot), its own name and code DLRRR.
 *
 * Every write is logged. */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */
#include "apex_patches.h"

#define APEX_VERSION "0.5.0"

#define APEX_RPM 50.0f
#define APEX_VELOCITY 1500.0f
#define APEX_MASS 70.0f
#define APEX_DAMAGE 1550
#define APEX_DURABLE 930
#define APEX_AP 5u                 /* the Apex's row 217 in 01.007.200: 5/5/5/0 (Heavy) */
#define APEX_DEMOLITION 30u        /* 15 before the live game's 29 October 2026 update */
#define APEX_STAGGER 40u
#define APEX_PUSH 25u
#define APEX_CODE "DLRRR"
#define APEX_EDITOR_PAGE 148u                      /* no vanilla stratagem has this type: only the template page (tools/geneditor.py) */

#define APEX_FIRE_EVENT 0x6B053714u                /* wep_sniper_rifle_duo_fire (Apex bank 0xA9C4725924630132) */
#define RR_RACK 0xDDEE9646723E09D3ull              /* content/fac_helldivers/hellpod/weapon_rack/weapon_rack_recoilless_rifle */
#define PACKAGE_RR 0x6CA87637EAEB5923ull           /* packages/generated/loadout/recoilless_rifle */
#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull
#define APEX_UNIT "content/fac_helldivers/equipment/support_weapons/sniper_rifle_duo/sniper_rifle_duo"
#define APEX_PACK_UNIT "content/fac_helldivers/equipment/backpacks/sniper_rifle_duo_backpack/sniper_rifle_duo_backpack"
#define NAME "giblett/amw20_apex/"
#define APEX_ICON 0x55055C3FC1AC3EECull            /* the Apex's stratagem / HUD icon (material + texture, from the Steam build: data spec) */

static const char kDescription[] = "A colossal, backpack-fed anti-materiel rifle with assisted reload. Its heavy rounds "
    "punch through the thickest armour; there is not much in the galaxy that survives a hit.";

static HfSet weaponSet[10];
/* Records of its own the loader knows of (own_all gives them, but HellForge's editing - the HellForge editor's set_live -
 * needs the component named in the definition): a field of each the Apex's values (apex_patches.h) do not touch, taken
 * from the base it already copies, so nothing changes. */
static const HfCopy weaponCopy[] = {
    {HF_ENTITY_GR8_RECOILLESS_RIFLE, HF_FIELD(WeaponData, recoil_multiplier_horizontal)},
    {HF_ENTITY_GR8_RECOILLESS_RIFLE, HF_FIELD(WeaponMagazine, magazine_type)},
    {HF_ENTITY_GR8_RECOILLESS_RIFLE, HF_FIELD(WeaponReload, duration)},
    {0}};
static const HfCopy backpackCopy[] = {{HF_ENTITY_RECOILLESS_RIFLE_BACKPACK, HF_FIELD(Deposit, start_amount)}, {0}};
static HfEntityDef weapon = {
    .size = sizeof(HfEntityDef),
    .name = NAME "apex",
    .base = HF_ENTITY_GR8_RECOILLESS_RIFLE,
    .unit = APEX_UNIT,
    .own_all = 1,
    .copy = weaponCopy,
    .set = weaponSet,
    .title = "Apex",
    .designation = "AMW-20",
    .description = kDescription,
};
static HfEntityDef backpack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "apex_backpack",
    .base = HF_ENTITY_RECOILLESS_RIFLE_BACKPACK,
    .unit = APEX_PACK_UNIT,
    .own_all = 1,
    .copy = backpackCopy,
    .title = "AMW-20 Apex Backpack",
    .description = "Holds the AMW-20 Apex's spare magazines. A teammate can reload the Apex from it.",
};
static HfSet rackSet[3];
static HfEntityDef rack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "apex_rack",
    .base = RR_RACK,
    .own_all = 1,
    .set = rackSet,
};

static HfRef weaponRef, backpackRef, rackRef;
static int g_amrSound;   /* amw20-apex.ini: sound = amr uses the AMR's firing and handling sounds instead of the Apex bank */
static int g_rrReload;
static float g_reloadTime;   /* amw20-apex.ini: reload_time = seconds (0: the table's 5.0) */
static int g_tacticalNormal; /* amw20-apex.ini: tactical = normal: the gun plays its normal reload on a tactical reload too */
   /* amw20-apex.ini: reload = recoilless keeps the Recoilless reload ability instead of the AMR's magazine swap */

static void ReadSettings(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\amw20-apex.ini", hf->mod_folder(mod));
    FILE* f = fopen(path, "r");
    if (!f) { hf->log(mod, "AMW-20: %s not found: sound = apex", path); return; }
    char line[256];
    while (fgets(line, sizeof line, f))
    {
        char* c = line;
        while (*c == ' ' || *c == '\t') c++;
        if (*c == ';' || *c == '#') continue;
        if (strncmp(c, "sound", 5) == 0 && strchr(c, '=') && strstr(strchr(c, '='), "amr")) g_amrSound = 1;
        if (strncmp(c, "reload_time", 11) == 0 && strchr(c, '=')) g_reloadTime = (float)atof(strchr(c, '=') + 1);
        else if (strncmp(c, "reload", 6) == 0 && strchr(c, '=') && strstr(strchr(c, '='), "recoilless")) g_rrReload = 1;
        if (strncmp(c, "tactical", 8) == 0 && strchr(c, '=') && strstr(strchr(c, '='), "normal")) g_tacticalNormal = 1;
    }
    fclose(f);
    hf->log(mod, "AMW-20: sound = %s", g_amrSound ? "amr (the AMR's sounds; the Apex bank is not loaded)" : "apex (its own bank)");
    hf->log(mod, "AMW-20: reload_time = %.2f s, tactical = %s", g_reloadTime > 0 ? g_reloadTime : 5.0f, g_tacticalNormal ? "normal" : "fast");
    hf->log(mod, "AMW-20: reload = %s", g_rrReload ? "recoilless (the Recoilless reload ability)" : "amr (the AMR's magazine swap ability)");
}
static uint32_t roundType, damageId, stratagemType;
static volatile uintptr_t g_loaderAt[2];   /* the Autocannon loader states' clip ids in the loaded Helldiver state machine */
static void StartSearch(DWORD delayMs);

/* Components HellForge copies for an own_all entity but whose names its SDK does not map (component_record returns 0
 * for them): their shapes in HellForge's build (dl_library.dl_typelib of 2026-09-22), to find the copy's own record in
 * HellForge's copy of the table. The loader (native/mod-loader/registry.c OwnRecord) copies such a table once per data
 * load into a VirtualAlloc'd block: the 32-byte header (component index, then the instance header: type, "LDLD", 1,
 * type, size), the index rows (resource u64, record u32, flags u32; open addressing from resource % slots), then the
 * records, the copies' after every vanilla one. */
typedef struct { const char* name; uint32_t type, slots, records, stride; } TableShape;
static const TableShape kUnmapped[] = {
    {"EquipmentComponentData", 0x5357A825u, 688, 345, 232},
    {"WieldableComponentData", 0x3BF780F6u, 1010, 505, 32},
    {"InteractableComponentData", 0xFCCA29DBu, 1114, 557, 1104},
    {"WeaponAssistedReloadComponentData", 0x617D43CEu, 12, 6, 104},
    {"BackblastComponentData", 0x58F77754u, 42, 22, 64},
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
                    hf->log(mod, "AMW-20: %s copy %d: row names record %u%s", component, c, record, record >= t->records ? " (its own)" : " (vanilla: left alone)");
                    break;
                }
                if (key == 0) break;
                slot = slot + 1 == t->slots ? 0 : slot + 1;
            }
        }
        if (!copies) hf->log(mod, "AMW-20: no HellForge copy of %s found", component);
        *stride = t->stride;
        return found;
    }
    return 0;
}

/* The Apex's own values (apex_patches.h, from the newer build's entity tables), word by word into the copy's own
 * records. A word is written only while it still holds the Recoilless's value; a record the copy does not own, or a
 * word holding something else (another mod, a game update), is left alone and logged. */
static const char* cachedName[2];
static uintptr_t cachedAt[2][MAX_COPIES];
static int cachedCount[2];
static uint32_t cachedStride[2];

static void ApplyPatches(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    cachedName[0] = cachedName[1] = NULL;   /* every data load makes new copies */
    int written = 0, already = 0, skipped = 0;
    const char* lastMissing = NULL;
    for (int i = 0; kApexPatches[i].component; i++)
    {
        const ApexPatch* p = &kApexPatches[i];
        HfRef who = p->target ? backpackRef : weaponRef;
        uint32_t value = g_amrSound ? p->amr_sound : p->value;
        if (value == APEX_KEEP) continue;
        if (strcmp(p->component, "WeaponReloadComponentData") == 0)
        {
            if (g_rrReload && p->offset == 0x004) continue;
            if (p->offset == 0x038 && g_reloadTime > 0) memcpy(&value, &g_reloadTime, 4);
            if (p->offset == 0x018 && g_tacticalNormal) value = 0xF19FFE15u;   /* "reload" */
        }
        uint32_t stride = 0;
        uintptr_t ats[MAX_COPIES];
        int nat = 0;
        uintptr_t at = hf->component_record(p->component, who, &stride);
        if (at != 0) ats[nat++] = at;
        else
        {
            /* not mapped by the SDK: look once per component and target */
            if (cachedName[p->target] != p->component)
            {
                cachedName[p->target] = p->component;
                cachedStride[p->target] = 0;
                cachedCount[p->target] = UnmappedRecords(mod, p->component, who, cachedAt[p->target], &cachedStride[p->target]);
            }
            for (int k = 0; k < cachedCount[p->target]; k++) ats[nat++] = cachedAt[p->target][k];
            stride = cachedStride[p->target];
        }
        if (nat == 0 || p->offset + 4u > stride)
        {
            if (lastMissing != p->component)
                hf->log(mod, "AMW-20 %s: no %s record of its own (stride %u): its Apex values are not applied",
                    p->target ? "backpack" : "weapon", p->component, stride);
            lastMissing = p->component;
            skipped++;
            continue;
        }
        for (int k = 0; k < nat; k++)
        {
        at = ats[k];
        uint32_t now = 0;
        if (hf->read(at + p->offset, &now, 4) != 0) { skipped++; continue; }
        if (now == value) { already++; continue; }
        if (now != p->expect)
        {
            hf->log(mod, "AMW-20 %s %s +0x%03X: holds %08x, not the Recoilless's %08x: left alone",
                p->target ? "backpack" : "weapon", p->component, p->offset, now, p->expect);
            skipped++;
            continue;
        }
        if (hf->write(at + p->offset, &value, 4) == 0) written++;
        else skipped++;
        }
    }
    hf->log(mod, "AMW-20: Apex values: %d words written, %d already set, %d skipped", written, already, skipped);
}

/* The stratagem's trait labels (its row +0x150: a pointer to u32 ids and their count): the copy shares the Recoilless's
 * three (072095C5, anti-tank, team weapon); the live Apex lists rounds reload too (29 October 2026 update). The row's own
 * pointer is pointed at the Apex's four (the Recoilless's list is not changed), only while it still names the
 * Recoilless's. */
static const uint32_t kApexTags[4] = {0x072095C5u, 0xD61881CEu /* anti-tank */, 0x597FB04Eu /* rounds reload */, 0xCB2B1C44u /* team weapon */};
void soa_video_swap(HfMod* mod, uint32_t type, uint64_t video, const char* who);
void soa_video_probe(HfMod* mod, uint32_t apexType, uint32_t novaType);
void soa_icon_watch(const HfApi* hf, HfMod* mod, uint32_t type, uint64_t icon, const char* who);
static void ApexTags(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t row = hf->size > offsetof(HfApi, stratagem_row) && hf->stratagem_row ? hf->stratagem_row(stratagemType) : 0;
    uint64_t list[2] = {0, 0};
    uint32_t now[3] = {0, 0, 0};
    if (!row || hf->read(row + 0x150, list, sizeof list) != 0) { hf->log(mod, "AMW-20 stratagem: its row is not readable: trait labels left"); return; }
    if (list[0] == (uint64_t)(uintptr_t)kApexTags && list[1] == 4) return;
    if (list[1] != 3 || list[0] < 0x10000 || hf->read((uintptr_t)list[0], now, sizeof now) != 0 ||
        now[0] != kApexTags[0] || now[1] != kApexTags[1] || now[2] != kApexTags[3])
    {
        hf->log(mod, "AMW-20 stratagem: its trait labels are not the Recoilless's (%llu at %016llx): left alone", (unsigned long long)list[1],
            (unsigned long long)list[0]);
        return;
    }
    uint64_t mine[2] = {(uint64_t)(uintptr_t)kApexTags, 4};
    int ok = hf->write(row + 0x150, mine, sizeof mine) == 0;
    hf->log(mod, "AMW-20 stratagem: trait labels %s (anti-tank, rounds reload, team weapon)", ok ? "set to the live Apex's" : "could not be written");
}

static void Entities(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    ApplyPatches(mod);
    if (!g_loaderAt[0] || !g_loaderAt[1]) StartSearch(20000);   /* the Helldiver's state machine loads with the game: find it before any mission */
    /* The stratagem's icon: the Apex's own (its material and texture ride in the data spec, under their own hash; the
     * SDK's icon name would need the resource's name, which is not known) */
    {
        HfField f = HF_FIELD(StratagemSettings, icon);
        HfValue v = HF_U64(APEX_ICON);
        int r = hf->set_live(mod, (HfRef)stratagemType, &f, &v, 0);
        hf->log(mod, "AMW-20 stratagem %u: icon %016llx %s", stratagemType, (unsigned long long)APEX_ICON, r ? "set" : "refused");
        soa_icon_watch(hf, mod, stratagemType, APEX_ICON, "AMW-20");   /* 2.27.8: kept (soa_icons.c) */
    }
    /* 2.25.2: its preview video, the live Apex's (data/e4d793e60c63aa56.patch_0) in place of the Recoilless's */
    soa_video_swap(mod, stratagemType, 0x651F7D45FE369D3Bull, "AMW-20");
    soa_video_probe(mod, stratagemType, stratagemType + 1u);   /* 2.25.3: read only (the Nova is type 170 when the Apex is 169) */
    ApexTags(mod);
    /* The backpack's Deposit names the weapon it feeds (+0x88): the Recoilless in the copy, the newer build's Apex
     * entity in its own data (which this build has not got: a backpack linked to it removes the Helldiver who picks
     * it up). It must name this mod's Apex. */
    {
        uint32_t stride = 0;
        uintptr_t dep = hf->component_record("DepositComponentData", backpackRef, &stride);
        uint64_t now = 0, rr = HF_ENTITY_GR8_RECOILLESS_RIFLE, mine = weaponRef;
        if (dep && stride >= 0x90 && hf->read(dep + 0x88, &now, 8) == 0)
        {
            if (now == rr && hf->write(dep + 0x88, &mine, 8) == 0)
                hf->log(mod, "AMW-20 backpack: feeds %016llx (was the Recoilless)", (unsigned long long)mine);
            else if (now == mine) hf->log(mod, "AMW-20 backpack: already feeds this Apex");
            else hf->log(mod, "AMW-20 backpack: Deposit +0x88 holds %016llx, not the Recoilless: left alone", (unsigned long long)now);
        }
        else hf->log(mod, "AMW-20 backpack: no Deposit record of its own to link");
    }
    /* The newer build's Apex rack (weapon_rack_sniper_rifle_duo) holds the longer Apex lower and turned the other way
     * than the Recoilless's rack, so it does not stick out of the hellpod's top: the weapon slots (0, 2) at +0x0C/+0x10/
     * +0x14 (0, 0.15, -0.15) -> (0.05, -0.55, -0.1) and +0x1C 90 -> -90, the backpack slots (1, 3) +0x14 -0.1 -> 0.15. */
    {
        static const struct { uint16_t off; float from, to; } kRack[] = {
            {0x0C, 0.0f, 0.05f}, {0x10, 0.15f, -0.55f}, {0x14, -0.15f, -0.1f}, {0x1C, 90.0f, -90.0f},
            {0x8C, 0.0f, 0.05f}, {0x90, 0.15f, -0.55f}, {0x94, -0.15f, -0.1f}, {0x9C, 90.0f, -90.0f},
            {0x54, -0.1f, 0.15f}, {0xD4, -0.1f, 0.15f}};
        uint32_t stride = 0;
        uintptr_t at = hf->component_record("HellpodRackComponentData", rackRef, &stride);
        int done = 0, set = 0;
        for (unsigned k = 0; at && k < sizeof kRack / sizeof kRack[0]; k++)
        {
            float now = 0;
            if (hf->read(at + kRack[k].off, &now, 4) != 0) continue;
            if (now == kRack[k].to) { set++; continue; }
            if (now == kRack[k].from && hf->write(at + kRack[k].off, &kRack[k].to, 4) == 0) done++;
            else hf->log(mod, "AMW-20 rack +0x%02X holds %.3f, not the Recoilless's %.3f: left alone", kRack[k].off, (double)now, (double)kRack[k].from);
        }
        if (at) hf->log(mod, "AMW-20 rack: Apex position %d value(s) written, %d already set", done, set);
        else hf->log(mod, "AMW-20 rack: no HellpodRack record of its own");
    }
    const HfProjectileWeapon* pw = hf_record(mod, weaponRef, HfProjectileWeapon);
    const HfWeaponMagazine* mag = hf_record(mod, weaponRef, HfWeaponMagazine);
    const HfHellpodRack* r = hf_record(mod, rackRef, HfHellpodRack);
    if (pw) hf->log(mod, "AMW-20: round %u, %.0f rpm, shot event %08x, fire node %08x", pw->projectile, (double)pw->fire_rate[1],
        pw->fire_single_audio_event, pw->fire_node);
    if (mag) hf->log(mod, "AMW-20: magazine %u rounds, %u spare at start, %u most, %u per supply", mag->capacity,
        mag->starting_magazines, mag->max_magazines, mag->magazines_from_supply);
    if (r) hf->log(mod, "AMW-20 rack: slot 0 %016llx, slot 1 %016llx (weapon %016llx, backpack %016llx)",
        (unsigned long long)r->slot0_item, (unsigned long long)r->slot1_item, (unsigned long long)weaponRef, (unsigned long long)backpackRef);
    const HfDeposit* dep = hf_record(mod, backpackRef, HfDeposit);
    if (dep) hf->log(mod, "AMW-20 backpack deposit: capacity %u, start %d, refill %u", dep->capacity, dep->start_amount, dep->refill_amount);
    else hf->log(mod, "AMW-20 backpack: no Deposit record of its own");
}

/* 2.24.0: held until the game has logged in (soa_defer.c) */
typedef void (*SoaEventFn)(HfMod* mod, HfEvent event, void* user);
void soa_defer(SoaEventFn fn, HfMod* mod, HfEvent event, void* user, const char* name);
static void EntitiesHeld(HfMod* mod, HfEvent event, void* user) { soa_defer(Entities, mod, event, user, "AMW-20 Apex"); }

static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* round = (HfProjectileSettings*)hf->projectile_row(roundType);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(damageId);
    if (!round || !d || round->type != roundType || d->id != damageId)
    {
        hf->log(mod, "AMW-20: its round or damage row is not readable");
        return;
    }
    /* The Apex's own damage row (217 in 01.007.200) has nothing else set: no statuses, +0x28 zero. */
    memset((uint8_t*)d + 4, 0, sizeof(HfDamageInfo) - 4);
    d->standard_damage = APEX_DAMAGE;
    d->durable_damage = APEX_DURABLE;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = APEX_AP;
    d->armor_penetration[3] = 0;
    d->demolition = APEX_DEMOLITION;
    d->stagger = APEX_STAGGER;
    d->push_force = APEX_PUSH;
    /* The Apex's own round (277 in 01.007.200), the fields before +0xA4 (the newer build moved the rest): 20 mm (60 before
     * the 29 October 2026 update; the mod menu can set it back), 1500 m/s, 70 g, drag 0.1, gravity 0.35, penetration
     * slowdown 0.1. Its effects are the AMR's, which this copy has. */
    {
        float size = 20.0f;
        memcpy((uint8_t*)round + 0x18, &size, 4);
    }
    round->velocity = APEX_VELOCITY;
    round->mass = APEX_MASS;
    round->drag = 0.1f;
    round->gravity = 0.35f;
    round->penetration_slowdown = 0.1f;
    round->damage = damageId;
    hf->log(mod, "AMW-20 round %u: %.0f m/s, %.0f g, drag %.3f, gravity %.3f, damage %u: %d / %d, AP %u/%u/%u/%u, demolition %u, "
        "stagger %u, push %u", round->type, (double)round->velocity, (double)round->mass, (double)round->drag, (double)round->gravity,
        d->id, d->standard_damage, d->durable_damage, d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2],
        d->armor_penetration[3], d->demolition, d->stagger, d->push_force);
}


/* Team reload: the Autocannon's abilities run it (the Apex's own are new-build only), and they pick the loader's
 * animation: the Autocannon loader state of the Helldiver's state machine (a blend of three aim variants). While an Apex
 * is in the mission, that state plays the Apex's loader clips instead (the mod's data holds the final Apex animation under
 * them), and the Autocannon's come back when the mission ends. The state machine is loaded once; its states keep their
 * clips as resource ids, three u64 in a row. Found by a read-only search (its own thread) at mission start; each write
 * checks the values first. */
/* The Autocannon's two loader states (blends of three aim variants: the full magazine swap, and the crank) and the Apex's
 * two (their clips hold the final Apex animations, from the mod's data). */
static const uint64_t kAc[2][3] = {
    {0xDF02778CE257AFABull, 0xFB8F5249A6D0572Full, 0x2200B937134EE994ull},   /* Autocannon: full swap */
    {0x61BA0A519A127FCDull, 0x727864036757A8FCull, 0x4B751C52EE448042ull}};  /* Autocannon: crank */
static const uint64_t kApex[2][3] = {
    {0x1AACC89D5177FAACull, 0xA49A0CCBF71F0443ull, 0x4428B66D2352CE9Dull},   /* Apex: full swap (3.0 s) */
    {0x9533D7CAE8FD595Eull, 0xB9DE83ED01B99DEAull, 0x6026104D55F293A6ull}};  /* Apex: crank (2.4 s) */
static volatile LONG g_searching, g_apexInMission, g_swapped;
static FILE* g_swapLog;

static void SwapLog(const char* fmt, ...)
{
    if (!g_swapLog) g_swapLog = fopen("C:\\Games\\HellForge\\temp\\apex-extract\\out\\apex-swap.txt", "a");
    if (!g_swapLog) return;
    va_list ap; va_start(ap, fmt); vfprintf(g_swapLog, fmt, ap); va_end(ap);
    fflush(g_swapLog);
}

/* 1 when both states hold `to` afterwards, 0 not found, -1 a state holds something else (left alone) */
static int Swap(int toApex)
{
    int done = 0;
    for (int i = 0; i < 2; i++)
    {
        const uint64_t* from = toApex ? kAc[i] : kApex[i];
        const uint64_t* to = toApex ? kApex[i] : kAc[i];
        uintptr_t at = g_loaderAt[i];
        uint64_t now[3];
        SIZE_T got = 0;
        if (!at || !ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, now, sizeof now, &got) || got != sizeof now) return 0;
        if (memcmp(now, to, sizeof now) == 0) { done++; continue; }
        if (memcmp(now, from, sizeof now) != 0) return -1;
        SIZE_T put = 0;
        if (WriteProcessMemory(GetCurrentProcess(), (LPVOID)at, to, 24, &put) && put == 24) done++;
    }
    return done == 2 ? 1 : 0;
}

static int SearchRegions(uint8_t* buf, size_t bufSize, size_t minSize, size_t maxSize, size_t* scanned)
{
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000, found[2] = {0, 0};
    while (VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress, end = base + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && (mbi.Protect & 0xFF) == PAGE_READWRITE && !(mbi.Protect & PAGE_GUARD) &&
            mbi.RegionSize >= minSize && mbi.RegionSize <= maxSize && !((uintptr_t)buf >= base && (uintptr_t)buf < end))
        {
            found[0] = found[1] = 0;
            for (uintptr_t a = base; a < end; a += bufSize - 24)
            {
                size_t n = end - a < bufSize ? (size_t)(end - a) : bufSize;
                SIZE_T got = 0;
                if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)a, buf, n, &got) || got < 24) break;
                *scanned += got;
                const uint64_t* q = (const uint64_t*)buf;
                for (size_t k = 0; k + 3 <= got / 8; k++)
                    for (int i = 0; i < 2; i++)
                        if (!found[i] && q[k] == kAc[i][0] && q[k + 1] == kAc[i][1] && q[k + 2] == kAc[i][2]) found[i] = a + k * 8;
                if (found[0] && found[1]) break;
                if (n < bufSize) break;
            }
            if (found[0] && found[1]) { g_loaderAt[0] = found[0]; g_loaderAt[1] = found[1]; return 1; }
        }
        if (end <= at) break;
        at = end;
    }
    return 0;
}

static DWORD WINAPI SearchThread(LPVOID delay)
{
    Sleep((DWORD)(uintptr_t)delay);
    static uint8_t buf[1 << 22];
    DWORD t0 = GetTickCount();
    size_t scanned = 0;
    /* the loaded state machine sat in an 11.3 MB block: blocks of about that size first, then the rest */
    int ok = SearchRegions(buf, sizeof buf, 8u << 20, 16u << 20, &scanned) || SearchRegions(buf, sizeof buf, 1u << 20, 1024u << 20, &scanned);
    SwapLog("search: Autocannon loader states %s %p %p (%zu MB read, %lu ms)\n", ok ? "at" : "NOT found",
        (void*)g_loaderAt[0], (void*)g_loaderAt[1], scanned >> 20, GetTickCount() - t0);
    if (ok && g_apexInMission)
    {
        int r = Swap(1);
        if (r == 1) InterlockedExchange(&g_swapped, 1);
        SwapLog("swap (Apex already in the mission): %s\n", r == 1 ? "Apex loader animations" : "FAILED");

    }
    InterlockedExchange(&g_searching, 0);
    return 0;
}

/* Where the Helldiver state machine was found (the Autocannon loader state), for r40_sightliner.c: 0 until then. */
uintptr_t apex_avatar_sm_hint(void) { return g_loaderAt[0]; }

static void StartSearch(DWORD delayMs)
{
    if (InterlockedExchange(&g_searching, 1) != 0) return;
    HANDLE th = CreateThread(NULL, 0, SearchThread, (LPVOID)(uintptr_t)delayMs, 0, NULL);
    if (th) CloseHandle(th); else InterlockedExchange(&g_searching, 0);
}

static void ApexSpawn(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfSpawnEvent* e = (const HfSpawnEvent*)event;
    if (e->resource != weaponRef || g_apexInMission) return;
    InterlockedExchange(&g_apexInMission, 1);
    int r = Swap(1);
    if (r == 1) InterlockedExchange(&g_swapped, 1);
    else if (!g_searching) { g_loaderAt[0] = g_loaderAt[1] = 0; StartSearch(0); }
    SwapLog("Apex spawned: %s\n", r == 1 ? "loader animations now the Apex's" : r == -1 ? "states hold other clips: searching again" : "states not found yet: swaps when found");
    HF_API(mod)->log(mod, "AMW-20 team reload: an Apex is in the mission: loader animations %s", r == 1 ? "now the Apex's" :
        g_searching ? "swap once the states are found" : "unchanged (states not found)");
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)event; (void)user;
    InterlockedExchange(&g_apexInMission, 0);
    if (g_swapped)
    {
        int r = Swap(0);
        InterlockedExchange(&g_swapped, 0);
        SwapLog("mission over: Autocannon loader animations %s\n", r == 1 ? "restored" : "NOT restored");
        HF_API(mod)->log(mod, "AMW-20 team reload: mission over: Autocannon loader animations %s", r == 1 ? "restored" : "NOT restored (changed elsewhere)");
    }
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    if (!g_loaderAt[0] || !g_loaderAt[1]) { StartSearch(0); hf->log(mod, "AMW-20 team reload: looking for the Autocannon loader states (background)"); }
    const HfProjectileWeapon* pw = hf_record(mod, weaponRef, HfProjectileWeapon);
    if (pw) hf->log(mod, "mission: AMW-20 fires round %u at %.0f rpm from node %08x", pw->projectile, (double)pw->fire_rate[1], pw->fire_node);
    int state = hf->load_package(mod, PACKAGE_RR);
    hf->log(mod, "mission: Recoilless package (holds the Apex data) state %d", state);
}

int apex_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 8) return 1;

    ReadSettings(mod);
    HfDamage damage = {sizeof damage};
    damage.base = 228u;   /* the GR-8's direct hit: every field is set at PROJECTILES_READY; a base of its own lets the HellForge editor
                           * find this copy for the Apex page's damage rows (the other weapons' copy the Talon's) */
    damage.name = NAME "apex_damage";
    damageId = hf->add_damage(mod, &damage);
    if (!damageId) return 1;
    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE;
    round.name = NAME "apex_round";
    round.damage = damageId;
    roundType = hf->add_projectile(mod, &round);
    if (!roundType) return 1;

    int s = 0;
    weaponSet[s++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(roundType)};
    weaponSet[s++] = (HfSet){HF_FIELD_AT(ProjectileWeapon, fire_rate, 1), HF_F32(APEX_RPM)};
    if (!g_amrSound) weaponSet[s++] = (HfSet){HF_FIELD(ProjectileWeapon, fire_single_audio_event), HF_U32(APEX_FIRE_EVENT)};
    weaponSet[s] = (HfSet){0};

    weaponRef = hf->register_entity(mod, &weapon);
    backpackRef = weaponRef ? hf->register_entity(mod, &backpack) : 0;
    if (!weaponRef || !backpackRef) return 1;
    rackSet[0] = (HfSet){HF_FIELD(HellpodRack, slot0_item), HF_U64(weaponRef)};
    rackSet[1] = (HfSet){HF_FIELD(HellpodRack, slot1_item), HF_U64(backpackRef)};
    rackSet[2] = (HfSet){0};
    rackRef = hf->register_entity(mod, &rack);
    if (!rackRef) return 1;

    static uint64_t payload[2];
    payload[0] = rackRef;
    payload[1] = SUPPORT_HELLPOD;
    static HfEditorEntity editor[4];
    editor[0] = (HfEditorEntity){weaponRef, HF_ENTITY_GR8_RECOILLESS_RIFLE};
    editor[1] = (HfEditorEntity){backpackRef, HF_ENTITY_RECOILLESS_RIFLE_BACKPACK};
    editor[2] = (HfEditorEntity){rackRef, RR_RACK};
    editor[3] = (HfEditorEntity){0};
    HfStratagem st = {sizeof st};
    st.base = HF_STRATAGEM_GR8_RECOILLESS_RIFLE;
    st.name = NAME "apex";
    st.title = "Apex";
    st.description = kDescription;
    st.code = APEX_CODE;
    st.payload = payload;
    st.payload_count = 2;
    st.package = PACKAGE_RR;
    /* the live Apex's traits since the 29 October 2026 update (0x900B): Anti-Tank in place of Armor Piercing */
    st.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK | HF_TRAIT_ANTI_TANK | HF_TRAIT_TRAIT_15;
    st.editor_entities = editor;
    st.category = HF_CATEGORY_SUPPLY;
    st.editor_like = APEX_EDITOR_PAGE;   /* the GR-8's page with the Apex round's size (src/editor_pages.h) */
    st.icon = NAME "icon";   /* the editor's icon (icons/apex.png, hellforge-data.json); in game the Steam icon below */
    stratagemType = hf->add_stratagem(mod, &st);
    if (!stratagemType) return 1;

    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesHeld, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, ApexSpawn, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    hf->log(mod, "AMW-20 Apex " APEX_VERSION ": stratagem %u, round %u, damage %u, weapon %016llx", stratagemType, roundType,
        damageId, (unsigned long long)weaponRef);
    return 0;
}

/* for the Universal Mod Menu page (soa_menu.c) */
uint64_t apex_entity(void) { return weaponRef; }
/* the Apex's own Backblast records (HellForge's copies of the unmapped table), for apex_kd.c */
int apex_backblast_records(HfMod* mod, uintptr_t* out, int max)
{
    uintptr_t at[MAX_COPIES];
    uint32_t stride = 0;
    int n = weaponRef ? UnmappedRecords(mod, "BackblastComponentData", weaponRef, at, &stride) : 0;
    if (n > max) n = max;
    for (int i = 0; i < n; i++) out[i] = at[i];
    return n;
}
uint32_t apex_damage(void) { return damageId; }
uint32_t apex_round(void) { return roundType; }
