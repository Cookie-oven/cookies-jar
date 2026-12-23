/* Ownership (2.15.0): Scope of Authority's content is Arrowhead's premium content (the Scope of Authority warbond, the
 * SS-500 Pale Prosecutor Superstore set), so, as HellForge requires of a mod that ports premium content
 * (docs/modding/concepts.md, "Premium content"), a player gets it only when their own account holds it. HellForge's
 * manifest "premium" list cannot name these: they are newer than the build its data describes, and an item no game data
 * names is never owned. So the mod reads the account the player synced (Profile > Account sync) itself: the selected
 * profile's account-snapshot\<profile>\real-inventory.json (with its seal.json: no sync, nothing owned), and looks for
 * the content's items, by the newer game's ids (its loadout table, filediver 01.007.200, and its armour kits).
 *
 * Owning the warbond: any of its items in the account (the weapons and stratagems it unlocks, the Caltrops, its armour,
 * helmets and capes), or (2.27.19) the warbond's own purchase token, so buying it is enough once the account is synced.
 * The Pale Prosecutor: its armour, helmet or cape.
 *
 * What is locked is the player's own: their armory, inventory and loadout. The content itself stays registered on
 * every machine (stratagem types, projectiles, kits travel as ids), so a friend without it still plays with an owner,
 * sees their Apex and armour, and the mod sync's modlists match. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */

static const uint32_t kWarbond[] = {
    3800614722u,   /* R-40 Sightliner */
    3286567865u,   /* P-44 Mist */
    3806884545u,   /* G-11 Caltrops */
    3082503125u,   /* AMW-20 Apex */
    780093772u,    /* AMW-20 Apex backpack */
    4146034362u,   /* LAS-44 Nova */
    0x983C1AC3u, 0xA0350465u,   /* SS-33 Mimetic Marshal armour, helmet */
    0xA2441063u, 0x8F8192C1u,   /* SS-15 Focal Point armour, helmet */
    0x8773C781u, 0x1FC606C4u,   /* Mimetic Mesh, Boundary Banner capes */
    /* 2.27.18: what the account's inventory holds for these (the live item list's mixId; its itemId is the id above):
     * a player who bought only the armour read as not owning the warbond */
    620783172u, 493744254u,     /* SS-33 Mimetic Marshal armour, helmet */
    1029144668u, 3620158227u,   /* SS-15 Focal Point armour, helmet */
    1160644752u,                /* AMW-20 Apex */
    2938888268u,                /* LAS-44 Nova */
    /* 2.27.19: the warbond's own purchase tokens (the live SeasonPass 2512818458, pages 0/120/145: premiumTokenMixIds),
     * so buying it is enough, nothing needs claiming: 1000 Super Credits, or a voucher (one of item 1872198711) */
    1976285819u, 711417215u,
};
/* SS-500 Pale Prosecutor: its armour and helmet kits, the Arctic Decree cape, and (2.19.9) the two items an account gets
 * with the armour and helmet (209171707, 351568294: the account's inventory holds these, not the kit ids; they came in
 * with the cape when the set was bought). Owning only the armour or helmet was read as not owning the set. */
static const uint32_t kPale[] = {0x0B2045C7u, 0x7462879Au, 0x6BCFE4D1u, 0x0C77B4FBu, 0x14F481A6u};

static int g_done, g_warbond, g_pale;
static char g_why[640];

static int Has(const uint32_t* owned, size_t n, uint32_t id)
{
    for (size_t i = 0; i < n; i++) if (owned[i] == id) return 1;
    return 0;
}

static char* ReadAll(const char* path, size_t* size)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* text = n > 0 && n < (64l << 20) ? (char*)malloc((size_t)n + 1) : NULL;
    if (text) { *size = fread(text, 1, (size_t)n, f); text[*size] = 0; }
    fclose(f);
    return text;
}

/* HellForge's install folder from the mod's folder (2.16.1): the parent of the nearest folder named "mods" above it. A zip
 * HellForge unpacked is <install>\mods\.unpacked\<mod>, a folder the player extracted <install>\mods\<mod> (2.16.0 and
 * before took three levels up for every case, so an extracted mod looked for the account sync in the user's folder and
 * locked everything). Else the nearest folder above that holds launcher-settings.json. 0 when neither is found. */
int soa_install_root(const HfApi* hf, HfMod* mod, char* out, size_t size)
{
    char at[MAX_PATH], probe[MAX_PATH];
    snprintf(at, sizeof at, "%s", hf->mod_folder(mod));
    for (size_t n = strlen(at); n && (at[n - 1] == '\\' || at[n - 1] == '/'); n--) at[n - 1] = 0;
    for (char* c = at; *c; c++) if (*c == '/') *c = '\\';
    char walk[MAX_PATH];
    snprintf(walk, sizeof walk, "%s", at);
    for (int up = 0; up < 8; up++)
    {
        char* s = strrchr(walk, '\\');
        if (!s) break;
        if (!_stricmp(s + 1, "mods")) { *s = 0; snprintf(out, size, "%s", walk); return 1; }
        *s = 0;
    }
    snprintf(walk, sizeof walk, "%s", at);
    for (int up = 0; up < 8; up++)
    {
        char* s = strrchr(walk, '\\');
        if (!s) break;
        *s = 0;
        snprintf(probe, sizeof probe, "%s\\launcher-settings.json", walk);
        if (GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES) { snprintf(out, size, "%s", walk); return 1; }
    }
    return 0;
}

