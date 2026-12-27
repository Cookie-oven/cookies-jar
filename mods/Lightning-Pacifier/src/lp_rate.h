/* Each round its own rate of fire: BULLET the stock gun's, ARC the slow one (user 2026-12-27: "normal bullet mode should get the normal
 * pacifier firerate").
 * A gun has three rate slots (ProjectileWeapon.fire_rate; 0: not there) and stands on one of them, the middle one when it appears. Ours:
 * none / 275 (../hellforge-stats.json) / 700 (the edit in lightning_pacifier.c). When the slot is not the chosen round's, the game's own
 * selector call (RateOfFireCycle) moves the gun on: it sets the live rate and tells the other machines, as for any gun with a rate switch.
 * Read on build 25480438, 2026-12-27:
 *   - ProjectileWeapons: +0x40 how many, +0x50 map entity -> row, +0x68 descriptors (+0 resource, +8 entity, +0x14 bit 0: ours to decide),
 *     +0x70 rows of 0x20 (+0x10 the three rates, +0x1C the slot), +0x80 the live rates (synced).
 *   - the game writes the rates again now and then and keeps the slot; a gun it seeds again stands on the middle one: hence the steady look.
 *   - the ammo switch: the Hydra's and the Impaler's read, proven in game.
 * Whatever does not read, or another game build: both rounds stay at 275. */
#pragma once
#define LP_LOOK_SECONDS 0.1f
#define LP_SLOT_ARC 1u
#define LP_SLOT_BULLET 2u

/* An engine hash map: buckets u64, size u32 (a power of two), empty key u32, multiplier u32; buckets of {key, value}. */
static int LpMap(uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20]; uint64_t buckets; uint32_t size, empty, multiplier;
    if (!LpRd(header, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&size, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || size == 0 || (size & (size - 1)) != 0 || size > 1048576u || key == empty) return 0;
    for (uint32_t i = 0; i < size && i < 4096u; i++)
    {
        uint32_t pair[2];
        if (!LpRd((uintptr_t)buckets + (uintptr_t)((i + multiplier * key) & (size - 1)) * 8, pair, 8) || pair[0] == empty) return 0;
        if (pair[0] == key) { *value = pair[1]; return pair[1] != LP_NONE; }
    }
    return 0;
}
/* The gun's ammo switch: 0 BULLET, 1 ARC, -1 not known. */
static int LpAmmo(uintptr_t datas, uint32_t gun)
{
    uint32_t row, type, bits; uint64_t recs, rows;
    if (datas == 0 || !LpMap(datas + 0x30, gun, &row) || row >= 0x10000u || !LpRd(datas + 0x58, &recs, 8) || recs < 0x10000 || !LpRd(datas + 0x60, &rows, 8) || rows < 0x10000 ||
        !LpRd((uintptr_t)recs + (uintptr_t)row * 0x3F0 + 0x350, &type, 4) || type != 8u || !LpRd((uintptr_t)rows + (uintptr_t)row * 12 + 4, &bits, 4)) return -1;
    bits = (bits >> 2) & 3u;
    return bits <= 1u ? (int)bits : -1;
}
static int g_lpRateLines;
static void LpRateTick(HfMod* mod, float dt)
{
    static float wait; static int state; static HfFn_RateOfFireCycle cycle;
    const HfApi* hf = HF_API(mod);
    if (state < 0 || (wait -= dt) > 0.0f) return;
    wait = LP_LOOK_SECONDS;
    if (state == 0)
    {
        const char* why = hf->build_id == NULL || strcmp(hf->build_id(), LP_GAME_BUILD) != 0 ? "another game build" : (cycle = hf_fn_RateOfFireCycle(mod)) == NULL ? "no rate selector" : NULL;
        state = why == NULL ? 1 : -1;
        if (why != NULL) { hf->log(mod, "rate of fire: %s, both rounds fire at the slow rate", why); return; }
    }
    uintptr_t guns = (uintptr_t)hf_global_ProjectileWeapons(mod), datas = (uintptr_t)hf_global_WeaponDatas(mod);
    uint8_t m[0x40]; uint32_t count; uint64_t list, rows, some[64];
    if (guns == 0 || datas == 0 || !LpRd(guns + 0x40, m, sizeof m)) return;
    memcpy(&count, m, 4); memcpy(&list, m + 0x28, 8); memcpy(&rows, m + 0x30, 8);
    if (count > 65536u || list < 0x10000 || rows < 0x10000) return;
    for (uint32_t i = 0; i < count; i++)
    {
        uint8_t d[0x18], row[0x20]; uint64_t resource; uint32_t gun, at, r; float rate[3];
        if (i % 64 == 0) { uint32_t n = count - i < 64 ? count - i : 64; if (!LpRd((uintptr_t)list + (uintptr_t)i * 8, some, n * 8)) return; }
        if (!LpRd((uintptr_t)some[i % 64], d, sizeof d)) continue;
        memcpy(&resource, d, 8); memcpy(&gun, d + 8, 4);
        if (resource != HF_ENTITY_AR32_PACIFIER || (d[0x14] & 1) == 0) continue;
        int ammo = LpAmmo(datas, gun);
        if (ammo < 0) continue;
        uint32_t want = ammo == 1 ? LP_SLOT_ARC : LP_SLOT_BULLET;
        for (int step = 0; step < 3; step++)
        {
            /* the game's call trusts its map: ask only for a gun that is in it, at this very row */
            if (!LpMap(guns + 0x50, gun, &r) || r != i || !LpRd((uintptr_t)rows + (uintptr_t)i * 0x20, row, sizeof row)) break;
            memcpy(rate, row + 0x10, 12); memcpy(&at, row + 0x1C, 4);
            if (at > 2u || !(rate[LP_SLOT_ARC] > 0.0f) || !(rate[LP_SLOT_BULLET] > 0.0f)) break;
            if (at == want)
            {
                if (step > 0 && g_lpRateLines > 0) { g_lpRateLines--; hf->log(mod, "rate of fire: gun %u on %s, %.0f rpm", gun, ammo == 1 ? "ARC" : "BULLET", (double)rate[at]); }
                break;
            }
            cycle(0, gun);
        }
    }
}
