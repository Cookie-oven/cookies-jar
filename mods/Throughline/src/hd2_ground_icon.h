/* hd2_ground_icon.h: the icon over a mod's item lying on the ground / in its hellpod (Helldivers 2, HellForge SDK 20).
 * Header only. Owned by the icon session; source of truth D:\HD2 Modding\icons\shared\ (copy it into a mod's src\).
 *
 * The route (EXO-K 0.0.50 "MarkerFix", read in game.dll 25480438; still finds its table on HellForge 0.5.0-beta, logs of
 * 12-01): the HUD's pickup-marker case (0x18B1884, marker type 0x1D) first looks the entity up in a per-entity table at
 * [EntityManager + 0xF12860]: 1386 buckets {u64 entity resource, u32 index} probed linearly from resource % 1386, then
 * 72-byte records; record +0x38 = a GUI material id whose 'image' slot (0x3AA8B87E) is the icon. Only when that is empty does
 * it take the encyclopedia record's icon ([EM + 0xF126D8], 1330 buckets, 56-byte records, +0x30). Equipment.drop_icon is a
 * dead end: support weapons and packs have no Equipment record.
 *
 * A HellForge "icon" resource (hellforge-data.json: {"icon": "images/x.png", "name": "..."}) is a texture AND a GUI icon
 * material of that name, so the material id written here is simply the icon's name hash.
 *
 * 12-12: THE SAME FIELD IS THE WORN-PACK HUD ICON. The player panel's updater (0x1819A70, icon part at 0x181A939) looks the worn
 * pack up with the same lookup (0x4FE440) and puts record +0x38 into the 48 x 48 slot beside the fill bar. Proof: the 12-07 to
 * 12-12 photos show the Impaler's own ground_pack icon there. So hgi_set() on a pack sets BOTH its drop marker and its worn
 * icon, with the ordinary 256 x 256 icon resource. Two different pictures = two HgiSlots for the same entity, calling only the
 * one that fits the moment (worn or not); the HUD re-reads the field, but that swap is UNTRIED in game, and every pack of that
 * kind shares the record (one on the ground shows the worn picture while you wear another).
 *
 * Use: call hgi_set() from the mod's update (it is cheap; it re-checks every 2 s, because the tables are rebuilt per mission):
 *     static HgiSlot g_gunIcon = HGI_SLOT("cookie/impaler/icons/ground_gun", HF_ENTITY_PLAS45_EPOCH);
 *     hgi_set(mod, &g_gunIcon, g_weapon, elapsed_seconds);
 * `base` = the vanilla entity the item was copied from: if ours resolves to the SAME record, nothing is written (it would
 * change the vanilla item's icon too). Set HGI_LOG to 0 to silence it. */
#ifndef HD2_GROUND_ICON_H
#define HD2_GROUND_ICON_H
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"
#include "hellforge_globals.h"

#ifndef HGI_LOG
#define HGI_LOG 1
#endif
#define HGI_MARK_TABLE   0xF12860u   /* EntityManager offset of the marker table pointer */
#define HGI_MARK_BUCKETS 1386u
#define HGI_MARK_STRIDE  0x48u
#define HGI_MARK_ICON    0x38u
#define HGI_INFO_TABLE   0xF126D8u   /* the encyclopedia table (fallback icon; also the HUD's) */
#define HGI_INFO_BUCKETS 1330u
#define HGI_INFO_STRIDE  0x38u
#define HGI_INFO_ICON    0x30u

typedef struct HgiSlot {
    const char* icon;    /* the icon resource's name */
    uint64_t base;       /* the vanilla entity it was copied from (0: no check) */
    uint64_t want;       /* filled in: the icon's id */
    double next;         /* next check time */
    int lines, misses;   /* log limits */
    int done;            /* 1 once written for the current record (re-checked anyway) */
} HgiSlot;
#define HGI_SLOT(icon_name, base_entity) {(icon_name), (base_entity), 0, 0.0, 0, 0, 0}

