/* PLAS-3 Cerberus 0.5.1: Fusion, White Heat and the Cerberus Barks (DESIGN-0.5.0.md; the user after playing 0.5.0: more hits, a bigger
 * overheat blast, the Lance goes: it is kept in port/_concepts/plasma-lance.md and _backups/2026-12-13_Cerberus_0.5.0).
 *
 *   white   two rounds of ours, a cold and a white one: as the heat crosses CERB_WHITE_HEAT the record's is changed (the game reads it
 *           at every shot, game.dll+7456D0). The white look (game/build_white.py) is in the gun's own package and goes into the row
 *           once that is in; until then, or should the game's bolt not be the one it was made from, the game's look stays.
 *   fusion  your gun's hits are counted per enemy (cerb_charge.h); the CERB_FUSION_HITS'th sends a seed: a round of ours that ends
 *           within a twentieth of a second in our blast (HellForge lets a mod place its rounds, not its blasts; the Hydra's way).
 *   barks   the same at your Helldiver at each lock (0.6.0: 3000 within 9 m, sound: cerb_sound.h) (the big burst you see is our own
 *           effect: cerb_fumes.h); what it hits is stunned through apply_status, your own side excepted.
 *   you     take nothing from either: those hits are cancelled before they apply (the TOX-14's way; seen working in 0.5.0).
 * All or nothing: a row refused or unread, or another game build, and the gun is the 0.4.3 one (Plain). Blasts and stuns are the
 * host's: in another player's lobby neither is asked for. Game thread only. */
#ifndef CERB_MODES_H
#define CERB_MODES_H
#include "cerb_charge.h"

#define OWN_PACKAGE 0xB2C627B3BA7E0C0Aull       /* the gun's own (data/ patch_6: the white looks) */
#define SCORCHER_LOOK 0x5747E23201659524ull     /* the Scorcher's bolt (every load's log line "spawn effect"); bolt_white is made from it */
#define HELLDIVER 0x4D1C334D294DFA97ull         /* every Helldiver's avatar */
#define STATUS_FIRE 5u
#define OWN_WINDOW 30u                          /* game updates after one of our blasts in which its damage arrives (the TOX-14's) */

static struct
{
    uint32_t dWhite, dSplashWhite, dFusion, dBarks, dSeed, dSafe;      /* damage (the seeds' and the harmless nova's: none) */
    uint32_t xSplashWhite, xFusion, xBarks, xSafe;                     /* blasts */
    uint32_t white, seedFusion, seedBarks, seedSafe;                   /* rounds (the cold bolt is g_bolt) */
    uint32_t dGhost, xGhost, seedGhost; int ghost;                     /* 0.8.0: a fusion blast that is only seen and heard (cerb_mate.h); ghost: its rows read and are written */
    int added, rows;             /* every row was taken; every row read and written */
    int hot;                     /* the record holds the white rounds */
    int looks;                   /* the white look is in its row (-1: not this session) */
    int joiner;                  /* in another player's lobby */
    uint32_t lastGun;            /* the Cerberus last in your hands */
    uint64_t peer;               /* this machine's player */
    Charge charge;
} g_m;
static int ModesOn(void) { return g_m.added && g_m.rows && g_buildOk && !g_shared; }

