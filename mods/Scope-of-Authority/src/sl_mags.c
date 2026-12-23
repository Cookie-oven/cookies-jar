/* R-40 Sightliner magazines (2.19.0): the live Sightliner's two magazine choices in the armory, on the Sightliner only.
 *
 *   Standard  (the live RIFLE Simo. Short, its default): 10 rounds, 6 spare at the start, 8 from a resupply, 8 at most.
 *   Extended  (the live RIFLE Simo. Standard): 15 rounds, 4 / 6 / 6, ergonomics -11.
 *
 * HellForge's build has neither, but it has the Justice rifle's magazines with the same two models (RIFLE Justice. Short,
 * unit 986e6696b34b8902; RIFLE Justice. Standard, 462fc89d4903b33d). Each new magazine is a copy of one of those under
 * the live Simo item id, its text the live one's (Standard / Extended magazine, both in this build). Since 2.19.12 the
 * Standard's values are the Sightliner's own records (its delta, the Justice Short's, copies them: the HellForge editor's
 * Ammunition rows on its page change it) and the Extended's are an unused delta's settings, changed in place (Deltas).
 *
 * Put in as Trio Side Attachments 0.1.1 puts in its sight (same game build, same functions):
 *   definitions  the magazine block of the attachment definitions ([game+0x37C5B50] block 3) gets a longer copy;
 *   deltas       (2.19.12) the entity delta table ([[game+0x346BF98]+0xF12E98]) is not moved (see Deltas): the Standard has
 *                the Justice Short's delta (copying the Sightliner's records), the Extended takes an unused magazine delta's settings in place;
 *   catalogue    two child rows under the Sightliner's catalogue row, copies of its 10x scope's (state, so ownership,
 *                as the scope: a default attachment, owned with the weapon);
 *   armory list  (game.dll 0x1370420, r40_sightliner.c's hook calls sl_mags_list) the two definitions added to the
 *                Sightliner's list;
 *   mastery      (0x11F4F00) the Sightliner's mastery package: a private copy whose scope reward has two copies more;
 *   menu         (0x1493770) the new rows take the scope's availability flags (last seen for the Sightliner).
 * Then the Sightliner's own customization record: Standard as its default magazine (its slot list unchanged).
 * Every step checks what it reads first; if one fails nothing is published and the Sightliner stays as it was. Nothing
 * is freed: the game may hold any block until it closes. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */
#include "hf_state_moves.h"   /* 2.21.0: where HellForge moved the item catalogue (DiverKit's copy, HellForge 8c8ae80) */

int soa_on_game_thread(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user);
uint32_t sightliner_loadout(void);
uint64_t sightliner_entity(void);

#define BLOCKS_RVA 0x37C5B50u
#define BLOCK_COUNT_RVA 0x348DA98u
#define MAG_BLOCK 3u
#define DELTA_HOLDER_RVA 0x346BF98u
#define DELTA_TABLE_AT 0xF12E98u
#define CATALOGUE_RVA 0x347CEF8u
/* 2.21.0: HellForge moves the progression's item catalogue out of the game state and widens it (4096 -> 40960 items).
 * These are the vanilla offsets; hfsm_cat() gives where the game reads them now, and g_hfsmItems the room. Up to
 * 2.20.0 the step read the vanilla places, found no Sightliner row there and refused, so no magazine choice showed. */
#define CAT_COUNT_VANILLA 0x1CE0u
#define CAT_ROWS_VANILLA 0xB9CE4u
#define CAT_COUNT hfsm_cat(CAT_COUNT_VANILLA)
#define CAT_ROWS hfsm_cat(CAT_ROWS_VANILLA)
#define CAT_MAX g_hfsmItems
#define MASTERY_RVA 0x11F4F00u
#define MENU_RVA 0x1493770u

#define DONOR_ITEM 0x67E0A480u        /* SNIPER SCOPE 10x: the Sightliner's default optic, owned with it */
#define JUSTICE_SHORT 0x33EAAA65u
#define JUSTICE_STANDARD 0x9FE412ADu
#define C_MAGAZINE 5u                 /* this build's component indices in the delta table */
#define C_CUSTOMIZATION 271u
#define C_WEAPONDATA 236u

typedef struct
{
    uint32_t id, from, nu, nc, de;
    uint64_t key, model;
    uint32_t capacity, start, refill, most;
    int ergonomics;                   /* 1: stat modifier 0 = -11 (WeaponData +960) */
    const char* debug;
} NewMag;
static const NewMag kMags[2] = {
    {0x5335D215u, JUSTICE_SHORT, 1621453557u, 3487124909u, 1961315473u, 0x986E6696B34B8902ull, 0x986E6696B34B8902ull,
     10, 6, 8, 8, 0, "RIFLE Simo. Short (Scope of Authority)"},
    {0x64378278u, JUSTICE_STANDARD, 2416744569u, 2289976365u, 197005611u, 0x19A58494794FBD84ull, 0x462FC89D4903B33Dull,
     15, 4, 6, 6, 1, "RIFLE Simo. Standard (Scope of Authority)"},
};

static const HfApi* g_hf;
static int g_keepUnderbarrelSection, g_keepMuzzleSection;   /* r40-sightliner.ini customize_underbarrel = shown keeps the section (2.22.0: hidden by default) */
static HfMod* g_mod;
static uintptr_t g_game;
static int g_entities, g_installed, g_failed;
static float g_wait, g_retry;
static uint8_t* g_defs;                /* the magazine block's copy */
static uint64_t g_header[2];
static uint32_t g_totalDefs;
static uintptr_t g_newDef[2];
/* 2.20.0: the live Sightliner's attachments this build has but the R-63CS's list has not: the TUBE REDDOT 2x (its last
 * optic, level 22 in the live game) and the Drake muzzle brake (its default and only muzzle). Their own definitions (this
 * build's), added as the magazines are: a catalogue row under the Sightliner (owned with it, as its 10x scope), its list,
 * its mastery's level 1 rewards. r40_sightliner.c takes the R-63CS's muzzles and its reflex and holographic sights out. */
#define NEXTRA 3
static uint32_t kExtra[NEXTRA] = {0x322A9233u /* TUBE REDDOT 2x */, 0x2CD6454Du /* Drake muzzle brake; 2.22.1: its own muzzle (sightliner_muzzle) */,
    0x589115C3u /* 2.23.0: IRON SIGHT, the live Sightliner's level 9 optic */};
/* the level each is a reward of (the live game's): 0 level 1, with its 10x scope */
static const uint32_t kExtraLevel[NEXTRA] = {22, 0, 9};
uint32_t sightliner_muzzle(void);
uint32_t sightliner_iron(void);
static uintptr_t g_extraDef[NEXTRA];
/* the R-63CS's level 1 muzzle rewards (Muzzle brake Custom, Naked): not the Sightliner's */
static const uint32_t kDropRewards[2] = {0x8D4A9C4Cu, 0x13423C56u};
static uint8_t g_scopeFlags[2];
static int g_haveFlags;

static uint32_t Child(uint32_t a, uint32_t w)
{
    uint32_t k = a * 0x5BD1E995u;
    k ^= k >> 24;
    return k * 0x5BD1E995u ^ w * 0x5BD1E995u;
}
static int Rd(uintptr_t p, void* out, size_t n) { return p && n && g_hf->read(p, out, n) == 0; }
#define R32(b, o) (*(const uint32_t*)((const uint8_t*)(b) + (o)))
#define R64(b, o) (*(const uint64_t*)((const uint8_t*)(b) + (o)))

