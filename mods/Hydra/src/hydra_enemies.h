/* The enemy entity resources HellForge's own homing takes as targets (native/mod-loader/actions.c kActEnemies, from
 * HD2Runtime's domains/event_entities.lua), sorted for a binary search: 138 ids, and three that the loader's list
 * lacks: the Predator Stalker D1E990BAF22D5A52 (0.7.10; 650 health), the Reinforced Scout Strider 9076EEED17FCEE35 (0.7.11; 500) and
 * the Rocket Raider 2A12104F2853AE16 (0.7.11; 125), all small or medium. Keep them when the list is made again. */
#pragma once
#include <stdint.h>
static const uint64_t kHyEnemies[] = {
    0x0002BA767DF856F3ull, 0x08E6FFC2474287BDull, 0x09FE0BE51A23396Cull, 0x0AB7B92B131C228Cull, 0x0ADC9F9173AD8E1Dull,
    0x10081ACEF6163EF6ull, 0x137988CEA16458F7ull, 0x16023E554FEE830Eull, 0x1897BDD32105D2DCull, 0x19E18B46EC55D94Aull,
    0x1A7FCDFF98C664B0ull, 0x1E66EE1F6F7FD00Eull, 0x1F0A91729C0004E0ull, 0x20B9C7734DAEAD65ull, 0x215CE160A17BE4CDull,
    0x257D805CAA7E10C0ull, 0x282EB766C1FFA6A1ull, 0x2A12104F2853AE16ull, 0x2CF3488C4845F8BDull, 0x30CF04B2EC8C9BD4ull, 0x30F2DEE2333F227Aull,
    0x31BAE74D2F064D8Dull, 0x32541FC4EC7C9CDCull, 0x33B3E0CE8D179EECull, 0x36AA99CCE5E60146ull, 0x3AFF5FD7D5450B99ull,
    0x3D0E03E2D574E1CAull, 0x3E0537D606438FEAull, 0x4019623142351CB6ull, 0x426B3DF007BE9F18ull, 0x44458A2C52B002FBull,
    0x453FE22C634EB30Full, 0x49674794A165EDA8ull, 0x4E342031A9D5C4F9ull, 0x4E97FB073BDC7A4Bull, 0x51EEA86BF6997E4Eull,
    0x53D8919D7B8ABD67ull, 0x54E107DACF6929CBull, 0x57EED0EAC346CD9Dull, 0x58B2B86C11369241ull, 0x5CA832447445C0BAull,
    0x5D142C3A73EBC634ull, 0x6021E22338333D88ull, 0x604A794EC45BB820ull, 0x63DF3D07B7424588ull, 0x64090088502435DDull,
    0x64BA5F030B114EC1ull, 0x672F7DA17F3BA34Aull, 0x67DC32DCA4F02D33ull, 0x6B202392F4AB605Eull, 0x6DAB2EADF5D8B692ull,
    0x728421351D440EBCull, 0x72A83E49CED6DB3Dull, 0x746A7F3BEDA32699ull, 0x74E2285C01DA4F71ull, 0x78E1497571012C47ull,
    0x7ACB4BD753B71DE0ull, 0x7B48CACDBACB3881ull, 0x7ECE5304F868F6B3ull, 0x82A87AD8D595B2BAull, 0x843D18D4B5512B63ull,
    0x856E9710E45E760Full, 0x883401AF2A98A5F6ull, 0x8FB47DD28B398CF7ull, 0x8FC2784308E9BA99ull, 0x8FF0A839830A7692ull,
    0x905809A4C28D8A45ull, 0x9076EEED17FCEE35ull, 0x960B48A421A3FAAAull, 0x9647B00CC3A9D36Full, 0x965EAE5A51ACDD4Aull, 0x96BA14C9EBB49CE1ull,
    0x9A8A3AAE287B230Cull, 0x9D8827FED763650Eull, 0x9E2E17F2CCCCAFDDull, 0x9F57782F00E6ED20ull, 0xA05BD1EC67B3AC4Cull,
    0xA1F37BF2A40FBDE4ull, 0xA35207C6F2150806ull, 0xA381A11C07D3EB94ull, 0xA6A68D8AF177F3A1ull, 0xA71AAFD82C6EBC92ull,
    0xAAB438596F5E8FD9ull, 0xABDB2E2A0479D8CAull, 0xAC60E78435098C9Dull, 0xAE63E525853D7044ull, 0xAEAEF7A1851E6C9Dull,
    0xAF0F9B3A163787A5ull, 0xAF8529D541954E88ull, 0xB2A6FA1E4284C7E6ull, 0xB5DBC0C240C921ADull, 0xB8580CAC32214FC0ull,
    0xB92435FBF60F0748ull, 0xB940C889D77F8219ull, 0xBC242702FB46B7E7ull, 0xBE39E313A1E46BB9ull, 0xBE743B2FAA3A6E26ull,
    0xC0DF2A134BD15AD5ull, 0xC2B9EB21B06F8378ull, 0xC626D2BB495A202Dull, 0xC6449FFD9EA3779Cull, 0xC9BCCCB0A54A82A4ull,
    0xCBB1BA3366009C3Aull, 0xCC188F0C80505C6Cull, 0xCC7022FDD172089Bull, 0xCCAE5264ACD591B7ull, 0xCD28A27A79BE53D5ull,
    0xD1E990BAF22D5A52ull, 0xD37E8D120D2836E3ull, 0xD465D9C7F77A07CBull, 0xD522FD4748D443A5ull, 0xD5792F6856B06BA4ull, 0xD63FCBFF0851B7AFull,
    0xD8CBC4A807A6D035ull, 0xD9511E9F6BD62E3Full, 0xDA40BB347C7447F2ull, 0xDAC7D53FE0749F5Full, 0xDB90077E76FAA025ull,
    0xDB964631BE1CF501ull, 0xDCF8E74212FBEE3Bull, 0xDFBACBD977A948DCull, 0xE0353177F1329573ull, 0xE2E62FDD39407FE3ull,
    0xE683D2CA5618D74Aull, 0xE8F19A0AA958E46Dull, 0xEACEE39FA017B495ull, 0xEF04CB84D097A497ull, 0xEF570293245A17C2ull,
    0xF0B26FA9258128D3ull, 0xF1610AC48CDC5240ull, 0xF196069E7E14C497ull, 0xF22D027B37BEF107ull, 0xF540CA9D9D4A422Eull,
    0xF66D0BAD8693779Aull, 0xF79CD8BB654397DFull, 0xF8131632AA867107ull, 0xF8B5A81A86D5D4EBull, 0xF96257FCAE258CAAull,
    0xFB9937035D652C43ull, 0xFEB484EE972469F7ull, 0xFF5CC825B9571052ull,
};
/* 0.6.6 (user: "single target should lock onto big things only, swarm should lock onto medium and small things only"): the big
 * ones of the list above, sorted too. Big = 1500 main health or more in the game's own rows (stats-values.tsv of build 25480438;
 * nobody is between 1000 and 1500), and with less: the flyers Gunship and Stingray, the two emplacements, and parts of big
 * ones (a Factory Strider's cannon, a tank's hull gun, what a Hulk carries). Not big: two carried Illuminate shields (2000).
 * Everything else is small or medium. */
