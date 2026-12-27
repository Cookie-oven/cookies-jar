/* ms_net.h: 1.1.0 CO-OP, the wire (first co-op play 12-26: "you joined a friend: 0.1 fires only when you host or play alone": a joined
 * player's Hailstorm fired nothing). The Backhand's way (bh_net.h, played 12-26 "works nicely"), plus guidance:
 *   a missile that hurts exists once, on the HOST's machine. Everybody else, the joined shooter too, sees a ghost: our own projectile, blast
 *   and damage row, all zeros, read again before every ghost.
 *   SHOT   a missile left my pack: where from (against my own feet), its mark, the enemy it is locked on, what is left. To everyone.
 *   LIVE   M1 held: where my laser is now, MS_LIVE_EVERY apart; once more when let go. The host steers the real missile by it.
 *   TOOK   the host's answer to each joined player's SHOT: flies, or refused (the shooter gets that missile back).
 *   STATE  what my pack holds: on a change, else once a second.
 *   HERE   the host: my Hailstorm runs and can fire for you. A joined player fires only while this is fresh: no missile is lost.
 * World places are the same on both machines (12-26 logs: host and friend on one spot, same numbers).
 * Nothing is sent or read alone. What another machine says is checked, never trusted (MsgBad here, MateShot in ms_mates.h).
 * Included by mini_silo.c before Pool. Game thread only. */
#ifndef MS_NET_H
#define MS_NET_H
#define MS_NET_MAGIC 0x3153484Du                     /* "MHS1": the message's shape; another shape gets another number */
#define MS_NO_NET 0x7FFFu
#define MS_SEATS 3
#define MS_NOTES 64
#define MS_HOST_MS 7000u                             /* the host counts as there this long after its last HERE (every 2 s) */
#define MS_LATE_MS 1500u                             /* a shot older than this is not fired */
#define MS_LIVE_EVERY 0.08f                          /* 12 a second; shots at most 5: far under the loader's 64 */
#define MS_LIVE_LOST_MS 1500u                        /* a held laser not heard from this long is let go */
#define MS_AWAY 25.0f                                /* the sender's feet, as they say and as this machine sees them, at most this far apart (m) */
#define MS_TUBE_REACH 4.0f                           /* a missile leaves at most this far from its shooter's feet */
#define MS_OFF_MAX 60.0f                             /* a locked point at most this far from its enemy's root, in the enemy's frame */
enum { MS_MSG_STATE = 1, MS_MSG_SHOT, MS_MSG_LIVE, MS_MSG_HERE, MS_MSG_TOOK };
#define MS_F_ON 1u                                   /* SHOT: M1, it follows the laser. LIVE: still held. HERE: I can fire. TOOK: it flies */
#define MS_UNREAD 255u
typedef struct { uint32_t magic; uint8_t kind, flags, rounds, cell; uint16_t pack, lock, press, seq; float feet[3], at[3], up[3], mark[3], ring[3], off[3], loft; } MsMsg;
_Static_assert(sizeof(MsMsg) == 92, "the same on every machine");
typedef struct { uint64_t from; ULONGLONG when; MsMsg m; } MsNote;
/* a teammate: who, their Helldiver and pack as THIS machine has them, what they said, and their laser */
typedef struct { uint64_t peer; uint32_t avatar, pack; ULONGLONG heard, liveAt; int told, odd, lines, shots; float tokens; int follow; float live[3], liveLoft; MsLock lock; } MsMate;
static MsMate g_mates[MS_SEATS];
static MsNote g_notes[MS_NOTES]; static int g_noteAt, g_noteN;
static struct { int on, package, tries, lines, hostFires, ghostSaid, saidRounds, liveWas; float look, here, load, state, live; ULONGLONG hostAt; uint16_t seq; long sent, got, refused; } g_net;
typedef struct { uint16_t seq; uint32_t pack; ULONGLONG when; } MsAsk;
static MsAsk g_asks[MS_AIR]; static int g_askN;      /* joined: missiles the host has not answered for yet */
static uint32_t g_ghost, g_ghostBoom, g_ghostDamage;
/* the real missile in the FRIEND's name (the kill is theirs, it never meets their own body): read in game.dll 25480438 (FireProjectile's
 * plain path looks the shooter's own machine up for the credit and asks no authority), not played yet. So it is watched: two locked ones
 * that end on their enemy and hurt nothing, and from then on the host's name is used, as the Backhand does. */
