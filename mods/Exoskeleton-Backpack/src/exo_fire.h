/* 1.0.9: the burnt pack's fire, followed to your health. Says only: reads the game, changes nothing.
 * The co-op play of 12-27: the friend's log had the host's fire arrive 11 times and no burn damage at all, and nothing in
 * the log said where it stopped. So, alone, hosting or joined, for the first fires of each burn-out: what the game was
 * given (amount, who caused it, whether a player is named), the burn it wrote for you, and a second later your health and
 * the burn hits that came. 1.0.10: and the one check left between the fire resistance (asked once per fire, and once more
 * per burn hit) and the burn itself: ApplyStatus (0x69A468 -> 0x91E410) puts no burn on a Helldiver whose damage-over-time
 * setting is 0 (two bits per damage kind, health manager +0x1060 stride 0x1C, +0x10; kind 2). It looks at the target only,
 * so it would stop your own fire like the host's. A hit listed with your health unmoved: the game refused the hit. No hit: the burn never ran.
 * 1.0.11: a few ordinary fires on you in each mission as well, pack or no pack, in the same words ("ordinary fire N"), to
 * hold next to ours: those that start a burn, and up to FIRE_WEAK that do not (a small amount only adds up).
 * Read in game.dll 25480438: the status manager [game+0x3326620], map +0x12C0, states +0x12E8 stride 0x1228: +0x984 burns,
 * each 0x20 from +0x1008 (+0 the status). Health as HellForge's own ActHealthOf. Included by exo_k.c before StatusDetour. */
#define FIRE_SEEN 5
#define FIRE_AFTER 0.95          /* the look at your health, before the next fire (over_fire 1.0) */
#define FIRE_WEAK 2              /* ordinary fires that started no burn: this many a mission .. */
#define FIRE_GAP 2.0             /* .. and this far apart (a flamethrower asks many times a second) */
typedef struct { volatile LONG ready; uint32_t a4, cause, peer, from; float amount; int before, after, lets; int32_t health; } FireSeen;
typedef struct { FireSeen seen[FIRE_SEEN]; volatile LONG n; int said, looked; double at[FIRE_SEEN]; LONG hitsAt[FIRE_SEEN]; } FireList;
static FireList g_fireOwn, g_fireOther;             /* the fires of this burn-out; the ordinary ones of this mission */
static volatile LONG g_fireWatch;                   /* 1 while your burnt pack is on you */
static volatile LONG g_fireHits, g_fireHurt;        /* burn hits on you, and their amounts together */
static volatile LONG g_fireWeak;
static volatile double g_fireWeakAt = -100.0;
static int g_fireLines;
static LONG g_fireHits0, g_fireHurt0;
static int32_t g_fireHealth0;

