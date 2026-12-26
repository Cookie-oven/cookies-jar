/* PLAS-60 Throughline 0.1.37: co-op, the wire (Backhand's way, played 12-26). HellForge's mod channel (send / HF_ON_MESSAGE): the same mod
 * on the other machines of the lobby. The rules and checks are in tl_coop.h; tl_mates.h does what the messages ask. Nothing is sent and
 * nothing here runs when you play alone. Everything on the game thread (g_net.role is also read by the damage listeners). */
#pragma once
#define TL_AVATAR_RESOURCE 0x4D1C334D294DFA97ull      /* a Helldiver */
#define TL_HOST_S 7000u                               /* the host counts as there this long after its last word (it speaks every 2 s) */
#define TL_FRESH_MS 2500u                             /* a teammate's state counts this long */
typedef struct { uint64_t from; ULONGLONG when; TlMsg m; } TlNote;
#define TL_NOTES 64
static TlNote g_notes[TL_NOTES]; static int g_noteAt, g_noteN;
static struct { int on, packages, lines, hostFires, saidHere; volatile LONG role; float look, here, load, state; ULONGLONG hostAt; TlMsg said; long sent, got, refused; } g_net;
static volatile LONG g_avatarS[TL_SEATS];             /* each player's Helldiver; seat 0: yours, while it holds a Throughline */
#define g_heldAvatar (g_avatarS[0])
static volatile LONG g_hostTook;                      /* 1: the host was given your last shot: it fires what hurts, your centre round is cancelled */
#define NET_LOG(...) do { if (g_net.lines < 500) { g_net.lines++; HF_API(g_mod)->log(g_mod, __VA_ARGS__); } } while (0)

static int NetJoined(void) { return g_net.role == (LONG)HF_SESSION_JOINER; }
static int NetHost(void) { return g_net.role == (LONG)HF_SESSION_HOST; }
static int NetTogether(void) { return g_net.role != (LONG)HF_SESSION_SOLO; }
/* 1: the host has this mod, was heard lately and can fire for you (its own Helldiver is alive: the rounds leave in its name) */
static int NetHostFires(void) { return NetJoined() && g_net.hostFires && g_net.hostAt != 0 && GetTickCount64() - g_net.hostAt < TL_HOST_S; }
static const char* NetKind(int k) { return k == TL_MSG_STATE ? "STATE" : k == TL_MSG_SHOT ? "SHOT" : k == TL_MSG_HERE ? "HERE" : "?"; }

static void NetOnMessage(HfMod* mod, const HfEventInfo* event, void* user)
{
    static const char* const why[8] = {"", "wrong size", "another version of the mod", "unknown kind", "a field out of range", "not a number", "a time out of range", "a shot from an impossible place"};
    const HfMessageEvent* e = (const HfMessageEvent*)event; TlMsg m; (void)mod; (void)user;
    if (e == NULL || event->kind != HF_ON_MESSAGE || !g_net.on) return;
    int bad = tl_msg_bad(e->data, e->bytes, &m);
    if (bad || g_noteN >= TL_NOTES) { static int n; g_net.refused++; if (n++ < 60) NET_LOG("co-op: a message of %u bytes REFUSED: %s", e->bytes, bad ? why[bad] : "too many at once"); return; }
    TlNote* n = &g_notes[(g_noteAt + g_noteN++) % TL_NOTES]; n->from = e->from; n->when = GetTickCount64(); n->m = m; g_net.got++;
}
static int NetSend(HfMod* mod, TlMsg* m)
{
    m->magic = TL_NET_MAGIC;
    int r = HF_API(mod)->send(mod, HF_TO_ALL, m, sizeof *m); g_net.sent += r == 0;
    static int fails; if (r != 0 && fails++ < 20) NET_LOG("co-op: %s was not sent (answer %d)", NetKind(m->kind), r);
    return r == 0;
}
/* an entity's record, checked: its network id (the same on every machine) and unit. NOT its +0x14 bit 0: that says THIS machine is in charge
 * of it, which is never so for a teammate's things */
static uintptr_t NetRecord(HfMod* mod, uint32_t entity)
{
    uint32_t back = 0; uintptr_t d = entity != 0 && entity != 0xFFFFFFFFu && g_ndDesc != NULL ? (uintptr_t)g_ndDesc(entity) : 0;
    return d && Rd(mod, d + 8u, &back, 4) && back == entity ? d : 0;
}
static uint16_t NetIdOf(HfMod* mod, uint32_t entity) { uint32_t n = TL_NO_NET; uintptr_t d = NetRecord(mod, entity); return d && Rd(mod, d + 0x10u, &n, 4) && n < TL_NO_NET ? (uint16_t)n : (uint16_t)TL_NO_NET; }
static uint32_t NetUnitRef(HfMod* mod, uint32_t entity) { uint32_t r = 0; uintptr_t d = NetRecord(mod, entity); return d && Rd(mod, d + 0xCu, &r, 4) && r != 0xFFFFFFFFu ? r : 0; }
static uint64_t NetResource(HfMod* mod, uint32_t entity) { uint64_t r = 0; uintptr_t d = NetRecord(mod, entity); return d && Rd(mod, d, &r, 8) ? r : 0; }

/* the i-th player's Helldiver while it is alive, or 0 (Backhand's HelldiverAt) */
static uint32_t NetHelldiver(HfMod* mod, uintptr_t pm, uint32_t i)
{
    uint32_t life = 2, net = TL_NO_NET;
    if (!Rd(mod, pm + 0x2E0u + 0x38u * i, &life, 4) || life == 2 || !Rd(mod, pm + 0x3A8u + 0x20u * i, &net, 4) || net >= TL_NO_NET) return 0;
    uint32_t e = HF_API(mod)->entity_of_network(mod, net);
    return NetResource(mod, e) == TL_AVATAR_RESOURCE ? e : 0;
}
/* the players of this lobby: count, and which peer is this machine; 0: not readable */
static uintptr_t NetPlayers(HfMod* mod, uint32_t* count, uint64_t* local)
{
    uintptr_t pm = (uintptr_t)hf_global_PlayerManager(mod), user = (uintptr_t)hf_global_LocalUser(mod); *count = 0; *local = 0;
    return pm && user && Rd(mod, user + 0xB398u, local, 8) && *local != 0 && Rd(mod, pm + 0x84u, count, 4) && *count <= 4 ? pm : 0;
}
static uint32_t NetMe(HfMod* mod)
{
    uint32_t n; uint64_t local, peer; uintptr_t pm = NetPlayers(mod, &n, &local);
    for (uint32_t i = 0; pm && i < n; i++) if (Rd(mod, pm + 0x2C8u + 0x38u * i, &peer, 8) && peer == local) return NetHelldiver(mod, pm, i);
    return 0;
}
