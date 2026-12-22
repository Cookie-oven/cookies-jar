/* SEAF Artillery Loadout (cookie.seaf-artillery-loadout) 0.1.0, HellForge SDK 16. 2026-11-19.
 *
 * Shows the shells loaded into the SEAF Artillery, in firing order, and which one the next call-in fires: a strip of
 * coloured squares at the top of the screen (the next shell first, outlined, with its name), drawn through Cookie
 * Overlay (cookie.overlay) while a mission has loaded shells.
 *
 * A port of chef's SEAF Artillery Loadout 1.0.0 (a Lua mod for the old loader; read for the method, its HUD drawing
 * not taken). How it reads the shells, unchanged: the game keeps the artillery's shell racks in a component manager
 * (a pointer in game.dll): +8 the rack count, +0x50 the networked state records, 44 bytes each: +0 the shell count,
 * +4.. up to 8 projectile types, +0x24 the "ready order" (0xFFFFFFFF: not ready). The call-in fires the ready racks in
 * ready order, each from its first shell. The state is networked, so a client reads the same list as the host.
 *
 * The manager's address: the old mod's code patterns are tried first (find_pattern); when they do not match and the
 * build is the one the address is known for, game.dll + 0x3326710 is used (the old mod's own cached address; this is
 * the same build: its projectile table address 0x37C7670 is the one HellForge itself uses, projectiles.c). On any
 * other build with no pattern match the mod stays off. Nothing is written to the game, only read. */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "cookie_overlay.h"
#include "config.h"

#define SEAF_VERSION "0.1.0"
#define GAME_BUILD "25480438"
#define RACK_GLOBAL 0x3326710u   /* game.dll: the pointer to the shell-rack component manager */
#define PROJ_TABLE 0x37C7670u    /* game.dll: projectile type -> settings row (8-byte pointers) */
#define LAYER "seaf-artillery"
#define MAX_RACKS 8
#define MAX_SHELLS 64

enum { K_EXPLOSIVE, K_HIGH_YIELD, K_MINI_NUKE, K_NAPALM, K_SMOKE, K_STATIC, K_UNKNOWN, K_COUNT };
typedef struct { const char* name; uint32_t color; uint32_t text[2]; } Kind;
/* colours: the old mod's; text: the two display-name ids a shell's projectile row carries (+4, +8) */
static const Kind kKinds[K_COUNT] = {
    {"EXPLOSIVE", 0xFF96A248u, {0x4CD8B3F6u, 0x02694B60u}},
    {"HIGH-YIELD", 0xFFF48428u, {0x67C62820u, 0x1E12F273u}},
    {"MINI NUKE", 0xFF222222u, {0x36BC898Fu, 0xD84656B7u}},
    {"NAPALM", 0xFFE24028u, {0x38A1A8DCu, 0x780FF8A9u}},
    {"SMOKE", 0xFFC4C4C4u, {0x09687C34u, 0xF73287FEu}},
    {"STATIC FIELD", 0xFF54ACFFu, {0xCE97A651u, 0x5D4CBC38u}},
    {"UNKNOWN", 0xFF787878u, {0, 0}},
};
/* the six shells' projectile rows in build 25480438 (HellForge internals.md; the names checked in a row dump) */
static const struct { uint32_t type; int kind; } kRows[] = {
    {71, K_EXPLOSIVE}, {339, K_HIGH_YIELD}, {99, K_MINI_NUKE}, {145, K_NAPALM}, {10, K_SMOKE}, {92, K_STATIC}};

static const HfApi* g_hf;
static uintptr_t g_game, g_rack;      /* game.dll's base; where the manager's pointer is (0: not found, the mod is off) */
static int g_inMission, g_shown, g_readFails;
static float g_since, g_now, g_coNext;
static uint32_t g_types[MAX_SHELLS];
static int g_count = -1;
static float g_drawnW, g_drawnH;
static const CoApi* g_co;