/* A resource name's id, as the game hashes names (MurmurHash64A, seed 0). */
static inline uint64_t hgi_name_id(const char* name)
{
    const uint64_t m = 0xc6a4a7935bd1e995ull; const int r = 47;
    size_t len = strlen(name); uint64_t h = 0 ^ (len * m);
    const uint8_t* p = (const uint8_t*)name; const uint8_t* end = p + (len / 8) * 8;
    for (; p != end; p += 8) { uint64_t k; memcpy(&k, p, 8); k *= m; k ^= k >> r; k *= m; h ^= k; h *= m; }
    switch (len & 7)
    {
    case 7: h ^= (uint64_t)p[6] << 48; /* fall through */
    case 6: h ^= (uint64_t)p[5] << 40; /* fall through */
    case 5: h ^= (uint64_t)p[4] << 32; /* fall through */
    case 4: h ^= (uint64_t)p[3] << 24; /* fall through */
    case 3: h ^= (uint64_t)p[2] << 16; /* fall through */
    case 2: h ^= (uint64_t)p[1] << 8;  /* fall through */
    case 1: h ^= (uint64_t)p[0]; h *= m;
    }
    h ^= h >> r; h *= m; h ^= h >> r;
    return h;
}

static inline int hgi_rd(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }

/* The record of `resource` in one of the two tables, or 0. */
static inline uintptr_t hgi_record(HfMod* mod, uint32_t table_at, uint32_t buckets, uint32_t stride, uint64_t resource)
{
    uintptr_t em = (uintptr_t)hf_global_EntityManager(mod);
    uint64_t table = 0;
    if (!em || !hgi_rd(mod, em + table_at, &table, 8) || table < 0x10000) return 0;
    for (uint32_t n = 0, at = (uint32_t)(resource % buckets); n < buckets; n++, at = at + 1 == buckets ? 0 : at + 1)
    {
        uint64_t r; uint32_t index;
        if (!hgi_rd(mod, (uintptr_t)table + (uintptr_t)at * 16, &r, 8) || r == 0) return 0;
        if (r != resource) continue;
        if (!hgi_rd(mod, (uintptr_t)table + (uintptr_t)at * 16 + 8, &index, 4) || index >= 0x10000u) return 0;
        return (uintptr_t)table + (uintptr_t)buckets * 16 + (uintptr_t)index * stride;
    }
    return 0;
}

/* Writes the slot's icon into `entity`'s ground-marker record. Returns 1 when the record holds our icon. */
static inline int hgi_set(HfMod* mod, HgiSlot* s, uint64_t entity, double now)
{
    const HfApi* hf = HF_API(mod);
    if (entity == 0 || s->icon == NULL || now < s->next) return 0;
    s->next = now + 2.0;
    if (!s->want) s->want = hgi_name_id(s->icon);
    uintptr_t ours = hgi_record(mod, HGI_MARK_TABLE, HGI_MARK_BUCKETS, HGI_MARK_STRIDE, entity);
    uintptr_t base = s->base ? hgi_record(mod, HGI_MARK_TABLE, HGI_MARK_BUCKETS, HGI_MARK_STRIDE, s->base) : 0;
    if (!ours)
    {
        if (HGI_LOG && s->misses < 3 && ++s->misses) hf->log(mod, "ground icon %s: no marker record for %016llx (yet): the ground takes its encyclopedia icon", s->icon, (unsigned long long)entity);
        s->next = now + 10.0;
        return 0;
    }
    if (ours == base)
    {
        if (HGI_LOG && s->misses < 6 && ++s->misses) hf->log(mod, "ground icon %s: %016llx shares its base's marker record: not written (it would change the base's icon)", s->icon, (unsigned long long)entity);
        s->next = now + 60.0;
        return 0;
    }
    uint64_t was = 0, theirs = 0;
    if (!hgi_rd(mod, ours + HGI_MARK_ICON, &was, 8)) return 0;
    if (was == s->want) return s->done = 1;
    if (base) hgi_rd(mod, base + HGI_MARK_ICON, &theirs, 8);
    if (hf->write(ours + HGI_MARK_ICON, &s->want, 8) != 0)
    {
        if (HGI_LOG && s->misses < 6 && ++s->misses) hf->log(mod, "ground icon %s: the marker record could not be written", s->icon);
        return 0;
    }
    if (HGI_LOG && s->lines < 10 && ++s->lines)
        hf->log(mod, "ground icon %s: marker material %016llx (base's %016llx) -> %016llx", s->icon, (unsigned long long)was, (unsigned long long)theirs, (unsigned long long)s->want);
    return s->done = 1;
}
/* ---- the HUD weapon-panel icon (12-03) ----------------------------------------------------------------------------------
 * The HUD's weapon panel shows an item's silhouette from its OWN encyclopedia record +0x30 (Optical Arms' seoa_hud_icon
 * writes vanilla silhouette ids there). Written only when the record is the item's own (not its base's) and its name text
 * (+0) is its own. A HellForge icon resource in that slot is UNPROVEN (the Impaler's is the first try); the backpack slot does
 * NOT use this record: it uses the marker record, see the 12-12 note at the top (hgi_set).
 * 0.1.15 CRASH FIX: the first version called the game's lookup EncyclopediaRecord (game.dll+0x4F8A50) raw; it has no null
 * check, and at the splash screen [EntityManager + 0xF126D8] is still 0, so it read 0x3B20 and killed the game (Impaler 0.1.14,
 * 12-03 22:20). Now the record is found with hgi_record (every read through hf->read, table pointer checked), the same
 * table and layout EXO-K's IconFix reads every play: 1330 buckets, 56-byte records, +0 name text, +0x30 icon.
 * Use the same HgiSlot as hgi_set, with the HUD icon's name:
 *     static HgiSlot g_hudGun = HGI_SLOT("cookie/impaler/icons/hud_gun", HF_ENTITY_PLAS45_EPOCH);
 *     hgi_hud_set(mod, &g_hudGun, g_weapon, elapsed_seconds); */
