/* Generated (gensl.py) from filediver's entity tables (01.007.200, the R-40 Sightliner, bolt_action_rifle_simo) against
 * the R-63CS Diligence Counter Sniper as HellForge's build has it. Only the components the weapon owns (add_weapon
 * own_components); its Equipment, Wieldable and Encyclopedia records stay the R-63CS's (add_weapon shares them).
 * Abilities, sound events and the R-63CS's customization slots stay; the default muzzle is the Drake brake (no change). */
enum { SL_VALUE, SL_EFFECT };
typedef struct { const char* component; uint16_t offset; uint8_t kind; uint32_t expect, value; } SlPatch;
static const SlPatch kSlPatches[] = {
    {"ProjectileWeaponComponentData", 0x008, SL_VALUE, 0x43AF0000u, 0x42200000u}, /* CApiVector3 */
    {"ProjectileWeaponComponentData", 0x068, SL_VALUE, 0x00000003u, 0x00000002u}, /* 00000000 */
    {"ProjectileWeaponComponentData", 0x094, SL_VALUE, 0x00000000u, 0x00000001u}, /* 00000000 tail */
    {"ProjectileWeaponComponentData", 0x098, SL_VALUE, 0x00000000u, 0xD9772077u}, /* WeaponCasingEffectInfo */
    {"ProjectileWeaponComponentData", 0x0A0, SL_VALUE, 0x808A6073u, 0x00000000u}, /* WeaponCasingEffectInfo */
    {"ProjectileWeaponComponentData", 0x0A4, SL_VALUE, 0x598D2DD2u, 0x00000000u}, /* WeaponCasingEffectInfo */
    {"ProjectileWeaponComponentData", 0x0D8, SL_VALUE, 0x00000000u, 0xE94B8A6Cu}, /* WeaponCasingEffectInfo */
    {"ProjectileWeaponComponentData", 0x0E0, SL_EFFECT, 0xA02CF0D5u, 0x214B73B2u}, /* 00000000 */
    {"ProjectileWeaponComponentData", 0x0E4, SL_EFFECT, 0x39D06AE9u, 0x5DCBEEA1u}, /* 00000000 */
    {"ProjectileWeaponComponentData", 0x220, SL_VALUE, 0x2485A00Eu, 0xF918651Au}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x080, SL_VALUE, 0x39DDFF10u, 0xB34B8902u}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x084, SL_VALUE, 0x9B30D4ACu, 0x986E6696u}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x0A0, SL_VALUE, 0xAD22D12Cu, 0x19F41870u}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x0A4, SL_VALUE, 0x7B153E02u, 0x8A35C1DCu}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x1248, SL_VALUE, 0x00000006u, 0x00000005u}, /* WeaponTriggerSettings */
    {"WeaponCustomizationComponentData", 0x124C, SL_VALUE, 0x00000005u, 0x00000004u}, /* WeaponTriggerSettings */
    {"WeaponCustomizationComponentData", 0x1250, SL_VALUE, 0x00000004u, 0x00000003u}, /* WeaponTriggerSettings */
    {"WeaponCustomizationComponentData", 0x1258, SL_VALUE, 0x00000006u, 0x00000007u}, /* WeaponTriggerSettings */
    {"WeaponCustomizationComponentData", 0x1280, SL_VALUE, 0x52F66D0Bu, 0x00000000u}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x1284, SL_VALUE, 0x7A4ADC13u, 0x00000000u}, /* 00000000 */
    {"WeaponDataComponentData", 0x000, SL_VALUE, 0x41C80000u, 0x42200000u}, /* RecoilInfo */
    {"WeaponDataComponentData", 0x004, SL_VALUE, 0x41C80000u, 0x42480000u}, /* RecoilInfo */
    {"WeaponDataComponentData", 0x01C, SL_VALUE, 0x41F00000u, 0x42480000u}, /* RecoilInfo */
    {"WeaponDataComponentData", 0x020, SL_VALUE, 0x42A00000u, 0x43520000u}, /* RecoilInfo */
    {"WeaponDataComponentData", 0x054, SL_VALUE, 0x3F000000u, 0x3DCCCCCDu}, /* SpreadInfo */
    {"WeaponDataComponentData", 0x058, SL_VALUE, 0x3F000000u, 0x3DCCCCCDu}, /* SpreadInfo */
    {"WeaponDataComponentData", 0x068, SL_VALUE, 0x3F4CCCCDu, 0x3F333333u}, /* 00000000 */
    {"WeaponDataComponentData", 0x08C, SL_VALUE, 0x00000002u, 0x00000003u}, /* 00000000 */
    {"WeaponDataComponentData", 0x0BC, SL_VALUE, 0x00000003u, 0x00000000u}, /* WeaponFunctionInfo */
    {"WeaponDataComponentData", 0x148, SL_VALUE, 0x00000000u, 0x3D4CCCCDu}, /* CApiVector2 */
    {"WeaponDataComponentData", 0x14C, SL_VALUE, 0x3C23D70Au, 0x3DB851ECu}, /* CApiVector2 */
    {"WeaponDataComponentData", 0x150, SL_VALUE, 0x00000000u, 0x00000001u}, /* 00000000 tail */
    {"WeaponDataComponentData", 0x164, SL_VALUE, 0x420C0000u, 0x42200000u}, /* 00000000 */
    {"WeaponDataComponentData", 0x16C, SL_VALUE, 0x00000001u, 0x00000000u}, /* 00000000 tail */
    {"WeaponDataComponentData", 0x178, SL_VALUE, 0x3D23D70Au, 0x00000000u}, /* CApiVector2 */
    {"WeaponDataComponentData", 0x17C, SL_VALUE, 0x3E800000u, 0x00000000u}, /* CApiVector2 */
    {"WeaponDataComponentData", 0x190, SL_VALUE, 0x00000004u, 0x00000003u}, /* CrosshairWeaponType */
    {"WeaponMagazineComponentData", 0x088, SL_VALUE, 0x0000000Fu, 0x0000000Au}, /* 00000000 */
    /* 2.18.0: the live Sightliner's spare magazines with its default magazine (RIFLE Simo. Short, whose entity delta sets
     * them): 6 at the start, 8 from a resupply, 8 at most. The entity record alone (8 / 4 / 8) was used before. */
    {"WeaponMagazineComponentData", 0x08C, SL_VALUE, 0x00000004u, 0x00000006u}, /* 00000000 */
    {"WeaponMagazineComponentData", 0x090, SL_VALUE, 0x00000008u, 0x00000008u}, /* 00000000 */
    {"WeaponMagazineComponentData", 0x094, SL_VALUE, 0x00000006u, 0x00000008u}, /* 00000000 */
    {"WeaponReloadComponentData", 0x010, SL_VALUE, 0x8F8521BAu, 0xDD495E5Eu}, /* WeaponMagazineAnimEvent */
    {"WeaponReloadComponentData", 0x01C, SL_VALUE, 0x3EC7CDAEu, 0x2918422Du}, /* WeaponMagazineAnimEvent */
    /* 2.19.6: the live Sightliner's reload kind (the Constitution's too): the R-63CS's (8e929178) may be what hid the magazine */
    {"WeaponReloadComponentData", 0x040, SL_VALUE, 0x8E929178u, 0x9512BF45u},
    {"WeaponDataComponentData", 0x3AC, SL_VALUE, 0x00000A94u, 0x00000A7Cu}, /* firing ability: the Constitution bolt action */
    {"WeaponCustomizationComponentData", 0x004, SL_VALUE, 0x8D4A9C4Cu, 0x2CD6454Du}, /* default muzzle */
    {NULL, 0, 0, 0, 0}
};