static int KindOf(uint32_t type)
{
    for (size_t i = 0; i < sizeof kRows / sizeof kRows[0]; i++) if (kRows[i].type == type) return kRows[i].kind;
    /* another row (a mod's shell, a game update): by the display-name ids in its settings row */
    uintptr_t row = 0;
    uint32_t ids[3];
    if (type == 0 || type >= 65536u || g_game == 0 || g_hf->read(g_game + PROJ_TABLE + (uintptr_t)type * 8u, &row, sizeof row) != 0 || row == 0 ||
        g_hf->read(row, ids, sizeof ids) != 0) return K_UNKNOWN;
    for (int k = 0; k < K_UNKNOWN; k++)
        if (ids[1] == kKinds[k].text[0] || ids[1] == kKinds[k].text[1] || ids[2] == kKinds[k].text[0] || ids[2] == kKinds[k].text[1]) return k;
    return K_UNKNOWN;
}

/* The loaded shells in firing order. Returns their count, or -1 when the artillery cannot be read. */
static int ReadQueue(uint32_t* out, int max, char* raw, size_t rawSize)
{
    uintptr_t manager = 0;
    uint8_t head[0x58];
    if (raw && rawSize) raw[0] = 0;
    if (g_rack == 0 || g_hf->read(g_rack, &manager, sizeof manager) != 0 || manager == 0 || g_hf->read(manager, head, sizeof head) != 0) return -1;
    uint32_t n;
    uintptr_t state;
    memcpy(&n, head + 8, 4);
    memcpy(&state, head + 0x50, sizeof state);
    if (n > MAX_RACKS) n = MAX_RACKS;
    if (n == 0 || state == 0) return 0;
    uint8_t records[44 * MAX_RACKS];
    if (g_hf->read(state, records, 44u * n) != 0) return -1;
    struct { uint32_t index, ready, count, v[8]; } racks[MAX_RACKS];
    int ready = 0;
    for (uint32_t i = 0; i < n; i++)
    {
        const uint8_t* r = records + 44u * i;
        uint32_t count, order;
        memcpy(&count, r, 4);
        memcpy(&order, r + 0x24, 4);
        if (count == 0 || count > 8 || order == 0xFFFFFFFFu) continue;
        racks[ready].index = i; racks[ready].ready = order; racks[ready].count = count;
        memcpy(racks[ready].v, r + 4, 4u * count);
        ready++;
    }
    for (int a = 1; a < ready; a++)   /* by ready order, then by rack */
        for (int b = a; b > 0 && (racks[b].ready < racks[b - 1].ready || (racks[b].ready == racks[b - 1].ready && racks[b].index < racks[b - 1].index)); b--)
        {
            __typeof__(racks[0]) t = racks[b]; racks[b] = racks[b - 1]; racks[b - 1] = t;
        }
    int total = 0;
    size_t used = 0;
    for (int a = 0; a < ready; a++)
    {
        if (raw && used < rawSize) used += (size_t)snprintf(raw + used, rawSize - used, "%srack %u ready %u:", a ? "; " : "", racks[a].index, racks[a].ready);
        for (uint32_t k = 0; k < racks[a].count; k++)
        {
            if (total < max) out[total++] = racks[a].v[k];
            if (raw && used < rawSize) used += (size_t)snprintf(raw + used, rawSize - used, " %u", racks[a].v[k]);
        }
    }
    return total;
}

static const CoApi* Overlay(void)
{
    if (!g_co && g_now >= g_coNext)
    {
        g_coNext = g_now + 2.0f;
        HMODULE m = GetModuleHandleA("cookie_overlay.dll");
        CoGetApi get = m ? (CoGetApi)(void*)GetProcAddress(m, "cookie_overlay_api") : NULL;
        const CoApi* co = get ? get() : NULL;
        if (co && co->version >= 1 && co->size >= sizeof(CoApi)) g_co = co;
    }
    return g_co;
}