/* ---- the rows ------------------------------------------------------------------------------------------------------------ */
static uint32_t MDamage(HfMod* mod, const char* name, uint32_t base) { HfDamage d = {sizeof d}; d.base = base; d.name = name; return HF_API(mod)->add_damage(mod, &d); }
static uint32_t MBlast(HfMod* mod, const char* name, uint32_t base, uint32_t damage, float inner, float outer)
{
    HfExplosion x = {sizeof x}; x.base = base; x.name = name; x.damage = damage; x.inner_radius = inner; x.outer_radius = outer; x.shockwave_radius = outer;      /* 0 would keep the base's, which nobody has read */
    return damage != 0 ? HF_API(mod)->add_explosion(mod, &x) : 0;
}
static uint32_t MRound(HfMod* mod, const char* name, uint32_t damage, uint64_t look, uint32_t hit, uint32_t end)
{
    HfProjectile p = {sizeof p}; p.base = SCORCHER_BOLT; p.name = name; p.damage = damage; p.spawn_effect = look; p.impact_explosion = hit; p.expiry_explosion = end;
    return damage != 0 && hit != 0 ? HF_API(mod)->add_projectile(mod, &p) : 0;
}
static void ModesAdd(HfMod* mod)      /* at start, after the cold bolt */
{
    const uint32_t bolt = HF_DAMAGE_PLAS1_SCORCHER_AND_1_OTHER, blast = HF_DAMAGE_PLAS1_SCORCHER_IMPACT;
    g_m.dWhite = MDamage(mod, "cookie/cerberus/bolt_white_damage", bolt); g_m.dSplashWhite = MDamage(mod, "cookie/cerberus/splash_white_damage", blast);
    g_m.dFusion = MDamage(mod, "cookie/cerberus/fusion_damage", blast); g_m.dBarks = MDamage(mod, "cookie/cerberus/barks_damage", blast); g_m.dSeed = MDamage(mod, "cookie/cerberus/spark_damage", blast); g_m.dSafe = MDamage(mod, "cookie/cerberus/barks_safe_damage", blast);
    /* the Purifier's blasts: their effects and sounds (bank wep_plas101_purifier) are in the Scorcher's package, which the gun needs anyway */
    g_m.xSplashWhite = MBlast(mod, "cookie/cerberus/splash_white", HF_EXPLOSION_PLAS1_SCORCHER_IMPACT, g_m.dSplashWhite, CERB_SPLASH_INNER, CERB_WHITE_SPLASH_OUTER);
    g_m.xFusion = MBlast(mod, "cookie/cerberus/fusion", HF_EXPLOSION_PLAS101_PURIFIER_IMPACT, g_m.dFusion, CERB_FUSION_INNER, CERB_FUSION_OUTER);
    g_m.xBarks = MBlast(mod, "cookie/cerberus/barks", HF_EXPLOSION_PLAS101_PURIFIER_OVERCHARGE, g_m.dBarks, CERB_BARKS_INNER, CERB_BARKS_OUTER);
    g_m.xSafe = MBlast(mod, "cookie/cerberus/barks_safe", HF_EXPLOSION_PLAS101_PURIFIER_OVERCHARGE, g_m.dSafe, CERB_BARKS_INNER, CERB_BARKS_OUTER);      /* 0.6.0: a teammate near */
    g_m.white = MRound(mod, "cookie/cerberus/bolt_white", g_m.dWhite, 0, g_m.xSplashWhite, 0);
    g_m.seedFusion = MRound(mod, "cookie/cerberus/seed_fusion", g_m.dSeed, 0, g_m.xFusion, g_m.xFusion); g_m.seedBarks = MRound(mod, "cookie/cerberus/seed_barks", g_m.dSeed, 0, g_m.xBarks, g_m.xBarks);
    g_m.seedSafe = MRound(mod, "cookie/cerberus/seed_barks_safe", g_m.dSeed, 0, g_m.xSafe, g_m.xSafe);
    g_m.added = g_m.dWhite && g_m.dSplashWhite && g_m.dFusion && g_m.dBarks && g_m.dSeed && g_m.dSafe && g_m.xSplashWhite && g_m.xFusion && g_m.xBarks && g_m.xSafe && g_m.white && g_m.seedFusion && g_m.seedBarks && g_m.seedSafe;
    if (g_m.added)      /* 0.8.0: one that is refused takes nothing else with it */
    {
        g_m.dGhost = MDamage(mod, "cookie/cerberus/fusion_seen_damage", blast); g_m.xGhost = MBlast(mod, "cookie/cerberus/fusion_seen", HF_EXPLOSION_PLAS101_PURIFIER_IMPACT, g_m.dGhost, CERB_FUSION_INNER, CERB_FUSION_OUTER);
        g_m.seedGhost = MRound(mod, "cookie/cerberus/seed_fusion_seen", g_m.dGhost, 0, g_m.xGhost, g_m.xGhost);
    }
    if (!g_m.added || !g_buildOk) HF_API(mod)->log(mod, "modes: OFF (%s): the gun fires its plain bolt, as 0.4.3", g_buildOk ? HF_API(mod)->last_log(mod) : "another game build");
    else HF_API(mod)->log(mod, "modes: bolt %u (white %u), seeds %u and %u, blasts %u (fusion, at %d hits) %u (barks)", g_bolt, g_m.white, g_m.seedFusion, g_m.seedBarks, g_m.xFusion, CERB_FUSION_HITS, g_m.xBarks);
}

