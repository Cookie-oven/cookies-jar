/* B/AR-23 Backtalk: co-op, the wire. Included by bt_fire.h. HellForge's mod channel (send / HF_ON_MESSAGE): the same mod on the other machines
 * of the lobby. The Backhand's bh_net.h (played there as host and client), for bullets.
 *
 *   A round that hurts exists once: on the host's machine, fired by the loader's own spawn_projectile. Everybody else sees a ghost of it: our
 *   own second round, whose damage row is all zeros but for its penetration, so a ghost cannot hurt anything whatever the game does with it.
 *     you host        your round is real; the others are told and fire a ghost
 *     you joined      you send the shot, see your ghost at once, and the host fires the real one
 *   Shots name a place relative to the shooter's own feet, because a Helldiver never stands in quite the same spot on two machines.
 * At most 12 shots, 5 states and half a "here" a second: far under the loader's 64. Alone: nothing is sent and nothing below does anything.
 * Everything here runs on the game thread. bt_mates.h does what the messages ask. */
#ifndef BT_NET_H
#define BT_NET_H
#define BT_NET_MAGIC 0x31344B42u            /* "BK41": another layout gets another number */
#define BT_NO_NET 0x7FFFu
#define BT_SEATS 3                          /* the other players */
enum { BT_MSG_STATE = 1, BT_MSG_SHOT = 2, BT_MSG_HERE = 3 };                 /* how your Backtalk stands; a round left the barrel; the host is here */
typedef struct { uint32_t magic; uint8_t kind, out; uint16_t rounds, target, spare; float at[3], dir[3]; } BtMsg;      /* rounds: after this shot; 0xFFFF: not known; target: a network id */
_Static_assert(sizeof(BtMsg) == 36, "the same on every machine");
typedef struct { uint64_t from; ULONGLONG when; BtMsg m; } BtNote;
#define BT_NOTES 64
static BtNote g_btNotes[BT_NOTES]; static int g_btNoteAt, g_btNoteN;
static struct { int on, package, tries, lines, refusals; uint32_t role; float look, here, load, state, sum; ULONGLONG hostAt; BtMsg said; long sent, unsent, got, dropped, real, ghosts, summed; } g_net;
static uint32_t g_btGhost, g_btGhostDamage; /* the harmless round and its damage row */
static uint32_t g_btMe;                     /* your Helldiver, kept while it does not read for a moment */
#define NET_LOG(...) do { if (g_net.lines < 200) { g_net.lines++; HF_API(g_bt.mod)->log(g_bt.mod, __VA_ARGS__); } } while (0)
/* A message that is not acted on: counted, and the first ones say why */
static void BtNetDrop(uint64_t from, const char* why)
{
    g_net.dropped++;
    if (g_net.refusals < 40 && g_bt.mod) { g_net.refusals++; HF_API(g_bt.mod)->log(g_bt.mod, "co-op: refused a message from %llx: %s", (unsigned long long)from, why); }
}
static float btLen3(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

static void BtOnMessage(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)event; BtMsg m; (void)mod; (void)user;
    if (e == NULL || event->kind != HF_ON_MESSAGE) return;
    if (e->bytes != sizeof m) { BtNetDrop(e->from, "another size"); return; }
    memcpy(&m, e->data, sizeof m);
    if (m.magic != BT_NET_MAGIC || m.kind < BT_MSG_STATE || m.kind > BT_MSG_HERE) { BtNetDrop(e->from, "not this version's"); return; }
    if (!BtFinite(m.at, 3) || !BtFinite(m.dir, 3) || (m.rounds > BT_FULL && m.rounds != 0xFFFFu)) { BtNetDrop(e->from, "numbers out of range"); return; }
    if (g_btNoteN >= BT_NOTES) { BtNetDrop(e->from, "too many at once"); return; }
    BtNote* n = &g_btNotes[(g_btNoteAt + g_btNoteN++) % BT_NOTES]; n->from = e->from; n->when = GetTickCount64(); n->m = m; g_net.got++;
}
static void BtNetForget(void) { g_btNoteN = 0; g_net.hostAt = 0; g_net.look = g_net.here = g_net.state = 0; memset(&g_net.said, 0, sizeof g_net.said); }
static int BtJoined(void) { return g_net.on && g_net.role == HF_SESSION_JOINER; }
static int BtTogether(void) { return g_net.on && g_net.role != HF_SESSION_SOLO; }
/* 1: the host's Backtalk has been heard from lately; without it nobody would fire your rounds */
static int BtHostHere(void) { return g_net.hostAt != 0 && GetTickCount64() - g_net.hostAt < 7000; }
static int BtNetSend(HfMod* mod, BtMsg* m)
{
    m->magic = BT_NET_MAGIC;
    int ok = HF_API(mod)->send(mod, HF_TO_ALL, m, sizeof *m) == 0;
    if (ok) g_net.sent++; else if (g_net.unsent++ < 5) NET_LOG("co-op: the loader did not send a message (%s)", HF_API(mod)->last_log(mod));
    return ok;
}
/* An entity's network id, the same on every machine (its record's +0x10), or BT_NO_NET */
static uint16_t BtNetOf(uint32_t entity)
{
    uint32_t check = 0, net = BT_NO_NET; uintptr_t d = entity && entity != 0xFFFFFFFFu ? (uintptr_t)g_bt.desc(entity) : 0;
    return d && BtRd(d + 8u, &check, 4) && check == entity && BtRd(d + 0x10u, &net, 4) && net < BT_NO_NET ? (uint16_t)net : BT_NO_NET;
}
/* Every update of a mission: solo, hosting or joined; the host says it is here; the round's package is loaded before the first ghost needs it. */
static void BtNetClock(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod);
    if (!g_net.on) return;
    if (!(dt > 0 && dt < 1.0f)) dt = 0;
    if ((g_net.look -= dt) <= 0)
    {
        static const char* const name[3] = {"alone", "hosting", "joined: the host fires your rounds"}; HfSession s; memset(&s, 0, sizeof s); hf->session(mod, &s); g_net.look = 0.25f;
        uint32_t role = s.role <= HF_SESSION_JOINER ? s.role : HF_SESSION_SOLO;
        if (role != g_net.role) { g_net.role = role; g_net.hostAt = 0; NET_LOG("co-op: %s", name[role]); }
    }
    if (!BtTogether()) return;
    if (g_net.package != HF_PACKAGE_RESIDENT && g_net.tries < 240 && (g_net.load -= dt) <= 0)
    { g_net.load = 0.5f; g_net.tries++; g_net.package = hf->load_package(mod, AR23_PACKAGE); if (g_net.package == 0) g_net.tries = 240; if (g_net.package != HF_PACKAGE_LOADING) NET_LOG("co-op: the round's package is %s", g_net.package ? "in" : "refused: teammates' rounds stay unseen"); }
    if (g_net.role == HF_SESSION_HOST && (g_net.here -= dt) <= 0) { BtMsg m; memset(&m, 0, sizeof m); m.kind = BT_MSG_HERE; m.target = BT_NO_NET; g_net.here = 2.0f; BtNetSend(mod, &m); }
    if ((g_net.sum += dt) > 30.0f)          /* what went over the wire, while there is something new to say */
    {
        long all = g_net.real + g_net.ghosts + g_net.dropped; g_net.sum = 0;
        if (all != g_net.summed) { g_net.summed = all; NET_LOG("co-op: so far %ld messages sent (%ld not), %ld received, %ld refused; %ld teammates' rounds fired here, %ld ghosts shown", g_net.sent, g_net.unsent, g_net.got, g_net.dropped, g_net.real, g_net.ghosts); }
    }
}
/* Tells the others how your Backtalk stands: soon when it changes, else once a second. */
static void BtNetState(HfMod* mod, uint32_t pack, int out, uint32_t target, int rounds, float dt)
{
    static int lines; BtMsg m;
    if (!BtTogether() || pack == 0) { g_net.state = 0; return; }
    g_net.state += dt > 0 && dt < 1.0f ? dt : 0;
    if (g_net.state < 0.2f) return;
    memset(&m, 0, sizeof m); m.magic = BT_NET_MAGIC; m.kind = BT_MSG_STATE; m.out = out != 0; m.target = target ? BtNetOf(target) : BT_NO_NET; m.rounds = rounds < 0 ? 0xFFFFu : (uint16_t)rounds;
    if (g_net.state < 1.0f && m.out == g_net.said.out && m.target == g_net.said.target) return;
    if (BtNetSend(mod, &m)) { if ((g_net.said.kind == 0 || m.out != g_net.said.out) && lines++ < 40) NET_LOG("co-op: told the others: %s, %d rounds", out ? "out" : "folded", rounds); g_net.said = m; }
    g_net.state = 0;
}
/* A Helldiver's feet, or 0 */
static int BtFeet(uint32_t avatar, float at[3]) { ApXf root; if (avatar == 0 || !BtNodeWorld(BtRefOf(avatar), 0, &root)) return 0; memcpy(at, root.t, 12); return 1; }
/* Tells the others that a round left your barrel. 1: told. */
static int BtNetShot(HfMod* mod, const float at[3], const float dir[3], uint32_t me, uint32_t target, int left)
{
    static int lines; BtMsg m; float feet[3];
    if (!BtFeet(me, feet)) return 0;
    memset(&m, 0, sizeof m); m.kind = BT_MSG_SHOT; m.out = 1; m.target = BtNetOf(target); m.rounds = left < 0 ? 0xFFFFu : (uint16_t)left;
    for (int j = 0; j < 3; j++) { m.at[j] = at[j] - feet[j]; m.dir[j] = dir[j]; }
    if (!BtNetSend(mod, &m)) return 0;
    if (lines++ < 8 || lines % 50 == 0) NET_LOG("co-op: sent shot %d at %08x (network %u), %d left", lines, target, m.target, left);
    return 1;
}
/* 1: a ghost cannot hurt anything: its round uses our damage row, has no blast, and that row is all zeros but for its penetration (which picks the
 * hit marker; with 0 damage the game stops before anything is dealt). Read again before every ghost. */
