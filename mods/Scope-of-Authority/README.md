# Scope of Authority (HellForge Backport)

**2.27.20.** The Scope of Authority warbond and the SS-500 Pale Prosecutor Superstore set in HellForge's older Helldivers 2
build: weapons, stratagems, armour, cosmetics and, on the HellForge nightly, the warbond itself.

## Installation

1. Put the zip, still zipped, in HellForge's `mods` folder (for example `C:\Games\HellForge\mods`).
2. Updating: delete the old Scope of Authority zip first, so HellForge unpacks the new one fresh (two copies of the mod
   do not load).
3. Start HellForge: it builds the mod from its source at the next session start.
4. Sync your account (Profile > Account sync) so the mod can see what you own (see Ownership).

## Requirements

- **HellForge** 0.5 nightly (everything, including the warbond) or 0.4 (no mod warbonds there: the content comes with
  owning it, straight into the armory). The 0.4 build compiles against the 0.4 SDK but is not yet tested in game.
- **The content owned** on your own account, read through HellForge's account sync (see Ownership).
- **No Steam install** of Helldivers 2: everything the mod uses ships in `data/` (since 2.27.6 also the Apex's Wwise
  bank and the G-11's model copy, packed as HellForge built them for game build 25480438). `hellforge-data.json` only
  builds the Apex's and Nova's editor icons from `icons/apex.png` and `icons/nova.png` (the HellForge editor finds a
  stratagem's icon image through it).
- **Optional:** the Universal Mod Menu (or the Vanilla Plus Megapack's Mod Options Menu) for the in-game options; HD2
  Transmog Foundation 0.1.12 or later for Transmog.

## Features

- **Weapons:** R-40 Sightliner (its own magazines and weapon paints; no underbarrel or muzzle slots on its customise
  screen), P-44 Mist, AMW-20 Apex and LAS-44 Nova (their live icons and stratagem preview videos), G-11 Caltrops.
- **Armour:** SS-33 Mimetic Marshal, SS-15 Focal Point and SS-500 Pale Prosecutor with their helmets; the Mimetic Mesh,
  Boundary Banner and Arctic Decree capes; adaptive camouflage by the mission planet; the Stationary Shroud passive
  (35% less detection while still and crouched or prone, 15% less noise, +15 ergonomics for its sway bonus).
- **Extras:** the LONGSHOT title, the Mimetic Mesh and Boundary Banner player cards (new cards at the end of the list,
  `src/soa_cards.c`), the Manual Ballistic Projection Protocol emote (Trucker's Triumph's slot).
- **The warbond** (HellForge nightly, `hellforge-warbonds.json`): its three pages as the live game lays them out, with
  medal prices and page requirements; the live key art and the live game's icons and thumbnails; beside the card, a
  Helldiver in the Mimetic Marshal set and Mimetic Mesh cape holding the Sightliner, in Castellan's Creed's pose before
  Python Commandos' jungle (the newer game's own pose and backdrop are not in this build). `soa-cosmetics.ini`
  `showcase_pose` and `showcase_backdrop`, or F9 and F10 in the Acquisition Centre, change them.
- **Options** (Universal Mod Menu, MODS page): Apex knockdown when fired standing (host only), Apex round size 20 / 60 mm,
  Nova instant charge, Sightliner one-shot Hulk eye, each armour set's camouflage. Finer settings are in the `.ini` files
  the mod writes in its folder (`amw20-apex.ini`, `las44-nova.ini`, `r40-sightliner.ini`, `p44-mist.ini`,
  `soa-cosmetics.ini`).
- **HellForge editor** (optional): the Apex and Nova pages show their own icons; the R-40 Sightliner and P-44 Mist get
  their own pages under PRIMARY and SECONDARY (copies of the R-63CS's and P-19 Redeemer's on the weapons' own records:
  projectile, damage, handling, fire, magazine), added to the editor's catalogue as it reads it (`src/soa_editor.c`;
  works alongside ARMORY RESTORED). With the editor enabled, the mod menu leaves out its Nova charge and Sightliner
  damage rows (the editor edits those fields). The Apex's and Nova's pages are the GR-8's and Quasar's on their own
  records (their own round, damage, handling, magazine, reload, backpack, heat and call-in); armory traits are left out.
  The Apex's round size (20 or 60 mm) stays in the mod menu (HellForge does not let the editor change it).

## Ownership

The warbond and the Pale Prosecutor are Arrowhead's premium content, so they are yours only when your own account holds
them: sync it in HellForge (Profile > Account sync). The mod reads the selected profile's synced inventory
(`account-snapshot\<profile>\real-inventory.json`) at game start: with the warbond's purchase token (bought for Super
Credits or a voucher) or any Scope of Authority item (a claimed weapon, stratagem, the Caltrops or a piece of its
armour) the warbond's content is yours (on the nightly, its warbond is listed
and its items are bought with medals there); with the Pale Prosecutor's armour, helmet or cape, that set. Without them
they stay locked for you (the mod's log says why), while the content still exists for co-op, so you can play with
friends who own it. Buying the warbond is enough: nothing needs claiming, only a sync after the purchase.

## Known limits

- HellForge 0.5 editor: with Scope of Authority on, editor changes to vanilla weapons' magazine and attachment values (the
  Liberators', Knight's, Defender's and Pummeler's capacity, starting, spare and resupply magazines, and so on) do not
  reach the game. The Sightliner's own muzzle and iron sights are HellForge attachments, and HellForge then gives the game
  a grown copy of its attachment table while its stats pass and editor keep writing the old one (a HellForge bug: SkyeShade/HellForge#582).
  `own_attachments = off` in `r40-sightliner.ini` leaves the two out (the Sightliner then shows the Drake brake's muzzle
  and the game's iron sight) and the edits apply again from the next game start.
- The Sightliner reloads in the R-63CS's time (3.2 s, 2.25 s with a round chambered; the live game's 4.8 s and 3.3 s
  clips are sped up to fit, as this build has no reload ability of its own for it).
- Camouflage changes are made on the next loading screen (into or out of a mission), so the ship always shows the
  standard camouflage and the planet's shows from the drop.
- The player cards have new item ids since 2.27.0: a player who had them before buys them again on the warbond (with
  everything unlocked, they are there already).
- The Super Credits on the live warbond's pages are left out: HellForge's warbonds never sell Super Credits.

## Details (by version)

- **2.27.20, HellForge's premium tag and an icon:** the manifest declares the warbond's Super Credits token
  (`"premium": ["item:1976285819"]`), so the Mods page tags the mod PREMIUM (PREMIUM: LOCKED without it) and HellForge
  itself keeps the weapons and stratagems out of the armory of a player who has not bought the warbond and synced. The
  mod still loads for everyone (it is a gameplay mod), so a player without the warbond still sees an owner's weapons and
  armour in co-op. The mod's own check stays for the armour, capes, title, cards, emote and the Pale Prosecutor. A
  warbond unlocked with a voucher (token 711417215) is not covered by the manifest entry yet: HellForge's `any:` entry
  that would name both tokens is only on its nightly. The Mods page shows the Stationary Shroud's passive icon
  (`icon.png`).
- **2.27.19, buying the warbond is enough:** the warbond's own purchase tokens count as owning it (`src/soa_owner.c`):
  1976285819 (bought for 1000 Super Credits) and 711417215 (bought with a voucher), found as the `premiumTokenMixIds`
  of the live warbond 2512818458 (pages 0 / 120 / 145) in HellForge's captured `SeasonPass.json`. A player who bought it
  and synced no longer has to claim an item first.
- **2.27.18, the warbond hidden from a player who bought its armour:** the account's inventory holds the SS-33 and
  SS-15 armour and helmets, the AMW-20 Apex and the LAS-44 Nova under other ids than their kits' and stratagems' (the
  live item list's mixId, not its itemId), so an account that had bought only those read as not owning the warbond and
  nothing of it registered. Those ids count now (`src/soa_owner.c`), as the Pale Prosecutor's have since 2.19.9.
- **2.27.17, armour still missing on 2.27.16:** 2.27.16's wait for the passive table ended at once: its start time was
  taken a millisecond ahead of the clock, so the elapsed time wrapped round to about 49 days ("the passive table is empty
  yet" and "not the reviewed one" in the same millisecond). The wait now lasts up to its 3 minutes, and the log says how
  many rows the table had once filled ("the passive table has 32 rows").
- **2.27.16, editor magazine edits with Scope of Authority on:** HellForge 0.5's editor changes to vanilla weapons' magazine
  and attachment values (entity deltas) did not apply while the mod was on. Any `add_attachment` (the Sightliner's muzzle and
  iron sights) makes HellForge swap in a grown copy of the entity delta table, and its stats pass and `set_stat` still write
  the game's own. `own_attachments = off` in `r40-sightliner.ini` now skips the two attachments (the 0.4 path: the Drake
  brake's model and the game's IRON SIGHT), and the log says so. The default is unchanged.
- **2.27.16, armour missing from the warbond:** a player owning the warbond saw none of its armour, helmets or capes. When
  the mod looked, the game had filled its armour kit list (411) but not yet its passive list (0 rows), and the mod took
  that as another build and never added the kits ("the passive table is not the reviewed one (0 rows)"). An empty passive
  list is now waited for (up to 3 minutes, "the passive table is empty yet: the kits wait for it").
- **2.27.15, a crash when the G-11 Caltrops landed:** the G-11 in the armory was a token (since 2.27.0), a copy of the G-12 High Explosive with the caltrops' records written over its own. HellForge gives a mod weapon records only in its base's components, and the G-12 has no thrower or weapon data, so the token never got those two of the caltrops' records ("the token took 4 of the caltrops' records, 2 could not be copied"), and the game crashed about a second after a thrown one (game.dll+0x8169b9). The G-11 is the game's own caltrops again, added to the armory for warbond owners as up to 2.26 (the whole vanilla entity), and its tile is off the warbond: owning Scope of Authority is what gives it. A saved loadout that held the old token needs the G-11 picked again in the armory.
- **2.27.14, Linux ownership:** players on Linux who own the warbond had it locked, whatever they synced. HellForge seals a Linux sync with version 1 (an HMAC under the machine id: the backend runs under Proton, whose CNG cannot import the Windows signer's key), and since 2.21.0 the mod took only Windows' version 2 seal ("synced with an older HellForge (seal version 1)"). The mod now takes the seal its host writes (version 1 under Wine/Proton, 2 on Windows) and, as HellForge does, no longer refuses a sync older than 14 days. The `SoA ownership` log line names the seal version, the host and how long ago the sync was. HellForge's Linux sandbox still hides the account sync from mods: turn the sandbox off to use this content there.
- **2.27.13, HellForge's nightly of 2026-11-22:** it can move the game's entity records to make room for 4096 entities, and the AMW-20's look-up of a Helldiver's unit read them at the game's own place (finding nothing). It now reads where the game's code addresses them.
- **2.27.12, a crash with the Mist on HellForge 0.4:** loading a mission with the P-44 Mist equipped crashed the game (helldivers2.exe+0x54bf8e). On 0.4 the Mist's default attachments can only be fixed after the game has built its table of them from the Redeemer's, and the Redeemer's flashlight was taken out of that table by writing 0 in its place, leaving a list that starts with an empty attachment. The flashlight is now taken out and the attachments after it move up, so the list keeps its zeros at the end, as the game's own lists do. The nightly sets the Mist's defaults before that table is built and is not affected.
- **2.27.11, the Mist's editor page:** 2.27.10's copy took its template's hidden section, so the Mist had no page at all, and the Redeemer fires round 0 until an ammunition choice names one, so a copy can never reach the Mist's damage. The editor's copy stays hidden with the template, and this mod's own Mist page (format 1's: its WeaponData, ProjectileWeapon, magazine and reload records, round 373 and damage 690) is listed under SECONDARY instead.
- **2.27.10, the Mist's editor page:** the editor copies a mod weapon's page from its base's, and the P-19 Redeemer's has its projectile, damage and magazine only behind its ammunition and magazine choices, which a copy leaves out (the Mist's page had 18 fields; 2.27.7's own records did not change that). The SECONDARY part of the editor's catalogue now gets a hidden template before the Redeemer's page with those fields as plain rows, so the Mist's page has its round, damage, magazine and reload too (`src/soa_editor.c`).
- **2.27.9, the Apex's and Nova's editor icons:** 2.27.6 removed `hellforge-data.json`, and the HellForge editor finds a mod stratagem's icon image only through its mod's data spec (`icon` resources), so the Apex's and Nova's pages showed the Recoilless's and Quasar's icons ("its icon's image was not found in its mod's data"). The spec is back with only those two icons (built from the mod's PNGs: no Steam install); the sound bank and the G-11's model stay in `data/`.
- **2.27.8, the Apex's and Nova's icons:** players saw the Apex fall back to the Recoilless's stratagem icon. Both stratagems' rows are now checked every 5 s: an icon that is not theirs is logged with what the row held (`AMW-20 icon:` / `LAS-44 icon:` lines) and set again (`src/soa_icons.c`).
- **2.27.7, the HellForge editor:** the P-44 Mist and R-40 Sightliner have a record of their own in every component of their bases (`own_all`), so the editor gives them every field of the P-19 Redeemer's and R-63CS's pages. Up to 2.27.6 they owned only their projectile, weapon data, magazine, reload and customization records, and the editor's Mist page had 18 fields: its magazine size and most of the rest could not be changed.
- **2.27.6, no Steam install:** what `hellforge-data.json` built is now packed in `data/` as HellForge built it (`007e093ca718ca1a.patch_2`: the Apex and Nova editor icons; `2404fa21fe49c32d.patch_3`: the Wwise bank `0xC62F923580B9695C` and its dependency, which the spec read from a Steam install; `9b0e4447df81f72e.patch_0`: the G-11 token's model copy), and the spec is gone: no Steam install, no GET THEM FROM STEAM, nothing built at session start.
- **2.27.5:** the README rewritten for posting (installation, requirements, features, ownership, known limits); no code change.
- **2.27.4, HellForge 0.4:** builds against the 0.4 SDK (16) again (the showcase hook by name through hf->hook_function, the 2.26 armory hook and ownership check removed), and the G-11's model copy goes in the caltrops' own bundle instead of a package of its own, which 0.4's data spec refuses. On 0.4 there are no mod warbonds: the warbond file is ignored and the items come with owning Scope of Authority, as before 2.25.
- **2.27.3:** the showcase defaults to the pose and backdrop chosen in game: Castellan's Creed's pose in front of Python Commandos' jungle (F9, F10 and soa-cosmetics.ini still change them).
- **2.27.2:** the backdrop beside the warbond's card (each warbond's own level and particles): Python Commandos' jungle by default; `showcase_backdrop` in soa-cosmetics.ini, F10 in the Acquisition Centre steps through the 24 this build has (the live game has no others).
- **2.27.1:** the G-11 is 2 by 1 again; the Helldiver beside the warbond's card wears the SS-33 Mimetic Marshal set and the Mimetic Mesh cape; its pose is one of this build's warbond poses (`showcase_pose` in soa-cosmetics.ini, F9 in the Acquisition Centre steps through them).
- **2.27.0, player cards and the G-11:** the game's card records are {item, material, names}, not {material, names, item}: up to 2.26 SoA wrote the two cards' looks into two of the game's own cards (records 31 and 89) and its own items were no cards at all (the warbond's dot, page 1's wrong card). The card table is now moved, as HellForge moves the warbond table, with the Mimetic Mesh and Boundary Banner as new cards 90 and 91 (new item ids: bought again on the warbond). The G-11 on page 1 (35 medals) is now a weapon whose every record is the caltrops', listed in the armory (the game zeroes an unlisted throwable's item type: the dot and the crash).
- **2.26.3:** the G-11 tile is taken off the warbond again: it stayed a dot and selecting it crashed the game. The caltrops come with owning the warbond, as in 2.25.
- **2.26.2:** the G-11 token and the Boundary Banner card had item type 0 in the game's item registry, which the warbond draws as a dot with no price or details. They now take their template's type (the G-12's, a player card's).
- **2.26.1:** the G-11 tile is 1 by 1 and 35 medals; its token copies the G-12 High Explosive (the Frag's catalogue entry carries a requisition price). The log lists what the game's item registry holds for the warbond's items (`registry:` lines).
- **2.26.0, the G-11 Caltrops on the warbond:** HellForge's warbonds can only sell its catalogue's items and mods' weapons, so page 1 sells a G-11 token (a copy of the G-6 Frag under the caltrops' model and name, left out of the armory). Holding it is what puts the real caltrops in the armory.
- **2.25.8, the preview videos:** each id in the game's preview table sits before its own video, not after it, so 2.25.7's Apex played the Nova's video and the Nova the AT emplacement's. The live videos now ship under the ids the two stratagems actually play.
- **2.25.7, the preview videos:** 2.25.6 pointed the Apex and Nova at two rows no stratagem of this build uses, but the game had already read those rows' videos (a minefield, the AT emplacement). The live Apex and Nova videos now ship under those two rows' video ids instead.
- **2.25.6, the preview videos:** the game reads its preview table in place, by a stratagem's own id (+0x08). 20 s after start, every stratagem record is scanned; two table rows no stratagem names become the Apex's and Nova's, carrying their live videos, and the two stratagems point at them (`preview videos:` lines). `[preview] video = off` in amw20-apex.ini turns it off.
- **2.25.5, the preview videos (probe 3):** 2.25.4 found no pointer to the video table: the game copies its rows. A read-only scan logs where the Recoilless's and Quasar's rows (keys and video ids) sit in memory (`video probe:` lines).
- **2.25.4, the preview videos (probe 2):** 2.25.3 found that a stratagem's record names its preview video by its own 32-bit id (+0x008), the low half of a row's key in a static table in game.dll (+0x21EE6B8, 111 rows) that no code or pointer in the image names. A read-only scan on its own thread, once the game is in the ship, looks for the run-time pointers to that table (`video probe:` lines), so a copy with rows for the Apex and Nova can take its place.
- **2.25.3, the preview videos (probe):** 2.25.2 found no video id in the Apex's or Nova's stratagem record, so the previews stayed the Recoilless's and Quasar's. The ids are rows of a static resource table in game.dll (+0x21EE8C8), each with a key; a read-only probe logs that table, the Recoilless's, Quasar's, Apex's and Nova's records, and any word naming a row's key or index (`video probe:` lines), to find how a stratagem picks its video.
- **2.25.2, the warbond's pictures and the stratagem videos:** the Apex and Nova stratagem icons (the live game's, with the weapon silhouettes drawn in) are whole in memory: they were streamed textures, their full 256 x 256 in the .stream file, and the warbond's tiles drew only the 64 x 64 kept resident. The four weapon silhouettes (Apex, Nova, Sightliner, Mist: the HUD, armory and loadout icon) and the emote's picture are 4x the live game's (1200 x 288, 608 x 288, 1024 x 1024), which has them no larger. The Apex and Nova play the live game's own preview videos (the two of its 98 HellForge's build lacks, in `data/e4d793e60c63aa56.patch_0`): `soa_video.c` finds the word of each stratagem's record naming the Recoilless's or Quasar's video and names the new one, and logs it (`video:` lines).
- **2.25.1, the warbond:** the pages laid out as the live game's (the body armours 2x2, the Mimetic Mesh card a tall 1x2, the capes 1x1 and, for the Boundary Banner, 1x3, the Focal Point helmet 2x2, the Apex 2x1, the emote 2x3, the title 1x2, the Mist 2x1); 2.25.0's 2x3 armours were framed too tightly, its 1x2 Boundary Banner cape was a dot and its 1x1 card cropped. The card is the warbond's key art (`card.png`).
- **2.25.0, the warbond:** the Scope of Authority warbond is in the Acquisition Center (`hellforge-warbonds.json`, HellForge's mod warbonds): its three pages as the live game's, in medals at the live prices, page 2 opening at 120 medals spent and page 3 at 145. Page 1: the R-40 Sightliner, the SS-33 Mimetic Marshal armour and helmet, the Mimetic Mesh cape and player card. Page 2: the AMW-20 Apex, the SS-15 Focal Point armour and helmet, the Boundary Banner cape and player card. Page 3: the LAS-44 Nova, the P-44 Mist, the Manual Ballistic Projection Protocol emote and the LONGSHOT title. Left out: the Super Credits (HellForge never sells them) and the G-11 Caltrops (the mod adds them to the game's item list itself, which the backend does not see: they stay in the armory for owners, as before). The SS-500 Pale Prosecutor set stays the Superstore's: it is not sold, and is yours with the set as before. Each item is bought once with medals and is not in the armory until it is (a profile with everything unlocked has it all). The warbond shows only for players whose synced account owns Scope of Authority: for anyone else its items are locked, so it sells nothing and HellForge leaves it out. The cosmetics' entries in registered-items.json now name each item (`giblett/soa/...`, was `kit`, `card`, `title`, `emote`), the names the warbond sells them by.
- **2.24.8, R-40 Sightliner:** no underbarrel or muzzle section again on HellForge nightlies from 21 Nov 2026 (PR #498): HellForge now builds the customize screen's list in a longer frame of its own and shows that one, which the mod's filter did not reach (mods' hooks run before HellForge's). The mod finds the frame after the build and filters it too; with an older HellForge or `HELLFORGE_CUSTOMIZE_LIST=0` nothing changes.
- **2.23.4, R-40 Sightliner:** its iron sights draw the live Sightliner's iron sights, not the reflex sight: HellForge swaps a copy's model only where the base's settings name it by the base's own key, which the reflex sight's do not in this build, so the copy's optic model setting (customization +0x78) is set to the iron sights' model by the mod.
- **2.23.3, R-40 Sightliner:** its iron sights lose the reflex sight's red dot: the copy's crosshair setting (customization +0xA8, the reflex's 0 / 0.2) becomes the Sightliner's own, kept so when HellForge remakes the settings.
- **2.23.2, R-40 Sightliner:** its iron sights show: the copy is now of the REFLEX SIGHT (1x), whose settings name an
  optic model to replace (this build's IRON SIGHT names none, so 2.23.1's drew nothing), named Iron Sight. Their model
  (built by HellForge from the Steam install) is now in `data/2404fa21fe49c32d.patch_2`: no Steam install or GET THEM
  FROM STEAM needed. The 2x, iron sights and Extended magazine lock at their levels (2.23.1 locked them, then its owned
  flags step unlocked them again).
- **2.23.1, R-40 Sightliner:** its iron sights are the live game's own (SIMO Iron Sights: a copy of this build's IRON
  SIGHT drawing the live Sightliner's iron sight unit, which `hellforge-data.json` reads from your Steam install: press
  GET THEM FROM STEAM on the Mods page once). The 2x red dot, iron sights and Extended magazine are shown locked at their
  live levels while the Sightliner's own mastery is below them (2.23.0 showed them unlocked at any level: the mod's
  attachments are owned with the weapon).
- **2.23.0, R-40 Sightliner customize screen as the live game's:** optics the 10x (its start), 1.5x red dot (level 3),
  iron sight (9, the game's IRON SIGHT, added as the 2x is), 4x combat scope (18) and 2x red dot (22); magazines its
  standard one and the Extended (13). The R-63CS's reflex, holographic and reflex MKII sights are out of the screen too
  (they were out of the armory list only), the shown levels are the live game's, and each section is in level order.
- **2.22.2, R-40 Sightliner:** the customize screen has no muzzle section either (its one muzzle, its own, is always fitted, as the live game shows none); `customize_muzzle = shown` in `r40-sightliner.ini` keeps it.
- **2.22.1, R-40 Sightliner:** its one muzzle draws the Sightliner's own muzzle: the live game's default muzzle item
  hangs the Drake's brake on it in this build, so a copy of that item of its own (HellForge's add_attachment, the same
  stats) names the Sightliner's muzzle unit; a saved Drake or R-63CS muzzle becomes it. Its starting optic is the 10x
  again: the 2x red dot was a level 1 reward beside it and became the default, and is now level 22's (the live game's).
- **2.22.0, R-40 Sightliner:** the Standard and Extended magazines (and the 2x red dot and Drake brake) show again: their
  step expected the game's 9 attachment blocks, and HellForge adds one more when a mod adds an attachment of its own (the
  LAS-55 Partisan's 10x), so it refused ("the definitions step refused"); any blocks after the game's 9 are now taken.
  The customize screen has no underbarrel section, as the live Sightliner: its underbarrel entry is taken out of the
  screen's list and the list's count lowered with it (the LAS-55 Partisan's way); `customize_underbarrel = shown` in
  `r40-sightliner.ini` keeps it.
- **2.21.0, HellForge 0.5 nightly:** the R-40's Standard and Extended magazines (and its 2x red dot and Drake brake) are
  back: HellForge moves the item catalogue and widens it, and the magazines' catalogue step still read the old place, so
  it refused ("the catalogue step refused") and the Sightliner had no magazine choice. It now finds the catalogue where
  HellForge put it (`src/hf_state_moves.h`, DiverKit's copy). The P-44 Mist's default attachments are set through
  HellForge's named WeaponCustomization fields before the armory first reads them (no Redeemer flashlight on the Mist's
  first armory visit). Ownership: the session's own profile is read (HellForge names it for the game; before, the
  launcher's selected one, else "default"); the account sync must be one HellForge 0.5 honours (synced with 0.5, at most
  14 days old), else the log says to sync again; and in HellForge's Linux sandbox, which hides the account sync from
  mods, the log says to turn off Settings > Sandbox instead of "no synced account". Still builds on HellForge 0.4.
- **2.20.0, R-40 Sightliner attachments as the live game's:** its optics are the 10x, the 1.5x and 2x red dots and the
  4x combat scope (the R-63CS's reflex, holographic and reflex MKII sights are out); its one muzzle is the Drake brake (the
  R-63CS's four muzzles are out); no underbarrel; the Standard and Extended magazines as before. The 2x red dot and the Drake
  brake are added as the magazines are (a catalogue row owned with the weapon, its armory list, its mastery's level 1). A
  saved reflex or holographic sight becomes the 10x and a saved R-63CS muzzle the Drake brake (profile.json, as grips
  since 2.19.11), from the next game start. Not done: the live game's SIMO iron sights (newer than this build), and the
  upgrade path's later levels (it still shows the R-63CS's order for what remains).
- **2.19.15:** the HellForge editor 0.4.2 splits its catalogue into an index and one file per section (format 2), so the
  mod's pages were left out ("the catalogue is of another format") and the AMW-20 Apex and LAS-44 Nova had no page
  ("stratagem type 148 has none"). With a format 2 catalogue the mod adds the Apex's and Nova's page templates to its last
  file; the R-40 Sightliner's and P-44 Mist's pages are the ones that editor makes itself for mods' weapons (copies of the
  R-63CS's and P-19 Redeemer's on their own records). Format 1 editors get the mod's pages as before.
- **2.19.14:** the game crashed while building the Sightliner (equipping it, or a mission loading with it) since 2.19.12:
  the Standard magazine had no entity delta, and the game reads the equipped magazine's delta without checking that there
  is one. The Standard now uses the Justice Short magazine's delta (no weapon of this build offers it), which the mod keeps
  equal to the Sightliner's own magazine counts and reload, so the editor's "Standard magazine" rows still change it (from
  the next respawn).
- **2.19.13:** the shared game-thread tick's own hook (used when HellForge's 16 slots are all taken) runs its callbacks
  once per frame. The game calls the hooked function from two places, the frame update and a second caller, and on some
  setups only the second reaches it; the hook ran the callbacks on every call, so where both reach it they ran twice a
  frame (with their timers at double speed, for this mod and for Armored Overhaul, DiverKit and Transmog when they join
  the tick). It now runs them from the frame update's call, and from the second caller when the frame update has not
  called for 250 ms, and logs once how many calls ran them.
- **2.19.12:** HellForge's editor could not change any attachment or magazine value (every weapon's, perks' too where they
  are entity deltas) while Scope of Authority was on: "set_stat EntityDelta ... refused: the delta's table or ownership is
  not as reviewed". The Sightliner's magazines were added by copying the game's entity delta table with two settings more
  and pointing the game at the copy; HellForge only writes a table where the game put it. Nothing is moved now: the
  Standard magazine has no delta (its values are the Sightliner's own records, so the Ammunition rows on its editor page,
  now titled "Standard magazine", change it: capacity, starting, spare, from supply and reload), and the Extended takes an
  unused magazine delta's settings in place (key 19a58494794fbd84). The Extended's reload follows the Sightliner's own; its
  counts and ergonomics can be set in `r40-sightliner.ini` (`extended_capacity`, `extended_starting`,
  `extended_from_supply`, `extended_spare`, `extended_ergonomics`, `extended_reload`; 15, 4, 6, 6, -11, 0 = the
  Sightliner's). HellForge's editor saves magazine values only for the magazines in its own stats list, which the
  Extended is not, so it has no editor rows.
- **2.19.11:** R-40 Sightliner: a grip saved on it before 2.18.0 (when the armory still offered the R-63CS's grips) left
  the Helldiver's left arm sticking out to the side: the Sightliner has no underbarrel mount, so the grip hung from the
  gun's root and the left hand reached for it. The mod now replaces any grip saved on the Sightliner with No Underbarrel
  in the profile HellForge keeps (`profiles\<profile>\profile.json`, checked at the start and whenever it changes; a
  copy from before the first change is kept as `profile.json.soa-backup`). The game reads that file when the session
  starts, so the fix shows from the next game start; the log says when it changed something
  ("R-40 saved attachments"). Its armory description is the live game's ("A heavy bolt-action sniper rifle...").
- **2.19.10:** the mod's game-thread update (the mod menu, the Sightliner's magazines, the camouflage, the Caltrops, the
  Apex knockdown) is on the tick shared with the author's other mods (`src/tm_tick.c`: DiverKit, Armored Overhaul, HD2
  Transmog Foundation): one HellForge slot for all of them, and on a long mod list, with all 16 of HellForge's slots
  taken, the shared tick hooks the game's per-frame update itself and runs them there. Before, with no slot left, those
  parts never ran.
- **2.19.9:** SS-500 Pale Prosecutor ownership: an account's inventory holds the armour and helmet under their own item ids
  (209171707 and 351568294), not the armour kits' ids the mod looked for, so a player with the armour or helmet but not
  the Arctic Decree cape was told they did not own the set. Those two ids now count too.
- **2.19.8:** P-44 Mist: aiming uses its own iron sights. Its data names the PISTOL REFLEX SIGHT as its default optic,
  but its model has no optic mount (no attach_optic node): the live game leaves the sight off, while this build hung it
  from the gun's root and aimed through it, low and right against the gun. Its default optic is now No Optics (the
  other pistols' default) and its armory list leaves the reflex sight out (when No Optics is in it). A Mist you already
  customised keeps its saved optic: pick No Optics in its armory.
- **2.19.7:** R-40 Sightliner: the first-person partial reload (a round still chambered) had no clip in this build, so the
  arms stayed still while the magazine went in: the Steam build's (f0d96f925f0c5802) is now in
  `data/18235e0c9ec0e636.patch_0`, re-timed like the others to the R-63CS's 2.25 s.
- **2.19.6:** R-40 Sightliner: its bolt pull has a sound: the Constitution's sound bank (wep_bar_bolt_action_rifle,
  this build's own) is in `data/2404fa21fe49c32d.patch_1`, as the Constitution's bolt-action ability it fires with plays
  that bank's bolt sounds, and its sound type is the bolt-action rifles' (Equipment +0xD8 5, the live Sightliner's).
  Its reloads are re-timed to the R-63CS's reload ability (3.167 s, and 2.25 s with a round chambered), which ended
  them early: the live game's clips (Helldiver, first person and the gun's own) keep their motion, with the magazine
  out, the new magazine in and the bolt where the R-63CS's ability expects them, the pauses shortened most
  (`tools/slreload.py`). The partial reload plays its own clip again. Its reload kind (WeaponReload +0x40) is the live
  Sightliner's (9512bf45, the Constitution's) instead of the R-63CS's (8e929178), the likely reason the magazine was not shown during the reload. The mod
  menu also works with CowboyBingus' Vanilla Plus Megapack's own HellForge build: without the Universal Mod Menu the
  rows go to that pack's Mod Options Menu (its C API, `vpm_mom_api`), in the MODS tab under Scope of Authority.
- **2.19.5:** the Extended magazine's model (462fc89d4903b33d, the Justice Standard magazine's) and its bones are in
  `data/2404fa21fe49c32d.patch_1` beside the Standard's, which shares their material and textures (taken from this
  build's archive b60a5080bcdc100f, which is not a package HellForge can load: 2.19.3's and 2.19.4's attempts are gone).
- **2.19.4:** the customise menu crashed with 2.19.3: it needs a slot's equipped choice in the list, so "No Underbarrel"
  is kept (the Underbarrel section shows it alone). The Extended magazine's package is also asked for through
  HellForge's load_package (at the install and at each mission start; the log gives its state), as the game did not
  list it for the hold in 2.19.3.
- **2.19.3:** the Extended magazine's model: it is in the Justice Standard magazine's package (b60a5080bcdc100f), which the
  game loads by that magazine's own id, so the package is now held for the session with the armour's. The Underbarrel
  section is hidden (its "No Underbarrel" is left out of the list too, so the slot has no choices);
  `underbarrel = shown` in `r40-sightliner.ini` keeps "No Underbarrel".
- **2.19.2:** the customise menu still crashed with 2.19.1: a saved customization keeps its choices by the slot list's
  positions, and dropping the underbarrel slot moved the paint slot into its place (the saved underbarrel read as a
  paint scheme). The slot list is left as it is; the underbarrel offers only "no underbarrel". `magazine_choices = off`
  in `r40-sightliner.ini` leaves the magazines out.
- **2.19.1:** the customise menu crashed with 2.19.0: the Sightliner's default attachment list had been changed by
  HellForge (its default ammunition entry removed, the rest moved up), so the Standard magazine's id went into the
  Internals entry. The list and the slot list are now read and rewritten whole: the underbarrel default and slot
  dropped, Standard set as the magazine default.
- **2.19.0, R-40 Sightliner magazines (experimental):** the live Sightliner's two magazines in its armory: Standard (its
  default, the live RIFLE Simo. Short: 10 rounds, 6 spare at the start, 8 from a resupply, 8 at most) and Extended (the
  live RIFLE Simo. Standard: 15 rounds, 4 / 6 / 6, ergonomics -11), with the live names and models (this build's Justice
  rifle magazines have both models). They are put in the way Trio Side Attachments puts in its sight (`src/sl_mags.c`):
  copies of the Justice magazines' definitions and entity deltas with the live values, two catalogue rows and mastery
  rewards copied from the Sightliner's 10x scope (owned with the weapon), added to its armory list. The underbarrel slot
  is removed (the live Sightliner has none; the laser/flashlight is no longer offered either). If any step's checks fail,
  nothing is added and the log says which step; the Sightliner then stays as in 2.18.0. Not yet tested in game.
- **2.18.0, R-40 Sightliner:** no underbarrel grips. HellForge gives an added weapon its base's armory options, so it
  offered the R-63CS's Angled Foregrip (with and without laser), Vertical Grip and Vertical Grip Flashlight, which the
  live Sightliner does not have; the armory's attachment list (game.dll 0x1370420, the hook Trio Side Attachments uses) now
  leaves them out for the Sightliner only. No underbarrel and the laser/flashlight stay. A grip already equipped stays
  until another underbarrel is chosen. Its spare magazines are the live game's with its default magazine (RIFLE Simo.
  Short): 6 at the start, 8 from a resupply, 8 at most (8 / 4 / 8 before). The live Sightliner's second magazine (RIFLE
  Simo. Standard: 15 rounds, 4 / 6 / 6 magazines, ergonomics -11) is not in HellForge's game build and is not added yet.
