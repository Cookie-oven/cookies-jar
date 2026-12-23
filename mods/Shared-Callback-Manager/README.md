# Shared Callback Manager 0.1.0

Shared Callback Manager lets compatible HellForge mods share one game-update slot, leaving more slots available for other mods. It does not change gameplay by itself or automatically add support to other mods.

## Installation

Use HellForge from its official [GitHub release](https://github.com/SkyeShade/HellForge) or [hf-mod.com](https://hf-mod.com). With the game closed, add Shared_Callback_Manager_0.1.0.zip through HellForge's normal Mods workflow and enable it. Keep one manager copy. The mod comes ready to install; players do not compile it or copy headers.

Restart the game after enabling, disabling or updating the manager. Compatible mods using the included SDK can use their own update slot when the manager is absent. If the manager stays unavailable at startup, features that rely on it may stay inactive. Fix the problem and restart the game.

The separate Author SDK ZIP and loose hf_dispatcher_client.h are resources for mod creators, not installable mods. Diagnostic probes are not included.

## Compatibility

This release is for Windows x64, HellForge 0.3.0-beta (engine 0.1.41, SDK 15) and game build 25480438.

## For mod creators

See [the Author SDK guide](author-sdk/README.md) and its complete example to add support to your mod. The reusable SDK includes a direct fallback for sessions where the manager is absent. The manager remains a separate dependency; do not bundle its DLL in a consumer mod.

The package includes complete original MIT source and notices. [BUILDING.md](BUILDING.md) covers developer builds; [TESTING.md](TESTING.md) holds development evidence and remaining limitations. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for external development inputs and [ARTWORK.md](ARTWORK.md) for the editable artwork. This is original work, not a port of another mod.

AI disclosure: AI-assisted tools were used during the development and documentation of this mod.
