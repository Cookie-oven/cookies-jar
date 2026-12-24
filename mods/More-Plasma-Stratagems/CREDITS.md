# Credits and permission

Beelzebub / giblett: Orbital Plasma Barrage implementation and original stratagem icon,
from Beelzebub's Strat Pack 1.7.37. Original code:
src/orbital_plasma_barrage.c; original image: images/orbital_plasma_barrage.png.

HadePC reported permission from Beelzebub in this session to incorporate the code,
conditional on offering a switch for how the barrage is grouped. This build provides
that grouping choice when both packs are loaded: Beelzebub's heading or the normal
More Plasma Stratagems offensive sorting. This is not an independently claimed
original barrage implementation.

Adaptations: private resource names/icon reference, central dispatch of the original
callbacks, standalone ungrouped registration, and the duplicate-entry/grouping
preference. Original salvo tuning and carrier flight are retained. This library-backed revision
uses Explosives Library for a private 900/900 AP5 explosion and private artillery
direct damage, replacing the original temporary shared damage window. The separate 36-shell pulse/airburst
strike remains independent and uses HadePC's supplied Orbital Plasma Pulse Barrage icon.

Explosives Library: external runtime dependency, ABI 1. Only its public header is
included here; the provider is installed separately. Source and documentation:
https://github.com/HadePasianax/hd2-explosives-library

Callback-slot fallback adapted from Beelzebub's Armor Transmog 0.1.70 (`source/tm_entry.c`).

Paragon integrates the Prism mounted-arm/input-blocking approach from Beelzebub’s Strat Pack. The private paint implementation follows the previously credited native material/LUT binding research; see bundled Paragon source comments.
