/* UI registration belongs to the shared Lua ModOptionsMenu, not this DLL.
 * The Lua callback queues a validated choice; only our game-thread tick changes
 * private projectile selectors and the two custom barrage availability flags.
 * No additional UI hooks, widgets or code patches.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "plasma_menu.h"
#include "../plasma_barrage.h"
#include "../plasma_payloads.h"
static HfMod* owner;
static wchar_t settings[MAX_PATH];
static volatile LONG pending;
static volatile LONG selected=1;
static int ready;
static volatile LONG barragePending,barrageSelected=1;
#include "plasma_native_options.h"

/* Multiplex new controls through the original working Lua entry points.
 * Version 1 keeps its existing mortar contract; extension requests are tagged. */
#define MENU_BALANCE_REQUEST 0x10001u
#define MENU_BARRAGE_REQUEST 0x10002u
static volatile LONG luaProbes;
HF_MOD_EXPORT int plasma_mortar_menu_get(unsigned version)
{
    if(version==0x10003u)return nativeMenuAddress?1:0;
    if(version==MENU_BALANCE_REQUEST||version==MENU_BARRAGE_REQUEST){
        unsigned bit=version==MENU_BALANCE_REQUEST?1u:2u;
        if(ready&&owner&&!(InterlockedOr(&luaProbes,(LONG)bit)&bit)){
            HF_API(owner)->log(owner,"Lua menu bridge: %s request received",bit==1?"Stratagem Balance":"Plasma Barrage Grouping");
        }
        return version==MENU_BALANCE_REQUEST?plasma_balance_menu_get(1):plasma_barrage_menu_get(1);
    }
    return version==1 && ready?(int)InterlockedCompareExchange(&selected,0,0):0;
}
HF_MOD_EXPORT int plasma_mortar_menu_set(unsigned version,unsigned choice)
{
    if(version==MENU_BALANCE_REQUEST)return plasma_balance_menu_set(1,choice);
    if(version==MENU_BARRAGE_REQUEST)return plasma_barrage_menu_set(1,choice);
    if(version!=1 || !ready || (choice!=1 && choice!=2))return 0;
    InterlockedExchange(&pending,(LONG)choice);return 1;
}
HF_MOD_EXPORT int plasma_barrage_menu_get(unsigned version)
{return version==1&&ready&&PlasmaBarrageBeelAvailable()?(int)InterlockedCompareExchange(&barrageSelected,0,0):0;}
HF_MOD_EXPORT int plasma_barrage_menu_set(unsigned version,unsigned choice)
{
    if(version!=1||!ready||!PlasmaBarrageBeelAvailable()||(choice!=1&&choice!=2))return 0;
    InterlockedExchange(&barragePending,(LONG)choice);return 1;
}
/* Retain inert exports for older Lua bridges; the balance option was removed. */
HF_MOD_EXPORT int plasma_balance_menu_get(unsigned version){return 0;}
HF_MOD_EXPORT int plasma_balance_menu_set(unsigned version,unsigned choice){return 0;}
void PlasmaMenuTick(float dt)
{
    LONG choice=InterlockedExchange(&pending,0);
    if(choice) {
        if(!PlasmaMortarModeSet(choice==2))InterlockedCompareExchange(&pending,choice,0);
        else {
            LONG old=InterlockedExchange(&selected,choice);
            if(old!=choice) {
                if(settings[0]&&!WritePrivateProfileStringW(L"plasma",L"mortar_charge",choice==2?L"overcharged":L"max_charge",settings))
                    HF_API(owner)->log(owner,"Could not save mortar mode (error %lu); active for this session",GetLastError());
                HF_API(owner)->log(owner,"Plasma Mortar mode: %s; redeploy mortar to ensure the new round is used",choice==2?"Overcharged Epoch payload (AP5)":"Max Charge Epoch payload (AP4)");
            }
        }
    }
    choice=InterlockedExchange(&barragePending,0);
    if(choice) {
        if(!PlasmaBarragePreferenceSet(choice==2))InterlockedCompareExchange(&barragePending,choice,0);
        else {
            LONG old=InterlockedExchange(&barrageSelected,choice);
            if(old!=choice) {
                if(settings[0]&&!WritePrivateProfileStringW(L"plasma",L"barrage_preference",choice==2?L"more_plasma_stratagems":L"beelzebub",settings))
                    HF_API(owner)->log(owner,"Could not save barrage preference (error %lu); active for this session",GetLastError());
                HF_API(owner)->log(owner,"Orbital plasma barrage grouping: %s; reopen loadout selection before equipping",choice==2?"More Plasma Stratagems":"Beelzebub");
            }
        }
    }
    NativeMenuPoll(dt);
}
void PlasmaMenuInit(HfMod* mod,const wchar_t* override)
{
    ready=0;owner=mod;settings[0]=0;InterlockedExchange(&pending,0);InterlockedExchange(&barragePending,0);
    if(override){wcsncpy(settings,override,MAX_PATH-1);settings[MAX_PATH-1]=0;}
    else
    {
        wchar_t local[MAX_PATH];DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",local,MAX_PATH);
        if(n && n<MAX_PATH-70)
        {
            swprintf(settings,MAX_PATH,L"%ls\\Hade",local);CreateDirectoryW(settings,NULL);
            swprintf(settings,MAX_PATH,L"%ls\\Hade\\MorePlasmaStratagems",local);CreateDirectoryW(settings,NULL);
            swprintf(settings,MAX_PATH,L"%ls\\Hade\\MorePlasmaStratagems\\settings.ini",local);
        }
    }
    wchar_t value[40];
    if(settings[0])GetPrivateProfileStringW(L"plasma",L"mortar_charge",L"max_charge",value,40,settings);
    else wcscpy(value,L"max_charge");
    LONG choice=!wcscmp(value,L"overcharged")?2:1;
    PlasmaMortarModeSet(choice==2);InterlockedExchange(&selected,choice);
    if(settings[0])GetPrivateProfileStringW(L"plasma",L"barrage_preference",L"beelzebub",value,40,settings);
    else wcscpy(value,L"beelzebub");
    choice=!wcscmp(value,L"more_plasma_stratagems")?2:1;
    PlasmaBarragePreferenceSet(choice==2);InterlockedExchange(&barrageSelected,choice);
    ready=1;
    HF_API(mod)->log(mod,"Plasma menu bridge ready: fixed balance; mortar charge and conditional barrage preference; shared Lua ModOptionsMenu");
}