/* ---- definitions ------------------------------------------------------------------------------------------------- */
static int Definitions(void)
{
    uint32_t blocks = 0;
    /* 2.22.0: the game's 9 blocks, and any HellForge appends after them for mods' own attachments (add_attachment: the
     * LAS-55 Partisan's 10x made it 10, and 2.21.0 refused: "the definitions step refused", no magazine choice) */
    if (!Rd(g_game + BLOCK_COUNT_RVA, &blocks, 4) || blocks < 9 || blocks > 32) return 0;
    g_totalDefs = 2;
    for (uint32_t b = 0; b < blocks; b++)
    {
        uintptr_t p = 0;
        uint64_t h[2];
        if (!Rd(g_game + BLOCKS_RVA + b * 8u, &p, 8) || !Rd(p, h, 16) || h[1] > 1000) return 0;
        g_totalDefs += (uint32_t)h[1];
        for (uint64_t i = 0; i < h[1]; i++)
        {
            uint32_t id = 0;
            if (!Rd((uintptr_t)h[0] + i * 88 + 8, &id, 4) || id == kMags[0].id || id == kMags[1].id) return 0;
            for (int e = 0; e < NEXTRA; e++) if (id == kExtra[e] && b != MAG_BLOCK && !g_extraDef[e]) g_extraDef[e] = (uintptr_t)h[0] + i * 88;
        }
    }
    for (int e = 0; e < NEXTRA; e++) if (g_extraDef[e]) g_totalDefs++;
    if (g_totalDefs > 512) return 0;
    uintptr_t src = 0;
    uint64_t h[2];
    if (!Rd(g_game + BLOCKS_RVA + MAG_BLOCK * 8u, &src, 8) || !Rd(src, h, 16) || h[1] < 16 || h[1] > 256) return 0;
    g_defs = (uint8_t*)calloc((size_t)(h[1] + 2), 88);
    if (!g_defs || !Rd((uintptr_t)h[0], g_defs, (size_t)h[1] * 88)) return 0;
    for (int m = 0; m < 2; m++)
    {
        int found = -1;
        for (uint64_t i = 0; i < h[1]; i++) if (R32(g_defs + i * 88, 8) == kMags[m].from) found = (int)i;
        if (found < 0) return 0;
        uint8_t* d = g_defs + (h[1] + m) * 88;
        memcpy(d, g_defs + (size_t)found * 88, 88);
        uint32_t slot = 0;
        if (R64(d, 32) != kMags[m].model || R64(d, 56) != 1 || !Rd((uintptr_t)R64(d, 48), &slot, 4) || slot != 5) return 0;
        uint64_t name = (uint64_t)(uintptr_t)kMags[m].debug;
        memcpy(d + 0, &name, 8);
        memcpy(d + 8, &kMags[m].id, 4);
        memcpy(d + 12, &kMags[m].nu, 4);
        memcpy(d + 16, &kMags[m].nc, 4);
        memcpy(d + 20, &kMags[m].de, 4);
        memcpy(d + 32, &kMags[m].key, 8);
        g_newDef[m] = (uintptr_t)d;
    }
    g_header[0] = (uint64_t)(uintptr_t)g_defs;
    g_header[1] = h[1] + 2;
    uintptr_t check = 0, mine = (uintptr_t)g_header;
    if (!Rd(g_game + BLOCKS_RVA + MAG_BLOCK * 8u, &check, 8) || check != src) return 0;
    return g_hf->write(g_game + BLOCKS_RVA + MAG_BLOCK * 8u, &mine, 8) == 0;
}

/* ---- deltas (2.19.12) ---------------------------------------------------------------------------------------------
 * Up to 2.19.11 the two magazines had settings of their own: the delta table's arrays were copied with two settings more
 * and the table pointed at the copies. HellForge's stats pass and its editor's set_stat only write a table whose arrays
 * are where the game put them (or HellForge's own copy), so with the table moved every entity delta edit was refused:
 * every weapon's attachment and magazine values, not only the Sightliner's. Now nothing is moved:
 *   Standard  (2.19.14) the Justice Short's settings, kept equal to the Sightliner's own records (a key in no row crashed
 *             the game in 2.19.12-13): the Sightliner's own records are its values
 *             (its magazine counts are set in OwnRecord), so the editor's Ammunition rows on its page are the Standard's.
 *   Extended  the settings of key 19a58494794fbd84 (HellForge's 217: a magazine delta no definition and no weapon names,
 *             the Justice Standard's shape) take the Extended's values in place, each member only while it still holds
 *             the game's own: its counts, the Justice Standard's model and round nodes, ergonomics -11, and the
 *             Sightliner's own reload (kept in step with it, ExtendedSync). r40-sightliner.ini can change its values. */
#define EXT_DONOR 0x19A58494794FBD84ull       /* settings 217 in HellForge's 0.3.0 build */
#define JUSTICE_STANDARD_KEY 0x462FC89D4903B33Dull
static const uint8_t kNodes[16] = {0x0b, 0x6d, 0xf6, 0x52, 0x13, 0xdc, 0x4a, 0x7a, 0x7a, 0xb0, 0xaf, 0x76, 0x0c, 0x48, 0x9d, 0xac};
static const uint8_t kDonorNodes[8] = {0x33, 0x61, 0x64, 0x47, 0x04, 0xdb, 0x18, 0x33};
static uint32_t g_ext[4] = {15, 4, 6, 6};     /* capacity +136, starting +140, from supply +144, spare +148 */
static float g_extErgo = -11.0f, g_extReload = 0.0f;   /* reload 0: the Sightliner's own */
static uintptr_t g_extReloadAt;               /* the Extended's reload member's data, once installed */
static uintptr_t g_stdAt[5];                  /* the Standard's delta: its four counts' data and its reload's */

static uint64_t g_h[10];
static int Table(void)
{
    uintptr_t holder = 0, table = 0;
    if (!Rd(g_game + DELTA_HOLDER_RVA, &holder, 8) || !Rd(holder + DELTA_TABLE_AT, &table, 8) || !Rd(table, g_h, sizeof g_h)) return 0;
    return g_h[1] >= 64 && g_h[1] <= 16384 && g_h[3] <= 10000 && g_h[5] <= 20000 && g_h[7] <= 100000 && g_h[9] <= 4000000;
}
/* The settings index of the one key row naming key; -1 none, -2 more than one or unreadable. */
static int64_t Settings(uint64_t key)
{
    int64_t found = -1;
    for (uint64_t i = 0; i < g_h[1]; i++)
    {
        uint8_t row[16];
        if (!Rd((uintptr_t)g_h[0] + i * 16, row, 16)) return -2;
        if (R64(row, 0) != key) continue;
        if (found >= 0) return -2;
        found = R32(row, 8);
    }
    return found >= (int64_t)g_h[3] ? -2 : found;
}
/* The data of one member of a settings (component type, member offset, size), or 0. */
static uintptr_t Member(int64_t settings, uint32_t type, uint32_t off, uint32_t size)
{
    uint32_t s[2];
    if (settings < 0 || !Rd((uintptr_t)g_h[2] + (uintptr_t)settings * 8, s, 8) || !s[0] || s[0] > 32 || (uint64_t)s[1] + s[0] > g_h[5]) return 0;
    for (uint32_t c = 0; c < s[0]; c++)
    {
        uint32_t comp[3];
        if (!Rd((uintptr_t)g_h[4] + (uintptr_t)(s[1] + c) * 12, comp, 12)) return 0;
        if (comp[0] != type) continue;
        if (!comp[2] || comp[2] > 128 || (uint64_t)comp[1] + comp[2] > g_h[7]) return 0;
        for (uint32_t k = 0; k < comp[2]; k++)
        {
            uint32_t m[3];
            if (!Rd((uintptr_t)g_h[6] + (uintptr_t)(comp[1] + k) * 12, m, 12)) return 0;
            if (m[0] == off) return m[1] == size && (uint64_t)m[2] + size <= g_h[9] ? (uintptr_t)g_h[8] + m[2] : 0;
        }
    }
    return 0;
}

