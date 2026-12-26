/* B/AR-23 Backtalk: the switch = the game's own "use backpack" action, whatever key or button it is bound to. No keyboard is read here.
 *
 * Once an update the game runs its backpack code for each Helldiver (game.dll+A433F0, rcx: the Helldiver's number). That code asks two
 * questions (+A43100: already using a pack? +A43250: may this Helldiver act now?) and then looks at the action's "pressed" byte in the
 * Helldiver's input: [game.dll+3326D20] + slot x A7AEC + 1CB8 + 25h x 32 (action 25h = BackpackFunction, by its name's hash at +AFF594).
 * We stand in front of that code and ask exactly the same: what would set off a Jump Pack switches the arm, and nothing else does. Typing in
 * chat never gets that far. The same code as the Backhand's bh_key.h (played there): a fix here goes there too.
 * Every address is checked by its bytes first; if one differs the arm cannot be switched, and the log says so. */
#ifndef BT_KEY_H
#define BT_KEY_H
#define X_PACK_USE 0xA433F0u
#define X_PACK_USE_PIN "48 89 5C 24 20 F3 0F 11 4C 24 10 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 50 8B 01 45 33 F6 8B 2D 0B 08 A4 02 4C 8B E9 4C 8B 0D 01 39 8E 02 3B"
#define X_PACK_READ 0xA435D2u
#define X_PACK_READ_PIN "48 B9 02 00 00 00 25 00 00 00 E8 9F 25 B4 FF 44 8B C8 49 C1 E1 05 47 38 B4 39 B8 1C 00 00 0F 84 C9 02 00 00"
#define X_PACK_BUSY 0xA43100u
#define X_PACK_BUSY_PIN "48 83 EC 08 8B 01 3B 05 50 0B A4 02 75 07 32 C0 48 83 C4 08 C3 3B 05 05 0B A4 02 4C 8B 15 FE 3B 8E 02"
#define X_PACK_MAY 0xA43250u
#define X_PACK_MAY_PIN "48 83 EC 08 8B 01 3B 05 00 0A A4 02 0F 84 E6 00 00 00 3B 05 B8 09 A4 02 4C 8B 1D B1 3A 8E 02 75"
#define G_AVATARS 0x3326D20u
#define AV_MAP 0xF8u                        /* {u64 buckets, u32 capacity, u32 empty, u32 multiplier}: a Helldiver's number -> its slot */
#define AV_RECORD 0x110u                    /* a pointer a slot; its +8 the entity */
#define AV_INPUT 0xA7AECu                   /* bytes of input a slot */
#define AV_PRESSED (0x1CB8u + 0x25u * 32u)

/* The game's u32 hash maps: {u64 buckets, u32 capacity, u32 empty key, u32 multiplier}, buckets {u32 key, u32 value}. */
static int BtMap(uintptr_t header, uint32_t key, uint32_t* value)
{
    uint8_t h[20]; uint64_t buckets; uint32_t capacity, empty, multiplier;
    if (!BtRd(header, h, sizeof h)) return 0;
    memcpy(&buckets, h, 8); memcpy(&capacity, h + 8, 4); memcpy(&empty, h + 12, 4); memcpy(&multiplier, h + 16, 4);
    if (buckets < 0x10000 || capacity == 0 || capacity > 1048576u || key == empty) return 0;
    uint32_t start = key * multiplier, probes = capacity < 4096u ? capacity : 4096u;
    for (uint32_t i = 0; i < probes; i++)
    {
        uint32_t pair[2];
        if (!BtRd((uintptr_t)(buckets + (uint64_t)((start + i) % capacity) * 8), pair, 8)) return 0;
        if (pair[0] == key) { if (pair[1] == 0xFFFFFFFFu) return 0; *value = pair[1]; return 1; }
        if (pair[0] == empty) return 0;
    }
    return 0;
}
typedef uint8_t (*BtGateFn)(void* who);
typedef uintptr_t (*BtPackUseFn)(void* who, float dt);
static struct { uintptr_t game; BtGateFn busy, may; BtPackUseFn next; int hooked, was; volatile LONG me, presses, refused, calls, mine; volatile uint32_t lastKey, lastEnt; } g_btKey;