- **2.17.0, the live game's 29 October 2026 update (AMW-20 Apex):** its damage row's demolition 15 -> 30, its round
  60 -> 20 mm, and its stratagem's traits Anti-Tank in place of Armor Piercing (the live row's 0x900B, the Recoilless's
  too), with the live trait labels (anti-tank, rounds reload, team weapon). The mod menu's round size defaults to
  20 mm, 60 mm is the pre-update size; it is saved under a new key (`soa_apex_round`), so a 60 mm saved before is not
  carried over. The update changed nothing else of the warbond's or the Pale Prosecutor's in the live tables
  (entities, attachments, explosions and passives are byte for byte the same).
- **2.16.1, ownership:** the mod finds HellForge's folder from the `mods` folder above it, so it reads the account sync
  whether HellForge unpacked the zip (`mods\.unpacked\<mod>`) or the player extracted it (`mods\<mod folder>`).
  2.16.0 and before always went three folders up: an extracted copy looked for the account sync in the Windows user
  folder, found none, and locked all the content even for owners. The log's ownership line now names the folder read.
- **2.16.0, LAS-44 Nova:** two community Nova mods folded in. The Nova's model and its animation are those of
  "LAS-44 NOVA ScopeFix" (Nexus 17711) in `data/cf1acde501ccfa1b.patch_1` (`tools/novascope.py` swaps them into the
  shipped patch; every other resource in it is unchanged). It draws and holsters with the RS-422 Railgun's animations,
  as "LAS-44 Nova - Railgun draw and holster" (Nexus 18107) does with a settings-file replacement: here they are two
  more words written on the Nova's own equipment record, so the game's own files are not touched and the Quasar keeps
  its own. `holster = quasar` in `las44-nova.ini` turns that off. Not yet tested in game.
