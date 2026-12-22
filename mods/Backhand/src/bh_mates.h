/* B/MLS-6 Backhand: your teammates' Backhands. Included by backhand.c after its lookups. Game thread only; what the render step needs goes into
 * g_bhSeats under g_bhLock.
 *   who wears one   looked up here, from the players this machine's game holds; a message only ever speaks for the player who sent it
 *   how it stands   their STATE: out or folded, its count, what it aims at. Not heard for a while: folded
 *   their shots     the host fires the real rocket, everyone else a ghost (bh_net.h). Checked first: a living Helldiver, a place by its own
 *                   shoulder, its Backhand out, an enemy in range, no faster than the launcher can fire */
#ifndef BH_MATES_H
#define BH_MATES_H
typedef struct { uint64_t peer; uint32_t avatar, pack; BhMsg state; ULONGLONG heard; BhTarget t; float age, tokens; int told; } BhMate;
static BhMate g_bhMates[BH_SEATS]; static float g_matesLook;

static void BhMatesForget(void)
{
    memset(g_bhMates, 0, sizeof g_bhMates); memset(g_bhPals, 0, sizeof g_bhPals); g_matesLook = 0;
    AcquireSRWLockExclusive(&g_bhLock); memset(g_bhSeats, 0, sizeof g_bhSeats); ReleaseSRWLockExclusive(&g_bhLock);
}
/* Who is here, ten times a second: every other player, their Helldiver and the Backhand on its back */
static void BhMatesLook(HfMod* mod)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod), user = (uintptr_t)hf_global_LocalUser(mod); uint64_t local = 0, peer; uint32_t count = 99; BhMate now[BH_SEATS]; int n = 0;
    memset(now, 0, sizeof now);
    if (pm && user && Rd(mod, user + 0xB398u, &local, 8) && local && Rd(mod, pm + 0x84u, &count, 4) && count <= 4)
        for (uint32_t i = 0; i < count && n < BH_SEATS; i++)
        {
            if (!Rd(mod, pm + 0x2C8u + 0x38u * i, &peer, 8) || peer == 0 || peer == local) continue;
            BhMate* m = &now[n++]; m->tokens = BH_TUBES;
            for (int k = 0; k < BH_SEATS; k++) if (g_bhMates[k].peer == peer) *m = g_bhMates[k];
            uint32_t was = m->pack; m->peer = peer; m->avatar = HelldiverAt(mod, pm, i); m->pack = WornPack(mod, m->avatar);
            if (m->pack != was && m->pack) { NET_LOG("co-op: a teammate wears Backhand %u", m->pack); BhSoundStart(mod); }
        }
    memcpy(g_bhMates, now, sizeof now); for (int k = 0; k < BH_SEATS; k++) g_bhPals[k] = now[k].avatar;
}
/* The enemy a network id names here, ready to be followed. 1: found, alive. */
static int BhEnemyOf(HfMod* mod, uint16_t net, BhTarget* t)
{
    uint32_t ent = net < BH_NO_NET ? HF_API(mod)->entity_of_network(mod, net) : 0; memset(t, 0, sizeof *t);
    if (ent == 0 || ent == 0xFFFFFFFFu || !BhIsEnemy(ResourceOf(mod, ent)) || !BhEntityAlive(ent)) return 0;
    t->ent = ent; t->ref = BhRefOf(ent); t->unit = BhUnitOf(t->ref); t->graph = t->unit ? BhGraphOf(t->unit) : 0;
    if (!t->graph) return 0;
    BhMiddle(t->ref, t->off, &t->size);
    return 1;
}
/* A teammate's rocket. 0: dealt with; 1: the host's rocket is still being loaded, ask again. */
static int BhMateShot(HfMod* mod, BhMate* m, const BhMsg* q, uint32_t me)
{
    float feet[3], at[3], p[3], mine[3], l = bhLen(q->dir); int out = m->heard && GetTickCount64() - m->heard < 2500 && m->state.out; BhTarget t; uintptr_t where = 0; int joined = BhJoined(), seen, flies = 0;
    if (!out || q->tube >= BH_TUBES || !BhFeet(m->avatar, feet) || !(bhLen(q->at) < 5.0f) || !(l > 0.9f && l < 1.1f)) { g_net.dropped++; return 0; }
    if (m->tokens < 1) { g_net.dropped++; if (m->told++ < 3) NET_LOG("co-op: a teammate's Backhand asks for rockets faster than it can fire: left out"); return 0; }
    for (int j = 0; j < 3; j++) at[j] = feet[j] + q->at[j];
    seen = BhEnemyOf(mod, q->target, &t) && BhTargetPoint(&t, p) && BhDist(p, feet) < BH_RANGE + BH_RANGE_KEEP + 20.0f;
    if (g_bhAirN < BH_AIR && g_pool.held)
    {
        if (joined) { if ((flies = BhGhostFire(mod, at, q->dir, m->avatar)) != 0 && seen) BhAirAdd(&t, at, q->dir, m->avatar, g_bhGhost); }
        else if (seen && g_bhRocket && g_bhSafe)
        {
            uint32_t got = (uint32_t)HF_API(mod)->spawn_projectile(mod, g_bhRocket, at, q->dir);
            if (got == HF_ACT_WAITING) return 1;
            flies = got == HF_ACT_DONE || got == HF_ACT_REQUESTED || got == HF_ACT_QUEUED;
            if (flies) { BhAirAdd(&t, at, q->dir, m->avatar, g_bhRocket); BhHadOne(t.ent); }
        }
    }
    if (!flies && m->told++ < 12) NET_LOG("co-op: a teammate's rocket %s", !seen ? "names no enemy this machine knows" : joined ? "could not be shown" : "was not fired");
    m->tokens -= 1;
    /* this machine's own copy of that pack's count: what its wearer has left, so a count the game already brought here is not lowered twice; far more here: it was just filled up, one off that */
    int have = m->pack ? RoundsIn(mod, m->pack, &where) : -1, told = q->rounds <= BH_FULL ? q->rounds : have - 1; uint32_t left = (uint32_t)(have - told > 8 ? have - 1 : told);
    if (have > 0 && told >= 0 && have > told) HF_API(mod)->write(where, &left, 4);
    if (q->rounds <= BH_FULL) m->state.rounds = q->rounds;
    BhSeat* s = &g_bhSeats[m - g_bhMates];
    AcquireSRWLockExclusive(&g_bhLock); if (s->pack == m->pack) { s->shot |= 1u << q->tube; if (q->rounds <= BH_FULL) s->rounds = q->rounds; } ReleaseSRWLockExclusive(&g_bhLock);
    if (BhFeet(me, mine)) { float g = 1.0f / (1.0f + BhDist(mine, at) / 12.0f); if (g > 0.06f) BhSound(q->tube % BH_CLIPS, g); }
    return 0;
}
/* Every update of a mission, before the rockets are steered */
static void BhMatesTick(HfMod* mod, uint32_t me, float dt)
{
    ULONGLONG now = GetTickCount64(); int looked = 0;
    if (!BhTogether()) { if (g_bhNoteN || g_bhMates[0].peer) { g_bhNoteN = 0; BhMatesForget(); } return; }
    if (!(dt > 0 && dt < 1.0f)) dt = 0;
    if ((g_matesLook -= dt) <= 0) { g_matesLook = 0.1f; BhMatesLook(mod); }
    for (int i = 0; i < BH_SEATS; i++) { BhMate* m = &g_bhMates[i]; m->tokens += dt * 9.0f; if (m->tokens > BH_TUBES + 2) m->tokens = BH_TUBES + 2; m->age += dt; }
    while (g_bhNoteN > 0)
    {
        BhNote* n = &g_bhNotes[g_bhNoteAt]; BhMate* m = NULL;
        for (int pass = 0; pass < 2 && !m; pass++)
        {
            for (int i = 0; i < BH_SEATS; i++) if (g_bhMates[i].peer && g_bhMates[i].peer == n->from && (g_bhMates[i].avatar || n->m.kind != BH_MSG_SHOT)) m = &g_bhMates[i];
            if (!m && !looked && n->m.kind != BH_MSG_HERE) { looked = 1; BhMatesLook(mod); } else break;      /* just joined, or just back on its feet: look at once */
        }
        if (n->m.kind == BH_MSG_HERE) { if (BhJoined()) { if (!g_net.hostAt) NET_LOG("co-op: the host's Backhand answers"); g_net.hostAt = n->when; } }
        else if (m && n->m.kind == BH_MSG_STATE) { m->state = n->m; m->heard = n->when; }
        else if (m && now - n->when < 1500 && BhMateShot(mod, m, &n->m, me)) break;
        g_bhNoteAt = (g_bhNoteAt + 1) % BH_NOTES; g_bhNoteN--;
    }
    for (int i = 0; i < BH_SEATS; i++)
    {
        BhMate* m = &g_bhMates[i]; BhSeat s; uintptr_t where = 0; int fresh = m->heard && now - m->heard < 2500; memset(&s, 0, sizeof s);
        if (m->pack)
        {
            s.pack = m->pack; s.out = fresh && m->state.out; s.rounds = fresh && m->state.rounds <= BH_FULL ? (int)m->state.rounds : RoundsIn(mod, m->pack, &where);
            if (s.rounds > (int)BH_FULL) s.rounds = BH_FULL;
            if (s.out && m->state.target < BH_NO_NET)
            {
                uint32_t ent = HF_API(mod)->entity_of_network(mod, m->state.target);
                if (ent != m->t.ent || m->age > 1.0f) { m->age = 0; if (!BhEnemyOf(mod, m->state.target, &m->t)) memset(&m->t, 0, sizeof m->t); }
                s.o.t = m->t; s.o.have = m->t.ent != 0;
            }
            s.o.fill = s.out && m->state.fill; s.o.when = now;
        }
        AcquireSRWLockExclusive(&g_bhLock); if (g_bhSeats[i].pack == s.pack) s.shot = g_bhSeats[i].shot; g_bhSeats[i] = s; ReleaseSRWLockExclusive(&g_bhLock);
    }
}
#endif
