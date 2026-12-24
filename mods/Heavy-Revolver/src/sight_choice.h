/* P-3 Triumvir: the armory's Customize button for a sidearm, and remembering what was picked.
 * 0.2.0 only had the gun's track (sights.h); the page never asks for it on a sidearm (it looks a track up for primaries only and
 * hides the button for the rest). Three small things, only for our gun:
 *   button  the page's own show / hide routine is asked to show it. Its preset tile stays hidden: the page handles that one for primaries only.
 *   slot    the game keeps a weapon's attachments in a table of 512 rows of 37 numbers: {item, kind (1 = sidearm), active set, three sets of
 *           ten, four modes}. Every loadout reads it by item. Ours is added at the end of the list when the game has none.
 *   saving  the game sends a changed row to its server, which does not know our gun: ours is written to a small file instead
 *           (%LOCALAPPDATA%\Triumvir\sight.txt, never in the mod's folder: friends' copies must stay identical).
 * 0.3.3, three more, because the page was made for primaries only:
 *   list    a sight that is not worn counts as "not owned" unless the shop sells it, and then it cannot be picked again (0.3.2: no way back
 *           to the iron sights). Ours are free: marked owned.
 *   wearing the game copies the changed gun over your PRIMARY. That gave a second Triumvir in the primary slot, and the next time the loadout
 *           was sent the game looked for it among the primaries, found nothing and crashed (0.3.2, 12-23). Ours goes to the sidearm's place.
 *   guard   a Triumvir in the primary slot (an old save) is changed back to the last real primary, or the AR-23. */
#ifndef RV_SIGHT_CHOICE_H
#define RV_SIGHT_CHOICE_H
#include <stdio.h>
#include <wchar.h>
#include <windows.h>
#include "sights.h"
#define SC_BUTTON 0x191F4A0u              /* (page, show, text) */
#define SC_BUTTON_PIN "40 53 55 56 48 83 EC 20 48 8B 05 49 DA B5 01 41 8B D8 0F B6 EA 48 8B F1"
#define SC_TILE 0x191F410u                /* (page, show): the preset tile alone */
#define SC_TILE_PIN "40 57 48 83 EC 20 48 8B 05 DB DA B5 01 0F B6 FA 4C 8B D9 83 B8 B0 04 00 00 02 75 5F"
#define SC_SEND 0x12BAC70u                /* (?, row, set, with items) -> sent */
#define SC_SEND_PIN "48 89 5C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 40 F4 FF FF 48 81 EC C0 0C 00 00"
#define SC_LIST 0x1493770u                /* (page's data, weapon item*): fills the data's list; entries of 24 bytes at +0x40: definition, worn +8, owned +9 */
#define SC_LIST_PIN "40 53 41 56 41 57 48 81 EC 20 01 00 00 48 8B 05 8C 88 1A 01 48 33 C4 48 89 84 24 F0 00 00 00 4C 8B F9 48 89 4C 24 60 8B 0A"
#define SC_LIST_MAX 64
#define SC_WEAR 0x1034180u                /* (?, item, part, slot, refresh the page): item's record -> the player's primary, tells everyone, redraws the page */
#define SC_WEAR_PIN "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 81 EC 90 00 00 00 48 8B 05 72 7E 60 01 48 33 C4 48 89 84 24 80 00 00 00 33 FF 41 8B E9"
#define SC_MAKE 0x1036740u                /* (table, 24 numbers out, item): the record of an item with what it wears */
#define SC_MAKE_PIN "66 0F 6F 05 58 59 39 01 33 C0 0F 57 C9 4C 8B D1 0F 11 42 04 0F 11 42 14 66 0F D6 42 24 0F 11 4A 2C 0F 11 4A 3C 48 89 42"
#define SC_PLAYERS 0x347CE50u             /* rows of 0x1690: user id, +0x38 the loadout: 24 numbers each for primary, sidearm, throwable; count +0x2D200 */
#define SC_USER 0x347CEF0u                /* +0xB398: our own user id */
#define SC_PROFILE 0x347CDD8u             /* what is saved: changed +0x3C, primary +0x40, sidearm +0x44 */
#define SC_AR23 0xAA035309u
#define SC_PAGE_ITEM 0xBE00Cu
#define SC_ROWS 0x178A4ECu                /* in the progression manager */
#define SC_ROW 37
#define SC_ROW_COUNT 512
#define SC_OPTIC 2
typedef void (*ScButton)(uint8_t* page, char show, int text);
typedef void (*ScTile)(uint8_t* page, char show);
typedef char (*ScSend)(void* ctx, uint32_t* row, uint32_t set, char items);
typedef void* (*ScList)(uint8_t* data, uint32_t* item);
typedef void (*ScWear)(void* a, uint32_t item, uint32_t part, uint32_t slot, char refresh);
typedef uint32_t* (*ScMake)(uint32_t* table, uint32_t* out, uint32_t item);
static struct { ScList list; ScWear wear; ScMake make; uint32_t primary; int menu, wore, fixed; } sm;
static struct { ScButton button; ScTile tile; ScSend send; int active, shown, slot, have, told; wchar_t path[MAX_PATH + 32]; uint32_t pick[SC_ROW]; } sc;

