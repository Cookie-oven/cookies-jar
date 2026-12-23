/* P-44 Mist (HellForge SDK 8+): the Scope of Authority warbond's machine pistol, back-ported. PERSONAL USE: its model
 * (machine_pistol_bull), magazine, gun state machine and animations, muzzle flash and textures are read from your Steam
 * install (hellforge-data.json, into the P-19 Redeemer's archive so they load with it). This build's Helldiver state
 * machine already has its reload states (reload_machine_pistol_bull...); their clips are drafts here, so the Steam
 * build's go in too (archive 18235e0c9ec0e636).
 *
 *   weapon  an arsenal weapon (add_weapon) copied from the P-19 Redeemer. Its own records take the Mist's values from the
 *           newer build (mist_patches.h): 400 rpm, recoil, spread, sway, ergonomics, fire modes, 25-round magazine
 *           (5 spare), its magazine unit and visible rounds, attachments, muzzle flash, its Helldiver reload and fire
 *           events (fire_pdw). Its Equipment record (grip 70: held like an SMG, hold nodes) is made its own by hand.
 *           Its reload and firing abilities and its sounds stay the Redeemer's (the Mist's own are newer than this
 *           build).
 *   round   the Mist's (167 in 01.007.200): 9 mm, 375 m/s, 7 g, drag 1.2; damage 110 / 18, AP 2/2/2/0 (light),
 *           demolition 10, stagger 10, push 4.
 *
 * Its Helldiver reload: the Mist's own events for all four reload types (src/mist_route.c keeps the game from swapping
 * in the Redeemer's), the Steam build's Helldiver and gun clips as they are, and its gun state machine's stock held
 * extended in every state (the closed-stock state plays the open clip), as in the P-44 Mist 0.1.12 share.
 *
 * p44-mist.ini: reload = redeemer plays the Redeemer's Helldiver reload instead of the Mist's own. */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */
#include "hellforge_components.h"   /* 2.21.0: HfWeaponCustomization for HF_FIELD_AT */
#include "mist_patches.h"

#define MI_UNIT "content/fac_helldivers/equipment/sidearm_weapons/machine_pistol_bull/machine_pistol_bull"
#define MI_NAME "giblett/p44_mist/"

static uint32_t g_weapon, g_round, g_damage;
static HfMod* g_mistMod;
static int g_redeemerReload, g_oneHanded = 1, g_smgGrip = 1;   /* p44-mist.ini grip = pistol: the Redeemer's grip type 1 (default: the Mist's own, 70) */
static uint32_t g_reloadAbility = 0xAEAu;   /* p44-mist.ini reload_ability (default redeemer) */
static uint64_t g_entity;

/* The Redeemer's reload ability (the one this build has) picks the one-handed reloads (WeaponReload entries of kind 2 and
 * 4) for the Mist where its own ability takes the two-handed ones: the one-handed clips fold the stock and swap the
 * magazine out of sight. Its one-handed entries name the two-handed reloads instead (gun and Helldiver events), unless
 * p44-mist.ini says onehand = mist. */
static const struct { uint16_t off; uint32_t expect, value; } kTwoHanded[] = {
    {0x024, 0xA08D6F37u, 0xF19FFE15u}, {0x028, 0xB1690F45u, 0x8A3C370Au},   /* reload_onehand -> reload */
    {0x030, 0x5584BAE9u, 0x67C31A4Bu}, {0x034, 0x84120D8Au, 0x3E362F85u},   /* reload_onehand_fast -> reload_fast */
};

static void TwoHanded(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    uintptr_t at = g_entity ? hf->component_record("WeaponReloadComponentData", g_entity, &stride) : 0;
    if (!at || stride < 0x38) return;
    int written = 0;
    for (unsigned k = 0; k < sizeof kTwoHanded / sizeof kTwoHanded[0]; k++)
    {
        uint32_t now = 0;
        if (hf->read(at + kTwoHanded[k].off, &now, 4) != 0) continue;
        if (now == kTwoHanded[k].expect && hf->write(at + kTwoHanded[k].off, &kTwoHanded[k].value, 4) == 0) written++;
        else if (now != kTwoHanded[k].value) hf->log(mod, "P-44 WeaponReload +0x%03X holds %08x: left alone", kTwoHanded[k].off, now);
    }
    hf->log(mod, "P-44 reload: the one-handed reloads play the two-handed ones (%d word(s) written)", written);
}

