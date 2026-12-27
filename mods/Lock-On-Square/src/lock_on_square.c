/* Lock-On Square: the FAF-14 Spear, StA-X3 W.A.S.P., P-33 Missile Pistol and P-92 Warrant get a square lock-on frame with cut
 * corners in place of the game's ring, and a lock area as big as that square.
 *
 * The four share one row of the game's crosshair table (type 16). While our square can be drawn and the gun's lock reads, two
 * values of that row are ours: its picture (none) and its circle (LS_LOCK_R). The lock itself, its times, sounds and triangle
 * stay the game's; nothing is hooked and nothing is sent. If anything does not read as expected the game's values go back.
 * Game build 25480438 only; how each address was found: port/lock-frame-red/STOCK-LOCK-STUDY.md. */
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include "hellforge_overlay.h"
#include "config.h"

#ifndef LS_NOW
#define LS_NOW GetTickCount64
#endif
#define LS_PI 3.14159265f

/* ---- the game's data (offsets from game.dll) */
#define CELL_LOCKS 0x3326BD8u       /* the lock manager: every lock-on gun's live record */
#define CELL_HUD 0x346D538u         /* the UI root */
#define CELL_MENUS 0x347CE28u       /* which menu is open */
#define CELL_CAMERA 0x346D560u      /* the view camera: +0 its engine object, +0xC right, +0x1C forward, +0x2C up */
#define CELL_ENTITIES 0x346BF98u    /* entity data: the four guns' lock settings */
#define ROW 0x32EC798u              /* the crosshair table's row of type 16 */
#define ROW_SIZE 0x78u
#define ROW_CIRCLE 0x68u
#define ROW_PICTURE 0x70u
#define HUD_AT 0x24E340u            /* the HUD in the UI root */
#define CROSS_AT 0x19AAF8u          /* the crosshair in the HUD */
#define CLOCK_AT 0x21F5A8u          /* grows with every HUD update; +8 says the HUD is up */

static const uint8_t k_row[ROW_SIZE] = {
    0x10,0,0,0, 0x02,0,0,0, 0x0e,0,0,0, 0,0,0,0, 0,0,0x40,0x42, 0,0,0x40,0x42, 0x03,0,0,0, 0,0,0,0,
    0x01,0,0,0, 0,0,0xc0,0x41, 0xf2,0xfe,0x7c,0x69,0xfb,0x8d,0xf1,0x5a, 0xf2,0xfe,0x7c,0x69,0xfb,0x8d,0xf1,0x5a, 0xf2,0xfe,0x7c,0x69,0xfb,0x8d,0xf1,0x5a,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0x20,0x41, 0,0,0x48,0x43, 0,0,0,0, 0xd2,0x6f,0xf8,0x4f,0xbb,0x17,0x6c,0x8b};
