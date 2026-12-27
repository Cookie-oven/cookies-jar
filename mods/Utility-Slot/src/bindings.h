/* The Utility Weapon binding in the Vanilla Plus Megapack's Mod Bindings Menu (Options > Controls), through the menu API
 * the Megapack exports (vpm_mbm_api, version 1). Table layout: MajorXAce's reconstruction (USS uss_vpm_menus.h, MIT).
 * Key 6 keeps working until the binding has been pressed once with a key; from then on only the binding works (so 6 is free for
 * something else), and the key it was pressed with is learned for the tile's tag. Both are kept in
 * %LOCALAPPDATA%\UtilitySlot\binding.txt. Game thread only.
 * 0.3.4: the menu has a Controller page too, and its bindings are the game's own actions, so a controller button works. A press with no
 * key or mouse button held came from the controller: the tag then says PAD, and pressing it again with the utility in hand gives the
 * support weapon back (key 3's job, which a controller has no button for).
 * 0.3.5: only a key of your own switches key 6 off. A controller button leaves it: who cleared that button again had no key left. */
#ifndef US_BINDINGS_H
#define US_BINDINGS_H

typedef struct VpmBinding { const char* label; uint32_t text_id, padding; const char* mod_name; uint32_t slot, reserved; } VpmBinding;
typedef struct VpmBindingsApi {
    uint32_t version, size, metadata0, metadata1;
    int (*register_binding)(const char*, const VpmBinding*, const char**);
    int (*down)(const char*);
    void (*unused_info)(void);
    void (*unused_revision)(void);
    int (*ready)(void);
} VpmBindingsApi;
_Static_assert(sizeof(VpmBinding) == 32 && sizeof(VpmBindingsApi) == 56, "Megapack menu ABI");

#define US_BINDING_ID "cookie.utility_slot.utility_weapon"
static const VpmBindingsApi* vpm;
static VpmBinding vpm_binding = {"Utility Weapon", 0, 0, "Utility Slot", 0, 0};
static unsigned vpm_state;          /* 0 looking, 1 waiting for ready, 2 registered, 3 unavailable */
static uint64_t vpm_next;
#define US_PAD 0x100u               /* bind_vk: a controller button (no Windows key has this number) */
static unsigned bind_used, bind_vk, bind_loaded, bind_was, bind_pad; /* bind_pad: the last press came from a controller */
static atomic_uint badge_vk;        /* the key the tag shows */
static int bind_own_key(void) { return bind_used && bind_vk != US_PAD; } /* key 6 is off */

static int bind_path(wchar_t out[MAX_PATH])
{
    wchar_t base[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAX_PATH); /* kernel32 only: no extra link library */
    if (!n || n >= MAX_PATH) return 0;
    _snwprintf(out, MAX_PATH, L"%ls\\UtilitySlot", base);
    CreateDirectoryW(out, NULL);
    _snwprintf(out, MAX_PATH, L"%ls\\UtilitySlot\\binding.txt", base);
    return 1;
}
static void bind_load(void)
{
    wchar_t p[MAX_PATH];
    FILE* f;
    bind_loaded = 1;
    if (!bind_path(p) || !(f = _wfopen(p, L"r"))) return;
    if (fscanf(f, "%u %u", &bind_used, &bind_vk) != 2 || bind_used != 1 || bind_vk > US_PAD) bind_used = bind_vk = 0; /* a broken file counts as never used */
    fclose(f);
}
static void bind_save(void)
{
    wchar_t p[MAX_PATH];
    FILE* f;
    if (!bind_path(p) || !(f = _wfopen(p, L"w"))) return;
    fprintf(f, "%u %u\n", bind_used, bind_vk);
    fclose(f);
}

/* 1 while the binding is down, 0 not (or input blocked by a menu), -1 no binding menu (key 6 is then the key). */
static int vpm_down(uint64_t now)
{
    int d;
    if (!bind_loaded) bind_load();
    if (vpm_state == 3) return -1;
    if (vpm_state == 0) {
        HMODULE m = NULL;
        union { FARPROC raw; const VpmBindingsApi* (*get)(uint32_t); } api;
        if (now < vpm_next) return -1;
        vpm_next = now + 1000;
        /* Never LoadLibrary: only a Megapack the loader already has. */
        if (!GetModuleHandleExW(0, L"vanilla_plus_megapack.dll", &m)) return -1;
        api.raw = GetProcAddress(m, "vpm_mbm_api");
        vpm = api.raw ? api.get(1) : NULL;
        if (!vpm || vpm->version != 1 || vpm->size < sizeof(VpmBindingsApi) || !vpm->register_binding || !vpm->down || !vpm->ready) {
            vpm_state = 3;
            hf->log(me, "Megapack binding menu not available: key 6 only");
            return -1;
        }
        vpm_state = 1;
    }
    if (vpm_state == 1) {
        const char* error = NULL;
        if (vpm->ready() != 1) return -1;
        if (vpm->register_binding(US_BINDING_ID, &vpm_binding, &error) != 1) {
            vpm_state = 3;
            hf->log(me, "binding refused (%s): key 6 only", error ? error : "?");
            return -1;
        }
        vpm_state = 2;
        hf->log(me, "Utility Weapon binding registered (Controls > Mod Bindings > Utility Slot)%s",
            bind_own_key() ? "; key 6 off (you use a key of your own)" : "; key 6 also works until you use a key of your own");
    }
    d = vpm->down(US_BINDING_ID);
    return d == 1 ? 1 : 0;
}

/* The key held when the binding went down, for the tag. Movement, modifiers and the fire / aim buttons are skipped
 * unless nothing else is held. */
static void bind_learn(void)
{
    unsigned vk, found = 0, fallback = 0;
    int mouse = ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) != 0;
    for (vk = 0x04; vk <= 0xFE && !found; ++vk) {
        if (vk == 0x07 || !(GetAsyncKeyState((int)vk) & 0x8000)) continue;
        if (vk == 'W' || vk == 'A' || vk == 'S' || vk == 'D' || vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU
            || (vk >= VK_LSHIFT && vk <= VK_RMENU) || vk == VK_SPACE) {
            if (!fallback) fallback = vk;
            continue;
        }
        found = vk;
    }
    if (!found) found = fallback;
    bind_pad = !found && !mouse;
    if (bind_pad) found = US_PAD;
    if (!bind_used || found != bind_vk) {
        bind_used = 1;
        bind_vk = found;
        bind_save();
        if (bind_pad) hf->log(me, "Utility Weapon binding pressed (controller button); key 6 works too");
        else hf->log(me, "Utility Weapon binding pressed (key 0x%02X); key 6 now only works through the binding", found);
    }
}

/* The utility key for this tick: the binding, or key 6 while there is no binding menu or it was never used. */
static unsigned utility_key_down(unsigned fg, uint64_t now)
{
    int b = vpm_down(now);
    unsigned key6 = (GetAsyncKeyState(US_UTILITY_KEY) & 0x8000) ? 1 : 0, down;
    if (b == 1 && !bind_was && fg) bind_learn();
    else if (b != 1 && key6) bind_pad = 0;
    bind_was = b == 1;
    down = fg && (b == 1 || ((b < 0 || !bind_own_key()) && key6));
    atomic_store(&badge_vk, bind_used && bind_vk ? bind_vk : (unsigned)US_UTILITY_KEY);
    return down;
}
#endif