/* Components the SDK cannot give an arsenal weapon a record of its own in (Equipment: grip, hold nodes; Wieldable).
 * HellForge's copies of them (made for the mods' own_all entities: room for new records after every vanilla one) are
 * found by their shape, the Redeemer's record is copied into a free record after the vanilla ones, the Mist's index row
 * is pointed at it, and the newer build's Mist values go into it. */
typedef struct { uint16_t off; uint32_t expect, value; } Word;
typedef struct { const char* name; uint32_t type, slots, records, stride; const Word* words; unsigned count; } Table;
static const Word kEquipment[] = {
    {0x048, 0x3B2B263Eu, 0x22CBDD20u}, {0x050, 0x87EDE8B4u, 0x638D0A96u}, {0x058, 0x1DFABEC7u, 0x9718B751u},   /* hold nodes */
    {0x060, 0x3E800000u, 0x3F000000u},
    {0x070, 0xDA4412E3u, 0x05C2AB71u}, {0x078, 0x69AFD8B1u, 0xA73CC603u},                                     /* hold poses (the SMGs') */
    {0x0C0, 0x00000001u, 0x00000046u},                                                                       /* grip type 70 */
};
static const Word kWieldable[] = {{0x00C, 0xAC966009u, 0x6693EE9Du}};
/* Its icon (HUD, armory, loadout): the Mist's own (material + texture 7664b991f7d9fc22, in the UI archives 033f / 07f1) */
static const Word kEncyclopedia[] = {{0x030, 0x11CEE04Cu, 0xF7D9FC22u}, {0x034, 0xC095C3F0u, 0x7664B991u}};
static const Table kTables[] = {
    {"Equipment", 0x5357A825u, 688, 345, 232, kEquipment, sizeof kEquipment / sizeof kEquipment[0]},
    {"Wieldable", 0x3BF780F6u, 1010, 505, 32, kWieldable, sizeof kWieldable / sizeof kWieldable[0]},
    {"Encyclopedia", 0x8A40FE2Fu, 1330, 665, 56, kEncyclopedia, sizeof kEncyclopedia / sizeof kEncyclopedia[0]},
};

static int FindRowAt(const HfApi* hf, uintptr_t index, uint32_t slots, uint64_t entity, uint32_t* record, uintptr_t* rowAt)
{
    uint32_t slot = (uint32_t)(entity % slots);
    for (uint32_t n = 0; n < slots; n++)
    {
        uint8_t row[16];
        uint64_t key;
        if (hf->read(index + (uintptr_t)slot * 16, row, 16) != 0) return 0;
        memcpy(&key, row, 8);
        if (key == entity) { memcpy(record, row + 8, 4); *rowAt = index + (uintptr_t)slot * 16; return 1; }
        if (key == 0) return 0;
        slot = slot + 1 == slots ? 0 : slot + 1;
    }
    return 0;
}

