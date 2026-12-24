# 2.3.0

- Added EXO/P-1 Paragon Exosuit: fully automatic native Scorcher arm with 850 rounds, and a chargeable native Epoch arm with 20 rounds and safe charge holding.
- Included Paragon models, plasma paint, stratagem/ammunition icons, private collision changes, and the current Prism-based ADS blocker.
- Added G/P-35 Edict: an impact plasma battery grenade with three starting grenades and six capacity. Its private overcharge blast has demolition force 10.
- Preserved the seven existing stratagems, their balance, names, mod options, and stable resource identities.
- Includes the 2.2.8 fix preventing delayed damage initialization from overwriting rebalance mods.
- Disable standalone Edict/Sear/Scald and Plasma Exosuit/Paragon experiments before enabling this combined package. Explosives Library remains a separate requirement.

# 2.2.8

- Fixed MPS overwriting rebalance-mod damage values when Explosives Library became ready.
- Damage defaults are now queued through HellForge during initialization, so normal load-order precedence and conflict tracking apply.
- Removed whole-row damage clearing and the second activation-time damage rewrite. Rebalance damage, penetration, demolition and status edits survive library startup and retries.
- Preserve custom projectile direct-damage references rather than reassigning them at readiness/activation.
- Delay weapon/carrier feed setup until the library is ready; stratagem availability gating remains.
- Existing balance values, record names, allocation counts, icons, models and options are unchanged. Requires SDK 16; EL 0.3.0 does not need a binary update for this consumer-side fix.

# 2.2.7

- Requires HellForge 0.4.0 beta or newer / SDK 16 and recommends Explosives Library 0.3.0 for the updated editor integration.
- Removed the callback-slot fallback hook and stack scanner. MPS uses HellForge's dynamically growing normal callback list and reports registration failures.
- Retained 2.2.6 Eagle editor fixes and existing gameplay balance, models, icons, options and native IDs.
- Updated outdated manifest text that still advertised removed balance presets.

# 2.2.6

- Fixed Eagle Plasma Airstrike editor writes being rejected with "has no Eagle record of its own" by explicitly declaring its private Eagle component.
- Moved Eagle landing-pattern and 0.12-second release-interval defaults to registration. Editor changes to approach angle, release interval and landing pattern are no longer overwritten by periodic setup.
- Retained 2.2.5 balance, shared payloads, callback fallback, Scorcher Sentry cooldown of 120 seconds and its 33-round ammunition reduction.
- No Pulse Barrage crash fix is claimed: the reported crash is currently unreproducible and its captured stack does not establish MPS or EL as the cause.

# 2.2.5

- Removed Stratagem Balance from the MODS menu. Previous saved Pre-Library/Post-Library choices are ignored; the mod now has one fixed balance.
- Orbital Plasma Strike now shares Orbital Plasma Barrage's exact projectile pair and explosion: 3500/3500 direct-hit damage, 900/900 blast damage, 3/4/5 m radii, and demolition force 50. This increases Strike's direct-hit damage from 0/0 and its blast damage from 800/800.
- Pulse Barrage retains 0/0 direct damage; Eagle retains 400/200. Both share an 800/800 AP5 blast with 3/4/5 m radii and demolition force 40.
- Mortar charge options, Sun Dog balance, native Scorcher projectile, grouping compatibility, delivery patterns and cooldowns are unchanged.
- Five private explosions and eight private projectiles remain in use: the former Strike projectile pair is retained for Pulse.
- Added the validated shared-hook callback-slot fallback adapted from Armor Transmog 0.1.70. Normal callbacks remain preferred; no worker thread is created. Scorcher Sentry cooldown is now 120 seconds and base ammunition is reduced by 33 rounds.

# 2.2.4

- Shortened private projectile, explosion and damage record names to `hade/plas/...` for clearer HellForge editor entries.
- Added explicit Sun Dog editor mappings for its backpack, rack, drone and weapon, using Guard Dog as the field template.
- Added a full AX/PLAS-14 Sun Dog loadout name while preserving the short Sun Dog field call-in label.
- Stabilized private projectile damage references during library startup so integrated editor pages can resolve the correct direct-hit damage records. Pending payloads still have zero direct damage and no explosion until the library is ready.
- Preserved existing stratagem and asset identities, balance presets, mortar options, cooldowns, ammunition, icons and models. Orbital/Pulse/Eagle still share a demolition-40 blast; Scorcher Sentry still uses native projectile 142.

Internal record names changed: saved editor overrides for the old `hade/plasma_stratagems/library/...` records are not migrated. Reapply those edits under the new names. Existing stratagem identities and mod-option settings are retained.

# 2.2.3

- Scorcher Sentry now uses native Scorcher projectile 142 and its shared explosion/damage, removing its custom projectile, explosion and two damage allocations. Total usage is five private explosions and eight private projectiles. Fire rate remains 350 RPM. Shared Scorcher stat edits also affect this sentry.

- Orbital Plasma Strike and Eagle Plasma Airstrike now share one private explosion ID, reducing the mod's explosion slot usage before the Scorcher change.
- Set the shared explosion's demolition force to 40 in both balance presets. Pulse Barrage uses the same profile and also has demolition 40; the 90-shell Orbital Plasma Barrage remains at 50.
- Preserved separate direct-hit damage, delivery patterns, blast damage, radii and mod options.

# 2.2.2

- Removed the mod-wide warbond requirement. All seven stratagems are available without a warbond requirement for now.
- Fixed the Scorcher Sentry's flattened underside using an explicit dark-gray native material/LUT binding, matching the approach used for the Epoch mortar.
- No damage, cooldown, ammunition or firing-pattern changes.

# 2.2.1

- Fixed Stratagem Balance and Plasma Barrage Grouping not appearing in the MODS menu.
- Pre-Library and Post-Library Balance can now be selected through the menu. Post-Library remains the default.
- With Beelzebub's Strat Pack installed, you can choose where Orbital Plasma Barrage is grouped. Beelzebub's remains the default.
- Shortened option descriptions to fit the shared menu's text limit.
- Preserved saved settings and the independent Plasma Mortar Charge option. No gameplay balance changes from 2.2.0.

# 2.2.0 - Library Update

- Added Explosives Library as a required dependency. All seven stratagems use private projectile, explosion and damage records, allowing independent balancing without changing handheld weapons.
- Added Stratagem Balance to the MODS menu: Pre-Library Balance restores 2.1.0 damage and penetration; Post-Library Balance (default) applies the intended rebalance. The missing menu controls are fixed in 2.2.1.
- Post-Library Balance removes inherited 120mm direct-hit damage from Orbital Plasma Strike and Pulse Barrage, reduces Eagle's direct damage to 400/200, and sets Sun Dog to 125/50 direct damage plus 200/200 explosion damage.
- Set orbital blast demolition force to 50 and Eagle's to 40 in both presets.
- Replaced the ported Orbital Plasma Barrage's temporary shared Epoch damage boost with its own private damage profile.
- Preserved mortar charge options, Beelzebub grouping compatibility, models, icons, cooldowns, ammunition and call-in codes.
- Added dependency checks that keep this mod's stratagems unavailable until the library is ready.
