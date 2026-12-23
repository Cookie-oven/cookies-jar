/* 2.27.1: the Helldiver beside the warbond's card. HellForge's showcase (hellforge-warbonds.json "showcase") dresses
 * it in the Mimetic Marshal set; its pose can only be one of this build's 26 warbond poses (the newer game's crouch is
 * not in this build's avatar state machine). Which one: soa-cosmetics.ini `showcase_pose = <warbond name>`, or F9 in
 * the Acquisition Centre steps to the next one (the log names it; the Helldiver changes on the next card change).
 *
 * The pose is +0x18 of the warbond's character row, in HellForge's copy of the character table (the lea at
 * game.dll+0x13050D6 addresses it); the row's id is the character SpawnWarbondShowcase is called with. */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <stddef.h>
#include "hellforge_mod.h"
int soa_on_game_thread(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user);

#define SC_CHAR_LEA 0x13050D6u
#define SC_ROW 0x28u
#define SC_SHOW_LEA 0x1304DC0u   /* lea r8, [rip + the warbond rows] (HellForge's copy): rows of 0x20, +0 id32, +8 backdrop level */
#define SC_SHOW_ROW 0x20u
static HfMod* g_scMod;
#define SC_WARBOND_ID 883724785u   /* hellforge-warbonds.json scope-of-authority: mod-warbonds.json id32 */

static const struct { uint32_t pose; const char* name; } kPoses[] = {
    {0x281CC4BCu, "default"}, {0x6564A656u, "Steeled Veterans"}, {0xB49BBA49u, "Cutting Edge"},
    {0xBDC5A72Bu, "Democratic Detonation"}, {0xD13BFA15u, "Polar Patriots"}, {0xE836E51Bu, "Viper Commandos"},
    {0xDB58CCF7u, "Freedom's Flame"}, {0x9CFB53BBu, "Chemical Agents"}, {0x467C3A5Eu, "Truth Enforcers"},
    {0x7D25F284u, "Helldivers x Killzone"}, {0x931925B4u, "Urban Legends"}, {0x18AA0FE3u, "Servants of Freedom"},
    {0xE259A54Eu, "Borderline Justice"}, {0x7253E908u, "Masters of Ceremony"}, {0x13591BE1u, "Force of Law"},
    {0xF8573714u, "Control Group"}, {0xBF73E0C4u, "Helldivers x Halo: ODST"}, {0x3F5C449Eu, "Dust Devils"},
    {0xAF577A3Du, "Redacted Regiment"}, {0x82451A14u, "Python Commandos"}, {0xF6FA0900u, "Siege Breakers"},
    {0x0852650Bu, "Entrenched Division"}, {0x5EEFCBEAu, "Exo Experts"}, {0x9B49962Bu, "Freedom's Flame (row 24)"},
    {0x2AF5C1D4u, "Castellan's Creed"}, {0x40DFF143u, "Ironclad Democracy"}};
#define SC_POSES (sizeof kPoses / sizeof kPoses[0])
/* 2.27.2: the backdrop beside the card: a level per warbond (its particles: leaves, haze, embers), the row's +8. The live
 * game has no backdrop level this build lacks (its 25 backdrop levels, archive 7f4696055d63dce0, are this build's), so the
 * Scope of Authority's is one of these; Python Commandos' jungle by default, F10 steps through them. */