static void OwnTable(HfMod* mod, const Table* t)
{
    const HfApi* hf = HF_API(mod);
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000;
    int copies = 0, made = 0;
    while (VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress;
        size_t region = mbi.RegionSize;
        uint32_t h[6];
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE && mbi.AllocationBase == mbi.BaseAddress &&
            region >= 32 + (size_t)t->slots * 16 + (size_t)t->records * t->stride && hf->read(base, h, sizeof h) == 0 &&
            h[1] == t->type && memcmp(&h[2], "LDLD", 4) == 0 && h[3] == 1 && h[4] == t->type)
        {
            copies++;
            uintptr_t index = base + 32, records = index + (uintptr_t)t->slots * 16;
            uint32_t bytes = h[5], mine = 0, baseRecord = 0;
            uintptr_t row = 0, baseRow = 0;
            uint32_t first = (bytes - t->slots * 16u + t->stride - 1) / t->stride;
            if (FindRowAt(hf, index, t->slots, g_entity, &mine, &row) && FindRowAt(hf, index, t->slots, HF_ENTITY_P19_REDEEMER, &baseRecord, &baseRow))
            {
                if (mine < first)
                {
                    uint8_t rec[1104], zero[1104] = {0}, probe[1104];
                    uint32_t free = 0;
                    for (uint32_t r = first; (size_t)(r + 1) * t->stride + (records - base) <= region; r++)
                        if (hf->read(records + (uintptr_t)r * t->stride, probe, t->stride) == 0 && memcmp(probe, zero, t->stride) == 0) { free = r; break; }
                    if (free && hf->read(records + (uintptr_t)baseRecord * t->stride, rec, t->stride) == 0 &&
                        hf->write(records + (uintptr_t)free * t->stride, rec, t->stride) == 0 && hf->write(row + 8, &free, 4) == 0)
                    {
                        hf->log(mod, "P-44 %s copy %d: its own record %u (a copy of the Redeemer's %u)", t->name, copies, free, baseRecord);
                        mine = free;
                    }
                    else { hf->log(mod, "P-44 %s copy %d: no free record: it keeps the Redeemer's", t->name, copies); mine = 0; }
                }
                if (mine >= first)
                {
                    int written = 0;
                    made++;
                    for (unsigned k = 0; k < t->count; k++)
                    {
                        uint32_t now = 0;
                        if (!g_smgGrip && t->words == kEquipment && t->words[k].off == 0x0C0) continue;
                        uintptr_t w = records + (uintptr_t)mine * t->stride + t->words[k].off;
                        if (hf->read(w, &now, 4) != 0) continue;
                        if (now == t->words[k].expect && hf->write(w, &t->words[k].value, 4) == 0) written++;
                        else if (now != t->words[k].value) hf->log(mod, "P-44 %s +0x%03X holds %08x, not the Redeemer's: left alone", t->name, t->words[k].off, now);
                    }
                    hf->log(mod, "P-44 %s copy %d: %d Mist value(s) written", t->name, copies, written);
                }
            }
        }
        uintptr_t next = base + region;
        if (next <= at) break;
        at = next;
    }
    if (!copies) hf->log(mod, "P-44: no HellForge copy of the %s table: it keeps the Redeemer's", t->name);
    else hf->log(mod, "P-44 %s: its own record in %d of %d table copies", t->name, made, copies);
}

/* WeaponCustomization: the SDK gives the Mist a record of its own (component_record), but this build keeps more copies of
 * the table, and the one that spawns attachments may still point the Mist at the Redeemer's record (its flashlight). In
 * every copy the Mist's row gets a record holding exactly the Mist's (already patched) values. */
#define WC_TYPE 0xEBA8F3D0u
#define WC_SLOTS 382u
#define WC_RECORDS 192u
#define WC_STRIDE 4872u
static void OwnCustomization(HfMod* mod, uintptr_t ours)
{
    const HfApi* hf = HF_API(mod);
    static uint8_t want[WC_STRIDE], probe[WC_STRIDE], zero[WC_STRIDE];
    if (!ours || hf->read(ours, want, WC_STRIDE) != 0) { hf->log(mod, "P-44 attachments: its record is not readable"); return; }
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000;
    int copies = 0;
    while (VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress;
        size_t region = mbi.RegionSize;
        uint32_t h[6];
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE && mbi.AllocationBase == mbi.BaseAddress &&
            region >= 32 + (size_t)WC_SLOTS * 16 + (size_t)WC_RECORDS * WC_STRIDE && hf->read(base, h, sizeof h) == 0 &&
            h[1] == WC_TYPE && memcmp(&h[2], "LDLD", 4) == 0 && h[3] == 1 && h[4] == WC_TYPE)
        {
            copies++;
            uintptr_t index = base + 32, records = index + (uintptr_t)WC_SLOTS * 16, row = 0, baseRow = 0;
            uint32_t mine = 0, red = 0, first = (h[5] - WC_SLOTS * 16u + WC_STRIDE - 1) / WC_STRIDE;
            if (!FindRowAt(hf, index, WC_SLOTS, g_entity, &mine, &row))
            {
                hf->log(mod, "P-44 attachments copy %d: no row for the Mist", copies);
            }
            else
            {
                FindRowAt(hf, index, WC_SLOTS, HF_ENTITY_P19_REDEEMER, &red, &baseRow);
                uintptr_t rec = records + (uintptr_t)mine * WC_STRIDE;
                if (rec == ours) hf->log(mod, "P-44 attachments copy %d: the Mist's own record (%u)", copies, mine);
                else
                {
                    if (mine == red || mine < first)
                    {
                        uint32_t free = 0;
                        for (uint32_t r = first; (size_t)(r + 1) * WC_STRIDE + (records - base) <= region; r++)
                            if (hf->read(records + (uintptr_t)r * WC_STRIDE, probe, WC_STRIDE) == 0 && memcmp(probe, zero, WC_STRIDE) == 0) { free = r; break; }
                        if (!free || hf->write(row + 8, &free, 4) != 0)
                        {
                            hf->log(mod, "P-44 attachments copy %d: shares record %u (the Redeemer's %u), no free record", copies, mine, red);
                            goto next;
                        }
                        hf->log(mod, "P-44 attachments copy %d: shared record %u (the Redeemer's %u), now its own %u", copies, mine, red, free);
                        mine = free;
                        rec = records + (uintptr_t)mine * WC_STRIDE;
                    }
                    if (hf->write(rec, want, WC_STRIDE) == 0)
                        hf->log(mod, "P-44 attachments copy %d: record %u holds the Mist's values (no flashlight)", copies, mine);
                }
            }
        }
    next:;
        uintptr_t nx = base + region;
        if (nx <= at) break;
        at = nx;
    }
    hf->log(mod, "P-44 attachments: %d customization table copies", copies);
}

