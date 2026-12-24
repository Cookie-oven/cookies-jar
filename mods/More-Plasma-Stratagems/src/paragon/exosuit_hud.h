/* Native mech ammunition-bar signatures/argument layout researched by
   Beelzebub's Prism 1.8.19. Only substitute this suit's icon argument;
   ammunition amounts, capacity, bar style and firing checks pass unchanged. */
typedef int (*ExoRoundsFn)(void*,uint32_t);
typedef uint64_t (*ExoBarFn)(void*,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t,uint64_t);
static ExoRoundsFn exoCur,exoCur2;
static ExoBarFn exoBar;
static uintptr_t exoHudBase;
static uint64_t exoAmmoIcons[2];
static int exoHudInstalled;
static _Thread_local int exoPendingIcon;
static int ExoHudSide(uint32_t entity){
 for(unsigned i=0;i<paintCount;i++)for(unsigned s=0;s<2;s++)
  if(paintPairs[i].arm[s]==entity&&entity&&PaintUnit(entity,s?rightRef:leftRef))return (int)s+1;
 return 0;
}
static int ExoHudRounds(void* ctx,uint32_t entity,ExoRoundsFn original,uintptr_t caller){
 exoPendingIcon=0;
 int count=original(ctx,entity);
 if(caller==exoHudBase+0x17bd814)exoPendingIcon=ExoHudSide(entity);
 return count;
}
static __attribute__((noinline)) int ExoHudCur(void* ctx,uint32_t entity){return ExoHudRounds(ctx,entity,exoCur,(uintptr_t)__builtin_return_address(0));}
static __attribute__((noinline)) int ExoHudCur2(void* ctx,uint32_t entity){return ExoHudRounds(ctx,entity,exoCur2,(uintptr_t)__builtin_return_address(0));}
static uint64_t ExoHudBar(void* hud,uint64_t slot,uint64_t rounds,uint64_t most,uint64_t a5,uint64_t icon,uint64_t style){
 int side=exoPendingIcon;exoPendingIcon=0;
 if(side>0&&side<=2&&exoAmmoIcons[side-1])icon=exoAmmoIcons[side-1];
 return exoBar(hud,slot,rounds,most,a5,icon,style);
}
static void ExoHudInit(HfMod* mod){
 const HfApi* api=HF_API(mod);
 if(exoHudInstalled||!api->module_base||!api->code_matches||!api->hook)return;
 size_t size=0;exoHudBase=api->module_base("game.dll",&size);if(!exoHudBase)return;
 struct {uint32_t rva;const char* bytes;void* detour;void** original;} hooks[]={
  {0x742900,"48 89 5C 24 20 55 56 57 48 83 EC 20 3B 15",(void*)ExoHudCur,(void**)&exoCur},
  {0x742fe0,"48 89 5C 24 20 56 57 41 56 48 83 EC 20 3B 15",(void*)ExoHudCur2,(void**)&exoCur2},
  {0x17bdf30,"48 89 5C 24 18 55 56 41 55 41 56 41 57 48 83 EC",(void*)ExoHudBar,(void**)&exoBar}};
 exoHudInstalled=-1;
 for(unsigned i=0;i<3;i++)if(!api->code_matches(exoHudBase+hooks[i].rva,hooks[i].bytes)){api->log(mod,"Exosuit ammo icons: native HUD signature mismatch; unchanged");return;}
 exoAmmoIcons[0]=api->resource_hash(NAME "hud/scorcher_ammo");exoAmmoIcons[1]=api->resource_hash(NAME "hud/epoch_ammo");
 for(unsigned i=0;i<3;i++)if(api->hook(mod,exoHudBase+hooks[i].rva,hooks[i].detour,hooks[i].original)){api->log(mod,"Exosuit ammo icons: hook unavailable; icon replacement inactive");return;}
 exoHudInstalled=1;api->log(mod,"Exosuit ammo icon hooks installed: private Scorcher/Epoch only; counts unchanged");
}
