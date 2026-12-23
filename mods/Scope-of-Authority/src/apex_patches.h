/* Generated from filediver's entity tables (build 01.007.200) vs the Recoilless as HellForge's build has it.
 * target 0 = the weapon, 1 = the backpack. Each word is written only over the Recoilless value (expect). */
typedef struct { uint8_t target; const char* component; uint16_t offset; uint32_t expect, value, amr_sound; } ApexPatch;
/* amr_sound: the value with sound = amr (the AMR's events instead of the Apex bank's; APEX_KEEP: do not write) */
#define APEX_KEEP 0xFFFFFFFFu
static const ApexPatch kApexPatches[] = {
    {0, "ProjectileWeaponComponentData", 0x008, 0x44160000u, 0x42480000u, 0x42480000u},
    {0, "ProjectileWeaponComponentData", 0x060, 0x40800000u, 0x40A00000u, 0x40A00000u},
    {0, "ProjectileWeaponComponentData", 0x064, 0x41000000u, 0x41200000u, 0x41200000u},
    {0, "ProjectileWeaponComponentData", 0x06C, 0x00000000u, 0x560C72D2u, 0x560C72D2u},
    {0, "ProjectileWeaponComponentData", 0x078, 0x00000007u, 0x00000000u, 0x00000000u},
    {0, "ProjectileWeaponComponentData", 0x0A0, 0x00000000u, 0x808A6073u, 0x808A6073u},
    {0, "ProjectileWeaponComponentData", 0x0A4, 0x00000000u, 0x598D2DD2u, 0x598D2DD2u},
    {0, "ProjectileWeaponComponentData", 0x0B0, 0x00000000u, 0x859ADA75u, 0x859ADA75u},
    {0, "ProjectileWeaponComponentData", 0x0B4, 0x00000000u, 0xA91E4527u, 0xA91E4527u},
    {0, "ProjectileWeaponComponentData", 0x0B8, 0xDC0A2993u, 0x789B7D63u, 0x789B7D63u},
    {0, "ProjectileWeaponComponentData", 0x0BC, 0xDC0A2993u, 0x00000000u, 0x00000000u},
    {0, "ProjectileWeaponComponentData", 0x0C0, 0xDC0A2993u, 0x00000000u, 0x00000000u},
    {0, "ProjectileWeaponComponentData", 0x0C4, 0xDC0A2993u, 0x00000000u, 0x00000000u},
    {0, "ProjectileWeaponComponentData", 0x0D8, 0x00000000u, 0x96EA85E4u, 0x96EA85E4u},
    {0, "ProjectileWeaponComponentData", 0x0E0, 0xFDFA9EABu, 0xF51AC14Fu, 0xF51AC14Fu}, /* the AMR's muzzle flash, not the Apex's newer particle */
    {0, "ProjectileWeaponComponentData", 0x0E4, 0xB82B3587u, 0x3046E944u, 0x3046E944u},
    {0, "ProjectileWeaponComponentData", 0x0EC, 0x00000001u, 0x00000101u, 0x00000101u},
    {0, "ProjectileWeaponComponentData", 0x104, 0x073F7790u, 0x6B053714u, 0x369A9442u},
    {0, "ProjectileWeaponComponentData", 0x21C, 0x2C8ECE2Bu, 0x57520ABFu, 0x57520ABFu},
    {0, "ProjectileWeaponComponentData", 0x220, 0xD60F6762u, 0xF918651Au, 0xF918651Au},
    {0, "ProjectileWeaponComponentData", 0x224, 0xF7A96F24u, 0x40538B1Cu, 0x40538B1Cu},
    {0, "ProjectileWeaponComponentData", 0x240, 0x00000024u, 0x00000000u, 0x00000000u},
    {0, "WeaponMagazineComponentData", 0x088, 0x00000001u, 0x00000005u, 0x00000005u},
    {0, "WeaponMagazineComponentData", 0x090, 0x00000006u, 0x00000004u, 0x00000004u}, /* 4 spare magazines in the gun: the Recoilless's reload counts spares there (the Apex's backpack-fed reload needs abilities newer than this build) */
    {0, "WeaponReloadComponentData", 0x004, 0x00000B05u, 0x00000B04u, 0x00000B04u}, /* reload ability: the AMR's magazine swap (2820) instead of the Recoilless shell load (2821); the Apex's own (new 2835) is new-build only. Scaled to the 5 s duration */
    {0, "WeaponReloadComponentData", 0x00C, 0x0B7A3756u, 0xF19FFE15u, 0xF19FFE15u},
    {0, "WeaponReloadComponentData", 0x010, 0xBB64FCB9u, 0xB3D58C4Eu, 0xB3D58C4Eu}, /* reload_sniper_rifle_duo: the Apex's own Helldiver reload, already in this build's avatar state machine */
    {0, "WeaponReloadComponentData", 0x014, 0x00000000u, 0x00000003u, 0x00000003u},
    {0, "WeaponReloadComponentData", 0x018, 0x00000000u, 0x67C31A4Bu, 0x67C31A4Bu}, /* tactical reload: the gun's reload_fast (amw20-apex.ini tactical = normal plays its normal reload instead) */
    {0, "WeaponReloadComponentData", 0x01C, 0x00000000u, 0xB3D58C4Eu, 0xB3D58C4Eu}, /* the _fast variant is new-build only: the normal Apex reload */
    {0, "WeaponReloadComponentData", 0x038, 0x40C00000u, 0x40A00000u, 0x40A00000u}, /* reload duration 5.0 s, the Apex's (amw20-apex.ini reload_time overrides) */
    {0, "WeaponAssistedReloadComponentData", 0x000, 0x0000003Du, 0x00000A3Eu, 0x00000A3Eu}, /* team-reload abilities: the Autocannon's (2622 / 2621 in this build; the Apex's own 2630 / 2629 are new-build only, next to the Autocannon's). They send assisted_reload / assisted_reload_bs / 3b1c2ea2 / c03aa0e9, the events the Apex gun's state machine (built from the Autocannon's) plays its team-reload animations on */
    {0, "WeaponAssistedReloadComponentData", 0x004, 0x0000003Cu, 0x00000A3Du, 0x00000A3Du},
    {0, "WeaponAssistedReloadComponentData", 0x00C, 0x00000000u, 0x00000001u, 0x00000001u},
    {0, "WeaponAssistedReloadComponentData", 0x010, 0x00000001u, 0x00000005u, 0x00000005u},
    {0, "WeaponAssistedReloadComponentData", 0x018, 0xBE800000u, 0x00000000u, 0x00000000u},
    {0, "WeaponAssistedReloadComponentData", 0x01C, 0xBF2E147Bu, 0xBF800000u, 0xBF800000u},
    {0, "WeaponAssistedReloadComponentData", 0x030, 0x1045118Bu, 0x0CFF529Eu, 0x0CFF529Eu},
    {0, "WeaponAssistedReloadComponentData", 0x034, 0xBE800000u, 0x00000000u, 0x00000000u},
    {0, "WeaponAssistedReloadComponentData", 0x038, 0xBF6147AEu, 0xBF800000u, 0xBF800000u},
    {0, "WeaponAssistedReloadComponentData", 0x050, 0xBF933333u, 0xBF866666u, 0xBF866666u},
    {0, "WeaponAssistedReloadComponentData", 0x064, 0xFFFFFFFFu, 0x00000000u, 0x00000000u},
    {0, "InteractableComponentData", 0x048, 0x42B40000u, 0xC2B40000u, 0xC2B40000u},
    {0, "InteractableComponentData", 0x194, 0x00000000u, 0xD259845Au, 0xD259845Au},
    {0, "EquipmentComponentData", 0x01C, 0xE80D437Bu, 0x07FA5ADAu, 0x07FA5ADAu},
    {0, "EquipmentComponentData", 0x020, 0x00000000u, 0x41700000u, 0x41700000u},
    {0, "EquipmentComponentData", 0x024, 0x00000000u, 0x43340000u, 0x43340000u},
    {0, "EquipmentComponentData", 0x028, 0x00000000u, 0xC0A00000u, 0xC0A00000u},
    {0, "EquipmentComponentData", 0x030, 0x00000000u, 0xBE4CCCCDu, 0xBE4CCCCDu},
    {0, "EquipmentComponentData", 0x034, 0x00000000u, 0xBE800000u, 0xBE800000u},
    {0, "EquipmentComponentData", 0x048, 0xC51C4B07u, 0x426E07A3u, 0x426E07A3u}, /* the Apex's wield animation (in this build's avatar state machine) */
    {0, "EquipmentComponentData", 0x050, 0xD69729B5u, 0x4B5E7C3Au, 0x4B5E7C3Au}, /* the Apex's holster animation */
    {0, "EquipmentComponentData", 0x078, 0x6A00A96Cu, 0x69AFD8B1u, 0x69AFD8B1u}, /* holster animation on the gun itself: the Apex unit's "holster" */
    {0, "EquipmentComponentData", 0x058, 0xB00DD5C4u, 0xA4EE7802u, 0xA4EE7802u},
    {0, "EquipmentComponentData", 0x060, 0x3EB33333u, 0x3ECCCCCDu, 0x3ECCCCCDu},
    {0, "EquipmentComponentData", 0x080, 0x00000007u, 0x00000003u, 0x00000003u},
    {0, "EquipmentComponentData", 0x08C, 0x9BE99082u, 0x0271519Du, 0x0271519Du}, /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "EquipmentComponentData", 0x0A0, 0x0F490D15u, 0xFD0623B2u, 0xFD0623B2u}, /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "EquipmentComponentData", 0x0B0, 0x9DE9946Fu, 0xF4713B94u, 0xF4713B94u}, /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "EquipmentComponentData", 0x0B4, 0x5551989Eu, 0xAA93F0EFu, 0xAA93F0EFu}, /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "EquipmentComponentData", 0x0C0, 0x00000014u, 0x00000034u, 0x00000034u},
    {0, "EquipmentComponentData", 0x0D0, 0x00000000u, 0x4E02DE4Fu, 0x4E02DE4Fu},
    {0, "EquipmentComponentData", 0x0D8, 0x00000008u, 0x0000000Bu, 0x0000000Bu},
    {0, "WieldableComponentData", 0x00C, 0xB47EDF65u, 0x0CF57BE4u, 0x0CF57BE4u},
    {0, "LoadoutPackageComponentData", 0x010, 0xF9F9DB20u, 0x24630132u, APEX_KEEP},
    {0, "LoadoutPackageComponentData", 0x014, 0xF9B75066u, 0xA9C47259u, APEX_KEEP},
    {0, "WeaponCustomizationComponentData", 0x054, 0x00000000u, 0x00000005u, 0x00000005u},
    {0, "WeaponCustomizationComponentData", 0x078, 0x00000000u, 0x48E35508u, 0x48E35508u}, /* optics unit: the Apex scope (0x2A07AF5448E35508, shipped in data/); the Recoilless has none */
    {0, "WeaponCustomizationComponentData", 0x07C, 0x00000000u, 0x2A07AF54u, 0x2A07AF54u},
    {0, "WeaponCustomizationComponentData", 0x080, 0x40133D12u, 0x2BA6400Cu, 0x2BA6400Cu}, /* magazine unit: magazine_duo_sniper instead of recoilless_grenade_standard (the shell shown while reloading) */
    {0, "WeaponCustomizationComponentData", 0x084, 0xDB50297Bu, 0x40421481u, 0x40421481u},
    {0, "WeaponCustomizationComponentData", 0x1250, 0x00000002u, 0x00000004u, 0x00000004u}, /* trigger settings word, as the Apex */
    {0, "WeaponCustomizationComponentData", 0x1280, 0x00000000u, 0x52F66D0Bu, 0x52F66D0Bu},
    {0, "WeaponCustomizationComponentData", 0x1284, 0x00000000u, 0x7A4ADC13u, 0x7A4ADC13u},
    {0, "WeaponCustomizationComponentData", 0x1288, 0x00000000u, 0x76AFB07Au, 0x76AFB07Au},
    {0, "WeaponCustomizationComponentData", 0x128C, 0x00000000u, 0xAC9D480Cu, 0xAC9D480Cu},
    {0, "WeaponCustomizationComponentData", 0x1290, 0x00000000u, 0x4F5CF91Du, 0x4F5CF91Du},
    {0, "WeaponDataComponentData", 0x000, 0x42200000u, 0x43480000u, 0x43480000u}, /* m0 */
    {0, "WeaponDataComponentData", 0x004, 0x42200000u, 0x43E10000u, 0x43E10000u}, /* m0 */
    {0, "WeaponDataComponentData", 0x01C, 0x42480000u, 0x43160000u, 0x43160000u}, /* m0 */
    {0, "WeaponDataComponentData", 0x020, 0x43340000u, 0x44098000u, 0x44098000u}, /* m0 */
    {0, "WeaponDataComponentData", 0x02C, 0x3F000000u, 0x00000000u, 0x00000000u}, /* m0 */
    {0, "WeaponDataComponentData", 0x054, 0x40800000u, 0x3DCCCCCDu, 0x3DCCCCCDu}, /* m2 */
    {0, "WeaponDataComponentData", 0x058, 0x40800000u, 0x3DCCCCCDu, 0x3DCCCCCDu}, /* m2 */
    {0, "WeaponDataComponentData", 0x06C, 0x3F800000u, 0x3FE00000u, 0x3FE00000u}, /* m5 */
    {0, "WeaponDataComponentData", 0x084, 0x00000009u, 0x00000008u, 0x00000008u}, /* m9 */
    {0, "WeaponDataComponentData", 0x08C, 0x00000003u, 0x00000001u, 0x00000001u}, /* m11 */
    {0, "WeaponDataComponentData", 0x0B8, 0x00000008u, 0x00000000u, 0x00000000u}, /* m17 */
    {0, "WeaponDataComponentData", 0x0CC, 0x2C8ECE2Bu, 0x57520ABFu, 0x57520ABFu}, /* m20 */
    {0, "WeaponDataComponentData", 0x148, 0x3D75C28Fu, 0xBE2E147Bu, 0xBE2E147Bu}, /* m25 */
    {0, "WeaponDataComponentData", 0x14C, 0x3DCCCCCDu, 0x00000000u, 0x00000000u}, /* m25 */
    {0, "WeaponDataComponentData", 0x164, 0x41200000u, 0x41600000u, 0x41600000u}, /* m29 */
    {0, "WeaponDataComponentData", 0x168, 0x3DCCCCCDu, 0x3E800000u, 0x3E800000u}, /* m30 */
    {0, "WeaponDataComponentData", 0x16C, 0x00000001u, 0x00000000u, 0x00000000u}, /* m31 */
    {0, "WeaponDataComponentData", 0x178, 0x3D4CCCCDu, 0x00000000u, 0x00000000u}, /* m33 */
    {0, "WeaponDataComponentData", 0x17C, 0x3D4CCCCDu, 0x00000000u, 0x00000000u}, /* m33 */
    {0, "WeaponDataComponentData", 0x190, 0x00000000u, 0x00000003u, 0x00000003u}, /* m42 */
    {0, "WeaponDataComponentData", 0x1D4, 0xF99CB968u, 0xCCB7280Fu, 0xCCB7280Fu}, /* m48 */ /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "WeaponDataComponentData", 0x1D8, 0xD7B0B9F2u, 0x279C9F17u, 0x279C9F17u}, /* m49 */ /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "WeaponDataComponentData", 0x1DC, 0x9B115563u, 0x4D25685Au, 0x4D25685Au}, /* m50 */
    {0, "WeaponDataComponentData", 0x1E0, 0x1F6FE8AAu, 0x00000000u, 0x00000000u}, /* m51 */
    {0, "WeaponDataComponentData", 0x1E4, 0x45714D38u, 0x0E9F0A05u, 0x0E9F0A05u}, /* m52 */ /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "WeaponDataComponentData", 0x1E8, 0x00000000u, 0x00000000u, 0x00000000u}, /* m53 */ /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "WeaponDataComponentData", 0x1EC, 0x4658C693u, 0x00000000u, 0x00000000u}, /* m54 */
    {0, "WeaponDataComponentData", 0x1F0, 0x00000000u, 0x00000000u, 0x00000000u}, /* m55 */ /* the AMR's handling sound (the Apex bank's own events are not in this build's bank) */
    {0, "WeaponDataComponentData", 0x39C, 0x00000000u, 0xF5EACFD8u, 0xF5EACFD8u}, /* m59 */
    {0, "WeaponDataComponentData", 0x3A0, 0xD1626723u, 0x00000000u, 0x00000000u}, /* m60 */
    {0, "WeaponDataComponentData", 0x3A4, 0x00000000u, 0xB894F65Eu, 0xB894F65Eu}, /* m61 */
    {0, "WeaponDataComponentData", 0x3AC, 0x00000A75u, 0x00000A94u, 0x00000A94u}, /* m64 */
    {0, "WeaponDataComponentData", 0x400, 0xCD9ECAE8u, 0xD5C3C7A0u, 0xD5C3C7A0u}, /* m69 */
    {0, "WeaponDataComponentData", 0x404, 0xA6827805u, 0x089A1E29u, 0x089A1E29u}, /* m69 */
    {0, "WeaponDataComponentData", 0x408, 0x0106CD6Eu, 0xF246F355u, 0xF246F355u}, /* m70 */
    {0, "WeaponDataComponentData", 0x40C, 0xB64D2584u, 0xB2FBB680u, 0xB2FBB680u}, /* m70 */
    {1, "DepositComponentData", 0x000, 0x00000005u, 0x00000004u, 0x00000004u},
    {1, "DepositComponentData", 0x008, 0x00000003u, 0x00000002u, 0x00000002u},
    {1, "DepositComponentData", 0x02C, 0xAB861DABu, 0x5AAC8172u, 0x5AAC8172u},
    {1, "DepositComponentData", 0x030, 0x2E484F96u, 0x0AD11D7Du, 0x0AD11D7Du},
    {1, "DepositComponentData", 0x034, 0xB083C8DCu, 0x237BC831u, 0x237BC831u},
    {1, "DepositComponentData", 0x038, 0x4767E985u, 0x0C0D2FA4u, 0x0C0D2FA4u},
    {1, "DepositComponentData", 0x03C, 0xA4CD9B8Fu, 0x00000000u, 0x00000000u},
    {1, "EquipmentComponentData", 0x0DC, 0x0000000Au, 0x00000002u, 0x00000002u},
    {0, "BackblastComponentData", 0x000, 0x41A00000u, 0x00000000u, 0x00000000u}, /* the Apex has no backblast: range 20 m -> 0 */
    {0, "BackblastComponentData", 0x008, 0x00000133u, 0x00000000u, 0x00000000u}, /* and no backblast explosion */
    {0, "WeaponDataComponentData", 0x074, 0x3F800000u, 0x40000000u, 0x40000000u}, /* the Apex scope attachment (DUO SNIPER SCOPE 10x, new-build only), baked in: zoom 2/3/4x, zeroing 50/100/200 m, lens hides the gun */
    {0, "WeaponDataComponentData", 0x078, 0x3F800000u, 0x40400000u, 0x40400000u},
    {0, "WeaponDataComponentData", 0x07C, 0x3F800000u, 0x40800000u, 0x40800000u},
    {0, "WeaponDataComponentData", 0x154, 0x00000000u, 0x42480000u, 0x42480000u},
    {0, "WeaponDataComponentData", 0x158, 0x00000000u, 0x42C80000u, 0x42C80000u},
    {0, "WeaponDataComponentData", 0x15C, 0x00000000u, 0x43480000u, 0x43480000u},
    {0, "WeaponDataComponentData", 0x160, 0x00000000u, 0x00000001u, 0x00000001u},
    {0, "WeaponDataComponentData", 0x3BC, 0x00000012u, 0x00000000u, 0x00000000u},
    {0, "WeaponDataComponentData", 0x3C0, 0x00000000u, 0xC0800000u, 0xC0800000u},
    {0, "WeaponDataComponentData", 0x13C, 0x3F19999Au, 0x3F0CCCCDu, 0x3F0CCCCDu},
    {0, "WeaponDataComponentData", 0x140, 0x3F333333u, 0x3F800000u, 0x3F800000u},
    {0, "WeaponDataComponentData", 0x144, 0x3F666666u, 0x3FA00000u, 0x3FA00000u},
    {0, "WeaponCustomizationComponentData", 0x0AC, 0x00000000u, 0x3F800000u, 0x3F800000u},
    {0, "WeaponCustomizationComponentData", 0x004, 0xDD0F1240u, 0x7766DA38u, 0x7766DA38u}, /* default optic: No Optics (applies nothing) instead of Support Scope, whose delta put the Recoilless scope back on spawn */
    {0, "WeaponDataComponentData", 0x1F8, 0x0B8E56C6u, 0x00000000u, 0x00000000u}, /* the Recoilless on-fire effect: none on the Apex */
    {0, "WeaponDataComponentData", 0x1FC, 0x68F9AF15u, 0x00000000u, 0x00000000u},
    {0, "WeaponDataComponentData", 0x218, 0x789B7D63u, 0x00000000u, 0x00000000u},
    {0, "SpottableComponentData", 0x038, 0xFB78F74Bu, 0xC1AC3EECu, 0xC1AC3EECu}, /* HUD / ping icon: the Apex's (data spec, from Steam) instead of icon_strat_hud_supportweapon_recoillessrifle */
    {0, "SpottableComponentData", 0x03C, 0x938467B5u, 0x55055C3Fu, 0x55055C3Fu},
    {0, "EncyclopediaEntryComponentData", 0x030, 0x83F5CC4Eu, 0x72208103u, 0x72208103u}, /* armory / loadout picture: the Apex's (data spec, from Steam) */
    {0, "EncyclopediaEntryComponentData", 0x034, 0xE24A828Cu, 0xFFF41490u, 0xFFF41490u},
    {1, "SpottableComponentData", 0x038, 0x5680C388u, 0x007D6277u, 0x007D6277u}, /* backpack HUD icon: the Apex backpack's instead of icon_strat_hud_supportbackpack_recoillessrifle */
    {1, "SpottableComponentData", 0x03C, 0xAED672DCu, 0xEC80287Du, 0xEC80287Du},
    {0, NULL, 0, 0, 0, 0}
};