/* The game's own code that uses each of these places, read before anything is touched */
static const struct { uint32_t at, n; uint8_t b[48]; } k_pins[] = {
    {0x17B74AC, 19, {0x49,0x8b,0x87,0x78,0x20,0,0,0x48,0x83,0x78,0x70,0,0x74,0x42,0xf3,0x0f,0x10,0x40,0x68}},                  /* the row's picture and size, crosshair +0x2078 */
    {0x17B7752, 16, {0x48,0x8b,0x35,0x7f,0xf4,0xb6,0x01,0x33,0xc9,0x44,0x8b,0x86,0x48,0x08,0,0}},                              /* the lock manager, its map */
    {0x17B7833, 19, {0x4c,0x8b,0xae,0x70,0x08,0,0,0x8b,0xc8,0x48,0x8d,0x04,0x89,0x41,0x80,0x7c,0x85,0x08,0}},                  /* its records, their locked byte */
    {0x917DB9, 9, {0x48,0x8d,0x05,0xc0,0x43,0x9d,0x02,0x3b,0x10}},                                                            /* the lock's look into the crosshair table */
    {0x917DCF, 7, {0x48,0x8d,0x1d,0x12,0x44,0x9d,0x02}},                                                                      /* and its circle */
    {0x917F29, 10, {0x48,0x8b,0x15,0x30,0x56,0xb5,0x02,0x48,0x8b,0x12}},                                                      /* the camera */
    {0x918E04, 13, {0x8b,0x42,0x34,0xf2,0x0f,0x10,0x5a,0x0c,0xf2,0x0f,0x10,0x62,0x2c}},                                       /* its axes */
    {0x12F53AF, 7, {0x48,0x8b,0x2d,0x82,0x81,0x17,0x02}},                                                                     /* the UI root */
    {0x12F588F, 21, {0x48,0x8d,0x8d,0x40,0xe3,0x24,0,0x44,0x8b,0xc6,0x0f,0x28,0xce,0xe8,0xaf,0x63,0xff,0xff,0xeb,0x17,0x83}},  /* the HUD in it */
    {0x12EBC78, 46, {0x80,0x79,0x58,0,0x41,0x8b,0xd8,0x0f,0x28,0xf9,0x4c,0x8b,0xf1,0x0f,0x84,0x7b,0x0a,0,0,0x80,0xb9,0xb0,0xf5,0x21,0,0,0x0f,0x84,0x6e,0x0a,0,0,
        0x48,0x8b,0x05,0x89,0x11,0x19,0x02,0x83,0xb8,0x94,0x42,0,0,0}},                                                       /* when the HUD does not update */
    {0x12EBDF4, 7, {0x49,0x8d,0x8e,0xf8,0xaa,0x19,0}},                                                                        /* the crosshair in it */
    {0x17B9CCA, 13, {0x8b,0x81,0x80,0x20,0,0,0x8b,0xfa,0x48,0x8b,0xd9,0x3b,0xc2}},                                            /* its state, +0x2080 */
    {0x17B8D15, 7, {0x49,0x8d,0x9f,0,0x0f,0,0}},                                                                              /* the three marks of the triangle */
    {0x17B7647, 13, {0xf6,0x40,0x08,0x20,0x75,0x10,0x49,0x8d,0x8f,0x48,0x08,0,0}},                                            /* the centre dot */
};
static const struct { uint64_t resource; const char* name; } k_guns[] = {
    {0x25AA2FD4643CF4EEull, "FAF-14 Spear"}, {0xCC786F6491FE7E65ull, "StA-X3 W.A.S.P."}, {0x14D5D4506056C7A4ull, "P-33 Missile Pistol"}, {0xCF8934FF6567A42Dull, "P-92 Warrant"}};

/* ---- what the mod keeps */
enum { WHITE, GREEN, RED };
enum { STOCK, OURS, STUCK };        /* the row: as the game has it; ours; ours in part, and it has to go back */
typedef struct Hud { int show, state, dot; float gx, gy, ga; ULONGLONG at; } Hud;
typedef struct Lock { float progress; int locked; uint32_t target; } Lock;
static struct Ls
{
    HfMod* mod; uintptr_t dll; int ok, off, row, screen;
    HfScreen def;
    SRWLOCK lock; Hud hud;                          /* game thread -> overlay thread */
    volatile LONG64 drawnAt; volatile LONG closed;
    HfFn_EntityDescriptor desc; HfFn_UnitFromHandle unitOf;
    uint32_t gun; uint64_t resource; const char* name;
    float good, bad, retry; const char* why;
    float clock, still; int stillN; uint32_t state;
    Lock last; float rising, locking; int wasLocked;
    int agreed, arm; float out, rest, back, rx, ry, aimed; uint32_t axisSaid;
    int nRow, nLock, nRed, nShow, nState;
} g;

#define API HF_API(g.mod)
#define SAY(n, most, ...) do { if ((n)++ < (most)) { API->log(g.mod, __VA_ARGS__); if ((n) == (most)) API->log(g.mod, "(no more lines of that kind)"); } } while (0)
static int Rd(uintptr_t a, void* out, size_t n) { return a >= 0x10000 && API->read(a, out, n) == 0; }
static uintptr_t Cell(uint32_t at) { uintptr_t p = 0; return Rd(g.dll + at, &p, 8) && p >= 0x10000 ? p : 0; }
static uint32_t U32(const uint8_t* b) { uint32_t v; memcpy(&v, b, 4); return v; }
static uint64_t U64(const uint8_t* b) { uint64_t v; memcpy(&v, b, 8); return v; }
static float F32(const uint8_t* b) { float v; memcpy(&v, b, 4); return v; }
static float Dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static int Norm(float* v) { float l = sqrtf(Dot(v, v)); if (!(l > 0.2f && l < 5.0f)) return 0; for (int k = 0; k < 3; k++) v[k] /= l; return 1; }
static void Status(const char* t) { if (API->size >= offsetof(HfApi, set_status) + sizeof(void*) && API->set_status != NULL) API->set_status(g.mod, t); }
static void Publish(const Hud* h) { AcquireSRWLockExclusive(&g.lock); g.hud = *h; ReleaseSRWLockExclusive(&g.lock); }

