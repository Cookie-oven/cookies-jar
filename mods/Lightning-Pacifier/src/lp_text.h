/* The gun's name and the plain round's label. The SDK has no text call for a stock gun or a projectile row, so this is the way of
 * SHODAN-Extras / Hydra: the engine API's text function (game.dll+0x3326308 -> +0x10 -> +1000) gets ours in front, which answers
 * three ids and passes every other one on. It goes in only AFTER HellForge's own (the slot has left helldivers2.exe): HellForge
 * refuses to hook a slot that is not the exe's, and every mod's text would go. Until then, and if it fails, the game's words stay. */
#pragma once
#define LP_ENGINE_API 0x3326308u
#define LP_TEXT_SLOT 1000u
#define TXT_PACIFIER 0x9F76F5FAu        /* "Pacifier" (strings of build 25480438) */
#define TXT_PACIFIER_UPPER 0x828931E0u  /* "PACIFIER" */
typedef const char* (*LpTextFn)(uint32_t id, void* a, void* b, void* c);
static LpTextFn g_textNext;
static uint32_t g_bulletText;           /* our own id for the plain round's label */
static int g_textDone;

static const char* LpText(uint32_t id, void* a, void* b, void* c)
{
    if (id == TXT_PACIFIER) return LP_GUN_NAME;
    if (id == TXT_PACIFIER_UPPER) return LP_GUN_NAME_UPPER;
    if (id == g_bulletText && id != 0) return LP_BULLET_LABEL;
    return g_textNext(id, a, b, c);
}
/* 1 once our text function is in. */
static int LpTextTick(HfMod* mod, float dt)
{
    static float wait; static int said;
    if (g_textDone || (wait -= dt) > 0.0f) return g_textDone > 0;
    wait = 1.0f;
    const HfApi* hf = HF_API(mod);
    if (hf->build_id == NULL || strcmp(hf->build_id(), LP_GAME_BUILD) != 0) { g_textDone = -1; hf->log(mod, "text: another game build, the gun keeps its old name"); return 0; }
    uintptr_t game = hf->module_base("game.dll", NULL), api = 0, table = 0, now = 0, exe = (uintptr_t)GetModuleHandleA(NULL);
    if (game == 0 || !LpRd(game + LP_ENGINE_API, &api, 8) || !LpRd(api + 0x10, &table, 8) || !LpRd(table + LP_TEXT_SLOT, &now, 8) || now < 0x10000) return 0;
    const IMAGE_NT_HEADERS64* nt = (const IMAGE_NT_HEADERS64*)(exe + (uintptr_t)((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if (now >= exe && now < exe + nt->OptionalHeader.SizeOfImage) return 0;       /* HellForge's own is not in yet */
    g_textNext = (LpTextFn)now;
    LpTextFn ours = LpText;
    if (hf->write(table + LP_TEXT_SLOT, &ours, 8) != 0) { if (said++ == 0) hf->log(mod, "text: the slot could not be written, trying again"); return 0; }
    g_textDone = 1;
    hf->log(mod, "text: the gun is the " LP_GUN_NAME ", its plain round " LP_BULLET_LABEL " (in front of %016llx)", (unsigned long long)now);
    return 1;
}
