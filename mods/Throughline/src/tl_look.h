/* PLAS-60 Throughline lance effects (config.h TL_LANCE_FX). Included after tl_fx.h (V3, g_lance).
 * 0.1.12 tried four looks in turn; played 12-17: "more visual effects to cover up the solid nature of our beam". 0.1.13 stacks
 * them on EVERY shot round our mesh lance (it always flies now):
 *   bolts   Quasar rounds (bolt + trail): one in the core, TL_FX_RING round it at TL_FX_RING_R
 *   plasma  a Scorcher round in the core
 *   wake    slow Scorcher rounds peeling off the line every TL_WAKE_STEP m as the head passes, out to TL_WAKE_RANGE
 *   haze    after a shot, slow Railgun rounds rising off the gun's back end wearing the Railgun's heat-haze trail
 *           (0.1.13: replaces the flat red-hot triangles: "burn still broken")
 *   line    0.1.14: a Railgun round rides the lance (its heat-haze trail hangs along the whole line)
 *   linger  0.1.14: while the lance hangs and fades, a small piercing DAMAGE pulse down its line every TL_LINGER_TICK_S
 *           (own damage row, one hit per enemy per pulse) and plasma sparks crackling off it
 * Every look one is a projectile type of our own on that vanilla round (visual_from copies only the main effect, so the base IS
 * the look), damage all zero, no impact or expiry explosion, no bounce. Zero hits are ignored by OnDamage / OnDamagePre.
 * The host's own call (spawn_projectile). 0.1.37 co-op: every machine draws every player's shot itself: a joined one with the game's
 * FireProjectile, purely local, only ever our own zero-damage types (LookGhost). */
enum { LK_BOLT, LK_PLASMA, LK_WAKE, LK_HAZE, LK_LINE, LK_CLOUD, LK_RISE, LK_SAG, LK_ZAP, LK_SURGE, LK_N };   /* 0.1.27: CLOUD..SURGE = the plasma field (Epoch ball looks) */
static const uint32_t kLookBase[LK_N] = {HF_PROJECTILE_LAS99_QUASAR_CANNON, TL_SCORCHER_BOLT, TL_SCORCHER_BOLT, TL_RAILGUN_ROUND, TL_RAILGUN_ROUND, TL_RAILGUN_ROUND, TL_RAILGUN_ROUND, TL_RAILGUN_ROUND, TL_RAILGUN_ROUND, TL_RAILGUN_ROUND};
static const char* const kLookName[LK_N] = {"bolt (Quasar)", "plasma (Scorcher)", "wake spark (Scorcher)", "heat haze (Railgun trail)", "line haze (Railgun round)", "plasma wisp, hanging (Epoch ball look)", "plasma wisp, rising", "plasma wisp, sagging", "plasma zap", "plasma surge"};
static const float kLookSpeed[LK_N] = {TL_LANCE_SPEED, TL_LANCE_SPEED, TL_WAKE_SPEED, TL_HAZE_SPEED, TL_LANCE_SPEED, TL_WISP_SPEED, TL_WISP_SPEED, TL_WISP_SPEED, TL_ZAP_SPEED, TL_SURGE_SPEED};
static const uint64_t kLookPkg[2] = {0xCF1ACDE501CCFA1Bull /* loadout/laser_cannon: the Quasar */, 0xC51F160470B34AE3ull /* loadout/plasma_rifle */};
static uint32_t g_look[LK_N], g_lookDamage;
static uint32_t g_lingerDamage, g_lingerRound;      /* 0.1.14: the lingering beam's pulse (real damage, small) */
static uint32_t g_p2Damage, g_p2Round;              /* 0.1.21: the second phase (the first pulse): ~1,000 to soft parts */
static volatile LONG g_p2PulseS[TL_SEATS];
#define g_p2Pulse (g_p2PulseS[g_who])               /* the pulse number that is the second phase (0: none yet) */
static int g_lookReady;

