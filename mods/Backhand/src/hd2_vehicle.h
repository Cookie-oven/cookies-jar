/* hd2_vehicle.h: the vehicles Helldivers ride. The same file in the Backtalk and the Backhand; include it after the SDK's headers and ap_math.h.
 *
 *   HvSeat     what your Helldiver sits in, from the game's own seat list (the seat component's manager, game.dll+0x3326D78, game build
 *              25480438): 0 on foot. A row is there from the moment you climb in.
 *   HvOnLine   whether a vehicle's body stands on a line. The game's raycast that the packs look with knows terrain and buildings only, so
 *              tanks, FRVs and exosuits were air to it, while rounds and rockets hit them.
 * The boxes are measured from the game's own models (2026-12-27), in the vehicle's root axes: x across, y ahead, z up. Guarded reads only. */
#ifndef HD2_VEHICLE_H
#define HD2_VEHICLE_H
#include <math.h>
#include <string.h>
typedef struct { uint64_t kind; float lo[3], hi[3]; } HvKind;
#define HV_FRV  {-1.40f, -2.20f, -0.40f}, {1.40f, 2.40f, 1.62f}
#define HV_TANK {-2.55f, -4.80f, 0.0f}, {2.55f, 4.10f, 3.25f}
#define HV_EXO  {-1.20f, -1.50f, 0.0f}, {1.20f, 0.90f, 3.90f}
static const HvKind kHvKinds[] = {
    {0xCC21C7FFD3EBEFB9ull, HV_FRV}, {0xE9CD1D0D118886AFull, HV_FRV},        /* M-102 Gunner FRV, and its Super Earth one */
    {0x9B2140378640432Eull, HV_FRV}, {0x2D85BFE3D8717FE5ull, HV_FRV},        /* M-103 Supply FRV, M-104 Incinerator FRV */
    {0x16474112801385B6ull, HV_TANK}, {0xB0C9FAF4AF8903F9ull, HV_TANK},      /* TD-220 Bastion, TD-110 Maelstrom */
    {0x79E4B3D2DA5E45E3ull, HV_EXO}, {0xC2D449ECF7FACAB1ull, HV_EXO},        /* EXO-45 Patriot, EXO-49 Emancipator */
    {0x7B2326F6FD9C8069ull, HV_EXO}, {0x35DBF54F016F3624ull, HV_EXO},        /* EXO-51 Lumberer, EXO-55 Breakthrough */
};
/* Seats that are no vehicle: you man them in the open */
static const uint64_t kHvEmplacements[] = {
    0x2B11C9E4980EC479ull, 0x0C8257D1C0255593ull, 0x0E977C49DB7604F9ull, 0xA970CBA66FBEAA11ull,      /* E/AT-12, E/GL-21, E/MG-101 and the one found on maps */
    0xA98F8B559C7993D8ull, 0x2C1A7790C435FD67ull,
};
static const HvKind* HvKindOf(uint64_t kind) { for (size_t i = 0; i < sizeof kHvKinds / sizeof kHvKinds[0]; i++) if (kHvKinds[i].kind == kind) return &kHvKinds[i]; return NULL; }
static int HvEmplacement(uint64_t kind) { for (size_t i = 0; i < sizeof kHvEmplacements / sizeof kHvEmplacements[0]; i++) if (kHvEmplacements[i] == kind) return 1; return 0; }

/* 1: more than `through` metres of the line from a to b lie inside the vehicle's body, taken `grow` metres larger all round */
static int HvOnLine(const HvKind* k, const ApXf* root, const float a[3], const float b[3], float grow, float through)
{
    ApXf inv; float p[2][3], t0 = 0, t1 = 1, len = 0;
    if (k == NULL || !ApInv(root, &inv)) return 0;
    for (int j = 0; j < 3; j++)
    {
        p[0][j] = a[0] * inv.r[0][j] + a[1] * inv.r[1][j] + a[2] * inv.r[2][j] + inv.t[j];
        p[1][j] = b[0] * inv.r[0][j] + b[1] * inv.r[1][j] + b[2] * inv.r[2][j] + inv.t[j];
        if (!isfinite(p[0][j]) || !isfinite(p[1][j])) return 0;
        len += (b[j] - a[j]) * (b[j] - a[j]);
    }
    for (int j = 0; j < 3; j++)
    {
        float d = p[1][j] - p[0][j], lo = k->lo[j] - grow - p[0][j], hi = k->hi[j] + grow - p[0][j];
        if (fabsf(d) < 1e-6f) { if (lo > 0 || hi < 0) return 0; continue; }
        lo /= d; hi /= d;
        if (lo > hi) { float s = lo; lo = hi; hi = s; }
        if (lo > t0) t0 = lo;
        if (hi < t1) t1 = hi;
        if (t0 >= t1) return 0;
    }
    return (t1 - t0) * sqrtf(len) > through;
}

