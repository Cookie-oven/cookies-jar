/* 1.0.6, co-op: what only the host may do, done by the host for a joined wearer.
 * First co-op play, 12-26 ("destrier doesnt burn the client when he uses it as well"): HellForge's apply_status and
 * spawn_projectile work on the host only, so a client's burnt pack set nobody on fire, and its landing had no shockwave
 * and no dust. Now the wearer's machine says it on the mod channel and the host does it:
 *   NET_BURN  about once a second while the pack burns: who burns (the wearer, the pack). The host asks its own game
 *             whether that player's Helldiver wears that very pack, and applies the fire on its own clock. The pack off
 *             the back (as the host sees it), NET_QUIET without a word, or another mission: it stops.
 *   NET_LAND  once a slam landing, to everyone: the place. The host fires the shockwave (its own numbers) and the dust;
 *             a joined machine only draws the dust, with a shot whose damage row is all zeros.
 * Read in game.dll 25480438: the status queue's drain (0x129F2A0) finds the target's owner and sends it there
 * (0xBEBDE0), so the host's fire reaches a Helldiver of another machine. FireProjectile sends nothing.
 * What another machine says is checked, never trusted: size, version, numbers, whose Helldiver, whose pack, how far, how
 * often. Alone nothing here runs: no message, the same calls as before. Included by exo_k.c after DustSetup. */
#define NET_MAGIC 0x4E4B5845u    /* "EXKN" */
#define NET_VERSION 1
#define NET_BURN 1
#define NET_LAND 2
#define NET_ON_YOU 1u
#define NET_ON_PACK 2u
#define NET_EVERY 1.0            /* the wearer's word while it burns */
#define NET_QUIET 3.5            /* the host stops this long after the last one */
#define NET_REACH 25.0f          /* a landing at most this far from where the host sees that Helldiver */
#define NET_LAND_GAP 1.0         /* seconds between two landings of one player */
#define NET_WAVE_LATE 0.7        /* the host's wave comes this much later than an own one could */
#define NET_SHOT_PACKAGE 0xDBD9381F9EA9788Full   /* the dust shot's base (310) needs it; the dust explosions need none (HellForge's references.json) */
#define NET_PEERS 3
typedef struct { uint32_t magic; uint8_t version, kind, flags, pad; uint32_t pack; float at[3], down; } NetMsg;
typedef struct { uint64_t peer; uint32_t pack; uint8_t flags; int burning, fires, packFires, heardN; double heard, next, packNext, landed; } NetPeer;
typedef struct { int live, dusted, wave, fired; uint32_t who; double at; float pos[3]; } NetLand;
static uint32_t g_netRole;       /* HF_SESSION_..., read every 0.25 s */
static double g_netRoleNext, g_netBurnNext, g_netPackageNext;
static uint8_t g_netBurnSaid;
static int g_netLines, g_netRefuseLines, g_netPackage;
static volatile LONG g_netFireOnYou;   /* fires the game put on you (StatusDetour), any thread */
static LONG g_netFireBefore;
static NetPeer g_netPeers[NET_PEERS];
static NetLand g_netLands[NET_PEERS + 1];
#define NET_LOG(...) do { if (g_netLines < 300) { g_netLines++; Log(__VA_ARGS__); } } while (0)
#define NET_REFUSE(...) do { if (g_netRefuseLines < 60) { g_netRefuseLines++; Log(__VA_ARGS__); } } while (0)