static int ScSight(uint32_t v) { return v != 0 && (v == st.sight[0].item || v == st.sight[1].item); }
/* Only what this gun can wear: a sight of ours, and nothing in any other place (0.3.4 kept the Senator's flashlight there). */
static void ScClean(uint32_t r[SC_ROW])
{
    r[0] = st.gun; r[1] = 1; if (r[2] > 2) r[2] = 0;
    for (int s = 0; s < 3; s++) for (int k = 0; k < 10; k++) { uint32_t* v = &r[3 + s * 10 + k]; if (k == SC_OPTIC) { if (!ScSight(*v)) *v = st.sight[0].item; } else *v = 0; }
    for (int k = 33; k < SC_ROW; k++) if (r[k] > 16) r[k] = 0;
}
static void ScLoad(void)
{
    FILE* f = sc.path[0] ? _wfopen(sc.path, L"r") : NULL; memset(sc.pick, 0, sizeof sc.pick); int n = 2;
    if (f != NULL) { while (n < SC_ROW && fscanf(f, "%x", &sc.pick[n]) == 1) n++; fclose(f); sc.have = n == SC_ROW; }
    if (!sc.have) memset(sc.pick, 0, sizeof sc.pick);
    ScClean(sc.pick);
}
static void ScSave(void)
{
    FILE* f = sc.path[0] ? _wfopen(sc.path, L"w") : NULL; if (f == NULL) { st.hf->log(st.mod, "customize: the choice could not be written, it lasts until the game closes"); return; }
    for (int k = 2; k < SC_ROW; k++) fprintf(f, "%x\n", sc.pick[k]); fclose(f);
}
static void ScButtonHook(uint8_t* page, char show, int text)
{
    uint32_t item = 0; int ours = page != NULL && StRd((uintptr_t)page + SC_PAGE_ITEM, &item, 4) && item == st.gun && st.gun != 0;
    if (!ours || show) { sc.button(page, show, text); return; }
    sc.button(page, 1, 0); sc.tile(page, 0);
    if (!sc.shown++) st.hf->log(st.mod, "customize: button shown for our gun");
}
static char ScSendHook(void* ctx, uint32_t* row, uint32_t set, char items)
{
    if (row == NULL || row[0] != st.gun || st.gun == 0) return sc.send(ctx, row, set, items);
    memcpy(sc.pick, row, sizeof sc.pick); ScClean(sc.pick); sc.have = 1; ScSave(); uint32_t* p = &sc.pick[3 + sc.pick[2] * 10];
    if (sc.told++ < 12) st.hf->log(st.mod, "customize: picked sight %08x (%s), kept by us", p[SC_OPTIC], p[SC_OPTIC] == st.sight[1].item ? "scope" : "fin");
    return 1;
}
/* Where the game keeps our own loadout; 0: not there yet. */
static uintptr_t ScLoadout(void)
{
    uint64_t players = 0, user = 0, me = 0, id = 0; uint32_t n = 0;
    if (!StRd(st.game + SC_PLAYERS, &players, 8) || !StRd(st.game + SC_USER, &user, 8) || !StRd((uintptr_t)user + 0xB398u, &me, 8) || me == 0 || !StRd((uintptr_t)players + 0x2D200u, &n, 4) || n > 32) return 0;
    for (uint32_t i = 0; i < n; i++) if (StRd((uintptr_t)players + i * 0x1690u, &id, 8) && id == me) return (uintptr_t)players + i * 0x1690u + 0x38u;
    return 0;
}
/* A real primary: the one in the loadout, else the last one seen, else the AR-23. */
static uint32_t ScPrimary(uintptr_t loadout) { uint32_t v = 0; if (loadout != 0 && StRd(loadout, &v, 4) && v != 0 && v != st.gun) return v; return sm.primary != 0 ? sm.primary : SC_AR23; }
/* Our gun as it is now -> the sidearm's place, if it is what we carry there. */
static int ScSidearm(uintptr_t loadout)
{
    uint64_t player = 0; uint32_t v = 0, rec[32] = {0};
    if (loadout == 0 || !StRd(loadout + 0x60u, &v, 4) || v != st.gun || !StRd(st.game + ST_PROGRESS, &player, 8) || player < 0x10000) return 0;
    sm.make((uint32_t*)((uintptr_t)player + SC_ROWS), rec, st.gun);
    return rec[0] == st.gun && st.hf->write(loadout + 0x60u, rec, 0x60) == 0;
}
static void ScWearHook(void* a, uint32_t item, uint32_t part, uint32_t slot, char refresh)
{
    if (item != st.gun || st.gun == 0) { sm.wear(a, item, part, slot, refresh); return; }
    uintptr_t loadout = ScLoadout(); int ok = ScSidearm(loadout); uint32_t primary = ScPrimary(loadout);
    sm.wear(a, primary, part, slot, refresh);                                          /* the primary as it is, our gun with it, and the page redrawn */
    if (sm.wore++ < 12) st.hf->log(st.mod, "customize: %08x in place %u goes to the sidearm%s, the primary stays %08x", part, slot, ok ? "" : " later (it is not the one you carry)", primary);
}
static void* ScListHook(uint8_t* data, uint32_t* item)
{
    void* r = sm.list(data, item); uint32_t v = 0; uint8_t one = 1; int n = 0;
    if (data == NULL || !StRd((uintptr_t)item, &v, 4) || v != st.gun || st.gun == 0) return r;
    for (int i = 0; i < SC_LIST_MAX; i++) { uintptr_t at = (uintptr_t)data + 0x40u + (uint32_t)i * 24u; uint64_t row = 0; uint8_t own = 1; if (!StRd(at, &row, 8)) break; if (row < 0x10000 || !StRd(at + 9, &own, 1) || own) continue; n += st.hf->write(at + 9, &one, 1) == 0; }
    if (!sm.menu++) st.hf->log(st.mod, "customize: %d of our choices were not marked as yours: they are now", n);
    return r;
}
static void ScGuard(void)
{
    uint64_t profile = 0; uint32_t v = 0; uint8_t one = 1;
    if (!sc.active || !StRd(st.game + SC_PROFILE, &profile, 8) || profile < 0x10000 || !StRd((uintptr_t)profile + 0x40u, &v, 4)) return;
    if (v != 0 && v != st.gun) sm.primary = v;
    uintptr_t loadout = ScLoadout(); uint32_t w = 0; int save = v == st.gun, worn = loadout != 0 && StRd(loadout, &w, 4) && w == st.gun;
    if ((!save && !worn) || st.gun == 0 || sm.fixed > 20) return;
    uint32_t p = ScPrimary(0); int ok = 1;
    if (save) { ok = st.hf->write((uintptr_t)profile + 0x40u, &p, 4) == 0 && st.hf->write((uintptr_t)profile + 0x3Cu, &one, 1) == 0; }
    if (worn) sm.wear(NULL, p, 0, 0, 0);
    sm.fixed++; st.hf->log(st.mod, "customize: a Triumvir was in the primary slot (%s): back to %08x%s", save && worn ? "saved and worn" : save ? "saved" : "worn", p, ok ? "" : " REFUSED");
}
/* Every 2 s: our row is there. The game makes the table again when it hears from its server. */
static void ScRow(void)
{
    static uint32_t rows[SC_ROW_COUNT * SC_ROW]; uint64_t player = 0; uint32_t id = 0;
    if (!sc.active || !StRd(st.game + ST_PROGRESS, &player, 8) || player < 0x10000) return;
    uintptr_t at = (uintptr_t)player + SC_ROWS; if (sc.slot > 0 && StRd(at + (uint32_t)(sc.slot - 1) * SC_ROW * 4u, &id, 4) && id == st.gun) return;
    sc.slot = 0; if (!StRd(at, rows, sizeof rows)) return;
    int free_ = -1; for (int i = 0; i < SC_ROW_COUNT; i++) { uint32_t v = rows[i * SC_ROW]; if (v == st.gun) { sc.slot = i + 1; break; } if (v == 0) { free_ = i; break; } }
    if (sc.slot == 0 && free_ < 1) return;                                             /* not filled yet, or full */
    int made = sc.slot == 0; if (made) sc.slot = free_ + 1; uintptr_t to = at + (uint32_t)(sc.slot - 1) * SC_ROW * 4u; static uint32_t none[SC_ROW];
    if (made && memcmp(&rows[free_ * SC_ROW], none, sizeof none) != 0) { sc.active = 0; sc.slot = 0; st.hf->log(st.mod, "customize: the row after the last one is not empty: the choice is not kept"); return; }
    int ok = st.hf->write(to + 4, &sc.pick[1], (SC_ROW - 1) * 4) == 0 && st.hf->write(to, &sc.pick[0], 4) == 0;      /* the item last: a half-made row is never found */
    if (!ok) { sc.active = 0; sc.slot = 0; }
    st.hf->log(st.mod, "customize: our gun's row %d %s, sight %08x%s%s", free_ >= 0 && made ? free_ : sc.slot - 1, made ? "added" : "was there, set", sc.pick[3 + sc.pick[2] * 10 + SC_OPTIC], sc.have ? " (your last choice)" : " (default)", ok ? "" : " REFUSED");
}
static void ScTick(float dt) { static float wait; ScGuard(); if ((wait -= dt) > 0.0f) return; wait = 2.0f; ScRow(); }
/* After StInstall. */
static void ScInstall(void)
{
    const HfApi* hf = st.hf; const char* why = NULL; if (!st.active || st.game == 0) return;
    if (!hf->code_matches(st.game + SC_BUTTON, SC_BUTTON_PIN) || !hf->code_matches(st.game + SC_TILE, SC_TILE_PIN) || !hf->code_matches(st.game + SC_SEND, SC_SEND_PIN)) why = "the armory's code is not the known one";
    if (!why && (!hf->code_matches(st.game + SC_LIST, SC_LIST_PIN) || !hf->code_matches(st.game + SC_WEAR, SC_WEAR_PIN) || !hf->code_matches(st.game + SC_MAKE, SC_MAKE_PIN))) why = "the loadout's code is not the known one";
    wchar_t base[MAX_PATH]; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH); sc.path[0] = 0;      /* HellForge keeps this folder from one start to the next */
    if (n > 0 && n < MAX_PATH - 32) { _snwprintf(sc.path, MAX_PATH, L"%ls\\Triumvir", base); CreateDirectoryW(sc.path, NULL); _snwprintf(sc.path, MAX_PATH, L"%ls\\Triumvir\\sight.txt", base); }
    /* the save hook first: without it the button would let a row of ours reach the game's server */
    if (!why && hf->hook(st.mod, st.game + SC_SEND, (void*)ScSendHook, (void**)&sc.send) != 0) why = "the save hook was refused";
    if (!why) { sc.tile = (ScTile)(st.game + SC_TILE); sm.make = (ScMake)(st.game + SC_MAKE); }
    if (!why && hf->hook(st.mod, st.game + SC_WEAR, (void*)ScWearHook, (void**)&sm.wear) != 0) why = "the loadout hook was refused";      /* no button without it: the page would hit the primary */
    if (!why && hf->hook(st.mod, st.game + SC_LIST, (void*)ScListHook, (void**)&sm.list) != 0) why = "the list hook was refused";
    if (!why && hf->hook(st.mod, st.game + SC_BUTTON, (void*)ScButtonHook, (void**)&sc.button) != 0) why = "the button hook was refused";
    if (!why) { ScLoad(); sc.active = 1; }
    hf->log(st.mod, "customize: %s%s%s", why ? "no button for this gun: " : "button ready, choice kept in ", why ? why : sc.path[0] ? "your own Triumvir folder" : "memory only", why || !sc.have ? "" : " (found your last one)");
}
#endif
