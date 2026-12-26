/* PLAS-3 Cerberus 0.8.0: a joined player's nova hurts (the user, 2026-12-26: "Yes, try it").
 * The loader makes real blasts on the host only, and a blast made there round a joined player could kill its wearer: damage to a Helldiver
 * applies on that player's own machine, where ours cannot take it away. So the host makes no blast at all. When a teammate's LOCK arrives
 * (cerb_net.h), it hits the enemies round that Helldiver one by one, through the game's own damage queue (QueueDamage).
 *   who       only what is on the list of enemy entities (cerb_enemies.h), alive, simulated by this machine and not on the wearer's side.
 *             No Helldiver, sentry, walker or SEAF soldier is on that list, so none can be hit, however near they stand
 *   how much  the nova's own numbers: CERB_BARKS_DAMAGE within CERB_BARKS_OUTER. The queue comes after the game's armour rule, so that is
 *             applied here against the main armour: above AP 4 nothing, at 4 CERB_MATE_EVEN, below it all of it. An armour that does not read: nothing
 *   the hit   on the main health, no body part (the game's own calls do the same). Kind 6 (ability) and no owner: the game then lets the
 *             machine that queued it carry it out, whether the host's Helldiver lives or not. An enemy takes each kind by a factor
 *             (kKind, game.dll+0x21425F8, two bits a kind at its record's +0x10); the amount is set so that it loses what a blast would take.
 *             One that takes no kind 6 gets kind 4 (explosion) in the host's Helldiver's name. The kill is the wearer's (creditor)
 *   not like  a real blast: walls do not stop it, no stagger (the stun is given), and nothing but enemies (no eggs, no doors)
 * The fusion blast goes the same way. Firing a round sends nothing to the other machines, so until now nobody else saw one, the host's
 * included. The shooter's machine counts its hits and tells the others which enemy and where (FUSE); each draws a blast of its own whose
 * damage row is all zeros (Backhand's way), and for a joined player the host deals the numbers: all of it to the enemy that was hit, and to
 * the others round the place all within CERB_FUSION_INNER, then less, to nothing at CERB_FUSION_OUTER (evenly: our pick).
 *   refused   from a player with no living Helldiver or no Cerberus here, further than a bolt flies, off the enemy it names, too often
 * Read from game.dll build 25480438: QueueDamage 0x129F910, ConsumeDamageEvent 0x12A7D40, ApplyDamage 0x9235F0. Game thread only. */
#ifndef CERB_MATE_H
#define CERB_MATE_H
#include "cerb_enemies.h"
#define MT_TARGETS 96
#define MT_QUEUE 4096u                                  /* the game's queue of a frame; it drops what is more */
static const float kKind[4] = {0.0f, 1.5f, 1.0f, 0.75f};
typedef struct { int id; const char* name; int damage; uint32_t ap; float inner, outer; int stun; } MtBlast;
static const MtBlast kNova = {0, "nova", CERB_BARKS_DAMAGE, CERB_BARKS_AP, CERB_BARKS_INNER, CERB_BARKS_OUTER, 1}, kFuse = {1, "fusion", CERB_FUSION_BLAST, CERB_FUSION_AP, CERB_FUSION_INNER, CERB_FUSION_OUTER, 0};
static int g_mtLines[2];
#define MT_LOG(...) do { if (g_mtLines[b->id] < 60) { g_mtLines[b->id]++; HF_API(mod)->log(mod, __VA_ARGS__); } } while (0)