- **Everything is in `data/`** (since 2.11.3): the models, animations, textures, particles and banks taken from the
  newer build are packed as HellForge built them for game build 25480438, so no Steam install is needed. The
  generator's spec is kept in `tools/` for rebuilding. Personal use, content owned: do not publish this mod.
- **AMW-20 Apex** (`src/amw20_apex.c`, `src/apex_patches.h`, `amw20-apex.ini`): a GR-8 Recoilless Rifle copy with its
  backpack feed and assisted reload, the Apex's model, animations, firing sound and values. Stratagem down, left,
  right, right, right. Team reload uses the Autocannon's loader motion (the Apex's own needs newer abilities).
- **LAS-44 Nova** (`src/las44_nova.c`, `src/nova_patches.h`, `las44-nova.ini`): a LAS-99 Quasar Cannon copy with the
  Nova's model, effects, sounds, values and ION SCOPE 4x (3.5/2.5/1x, each level zooms the whole view as in the newer
  build). Stratagem down, down, left, right, up.
- **G-11 Caltrops** (`src/g11_caltrops.c`): this build already has the throwable, but the local backend's item list
  lacks it. It is added to the game's own item registry as a copy of the G-6 Frag's entry under the caltrops' id, as the
  Cut Content Adder does for its items (its own caltrops entry fails in this build).