static int LookCan(const HfApi* hf) { return hf->size >= offsetof(HfApi, spawn_projectile) + sizeof(void*) && hf->spawn_projectile != NULL; }
static float LookLife(int k)
{
    if (k == LK_ZAP) return TL_ZAP_LIFE_S;
    if (k == LK_SURGE) return TL_WAKE_RANGE / TL_SURGE_SPEED;
    return k >= LK_CLOUD ? TL_WISP_LIFE_S : k == LK_WAKE ? TL_WAKE_LIFE_S : k == LK_HAZE ? TL_HAZE_LIFE_S : tl_look_lifetime(TL_RANGE, TL_LANCE_SPEED);
}

/* init: the zero damage and one projectile type per look */
static void LookAdd(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (!TL_LANCE_FX) return;
    HfDamage d = {sizeof d}; d.base = HF_DAMAGE_RS422_RAILGUN; d.name = "cookie_throughline_look_damage";
    g_lookDamage = hf->add_damage(mod, &d);
    if (g_lookDamage == 0) { hf->log(mod, "lance fx: their damage was not added (%s): off", hf->last_log(mod)); return; }
    for (int i = 0; i < LK_N; i++)
    {
        char n[64]; snprintf(n, sizeof n, "cookie_throughline_look_%d", i + 1);
        HfProjectile p = {sizeof p}; p.base = kLookBase[i]; p.name = n; p.damage = g_lookDamage;
        g_look[i] = hf->add_projectile(mod, &p);
        if (g_look[i] == 0) hf->log(mod, "lance fx: %s was not added (%s)", kLookName[i], hf->last_log(mod));
    }
    if (TL_LINGER)
    {
        HfDamage ld = {sizeof ld}; ld.base = HF_DAMAGE_RS422_RAILGUN; ld.name = "cookie_throughline_linger_damage";
        g_lingerDamage = hf->add_damage(mod, &ld);
        HfProjectile lp = {sizeof lp}; lp.base = ROUND_BASE; lp.name = "cookie_throughline_linger_round"; lp.damage = g_lingerDamage; lp.visual_from = TL_WIDE_LOOK;
        g_lingerRound = g_lingerDamage != 0 ? hf->add_projectile(mod, &lp) : 0;
        if (g_lingerRound == 0) hf->log(mod, "lingering beam: its round was not added (%s): the lance lingers without damage", hf->last_log(mod));
        if (TL_P2)
        {
            HfDamage pd = {sizeof pd}; pd.base = HF_DAMAGE_RS422_RAILGUN; pd.name = "cookie_throughline_phase2_damage";
            g_p2Damage = hf->add_damage(mod, &pd);
            HfProjectile pp = {sizeof pp}; pp.base = ROUND_BASE; pp.name = "cookie_throughline_phase2_round"; pp.damage = g_p2Damage; pp.visual_from = TL_WIDE_LOOK;
            g_p2Round = g_p2Damage != 0 ? hf->add_projectile(mod, &pp) : 0;
            if (g_p2Round == 0) hf->log(mod, "second phase: its round was not added (%s): the first pulse is a plain one", hf->last_log(mod));
        }
    }
}

