/* B/AR-23 Backtalk: your teammates' Backtalks. Included by backtalk.c after its lookups. Game thread only; what the render step needs goes into
 * g_btSeats under g_btLock. The Backhand's bh_mates.h (played there), for bullets.
 *   who wears one   looked up here, from the players this machine's game holds; a message only ever speaks for the player who sent it
 *   how it stands   their STATE: out or folded, its count, what it aims at. Not heard for a while: folded
 *   their shots     the host fires the real round, everyone else a ghost (bt_net.h). Checked first: a living Helldiver, a place by its own
 *                   shoulder, its Backtalk out, an enemy in range that it points at, no teammate in the line, no faster than the gun can fire */
#ifndef BT_MATES_H
#define BT_MATES_H
#define BT_MATE_RATE 14.0f                  /* rounds a second a teammate's gun may ask for: the gun's 10.7 and some room for a hitch */
#define BT_MATE_SAVED 14.0f
typedef struct { uint64_t peer; uint32_t avatar, pack; BtMsg state; ULONGLONG heard; BtTarget t; float age, tokens, quiet, gain; int told, burst; long shots; } BtMate;
static BtMate g_btMates[BT_SEATS]; static float g_matesLook;

static void BtMatesForget(void)
{
    for (int i = 0; i < BT_SEATS; i++) BtFxMateStop(i);
    memset(g_btMates, 0, sizeof g_btMates); memset(g_btOwn, 0, sizeof g_btOwn); g_matesLook = 0;
    AcquireSRWLockExclusive(&g_btLock); memset(g_btSeats, 0, sizeof g_btSeats); ReleaseSRWLockExclusive(&g_btLock);
}
/* Who is here, ten times a second: every other player, their Helldiver and the Backtalk on its back. A player keeps their seat. */
static void BtMatesLook(HfMod* mod)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod), user = (uintptr_t)hf_global_LocalUser(mod); uint64_t local = 0, peer; uint32_t count = 99; int here[BT_SEATS] = {0};
    if (!pm || !user || !Rd(mod, user + 0xB398u, &local, 8) || !local || !Rd(mod, pm + 0x84u, &count, 4) || count > 4) count = 0;
    for (uint32_t i = 0; i < count; i++)
    {
        int k = 0;
        if (!Rd(mod, pm + 0x2C8u + 0x38u * i, &peer, 8) || peer == 0 || peer == local) continue;
        while (k < BT_SEATS && g_btMates[k].peer != peer) k++;
        if (k == BT_SEATS) { for (k = 0; k < BT_SEATS && g_btMates[k].peer; k++) { } if (k == BT_SEATS) continue; memset(&g_btMates[k], 0, sizeof g_btMates[k]); g_btMates[k].peer = peer; g_btMates[k].tokens = BT_MATE_SAVED; }
        BtMate* m = &g_btMates[k]; uint32_t was = m->pack; here[k] = 1;
        m->avatar = HelldiverAt(mod, pm, i); m->pack = WornPack(mod, m->avatar);
        if (m->pack == was) continue;
        if (m->pack) { uintptr_t where = 0; NET_LOG("co-op: a teammate wears Backtalk %u, %d rounds by this machine's count", m->pack, RoundsIn(mod, m->pack, &where)); BtSoundStart(mod); }
        else { NET_LOG("co-op: Backtalk %u left a teammate's back", was); BtFxMateStop(k); }
    }
    for (int k = 0; k < BT_SEATS; k++) if (!here[k] && g_btMates[k].peer) { BtFxMateStop(k); memset(&g_btMates[k], 0, sizeof g_btMates[k]); }
}
/* The enemy a network id names here, ready to be followed. 1: found, alive, one the gun may fire at. */
static int BtEnemyOf(HfMod* mod, uint16_t net, BtTarget* t)
{
    uint32_t ent = net < BT_NO_NET ? HF_API(mod)->entity_of_network(mod, net) : 0; uint64_t kind; memset(t, 0, sizeof *t);
    if (ent == 0 || ent == 0xFFFFFFFFu || !BtIsEnemy(kind = ResourceOf(mod, ent)) || BtIsHeavy(kind) || !BtEntityAlive(ent)) return 0;
    t->ref = BtRefOf(ent); t->unit = BtUnitOf(t->ref); t->graph = t->unit ? BtGraph(t->unit) : 0;
    if (!t->graph) return 0;
    BtMiddle(t->ref, t->off, &t->size); t->ent = ent;
    return 1;
}
/* A teammate's round. 0: dealt with; 1: the round is still being loaded here, ask again. */
static int BtMateShot(HfMod* mod, BtMate* m, const BtMsg* q, uint32_t me)
{
    float feet[3], at[3], p[3], to[3], d[3], mine[3], friends[4][3], l = btLen3(q->dir), len; int k = (int)(m - g_btMates), flies = 0; BtTarget t; uintptr_t where = 0; const char* why = NULL;
    if (!m->pack) why = "its sender wears none here";
    else if (!(m->heard && GetTickCount64() - m->heard < 2500 && m->state.out)) why = "that Backtalk is folded";
    else if (!BtFeet(m->avatar, feet)) why = "its Helldiver does not read here";
    else if (!(btLen3(q->at) < 5.0f) || !(l > 0.9f && l < 1.1f)) why = "a shot from nowhere near its sender";
    else if (m->tokens < 1) why = "faster than the gun can fire";
    if (why) { BtNetDrop(m->peer, why); return 0; }
    for (int j = 0; j < 3; j++) { at[j] = feet[j] + q->at[j]; d[j] = q->dir[j] / l; }
    if (BtJoined()) { flies = BtGhostFire(mod, at, d, m->avatar); if (!flies) why = "could not be shown"; }
    else
    {
        if (!BtEnemyOf(mod, q->target, &t) || !BtTargetPoint(&t, p) || !(ApDist(p, feet) < BT_RANGE + BT_RANGE_KEEP + 20.0f)) why = "names no enemy in range here";       /* it may have died here a moment ago */
        else
        {
            for (int j = 0; j < 3; j++) to[j] = p[j] - at[j];
            len = btLen3(to);
            if (len > 3.0f && (to[0] * d[0] + to[1] * d[1] + to[2] * d[2]) / len < 0.7f) why = "does not point at its enemy";
            for (int n = BtFriends(mod, m->avatar, friends, 4), i = 0; i < n && !why; i++) if (BtFriendNear(at, d, len, friends[i])) why = "held: a teammate is near the line of fire here";
        }
        if (!why && g_btRound == 0) why = "no round to fire";
        if (!why)
        {
            uint32_t got = (uint32_t)HF_API(mod)->spawn_projectile(mod, g_btRound, at, d);
            if (got == HF_ACT_WAITING) return 1;
            flies = got == HF_ACT_DONE || got == HF_ACT_REQUESTED || got == HF_ACT_QUEUED;
            if (flies) { g_net.real++; BtOwnRound(1 + k, m->avatar, at); } else why = "was refused by the game";
        }
    }
    m->tokens -= 1; m->shots++;
    if (why) { if (m->told++ < 20) NET_LOG("co-op: a teammate's round %s", why); }
    else if (m->shots <= 8 || m->shots % 50 == 0) NET_LOG("co-op: a teammate's round %ld (network %u): %s, %u left", m->shots, q->target, BtJoined() ? "shown as a ghost" : "fired for them", q->rounds);
    /* this machine's own copy of that pack's count: what its wearer has left, so a count the game already brought here is not lowered twice; far more here: it was just filled up, one off that */
    int have = RoundsIn(mod, m->pack, &where), told = q->rounds <= BT_FULL ? q->rounds : have - 1; uint32_t left = (uint32_t)(have - told > 60 ? have - 1 : told);
    if (have > 0 && told >= 0 && have > told) HF_API(mod)->write(where, &left, 4);
    if (q->rounds <= BT_FULL) m->state.rounds = q->rounds;
    AcquireSRWLockExclusive(&g_btLock); if (g_btSeats[k].pack == m->pack) g_btSeats[k].shots = (LONG)m->shots; ReleaseSRWLockExclusive(&g_btLock);
    BtFxMateShot(mod, k, at, d);
    m->quiet = 0; m->burst++; m->gain = BtFeet(me, mine) ? 1.0f / (1.0f + ApDist(mine, at) / 12.0f) : 0;
    if (m->gain > 0.06f) BtSound((int)(m->shots * 5 % BT_SHOTS), m->gain);
    return 0;
}
/* Every update of a mission, before your own gun */
static void BtMatesTick(HfMod* mod, uint32_t me, float dt)
{
    ULONGLONG now = GetTickCount64(); int looked = 0;
    if (!BtTogether()) { if (g_btNoteN || g_btMates[0].peer || g_btMates[1].peer || g_btMates[2].peer) { g_btNoteN = 0; BtMatesForget(); } return; }
    if (!(dt > 0 && dt < 1.0f)) dt = 0;
    if ((g_matesLook -= dt) <= 0) { g_matesLook = 0.1f; BtMatesLook(mod); }
    for (int i = 0; i < BT_SEATS; i++)
    {
        BtMate* m = &g_btMates[i]; m->tokens += dt * BT_MATE_RATE; if (m->tokens > BT_MATE_SAVED) m->tokens = BT_MATE_SAVED; m->age += dt; m->quiet += dt;
        if (m->pack) BtFxLoad(mod, dt);
        if (m->burst && m->quiet > 0.25f) { if (m->gain > 0.06f) BtSound(BT_SHOTS + (int)(m->shots % BT_TAILS), m->gain); m->burst = 0; }       /* the burst is over: its echo */
    }
    while (g_btNoteN > 0)
    {
        BtNote* n = &g_btNotes[g_btNoteAt]; BtMate* m = NULL;
        for (int pass = 0; pass < 2 && !m; pass++)
        {
            for (int i = 0; i < BT_SEATS; i++) if (g_btMates[i].peer && g_btMates[i].peer == n->from && (g_btMates[i].pack || n->m.kind != BT_MSG_SHOT)) m = &g_btMates[i];
            if (!m && !looked && n->m.kind != BT_MSG_HERE) { looked = 1; BtMatesLook(mod); } else break;      /* just joined, or just put it on: look at once */
        }
        if (n->m.kind == BT_MSG_HERE) { if (BtJoined()) { if (!g_net.hostAt) NET_LOG("co-op: the host's Backtalk answers"); g_net.hostAt = n->when; } }
        else if (!m) BtNetDrop(n->from, "its sender is no player with a Backtalk here");
        else if (n->m.kind == BT_MSG_STATE)
        {
            if ((!m->heard || m->state.out != n->m.out) && m->told < 40) { m->told++; NET_LOG("co-op: a teammate says: %s, %d rounds%s", n->m.out ? "out" : "folded", n->m.rounds == 0xFFFFu ? -1 : (int)n->m.rounds, m->pack ? "" : " (none seen on their back here)"); }
            m->state = n->m; m->heard = n->when;
        }
        else if (now - n->when >= 1500) BtNetDrop(n->from, "too old");
        else if (BtMateShot(mod, m, &n->m, me)) break;
        g_btNoteAt = (g_btNoteAt + 1) % BT_NOTES; g_btNoteN--;
    }
    for (int i = 0; i < BT_SEATS; i++)
    {
        BtMate* m = &g_btMates[i]; BtSeat s; uintptr_t where = 0; int fresh = m->heard && now - m->heard < 2500; memset(&s, 0, sizeof s);
        if (m->pack)
        {
            s.pack = m->pack; s.out = fresh && m->state.out; s.rounds = fresh && m->state.rounds <= BT_FULL ? (int)m->state.rounds : RoundsIn(mod, m->pack, &where); s.shots = (LONG)m->shots;
            if (s.out && m->state.target < BT_NO_NET)
            {
                uint32_t ent = HF_API(mod)->entity_of_network(mod, m->state.target);
                if (ent != m->t.ent || m->age > 1.0f) { m->age = 0; if (!BtEnemyOf(mod, m->state.target, &m->t)) memset(&m->t, 0, sizeof m->t); }
                s.t = m->t;
            }
        }
        AcquireSRWLockExclusive(&g_btLock); g_btSeats[i] = s; ReleaseSRWLockExclusive(&g_btLock);
    }
}
#endif