static void Rect(CoShape* s, int* n, float x, float y, float w, float h, uint32_t color)
{
    if (*n >= CO_MAX_SHAPES) return;
    CoShape* r = &s[(*n)++];
    memset(r, 0, sizeof *r);
    r->kind = CO_RECT; r->color = color; r->x = x; r->y = y; r->w = w; r->h = h;
}
static void Text(CoShape* s, int* n, float x, float y, float w, float h, float size, uint32_t color, uint32_t flags, const char* text)
{
    if (*n >= CO_MAX_SHAPES) return;
    CoShape* r = &s[(*n)++];
    memset(r, 0, sizeof *r);
    r->kind = CO_TEXT; r->color = color; r->flags = flags; r->x = x; r->y = y; r->w = w; r->h = h; r->size = size;
    snprintf(r->text, sizeof r->text, "%s", text);
}

/* The strip: "SEAF", a square per loaded shell (next first, outlined, a marker under it), then the next shell's name. */
static int Build(CoShape* s, const uint32_t* types, int count, float sw, float sh)
{
    int n = 0;
    float k = sh / 1080.0f;
    float box = SEAF_BOX * k, gap = SEAF_GAP * k, ts = SEAF_TEXT * k, pad = 8.0f * k;
    float labelW = 46.0f * k, nameW = SEAF_SHOW_NAMES ? 150.0f * k : 0.0f;
    float squares = (float)count * box + (float)(count - 1) * gap;
    float width = pad + labelW + squares + (nameW > 0 ? gap * 2 + nameW : 0) + pad;
    float x = sw * SEAF_CENTER_X - width * 0.5f, y = sh * SEAF_TOP_Y, height = box + pad * 2;
    Rect(s, &n, x, y, width, height, 0x90000000u);
    Text(s, &n, x + pad, y, labelW, height, ts, 0xFFE8E8E8u, CO_CENTER_Y, "SEAF");
    float bx = x + pad + labelW;
    for (int i = 0; i < count; i++)
    {
        int kind = KindOf(types[i]);
        float edge = (i == 0 ? 2.0f : 1.0f) * k;
        if (edge < 1.0f) edge = 1.0f;
        Rect(s, &n, bx - edge, y + pad - edge, box + edge * 2, box + edge * 2, i == 0 ? 0xFFFFFFFFu : 0xA0B0B0B0u);
        Rect(s, &n, bx, y + pad, box, box, kKinds[kind].color);
        if (i == 0) Rect(s, &n, bx + box * 0.25f, y + pad + box + edge + 2.0f * k, box * 0.5f, 2.0f * k, 0xFFFFFFFFu);   /* next */
        bx += box + gap;
    }
    if (nameW > 0 && count > 0)
        Text(s, &n, bx + gap, y, nameW, height, ts, 0xFFFFFFFFu, CO_CENTER_Y | CO_FIT, kKinds[KindOf(types[0])].name);
    return n;
}

static void Hide(void)
{
    if (g_shown && g_co) g_co->set_layer(LAYER, NULL, 0);
    g_shown = 0;
}

static void Show(HfMod* mod, const uint32_t* types, int count, int changed)
{
    const CoApi* co = Overlay();
    float w = 0, h = 0;
    if (co == NULL || !co->ready() || !co->screen(&w, &h) || w < 320 || h < 200) return;
    if (!changed && g_shown && w == g_drawnW && h == g_drawnH) return;
    static CoShape shapes[8 + MAX_SHELLS * 3];
    int n = Build(shapes, types, count, w, h);
    if (co->set_layer(LAYER, shapes, (uint32_t)n) == 0) { g_shown = 1; g_drawnW = w; g_drawnH = h; }
    else if (!g_shown) g_hf->log(mod, "the overlay refused the strip (%d shapes)", n);
}

