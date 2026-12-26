# Security

## What this pack is, technically

- Mods are **source code**. HellForge builds them on your own PC, so what runs can be read first.
- **Three exceptions**, all made by others. The Helldrivers Warbond by BeelzebubSDS comes as a ready-made file, `helldrivers_warbond.dll`, because
  that is how its author publishes it. We have not seen its source. It is the file from version 0.4.53 on
  [its Nexus page](https://www.nexusmods.com/helldivers2/mods/19345); its SHA-256 is
  `e1944a95af23f1f63fc6800cddc7465cbf846a870633706181b27aef957f8752`. Rather not? `install.cmd -Skip Helldrivers-Warbond`
- The other two ready-made files have an open licence. `vanilla_plus_megapack.dll` is CowboyBingus's version 0.2.1; its public
  source is an older version, so we changed 12 numbers in the file itself to fit HellForge 0.5 (`COOKIE_PORT.txt` in its folder says
  which). SHA-256 `5bb83c85ed2537e846fa8c02bc93b7aaae8feab4101a98056c1c06ca3429f98f`.
  `hf_shared_dispatcher.dll` is enochlophobianumerophobia's file, unchanged, with its source beside it.
  SHA-256 `6ba2d2c4cf30d0db9eabc20458311b6f2951fdef3c8a95432361a00ed78f8315`.
  Rather not? `install.cmd -Skip Vanilla-Plus-Megapack,Shared-Callback-Manager`
- The optional HUD set brings Lua scripts packed the way the game keeps them: `Bingus-Shared-Loader` is CowboyBingus's v20, unchanged (its own manifest lists the
  SHA-256), `Driver-Hud` is FireScallion's 1.5.1 with one fix by us. They are only added when you start `2-ADD-HUD-DOUBLE-CLICK-ME.cmd`.
- There are no other ready-made programs in the pack (no `.exe`, no other `.dll`).
- The helper scripts (`install`, `check-setup`, `undo`, `uninstall`, `collect-logs`) are plain PowerShell. They need no
  administrator rights and download nothing. `install`, `undo` and `uninstall` make a backup in
  `Documents\CookiesJar-backups` before they change anything (in your user folder, when Windows blocks Documents). It stays on your PC and is yours to delete.
- Our mods do not open network connections of their own. Co-op features talk only through HellForge's own mod messages.
- `install` first compares every file of the pack with `files.sha256` and stops if one is missing or different.
- Every release lists SHA-256 checksums. If your download does not match them, do not install it.

## Download only from here

The only official place is this repository's Releases page. A copy from anywhere else may have been changed.
Antivirus tools sometimes flag game mods because they change a running game; compare the checksums if you are unsure.

## Your logs

`collect-logs` changes nothing, sends nothing and needs no administrator rights. It makes a zip on your Desktop; you decide
whether to send it. In the zip:

- **The text logs** of the one session you pick, from HellForge and its mods, and the mod list.
- **`PC.txt`**: Windows version, processor, memory, graphics cards and drivers, which card is chosen for the game, screen size, free space on the drives of
  Windows and HellForge, Visual C++ version, the kind of keyboard (QWERTY, AZERTY, QWERTZ); the names of your antivirus, whether
  Windows' protections are on, and what Defender did to files of HellForge or this pack; which programs from a fixed list of
  overlays and tuning tools are open; Windows' own records of the last 14 days about crashes of the game and HellForge, graphics
  driver faults, hardware errors, full memory and sudden power loss; HellForge's settings, the game's graphics and sound
  settings, files in the game folder that are not the game's, and whether the mods of this pack are whole.
- **`KEYS.txt`**: the key bindings you changed in the game.
- **`SUMMARY.txt`** and **`REPORT.txt`**: what stands out, how your last sessions ended, every file in the zip and what was replaced.

Replaced with placeholders: your user name, PC name, Steam account numbers (yours and other players'), Steam lobby numbers,
network and e-mail addresses, country and sign-in codes. Left out: saves, pictures, crash dumps, programs, and any list of
what is installed or running on your PC. Look inside before you send it.

`collect-logs.cmd -NoPC` leaves out the facts about the PC and Windows.

## Reporting a security problem

Use the Bugs / Feedback form linked in the README and choose "A security problem". Please do not post details in public
before we had a chance to fix it. We never ask you to run a file, to sign in anywhere, or to send a password.