/* 2.21.0: the session's profile. HellForge names it in HELLFORGE_CLOUD_DIR (...\profiles\<profile>\cloud), the folder
 * it gives the game for that profile's cloud saves, which a sandboxed session has too. launcher-settings.json's
 * "selectedProfile" is what the launcher shows selected, which a session started with another profile (the CLI, a
 * sandbox without the installation's files) does not follow; up to 2.20.0 only that was read, else "default". */
const char* soa_session_profile(char* profile, size_t size, const char* root)
{
    char env[1024];
    DWORD got = GetEnvironmentVariableA("HELLFORGE_CLOUD_DIR", env, sizeof env);
    if (got > 0 && got < sizeof env)
    {
        for (char* c = env; *c; c++) if (*c == '/') *c = '\\';
        size_t n = strlen(env);
        while (n && env[n - 1] == '\\') env[--n] = 0;
        char* leaf = strrchr(env, '\\');
        if (leaf && !_stricmp(leaf + 1, "cloud"))
        {
            *leaf = 0;
            char* name = strrchr(env, '\\');
            if (name)
            {
                *name = 0;
                char* parent = strrchr(env, '\\');
                if (parent && !_stricmp(parent + 1, "profiles") && name[1] && !strpbrk(name + 1, "/.:"))
                {
                    snprintf(profile, size, "%s", name + 1);
                    return "the session's";
                }
            }
        }
    }
    char path[MAX_PATH];
    size_t n = 0;
    snprintf(path, sizeof path, "%s\\launcher-settings.json", root);
    char* settings = ReadAll(path, &n);
    if (settings)
    {
        char* p = strstr(settings, "\"selectedProfile\"");
        if (p && (p = strchr(p + 17, '"')))
        {
            p++;
            size_t k = 0;
            for (; *p && *p != '"' && k + 1 < size; p++) if (*p != '\\' && *p != '/' && *p != '.') profile[k++] = *p;
            profile[k] = 0;
        }
        free(settings);
        if (profile[0]) return "the launcher's selected";
    }
    snprintf(profile, size, "default");
    return "the default";
}

/* The seal as HellForge 0.5 writes it (SnapshotSeal.cs). Windows: "version" 2, signed by this PC's snapshot signer.
 * Linux (native, or HellForge's backend under Wine/Proton): "version" 1, 0.4's HMAC under a key wrapped with the machine
 * id, because Wine's CNG cannot import the signer's key (HellForge #500); HellForge reads only that seal on a Linux host.
 * Up to 2.27.13 this mod took only version 2 on SDK 17+, so every Linux player was locked whatever they synced. 2.27.14
 * takes the seal this host writes (1 under Wine, 2 on Windows) and, like HellForge, gives it no age limit (2.21.0's 14
 * days locked anyone who had not synced lately); the age is only noted in the log. The signatures need HellForge's own
 * keys and are not checked here. An older HellForge (SDK below 17) writes version 1 seals everywhere, taken as before.
 * 0 good, else why not in why. */
static char g_sealNote[96];

/* A Linux host: this game runs under Wine (Proton), whose ntdll exports wine_get_version (as HellForge's MachineData). */
static int UnderWine(void)
{
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    return ntdll != NULL && GetProcAddress(ntdll, "wine_get_version") != NULL;
}

static int SealProblem(const HfApi* hf, const char* path, char* why, size_t size)
{
    size_t n = 0;
    char* text = ReadAll(path, &n);
    if (!text) { snprintf(why, size, "its seal.json could not be read"); return 1; }
    long version = 1;
    char* v = strstr(text, "\"version\"");
    if (v) { v += 9; while (*v == ' ' || *v == ':') v++; version = strtol(v, NULL, 10); }
    char* c = strstr(text, "\"capturedUtc\"");
    SYSTEMTIME at = {0};
    int parsed = 0;
    if (c && (c = strchr(c + 13, '"')))
    {
        int y, mo, d, h, mi, sec;
        if (sscanf(c + 1, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &sec) == 6)
        {
            at.wYear = (WORD)y; at.wMonth = (WORD)mo; at.wDay = (WORD)d; at.wHour = (WORD)h; at.wMinute = (WORD)mi; at.wSecond = (WORD)sec;
            parsed = 1;
        }
    }
    free(text);
    int onLinux = UnderWine();
    snprintf(g_sealNote, sizeof g_sealNote, "seal version %ld, %s host", version, onLinux ? "Linux" : "Windows");
    FILETIME then, now;
    if (parsed && SystemTimeToFileTime(&at, &then))
    {
        GetSystemTimeAsFileTime(&now);
        ULARGE_INTEGER a = {{then.dwLowDateTime, then.dwHighDateTime}}, b = {{now.dwLowDateTime, now.dwHighDateTime}};
        double days = b.QuadPart > a.QuadPart ? (double)(b.QuadPart - a.QuadPart) / 864000000000.0 : 0.0;
        size_t used = strlen(g_sealNote);
        snprintf(g_sealNote + used, sizeof g_sealNote - used, ", synced %.0f day(s) ago", days);
    }
    if (hf->version < 17) return 0;
    int wanted = onLinux ? 1 : 2;
    if (version == wanted) return 0;
    if (onLinux && version == 2)
        snprintf(why, size, "it holds a 0.5 test build's signed Linux seal (version 2): sync once more (Profile > Sync Inventory)");
    else if (!onLinux && version < 2)
        snprintf(why, size, "it was synced with an older HellForge or on Linux (seal version %ld): sync again on this PC (Profile > Sync Inventory)", version);
    else
        snprintf(why, size, "its seal version %ld is not one this HellForge writes: sync again (Profile > Sync Inventory)", version);
    return 1;
}