static int BtHarmless(HfMod* mod)
{
    static const HfDamageInfo none; HfDamageInfo row; const HfApi* hf = HF_API(mod);
    if (!g_btGhost || !g_btGhostDamage) return 0;
    const HfProjectileSettings* p = (const HfProjectileSettings*)hf->projectile_row(g_btGhost); const HfDamageInfo* d = (const HfDamageInfo*)hf->damage_row(g_btGhostDamage);
    if (!p || !d || p->type != g_btGhost || p->damage != g_btGhostDamage || p->impact_explosion != 0 || p->expiry_explosion != 0 || d->id != g_btGhostDamage) return 0;
    row = *d; row.id = 0; memset(row.armor_penetration, 0, sizeof row.armor_penetration);
    return memcmp(&row, &none, sizeof row) == 0;
}
/* Fires a ghost: the game's own function, as the loader's spawn_projectile calls it, with the shooter's Helldiver so that it never meets its own
 * body. It sends nothing. Only our zero-damage type is ever given to it. 1: it flies. */
static int BtGhostFire(HfMod* mod, const float at[3], const float dir[3], uint32_t shooter)
{
    uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(mod); uint8_t running = 0; float d[3], l = btLen3(dir); HfFn_FireProjectile fire = hf_fn_FireProjectile(mod);
    if (!(l > 0.5f) || !BtHarmless(mod) || g_net.package != HF_PACKAGE_RESIDENT || shooter == 0 || fire == NULL || !sys || !BtRd(sys + 0x28u, &running, 1) || running != 1) return 0;
    for (int j = 0; j < 3; j++) d[j] = dir[j] / l;
    fire((void*)sys, g_btGhost, at, d, shooter, 0, 0);
    if (g_net.ghosts++ == 0) NET_LOG("co-op: the first ghost round flies");
    return 1;
}
/* In co-op the round of a joined player is fired in the host's name, so the game no longer keeps it off the shooter's own body: we do. Each
 * machine applies the hits on its own Helldiver. */
static struct { uint32_t who; float at[3]; ULONGLONG when; } g_btOwn[1 + BT_SEATS];     /* the last round of each: 0 yours */
static void BtOwnRound(int seat, uint32_t who, const float at[3]) { g_btOwn[seat].who = who; memcpy(g_btOwn[seat].at, at, 12); g_btOwn[seat].when = GetTickCount64(); }
static void BtOnHurt(HfMod* mod, HfDamagePreEvent* e, void* user)
{
    static int lines; ULONGLONG now; (void)user;
    if (!BtTogether() || e == NULL || e->damage.target == 0 || e->damage.kind != 0 || (e->damage.amount != BT_DAMAGE && e->damage.amount != BT_DURABLE)) return;
    now = GetTickCount64();
    for (int i = 0; i <= BT_SEATS; i++)
        if (g_btOwn[i].who == e->damage.target && now - g_btOwn[i].when < 700 && ApDist(g_btOwn[i].at, e->damage.position) < 3.0f)
        { e->cancel = 1; if (lines++ < 20) HF_API(mod)->log(mod, "safety: a Backtalk's round spares its own wearer"); return; }
}
#endif
