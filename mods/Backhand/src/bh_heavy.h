/* Enemies the Backhand leaves alone (the user: it should not target what it cannot kill). Made by port/shoulder-turret-model/game/make_heavy.py from
 * the game's own health rows, build 25480438: main armour 4 or more (the gun goes through 3), two that would eat a third of the pack or more
 * (Crusher, Veracitor), and pieces that sit on a big one. The Scout Strider stays a target: its main armour is 4, its body parts are 2 and 3.
 * Sorted for a binary search. */
#pragma once
#include <stdint.h>
static const uint64_t kBhHeavy[] = {
    0x0AB7B92B131C228Cull,   /* armour 4,   2400 health  Rupture Charger - Charger Burrower */
    0x137988CEA16458F7ull,   /* armour 4,   1800 health  Hulk Bruiser - Lieutenant Suppressor */
    0x16023E554FEE830Eull,   /* armour 3,    500 health  Fusion Repeater - Tank Hull MG (part) */
    0x1897BDD32105D2DCull,   /* armour 4,   1800 health  Hulk Scorcher - Lieutenant Ivory Legion Assault */
    0x1A7FCDFF98C664B0ull,   /* armour 4,   2400 health  Charger */
    0x1E66EE1F6F7FD00Eull,   /* armour 4,   1800 health  Hulk Obliterator - Lieutenant Artillery */
    0x20B9C7734DAEAD65ull,   /* armour 3,   3000 health  Veracitor - Exomech Melee (210 rounds) */
    0x2CF3488C4845F8BDull,   /* armour 5,   2100 health  Cannon Turret - Turret Heavycannon */
    0x30F2DEE2333F227Aull,   /* armour 4,  10000 health  Factory Strider - Spawner Jammer */
    0x31BAE74D2F064D8Dull,   /* armour 5,   4000 health  Annihilator Tank - Tank Base */
    0x3AFF5FD7D5450B99ull,   /* armour 4,   3000 health  Charger Behemoth - Charger Bull */
    0x3E0537D606438FEAull,   /* armour 4,   1800 health  Hulk Scorcher - Lieutenant Assault */
    0x453FE22C634EB30Full,   /* armour 4,   2500 health  Gatekeeper - Exomech Ranged */
    0x49674794A165EDA8ull,   /* armour 5,   2100 health  Fusion Autocannon - Tank Turret Autocannons */
    0x4E342031A9D5C4F9ull,   /* armour 4,   1500 health  Turret Wm Cannon */
    0x53D8919D7B8ABD67ull,   /* armour 5,   4000 health  Annihilator Tank - Tank Heavycannon */
    0x5D142C3A73EBC634ull,   /* armour 5,   2100 health  Ballistic Missile - Tank Turret Rocketlauncher */
    0x63DF3D07B7424588ull,   /* armour 5,   4000 health  Barrager Tank - Tank Rocketlauncher */
    0x672F7DA17F3BA34Aull,   /* armour 0,   5000 health  Impaler - Impaler Tentacle (part) */
    0x6B202392F4AB605Eull,   /* armour 4,   2400 health  Spore Charger - Charger Acid */
    0x6DAB2EADF5D8B692ull,   /* armour 4,   1800 health  Hulk Firebomber - Lieutenant Ivory Legion */
    0x74E2285C01DA4F71ull,   /* armour 5,   3500 health  Warp Ship - Dropship */
    0x7ACB4BD753B71DE0ull,   /* armour 4,   1500 health  Turret Wm Cannon Head R */
    0x843D18D4B5512B63ull,   /* armour 5,    900 health  Cannon Turret - Big Walker Turret Cannon */
    0x8FB47DD28B398CF7ull,   /* armour 5,   2100 health  Heavy Fusion Cannon - Tank Turret Heavycannon */
    0x8FC2784308E9BA99ull,   /* armour 0,    150 health  Lieutenant Flag (part) */
    0x905809A4C28D8A45ull,   /* armour 1,   6000 health  Crusher - Bodyhorror Helmetguy (142 rounds) */
    0x960B48A421A3FAAAull,   /* armour 4,   6500 health  Dragonroach - Dragon */
    0x965EAE5A51ACDD4Aull,   /* armour 4,   3000 health  Harvester - Tripod */
    0x96BA14C9EBB49CE1ull,   /* armour 4,   1800 health  Hulk - Lieutenant Base */
    0x9E2E17F2CCCCAFDDull,   /* armour 4,   6500 health  Bile Titan - Strider */
    0xA05BD1EC67B3AC4Cull,   /* armour 4,   3000 health  Charger Behemoth - Charger Tier2 */
    0xABDB2E2A0479D8CAull,   /* armour 0,   2100 health  Cannon Turret - Turret Base (part) */
    0xAEAEF7A1851E6C9Dull,   /* armour 4,    400 health  AA Emplacement - Turret Autocannons */
    0xB8580CAC32214FC0ull,   /* armour 0,   2100 health  Tank Turret Base (part) */
    0xB940C889D77F8219ull,   /* armour 3,    750 health  Lieutenant Jetpack (part) */
    0xBC242702FB46B7E7ull,   /* armour 5,   9000 health  Vox Engine - Siege Engine */
    0xC2B9EB21B06F8378ull,   /* armour 0,    150 health  Lieutenant Flag Ivory Legion (part) */
    0xC6449FFD9EA3779Cull,   /* armour 5,   4000 health  Shredder Tank - Tank Autocannons */
    0xCD28A27A79BE53D5ull,   /* armour 4,    250 health  Bunker Turret - Turret Command Bunker HMG */
    0xD37E8D120D2836E3ull,   /* armour 4,  10000 health  Factory Strider - Spawner */
    0xD465D9C7F77A07CBull,   /* armour 5, 150000 health  Hive Lord */
    0xD63FCBFF0851B7AFull,   /* armour 4,   3000 health  Harvester - Tripod Tier 2 */
    0xDB90077E76FAA025ull,   /* armour 5,   3500 health  Dropship */
    0xDCF8E74212FBEE3Bull,   /* armour 4,   4000 health  Impaler */
    0xEF04CB84D097A497ull,   /* armour 4,   7000 health  Spore Burst Bile Titan - Strider Gloom */
    0xEF570293245A17C2ull,   /* armour 4,   3500 health  War Strider - Assault Walker */
    0xF196069E7E14C497ull,   /* armour 4,   1500 health  Turret Wm Cannon Head L */
    0xF22D027B37BEF107ull,   /* armour 4,  15000 health  Leviathan - War Machine */
    0xF96257FCAE258CAAull,   /* armour 4,    800 health  Soldier Shield */
    0xFEB484EE972469F7ull,   /* armour 4,    800 health  Soldier Shield Ivory Legion */
    0xFF5CC825B9571052ull,   /* armour 4,    400 health  Automaton Mortar Emplacement - Turret Mortar */
};
