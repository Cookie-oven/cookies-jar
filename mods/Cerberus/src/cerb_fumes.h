/* PLAS-3 Cerberus 0.4.0: steam from the vents of the gun and the pack while the barrels are locked. 0.5.1: the burst at the lock.
 *
 * The steam is our own two effects, made from the stock looping vent steam B9C8818A8663B7E0 (game/build_fumes.py: the stock one is a
 * half-metre hiss whose smoke is nearly clear; ours hangs about a second): a jet along its own +Y, full for the pack, smaller and
 * lighter for the gun. They are in the gun's own package, which is in whenever a Cerberus is there. The engine's own world functions make it, through the table at
 * [[game.dll+3326308]+8], the way the game's own effect starter does it (game.dll+1779A10: create, then link to a unit's node):
 *   +280 create(world, effect, world pose) -> id   +340 link(world, id, unit, node, pose in the node, orphan rule, 1)
 *   +2B0 stop making new smoke                     +2A0 destroy
 * All of them put an order in the world's own queue (its count at world +230048; the engine stops the game at 8192, so nothing is
 * made over 4000; stopping and taking away goes on to 7900, or a vent would blow for ever). Game thread only. Game build 25480438 only: the table must point at the functions whose bytes were read.
 *
 * The burst ("nova", game/build_nova.py: the user, "custom explosion, visible plasma dissipation"): our own effect too, one at each lock,
 * upright at the pack (the gun, if the pack is not to be found): a shell of plasma out to the Barks' 6 m, then haze and embers that are
 * gone before the barrels open. It is only light: the Barks' damage and stun are cerb_modes.h's. It ends by itself (its header says 5 s,
 * as the stock blast's it was made from), so it is made and forgotten, as the game does with its blasts. Its lightning's material is in
 * the Scorcher's package: without that none is made. A burst that cannot be made within NOVA_LATE is left out.
 *
 * Whose: yours (the mod's own count knows the lock), and another player's when their pack's count drops to nothing at once, which
 * is what the lock does to it. Whether that count is sent to other players is not known: if not, theirs simply shows no steam. */
#ifndef CERB_FUMES_H
#define CERB_FUMES_H
#define STEAM_GUN "cookie/cerberus/fx/vent_gun"
#define STEAM_PACK "cookie/cerberus/fx/vent_pack"
#define NOVA "cookie/cerberus/fx/nova"
#define NOVA_LATE 0.15f                         /* seconds: its haze lives 3.85, the lock lasts 4 */
#define STEAM_PACKAGE 0xB2C627B3BA7E0C0Aull     /* the gun's own (data/ patch_6); asked for once a Cerberus is seen, so it costs nothing */
#define G_WORLD 0x346BFA0u                      /* game.dll: the world the game's own effects go into */
#define W_QUEUE 0x230048u
#define X_FX_CREATE 0x337D60u
#define X_FX_CREATE_PIN "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 20 49 8B F0 48 8B EA"
#define X_FX_LINK 0x3383C0u
#define X_FX_LINK_PIN "44 8B D2 B8 01 00 00 00 F0 0F C1 81 48 00 23 00"
#define X_FX_STOP 0x338150u                     /* stop and destroy start alike: told apart by their own mark at +23 */
#define X_FX_STOP_PIN "4C 8D 81 40 00 17 00 B8 01 00 00 00 F0 41 0F C1 80 08 00 0C 00 3D 00 20 00 00 72 0B C7 04 25 00 00 00 00 5A"
#define X_FX_DESTROY 0x3380C0u
#define X_FX_DESTROY_PIN "4C 8D 81 40 00 17 00 B8 01 00 00 00 F0 41 0F C1 80 08 00 0C 00 3D 00 20 00 00 72 0B C7 04 25 00 00 00 00 4F"
#define STEAM_FADE 2.0f                         /* seconds the last smoke gets after the vents close (the longest puff lives 1.5) */