/* projectile rows ready: harmless, each at its own speed */
static void LookRows(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (!TL_LANCE_FX || g_lookDamage == 0) return;
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(g_lookDamage);
    if (d == NULL || d->id != g_lookDamage) { hf->log(mod, "lance fx: their damage row does not read: off (nothing flies without it)"); return; }
    memset((uint8_t*)d + 4, 0, sizeof *d - 4);                       /* nothing at all, as Backhand's ghosts */
    int ok = 0;
    for (int i = 0; i < LK_N; i++)
    {
        HfProjectileSettings* p = g_look[i] ? (HfProjectileSettings*)hf->projectile_row(g_look[i]) : NULL;
        if (p == NULL || p->type != g_look[i]) { if (g_look[i]) hf->log(mod, "lance fx: %s: its row does not read", kLookName[i]); g_look[i] = 0; continue; }
        hf->log(mod, "lance fx %s (type %u on %u) as copied: %.0f m/s, %.2f s, drag %.3f, gravity %.2f, impact %u, expiry %u, effects %016llx / %016llx",
            kLookName[i], g_look[i], kLookBase[i], (double)p->velocity, (double)p->lifetime, (double)p->drag, (double)p->gravity,
            p->impact_explosion, p->expiry_explosion, (unsigned long long)p->spawn_effect, (unsigned long long)p->flight_effect);
        p->velocity = kLookSpeed[i]; p->lifetime = LookLife(i); p->lifetime_variance = 0.0f;
        p->gravity = i == LK_WAKE ? TL_WAKE_GRAVITY : 0.0f; p->ricochets = 0; p->impact_explosion = 0; p->expiry_explosion = 0;
        if (i == LK_PLASMA || i == LK_BOLT || i == LK_LINE) p->drag = 0.0f;                          /* review: the Scorcher slows itself (drag 1.5): the core must keep up with the lance */
        if (i == LK_HAZE && p->flight_effect != 0) p->spawn_effect = p->flight_effect;   /* haze only: the Railgun's own glow is no haze */
        if (i >= LK_CLOUD)
        {   /* 0.1.23: the Epoch ball's effects on our spawnable round; 0.1.27: every plasma field kind wears them */
            const HfProjectileSettings* e = (const HfProjectileSettings*)hf->projectile_row(TL_CLOUD_LOOK);
            int fromRow = e != NULL && e->type == TL_CLOUD_LOOK && (e->spawn_effect != 0 || e->flight_effect != 0);
            p->spawn_effect = fromRow ? e->spawn_effect : TL_CLOUD_FX_MAIN; p->flight_effect = fromRow ? e->flight_effect : TL_CLOUD_FX_TRAIL;
            p->drag = i == LK_ZAP || i == LK_SURGE ? 0.0f : TL_WISP_DRAG;
            p->gravity = i == LK_RISE ? TL_WISP_RISE : i == LK_SAG ? TL_WISP_SAG : 0.0f;
            hf->log(mod, "%s: wears the Epoch ball's effects %016llx / %016llx (%s): %.1f m/s, %.2f s, drag %.2f, gravity %.2f", kLookName[i],
                (unsigned long long)p->spawn_effect, (unsigned long long)p->flight_effect, fromRow ? "read from projectile 193" : "as 0.1.22 logged them",
                (double)p->velocity, (double)p->lifetime, (double)p->drag, (double)p->gravity);
        }
        if (i != LK_BOLT && i != LK_PLASMA && i != LK_LINE) RowQuiet(mod, p, kLookName[i]);   /* those three fly with the shot */
        ok++;
    }
    g_lookReady = ok > 0;
    /* the lingering pulse: the Railgun's rows as copied, then small numbers, no blast, piercing like the shot */
    HfDamageInfo* ld = g_lingerDamage ? (HfDamageInfo*)hf->damage_row(g_lingerDamage) : NULL;
    HfProjectileSettings* lp = g_lingerRound ? (HfProjectileSettings*)hf->projectile_row(g_lingerRound) : NULL;
    if (ld != NULL && lp != NULL && ld->id == g_lingerDamage && lp->type == g_lingerRound)
    {
        ld->standard_damage = TL_LINGER_DMG; ld->durable_damage = TL_LINGER_DURABLE; ld->demolition = 0;
        for (int lane = 0; lane < 4; lane++) ld->armor_penetration[lane] = TL_LINGER_AP;
        if (TL_ROUNDS_HIDDEN) { lp->spawn_effect = 0; lp->flight_effect = 0; }   /* 0.1.20: the pulse is felt, not seen as needles */
        lp->velocity = TL_SPEED; lp->lifetime = TL_LIFETIME; lp->lifetime_variance = 0.0f; lp->gravity = 0.0f; lp->ricochets = 0;
        lp->impact_explosion = 0; lp->expiry_explosion = 0; lp->penetration_slowdown = g_pen[0];
        RowQuiet(mod, lp, "lingering round");
        hf->log(mod, "lingering beam: pulse every %.2f s while the lance hangs: %d / %d durable, AP %d, %d rounds a pulse (the plasma field is the look)",
            (double)TL_LINGER_TICK_S, TL_LINGER_DMG, TL_LINGER_DURABLE, TL_LINGER_AP, 1 + TL_LINGER_RING);
    }
    else { if (TL_LINGER) hf->log(mod, "lingering beam: its rows do not read: no lingering damage"); g_lingerRound = 0; }
    HfDamageInfo* pd = g_p2Damage ? (HfDamageInfo*)hf->damage_row(g_p2Damage) : NULL;
    HfProjectileSettings* pp = g_p2Round ? (HfProjectileSettings*)hf->projectile_row(g_p2Round) : NULL;
    if (pd != NULL && pp != NULL && pd->id == g_p2Damage && pp->type == g_p2Round && lp != NULL)
    {   /* 0.1.21 the second phase: the lingering pulse's round, its own numbers */
        pd->standard_damage = TL_P2_DMG; pd->durable_damage = TL_P2_DURABLE; pd->demolition = 0;
        for (int lane = 0; lane < 4; lane++) pd->armor_penetration[lane] = TL_P2_AP;
        if (TL_ROUNDS_HIDDEN) { pp->spawn_effect = 0; pp->flight_effect = 0; }
        pp->velocity = TL_SPEED; pp->lifetime = TL_LIFETIME; pp->lifetime_variance = 0.0f; pp->gravity = 0.0f; pp->ricochets = 0;
        pp->impact_explosion = 0; pp->expiry_explosion = 0; pp->penetration_slowdown = g_pen[0];
        RowQuiet(mod, pp, "second phase round");
        hf->log(mod, "second phase: the first lingering pulse: %d hits per enemy of %d / %d durable, AP %d (~%d to soft parts)",
            TL_P2_HITS, TL_P2_DMG, TL_P2_DURABLE, TL_P2_AP, TL_P2_HITS * TL_P2_DMG);
    }
    else { if (TL_P2) hf->log(mod, "second phase: its rows do not read: off"); g_p2Round = 0; }
    hf->log(mod, "lance fx: %d of %d kinds ready (no damage, no blast): %d bolts + plasma round the lance, plasma field every %.0f m to %.0f m for %.1f s, %d haze puffs",
        ok, LK_N, 1 + TL_FX_RING, (double)TL_FIELD_STEP, (double)TL_WAKE_RANGE, (double)TL_FIELD_LIFE_S, TL_HAZE_N);
}

