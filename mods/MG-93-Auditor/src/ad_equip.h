/* MG-93 Auditor 0.2.1: the Maxigun's hip hold and back-stow on our gun (user 12-16: "wrong handle grip animation", "too low on the
 * back as well", "too big / sticks out"; picked "Maxigun hip hold").
 * The hold is Equipment.grip_type (50 = the Maxigun's hip hold), the stow is holster_node / _rotation / _position. HellForge 0.5
 * cannot name the Equipment table, but it gives our entity a record of its own there; we find it the way Optical Arms 2.0 does
 * (seoa_records.c, proven in play on the Glaive's hold): EntityManager +0xF12478 component table 233, the table's own header
 * checked, our row where the hash index puts it, a record HellForge appended past the game's 345, inside the table's memory.
 * Our gun model is drawn in the Maxigun's gun space (origin = attach_hand_r, the concept rig), so the Maxigun's wield and
 * holster offsets are the right ones for it. Everything is logged before and after; any failed check writes nothing. */
#pragma once
#define AD_EQ_TABLES 0xF12478u
#define AD_EQ_INDEX 233u
#define AD_EQ_SLOTS 688u
#define AD_EQ_RECORDS 345u
#define AD_EQ_STRIDE 232u
_Static_assert(sizeof(HfEquipment) == AD_EQ_STRIDE, "the Equipment record size of build 25480438");

static const char* g_eqWhy;
/* entity's record in the Equipment table; own: one HellForge appended for our entity (writable), else a game record (read only) */
static HfEquipment* AdEquipment(HfMod* mod, uint64_t entity, int own)
{
    uintptr_t em = (uintptr_t)hf_global_EntityManager(mod), table = 0; uint32_t head[8];
    g_eqWhy = NULL;
    if (em == 0) { g_eqWhy = "the entity manager is not readable"; return NULL; }
    if (!Rd(mod, em + AD_EQ_TABLES + 8u * AD_EQ_INDEX, &table, 8) || table == 0) { g_eqWhy = "the table is not there"; return NULL; }
    if (!Rd(mod, table - 32u, head, sizeof head) || head[0] != AD_EQ_INDEX || head[2] != 0x444C444Cu || head[3] != 1u || head[1] != head[4])
    { g_eqWhy = "the table's header is not the Equipment table's"; return NULL; }
    uint32_t at = (uint32_t)(entity % AD_EQ_SLOTS); int64_t record = -1;
    for (uint32_t i = 0; i < AD_EQ_SLOTS; i++)
    {
        struct { uint64_t entity; uint32_t record, flags; } row;
        if (!Rd(mod, table + (uintptr_t)at * 16u, &row, sizeof row)) break;
        if (row.entity == entity) { record = row.flags == 0 ? (int64_t)row.record : -1; break; }
        if (row.entity == 0) break;
        at = at + 1u == AD_EQ_SLOTS ? 0 : at + 1u;
    }
    if (record < 0) { g_eqWhy = "no row of the entity"; return NULL; }
    if (own ? (record < AD_EQ_RECORDS || record >= AD_EQ_RECORDS + 4096) : record >= AD_EQ_RECORDS)
    { g_eqWhy = own ? "the record is one of the game's, not our own" : "not a game record"; return NULL; }
    uintptr_t rec = table + (uintptr_t)AD_EQ_SLOTS * 16u + (uintptr_t)record * AD_EQ_STRIDE;
    MEMORY_BASIC_INFORMATION info;
    if (VirtualQuery((const void*)(table - 32u), &info, sizeof info) != sizeof info || info.State != MEM_COMMIT || rec + AD_EQ_STRIDE > (uintptr_t)info.BaseAddress + info.RegionSize)
    { g_eqWhy = "the record lies outside the table's memory"; return NULL; }
    return (HfEquipment*)rec;
}
static void AdEqLog(HfMod* mod, const char* who, const HfEquipment* e)
{
    HF_API(mod)->log(mod, "hold: %s: grip %u, wield node %08x rot %.1f %.1f %.1f pos %.3f %.3f %.3f; holster node %08x rot %.1f %.1f %.1f pos %.3f %.3f %.3f; animations wield %08x holster %08x ammo check %08x",
        who, e->grip_type, e->wield_node, (double)e->wield_rotation[0], (double)e->wield_rotation[1], (double)e->wield_rotation[2], (double)e->wield_position[0],
        (double)e->wield_position[1], (double)e->wield_position[2], e->holster_node, (double)e->holster_rotation[0], (double)e->holster_rotation[1],
        (double)e->holster_rotation[2], (double)e->holster_position[0], (double)e->holster_position[1], (double)e->holster_position[2], e->wield_animation,
        e->holster_animation, e->ammocheck_animation);
}
/* at every data load (HellForge makes the copies again each time) */
static void AdHold(HfMod* mod, uint64_t weapon, int buildOk)
{
    const HfApi* hf = HF_API(mod);
    if (!AD_HIP_HOLD && !AD_STOW_MAXIGUN) return;
    if (!buildOk) { hf->log(mod, "hold: another game build: the MG-206's hold and stow stay"); return; }
    HfEquipment* ours = AdEquipment(mod, weapon, 1); const char* whyOurs = g_eqWhy;
    const HfEquipment* mg = AdEquipment(mod, HF_ENTITY_MG206_HEAVY_MACHINE_GUN, 0);
    const HfEquipment* mx = AdEquipment(mod, HF_ENTITY_M1000_MAXIGUN, 0); const char* whyMx = g_eqWhy;
    if (mg != NULL) AdEqLog(mod, "MG-206 (game)", mg);
    if (mx != NULL) AdEqLog(mod, "Maxigun (game)", mx);
    if (ours == NULL || mx == NULL)
    { hf->log(mod, "hold: %s: the MG-206's hold and stow stay", ours == NULL ? whyOurs : whyMx); return; }
    AdEqLog(mod, "Auditor before", ours);
    if (AD_HIP_HOLD)
    {
        ours->grip_type = mx->grip_type; ours->wield_node = mx->wield_node;
        memcpy(ours->wield_rotation, mx->wield_rotation, sizeof ours->wield_rotation); memcpy(ours->wield_position, mx->wield_position, sizeof ours->wield_position);
    }
    if (AD_STOW_MAXIGUN)
    {
        ours->holster_node = mx->holster_node;
        memcpy(ours->holster_rotation, mx->holster_rotation, sizeof ours->holster_rotation); memcpy(ours->holster_position, mx->holster_position, sizeof ours->holster_position);
    }
    AdEqLog(mod, "Auditor now", ours);
}