static void OwnEquipment(HfMod* mod)
{
    for (unsigned i = 0; i < sizeof kTables / sizeof kTables[0]; i++) OwnTable(mod, &kTables[i]);
}

#define AP_TRAIT_LIGHT 300892437u
int soa_set_ap_label(HfMod* mod, uint32_t loadoutId, uint32_t trait, const char* who);
static void SetApTrait(HfMod* mod) { soa_set_ap_label(mod, g_weapon, AP_TRAIT_LIGHT, "P-44"); }

/* The flashlight. The game keeps a table of every weapon's default attachments by loadout id, built from the Redeemer
 * for the Mist (found by 1.7.8's scan): {loadout id, 1, 0, 0} then three lists of ten attachments, one per slot
 * (underbarrel, optics, paint, muzzle, magazine, ammunition...). The Mist's lists name the Redeemer's flashlight as the
 * underbarrel: it is cleared in all three. Only an entry that starts with exactly {Mist's loadout id, 1, 0, 0, flashlight,
 * optics} is touched (1.7.7 wrote to a loose match on a stack and crashed the game). */
/* 2.19.8: its optic. The live data gives the Mist the PISTOL REFLEX SIGHT (469f34d9) as its default, but the Mist's model has
 * no attach_optic node: the live game then leaves the sight off and aims down the Mist's own sights (its "sight" node),
 * while this build hangs the reflex sight from the gun's root and puts the aiming camera in it, low and right against
 * the gun. Its default is No Optics (7766da38, the other pistols' default) and the armory leaves the reflex sight out
 * of its list (mist_list, called from the armory hook in r40_sightliner.c). */
#define MI_NO_OPTICS 0x7766DA38u
#define MI_PISTOL_REFLEX 0x469F34D9u
void mist_list(uint32_t id, uintptr_t* rows, uint32_t* count)
{
    if (!g_weapon || id != g_weapon || !rows || !count || !g_mistMod) return;
    const HfApi* hf = HF_API(g_mistMod);
    uintptr_t p = 0;
    uint32_t n = 0, item = 0, none = 0, kept = 0;
    uint8_t row[88];
    if (hf->read((uintptr_t)rows, &p, 8) != 0 || hf->read((uintptr_t)count, &n, 4) != 0 || !p || n > 512) return;
    for (uint32_t i = 0; i < n; i++)
        if (hf->read(p + (uintptr_t)i * 88 + 8, &item, 4) == 0 && item == MI_NO_OPTICS) none = 1;
    if (!none) return;   /* keep the reflex sight when "No Optics" is not offered (the menu needs a choice in the slot) */
    for (uint32_t i = 0; i < n; i++)
    {
        if (hf->read(p + (uintptr_t)i * 88, row, sizeof row) != 0) return;
        memcpy(&item, row + 8, 4);
        if (item == MI_PISTOL_REFLEX) continue;
        if (kept != i && hf->write(p + (uintptr_t)kept * 88, row, sizeof row) != 0) return;
        kept++;
    }
    static volatile LONG logged;
    if (kept != n && hf->write((uintptr_t)count, &kept, 4) == 0 && InterlockedIncrement(&logged) <= 3)
        hf->log(g_mistMod, "P-44 attachments: the pistol reflex sight left out of the armory's list (the Mist has no optic mount)");
}

