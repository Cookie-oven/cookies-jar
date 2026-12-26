/* ms_mates.h: 1.1.0 co-op, your teammates' Hailstorms. Included by mini_silo.c after Launch. Game thread only.
 *   who wears one   looked up here, from the players this machine's game holds; a message only ever speaks for the player who sent it
 *   their shots     the host fires the real missile (RealFire), everyone else a ghost; steered here by the same Pool as your own
 *   their laser     LIVE: where it is while they hold fire, the enemy it was on once let go
 *   their pack      the count they told: its digits and lids are drawn (ms_display.h), and this machine's own copy of the count is kept right */
#ifndef MS_MATES_H
#define MS_MATES_H
static float g_matesLook;

/* the i-th player's Helldiver while it is alive, or 0 */
static uint32_t HelldiverAt(uintptr_t pm, uint32_t i)
{
    uint32_t life = 2, net = MS_NO_NET;
    if (!Rd(pm + 0x2E0u + 0x38u * i, &life, 4) || life == 2 || !Rd(pm + 0x3A8u + 0x20u * i, &net, 4) || net >= MS_NO_NET) return 0;
    uint32_t e = HF_API(g_mod)->entity_of_network(g_mod, net);
    return ResourceOf(e) == AVATAR_RESOURCE ? e : 0;
}
static void MatesLook(void)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(g_mod), user = (uintptr_t)hf_global_LocalUser(g_mod); uint64_t local = 0, peer = 0; uint32_t count = 99; MsMate now[MS_SEATS]; int n = 0;
    memset(now, 0, sizeof now);
    if (pm && user && Rd(user + 0xB398u, &local, 8) && local && Rd(pm + 0x84u, &count, 4) && count <= 4)
        for (uint32_t i = 0; i < count && n < MS_SEATS; i++)
        {
            if (!Rd(pm + 0x2C8u + 0x38u * i, &peer, 8) || peer == 0 || peer == local) continue;
            MsMate* m = &now[n++], *old = MateOf(peer);
            if (old) *m = *old; else { m->peer = peer; m->told = -1; m->tokens = (float)MS_FULL; }
            uint32_t was = m->pack; m->avatar = HelldiverAt(pm, i); m->pack = WornPack(m->avatar);
            if (m->pack != was) { m->told = -1; m->odd = 0; NET_LOG(m->pack ? "co-op: a teammate wears pack %u" : "co-op: a teammate's pack %u is off their back", m->pack ? m->pack : was); }
        }
    memcpy(g_mates, now, sizeof now);
    for (int i = 0; i < MS_SEATS; i++) { uint16_t id = g_mates[i].avatar ? NetIdOf(g_mates[i].avatar) : MS_NO_NET; InterlockedExchange(&g_mateNets[i], id < MS_NO_NET ? (LONG)id : 0); }
}
/* what the network id of a locked enemy names here, or none */
static void MateLock(const MsMsg* q, MsLock* out)
{
    out->e = 0; if (q->lock >= MS_NO_NET) return;
    uint32_t e = HF_API(g_mod)->entity_of_network(g_mod, q->lock); float p[3];
    if (e == 0 || e == 0xFFFFFFFFu || !MsIsEnemy(ResourceOf(e)) || !LockWorld(e, q->off, p) || !Plausible(p)) return;
    out->e = e; memcpy(out->off, q->off, 12);
}
/* This machine's own copy of a teammate's count: what its wearer has left. shot: they just fired; far more here means it was just filled up,
 * one off that. Their once-a-second word corrects it only when it differs twice running (a refill on its way is not undone). */
static void MateCount(MsMate* m, int told, int shot)
{
    uintptr_t where = 0; int have = m->pack ? RoundsIn(m->pack, &where) : -1;
    if (told < 0 || told > (int)MS_FULL) return;
    m->told = told;
    if (have < 0 || have == told) { m->odd = 0; return; }
    if (!shot && ++m->odd < 2) return;
    uint32_t left = (uint32_t)(shot && have > told + 1 ? have - 1 : told);
    if (shot && have > told + 1) m->told = (int)left;
    m->odd = 0; HF_API(g_mod)->write(where, &left, 4);
}
static const char* const kShotNo[] = {"", "unknown sender or they are down", "their pack is not on their back here", "it came too late", "too far from where they stand", "its mark is out of the laser's reach",
    "faster than the pack can fire", "too many missiles in the air", "the missile cannot fly here"};
