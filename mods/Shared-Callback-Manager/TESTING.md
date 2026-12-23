# Evidence and limitations

## Included binary

This release includes the provider DLL, 12,288 bytes, SHA-256 6ba2d2c4cf30d0db9eabc20458311b6f2951fdef3c8a95432361a00ed78f8315. It was built from the original provider source with the qualified Windows compiler and relative source paths. It passed 48 owned offline provider/ABI/lifetime/admission and SDK C/C++ delivery cases. This documentation revision preserves the DLL, implementation, portable header and example. No new native build or unchanged full suite was run for this revision.

Provider source src/provider.c is 8,877 bytes, SHA-256 71c00fe3dca5b69399f09913c6b2ab5ec12d70207b15fef766f21e716c8ca8e4. The portable Client SDK 0.2.0 header is 52,203 bytes, SHA-256 7736a18b34a4f2a6f35e2d705aab51dcf7b4fc53fe561ff79d9514a6679e53ed.

## Included binary: in-game observations

An in-game check on 2026-11-04 loaded this exact 6ba2 DLL. The session modset and cached file matched its size and hash, and the loader recorded successful initialization and loading. Eight integrated consumer mods reported SHARED/route 2, readiness, phase 4 and business callback milestones 1 and 120. The game exited naturally with code 0; the game job was empty and the backend stopped. Independent review and exact result acceptance covered these bounded observations.

These observations establish loading, shared callback delivery and normal closure in that configuration. They do not cover every gameplay feature, failure/recovery/lifetime/concurrency branch, co-op, maximum capacity, Windows thread usage, performance or sandbox behavior. The session reported sandboxed:false. A callback checkpoint is a minimum observed milestone, not a final-session callback total.

## Earlier capacity observations: a different binary

The original provider 0.1.0 DLL used in the earlier capacity sessions was 12,800 bytes, SHA-256 994d3a59bee63a5c23ac8b66282ab2d8b580a6e15b5077c86007aa312ad51a4e. It is not included here. Source equality does not make these two DLL hashes the same runtime artifact.

The configured test using that original DLL admitted 17 synthetic channels through SHARED, with no raw callbacks added by the probe. Every channel reached callback checkpoints 1 and 120. With the provider absent, the same probe accepted 4 remaining DIRECT registrations; its fifth attempt received the explicit 16-callback-table-full message. One request was refused and 12 were not attempted. All 4 accepted direct channels reached 120. Both user-launched sessions exited naturally with code 0, empty jobs and stopped backends. Those observations were independently reviewed and exactly accepted for that bounded configuration.

That is 17 shared clients versus 4 remaining direct slots at probe admission, not 17 mods, 4 global slots, 13 observed refusals or a maximum 64-client game-capacity proof. The table's complete owner roster was not measured. The older capacity observations are separate from the included DLL's eight-consumer game check.

## Warnings and coverage limits

The included DLL's game check reported a network-census file-sharing warning. Two Beelzebub deferred-edit refusals and Scope of Authority's initial five P44 refusals matched older session messages. No provider fault was observed within the reviewed load/callback/exit scope; the warning causes were not investigated or assigned to this mod.

The earlier paired sessions also reported sandboxed:false and network-census sharing warnings. One earlier ON session reported an appeared Scope of Authority soa-menu.ini file; actor, content and cause remain unknown. These warnings have not been cleared or fixed here. No warning-free, network-security, global-integrity, perfectly matched settings, sandbox, Windows-thread or performance claim is made.

SDK startup paths retain owned offline Windows checks. The ready-path observations with integrated mods do not exercise every retry, timeout, refusal or arbitrary-consumer lifetime path. Native callbacks must follow the authoring contract; this provider cannot protect against arbitrary faulty consumer code.

## Release identity

The provider remains version 0.1.0 and the portable Client SDK remains code version 0.2.0. This sharing edition updates documentation and release metadata while preserving the game-observed runtime bytes. Retain the observations and limitations above when describing the release.