static int FlashScan(HfMod* mod, const char* when)
{
    const HfApi* hf = HF_API(mod);
    static uint8_t buf[(1 << 20) + 256];
    static const uint32_t want[6] = {0x027DEC44u, 1u, 0u, 0u, 0x2F7B4497u, 0x469F34D9u};   /* in the DLL image, not scanned */
    HANDLE self = GetCurrentProcess();
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000;
    int found = 0, cleared = 0;
    uintptr_t stack = (uintptr_t)&mbi;
    DWORD t0 = GetTickCount();
    while (VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress, end = base + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE && mbi.RegionSize <= ((size_t)1 << 30))
            for (uintptr_t p = base; p < end; p += (1 << 20))
            {
                SIZE_T n = end - p > (1 << 20) + 256 ? (1 << 20) + 256 : end - p, got = 0;
                if (!ReadProcessMemory(self, (LPCVOID)p, buf, n, &got) || got < 136) continue;
                SIZE_T lim = got < (1 << 20) ? got : (1 << 20);
                for (SIZE_T i = 0; i + 136 <= got && i < lim; i += 4)
                {
                    if (memcmp(buf + i, want, sizeof want) != 0) continue;
                    found++;
                    uintptr_t e = p + i;
                    if (e > stack - ((uintptr_t)1 << 21) && e < stack + ((uintptr_t)1 << 21)) continue;   /* this thread's own stack */
                    for (int list = 0; list < 3; list++)
                    {
                        /* 2.27.12: the flashlight is taken out of the list and the attachments after it move up, so the
                         * list stays packed with its zeros at the end, as the game's own lists are. Up to 2.27.11 it was
                         * overwritten with 0 in place, leaving a list that starts with "attachment 0": on HellForge 0.4
                         * (the only one where this entry still names the flashlight) the game crashed loading a mission
                         * with the Mist equipped (helldivers2.exe+0x54bf8e reading 0x8) */
                        uintptr_t slot = e + 16 + 40u * (uint32_t)list;
                        uint32_t items[10], packed[10] = {0};
                        if (hf->read(slot, items, sizeof items) != 0) continue;
                        int k = 0, took = 0;
                        for (int j = 0; j < 10; j++)
                        {
                            uint32_t v = items[j];
                            if (v == 0x2F7B4497u) { took = 1; continue; }   /* the Redeemer's flashlight */
                            if (v == 0x469F34D9u) v = MI_NO_OPTICS;          /* 2.19.8: its optic: none (its own sights) */
                            if (v) packed[k++] = v;
                        }
                        if (memcmp(items, packed, sizeof packed) != 0 && hf->write(slot, packed, sizeof packed) == 0) cleared += took;
                    }
                    hf->log(mod, "P-44 flashlight (%s): the Mist's default attachments at %p: underbarrel cleared", when, (void*)e);
                }
            }
        if (end <= at) break;
        at = end;
    }
    hf->log(mod, "P-44 flashlight (%s): %d default-attachment entr%s for the Mist, %d flashlight slot(s) cleared (%lu ms)", when, found,
        found == 1 ? "y" : "ies", cleared, (unsigned long)(GetTickCount() - t0));
    return cleared;
}

static HfMod* g_flashMod;
static DWORD WINAPI FlashLater(LPVOID unused)
{
    (void)unused;
    Sleep(15000);
    FlashScan(g_flashMod, "15 s later");
    Sleep(45000);
    FlashScan(g_flashMod, "1 min later");
    return 0;
}

int mist_route_init(const HfApi* hf, HfMod* mod);

