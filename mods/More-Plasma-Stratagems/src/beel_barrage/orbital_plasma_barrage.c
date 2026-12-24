/* Beelzebub barrage port, adapted with permission. Original 90-shell behavior,
 * icon, cooldown and grouping are retained. Private payloads replace the shared
 * native 900/AP5 damage window. See CREDITS.md. */
#include <stdio.h>
#include "../beel_barrage.h"
#include "../plasma_payloads.h"

#define PLASMA_SALVOS 6u
#define PLASMA_SHELLS_PER_SALVO 15u
#define PLASMA_SHELL_INTERVAL 0.1f   /* s between shells in a salvo */
#define PLASMA_COOLDOWN 180.0f

#define BARRAGE_120MM 0x2D3BD00B1ED411B1ull
#define NAME "hade/plasma_stratagems/beel_plasma_barrage/"

static const char kDescription[] = "A rapid-fire barrage of superheated plasma charges fired from orbit. Every shell "
    "bursts in a searing plasma blast, blanketing the target area evenly.";

static HfSet barrageSet[8];
static HfEntityDef barrage = {
    .size = sizeof(HfEntityDef),
    .name = NAME "bombardment",
    .base = BARRAGE_120MM,
    .own_all = 1,
    .set = barrageSet,
};
static HfRef barrageRef;
static uint32_t stratagemType;
void BeelBarrageTick(HfMod* mod,float dt,void* user){}
void BeelBarrageSpawned(HfMod* mod,const HfEventInfo* event,void* user){}
void BeelBarrageCalled(HfMod* mod,const HfEventInfo* event,void* user){}
void BeelBarrageMissionEnd(HfMod* mod,const HfEventInfo* event,void* user){}

int AddBeelOrbitalPlasmaBarrage(const HfApi* hf, HfMod* mod)
{
    uint32_t shellA = PlasmaShotId(PS_BARRAGE_A);
    uint32_t shellB = PlasmaShotId(PS_BARRAGE_B);
    if (!shellA || !shellB) return 1;

    const uint32_t order[3] = {shellA, shellB, shellB};   /* the 120mm's 194, 137, 137 */
    int n = 0;
    for (int i = 0; i < 3; i++) barrageSet[n++] = (HfSet){HF_FIELD_AT(Bombardment, shells, i), HF_U32(order[i])};
    barrageSet[n++] = (HfSet){HF_FIELD(Bombardment, salvos), HF_U32(PLASMA_SALVOS)};
    barrageSet[n++] = (HfSet){HF_FIELD(Bombardment, shells_per_salvo), HF_U32(PLASMA_SHELLS_PER_SALVO)};
    barrageSet[n++] = (HfSet){HF_FIELD(Bombardment, shell_interval), HF_F32(PLASMA_SHELL_INTERVAL)};
    barrageSet[n] = (HfSet){0};
    barrageRef = hf->register_entity(mod, &barrage);
    if (!barrageRef) return 1;

    static uint64_t payload[1];
    payload[0] = barrageRef;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_ORBITAL_120MM_BARRAGE;
    s.name = NAME "orbital_plasma_barrage";
    s.title = "Orbital Plasma Barrage";
    s.description = kDescription;
    s.code = "RRDLRR";
    s.icon = NAME "icons/orbital_plasma_barrage";
    s.cooldown = PLASMA_COOLDOWN;
    s.payload = payload;
    s.payload_count = 1;
    s.flags = HF_TRAIT_ORBITAL | HF_TRAIT_EXPLOSIVE;
    stratagemType = hf->add_stratagem(mod, &s);
    if (stratagemType == 0) return 1;

    /* Private library barrage blast is permanently 900/900 AP5. */
    hf->log(mod, "Orbital Plasma Barrage 1.0.0: stratagem %u, plasma shells %u %u, %u x %u shells, %.2f s apart", stratagemType,
        shellA, shellB, PLASMA_SALVOS, PLASMA_SHELLS_PER_SALVO, PLASMA_SHELL_INTERVAL);
    return 0;
}

uint32_t BeelBarrageType(void){return stratagemType;}
