/* 0.1.38: what comes AFTER the shot makes no sound (co-op 12-27: "after a shot the sound keeps echoing"), and still shows its puffs (user 12-27: "find a fix").
 *
 * The lingering rounds, the second phase and the plasma field are copies of stock rounds and brought those rounds' sounds along: five rounds every
 * half second for six seconds. The sounds on the way are words of our own rows (+0xC8 crack, +0xCC bounce, +0xD0 / +0xD4 flight, +0xDC later): zero.
 * The landing is a surface effect (row +0xA8 / +0xAC): ONE number for puff and sound, a table row of the game's, so it is not ours to edit. Instead:
 *   a landing of one of these rounds   game+0x13B2BE0 (hits) / +0x13B0BD0 (goes through water, leaves): its place is noted
 *   the effect is played at that place game+0x13C9270 (ground, walls, bodies) / +0x93C580 (creatures, some frames later, from a queue): it gets a copy
 *                                      of its own effect record with the two sound words zero. Puff, decal and everything else as the game made it.
 * Any of the four not in: none is used, the landing numbers of our rows go to 0 instead (silent, no puffs). The shot itself is not touched at all. */
#define Q_HIT 0x13B2BE0u
#define Q_HIT_PIN "48 8B C4 55 53 56 57 41 54 41 55 41 57 48 8D A8 68 FE FF FF 48 81 EC 60 02 00 00"
#define Q_THROUGH 0x13B0BD0u
#define Q_THROUGH_PIN "48 89 5C 24 10 55 56 57 41 54 41 55 41 56 41 57 48 81 EC E0 00 00 00 4C 8B B4 24 50"
#define Q_PLAY 0x13C9270u
#define Q_PLAY_PIN "4C 8B DC 55 56 41 55 41 56 41 57 49 8D AB 18 FF FF FF 48 81 EC C0 01 00 00 45 0F 29"
#define Q_BODY 0x93C580u
#define Q_BODY_PIN "48 8B C4 48 89 58 08 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 E8 FD FF FF 48 81 EC"
#define Q_SLOT_TYPE 0xE5040u     /* in the projectile system: each live round's type, by its slot */
#define Q_PLACES 256
#define Q_KEEP_MS 1000u          /* creature hits wait in a queue (16 a frame) */
#define Q_NEAR 0.05f             /* m */
#define Q_RECORD 0x38            /* the effect record's size; +0x10 its sound, +0x14 its looping sound's end */
/* the stack arguments as raw 8-byte slots: passed on bit by bit */
typedef void (*QHitFn)(uintptr_t sys, const float* hit, uintptr_t c, uintptr_t d, uint64_t round, uint64_t dir, uint64_t stopped, uint64_t slot);
typedef uint64_t (*QThroughFn)(uintptr_t sys, const float* hit, uintptr_t c, uint64_t slot, uint64_t e, uint64_t f, uint64_t g, uint64_t h);
typedef uintptr_t (*QPlayFn)(uintptr_t sys, uintptr_t out, const uint8_t* effect, const float* world, uint64_t e, uint64_t f, uint64_t g, uint64_t h, uint64_t i);
typedef void (*QBodyFn)(uintptr_t sys, uint64_t entity, const uint8_t* effect, uint64_t d, uint64_t dir, const float* at, uint64_t g, uint64_t h, uint64_t i, uint64_t j);
static QHitFn g_qHit; static QThroughFn g_qThrough; static QPlayFn g_qPlay; static QBodyFn g_qBody;
static uint8_t g_qType[1024];                                          /* 1: a round of ours that comes after the shot */
static struct { float x, y, z; ULONGLONG t; } g_qAt[Q_PLACES];
static volatile LONG g_qNext, g_qState, g_qLanded, g_qMuted;           /* state 0 not tried, 1 on, -1 off */
static volatile LONG64 g_qLast;                                        /* when one of ours last landed */