typedef uint32_t (*FxCreateFn)(uintptr_t world, uint64_t effect, const float* pose);
typedef void (*FxLinkFn)(uintptr_t world, uint32_t id, uint32_t unit, uint32_t node, const float* pose, uint32_t orphan, uint8_t on);
typedef void (*FxIdFn)(uintptr_t world, uint32_t id);

/* The vents: on the gun or the pack, the place (the unit's own space) and the way the steam goes. 0.7.1 (the user: "rework on the cooling
 * steam jets, backpack especially, the one on top doesnt make sense at all", then "just where they are placed"; pick C, sides + top
 * corners): the lone jet out of the top box is gone; left and right are twins; the steam is as it was. The corners blow a little under
 * level, or they would hang in the middle of the view over the shoulder (game/tests/vent_check.py). 0.7.2: the gun's four are
 * 0.7.0's again, number for number (0.7.1 had them nearly flat to the sides; the user: "less visible, at least on the gun which i liked
 * before"): they rise through the view. The back pair starts 6 cm off the barrels: known, and liked so. */
#define VENTS 8
static const struct { uint8_t pack; float at[3], way[3]; } kVents[VENTS] = {
    {0, {-0.132f, 0.815f, 0.050f}, {-0.80f, -0.10f, 0.60f}}, {0, {0.132f, 0.815f, 0.050f}, {0.80f, -0.10f, 0.60f}},   /* where the body ends and the bare barrels start */
    {0, {-0.085f, 1.050f, 0.045f}, {-0.60f, 0.05f, 0.80f}}, {0, {0.085f, 1.050f, 0.045f}, {0.60f, 0.05f, 0.80f}},     /* the muzzle block's slots */
    {1, {-0.218f, 0.195f, -0.080f}, {-0.93f, 0.33f, -0.20f}}, {1, {0.218f, 0.195f, -0.080f}, {0.93f, 0.33f, -0.20f}},   /* the flanks' vent plates */
    {1, {-0.203f, 0.165f, 0.252f}, {-0.93f, 0.25f, -0.20f}}, {1, {0.203f, 0.165f, 0.252f}, {0.93f, 0.25f, -0.20f}}};   /* the top box's two ends */

static struct { int state; FxCreateFn create; FxLinkFn link; FxIdFn stop, destroy; uintptr_t game, world, shut; uint64_t effect[2], nova; int lines, bursts, misses, sparks, refused; } g_fx;      /* shut: the world to stop things in, 0: not now; effect: the gun's, the pack's; sparks: the Scorcher's package is in (-1: refused, not this session) */
typedef struct
{
    uint32_t avatar, gun;                        /* whose; the Cerberus last seen in their hands */
    int was; float due;                          /* locked at the last look; seconds the burst may still come */
    int on; float left;                          /* steaming; seconds until the last smoke is taken away */
    uint32_t id[VENTS], unit[VENTS];             /* 0: none */
    uint32_t pack, prev; float locked;           /* another player's: their pack's count at the last look; their lock's time left */
} Steam;
static Steam g_steam[DRAW_SLOTS];