- **R-40 Sightliner** (`src/r40_sightliner.c`, `src/sightliner_patches.h`): an arsenal weapon copied from the R-63CS
  Diligence Counter Sniper (same components, grip, magazine and 10x scope) with the Sightliner's model, state machine,
  animations and muzzle flash from the Steam build and its values from the newer build: 40 rpm bolt action,
  10-round magazine, 350 / 205 damage, AP 4, the Constitution's bolt-action firing ability and its own grip. Its gun
  state machine (`data/2404fa21fe49c32d.patch_0`, made from your Steam files) cycles the bolt on the Constitution's
  cycle event. The Constitution's Helldiver bolt pull plays the Sightliner's own Steam clips at their own speed (hip and
  aimed; this also changes the Constitution's), and the Sightliner sends its own reload signal, so the Helldiver plays
  the Sightliner's Steam reload (`data/18235e0c9ec0e636.patch_0`); the R-63CS keeps its own. Its sounds and armory
  picture are the R-63CS's.
  Since 2.13 `src/sl_route.c` (from the Sightliner Animation Port Reference) gives the Helldiver the Sightliner's own
  reload and bolt events while it is held, the partial reload plays the full one, and the gun's bolt clip
  (`e63c9b3570413f3e`) is retimed so the handle moves while the hand holds it (lift 0.52 s, down 0.93 s).
- **P-44 Mist** (`src/p44_mist.c`, `src/mist_patches.h`): an arsenal weapon copied from the P-19 Redeemer with the
  Mist's model, magazine, gun state machine, animations, muzzle flash and textures from the Steam build (into the
  Redeemer's archive), the Steam build's Helldiver reload clips, and its values from the newer build: 400 rpm, 25-round
  magazine, recoil, spread, SMG grip, 110 / 18 damage, AP 2. Its reload and firing abilities and sounds are the
  Redeemer's. Since 2.12.0 its reload matches the live game (as the P-44 Mist 0.1.12 share does it): `src/mist_route.c`
  stops the game swapping the Redeemer's Helldiver reload events in for the Mist's (game.dll+11C3030), the gun's reload
  clips are the Steam build's untouched (no magazine offset), and its gun state machine keeps the stock extended in
  every state. `p44-mist.ini`: `reload = redeemer` uses the Redeemer's Helldiver reload instead; `onehand = twohand`
  plays the two-handed reloads for the one-handed types; `reload_ability`: whose reload ability it borrows.
- **Hellpods:** both racks hold their weapon where the newer build's own racks do, so neither sticks out of the top.

## Packed data

Since 1.5.3 everything the mod took from the Steam install (the spec that was `hellforge-data.json`) is packed in
`data/` as built by HellForge for game build 25480438: the mod needs no Steam install to build or load. The
`patch_1` files for an archive are those built patches, staged after the hand-made `patch_0` of the same archive.

Since 1.5.8 `data/18235e0c9ec0e636.patch_0` also carries every other Helldiver animation this build has whose Steam
version differs (55 more: weapon hold and draw poses among them, the Mist's included), so the Helldiver holds the new
weapons as the Steam build does.

Since 2.12.0 the Mist's gun reload clips and magazine are the Steam build's as they are (1.5.9's re-seat and the
in-game magazine tuner are gone); only its gun state machine's closed-stock state plays the open-stock clip.