/* each second until both are in: the Quasar's and the Scorcher's packages */
static void LookWarm(HfMod* mod, ULONGLONG now)
{
    const HfApi* hf = HF_API(mod);
    static ULONGLONG last; static int state[2], said[2];
    if (!TL_LANCE_FX || !g_lookReady || now - last < 1000u) return;
    last = now;
    for (int k = 0; k < 2; k++)
    {
        if (state[k] == HF_PACKAGE_RESIDENT) continue;
        state[k] = hf->load_package(mod, kLookPkg[k]);
        if (state[k] == HF_PACKAGE_RESIDENT || said[k] < 2) { said[k]++; hf->log(mod, "lance fx: package %016llx state %d%s", (unsigned long long)kLookPkg[k], state[k],
            state[k] == HF_PACKAGE_RESIDENT ? " (in)" : ""); }
    }
}

static unsigned g_lookSeed = 0x5EEDu;
static float LookRand(void) { g_lookSeed = g_lookSeed * 1664525u + 1013904223u; return (float)(g_lookSeed >> 8) / 16777216.0f; }
/* 1: this look cannot hurt anything: our type, our damage row, no blast, and that row is all zeros. Read before every ghost */
static int LookHarmless(HfMod* mod, int k)
{
    static const uint8_t none[sizeof(HfDamageInfo)]; const HfApi* hf = HF_API(mod);
    if (g_look[k] == 0 || g_lookDamage == 0) return 0;
    const HfProjectileSettings* p = (const HfProjectileSettings*)hf->projectile_row(g_look[k]); const HfDamageInfo* d = (const HfDamageInfo*)hf->damage_row(g_lookDamage);
    return p != NULL && p->type == g_look[k] && p->damage == g_lookDamage && p->impact_explosion == 0 && p->expiry_explosion == 0 &&
           d != NULL && d->id == g_lookDamage && memcmp((const uint8_t*)d + 4, none, sizeof *d - 4) == 0;
}
/* a joined machine's look round (Backhand's ghosts, played 12-26): the shooter's Helldiver fires it, so it never meets its own body */
static int LookGhost(HfMod* mod, int k, V3 at, V3 dir)
{
    uintptr_t sys = (uintptr_t)hf_global_ProjectileSystem(mod); uint8_t running = 0; HfFn_FireProjectile fire = hf_fn_FireProjectile(mod);
    uint32_t shooter = (uint32_t)g_avatarS[g_who];
    if (shooter == 0 || fire == NULL || !g_net.packages || !LookHarmless(mod, k) || !Rd(mod, sys + 0x28u, &running, 1) || running != 1) return 0;
    V3 u = vnorm(dir); float pos[3] = {at.x, at.y, at.z}, d[3] = {u.x, u.y, u.z};
    if (!tl_fin(pos, 3) || !tl_fin(d, 3) || fabsf(vdot(u, u) - 1.0f) > 0.01f) return 0;
    fire((void*)sys, g_look[k], pos, d, shooter, 0, 0);
    return 1;
}
static int LookFire(const HfApi* hf, HfMod* mod, int k, V3 at, V3 dir)
{
    if (g_look[k] == 0) return 0;
    if (NetJoined()) return LookGhost(mod, k, at, dir);
    float pos[3] = {at.x, at.y, at.z}, d[3] = {dir.x, dir.y, dir.z};
    int res = hf->spawn_projectile(mod, g_look[k], pos, d);
    return res == (int)HF_ACT_DONE || res == (int)HF_ACT_REQUESTED;
}