static uint8_t* BlastRow(HfMod* mod, uint32_t type)
{
    const HfApi* hf = HF_API(mod); uint32_t id = 0;
    uint8_t* x = type != 0 && hf->size >= offsetof(HfApi, explosion_row) + sizeof hf->explosion_row && hf->explosion_row != NULL ? (uint8_t*)hf->explosion_row(type) : NULL;
    if (x != NULL) memcpy(&id, x, 4);
    return id == type ? x : NULL;
}
/* One of our own copies of a blast row: its smoke and sound stay, its kick to the camera goes. */
static void QuietBlast(HfMod* mod, uint32_t type, const char* what)
{
    uint8_t* x = BlastRow(mod, type); uint64_t shakes = 0;
    if (x == NULL) { HF_API(mod)->log(mod, "steady: %s (%u) does not read: it shakes the camera like its base", what, type); return; }
    memcpy(&shakes, x + RAW_BLAST_SHAKES + 8, 8); memset(x + RAW_BLAST_SHAKES, 0, 16);
    HF_API(mod)->log(mod, "steady: %s (%u) had %llu camera shake(s); now none", what, type, (unsigned long long)shakes);
}
static HfDamageInfo* DamageRowOf(HfMod* mod, uint32_t id) { HfDamageInfo* d = id != 0 ? (HfDamageInfo*)HF_API(mod)->damage_row(id) : NULL; return d != NULL && d->id == id ? d : NULL; }
static HfProjectileSettings* RoundRow(HfMod* mod, uint32_t id) { HfProjectileSettings* r = id != 0 ? (HfProjectileSettings*)HF_API(mod)->projectile_row(id) : NULL; return r != NULL && r->type == id ? r : NULL; }
/* The fire status in the first free of a damage row's four slots (they fill from 1, no gaps), beside what it has. */
static void Burn(HfMod* mod, HfDamageInfo* d, const char* what)
{
    uint8_t* at = (uint8_t*)&d->status_1_type; float strength = CERB_WHITE_FIRE;
    for (int k = 0; k < 4; k++, at += 8)
    {
        uint32_t type; memcpy(&type, at, 4);
        if (type != 0 && type != STATUS_FIRE) { HF_API(mod)->log(mod, "white heat: %s has status %u in slot %d; it stays", what, type, k + 1); continue; }
        type = STATUS_FIRE; memcpy(at, &type, 4); memcpy(at + 4, &strength, 4); return;
    }
    HF_API(mod)->log(mod, "white heat: %s has no status slot free: it does not burn", what);
}
static void Numbers(HfDamageInfo* d, int standard, int durable, uint32_t ap)
{
    d->standard_damage = standard; d->durable_damage = durable;
    for (int k = 0; k < 3; k++) d->armor_penetration[k] = ap;
}