typedef struct { uint32_t type, off, size; const void* vanilla; const void* value; size_t vanillaSize; } Want;
static int Deltas(void)
{
    if (!Table()) return 0;
    /* 2.19.14: the Standard needs a delta (the game reads the equipped magazine's settings without checking them: a key in
     * no row crashed it as the weapon was built, 2.19.12-13). It is the Justice Short's (211, key 986e6696b34b8902, its
     * model: no weapon of this build offers it), its values kept equal to the Sightliner's own records (StandardSync). */
    int64_t std = Settings(kMags[0].key);
    uint64_t stdModel = 0;
    if (std < 0 || !Rd(Member(std, C_CUSTOMIZATION, 128, 8), &stdModel, 8) || stdModel != kMags[0].model) return 0;
    static const uint32_t kStdOff[4] = {136, 140, 144, 148};
    for (int i = 0; i < 4; i++) if (!(g_stdAt[i] = Member(std, C_MAGAZINE, kStdOff[i], 4))) return 0;
    if (!(g_stdAt[4] = Member(std, 113u, 56, 4))) return 0;
    int64_t ext = Settings(EXT_DONOR), justice = Settings(JUSTICE_STANDARD_KEY);
    if (ext < 0 || justice < 0 || ext == justice) return 0;
    /* the Justice Standard's members the Extended takes as they are (ergonomics' neighbours) */
    uintptr_t j956 = Member(justice, C_WEAPONDATA, 956, 4), j964 = Member(justice, C_WEAPONDATA, 964, 56);
    uint8_t justice956[4], justice964[56];
    if (!Rd(j956, justice956, 4) || !Rd(j964, justice964, 56)) return 0;
    /* the Sightliner's own reload */
    float reload = g_extReload;
    if (reload <= 0)
    {
        uint32_t stride = 0;
        uint64_t e = sightliner_entity();
        uintptr_t at = e ? g_hf->component_record("WeaponReloadComponentData", e, &stride) : 0;
        if (!at || stride < 60 || !Rd(at + 56, &reload, 4)) return 0;
    }
    static const uint32_t v136 = 23, v140 = 4, v144 = 5, v148 = 5;
    static const float vErgo = -5.0f, vReload = 1.5f;
    static const uint64_t vModel = EXT_DONOR, model = JUSTICE_STANDARD_KEY;
    uint8_t nodes[96] = {0}, donorNodes[96] = {0};
    memcpy(nodes, kNodes, sizeof kNodes);
    memcpy(donorNodes, kDonorNodes, sizeof kDonorNodes);
    const Want want[] = {
        {C_MAGAZINE, 136, 4, &v136, &g_ext[0], 4}, {C_MAGAZINE, 140, 4, &v140, &g_ext[1], 4},
        {C_MAGAZINE, 144, 4, &v144, &g_ext[2], 4}, {C_MAGAZINE, 148, 4, &v148, &g_ext[3], 4},
        {C_CUSTOMIZATION, 128, 8, &vModel, &model, 8}, {C_CUSTOMIZATION, 4736, 96, donorNodes, nodes, 96},
        {C_WEAPONDATA, 956, 4, justice956, justice956, 4}, {C_WEAPONDATA, 960, 4, &vErgo, &g_extErgo, 4},
        {C_WEAPONDATA, 964, 56, justice964, justice964, 56}, {113u, 56, 4, &vReload, &reload, 4},
    };
    uintptr_t at[sizeof want / sizeof want[0]];
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++)
        if (!(at[i] = Member(ext, want[i].type, want[i].off, want[i].size))) return 0;
    int wrote = 0, kept = 0, already = 0;
    for (size_t i = 0; i < sizeof want / sizeof want[0]; i++)
    {
        uint8_t now[96];
        if (!Rd(at[i], now, want[i].size)) return 0;
        if (!memcmp(now, want[i].value, want[i].size)) { already++; continue; }
        if (memcmp(now, want[i].vanilla, want[i].size)) { kept++; continue; }   /* changed by the stats pass (the editor) */
        if (g_hf->write(at[i], want[i].value, want[i].size) != 0) return 0;
        wrote++;
    }
    g_extReloadAt = g_extReload <= 0 ? at[9] : 0;
    g_hf->log(g_mod, "R-40 magazines: Extended in settings %lld (key %016llx) in place: %d values written, %d already, %d left as the "
        "stats file has them; the Standard in settings %lld (key %016llx) follows the Sightliner's own records; the delta table is not moved",
        (long long)ext, (unsigned long long)EXT_DONOR, wrote, already, kept, (long long)std, (unsigned long long)kMags[0].key);
    return 1;
}

/* The Standard's delta follows the Sightliner's own records (its editor page's Ammunition rows): counts and reload. */
static void StandardSync(void)
{
    uint32_t stride = 0, mine[4], delta[4];
    uint64_t e = sightliner_entity();
    uintptr_t mag = e && g_stdAt[0] ? g_hf->component_record("WeaponMagazineComponentData", e, &stride) : 0;
    if (mag && stride >= 152 && Rd(mag + 136, mine, 16))
        for (int i = 0; i < 4; i++)
            if (Rd(g_stdAt[i], &delta[i], 4) && delta[i] != mine[i]) g_hf->write(g_stdAt[i], &mine[i], 4);
    uintptr_t rel = e && g_stdAt[4] ? g_hf->component_record("WeaponReloadComponentData", e, &stride) : 0;
    float r = 0, d = 0;
    if (rel && stride >= 60 && Rd(rel + 56, &r, 4) && Rd(g_stdAt[4], &d, 4) && r != d) g_hf->write(g_stdAt[4], &r, 4);
}

/* 2.23.3: its iron sights are a copy of the REFLEX SIGHT (2.23.2) whose settings HellForge keeps under the iron sights'
 * model's name (e7432ce29fd4d8d3, its add_path). The reflex's settings also set the optic's crosshair (customization
 * +0xA8: 0, 0.2), its red dot; the live iron sights set none. So the copy's crosshair is the Sightliner's own (its record's
 * +0xA8, what it has with no optic). HellForge makes its deltas again when the game reloads: checked every 2 s. */
uint32_t sightliner_iron(void);
static void IronCrosshair(void)
{
    static int said;
    if (!sightliner_iron() || !Table()) return;
    int64_t set = Settings(0xE7432CE29FD4D8D3ull);
    uintptr_t at = set >= 0 ? Member(set, C_CUSTOMIZATION, 0xA8, 8) : 0;
    uint32_t stride = 0;
    uint64_t e = sightliner_entity();
    uintptr_t rec = e ? g_hf->component_record("WeaponCustomizationComponentData", e, &stride) : 0;
    uint8_t now[8], own[8];
    if (!at || !rec || stride < 0xB0 || !Rd(at, now, 8) || !Rd(rec + 0xA8, own, 8)) { if (!said++) g_hf->log(g_mod, "R-40 iron sights: their crosshair setting was not found: the reflex's red dot stays"); return; }
    /* 2.23.4: its model too. HellForge puts the mod's unit in place of the base's only where the base's settings hold the
     * base's own key, and the REFLEX SIGHT's model is not named so in this build: the copy kept the reflex sight, frame
     * and all. Its optic unit setting (customization +0x78) is set to the iron sights' model here. */
    {
        static int told;
        const uint64_t iron = 0xE7432CE29FD4D8D3ull;
        uintptr_t unitAt = Member(set, C_CUSTOMIZATION, 0x78, 8);
        uint64_t was = 0;
        if (!unitAt || !Rd(unitAt, &was, 8)) { if (!told++) g_hf->log(g_mod, "R-40 iron sights: their model setting was not found: the reflex sight's model stays"); }
        else if (was != iron && g_hf->write(unitAt, &iron, 8) == 0 && told++ < 3)
            g_hf->log(g_mod, "R-40 iron sights: their model %016llx (the reflex sight) -> %016llx (the live Sightliner's iron sights)", (unsigned long long)was, (unsigned long long)iron);
    }
    if (!memcmp(now, own, 8)) return;
    if (g_hf->write(at, own, 8) == 0 && said++ < 3)
    {
        float a[2], b[2];
        memcpy(a, now, 8); memcpy(b, own, 8);
        g_hf->log(g_mod, "R-40 iron sights: their crosshair %.2f %.2f (the reflex's red dot) -> %.2f %.2f (the Sightliner's own)", (double)a[0], (double)a[1], (double)b[0], (double)b[1]);
    }
}

