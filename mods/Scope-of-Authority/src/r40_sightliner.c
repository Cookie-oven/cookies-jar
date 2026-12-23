/* R-40 Sightliner (HellForge SDK 8+): the Scope of Authority warbond's bolt-action marksman rifle, back-ported. PERSONAL
 * USE: its model (bolt_action_rifle_simo), animations, muzzle flash and textures are read from your Steam install
 * (hellforge-data.json). Its gun state machine is in data/2404fa21fe49c32d.patch_0, made from your own Steam files: its
 * bolt-cycle state listens for the Constitution's cycle event (0x8D683C88, which the Constitution's firing ability sends)
 * instead of its own ability's (0x3913818D, newer than this build). The Helldiver plays the
 * Sightliner's own 1.5 s bolt pull while it is held (the switch below; data/18235e0c9ec0e636.patch_0 carries the Steam
 * build's three clips), matching the gun's own 1.5 s bolt cycle. Its Helldiver reloads are its
 * own (0xDD495E5E, 0x2918422D: this build's avatar state machine already has their states, with older drafts of their
 * four clips; data/18235e0c9ec0e636.patch_0 carries the Steam build's). The reload sound stays the R-63CS's.
 *
 *   weapon  an arsenal weapon (add_weapon) copied from the R-63CS Diligence Counter Sniper: the same components, grip,
 *           magazine feed and 10x scope as the Sightliner. Its own records in the components below take the
 *           Sightliner's values from the newer build (sightliner_patches.h): 40 rpm, the bolt action (WeaponData +0x8C 3,
 *           the R-2124 Constitution's), recoil, spread, sway, crosshair, 10-round magazine (8 to start, 4 most spare),
 *           its magazine and muzzle units, muzzle flash and casings, its gun's reload animation events. The default
 *           muzzle is the Drake brake (it changes nothing), so the R-63CS's brake does not replace the Sightliner's.
 *           Its firing ability is the Constitution's bolt action (WeaponData +0x3AC: the Sightliner's own, new 0xA86, is
 *           next to the Constitution's 0xA85 there). Its Equipment record (grip, hold offsets, weapon type) is made its
 *           own by hand (OwnEquipment), and (2.24.5) its Encyclopedia record too, for its own icon. Its Wieldable record stays the R-63CS's, as do its reload ability
 *           and its sounds.
 *   round   the Sightliner's (228 in 01.007.200): 8 mm, 950 m/s, 11 g, drag 0.2; damage 350 / 205, AP 4/4/4/0,
 *           demolition 10, stagger 20, push 25. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */
#include "sightliner_patches.h"
#include "sightliner_states.h"
#include <stdlib.h>

#define SL_UNIT "content/fac_helldivers/equipment/primary_weapons/bolt_action_rifle_simo/sniper_rifle_simo"
#define SL_NAME "giblett/r40_sightliner/"

static uint32_t g_weapon, g_round, g_damage, g_muzzle, g_iron;
/* 2.24.4: HfAttachment and HfApi.add_attachment as SDK 17-20 lay them out (hellforge_mod.h / hellforge_customization.h),
 * so this builds with any SDK and uses them only when the running HellForge has them. */
typedef struct SoaAttachment
{
    uint32_t size, base;
    const char* name;
    uint64_t unit;
    const char* name_text;
    const char* description;
    const uint32_t* weapons;
    uint32_t weapon_count;
} SoaAttachment;
_Static_assert(sizeof(SoaAttachment) == 56, "HfAttachment is 56 bytes in SDK 17-20");
typedef uint32_t (*SoaAddAttachmentFn)(HfMod* mod, const SoaAttachment* attachment);
#define SOA_ADD_ATTACHMENT_AT 784u
#if HF_MOD_SDK_VERSION >= 17   /* built with a newer SDK: check the mirror against it */
_Static_assert(offsetof(HfApi, add_attachment) == SOA_ADD_ATTACHMENT_AT, "HfApi.add_attachment moved");
_Static_assert(sizeof(HfAttachment) == sizeof(SoaAttachment) && offsetof(HfAttachment, unit) == offsetof(SoaAttachment, unit) &&
    offsetof(HfAttachment, weapons) == offsetof(SoaAttachment, weapons) && offsetof(HfAttachment, weapon_count) == offsetof(SoaAttachment, weapon_count),
    "HfAttachment's layout changed");
#endif
static SoaAddAttachmentFn SoaAddAttachment(const HfApi* hf)
{
    if (hf->version < 17 || hf->size < SOA_ADD_ATTACHMENT_AT + sizeof(void*)) return NULL;
    SoaAddAttachmentFn fn = NULL;
    memcpy(&fn, (const uint8_t*)hf + SOA_ADD_ATTACHMENT_AT, sizeof fn);
    return fn;
}

static HfMod* g_mod;
static int g_noOwnParts;     /* 2.27.16: r40-sightliner.ini own_attachments = off: no add_attachment (see sightliner_init) */
static int g_r63Magazine;   /* r40-sightliner.ini: magazine = r63 keeps the R-63CS's magazine model (a test: the new one in the hand) */
static uint64_t g_entity;

/* The Equipment table (grip, hold offsets, weapon type) is one the SDK cannot give an arsenal weapon a record of its own
 * in. HellForge's copy of it (made for the mods' own_all entities: room for new records after every vanilla one) is found
 * by its shape (as amw20_apex.c's kUnmapped), the R-63CS's record is copied into a free record after the vanilla ones,
 * and the Sightliner's index row is pointed at it. The newer build's Sightliner values then go into that record. */
