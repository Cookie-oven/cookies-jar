/* Build 25480438. Resolve only HellForge-owned records, using the same
 * component-table layout as the SDK 15 registry. Never write donor records.
 * The backpack's drone link is not yet exposed by the typed SDK. */
#include "sun_dog_component_sizes.h"
static int GraphIndex(const HfApi* hf,uintptr_t table,uint32_t slots,HfRef key,uint32_t* record)
{
    for(uint32_t n=0,at=(uint32_t)(key%slots);n<slots;n++,at=(at+1)%slots) {
        uint64_t found=0;
        if(hf->read(table+(size_t)at*16,&found,8) || !found)return 0;
        if(found==key)return !hf->read(table+(size_t)at*16+8,record,4);
    }
    return 0;
}
static unsigned LinkPrivateDrone(HfMod* mod,HfRef pack,HfRef base,HfRef oldDrone,HfRef newDrone)
{
    const HfApi* hf=HF_API(mod);uintptr_t state=0;
    if(hf->read(gameBase+0x346BF98,&state,8)||!state)return 0;
    unsigned linked=0;
    for(size_t i=0;i<sizeof kComponentSizes/sizeof *kComponentSizes;i++) {
        const ComponentSize* c=&kComponentSizes[i];
        /* Unit model resources are deliberately outside the entity graph. */
        if(c->component==88 || c->size<8 || !c->slots)continue;
        uintptr_t table=0;uint32_t mine=0,donor=0,bytes=0;
        if(hf->read(state+0xF12478+8*c->component,&table,8)||!table ||
           !GraphIndex(hf,table,c->slots,pack,&mine) ||
           !GraphIndex(hf,table,c->slots,base,&donor) || mine==donor ||
           hf->read(table-12,&bytes,4) || bytes<c->slots*16)continue;
        uint32_t first=(bytes-c->slots*16+c->size-1)/c->size;
        if(first<c->records || mine<first || mine>=first+192 || donor>=first)continue;
        uintptr_t owned=table+(size_t)c->slots*16+(size_t)mine*c->size;
        uintptr_t original=table+(size_t)c->slots*16+(size_t)donor*c->size;
        for(uint32_t off=0;off+8<=c->size;off+=8) {
            uint64_t value=0,source=0,verify=0;
            if(hf->read(original+off,&source,8)||source!=oldDrone ||
               hf->read(owned+off,&value,8))continue;
            if(value==newDrone){linked++;continue;}
            if(value!=oldDrone)continue;
            if(!hf->write(owned+off,&newDrone,8) &&
               !hf->read(owned+off,&verify,8) && verify==newDrone) {
                linked++;hf->log(mod,"Private resource link %llx: %llx -> %llx, component %u +0x%x",(unsigned long long)pack,(unsigned long long)oldDrone,(unsigned long long)newDrone,c->component,off);
            }
        }
    }
    return linked;
}
