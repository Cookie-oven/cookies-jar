/* Pulse strike plus grouping preference for the permission-based Beel barrage port.
 * Preference switches between identical grouped/ungrouped barrage entries.
 * The separate pulse strike is never hidden by this preference.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include "plasma_barrage.h"
#include "beel_barrage.h"
#include "plasma_payloads.h"
#define NAME "hade/plasma_stratagems/"
#define BEEL_MOD "giblett.beelzebub-pack"
#define BEEL_NAME "giblett/orbital_plasma_barrage/orbital_plasma_barrage"
#define BEEL_STABLE 0x8a5e7ec0u
#define BARRAGE_120MM 0x2D3BD00B1ED411B1ull
#define ORBITAL_PACKAGE 0x25B8CFF26C7C0112ull
/* Native unlock check 0x136FC20: selectable +0x80 bit 1, enabled +0xC0 bit 0.
 * These flags are not typed SDK fields. Resolve the custom row each time via
 * stratagem_row, verify its type and stable ID, preserve every other flag bit.
 * Added stratagem rows are writable copies allocated by the SDK registry.
 */
#define SELECTABLE_OFFSET 0x80u
#define ENABLED_OFFSET 0xc0u
typedef struct ChoiceRow {
    uint32_t type,stable,enabled,selectable;
    int captured;
} ChoiceRow;
static HfMod* owner;
static HfRef barrageEntity;
static uint32_t barrageType,shells[2];
static HfSet tuning[14];
static HfEntityDef definition;
static uint64_t payload[1];
static ChoiceRow mine,beel;
static int entitiesReady,preferMine;
static volatile LONG available;
static float retry;
static HfStratagemSettings* Row(ChoiceRow* slot)
{
    if(!slot->type||!slot->stable)return NULL;
    HfStratagemSettings* row=(HfStratagemSettings*)HF_API(owner)->stratagem_row(slot->type);
    if(!row||row->type!=slot->type||row->stable_id!=slot->stable)return NULL;
    if(!slot->captured) {
        uint32_t enable=0,select=0;
        memcpy(&enable,(uint8_t*)row+ENABLED_OFFSET,4);
        memcpy(&select,(uint8_t*)row+SELECTABLE_OFFSET,4);
        slot->enabled=enable&1u;slot->selectable=select&2u;slot->captured=1;
    }
    return row;
}
static int Visibility(ChoiceRow* slot,int on)
{
    HfStratagemSettings* row=Row(slot);if(!row)return 0;
    uint32_t enable=0,select=0;
    memcpy(&enable,(uint8_t*)row+ENABLED_OFFSET,4);
    memcpy(&select,(uint8_t*)row+SELECTABLE_OFFSET,4);
    enable=(enable&~1u)|(on?slot->enabled:0u);
    select=(select&~2u)|(on?slot->selectable:0u);
    memcpy((uint8_t*)row+ENABLED_OFFSET,&enable,4);
    memcpy((uint8_t*)row+SELECTABLE_OFFSET,&select,4);
    return 1;
}
static int BeelLoaded(void)
{
    const HfApi* hf=HF_API(owner);if(!hf->mods||!hf->find)return 0;
    for(uint32_t i=0;i<512;i++) {
        HfModInfo info={.size=sizeof info};if(!hf->mods(owner,i,&info))break;
        if(info.loaded&&info.kind==HF_MOD_CODE&&info.id&&!strcmp(info.id,BEEL_MOD))return 1;
    }
    return 0;
}
static int Apply(void)
{
    if(!entitiesReady)return 1;
    const HfApi* hf=HF_API(owner);
    if(!Row(&mine)){InterlockedExchange(&available,0);return 0;}
    uint64_t found=BeelLoaded()?hf->find(HF_KIND_STRATAGEM,BEEL_NAME):0;
    if(found>0&&found<=UINT32_MAX) {
        if(beel.type!=(uint32_t)found)beel=(ChoiceRow){.type=(uint32_t)found,.stable=BEEL_STABLE};
        if(Row(&beel)) {
            /* Validate both rows before changing either. Default preference=0:
             * Beel remains as it was, and our equivalent port is hidden; the pulse strike stays available. */
            int chooseMine=preferMine&&PlasmaPayloadsReady();
            Visibility(&mine,chooseMine);Visibility(&beel,!chooseMine);
            if(!InterlockedExchange(&available,1))
                hf->log(owner,"Plasma barrage preference available: Beelzebub type %u, More Plasma type %u; %s preferred",beel.type,mine.type,preferMine?"More Plasma Stratagems":"Beelzebub");
            return 1;
        }
    }
    /* Missing/disabled/failed Beel mod or missing barrage: ours stays available.
     * Restore previously managed counterpart bits if its validated row remains. */
    if(beel.captured)Visibility(&beel,1);
    Visibility(&mine,PlasmaPayloadsReady());InterlockedExchange(&available,0);return 1;
}
int PlasmaBarrageBeelAvailable(void)
{return (int)InterlockedCompareExchange(&available,0,0);}
int PlasmaBarragePreferenceSet(int value)
{
    if(value!=0&&value!=1)return 0;
    preferMine=value;retry=0;return !owner||Apply();
}
static void Configure(HfMod* mod)
{
    HfBombardment* b=hf_record(mod,barrageEntity,HfBombardment);if(!b)return;
    b->shells[0]=shells[0];b->shells[1]=shells[1];b->shells[2]=shells[1];
    for(unsigned i=3;i<8;i++)b->shells[i]=0;
}
void PlasmaBarrageEntitiesReady(HfMod* mod,HfEvent event,void* user)
{entitiesReady=1;retry=0;Configure(mod);PlasmaGateStratagem(mod,barrageType);Apply();}
void PlasmaBarrageTick(HfMod* mod,float dt)
{
    if(!entitiesReady)return;
    retry-=dt;if(retry>0)return;retry=1;
    Configure(mod);PlasmaGateStratagem(mod,barrageType);Apply();
}
int PlasmaBarrageInit(const HfApi* hf,HfMod* mod,uint32_t a,uint32_t b)
{
    owner=mod;shells[0]=a;shells[1]=b;
    unsigned n=0;
#define SET(F,V) tuning[n++]=(HfSet){HF_FIELD(Bombardment,F),V}
    SET(shells_per_salvo,HF_U32(12));SET(salvos,HF_U32(3));
    SET(shell_interval,HF_F32(.16f));SET(shell_interval_random,HF_F32(0));
    SET(salvo_interval,HF_F32(4));SET(salvo_interval_random,HF_F32(0));
    SET(scatter,HF_F32(18));SET(salvo_scatter,HF_F32(0));SET(walking_speed,HF_F32(0));
    tuning[n]=(HfSet){0};
#undef SET
    definition=(HfEntityDef){.size=sizeof definition,.name=NAME "plasma_pulse_barrage_entity",.base=BARRAGE_120MM,.own_all=1,.set=tuning};
    barrageEntity=hf->register_entity(mod,&definition);if(!barrageEntity)return 1;
    payload[0]=barrageEntity;
    HfStratagem s={.size=sizeof s,.base=HF_STRATAGEM_ORBITAL_120MM_BARRAGE,
        .name=NAME "orbital_plasma_barrage",.title="Orbital Plasma Pulse Barrage",
        .description="Three concentrated pulses of orbital plasma fire. Each burst sends twelve shells into the target area, with a brief pause before the next wave. Keep clear until all three waves have landed.",
        .code="RRDLUD",.icon=NAME "icons/orbital_plasma_barrage",.cooldown=180,
        .payload=payload,.payload_count=1,.package=ORBITAL_PACKAGE,.loads_item=HF_ITEM_PLAS45_EPOCH,
        .flags=HF_TRAIT_ORBITAL|HF_TRAIT_EXPLOSIVE};
    barrageType=hf->add_stratagem(mod,&s);if(!barrageType)return 1;
    /* Match the default Orbital Airburst Strike call-in (2 s), retaining 120mm delivery. */
    if(hf_set(mod,barrageType,StratagemSettings,call_in_time,HF_F32(2)))return 1;
    if(AddBeelOrbitalPlasmaBarrage(hf,mod))return 1;
    mine=(ChoiceRow){.type=BeelBarrageType(),.stable=(uint32_t)(hf->resource_hash("hade/plasma_stratagems/beel_plasma_barrage/orbital_plasma_barrage")>>32)};
    hf->log(mod,"Orbital Plasma Pulse Barrage: type %u; 3 x 12 shells, 0.16-second shell spacing, 4-second salvo interval, scatter 18, 180-second cooldown, 2-second call-in; private library impacts",barrageType);
    return 0;
}
