/* Adapted from Beelzebub Prism 1.10.10: process input reads, not a low-level mouse hook. */
static volatile LONG g_seated;
enum { ADS_NONE, ADS_RIGHT=2, ADS_MIDDLE, ADS_X1, ADS_X2 };
static int g_adsButton=ADS_MIDDLE;
static uint32_t adsWalker;
static int adsOut;
static volatile LONG g_adsSwallowed;
static HfMod* g_adsMod;
static volatile LONG g_adsSeen[6];   /* raw data, raw buffer, async key, key state, peek, get: first seen logged */

static void AdsFlags(USHORT* down, USHORT* up, int* vk)
{
    switch (g_adsButton) {
    case ADS_RIGHT: *down = RI_MOUSE_RIGHT_BUTTON_DOWN; *up = RI_MOUSE_RIGHT_BUTTON_UP; *vk = VK_RBUTTON; break;
    case ADS_X1: *down = RI_MOUSE_BUTTON_4_DOWN; *up = RI_MOUSE_BUTTON_4_UP; *vk = VK_XBUTTON1; break;
    case ADS_X2: *down = RI_MOUSE_BUTTON_5_DOWN; *up = RI_MOUSE_BUTTON_5_UP; *vk = VK_XBUTTON2; break;
    default: *down = RI_MOUSE_MIDDLE_BUTTON_DOWN; *up = RI_MOUSE_MIDDLE_BUTTON_UP; *vk = VK_MBUTTON; break;
    }
}

static void AdsSeen(int path, const char* what)
{
    if (g_adsMod && !InterlockedExchange(&g_adsSeen[path], 1)) HF_API(g_adsMod)->log(g_adsMod, "ads: the game reads input through %s", what);
}

static void AdsStrip(RAWINPUT* ri, const char* path)
{
    if (ri->header.dwType != RIM_TYPEMOUSE) return;
    USHORT down, up;
    int vk;
    AdsFlags(&down, &up, &vk);
    USHORT f = ri->data.mouse.usButtonFlags;
    if ((f & down) && g_seated) {
        f &= (USHORT)~down;
        if (!InterlockedExchange(&g_adsSwallowed, 1) && g_adsMod) HF_API(g_adsMod)->log(g_adsMod, "ads: a press taken out (%s)", path);
    }
    if ((f & up) && InterlockedExchange(&g_adsSwallowed, 0)) f &= (USHORT)~up;
    ri->data.mouse.usButtonFlags = f;
}

typedef UINT (WINAPI* RawDataFn)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);
typedef UINT (WINAPI* RawBufferFn)(PRAWINPUT, PUINT, UINT);
typedef SHORT (WINAPI* KeyFn)(int);
static RawDataFn g_origRawData;
static RawBufferFn g_origRawBuffer;
static KeyFn g_origAsync, g_origKeyState;

static UINT WINAPI AdsRawData(HRAWINPUT h, UINT command, LPVOID data, PUINT size, UINT header)
{
    UINT r = g_origRawData(h, command, data, size, header);
    if (command == RID_INPUT && data && r != (UINT)-1 && r >= sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE)) {
        AdsSeen(0, "GetRawInputData");
        if (g_adsButton != ADS_NONE) AdsStrip((RAWINPUT*)data, "GetRawInputData");
    }
    return r;
}

static UINT WINAPI AdsRawBuffer(PRAWINPUT data, PUINT size, UINT header)
{
    UINT n = g_origRawBuffer(data, size, header);
    if (data && n != (UINT)-1 && n > 0) {
        AdsSeen(1, "GetRawInputBuffer");
        if (g_adsButton != ADS_NONE) {
            RAWINPUT* ri = data;
            for (UINT i = 0; i < n; i++) { AdsStrip(ri, "GetRawInputBuffer"); ri = (RAWINPUT*)(((ULONG_PTR)ri + ri->header.dwSize + 7) & ~(ULONG_PTR)7); }   /* NEXTRAWINPUTBLOCK */
        }
    }
    return n;
}

