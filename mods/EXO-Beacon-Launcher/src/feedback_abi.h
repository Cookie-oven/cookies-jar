/* ABI facts from pinned native call sites, not public SDK slot assumptions. */
#ifndef EXO_FEEDBACK_ABI_H
#define EXO_FEEDBACK_ABI_H
#include <stdint.h>
#include <stddef.h>
#include <math.h>
typedef struct {float front[3],top[3];double position[3];} FbAkTransform;
typedef struct {uint64_t resource;float offset[3],rotation[3];uint32_t node,emit,orphan,flags;} FbEffectSetting;
_Static_assert(sizeof(FbAkTransform)==48,"Wwise 2024 transform size");
_Static_assert(offsetof(FbAkTransform,position)==24,"Wwise double position offset");
_Static_assert(sizeof(FbEffectSetting)==48,"EffectSetting size");
_Static_assert(offsetof(FbEffectSetting,flags)==44,"EffectSetting flags offset");
typedef const float *(*FbLocalPosition)(uint32_t,uint32_t);
typedef void (*FbSetLocalPosition)(uint32_t,uint32_t,const float *);
typedef const void *(*FbWorldPose)(uint32_t,uint32_t);
typedef uint8_t (*FbUnitAlive)(uint32_t);
typedef uint8_t (*FbHasNode)(uint32_t,uint32_t);
typedef uint32_t (*FbFindNode)(uint32_t,uint32_t);
typedef uint32_t (*FbStartEffect)(uintptr_t,uint32_t,const FbEffectSetting *,const float *,const float *);
typedef void (*FbDestroyEffect)(uintptr_t,uint32_t);
typedef uint32_t (*FbEffectAlive)(uintptr_t,uint32_t);
typedef void (*FbEmitEffect)(uintptr_t,uint32_t,uint32_t,const float *,const void *);
typedef void (*FbSetEffectPose)(uintptr_t,uint32_t,const float *);
typedef int32_t (*FbRegisterSound)(uint64_t);
typedef int32_t (*FbSoundPosition)(uint64_t,const FbAkTransform *,uint32_t);
typedef uint32_t (*FbPostSound)(uint32_t,uint64_t,uint32_t,void *,void *,uint32_t,void *,uint32_t);
typedef int32_t (*FbUnregisterSound)(uint64_t);
typedef uintptr_t (*FbLaunchOriginal)(uintptr_t,uint32_t,uint32_t);
static inline int fb_ak_transform(const float p[3],FbAkTransform *out){
    if(!p || !out || !isfinite(p[0]) || !isfinite(p[1]) || !isfinite(p[2])) return 0;
    *out=(FbAkTransform){.front={0,0,1},.top={0,1,0},.position={p[0],p[2],p[1]}};
    return 1;
}
#endif