static const struct { uint64_t level; const char* name; } kBackdrops[] = {
    {0xF33F91134071D8FAull, "Python Commandos"}, {0x3AE4BDD8CF842B1Dull, "Viper Commandos"}, {0xC0309827FF45AAACull, "default"},
    {0x65E0588247F7D72Bull, "Steeled Veterans"}, {0x7E7B0C61A23BCE43ull, "Cutting Edge"}, {0xEA2ECB7E76E611A2ull, "Polar Patriots"},
    {0x0582AB6A7C25710Cull, "Freedom's Flame"}, {0x60BCDCCA1F844734ull, "Chemical Agents"}, {0x3EA467B963EC1081ull, "Truth Enforcers"},
    {0xE3E31C5BD1B7AF9Bull, "Helldivers x Killzone"}, {0xF73CF26182F93D25ull, "Urban Legends"}, {0x380BAD6C4BB6F2DEull, "Servants of Freedom"},
    {0x22BF28A9E3597C62ull, "Borderline Justice"}, {0xB0434942682F7EB0ull, "Masters of Ceremony"}, {0x875A5FB935ACE716ull, "Force of Law"},
    {0xB3EAF98843E8613Aull, "Control Group"}, {0xE96F80B6681D77FFull, "Helldivers x Halo: ODST"}, {0x790BACB1EF958BC4ull, "Dust Devils"},
    {0x140990F2FBA149D7ull, "Redacted Regiment"}, {0xF727B488DD1545AEull, "Siege Breakers"}, {0xCCE5CACA6C71EB33ull, "Entrenched Division"},
    {0xF23CC0F7B1B4D87Cull, "Exo Experts"}, {0x90F429E1A7474376ull, "row 24"}, {0x51BEB5727C1F8A05ull, "Ironclad Democracy"}};
#define SC_BACKDROPS (sizeof kBackdrops / sizeof kBackdrops[0])
static volatile LONG g_scBackdrop = 0;
static void ScBackdrop(const HfApi* hf, uintptr_t game)
{
    LONG b = g_scBackdrop;
    int32_t d;
    if (b < 0 || b >= (LONG)SC_BACKDROPS || hf->read(game + SC_SHOW_LEA + 3, &d, 4) != 0) return;
    uintptr_t rows = game + SC_SHOW_LEA + 7 + (intptr_t)d;
    for (unsigned i = 0; i < 128; i++)
    {
        uint32_t id;
        if (hf->read(rows + i * SC_SHOW_ROW, &id, 4) != 0) break;
        if (id != SC_WARBOND_ID) continue;
        uint64_t was = 0;
        hf->read(rows + i * SC_SHOW_ROW + 8, &was, 8);
        if (was != kBackdrops[b].level && hf->write(rows + i * SC_SHOW_ROW + 8, &kBackdrops[b].level, 8) == 0)
            hf->log(g_scMod, "showcase: the backdrop is %s's (%016llx)", kBackdrops[b].name, (unsigned long long)kBackdrops[b].level);
        break;
    }
}

typedef void (*ScSpawnFn)(void* unused, uint32_t character);   /* SpawnWarbondShowcase (game.dll+0x13050B0) */
static ScSpawnFn g_scNext;
static volatile LONG g_scPose = 24;   /* 2.27.3: Castellan's Creed's, as chosen in game (2.27.2); -1: the json's */

static void ScDetour(void* unused, uint32_t character)
{
    {
        uintptr_t g = (uintptr_t)GetModuleHandleA("game.dll");
        if (g) ScBackdrop(HF_API(g_scMod), g);
    }
    LONG p = g_scPose;
    if (character == SC_WARBOND_ID && p >= 0 && p < (LONG)SC_POSES)
    {
        const HfApi* hf = HF_API(g_scMod);
        uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll");
        int32_t d;
        if (game && hf->read(game + SC_CHAR_LEA + 3, &d, 4) == 0)
        {
            uintptr_t chars = game + SC_CHAR_LEA + 7 + (intptr_t)d;
            for (unsigned i = 0; i < 128; i++)
            {
                uint32_t id;
                if (hf->read(chars + i * SC_ROW, &id, 4) != 0) break;
                if (id != character) continue;
                uint32_t was = 0;
                hf->read(chars + i * SC_ROW + 0x18, &was, 4);
                if (was != kPoses[p].pose && hf->write(chars + i * SC_ROW + 0x18, &kPoses[p].pose, 4) == 0)
                    hf->log(g_scMod, "showcase: the Helldiver stands in %s's pose (%08x)", kPoses[p].name, kPoses[p].pose);
                break;
            }
        }
    }
    g_scNext(unused, character);
}