/* ---- the crosshair row */
/* Each of the two values that is still ours goes back to the game's; what another mod wrote stays. 1: neither is ours any more */
static int RowBack(void)
{
    const float ours = LS_LOCK_R * 2.0f; const uint64_t none = 0; uint8_t b[ROW_SIZE]; int ok = 1;
    if (!Rd(g.dll + ROW, b, sizeof b)) return 0;
    if (memcmp(b + ROW_PICTURE, &none, 8) == 0) ok &= API->write(g.dll + ROW + ROW_PICTURE, k_row + ROW_PICTURE, 8) == 0;
    if (memcmp(b + ROW_CIRCLE, &ours, 4) == 0) ok &= API->write(g.dll + ROW + ROW_CIRCLE, k_row + ROW_CIRCLE, 4) == 0;
    return ok;
}
static void RowOff(const char* why, int forGood)
{
    if (g.row != STOCK) g.row = RowBack() ? STOCK : STUCK;
    g.retry = 1.0f; g.good = 0;
    if (forGood) { char t[160]; g.off = 1; snprintf(t, sizeof t, "off: %s", why); Status(t); }
    if (forGood) API->log(g.mod, "OFF until the next start: %s%s", why, g.row == STUCK ? " (the row could not be put back, trying again)" : "; the game's own ring is in use");
    else SAY(g.nRow, 60, "the game's ring and its lock area are back: %s", why);
}
static int RowAsStock(void)
{
    uint8_t b[ROW_SIZE]; char t[200]; int n = 0;
    if (!Rd(g.dll + ROW, b, sizeof b)) { RowOff("the crosshair row does not read", 1); return 0; }
    if (memcmp(b, k_row, sizeof b) == 0) return 1;
    for (uint32_t i = 0; i < ROW_SIZE && n < 150; i++) if (b[i] != k_row[i]) n += snprintf(t + n, sizeof t - (size_t)n, " +%X (%02X, not %02X)", i, b[i], k_row[i]);
    API->log(g.mod, "the crosshair row is not the one this mod knows:%s. Nothing is written.", t);
    RowOff("the crosshair row holds other values (another mod?)", 1);
    return 0;
}
static void RowOn(void)
{
    const float circle = LS_LOCK_R * 2.0f; const uint64_t none = 0; uint8_t b[ROW_SIZE];
    if (!RowAsStock()) return;
    g.row = OURS;
    /* the circle first: a refusal between the two leaves the ring in place */
    if (API->write(g.dll + ROW + ROW_CIRCLE, &circle, 4) != 0 || API->write(g.dll + ROW + ROW_PICTURE, &none, 8) != 0) { RowOff("a write to the crosshair row was refused", 1); return; }
    if (!Rd(g.dll + ROW, b, sizeof b) || memcmp(b + ROW_CIRCLE, &circle, 4) != 0 || memcmp(b + ROW_PICTURE, &none, 8) != 0) { RowOff("a write to the crosshair row did not take", 1); return; }
    SAY(g.nRow, 60, "the ring is gone, the square is on: lock area %.0f units round the middle (the game's is %.0f); both values read back right", (double)LS_LOCK_R, (double)(F32(k_row + ROW_CIRCLE) * 0.5f));
    Status("on: the square is drawn");
}
static int RowStillOurs(void)
{
    const float circle = LS_LOCK_R * 2.0f; uint8_t b[16]; char t[160];       /* +0x68 .. +0x77 */
    if (!Rd(g.dll + ROW + ROW_CIRCLE, b, sizeof b)) { RowOff("the crosshair row does not read any more", 1); return 0; }
    if (memcmp(b, &circle, 4) == 0 && U64(b + 8) == 0) return 1;
    snprintf(t, sizeof t, "another mod changed the crosshair row (circle %.1f, picture %016llX)", (double)F32(b), (unsigned long long)U64(b + 8));
    RowOff(t, 1);
    return 0;
}

