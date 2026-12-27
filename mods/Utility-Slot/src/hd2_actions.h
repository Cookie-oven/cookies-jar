/* The game's own AIM and FIRE, whatever key, mouse button or controller button they are bound to. Shared file: the master is
 * _tools\actions\hd2_actions.h, copies in Utility Slot, Hailstorm and Hydra; change all of them. Reads only, never writes, no hooks.
 *
 * Where (build 25480438; found by the Impaler session 2026-12-27, read again and compared in four memory images):
 *   avatars = [game.dll+3326D20]; the map at +F8 (number -> slot), the record pointers at +110h (a record's +8 = the Helldiver's entity)
 *   an action's 32 bytes: avatars + slot x A7AECh + 1CB8h + action x 32: +0 u8 on this update, +4 float how far it is down now,
 *     +18h u32 how it is bound: 0 press, 1 release, 2 hold, 3 long press, 4 tap, 5 double tap, 6 hold after a delay, 7, 8, 9
 *   the Helldiver's state bits: avatars + slot x 1238h + 53E880h; bit 28h = aiming. The game sets it when aim is pressed and clears it on
 *     letting go (kinds 2, 6, 9: mask 244h) or on the next press (aim as a toggle)
 * Every address is checked by its bytes first; if one differs both answers are -1 and the mod keeps what it had (the mouse).
 *
 * Game thread only. Use:  aiming = MouseRight() || HdAimHeld(hf, mod, me) == 1;   (the mouse stays as it was, the game's action joins it)
 * me = your Helldiver's entity. -1 not known, 0 no, 1 yes. */
#ifndef HD2_ACTIONS_H
#define HD2_ACTIONS_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define HD_ACT_AIM 0x08u
#define HD_ACT_FIRE 0x09u
#define HD_ACT_DOWN 0.5f            /* fire as a press: this far down counts as held (a trigger is analogue) */
static struct { uintptr_t game; int state; unsigned wait; uint32_t me, slot; int saidAim, saidFire; } g_hdAct;   /* state 0 not looked, 1 ready, 2 off */