static void Look(HfMod* mod)
{
    uint32_t types[MAX_SHELLS];
    char raw[256];
    int count = ReadQueue(types, MAX_SHELLS, raw, sizeof raw);
    if (count < 0)
    {
        /* twice in a row: nothing is shown rather than an old list */
        if (++g_readFails == 2 && g_count > 0) { g_count = 0; Hide(); g_hf->log(mod, "loaded shells: the artillery could not be read (none shown)"); }
        return;
    }
    g_readFails = 0;
    int changed = count != g_count || memcmp(types, g_types, sizeof(uint32_t) * (size_t)count) != 0;
    if (changed)
    {
        char line[400];
        size_t used = 0;
        line[0] = 0;
        for (int i = 0; i < count && used < sizeof line; i++)
            used += (size_t)snprintf(line + used, sizeof line - used, "%s%s", i ? ", " : "", kKinds[KindOf(types[i])].name);
        g_hf->log(mod, "loaded shells (next first): %s", count ? line : "none");
        if (SEAF_DIAG && count) g_hf->log(mod, "  raw: %s", raw);
        memcpy(g_types, types, sizeof(uint32_t) * (size_t)count);
        g_count = count;
    }
    if (count == 0) Hide();
    else Show(mod, types, count, changed);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    g_now += dt;
    if (g_rack == 0) return;
    if (!g_inMission) { if (g_shown) Hide(); return; }
    if ((g_since += dt) < SEAF_LOOK_SECONDS) return;
    g_since = 0;
    Look(mod);
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)mod; (void)e; (void)user;
    g_inMission = 1; g_count = -1; g_readFails = 0; g_since = SEAF_LOOK_SECONDS;
}
static void MissionEnd(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)mod; (void)e; (void)user;
    g_inMission = 0; g_count = -1;
    Hide();
}

/* A rip-relative address read out of a code pattern's match: the 4 bytes at `at`, relative to the byte after them. */
static uintptr_t RipTarget(const char* pattern, uint32_t at)
{
    uintptr_t match = g_hf->find_pattern("game.dll", pattern);
    int32_t displacement;
    if (match == 0 || g_hf->read(match + at, &displacement, sizeof displacement) != 0) return 0;
    return match + at + 4 + (intptr_t)displacement;
}

static void GameLoaded(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    size_t size = 0;
    g_game = g_hf->module_base("game.dll", &size);
    if (g_game == 0) { g_hf->log(mod, "game.dll not found: off"); return; }
    uintptr_t a = RipTarget("48 8B 2D ?? ?? ?? ?? 0F 84 ?? ?? ?? ?? 44 8B 4D 28 33 C9 44 8B 55 30", 3);
    uintptr_t b = RipTarget("4C 8B 1D ?? ?? ?? ?? 0F 84 ?? ?? ?? ?? 48 89 5C 24 30", 3);
    int known = strcmp(g_hf->build_id(), GAME_BUILD) == 0;
    uintptr_t expected = g_game + RACK_GLOBAL;
    if (a != 0 && (b == 0 || a == b)) g_rack = a;
    else if (a == 0 && b != 0) g_rack = b;
    else if (known) g_rack = expected;   /* the patterns disagree or are gone, but the build is the known one */
    if (g_rack != 0 && (g_rack < g_game || g_rack >= g_game + size)) g_rack = known ? expected : 0;
    g_hf->log(mod, "shell racks: patterns %s / %s (game.dll+%llx / +%llx), build %s%s -> %s game.dll+%llx", a ? "found" : "no match", b ? "found" : "no match",
        (unsigned long long)(a ? a - g_game : 0), (unsigned long long)(b ? b - g_game : 0), g_hf->build_id(), known ? " (known: +3326710)" : " (not the known build)",
        g_rack ? "reading at" : "OFF,", (unsigned long long)(g_rack ? g_rack - g_game : 0));
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    g_hf = hf;
    hf->on(mod, HF_EVENT_GAME_LOADED, GameLoaded, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    if (!hf->on_game_thread(mod, Tick, NULL)) { hf->log(mod, "no game-thread hook: off"); return 1; }
    hf->log(mod, "SEAF Artillery Loadout " SEAF_VERSION ": shows the loaded shells in firing order (needs Cookie Overlay to draw; the log lists them either way)");
    return 0;
}