/* ---- reading the game */
/* The gun's live lock record; 0 when anything on the way does not read as it should */
static int ReadLock(uint32_t gun, Lock* l, const char** why)
{
    uint8_t m[0x48], r[0x14]; uintptr_t at = Cell(CELL_LOCKS);       /* +0x830 guns, +0x840 the map, +0x870 the records */
    *why = "the game's lock data does not read";
    if (at == 0 || !Rd(at + 0x830, m, sizeof m)) return 0;
    uint32_t guns = U32(m), cap = U32(m + 0x18), empty = U32(m + 0x1C), mult = U32(m + 0x20), index = 0xFFFFFFFFu;
    uintptr_t map = (uintptr_t)U64(m + 0x10), recs = (uintptr_t)U64(m + 0x40);
    if (cap == 0 || cap > 65536 || (cap & (cap - 1)) != 0 || recs < 0x10000) return 0;
    for (uint32_t i = 0; i < cap && i < 64; i++)
    {
        uint8_t e[8];
        if (!Rd(map + (uintptr_t)((i + mult * gun) & (cap - 1)) * 8u, e, 8)) return 0;
        if (U32(e) == gun) { index = U32(e + 4); break; }
        if (U32(e) == empty) break;
    }
    *why = "the gun in hand is not among the game's lock-on guns";
    if (index >= guns) return 0;
    *why = "the gun's lock record does not read as one";
    if (!Rd(recs + (uintptr_t)index * 0x14u, r, sizeof r)) return 0;
    l->progress = F32(r + 4); l->locked = r[8]; l->target = U32(r + 12);
    return isfinite(l->progress) && l->progress >= 0.0f && l->progress <= 1.3f && r[8] <= 1;
}
typedef struct Cross { int shown, dot; uint32_t state; uintptr_t row; float off; } Cross;      /* shown: 1 the whole crosshair; off: the triangle's distance from the middle, -1 not known */
/* The game's own crosshair: hidden while running, in menus, on the map, in vehicles. 0: it does not read */
static int ReadCross(float dt, Cross* c)
{
    uint8_t up = 0, on = 0, menu[8], s[16]; float scale[2], dot = 0, clock, x = 0, y = 0;
    uintptr_t root = Cell(CELL_HUD), menus = Cell(CELL_MENUS), hud = root + HUD_AT, w = hud + CROSS_AT;
    memset(c, 0, sizeof *c); c->off = -1.0f;
    if (root == 0 || menus == 0 || !Rd(hud + 0x58, &up, 1) || !Rd(hud + CLOCK_AT, s, 9) || !Rd(menus + 0x4294, menu, 8)) return 0;
    clock = F32(s); on = s[8];
    if (clock != g.clock) { g.clock = clock; g.still = 0; g.stillN = 0; } else { g.still += dt; g.stillN++; }
    if (!Rd(w + 0x2078, s, 12)) return 0;
    c->row = (uintptr_t)U64(s); c->state = U32(s + 8);
    c->shown = up != 0 && on != 0 && U64(menu) == 0 && !(g.still > 0.12f && g.stillN >= 3) && c->state == 3;
    if (!c->shown) return 1;
    c->dot = Rd(w + 0x848 + 0x44, &dot, 4) && dot > 0.05f;
    if (!Rd(w + 0x14, scale, 8)) return 1;
    for (uint32_t i = 0; i < 3; i++) { float p[2]; if (!Rd(w + 0xF00 + i * 0x158u + 4, p, 8)) return 1; x += p[0] / 3.0f; y += p[1] / 3.0f; }
    x *= scale[0]; y *= scale[1]; x = sqrtf(x * x + y * y);
    if (isfinite(x) && x < 3000.0f) c->off = x;
    return 1;
}
static uint64_t EntityOf(uint32_t entity, uint32_t* unit)
{
    uint8_t r[16];                                  /* +0 resource, +8 entity, +0xC unit */
    if (g.desc == NULL || entity == 0 || entity == 0xFFFFFFFFu) return 0;
    const uint8_t* d = g.desc(entity);
    if (d == NULL || !Rd((uintptr_t)d, r, sizeof r) || U32(r + 8) != entity) return 0;
    if (unit != NULL) *unit = U32(r + 12);
    return U64(r);
}
/* Where the gun points: its root's second axis (as the Hydra reads its launcher) */
static int GunWay(uint32_t entity, float way[3])
{
    uint8_t head[12]; uint32_t unit = 0; uintptr_t graph = 0, sg, worlds = 0; float m[16];
    if (EntityOf(entity, &unit) == 0 || g.unitOf == NULL || unit == 0 || unit == 0xFFFFFFFFu) return 0;
    void* u = g.unitOf(unit);
    if (u == NULL || !Rd((uintptr_t)u, head, sizeof head) || U32(head + 8) != unit || !Rd((uintptr_t)U64(head) + 0xE8, &graph, 8) || graph < 0x10000) return 0;
    sg = ((uintptr_t(*)(uintptr_t))graph)((uintptr_t)u);
    if (!Rd(sg + 0x28, &worlds, 8) || !Rd(worlds, m, sizeof m)) return 0;
    for (int k = 0; k < 16; k++) if (!isfinite(m[k])) return 0;
    memcpy(way, m + 4, 12);
    return Norm(way);
}
typedef struct View { float right[3], fwd[3], up[3], k; } View;
static int ReadView(View* v)
{
    uint8_t b[0x3C]; float fov = 0; uintptr_t at = Cell(CELL_CAMERA);
    if (at == 0 || !Rd(at, b, sizeof b)) return 0;
    memcpy(v->right, b + 0xC, 12); memcpy(v->fwd, b + 0x1C, 12); memcpy(v->up, b + 0x2C, 12);
    if (!Norm(v->right) || !Norm(v->fwd) || !Norm(v->up)) return 0;
    if (!Rd((uintptr_t)U64(b) + 0x34, &fov, 4) || !(fov > 0.05f && fov < 3.0f)) fov = 1.0f;       /* only the small circle's place hangs on it */
    v->k = 540.0f / tanf(fov * 0.5f);
    return 1;
}
/* Where a direction points, from the middle, y down, held to the square's edge (behind: the side of the shorter turn) */
static int GunMark(const View* v, const float way[3], float* x, float* y)
{
    float rx = Dot(way, v->right), ry = -Dot(way, v->up), z = Dot(way, v->fwd), most = fmaxf(fabsf(rx), fabsf(ry));
    if (!isfinite(most) || !isfinite(z)) return 0;
    if (z > 0.01f && most / z * v->k <= LS_HALF) { *x = rx / z * v->k; *y = ry / z * v->k; return 1; }
    if (most < 1e-4f) { *x = LS_HALF; *y = 0; return 1; }
    *x = rx * (LS_HALF / most); *y = ry * (LS_HALF / most);
    return 1;
}