#define EQ_TYPE 0x5357A825u
#define EQ_SLOTS 688u
#define EQ_RECORDS 345u
#define EQ_STRIDE 232u
typedef struct { uint16_t off; uint32_t expect, value; } SlWord;
static const SlWord kEquipment[] = {
    {0x020, 0x41C80000u, 0x41700000u}, {0x028, 0x00000000u, 0x41200000u},   /* hold offsets */
    {0x030, 0xBDCCCCCDu, 0x00000000u}, {0x034, 0x3D4CCCCDu, 0x3CA3D70Au},
    {0x058, 0x30052486u, 0x9FE15158u}, {0x078, 0x69AFD8B1u, 0x6A00A96Cu},   /* hold nodes / poses */
    {0x080, 0x00000002u, 0x00000003u},                                      /* EquipmentType */
    {0x0D8, 0x00000002u, 0x00000005u},   /* 2.19.6: EquipmentWwiseIndex, the bolt-action rifles' (live Sightliner, Constitution) */
};

typedef struct { const char* name; uint32_t type, slots, records, stride; const SlWord* words; unsigned count; const char* keeps; } SlTable;
/* 2.24.5: its HUD, armory and loadout icon: the live Sightliner's own (material and texture 2528bbaecbbe722c, carried in
 * the UI archives 033f / 07f1 as the Mist's is; 2.24.6: baked into the data patch_2 files from the Steam build) in its own Encyclopedia record; it showed the R-63CS's (7a43cfa4...) */
static const SlWord kEncyclopedia[] = {{0x030, 0x7A43CFA4u, 0xCBBE722Cu}, {0x034, 0x302A2A72u, 0x2528BBAEu}};
static const SlTable kSlEquipment = {"Equipment", EQ_TYPE, EQ_SLOTS, EQ_RECORDS, EQ_STRIDE, kEquipment,
    sizeof kEquipment / sizeof kEquipment[0], "grip"};
static const SlTable kSlEncyclopedia = {"Encyclopedia", 0x8A40FE2Fu, 1330, 665, 56, kEncyclopedia, sizeof kEncyclopedia / sizeof kEncyclopedia[0], "icon"};

static uint8_t* FindRowAt(const HfApi* hf, uintptr_t index, uint32_t slots, uint64_t entity, uint32_t* record, uintptr_t* rowAt)
{
    uint32_t slot = (uint32_t)(entity % slots);
    for (uint32_t n = 0; n < slots; n++)
    {
        uint8_t row[16];
        uint64_t key;
        if (hf->read(index + (uintptr_t)slot * 16, row, 16) != 0) return NULL;
        memcpy(&key, row, 8);
        if (key == entity) { memcpy(record, row + 8, 4); *rowAt = index + (uintptr_t)slot * 16; return (uint8_t*)1; }
        if (key == 0) return NULL;
        slot = slot + 1 == slots ? 0 : slot + 1;
    }
    return NULL;
}

/* 2.24.5: one table of the kind above (Equipment, and now Encyclopedia), as p44_mist.c's OwnTable */
static void OwnTable(HfMod* mod, const SlTable* t)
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
            if (FindRowAt(hf, index, t->slots, g_entity, &mine, &row) && FindRowAt(hf, index, t->slots, HF_ENTITY_R63CS_DILIGENCE_COUNTER_SNIPER, &baseRecord, &baseRow))
            {
                if (mine >= first) { hf->log(mod, "R-40 %s copy %d: already its own record %u", t->name, copies, mine); made++; }
                else
                {
                    uint8_t rec[EQ_STRIDE], zero[EQ_STRIDE] = {0}, probe[EQ_STRIDE];
                    uint32_t free = 0;
                    for (uint32_t r = first; (size_t)(r + 1) * t->stride + (records - base) <= region; r++)
                        if (hf->read(records + (uintptr_t)r * t->stride, probe, t->stride) == 0 && memcmp(probe, zero, t->stride) == 0) { free = r; break; }
                    if (t->stride <= EQ_STRIDE && free && hf->read(records + (uintptr_t)baseRecord * t->stride, rec, t->stride) == 0 &&
                        hf->write(records + (uintptr_t)free * t->stride, rec, t->stride) == 0 && hf->write(row + 8, &free, 4) == 0)
                    {
                        hf->log(mod, "R-40 %s copy %d: its own record %u (a copy of the R-63CS's %u; vanilla records end at %u)", t->name, copies, free, baseRecord, first);
                        mine = free;
                        made++;
                    }
                    else { hf->log(mod, "R-40 %s copy %d: no free record: it keeps the R-63CS's %s", t->name, copies, t->keeps); mine = 0; }
                }
                if (mine >= first)
                {
                    int written = 0;
                    for (unsigned k = 0; k < t->count; k++)
                    {
                        uint32_t now = 0;
                        uintptr_t w = records + (uintptr_t)mine * t->stride + t->words[k].off;
                        if (hf->read(w, &now, 4) != 0) continue;
                        if (now == t->words[k].expect && hf->write(w, &t->words[k].value, 4) == 0) written++;
                        else if (now != t->words[k].value) hf->log(mod, "R-40 %s +0x%03X holds %08x, not the R-63CS's: left alone", t->name, t->words[k].off, now);
                    }
                    hf->log(mod, "R-40 %s copy %d: %d Sightliner value(s) written", t->name, copies, written);
                }
            }
        }
        uintptr_t next = base + region;
        if (next <= at) break;
        at = next;
    }
    if (!copies) hf->log(mod, "R-40: no HellForge copy of the %s table: it keeps the R-63CS's %s", t->name, t->keeps);
    else hf->log(mod, "R-40 %s: its own record in %d of %d table copies", t->name, made, copies);
}
static void OwnEquipment(HfMod* mod) { OwnTable(mod, &kSlEquipment); OwnTable(mod, &kSlEncyclopedia); }