/* The Extended's reload follows the Sightliner's own (its page's reload row), as the live game's magazines carry none. */
static void ExtendedSync(void)
{
    uint32_t stride = 0;
    uint64_t e = sightliner_entity();
    uintptr_t at = g_extReloadAt && e ? g_hf->component_record("WeaponReloadComponentData", e, &stride) : 0;
    float mine = 0, ext = 0;
    if (!at || stride < 60 || !Rd(at + 56, &mine, 4) || !Rd(g_extReloadAt, &ext, 4) || mine == ext) return;
    g_hf->write(g_extReloadAt, &mine, 4);
}

/* ---- catalogue --------------------------------------------------------------------------------------------------- */
static const char* g_why;
static int Catalogue(void)
{
    /* the catalogue's place: vanilla (1), moved by HellForge (2), or neither: refused (the log names the step) */
    if (hfsm_init(g_game) < 1) { g_why = "the catalogue is not where it was expected"; return 0; }
    uintptr_t manager = 0;
    uint32_t n = 0, weapon = sightliner_loadout();
    if (!weapon) { g_why = "the Sightliner has no loadout id"; return 0; }
    if (!Rd(g_game + CATALOGUE_RVA, &manager, 8) || !Rd(manager + CAT_COUNT, &n, 4) || !n) { g_why = "the catalogue was not read"; return 0; }
    if (n + 2 >= CAT_MAX) { g_why = "the catalogue is full"; return 0; }
    uint8_t* rows = (uint8_t*)malloc((size_t)n * 24);
    if (!rows || !Rd(manager + CAT_ROWS, rows, (size_t)n * 24)) { free(rows); g_why = "the catalogue rows were not read"; return 0; }
    int donor = -1, extraHave[NEXTRA] = {0};
    for (uint32_t i = 0; i < n; i++)
    {
        const uint8_t* r = rows + (size_t)i * 24;
        uint32_t item = R32(r, 8);
        for (int e = 0; e < NEXTRA; e++) if (R32(r, 4) == Child(kExtra[e], weapon)) extraHave[e] = 1;
        if (item == kMags[0].id || item == kMags[1].id) { free(rows); g_why = "the magazines are already in the catalogue (another mod or HellForge added them)"; return 0; }
        if (item != DONOR_ITEM) continue;
        uint32_t dist = R32(r, 12);
        if (!dist || dist > i || R32(r, 16) != dist || R32(r, 20) || R32(r, 0) >= n) continue;
        const uint8_t* parent = rows + (size_t)(i - dist) * 24;
        if (R32(parent, 8) != weapon || R32(parent, 12) || R32(r, 4) != Child(DONOR_ITEM, weapon)) continue;
        donor = (int)i;
    }
    if (donor < 0) { free(rows); g_why = "no row of the Sightliner's to copy (its 10x scope under it) was found"; return 0; }
    uint32_t parent = (uint32_t)donor - R32(rows + (size_t)donor * 24, 12);
    uint8_t add[(2 + NEXTRA) * 24];
    uint32_t k = 0;
    for (int m = 0; m < 2 + NEXTRA; m++)
    {
        uint32_t item = m < 2 ? kMags[m].id : kExtra[m - 2];
        if (m >= 2 && (!g_extraDef[m - 2] || extraHave[m - 2])) continue;
        uint8_t* e = add + k * 24;
        memcpy(e, rows + (size_t)donor * 24, 24);
        uint32_t mix = Child(item, weapon), next = n + k, dist = next - parent;
        memcpy(e + 4, &mix, 4);
        memcpy(e + 8, &item, 4);
        memcpy(e + 12, &dist, 4);
        memcpy(e + 16, &dist, 4);
        k++;
    }
    if (n + k >= CAT_MAX) { free(rows); g_why = "no room after the catalogue"; return 0; }
    free(rows);
    uint8_t unused[(2 + NEXTRA) * 24];
    uint32_t check = 0;
    /* the rows after the last must be unused: the extras' only if there is room for them (else they are left out) */
    if (!Rd(manager + CAT_ROWS + (size_t)n * 24, unused, (size_t)k * 24)) { g_why = "the rows after the catalogue were not read"; return 0; }
    for (size_t i = 48; i < (size_t)k * 24; i++) if (unused[i]) { k = 2; memset(g_extraDef, 0, sizeof g_extraDef); break; }
    for (size_t i = 0; i < 48; i++) if (unused[i]) { g_why = "the rows after the catalogue are in use"; return 0; }
    if (!Rd(manager + CAT_COUNT, &check, 4) || check != n) { g_why = "the catalogue changed while it was read"; return 0; }
    if (g_hf->write(manager + CAT_ROWS + (size_t)n * 24, add, (size_t)k * 24) != 0) { g_why = "HellForge refused the write"; return 0; }
    uint32_t total = n + k;
    if (k > 2) g_hf->log(g_mod, "R-40 attachments: %u catalogue row(s) for the live Sightliner's 2x red dot and Drake brake", k - 2);
    return g_hf->write(manager + CAT_COUNT, &total, 4) == 0;
}