/* Your health now; -1 it does not read. */
static int32_t FireHealth(uint32_t who)
{
    uintptr_t m, list, d, records; uint32_t i;
    if (!g_game || !who || !Ptr(g_game + 0x3326688u, &m) || !Map(m + 0x1030, who, &i) || i >= U32(m + 0x1020, 0) || !Ptr(m + 0x1048, &list) ||
        !Ptr(list + (uintptr_t)i * 8, &d) || U32(d + 8, 0) != who || !Ptr(m + 0x1058, &records)) return -1;
    return (int32_t)U32(records + (uintptr_t)i * 0x1B8 + 0x14, 0xFFFFFFFFu);
}
/* Whether damage over time gets through to you: the game's setting for damage kind 2, 0 .. 3; 0 none; -1 it does not read. */
static int FireLets(uint32_t who)
{
    uintptr_t m, more; uint32_t i, v;
    if (FireHealth(who) < 0 || !Ptr(g_game + 0x3326688u, &m) || !Map(m + 0x1030, who, &i) || !Ptr(m + 0x1060, &more) || !Rd(more + (uintptr_t)i * 0x1C + 0x10, &v, 4)) return -1;
    return (int)(v >> 4 & 3u);
}
/* The fires burning on you by the status manager's own list; -1 it does not read. */
static int FireBurns(uint32_t who)
{
    uintptr_t m, states; uint32_t i;
    if (!g_game || !who || !Ptr(g_game + 0x3326620u, &m) || !Map(m + 0x12C0, who, &i) || i >= 65536u || !Ptr(m + 0x12E8, &states)) return -1;
    uintptr_t s = states + (uintptr_t)i * 0x1228;
    uint32_t n = U32(s + 0x984, 0xFFFFFFFFu); int fires = 0;
    if (n > 16) return -1;
    for (uint32_t k = 0; k < n; k++) fires += U32(s + 0x1008 + k * 0x20u, 0) == HF_STATUS_FIRE;
    return fires;
}
/* Around the game's own call (StatusDetour, any thread): what it was given and what was there before; 0: not wanted. */
static int FireBefore(FireSeen* f, uint32_t who, uint32_t a4, float amount, uint32_t cause, uintptr_t peer, uintptr_t from)
{
    if ((g_fireWatch ? g_fireOwn.n : g_fireOther.n) >= FIRE_SEEN) { if (g_fireWatch) InterlockedIncrement(&g_fireOwn.n); return 0; }
    f->a4 = a4; f->amount = amount; f->cause = cause; f->peer = peer != 0; f->from = from > g_game && from - g_game < 0x8000000u ? (uint32_t)(from - g_game) : 0;
    f->before = FireBurns(who); f->lets = FireLets(who); f->health = FireHealth(who);
    return 1;
}
static void FireDone(FireSeen* f, uint32_t who)
{
    FireList* l = g_fireWatch ? &g_fireOwn : &g_fireOther;
    f->after = FireBurns(who);
    if (l == &g_fireOther && f->after <= f->before)
    {
        if (g_fireWeak >= FIRE_WEAK || g_elapsed - g_fireWeakAt < FIRE_GAP) return;
        g_fireWeakAt = g_elapsed; InterlockedIncrement(&g_fireWeak);
    }
    LONG n = InterlockedIncrement(&l->n) - 1;
    if (n < 0 || n >= FIRE_SEEN) return;
    FireSeen* s = &l->seen[n];
    f->ready = 0; *s = *f; InterlockedExchange(&s->ready, 1);
}
/* HF_ON_DAMAGE comes before the game decides on the hit, so a refused one counts too: the health tells. */
static void FireHit(uint32_t kind, uint32_t element, int32_t amount)
{
    if (kind == 2 && element == 1) { InterlockedIncrement(&g_fireHits); InterlockedExchangeAdd(&g_fireHurt, amount); }
}
static const char* FireWho(uint32_t cause, uint32_t who)
{
    return cause == who ? "you" : !cause || cause == 0xFFFFFFFFu ? "nobody" : cause == g_packEntity ? "your pack" : ResourceOf(cause) == EXO_AVATAR ? "another Helldiver" : "something else";
}
static void FireClear(FireList* l) { for (int i = 0; i < FIRE_SEEN; i++) l->seen[i].ready = 0; l->n = 0; l->said = l->looked = 0; }
/* One list's next words: a fire as it came, and what it did a second later. */
static void FireSay(FireList* l, const char* name, uint32_t who)
{
    if (l->said < FIRE_SEEN && l->seen[l->said].ready)
    {
        FireSeen* f = &l->seen[l->said];
        l->at[l->said] = g_elapsed; l->hitsAt[l->said] = g_fireHits;
        if (g_fireLines++ < 80) Log("%s %d: the game puts fire on you: amount %.1f, argument %u, caused by %s, %s; burns on you %d -> %d, health %d, damage over time setting %d%s; from game.dll+0x%X", name, l->said + 1,
            (double)f->amount, f->a4, FireWho(f->cause, who), f->peer ? "a player named" : "no player named", f->before, f->after, f->health, f->lets, f->lets == 0 ? " (0: the game puts no burn on you)" : "", f->from);
        l->said++;
    }
    if (l->looked < l->said && g_elapsed - l->at[l->looked] >= FIRE_AFTER)
    {
        int i = l->looked++; int32_t now = FireHealth(who);
        if (g_fireLines++ < 80) Log("%s %d: %.1f s later: health %d -> %d, burn hits %ld, burns on you %d", name, i + 1, g_elapsed - l->at[i], l->seen[i].health, now, (long)(g_fireHits - l->hitsAt[i]), FireBurns(who));
    }
}
/* The game thread, every update in a mission; `on`: your burnt pack is on your back. */
static void FireTick(int on, uint32_t who)
{
    if (on && !g_fireWatch)
    {
        FireClear(&g_fireOwn);
        g_fireHits0 = g_fireHits; g_fireHurt0 = g_fireHurt; g_fireHealth0 = FireHealth(who);
        InterlockedExchange(&g_fireWatch, 1);
    }
    FireSay(&g_fireOwn, "fire proof", who);
    FireSay(&g_fireOther, "ordinary fire", who);
    if (!on && g_fireWatch)
    {
        InterlockedExchange(&g_fireWatch, 0);
        if (g_fireLines++ < 80) Log("fire proof: the burnt pack is off: fire put on you %ld time(s), burn hits %ld (%ld together), health %d -> %d", (long)g_fireOwn.n, (long)(g_fireHits - g_fireHits0), (long)(g_fireHurt - g_fireHurt0), g_fireHealth0, FireHealth(who));
    }
}
static void FireReset(void)
{
    InterlockedExchange(&g_fireWatch, 0); InterlockedExchange(&g_fireWeak, 0);
    FireClear(&g_fireOwn); FireClear(&g_fireOther); g_fireWeakAt = -100.0; g_fireLines = 0;
}
