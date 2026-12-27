# Cookie's Jar

A pack of Helldivers 2 mods for **HellForge** that are built to work together: new support weapons and backpacks with
their own models and icons, sounds reworked from the game's own, a utility slot, an overlay, and a set of weapon tuning mods.

**Just want to play? Go to the website, it takes you through it step by step:** https://cookie-oven.github.io/cookies-jar/

> Fan project. Not made or endorsed by Arrowhead Game Studios or Sony Interactive Entertainment.

## What you need

- [HellForge **0.5.0-beta**](https://github.com/SkyeShade/HellForge/releases/tag/v0.5.0-beta) (mod SDK 20) with game build **25480438**. Other versions are not supported.
- Windows 10 or 11.
- The pack does **not** work on the live Steam game without HellForge.

## Install

1. Download the newest `CookiesJar-<version>.zip` from the **Releases** page. Do not use "Download source code": it has no game data.
2. Compare the zip with the SHA-256 checksum listed beside it.
3. Unpack it: right-click the zip, **Extract All...**. Starting the installer inside the zip does not work.
4. Optional: double-click `check-setup.cmd`. It only looks: it tells you whether your HellForge fits and what would be added.
5. Close the game. Double-click `1-INSTALL-DOUBLE-CLICK-ME.cmd` (the same as `install.cmd`). It first makes a backup (your mod list, its order, and every mod it would
   replace) in `Documents\CookiesJar-backups` (or in your user folder, when Windows blocks Documents), then adds the mods and builds them. If HellForge refuses one, nothing is changed.

The mods are source code; HellForge builds them on your PC during the install. Three exceptions, all made by others, come
ready-made: Helldrivers Warbond, Vanilla Plus Megapack and Shared Callback Manager (see [SECURITY.md](SECURITY.md)).

**Update:** unpack the new zip and run `install.cmd` again. It replaces what changed and leaves the rest alone.

**Undo:** double-click `undo.cmd`. It takes the last install back: what was added goes, what was replaced returns, and your
order and switches are as they were.

**Remove:** double-click `uninstall.cmd`. It removes only this pack's mods, after asking. Your other mods stay.

## The HUD (optional)

Double-click `2-ADD-HUD-DOUBLE-CLICK-ME.cmd`. It adds **DRIVER HUD** by **FireScallion** (hull, ammunition, reload, tires and seats while you sit in a tank
or FRV), **Bingus Shared Loader** by **CowboyBingus**, which it needs, and our own Lua Crash Guard. Only you see it, friends need nothing.
It is not in the normal install, because not everybody wants Lua mods. **Chef Shared Loader** must be off: with it on, the game can crash when you pick an operation.

## Playing together

Everyone in the lobby needs the same HellForge and the same mods in the same versions: the easy way is that all of you install
the same issue of this pack. That also means: with the pack switched on you cannot join players who do not have it, and they
cannot join you. Tuning that is only numbers, skins and HUD tools may differ. [MODS.md](MODS.md) says it for every mod.

## You already have mods?

Keep them. Skins, armour, capes, sounds and voices work beside this pack in any order: our own mods replace none of the
game's files (Scope of Authority and More Plasma Stratagems do
change some, so a skin for the same thing can clash with them). The installer checks afterwards that your other mods are all still there, in the same order, with the same
switches. Mods that change the *numbers* of the same weapons can overlap with our tuning mods: [MANUAL.md](MANUAL.md) says
who wins and how to leave our tuning out.

## Your own balance

Press **F8** in the game: HellForge's own editor has a page for each of our new weapons and backpacks. Which numbers it reaches: [MANUAL.md](MANUAL.md).

## Do it yourself

Only some of the mods, no scripts, changing the numbers, using our code: [MANUAL.md](MANUAL.md).

## What is inside

See [MODS.md](MODS.md) for every mod with its version and status.

Not everything is ours. **Helldrivers Warbond** and **Scope of Authority** are made by **BeelzebubSDS** and are here with
their permission. They bring two paid warbonds to HellForge, so **you need to own the warbond** in the real game: buy it there,
then sync your account in HellForge (Profile > Account sync). Until then its weapons and gear stay locked. Don't want them?
`install.cmd -Skip Helldrivers-Warbond,Scope-of-Authority`

**[Six of our guns](MODS.md)** are still built on a gun from a warbond. By HellForge's rules they show only if your account owns it, and after
an account sync (Profile > Account sync): **Steeled Veterans** (Triumvir), **Viper Commandos** (BoomStick), **Control Group** (Impaler and
Throughline), **Python Commandos** (Cerberus), **Siege Breakers** (Mallet).

**[More Plasma Stratagems](https://www.nexusmods.com/helldivers2/mods/18532)** is made by **HadePasianax** and is here with their permission, with
models and textures by **Flash**, **TalismanH** and **Crusader555**. It needs no warbond.

**[DiverKit](https://www.nexusmods.com/helldivers2/mods/16493)** is made by **tanau4**, brought to HellForge by **BeelzebubSDS**, and is here with their permission. It saves
your whole loadout as a preset and puts it on again with a double-click. It only equips what you have unlocked.

**[TOX-14 Avenger](https://www.nexusmods.com/helldivers2/mods/18981)** is made by **Jsonfiles1** and is here with their permission: an acid sprayer support weapon.
It is built on the Sterilizer, so it shows only if you own the **Chemical Agents** warbond.

**Vanilla Plus Megapack** is by **CowboyBingus**; **EXO Beacon Launcher** and **Shared Callback Manager** are by
**enochlophobianumerophobia**. All three have an open licence. **One Truest Flag** and **Refresh Operations** are ideas by
**fooguwu** and **ryanb** that we rewrote for HellForge. Yours, and you want it changed or gone? Tell us, we do it at once.

## Feedback: three ways in

| | For | Link |
|---|---|---|
| **Bugs / Feedback** | something broke, or you want to tell us what you think | https://tally.so/r/bZkM5g |
| **Ideas / Concepts** | something you want us to make; pictures and videos welcome | https://tally.so/r/kbA4d1 |
| **Commissions** | a mod made for you, closed for now | https://tally.so/r/vXBaGv |

No account is needed for any of them.

### Sending logs with a bug

Double-click `collect-logs.cmd` and pick the play that went wrong. It makes one small zip on your Desktop with the text
logs of that session and the facts that help with a fault: how it ended, your PC, Windows and graphics driver, Windows' own
crash records, the game's settings and whether the pack's mods are whole. Your user name, PC name, Steam account number and
network addresses are replaced by placeholders first. Nothing is sent: you attach the zip to the bug form yourself. The full
list is in [SECURITY.md](SECURITY.md#your-logs). Without the facts about the PC: `collect-logs.cmd -NoPC`.

## Questions

Add Cookie on Discord: `cookie_in_the_oven`. Say which mod it is about, so the request is not taken for spam.
Bugs are better sent through the form: it takes the log zip.

## Safety

Read [SECURITY.md](SECURITY.md). Short version: download only from this repository's Releases page, check the checksum,
and remember we never ask you to run a file or to sign in anywhere.

## Licence and credits

- Our code: GPL-3.0. Our art: CC BY-NC-SA 4.0. The sounds are reworked Helldivers 2 audio and stay Arrowhead's, but for recordings from the Sonniss GDC audio bundles in the EXO-K Destrier. Details in [LICENSE-NOTES.md](LICENSE-NOTES.md).
- The mods made by others belong to their makers and are not under our licences.
- Other people's work and who made it: [CREDITS.md](CREDITS.md).
