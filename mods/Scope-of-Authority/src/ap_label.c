/* The armory's armor penetration label: a trait in the weapon's loadout entry (component 29, LoadoutEntryComponentData:
 * 32-byte records {u32 loadout id, u32 type, u32, u32 traits[5]}). An added weapon's entry is its own, in HellForge's copy
 * of that table (registry.c: [game.dll + 0x346BF98] is the entity state, its table pointers at +0xF12478 + 8 * component
 * point at the index, 386 rows of 16 bytes, the records after it), which component_record does not reach. */
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

#define AP_STATE 0x346BF98u
#define AP_TABLES 0xF12478u
#define AP_LOADOUT 29u
#define AP_SLOTS 386u
#define AP_STRIDE 32u
#define AP_MAX_RECORDS 193u + 256u

static const uint32_t kApTraits[] = {300892437u, 3085090887u, 658390125u, 612466998u, 3591930318u};

int soa_set_ap_label(HfMod* mod, uint32_t loadoutId, uint32_t trait, const char* who)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll"), state = 0, index = 0;
    if (!game || hf->read(game + AP_STATE, &state, 8) != 0 || !state || hf->read(state + AP_TABLES + 8 * AP_LOADOUT, &index, 8) != 0 || !index)
    {
        hf->log(mod, "%s armory label: the loadout table is not readable", who);
        return 0;
    }
    uintptr_t records = index + (uintptr_t)AP_SLOTS * 16;
    for (uint32_t r = 0; r < AP_MAX_RECORDS; r++)
    {
        uint32_t rec[8];
        if (hf->read(records + (uintptr_t)r * AP_STRIDE, rec, sizeof rec) != 0) break;
        if (rec[0] != loadoutId) continue;
        int slot = -1;
        for (int i = 0; i < 5 && slot < 0; i++)
            for (unsigned k = 0; k < sizeof kApTraits / sizeof kApTraits[0]; k++) if (rec[3 + i] == kApTraits[k]) slot = i;
        for (int i = 0; i < 5 && slot < 0; i++) if (rec[3 + i] == 0) slot = i;
        if (slot < 0) { hf->log(mod, "%s armory label: no trait slot free (record %u)", who, r); return 0; }
        if (rec[3 + slot] == trait) { hf->log(mod, "%s armory label: already set (record %u, slot %d)", who, r, slot + 1); return 1; }
        int ok = hf->write(records + (uintptr_t)r * AP_STRIDE + 12 + 4u * (uint32_t)slot, &trait, 4) == 0;
        hf->log(mod, "%s armory label: %s (record %u, trait slot %d was %u; traits %u %u %u %u %u)", who, ok ? "set" : "NOT written", r,
            slot + 1, rec[3 + slot], rec[3], rec[4], rec[5], rec[6], rec[7]);
        return ok;
    }
    hf->log(mod, "%s armory label: loadout id %08x not found in the loadout table", who, loadoutId);
    return 0;
}