/* The armory's armor penetration label is a trait in the weapon's LoadoutEntry trait slots (+0x0C, five u32): the
 * R-63CS's says medium, the Sightliner's heavy (its rounds are AP 4). Its own record (own_components). */
#define AP_TRAIT_LIGHT 300892437u
#define AP_TRAIT_MEDIUM 3085090887u
#define AP_TRAIT_HEAVY 658390125u
int soa_set_ap_label(HfMod* mod, uint32_t loadoutId, uint32_t trait, const char* who);
static void SetApTrait(HfMod* mod) { soa_set_ap_label(mod, g_weapon, AP_TRAIT_HEAVY, "R-40"); }

/* Diagnostic: where the game keeps the R-63CS's attachment options (the backend's children of 371b35ad, which the
 * Sightliner's copy repeats): every place each option id sits in memory, with what is around it. Nothing is written. */
static const uint32_t kR63Options[] = {0x8d4a9c4cu, 0x99588b02u, 0x0483a2eau, 0x67e0a480u, 0x4672a011u, 0xe8c28b34u, 0x661df57bu,
    0xb7303da1u, 0xe790fa4fu, 0xbf35eff8u, 0x000586adu, 0xd9a3531eu, 0xacc1561cu, 0xcd20c750u, 0xaee1b645u, 0x13423c56u,
    0x94685290u, 0x5d125795u, 0x82c32409u, 0x46a140e2u, 0x680145deu, 0x8f739a74u, 0xbd04ca8cu, 0xb89373edu, 0x80fbe63du,
    0xc5f23640u, 0x96f3bbdeu, 0x5b8b77cbu};
#define R63_OPTIONS (sizeof kR63Options / sizeof kR63Options[0])

static void AttachScan(HfMod* mod)
{
    static uint8_t buf[(1 << 20) + 256];
    static int hits[R63_OPTIONS];
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000, stack = (uintptr_t)&mbi;
    int total = 0;
    DWORD t0 = GetTickCount();
    while (VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi && total < 400)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress, end = base + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE && mbi.RegionSize <= ((size_t)1 << 30) &&
            !((uintptr_t)kR63Options >= base && (uintptr_t)kR63Options < end))
            for (uintptr_t p = base; p < end && total < 400; p += (1 << 20))
            {
                SIZE_T n = end - p > (1 << 20) + 256 ? (1 << 20) + 256 : end - p, got = 0;
                if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)p, buf, n, &got) || got < 128) continue;
                SIZE_T lim = got < (1 << 20) ? got : (1 << 20);
                for (SIZE_T i = 64; i + 64 <= got && i < lim; i += 4)
                {
                    uint32_t v;
                    memcpy(&v, buf + i, 4);
                    int which = -1;
                    for (unsigned k = 0; k < R63_OPTIONS; k++) if (v == kR63Options[k]) { which = (int)k; break; }
                    if (which < 0 || hits[which] >= 6) continue;
                    uintptr_t e = p + i;
                    if (e > stack - ((uintptr_t)1 << 21) && e < stack + ((uintptr_t)1 << 21)) continue;
                    hits[which]++;
                    total++;
                    const uint32_t* w = (const uint32_t*)(buf + i - 32);
                    HF_API(mod)->log(mod, "opt %08x #%d @%p: %08x %08x %08x %08x %08x %08x %08x %08x [%08x] %08x %08x %08x %08x %08x %08x %08x",
                        v, hits[which], (void*)e, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15]);
                }
            }
        if (end <= at) break;
        at = end;
    }
    HF_API(mod)->log(mod, "opt scan: %d hits (%lu ms)", total, (unsigned long)(GetTickCount() - t0));
    memset(hits, 0, sizeof hits);
}

/* F8 (game window or not): scan again, e.g. with the customise screen open */
static HfMod* g_scanMod;
static DWORD WINAPI ScanKey(LPVOID unused)
{
    (void)unused;
    for (int shots = 0; shots < 3; )
    {
        Sleep(100);
        if (GetAsyncKeyState(VK_F8) & 1) { HF_API(g_scanMod)->log(g_scanMod, "opt scan: F8"); AttachScan(g_scanMod); shots++; }
    }
    return 0;
}

int sl_route_init(const HfApi* hf, HfMod* mod);


/* No grips (2.18.0). HellForge gives an added weapon its base's armory children, so the Sightliner offered the R-63CS's
 * underbarrel grips, which the live Sightliner does not have. The armory's attachment list (game.dll 0x1370420: manager,
 * &rows, &count, weapon id, subtype, slot mask, locked; 88-byte attachment definitions, item id at +8; the hook Trio Side
 * Attachments uses) is filtered for the Sightliner only: the four grips are taken out of the list it returns. The
 * laser/flashlight and no-underbarrel choices stay. A grip already equipped stays until another underbarrel is chosen. */