static void MiEntities(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    g_entity = hf->weapon_entity(g_weapon);
    int written = 0, already = 0, skipped = 0;
    const char* lastMissing = NULL;
    for (int i = 0; kMiPatches[i].component; i++)
    {
        const MiPatch* p = &kMiPatches[i];
        uint32_t stride = 0, now = 0;
        if (g_redeemerReload && strcmp(p->component, "WeaponReloadComponentData") == 0 && p->offset < 0x38) continue;
        uintptr_t at = g_entity ? hf->component_record(p->component, g_entity, &stride) : 0;
        if (!at || p->offset + 4u > stride)
        {
            if (lastMissing != p->component) hf->log(mod, "P-44: no %s record of its own: its Mist values are not applied", p->component);
            lastMissing = p->component;
            skipped++;
            continue;
        }
        if (hf->read(at + p->offset, &now, 4) != 0) { skipped++; continue; }
        if (now == p->value) { already++; continue; }
        if (now != p->expect)
        {
            hf->log(mod, "P-44 %s +0x%03X: holds %08x, not the Redeemer's %08x: left alone", p->component, p->offset, now, p->expect);
            skipped++;
            continue;
        }
        if (hf->write(at + p->offset, &p->value, 4) == 0) written++;
        else skipped++;
    }
    if (!g_redeemerReload && !g_oneHanded) TwoHanded(mod);
    if (!g_redeemerReload) mist_route_init(hf, mod);   /* game.dll is loaded by now (not yet at mist_init) */
    {   /* the reload ability: the Mist's own (new 0xAF8) is newer than this build. The Redeemer's (0xAEA) holds the new
         * magazine a hand's width beside the Helldiver's hand; the PDW's (0xAC2, the Mist fires its fire_pdw) and the
         * P-11 Cricket's (0xAF2, a pistol held like an SMG, as the Mist) are tried instead */
        uint32_t stride = 0, now = 0;
        uintptr_t r = g_entity ? hf->component_record("WeaponReloadComponentData", g_entity, &stride) : 0;
        if (r && hf->read(r + 4, &now, 4) == 0 && now == 0xAEAu && g_reloadAbility != now && hf->write(r + 4, &g_reloadAbility, 4) == 0)
            hf->log(mod, "P-44 reload ability: %03X (was the Redeemer's AEA)", g_reloadAbility);
        else hf->log(mod, "P-44 reload ability: %03X", now);
    }
    {   /* add_weapon drops the default ammunition (slot 6) and closes the gap, so the Redeemer's slot-2 default moved to
         * +0x10; the Mist's own list puts it at +0x08: the moved copy goes */
        uint32_t stride = 0, pair[2], zero[2] = {0, 0};
        uintptr_t c = g_entity ? hf->component_record("WeaponCustomizationComponentData", g_entity, &stride) : 0;
        if (c && hf->read(c + 0x10, pair, 8) == 0 && pair[0] == 2u && pair[1] == 0x469F34D9u && hf->write(c + 0x10, zero, 8) == 0)
            hf->log(mod, "P-44 attachments: the duplicate default (slot 2) removed");
        /* The Mist's list starts with an empty underbarrel default (slot 1, no attachment): this build reads that as the
         * Redeemer's flashlight, which then hangs off the grip. The underbarrel entry goes and the optics default moves
         * up: the list is optics only (the Mist has no underbarrel slot). */
        uint32_t list[4], want[4] = {2u, MI_NO_OPTICS, 0, 0};
        if (c && hf->read(c, list, sizeof list) == 0)
        {
            if ((list[0] == 1u || (list[0] == 2u && list[1] == 0x469F34D9u)) && hf->write(c, want, sizeof want) == 0)
                hf->log(mod, "P-44 attachments: the underbarrel default removed (no flashlight)");
            else hf->log(mod, "P-44 attachments: defaults %u:%08x %u:%08x, left alone", list[0], list[1], list[2], list[3]);
        }
        uint64_t under = 0;
        if (c && stride >= 0xC8 && hf->read(c + 0xC0, &under, 8) == 0 && under)
        {
            uint64_t none = 0;
            if (hf->write(c + 0xC0, &none, 8) == 0) hf->log(mod, "P-44 attachments: underbarrel entity %016llx removed", (unsigned long long)under);
        }
        if (stride == WC_STRIDE) OwnCustomization(mod, c);
        else hf->log(mod, "P-44 attachments: record size %u, not %u: other table copies left alone", stride, WC_STRIDE);
    }
    OwnEquipment(mod);
    SetApTrait(mod);
    FlashScan(mod, "data loaded");
    g_flashMod = mod;
    /* the later whole-memory scans (15 s, 1 min) found nothing in every session and one ran when the game crashed (1.9.3), so they are off */
    (void)FlashLater;
    hf->log(mod, "P-44 Mist (entity %016llx): %d words written, %d already set, %d skipped", (unsigned long long)g_entity, written, already, skipped);
    {   /* 2.27.10: what the editor's copy of the Redeemer's page reads (ProjectileWeapon +0, the round each fires; soa_editor.c's
         * template names the Redeemer's 291) */
        uint32_t st = 0, red = 0, mine = 0;
        uintptr_t r = hf->component_record("ProjectileWeaponComponentData", HF_ENTITY_P19_REDEEMER, &st);
        uintptr_t m = g_entity ? hf->component_record("ProjectileWeaponComponentData", g_entity, &st) : 0;
        if (r) hf->read(r, &red, 4);
        if (m) hf->read(m, &mine, 4);
        hf->log(mod, "P-44 editor: the Redeemer's ProjectileWeapon names round %u, the Mist's %u", red, mine);
    }
}

