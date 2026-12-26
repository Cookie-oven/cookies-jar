/* PLAS-3 Cerberus 0.7.5: co-op, the lock told to the others (first co-op play 2026-12-26, the user: "cerberus overheat explosion doesnt show
 * as me being the host , client wearing it , doesnt show if roles are reversed").
 * Burst, steam and explosion sound are our own, made on each machine for itself. Until 0.7.4 another player's lock was guessed from their
 * pack's count dropping to nothing at once; in that play the host never saw it happen. Now the wearer's mod says so, through HellForge's
 * channel between the same mod on the lobby's machines (send / HF_ON_MESSAGE; Backhand's way): LOCK as the gun locks, COOL as it opens.
 *   told      once each (asked again a few times if refused), never when playing alone
 *   heard     only speaks for the player who sent it, and only draws (0.8.0: on the host it also sets off cerb_mate.h). Checked: its
 *             size, layout and kind, no second LOCK sooner than a gun can be hot again, and (cerb_fumes.h) a Helldiver here with a Cerberus
 *   FUSE      (0.8.0) 25 hits have set off a fusion blast: which enemy, and where. Checked here: size, a place that is one; the rest is cerb_mate.h's
 * A LOCK ends by itself after CERB_LOCK_SECONDS, should the COOL never come. Game thread only (the loader's listeners run on it). */
#ifndef CERB_NET_H
#define CERB_NET_H
#define CN_MAGIC 0x31334343u                    /* "CC31": another layout gets another number */
#define CN_GAP 5.0                              /* seconds between two LOCKs of one player: a cold gun needs 9 to lock */
#define CN_MATES 4
enum { CN_LOCK = 1, CN_COOL = 2, CN_FUSE = 3 };
typedef struct { uint32_t magic; uint16_t kind, lock; } CnMsg;      /* lock: the sender's how-manieth, for the logs */
typedef struct { uint32_t magic; uint16_t kind, lock; uint32_t enemy; float at[3]; } CnFuse;      /* enemy: its network id (0x7FFF: none) */
_Static_assert(sizeof(CnMsg) == 8 && sizeof(CnFuse) == 24, "the same on every machine");
#define CN_FUSES 8
typedef struct { uint64_t peer; uint32_t enemy; float at[3], age; } CnBlast;
typedef struct { uint64_t peer; double at, left; } CnFuser;      /* what a player may still set off, as of then */
typedef struct { uint64_t peer; double at; float left; uint32_t avatar; int missed; float due; int blown; double blast; } CnMate;      /* at: when their last LOCK came; left: of it; due, blown, blast: its nova, on the host (cerb_mate.h) */
static struct { int on, was, told, tries, lines; float wait; double clock; CnMate mate[CN_MATES]; CnBlast in[CN_FUSES], out[CN_FUSES]; int inN, outN; CnFuser fuser[CN_MATES]; } g_cn;
#define CN_LOG(...) do { if (g_cn.lines < 100) { g_cn.lines++; HF_API(mod)->log(mod, __VA_ARGS__); } } while (0)