typedef uint8_t (*ListFn)(uintptr_t, uintptr_t*, uint32_t*, uint32_t, uint32_t, uint32_t, uint8_t);
static ListFn g_nextList;
static const uint32_t kGrips[] = {0xBF35EFF8u /* Angled Foregrip */, 0x000586ADu /* Angled Foregrip With Laser */,
    0xCD20C750u /* Vertical Grip */, 0xAEE1B645u /* Vertical Grip Flashlight */,
    0xD9A3531Eu /* Laser Sight Flashlight (2.19.0: the live Sightliner has no underbarrel) */,
    0xACC1561Cu /* No Underbarrel (2.19.3: an empty slot is not shown, as the R-63CS's magazine slot was not) */};
/* 2.19.4: kept by default: with the slot's equipped choice (No Underbarrel) out of the list, the customise menu crashed
 * (2.19.3). r40-sightliner.ini underbarrel = hidden leaves it out (crashes; kept only for testing). */
static int g_keepNoUnderbarrel = 1;
/* 2.20.0: the live Sightliner's attachments: optics the 10x, the 1.5x and 2x red dots and the 4x; the Drake brake its only
 * muzzle (sl_mags.c adds it and the 2x). The R-63CS's muzzles go only once the Drake brake is in the list (a slot left
 * with no choice crashes the customise menu, 2.19.3); its reflex and holographic sights always. */
static const uint32_t kR63Muzzles[] = {0x8D4A9C4Cu /* Muzzle brake Custom */, 0x13423C56u /* Naked */,
    0x0483A2EAu /* Flash Hider */, 0x99588B02u /* Compensator */};
static const uint32_t kR63Optics[] = {0xB7303DA1u /* REFLEX SIGHT */, 0x4672A011u /* HOLOGRAPHIC SIGHT */, 0xE790FA4Fu /* REFLEX SIGHT MKII */};
int sl_mags_drake(void);
void sl_mags_list(uintptr_t* rows, uint32_t* count, uint32_t capacityBefore, int knownBefore);
void sl_mags_init(const HfApi* hf, HfMod* mod);
static volatile LONG g_gripsDropped;
void mist_list(uint32_t id, uintptr_t* rows, uint32_t* count);
static uint8_t ListDetour(uintptr_t manager, uintptr_t* rows, uint32_t* count, uint32_t id, uint32_t subtype, uint32_t mask, uint8_t locked)
{
    uint32_t capacityBefore = 0;
    uintptr_t rowsBefore = 0;
    int knownBefore = id == g_weapon && rows && count && HF_API(g_mod)->read((uintptr_t)rows, &rowsBefore, 8) == 0 &&
                      HF_API(g_mod)->read((uintptr_t)count, &capacityBefore, 4) == 0 && rowsBefore != 0;
    uint8_t result = g_nextList(manager, rows, count, id, subtype, mask, locked);
    if (result) mist_list(id, rows, count);   /* the P-44 Mist's optics (p44_mist.c) */
    if (!result || id != g_weapon || !rows || !count) return result;
    const HfApi* hf = HF_API(g_mod);
    uintptr_t p = 0;
    uint32_t n = 0;
    if (hf->read((uintptr_t)rows, &p, 8) != 0 || hf->read((uintptr_t)count, &n, 4) != 0 || !p || n > 512) return result;
    uint32_t kept = 0;
    uint8_t row[88];
    for (uint32_t i = 0; i < n; i++)
    {
        if (hf->read(p + (uintptr_t)i * 88, row, sizeof row) != 0) return result;
        uint32_t item;
        memcpy(&item, row + 8, 4);
        int grip = 0;
        for (unsigned k = 0; k < sizeof kGrips / sizeof kGrips[0]; k++)
            if (item == kGrips[k] && !(g_keepNoUnderbarrel && item == 0xACC1561Cu)) grip = 1;
        for (unsigned k = 0; k < sizeof kR63Optics / sizeof kR63Optics[0]; k++) if (item == kR63Optics[k]) grip = 1;
        if (sl_mags_drake())
            for (unsigned k = 0; k < sizeof kR63Muzzles / sizeof kR63Muzzles[0]; k++) if (item == kR63Muzzles[k]) grip = 1;
        if (grip) continue;
        if (kept != i && hf->write(p + (uintptr_t)kept * 88, row, sizeof row) != 0) return result;
        kept++;
    }
    if (kept != n && hf->write((uintptr_t)count, &kept, 4) == 0 && InterlockedIncrement(&g_gripsDropped) <= 3)
        hf->log(g_mod, "R-40 attachments: %u of the R-63CS's attachments (grips%s, reflex and holographic sights) left out of the armory's list",
            n - kept, sl_mags_drake() ? ", muzzles" : "");
    sl_mags_list(rows, count, capacityBefore, knownBefore);
    return result;
}
static void HookList(HfMod* mod)
{
    static int done;
    const HfApi* hf = HF_API(mod);
    if (done) return;
    done = 1;
    static const uint8_t kPin[15] = {0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08};
    uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll"), at = game + 0x1370420u;
    uint8_t code[sizeof kPin];
    int pinned = hf->size > offsetof(HfApi, code_matches) && hf->code_matches
        ? hf->code_matches(at, "4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08")
        : hf->read(at, code, sizeof code) == 0 && memcmp(code, kPin, sizeof code) == 0;
    if (!game || !pinned) { hf->log(mod, "R-40 attachments: the armory's attachment list is not the reviewed one: grips stay offered"); return; }
    if (hf->size <= offsetof(HfApi, hook_ex) || !hf->hook_ex || hf->hook_ex(mod, at, (void*)ListDetour, (void**)&g_nextList, 0) != 0)
    { hf->log(mod, "R-40 attachments: the armory's attachment list could not be hooked: grips stay offered"); return; }
    hf->log(mod, "R-40 attachments: the armory offers the Sightliner no grips (game.dll+0x1370420)");
}