static int MtEnemy(uint64_t what)
{
    size_t lo = 0, hi = sizeof kCerbEnemies / sizeof kCerbEnemies[0], n = hi;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (kCerbEnemies[mid] < what) lo = mid + 1; else hi = mid; }
    return lo < n && kCerbEnemies[lo] == what;
}
/* What this blast takes from that kind of enemy, by its main armour; 0: nothing */
static float MtTakes(HfMod* mod, const MtBlast* b, uint64_t what)
{
    static struct { uint64_t what; const MtBlast* b; float takes; } seen[128]; static int n;
    for (int i = 0; i < n; i++) if (seen[i].what == what && seen[i].b == b) return seen[i].takes;
    const HfHealth* h = hf_record(mod, what, HfHealth); uint32_t armour = 99;
    if (h != NULL) armour = h->armor_118;
    float takes = armour > b->ap ? 0.0f : armour == b->ap ? (float)b->damage * CERB_MATE_EVEN : (float)b->damage;
    if (h == NULL || n >= 128) return takes;                 /* not there yet: asked again */
    seen[n].what = what; seen[n].b = b; seen[n++].takes = takes;
    MT_LOG("mate %s: %016llx has main armour %u, health %d: %.0f damage", b->name, (unsigned long long)what, armour, h->health, (double)takes);
    return takes;
}
/* target: the enemy it was set off on: hit wherever its middle is; 0: none */
static void MateDeal(HfMod* mod, const MtBlast* b, uint64_t peer, uint32_t wearer, const float at[3], uint32_t target)
{
    const HfApi* hf = HF_API(mod); HfFn_QueueDamage queue = hf_fn_QueueDamage(mod);
    uintptr_t hm = (uintptr_t)hf_global_HealthManager(mod), cq = (uintptr_t)hf_global_CombatQueues(mod); uint32_t count = 0, full = MT_QUEUE, his = 0; uint64_t descs = 0, recs = 0, exts = 0;
    if (queue == NULL || !hm || !cq || !Rd(mod, hm + 0x1020u, &count, 4) || count > 65536u || !Rd(mod, hm + 0x1048u, &descs, 8) || !Rd(mod, hm + 0x1058u, &recs, 8) || !Rd(mod, hm + 0x1060u, &exts, 8) || !Rd(mod, cq + 0x201120u, &full, 4))
    { MT_LOG("mate %s: OFF this time: the game's damage queue or its list of the living does not read", b->name); return; }
    const uint32_t byWearer = NetOf(mod, wearer), byMe = NetOf(mod, (uint32_t)g_avatar); const int sided = SideOf(mod, wearer, &his);
    const int stun = b->stun && hf->size >= offsetof(HfApi, apply_status) + sizeof(void*) && hf->apply_status != NULL;
    int hit = 0, armoured = 0, away = 0, immune = 0, friends = 0, stunned = 0, refused = 0;
    for (uint32_t i = 0; i < count && hit < MT_TARGETS && full < MT_QUEUE; i++)
    {
        uint64_t desc = 0, what; uint8_t d[24]; uint32_t entity, ref, flags, life = 9, mask = 0, its = 0; float W[16];
        if (!Rd(mod, (uintptr_t)descs + (uintptr_t)i * 8u, &desc, 8) || !Rd(mod, (uintptr_t)desc, d, sizeof d)) continue;
        memcpy(&what, d, 8); memcpy(&entity, d + 8, 4); memcpy(&ref, d + 12, 4); memcpy(&flags, d + 20, 4);
        if (!MtEnemy(what) || entity == 0 || entity == 0xFFFFFFFFu || !Rd(mod, (uintptr_t)recs + (uintptr_t)i * 0x1B8u + 0x19Cu, &life, 4) || life >= 2u) continue;
        if (WhatIs(mod, entity) != what || !DrWorld(DrUnit(ref), 0, W)) continue;      /* gone, its place in the list not yet given back */
        float x = W[12] - at[0], y = W[13] - at[1], z = W[14] - at[2], low = x * x + y * y + z * z, high = x * x + y * y + (z + 1.0f) * (z + 1.0f);      /* its feet, or a metre over them */
        const float off = sqrtf(low < high ? low : high); const int itself = target != 0 && entity == target;
        if (!itself && !(off <= b->outer)) continue;
        if (sided && SideOf(mod, entity, &its) && (its & his) != 0) { friends++; continue; }
        if (!(flags & 1u)) { away++; continue; }
        float takes = MtTakes(mod, b, what);
        if (takes < 1.0f) { armoured++; continue; }
        if (!itself && off > b->inner && (takes *= (b->outer - off) / (b->outer - b->inner)) < 1.0f) continue;
        if (!Rd(mod, (uintptr_t)exts + (uintptr_t)i * 0x1Cu + 0x10u, &mask, 4)) continue;
        const float blast = kKind[(mask >> 8) & 3u], ability = kKind[(mask >> 12) & 3u]; const int own = ability <= 0.0f;
        if (blast <= 0.0f || (own && byMe == 0x7FFFu)) { immune++; continue; }
        const float amount = own ? takes : takes * blast / ability, len = sqrtf(low); const float way[3] = {len > 0.01f ? x / len : 0.0f, len > 0.01f ? y / len : 0.0f, len > 0.01f ? z / len : 1.0f}, place[3] = {W[12], W[13], W[14]};
        queue(NULL, own ? 4u : 6u, 0, entity, (uint32_t)(amount + 0.5f), 0, own ? byMe : byWearer, own ? byMe : 0x7FFFu, peer, 0, 0.0f, 0.0f, 0.0f, way, place, 0xFFFFFFFFu, 0, 0, 1.0f);
        hit++; full++;
        if (stun && refused < STUN_REFUSALS)
        {
            int small = hf->apply_status(mod, entity, HF_STATUS_STUN_SMALL, CERB_BARKS_STUN), medium = hf->apply_status(mod, entity, HF_STATUS_STUN_MEDIUM, CERB_BARKS_STUN);      /* each works on its own size */
            if (small || medium) { stunned++; refused = 0; } else refused++;
        }
    }
    MT_LOG("mate %s: round %08x at %.1f %.1f %.1f: %d enemies hit, %d stunned; not hit: %d too well armoured, %d that no blast hurts, %d run by another machine, %d on their side%s",
        b->name, wearer, (double)at[0], (double)at[1], (double)at[2], hit, stunned, armoured, immune, away, friends, full >= MT_QUEUE ? "; the game's queue is full" : "");
}
/* Every update, after CnTick: a teammate's LOCK that has just come. Only the host does it, once a lock. */
static void MateTick(HfMod* mod, float dt)
{
    if (!CERB_MATE_NOVA || !g_cn.on) return;
    for (int i = 0; i < CN_MATES; i++)
    {
        CnMate* k = &g_cn.mate[i]; const MtBlast* b = &kNova; float at[3]; HfSession s;
        if (k->due <= 0.0f) continue;
        memset(&s, 0, sizeof s); HF_API(mod)->session(mod, &s);
        if (s.role != HF_SESSION_HOST || !g_buildOk) { k->due = 0.0f; continue; }
        if (k->blown && g_cn.clock - k->blast < CERB_MATE_GAP) { k->due = 0.0f; MT_LOG("mate nova: refused: %.1f s after their last", g_cn.clock - k->blast); continue; }
        if (k->avatar == 0 || DrPackOn(mod, k->avatar) == 0 || !WearerAt(k->avatar, at) || !isfinite(at[0]) || !isfinite(at[1]) || !isfinite(at[2]))
        {
            k->due -= dt > 0.0f ? dt : 0.01f;               /* the pack may be a moment late */
            if (k->due <= 0.0f) MT_LOG("mate nova: none: no living Helldiver with a Cerberus pack for that lock here");
            continue;
        }
        k->due = 0.0f; k->blown = 1; k->blast = g_cn.clock; MateDeal(mod, b, k->peer, k->avatar, at, 0);
    }
}
/* A fusion blast that is only seen and heard: the game's own function, as the loader's spawn_projectile calls it, with the shooter's Helldiver so
 * that it never meets that body. It sends nothing. Only ever our own round whose damage is all zeros, read again before each.
 * 1: made, 0: not now (its package loads), -1: no */
