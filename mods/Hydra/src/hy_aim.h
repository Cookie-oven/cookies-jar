/* MLS-5H Hydra 0.7.9: "is the player aiming", asked of the game's own AIM action, whatever key or button it is bound to.
 *
 * Until 0.7.7 only the right mouse button counted as aiming in third person, so a controller never locked there (Cookie, 12-27:
 * "he uses controller , so lets implement it for controller as well"). The button is still asked first and works as before.
 *
 * Read in game.dll build 25480438 (12-27), the same bytes in all four memory images kept:
 * - a Helldiver's input: [game.dll+3326D20] + 150h + slot x A7AECh (+A7D7CB); its slot by the map at +F8h, its record at +110h + slot x 8
 *   (+8 the entity). There is room for 8 slots: the records end at +150h, where the inputs start, and those end where the states start.
 * - group 2 action 08h = Aim: 32 bytes at +1B68h + 8 x 32 of the input: +0 u8 on this update, +18h u32 the kind of binding (+12FC180).
 * - a Helldiver's state bits: + 53D8B0h + slot x 1238h (+A7D75F) + 50h (+A834E5) + F80h; bit 28h is "aiming".
 * The game's own rule (+A839FB..A83C8B): with a binding held to aim (kind 2, 6 or 9: mask 244h) the bit goes with the action's byte;
 * with any other kind (aim as a toggle) one press sets it and the next clears it; so a toggle on the right mouse button now goes on
 * locking after the button is let go (until 0.7.7 only while it was down). That code does not run in every state of the
 * Helldiver, so for a held binding the byte itself is asked, and the bit only for a toggle. Nothing is written, nothing joined.
 * Every address is checked by the bytes that use it; if one differs, only the right mouse button is left, and the log says so.
 * Included by hydra.c after Rd and Map. */
#ifndef HY_AIM_H
#define HY_AIM_H
#define AIM_AVATARS 0x3326D20u
#define AIM_AV_MAP 0xF8u
#define AIM_AV_RECORD 0x110u
#define AIM_SLOTS 8u
#define AIM_AV_ACTION (0x150u + 0x1B68u + 0x08u * 32u)
#define AIM_AV_INPUT 0xA7AECu
#define AIM_AV_STATE (0x53D8B0u + 0x50u + 0xF80u)
#define AIM_AV_STATES 0x1238u
#define AIM_BIT 0x28u
#define AIM_HOLD_KINDS 0x244u
#define AIM_AGAIN_MS 500u            /* the slot is looked up again this often */
enum { AIM_NONE = 0, AIM_MOUSE = 1, AIM_HELD = 2, AIM_TOGGLED = 3 };
static const uint8_t k_aimState[52] = {0x48, 0x8B, 0x35, 0xD5, 0x95, 0x8A, 0x02, 0xF3, 0x44, 0x0F, 0x11, 0x4C, 0x24, 0x50, 0x75, 0x51, 0xBF, 0xFF, 0xFF, 0xFF, 0xFF, 0x8B, 0xC7, 0x41, 0x8B, 0x5E,
    0x2C, 0x4C, 0x8D, 0xBE, 0xB0, 0xD8, 0x53, 0x00, 0x48, 0x8B, 0x35, 0xB3, 0x95, 0x8A, 0x02, 0x8B, 0xC8, 0x48, 0x69, 0xC1, 0x38, 0x12, 0x00, 0x00, 0x4C, 0x03};
static const uint8_t k_aimInput[16] = {0x8B, 0xC8, 0x4C, 0x8D, 0xA6, 0x50, 0x01, 0x00, 0x00, 0x48, 0x69, 0xC1, 0xEC, 0x7A, 0x0A, 0x00};
static const uint8_t k_aimBase[19] = {0x48, 0x89, 0x45, 0x17, 0x48, 0x8D, 0x5A, 0x50, 0x4C, 0x89, 0x45, 0xA7, 0x4C, 0x8B, 0xBB, 0x80, 0x0F, 0x00, 0x00};
static const uint8_t k_aimAction[47] = {0x41, 0xBB, 0x44, 0x02, 0x00, 0x00, 0x48, 0xB9, 0x02, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0xE8, 0x70, 0x21, 0xB0, 0xFF, 0x48, 0x8B, 0x55, 0xA7, 0x44,
    0x8B, 0xC8, 0x49, 0x81, 0xC1, 0xC2, 0x00, 0x00, 0x00, 0x49, 0x8D, 0x41, 0x1A, 0x49, 0xC1, 0xE1, 0x05, 0x48, 0xC1, 0xE0, 0x05};
static const uint8_t k_aimRead[12] = {0x45, 0x0F, 0xB6, 0x94, 0x11, 0x28, 0x03, 0x00, 0x00, 0x8B, 0x0C, 0x10};
static const uint8_t k_aimBit[36] = {0x4C, 0x8B, 0x83, 0x90, 0x0F, 0x00, 0x00, 0x45, 0x33, 0xDB, 0x0F, 0x57, 0xC0, 0x66, 0x48, 0x0F, 0x7E, 0xC1, 0x66, 0x0F, 0x73, 0xD8, 0x08, 0x48, 0x0F, 0xBA,
    0xE9, 0x28, 0x48, 0x83, 0xE1, 0xFE, 0x48, 0x8B, 0xC1, 0x48};