static int g_friendOwns = 1, g_friendDuds; static ULONGLONG g_friendDue; static int g_friendNear;
static volatile LONG g_mateNets[MS_SEATS], g_friendHits, g_friendAmount; static volatile LONG64 g_friendCredit;
#define NET_LOG(...) do { if (g_net.lines < 400) { g_net.lines++; HF_API(g_mod)->log(g_mod, __VA_ARGS__); } } while (0)

static int NetJoined(void) { return g_netRole == (LONG)HF_SESSION_JOINER; }
static int NetHost(void) { return g_netRole == (LONG)HF_SESSION_HOST; }
static int NetTogether(void) { return g_net.on && g_netRole != (LONG)HF_SESSION_SOLO; }
/* 1: the host's Hailstorm was heard lately and can fire for you */
static int NetHostFires(void) { return g_net.on && NetJoined() && g_net.hostFires && g_net.hostAt != 0 && GetTickCount64() - g_net.hostAt < MS_HOST_MS; }
static MsMate* MateOf(uint64_t peer) { for (int i = 0; peer && i < MS_SEATS; i++) if (g_mates[i].peer == peer) return &g_mates[i]; return NULL; }
static uint16_t NetPress(int press) { return press <= 0 ? 0 : (uint16_t)((press - 1) % 65535 + 1); }
/* an entity's network id, the same number on every machine (its record's +0x10). Not its +0x14 bit 0: that says THIS machine is in charge of
 * it, which is never so for a teammate's things. */
static uint16_t NetIdOf(uint32_t entity)
{
    uint32_t check = 0, net = MS_NO_NET; HfFn_EntityDescriptor record = hf_fn_EntityDescriptor(g_mod);
    const uint8_t* d = record != NULL && entity != 0 && entity != 0xFFFFFFFFu ? record(entity) : NULL;
    return d != NULL && Rd((uintptr_t)d + 8, &check, 4) && check == entity && Rd((uintptr_t)d + 0x10, &net, 4) && net < MS_NO_NET ? (uint16_t)net : (uint16_t)MS_NO_NET;
}

/* ---- in: 0 a message this version can use, else why not ---- */
static const char* const kMsgBad[] = {"", "wrong size", "another version of the mod", "unknown kind", "not a number", "a field out of range"};
static int MsgPlace(const float p[3]) { return fabsf(p[0]) < 20000.0f && fabsf(p[1]) < 20000.0f && p[2] > -500.0f && p[2] < 3000.0f; }
static int MsgBad(const void* data, uint32_t bytes, MsMsg* m)
{
    if (data == NULL || bytes != sizeof *m) return 1;
    memcpy(m, data, sizeof *m);
    if (m->magic != MS_NET_MAGIC) return 2;
    if (m->kind < MS_MSG_STATE || m->kind > MS_MSG_TOOK) return 3;
    if (!Finite(m->feet, 19)) return 4;
    if (m->flags > 1u || m->pack > MS_NO_NET || m->lock > MS_NO_NET || (m->rounds > MS_FULL && m->rounds != MS_UNREAD)) return 5;
    if (m->kind == MS_MSG_SHOT || m->kind == MS_MSG_LIVE)
    {
        if (!Plausible(m->mark) || !(m->loft >= 0.0f && m->loft <= 1.0f) || !(Len3(m->off) <= MS_OFF_MAX) || (m->press == 0 && (m->flags & MS_F_ON))) return 5;
        if (m->kind == MS_MSG_LIVE && m->press == 0) return 5;
    }
    if (m->kind == MS_MSG_SHOT)
    {
        float l = Len3(m->up), wide = 0.5f * MS_M2_GAP * (float)(MS_M2_COLS + MS_M2_ROWS);
        if (!MsgPlace(m->feet) || !(Len3(m->at) <= MS_TUBE_REACH) || !(l > 0.9f && l < 1.1f) || !(m->up[2] > 0.25f) || !(Len3(m->ring) <= wide) || m->rounds >= MS_FULL || m->cell >= MS_PACK_LIDS || m->pack >= MS_NO_NET) return 5;
    }
    return 0;
}
static void NetOnMessage(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)event; MsMsg m; (void)mod; (void)user;
    if (e == NULL || event->kind != HF_ON_MESSAGE || !g_net.on) return;
    int bad = MsgBad(e->data, e->bytes, &m);
    if (bad || g_noteN >= MS_NOTES) { static int said; g_net.refused++; if (said++ < 40) NET_LOG("co-op: a message of %u bytes REFUSED: %s", e->bytes, bad ? kMsgBad[bad] : "too many at once"); return; }
    MsNote* n = &g_notes[(g_noteAt + g_noteN++) % MS_NOTES]; n->from = e->from; n->when = GetTickCount64(); n->m = m; g_net.got++;
}

