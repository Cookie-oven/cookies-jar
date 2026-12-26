/* MG-93 Auditor 0.6.4: your teammates' Auditors (co-op play 12-26: "auditor display and drum dont work in game for me, client works").
 * Included by auditor.c before its Tick; game thread only. The rules are in ad_coop.h; the seats and the driving in ad_drive.h.
 *   your gun           told to the others over HellForge's mod channel: at most 10 messages a second, none when you play alone
 *   a teammate's gun   found by its network id, then driven like your own: drum, rounds, screen, handle, kick, the drum swap
 * Who plays here is read as the Throughline and the Backhand read it (played 12-26). NEVER asked: the entity record's +0x14 bit 0; it says
 * this machine is in charge of the thing, which is never so for a teammate's. */
#pragma once
#define AD_AVATAR_RESOURCE 0x4D1C334D294DFA97ull      /* a Helldiver */
static struct { int on, lines, refused; uint32_t role; float look, seats, said; AdMsg last; } g_net;
static LONGLONG g_mateCost; static long g_mateSends;      /* what posing their guns takes: counted by DrumApply, logged below */
static int g_mateAnyWorld;      /* 1: the check of which world a gun stands in never let one through: every scene pass poses it, as your own */
static uint64_t g_matePeer[AD_SEATS];                 /* 1..3 */
static struct { AdMsg st; ULONGLONG heard; uint32_t avatar, gun; int newReload, told; } g_mate[AD_SEATS];
#define NET_LOG(...) do { if (g_net.lines < 200) { g_net.lines++; HF_API(mod)->log(mod, __VA_ARGS__); } } while (0)