/* ---- the square's colour */
static void RedNone(void) { g.out = 0; g.arm = 0; }
static void RedStep(const Lock* l, float dt, Hud* h)
{
    float way[3], x, y; View v;
    if (!GunWay(g.gun, way) || !ReadView(&v) || !GunMark(&v, way, &x, &y)) { RedNone(); return; }
    float along = Dot(way, v.fwd), deg = acosf(fmaxf(-1.0f, fminf(1.0f, along))) * 180.0f / LS_PI;
    /* does this gun's axis agree with the camera when you aim? (a gun whose axis lies otherwise is never called red) */
    if (along > LS_ALONG) g.agreed = 1;
    if ((g.aimed += dt) > 1.5f && g.axisSaid != g.gun) { g.axisSaid = g.gun; SAY(g.nShow, 40, "%s: after 1.5 s of aiming it points %.0f deg off the camera%s", g.name, (double)deg, g.agreed ? "" : " and never came nearer than 37: no red for it"); }
    if (!(along > LS_ALONG) && (l->locked || g.rising > 0))
    {
        if (g.out >= 0) SAY(g.nRed, 40, "the gun is %.0f deg off the camera and the game locks all the same: not red", (double)deg);
        g.arm = 0; g.out = -1e-3f;                  /* said once each time */
        return;
    }
    if (!(along > LS_ALONG) && g.agreed)
    {
        if ((g.out = fmaxf(0, g.out) + dt) < LS_RED_AFTER_S) return;
        if (!g.arm) SAY(g.nRed, 40, "red: the gun points %.0f deg away from the camera", (double)deg);
        g.arm = 1; g.rest = g.back = 0; g.rx = x; g.ry = y;
        h->state = RED; h->gx = x; h->gy = y; h->ga = 1.0f;
        return;
    }
    g.out = 0;
    if (!g.arm) return;
    /* back in: the circle runs to the middle with the gun and fades there, or where the gun comes to rest */
    float mx = x - g.rx, my = y - g.ry, far_ = sqrtf(x * x + y * y);
    g.back += dt;
    if (mx * mx + my * my > 36.0f) { g.rx = x; g.ry = y; g.rest = 0; } else g.rest += dt;
    float over = fmaxf(g.rest - LS_GUN_STILL_S, g.back - LS_GUN_BACK_S), a = fminf(1.0f, far_ / LS_GUN_FADE);
    if (over > 0) a *= 1.0f - over / 0.2f;
    if (!(a > 0.05f)) { g.arm = 0; SAY(g.nRed, 40, "back after %.2f s", (double)g.back); return; }
    h->gx = x; h->gy = y; h->ga = a;
}
/* When the game hides or shows its whole crosshair (3): had it hidden it with the gun turned away, red could never be seen */
static void StateSay(const Cross* c)
{
    float way[3]; View v; char off[48] = "the gun's angle not known";
    if (c->state == g.state) return;
    if (GunWay(g.gun, way) && ReadView(&v)) snprintf(off, sizeof off, "the gun %.0f deg off the camera", (double)(acosf(fmaxf(-1.0f, fminf(1.0f, Dot(way, v.fwd)))) * 180.0f / LS_PI));
    SAY(g.nState, 60, "the game's crosshair %u -> %u (3: shown), %s", g.state, c->state, off);
    g.state = c->state;
}
/* The log's part for the check: who is locked, how long it took, how far from the middle */
static void LockSay(const Lock* l, const Cross* c, float dt)
{
    char where[96], who[32];
    int some = l->target != 0x7FFF && l->target != 0;
    if (l->locked == g.wasLocked && l->target == g.last.target) { if (some && !l->locked) g.locking += dt; return; }
    if (c->off < 0) snprintf(where, sizeof where, "distance not known"); else snprintf(where, sizeof where, "%.0f units from the middle, %s", (double)c->off, c->off <= F32(k_row + ROW_CIRCLE) * 0.5f ? "inside the old circle" : "OUTSIDE the old circle");
    uint64_t res = some && API->size >= offsetof(HfApi, entity_of_network) + sizeof(void*) && API->entity_of_network != NULL ? EntityOf(API->entity_of_network(g.mod, l->target), NULL) : 0;
    snprintf(who, sizeof who, res ? "%016llX" : "?", (unsigned long long)res);
    if (l->target != g.last.target) g.locking = 0;
    if (l->locked && (!g.wasLocked || l->target != g.last.target)) SAY(g.nLock, 150, "%s: LOCKED on %s after %.2f s, %s", g.name, who, (double)g.locking, where);
    else if (g.wasLocked) SAY(g.nLock, 150, "%s: lock lost (progress %.2f)", g.name, (double)l->progress);
    else if (some) SAY(g.nLock, 150, "%s: a target, %s, %s, progress %.2f", g.name, who, where, (double)l->progress);
    else SAY(g.nLock, 150, "%s: the target is gone, progress %.2f", g.name, (double)l->progress);
    g.wasLocked = l->locked;
}