/* The rows' numbers, at every data load. 1: all there, the modes are on. */
static int ModesRows(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    g_m.rows = g_m.ghost = 0; if (g_m.looks > 0) g_m.looks = 0;
    if (!g_m.added || !g_buildOk) return 0;
    HfDamageInfo *dw = DamageRowOf(mod, g_m.dWhite), *ds = DamageRowOf(mod, g_m.dSplashWhite), *df = DamageRowOf(mod, g_m.dFusion),
                 *db = DamageRowOf(mod, g_m.dBarks), *dn = DamageRowOf(mod, g_m.dSeed), *dz = DamageRowOf(mod, g_m.dSafe);
    HfProjectileSettings *cold = RoundRow(mod, g_bolt), *white = RoundRow(mod, g_m.white), *sf = RoundRow(mod, g_m.seedFusion), *sb = RoundRow(mod, g_m.seedBarks), *sz = RoundRow(mod, g_m.seedSafe);
    if (!dw || !ds || !df || !db || !dn || !dz || !cold || !white || !sf || !sb || !sz || !BlastRow(mod, g_m.xSplashWhite) || !BlastRow(mod, g_m.xFusion) || !BlastRow(mod, g_m.xBarks) || !BlastRow(mod, g_m.xSafe))
    { hf->log(mod, "modes: OFF: one of their rows does not read: the gun fires its plain bolt, as 0.4.3"); return 0; }
    Numbers(dw, CERB_BOLT_DAMAGE, CERB_BOLT_DURABLE, CERB_BOLT_AP); Burn(mod, dw, "the white bolt"); Numbers(ds, CERB_SPLASH_DAMAGE, CERB_SPLASH_DAMAGE, CERB_SPLASH_AP);
    Numbers(df, CERB_FUSION_BLAST, CERB_FUSION_BLAST, CERB_FUSION_AP); Numbers(db, CERB_BARKS_DAMAGE, CERB_BARKS_DAMAGE, CERB_BARKS_AP);
    df->stagger = CERB_FUSION_STAGGER; db->stagger = CERB_BARKS_STAGGER; df->push_force = db->push_force = 0;      /* a push would throw you too: cancelling a hit takes only its damage */
    Numbers(dn, 0, 0, 0); dn->armor_penetration[3] = 0; dn->demolition = dn->stagger = dn->push_force = 0;
    Numbers(dz, 0, 0, 0); dz->armor_penetration[3] = 0; dz->demolition = dz->stagger = dz->push_force = 0;
    if (CERB_STEADY) { QuietBlast(mod, g_m.xSplashWhite, "the white bolt's blast"); QuietBlast(mod, g_m.xFusion, "the fusion blast"); QuietBlast(mod, g_m.xBarks, "the Barks"); QuietBlast(mod, g_m.xSafe, "the harmless nova"); }
    hf->log(mod, "modes: the Scorcher's bolt flies %.0f m/s (drag %.3f, drop %.2f, %.2f s), look %016llx", (double)cold->velocity, (double)cold->drag, (double)cold->gravity, (double)cold->lifetime, (unsigned long long)cold->spawn_effect);
    for (int k = 0; k < 3; k++)
    {
        HfProjectileSettings* s = k == 2 ? sz : k ? sb : sf;
        s->velocity = 10.0f; s->gravity = 0.0f; s->drag = 0.0f; s->lifetime = 0.05f; s->lifetime_variance = 0.0f; s->arming_distance = 0.0f;      /* half a metre up, then the blast */
    }
    HfDamageInfo* dg = DamageRowOf(mod, g_m.dGhost); HfProjectileSettings* sg = RoundRow(mod, g_m.seedGhost);
    if (g_m.dGhost && g_m.xGhost && g_m.seedGhost && dg && sg && BlastRow(mod, g_m.xGhost))
    {
        memset((uint8_t*)dg + 4, 0, sizeof *dg - 4);          /* all of it but its id: nothing it does is left */
        if (CERB_STEADY) QuietBlast(mod, g_m.xGhost, "the fusion blast others see");
        sg->velocity = 10.0f; sg->gravity = 0.0f; sg->drag = 0.0f; sg->lifetime = 0.05f; sg->lifetime_variance = 0.0f; sg->arming_distance = 0.0f; g_m.ghost = 1;
    }
    else hf->log(mod, "modes: the fusion blast others see is OFF: a row of it does not read");
    g_m.rows = 1;
    return 1;
}

/* ---- which round -------------------------------------------------------------------------------------------------------- */
static uint32_t RoundNow(void) { return g_m.hot ? g_m.white : g_bolt; }
static int OurRound(uint32_t type) { return type != 0 && (type == g_bolt || (g_m.added && type == g_m.white)); }
/* The record's round. Called once the Scorcher's package (every look of ours) is in. */
static void PutRounds(HfProjectileWeapon* gun) { gun->projectile = RoundNow(); }
static void SetHot(HfMod* mod, int hot)
{
    static int lines;
    hot = hot && ModesOn() && g_roundOk;
    if (hot == g_m.hot) return;
    HfProjectileWeapon* gun = g_dataIn && !g_shared && g_weapon != 0 ? hf_record(mod, g_weapon, HfProjectileWeapon) : NULL;
    if (gun == NULL) return;
    g_m.hot = hot;
    if (g_roundOk) PutRounds(gun);
    if (lines++ < 12) HF_API(mod)->log(mod, "white heat: %s at %.0f of %.0f", hot ? "on" : "off", (double)g_heat.heat, (double)CERB_HEAT_CAP);
}
/* The white look goes into the white bolt's row once the package that holds it is in, and only over the one it was made from. */
static void LooksTick(HfMod* mod)
{
    static int refused;
    if (g_m.looks != 0 || !ModesOn() || g_m.lastGun == 0) return;
    int state = HF_API(mod)->load_package(mod, OWN_PACKAGE);
    if (state == 0 && ++refused >= 5) { g_m.looks = -1; HF_API(mod)->log(mod, "white bolts: their package is refused (%s): every bolt keeps the game's blue look", HF_API(mod)->last_log(mod)); }
    if (state != HF_PACKAGE_RESIDENT) return;
    HfProjectileSettings *cold = RoundRow(mod, g_bolt), *white = RoundRow(mod, g_m.white);
    if (!cold || !white) return;
    if (cold->spawn_effect != SCORCHER_LOOK)
    { g_m.looks = -1; HF_API(mod)->log(mod, "white bolts: the game's bolt looks like %016llx, not the one ours were made from: every bolt keeps it", (unsigned long long)cold->spawn_effect); return; }
    white->spawn_effect = HF_API(mod)->resource_hash(CERB_FX_BOLT);
    g_m.looks = 1; HF_API(mod)->log(mod, "white bolts: their look is in");
}