static void QuietNote(uintptr_t sys, uint64_t slot, const float* hit, int body)
{
    uint32_t s = (uint32_t)slot, type; if (g_qState != 1 || s >= 4096u) return;
    memcpy(&type, (const void*)(sys + Q_SLOT_TYPE + (uintptr_t)s * 4u), 4);
    if (type >= sizeof g_qType || !g_qType[type]) return;
    ULONGLONG now = GetTickCount64(); InterlockedIncrement(&g_qLanded);
    for (int k = 0; k <= body; k++)
    {   /* the place itself (hit +0x34); a creature's hit is queued a quarter of (+0x88) before it */
        LONG n = InterlockedIncrement(&g_qNext) & (Q_PLACES - 1); float x = hit[13], y = hit[14], z = hit[15];
        if (k) { x -= hit[34] * 0.25f; y -= hit[35] * 0.25f; z -= hit[36] * 0.25f; }   /* only then: the vector may be rubbish for a hit on the ground */
        g_qAt[n].x = x; g_qAt[n].y = y; g_qAt[n].z = z; g_qAt[n].t = now;
    }
    InterlockedExchange64(&g_qLast, (LONG64)now);
}
static int QuietHere(float x, float y, float z)
{
    ULONGLONG now = GetTickCount64();
    if (g_qState != 1 || g_qLast == 0 || now - (ULONGLONG)g_qLast > Q_KEEP_MS) return 0;
    for (int i = 0; i < Q_PLACES; i++)
        if (g_qAt[i].t && now - g_qAt[i].t <= Q_KEEP_MS && fabsf(g_qAt[i].x - x) < Q_NEAR && fabsf(g_qAt[i].y - y) < Q_NEAR && fabsf(g_qAt[i].z - z) < Q_NEAR) return 1;
    return 0;
}
static const uint8_t* QuietCopy(const uint8_t* effect, uint8_t* copy)
{
    memcpy(copy, effect, Q_RECORD); memset(copy + 0x10, 0, 8); InterlockedIncrement(&g_qMuted); return copy;
}
static void QuietHit(uintptr_t sys, const float* hit, uintptr_t c, uintptr_t d, uint64_t round, uint64_t dir, uint64_t stopped, uint64_t slot)
{
    QuietNote(sys, slot, hit, 1); g_qHit(sys, hit, c, d, round, dir, stopped, slot);
}
static uint64_t QuietThrough(uintptr_t sys, const float* hit, uintptr_t c, uint64_t slot, uint64_t e, uint64_t f, uint64_t g, uint64_t h)
{
    uint64_t r = g_qThrough(sys, hit, c, slot, e, f, g, h);
    if ((uint8_t)r) QuietNote(sys, slot, hit, 0);
    return r;
}
static uintptr_t QuietPlay(uintptr_t sys, uintptr_t out, const uint8_t* effect, const float* world, uint64_t e, uint64_t f, uint64_t g, uint64_t h, uint64_t i)
{
    uint8_t copy[Q_RECORD];
    if (QuietHere(world[12], world[13], world[14])) effect = QuietCopy(effect, copy);
    return g_qPlay(sys, out, effect, world, e, f, g, h, i);
}
static void QuietBody(uintptr_t sys, uint64_t entity, const uint8_t* effect, uint64_t d, uint64_t dir, const float* at, uint64_t g, uint64_t h, uint64_t i, uint64_t j)
{
    uint8_t copy[Q_RECORD];
    if (QuietHere(at[0], at[1], at[2])) effect = QuietCopy(effect, copy);
    g_qBody(sys, entity, effect, d, dir, at, g, h, i, j);
}
/* once, when the rounds' rows are in (the game's code is there by then) */
static void QuietHooks(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (g_qState != 0 || !TL_QUIET_ROUNDS) return;
    uintptr_t game = SameBuild(hf) && hf->size >= offsetof(HfApi, hook_ex) + sizeof(void*) && hf->hook_ex != NULL ? hf->module_base("game.dll", NULL) : 0;
    int ok = game && hf->code_matches(game + Q_PLAY, Q_PLAY_PIN) && hf->code_matches(game + Q_BODY, Q_BODY_PIN) && hf->code_matches(game + Q_HIT, Q_HIT_PIN) &&
             hf->code_matches(game + Q_THROUGH, Q_THROUGH_PIN);
    ok = ok && hf->hook_ex(mod, game + Q_PLAY, (void*)QuietPlay, (void**)&g_qPlay, 0) == 0 && g_qPlay && hf->hook_ex(mod, game + Q_BODY, (void*)QuietBody, (void**)&g_qBody, 0) == 0 && g_qBody &&
         hf->hook_ex(mod, game + Q_HIT, (void*)QuietHit, (void**)&g_qHit, 0) == 0 && g_qHit && hf->hook_ex(mod, game + Q_THROUGH, (void*)QuietThrough, (void**)&g_qThrough, 0) == 0 && g_qThrough;
    InterlockedExchange(&g_qState, ok ? 1 : -1);
    hf->log(mod, "quiet: landings after the shot: %s", ok ? "puff without sound" : "the game's code is not as known here: no puff and no sound");
}
/* one of the rounds that come after the shot: no sound on its way, and a landing without one */
static void RowQuiet(HfMod* mod, HfProjectileSettings* p, const char* name)
{
    if (!TL_QUIET_ROUNDS) return;
    static const unsigned at[7] = {0xC8, 0xCC, 0xD0, 0xD4, 0xDC, 0xA8, 0xAC};
    const int noted = g_qState == 1 && p->type < sizeof g_qType, n = noted ? 5 : 7; const uint32_t none = 0; uint32_t was[7];
    for (int k = 0; k < 7; k++) { memcpy(&was[k], (uint8_t*)p + at[k], 4); if (k < n) memcpy((uint8_t*)p + at[k], &none, 4); }
    if (noted) g_qType[p->type] = 1;
    HF_API(mod)->log(mod, "quiet: %s (type %u) had crack %08x, bounce %08x, flight %08x / %08x, later %08x, landing %u / %u", name, p->type, was[0], was[1], was[2], was[3], was[4], was[5], was[6]);
}
