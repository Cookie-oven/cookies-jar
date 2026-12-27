# Manual: for people who like to do it themselves

`install.cmd` is the easy way. This page is the other way: what the files are, how to take only what you want, how our mods live beside yours, and how to go back.

## What is in the zip

| Part | What it is |
|---|---|
| `mods\<name>` | one mod per folder: `hellforge-mod.json` (name, id, version), `src` (the C code), and where a mod has them `data` (models, textures), `images`, `sounds`, `hellforge-stats.json` (plain numbers) |
| `mods\order.txt` | the order the installer adds them in |
| `install`, `check-setup`, `undo`, `uninstall`, `collect-logs` | helper scripts in plain text. Read them in Notepad; you need none of them |
| `backup-lib.ps1` | the backup part the scripts share |

Every folder in `mods` is a complete HellForge mod, and nothing depends on the scripts. `Helldrivers-Warbond` and `Vanilla-Plus-Megapack` come without their source code, ready-made by their authors.

## Take only what you want

With the installer (type this in a Command Prompt opened in the pack folder):

```
install.cmd -List
install.cmd -Only Hydra,Cerberus
install.cmd -Skip SSEO-Tuning,SHODAN-Extras,Lua-Stat-Ports
check-setup.cmd -Only Hydra
```

By hand, in HellForge: Mods page, **Add mods...**, then pick the `hellforge-mod.json` in the folder of each mod you want. You can pick several.

By hand, in a terminal:

```
"%USERPROFILE%\Documents\HellForge\app\cli\HellForge.Cli.exe" mod-add --file "mods\Hydra\hellforge-mod.json" --file "mods\Cerberus\hellforge-mod.json"
```

Some mods use another one:

| Mod | Uses | Without it |
|---|---|---|
| `SEAF-Artillery-Loadout` | `Cookie-Overlay` | nothing shows on screen |
| `Mini-Silo-Pack` | `Utility-Slot` | there is no slot for the missile pointer |
| `Fire-Mortar`, `Sterilizer-Acid`, `Speargun-Gas-HE`, `Liberator-Explosive`, `Expendable-Leadwall`, `Exoskeleton-Backpack` | `Explosives-Library-Fix` | some blasts are missing or plainer |
| `Driver-Hud` (optional) | `Bingus-Shared-Loader` (optional) | nothing shows on screen |
| `More-Plasma-Stratagems` | `Explosives-Library-Fix` | its stratagems cannot be picked |
| `SHODAN-Extras`, `SG-22-Heavy-Buckshot`, `Liberator-Explosive` | `SSEO-Tuning` | they load, but belong together: their numbers are tuned as one set |

## You already have mods

**Skins, armour, capes, sounds, voices: keep them all, in any order.** They still show on everything from the game. Our mods replace none of the game's own files: every model, texture and icon we add has a name of its own. We compared all of them with the game's 72,415 files: no match. That is about our own mods: Scope of Authority, by BeelzebubSDS, does change some of the game's files, so a skin for the same thing can clash with it. More Plasma Stratagems, by HadePasianax, changes three of the game's materials. Neither shares a file with ours.

- HellForge always lists gameplay mods above cosmetic ones, and in that list the top one wins. You do not have to put your skins on top: they do not touch the same files.
- A skin for a game weapon does not change our new guns, even where ours began as a copy of that weapon. They have their own models.
- Want to repaint one of our guns? Edit the textures inside that mod's own folder, or its `images`. A separate skin mod would lose, because gameplay mods stay on top.

**Mods that change numbers can overlap.** If another mod changes the same weapon as our tuning mods (`SSEO-Tuning`, `SHODAN-Extras`, `Lua-Stat-Ports` and the single-weapon ones in MODS.md), one of the two wins:

- Plain number files: the mod higher in the list wins. Use Move up and Move down on the Mods page.
- Mods with code are applied after all number files, so they win over those wherever they stand.
- Not sure? Leave our tuning out: `install.cmd -Skip SSEO-Tuning,SHODAN-Extras,Lua-Stat-Ports`. The new weapons do not depend on it.

**Helldrivers Warbond and Scope of Authority** are BeelzebubSDS's mods. You already have one of them from Nexus? A newer version than ours stays; an older one is replaced and goes into the backup. Do not want them: `install.cmd -Skip Helldrivers-Warbond,Scope-of-Authority`.

**More Plasma Stratagems** is HadePasianax's mod. A newer version than ours stays; an older one is replaced and goes into the backup. Its two extra settings (mortar charge, barrage grouping) only show in the MODS menu if you also have Bingus Shared Loader; everything else works without it. Do not want it: `install.cmd -Skip More-Plasma-Stratagems`.

**The HUD set** (`Bingus-Shared-Loader`, `Driver-Hud`, `Lua-Crash-Guard`) is added only by `2-ADD-HUD-DOUBLE-CLICK-ME.cmd`, or by name with `-Only`. Once it is there, `install.cmd` keeps it up to date. You already have that loader or DRIVER HUD switched on? Yours stays and ours is not added. Unlike our other mods, the loader replaces one of the game's own scripts, as every Lua loader does.

**DiverKit** is tanau4's mod, brought to HellForge by BeelzebubSDS. A newer version than ours stays; an older one is replaced and goes into the backup. Your presets stay as they are. Do not want it: `install.cmd -Skip DiverKit`.

**TOX-14 Avenger** is Jsonfiles1's mod. A newer version than ours stays; an older one is replaced and goes into the backup. It is built on the Sterilizer, so it shows once you own the Chemical Agents warbond. Do not want it: `install.cmd -Skip TOX14-Avenger`.

