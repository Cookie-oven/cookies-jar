/* Gas Barrage (cookie.gas-barrage) 2.0.1, HellForge SDK 16. 2026-11-17; 2.0.1 (2026-11-18): serious name.
 *
 * Our Lua mod Gas Barrage 0.11 (the Orbital 120mm HE Barrage dropping Orbital Gas Strike clouds) as a NEW stratagem;
 * the vanilla 120mm stays HE. Built like Beelzebub's Orbital Plasma Barrage (read for the method, no code taken):
 *   shells     copies of the 120mm's shells (194, 137) bursting as the Gas Strike's cloud (explosion 82); HellForge
 *              loads the Gas Strike package for the reference, so nobody needs a Gas Strike.
 *   barrage    a copy of the 120mm's bombardment entity with records of its own, firing those shells in the 120mm's
 *              own order (194, 137, 137), salvos and timing.
 *   stratagem  a copy of the 120mm's (beacon, ship, call-in) delivering the barrage, with the 0.11 icon and its name. */
#include "hellforge_mod.h"
#include "config.h"

#define BARRAGE_120MM 0x2D3BD00B1ED411B1ull   /* the 120mm's bombardment entity (its stratagem's payload) */
#define SHELL_A 194u
#define SHELL_B 137u
#define NAME "cookie/gas_barrage/"

static const char kDescription[] =
    "The 120mm barrage, reloaded with gas. Every shell bursts into a toxic cloud that lingers where it lands. "
    "Breathing inside the marked area is not recommended.";

static HfSet g_set[8];
static HfEntityDef g_barrage = {
    .size = sizeof(HfEntityDef),
    .name = NAME "bombardment",
    .base = BARRAGE_120MM,
    .own_all = 1,
    .set = g_set,
};
static uint32_t g_type, g_a, g_b;

static uint32_t Shell(const HfApi* hf, HfMod* mod, uint32_t base, const char* name)
{
    HfProjectile p = {sizeof p};
    p.base = base;
    p.name = name;
    uint32_t type = hf->add_projectile(mod, &p);
    if (type == 0) { hf->log(mod, "shell %s (copy of %u) refused: %s", name, base, hf->last_log(mod)); return 0; }
    if (hf_set(mod, type, ProjectileSettings, impact_explosion, HF_U32(GB_CLOUD)) != 0)
    {
        hf->log(mod, "shell %u: the gas cloud %u was refused: %s", type, GB_CLOUD, hf->last_log(mod));
        return 0;
    }
    return type;
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* u)
{
    (void)e; (void)u;
    const HfApi* hf = HF_API(mod);
    const HfProjectileSettings* a = (const HfProjectileSettings*)hf->projectile_row(g_a);
    const HfProjectileSettings* b = (const HfProjectileSettings*)hf->projectile_row(g_b);
    if (a && b) hf->log(mod, "mission: shells %u / %u burst as explosion %u / %u (%s)", g_a, g_b, a->impact_explosion,
        b->impact_explosion, a->impact_explosion == GB_CLOUD && b->impact_explosion == GB_CLOUD ? "gas" : "NOT gas yet");
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    g_a = Shell(hf, mod, SHELL_A, NAME "gas_shell_a");
    g_b = g_a ? Shell(hf, mod, SHELL_B, NAME "gas_shell_b") : 0;
    if (!g_a || !g_b) return 1;

    const uint32_t order[3] = {g_a, g_b, g_b};   /* the 120mm's 194, 137, 137 */
    for (int i = 0; i < 3; i++) g_set[i] = (HfSet){HF_FIELD_AT(Bombardment, shells, i), HF_U32(order[i])};
    g_set[3] = (HfSet){0};
    HfRef barrage = hf->register_entity(mod, &g_barrage);
    if (!barrage) { hf->log(mod, "the bombardment was refused: %s", hf->last_log(mod)); return 1; }

    static uint64_t payload[1];
    payload[0] = barrage;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_ORBITAL_120MM_BARRAGE;
    s.name = NAME "gas_barrage";
    s.title = GB_TITLE;
    s.description = kDescription;
    s.code = GB_CODE;
    s.icon = NAME "icons/gas_barrage";
    s.cooldown = GB_COOLDOWN;
    s.payload = payload;
    s.payload_count = 1;
    s.flags = HF_TRAIT_ORBITAL | HF_TRAIT_EXPLOSIVE | HF_TRAIT_GAS;
    g_type = hf->add_stratagem(mod, &s);
    if (g_type == 0) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->log(mod, "Gas Barrage 2.0.2: stratagem %u \"%s\" (%s), gas shells %u / %u, bombardment %016llx", g_type, GB_TITLE, GB_CODE,
        g_a, g_b, (unsigned long long)barrage);
    return 0;
}