static void Check(const HfApi* hf, HfMod* mod)
{
    char root[MAX_PATH], path[MAX_PATH], profile[128] = "";
    if (!soa_install_root(hf, mod, root, sizeof root))
    {
        snprintf(g_why, sizeof g_why, "HellForge's folder was not found above the mod's folder (%s)", hf->mod_folder(mod));
        return;
    }
    size_t n = 0;
    const char* from = soa_session_profile(profile, sizeof profile, root);
    /* 2.21.0: HellForge's Linux sandbox gives the game only the session's own files, the game's and the active mods'
     * (docs/linux-isolation.md): no account-snapshot folder at all. Then ownership cannot be read from inside the game,
     * which up to 2.20.0 was reported as "no synced account" even for a player who had synced. */
    snprintf(path, sizeof path, "%s\\account-snapshot", root);
    char sandbox[8];
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES &&
        GetEnvironmentVariableA("HELLFORGE_SANDBOX_STATS", sandbox, sizeof sandbox) > 0)
    {
        snprintf(g_why, sizeof g_why, "this session runs in HellForge's sandbox, which hides the account sync from mods: "
            "turn off Settings > Sandbox in the launcher to use this content (profile \"%s\")", profile);
        return;
    }
    snprintf(path, sizeof path, "%s\\account-snapshot\\%s\\seal.json", root, profile);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
    {
        snprintf(g_why, sizeof g_why, "%s profile \"%s\" has no synced account in %s (Profile > Sync Inventory)", from, profile, root);
        return;
    }
    char problem[256];
    if (SealProblem(hf, path, problem, sizeof problem))
    {
        snprintf(g_why, sizeof g_why, "%s profile \"%s\": %s", from, profile, problem);
        return;
    }
    snprintf(path, sizeof path, "%s\\account-snapshot\\%s\\real-inventory.json", root, profile);
    char* text = ReadAll(path, &n);
    if (!text) { snprintf(g_why, sizeof g_why, "profile \"%s\": its synced inventory could not be read", profile); return; }
    /* "items":[{"mixId":N,"amount":A,...},...]: the ids held (amount above 0) */
    size_t cap = 4096, count = 0;
    uint32_t* owned = (uint32_t*)malloc(cap * sizeof *owned);
    char* items = strstr(text, "\"items\"");
    char* end = items ? strchr(items, ']') : NULL;
    for (char* p = items; owned && p && p < end && (p = strstr(p, "\"mixId\"")) && p < end; )
    {
        p += 7;
        while (*p == ' ' || *p == ':') p++;
        uint32_t id = (uint32_t)strtoul(p, &p, 10);
        char* a = strstr(p, "\"amount\"");
        char* next = strstr(p, "\"mixId\"");
        long amount = 1;
        if (a && (!next || a < next)) { a += 8; while (*a == ' ' || *a == ':') a++; amount = strtol(a, NULL, 10); }
        if (amount > 0 && count < cap) owned[count++] = id;
    }
    for (size_t i = 0; owned && i < sizeof kWarbond / sizeof kWarbond[0]; i++)
        if (Has(owned, count, kWarbond[i])) { g_warbond = 1; break; }
    for (size_t i = 0; owned && i < sizeof kPale / sizeof kPale[0]; i++)
        if (Has(owned, count, kPale[i])) { g_pale = 1; break; }
    snprintf(g_why, sizeof g_why, "%s profile \"%s\", %u items synced (%s; %s)", from, profile, (unsigned)count, root, g_sealNote);
    free(owned);
    free(text);
}

void soa_owner_init(const HfApi* hf, HfMod* mod)
{
    if (g_done) return;
    g_done = 1;
    Check(hf, mod);
    hf->log(mod, "SoA ownership (%s): Scope of Authority warbond %s, SS-500 Pale Prosecutor %s", g_why,
        g_warbond ? "owned" : "NOT owned: its weapons, stratagems, Caltrops, armour, capes, title, cards and emote are locked",
        g_pale ? "owned" : "NOT owned: its armour, helmet and cape are locked");
}

int soa_owns_warbond(void) { return g_warbond; }
int soa_owns_pale(void) { return g_pale; }