static const uint64_t kHyBig[] = {
    0x0AB7B92B131C228Cull,   /*  2400  Rupture Charger - Charger Burrower */
    0x137988CEA16458F7ull,   /*  1800  Hulk Bruiser - Lieutenant Suppressor */
    0x16023E554FEE830Eull,   /*   500  Fusion Repeater - Tank Hull MG */
    0x1897BDD32105D2DCull,   /*  1800  Hulk Scorcher - Lieutenant Ivory Legion Assault */
    0x19E18B46EC55D94Aull,   /*   800  Stingray - Attack Ship */
    0x1A7FCDFF98C664B0ull,   /*  2400  Charger */
    0x1E66EE1F6F7FD00Eull,   /*  1800  Hulk Obliterator - Lieutenant Artillery */
    0x20B9C7734DAEAD65ull,   /*  3000  Veracitor - Exomech Melee */
    0x282EB766C1FFA6A1ull,   /*   950  Gunship */
    0x2CF3488C4845F8BDull,   /*  2100  Cannon Turret - Turret Heavycannon */
    0x30F2DEE2333F227Aull,   /* 10000  Factory Strider - Spawner Jammer */
    0x31BAE74D2F064D8Dull,   /*  4000  Annihilator Tank - Tank Base */
    0x3AFF5FD7D5450B99ull,   /*  3000  Charger Behemoth - Charger Bull */
    0x3E0537D606438FEAull,   /*  1800  Hulk Scorcher - Lieutenant Assault */
    0x453FE22C634EB30Full,   /*  2500  Gatekeeper - Exomech Ranged */
    0x49674794A165EDA8ull,   /*  2100  Fusion Autocannon - Tank Turret Autocannons */
    0x4E342031A9D5C4F9ull,   /*  1500  Turret Wm Cannon */
    0x53D8919D7B8ABD67ull,   /*  4000  Annihilator Tank - Tank Heavycannon */
    0x5D142C3A73EBC634ull,   /*  2100  Ballistic Missile - Tank Turret Rocketlauncher */
    0x63DF3D07B7424588ull,   /*  4000  Barrager Tank - Tank Rocketlauncher */
    0x672F7DA17F3BA34Aull,   /*  5000  Impaler - Impaler Tentacle */
    0x67DC32DCA4F02D33ull,   /*  5000  Fleshmob - Meatglue */
    0x6B202392F4AB605Eull,   /*  2400  Spore Charger - Charger Acid */
    0x6DAB2EADF5D8B692ull,   /*  1800  Hulk Firebomber - Lieutenant Ivory Legion */
    0x74E2285C01DA4F71ull,   /*  3500  Warp Ship - Dropship */
    0x7ACB4BD753B71DE0ull,   /*  1500  Turret Wm Cannon Head R */
    0x843D18D4B5512B63ull,   /*   900  Cannon Turret - Big Walker Turret Cannon */
    0x8FB47DD28B398CF7ull,   /*  2100  Heavy Fusion Cannon - Tank Turret Heavycannon */
    0x8FC2784308E9BA99ull,   /*   150  Lieutenant Flag */
    0x905809A4C28D8A45ull,   /*  6000  Crusher - Bodyhorror Helmetguy */
    0x960B48A421A3FAAAull,   /*  6500  Dragonroach - Dragon */
    0x965EAE5A51ACDD4Aull,   /*  3000  Harvester - Tripod */
    0x96BA14C9EBB49CE1ull,   /*  1800  Hulk - Lieutenant Base */
    0x9E2E17F2CCCCAFDDull,   /*  6500  Bile Titan - Strider */
    0xA05BD1EC67B3AC4Cull,   /*  3000  Charger Behemoth - Charger Tier2 */
    0xABDB2E2A0479D8CAull,   /*  2100  Cannon Turret - Turret Base */
    0xAEAEF7A1851E6C9Dull,   /*   400  AA Emplacement - Turret Autocannons */
    0xB8580CAC32214FC0ull,   /*  2100  Tank Turret Base */
    0xB940C889D77F8219ull,   /*   750  Lieutenant Jetpack */
    0xBC242702FB46B7E7ull,   /*  9000  Vox Engine - Siege Engine */
    0xC2B9EB21B06F8378ull,   /*   150  Lieutenant Flag Ivory Legion */
    0xC6449FFD9EA3779Cull,   /*  4000  Shredder Tank - Tank Autocannons */
    0xD37E8D120D2836E3ull,   /* 10000  Factory Strider - Spawner */
    0xD465D9C7F77A07CBull,   /* 150000  Hive Lord */
    0xD63FCBFF0851B7AFull,   /*  3000  Harvester - Tripod Tier 2 */
    0xDB90077E76FAA025ull,   /*  3500  Dropship */
    0xDCF8E74212FBEE3Bull,   /*  4000  Impaler */
    0xEF04CB84D097A497ull,   /*  7000  Spore Burst Bile Titan - Strider Gloom */
    0xEF570293245A17C2ull,   /*  3500  War Strider - Assault Walker */
    0xF196069E7E14C497ull,   /*  1500  Turret Wm Cannon Head L */
    0xF22D027B37BEF107ull,   /* 15000  Leviathan - War Machine */
    0xFF5CC825B9571052ull,   /*   400  Automaton Mortar Emplacement - Turret Mortar */
};
/* 0.7.2: the ones without a head bone whose middle is far from 1 m above the root: where to aim, in metres in the root's own axes
 * (right, forward, up), from the rest pose in the game's unit files. The Gunship's head bone is the tip of its nose: its hull. */
typedef struct HyBody { uint64_t resource; float at[3]; } HyBody;
static const HyBody kHyBody[] = {
    {0x20B9C7734DAEAD65ull, {0, 0, 3.4f}},   /* Veracitor */
    {0x282EB766C1FFA6A1ull, {0, 0, 1.0f}},   /* Gunship */
    {0x453FE22C634EB30Full, {0, 0, 3.4f}},   /* Gatekeeper */
    {0x672F7DA17F3BA34Aull, {0, 0, 3.4f}},   /* Impaler's tentacle */
    {0x9076EEED17FCEE35ull, {0, 0, 1.4f}},   /* Reinforced Scout Strider: the plain one's (last here); every value logged of the two is equal */
    {0xEF570293245A17C2ull, {0, 0, 2.9f}},   /* War Strider */
    {0xF8131632AA867107ull, {0, 0, 1.4f}},   /* Scout Strider (2.5 m tall) */
};