/* the players of this lobby: each seat keeps its player and their living Helldiver (0: none) */
static void MatesLook(HfMod* mod)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod), user = (uintptr_t)hf_global_LocalUser(mod);
    uint64_t local = 0, peers[4] = {0}; uint32_t n = 0, av[4] = {0};
    if (!pm || !user || !Rd(mod, user + 0xB398u, &local, 8) || local == 0 || !Rd(mod, pm + 0x84u, &n, 4) || n > 4) return;
    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t life = 2, net = AD_NO_NET;
        if (!Rd(mod, pm + 0x2C8u + 0x38u * i, &peers[i], 8) || peers[i] == local) { peers[i] = 0; continue; }
        if (peers[i] == 0 || !Rd(mod, pm + 0x2E0u + 0x38u * i, &life, 4) || life == 2 || !Rd(mod, pm + 0x3A8u + 0x20u * i, &net, 4) || net >= AD_NO_NET) continue;
        uint32_t e = HF_API(mod)->entity_of_network(mod, net);
        if (EntityOf(mod, e, NULL) == AD_AVATAR_RESOURCE) av[i] = e;
    }
    uint32_t changed = AdSeatsUpdate(g_matePeer, peers, (int)n);
    for (int k = 1; k < AD_SEATS; k++)
    {
        if (changed >> k & 1u) { AdSeatClear(&g_seat[k]); memset(&g_mate[k], 0, sizeof g_mate[k]); g_mate[k].st.gun = AD_NO_NET; NET_LOG("co-op: seat %d %s", k, g_matePeer[k] ? "has a player" : "is empty"); }
        g_mate[k].avatar = 0;
        for (uint32_t i = 0; i < n; i++) if (peers[i] != 0 && peers[i] == g_matePeer[k]) g_mate[k].avatar = av[i];
    }
}
static void MatesForget(void)
{
    for (int k = 1; k < AD_SEATS; k++) { AdSeatClear(&g_seat[k]); memset(&g_mate[k], 0, sizeof g_mate[k]); g_mate[k].st.gun = AD_NO_NET; g_matePeer[k] = 0; }
    memset(&g_net.last, 0, sizeof g_net.last); g_net.last.gun = AD_NO_NET; g_net.said = 99.0f; g_net.seats = 0.0f;
}
static void NetOnMessage(HfMod* mod, const HfEventInfo* event, void* user)
{
    static const char* const why[5] = {"its sender is no player this machine knows", "wrong size", "another version of the mod", "a field out of range", "a reload time out of range"};
    const HfMessageEvent* e = (const HfMessageEvent*)event; AdMsg m; (void)user;
    if (e == NULL || event->kind != HF_ON_MESSAGE || !g_net.on || !g_buildOk) return;
    int bad = AdMsgBad(e->data, e->bytes, &m), k = 0;
    if (!bad && (k = AdSeatOf(g_matePeer, e->from)) == 0) { MatesLook(mod); k = AdSeatOf(g_matePeer, e->from); }      /* they just joined */
    if (bad || k == 0) { if (g_net.refused++ < 20) HF_API(mod)->log(mod, "co-op: a message of %u bytes REFUSED: %s", e->bytes, why[bad]); return; }
    if (AdMateNewReload(&g_mate[k].st, &m)) g_mate[k].newReload = 1;
    g_mate[k].st = m; g_mate[k].heard = GetTickCount64();
}
/* a gun's network id, the same on every machine: its record's +0x10 */
static uint32_t NetIdOf(HfMod* mod, uint32_t entity)
{
    uint32_t net = AD_NO_NET;
    if (EntityOf(mod, entity, NULL) == 0 || !Rd(mod, (uintptr_t)g_desc(entity) + 0x10u, &net, 4) || net >= AD_NO_NET) return AD_NO_NET;
    return net;
}
/* how your gun stands, after your own DrumTick */
static void NetTell(HfMod* mod, float dt)
{
    AdMsg m; const AdSeat* s = &g_seat[0]; uint32_t gun = (uint32_t)g_heldGun, net = gun && !g_shared ? NetIdOf(mod, gun) : AD_NO_NET;
    if (g_net.said < 99.0f) g_net.said += dt;
    AdMsgMake(&m, net, s->lastGun == gun ? s->lastIn : -1, g_ledLock.locked, g_ledLock.build, g_ledLock.range, g_mag.on, g_mag.clip, g_mag.rate);
    if (!AdMsgDue(&m, &g_net.last, g_net.said)) return;
    int step = m.gun != g_net.last.gun || ((m.flags ^ g_net.last.flags) & AD_FLAG_RELOAD), r = HF_API(mod)->send(mod, HF_TO_ALL, &m, sizeof m);
    if (r == 0) { g_net.last = m; if (step) NET_LOG("co-op: told the others: %s (network id %u, %u rounds%s)", m.gun == AD_NO_NET ? "no Auditor in my hands" : "my Auditor", m.gun, m.rounds, m.flags & AD_FLAG_RELOAD ? ", reloading" : ""); }
    else { static int fails; if (fails++ < 10) HF_API(mod)->log(mod, "co-op: a message was not sent (%s)", LastLog(mod)); }
    g_net.said = 0.0f;
}
/* one teammate's gun, once an update: what your own DrumTick, LockTick and reload clock do for yours */
static void MateTick(HfMod* mod, int k, ULONGLONG now, float dt)
{
    AdSeat* s = &g_seat[k]; const AdMsg* st = &g_mate[k].st; uint32_t gun = 0, ref = 0, back = 0; uintptr_t u = 0;
    if (g_mate[k].heard != 0 && now - g_mate[k].heard < AD_HEARD_MS && st->gun < AD_NO_NET) gun = HF_API(mod)->entity_of_network(mod, st->gun);
    if (gun == (uint32_t)g_heldGun || EntityOf(mod, gun, &ref) != (uint64_t)g_weapon) gun = 0;       /* no Auditor here, or it is in your own hands */
    if (gun != 0 && (ref == 0 || (u = (uintptr_t)g_unitOf(ref)) == 0 || !Rd(mod, u + 8u, &back, 4) || back != ref)) u = 0;
    if (gun != g_mate[k].gun) { NET_LOG("co-op: seat %d %s Auditor %08x%s", k, gun ? "holds" : "no longer holds", gun ? gun : g_mate[k].gun, gun && !u ? " (its unit is not here yet)" : ""); g_mate[k].gun = gun; }
    if (u != 0 && s->out.ready && s->sends == s->sendsSeen)
    {
        if (++s->missed == 30 && !g_mateAnyWorld) { g_mateAnyWorld = 1; NET_LOG("co-op: seat %d's gun got no poses for 30 updates: the world check is off", k); }
    }
    else s->missed = 0;
    s->sendsSeen = s->sends;
    s->held = u != 0; s->out.ready = 0;
    if (u == 0) { s->mag.on = 0; s->mag.clip = 0; return; }
    float since = (float)(now - g_mate[k].heard) / 1000.0f, clip = 0.0f;
    int on = AdMateClip(st, since, &clip);
    if (on && (g_mate[k].newReload || !s->mag.on))
    {
        uint32_t body = 0; float w[16];
        s->mag.spent = clip > AD_DROP_OUT + 0.5f;                             /* first heard of when the old drum was long off: nothing falls */
        s->mag.hasGround = g_mate[k].avatar != 0 && EntityOf(mod, g_mate[k].avatar, &body) != 0 && UnitWorld(mod, body, w);
        s->mag.ground = s->mag.hasGround ? w[14] : 0.0f;                      /* their Helldiver's feet */
    }
    if (on || !(st->flags & AD_FLAG_RELOAD)) g_mate[k].newReload = 0;
    s->mag.on = on; s->mag.clip = on ? clip : 0.0f;
    s->led.locked = (st->flags & AD_FLAG_LOCK) != 0; s->led.build = (float)st->build / 255.0f; s->led.range = (float)st->range / 10.0f;
    int mine = AdRounds(mod, gun), told = AdMateRounds(st, mine);
    if (told != s->lastIn && told % 25 == 0 && g_mate[k].told++ < 30)         /* is the game's own count of a teammate's gun right here? This line answers it */
        NET_LOG("co-op: seat %d's magazine: %d by their word%s, %d by this machine's own count", k, told, st->rounds == AD_NO_ROUNDS ? " (none given)" : "", mine);
    AdDrumTick(mod, s, gun, ref, u, told, dt);
}
/* once an update, after your own drum */
static void MatesTick(HfMod* mod, float dt)
{
    if (!g_net.on || !g_buildOk) return;
    if (!(dt > 0.0f)) dt = 0.0f;
    if ((g_net.look -= dt) <= 0.0f)
    {
        static const char* const name[3] = {"alone", "hosting", "joined"}; HfSession se; memset(&se, 0, sizeof se);
        g_net.look = 0.25f; HF_API(mod)->session(mod, &se);
        uint32_t role = se.role <= HF_SESSION_JOINER ? se.role : HF_SESSION_SOLO;
        if (role != g_net.role) { g_net.role = role; MatesForget(); NET_LOG("co-op: %s", name[role]); }
    }
    if (g_net.role == HF_SESSION_SOLO || g_unitOf == NULL || g_desc == NULL) return;
    NetTell(mod, dt);
    if ((g_net.seats -= dt) <= 0.0f) { g_net.seats = 0.1f; MatesLook(mod); }
    if (!AD_OWN_MODEL || g_shared || !AdDrumReady(mod, g_buildOk)) return;
    ULONGLONG now = GetTickCount64();
    for (int k = 1; k < AD_SEATS; k++) if (g_matePeer[k] != 0) MateTick(mod, k, now, dt);
    if (g_mateSends >= 2400)      /* some 20 s of one teammate's gun: two passes a frame */
    {
        LARGE_INTEGER hz; QueryPerformanceFrequency(&hz);
        NET_LOG("co-op: drawing a teammate's gun takes %.1f us a frame", 2.0 * 1e6 * (double)g_mateCost / (double)hz.QuadPart / (double)g_mateSends);
        g_mateCost = 0; g_mateSends = 0;
    }
}
static void NetInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    MatesForget();
    g_net.on = hf->size >= offsetof(HfApi, entity_of_network) + sizeof(void*) && hf->size >= offsetof(HfApi, send) + sizeof(void*) && hf->send != NULL && hf->session != NULL &&
        hf->entity_of_network != NULL && hf->subscribe != NULL && hf->subscribe(mod, HF_ON_MESSAGE, NetOnMessage, NULL, 0) == 1;
    hf->log(mod, "co-op: %s", g_net.on ? "the mod channel is open: teammates' drums and screens are driven" : "the mod channel is not there: only your own gun's drum and screen move");
}