static void SlEntities(HfMod* mod, HfEvent event, void* user)
{
    HookList(mod);
    sl_route_init(HF_API(mod), mod);   /* its own Helldiver reload and bolt events (src/sl_route.c) */
    const HfApi* hf = HF_API(mod);
    g_entity = hf->weapon_entity(g_weapon);
    int written = 0, already = 0, skipped = 0;
    const char* lastMissing = NULL;
    for (int i = 0; kSlPatches[i].component; i++)
    {
        const SlPatch* p = &kSlPatches[i];
        uint32_t stride = 0, now = 0;
        if (g_r63Magazine && strcmp(p->component, "WeaponCustomizationComponentData") == 0 && (p->offset == 0x080 || p->offset == 0x084)) continue;
        uintptr_t at = g_entity ? hf->component_record(p->component, g_entity, &stride) : 0;
        if (!at || p->offset + 4u > stride)
        {
            if (lastMissing != p->component) hf->log(mod, "R-40: no %s record of its own: its Sightliner values are not applied", p->component);
            lastMissing = p->component;
            skipped++;
            continue;
        }
        if (hf->read(at + p->offset, &now, 4) != 0) { skipped++; continue; }
        if (now == p->value) { already++; continue; }
        if (now != p->expect)
        {
            hf->log(mod, "R-40 %s +0x%03X: holds %08x, not the R-63CS's %08x: left alone", p->component, p->offset, now, p->expect);
            skipped++;
            continue;
        }
        if (hf->write(at + p->offset, &p->value, 4) == 0) written++;
        else skipped++;
    }
    {   /* its reload entries (type, gun event, Helldiver event at +8 + 12 n), for the log: since 2.19.6 the partial
         * reload plays its own (shorter) reload again, both re-timed to the R-63CS's reload ability */
        uint32_t stride = 0, e[4][3];
        uintptr_t at = g_entity ? hf->component_record("WeaponReloadComponentData", g_entity, &stride) : 0;
        if (at && stride >= 56 && hf->read(at + 8, e, sizeof e) == 0)
            hf->log(mod, "R-40 reloads: %u %08x %08x | %u %08x %08x | %u %08x %08x | %u %08x %08x", e[0][0], e[0][1], e[0][2],
                e[1][0], e[1][1], e[1][2], e[2][0], e[2][1], e[2][2], e[3][0], e[3][1], e[3][2]);
    }
    (void)AttachScan; (void)ScanKey;   /* diagnostic (2.13.3-5), off */
    OwnEquipment(mod);
    SetApTrait(mod);
    hf->log(mod, "R-40 Sightliner (entity %016llx): %d words written, %d already set, %d skipped", (unsigned long long)g_entity,
        written, already, skipped);
}

/* 2.24.0: held until the game has logged in (soa_defer.c) */
typedef void (*SoaEventFn)(HfMod* mod, HfEvent event, void* user);
void soa_defer(SoaEventFn fn, HfMod* mod, HfEvent event, void* user, const char* name);
static void SlEntitiesHeld(HfMod* mod, HfEvent event, void* user) { soa_defer(SlEntities, mod, event, user, "R-40 Sightliner"); }

static void SlRows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* round = (HfProjectileSettings*)hf->projectile_row(g_round);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_damage);
    if (!round || !d || round->type != g_round || d->id != g_damage) { hf->log(mod, "R-40: its round or damage row is not readable"); return; }
    memset((uint8_t*)d + 4, 0, sizeof(HfDamageInfo) - 4);
    d->standard_damage = 350;
    d->durable_damage = 205;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = 4;
    d->armor_penetration[3] = 0;
    d->demolition = 10;
    d->stagger = 20;
    d->push_force = 25;
    float size = 8.0f;
    memcpy((uint8_t*)round + 0x18, &size, 4);
    round->velocity = 950.0f;
    round->mass = 11.0f;
    round->drag = 0.2f;
    round->damage = g_damage;
    hf->log(mod, "R-40 round %u: %.0f m/s, %.0f g, drag %.2f, damage %u: %d / %d, AP %u/%u/%u/%u", round->type, (double)round->velocity,
        (double)round->mass, (double)round->drag, d->id, d->standard_damage, d->durable_damage, d->armor_penetration[0],
        d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3]);
}


/* The Helldiver's bolt pull and reload. The Constitution's firing ability (the one this build has) sends the Helldiver
 * cycle_bolt_action_rifle (0x90F52047, 0xB3F6F99E); the R-63CS's reload ability, reload_vigilance(_fast). Their states'
 * clips are the Sightliner's own (Steam build) in data/18235e0c9ec0e636.patch_0, so the Sightliner pulls its bolt and
 * reloads as it should; the Constitution and the R-63 / R-63CS use these animations too.
 * Not used (kept for reference): a held-weapon switch of the state machine's links. */