static int NetJoined(void) { return g_netRole == HF_SESSION_JOINER; }
/* A new mission, or the old one over: nothing of the last one burns on or lands. */
static void NetReset(void)
{
    memset(g_netPeers, 0, sizeof g_netPeers); memset(g_netLands, 0, sizeof g_netLands);
    g_netRoleNext = 0; g_netBurnNext = 0; g_netBurnSaid = 0; g_netLines = 0; g_netRefuseLines = 0;
}
static void NetRole(void)
{
    static const char* const name[3] = {"alone", "hosting: a teammate's burning pack and landings are done here", "joined: the host does your burning pack's fire and your landings"};
    if (g_elapsed < g_netRoleNext) return;
    g_netRoleNext = g_elapsed + 0.25;
    HfSession s;
    memset(&s, 0, sizeof s);
    hf->session(g_mod, &s);
    uint32_t role = s.role <= HF_SESSION_JOINER ? s.role : HF_SESSION_SOLO;
    if (role != g_netRole) NET_LOG("co-op: %s", name[role]);
    g_netRole = role;
}
/* An entity's network id, the same number on every machine; 0x7FFF none. */
static uint32_t NetIdOf(uint32_t entity)
{
    if (!entity || !ResourceOf(entity)) return 0x7FFF;   /* the lookup proven, the entity there */
    const uint8_t* d = (EntityRecord != NULL ? EntityRecord : (LfDescriptorFn)(g_game + LF_DESCRIPTOR))(entity);
    return d != NULL ? U32((uintptr_t)d + 0x10u, 0x7FFF) : 0x7FFF;
}
static int NetSend(uint64_t to, NetMsg* m)
{
    m->magic = NET_MAGIC; m->version = NET_VERSION;
    return SdCanSend() && hf->send(g_mod, to, m, sizeof *m) == 0;
}

/* ---- the joined wearer's side -------------------------------------------------------------------------------------- */
static void NetBurnTell(uint32_t avatar)
{
    uint8_t flags = 0;
    if (NetJoined() && g_burntPack)
    {
        if (g_state.burnt && g_worn && avatar) flags |= NET_ON_YOU;
        if (g_set.over_pack_fire) flags |= NET_ON_PACK;
    }
    if (flags == g_netBurnSaid && (!flags || g_elapsed < g_netBurnNext)) return;
    uint8_t was = g_netBurnSaid;
    if ((flags & NET_ON_YOU) && !(was & NET_ON_YOU)) g_netFireBefore = g_netFireOnYou;
    g_netBurnSaid = flags; g_netBurnNext = g_elapsed + NET_EVERY;
    if ((was & NET_ON_YOU) && !(flags & NET_ON_YOU))
        NET_LOG("co-op: your burnt pack is off: while you wore it the game put fire on you %ld time(s) (0: the host's fire never came)", (long)(g_netFireOnYou - g_netFireBefore));
    NetMsg m;
    memset(&m, 0, sizeof m);
    m.kind = NET_BURN; m.flags = flags; m.pack = NetIdOf(g_burntPack);
    if (!g_burntPack || m.pack == 0x7FFF) return;   /* the pack is gone: the host stops by itself */
    int sent = NetSend(HF_TO_HOST, &m);
    if (flags != was || !sent) NET_LOG("co-op: burning %s%s%s told to the host (pack %u, network %u)%s", flags & NET_ON_YOU ? "you" : "not you", flags & NET_ON_PACK ? ", the pack" : "",
        flags ? ", once a second" : "", g_burntPack, m.pack, sent ? "" : ": REFUSED (HellForge's log says why)");
}
/* Your slam landing, told to everyone there. 1 told. */
static int NetLandTell(const float at[3], float down)
{
    if (g_netRole == HF_SESSION_SOLO || g_sdPeers <= 0) return 0;
    NetMsg m;
    memset(&m, 0, sizeof m);
    m.kind = NET_LAND; m.pack = NetIdOf(g_packEntity); m.down = down; memcpy(m.at, at, 12);
    int sent = NetSend(HF_TO_ALL, &m);
    NET_LOG("co-op: your landing at %.1f, %.1f, %.1f told to the others%s%s", (double)at[0], (double)at[1], (double)at[2], NetJoined() ? " (the host sets off its shockwave)" : "",
        sent ? "" : ": REFUSED (HellForge's log says why)");
    return sent;
}