static int CnPlace(const float at[3]) { for (int k = 0; k < 3; k++) if (!isfinite(at[k]) || fabsf(at[k]) > 100000.0f) return 0; return 1; }
static void CnPut(CnBlast* list, int* n, uint64_t peer, uint32_t enemy, const float at[3])
{
    if (*n >= CN_FUSES || !CnPlace(at)) return;
    CnBlast b = {peer, enemy, {at[0], at[1], at[2]}, 0.0f}; list[(*n)++] = b;
}
static void CnHeard(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfMessageEvent* e = (const HfMessageEvent*)event; CnMsg m; CnMate* k = NULL; (void)user;
    if (e == NULL || event->kind != HF_ON_MESSAGE) return;
    if (e->from != 0 && e->bytes == sizeof(CnFuse))
    {
        CnFuse f; memcpy(&f, e->data, sizeof f);
        if (f.magic != CN_MAGIC || f.kind != CN_FUSE || !CnPlace(f.at) || g_cn.inN >= CN_FUSES) { CN_LOG("co-op: a fusion blast refused (%08x, %u, %d waiting)", f.magic, f.kind, g_cn.inN); return; }
        CnPut(g_cn.in, &g_cn.inN, e->from, f.enemy, f.at); return;
    }
    if (e->from == 0 || e->bytes != sizeof m) { CN_LOG("co-op: a message of %u bytes refused", e->bytes); return; }
    memcpy(&m, e->data, sizeof m);
    if (m.magic != CN_MAGIC || (m.kind != CN_LOCK && m.kind != CN_COOL)) { CN_LOG("co-op: a message of another kind refused (%08x, %u)", m.magic, m.kind); return; }
    for (int i = 0; i < CN_MATES; i++) if (g_cn.mate[i].peer == e->from) k = &g_cn.mate[i];
    if (m.kind == CN_COOL) { if (k) k->left = 0.0f; CN_LOG("co-op: a teammate's Cerberus is cool again (lock %u)", m.lock); return; }
    if (k != NULL && g_cn.clock - k->at < CN_GAP) { CN_LOG("co-op: a teammate's lock %u refused: %.1f s after their last", m.lock, g_cn.clock - k->at); return; }
    for (int i = 0; i < CN_MATES && k == NULL; i++) if (g_cn.mate[i].peer == 0) k = &g_cn.mate[i];
    if (k == NULL) { k = &g_cn.mate[0]; for (int i = 1; i < CN_MATES; i++) if (g_cn.mate[i].at < k->at) k = &g_cn.mate[i]; }      /* players came and went: the one longest silent */
    const int blown = k->peer == e->from && k->blown; const double blast = k->blast;
    memset(k, 0, sizeof *k); k->blown = blown; k->blast = blast; k->due = 1.0f; k->peer = e->from; k->at = g_cn.clock; k->left = CERB_LOCK_SECONDS;
    CN_LOG("co-op: a teammate's Cerberus locked (lock %u)", m.lock);
}
/* That player's Helldiver on this machine, alive, or 0 */
static uint32_t CnAvatar(HfMod* mod, uint64_t peer)
{
    const HfApi* hf = HF_API(mod); uint32_t count = 99; uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod);
    if (!pm || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*) || hf->entity_of_network == NULL || !Rd(mod, pm + 0x84u, &count, 4) || count > 4) return 0;
    for (uint32_t i = 0; i < count; i++)
    {
        uint64_t who = 0; uint32_t state = 0, network = 0x7FFF;
        if (!Rd(mod, pm + 0x2C8u + 0x38u * i, &who, 8) || who != peer) continue;
        if (!Rd(mod, pm + 0x2E0u + 0x38u * i, &state, 4) || state != 3 || !Rd(mod, pm + 0x3A8u + 0x20u * i, &network, 4) || network == 0x7FFF) return 0;
        uint32_t e = hf->entity_of_network(mod, network); return e != 0xFFFFFFFFu ? e : 0;
    }
    return 0;
}
/* Every update, before the steam. locked, locks: your own count's. */
static void CnTick(HfMod* mod, float dt, int locked, uint32_t locks)
{
    const HfApi* hf = HF_API(mod);
    if (!g_cn.on) return;
    if (!(dt > 0.0f)) dt = 0.0f;
    if (dt > 0.5f) dt = 0.5f;
    g_cn.clock += dt;
    for (int i = 0; i < CN_MATES; i++)
    {
        CnMate* k = &g_cn.mate[i];
        if (k->left <= 0.0f) { k->avatar = 0; continue; }
        k->avatar = CnAvatar(mod, k->peer);
        if (k->avatar == 0 && !k->missed++) CN_LOG("co-op: the teammate whose Cerberus locked has no living Helldiver here: nothing to draw on");
    }
    locked = locked != 0;
    if (locked != g_cn.was) { g_cn.was = locked; g_cn.wait = 0.0f; g_cn.tries = locked || g_cn.told ? 5 : 0; }      /* a lock nobody was told of needs no end */
    if (g_cn.tries > 0 && (g_cn.wait -= dt) <= 0.0f)
    {
        HfSession s; memset(&s, 0, sizeof s); hf->session(mod, &s);
        if (s.role != HF_SESSION_HOST && s.role != HF_SESSION_JOINER) { g_cn.tries = g_cn.told = 0; return; }
        CnMsg m = {CN_MAGIC, (uint16_t)(locked ? CN_LOCK : CN_COOL), (uint16_t)locks};
        if (hf->send(mod, HF_TO_ALL, &m, sizeof m) == 0) { g_cn.tries = 0; g_cn.told = locked; CN_LOG("co-op: %s told to the others (you %s)", locked ? "your lock" : "your cool gun", s.role == HF_SESSION_HOST ? "host" : "joined"); }
        else if (--g_cn.tries > 0) g_cn.wait = 0.1f;
        else { g_cn.told = 0; CN_LOG("co-op: %s could not be told to the others: %s", locked ? "your lock" : "your cool gun", hf->last_log(mod)); }
    }
}
static void CnAfter(float dt)      /* after the steam: a LOCK is drawn at least once, however long the update was */
{
    if (!(dt > 0.0f)) return;
    for (int i = 0; i < CN_MATES; i++) if (g_cn.mate[i].left > 0.0f) g_cn.mate[i].left -= dt < 0.5f ? dt : 0.5f;
}
static int CnLocked(uint32_t avatar)
{
    for (int i = 0; i < CN_MATES; i++) if (avatar != 0 && g_cn.mate[i].avatar == avatar && g_cn.mate[i].left > 0.0f) return 1;
    return 0;
}
static void CnForget(void) { memset(g_cn.mate, 0, sizeof g_cn.mate); memset(g_cn.fuser, 0, sizeof g_cn.fuser); g_cn.inN = g_cn.outN = 0; }      /* the mission is over; what we told stays: its COOL follows */
static void CnStart(HfMod* mod)      /* at start-up */
{
    const HfApi* hf = HF_API(mod);
    g_cn.on = hf->size >= offsetof(HfApi, send) + sizeof(void*) && hf->send != NULL && hf->session != NULL && hf->subscribe(mod, HF_ON_MESSAGE, CnHeard, NULL, 0) == 1;
    hf->log(mod, "co-op: %s", g_cn.on ? "locks are told to the other players' Cerberus" : "no messages between machines: teammates' overheats stay unseen");
}
#endif