/* ---- the blasts --------------------------------------------------------------------------------------------------------- */
#define DUE 8
#define TOLD 48
#define RECENT 6
#define STUN_REFUSALS 8        /* in a row: the dead refuse too, and they are often hit first */
enum { BLAST_FUSION, BLAST_BARKS, BLAST_SAFE };      /* BLAST_SAFE: the Barks' look and sound without their damage (a teammate near) */
static struct
{
    struct { int kind; float at[3], age; } due[DUE]; int n;      /* to be sent at the next update */
    float quiet;                                                 /* after a refusal nothing is asked for this long (s) */
    struct { int have, kind; uint64_t update; float at[3]; } recent[RECENT]; int next;      /* our last blasts, where and when they went off */
    uint32_t told[TOLD]; int toldN, refused;                     /* what the last Barks stunned already; refusals in a row */
} g_b;

#define GONE 0xFFFFFFFFu
static uint32_t NetEntity(HfMod* mod, uint32_t network)      /* 0: nobody is named; GONE: somebody who is no more */
{
    const HfApi* hf = HF_API(mod);
    if (network == 0x7FFFu || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*) || hf->entity_of_network == NULL) return 0;
    return hf->entity_of_network(mod, network);
}
static uint64_t WhatIs(HfMod* mod, uint32_t entity)
{
    uint64_t resource = 0; uint32_t check = 0; HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod);
    const uint8_t* d = record != NULL && entity != 0 && entity != 0xFFFFFFFFu ? record(entity) : NULL;
    return d != NULL && Rd(mod, (uintptr_t)d + 8, &check, 4) && check == entity && Rd(mod, (uintptr_t)d, &resource, 8) ? resource : 0;
}
/* A thing's network id, or 0x7FFF */
static uint32_t NetOf(HfMod* mod, uint32_t entity)
{
    uint32_t id = 0x7FFFu; HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(mod); const uint8_t* d = record != NULL && entity != 0 ? record(entity) : NULL;
    return d != NULL && Rd(mod, (uintptr_t)d + 0x10u, &id, 4) && id != 0 && id < 0x7FFFu && NetEntity(mod, id) == entity ? id : 0x7FFFu;
}
/* 0.8.0: may a fusion blast be told to the others? In somebody else's lobby that is the only way to one: the host deals it (cerb_mate.h). */
static int CanTell(void)
{
#if CERB_OWN_CABLE && CERB_FUMES
    return CERB_MATE_FUSION && ModesOn() && g_cn.on;
#else
    return 0;
#endif
}
/* On your own side (a sentry, a walker, a SEAF soldier): its faction mask shares a bit with your Helldiver's (the Sterilizer's read;
 * FactionManager +0x12050 entity -> index, +0x12078 a mask each). What does not read, or has no side, is not a friend. */