**Using Chef Shared Loader? Switch it off.** The game can crash when you pick an operation. One player had it with only that loader on; with it off the game ran normally. Why it happens is not known. Nothing in this pack needs it. Bingus Shared Loader is a different one: the optional DRIVER HUD uses it.

**Do not run both:** the Lua versions of DiverKit, One Truest Flag, Refresh Operations or the Vanilla Plus Megapack beside the ones here; or our `Utility-Slot` and MajorXAce's Utility Support Slot do the same job. `Explosives-Library-Fix` has the same id as hade's Explosives Library, so it takes its place; `undo.cmd` brings yours back.

## The backup, and going back

Before it changes anything, `install.cmd` makes a folder in `Documents\CookiesJar-backups` (when Windows does not let it write to Documents: `CookiesJar-backups` in your user folder, and it says so):

- `hellforge-mods.json`: your list exactly as HellForge keeps it: order, switches, the options picked in your packs
- `MOD-ORDER.txt`: the same list to read
- `mods`: a copy of every mod of yours that the install replaces, settings files included

After the install it checks that all your other mods are still there, in the same order, with the same switches, and says so.

```
undo.cmd
undo.cmd -List
undo.cmd -Backup 20261224-180000-install
```

`undo.cmd` shows what it will do and asks first. It removes what the install added, puts back what it replaced, and sets your order and switches as they were. Mods you added yourself since then stay. Run it again to go one step further back. It works after `uninstall.cmd` too.

Want everything copied, skins and all? `install.cmd -FullBackup` (this can take many GB). Another place for the backups: `install.cmd -BackupTo:C:\CookiesJar-backups` (with the colon, so the line cannot break in two when you paste it), and the same again for `undo.cmd`. A path with spaces needs quotes around it.

Without any script: close the game and HellForge, delete the folders of our mods from `Documents\HellForge\mods`, copy the ones from the backup's `mods` folder back in (each sits in a numbered folder), and put the saved `hellforge-mods.json` back.

## Balance it yourself, in the game (F8)

HellForge has an editor of its own, and our new weapons and backpacks each have a page in it.

- **1.** In the game, press **F8**. The editor opens.
- **2.** Find the weapon by its name, for example Impaler.
- **3.** Change a number.
- **4.** Press **APPLY** (or F9). HellForge keeps your change for the next start.
- **5.** Want to share it? **EXPORT** makes a preset you can give to a friend.

Good to know:


- What is there: the numbers the game itself keeps for that gun, such as rate of fire, handling, cooldown, and flight and damage of its rounds. How many differ per weapon: a lot for the Impaler, Throughline, Cerberus and Mallet, only a few for the Backtalk and Backhand.
- What is not there: what our own code decides (how the Backtalk picks a target, the Cerberus fusion, the Hydra's split). Those are in `src\config.h`, see below. Magazines and reloads of the two sidearms are not on their pages either.
- Playing together: your changes are yours alone, unless the host shares theirs. Then everyone plays with the host's numbers and cannot change them there.
- The editor is a mod of HellForge's own. If F8 does nothing, look on the Mods page whether it is switched on.

## Playing with a controller

New in 0.3.3, and nobody has tried it on a real controller yet. If something does not react, please tell us with the bug form and a log zip.

These use the buttons you already have in the game, there is nothing to set up:

- **Impaler:** your reload button plugs the cable in.
- **Hydra:** in third person, your aim button locks on, held or as a toggle.
- **Hailstorm:** hold fire to show the laser and steer the missile.
- **Destrier, Backtalk, Backhand:** your backpack button switches them on and off.

These two need a button of their own. In the game: Options > Controls > Controller, **MODS** tab (it comes with the Vanilla Plus Megapack, keep that on):

- **Utility Weapon:** draws the gadget of the Utility Slot (Hailstorm pointer, Solo Silo remote, C4 detonator). Press it again for your support weapon.
- **Refresh Operations:** new operations or missions on the galactic map, host only. Take a button the map does not use itself, or it does both.

On mouse and keyboard, key 6 and F6 work as before, and you can give both another key in the same menu. Key 6 stops once you use a key of your own for the Utility Weapon; a controller button leaves it on. Aim set to toggle on the mouse: the Hydra's lock now stays on until you press aim again.

## Change a mod

- The numbers worth changing are in `src\config.h` of most mods, with comments. Mods that are only numbers keep them in `hellforge-stats.json`.
- Change the copy in `Documents\HellForge\mods\<name>`. HellForge builds it again by itself at the next start. If the code has a mistake, that mod stays off and the Mods page shows the line.
- Co-op: everyone needs the same files. If you change a shared mod, give your friends your copy, or you cannot play it together.
- `install.cmd` leaves a mod alone when its version number is the same, so your changes survive. `install.cmd -Repair -Only Hydra` puts our original back (yours goes into the backup). A new version of the pack replaces your changed copy; that goes into the backup too.
- HellForge's own guide for mod authors is in `Documents\HellForge\app\sdk\docs`.

## Use our work in yours

- Code: GPL-3.0. Use it and change it; share your version under the same licence, with its source.
- Our models, textures and icons, where they are not built from the game's files: CC BY-NC-SA 4.0. Credit "Cookie", not for money, same licence.
- Sounds are reworked from the game and stay Arrowhead's. Those of the EXO-K Destrier also contain Sonniss recordings, which stay their makers'. We cannot give you rights to either.
- The two warbond mods are BeelzebubSDS's and More Plasma Stratagems is HadePasianax's, DiverKit is tanau4's, the TOX-14 Avenger is Jsonfiles1's: ask them, not us. `One-Truest-Flag` and `Refresh-Operations` are our code from fooguwu's and ryanb's mods: ask them too.
- Parts made by others keep their own licence: see CREDITS.md and LICENSE-NOTES.md.
