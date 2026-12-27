/* IMP-45 Impaler 0.1.65: the plug-in on the game's own RELOAD action, whatever key or button it is bound to. No keyboard is read here.
 *
 * Player master00f, controller, 12-26: the gun stayed unplugged. Until 0.1.64 only the letter R plugged the cable in: the game asks CanReload
 * (our ReloadGate, which refuses an unplugged gun) before StartReload, so the reload action never reached StartReloadHook.
 *
 * Once an update the game runs its reload code for each Helldiver (game.dll+A7BFE0, rcx: the Helldiver's reload state, its number at +10h).
 * It finds the Helldiver's slot and looks at the action's "pressed" byte in that slot's input: [game.dll+3326D20] + slot x A7AEC + 1CB8 +
 * 0Ah x 32 (group 2 action 0Ah = Reload, by its name at +AFF1B4). We stand in front of that code, look at the same byte, and pass the call on
 * untouched. The way of the Backtalk's bt_key.h (played there with the backpack action). The byte is the game's answer for the player's own
 * binding: a press, a release or a tap is 1 for one update, a hold for as long as it is down; so a plug-in is asked for when it turns on.
 * Every address is checked by its bytes first; if one differs nothing is joined or read, and the R key is what is left.
 * Included by impaler.c after Rd / Map and the plug's state. */
#ifndef IMP_KEY_H
#define IMP_KEY_H
#define X_RELOAD_USE 0xA7BFE0u
#define X_RELOAD_USE_PIN "48 89 5C 24 10 48 89 6C 24 18 48 89 74 24 20 57 41 54 41 55 41 56 41 57 48 83 EC 60 48 8B 05 0D"
#define X_RELOAD_WHO 0xA7C00Bu       /* the number at +10h, the avatars' global */
#define X_RELOAD_WHO_PIN "8B 41 10 45 33 ED 8B 15 09 7C A0 02 4C 8B F9 4C 8B 15 FF AC 8A 02"
#define X_RELOAD_SLOT 0xA7C0EFu      /* slot -> its input, A7AEC bytes each */
#define X_RELOAD_SLOT_PIN "44 8B C1 4D 69 F0 EC 7A 0A 00 4D 03 F2 3B"
#define X_RELOAD_READ 0xA7C262u      /* group 2 action 0Ah, 32 bytes each, the byte at +1CB8 */
#define X_RELOAD_READ_PIN "48 B9 02 00 00 00 0A 00 00 00 E8 0F 99 B0 FF 48 8B 2D D0 A0 8A 02 44 8B C8 49 C1 E1 05 47 0F B6 B4 31 B8 1C 00 00 45 84 F6 75 14"
#define X_AV_RECORD 0xA4347Au        /* slot -> its record, at +110h (its +8 the entity) */
#define X_AV_RECORD_PIN "BF FF FF FF FF 8B D7 8B CA 4D 8B A4 C9 10 01 00 00 4C 89 A4 24 A0 00 00 00"
#define G_KEY_AVATARS 0x3326D20u
#define KEY_AV_MAP 0xF8u
#define KEY_AV_RECORD 0x110u
#define KEY_AV_INPUT 0xA7AECu
#define KEY_AV_RELOAD (0x1CB8u + 0x0Au * 32u)

typedef uintptr_t (*ImpReloadUseFn)(void* who, float dt);
static struct { uintptr_t game; ImpReloadUseFn next; int hooked; volatile LONG was, calls, mine; } g_key;

/* One look at Helldiver number `key`'s reload action. Asks for the plug (g_plugAsk, taken by PackTick's plug step) when it is ours, the
 * unplugged Impaler is in hand with the pack on, and the action has just turned on. */
static void KeyLook(HfMod* mod, uint32_t key)
{
    uint32_t me = (uint32_t)g_heldAvatar, gun = (uint32_t)g_heldGun, slot = 0, ent = 0; uint64_t avatars = 0, record = 0; uint8_t pressed = 0;
    InterlockedIncrement(&g_key.calls);
    if (me == 0 || gun == 0) { InterlockedExchange(&g_key.was, 1); return; }   /* a button already down when the gun is drawn is no press */
    if (!Rd(mod, g_key.game + G_KEY_AVATARS, &avatars, 8) || !Map(mod, (uintptr_t)avatars + KEY_AV_MAP, key, &slot) || slot >= 64u ||
        !Rd(mod, (uintptr_t)avatars + KEY_AV_RECORD + slot * 8u, &record, 8) || !Rd(mod, (uintptr_t)record + 8u, &ent, 4) || ent != me ||   /* another Helldiver */
        !Rd(mod, (uintptr_t)avatars + (uintptr_t)slot * KEY_AV_INPUT + KEY_AV_RELOAD, &pressed, 1)) return;
    InterlockedIncrement(&g_key.mine);
    if (InterlockedExchange(&g_key.was, pressed != 0) == 0 && pressed != 0 && (uint32_t)g_plugOkGun != gun && g_plugWant == 0) InterlockedExchange(&g_plugAsk, 1);
}
static uintptr_t ReloadUse(void* who, float dt)
{
    uint32_t key = 0;
    if (g_packMod != NULL && Rd(g_packMod, (uintptr_t)who + 0x10u, &key, 4)) KeyLook(g_packMod, key);
    return g_key.next(who, dt);
}
/* Every game update (PackTick), before the plug's step */
static void KeyTick(HfMod* mod)
{
    static int tried, held, told, again; const HfApi* hf = HF_API(mod);
    if (!tried && (g_heldGun != 0 || again-- <= 0))
    {
        /* here and not in init: the game's code is unpacked in memory first. Not there yet and no gun in hand: again in 300 updates */
        tried = 1;
        uintptr_t game = hf->size >= offsetof(HfApi, code_matches) + sizeof(void*) && hf->module_base != NULL ? hf->module_base("game.dll", NULL) : 0;
        if (game == 0 || !hf->code_matches(game + X_RELOAD_USE, X_RELOAD_USE_PIN) || !hf->code_matches(game + X_RELOAD_WHO, X_RELOAD_WHO_PIN) || !hf->code_matches(game + X_RELOAD_SLOT, X_RELOAD_SLOT_PIN) ||
            !hf->code_matches(game + X_RELOAD_READ, X_RELOAD_READ_PIN) || !hf->code_matches(game + X_AV_RECORD, X_AV_RECORD_PIN))
        {
            if (g_heldGun == 0) { tried = 0; again = 300; return; }
            hf->log(mod, "plug: the game's reload action is not where it was read: only the R key plugs the cable in (no controller, no other key)"); return;
        }
        g_key.game = game; g_key.was = 1;
        g_key.hooked = hf->hook(mod, game + X_RELOAD_USE, (void*)ReloadUse, (void**)&g_key.next) == 0;
        hf->log(mod, "plug: your reload action (its key or button in the game's settings) plugs the cable in: %s", g_key.hooked ? "heard where the game reads it" : "looked at once an update (the game's own code could not be joined)");
    }
    if (g_key.game == 0) return;
    if (!g_key.hooked) KeyLook(mod, (uint32_t)g_heldAvatar);   /* the game's number for a Helldiver is its entity (the Backtalk's logs); KeyLook checks the record */
    if (told || g_heldGun == 0 || ++held < 300) return;
    told = 1;    /* some seconds with the gun in hand: say once whether the action was found for you */
    hf->log(mod, "plug: the game's reload code ran %ld times, %ld of them for you with the gun in hand%s", g_key.calls, g_key.mine, g_key.mine ? "" : ": your reload action CANNOT plug the cable in (only the R key)");
}
#endif
