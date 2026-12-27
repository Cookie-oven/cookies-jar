/* ms_input.h: 1.1.1, are you holding FIRE: the left mouse button as before, or the game's own Fire action, whatever key or controller button
 * it is bound to (Cookie 12-27: "lets implement it for controller as well"). While fire is held the laser shows and steers the missile.
 * The PRESS never needed this: it comes from the game starting our fire mode (OnStartAbility). Aiming plays no part: the laser is on only
 * while fire is held (MS_LASER_ON_CLICK, user 12-18). Included by mini_silo.c before Aim. Game thread only.
 *
 * Read in game.dll 25480438 (found by the Impaler session 12-27, traced again here), not played yet:
 *   the input of a Helldiver's slot   [game.dll+3326D20] + slot x A7AEC; group 2 action n at +1CB8 + n x 32; Fire is 9 (+A594A6)
 *   one action (written by +12FC180)  +0 on now, +4 how far down, +18h the kind of binding (2, 6, 9: a hold, the game's mask 244h)
 * Every address is checked by its bytes first; if one differs only the mouse is left, and the log says so. */
#ifndef MS_INPUT_H
#define MS_INPUT_H
#define X_IN_FIRE 0xA594A6u
#define X_IN_FIRE_PIN "48 B9 02 00 00 00 09 00 00 00 E8 CB C6 B2 FF 44 8B D0 49 C1 E2 05 47 38 AC 0A B8 1C 00 00 74 0D F3 43 0F 10 B4 0A BC 1C 00 00"
#define X_IN_SLOT 0xA7C0EFu
#define X_IN_SLOT_PIN "44 8B C1 4D 69 F0 EC 7A 0A 00 4D 03 F2 3B"
#define X_IN_RECORD 0xA4347Au
#define X_IN_RECORD_PIN "BF FF FF FF FF 8B D7 8B CA 4D 8B A4 C9 10 01 00 00 4C 89 A4 24 A0 00 00 00"
#define G_IN_AVATARS 0x3326D20u
#define IN_MAP 0xF8u                         /* a Helldiver's number (its entity) -> its slot */
#define IN_RECORD 0x110u                     /* a pointer a slot; its +8 the entity */
#define IN_SLOT 0xA7AECu
#define IN_FIRE (0x1CB8u + 9u * 32u)
#define IN_DOWN 0.25f                        /* bindings that are no hold: down from here on (a trigger; a key is 0 or 1) */
typedef struct { uint8_t on, no0[3]; float amount, no1[4]; uint32_t kind, no2; } MsAction;
_Static_assert(sizeof(MsAction) == 32, "one action of the game's input");
static struct { int tried, action, lines, fire; } g_in;

/* The window in front is the game's */
static int GameInFront(void) { HWND w = GetForegroundWindow(); DWORD pid = 0; if (w != NULL) GetWindowThreadProcessId(w, &pid); return pid == GetCurrentProcessId(); }
static int KeyHeld(int vk) { return GameInFront() && (GetAsyncKeyState(vk) & 0x8000) != 0; }
static int InDown(const MsAction* a) { return a->kind <= 9u && (0x244u >> a->kind & 1u) ? a->on != 0 : a->kind <= 8u && isfinite(a->amount) && fabsf(a->amount) >= IN_DOWN; }
static void InSetUp(void)
{
    const HfApi* hf = HF_API(g_mod);
    if (g_in.tried || !g_game) return;                                       /* with the pointer in hand: the game's code is unpacked by then */
    g_in.tried = 1;
    g_in.action = hf->code_matches(g_game + X_IN_FIRE, X_IN_FIRE_PIN) && hf->code_matches(g_game + X_IN_SLOT, X_IN_SLOT_PIN) && hf->code_matches(g_game + X_IN_RECORD, X_IN_RECORD_PIN);
    hf->log(g_mod, "input: %s", g_in.action ? "the left mouse button or your Fire action (any key or controller button) holds the laser" :
        "the game's Fire action is not where it was read: only the left mouse button holds the laser (no controller)");
}
/* Your own Helldiver's Fire action. 1: read */
static int InRead(uint32_t me, MsAction* fire)
{
    uint64_t avatars = 0, record = 0; uint32_t slot = 0, ent = 0;
    return g_in.action && me && Rd(g_game + G_IN_AVATARS, &avatars, 8) && avatars && MapFind((uintptr_t)avatars + IN_MAP, me, &slot) && slot < 64u &&
        Rd((uintptr_t)avatars + IN_RECORD + slot * 8u, &record, 8) && Rd((uintptr_t)record + 8u, &ent, 4) && ent == me &&      /* not another Helldiver's */
        Rd((uintptr_t)avatars + (uintptr_t)slot * IN_SLOT + IN_FIRE, fire, sizeof *fire);
}
/* Once an update with the pointer in hand: g_in.fire */
static void InLook(uint32_t me)
{
    MsAction f; int mouse = KeyHeld(VK_LBUTTON), read, fire; memset(&f, 0, sizeof f); InSetUp();
    read = GameInFront() && InRead(me, &f);
    fire = mouse || (read && InDown(&f));
    if (fire != g_in.fire && g_in.lines < 60)
    { g_in.lines++; HF_API(g_mod)->log(g_mod, "input: fire %s (left mouse %d; Fire action %s: on %u, %.2f down, binding %u)", fire ? "held" : "let go", mouse, read ? "read" : "NOT read", f.on, (double)f.amount, f.kind); }
    g_in.fire = fire;
}
#endif