/* 2.24.0: held until the game has logged in (soa_defer.c) */
typedef void (*SoaEventFn)(HfMod* mod, HfEvent event, void* user);
void soa_defer(SoaEventFn fn, HfMod* mod, HfEvent event, void* user, const char* name);
static void MiEntitiesHeld(HfMod* mod, HfEvent event, void* user) { soa_defer(MiEntities, mod, event, user, "P-44 Mist"); }

static void MiRows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* round = (HfProjectileSettings*)hf->projectile_row(g_round);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (!round || !d || round->type != g_round || d->id != g_damage) { hf->log(mod, "P-44: its round or damage row is not readable"); return; }
    memset((uint8_t*)d + 4, 0, sizeof(HfDamageInfo) - 4);
    d->standard_damage = 110;
    d->durable_damage = 18;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = 2;
    d->armor_penetration[3] = 0;
    d->demolition = 10;
    d->stagger = 10;
    d->push_force = 4;
    float size = 9.0f;
    memcpy((uint8_t*)round + 0x18, &size, 4);
    round->velocity = 375.0f;
    round->mass = 7.0f;
    round->drag = 1.2f;
    round->gravity = 1.0f;
    round->damage = g_damage;
    hf->log(mod, "P-44 round %u: %.0f m/s, %.0f g, drag %.2f, damage %u: %d / %d, AP %u/%u/%u/%u", round->type, (double)round->velocity,
        (double)round->mass, (double)round->drag, d->id, d->standard_damage, d->durable_damage, d->armor_penetration[0],
        d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3]);
}


