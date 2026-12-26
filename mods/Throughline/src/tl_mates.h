/* PLAS-60 Throughline 0.1.37: your teammates' Throughlines (co-op play 12-26: "effects when shooting dont load for me as the host, client
 * shooting", "gun model doesnt change at all, battery stays in all the time, doesnt burn"). Included by throughline.c before its Tick; game
 * thread only.
 *   your own gun       told to the others: how it stands (at once when a step changes, else twice a second) and each shot
 *   a teammate's gun   posed here from what its holder says: battery, clamps, gauges, heat, burn, sounds (quieter with distance)
 *   a teammate's shot  drawn here like your own; on the host the rounds that hurt leave here too (tl_fx.h, tl_look.h)
 * A message only ever speaks for the player who sent it. What is NOT shown: his arms' reload motion (the battery slides in on the rails). */
#pragma once
typedef struct
{
    uint64_t peer; uint32_t gun, ref; int looked, bat, thrown, charging, ready, inserted, booped, burnedShown, heat; uint16_t shot;
    TlMsg st; ULONGLONG heard; float tokens, since, last[TL_GAUGES], refresh;
} TlMate;
static TlMate g_mates[TL_SEATS];      /* 1..3; 0 is you: unused */
static TlMsg g_my;                    /* how your gun stands this tick (GunTick fills it) */
static void NetClearMine(void) { memset(&g_my, 0, sizeof g_my); g_my.kind = TL_MSG_STATE; g_my.gun = TL_NO_NET; g_my.bat = 2; g_my.since = 99.0f; g_my.reload = -1.0f; }

/* a player's Helldiver's place (its body's node 0) */
static int MateBody(HfMod* mod, uint32_t avatar, V3* at) { float W[16]; uint32_t r = NetUnitRef(mod, avatar); if (!r || !FxWorld(mod, r, 0, W)) return 0; *at = Row(W, 3); return 1; }

/* seat k's things go: its effects stop where they are, its copies are put away */
static void SeatClear(HfMod* mod, int k)
{
    int was = g_who; g_who = k;
    if (g_lance.on) { FxPark(mod, &g_lanceCopy); if (FxLive(mod, &g_lanceCopy)) { LanceShow(g_lanceCopy.ref, TL_NODE_SWIRL, 0, v3(0, 0, 0), 0, 0); LanceShow(g_lanceCopy.ref, TL_NODE_THREAD, 0, v3(0, 0, 0), 0, 0); FxUpdate(mod, g_lanceCopy.ref); } }
    if (g_throw.on) FxPark(mod, &g_throwCopy);
    g_lance.on = 0; g_throw.on = 0; g_relay.on = 0; g_wideRetry.on = 0; g_field.on = 0; g_linger.on = 0; PickStart(); InterlockedExchange(&g_lineShot, 0); InterlockedExchange(&g_wideOut, 0);
    if (TL_OWN_SOUNDS && g_mates[k].charging) TlSound(HF_API(mod), mod, TL_SND_CHARGE, 0.0f, 1);
    GpTarget(mod, 0); InterlockedExchange(&g_avatarS[k], 0); memset(&g_mates[k], 0, sizeof g_mates[k]);
    g_who = was;
}
static void MatesForget(HfMod* mod) { for (int k = 1; k < TL_SEATS; k++) if (g_mates[k].peer) SeatClear(mod, k); g_noteN = 0; }

/* who is here (ten times a second): a seat keeps its player as long as he is in the lobby */
static void MatesLook(HfMod* mod)
{
    uint32_t n; uint64_t local, peers[4] = {0}; uint32_t av[4] = {0}; uintptr_t pm = NetPlayers(mod, &n, &local);
    if (!pm) return;
    for (uint32_t i = 0; i < n; i++) if (!Rd(mod, pm + 0x2C8u + 0x38u * i, &peers[i], 8) || peers[i] == local) peers[i] = 0; else if (peers[i]) av[i] = NetHelldiver(mod, pm, i);
    for (int k = 1; k < TL_SEATS; k++)
    {
        int here = 0;
        for (uint32_t i = 0; i < n; i++) if (g_mates[k].peer && peers[i] == g_mates[k].peer) { InterlockedExchange(&g_avatarS[k], (LONG)av[i]); peers[i] = 0; here = 1; }
        if (g_mates[k].peer && !here) { NET_LOG("co-op: the player of seat %d left", k); SeatClear(mod, k); }
    }
    for (uint32_t i = 0; i < n; i++)
        for (int k = 1; k < TL_SEATS && peers[i]; k++)
            if (!g_mates[k].peer) { SeatClear(mod, k); g_mates[k].peer = peers[i]; g_mates[k].tokens = 1.0f; g_mates[k].since = 99.0f; InterlockedExchange(&g_avatarS[k], (LONG)av[i]); peers[i] = 0; }
}
/* the Throughline a network id names here, or 0; never the one in your own hands */
static uint32_t MateGun(HfMod* mod, uint16_t net)
{
    uint32_t e = net < TL_NO_NET ? HF_API(mod)->entity_of_network(mod, net) : 0;
    return e != 0 && e != (uint32_t)g_heldGun && NetResource(mod, e) == (uint64_t)g_weapon ? e : 0;
}
static float MateGain(HfMod* mod, V3 at)
{
    V3 me; uint32_t mine = NetMe(mod);
    if (!mine || !MateBody(mod, mine, &me)) return 0.35f;                    /* dead or not found: from the middle distance */
    V3 d = vsub(at, me); return tl_far_gain(sqrtf(vdot(d, d)));
}