#define BOLT_STATES (sizeof kBoltStates / sizeof kBoltStates[0])
static const uint32_t kPairs[2][2] = {{0x90F52047u, 0x22827F89u}, {0xB3F6F99Eu, 0xBD52B798u}};
static uintptr_t g_links[BOLT_STATES * 2 * 8][2];   /* every loaded copy of the state machine (up to 8) */   /* the two link fields of each exchanged pair */
static volatile LONG g_linkCount, g_boltSearching, g_boltFound, g_wantSimo, g_isSimo, g_boltReport;
static uint8_t g_top[8192];             /* the names' top 16 bits, as a bitmap: a quick test before the bsearch */
static int g_report[4];                 /* states taken, pairs, MB read, ms: logged by the game thread */
static char g_regions[512];

static int ReadAt(uintptr_t at, void* out, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (LPCVOID)at, out, n, &got) && got == n;
}

static int CmpU64(const void* a, const void* b)
{
    uint64_t x = *(const uint64_t*)a, y = *(const uint64_t*)b;
    return x < y ? -1 : x > y;
}

/* A state found by its name: its event list (count +40, offset +44 from the state), with both events of a pair. */
static int TakeState(uintptr_t state)
{
    uint32_t nev = 0, evoff = 0;
    if (!ReadAt(state + 40, &nev, 4) || !ReadAt(state + 44, &evoff, 4) || nev == 0 || nev > 2048 || evoff == 0 || evoff > 0x100000) return 0;
    static uint32_t ev[4096];   /* (hash, link) pairs; a stance state takes 360 events */
    if (!ReadAt(state + evoff, ev, (size_t)nev * 8)) return 0;
    int took = 0;
    for (int p = 0; p < 2; p++)
    {
        int a = -1, b = -1;
        for (uint32_t i = 0; i < nev; i++)
        {
            if (ev[2 * i] == kPairs[p][0]) a = (int)i;
            if (ev[2 * i] == kPairs[p][1]) b = (int)i;
        }
        if (a < 0 || b < 0 || (int32_t)ev[2 * a + 1] < 0 || (int32_t)ev[2 * b + 1] < 0 || ev[2 * a + 1] > 4095 || ev[2 * b + 1] > 4095) continue;
        LONG k = g_linkCount;
        if (k >= (LONG)(BOLT_STATES * 2 * 8)) break;
        g_links[k][0] = state + evoff + 8u * (uint32_t)a + 4;
        g_links[k][1] = state + evoff + 8u * (uint32_t)b + 4;
        g_linkCount = k + 1;
        took++;
    }
    return took;
}

uintptr_t apex_avatar_sm_hint(void);

static int SearchBolt(size_t minSize, size_t maxSize, size_t* scanned, int* states, uintptr_t only)
{
    static uint8_t buf[1 << 22];
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t at = 0x10000;
    while (VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress, end = base + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && (mbi.Protect & 0xFF) == PAGE_READWRITE && !(mbi.Protect & PAGE_GUARD) &&
            mbi.RegionSize >= minSize && mbi.RegionSize <= maxSize && !((uintptr_t)buf >= base && (uintptr_t)buf < end) &&
            (!only || (mbi.RegionSize + (2u << 20) >= only && mbi.RegionSize <= only + (2u << 20))))
        {
            if (!only) { g_linkCount = 0; *states = 0; }
            int names = 0, before = *states;
            for (uintptr_t a = base; a < end; a += sizeof buf)
            {
                size_t n = end - a < sizeof buf ? (size_t)(end - a) : sizeof buf;
                SIZE_T got = 0;
                if (!ReadProcessMemory(GetCurrentProcess(), (LPCVOID)a, buf, n, &got) || got < 8) break;
                *scanned += got;
                const uint64_t* q = (const uint64_t*)buf;
                for (size_t k = 0; k < got / 8; k++)
                {
                    uint32_t top = (uint32_t)(q[k] >> 48);
                    if ((g_top[top >> 3] & (1u << (top & 7))) && bsearch(&q[k], kBoltStates, BOLT_STATES, 8, CmpU64))
                    {
                        names++;
                        if (TakeState(a + k * 8)) (*states)++;
                    }
                }
            }
            if (names > 0)
            {
                size_t at2 = strlen(g_regions);
                if (at2 + 64 < sizeof g_regions) snprintf(g_regions + at2, sizeof g_regions - at2, " %zu MB block: %d names, %d states", (size_t)(mbi.RegionSize >> 20), names, *states - before);
            }
            if (!only && *states >= (int)(BOLT_STATES * 9 / 10)) return 1;   /* this block is the loaded state machine */
        }
        if (end <= at) break;
        at = end;
    }
    if (only) return *states >= (int)(BOLT_STATES * 9 / 10);   /* every copy of the size of the Apex's block */
    g_linkCount = 0;
    return 0;
}

static DWORD WINAPI BoltThread(LPVOID unused)
{
    DWORD t0 = GetTickCount();
    size_t scanned = 0;
    int states = 0;
    for (unsigned i = 0; i < BOLT_STATES; i++) { uint32_t top = (uint32_t)(kBoltStates[i] >> 48); g_top[top >> 3] |= (uint8_t)(1u << (top & 7)); }
    /* the Apex's own search (amw20_apex.c, at every data load) finds the Helldiver state machine's block in seconds: wait
     * for it and read only that block; without it, the whole memory (slow) */
    uintptr_t hint = 0;
    for (int i = 0; i < 1200 && !(hint = apex_avatar_sm_hint()); i++) Sleep(100);
    MEMORY_BASIC_INFORMATION hm;
    /* the whole block the hint is in (VirtualQuery at the hint itself gives the rest of the block from that page) */
    size_t size = hint && VirtualQuery((LPCVOID)hint, &hm, sizeof hm) == sizeof hm &&
        VirtualQuery(hm.AllocationBase, &hm, sizeof hm) == sizeof hm ? hm.RegionSize : 0;
    /* every block of about that size (within 2 MB: the game holds three copies of the state machine), no slow fallback */
    int ok = size ? SearchBolt(1, (size_t)-1, &scanned, &states, size) : 0;
    g_report[0] = states; g_report[1] = (int)g_linkCount; g_report[2] = (int)(scanned >> 20); g_report[3] = (int)(GetTickCount() - t0);
    if (ok) InterlockedExchange(&g_boltFound, 1);
    InterlockedExchange(&g_boltReport, ok ? 1 : 2);
    InterlockedExchange(&g_boltSearching, 0);
    return 0;
}