/* ---- out ---- */
static void MsgNew(MsMsg* m, int kind) { memset(m, 0, sizeof *m); m->magic = MS_NET_MAGIC; m->kind = (uint8_t)kind; m->pack = m->lock = MS_NO_NET; m->rounds = MS_UNREAD; }
static int NetSend(uint64_t to, MsMsg* m)
{
    static int fails; int r = HF_API(g_mod)->send(g_mod, to, m, sizeof *m);
    if (r == 0) g_net.sent++; else if (fails++ < 20) NET_LOG("co-op: a message (kind %u) was not sent (answer %d)", m->kind, r);
    return r == 0;
}
static void MsgLock(MsMsg* m, const MsLock* lock)
{
    if (lock == NULL || !lock->e || !(Len3(lock->off) <= MS_OFF_MAX)) return;
    m->lock = NetIdOf(lock->e); if (m->lock != MS_NO_NET) memcpy(m->off, lock->off, 12);
}
/* A missile leaves my pack. 1: told. A joined player's also waits for the host's answer. */
static int NetShot(uint32_t me, uint32_t pack, const float at[3], const float up[3], const float mark[3], float loft, const float ring[3], int follow, const MsLock* lock, int left, int cell)
{
    MsMsg m;
    if (!NetTogether()) return 0;
    MsgNew(&m, MS_MSG_SHOT);
    if (!PlaceOf(me, m.feet) || (m.pack = NetIdOf(pack)) == MS_NO_NET) { static int said; if (said++ < 5) NET_LOG("co-op: a launch cannot be told: %s", m.pack == MS_NO_NET ? "the pack has no network id" : "your feet do not read"); return 0; }
    for (int k = 0; k < 3; k++) m.at[k] = at[k] - m.feet[k];
    memcpy(m.up, up, 12); memcpy(m.mark, mark, 12); memcpy(m.ring, ring, 12); m.loft = loft; MsgLock(&m, lock);
    m.rounds = (uint8_t)(left < 0 ? 0 : left); m.cell = (uint8_t)cell; m.press = NetPress(follow); m.flags = follow ? MS_F_ON : 0;
    if (NetJoined() && g_askN >= MS_AIR) return 0;
    m.seq = ++g_net.seq;
    if (!NetSend(HF_TO_ALL, &m)) return 0;
    if (NetJoined()) g_asks[g_askN++] = (MsAsk){m.seq, pack, GetTickCount64()};
    g_net.saidRounds = m.rounds; g_net.state = 0;
    return 1;
}
/* M1 held (press != 0) or just let go (press 0): the laser, for the machines that steer this missile too */
static void NetLive(int press, int ok, const float mark[3], float loft, const MsLock* lock, float dt)
{
    MsMsg m; int go = 0;
    if (!NetTogether()) { g_net.liveWas = 0; return; }
    g_net.live += dt;
    if (press && ok && (press != g_net.liveWas || g_net.live >= MS_LIVE_EVERY)) go = 1;
    if (!press && g_net.liveWas) go = 1;                                                     /* let go: said at once, with the last mark and its enemy */
    if (!go) return;
    MsgNew(&m, MS_MSG_LIVE); m.press = NetPress(press ? press : g_net.liveWas); m.flags = press ? MS_F_ON : 0; memcpy(m.mark, mark, 12); m.loft = loft; MsgLock(&m, lock);
    if (NetSend(HF_TO_ALL, &m) || !press) g_net.liveWas = press;
    g_net.live = 0;
}
static void NetState(uint32_t pack, int rounds, float dt)
{
    MsMsg m; int r = rounds < 0 || rounds > (int)MS_FULL ? (int)MS_UNREAD : rounds;
    if (!NetTogether() || pack == 0) { g_net.state = 1.0f; g_net.saidRounds = -1; return; }
    g_net.state += dt;
    if (g_net.state < 0.2f || (g_net.state < 1.0f && r == g_net.saidRounds)) return;
    MsgNew(&m, MS_MSG_STATE); m.pack = NetIdOf(pack); m.rounds = (uint8_t)r;
    if (NetSend(HF_TO_ALL, &m)) g_net.saidRounds = r;
    g_net.state = 0;
}
static int PoolRunning(uintptr_t* sys) { uint8_t running = 0; *sys = (uintptr_t)hf_global_ProjectileSystem(g_mod); return *sys && Rd(*sys + PS_RUNNING, &running, 1) && running == 1; }
/* Every update of a mission: alone, hosting or joined; the missile's package; the host says it is here */
static void NetClock(float dt)
{
    const HfApi* hf = HF_API(g_mod); uintptr_t sys;
    if (hf->session != NULL && (g_net.look -= dt) <= 0)
    {
        static const char* const name[3] = {"alone", "hosting: a teammate's missiles are fired here", "joined: the host fires your missiles"};
        HfSession s; memset(&s, 0, sizeof s); g_net.look = 0.25f; hf->session(g_mod, &s);
        LONG role = s.role <= HF_SESSION_JOINER ? (LONG)s.role : (LONG)HF_SESSION_SOLO;
        if (role != g_netRole) { InterlockedExchange(&g_netRole, role); g_net.hostAt = 0; g_askN = 0; NET_LOG("co-op: %s%s", name[role], role && !g_net.on ? ", but there are no messages between machines: a joined player cannot fire" : ""); }
    }
    if (!NetTogether()) return;
    if (g_net.package != HF_PACKAGE_RESIDENT && g_net.tries < 240 && (g_net.load -= dt) <= 0)
    {
        g_net.load = 0.5f; g_net.tries++; g_net.package = hf->load_package(g_mod, MS_MISSILE_PACKAGE); if (g_net.package == 0) g_net.tries = 240;
        if (g_net.package != HF_PACKAGE_LOADING) NET_LOG("co-op: the missile's package is %s", g_net.package ? "in" : "refused: teammates' missiles cannot be shown or fired here");
    }
    if (NetHost() && (g_net.here -= dt) <= 0)
    {
        MsMsg m; MsgNew(&m, MS_MSG_HERE); g_net.here = 2.0f; m.flags = g_missile && g_net.package == HF_PACKAGE_RESIDENT && PoolRunning(&sys) ? MS_F_ON : 0;
        static int was = -1; if ((int)m.flags != was) { was = m.flags; NET_LOG("co-op: teammates are told this machine %s", was ? "can fire for them" : "cannot fire for them yet"); }
        NetSend(HF_TO_ALL, &m);
    }
}