/* a teammate's shot, drawn as yours is; on the host it hurts too. g_who is his seat */
static void MateShot(HfMod* mod, TlMate* m, const TlMsg* q, ULONGLONG age)
{
    const HfApi* hf = HF_API(mod); V3 body; uint32_t avatar = (uint32_t)g_avatarS[g_who], gun = MateGun(mod, q->gun);
    const char* why = !avatar ? "his Helldiver is not alive here" : !gun ? "that is no Throughline of his here" : age > 1500u ? "it came too late" : !MateBody(mod, avatar, &body) ? "his Helldiver's place does not read" :
        !tl_tokens_take(&m->tokens) ? "faster than the gun can fire" : NULL;
    if (why) { g_net.refused++; NET_LOG("co-op: SHOT %u of seat %d REFUSED: %s", q->shot, g_who, why); return; }
    V3 muzzle = vadd(body, v3(q->at[0], q->at[1], q->at[2])), dir = vnorm(v3(q->dir[0], q->dir[1], q->dir[2])), up = v3(q->up[0], q->up[1], q->up[2]);
    up = vnorm(vsub(up, vmul(dir, vdot(up, dir))));
    LONG n = InterlockedIncrement(&g_shotNS[g_who]); g_shotAtS[g_who] = GetTickCount64(); m->since = 0.0f; m->thrown = 0; m->shot = q->shot;
    InterlockedExchange(&g_lineShot, 0);                                     /* no line while it is being moved: the damage listeners read it */
    LanceStart(mod, muzzle, dir, up);
    LookShot(mod, (long)n, muzzle, dir, up, g_lance.stop);
    float W[16]; uint32_t ref = NetUnitRef(mod, gun);
    if (ref && FxWorld(mod, ref, TL_BOSS, W)) LookHaze(mod, W);
    InterlockedExchange(&g_wideOut, 0); PickStart(); InterlockedExchange(&g_lineShot, n);
    if (NetHost()) { WideFire(mod, 0, muzzle, dir, up); RelayStart(mod, 0, muzzle, dir, up); }
    g_seatGain[g_who] = MateGain(mod, muzzle);
    if (TL_OWN_SOUNDS) { TlSound(hf, mod, TL_SND_CHARGE, 0.0f, 1); TlSound(hf, mod, TL_SND_FIRE, g_seatGain[g_who], 0); }
    m->charging = 0; m->st = *q; m->st.kind = TL_MSG_STATE; m->st.since = 0.0f; m->st.stage = TL_RLS_NONE; m->heard = GetTickCount64();   /* his gun is spent from this moment; his next STATE says so too */
    NET_LOG("co-op: SHOT %u of seat %d received (%llu ms old): lance %.1f m, %s", q->shot, g_who, (unsigned long long)age, (double)g_lance.stop,
        !NetHost() ? "drawn only (the host fires what hurts)" : g_wideOut > 0 ? "drawn, and its rounds left here" : g_wideRetry.on ? "drawn, its rounds wait for their package" : "drawn, but NO ROUND LEFT: it hurts nobody");
}
/* a teammate's gun in his hands: everything Tick does to yours, from what he said and the time since. g_who is his seat */
static void MatePose(HfMod* mod, TlMate* m, ULONGLONG now, float dt)
{
    const HfApi* hf = HF_API(mod); const TlMsg* st = &m->st; uintptr_t unit = 0;
    int fresh = m->heard != 0 && now - m->heard < TL_FRESH_MS && g_avatarS[g_who] != 0;
    uint32_t gun = fresh ? MateGun(mod, st->gun) : 0, ref = gun ? OurUnit(mod, gun, &unit) : 0;
    if (m->since < 99.0f) m->since += dt;
    if (gun != m->gun || ref != m->ref)
    {
        if (gun != m->gun) NET_LOG("co-op: seat %d %s Throughline %u%s", g_who, gun ? "holds" : "no longer holds", gun ? gun : m->gun, gun && !ref ? " (its unit is not found here: not drawn)" : "");
        m->gun = gun; m->ref = ref; m->bat = ref ? st->bat : BAT_EMPTY; m->thrown = m->bat == BAT_EMPTY; m->burnedShown = 0; m->heat = -1; m->refresh = 0.0f; m->inserted = m->booped = 0;
        if (st->since < m->since) m->since = st->since;
        for (int k = 0; k < TL_GAUGES; k++) m->last[k] = -1.0f;
    }
    int charging = ref && (st->flags & TL_FLAG_CHARGING);
    if (charging != m->charging) { m->charging = charging; m->ready = 0; g_seatGain[g_who] = 0.35f; V3 b; if (charging && MateBody(mod, (uint32_t)g_avatarS[g_who], &b)) g_seatGain[g_who] = MateGain(mod, b); if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_CHARGE, charging ? g_seatGain[g_who] : 0.0f, !charging); }
    GpTarget(mod, ref);
    if (!ref) return;
    float el = (float)(now - m->heard) / 1000.0f, charge = charging ? st->charge + el : 0.0f, gain = g_seatGain[g_who];
    if (charging && charge >= TL_CHARGE_S && !m->ready) { m->ready = 1; if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_READY, gain, 0); }
    /* the reload: his clip's time gives the full motion's frame */
    int slot = st->stage == TL_RLS_B ? TL_RL_SLOT_B : st->stage == TL_RLS_FULL ? TL_RL_SLOT_FULL : -1;
    float tc = st->stage != TL_RLS_NONE && st->reload >= 0.0f ? st->reload + el : -1.0f, f = tc < 0.0f ? -1.0f : slot >= 0 ? TlRlFullFrame(slot, tc) : tc * RL_FPS;
    if (f < 0.0f) m->inserted = m->booped = 0;
    if (m->bat == BAT_BURNT && st->bat == BAT_EMPTY && !m->thrown)
    {
        float W[16]; m->thrown = 1;
        if (FxWorld(mod, ref, TL_BOSS, W)) { gain = g_seatGain[g_who] = MateGain(mod, Row(W, 3)); ThrowStart(mod, W, 0); }
        if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_EJECT, TL_SOUND_RELOAD_GAIN * gain, 0);
    }
    if (st->bat != BAT_EMPTY) m->thrown = 0;
    if (st->bat != m->bat) { NET_LOG("co-op: seat %d's battery: %s", g_who, st->bat == BAT_FRESH ? "fresh" : st->bat == BAT_BURNT ? "burnt" : "out"); m->bat = st->bat; }
    if (f >= 98.0f && !m->inserted) { m->inserted = 1; if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_INSERT, TL_SOUND_RELOAD_GAIN * gain, 0); }
    if (f >= 106.0f && !m->booped) { m->booped = 1; if (TL_OWN_SOUNDS) TlSound(hf, mod, TL_SND_READY, TL_SOUND_BOOP_GAIN * gain, 0); }
    int burned = (st->flags & TL_FLAG_BURNED) != 0;
    if (burned && !Burned(gun)) g_burned[g_burnedAt++ & 15] = gun;            /* it stays burned when you pick it up */
    GunParts(mod, ref, f, m->bat, slot, slot >= 0 && tc >= 0.0f ? TlRlGateAt(slot, tc) : 0.0f, burned);
    static const float pv[3] = TL_PIVOT_HEAT, pw[3] = TL_PIVOT_WARM; int heat = m->since < TL_HEAT_COOL_S;
    if (heat != m->heat)
    {
        float s = heat ? 1.0f : 0.001f; m->heat = heat;
        GpPose(ref, GP_HEAT, kI9, v3(pv[0], pv[1], pv[2]), v3(s, s, s)); GpPose(ref, GP_WARM, kI9, v3(pw[0], pw[1], pw[2]), v3(s, s, s));
    }
    float fill[TL_GAUGES], cf = m->bat == BAT_FRESH ? tl_charge_fill(charge, TL_CHARGE_S) : 0.0f; int any = 0;
    for (int k = 0; k < TL_GAUGES; k++) fill[k] = -1.0f;
    fill[0] = cf >= 1.0f ? 1.0f : cf * 0.985f; fill[1] = cf; fill[TL_GAUGE_HOT] = tl_burn_fill(m->since, TL_HEAT_HOT_S); fill[TL_GAUGE_COOL] = tl_heat_cool_fill(m->since, TL_HEAT_COOL_S);
    for (int k = 0; k < TL_GAUGES; k++) { if (fabsf(fill[k] - m->last[k]) < 0.002f) fill[k] = -1.0f; any |= fill[k] >= 0.0f; }
    if (any && GaugeSet(mod, ref, fill)) for (int k = 0; k < TL_GAUGES; k++) if (fill[k] >= 0.0f) m->last[k] = fill[k];
    if (burned && (m->refresh -= dt) <= 0.0f) { m->refresh = 2.0f; BurnShow(mod, ref, unit, 1.0f); if (!m->burnedShown++) NET_LOG("co-op: seat %d's gun is burned: shown", g_who); }
}