/* A slot's Helldiver (its entity), or 0 */
static uint32_t BtKeyWho(uint64_t avatars, uint32_t slot)
{
    uint64_t record = 0; uint32_t ent = 0;
    return slot < 64u && BtRd((uintptr_t)avatars + AV_RECORD + slot * 8u, &record, 8) && BtRd((uintptr_t)record + 8u, &ent, 4) ? ent : 0;
}
/* 1 this update: our Helldiver's backpack action was just pressed and the game lets it act. who: what the game's code is given. */
static int BtKeyLook(void* who)
{
    uint32_t key = 0, slot = 0, me = (uint32_t)g_btKey.me; uint64_t avatars = 0; uint8_t pressed = 0;
    InterlockedIncrement(&g_btKey.calls);
    if (me == 0 || !BtRd((uintptr_t)who, &key, 4) || !BtRd(g_btKey.game + G_AVATARS, &avatars, 8) || !BtMap((uintptr_t)avatars + AV_MAP, key, &slot) || slot >= 64u) return 0;
    g_btKey.lastKey = key; g_btKey.lastEnt = BtKeyWho(avatars, slot);
    if (g_btKey.lastEnt != me) return 0;                                     /* another Helldiver: the game's number for one is its own, the entity stands in its record */
    if (!BtRd((uintptr_t)avatars + (uintptr_t)slot * AV_INPUT + AV_PRESSED, &pressed, 1)) return 0;
    InterlockedIncrement(&g_btKey.mine);
    int now = pressed != 0, edge = now && !g_btKey.was;
    g_btKey.was = now;
    if (!edge) return 0;
    if (g_btKey.busy(who) || !g_btKey.may(who)) { InterlockedIncrement(&g_btKey.refused); return 0; }
    return 1;
}
static uintptr_t BtPackUse(void* who, float dt)
{
    if (BtKeyLook(who)) InterlockedIncrement(&g_btKey.presses);
    return g_btKey.next(who, dt);
}
/* The game's number for our Helldiver, looked for from its entity; only when the game's own code could not be joined. */
static int BtKeyOf(uint32_t me, uint32_t* key)
{
    uint64_t avatars = 0, buckets = 0; uint32_t h[3];
    if (!BtRd(g_btKey.game + G_AVATARS, &avatars, 8) || !BtRd((uintptr_t)avatars + AV_MAP, &buckets, 8) || !BtRd((uintptr_t)avatars + AV_MAP + 8u, h, 12) || h[0] > 1024u) return 0;
    for (uint32_t i = 0; i < h[0]; i++) { uint32_t p[2]; if (BtRd((uintptr_t)buckets + i * 8u, p, 8) && p[0] != h[1] && BtKeyWho(avatars, p[1]) == me) { *key = p[0]; return 1; } }
    return 0;
}
/* Once, with the rest of the game's addresses. 1: the action can be read. */
static int BtKeySetUp(HfMod* mod, uintptr_t game)
{
    const HfApi* hf = HF_API(mod);
    if (!hf->code_matches(game + X_PACK_USE, X_PACK_USE_PIN) || !hf->code_matches(game + X_PACK_READ, X_PACK_READ_PIN) || !hf->code_matches(game + X_PACK_BUSY, X_PACK_BUSY_PIN) || !hf->code_matches(game + X_PACK_MAY, X_PACK_MAY_PIN))
    { hf->log(mod, "switch: the game's backpack action is not where it was read: the arm cannot be switched on"); return 0; }
    g_btKey.busy = (BtGateFn)(game + X_PACK_BUSY); g_btKey.may = (BtGateFn)(game + X_PACK_MAY); g_btKey.game = game;
    g_btKey.hooked = hf->hook != NULL && hf->hook(mod, game + X_PACK_USE, (void*)BtPackUse, (void**)&g_btKey.next) == 0;
    hf->log(mod, "switch: your backpack action (its key or button in the game's settings), %s", g_btKey.hooked ? "heard where the game reads it" : "looked at once an update (the game's own code could not be joined)");
    return 1;
}
/* Every update: how often the action was pressed since the last one. me: your Helldiver. */
static int BtKeyPresses(uint32_t me)
{
    static int refused, asked, told; uint32_t key = 0;
    if (!g_btKey.game) return 0;
    if ((uint32_t)g_btKey.me != me) { InterlockedExchange(&g_btKey.me, (LONG)me); g_btKey.was = 1; }       /* a button already held is no press */
    if (!g_btKey.hooked && me != 0 && BtKeyOf(me, &key) && BtKeyLook(&key)) InterlockedIncrement(&g_btKey.presses);
    if (me != 0 && !told && ++asked == 600)                                  /* some seconds of play: say once whether the game's code talks about you at all */
    {
        told = 1;
        BT_LOG("switch: the game's backpack code ran %ld times, %ld of them for you (you are %08x; the last was number %08x, Helldiver %08x)%s", g_btKey.calls, g_btKey.mine, me, g_btKey.lastKey, g_btKey.lastEnt,
            g_btKey.mine ? "" : ": the arm CANNOT be switched");
    }
    LONG no = InterlockedExchange(&g_btKey.refused, 0);
    if (no && refused++ < 20) BT_LOG("switch: pressed, but the game does not let your Helldiver use a pack right now");
    return (int)InterlockedExchange(&g_btKey.presses, 0);
}
#endif