static int FuseSeen(HfMod* mod, const float at[3], uint32_t shooter)
{
    static const uint8_t none[sizeof(HfDamageInfo)]; static const float up[3] = {0.0f, 0.0f, 1.0f};
    const HfApi* hf = HF_API(mod); uint8_t running = 0;
    if (!ModesOn() || !g_m.ghost || shooter == 0) return -1;
    const HfProjectileSettings* p = RoundRow(mod, g_m.seedGhost); const HfExplosionSettings* x = (const HfExplosionSettings*)BlastRow(mod, g_m.xGhost); const HfDamageInfo* d = DamageRowOf(mod, g_m.dGhost);
    if (!p || !x || !d || p->damage != g_m.dGhost || p->impact_explosion != g_m.xGhost || p->expiry_explosion != g_m.xGhost || x->damage != g_m.dGhost || memcmp((const uint8_t*)d + 4, none, sizeof *d - 4) != 0) return -1;
    int state = hf->load_package(mod, SCORCHER_PACKAGE);        /* the blast's effect and sound */
    if (state != HF_PACKAGE_RESIDENT) return state == 0 ? -1 : 0;
    uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(mod); HfFn_FireProjectile fire = hf_fn_FireProjectile(mod);
    if (!sys || fire == NULL || !Rd(mod, sys + 0x28u, &running, 1) || running != 1) return -1;
    fire((void*)sys, g_m.seedGhost, at, up, shooter, 0, 0);
    return 1;
}
/* May this player set off another? */
static int FuseLeft(uint64_t peer)
{
    CnFuser* f = NULL;
    for (int i = 0; i < CN_MATES; i++) if (g_cn.fuser[i].peer == peer) f = &g_cn.fuser[i];
    if (f == NULL)
    {
        f = &g_cn.fuser[0]; for (int i = 1; i < CN_MATES; i++) if (g_cn.fuser[i].peer == 0 ? f->peer != 0 : f->peer != 0 && g_cn.fuser[i].at < f->at) f = &g_cn.fuser[i];
        f->peer = peer; f->at = g_cn.clock; f->left = CERB_FUSE_BURST;
    }
    f->left += (g_cn.clock - f->at) / CERB_FUSE_EVERY; f->at = g_cn.clock;
    if (f->left > CERB_FUSE_BURST) f->left = CERB_FUSE_BURST;
    if (f->left < 1.0) return 0;
    f->left -= 1.0; return 1;
}
static float Metres(const float a[3], const float c[3]) { float x = a[0] - c[0], y = a[1] - c[1], z = a[2] - c[2]; return sqrtf(x * x + y * y + z * z); }
/* Every update, after CnTick: the fusion blasts of this machine go out, the others' are drawn, and dealt if this is the host. */
static void MateFuses(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod); const MtBlast* b = &kFuse; int keep = 0; HfSession s;
    if (g_cn.inN == 0 && g_cn.outN == 0) return;
    memset(&s, 0, sizeof s); if (g_cn.on) hf->session(mod, &s);
    if (!CanTell() || (s.role != HF_SESSION_HOST && s.role != HF_SESSION_JOINER)) { g_cn.inN = g_cn.outN = 0; return; }
    if (!(dt > 0.0f)) dt = 0.01f;
    for (int i = 0; i < g_cn.outN; i++)
    {
        CnBlast* o = &g_cn.out[i]; CnFuse m = {CN_MAGIC, CN_FUSE, 0, o->enemy, {o->at[0], o->at[1], o->at[2]}};
        if (hf->send(mod, HF_TO_ALL, &m, sizeof m) != 0) { if ((o->age += dt) < 0.5f) g_cn.out[keep++] = *o; else MT_LOG("mate fusion: yours could not be told to the others: %s", hf->last_log(mod)); continue; }
        int seen = s.role == HF_SESSION_JOINER ? FuseSeen(mod, o->at, (uint32_t)g_avatar) : 1;      /* the host's own is a real one (cerb_modes.h) */
        MT_LOG("mate fusion: yours at %.1f %.1f %.1f told to the others (you %s)%s", (double)o->at[0], (double)o->at[1], (double)o->at[2], s.role == HF_SESSION_HOST ? "host" : "joined", seen == 1 ? "" : ", not drawn here");
    }
    g_cn.outN = keep; keep = 0;
    for (int i = 0; i < g_cn.inN; i++)
    {
        CnBlast* o = &g_cn.in[i]; float from[3], W[16]; const uint32_t shooter = CnAvatar(mod, o->peer); const char* why = NULL;
        if (o->age == 0.0f)                                     /* checked and dealt once; after that it only waits to be drawn */
        {
            uint64_t what = 0; uint32_t enemy = o->enemy != 0 && o->enemy < 0x7FFFu ? NetEntity(mod, o->enemy) : 0;
            if (enemy == GONE || (enemy != 0 && !MtEnemy(WhatIs(mod, enemy)))) enemy = 0;      /* the last hit killed it, or it is a thing: only those round it */
            if (shooter == 0 || (DrPackOn(mod, shooter) == 0 && DrGunIn(mod, shooter) == 0)) why = "no living Helldiver with a Cerberus here";
            else if (!WearerAt(shooter, from) || !(Metres(from, o->at) <= CERB_FUSE_REACH)) why = "further off than a bolt flies";
            else if (enemy != 0 && (!DrWorld(DrUnit(DrUnitRef(enemy, &what)), 0, W) || !(Metres(W + 12, o->at) <= CERB_FUSE_OFF))) why = "not where that enemy is";
            else if (!FuseLeft(o->peer)) why = "too many of theirs";
            if (why != NULL) { MT_LOG("mate fusion: refused: %s", why); continue; }
            if (s.role == HF_SESSION_HOST) MateDeal(mod, b, o->peer, shooter, o->at, enemy);
        }
        int seen = FuseSeen(mod, o->at, shooter);
        if (seen == 0 && (o->age += dt) < 0.5f) { g_cn.in[keep++] = *o; continue; }
        MT_LOG("mate fusion: a teammate's at %.1f %.1f %.1f %s", (double)o->at[0], (double)o->at[1], (double)o->at[2], seen == 1 ? "drawn" : "not drawn");
    }
    g_cn.inN = keep;
}
#endif