/* ---- mastery (its reward list), the armory list and the menu ----------------------------------------------------- */
typedef uintptr_t (*MasteryFn)(uint32_t);
typedef void (*MenuFn)(void*, void*);
static MasteryFn g_nextMastery;
static MenuFn g_nextMenu;
static uintptr_t g_masterySource, g_masteryCopy;
static uint8_t g_rewardTemplate[12];
static uintptr_t Prepared(uint32_t id, uintptr_t original)
{
    if (!g_installed || !original || id != sightliner_loadout()) return original;
    if (g_masteryCopy && g_masterySource == original) return g_masteryCopy;
    uint8_t* root = (uint8_t*)malloc(112);
    if (!root || !Rd(original, root, 112)) { free(root); return original; }
    uint64_t levels = R64(root, 96), count = R64(root, 104);
    if (!levels || !count || count > 64) { free(root); return original; }
    uint8_t* lv = (uint8_t*)malloc((size_t)count * 0x848);
    if (!lv || !Rd((uintptr_t)levels, lv, (size_t)count * 0x848)) { free(root); free(lv); return original; }
    int added = 0;
    for (uint64_t i = 0; i < count && !added; i++)
    {
        uint8_t* level = lv + i * 0x848;
        uint64_t rp = R64(level, 0x828), rn = R64(level, 0x830);
        if (rn > 64) continue;
        for (uint64_t j = 0; j < rn; j++)
        {
            uint8_t r[12];
            if (!Rd((uintptr_t)rp + j * 12, r, 12)) break;
            if (R32(r, 4) != Child(DONOR_ITEM, id)) continue;
            uint8_t* old = (uint8_t*)malloc((size_t)rn * 12);
            uint8_t* list = (uint8_t*)malloc((size_t)(rn + 2 + NEXTRA) * 12);
            if (!old || !list || !Rd((uintptr_t)rp, old, (size_t)rn * 12)) { free(old); free(list); break; }
            /* 2.20.0: the R-63CS's level 1 muzzles out; the magazines and the live Sightliner's 2x and Drake brake in */
            uint64_t k = 0;
            int dropped = 0;
            for (uint64_t q = 0; q < rn; q++)
            {
                uint32_t mix = R32(old, q * 12 + 4);
                if (mix == Child(kDropRewards[0], id) || mix == Child(kDropRewards[1], id)) { dropped++; continue; }
                memcpy(list + k * 12, old + q * 12, 12);
                k++;
            }
            free(old);
            memcpy(g_rewardTemplate, r, 12);
            for (int m = 0; m < 2 + NEXTRA; m++)
            {
                if (m >= 2 && !g_extraDef[m - 2]) continue;
                if (m >= 2 && kExtraLevel[m - 2] && count >= kExtraLevel[m - 2]) continue;   /* 2.22.1: at its own level (below) */
                uint8_t* e = list + k * 12;
                memcpy(e, r, 12);
                uint32_t mix = Child(m < 2 ? kMags[m].id : kExtra[m - 2], id);
                memcpy(e + 4, &mix, 4);
                k++;
            }
            g_hf->log(g_mod, "R-40 attachments: its mastery's level %llu: %d of the R-63CS's muzzles out, the magazines%s in",
                (unsigned long long)(i + 1), dropped, g_extraDef[1] ? ", its own muzzle" : "");
            uint64_t p = (uint64_t)(uintptr_t)list;
            memcpy(level + 0x828, &p, 8);
            memcpy(level + 0x830, &k, 8);
            added = 1;
            break;
        }
    }
    if (!added) { free(root); free(lv); return original; }
    /* 2.22.1: the 2x red dot a reward of level 22, 2.23.0 the iron sight of level 9 (the live game's), so the 10x stays its
     * starting optic */
    for (int e = 0; e < NEXTRA; e++)
    {
        uint32_t lvl = kExtraLevel[e];
        if (!g_extraDef[e] || !lvl || count < lvl) continue;
        uint8_t* level = lv + (lvl - 1) * 0x848;
        uint64_t rp = R64(level, 0x828), rn = R64(level, 0x830);
        uint8_t* list = rn <= 64 ? (uint8_t*)malloc((size_t)(rn + 1) * 12) : NULL;
        if (list && (!rn || Rd((uintptr_t)rp, list, (size_t)rn * 12)))
        {
            memcpy(list + rn * 12, g_rewardTemplate, 12);
            uint32_t mix = Child(kExtra[e], id);
            memcpy(list + rn * 12 + 4, &mix, 4);
            uint64_t p = (uint64_t)(uintptr_t)list, k = rn + 1;
            memcpy(level + 0x828, &p, 8);
            memcpy(level + 0x830, &k, 8);
            g_hf->log(g_mod, "R-40 attachments: %08x is level %u's reward", kExtra[e], lvl);
        }
        else free(list);
    }
    uint64_t lp = (uint64_t)(uintptr_t)lv;
    memcpy(root + 96, &lp, 8);
    g_masterySource = original;
    g_masteryCopy = (uintptr_t)root;
    g_hf->log(g_mod, "R-40 magazines: the Sightliner's mastery copy lists them with its 10x scope");
    return g_masteryCopy;
}
static uintptr_t MasteryDetour(uint32_t id) { return Prepared(id, g_nextMastery(id)); }

/* called by r40_sightliner.c's list detour for the Sightliner after the native list (and its grip filter) */
void sl_mags_list(uintptr_t* rows, uint32_t* count, uint32_t capacityBefore, int knownBefore)
{
    if (!g_installed || !rows || !count) return;
    uintptr_t p = 0;
    uint32_t n = 0;
    if (!Rd((uintptr_t)rows, &p, 8) || !Rd((uintptr_t)count, &n, 4) || !p || n > 512) return;
    uint32_t capacity = knownBefore ? capacityBefore : g_totalDefs;
    int have[2 + NEXTRA] = {0}, magazines = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t item = 0;
        if (!Rd(p + (uintptr_t)i * 88 + 8, &item, 4)) return;
        if (item == kMags[0].id) have[0] = 1;
        if (item == kMags[1].id) have[1] = 1;
        for (int e = 0; e < NEXTRA; e++) if (item == kExtra[e]) have[2 + e] = 1;
        if (item == DONOR_ITEM) magazines = 1;   /* the whole list (optics with it), not one slot's */
    }
    if (!magazines) return;
    for (int m = 0; m < 2 + NEXTRA; m++)
    {
        uintptr_t from = m < 2 ? g_newDef[m] : g_extraDef[m - 2];
        if (have[m] || !from || n >= capacity) continue;
        uint8_t def[88];
        if (!Rd(from, def, 88) || g_hf->write(p + (uintptr_t)n * 88, def, 88) != 0) return;
        n++;
    }
    g_hf->write((uintptr_t)count, &n, 4);
}

/* 2.22.0: the customize screen's list without its underbarrel section, as the LAS-55 Partisan's (laser-dmr custlist.c):
 * BuildCustomizationList's screen keeps its entries at +0x40 (24 bytes: the attachment item, flags, unlock level, cost)
 * and their count at +0x3C, which it reads for the screen. The Sightliner's underbarrel entries (slot 1: No Underbarrel,
 * which the armory list keeps so its slot is never empty, 2.19.4) are taken out of that list and the count lowered with
 * it, so the live Sightliner's look: no underbarrel section. An entry with no item is kept as the game left it. */
#define SCREEN_COUNT 0x3Cu
#define SCREEN_ENTRIES 0x40u
#define SCREEN_ENTRY 24u
/* 2.23.0: the screen as the live Sightliner's: optics the 10x, 1.5x red dot (3), iron sight (9), 4x (18), 2x red dot (22);
 * magazines Short and Extended (13); no underbarrel or muzzle section. The R-63CS's reflex, holographic and reflex MKII
 * sights (its mastery package's, which the armory list leaves out already) are taken out of the screen too, the shown
 * levels are the live game's, and each section is in level order. */
static const struct { uint32_t item, level; } kLiveLevel[] = {
    {0x67E0A480u, 1}, {0x661DF57Bu, 3}, {0x589115C3u, 9}, {0x3A4EB80Bu, 9}, {0xE8C28B34u, 18}, {0x322A9233u, 22}, {0x5335D215u, 1},
    {0x64378278u, 13}};
/* 2.23.1: what the mod adds (the 2x, the iron sights, the Extended magazine) is owned with the weapon (catalogue rows as its
 * 10x scope's), so the screen showed them unlocked at any level. Each is shown locked, at its live level, while the
 * Sightliner's own unlocks show its mastery below that level: the lowest level among its own locked entries. */
static int IsAdded(uint32_t id) { return id == 0x322A9233u || id == 0x589115C3u || id == 0x3A4EB80Bu || id == 0x64378278u; }
static const uint32_t kNotLive[] = {0xB7303DA1u, 0x4672A011u, 0xE790FA4Fu};