/* the role, the packages a joined machine's look needs, and the host's word that it fires for the others */
static void NetClock(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod);
    if (!g_net.on) return;
    if ((g_net.look -= dt) <= 0.0f)
    {
        static const char* const name[3] = {"alone", "hosting: your machine fires what hurts for everybody", "joined: the host fires what hurts"}; HfSession s; memset(&s, 0, sizeof s);
        g_net.look = 0.25f; hf->session(mod, &s);
        LONG role = (LONG)(s.role <= HF_SESSION_JOINER ? s.role : HF_SESSION_SOLO);
        if (role != g_net.role) { InterlockedExchange(&g_net.role, role); g_net.hostAt = 0; g_net.hostFires = 0; g_net.saidHere = -1; InterlockedExchange(&g_hostTook, 0); MatesForget(mod); NET_LOG("co-op: %s", name[role]); }
    }
    if (!NetTogether()) return;
    if (!g_net.packages && g_lookReady && (g_net.load -= dt) <= 0.0f)
    {
        g_net.load = 1.0f; g_net.packages = hf->load_package(mod, ROUND_PACKAGE) == HF_PACKAGE_RESIDENT && hf->load_package(mod, kLookPkg[0]) == HF_PACKAGE_RESIDENT && hf->load_package(mod, kLookPkg[1]) == HF_PACKAGE_RESIDENT;
        if (g_net.packages) NET_LOG("co-op: the shots' look is loaded");
    }
    if (NetHost())
    {
        int can = g_roundOk && g_wide[0] != 0 && NetMe(mod) != 0;
        if ((g_net.here -= dt) <= 0.0f || can != g_net.saidHere)
        {
            TlMsg m; memset(&m, 0, sizeof m); m.kind = TL_MSG_HERE; m.gun = TL_NO_NET; m.reload = -1.0f; m.bat = can ? 0 : 2; g_net.here = 2.0f;
            if (can != g_net.saidHere) NET_LOG("co-op: HERE sent: this machine %s", can ? "fires for the others" : "cannot fire for the others now (no living Helldiver, or the round is not in yet)");
            if (NetSend(mod, &m)) g_net.saidHere = can;
        }
    }
}
static void NetState(HfMod* mod, float dt)
{
    g_net.state += dt;
    if (!NetTogether()) { memset(&g_net.said, 0, sizeof g_net.said); g_net.said.gun = TL_NO_NET; return; }
    if (g_my.gun == TL_NO_NET && g_net.said.gun == TL_NO_NET) return;                      /* nothing in your hands and they know it */
    if (!tl_state_due(&g_my, &g_net.said, g_net.state)) return;
    int step = g_my.gun != g_net.said.gun || g_my.bat != g_net.said.bat || g_my.flags != g_net.said.flags || g_my.stage != g_net.said.stage;
    TlMsg m = g_my;
    if (NetSend(mod, &m)) { g_net.said = m; if (step) NET_LOG("co-op: STATE sent: gun %u, battery %u, flags %u, reload %u at %.2f s", m.gun, m.bat, m.flags, m.stage, (double)m.reload); }
    g_net.state = 0.0f;
}
/* your shot left: told to everybody. Called before its line opens. 1: the host fires what hurts */
static void NetShot(HfMod* mod, uint32_t gun, V3 muzzle, V3 dir, V3 up, LONG shot)
{
    V3 body; TlMsg m; InterlockedExchange(&g_hostTook, 0);
    if (!g_net.on || !NetTogether()) return;
    memset(&m, 0, sizeof m); m.kind = TL_MSG_SHOT; m.gun = NetIdOf(mod, gun); m.shot = (uint16_t)shot; m.bat = BAT_BURNT; m.flags = TL_FLAG_BURNED; m.reload = -1.0f;
    if (m.gun == TL_NO_NET || !MateBody(mod, (uint32_t)g_heldAvatar, &body)) { NET_LOG("co-op: SHOT %ld NOT sent: %s", (long)shot, m.gun == TL_NO_NET ? "the gun has no network id" : "your Helldiver's place does not read"); return; }
    V3 at = vsub(muzzle, body), side = vnorm(vcross(dir, up)); up = vnorm(vcross(side, dir));
    m.at[0] = at.x; m.at[1] = at.y; m.at[2] = at.z; m.dir[0] = dir.x; m.dir[1] = dir.y; m.dir[2] = dir.z; m.up[0] = up.x; m.up[1] = up.y; m.up[2] = up.z;
    int ok = NetSend(mod, &m), took = ok && NetHostFires();
    InterlockedExchange(&g_hostTook, took);
    NET_LOG("co-op: SHOT %ld %s%s", (long)shot, ok ? "sent" : "NOT sent", !NetJoined() ? "" : took ? ": the host fires its rounds, your centre round is cancelled here" : ": the host cannot fire for you: only your centre round hurts");
}
/* every tick, before your own gun: what the others said, and their guns */
static void MatesTick(HfMod* mod, float dt)
{
    static float look; ULONGLONG now = GetTickCount64(); int looked = 0;
    if (!NetTogether() || !NodesReady(mod)) { g_noteN = 0; return; }
    if ((look -= dt) <= 0.0f) { look = 0.1f; MatesLook(mod); }
    for (int k = 1; k < TL_SEATS; k++) tl_tokens_add(&g_mates[k].tokens, dt);
    for (; g_noteN > 0; g_noteAt = (g_noteAt + 1) % TL_NOTES, g_noteN--)
    {
        TlNote* n = &g_notes[g_noteAt]; int k = 0;
        if (n->m.kind == TL_MSG_HERE)
        {   /* only a hosting copy of this mod says this */
            int fires = n->m.bat == 0;
            if (NetJoined()) { if (!g_net.hostAt || fires != g_net.hostFires) NET_LOG("co-op: HERE received: the host %s", fires ? "fires for you" : "cannot fire for you now"); g_net.hostAt = n->when; g_net.hostFires = fires; }
            continue;
        }
        for (int pass = 0; pass < 2 && k == 0; pass++)
        {
            for (int i = 1; i < TL_SEATS; i++) if (g_mates[i].peer && g_mates[i].peer == n->from) k = i;
            if (k == 0 && !looked) { looked = 1; MatesLook(mod); } else break;
        }
        if (k == 0) { static int lines; g_net.refused++; if (lines++ < 20) NET_LOG("co-op: %s REFUSED: its sender is no player this machine knows", NetKind(n->m.kind)); continue; }
        g_who = k;
        if (n->m.kind == TL_MSG_SHOT) MateShot(mod, &g_mates[k], &n->m, now - n->when);
        else
        {
            TlMsg* s = &g_mates[k].st;
            if (n->m.gun != s->gun || n->m.stage != s->stage) NET_LOG("co-op: STATE received from seat %d: gun %u, battery %u, flags %u, reload %u at %.2f s", k, n->m.gun, n->m.bat, n->m.flags, n->m.stage, (double)n->m.reload);
            *s = n->m; g_mates[k].heard = n->when;
        }
        g_who = 0;
    }
    for (int k = 1; k < TL_SEATS; k++) if (g_mates[k].peer) { g_who = k; MatePose(mod, &g_mates[k], now, dt); }
    g_who = 0;
}
static void NetInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    NetClearMine(); g_net.said = g_my; g_net.saidHere = -1;
    g_net.on = hf->size >= offsetof(HfApi, entity_of_network) + sizeof(void*) && hf->size >= offsetof(HfApi, send) + sizeof(void*) && hf->send != NULL && hf->session != NULL && hf->load_package != NULL &&
        hf->entity_of_network != NULL && hf->subscribe != NULL && hf->subscribe(mod, HF_ON_MESSAGE, NetOnMessage, NULL, 0) == 1;
    hf->log(mod, "co-op: %s", g_net.on ? "the mod channel is open: every player needs this same version" : "the mod channel is not there: teammates' guns and shots are not shown");
}