static int HvRd(HfMod* mod, uintptr_t a, void* out, size_t n) { return a >= 0x10000 && HF_API(mod)->read(a, out, n) == 0; }
/* What `me` (your Helldiver's entity) sits in, or 0: on foot, or the list does not read (then all is as if you were on foot) */
static uint32_t HvSeat(HfMod* mod, uint32_t me)
{
    static const uint8_t one[42] = {0x4C, 0x8B, 0x15, 0x67, 0xE3, 0xE7, 0x02, 0x75, 0x12, 0xB8, 0xFF, 0xFF, 0xFF, 0xFF, 0x48, 0xC1, 0xE0, 0x06, 0x49, 0x03, 0x42,
        0x48, 0x48, 0x83, 0xC4, 0x08, 0xC3, 0x45, 0x8B, 0x4A, 0x28, 0x45, 0x33, 0xC0, 0x48, 0x89, 0x5C, 0x24, 0x10, 0x41, 0x8B, 0x5A};
    static const uint8_t two[15] = {0x45, 0x89, 0x6F, 0x10, 0x41, 0xC7, 0x47, 0x1C, 0xFF, 0xFF, 0xFF, 0xFF, 0x41, 0x89, 0x3F};
    static int state;                                                        /* 0 not looked at, 1 this build's code is there, -1 another's */
    const HfApi* hf = HF_API(mod); uint8_t b[42], h[20]; uint64_t m = 0, buckets, owners = 0, owner = 0, rows = 0; uint32_t n[2], cap, empty, mul, row = 0xFFFFFFFFu, who = 0, in = 0;
    uintptr_t dll = state >= 0 && me != 0 && hf->module_base != NULL ? hf->module_base("game.dll", NULL) : 0;
    if (dll == 0) return 0;
    if (state == 0)
    {
        state = HvRd(mod, dll + 0x4A8A0Au, b, sizeof one) && memcmp(b, one, sizeof one) == 0 && HvRd(mod, dll + 0x63A8DBu, b, sizeof two) && memcmp(b, two, sizeof two) == 0 ? 1 : -1;
        hf->log(mod, "seats: %s", state > 0 ? "the game's seat list found: it folds in a vehicle" : "the game's seat list is not where it was: it does not fold in vehicles this session");
        if (state < 0) return 0;
    }
    if (!HvRd(mod, dll + 0x3326D78u, &m, 8) || !HvRd(mod, (uintptr_t)m + 8u, n, 8) || n[0] > 4096u || n[1] > n[0] || !HvRd(mod, (uintptr_t)m + 0x20u, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&cap, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&mul, h + 16, 4);
    if (buckets < 0x10000 || cap == 0 || cap > 65536u || me == empty) return 0;
    for (uint32_t i = 0, at = me * mul; i < cap && i < 4096u; i++)
    {
        uint32_t pair[2];
        if (!HvRd(mod, (uintptr_t)buckets + (uintptr_t)((at + i) % cap) * 8u, pair, 8) || pair[0] == empty) return 0;
        if (pair[0] == me) { row = pair[1]; break; }
    }
    if (row >= n[1] || !HvRd(mod, (uintptr_t)m + 0x38u, &owners, 8) || !HvRd(mod, (uintptr_t)owners + (uintptr_t)row * 8u, &owner, 8) || !HvRd(mod, (uintptr_t)owner + 8u, &who, 4) || who != me ||
        !HvRd(mod, (uintptr_t)m + 0x48u, &rows, 8) || !HvRd(mod, (uintptr_t)rows + (uintptr_t)row * 0x40u, &in, 4)) return 0;
    return in == 0xFFFFFFFFu ? 0 : in;
}
#endif