static SHORT AdsKey(KeyFn orig, int key, int path, const char* name)
{
    SHORT r = orig(key);
    USHORT down, up;
    int vk;
    AdsFlags(&down, &up, &vk);
    if (key == vk) {
        AdsSeen(path, name);
        if (g_adsButton != ADS_NONE && g_seated) return 0;
    }
    return r;
}
static SHORT WINAPI AdsAsync(int key) { return AdsKey(g_origAsync, key, 2, "GetAsyncKeyState"); }
static SHORT WINAPI AdsKeyState(int key) { return AdsKey(g_origKeyState, key, 3, "GetKeyState"); }

/* 1.9.12: the presses taken out of raw input still reached the game: it also takes mouse buttons from window messages
 * (WM_MBUTTONDOWN and the rest, which raw input sends alongside unless the game asks it not to). The message pumps
 * (PeekMessageW/A, GetMessageW/A) now turn the ADS button's messages into WM_NULL while in the Paragon. */
typedef BOOL (WINAPI* PeekFn)(LPMSG, HWND, UINT, UINT, UINT);
typedef BOOL (WINAPI* GetFn)(LPMSG, HWND, UINT, UINT);
static PeekFn g_origPeekW, g_origPeekA;
static GetFn g_origGetW, g_origGetA;
static volatile LONG g_adsMsgSwallowed;

static void AdsMessage(MSG* m, const char* path)
{
    UINT down, up, dbl;
    switch (g_adsButton) {
    case ADS_RIGHT: down = WM_RBUTTONDOWN; up = WM_RBUTTONUP; dbl = WM_RBUTTONDBLCLK; break;
    case ADS_X1: case ADS_X2: down = WM_XBUTTONDOWN; up = WM_XBUTTONUP; dbl = WM_XBUTTONDBLCLK; break;
    default: down = WM_MBUTTONDOWN; up = WM_MBUTTONUP; dbl = WM_MBUTTONDBLCLK; break;
    }
    if (m->message != down && m->message != up && m->message != dbl) return;
    if (m->message != up && (g_adsButton == ADS_X1 || g_adsButton == ADS_X2) &&
        GET_XBUTTON_WPARAM(m->wParam) != (g_adsButton == ADS_X1 ? XBUTTON1 : XBUTTON2)) return;
    if (g_adsMod && !InterlockedExchange(&g_adsSeen[4 + (path[0] == 'G')], 1))
        HF_API(g_adsMod)->log(g_adsMod, "ads: the game gets the button as window messages too (%s)", path);
    if (m->message != up && g_seated) {
        if (!InterlockedExchange(&g_adsMsgSwallowed, 1) && g_adsMod) HF_API(g_adsMod)->log(g_adsMod, "ads: a press message taken out (%s)", path);
        m->message = WM_NULL;
    }
    else if (m->message == up && InterlockedExchange(&g_adsMsgSwallowed, 0)) m->message = WM_NULL;
}
static BOOL WINAPI AdsPeekW(LPMSG m, HWND w, UINT a, UINT b, UINT r) { BOOL ok = g_origPeekW(m, w, a, b, r); if (ok && m && g_adsButton != ADS_NONE) AdsMessage(m, "PeekMessage"); return ok; }
static BOOL WINAPI AdsPeekA(LPMSG m, HWND w, UINT a, UINT b, UINT r) { BOOL ok = g_origPeekA(m, w, a, b, r); if (ok && m && g_adsButton != ADS_NONE) AdsMessage(m, "PeekMessage"); return ok; }
static BOOL WINAPI AdsGetW(LPMSG m, HWND w, UINT a, UINT b) { BOOL ok = g_origGetW(m, w, a, b); if (ok > 0 && m && g_adsButton != ADS_NONE) AdsMessage(m, "GetMessage"); return ok; }
static BOOL WINAPI AdsGetA(LPMSG m, HWND w, UINT a, UINT b) { BOOL ok = g_origGetA(m, w, a, b); if (ok > 0 && m && g_adsButton != ADS_NONE) AdsMessage(m, "GetMessage"); return ok; }