/* 0.1.27 the plasma field (config.h TL_FIELD_*): spots along the line that boil curling wisps, zap to their neighbours, carry
 * surges racing down the line, and die one by one. Look only. Runs from the shot (t = 0) on the game thread's tick. */
static struct { V3 at; float born, dies, next; } g_spotS[TL_SEATS][TL_FIELD_SPOTS];
#define g_spot (g_spotS[g_who])
static struct { int on, n, wisps, zaps, surges; long shot; float t, end, zapNext, surgeNext; V3 from, dir, right, up; } g_fieldS[TL_SEATS];
#define g_field (g_fieldS[g_who])
static V3 LookRandDir(void) { V3 o = v3(LookRand() - 0.5f, LookRand() - 0.5f, LookRand() - 0.5f); return vdot(o, o) > 1e-6f ? vnorm(o) : v3(0, 0, 1); }
static void FieldStart(long shot, V3 from, V3 dir, V3 right, V3 up, float stop)
{
    memset(&g_field, 0, sizeof g_field);
    float reach = stop < TL_WAKE_RANGE ? stop : TL_WAKE_RANGE;
    int n = (int)(reach / TL_FIELD_STEP); if (n > TL_FIELD_SPOTS) n = TL_FIELD_SPOTS; if (n < 1) n = 1;
    for (int i = 0; i < n; i++)
    {
        float dist = TL_FIELD_STEP * (float)(i + 1); if (dist > reach) dist = reach;
        float a = 6.2831853f * LookRand(), rc = TL_CLOUD_SPREAD * sqrtf(LookRand());
        g_spot[i].at = vadd(vadd(from, vmul(dir, dist)), vmul(vadd(vmul(right, cosf(a)), vmul(up, sinf(a))), rc));
        g_spot[i].born = dist / TL_LANCE_SPEED;
        g_spot[i].dies = g_spot[i].born + TL_FIELD_LIFE_S - TL_COLLAPSE_S * LookRand();
        g_spot[i].next = g_spot[i].born;
        if (g_spot[i].dies > g_field.end) g_field.end = g_spot[i].dies;
    }
    g_field.on = 1; g_field.n = n; g_field.shot = shot; g_field.from = from; g_field.dir = dir; g_field.right = right; g_field.up = up;
    g_field.zapNext = 0.2f; g_field.surgeNext = 0.3f + 0.4f * LookRand();
}
static int FieldWisp(const HfApi* hf, HfMod* mod, V3 at)
{
    static const int kind[3] = {LK_CLOUD, LK_RISE, LK_SAG};
    int k = kind[(int)(LookRand() * 2.999f)];
    if (g_look[k] == 0) k = LK_CLOUD;
    V3 o = LookRandDir();
    return LookFire(hf, mod, k, vadd(at, vmul(o, TL_WISP_JITTER * LookRand())), vnorm(vadd(o, vmul(g_field.up, 0.3f))));
}
static int SpotLive(int i, float t) { return i >= 0 && i < g_field.n && t >= g_spot[i].born && t < g_spot[i].dies; }
static void LookWakeTick(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod);
    if (!g_field.on) return;
    if (!g_lookReady || !LookCan(hf)) { g_field.on = 0; return; }
    float t = (g_field.t += dt);
    for (int i = 0; i < g_field.n; i++)   /* boil (+ a pop of two as the lance lights the spot) */
    {
        if (!SpotLive(i, t) || t < g_spot[i].next) continue;
        int first = g_spot[i].next == g_spot[i].born;
        g_spot[i].next += TL_BOIL_EVERY_S * (0.75f + 0.5f * LookRand());
        if (LookRand() >= tl_field_keep(t, g_spot[i].dies, TL_COLLAPSE_S)) continue;
        g_field.wisps += FieldWisp(hf, mod, g_spot[i].at);
        if (first) g_field.wisps += FieldWisp(hf, mod, g_spot[i].at);
    }
    while (g_look[LK_ZAP] && t >= g_field.zapNext)   /* zaps: spot to neighbour */
    {
        g_field.zapNext += TL_ZAP_EVERY_S;
        if (LookRand() >= TL_ZAP_CHANCE || g_field.n < 2) continue;
        int i = (int)(LookRand() * ((float)g_field.n - 0.001f)), j = LookRand() < 0.5f ? i - 1 : i + 1;
        if (!SpotLive(j, t)) j = 2 * i - j;
        if (!SpotLive(i, t) || !SpotLive(j, t) || LookRand() >= tl_field_keep(t, g_spot[i].dies, TL_COLLAPSE_S)) continue;
        V3 at = vadd(g_spot[i].at, vmul(LookRandDir(), 0.3f * LookRand())), to = vadd(g_spot[j].at, vmul(LookRandDir(), 0.5f * LookRand()));
        V3 d = vsub(to, at);
        if (vdot(d, d) > 1e-4f) g_field.zaps += LookFire(hf, mod, LK_ZAP, at, vnorm(d));
    }
    if (g_look[LK_SURGE] && t >= g_field.surgeNext)   /* surges down the line, while the near end still burns full */
    {
        g_field.surgeNext += TL_SURGE_MIN_S + (TL_SURGE_MAX_S - TL_SURGE_MIN_S) * LookRand();
        if (SpotLive(0, t) && tl_field_keep(t, g_spot[0].dies, TL_COLLAPSE_S) >= 1.0f)
            for (int k = 0; k < TL_SURGE_N; k++)
            {
                float a = 6.2831853f * LookRand(), r = 0.6f * LookRand();
                V3 at = vadd(vadd(g_field.from, vmul(g_field.dir, 2.0f)), vmul(vadd(vmul(g_field.right, cosf(a)), vmul(g_field.up, sinf(a))), r));
                g_field.surges += LookFire(hf, mod, LK_SURGE, at, vnorm(vadd(g_field.dir, vmul(LookRandDir(), 0.03f))));
            }
    }
    if (t >= g_field.end)
    {
        static int lines;
        if (lines++ < 10) hf->log(mod, "plasma field: shot %ld: %d spots, %d wisps, %d zaps, %d surges over %.1f s", g_field.shot, g_field.n, g_field.wisps, g_field.zaps,
            g_field.surges, (double)t);
        if (lines <= 10 && g_qState == 1) hf->log(mod, "quiet: %ld landings after the shots so far, %ld of them played without sound", (long)g_qLanded, (long)g_qMuted);
        g_field.on = 0;
    }
}