/* Exchanges the links of every found pair when the wanted state differs from the current one (game thread). */
static void BoltTick(HfMod* mod, float dt, void* user)
{
    LONG rep = InterlockedExchange(&g_boltReport, 0);
    if (rep) HF_API(mod)->log(mod, "R-40 bolt pull: %s (%d of %u states, %d event pairs; %d MB read, %d ms; blocks with states:%s)",
        rep == 1 ? "the Helldiver's bolt-cycle states found" : "the Helldiver's bolt-cycle states NOT found: it keeps the Constitution's",
        g_report[0], (unsigned)BOLT_STATES, g_report[1], g_report[2], g_report[3], g_regions[0] ? g_regions : " none");
    if (!g_boltFound || g_wantSimo == g_isSimo) return;
    LONG n = g_linkCount, done = 0;
    for (LONG k = 0; k < n; k++)
    {
        int32_t a, b;
        if (!ReadAt(g_links[k][0], &a, 4) || !ReadAt(g_links[k][1], &b, 4)) continue;
        SIZE_T put = 0;
        if (WriteProcessMemory(GetCurrentProcess(), (LPVOID)g_links[k][0], &b, 4, &put) && put == 4 &&
            WriteProcessMemory(GetCurrentProcess(), (LPVOID)g_links[k][1], &a, 4, &put) && put == 4) done++;
    }
    g_isSimo = g_wantSimo;
    HF_API(mod)->log(mod, "R-40 bolt pull: %s (%ld of %ld event pairs exchanged)", g_isSimo ? "the Sightliner's (it is held)" :
        "the Constitution's again", done, n);
}

static void SlWeapon(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)event;
    LONG want = g_entity && w->resource == g_entity;
    HF_API(mod)->log(mod, "R-40 bolt pull: the Helldiver holds %016llx (the Sightliner is %016llx)%s", (unsigned long long)w->resource,
        (unsigned long long)g_entity, want ? ": switching to its bolt pull" : "");
    InterlockedExchange(&g_wantSimo, want);
    if (want && !g_boltFound && InterlockedExchange(&g_boltSearching, 1) == 0)
    {
        HF_API(mod)->log(mod, "R-40 bolt pull: looking for the Helldiver's bolt-cycle states (background)");
        HANDLE th = CreateThread(NULL, 0, BoltThread, NULL, 0, NULL);
        if (th) CloseHandle(th); else InterlockedExchange(&g_boltSearching, 0);
    }
}