/* ---- the shots themselves ---- */
/* 1: a ghost cannot hurt: it and both its blasts use our own damage row, and that row is all zeros. Read before every ghost. */
static int Harmless(void)
{
    static const HfDamageInfo none; HfDamageInfo row; const HfApi* hf = HF_API(g_mod);
    if (!g_ghost || !g_ghostBoom || !g_ghostDamage || g_ghost == g_missile) return 0;
    const HfProjectileSettings* p = (const HfProjectileSettings*)hf->projectile_row(g_ghost); const HfExplosionSettings* e = (const HfExplosionSettings*)hf->explosion_row(g_ghostBoom);
    const HfDamageInfo* d = (const HfDamageInfo*)hf->damage_row(g_ghostDamage);
    if (d == NULL || d->id != g_ghostDamage) return 0;
    row = *d; row.id = 0; memset(row.armor_penetration, 0, sizeof row.armor_penetration);      /* 1.1.3: penetration picks the hit marker; times 0 damage it is 0 */
    return p && p->type == g_ghost && p->damage == g_ghostDamage && p->impact_explosion == g_ghostBoom && (p->expiry_explosion == 0 || p->expiry_explosion == g_ghostBoom) && e && e->damage == g_ghostDamage &&
        e->shrapnel_count == 0 && memcmp(&row, &none, sizeof row) == 0;
}
/* The game's own FireProjectile, as the loader's spawn_projectile calls it, but in the shooter's name. It sends nothing. */
static int FireAs(uint32_t type, const float at[3], const float up[3], uint32_t shooter)
{
    uintptr_t sys; float d[3], l = Len3(up); HfFn_FireProjectile fire = hf_fn_FireProjectile(g_mod);
    if (!(l > 0.5f) || !Finite(at, 3) || type == 0 || g_net.package != HF_PACKAGE_RESIDENT || shooter == 0 || shooter == 0xFFFFFFFFu || fire == NULL || !PoolRunning(&sys)) return 0;
    for (int k = 0; k < 3; k++) d[k] = up[k] / l;
    fire((void*)sys, type, at, d, shooter, 0, 0);
    return 1;
}
static int GhostFire(const float at[3], const float up[3], uint32_t shooter) { return Harmless() && FireAs(g_ghost, at, up, shooter); }
/* the host, for a teammate: the real one. HF_ACT_..., 0 refused */
static int RealFire(const float at[3], const float up[3], uint32_t shooter)
{
    const HfApi* hf = HF_API(g_mod); const HfProjectileSettings* p = g_missile ? (const HfProjectileSettings*)hf->projectile_row(g_missile) : NULL;
    if (!NetHost() || p == NULL || p->type != g_missile || p->damage != g_dmgHit || p->impact_explosion != g_boom) return 0;
    if (g_friendOwns) return FireAs(g_missile, at, up, shooter) ? HF_ACT_DONE : 0;
    float high[3]; for (int k = 0; k < 3; k++) high[k] = at[k] + 0.8f * up[k];              /* the host's own shot could meet the wearer's body: it starts over their head */
    return hf->spawn_projectile(g_mod, g_missile, high, up);
}
/* any thread: damage dealt here by a teammate's Helldiver itself (their guns and grenades are dealers of their own): our missiles in their name */
static void NetOnDamage(HfMod* mod, const HfDamageEvent* e, void* user)
{
    (void)mod; (void)user;
    if (e == NULL || g_netRole != (LONG)HF_SESSION_HOST || (e->kind != 0u && e->kind != 4u) || e->owner != e->dealer || e->owner == 0 || e->owner >= MS_NO_NET || e->amount <= 0) return;
    for (int i = 0; i < MS_SEATS; i++) if ((uint32_t)g_mateNets[i] == e->owner)
    { InterlockedExchange(&g_friendAmount, (LONG)e->amount); InterlockedExchange64(&g_friendCredit, (LONG64)e->creditor); InterlockedIncrement(&g_friendHits); return; }
}
/* a teammate's real missile ended here: near 1 when it ended on its living enemy */
static void FriendEnded(int near_) { if (!g_friendOwns || g_friendDue || !near_) return; g_friendNear = near_; g_friendDue = GetTickCount64() + 700u; }
static void FriendCheck(void)
{
    static LONG said; LONG hits = g_friendHits;
    if (hits > 0 && said == 0) { said = hits; NET_LOG("co-op: a missile fired in a teammate's name HURTS: %ld damage, credited to %s", (long)g_friendAmount, MateOf((uint64_t)g_friendCredit) ? "that teammate" : g_friendCredit ? "another player" : "nobody"); }
    if (!g_friendDue || GetTickCount64() < g_friendDue) return;
    g_friendDue = 0;
    if (hits > 0) { g_friendDuds = 0; return; }
    if (++g_friendDuds >= 2) { g_friendOwns = 0; NET_LOG("co-op: %d missiles in a teammate's name ended on their enemy and hurt nothing: from now on they are fired in the host's name", g_friendDuds); }
}
static void NetForget(void)
{
    memset(g_mates, 0, sizeof g_mates); g_noteN = g_askN = 0; g_net.hostAt = 0; g_net.hostFires = 0; g_net.liveWas = 0; g_net.saidRounds = -1; g_net.look = g_net.here = g_net.live = 0; g_net.state = 1.0f; g_friendDue = 0;
    for (int i = 0; i < MS_SEATS; i++) InterlockedExchange(&g_mateNets[i], 0);
}
#endif