/* ---- every update, on the game's thread */
static void Tick(HfMod* mod, float dt, void* user)
{
    Hud h; Cross c; Lock l; const char* why = NULL;
    (void)mod; (void)user;
    memset(&h, 0, sizeof h); h.at = LS_NOW();
    if (!(dt > 0)) dt = 0;
    if (dt > 0.1f) dt = 0.1f;
    if (g.row == STUCK && (g.retry -= dt) <= 0) { g.retry = 1.0f; if (RowBack()) { g.row = STOCK; API->log(g.mod, "the crosshair row is the game's again"); } }
    if (!g.ok || g.off) { Publish(&h); return; }
    if (g.screen > 0 && InterlockedExchange(&g.closed, 0)) API->screen_show(g.mod, g.screen, 1);        /* the overlay closed it: open again */
    if (g.row == OURS && !RowStillOurs()) { Publish(&h); return; }

    /* signed: the overlay may have drawn since h.at was taken */
    int drawn = (LONG64)h.at - InterlockedCompareExchange64(&g.drawnAt, 0, 0) < 300, cross = ReadCross(dt, &c), ours = g.gun != 0 && cross && c.row == g.dll + ROW, reads = 0;
    if (ours)
    {
        StateSay(&c);
        reads = ReadLock(g.gun, &l, &why);
        if (reads)
        {
            if (l.progress > g.last.progress + 1e-5f) g.rising = 0.2f; else g.rising -= dt;
            LockSay(&l, &c, dt); g.last = l;
        }
        if (reads && drawn) g.good += dt;
    }
    /* whatever would leave neither ring nor square */
    if (!drawn) why = "the overlay draws nothing";
    else if (!cross) why = "the game's crosshair does not read";
    else if (!ours && c.shown && c.row == g.dll + ROW) why = "the game shows this crosshair and no gun is known";
    else if (!ours || reads) why = NULL;
    if (why != NULL) { g.bad += dt; g.good = 0; g.why = why; } else g.bad = 0;
    if (g.row == STOCK && g.good >= LS_GOOD_S) RowOn();
    else if (g.row == OURS && g.bad >= LS_BAD_S) RowOff(g.why, 0);

    if (g.row == OURS && ours && reads && c.shown)
    {
        h.show = 1; h.dot = LS_CENTRE && !c.dot; h.state = l.locked ? GREEN : WHITE;
        RedStep(&l, dt, &h);
    }
    else { RedNone(); g.aimed = 0; }
    Publish(&h);
}
static void OnWeapon(HfMod* mod, const HfWeaponEvent* e, void* user)
{
    (void)mod; (void)user;
    if (e->entity != g.gun) { g.agreed = 0; memset(&g.last, 0, sizeof g.last); g.last.target = 0x7FFF; g.wasLocked = 0; g.rising = g.locking = 0; g.bad = 0; }
    g.aimed = 0; g.gun = e->entity == 0xFFFFFFFFu ? 0 : e->entity; g.resource = e->resource; g.name = NULL;
    for (size_t i = 0; i < sizeof k_guns / sizeof k_guns[0]; i++) if (k_guns[i].resource == e->resource) g.name = k_guns[i].name;
    if (g.gun != 0 && g.name != NULL) SAY(g.nShow, 40, "in hand: %s", g.name);
    if (g.name == NULL) g.name = "another gun with this crosshair";
}

