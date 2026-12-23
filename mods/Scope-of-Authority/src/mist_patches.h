/* Generated (genmist.py) from filediver's entity tables (01.007.200, the P-44 Mist, machine_pistol_bull) against the
 * P-19 Redeemer as HellForge's build has it: the components the weapon owns. Abilities (its reload and firing ones are newer
 * than this build), sound events and its text stay the Redeemer's. */
enum { MI_VALUE, MI_EFFECT };
typedef struct { const char* component; uint16_t offset; uint8_t kind; uint32_t expect, value; } MiPatch;
static const MiPatch kMiPatches[] = {
    {"ProjectileWeaponComponentData", 0x008, MI_VALUE, 0x44898000u, 0x43C80000u}, /* CApiVector3 */
    {"ProjectileWeaponComponentData", 0x0E0, MI_EFFECT, 0xA6716635u, 0x4902946Bu}, /* 00000000 */
    {"ProjectileWeaponComponentData", 0x0E4, MI_EFFECT, 0x653088C6u, 0x0769568Eu}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x000, MI_VALUE, 0x00000005u, 0x00000001u}, /* WeaponDefaultAttachment */
    {"WeaponCustomizationComponentData", 0x004, MI_VALUE, 0xB269A0B3u, 0x00000000u}, /* WeaponDefaultAttachment */
    {"WeaponCustomizationComponentData", 0x008, MI_VALUE, 0x00000001u, 0x00000002u}, /* WeaponDefaultAttachment */
    {"WeaponCustomizationComponentData", 0x00C, MI_VALUE, 0x2F7B4497u, 0x469F34D9u}, /* WeaponDefaultAttachment */
    {"WeaponCustomizationComponentData", 0x010, MI_VALUE, 0x00000006u, 0x00000000u}, /* WeaponDefaultAttachment */
    {"WeaponCustomizationComponentData", 0x014, MI_VALUE, 0x4B7F0B70u, 0x00000000u}, /* WeaponDefaultAttachment */
    {"WeaponCustomizationComponentData", 0x018, MI_VALUE, 0x00000002u, 0x00000000u}, /* WeaponDefaultAttachment */
    {"WeaponCustomizationComponentData", 0x01C, MI_VALUE, 0x469F34D9u, 0x00000000u}, /* WeaponDefaultAttachment */
    {"WeaponCustomizationComponentData", 0x054, MI_VALUE, 0x00000001u, 0x00000004u}, /* WeaponCustomizationSlot */
    {"WeaponCustomizationComponentData", 0x058, MI_VALUE, 0x00000004u, 0x00000002u}, /* WeaponCustomizationSlot */
    {"WeaponCustomizationComponentData", 0x05C, MI_VALUE, 0x00000002u, 0x00000000u}, /* WeaponCustomizationSlot */
    {"WeaponCustomizationComponentData", 0x080, MI_VALUE, 0x00000000u, 0xA11708E6u}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x084, MI_VALUE, 0x00000000u, 0x1D908F18u}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x1280, MI_VALUE, 0x00000000u, 0x52F66D0Bu}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x1284, MI_VALUE, 0x00000000u, 0x7A4ADC13u}, /* 00000000 */
    {"WeaponCustomizationComponentData", 0x1288, MI_VALUE, 0x00000000u, 0x76AFB07Au}, /* 00000000 */
    {"WeaponDataComponentData", 0x000, MI_VALUE, 0x41A00000u, 0x41200000u}, /* RecoilInfo */
    {"WeaponDataComponentData", 0x004, MI_VALUE, 0x41A00000u, 0x41C00000u}, /* RecoilInfo */
    {"WeaponDataComponentData", 0x01C, MI_VALUE, 0x40A00000u, 0x41000000u}, /* RecoilInfo */
    {"WeaponDataComponentData", 0x020, MI_VALUE, 0x41200000u, 0x41C00000u}, /* RecoilInfo */
    {"WeaponDataComponentData", 0x054, MI_VALUE, 0x41200000u, 0x40C00000u}, /* SpreadInfo */
    {"WeaponDataComponentData", 0x0B8, MI_VALUE, 0x00000000u, 0x00000003u}, /* WeaponFunctionInfo */
    {"WeaponDataComponentData", 0x0BC, MI_VALUE, 0x00000003u, 0x00000000u}, /* WeaponFunctionInfo */
    {"WeaponDataComponentData", 0x148, MI_VALUE, 0x3EB33333u, 0x3DE147AEu}, /* CApiVector2 */
    {"WeaponDataComponentData", 0x14C, MI_VALUE, 0x3E6B851Fu, 0x3E19999Au}, /* CApiVector2 */
    {"WeaponDataComponentData", 0x150, MI_VALUE, 0x00000000u, 0x00000001u}, /* 00000000 tail */
    {"WeaponDataComponentData", 0x164, MI_VALUE, 0x42BE0000u, 0x42B40000u}, /* 00000000 */
    {"WeaponMagazineComponentData", 0x088, MI_VALUE, 0x0000001Fu, 0x00000019u}, /* 00000000 */
    {"WeaponMagazineComponentData", 0x094, MI_VALUE, 0x00000006u, 0x00000005u}, /* 00000000 */
    {"WeaponReloadComponentData", 0x010, MI_VALUE, 0x0EF36632u, 0x8A3C370Au}, /* WeaponMagazineAnimEvent */
    {"WeaponReloadComponentData", 0x01C, MI_VALUE, 0x4F371728u, 0x3E362F85u}, /* WeaponMagazineAnimEvent */
    {"WeaponReloadComponentData", 0x028, MI_VALUE, 0xD395F8B9u, 0xB1690F45u}, /* WeaponMagazineAnimEvent */
    {"WeaponReloadComponentData", 0x030, MI_VALUE, 0xB85AD891u, 0x5584BAE9u}, /* WeaponMagazineAnimEvent */
    {"WeaponReloadComponentData", 0x034, MI_VALUE, 0xA9050225u, 0x84120D8Au}, /* WeaponMagazineAnimEvent */
    {"WeaponReloadComponentData", 0x038, MI_VALUE, 0x3FE66666u, 0x40133333u}, /* 00000000 */
    {"WeaponDataComponentData", 0x3A0, MI_VALUE, 0xC1AA2ED8u, 0x9C80653Du}, /* fire event (new +8) */
    {"WeaponDataComponentData", 0x3A4, MI_VALUE, 0x00000000u, 0xEB535DC7u}, /* fire event (new +8) */
    {NULL, 0, 0, 0, 0}
};