int sightliner_init(const HfApi* hf, HfMod* mod)
{
    g_mod = mod;
    {
        char path[MAX_PATH], line[256];
        snprintf(path, sizeof path, "%s\\r40-sightliner.ini", hf->mod_folder(mod));
        FILE* f = fopen(path, "r");
        while (f && fgets(line, sizeof line, f))
        {
            if (strncmp(line, "magazine", 8) == 0 && strchr(line, '=') && strstr(strchr(line, '='), "r63")) g_r63Magazine = 1;
            if (strncmp(line, "underbarrel", 11) == 0 && strchr(line, '=') && strstr(strchr(line, '='), "hidden")) g_keepNoUnderbarrel = 0;
            if (strncmp(line, "own_attachments", 15) == 0 && strchr(line, '=') && strstr(strchr(line, '='), "off")) g_noOwnParts = 1;
        }
        if (f) fclose(f);
        hf->log(mod, "R-40: magazine = %s", g_r63Magazine ? "r63 (the R-63CS's magazine model)" : "sightliner");
    }
    HfDamage damage = {sizeof damage};
    damage.base = HF_DAMAGE_LAS58_TALON;   /* overwritten at PROJECTILES_READY */
    damage.name = SL_NAME "damage";
    g_damage = hf->add_damage(mod, &damage);
    if (!g_damage) return 1;
    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_R63CS_DILIGENCE_COUNTER_SNIPER;
    round.name = SL_NAME "round";
    round.damage = g_damage;
    g_round = hf->add_projectile(mod, &round);
    if (!g_round) return 1;
    static const char* const own[] = {"ProjectileWeaponComponentData", "WeaponDataComponentData", "WeaponMagazineComponentData",
        "WeaponReloadComponentData", "WeaponCustomizationComponentData", NULL};
    HfWeapon w = {sizeof w};
    w.base = HF_ITEM_R63CS_DILIGENCE_COUNTER_SNIPER;
    w.unit = SL_UNIT;
    w.designation = "R-40";
    w.name = "Sightliner";
    w.description = "A heavy bolt-action sniper rifle. Fires high-damage armor piercing rounds with exceptional long-range precision, "
        "ensuring Democracy can be delivered no matter the distance.";   /* the live game's (2.19.11) */
    w.own_components = own;
    /* 2.27.7: a record of its own in every component of its base (HellForge 2026-10-31; older ones ignore it), so the
     * HellForge editor gives it every field of its base's page (2.27.6: only the records it owned, 18 fields for the Mist:
     * players could not change its magazine and the rest); the values below still go into the same own records */
    w.own_all = 1;
    w.projectile = g_round;
    g_weapon = hf->add_weapon(mod, &w);
    if (!g_weapon) return 1;
    /* 2.22.1: its muzzle. The live Sightliner's default muzzle (2cd6454d) shows its own muzzle; in this build that item
     * hangs the Drake's brake on it (2.20.0-2.22.0, "the wrong model"). A copy of that item of its own (HellForge's
     * add_attachment), the same stats, drawing the Sightliner's own muzzle unit (its customization's muzzle unit, the
     * newer build's) at attach_muzzle, is its one muzzle. */
    /* 2.24.4: add_attachment (SDK 17, the HellForge 0.5 nightlies) is found while the game runs, not when HellForge builds
     * the mod: the loader's HfApi holds it at +784 from SDK 17 on (HfApi only grows), and SoaAttachment mirrors
     * HfAttachment (56 bytes, the same in SDK 17-20). With it the Sightliner gets its own muzzle and the live iron sights;
     * on 0.4.0-beta (SDK 16, HfApi 736 bytes) it keeps the Drake brake's model and the game's IRON SIGHT, as the log
     * says. 2.24.3 decided at build time, from the SDK headers HellForge built it with. */
    /* 2.27.16: own_attachments = off in r40-sightliner.ini adds neither (the 0.4 path: the Drake brake's model and the
     * game's IRON SIGHT). Any add_attachment makes HellForge swap in a grown copy of the entity delta table, and its stats
     * pass and the editor's set_stat (HellForge 0.5.0, dev a6ddbdf) still write the game's own table: every vanilla
     * weapon's magazine and attachment edits (the Liberators', Knight's, Defender's...) then do not reach the game. */
    SoaAddAttachmentFn addAttachment = g_noOwnParts ? NULL : SoaAddAttachment(hf);
    if (g_noOwnParts) hf->log(mod, "R-40: own_attachments = off: no muzzle or iron sights of its own (the editor's magazine and attachment edits reach the game)");
    hf->log(mod, "R-40: HellForge SDK %u (HfApi %u bytes): add_attachment %s", hf->version, hf->size,
        addAttachment ? "there (0.5 features on)" : g_noOwnParts ? "not used (own_attachments = off)" : "not there (0.4: the 0.5 features off)");
    if (addAttachment)
    {
        static uint32_t weapons[1];
        weapons[0] = g_weapon;
        SoaAttachment m;
        memset(&m, 0, sizeof m);
        m.size = sizeof m;
        m.base = 0x2CD6454Du;
        m.name = SL_NAME "muzzle";
        m.unit = 0x8A35C1DC19F41870ull;
        m.weapons = weapons;
        m.weapon_count = 1;
        g_muzzle = addAttachment(mod, &m);
        hf->log(mod, "R-40 muzzle: %s", g_muzzle ? "its own (a copy of the Drake brake drawing the Sightliner's muzzle)" : "not added: the Drake brake's model stays");
        /* 2.23.1: its iron sights, the live game's SIMO Iron Sights: a copy of this build's IRON SIGHT drawing the live
         * Sightliner's own iron sight unit (e7432ce29fd4d8d3, the live item's optics unit), shipped in data/2404fa21fe49c32d.patch_2
         * (2.23.2: on the REFLEX SIGHT: this build's IRON SIGHT names no optic unit, so a copy of it drew nothing) */
        SoaAttachment a;
        memset(&a, 0, sizeof a);
        a.size = sizeof a;
        a.base = 0xB7303DA1u;
        a.name_text = "Iron Sight";
        a.description = "The Sightliner's own iron sights.";
        a.name = SL_NAME "iron_sights";
        a.unit = 0xE7432CE29FD4D8D3ull;
        a.weapons = weapons;
        a.weapon_count = 1;
        g_iron = addAttachment(mod, &a);
        hf->log(mod, "R-40 iron sights: %s", g_iron ? "its own (the live Sightliner's SIMO iron sights)" : "not added: the game's IRON SIGHT is offered");
    }
    hf->on(mod, HF_EVENT_ENTITIES_READY, SlEntitiesHeld, NULL);
    sl_mags_init(hf, mod);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, SlRows, NULL);
    /* The held-weapon switch below (SlWeapon, BoltTick) is kept but not used: the game reads the state machine's links once,
     * at load (1.3.9: all 1630 exchanged, no change in game). The Constitution's bolt pull and the R-63's reload clips
     * are the Sightliner's instead (data/18235e0c9ec0e636.patch_0). */
    (void)SlWeapon; (void)BoltTick;
    hf->log(mod, "R-40 Sightliner: weapon %08x, round %u, damage %u", g_weapon, g_round, g_damage);
    return 0;
}

/* for the Universal Mod Menu page (soa_menu.c) */
uint64_t sightliner_entity(void) { return g_entity; }
uint32_t sightliner_loadout(void) { return g_weapon; }
uint32_t sightliner_muzzle(void) { return g_muzzle; }
uint32_t sightliner_iron(void) { return g_iron; }
uint32_t sightliner_damage(void) { return g_damage; }
uint32_t sightliner_round(void) { return g_round; }
