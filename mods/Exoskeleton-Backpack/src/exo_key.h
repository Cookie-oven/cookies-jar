/* 1.0.3: the EXO-K's switch = the game's own "use backpack" action, on whatever key or button the player has set for it.
 * A player's report (12-26): "pressing 4 activates the exoskeleton; expected 5, because it is a backpack". Up to 1.0.2 the
 * key was a fixed 4 read from the keyboard: Cookie's own bind, not the game's default (5), and no controller button.
 *
 * Once an update the game runs its backpack code for each Helldiver (game.dll+0xA433F0, rcx: the Helldiver's number). It
 * finds the Helldiver's slot, and looks at the action's "pressed" byte in that slot's input: [game.dll+0x3326D20] + slot
 * x 0xA7AEC + 0x1CB8 + 0x25 x 32 (action 0x25 = BackpackFunction). We stand in front of that code, look at the same byte,
 * and pass the call on untouched. The Backhand and the Backtalk do the same (bh_key.h, bt_key.h); the hooks chain.
 *
 * One difference, on purpose: they also ask the game's two questions first (+0xA43100 already using a pack? +0xA43250 may
 * this Helldiver use one now?). In both EXO-K plays of 12-24 that code answered NO to the first press that switched the EXO-K
 * on (Backhand's log, "the game does not let your Helldiver use a pack right now", 14:29:37.413 and 15:51:13.407, the same
 * moment as "toggle: ON" here). The EXO-K's switch moves no arm and starts no animation, so it does not ask.
 * Included by exo_k.c after Rd / Ptr / Map / Log. */
#ifndef EXO_KEY_H
#define EXO_KEY_H
#define PK_USE 0xA433F0u
#define PK_USE_PIN "48 89 5C 24 20 F3 0F 11 4C 24 10 55 56 57 41 54 41 55 41 56 41 57 48 83 EC 50 8B 01 45 33 F6 8B 2D 0B 08 A4 02 4C 8B E9 4C 8B 0D 01 39 8E 02 3B"
#define PK_RECORD 0xA4347Au   /* slot -> its record, at +0x110 */
#define PK_RECORD_PIN "BF FF FF FF FF 8B D7 8B CA 4D 8B A4 C9 10 01 00 00 4C 89 A4 24 A0 00 00 00"
#define PK_SLOT 0xA434F5u     /* slot -> its input, 0xA7AEC bytes each */
#define PK_SLOT_PIN "8B CF 8B D1 4C 69 FA EC 7A 0A 00 4D 03 F9"
#define PK_READ 0xA435D2u     /* action 0x25, 32 bytes each, the byte at +0x1CB8 */
#define PK_READ_PIN "48 B9 02 00 00 00 25 00 00 00 E8 9F 25 B4 FF 44 8B C8 49 C1 E1 05 47 38 B4 39 B8 1C 00 00 0F 84 C9 02 00 00"
#define PK_AVATARS 0x3326D20u
#define PK_PRESSED (0x1CB8u + 0x25u * 32u)

typedef uintptr_t (*PkUseFn)(void* who, float dt);
static struct { int tried, ready, hooked, was; PkUseFn next; volatile LONG me, presses, mine; } g_key;

/* A slot's Helldiver (its entity), or 0 */
static uint32_t KeySlotOwner(uintptr_t avatars, uint32_t slot)
{
    uintptr_t record;
    return slot < 64u && Ptr(avatars + 0x110u + slot * 8u, &record) ? U32(record + 8u, 0) : 0;
}
/* Your slot's byte: a press is the update it goes from 0 to 1. */
static void KeyLook(uintptr_t avatars, uint32_t slot)
{
    uint8_t pressed = 0;
    if (!Rd(avatars + (uintptr_t)slot * 0xA7AECu + PK_PRESSED, &pressed, 1)) return;
    InterlockedIncrement(&g_key.mine);
    if (pressed && !g_key.was) InterlockedIncrement(&g_key.presses);
    g_key.was = pressed != 0;
}
static uintptr_t KeyDetour(void* who, float dt)
{
    uint32_t number = 0, slot = 0, me = (uint32_t)g_key.me;
    uintptr_t avatars;
    if (me && Rd((uintptr_t)who, &number, 4) && Ptr(g_game + PK_AVATARS, &avatars) && Map(avatars + 0xF8u, number, &slot) && KeySlotOwner(avatars, slot) == me) KeyLook(avatars, slot);
    return g_key.next(who, dt);
}
static void KeyHook(void)
{
    if (g_key.tried || !g_game) return;
    g_key.tried = 1;
    if (hf->size < offsetof(HfApi, code_matches) + sizeof(void*) || !hf->code_matches || !hf->code_matches(g_game + PK_USE, PK_USE_PIN) || !hf->code_matches(g_game + PK_RECORD, PK_RECORD_PIN) ||
        !hf->code_matches(g_game + PK_SLOT, PK_SLOT_PIN) || !hf->code_matches(g_game + PK_READ, PK_READ_PIN))
    {
        Log("switch: the game's backpack action is not the code read (game.dll+0x%X): it cannot be heard. Until the mod is updated, name a fixed key in %s (key = 5)", PK_USE, EXO_SETTINGS_FILE);
        return;
    }
    g_key.ready = 1;
    g_key.hooked = hf->hook && hf->hook(g_mod, g_game + PK_USE, (void*)KeyDetour, (void**)&g_key.next) == 0;
    Log("switch: your backpack key (the key or button the game has for it), %s", g_key.hooked ? "heard where the game reads it" : "looked at once an update (the hook was refused)");
}
/* Every update: 1 if the action was pressed since the last one. me: your Helldiver, 0 when there is none (nothing is kept for later). */
static int KeyPressed(uint32_t me)
{
    if (!g_key.ready) return 0;
    if ((uint32_t)g_key.me != me) { InterlockedExchange(&g_key.me, (LONG)me); g_key.was = 1; }   /* a button already held is no press */
    uintptr_t avatars;
    if (!g_key.hooked && me && Ptr(g_game + PK_AVATARS, &avatars))
        for (uint32_t slot = 0; slot < 4u; slot++) if (KeySlotOwner(avatars, slot) == me) { KeyLook(avatars, slot); break; }
    int n = InterlockedExchange(&g_key.presses, 0) > 0;
    return me ? n : 0;
}
#endif
