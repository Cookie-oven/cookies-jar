/* ABI-compatible client for the native Mod Options Menu v1 published by the
 * compatible native menu providers (optional; not detected in the installed VPM). The process-local API copies option strings;
 * choice values are zero-based. No Lua state or extra tick callback is needed. */
#ifndef MPS_NATIVE_OPTIONS_H
#define MPS_NATIVE_OPTIONS_H
typedef void (*MpsOptionChanged)(void*,const char*,int32_t);
typedef struct MpsNativeOption {
 uint32_t size;const char* mod;const char* id;const char* label;const char* description;
 uint32_t type,count;const char* const* choices;int32_t value;MpsOptionChanged on_change;void* user;
} MpsNativeOption;
typedef struct MpsNativeOptionsApi {
 uint32_t version,size;
 int (*register_option)(const MpsNativeOption*);
 int (*get)(const char*,const char*,int32_t*);
 int (*set)(const char*,const char*,int32_t);
} MpsNativeOptionsApi;
_Static_assert(sizeof(MpsNativeOption)==80,"Native option ABI layout");
_Static_assert(sizeof(MpsNativeOptionsApi)==32,"Native menu API ABI layout");
static uintptr_t nativeMenuAddress;
static MpsNativeOptionsApi nativeMenuApi;
static unsigned nativeRegistered,nativeRefused;
static float nativeMenuRetry;
static const char* const nativeIds[]={"hade.more_plasma_stratagems.mortar_charge","hade.more_plasma_stratagems.balance","hade.more_plasma_stratagems.barrage_preference"};
static const char* const nativeLabels[]={"Plasma Mortar Charge","Stratagem Balance","Plasma Barrage Grouping"};
static const char* const nativeMortarChoices[]={"Max Charge","Overcharge"};
static const char* const nativeBalanceChoices[]={"Pre-Library Balance","Post-Library Balance"};
static const char* const nativeGroupingChoices[]={"Beelzebub's","More Plasma Stratagems"};
static const char* const* const nativeChoices[]={nativeMortarChoices,nativeBalanceChoices,nativeGroupingChoices};
static const char* const nativeDescriptions[]={
 "Max Charge: AP4 Heavy Armor, 400/200 direct and 500/500 blast. Overcharge: AP5 Anti-Tank 1, 400/200 direct and 800/800 blast. Changes only the mortar. Redeploy it after changing mode.",
 "Pre-Library restores 2.1.0 damage and penetration. Post-Library uses the intended rebalance (default). Both use independent payloads, Strike/Pulse/Eagle demolition 40 and barrage 50. Change before a mission and redeploy active equipment.",
 "Choose Beelzebub's pack heading (default) or More Plasma Stratagems' normal offensive sorting for the 90-shell barrage. The separate Pulse Barrage is unaffected. Change before a mission, reopen selection and reselect the barrage."
};
static void NativeOptionChanged(void* user,const char* id,int32_t value){
 unsigned which=(unsigned)(uintptr_t)user;if(which>2||value<0||value>1||strcmp(id,nativeIds[which]))return;
 if(which==0)plasma_mortar_menu_set(1,(unsigned)value+1);
 else if(which==1)plasma_balance_menu_set(1,(unsigned)value+1);
 else plasma_barrage_menu_set(1,(unsigned)value+1);
}
static void NativeMenuPoll(float dt){
 if(!ready||!owner)return;
 nativeMenuRetry-=dt;if(nativeMenuRetry>0)return;nativeMenuRetry=.5f;
 char env[96];unsigned long length=GetEnvironmentVariableA("HD2_MOD_OPTIONS_v1",env,sizeof env);
 if(!length||length>=sizeof env)return;
 unsigned long pid=0;unsigned long long address=0;char extra;
 if(sscanf(env,"%lu:%llx%c",&pid,&address,&extra)!=2||pid!=GetCurrentProcessId()||!address)return;
 MpsNativeOptionsApi candidate;
 if(!HF_API(owner)->read||HF_API(owner)->read((uintptr_t)address,&candidate,sizeof candidate)||
    candidate.version<1||candidate.size<sizeof candidate||!candidate.register_option||!candidate.get||!candidate.set)return;
 if(nativeMenuAddress!=(uintptr_t)address){
  nativeMenuAddress=(uintptr_t)address;nativeMenuApi=candidate;nativeRegistered=nativeRefused=0;
  HF_API(owner)->log(owner,"Native MODS menu API detected; registering Plasma controls directly");
 }
 for(unsigned i=0;i<3;i++){
  if(i==1)continue; /* Removed balance preset; preserve remaining callback indices. */
  if(i==2&&!PlasmaBarrageBeelAvailable())continue;
  int current=i==0?plasma_mortar_menu_get(1):i==1?plasma_balance_menu_get(1):plasma_barrage_menu_get(1);
  if(current!=1&&current!=2)continue;
  if(!(nativeRegistered&(1u<<i))){
   MpsNativeOption option={sizeof option,"More Plasma Stratagems",nativeIds[i],nativeLabels[i],nativeDescriptions[i],2,2,nativeChoices[i],current-1,NativeOptionChanged,(void*)(uintptr_t)i};
   int result=nativeMenuApi.register_option(&option);
   if(result){nativeRegistered|=1u<<i;HF_API(owner)->log(owner,"Native MODS registered: %s (result %d)",nativeLabels[i],result);}
   else if(!(nativeRefused&(1u<<i))){nativeRefused|=1u<<i;HF_API(owner)->log(owner,"Native MODS rejected: %s; retrying",nativeLabels[i]);}
  }else{
   int32_t observed;
   if(!nativeMenuApi.get("More Plasma Stratagems",nativeIds[i],&observed)||!nativeMenuApi.set("More Plasma Stratagems",nativeIds[i],current-1))nativeRegistered&=~(1u<<i);
  }
 }
}
#endif
