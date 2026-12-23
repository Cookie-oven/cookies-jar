/* Numeric observations of inspected model layouts. Original code, MIT. */
#ifndef EXO_MODEL_PROFILE_H
#define EXO_MODEL_PROFILE_H
#include <stdint.h>
#define EXO_MODEL_MESHES 8u
enum {EXO_MODEL_UNKNOWN,EXO_MODEL_STOCK,EXO_MODEL_CONCEPT};
typedef struct {uint32_t count;uint32_t slots[3];} ExoMeshSlots;
static inline int exo_model_profile(const ExoMeshSlots mesh[8],unsigned count) {
    if(!mesh || count!=8) return EXO_MODEL_UNKNOWN;
    const uint32_t common[3]={0x546657cb,0x9685707c,0xb4d0b3c9};
    int stock=1,concept=1;
    for(unsigned i=0;i<8;i++) {
        unsigned wanted=i<4?1:i==4?2:3;
        if(mesh[i].count!=wanted)stock=0;
        if(mesh[i].count!=3)concept=0;
        if(mesh[i].count<1 || mesh[i].count>3)return EXO_MODEL_UNKNOWN;
        for(unsigned j=0;j<mesh[i].count;j++) {
            if(mesh[i].slots[j]!=common[j])concept=0;
            if(mesh[i].slots[j]!=(i<4?UINT32_C(0x63f5aacd):common[j]))stock=0;
        }
    }
    return concept?EXO_MODEL_CONCEPT:stock?EXO_MODEL_STOCK:EXO_MODEL_UNKNOWN;
}
#endif