int mist_init(const HfApi* hf, HfMod* mod)
{
    g_mistMod = mod;
    {
        char path[MAX_PATH], line[256];
        snprintf(path, sizeof path, "%s\\p44-mist.ini", hf->mod_folder(mod));
        FILE* f = fopen(path, "r");
        while (f && fgets(line, sizeof line, f))
            if (strncmp(line, "reload_ability", 14) == 0 && strchr(line, '='))
            {
                const char* v = strchr(line, '=');
                g_reloadAbility = strstr(v, "redeemer") ? 0xAEAu : strstr(v, "cricket") ? 0xAF2u : strstr(v, "pdw") ? 0xAC2u :
                    strstr(v, "helghast") ? 0xAC7u : strstr(v, "nacho_pistol") ? 0xAF7u : strstr(v, "shark") ? 0xAFAu :
                    strstr(v, "magnum") ? 0xAF1u : strstr(v, "nacho_smg") ? 0xAC9u : 0xAEAu;
            }

            else if (strncmp(line, "reload", 6) == 0 && strchr(line, '=') && strstr(strchr(line, '='), "redeemer")) g_redeemerReload = 1;
            else if (strncmp(line, "grip", 4) == 0 && strchr(line, '=') && strstr(strchr(line, '='), "pistol")) g_smgGrip = 0;
            else if (strncmp(line, "onehand", 7) == 0 && strchr(line, '=')) g_oneHanded = strstr(strchr(line, '='), "twohand") == NULL;
        if (f) fclose(f);
        hf->log(mod, "P-44: reload = %s, onehand = %s, reload_ability = %03X, grip = %s", g_redeemerReload ? "redeemer" : "mist", g_oneHanded ? "mist" : "twohand", g_reloadAbility, g_smgGrip ? "smg (70)" : "pistol (1)");
    }
    HfDamage damage = {sizeof damage};
    damage.base = HF_DAMAGE_LAS58_TALON;   /* overwritten at PROJECTILES_READY */
    damage.name = MI_NAME "damage";
    g_damage = hf->add_damage(mod, &damage);
    if (!g_damage) return 1;
    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_SMG37_DEFENDER;
    round.name = MI_NAME "round";
    round.damage = g_damage;
    g_round = hf->add_projectile(mod, &round);
    if (!g_round) return 1;
    static const char* const own[] = {"ProjectileWeaponComponentData", "WeaponDataComponentData", "WeaponMagazineComponentData",
        "WeaponReloadComponentData", "WeaponCustomizationComponentData", NULL};
    HfWeapon w = {sizeof w};
    w.base = HF_ITEM_P19_REDEEMER;
    w.unit = MI_UNIT;
    w.designation = "P-44";
    w.name = "Mist";
    w.description = "A one-handed machine pistol built for compact carry, with selectable automatic fire.";
    w.own_components = own;
    /* 2.27.7: a record of its own in every component of its base (HellForge 2026-10-31; older ones ignore it), so the
     * HellForge editor gives it every field of its base's page (2.27.6: only the records it owned, 18 fields for the Mist:
     * players could not change its magazine and the rest); the values below still go into the same own records */
    w.own_all = 1;
    w.projectile = g_round;
    g_weapon = hf->add_weapon(mod, &w);
    if (!g_weapon) return 1;
    /* Its default attachments, as the game data loads (the armory reads them before HF_EVENT_ENTITIES_READY, so the
     * Redeemer's flashlight was cached for it): only the optics default; no underbarrel, magazine or ammunition one. */
    if (hf->size > offsetof(HfApi, set_field) && hf->set_field)
    {
        /* 2.21.0: the nightly names WeaponCustomization's fields (HfWeaponCustomization, hellforge_components.h): its
         * defaults are {slot, item} u32 pairs, so they are set one u32 at a time, as the layout says. Up to 2.20.0 these
         * were 8-byte writes HellForge had no mapping for (all 5 refused), and only MiEntities' later fix applied, after
         * the armory had read the Redeemer's flashlight for the Mist. An older HellForge still refuses these; MiEntities
         * stays as the fallback. Pairs: optics (2) none; nothing else (10 u32s, 0x00..0x27, as before). */
        static const uint32_t kDefaults[10] = {2u, (uint32_t)MI_NO_OPTICS, 0, 0, 0, 0, 0, 0, 0, 0};
        int refused = 0;
        for (unsigned k = 0; k < sizeof kDefaults / sizeof kDefaults[0]; k++)
        {
#ifdef HfWeaponCustomization_INFO
            HfField f = HF_FIELD_AT(WeaponCustomization, defaults, k);
#else       /* an SDK before the named fields: the same u32 places, which that HellForge refuses (MiEntities fixes it later) */
            HfField f = {"WeaponCustomizationComponentData", 25480438u, (uint16_t)(k * 4u), 4, HF_TYPE_U32, __LINE__};
#endif
            HfValue v = HF_U32(kDefaults[k]);
            refused += hf->set_field(mod, 0x027DEC442CC26A90ull, &f, &v) != 0;
        }
        hf->log(mod, "P-44 attachments: default list queued for the data load (%d of 10 refused%s)", refused,
            refused ? ": this HellForge has no named WeaponCustomization fields; fixed once the data loads" : "");
    }
    hf->on(mod, HF_EVENT_ENTITIES_READY, MiEntitiesHeld, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, MiRows, NULL);
    hf->log(mod, "P-44 Mist: weapon %08x, round %u, damage %u", g_weapon, g_round, g_damage);
    return 0;
}

/* for the Universal Mod Menu page (soa_menu.c) */
uint64_t mist_entity(void) { return g_entity; }
uint32_t mist_damage(void) { return g_damage; }
uint32_t mist_round(void) { return g_round; }