/* 0.1.14 the lingering beam: pulses down the line while the lance hangs and fades (window: tl_linger_window) */
static struct { int on, done; float t, t0, t1, stop; V3 from, dir, right, up; } g_lingerS[TL_SEATS];
#define g_linger (g_lingerS[g_who])
static volatile LONG g_lingerPulseS[TL_SEATS];
#define g_lingerPulse (g_lingerPulseS[g_who])                 /* pulse number: OnDamagePre keeps one hit per enemy per pulse */
static volatile LONG64 g_lingerUntilS[TL_SEATS];
#define g_lingerUntil (g_lingerUntilS[g_who])               /* GetTickCount64 until which hits on the line are the pulses' */
static void LingerStart(V3 from, V3 dir, V3 right, V3 up, float stop)
{
    if (!TL_LINGER || g_lingerRound == 0) return;
    memset(&g_linger, 0, sizeof g_linger);
    g_linger.on = 1; g_linger.from = from; g_linger.dir = dir; g_linger.right = right; g_linger.up = up; g_linger.stop = stop;
    tl_linger_window(stop, TL_LANCE_SPEED, TL_LANCE_HOLD_S, TL_LANCE_FADE_S, (float)TL_DEDUP_MS / 1000.0f, &g_linger.t0, &g_linger.t1);
    if (g_linger.t1 < g_linger.t0 + TL_LINGER_LAST_S) g_linger.t1 = g_linger.t0 + TL_LINGER_LAST_S;   /* 0.1.26: the damage lasts as the clouds do */
}
static int LingerHit(int who, ULONGLONG now) { return TL_LINGER && (LONG64)now < InterlockedCompareExchange64(&g_lingerUntilS[who], 0, 0); }
static void LookLingerTick(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod);
    if (!g_linger.on || !LookCan(hf)) return;
    g_linger.t += dt;
    int due = tl_linger_pulses(g_linger.t, g_linger.t0, g_linger.t1, TL_LINGER_TICK_S);
    static int lines;
    while (g_linger.done < due)
    {
        g_linger.done++;
        LONG pulse = InterlockedIncrement(&g_lingerPulse);
        uint32_t round = g_linger.done == 1 && g_p2Round != 0 ? g_p2Round : g_lingerRound;   /* 0.1.21: the first pulse is the second phase */
        if (round == g_p2Round) InterlockedExchange(&g_p2Pulse, pulse);
        InterlockedExchange64(&g_lingerUntil, (LONG64)GetTickCount64() + 400);   /* 2000 m/s over 400 m = 0.2 s, + late frames */
        if (NetJoined()) continue;                             /* 0.1.37: the host fires the pulses; here only their moment is kept (your own Helldiver is safe from them) */
        float pos[3], d[3] = {g_linger.dir.x, g_linger.dir.y, g_linger.dir.z}; int out = 0, asked = 1 + TL_LINGER_RING;
        if (TL_P2_RINGS != 0 && round == g_p2Round)
        {   /* 0.1.22: the second phase covers the whole drawn width: a core + rings out to the edge ring */
            static const int kN[3] = {8, 12, 18}; static const float kRr[3] = {0.7f, 1.35f, TL_WIDE_R_EDGE};
            asked = 1;
            for (int ring = -1; ring < 3; ring++)
                for (int k = 0; k < (ring < 0 ? 1 : kN[ring]); k++)
                {
                    float a = ring < 0 ? 0.0f : 6.2831853f * ((float)k + 0.5f * (float)(ring & 1)) / (float)kN[ring];
                    float r = ring < 0 ? 0.0f : kRr[ring];
                    V3 at = vadd(g_linger.from, vmul(vadd(vmul(g_linger.right, cosf(a)), vmul(g_linger.up, sinf(a))), r));
                    pos[0] = at.x; pos[1] = at.y; pos[2] = at.z;
                    int res = hf->spawn_projectile(mod, round, pos, d); out += res == (int)HF_ACT_DONE || res == (int)HF_ACT_REQUESTED;
                    if (ring >= 0) asked++;
                }
        }
        else for (int k = 0; k <= TL_LINGER_RING; k++)
        {
            float a = 6.2831853f * (float)k / (float)TL_LINGER_RING + 0.4f * (float)g_linger.done;
            V3 at = k == 0 ? g_linger.from : vadd(g_linger.from, vmul(vadd(vmul(g_linger.right, cosf(a)), vmul(g_linger.up, sinf(a))), TL_LINGER_R));
            pos[0] = at.x; pos[1] = at.y; pos[2] = at.z;
            int res = hf->spawn_projectile(mod, round, pos, d); out += res == (int)HF_ACT_DONE || res == (int)HF_ACT_REQUESTED;
        }
        if (lines++ < 16) hf->log(mod, "lingering beam: pulse %d at %.2f s: %d of %d rounds out%s", g_linger.done, (double)g_linger.t, out, asked,
            round == g_p2Round ? " (the SECOND PHASE)" : "");
    }
    if (g_linger.t >= g_linger.t1) g_linger.on = 0;
}