static int SideOf(HfMod* mod, uint32_t entity, uint32_t* mask)
{
    uint32_t i = 0; uint64_t masks = 0; uintptr_t m = g_buildOk && entity != 0 ? (uintptr_t)hf_global_FactionManager(mod) : 0;
    return m != 0 && Map(mod, m + 0x12050u, entity, &i) && i < 0x100000u && Rd(mod, m + 0x12078u, &masks, 8) && Rd(mod, (uintptr_t)masks + (uintptr_t)i * 4u, mask, 4);
}
static int Friend(HfMod* mod, uint32_t entity)
{
    static uint32_t said[10]; static int n; uint32_t mine = 0, its = 0;
    if (!SideOf(mod, (uint32_t)g_avatar, &mine) || !SideOf(mod, entity, &its)) return 0;
    int i = 0; while (i < n && said[i] != its) i++;
    if (i == n && n < 10) { said[n++] = its; HF_API(mod)->log(mod, "side: %08x has mask %x, you %x: %s", entity, its, mine, (its & mine) ? "a friend, no fusion and no stun" : "an enemy"); }
    return (its & mine) != 0;
}
static int CanBlast(HfMod* mod) { const HfApi* hf = HF_API(mod); return ModesOn() && !g_m.joiner && g_b.quiet <= 0.0f && hf->size >= offsetof(HfApi, spawn_projectile) + sizeof(void*) && hf->spawn_projectile != NULL; }
static void Due(int kind, const float at[3])
{
    if (g_b.n >= DUE) return;
    for (int k = 0; k < 3; k++) if (!isfinite(at[k]) || fabsf(at[k]) > 100000.0f) return;
    g_b.due[g_b.n].kind = kind; memcpy(g_b.due[g_b.n].at, at, 12); g_b.due[g_b.n++].age = 0.0f;
}
/* Where your Helldiver is: a metre over its feet (the cable's lookups). */
static int WearerAt(uint32_t avatar, float at[3])
{
#if CERB_OWN_CABLE
    float W[16]; uint64_t what;
    if (g_draw.state <= 0 || !DrWorld(DrUnit(DrUnitRef(avatar, &what)), 0, W)) return 0;
    at[0] = W[12]; at[1] = W[13]; at[2] = W[14] + 1.0f;
    return 1;
#else
    (void)avatar; (void)at; return 0;
#endif
}
static void Bark(HfMod* mod)      /* the lock has just begun */
{
    static int lines; float at[3];
    if (!CanBlast(mod)) return;
    if (!WearerAt((uint32_t)g_avatar, at)) { if (lines++ < 4) HF_API(mod)->log(mod, "barks: your Helldiver's place does not read: none this time"); return; }
#if CERB_OWN_CABLE
    /* 0.6.0 (review): another Helldiver is hurt on its own machine, where we cannot take our damage away: one near, or one whose place
     * does not read, and the nova goes off harmless */
    uint32_t others[DRAW_SLOTS] = {0}; int n = DrOthers(mod, (uint32_t)g_avatar, others); float closest = 1e9f;
    for (int i = 0; i < n; i++)
    {
        float p[3]; if (!WearerAt(others[i], p)) { closest = -1.0f; break; }
        float x = p[0] - at[0], y = p[1] - at[1], z = p[2] - at[2], d = sqrtf(x * x + y * y + z * z); if (d < closest) closest = d;
    }
    if (closest <= CERB_BARKS_OUTER + CERB_BARKS_SPARE)
    {
        static int told; Due(BLAST_SAFE, at);
        if (told++ < 8) { if (closest < 0.0f) HF_API(mod)->log(mod, "barks: a teammate's place does not read: the nova goes off harmless"); else HF_API(mod)->log(mod, "barks: a teammate %.1f m off: the nova goes off harmless", (double)closest); }
        return;
    }
#endif
    Due(BLAST_BARKS, at);
}
static void SendBlasts(HfMod* mod, float dt)
{
    static int lines; static const float up[3] = {0.0f, 0.0f, 1.0f};
    const HfApi* hf = HF_API(mod); int keep = 0;
    if (g_b.quiet > 0.0f) g_b.quiet -= dt;
    for (int i = 0; i < g_b.n; i++)
    {
        const int kind = g_b.due[i].kind; int r = CanBlast(mod) ? hf->spawn_projectile(mod, kind == BLAST_SAFE ? g_m.seedSafe : kind == BLAST_BARKS ? g_m.seedBarks : g_m.seedFusion, g_b.due[i].at, up) : 0;
        if (r == (int)HF_ACT_WAITING && (g_b.due[i].age += dt) < 1.0f) { g_b.due[keep++] = g_b.due[i]; continue; }
        if (r == 0) g_b.quiet = 5.0f;
        if (lines++ < 30) hf->log(mod, "blast: %s at %.1f %.1f %.1f: %s%s", kind == BLAST_SAFE ? "barks (harmless)" : kind == BLAST_BARKS ? "barks" : "fusion", (double)g_b.due[i].at[0], (double)g_b.due[i].at[1], (double)g_b.due[i].at[2],
            r == 0 ? "refused, none asked for in the next 5 s: " : r == (int)HF_ACT_WAITING ? "its package came too late" : "sent", r == 0 ? hf->last_log(mod) : "");
    }
    g_b.n = keep;
}

