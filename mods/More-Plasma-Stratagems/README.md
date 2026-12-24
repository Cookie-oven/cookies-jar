Requirements for this release: HellForge 0.4.0 beta or newer / SDK 16; EL 0.3.0 recommended. Normal callbacks only; the former callback fallback is removed. Full restart required.

# More Plasma Stratagems

**2.3.0 | HellForge 0.4.0 / SDK 16 | game build 25480438**

Eight plasma stratagems and the G/P-35 Edict grenade using **Explosives Library 0.3.0, ABI 1** as a separate runtime dependency. It restores individually balanced private payloads while retaining the working delivery carriers, models, icons, sounds, codes, unlocks, and mod options.

## Installation

1. Import and enable [Explosives Library 0.3.0](https://github.com/HadePasianax/hd2-explosives-library), using its packaged mod ZIP.
2. Import this ZIP as the replacement for More Plasma Stratagems. It keeps mod ID `hade.plasma-stratagems`; do not enable a second copy of the regular mod alongside it.
3. Disable OPS Debug, Private Explosion Lab, Native Plasma Carrier Test, and standalone Sun Dog, Scald/Sear/Edict, and Plasma Exosuit/Paragon test mods. Restart the game.
4. Keep Bingus Shared Loader/shared Lua Mod Options Menu enabled for mortar charge and conditional barrage-grouping controls. Existing saved settings are retained.

Load order is not important: the consumer waits for the provider and the original five private explosion definitions before enabling its own stratagems. Without the library, its selection entries stay unavailable and carrier/weapon feed setup waits. This is a code-enforced dependency; the package does not automatically install the provider.

No warbond ownership is required by this version. Per-stratagem requirements are deferred. Native Epoch, Scorcher and Loyalist assets are still requested. This mod does not edit those handheld weapons' damage rows.

## Paragon Exosuit and Edict

EXO/P-1 Paragon Exosuit (LDRURUL) uses the Patriot chassis, native fully automatic Scorcher shots with 850 rounds, and native chargeable Epoch shots with 20 rounds. Full charge can be held safely. Includes the tested model iteration, custom plasma paint and HUD icons. The current ADS blocker targets the default middle-mouse binding; controller/rebound ADS and the latest nozzle/LOD changes still need in-game confirmation.

G/P-35 Edict: A throwable plasma battery that erupts into a concentrated blast on impact. Starts with three grenades and holds six before equipment bonuses. Uses native Impact throwing behavior and an isolated Epoch overcharge blast with demolition force 10. It allocates one additional private explosion and damage record, with no additional projectile ID. The combined package therefore uses six private explosions, fourteen private damage records, and eight private projectile IDs. Paragon uses native projectile/damage records.

Disable both former standalone experiments; their entity and resource identities are deliberately preserved in this package. Combined-package runtime verification remains pending.

## Fixed balance

Stratagem Balance has been removed. Older saved preset selections are ignored. Plasma Mortar Charge and conditional Plasma Barrage Grouping remain available.

Orbital Plasma Strike and the 90-shell Plasma Barrage use the same exact private projectiles and blast. Pulse uses its own zero-direct-damage projectile pair; Eagle uses a separate direct-damage projectile, with both sharing the lighter blast.

## Payload values

Normal/durable values are per projectile or explosion, not totals for a salvo. Radii are inner/outer/shockwave, in meters.

| Payload | Direct normal/durable | Blast normal/durable | Primary AP | Radii |
| --- | --- | --- | --- | --- |
| Orbital Strike / Plasma Barrage | 3500/3500 | 900/900 | Direct AP7; blast AP5 | 3/4/5 |
| Pulse Barrage | 0/0 | 800/800 | Blast AP5 | 3/4/5 |
| Eagle Airstrike | 400/200 | 800/800 | AP5 | 3/4/5 |
| Mortar Max Charge, default | 400/200 | 500/500 | AP4 Heavy Armor | 2.3/3/4 |
| Mortar Overcharge | 400/200 | 800/800 | AP5 Anti-Tank 1 | 3/4/5 |
| Scorcher Sentry | 100/50 | 100/100 | Direct AP2; blast AP3 | 1/2/2 |
| Sun Dog | 125/50 | 200/200 | AP3 | 2.9/3/4 |
| Beelzebub barrage port | 3500/3500 | 900/900 | Direct AP7; blast AP5 | 3/4/5 |

Strike and the 90-shell barrage share projectiles and an explosion with blast demolition **50**. Pulse and Eagle share a second explosion with blast demolition **40**. Pulse retains zero direct-hit damage; Eagle retains its 400/200 direct-hit profile. All four use 3/4/5 m blast radii, with the heavier Strike/Barrage blast dealing 900/900 and Pulse/Eagle dealing 800/800.

The mortar retains the later AP4 correction and 500-versus-800 explosion damage/radii distinction. It does not revert to the obsolete AP3 Max Charge implementation. Changing mode switches only the mortar's private round; redeploy it after changing modes.

## Delivery and codes

| Stratagem | Code | Retained settings |
| --- | --- | --- |
| Orbital Plasma Strike | LLURDDR | Six shells, scatter 12; 120-second cooldown; 2-second call-in |
| Eagle Plasma Airstrike | LLURDDU | Eight-shell native line, nine with extra-bomb upgrade; Gas Airstrike uses/rearm |
| Plasma Mortar Sentry | LLURDLR | 18 shells; 60 RPM; 180-second cooldown |
| Scorcher Sentry | LLURDLU | 350 RPM; MG sentry ammunition/cooldown |
| Sun Dog | LLURDUU | 24 shots, four spares; 80 RPM; 0.75-second initial spinup |
| Orbital Plasma Pulse Barrage | RRDLUD | Three salvos of 12; 0.16-second spacing; 4-second salvo interval; scatter 18; 180-second cooldown; 2-second call-in |
| Orbital Plasma Barrage, credited port | RRDLRR | Six salvos of 15; 0.1-second spacing; native 120mm spread/call-in; 180-second cooldown |

120mm and mortar carrier flight/lifetimes are retained. Impact explosions are private; expiry explosions are disabled so mortar shells do not inherit Epoch's short midair fuse. Scorcher Sentry uses native projectile 142, including its shared explosion and damage; edits to that shared data affect the sentry. Sun Dog uses a private copy of its native carrier. Sun Dog's visible per-shot charging is still not implemented. The original seven stratagem assets are preserved alongside the newly bundled Paragon and Edict assets. The bundled Lua menu addon includes the corrected option descriptions.

## Beelzebub compatibility

The grouping preference remains. With Beelzebub's exact barrage installed, **Beelzebub's** is still the default: it shows the grouped entry and hides this mod's port. **More Plasma Stratagems** shows this mod's entry in normal offensive sorting. Neither option replaces the separate Pulse Barrage.

This mod's port retains the 90-shell behavior, original icon and 900/900 AP5 blast, but now uses private damage/explosion profiles. It no longer raises shared native damage row 61 during a barrage. The external Beelzebub implementation is not rewritten: when that entry is preferred, its own shared/native behavior remains, but this mod's private payloads are independent of its damage window. If the library is missing, the external entry remains available instead of being hidden for an unavailable port.

Change grouping before a mission, reopen selection and reselect the barrage. Saved loadouts are not migrated between entry IDs. See [CREDITS.md](CREDITS.md).

## Version 2.2.6

- Fixed Eagle Plasma Airstrike editor writes being rejected with "has no Eagle record of its own" by explicitly declaring its private Eagle component.
- Moved Eagle landing-pattern and 0.12-second release-interval defaults to registration. Editor changes to approach angle, release interval and landing pattern are no longer overwritten by periodic setup.
- Retained 2.2.5 balance, shared payloads, callback fallback, Scorcher Sentry cooldown of 120 seconds and its 33-round ammunition reduction.
- No Pulse Barrage crash fix is claimed: the reported crash is currently unreproducible and its captured stack does not establish MPS or EL as the cause.

## Version 2.2.5

- Removed Stratagem Balance from the MODS menu. Previous saved Pre-Library/Post-Library choices are ignored; the mod now has one fixed balance.
- Orbital Plasma Strike now shares Orbital Plasma Barrage's exact projectile pair and explosion: 3500/3500 direct-hit damage, 900/900 blast damage, 3/4/5 m radii, and demolition force 50. This increases Strike's direct-hit damage from 0/0 and its blast damage from 800/800.
- Pulse Barrage retains 0/0 direct damage; Eagle retains 400/200. Both share an 800/800 AP5 blast with 3/4/5 m radii and demolition force 40.
- Mortar charge options, Sun Dog balance, native Scorcher projectile, grouping compatibility, delivery patterns and cooldowns are unchanged.
- Five private explosions and eight private projectiles remain in use: the former Strike projectile pair is retained for Pulse.
- Added the validated shared-hook callback-slot fallback adapted from Armor Transmog 0.1.70. Normal callbacks remain preferred; no worker thread is created. Scorcher Sentry cooldown is now 120 seconds and base ammunition is reduced by 33 rounds.

## Version 2.2.4

- Shortened private projectile, explosion and damage record names to `hade/plas/...` for clearer HellForge editor entries.
- Added explicit Sun Dog editor mappings for its backpack, rack, drone and weapon, using Guard Dog as the field template.
- Added a full AX/PLAS-14 Sun Dog loadout name while preserving the short Sun Dog field call-in label.
- Stabilized private projectile damage references during library startup so integrated editor pages can resolve the correct direct-hit damage records. Pending payloads still have zero direct damage and no explosion until the library is ready.
- Preserved existing stratagem and asset identities, balance presets, mortar options, cooldowns, ammunition, icons and models. Orbital/Pulse/Eagle still share a demolition-40 blast; Scorcher Sentry still uses native projectile 142.

Internal record names changed: saved editor overrides for the old `hade/plasma_stratagems/library/...` records are not migrated. Reapply those edits under the new names. Existing stratagem identities and mod-option settings are retained.

Editor mappings and text references are covered by offline checks. Confirm the loadout/HUD labels and integrated field coverage in game after importing this build. The separate cased loadout text uses HellForge SDK 15's text-ID convention and may need adjustment if HellForge changes it. Use Explosives Library 0.2.0 or newer for its built-in editor integration.

## Version 2.2.3

Scorcher Sentry now uses the unmodified native Scorcher projectile (142) and explosion (155), at the same 350 RPM. It consumes no private projectile/explosion/damage records. MPS uses five private explosion slots, eight private projectiles and thirteen private damage records.


Strike/Pulse and Eagle share one private explosion at demolition 40, using five EL slots total after switching the Scorcher Sentry to its native projectile. Direct-hit damage remains separate. The 90-shell barrage retains demolition 50.

## Version 2.2.2

Removes the mod-wide warbond requirement and fixes the Scorcher Sentry underside material. Gameplay balance is unchanged.

## Version 2.2.1

Fixes Stratagem Balance and Plasma Barrage Grouping missing from the MODS menu. Their descriptions now fit the shared menu's 400-character limit. Plasma Mortar Charge remains independent, and existing settings are retained. Gameplay balance is unchanged from the uploaded 2.2.0 Library Update.

The menu fix was confirmed in game by the user on the working 2.2.0-library.5 build. Version 2.2.1 promotes that implementation with release metadata and documentation. Offline checks cover all seven registrations, balance profiles, dependency gating, independent mortar settings, Beel grouping, saved choices and menu registration/callbacks. Multiplayer and full Dog Pack compatibility remain unvalidated.

See [CHANGELOG.md](CHANGELOG.md) for version history and [RELEASE-NOTES.md](RELEASE-NOTES.md) for the Hellforge update text.

Rebalance integration: damage defaults are declared during init through HellForge field edits. MPS does not reset damage at PROJECTILES_READY or EL activation. Overrides still follow HellForge load order. Runtime explosion IDs are only available after EL registration, so consumers editing payload links still need readiness handling.
