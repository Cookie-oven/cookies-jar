# DiverKit (HellForge) 8.14.38

Original DiverKit by **tanau4** (https://www.nexusmods.com/helldivers2/mods/16493), HellForge port by **BeelzebubSDS**. This is
Cookie's copy of the port, adapted to HellForge 0.5; the changelog lists what differs.

A HellForge port of DiverKit Alpha 8.14.31 - Transmog Compatibility Fix (Bingus build
`diverkit-alpha8.14.31-transmog-compatibility-20261015`). HellForge doesn't run Lua, so the whole script was
translated into C, module by module, keeping the original's logic, checks and messages.

Loadout presets: save, name, reorder, randomize and apply full loadouts (primary, sidearm, grenade, armor, helmet,
cape, stratagems, booster, title, player card, body type, victory pose, voice pack, vehicle skins and the primary's
weapon configuration slot).

## In game

- Pre-mission Equipment screen: the preset strip appears beside the loadout. Select a slot and **Save preset**;
  double-click a saved slot (or select it and **Apply**) to equip it. **Manage** opens rename (paste a name from the
  clipboard), overwrite, delete (confirm within 4 seconds), icons, per-preset apply fields, randomize, sorting, layout
  and background options. Drag the strip above the slots to move the panel.
- Ship Armory: the Armory panel saves and applies presets there too.
- Controller hotkeys (XInput) work alongside the mouse.
- Auto-apply last played behaves as in the Bingus build. Ministry Override is not in this copy.

## With HD2 Transmog Foundation (HellForge)

Install both. DiverKit presets then remember the Transmog body-armor variant you had equipped, and applying the preset
equips it again (Transmog's adapter checks DiverKit's interfaces and attaches on its own). The two mods share one
runtime, so they find each other in either load order. Without Transmog, DiverKit works on its own.

## Presets

Stored where the Bingus build kept them: `%LOCALAPPDATA%\CowboyBingus\Helldivers2\Loadouts\presets.json` (with
`presets.json.bak`), so presets made with the Bingus build show up here, and the reverse. The legacy
`DiverKitUnlockMultiSelect` folder is still read when it is the one in use. Under HellForge, which gives the game its own copy of `%LOCALAPPDATA%`, the mod still uses your
real folder whenever `CowboyBingus` exists there.

Stratagems added by HellForge mods can be saved in presets: names DiverKit can't store are saved with `_` in place of
the other characters.

## Differences from the Bingus build

- **Drawing:** the panel is drawn in a see-through, click-through window over the game (shared with HD2 Transmog when
  both are installed), because HellForge has no Lua Gui. Text uses the game's FS Sinclair font from the HellForge
  editor's folder; the vector art (resource, faction, Ministry icons) is drawn as triangles.
- **Pictures:** title, stratagem (mod-added ones included), faction and player-card art is read from the game's own
  data files (`game\data` in the HellForge installation, read only; nothing there is changed) and drawn in the overlay
  with the title shader's colours. The first launch indexes those files in the background, which can take a little
  while; the icons appear as soon as it's done, and the index is kept in `DiverKit-icon-index.bin` beside the
  `Loadouts` folder so later launches are quick (it is rebuilt after a game update or a mod change). Vehicle-skin paint
  thumbnails still show "Preview unavailable".
- **Mouse:** the left button is read from Windows (honouring swapped buttons) while the game window has the focus.
- **Log:** `DiverKit.log` is written to the session's HellForge logs folder (`logs\sessions\<session>\`), with its
  rotated copies, instead of the Bingus loader's log folder.
- **Shutdown:** HellForge has no shutdown event; the log is flushed line by line.

## Log

When reporting a problem, send `DiverKit.log`, the mod's `mod-giblett.diverkit.log` and `modloader.log` from the same
session folder (and Transmog's `STATUS.txt` when both are installed).

## Changelog

- **8.14.38-cookie.3 (2026-12-26, not the author's build):** Ministry Override is taken out. Presets only ever equip what you have
  unlocked, and a stratagem can be in a preset once.
- **8.14.38-cookie.2 (2026-12-09, not the author's build):** works beside a mod that already hooks the game's booster function
  (the Helldrivers Warbond).
- **8.14.38-cookie.1 (2026-11-23, not the author's build):** works on HellForge 0.5 (nightly) again. HellForge 0.5 moves the player's item catalogue out of the progression manager's old place (count +0x1CE0, 4096 items) to +0x4DA2DF0 with room for 40960, rewrites the game's code to match and closes the old block. So 13 of the 120 game signatures (66 references) and the skin previews' `thumb_generate` (3 references) no longer matched ("Unsupported game layout: gear_catalog_categories"), and the fixed offsets read a dead block. The signatures now leave those references open; the resolver reads the block's place and size back from them, requires all of them to agree, and every reader uses that (`dk_cat_*`, dk_sup_compat.c). Also: an image-relative displacement is read as signed, so a stratagem table HellForge puts below game.dll no longer gives "Signature points outside module"; and `DiverKit.log` now names every signature a game build lacks (`compat.missing=`), not only the first. Tools and the offline test of the real resolver: `D:\HD2 Modding\_tools\diverkit-compat`. Checked against the nightly's live code the same day: two more signatures hold fields the nightly moves (`weapon_mods_ui_select`: a flag at +0x648, now +0x7008; `extra_booster_notify_player`: the entity records), so their 4 bytes are left open too (`dk_port_spec.py`, MOVED). With that all 120 signatures resolve on the live image and in game (`compat.status=resolved`).
- **8.14.38:** the own per-frame hook (when HellForge's game-thread slots are all taken) still never ran on some setups: the caller check walked the stack frames, which stops at HellForge's hook chain, and on some setups only the hooked function's second caller (game.dll+0x13F8938) reaches it. It now searches the stack memory for the game's call, and runs from the second caller when the frame update has not called for 250 ms: once per frame either way.
- **8.14.37:** with HellForge's game-thread slots all taken and other mods hooking the same per-frame update, DiverKit's per-frame code never ran (HellForge's hook chain calls the hook from its own code, so the caller check failed). It now finds the frame update further up the stack, and logs once whether it runs.
- **8.14.36:** runs when HellForge has no game-thread slot left (it gives all mods together 16). The shared game-thread tick DiverKit runs on (with the author's other mods) now falls back to the mod's own hook on the game's per-frame update (game.dll+0x13270B0) instead of waiting for ever.
- **8.14.35:** presets save in HellForge's sandboxed sessions. With the Bingus build's `%LOCALAPPDATA%\CowboyBingus` folder on the PC, DiverKit kept presets there, which a sandboxed game can read but not write, so new and changed presets were lost. When that folder is read-only to the game, presets go to the session's own AppData (HellForge keeps it between sessions) and the existing ones are copied across once (`storage:` in the mod's log).
- **8.14.34:** saving works with mod-added (custom) stratagems equipped again. Newer HellForge builds raise the stratagem count the game reports to include the mods' stratagems, so DiverKit no longer saw which ones were mod-added and rejected their names (`name_rejected`); the game's own count is now taken from the lowest mod-added type (`compat.hellforge_stratagems` in `DiverKit.log`).
- **8.14.33:** its presets folder (`%LOCALAPPDATA%\CowboyBingus\Helldivers2`) is found again when the session's LOCALAPPDATA holds an unexpanded reference (`%USERPROFILE%\AppData\Local`): the references are expanded, with Windows' own local app data folder (then the profile folder) as the fallback.
- **8.14.32:** shares one HellForge game-thread slot with the author's other mods (HellForge allows 16 per process; a long mod list had filled them).
