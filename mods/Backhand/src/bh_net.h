/* B/MLS-6 Backhand: co-op, the wire. Included by bh_fire.h. HellForge's mod channel (send / HF_ON_MESSAGE): the same mod on the other machines
 * of the lobby.
 *
 *   A rocket that hurts exists once: on the host's machine, fired by the loader's own spawn_projectile. Everybody else sees a ghost of it: our
 *   own second rocket type, whose damage row is all zeros but for its penetration, so a ghost cannot hurt anything whatever the game does with it.
 *     you host        your rocket is real; the others are told and fire a ghost
 *     you joined      you are told nothing happens without the host: you send the shot, see your ghost at once, and the host fires the real one
 *   Shots name a place relative to the shooter's own feet, because a Helldiver never stands in quite the same spot on two machines.
 * Everything here runs on the game thread. bh_mates.h does what the messages ask. */
#ifndef BH_NET_H
#define BH_NET_H
#define BH_NET_MAGIC 0x31334B42u            /* "BK31": another layout gets another number */
#define BH_NO_NET 0x7FFFu
static float bhLen(const float v[3]);       /* bh_fire.h */
enum { BH_MSG_STATE = 1, BH_MSG_SHOT = 2, BH_MSG_HERE = 3 };                 /* how your Backhand stands; a rocket left a tube; the host is here */
typedef struct { uint32_t magic; uint8_t kind, tube, out, fill; uint16_t rounds, target; float at[3], dir[3]; } BhMsg;      /* rounds: after this shot; 0xFFFF: not known; target: a network id */
_Static_assert(sizeof(BhMsg) == 36, "the same on every machine");
typedef struct { uint64_t from; ULONGLONG when; BhMsg m; } BhNote;
#define BH_NOTES 64
static BhNote g_bhNotes[BH_NOTES]; static int g_bhNoteAt, g_bhNoteN;
static struct { int on, package, tries, lines; uint32_t role; float look, here, load, state; ULONGLONG hostAt; BhMsg said; long sent, got, dropped; } g_net;
static uint32_t g_bhGhost, g_bhGhostBoom, g_bhGhostDamage;                   /* the harmless rocket, its blast and the damage row of both */
#define NET_LOG(...) do { if (g_net.lines < 120) { g_net.lines++; HF_API(g_bh.mod)->log(g_bh.mod, __VA_ARGS__); } } while (0)