/* ---- the square, on the overlay's thread */
static int DrawSquare(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    Hud h; ULONGLONG now = LS_NOW();
    (void)user; (void)dt;
    if (in != NULL && in->closing) { InterlockedExchange(&g.closed, 1); return 0; }
    if (d == NULL || d->size < offsetof(HfDraw, text) || d->lines == NULL || d->circle == NULL) return 1;
    InterlockedExchange64(&g.drawnAt, (LONG64)now);
    AcquireSRWLockShared(&g.lock); h = g.hud; ReleaseSRWLockShared(&g.lock);
    if (!h.show || (now > h.at && now - h.at > 300)) return 1;      /* nothing to show, or the game stopped updating (a loading screen) */
    const HfColour line = h.state == RED ? HF_RGBA(255, 58, 44, LS_ALPHA) : h.state == GREEN ? HF_RGBA(70, 235, 90, LS_ALPHA) : HF_RGBA(255, 255, 255, LS_ALPHA);
    const float cx = d->width * 0.5f, cy = 540.0f, s = LS_HALF, c = LS_HALF - LS_CUT, a = LS_HALF - LS_CUT - LS_ARM;
    for (int k = 0; k < 4; k++)
    {
        const float sx = k & 1 ? 1.0f : -1.0f, sy = k & 2 ? 1.0f : -1.0f;
        const HfPoint p[4] = {{cx + sx * a, cy + sy * s}, {cx + sx * c, cy + sy * s}, {cx + sx * s, cy + sy * c}, {cx + sx * s, cy + sy * a}};
        d->lines(p, 4, line, LS_LINE, 0);
    }
    if (h.dot) d->circle(cx, cy, 2.0f, h.state == RED ? HF_RGBA(255, 58, 44, 245) : HF_RGBA(255, 255, 255, 230), 0, 0.0f);
    if (h.ga > 0.05f)                               /* where the gun points */
    {
        const int al = (int)(245.0f * fminf(1.0f, h.ga)); const HfColour m = h.state == RED ? HF_RGBA(255, 58, 44, al) : HF_RGBA(255, 255, 255, al);
        d->circle(cx + h.gx, cy + h.gy, LS_GUN_R, 0, m, 2.6f); d->circle(cx + h.gx, cy + h.gy, 2.4f, m, 0, 0.0f);
    }
    return 1;
}