/* ---- the dust: the host's (or your own, alone) through HellForge, a joined machine's drawn there only --------------------- */
/* 1: the dust shot cannot hurt: it uses our dust row, and that row deals and pushes nothing. Read again before every one. */
static int NetHarmless(void)
{
    const HfProjectileSettings* p = (const HfProjectileSettings*)hf->projectile_row(g_dustShot);
    const HfDamageInfo* d = (const HfDamageInfo*)hf->damage_row(g_dustDamage);
    return g_dustReady && p != NULL && p->type == g_dustShot && p->damage == g_dustDamage && d != NULL && d->id == g_dustDamage && d->standard_damage == 0 && d->durable_damage == 0 &&
        d->push_force == 0 && d->stagger == 0 && d->status_1_strength == 0 && d->status_2_strength == 0 && d->status_3_strength == 0 && d->status_4_strength == 0;
}
static void NetPackage(void)
{
    if (!NetJoined() || g_netPackage == HF_PACKAGE_RESIDENT || g_elapsed < g_netPackageNext || hf->size < offsetof(HfApi, load_package) + sizeof(void*) || !hf->load_package) return;
    g_netPackageNext = g_elapsed + 1.0;
    int was = g_netPackage;
    g_netPackage = hf->load_package(g_mod, NET_SHOT_PACKAGE);
    if (g_netPackage != was && g_netPackage != HF_PACKAGE_LOADING) NET_LOG("co-op: the landing dust's package is %s", g_netPackage == HF_PACKAGE_RESIDENT ? "in" : "refused: no dust here");
}
static int NetGhostDust(const float at[3], uint32_t shooter)
{
    if (g_netPackage != HF_PACKAGE_RESIDENT) return g_netPackage == HF_PACKAGE_LOADING ? (int)HF_ACT_WAITING : 0;
    uintptr_t system = (uintptr_t)hf_global_ProjectileSystem(g_mod);
    HfFn_FireProjectile fire = hf_fn_FireProjectile(g_mod);
    uint8_t running = 0;
    if (!shooter || !NetHarmless() || fire == NULL || !system || !Rd(system + 0x28u, &running, 1) || running != 1) return 0;
    fire((void*)system, g_dustShot, at, kSlamDown, shooter, 0, 0);
    return HF_ACT_DONE;
}
/* One burst of dust over a landing's place (the feet, SLAM_LIFT up): HF_ACT_... */
static int DustShoot(const float feet[3], uint32_t shooter)
{
    HfProjectileSettings* p = (HfProjectileSettings*)hf->projectile_row(g_dustShot);
    int look = (g_set.dust_look - 1) & 3;
    if (p != NULL && p->type == g_dustShot) { p->impact_explosion = g_dustExpl[look]; p->expiry_explosion = g_dustExpl[look]; }
    float at[3] = {feet[0], feet[1], feet[2] + EXO_SLAM_DROP_FROM - SLAM_LIFT};
    return NetJoined() ? NetGhostDust(at, shooter) : hf->spawn_projectile(g_mod, g_dustShot, at, kSlamDown);
}

/* ---- the other side ------------------------------------------------------------------------------------------------- */
/* How far a place is from a Helldiver as this machine has it: the nearer of the game's record and the drawn body
 * (a jump leaves the record behind); -1 neither reads. */