/* A teammate's missile. 0: dealt with (*why: 0 it flies, else kShotNo); 1: still being loaded, ask again. */
static int MateShot(MsMate* m, const MsNote* n, uint32_t me, int* why)
{
    const MsMsg* q = &n->m; float feet[3], at[3], mine[3]; int flies = 0, real = NetHost(), got;
    *why = 0;
    if (m == NULL || !m->avatar) { *why = 1; return 0; }
    if (!m->pack || NetIdOf(m->pack) != q->pack) { *why = 2; return 0; }
    if (GetTickCount64() - n->when > MS_LATE_MS) { *why = 3; return 0; }
    if (!PlaceOf(m->avatar, feet) || Dist3(feet, q->feet) > MS_AWAY) { *why = 4; return 0; }
    if (Dist3(feet, q->mark) > MS_AIM_RANGE + 100.0f) { *why = 5; return 0; }
    if (m->tokens < 1.0f) { *why = 6; return 0; }
    if (g_airN >= MS_AIR || !g_pool.held) { *why = 7; return 0; }
    for (int k = 0; k < 3; k++) at[k] = feet[k] + q->at[k];
    if (real)
    {
        got = RealFire(at, q->up, m->avatar);
        if (got == HF_ACT_WAITING) return 1;
        flies = got == HF_ACT_DONE || got == HF_ACT_REQUESTED || got == HF_ACT_QUEUED;
        if (!flies) { *why = 8; return 0; }
        if (!g_friendOwns) for (int k = 0; k < 3; k++) at[k] += 0.8f * q->up[k];
    }
    else if (!(flies = GhostFire(at, q->up, m->avatar)) && !g_net.ghostSaid++) NET_LOG("co-op: a teammate's missile could not be shown here");
    if (flies)
    {
        Missile* a = &g_air[g_airN++]; memset(a, 0, sizeof *a); a->slot = -1; a->type = real ? g_missile : g_ghost; a->peer = m->peer; a->loft = q->loft;
        memcpy(a->from, at, 12); memcpy(a->at, at, 12); memcpy(a->mark, q->mark, 12); memcpy(a->ring, q->ring, 12);
        MsLock lock; MateLock(q, &lock); if (lock.e) { a->trackE = lock.e; memcpy(a->trackOff, lock.off, 12); }
        if ((q->flags & MS_F_ON) && q->press) { a->follow = q->press; m->follow = q->press; m->lock = lock; m->liveLoft = q->loft; memcpy(m->live, q->mark, 12); m->liveAt = GetTickCount64(); }
        if (m->lines++ < 40) NET_LOG("co-op: a teammate's missile %s from cell %u%s%s, %u left (they stand %.1f m from where they say)", real ? "FIRED here" : "shown here", q->cell, a->follow ? ", following their laser" : "",
            lock.e ? ", on an enemy" : q->lock < MS_NO_NET ? ", its enemy unknown here" : "", q->rounds, (double)Dist3(feet, q->feet));
    }
    m->tokens -= 1.0f; m->shots++;
    MateCount(m, q->rounds, 1);
    if (me && PlaceOf(me, mine)) { float g = 1.0f / (1.0f + Dist3(mine, at) / 12.0f); if (g > 0.06f) MsSound(q->cell % MSS_CLIPS, g); }
    return 0;
}
/* the host's answer to one of your missiles */
static void ShotAnswered(const MsMsg* q, uint32_t pack)
{
    for (int i = 0; i < g_askN; i++) if (g_asks[i].seq == q->seq)
    {
        uint32_t of = g_asks[i].pack; g_asks[i] = g_asks[--g_askN]; g_net.hostAt = GetTickCount64();
        if (q->flags & MS_F_ON) return;
        uintptr_t where = 0; int have = of == pack ? RoundsIn(pack, &where) : -1; uint32_t back = (uint32_t)(have + 1);
        if (have >= 0 && have < (int)MS_FULL) HF_API(g_mod)->write(where, &back, 4);
        NET_LOG("co-op: the host did not fire your missile (%s): %s", q->cell < sizeof kShotNo / sizeof kShotNo[0] ? kShotNo[q->cell] : "?", have >= 0 ? "it is back in the pack" : "the pack is not on your back any more");
        return;
    }
}
static void MatesTick(uint32_t me, uint32_t pack, float dt)
{
    ULONGLONG now = GetTickCount64(); int looked = 0;
    if (!NetTogether()) { if (g_noteN || g_mates[0].peer) { g_noteN = 0; memset(g_mates, 0, sizeof g_mates); } return; }
    if ((g_matesLook -= dt) <= 0) { g_matesLook = 0.1f; MatesLook(); }
    for (int i = 0; i < MS_SEATS; i++)
    {
        MsMate* m = &g_mates[i]; m->tokens = fminf((float)MS_FULL, m->tokens + dt / MS_M2_EVERY);
        if (m->follow && now - m->liveAt > MS_LIVE_LOST_MS) { m->follow = 0; NET_LOG("co-op: a teammate's laser went quiet: their missile keeps its last mark"); }
    }
    while (g_noteN > 0)
    {
        MsNote* n = &g_notes[g_noteAt]; const MsMsg* q = &n->m; MsMate* m = MateOf(n->from);
        if ((!m || !m->avatar || !m->pack) && !looked && q->kind == MS_MSG_SHOT) { looked = 1; MatesLook(); m = MateOf(n->from); }   /* just joined, or just put it on */
        if (q->kind == MS_MSG_HERE) { if (NetJoined()) { if (!g_net.hostAt || g_net.hostFires != (int)(q->flags & MS_F_ON)) NET_LOG("co-op: the host's Hailstorm answers: %s", q->flags & MS_F_ON ? "it fires for you" : "not ready to fire yet"); g_net.hostAt = n->when; g_net.hostFires = (int)(q->flags & MS_F_ON); } }
        else if (q->kind == MS_MSG_TOOK) { if (NetJoined()) ShotAnswered(q, pack); }
        else if (q->kind == MS_MSG_STATE) { if (m) { m->heard = n->when; if (m->pack && q->rounds != MS_UNREAD && NetIdOf(m->pack) == q->pack) MateCount(m, q->rounds, 0); } }
        else if (q->kind == MS_MSG_LIVE)
        {
            if (m && m->follow == q->press)                                     /* only the missile they fired last still listens */
            {
                m->liveAt = n->when; float feet[3];
                if (PlaceOf(m->avatar, feet) && Dist3(feet, q->mark) > MS_AIM_RANGE + 100.0f) g_net.refused++;
                else { memcpy(m->live, q->mark, 12); m->liveLoft = q->loft; MateLock(q, &m->lock); }
                if (!(q->flags & MS_F_ON)) m->follow = 0;
            }
        }
        else if (q->kind == MS_MSG_SHOT)
        {
            int why = 0; if (MateShot(m, n, me, &why)) break;
            if (why) { static int said; g_net.refused++; if (said++ < 40) NET_LOG("co-op: a teammate's missile REFUSED: %s", kShotNo[why]); }
            if (NetHost()) { MsMsg a; MsgNew(&a, MS_MSG_TOOK); a.seq = q->seq; a.cell = (uint8_t)why; a.flags = why ? 0 : MS_F_ON; NetSend(n->from, &a); }
        }
        g_noteAt = (g_noteAt + 1) % MS_NOTES; g_noteN--;
    }
    for (int i = 0; i < g_askN; i++) if (now - g_asks[i].when > 5000u) { NET_LOG("co-op: the host never answered for a missile"); g_asks[i] = g_asks[--g_askN]; i--; }
    if (NetHost()) FriendCheck();
}
/* what a teammate's pack shows: the count they told, else this machine's own copy of it. -1: no pack */
static int MateShows(const MsMate* m) { uintptr_t where; if (!m->pack) return -1; if (m->told >= 0) return m->told; int r = RoundsIn(m->pack, &where); return r < 0 ? DS_UNKNOWN : r; }
#endif
