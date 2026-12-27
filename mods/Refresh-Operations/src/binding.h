/* Refresh Operations: a second way to press F6, for a controller (or another key): the "Refresh Operations" binding in the Vanilla Plus
 * Megapack's Mod Bindings Menu (Options > Controls, the MODS tab of the keyboard AND the controller page), through the menu API the Megapack
 * exports (vpm_mbm_api, version 1; layout as in our Utility Slot's bindings.h, after MajorXAce's reconstruction, MIT). F6 always works.
 * No Megapack, or a menu that refuses: F6 only. Game thread only. */
#pragma once
#include <stdint.h>

typedef struct RoBinding { const char* label; uint32_t text_id, padding; const char* mod_name; uint32_t slot, reserved; } RoBinding;
typedef struct RoBindingsApi {
    uint32_t version, size, metadata0, metadata1;
    int (*register_binding)(const char*, const RoBinding*, const char**);
    int (*down)(const char*);
    void (*unused_info)(void);
    void (*unused_revision)(void);
    int (*ready)(void);
} RoBindingsApi;
_Static_assert(sizeof(RoBinding) == 32 && sizeof(RoBindingsApi) == 56, "Megapack menu ABI");

#define RO_BINDING_ID "cookie.refresh_operations.refresh"
static const RoBinding g_roBinding = {"Refresh Operations", 0, 0, "Refresh Operations", 0, 0};
static const RoBindingsApi* g_roBind;
static int g_roBindState;           /* 0 looking, 1 waiting for ready, 2 registered, 3 not available */
static double g_roBindNext;

/* Never LoadLibrary: only a Megapack the loader already has. *refused: it is there, but not a menu we know. */
static const RoBindingsApi* RealBindings(int* refused)
{
    HMODULE m = GetModuleHandleA("vanilla_plus_megapack.dll");
    union { FARPROC raw; const RoBindingsApi* (*get)(uint32_t); } api;
    if (!m) return NULL;
    api.raw = GetProcAddress(m, "vpm_mbm_api");
    const RoBindingsApi* a = api.raw ? api.get(1) : NULL;
    if (a && a->version == 1 && a->size >= sizeof(RoBindingsApi) && a->register_binding && a->down && a->ready) return a;
    *refused = 1;
    return NULL;
}
static const RoBindingsApi* (*FindBindings)(int* refused) = RealBindings;

/* 1 while the binding is held */
static int BindingDown(double now)
{
    if (g_roBindState == 0 && now >= g_roBindNext)
    {
        int refused = 0;
        g_roBindNext = now + 1.0;
        g_roBind = FindBindings(&refused);
        if (g_roBind) g_roBindState = 1;
        else if (refused) { g_roBindState = 3; Log("Megapack binding menu not available: F6 only"); }
    }
    if (g_roBindState == 1 && g_roBind->ready() == 1)
    {
        const char* error = NULL;
        if (g_roBind->register_binding(RO_BINDING_ID, &g_roBinding, &error) == 1)
        {
            g_roBindState = 2;
            Log("Refresh Operations binding registered (Options > Controls, MODS tab, keyboard or controller); F6 also works");
        }
        else { g_roBindState = 3; Log("binding refused (%s): F6 only", error ? error : "?"); }
    }
    return g_roBindState == 2 && g_roBind->down(RO_BINDING_ID) == 1;
}