static void BhOnMessage(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)event; BhMsg m; (void)mod; (void)user;
    if (e == NULL || event->kind != HF_ON_MESSAGE || e->bytes != sizeof m) return;
    memcpy(&m, e->data, sizeof m);
    if (m.magic != BH_NET_MAGIC || m.kind < BH_MSG_STATE || m.kind > BH_MSG_HERE || !BhFinite(m.at, 3) || !BhFinite(m.dir, 3) || g_bhNoteN >= BH_NOTES) { g_net.dropped++; return; }
    BhNote* n = &g_bhNotes[(g_bhNoteAt + g_bhNoteN++) % BH_NOTES]; n->from = e->from; n->when = GetTickCount64(); n->m = m; g_net.got++;
}
static void BhNetForget(void) { g_bhNoteN = 0; g_net.hostAt = 0; g_net.look = g_net.here = g_net.state = 0; memset(&g_net.said, 0, sizeof g_net.said); }
static int BhJoined(void) { return g_net.on && g_net.role == HF_SESSION_JOINER; }
static int BhTogether(void) { return g_net.on && g_net.role != HF_SESSION_SOLO; }
/* 1: the host's Backhand has been heard from lately; without it nobody would fire your rockets */
static int BhHostHere(void) { return g_net.hostAt != 0 && GetTickCount64() - g_net.hostAt < 7000; }
static int BhNetSend(HfMod* mod, BhMsg* m) { m->magic = BH_NET_MAGIC; int ok = HF_API(mod)->send(mod, HF_TO_ALL, m, sizeof *m) == 0; g_net.sent += ok; return ok; }
/* An entity's network id, the same on every machine (its record's +0x10), or BH_NO_NET */
static uint16_t BhNetOf(uint32_t entity)
{
    uint32_t check = 0, net = BH_NO_NET; uintptr_t d = entity && entity != 0xFFFFFFFFu ? (uintptr_t)g_bh.desc(entity) : 0;
    return d && BhRd(d + 8u, &check, 4) && check == entity && BhRd(d + 0x10u, &net, 4) && net < BH_NO_NET ? (uint16_t)net : BH_NO_NET;
}
/* Every update of a mission: solo, hosting or joined; the host says it is here; the rocket's package is loaded before the first shot needs it. */
static void BhNetClock(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod);
    if (!g_net.on) return;
    if (!(dt > 0 && dt < 1.0f)) dt = 0;
    if ((g_net.look -= dt) <= 0)
    {
        static const char* const name[3] = {"alone", "hosting", "joined: the host fires your rockets"}; HfSession s; memset(&s, 0, sizeof s); hf->session(mod, &s); g_net.look = 0.25f;
        uint32_t role = s.role <= HF_SESSION_JOINER ? s.role : HF_SESSION_SOLO;
        if (role != g_net.role) { g_net.role = role; g_net.hostAt = 0; NET_LOG("co-op: %s", name[role]); }
    }
    if (!BhTogether()) return;
    if (g_net.package != HF_PACKAGE_RESIDENT && g_net.tries < 240 && (g_net.load -= dt) <= 0)
    { g_net.load = 0.5f; g_net.tries++; g_net.package = hf->load_package(mod, BH_ROCKET_PACKAGE); if (g_net.package == 0) g_net.tries = 240; if (g_net.package != HF_PACKAGE_LOADING) NET_LOG("co-op: the rocket's package is %s", g_net.package ? "in" : "refused: teammates' rockets stay unseen"); }
    if (g_net.role == HF_SESSION_HOST && (g_net.here -= dt) <= 0) { BhMsg m; memset(&m, 0, sizeof m); m.kind = BH_MSG_HERE; m.target = BH_NO_NET; g_net.here = 2.0f; BhNetSend(mod, &m); }
}
/* Tells the others how your Backhand stands: at once when it changes, else once a second. */
static void BhNetState(HfMod* mod, uint32_t pack, int out, int fill, uint32_t target, int rounds, float dt)
{
    BhMsg m;
    if (!BhTogether() || pack == 0) { g_net.state = 0; return; }
    g_net.state += dt > 0 && dt < 1.0f ? dt : 0;
    if (g_net.state < 0.2f) return;
    memset(&m, 0, sizeof m); m.magic = BH_NET_MAGIC; m.kind = BH_MSG_STATE; m.out = out != 0; m.fill = fill != 0; m.target = target ? BhNetOf(target) : BH_NO_NET; m.rounds = rounds < 0 ? 0xFFFFu : (uint16_t)rounds;
    if (g_net.state < 1.0f && m.out == g_net.said.out && m.fill == g_net.said.fill && m.target == g_net.said.target) return;
    if (BhNetSend(mod, &m)) g_net.said = m;
    g_net.state = 0;
}
/* A Helldiver's feet, or 0 */
static int BhFeet(uint32_t avatar, float at[3]) { ApXf root; if (avatar == 0 || !BhNodeWorld(BhUnitOf(BhRefOf(avatar)), 0, &root)) return 0; memcpy(at, root.t, 12); return 1; }
/* Tells the others that a rocket left your tube k. 1: told. */
static int BhNetShot(HfMod* mod, int k, const float at[3], const float dir[3], uint32_t me, uint32_t target, int left)
{
    BhMsg m; float feet[3];
    if (!BhFeet(me, feet)) return 0;
    memset(&m, 0, sizeof m); m.kind = BH_MSG_SHOT; m.tube = (uint8_t)k; m.target = BhNetOf(target); m.rounds = left < 0 ? 0xFFFFu : (uint16_t)left;
    for (int j = 0; j < 3; j++) { m.at[j] = at[j] - feet[j]; m.dir[j] = dir[j]; }
    return BhNetSend(mod, &m);
}
/* 1: a ghost cannot hurt anything: its rocket and both its blasts (where it hits, when its time is up) use our damage row, and that row is all
 * zeros but for its penetration (which picks the hit marker; penetration times 0 damage is 0). Read again before every ghost. */
static int BhHarmless(HfMod* mod)
{
    static const HfDamageInfo none; HfDamageInfo row; const HfApi* hf = HF_API(mod);
    if (!g_bhGhost || !g_bhGhostBoom || !g_bhGhostDamage) return 0;
    const HfProjectileSettings* p = (const HfProjectileSettings*)hf->projectile_row(g_bhGhost); const HfExplosionSettings* e = (const HfExplosionSettings*)hf->explosion_row(g_bhGhostBoom); const HfDamageInfo* d = (const HfDamageInfo*)hf->damage_row(g_bhGhostDamage);
    if (d == NULL || d->id != g_bhGhostDamage) return 0;
    row = *d; row.id = 0; memset(row.armor_penetration, 0, sizeof row.armor_penetration);
    return p && p->type == g_bhGhost && p->damage == g_bhGhostDamage && p->impact_explosion == g_bhGhostBoom && (p->expiry_explosion == 0 || p->expiry_explosion == g_bhGhostBoom) && e && e->damage == g_bhGhostDamage && e->shrapnel_count == 0 &&
        memcmp(&row, &none, sizeof row) == 0;
}
/* Fires a ghost: the game's own function, as the loader's spawn_projectile calls it, with the shooter's Helldiver so that it never meets its own
 * body. It sends nothing. Only our zero-damage type is ever given to it. 1: it flies. */
static int BhGhostFire(HfMod* mod, const float at[3], const float dir[3], uint32_t shooter)
{
    uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(mod); uint8_t running = 0; float d[3], l = bhLen(dir); HfFn_FireProjectile fire = hf_fn_FireProjectile(mod);
    if (!(l > 0.5f) || !BhHarmless(mod) || g_net.package != HF_PACKAGE_RESIDENT || shooter == 0 || fire == NULL || !sys || !BhRd(sys + 0x28u, &running, 1) || running != 1) return 0;
    for (int j = 0; j < 3; j++) d[j] = dir[j] / l;
    fire((void*)sys, g_bhGhost, at, d, shooter, 0, 0);
    return 1;
}
#endif