static float Reach(int kind) { return (kind == BLAST_BARKS ? CERB_BARKS_OUTER : CERB_FUSION_OUTER) + 2.0f; }
/* Is this place inside one of our blasts of that kind that has just gone off? (A hit's place is on the body, its middle up to 2 m off.) */
static int InOurs(const HfEventInfo* e, int kind, const float at[3], float reach)
{
    for (int i = 0; i < RECENT; i++)
    {
        if (!g_b.recent[i].have || g_b.recent[i].kind != kind || e->update < g_b.recent[i].update || e->update - g_b.recent[i].update > OWN_WINDOW) continue;
        float x = at[0] - g_b.recent[i].at[0], y = at[1] - g_b.recent[i].at[1], z = at[2] - g_b.recent[i].at[2];
        if (x * x + y * y + z * z <= reach * reach) return 1;
    }
    return 0;
}
static void BlastSeen(HfMod* mod, const HfExplosionEvent* e, void* user)
{
    (void)mod; (void)user;
    if (e == NULL || !g_m.added || (e->type != g_m.xFusion && e->type != g_m.xBarks)) return;
    int kind = e->type == g_m.xBarks ? BLAST_BARKS : BLAST_FUSION;
    int i = g_b.next++ % RECENT; g_b.recent[i].have = 1; g_b.recent[i].kind = kind; g_b.recent[i].update = e->info.update; memcpy(g_b.recent[i].at, e->position, 12);
    if (kind == BLAST_BARKS) g_b.toldN = g_b.refused = 0;
}
/* Your own Barks and fusion blasts take nothing from you, nor (0.6.0) from any other Helldiver. The blast is yours when it is where and when ours went off and nobody else
 * is named as its dealer (one who is gone is somebody else: a dead trooper's rocket). */