static int HdActRd(const HfApi* hf, uintptr_t at, void* out, size_t n) { return at >= 0x10000u && hf->read(at, out, n) == 0; }
static int HdActReady(const HfApi* hf, HfMod* mod)
{
    static const struct { uint32_t at; const char* pin; } p[] = {
        {0xA594A6u, "48 B9 02 00 00 00 09 00 00 00 E8 CB C6 B2 FF 44 8B D0 49 C1 E2 05 47 38 AC 0A B8 1C 00 00 74 0D F3 43 0F 10 B4 0A BC 1C 00 00 41 B7 01"},   /* fire: its byte and its float */
        {0xA839FBu, "41 BB 44 02 00 00 48 B9 02 00 00 00 08 00 00 00"},                     /* aim: which kinds are a hold */
        {0xA83BE7u, "48 0F BA E9 28 48 83 E1 FE 48 8B C1 48 23 83 80 0F 00 00 48"},         /* aim: its state bit */
        {0xA593BDu, "4D 69 E1 38 12 00 00"}, {0xA5950Fu, "49 8D BE 00 D9 53 00 49 03 FC"},  /* slot -> its state */
        {0xA7C00Bu, "8B 41 10 45 33 ED 8B 15 09 7C A0 02 4C 8B F9 4C 8B 15 FF AC 8A 02"},   /* the avatars' global */
        {0xA7C0EFu, "44 8B C1 4D 69 F0 EC 7A 0A 00 4D 03 F2 3B"},                           /* slot -> its input */
        {0xA4347Au, "BF FF FF FF FF 8B D7 8B CA 4D 8B A4 C9 10 01 00 00 4C 89 A4 24 A0 00 00 00"} };   /* slot -> its record */
    static int tries;
    if (g_hdAct.state) return g_hdAct.state == 1;
    if (g_hdAct.wait) { g_hdAct.wait--; return 0; }
    uintptr_t game = 0; uint32_t bad = 0;
    if (hf->size >= offsetof(HfApi, code_matches) + sizeof(void*)) game = hf->module_base("game.dll", NULL);
    for (size_t i = 0; game && i < sizeof p / sizeof p[0]; i++) if (!hf->code_matches(game + p[i].at, p[i].pin)) { bad = p[i].at; break; }
    if (!game || bad)
    {
        if (++tries < 20) { g_hdAct.wait = 300; return 0; }      /* the game unpacks its code in memory first */
        g_hdAct.state = 2; hf->log(mod, "actions: the game's aim and fire are not where they were read (%X): only the mouse is looked at, no controller", bad); return 0;
    }
    g_hdAct.game = game; g_hdAct.state = 1;
    hf->log(mod, "actions: aim and fire are read as the game has them (any key, mouse or controller button)");
    return 1;
}
static uint32_t HdActEntity(const HfApi* hf, uint64_t av, uint32_t slot)
{
    uint64_t rec = 0; uint32_t ent = 0;
    return slot < 64u && HdActRd(hf, (uintptr_t)av + 0x110u + slot * 8u, &rec, 8) && HdActRd(hf, (uintptr_t)rec + 8u, &ent, 4) ? ent : 0;
}
/* Your slot in the avatars, or -1. Kept, and looked for again as soon as its record is no longer yours. */
static int HdActSlot(const HfApi* hf, uint64_t av, uint32_t me)
{
    uint64_t buckets = 0; uint32_t h[2];
    if (g_hdAct.me == me && HdActEntity(hf, av, g_hdAct.slot) == me) return (int)g_hdAct.slot;
    g_hdAct.me = 0;
    if (!HdActRd(hf, (uintptr_t)av + 0xF8u, &buckets, 8) || !HdActRd(hf, (uintptr_t)av + 0x100u, h, 8) || h[0] > 1024u) return -1;
    for (uint32_t i = 0; i < h[0]; i++)
    {
        uint32_t b[2];
        if (!HdActRd(hf, (uintptr_t)buckets + i * 8u, b, 8)) return -1;
        if (b[0] != h[1] && HdActEntity(hf, av, b[1]) == me) { g_hdAct.me = me; g_hdAct.slot = b[1]; return (int)b[1]; }
    }
    return -1;
}
static int HdActLook(const HfApi* hf, HfMod* mod, uint32_t me, uint32_t action, uint8_t rec[32], uint64_t* bits)
{
    uint64_t av = 0; int slot;
    if (me == 0 || !HdActReady(hf, mod) || !HdActRd(hf, g_hdAct.game + 0x3326D20u, &av, 8) || (slot = HdActSlot(hf, av, me)) < 0) return 0;
    return HdActRd(hf, (uintptr_t)av + (uintptr_t)slot * 0xA7AECu + 0x1CB8u + action * 32u, rec, 32) && HdActRd(hf, (uintptr_t)av + (uintptr_t)slot * 0x1238u + 0x53E880u, bits, 8);
}
static int HdActIsHold(uint32_t kind) { return kind <= 9u && ((0x244u >> kind) & 1u); }
/* You aim: aim bound as a hold = the action is on; as a toggle = the game's own aiming bit. */
__attribute__((unused)) static int HdAimHeld(const HfApi* hf, HfMod* mod, uint32_t me)
{
    uint8_t r[32]; uint32_t kind; uint64_t bits;
    if (!HdActLook(hf, mod, me, HD_ACT_AIM, r, &bits)) return -1;
    memcpy(&kind, r + 0x18, 4);
    int on = HdActIsHold(kind) ? r[0] != 0 : (int)((bits >> 0x28) & 1u);
    if (on && !g_hdAct.saidAim) { g_hdAct.saidAim = 1; hf->log(mod, "actions: you aim (bound as kind %u, %s)", kind, HdActIsHold(kind) ? "a hold" : "a toggle"); }
    return on;
}
/* Fire is down: bound as a hold = the action is on; as a press = how far the button is down. */
__attribute__((unused)) static int HdFireHeld(const HfApi* hf, HfMod* mod, uint32_t me)
{
    uint8_t r[32]; uint32_t kind; uint64_t bits; float down;
    if (!HdActLook(hf, mod, me, HD_ACT_FIRE, r, &bits)) return -1;
    memcpy(&kind, r + 0x18, 4); memcpy(&down, r + 4, 4);
    int on = HdActIsHold(kind) ? r[0] != 0 : down >= HD_ACT_DOWN;
    if (on && !g_hdAct.saidFire) { g_hdAct.saidFire = 1; hf->log(mod, "actions: you fire (bound as kind %u, down %.2f)", kind, (double)down); }
    return on;
}
#endif