/* 2.24.8: HellForge 0.5 nightlies from 21 Nov 2026 (43e9b36, PR #498 "customize list") build the screen's list in a
 * frame of their own with room for 127 cards, hand the UI the frame's list, and copy the first 64 entries back into the
 * screen only for the code that still walks it. Mods' hooks always run before HellForge's own, so this hook's screen is
 * the game's: filtering it alone left the frame, the list the screen shows, unfiltered (the R-63CS's grips and muzzles,
 * so the underbarrel and muzzle sections, came back). The frame is found by what HellForge gives it
 * (customize_list.c): a private allocation whose first committed run is 0x8000 bytes, with the screen's weapon id at
 * +0x10, the same item block at +0x8E8D00 (the build's, copied back to the screen), and the screen's entries (its copy).
 * Found frames are kept per screen; with none (an older HellForge, or HELLFORGE_CUSTOMIZE_LIST=0) the screen is the
 * list the UI shows, as before. */
#define CL_COMMIT_BYTES 0x8000u
#define CL_BLOCK_AT 0x8E8D00u
#define CL_MAX 127u
#define SCREEN_WEAPON 0x10u
static struct { uintptr_t screen, frame; } g_frames[8];
static unsigned g_frameNext;
static int FrameMatches(uintptr_t frame, uintptr_t screen)
{
    uint8_t a[12], b[12];
    uint32_t wa = 0, wb = 0, n = 0, m = 0;
    static uint8_t ea[64 * SCREEN_ENTRY], eb[64 * SCREEN_ENTRY];
    if (!Rd(screen + SCREEN_WEAPON, &wa, 4) || !Rd(frame + SCREEN_WEAPON, &wb, 4) || wa != wb) return 0;
    if (!Rd(screen + CL_BLOCK_AT, a, 12) || !Rd(frame + CL_BLOCK_AT, b, 12) || memcmp(a, b, 12) || !R64(a, 0)) return 0;
    if (!Rd(screen + SCREEN_COUNT, &n, 4) || !Rd(frame + SCREEN_COUNT, &m, 4) || m > CL_MAX || n > 64) return 0;
    if (n != (m < 64 ? m : 64u)) return 0;
    if (n && (!Rd(screen + SCREEN_ENTRIES, ea, (size_t)n * SCREEN_ENTRY) || !Rd(frame + SCREEN_ENTRIES, eb, (size_t)n * SCREEN_ENTRY) ||
        memcmp(ea, eb, (size_t)n * SCREEN_ENTRY))) return 0;
    return 1;
}
static uintptr_t FindFrame(uintptr_t screen)
{
    static int said;
    for (int i = 0; i < 8; i++)
        if (g_frames[i].screen == screen && g_frames[i].frame && FrameMatches(g_frames[i].frame, screen)) return g_frames[i].frame;
    MEMORY_BASIC_INFORMATION mbi;
    uintptr_t p = 0x10000;
    unsigned regions = 0;
    while (VirtualQuery((void*)p, &mbi, sizeof mbi) == sizeof mbi && regions++ < 200000)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE && mbi.BaseAddress == mbi.AllocationBase &&
            mbi.RegionSize == CL_COMMIT_BYTES && base != screen && FrameMatches(base, screen))
        {
            unsigned slot = g_frameNext++ % 8u;
            for (int i = 0; i < 8; i++) if (g_frames[i].screen == screen) slot = (unsigned)i;
            g_frames[slot].screen = screen;
            g_frames[slot].frame = base;
            if (said++ < 2) g_hf->log(g_mod, "R-40 attachments: HellForge's longer customize list found (frame %p for screen %p, %u regions looked at)", (void*)base, (void*)screen, regions);
            return base;
        }
        uintptr_t next = base + mbi.RegionSize;
        if (next <= p) break;
        p = next;
    }
    if (said++ < 2) g_hf->log(g_mod, "R-40 attachments: no HellForge customize list frame (an older HellForge, or HELLFORGE_CUSTOMIZE_LIST=0): the screen's own list is the one shown");
    return 0;
}

static void NoUnderbarrel(uintptr_t screen)
{
    static uint8_t e[CL_MAX + 1][SCREEN_ENTRY], kept[CL_MAX + 1][SCREEN_ENTRY];
    static uint32_t slotOf[CL_MAX + 1];
    static int said;
    uint32_t c = 0, k = 0;
    if (!Rd(screen + SCREEN_COUNT, &c, 4) || !c || c > CL_MAX || !Rd(screen + SCREEN_ENTRIES, e, (size_t)c * SCREEN_ENTRY)) return;
    int changed = 0;
    uint32_t lowestLocked = 0xFFFFFFFFu;   /* the lowest level among its own locked entries (as the game built them) */
    for (uint32_t i = 0; i < c; i++)
    {
        uint64_t item = R64(e[i], 0);
        uint32_t id = 0;
        if (!item || !Rd((uintptr_t)item + 8, &id, 4) || IsAdded(id)) continue;
        if (!(R32(e[i], 8) & 0x100u) && R32(e[i], 12) > 1 && R32(e[i], 12) < lowestLocked) lowestLocked = R32(e[i], 12);
    }
    for (uint32_t i = 0; i < c; i++)
    {
        uint64_t item = R64(e[i], 0), slots = 0;
        uint32_t n = 0, slot = 0, id = 0;
        if (item)
        {
            Rd((uintptr_t)item + 8, &id, 4);
            if (Rd((uintptr_t)item + 0x30, &slots, 8) && Rd((uintptr_t)item + 0x38, &n, 4) && n && slots) Rd((uintptr_t)slots, &slot, 4);
        }
        if ((slot == 1 && !g_keepUnderbarrelSection) || (slot == 4 && !g_keepMuzzleSection)) { changed = 1; continue; }
        int out = 0;
        for (unsigned j = 0; j < sizeof kNotLive / sizeof kNotLive[0]; j++) if (id == kNotLive[j]) out = 1;
        if (out) { changed = 1; continue; }
        for (unsigned j = 0; j < sizeof kLiveLevel / sizeof kLiveLevel[0]; j++)
            if (id == kLiveLevel[j].item && R32(e[i], 12) != kLiveLevel[j].level) { memcpy(e[i] + 12, &kLiveLevel[j].level, 4); changed = 1; }
        /* added and above its mastery: locked (not if it is the one fitted) */
        if (IsAdded(id) && R32(e[i], 12) >= lowestLocked && (R32(e[i], 8) & 0x100u) && !(R32(e[i], 8) & 1u))
        {
            uint32_t f = R32(e[i], 8) & ~0x100u;
            memcpy(e[i] + 8, &f, 4);
            changed = 1;
        }
        if (said < 1) g_hf->log(g_mod, "R-40 screen: entry %08x slot %u flags %03x level %u (lowest locked of its own: %u)", id, slot, R32(e[i], 8), R32(e[i], 12), lowestLocked);
        slotOf[k] = item ? slot : 0xFFFFFFFFu;
        memcpy(kept[k++], e[i], SCREEN_ENTRY);
    }
    /* in level order within each slot's run (a stable insertion sort; entries of different slots keep their order) */
    for (uint32_t i = 1; i < k; i++)
        for (uint32_t j = i; j > 0 && slotOf[j] == slotOf[j - 1] && slotOf[j] != 0xFFFFFFFFu && R32(kept[j], 12) < R32(kept[j - 1], 12); j--)
        {
            uint8_t t[SCREEN_ENTRY];
            uint32_t ts = slotOf[j];
            memcpy(t, kept[j], SCREEN_ENTRY); memcpy(kept[j], kept[j - 1], SCREEN_ENTRY); memcpy(kept[j - 1], t, SCREEN_ENTRY);
            slotOf[j] = slotOf[j - 1]; slotOf[j - 1] = ts;
            changed = 1;
        }
    if (!changed) return;
    static const uint8_t zero[(CL_MAX + 1) * SCREEN_ENTRY];
    if (g_hf->write(screen + SCREEN_COUNT, &k, 4) == 0 && g_hf->write(screen + SCREEN_ENTRIES, kept, (size_t)k * SCREEN_ENTRY) == 0 &&
        (k == c || g_hf->write(screen + SCREEN_ENTRIES + (uintptr_t)k * SCREEN_ENTRY, zero, (size_t)(c - k) * SCREEN_ENTRY) == 0) && said++ < 2)
        g_hf->log(g_mod, "R-40 attachments: the customize screen as the live Sightliner's (%u of %u entries kept, its count set, live levels)", k, c);
}

