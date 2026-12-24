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
- There are no other ready-made programs in the pack (no `.exe`, no other `.dll`).
- The helper scripts (`install`, `check-setup`, `undo`, `uninstall`, `collect-logs`) are plain PowerShell. They need no
  administrator rights and download nothing. `install`, `undo` and `uninstall` make a backup in
  `Documents\CookiesJar-backups` before they change anything. It stays on your PC and is yours to delete.
- Our mods do not open network connections of their own. Co-op features talk only through HellForge's own mod messages.
- `install` first compares every file of the pack with `files.sha256` and stops if one is missing or different.
- Every release lists SHA-256 checksums. If your download does not match them, do not install it.

## Download only from here

The only official place is this repository's Releases page. A copy from anywhere else may have been changed.
Antivirus tools sometimes flag game mods because they change a running game; compare the checksums if you are unsure.

## Your logs

`collect-logs` takes text logs only and replaces your Windows user name, PC name, Steam account number, network
addresses and e-mail addresses with placeholders before it makes the zip. `REPORT.txt` inside the zip lists every file
and what was replaced. Look inside before you send it.

## Reporting a security problem

Use the Bugs / Feedback form linked in the README and choose "A security problem". Please do not post details in public
before we had a chance to fix it. We never ask you to run a file, to sign in anywhere, or to send a password.