/* a shot: the bolts and the plasma core leave the muzzle with the lance; the wake follows its head */
static void LookShot(HfMod* mod, long shot, V3 muzzle, V3 dir, V3 up, float stop)
{
    const HfApi* hf = HF_API(mod);
    static int lines;
    if (!TL_LANCE_FX || !g_lookReady || !LookCan(hf)) return;
    V3 right = vnorm(vcross(dir, up)); up = vnorm(vcross(right, dir));
    int out = LookFire(hf, mod, LK_BOLT, muzzle, dir) + LookFire(hf, mod, LK_PLASMA, muzzle, dir), n = 2;
    for (int k = 0; k < TL_FX_RING; k++, n++)
    {
        float a = 6.2831853f * (float)k / (float)TL_FX_RING + 0.785f;
        V3 off = vmul(vadd(vmul(right, cosf(a)), vmul(up, sinf(a))), TL_FX_RING_R);
        out += LookFire(hf, mod, LK_BOLT, vadd(muzzle, off), dir);
    }
    for (int ring = 0; ring < 2; ring++)   /* 0.1.20 the plasma river: soft Scorcher plasma at the hit radii, flying with the lance */
    {
        int cnt = ring ? TL_RIVER_OUTER : TL_RIVER_MID; float rr = ring ? TL_WIDE_R_OUTER : TL_WIDE_R_MID;
        for (int k = 0; k < cnt; k++, n++)
        {
            float a = 6.2831853f * ((float)k + 0.5f * (float)ring) / (float)cnt;
            out += LookFire(hf, mod, LK_PLASMA, vadd(vadd(muzzle, vmul(dir, TL_FX_AHEAD)), vmul(vadd(vmul(right, cosf(a)), vmul(up, sinf(a))), rr)), dir);
        }
    }
    if (TL_HAZE_LINE) { out += LookFire(hf, mod, LK_LINE, muzzle, dir); n++; }
    FieldStart(shot, muzzle, dir, right, up, stop);   /* 0.1.27 the plasma field (was the wake's hanging clouds) */
    LingerStart(vadd(muzzle, vmul(dir, TL_WIDE_AHEAD)), dir, right, up, stop - TL_WIDE_AHEAD);   /* 0.1.25: from where the side rounds start */
    if (lines++ < 10) hf->log(mod, "lance fx: shot %ld: %d of %d rounds out round our lance (%s); plasma field %d spots", shot, out, n, out == n ? "fine" : hf->last_log(mod), g_field.n);
}

/* after a shot: heat haze rising off the gun's back end (gun world matrix W, rows = axes, row 3 = place) */
static void LookHaze(HfMod* mod, const float* W)
{
    const HfApi* hf = HF_API(mod);
    if (!TL_LANCE_FX || !g_lookReady || !LookCan(hf) || g_look[LK_HAZE] == 0) return;
    static const float spots[3][3] = {{0.0f, -0.46f, 0.30f}, {0.06f, -0.36f, 0.29f}, {-0.05f, -0.40f, 0.29f}};
    int out = 0;
    for (int k = 0; k < TL_HAZE_N && k < 3; k++)
    {
        V3 at = XPt(W, v3(spots[k][0], spots[k][1], spots[k][2]));
        V3 d = vnorm(v3(0.15f * (LookRand() - 0.5f), 0.15f * (LookRand() - 0.5f), 1.0f));   /* world up (z) */
        out += LookFire(hf, mod, LK_HAZE, at, d);
    }
    static int lines; if (lines++ < 6) hf->log(mod, "lance fx: heat haze: %d of %d puffs off the back end", out, TL_HAZE_N < 3 ? TL_HAZE_N : 3);
}