static void ScTick(HfMod* mod, float dt, void* user)
{
    (void)dt, (void)user;
    static int down;
    int now = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
    if (now && !down)
    {
        LONG p = (g_scPose + 1) % (LONG)SC_POSES;
        g_scPose = p;
        HF_API(mod)->log(mod, "showcase: F9: pose %ld of %u, %s's (shown on the next card change)", p + 1, (unsigned)SC_POSES, kPoses[p].name);
    }
    down = now;
    static int down10;
    int now10 = (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
    if (now10 && !down10)
    {
        LONG b = (g_scBackdrop + 1) % (LONG)SC_BACKDROPS;
        g_scBackdrop = b;
        HF_API(mod)->log(mod, "showcase: F10: backdrop %ld of %u, %s's (shown on the next card change)", b + 1, (unsigned)SC_BACKDROPS, kBackdrops[b].name);
        uintptr_t g = (uintptr_t)GetModuleHandleA("game.dll");
        if (g) ScBackdrop(HF_API(mod), g);
    }
    down10 = now10;
}

void soa_showcase_init(const HfApi* hf, HfMod* mod)
{
    g_scMod = mod;
    char ini[MAX_PATH], v[64] = {0};
    snprintf(ini, sizeof ini, "%s\\soa-cosmetics.ini", hf->mod_folder(mod));
    FILE* f = fopen(ini, "r");
    char line[256];
    while (f && fgets(line, sizeof line, f))
        if (strncmp(line, "showcase_pose", 13) == 0 && strchr(line, '='))
        {
            const char* s = strchr(line, '=') + 1;
            while (*s == ' ') s++;
            snprintf(v, sizeof v, "%s", s);
            v[strcspn(v, "\r\n;")] = 0;
            for (size_t n = strlen(v); n && v[n - 1] == ' '; n--) v[n - 1] = 0;
        }
    if (f) fclose(f);
    char bd[64] = {0};
    f = fopen(ini, "r");
    while (f && fgets(line, sizeof line, f))
        if (strncmp(line, "showcase_backdrop", 17) == 0 && strchr(line, '='))
        {
            const char* s2 = strchr(line, '=') + 1;
            while (*s2 == ' ') s2++;
            snprintf(bd, sizeof bd, "%s", s2);
            bd[strcspn(bd, "\r\n;")] = 0;
            for (size_t n = strlen(bd); n && bd[n - 1] == ' '; n--) bd[n - 1] = 0;
        }
    if (f) fclose(f);
    for (unsigned i = 0; bd[0] && i < SC_BACKDROPS; i++)
        if (!_stricmp(bd, kBackdrops[i].name)) g_scBackdrop = (LONG)i;
    for (unsigned i = 0; v[0] && i < SC_POSES; i++)
        if (!_stricmp(v, kPoses[i].name)) g_scPose = (LONG)i;
    /* 2.27.4: by name through hf->hook_function (SDK 16): HellForge 0.4 has no mod warbonds and may not map the name;
     * then the showcase is simply left alone */
    if (hf->size <= offsetof(HfApi, hook_function) || !hf->hook_function || hf->hook_function(mod, "SpawnWarbondShowcase", (void*)ScDetour, (void**)&g_scNext, 0) != 0) { hf->log(mod, "showcase: no hook on its spawn: the pose stays HellForge's"); return; }
    soa_on_game_thread(hf, mod, ScTick, NULL);
    hf->log(mod, "showcase: backdrop %s (soa-cosmetics.ini showcase_backdrop; F10 steps through this build's %u)", kBackdrops[g_scBackdrop].name, (unsigned)SC_BACKDROPS);
    hf->log(mod, "showcase: pose %s (soa-cosmetics.ini showcase_pose; F9 steps through this build's %u)", g_scPose >= 0 ? kPoses[g_scPose].name : "from the warbond file", (unsigned)SC_POSES);
}