static void HurtSoon(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    static int lines; (void)user;
    if (e == NULL || e->damage.kind != 4 || e->damage.target == 0) return;
    const int you = e->damage.target == (uint32_t)g_avatar;
    if (!InOurs(&e->damage.info, BLAST_BARKS, e->damage.position, Reach(BLAST_BARKS)) && !InOurs(&e->damage.info, BLAST_FUSION, e->damage.position, Reach(BLAST_FUSION)))
    {
        static int away;
        if (you && (InOurs(&e->damage.info, BLAST_BARKS, e->damage.position, 1e6f) || InOurs(&e->damage.info, BLAST_FUSION, e->damage.position, 1e6f)) && away++ < 6)
            HF_API(mod)->log(mod, "blast: %d on you at %.1f %.1f %.1f, just after ours but outside it: it stays", e->damage.amount, (double)e->damage.position[0], (double)e->damage.position[1], (double)e->damage.position[2]);
        return;
    }
    /* (the costly reads after the cheap ones) another Helldiver this machine applies damage to, or anything on our side (0.6.0 review) */
    if (!you && WhatIs(mod, e->damage.target) != HELLDIVER && !Friend(mod, e->damage.target)) return;
    uint32_t dealer = NetEntity(mod, e->damage.dealer), owner = NetEntity(mod, e->damage.owner), me = (uint32_t)g_avatar;
    if ((dealer != 0 && dealer != me) || (owner != 0 && owner != me) || (e->damage.creditor != 0 && g_m.peer != 0 && e->damage.creditor != g_m.peer))
    {
        if (lines++ < 10) HF_API(mod)->log(mod, "blast: %d on %s just after ours is not ours (dealer %08x, owner %08x): it stays", e->damage.amount, you ? "you" : "a friend", dealer, owner);
        return;
    }
    e->cancel = 1;
    if (lines++ < 10) HF_API(mod)->log(mod, "blast: %d of our own on %s, taken away", e->damage.amount, you ? "you" : "a friend");
}
static void Stun(HfMod* mod, const HfDamageEvent* e)      /* something hit by a blast just after our Barks, near them */
{
    static int lines; const HfApi* hf = HF_API(mod);
    if (hf->size < offsetof(HfApi, apply_status) + sizeof(void*) || hf->apply_status == NULL || g_m.joiner || g_b.refused >= STUN_REFUSALS || g_b.toldN >= TOLD) return;
    for (int i = 0; i < g_b.toldN; i++) if (g_b.told[i] == e->target) return;
    if (e->target == 0 || e->target == (uint32_t)g_avatar || WhatIs(mod, e->target) == HELLDIVER || Friend(mod, e->target)) return;
    g_b.told[g_b.toldN++] = e->target;
    int small = hf->apply_status(mod, e->target, HF_STATUS_STUN_SMALL, CERB_BARKS_STUN), medium = hf->apply_status(mod, e->target, HF_STATUS_STUN_MEDIUM, CERB_BARKS_STUN);      /* each works on its own size */
    g_b.refused = small || medium ? 0 : g_b.refused + 1;
    if (lines++ < 12) hf->log(mod, "barks: %08x hit for %d, stun %s", e->target, e->amount, small || medium ? "given" : "refused");
}
static void Hit(HfMod* mod, const HfDamageEvent* e, void* user)
{
    static int lines; (void)user;
    if (e == NULL || !ModesOn()) return;
    if (e->kind == 4) { if (e->amount > 0 && InOurs(&e->info, BLAST_BARKS, e->position, CERB_BARKS_OUTER + 1.0f)) Stun(mod, e); return; }
    if (e->kind != 0 || e->amount <= 0 || g_m.lastGun == 0 || e->target == 0 || e->target == (uint32_t)g_avatar) return;
    /* yours: dealt by the Cerberus you hold (or held as it left); or, should the game name you and not the gun, while it is in your hands and has just fired */
    uint32_t dealer = NetEntity(mod, e->dealer), me = (uint32_t)g_avatar;
    int byGun = dealer == g_m.lastGun, byMe = !byGun && g_heldGun != 0 && g_heat.shots != 0 && g_heat.sinceShot < 2.0f && (dealer == 0 ? e->creditor != 0 && e->creditor == g_m.peer : dealer == me);
    if (!byGun && !byMe) return;
    if (lines < 6) { lines++; HF_API(mod)->log(mod, "hit: %08x for %d, named %s", e->target, e->amount, byGun ? "the gun" : dealer ? "you" : "no dealer, your credit"); }
    if (!CanBlast(mod) && !(g_m.joiner && CanTell())) return;
    uint64_t what = WhatIs(mod, e->target);
    if (what == HELLDIVER || Friend(mod, e->target)) return;
    if (!ChargeHit(&g_m.charge, e->target, what, CERB_FUSION_HITS)) return;
    if (!g_m.joiner) Due(BLAST_FUSION, e->position);
#if CERB_OWN_CABLE && CERB_FUMES
    if (CanTell()) CnPut(g_cn.out, &g_cn.outN, 0, NetOf(mod, e->target), e->position);
#endif
}

/* ---- the game thread, every update ---------------------------------------------------------------------------------------- */
static void ModesTick(HfMod* mod, float dt)
{
    static float since = 1.0f; const HfApi* hf = HF_API(mod);
    if (!(dt > 0.0f)) dt = 0.0f;
    if (dt > 0.5f) dt = 0.5f;
    if (g_heldGun != 0) g_m.lastGun = (uint32_t)g_heldGun;
    if (!ModesOn()) return;
    if ((since += dt) >= 1.0f)
    {
        since = 0.0f; LooksTick(mod);
        if (hf->size >= offsetof(HfApi, session) + sizeof(void*) && hf->session != NULL) { HfSession s; memset(&s, 0, sizeof s); hf->session(mod, &s); g_m.joiner = s.role == HF_SESSION_JOINER; }
    }
    ChargeTick(&g_m.charge, dt, CERB_FUSION_WINDOW);
    SendBlasts(mod, dt);
}
static void ModesForget(void) { memset(&g_m.charge, 0, sizeof g_m.charge); memset(&g_b, 0, sizeof g_b); g_m.lastGun = 0; }
static void ModesPlayer(const HfPlayerEvent* e) { if (e != NULL && e->local && e->peer) g_m.peer = e->peer; }
static void ModesListen(HfMod* mod)
{
    if (!g_m.added || !g_buildOk) return;
    int off = hf_on_explosion(mod, BlastSeen, NULL, 0) + hf_on_damage_pre(mod, HurtSoon, NULL, 0) + hf_on_damage(mod, Hit, NULL, 0);
    if (off) HF_API(mod)->log(mod, "modes: %d of 3 listeners refused: Fusion or the Barks may not work", off);
}
#endif
