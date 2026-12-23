/* Scope of Authority (HellForge backport, PERSONAL USE): the AMW-20 Apex (amw20_apex.c), the LAS-44 Nova
 * (las44_nova.c) the G-11 Caltrops in the armory (g11_caltrops.c), the R-40 Sightliner (r40_sightliner.c) and the
 * P-44 Mist (p44_mist.c) in one mod. Each sets itself up as its own mod did; settings stay in amw20-apex.ini,
 * las44-nova.ini, r40-sightliner.ini and p44-mist.ini. */
#include "hellforge_mod.h"

int apex_init(const HfApi* hf, HfMod* mod);
int nova_init(const HfApi* hf, HfMod* mod);
int caltrops_init(const HfApi* hf, HfMod* mod);
int sightliner_init(const HfApi* hf, HfMod* mod);
int mist_init(const HfApi* hf, HfMod* mod);
void cos_init(const HfApi* hf, HfMod* mod);
void soa_menu_init(const HfApi* hf, HfMod* mod);
void apex_kd_init(const HfApi* hf, HfMod* mod);
void soa_owner_init(const HfApi* hf, HfMod* mod);
void soa_crash_init(const HfApi* hf, HfMod* mod);
void soa_editor_init(const HfApi* hf, HfMod* mod);
void soa_tick_start(const HfApi* hf, HfMod* mod);
void sl_saved_init(const HfApi* hf, HfMod* mod);
void soa_showcase_init(const HfApi* hf, HfMod* mod);

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 8) return 1;
    soa_crash_init(hf, mod);
    soa_owner_init(hf, mod);   /* first: what the player owns decides what reaches their armory */
    int apex = apex_init(hf, mod), nova = nova_init(hf, mod), caltrops = caltrops_init(hf, mod), sightliner = sightliner_init(hf, mod),
        mist = mist_init(hf, mod);
    sl_saved_init(hf, mod);    /* attachments saved on the Sightliner it has not (sl_saved.c); 2.22.1: after the Sightliner (its muzzle's id) */
    cos_init(hf, mod);
    soa_editor_init(hf, mod);
    apex_kd_init(hf, mod);
    soa_menu_init(hf, mod);
    soa_showcase_init(hf, mod);
    hf->log(mod, "Scope of Authority 2.27.20: AMW-20 Apex %s, LAS-44 Nova %s, G-11 Caltrops %s, R-40 Sightliner %s, P-44 Mist %s",
        apex ? "FAILED" : "ready", nova ? "FAILED" : "ready", caltrops ? "FAILED" : "waiting for the item registry",
        sightliner ? "FAILED" : "ready", mist ? "FAILED" : "ready");
    int failed = apex && nova && caltrops && sightliner && mist;
    if (!failed) soa_tick_start(hf, mod);   /* the parts' game-thread updates (soa_tick.c) */
    return failed;
}
