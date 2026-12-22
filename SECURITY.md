# Security

## What this pack is, technically

- Mods are **source code**. HellForge builds them on your own PC. The pack ships no ready-made programs
  (no `.exe`, no `.dll`), so everything that runs can be read first.
- The helper scripts (`install`, `check-setup`, `undo`, `uninstall`, `collect-logs`) are plain PowerShell. They need no
  administrator rights and download nothing. `install`, `undo` and `uninstall` make a backup in
  `Documents\CookiesJar-backups` before they change anything. It stays on your PC and is yours to delete.
- The mods do not open network connections of their own. Co-op features talk only through HellForge's own mod messages.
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

Use the Bugs / Feedback form linked in the README and tick "security problem". Please do not post details in public
before we had a chance to fix it. We never ask you to run a file, to sign in anywhere, or to send a password.
