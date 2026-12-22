/* Exosuit Heavy Armor (cookie.exosuit-heavy-armor) 0.1.1, HellForge SDK 16. 2026-11-17.
 *
 * recon's Exosuit Heavy Armor Lua (raw-memory writes), rebuilt on HellForge's live edits (set_live by entity resource,
 * HealthComponentData fields the loader names: zone k armour at 0x2E0 + k*0x228, its health 16 bytes on, the default
 * zone's armour at 0x118). As the Lua did:
 *   bodies  a zone at AV3 with 550 HP (the legs) -> AV4
 *   arms    zone 0 and the default zone at AV3 -> AV4 (the Lua's v1.0: both armour values of a part); other
 *           AV3 arm zones are only logged
 * Compare-before-write: only a field reading exactly EHA_FROM is changed, so values another mod already raised (our
 * SSEO-Tuning arms, SHODAN-Extras' Breakthrough arm) are left to it. Health is never written. The bodies' records are
 * their own (stats schema: not shared). */
#include "hellforge_mod.h"
#include "config.h"

#define ZONES 38
#define ZONE_STRIDE 0x228u
#define ZONE_ARMOR 0x2E0u
#define ZONE_HEALTH 0x2F0u
#define DEFAULT_ARMOR 0x118u

typedef struct { uint64_t res; const char* name; int body; } Part;
static const Part PARTS[] = {
    {0x79E4B3D2DA5E45E3ull, "EXO-45 body", 1},      {0xC2D449ECF7FACAB1ull, "EXO-49 body", 1},
    {0x7B2326F6FD9C8069ull, "EXO-51 body", 1},      {0x35DBF54F016F3624ull, "EXO-55 body", 1},
    {0x824B7E0C4C879EB5ull, "EXO-45 left arm", 0},  {0x08F6089289C83D22ull, "EXO-45 right arm", 0},
    {0xE5F64DCC3BFE9DD1ull, "EXO-49 left arm", 0},  {0xFF9878576A4C543Bull, "EXO-49 right arm", 0},
    {0x0736BEE2D6328726ull, "EXO-51 left arm", 0},  {0x17C5D12D8D5DEE2Cull, "EXO-51 right arm", 0},
    {0x65489809A8181B96ull, "EXO-55 left arm", 0},  {0xDF51FE8D62F294BEull, "EXO-55 right arm", 0},
};
#define NPARTS (int)(sizeof PARTS / sizeof PARTS[0])

static HfField Field(uint32_t offset, uint32_t type)
{
    HfField f = {"HealthComponentData", 25480438u, (uint16_t)offset, 4, type, __LINE__};
    return f;
}

/* 1 the field reads `want`, 0 not, -1 unreadable */
static int Reads(HfMod* mod, uint64_t res, uint32_t offset, uint32_t type, double want, double* now)
{
    HfField f = Field(offset, type);
    HfLiveValue v;
    if (!HF_API(mod)->get_live(mod, res, &f, &v)) return -1;
    *now = v.now.number;
    return v.now.number == want;
}

static int Raise(HfMod* mod, const Part* p, uint32_t offset, const char* what, int zone)
{
    const HfApi* hf = HF_API(mod);
    HfField f = Field(offset, HF_TYPE_U32);
    HfValue to = HF_U32(EHA_TO);
    if (!hf->set_live(mod, p->res, &f, &to, 0)) { hf->log(mod, "%s %s %d: refused: %s", p->name, what, zone, hf->last_log(mod)); return 0; }
    hf->log(mod, "%s %s %d: AV%u -> AV%u", p->name, what, zone, EHA_FROM, EHA_TO);
    return 1;
}

static void EntitiesReady(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    const HfApi* hf = HF_API(mod);
    int raised = 0, unreadable = 0;
    for (int i = 0; i < NPARTS; i++)
    {
        const Part* p = &PARTS[i];
        double a = -1, h = -1;
        if (!p->body)
        {
            int r = Reads(mod, p->res, DEFAULT_ARMOR, HF_TYPE_U32, EHA_FROM, &a);
            if (r < 0) { unreadable++; continue; }
            if (r == 1) raised += Raise(mod, p, DEFAULT_ARMOR, "default zone", 0);
        }
        for (int z = 0; z < ZONES; z++)
        {
            uint32_t ao = ZONE_ARMOR + (uint32_t)z * ZONE_STRIDE, ho = ZONE_HEALTH + (uint32_t)z * ZONE_STRIDE;
            int r = Reads(mod, p->res, ao, HF_TYPE_U32, EHA_FROM, &a);
            if (r < 0) { if (z == 0) unreadable++; break; }
            if (r == 0) continue;
            if (!p->body && z > 0)
            {
                if (EHA_DIAG) hf->log(mod, "%s zone %d: AV3, left alone (the Lua raised zone 0 and the default zone)", p->name, z);
                continue;
            }
            if (p->body)
            {
                if (Reads(mod, p->res, ho, HF_TYPE_I32, EHA_LEG_HEALTH, &h) != 1)
                {
                    if (EHA_DIAG) hf->log(mod, "%s zone %d: AV3 with %.0f HP, left alone", p->name, z, h);
                    continue;
                }
            }
            raised += Raise(mod, p, ao, "zone", z);
        }
    }
    hf->log(mod, "Exosuit Heavy Armor: %d fields raised to AV%u, %d parts unreadable", raised, EHA_TO, unreadable);
    hf->set_status(mod, raised ? "exosuit AV3 parts raised to AV4" : "nothing at AV3 to raise");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    hf->on(mod, HF_EVENT_ENTITIES_READY, EntitiesReady, NULL);
    hf->log(mod, "Exosuit Heavy Armor 0.1.1: exosuit AV3 legs and arm parts -> AV4 when the entities load");
    return 0;
}