static void AddedFlags(uintptr_t objectAt);
static void MenuDetour(void* object, void* selection)
{
    g_nextMenu(object, selection);
    if (!object) return;
    uint32_t weapon = 0;
    /* 2.23.2: the added rows' flags first (owned, as the 10x scope's), then the screen's layout, which locks what is above
     * the Sightliner's mastery: 2.23.1 laid it out first and the flags step then unlocked them all again */
    int mine = selection && Rd((uintptr_t)selection, &weapon, 4) && weapon && weapon == sightliner_loadout();
    /* 2.24.8: HellForge's frame (the list the UI shows) first, while the screen still holds its copy to find it by */
    uintptr_t frame = mine ? FindFrame((uintptr_t)object) : 0;
    if (frame)
    {
        if (g_installed) AddedFlags(frame);
        NoUnderbarrel(frame);
    }
    if (g_installed) AddedFlags((uintptr_t)object);
    if (mine) NoUnderbarrel((uintptr_t)object);
}
static void AddedFlags(uintptr_t objectAt)
{
    void* object = (void*)objectAt;
    uint32_t n = 0;
    if (!Rd((uintptr_t)object + 0x3C, &n, 4) || n > CL_MAX) return;
    uintptr_t mine[2 + NEXTRA] = {0};
    for (uint32_t i = 0; i < n; i++)
    {
        uintptr_t row = (uintptr_t)object + 0x40 + (uintptr_t)i * 24, def = 0;
        uint32_t item = 0;
        if (!Rd(row, &def, 8) || !def || !Rd(def + 8, &item, 4)) return;
        if (item == DONOR_ITEM)
        {
            uint8_t f[2];
            if (Rd(row + 9, f, 2) && f[0] <= 1 && f[1] <= 1) { memcpy(g_scopeFlags, f, 2); g_haveFlags = 1; }
        }
        if (item == kMags[0].id) mine[0] = row;
        if (item == kMags[1].id) mine[1] = row;
        for (int e = 0; e < NEXTRA; e++) if (item == kExtra[e] && g_extraDef[e]) mine[2 + e] = row;
    }
    for (int m = 0; m < 2 + NEXTRA; m++) if (mine[m] && g_haveFlags) g_hf->write(mine[m] + 9, g_scopeFlags, 2);
}

/* ---- the Sightliner's own record: Standard its default magazine ----------------------------------------------------
 * The default list (+0x00: ten {slot u32, item u32}, ending at the first slot 0) is read whole and written whole:
 * HellForge has already changed the copy's list (the default ammunition entry removed, the rest moved up), so no entry is
 * at a fixed place (2.19.0 wrote the Standard id into the Internals entry). The magazine default is set (replaced, or
 * added before the end) and any entry naming the new magazines in another slot is cleared. The slot list is left as it
 * is: a saved customization keeps its choices by the slot list's positions (2.19.0 and 2.19.1 dropped the underbarrel
 * slot, the paint slot took its place, the saved underbarrel was read as a paint scheme and the customise menu crashed).
 * The underbarrel stays as a slot; r40_sightliner.c's list filter leaves only "no underbarrel" in it. */
static int IsMag(uint32_t item) { return item == kMags[0].id || item == kMags[1].id; }

/* 2.19.12: the Standard's values are the Sightliner's own records: its magazine counts (10, 6 at the
 * start, 8 from a resupply, 8 at most; the copy holds the R-63CS's), set while they are still the R-63CS's (an editor
 * value is left), and its round nodes (the Justice Short's, as the live magazine's delta gives them). */
static void OwnValues(void)
{
    uint32_t stride = 0, base = 0;
    uint64_t e = sightliner_entity();
    uintptr_t at = e ? g_hf->component_record("WeaponMagazineComponentData", e, &stride) : 0;
    uintptr_t r63 = g_hf->component_record("WeaponMagazineComponentData", 0x4C786785C79D44E7ull, &base);   /* R-63CS */
    uint32_t mine[4], theirs[4];
    const uint32_t want[4] = {kMags[0].capacity, kMags[0].start, kMags[0].refill, kMags[0].most};
    if (!at || !r63 || at == r63 || stride < 152 || base < 152 || !Rd(at + 136, mine, 16) || !Rd(r63 + 136, theirs, 16))
        g_hf->log(g_mod, "R-40 magazines: no magazine record of its own: the Standard keeps the R-63CS's counts");
    else if (!memcmp(mine, want, 16)) {}
    else if (memcmp(mine, theirs, 16))
        g_hf->log(g_mod, "R-40 magazines: its magazine record holds %u/%u/%u/%u (the editor's): left as it is", mine[0], mine[1], mine[2], mine[3]);
    else if (g_hf->write(at + 136, want, 16) == 0)
        g_hf->log(g_mod, "R-40 magazines: the Standard's counts on its own record: %u rounds, %u/%u/%u (were the R-63CS's %u, %u/%u/%u)",
            want[0], want[1], want[2], want[3], theirs[0], theirs[1], theirs[2], theirs[3]);
    at = e ? g_hf->component_record("WeaponCustomizationComponentData", e, &stride) : 0;
    uint8_t nodes[96], now[96];
    memset(nodes, 0, sizeof nodes);
    memcpy(nodes, kNodes, sizeof kNodes);
    if (!at || stride < 4736 + 96 || !Rd(at + 4736, now, 96) || !memcmp(now, nodes, 96)) return;
    for (int i = 8; i < 96; i++) if (now[i]) { g_hf->log(g_mod, "R-40 magazines: its round nodes are not the reviewed ones: left"); return; }
    g_hf->write(at + 4736, nodes, 96);
}
static void OwnRecord(void)
{
    uint32_t stride = 0;
    uint64_t e = sightliner_entity();
    uintptr_t at = e ? g_hf->component_record("WeaponCustomizationComponentData", e, &stride) : 0;
    uint32_t def[20], slots[10];
    if (!at || stride < 0x78 || g_hf->read(at, def, sizeof def) != 0 || g_hf->read(at + 0x50, slots, sizeof slots) != 0)
    { g_hf->log(g_mod, "R-40 magazines: no customization record of its own: its default is unchanged"); return; }
    int hasMagSlot = 0;
    for (int i = 0; i < 10 && slots[i]; i++) if (slots[i] == 5) hasMagSlot = 1;
    if (!hasMagSlot) { g_hf->log(g_mod, "R-40 magazines: its slot list has no magazine slot: its default is unchanged"); return; }
    uint32_t out[20] = {0}, n = 0;
    int magazine = 0;
    for (int i = 0; i < 10 && def[2 * i]; i++)
    {
        uint32_t slot = def[2 * i], item = def[2 * i + 1];
        if (slot > 9) { g_hf->log(g_mod, "R-40 magazines: its default list is not the reviewed one (slot %u): unchanged", slot); return; }
        if (slot == 5) { item = kMags[0].id; magazine = 1; }
        else if (slot == 4 && sightliner_muzzle()) item = sightliner_muzzle();   /* 2.22.1: its own muzzle */
        else if (IsMag(item)) item = 0;                             /* a wrong place (2.19.0) */
        out[2 * n] = slot;
        out[2 * n + 1] = item;
        n++;
    }
    if (!magazine)
    {
        if (n >= 10) { g_hf->log(g_mod, "R-40 magazines: its default list is full: unchanged"); return; }
        out[2 * n] = 5;
        out[2 * n + 1] = kMags[0].id;
        n++;
    }
    int ok = g_hf->write(at, out, sizeof out) == 0;
    g_hf->log(g_mod, "R-40 magazines: its default list %s: %u defaults (magazine Standard); its slot list unchanged",
        ok ? "written" : "could not be written", n);
}