static float NetAway(uint32_t avatar, const float at[3])
{
    float p[3], w[16], dev, best = -1.0f;
    if (PositionOf(avatar, p)) best = sqrtf((p[0] - at[0]) * (p[0] - at[0]) + (p[1] - at[1]) * (p[1] - at[1]) + (p[2] - at[2]) * (p[2] - at[2]));
    uint32_t body = g_frNodePos != NULL ? FrRefOf(avatar) : 0;
    if (body && FrBone(body, 0, w, &dev))
    {
        float d = sqrtf((w[12] - at[0]) * (w[12] - at[0]) + (w[13] - at[1]) * (w[13] - at[1]) + (w[14] - at[2]) * (w[14] - at[2]));
        if (best < 0 || d < best) best = d;
    }
    return best;
}
static NetPeer* NetPeerOf(uint64_t peer)
{
    NetPeer* old = &g_netPeers[0];
    for (int i = 0; i < NET_PEERS; i++) if (g_netPeers[i].peer == peer) return &g_netPeers[i];
    for (int i = 0; i < NET_PEERS; i++)
    {
        if (g_netPeers[i].peer == 0) { old = &g_netPeers[i]; break; }
        if (g_netPeers[i].heard < old->heard) old = &g_netPeers[i];
    }
    memset(old, 0, sizeof *old);
    old->peer = peer; old->landed = -100.0;
    return old;
}
static void NetHearBurn(NetPeer* p, const NetMsg* m)
{
    if (g_netRole != HF_SESSION_HOST) { NET_REFUSE("co-op: a teammate's burning pack left alone: you are not the host"); return; }
    if (m->flags & ~(NET_ON_YOU | NET_ON_PACK)) { NET_REFUSE("co-op: a teammate's burning pack refused: flags %u", m->flags); return; }
    uint32_t pack = m->pack < 0x7FFF ? hf->entity_of_network(g_mod, m->pack) : 0, avatar = AvatarOfPeer(p->peer);
    if (!pack || pack == 0xFFFFFFFFu || ResourceOf(pack) != g_pack) { NET_REFUSE("co-op: a teammate's burning pack refused: network %u is no EXO-K here", m->pack); return; }
    if (pack != p->pack && (!avatar || BackpackOf(avatar) != pack)) { NET_REFUSE("co-op: a teammate's burning pack refused: that player does not wear pack %u here", pack); return; }
    if (pack != p->pack) { p->pack = pack; p->fires = 0; p->packFires = 0; p->next = 0; p->packNext = 0; }
    if (m->flags != p->flags || ++p->heardN % 10 == 0) NET_LOG("co-op: a teammate's pack %u: burning %s%s", pack, m->flags & NET_ON_YOU ? "its wearer" : "not its wearer", m->flags & NET_ON_PACK ? ", the pack" : "");
    p->flags = m->flags; p->heard = g_elapsed;
}
static void NetHearLand(NetPeer* p, const NetMsg* m)
{
    uint32_t avatar = AvatarOfPeer(p->peer), pack = avatar ? BackpackOf(avatar) : 0;
    float away;
    if (!Finite3(m->at) || !isfinite(m->down)) { NET_REFUSE("co-op: a teammate's landing refused: not a place"); return; }
    if (!pack || ResourceOf(pack) != g_pack) { NET_REFUSE("co-op: a teammate's landing refused: that player wears no EXO-K here"); return; }
    if (g_elapsed - p->landed < NET_LAND_GAP) { NET_REFUSE("co-op: a teammate's landing refused: %.1f s after the last", g_elapsed - p->landed); return; }
    away = NetAway(avatar, m->at);
    if (!(away >= 0.0f && away <= NET_REACH)) { NET_REFUSE("co-op: a teammate's landing refused: %.1f m from where that player is here", (double)away); return; }
    p->landed = g_elapsed;
    NetLand* l = NULL;
    for (int i = 0; i <= NET_PEERS && !l; i++) if (!g_netLands[i].live) l = &g_netLands[i];
    if (!l) { NET_REFUSE("co-op: a teammate's landing left out: too many at once"); return; }
    memset(l, 0, sizeof *l);
    l->live = 1; l->who = avatar; l->at = g_elapsed; memcpy(l->pos, m->at, 12);
    l->dusted = !g_set.dust || !g_dustReady; l->wave = g_netRole == HF_SESSION_HOST && g_set.slam && g_slamShotSet;
    NET_LOG("co-op: a teammate landed at %.1f, %.1f, %.1f (%.1f m/s, %.1f m from that player here): %s%s", (double)l->pos[0], (double)l->pos[1], (double)l->pos[2], (double)m->down, (double)away,
        l->wave ? "shockwave" : "no shockwave from this machine", l->dusted ? "" : ", dust");
}
/* A message on the mod channel (exo_squat_draw.h's listener asks here first): 1 when it was one of these. */
static int NetHear(const HfMessageEvent* e)
{
    NetMsg m;
    uint32_t magic;
    if (e->bytes < 4) return 0;
    memcpy(&magic, e->data, 4);
    if (magic != NET_MAGIC) return 0;
    if (e->bytes != sizeof m) { NET_REFUSE("co-op: a message of %u bytes refused", e->bytes); return 1; }
    memcpy(&m, e->data, sizeof m);
    if (m.version != NET_VERSION || (m.kind != NET_BURN && m.kind != NET_LAND)) { NET_REFUSE("co-op: a message refused: version %u, kind %u", m.version, m.kind); return 1; }
    if (hf->game_state(g_mod) != HF_STATE_MISSION || !e->from) return 1;
    g_netRoleNext = 0; NetRole();
    NetPeer* p = NetPeerOf(e->from);
    if (m.kind == NET_BURN) NetHearBurn(p, &m); else NetHearLand(p, &m);
    return 1;
}
/* A teammate's burning pack, on the host. */
static void NetBurnDrive(NetPeer* p)
{
    if (!p->flags) { p->burning = 0; return; }
    if (g_netRole != HF_SESSION_HOST) { p->flags = 0; return; }
    if (g_elapsed - p->heard > NET_QUIET) { NET_LOG("co-op: no word of a teammate's burning pack %u for %.1f s: its fire stops", p->pack, NET_QUIET); p->flags = 0; return; }
    if (hf->size < offsetof(HfApi, apply_status) + sizeof(void*) || !hf->apply_status) return;
    uint32_t avatar = AvatarOfPeer(p->peer);
    int worn = avatar && BackpackOf(avatar) == p->pack;
    if ((p->flags & NET_ON_YOU) && worn)
    {
        p->burning = 1;
        if (g_elapsed >= p->next)
        {
            p->next = g_elapsed + g_set.over_fire;
            int ok = hf->apply_status(g_mod, avatar, HF_STATUS_FIRE, g_set.over_flame);
            if (!ok) NET_REFUSE("co-op: fire on a teammate (Helldiver %u) refused: %s", avatar, hf->last_log(g_mod));
            else if (p->fires++ < 3) NET_LOG("co-op: fire on a teammate (Helldiver %u, their pack %u is burnt): taken", avatar, p->pack);
        }
    }
    else if (p->burning) { p->burning = 0; NET_LOG("co-op: a teammate's burnt pack %u is off their back: the fire on them stops after %d", p->pack, p->fires); }
    if ((p->flags & NET_ON_PACK) && g_set.over_pack_fire && g_elapsed >= p->packNext && ResourceOf(p->pack) == g_pack)
    {
        p->packNext = g_elapsed + g_set.over_fire;
        int ok = hf->apply_status(g_mod, p->pack, HF_STATUS_FIRE, g_set.over_flame);
        if (p->packFires++ < 1) NET_LOG("co-op: fire on a teammate's burnt pack %u: %s", p->pack, ok ? "taken" : hf->last_log(g_mod));
    }
}
static void NetLandDrive(NetLand* l)
{
    int late = g_elapsed - l->at >= 0.5;   /* what still loads by then is left out, as for your own */
    if (!l->live) return;
    if (!l->dusted)
    {
        int r = DustShoot(l->pos, l->who);
        if (r != (int)HF_ACT_WAITING || late) { l->dusted = 1; if (r == 0 || r == (int)HF_ACT_WAITING) NET_LOG("co-op: a teammate's landing: no dust (%s)", r ? "still loading" : "refused"); }
    }
    if (l->wave && g_netRole == HF_SESSION_HOST)
    {
        int r = SlamRing(l->pos, &l->fired);
        if (r != (int)HF_ACT_WAITING || late)
        {
            l->wave = 0;
            if (r == (int)HF_ACT_DONE) NET_LOG("co-op: a teammate's shockwave set off: %d blast(s)", l->fired);
            else NET_LOG("co-op: a teammate's shockwave: %d blast(s) went, then %s", l->fired, r ? "its effect was still loading" : hf->last_log(g_mod));
        }
    }
    else l->wave = 0;
    if (l->dusted && !l->wave) l->live = 0;
}
/* The game thread, in a mission, whether or not you have a Helldiver. */
static void NetDrive(void)
{
    NetRole();
    if (g_netRole == HF_SESSION_SOLO) return;
    NetPackage();
    for (int i = 0; i < NET_PEERS; i++) if (g_netPeers[i].peer) NetBurnDrive(&g_netPeers[i]);
    for (int i = 0; i <= NET_PEERS; i++) NetLandDrive(&g_netLands[i]);
}
