/* Mini-silo pack 0.5.5 (play 12-17: "there are no names for the rocket modes M1 and M2"): the weapon menu names a function-10 entry
 * by the u32 text id in our pointer's AbilityWeapon record (+0x10 mode 0, +0x38 mode 1; game.dll+0x1829110 reads it), and the Silo
 * remote's copy has 0 there. Our own ids go in, and the text is served the Hydra's / Impaler's way: the engine API's text slot
 * (game.dll+0x3326308 -> +0x10 -> +1000) answers our ids and passes every other id on. It goes in only AFTER HellForge's own detour
 * (the slot no longer points into helldivers2.exe): HellForge refuses to hook a slot that is not the exe's. */
#pragma once
#define MS_TXT_N 2
static uint32_t g_txtId[MS_TXT_N];
static const char* const g_txtText[MS_TXT_N] = {MS_TXT_M1, MS_TXT_M2};
typedef const char* (*MsTextFn)(uint32_t id, void* a, void* b, void* c);
static MsTextFn g_txtNext;
static volatile LONG g_txtAsked;
static const char* MsTextDetour(uint32_t id, void* a, void* b, void* c)
{
    for (int i = 0; id != 0 && i < MS_TXT_N; i++) if (g_txtId[i] == id) { InterlockedIncrement(&g_txtAsked); return g_txtText[i]; }
    return g_txtNext != NULL ? g_txtNext(id, a, b, c) : "";
}
static void MsTextIds(const HfApi* hf)
{
    static const char* const keys[MS_TXT_N] = {"cookie/minisilo/text/m1_name", "cookie/minisilo/text/m2_name"};
    for (int i = 0; i < MS_TXT_N; i++) { g_txtId[i] = (uint32_t)(hf->resource_hash(keys[i]) >> 32); if (g_txtId[i] == 0) g_txtId[i] = 0x5A10u + (uint32_t)i; }
}
static void MsTextTick(HfMod* mod, float dt)
{
    static int done, lines; static float wait; static ULONGLONG since; static LONG askedSaid;
    if (done && g_txtAsked != askedSaid && lines < 8) { askedSaid = g_txtAsked; if (askedSaid == 1 || askedSaid == 50) { lines++; HF_API(mod)->log(mod, "menu text: the game asked for our mode names (%ld time(s) so far)", (long)askedSaid); } }
    if (done || !MS_MENU_NAMES || g_txtId[0] == 0 || (wait -= dt) > 0.0f) return;
    wait = 1.0f;
    const HfApi* hf = HF_API(mod);
    if (since == 0) since = GetTickCount64();
    uintptr_t game = hf->module_base != NULL ? hf->module_base("game.dll", NULL) : 0;
    uint64_t api = 0, table = 0, current = 0;
    if (!game || !Rd(game + 0x3326308u, &api, 8) || api < 0x10000 || !Rd((uintptr_t)api + 0x10u, &table, 8) || table < 0x10000 ||
        !Rd((uintptr_t)table + 1000u, &current, 8) || current == 0) return;
    if (current == (uint64_t)(uintptr_t)MsTextDetour) { done = 1; return; }
    uintptr_t exe = (uintptr_t)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS64* nt = (IMAGE_NT_HEADERS64*)(exe + ((IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if (current >= exe && current < exe + nt->OptionalHeader.SizeOfImage)
    {
        if (GetTickCount64() - since > 60000u && lines++ == 0) hf->log(mod, "menu text: HellForge's text hook is not in after 60 s; the menu shows no names for M1 / M2 yet");
        return;
    }
    g_txtNext = (MsTextFn)(uintptr_t)current;
    void* detour = (void*)MsTextDetour;
    if (hf->write((uintptr_t)table + 1000u, &detour, 8) != 0) { if (lines++ < 3) hf->log(mod, "menu text: the text slot could not be written; retrying"); return; }
    done = 1;
    hf->log(mod, "menu text: our mode names are served ('%s' %08x / '%s' %08x), chained after the text hook already there (%016llx)", MS_TXT_M1, g_txtId[0], MS_TXT_M2, g_txtId[1], (unsigned long long)current);
}
/* review 0.5.5: on unload the slot gets back what it had, when it still points at us (another hook chained after us cannot be undone) */
static void MsTextUnhook(void)
{
    const HfApi* hf = HF_API(g_mod); uint64_t api = 0, table = 0, current = 0;
    uintptr_t game = g_mod && hf->module_base != NULL ? hf->module_base("game.dll", NULL) : 0;
    if (!game || g_txtNext == NULL || !Rd(game + 0x3326308u, &api, 8) || api < 0x10000 || !Rd((uintptr_t)api + 0x10u, &table, 8) || table < 0x10000 ||
        !Rd((uintptr_t)table + 1000u, &current, 8) || current != (uint64_t)(uintptr_t)MsTextDetour) return;
    void* back = (void*)g_txtNext; hf->write((uintptr_t)table + 1000u, &back, 8);
}