/* The Extended magazine's model (462fc89d4903b33d, with its bones) is in data/2404fa21fe49c32d.patch_1 since 2.19.5, beside
 * the Standard's (986e6696b34b8902): they share their material and textures. In this build it is only in the Justice
 * Standard magazine's archive b60a5080bcdc100f, which the game loads by that magazine's id and which is not a package
 * HellForge can load (2.19.3 and 2.19.4 tried). */

static void Install(HfMod* mod)
{
    g_game = (uintptr_t)GetModuleHandleA("game.dll");
    if (!g_game) return;
    int pins = g_hf->size > offsetof(HfApi, code_matches) && g_hf->code_matches &&
               g_hf->code_matches(g_game + MASTERY_RVA, "48 83 EC 28 E8 57 2C FF FF 8B D0 48 8B 05") &&
               g_hf->code_matches(g_game + MENU_RVA, "40 53 41 56 41 57 48 81 EC 20 01 00 00 48 8B 05");
    if (!pins) { g_failed = 1; g_hf->log(mod, "R-40 magazines: the armory's code is not the reviewed one: no magazine choices"); return; }
    if (sightliner_muzzle()) kExtra[1] = sightliner_muzzle();
    if (sightliner_iron()) kExtra[2] = sightliner_iron();
    const char* step = "definitions";
    int ok = Definitions();
    if (ok) { step = "deltas"; ok = Deltas(); }
    if (ok) { step = "catalogue"; ok = Catalogue(); }
    if (ok)
    {
        step = "hooks";
        ok = g_hf->hook_ex(mod, g_game + MASTERY_RVA, (void*)MasteryDetour, (void**)&g_nextMastery, 0) == 0 &&
             g_hf->hook_ex(mod, g_game + MENU_RVA, (void*)MenuDetour, (void**)&g_nextMenu, 0) == 0;
    }
    g_failed = !ok;
    g_installed = ok;
    if (!ok) { g_hf->log(mod, "R-40 magazines: not added (the %s step refused%s%s); the Sightliner keeps no magazine choice", step, g_why ? ": " : "", g_why ? g_why : ""); return; }
    OwnRecord();
    OwnValues();
    StandardSync();
    g_hf->log(mod, "R-40 magazines: Standard (10 rounds, 6/8/8: the Sightliner's own records) and Extended (%u rounds, %u/%u/%u, "
        "ergonomics %.0f) added for the Sightliner (item catalogue %s, room for %u)", g_ext[0], g_ext[1], g_ext[2], g_ext[3], (double)g_extErgo,
        g_hfsmState == 2 ? "where HellForge moved it" : "in the game's own place", g_hfsmItems);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (g_installed)
    {
        if (dt > 0 && dt < 10) g_retry += dt;
        if (g_retry >= 2.0f) { g_retry = 0; ExtendedSync(); StandardSync(); IronCrosshair(); }
        return;
    }
    if (g_failed || !g_entities || g_hf->game_state(mod) != HF_STATE_SHIP) return;
    if (dt > 0 && dt < 10) { g_wait += dt; g_retry += dt; }
    if (g_retry < 0.5f) return;
    g_retry = 0;
    if (g_wait > 120) { g_failed = 1; g_hf->log(mod, "R-40 magazines: the armory was not ready in 120 s: no magazine choices"); return; }
    uintptr_t manager = 0;
    uint32_t n = 0;
    /* 2.21.0: the catalogue's moved place first (HellForge closes the vanilla one's pages, so reading there fails) */
    if (hfsm_init((uintptr_t)GetModuleHandleA("game.dll")) < 1) { g_failed = 1; g_hf->log(mod, "R-40 magazines: the item catalogue is neither where the game keeps it nor where HellForge moves it: no magazine choices"); return; }
    if (!Rd((uintptr_t)GetModuleHandleA("game.dll") + CATALOGUE_RVA, &manager, 8) || !Rd(manager + CAT_COUNT, &n, 4) || !n) return;
    Install(mod);
}
static void Ready(HfMod* mod, HfEvent e, void* user) { (void)mod; (void)user; if (e == HF_EVENT_ENTITIES_READY) g_entities = 1; }
/* 2.24.0: held until the game has logged in (soa_defer.c) */
typedef void (*SoaEventFn)(HfMod* mod, HfEvent event, void* user);
void soa_defer(SoaEventFn fn, HfMod* mod, HfEvent event, void* user, const char* name);
static void ReadyHeld(HfMod* mod, HfEvent event, void* user) { soa_defer(Ready, mod, event, user, "R-40 magazines"); }

int sl_mags_active(void) { return g_installed; }
/* 2.20.0: the Drake brake is in the Sightliner's list (so the R-63CS's muzzles can go) */
int sl_mags_drake(void) { return g_installed && g_extraDef[1] != 0; }
void sl_mags_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf;
    g_mod = mod;
    {   /* r40-sightliner.ini: magazine_choices = off leaves them out (the list's underbarrel filter stays) */
        char path[MAX_PATH], line[256];
        snprintf(path, sizeof path, "%s\\r40-sightliner.ini", hf->mod_folder(mod));
        FILE* f = fopen(path, "r");
        int off = 0;
        static const char* const kExt[4] = {"extended_capacity", "extended_starting", "extended_from_supply", "extended_spare"};
        static const uint32_t kMax[4] = {250, 31, 31, 31};
        while (f && fgets(line, sizeof line, f))
        {
            char* eq = strchr(line, '=');
            if (!eq) continue;
            if (!strncmp(line, "magazine_choices", 16) && strstr(eq, "off")) off = 1;
            if (!strncmp(line, "customize_underbarrel", 21) && strstr(eq, "shown")) g_keepUnderbarrelSection = 1;
            if (!strncmp(line, "customize_muzzle", 16) && strstr(eq, "shown")) g_keepMuzzleSection = 1;
            for (int i = 0; i < 4; i++)
                if (!strncmp(line, kExt[i], strlen(kExt[i])) && (line[strlen(kExt[i])] == ' ' || line[strlen(kExt[i])] == '='))
                {
                    long v = strtol(eq + 1, NULL, 10);
                    if (v >= (i == 0) && v <= (long)kMax[i]) g_ext[i] = (uint32_t)v;
                }
            if (!strncmp(line, "extended_ergonomics", 19)) { double v = atof(eq + 1); if (v >= -100 && v <= 100) g_extErgo = (float)v; }
            if (!strncmp(line, "extended_reload", 15)) { double v = atof(eq + 1); if (v >= 0 && v <= 20) g_extReload = (float)v; }
        }
        if (f) fclose(f);
        if (off) { hf->log(mod, "R-40 magazines: magazine_choices = off: not added"); return; }
    }
    if (hf->size <= offsetof(HfApi, hook_ex) || !hf->hook_ex) { hf->log(mod, "R-40 magazines: this HellForge has no hook_ex: no magazine choices"); return; }
    hf->on(mod, HF_EVENT_ENTITIES_READY, ReadyHeld, NULL);
    soa_on_game_thread(hf, mod, Tick, NULL);
}