static void StartAdsBlock(const HfApi* hf, HfMod* mod)
{
    static const char* names[] = {"none", "?", "right", "middle", "x1", "x2"};
    g_adsMod = mod;
    if (g_adsButton == ADS_NONE) { hf->log(mod, "ads: block_ads = none: ADS works in the Paragon"); return; }
    HMODULE u = GetModuleHandleW(L"user32.dll");
    if (!u) u = LoadLibraryW(L"user32.dll");
    struct { const char* name; void* detour; void** orig; } f[] = {
        {"GetRawInputData", (void*)AdsRawData, (void**)&g_origRawData},
        {"GetRawInputBuffer", (void*)AdsRawBuffer, (void**)&g_origRawBuffer},
        {"GetAsyncKeyState", (void*)AdsAsync, (void**)&g_origAsync},
        {"GetKeyState", (void*)AdsKeyState, (void**)&g_origKeyState},
        {"PeekMessageW", (void*)AdsPeekW, (void**)&g_origPeekW},
        {"PeekMessageA", (void*)AdsPeekA, (void**)&g_origPeekA},
        {"GetMessageW", (void*)AdsGetW, (void**)&g_origGetW},
        {"GetMessageA", (void*)AdsGetA, (void**)&g_origGetA},
    };
    int hooked = 0;
    const int count = (int)(sizeof f / sizeof f[0]);
    for (int i = 0; i < count; i++) {
        FARPROC at = u ? GetProcAddress(u, f[i].name) : NULL;
        if (!at) { hf->log(mod, "ads: %s not found", f[i].name); continue; }
        if (hf->hook(mod, (uintptr_t)at, f[i].detour, f[i].orig)) { hf->log(mod, "ads: hooking %s failed: %s", f[i].name, hf->last_log(mod)); *f[i].orig = NULL; continue; }
        hooked++;
    }
    hf->log(mod, "ads: block_ads = %s: that mouse button does nothing while in the Paragon (%d of %d input reads hooked)", names[g_adsButton], hooked, count);
}


static void AdsSpawned(HfMod* mod,const HfEventInfo* event,void* user){const HfSpawnEvent* s=(const HfSpawnEvent*)event;if(s->resource==walkerRef&&s->authority){adsOut=1;adsWalker=s->entity;}}
static void AdsWeapon(HfMod* mod,const HfEventInfo* event,void* user){const HfWeaponEvent* w=(const HfWeaponEvent*)event;if(!adsOut)return;int seated=!w->entity||w->resource==walkerRef||w->resource==leftRef||w->resource==rightRef;if(InterlockedExchange(&g_seated,seated)!=seated)HF_API(mod)->log(mod,"Paragon ADS: middle mouse %s",seated?"blocked while seated":"allowed again");}
static void AdsKilled(HfMod* mod,const HfEventInfo* event,void* user){const HfKillEvent* k=(const HfKillEvent*)event;if(adsWalker&&k->victim==adsWalker){adsOut=0;adsWalker=0;InterlockedExchange(&g_seated,0);}}
static void AdsDown(HfMod* mod,const HfEventInfo* event,void* user){if(((const HfPlayerEvent*)event)->local)InterlockedExchange(&g_seated,0);}
static void AdsEnd(HfMod* mod,const HfEventInfo* event,void* user){adsOut=0;adsWalker=0;InterlockedExchange(&g_seated,0);}
static void ParagonAdsInit(HfMod* mod){const HfApi* api=HF_API(mod);if(!api->subscribe||!api->hook)return;api->subscribe(mod,HF_ON_SPAWN,AdsSpawned,NULL,0);api->subscribe(mod,HF_ON_WEAPON,AdsWeapon,NULL,0);api->subscribe(mod,HF_ON_KILL,AdsKilled,NULL,0);api->subscribe(mod,HF_ON_PLAYER_DOWN,AdsDown,NULL,0);api->subscribe(mod,HF_ON_MISSION_END,AdsEnd,NULL,0);StartAdsBlock(api,mod);}