static inline int hgi_hud_set(HfMod* mod, HgiSlot* s, uint64_t entity, double now)
{
    const HfApi* hf = HF_API(mod);
    if (entity == 0 || s->icon == NULL || now < s->next) return 0;
    s->next = now + 2.0;
    if (!s->want) s->want = hgi_name_id(s->icon);
    uintptr_t mine = hgi_record(mod, HGI_INFO_TABLE, HGI_INFO_BUCKETS, HGI_INFO_STRIDE, entity);   /* 0 until the table exists */
    if (!mine)
    {
        if (HGI_LOG && s->misses < 3 && ++s->misses) hf->log(mod, "hud icon %s: no encyclopedia record for %016llx (yet)", s->icon, (unsigned long long)entity);
        s->next = now + 10.0;
        return 0;
    }
    uintptr_t theirs = s->base ? hgi_record(mod, HGI_INFO_TABLE, HGI_INFO_BUCKETS, HGI_INFO_STRIDE, s->base) : 0;
    uint32_t tm = 0, tt = 0;
    hgi_rd(mod, mine, &tm, 4);
    if (theirs) hgi_rd(mod, theirs, &tt, 4);
    if (mine == theirs || tm == 0 || tm == tt)
    {
        if (HGI_LOG && s->misses < 6 && ++s->misses)
            hf->log(mod, "hud icon %s: %016llx has no encyclopedia record of its own (record %s, text %08x, base's %08x): not written",
                s->icon, (unsigned long long)entity, mine == theirs ? "the base's" : "own", tm, tt);
        s->next = now + 60.0;
        return 0;
    }
    uint64_t was = 0, base_icon = 0;
    if (!hgi_rd(mod, mine + HGI_INFO_ICON, &was, 8)) return 0;
    if (was == s->want) return s->done = 1;
    if (theirs) hgi_rd(mod, theirs + HGI_INFO_ICON, &base_icon, 8);
    if (hf->write(mine + HGI_INFO_ICON, &s->want, 8) != 0)
    {
        if (HGI_LOG && s->misses < 6 && ++s->misses) hf->log(mod, "hud icon %s: the encyclopedia record could not be written", s->icon);
        return 0;
    }
    if (HGI_LOG && s->lines < 10 && ++s->lines)
        hf->log(mod, "hud icon %s: encyclopedia +0x30 %016llx (base's %016llx) -> %016llx", s->icon, (unsigned long long)was, (unsigned long long)base_icon, (unsigned long long)s->want);
    return s->done = 1;
}
#endif