/* ---- the start */
/* The four guns' lock settings, for the log only */
static void GunsSay(void)
{
    uint8_t t[32 + 18 * 16 + 10 * 0x7C]; uintptr_t at = 0, em = Cell(CELL_ENTITIES);
    if (em == 0 || !Rd(em + 0xF12B50, &at, 8) || at < 0x10000 || !Rd(at - 32, t, sizeof t) || U32(t) != 219) { API->log(g.mod, "the guns' lock settings do not read (only this log misses them)"); return; }
    for (size_t i = 0; i < sizeof k_guns / sizeof k_guns[0]; i++)
    {
        uint32_t s = (uint32_t)(k_guns[i].resource % 18), n = 0, st = 0, type = 0; float range = 0;
        while (n < 18 && U64(t + 32 + s * 16) != k_guns[i].resource) { s = (s + 1) % 18; n++; }
        uint32_t index = U32(t + 32 + s * 16 + 8);
        if (n == 18 || index >= 10) { API->log(g.mod, "%s: no lock settings found", k_guns[i].name); continue; }
        const uint8_t* r = t + 32 + 18 * 16 + index * 0x7C; uintptr_t eye = API->component_record("SensorEyeComponentData", k_guns[i].resource, &st);
        if (eye == 0 || !Rd(eye, &range, 4)) range = -1;
        uintptr_t wd = API->component_record("WeaponDataComponentData", k_guns[i].resource, &st);
        if (wd == 0 || !Rd(wd + 0x190, &type, 4)) type = 0xFFFF;
        API->log(g.mod, "%s: lock %.2f s, lost after %.2f s (target gone) / %.2f s (outside), search factor %.2f, lock %s, range %.0f m, crosshair type %u%s", k_guns[i].name, (double)F32(r + 0x10), (double)F32(r + 0x14),
            (double)F32(r + 0x18), (double)F32(r + 0x24), r[0x1C] ? "on" : "off", (double)range, type, type == 16 ? "" : " (not 16: no square for it)");
    }
}
static void OnReady(HfMod* mod, HfEvent event, void* user)
{
    size_t size = 0; const HfApi* hf = HF_API(mod);
    (void)event; (void)user;
    if (g.ok || g.off) return;                      /* it comes again when the game reads its entity data anew */
    if (hf->build_id == NULL || strcmp(hf->build_id(), LS_GAME_BUILD) != 0) { RowOff("made for game build " LS_GAME_BUILD ", this is another", 1); return; }
    g.dll = hf->module_base("game.dll", &size);
    if (g.dll == 0 || size < CELL_MENUS + 8) { RowOff("game.dll is not as expected", 1); return; }
    for (size_t i = 0; i < sizeof k_pins / sizeof k_pins[0]; i++)
    {
        uint8_t b[48];
        if (Rd(g.dll + k_pins[i].at, b, k_pins[i].n) && memcmp(b, k_pins[i].b, k_pins[i].n) == 0) continue;
        hf->log(mod, "the game's code at +%X is not the one this mod knows", k_pins[i].at); RowOff("the game's code differs", 1); return;
    }
    if (!RowAsStock()) return;
    hf->log(mod, "build " LS_GAME_BUILD ", the game's code and the crosshair row are as expected");
    GunsSay();
    g.desc = hf_fn_EntityDescriptor(mod); g.unitOf = hf_fn_UnitFromHandle(mod);
    if (g.desc == NULL || g.unitOf == NULL) hf->log(mod, "where a gun points cannot be read here: the square never turns red");
    g.def.size = sizeof g.def; g.def.name = "Lock-On Square"; g.def.draw = DrawSquare;
    g.screen = hf->add_screen(mod, &g.def);
    if (g.screen <= 0) { RowOff("the overlay refused the square's screen", 1); return; }
    hf->screen_show(mod, g.screen, 1);
    g.ok = 1;
    Status("ready: take a Spear, W.A.S.P., P-33 or P-92 in hand");
}
static void OnEnd(HfMod* mod, HfEvent event, void* user) { (void)mod; (void)event; (void)user; if (!g.off) RowOff("the session ends", 0); g.off = 1; }

HF_MOD_EXPORT int hellforge_mod_unload(const HfApi* hf, HfMod* mod, uint32_t reason)
{
    Hud h;
    (void)hf; (void)mod; (void)reason;
    memset(&h, 0, sizeof h); Publish(&h);
    if (!g.off || g.row != STOCK) RowOff("the mod is switched off", 1);
    return 0;
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 17 || hf->size < offsetof(HfApi, screen_show) + sizeof(void*) || hf->add_screen == NULL || hf->screen_show == NULL) return 1;
    g.mod = mod; g.last.target = 0x7FFF; g.name = "?";
    if (hf->on(mod, HF_EVENT_ENTITIES_READY, OnReady, NULL) != 0 || hf_on_weapon(mod, OnWeapon, NULL, 0) != 0 || !hf->on_game_thread(mod, Tick, NULL))
    { hf->log(mod, "the loader refused a callback (%s): nothing is changed", hf->last_log(mod)); return 1; }
    hf->on(mod, HF_EVENT_SESSION_END, OnEnd, NULL);
    return 0;
}