static const struct { uint32_t at, n; const uint8_t* b; } k_aimPins[] = {{0xA7D744u, sizeof k_aimState, k_aimState}, {0xA7D7CBu, sizeof k_aimInput, k_aimInput}, {0xA834E1u, sizeof k_aimBase, k_aimBase},
    {0xA839FBu, sizeof k_aimAction, k_aimAction}, {0xA83A2Au, sizeof k_aimRead, k_aimRead}, {0xA83BD0u, sizeof k_aimBit, k_aimBit}};
static struct { int state, known, kind, lines, kinds; uintptr_t dll; uint32_t who, slot; uint64_t avatars; ULONGLONG at; } g_aim;       /* state 1: the addresses hold; -1: they do not */

static int AimSetUp(HfMod* mod)
{
    const HfApi* hf = HF_API(mod); uint8_t b[64];
    if (g_aim.state != 0) return g_aim.state > 0;
    if (!g_buildOk || hf->module_base == NULL) { g_aim.state = -1; hf->log(mod, "aim button: not the game build it was read in: in third person only the right mouse button aims (no controller, no other key)"); return 0; }
    uintptr_t dll = hf->module_base("game.dll", NULL);
    if (dll == 0) return 0;          /* not loaded yet: asked again */
    for (int i = 0; i < (int)(sizeof k_aimPins / sizeof k_aimPins[0]); i++)
        if (!Rd(mod, dll + k_aimPins[i].at, b, k_aimPins[i].n) || memcmp(b, k_aimPins[i].b, k_aimPins[i].n) != 0)
        {
            g_aim.state = -1;
            hf->log(mod, "aim button: the game's aim action is not where it was read (game.dll+%X): in third person only the right mouse button aims (no controller, no other key)", (unsigned)k_aimPins[i].at);
            return 0;
        }
    g_aim.dll = dll; g_aim.state = 1; g_aim.kind = -1;
    hf->log(mod, "aim button: your aim action (its key or button in the game's settings) counts in third person, the right mouse button as before");
    return 1;
}
/* The slot of Helldiver `me`, looked up when he changes and every half second; 0: not known now. */
static int AimSlot(HfMod* mod, uint32_t me)
{
    ULONGLONG now = GetTickCount64(); uint64_t record = 0; uint32_t slot = 0, ent = 0;
    if (g_aim.who == me && now - g_aim.at < AIM_AGAIN_MS) return g_aim.known;
    int was = g_aim.who == me ? g_aim.known : -1;
    g_aim.who = me; g_aim.at = now;
    g_aim.known = Rd(mod, g_aim.dll + AIM_AVATARS, &g_aim.avatars, 8) && g_aim.avatars >= 0x10000 && Map(mod, (uintptr_t)g_aim.avatars + AIM_AV_MAP, me, &slot) && slot < AIM_SLOTS &&
        Rd(mod, (uintptr_t)g_aim.avatars + AIM_AV_RECORD + slot * 8u, &record, 8) && Rd(mod, (uintptr_t)record + 8u, &ent, 4) && ent == me;
    g_aim.slot = slot;
    if (g_aim.known != was && g_aim.lines++ < 40)
    {
        if (g_aim.known) HF_API(mod)->log(mod, "aim button: your Helldiver %08x is input %u", me, slot);
        else HF_API(mod)->log(mod, "aim button: no input found for your Helldiver %08x: only the right mouse button aims for now", me);
    }
    return g_aim.known;
}
/* Is Helldiver `me` aiming by the game's aim action: AIM_HELD, AIM_TOGGLED or AIM_NONE. Every update with the Hydra in hand: 1 or 2 reads. */
static int AimAction(HfMod* mod, uint32_t me)
{
    uint8_t rec[32]; uint32_t kind = 0; uint64_t bits = 0;
    if (me == 0 || !AimSetUp(mod) || !AimSlot(mod, me) || !Rd(mod, (uintptr_t)g_aim.avatars + (uintptr_t)g_aim.slot * AIM_AV_INPUT + AIM_AV_ACTION, rec, sizeof rec)) return AIM_NONE;
    memcpy(&kind, rec + 0x18, 4);
    int hold = kind < 10u && (AIM_HOLD_KINDS >> kind & 1u);
    if ((int)kind != g_aim.kind && g_aim.kinds++ < 20) HF_API(mod)->log(mod, "aim button: bound as kind %u: %s", kind, hold ? "aims while held" : "a press aims, the next one stops");
    g_aim.kind = (int)kind;
    if (hold) return rec[0] != 0 ? AIM_HELD : AIM_NONE;
    if (!Rd(mod, (uintptr_t)g_aim.avatars + (uintptr_t)g_aim.slot * AIM_AV_STATES + AIM_AV_STATE, &bits, 8)) return AIM_NONE;
    return bits >> AIM_BIT & 1u ? AIM_TOGGLED : AIM_NONE;
}
#endif