/* The world to make effects in, or 0: not now. Another world than last time: what was made is gone with the old one. */
static uintptr_t SteamWorld(HfMod* mod)
{
    uint64_t world = 0; uint32_t queued = 0;
    if (!Rd(mod, g_fx.game + G_WORLD, &world, 8) || world < 0x10000 || (world & 7) != 0) world = 0;
    if ((uintptr_t)world != g_fx.world) { for (int i = 0; i < DRAW_SLOTS; i++) { memset(g_steam[i].id, 0, sizeof g_steam[i].id); g_steam[i].on = 0; } g_fx.world = (uintptr_t)world; }
    if (world != 0 && !Rd(mod, (uintptr_t)world + W_QUEUE, &queued, 4)) world = 0;
    g_fx.shut = queued < 7900u ? (uintptr_t)world : 0;
    return queued < 4000u ? (uintptr_t)world : 0;
}
static int SteamReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (g_fx.state) return g_fx.state > 0;
    if (g_draw.state == 0) return 0;             /* DrawReady first: the unit and node lookups are its */
    g_fx.state = -1;
    const char* why = NULL; uint64_t engine = 0, api = 0, f[4] = {0};
    static const uint32_t at[4] = {0x280u, 0x340u, 0x2B0u, 0x2A0u}, is[4] = {X_FX_CREATE, X_FX_LINK, X_FX_STOP, X_FX_DESTROY};
    static const char* const pin[4] = {X_FX_CREATE_PIN, X_FX_LINK_PIN, X_FX_STOP_PIN, X_FX_DESTROY_PIN};
    if (g_draw.state < 0) why = "the unit lookups are not there";
    else
    {
        uintptr_t exe = hf->module_base("helldivers2.exe", NULL); g_fx.game = hf->module_base("game.dll", NULL);
        if (!Rd(mod, g_fx.game + G_ENGINE, &engine, 8) || !Rd(mod, (uintptr_t)engine + 8u, &api, 8)) why = "the engine's world functions do not read";
        for (int k = 0; why == NULL && k < 4; k++)
            if (!Rd(mod, (uintptr_t)api + at[k], &f[k], 8) || f[k] != exe + is[k] || !hf->code_matches(exe + is[k], pin[k])) why = "an engine function is not the one that was read";
    }
    if (why == NULL) { g_fx.create = (FxCreateFn)(uintptr_t)f[0]; g_fx.link = (FxLinkFn)(uintptr_t)f[1]; g_fx.stop = (FxIdFn)(uintptr_t)f[2]; g_fx.destroy = (FxIdFn)(uintptr_t)f[3]; g_fx.state = 1; g_fx.effect[0] = hf->resource_hash(STEAM_GUN); g_fx.effect[1] = hf->resource_hash(STEAM_PACK); g_fx.nova = hf->resource_hash(NOVA); }
    hf->log(mod, "steam: %s%s", why == NULL ? "ready: the vents blow while the barrels are locked" : "OFF this session: ", why == NULL ? "" : why);
    return g_fx.state > 0;
}
/* a vent's pose in its node: +Y the way out */
static void VentPose(int v, float L[16])
{
    BV y = bnorm(bvp(kVents[v].way), bv(0, 0, 1)), x = bnorm(bcross(y, fabsf(y.z) < 0.9f ? bv(0, 0, 1) : bv(1, 0, 0)), bv(1, 0, 0)), z = bcross(x, y), p = bvp(kVents[v].at);
    if (kVents[v].pack) p = bsub(p, bvp(kPackBoss));        /* the gun's boss rests at the gun's own zero */
    const float out[16] = {x.x, x.y, x.z, 0, y.x, y.y, y.z, 0, z.x, z.y, z.z, 0, p.x, p.y, p.z, 1}; memcpy(L, out, 64);
}
static void SteamOff(Steam* S, int now)      /* now: taken away at once; else no new smoke, the last fades */
{
    for (int v = 0; v < VENTS; v++)
    {
        if (S->id[v] == 0) continue;
        if (now || !DrUnit(S->unit[v])) { if (g_fx.shut) g_fx.destroy(g_fx.shut, S->id[v]); S->id[v] = 0; }
        else if (S->on && g_fx.shut) g_fx.stop(g_fx.shut, S->id[v]);
    }
    if (S->on || now) S->left = now ? 0.0f : STEAM_FADE;
    S->on = 0;
}
static void SteamOn(HfMod* mod, Steam* S, uintptr_t world, uint32_t gun, uint32_t pack)
{
    int made = 0, boss[2] = {gun ? DrNode(gun, CERB_PACK_BOSS_NAME) : -1, pack ? DrNode(pack, CERB_PACK_BOSS_NAME) : -1};
    for (int v = 0; v < VENTS; v++)
    {
        uint32_t ref = kVents[v].pack ? pack : gun; int node = boss[kVents[v].pack]; float W[16], L[16], P[16];
        S->id[v] = 0; S->unit[v] = ref;
        if (ref == 0 || node < 0 || !DrWorld(DrUnit(ref), node, W)) continue;
        VentPose(v, L);
        for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) P[4 * r + c] = c == 3 ? (r == 3 ? 1.0f : 0.0f) : L[4 * r] * W[c] + L[4 * r + 1] * W[4 + c] + L[4 * r + 2] * W[8 + c] + (r == 3 ? W[12 + c] : 0.0f);
        uint32_t id = g_fx.create(world, g_fx.effect[kVents[v].pack], P);
        if (id == 0 || id == 0xFFFFFFFFu) continue;
        g_fx.link(world, id, ref, (uint32_t)node, L, 0, 1);
        S->id[v] = id; made++;
    }
    S->on = 1; S->left = 0.0f;
    if (g_fx.lines++ < 20) HF_API(mod)->log(mod, "steam: player %d: %d of %d vents blow (gun unit %08x, pack unit %08x)", (int)(S - g_steam), made, VENTS, gun, pack);
}
static void Burst(HfMod* mod, Steam* S, uintptr_t world, uint32_t gun, uint32_t pack)
{
    float W[16]; int node = pack ? DrNode(pack, CERB_PACK_BOSS_NAME) : -1, at = pack != 0 && node >= 0 && DrWorld(DrUnit(pack), node, W) ? 1 : 0;
    if (!at) { node = gun ? DrNode(gun, CERB_PACK_BOSS_NAME) : -1; at = gun != 0 && node >= 0 && DrWorld(DrUnit(gun), node, W) ? 2 : 0; }
    if (!at) return;
    const float P[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, W[12], W[13], W[14], 1};
    uint32_t id = g_fx.create(world, g_fx.nova, P); S->due = 0.0f;
    if (g_fx.bursts++ < 20) HF_API(mod)->log(mod, "burst: player %d: effect %08x at the %s, %.1f %.1f %.1f", (int)(S - g_steam), id, at == 1 ? "pack" : "gun", (double)W[12], (double)W[13], (double)W[14]);
}
static void SteamOne(HfMod* mod, Steam* S, uintptr_t world, float dt, uint32_t avatar, uint32_t held, int locked)
{
    uint64_t res = 0;
    if (avatar != S->avatar) { SteamOff(S, 1); memset(S, 0, sizeof *S); S->avatar = avatar; S->prev = CERB_UNKNOWN; S->was = locked > 0; }      /* a lock that goes on has had its burst */
    if (held != 0) S->gun = held;                /* put away it stays on the back, and steams there */
    if (locked < 0)                              /* another player's: told by their pack */
    {
        uint32_t pack = avatar ? WornPack(mod, avatar) : 0, have = CERB_UNKNOWN; uintptr_t at = pack ? CountAt(mod, pack) : 0;
        if (at == 0 || !Rd(mod, at, &have, 4) || have > CERB_PACK_ROUNDS) have = CERB_UNKNOWN;
        if (pack != S->pack || have == CERB_UNKNOWN) S->locked = 0.0f;
        else if (have != 0) S->locked = 0.0f;
        else if (S->prev != CERB_UNKNOWN && S->prev > 12u) S->locked = CERB_LOCK_SECONDS;     /* gunfire takes one at a time */
        else S->locked = S->locked > dt ? S->locked - dt : 0.0f;
        S->pack = pack; S->prev = have; locked = S->locked > 0.0f;
    }
    if (!locked) S->due = 0.0f;
    else if (!S->was) S->due = NOVA_LATE;
    S->was = locked;
    uint32_t pack = 0, gun = 0;
    if (locked && world && (!S->on || S->due > 0.0f))
    {
        pack = DrUnitRef(WornPack(mod, avatar), &res); gun = S->gun ? DrUnitRef(S->gun, &res) : 0;
        if (gun != 0 && res != (uint64_t)g_weapon) { gun = 0; S->gun = 0; }
        if (S->due > 0.0f && g_fx.sparks > 0) Burst(mod, S, world, gun, pack);
    }
    if (locked && !S->on && world)
    {
        if (S->left > 0.0f) SteamOff(S, 1);
        if (gun != 0 || pack != 0) SteamOn(mod, S, world, gun, pack);
    }
    else if (S->on)
    {
        if (!locked) SteamOff(S, 0);
        else for (int v = 0; v < VENTS; v++) if (S->id[v] != 0 && !DrUnit(S->unit[v])) { if (g_fx.shut) g_fx.destroy(g_fx.shut, S->id[v]); S->id[v] = 0; }     /* that unit is gone */
    }
    else if (S->left > 0.0f && (S->left -= dt) <= 0.0f) SteamOff(S, 1);
    if (S->due > 0.0f && (S->due -= dt) <= 0.0f && g_fx.misses++ < 8)
        HF_API(mod)->log(mod, "burst: none this time (player %d): %s", (int)(S - g_steam), !world ? "the effects' package, the world or its queue was not ready" : g_fx.sparks <= 0 ? "the lightning's package is not in" : "neither pack nor gun was found");
}
/* The game thread, every update. mine: your Helldiver; locked: your own count's lock. */
static void SteamTick(HfMod* mod, float dt, uint32_t mine, uint32_t held, int locked)
{
    static float since = 1.0f; static int resident, seenOne;
    if (!SteamReady(mod)) return;
    if (!(dt > 0.0f)) dt = 0.0f;
    if (dt > 0.5f) dt = 0.5f;
    since += dt;
    uint32_t others[DRAW_SLOTS] = {0}; int seen[DRAW_SLOTS] = {1}, n = DrOthers(mod, mine, others);
    if (held != 0 || locked) seenOne = 1;
    for (int k = 0; k < n && !seenOne; k++) if (DrGunIn(mod, others[k]) != 0) seenOne = 1;
    if ((!resident || !g_fx.sparks) && seenOne && since >= 1.0f)
    {
        since = 0.0f;
        if (g_fx.sparks == 0)
        {
            int state = HF_API(mod)->load_package(mod, SCORCHER_PACKAGE); g_fx.sparks = state == HF_PACKAGE_RESIDENT;
            if (state == 0 && ++g_fx.refused >= 5) { g_fx.sparks = -1; HF_API(mod)->log(mod, "burst: OFF this session: the lightning's package is refused (%s)", HF_API(mod)->last_log(mod)); }
        }
        int had = resident; resident = had || HF_API(mod)->load_package(mod, STEAM_PACKAGE) == HF_PACKAGE_RESIDENT;
        if (resident && !had) HF_API(mod)->log(mod, "steam: the effects' package is in");
    }
    uintptr_t world = resident ? SteamWorld(mod) : 0;
    SteamOne(mod, &g_steam[0], world, dt, mine, held, locked != 0);
    for (int i = 1; i < DRAW_SLOTS; i++)
        for (int k = 0; k < n; k++) if (others[k] != 0 && g_steam[i].avatar == others[k]) { seen[i] = 1; SteamOne(mod, &g_steam[i], world, dt, others[k], DrGunIn(mod, others[k]), -1); others[k] = 0; }
    for (int i = 1; i < DRAW_SLOTS; i++) if (!seen[i] && g_steam[i].avatar != 0) SteamOne(mod, &g_steam[i], world, dt, 0, 0, 0);
    for (int k = 0; k < n; k++)
        for (int i = 1; i < DRAW_SLOTS && others[k] != 0; i++)
            if (g_steam[i].avatar == 0) { SteamOne(mod, &g_steam[i], world, dt, others[k], DrGunIn(mod, others[k]), -1); others[k] = 0; }
}
static void SteamForget(HfMod* mod)
{
    if (g_fx.state <= 0) return;
    SteamWorld(mod);
    for (int i = 0; i < DRAW_SLOTS; i++) { SteamOff(&g_steam[i], 1); memset(&g_steam[i], 0, sizeof g_steam[i]); g_steam[i].prev = CERB_UNKNOWN; }
}
#endif
