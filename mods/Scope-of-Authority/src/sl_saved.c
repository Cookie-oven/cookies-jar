/* R-40 Sightliner: a grip saved on it is replaced by No Underbarrel (2.19.11).
 *
 * Up to 2.17 the armory offered the Sightliner the R-63CS's grips. 2.18.0 took them out of its list, but a grip a player
 * had already equipped stayed saved on the weapon. The Sightliner's model has no underbarrel mount, so the grip hangs
 * from the gun's root and the Helldiver's left hand reaches for it: the arm sticks out to the side instead of holding
 * the gun. Picking No Underbarrel in the armory fixes it; this does it for the player.
 *
 * Where it is saved: HellForge's local backend keeps the player's weapon customizations in
 * <install>\profiles\<profile>\profile.json, "customization": {"items": [{"mixId32": <weapon>, "modes": [...],
 * "activeIndex": n, "customizations": [{"index": 0-2, "slots": [8 attachment ids]}]}]} (HellForge's ProfileStore.cs).
 * The backend reads that file when the session starts and serves it to the game, and it writes the whole profile back
 * after each customization the player changes. So the file is checked at the start and again whenever it changes during
 * the session: any grip in the Sightliner's saved templates becomes No Underbarrel, written whole (a temporary file
 * moved over it). The game already has the session's copy, so the change shows from the next game start. The file is
 * read as text and only those numbers are changed; anything unexpected leaves it as it is. A copy of the profile from
 * before the first change is kept beside it (profile.json.soa-backup). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */

int soa_install_root(const HfApi* hf, HfMod* mod, char* out, size_t size);

#define SL_MIX "1106435828"            /* 0x41F2DEF4: the Sightliner's loadout id */
#define NO_UNDERBARREL 2898351644u     /* 0xACC1561C */
#define SNIPER_SCOPE 0x67E0A480u       /* its default optic */
#define DRAKE_BRAKE 0x2CD6454Du        /* its default muzzle */
static const uint32_t kGrips[] = {0xBF35EFF8u, 0x000586ADu, 0xCD20C750u, 0xAEE1B645u, 0xD9A3531Eu};
/* 2.20.0: the R-63CS's attachments the live Sightliner has not: its reflex and holographic sights become the 10x, its
 * muzzles the Drake brake */
static const uint32_t kOptics[] = {0xB7303DA1u, 0x4672A011u, 0xE790FA4Fu};
static const uint32_t kMuzzles[] = {0x8D4A9C4Cu, 0x13423C56u, 0x0483A2EAu, 0x99588B02u};
int sl_mags_drake(void);
uint32_t sightliner_muzzle(void);

static const HfApi* g_hf;
static HfMod* g_mod;
static char g_path[MAX_PATH * 2];
static FILETIME g_seen;

/* what a saved attachment becomes (0: kept) */
static uint32_t Replacement(unsigned long v)
{
    for (unsigned i = 0; i < sizeof kGrips / sizeof kGrips[0]; i++) if (v == kGrips[i]) return NO_UNDERBARREL;
    for (unsigned i = 0; i < sizeof kOptics / sizeof kOptics[0]; i++) if (v == kOptics[i]) return SNIPER_SCOPE;
    /* 2.22.1: its own muzzle when HellForge added it (sightliner_muzzle), the Drake brake (which it replaces) included */
    uint32_t muzzle = sightliner_muzzle() ? sightliner_muzzle() : DRAKE_BRAKE;
    for (unsigned i = 0; i < sizeof kMuzzles / sizeof kMuzzles[0]; i++) if (v == kMuzzles[i]) return muzzle;
    if (v == DRAKE_BRAKE && muzzle != DRAKE_BRAKE) return muzzle;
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

/* The Sightliner's item in the customization section: [*from, *to) its object's text, or 0. */
static int SightlinerItem(char* text, char** from, char** to)
{
    char* section = strstr(text, "\"customization\"");
    if (!section) return 0;
    for (char* p = section; (p = strstr(p, "\"mixId32\"")) != NULL; p += 9)
    {
        char* v = p + 9;
        while (*v == ' ' || *v == ':' || *v == '\t' || *v == '\r' || *v == '\n') v++;
        if (strncmp(v, SL_MIX, sizeof SL_MIX - 1) || (v[sizeof SL_MIX - 1] >= '0' && v[sizeof SL_MIX - 1] <= '9')) continue;
        /* its object: back to its '{', forward to the next item's "mixId32" or the end of the items array */
        char* start = p;
        while (start > section && *start != '{') start--;
        char* next = strstr(v, "\"mixId32\"");
        char* end = next ? next : text + strlen(text);
        *from = start, *to = end;
        return 1;
    }
    return 0;
}

/* Replaces each grip id in the item's "slots" arrays (same width or wider: the text is rebuilt). Returns the number
 * replaced, with *out the new text (malloc'd), or 0. */
static int Fix(const char* text, char* from, char* to, char** out, char* what, size_t whatSize)
{
    size_t len = strlen(text), cap = len + 256;
    char* buf = (char*)malloc(cap);
    if (!buf) return 0;
    size_t o = 0;
    int changed = 0;
    what[0] = 0;
    const char* p = text;
    char* slots = from;
    while ((slots = strstr(slots, "\"slots\"")) != NULL && slots < to)
    {
        char* open = strchr(slots, '[');
        char* close = open ? strchr(open, ']') : NULL;
        if (!open || !close || close > to) break;
        for (char* q = open + 1; q < close; )
        {
            while (q < close && (*q == ' ' || *q == ',' || *q == '\r' || *q == '\n' || *q == '\t')) q++;
            if (q >= close) break;
            char* e;
            unsigned long v = strtoul(q, &e, 10);
            if (e == q || e > close) { free(buf); return 0; }   /* not a plain number: leave the file alone */
            uint32_t with = Replacement(v);
            if (with)
            {
                size_t n = (size_t)(q - p);
                if (o + n + 16 >= cap) { free(buf); return 0; }
                memcpy(buf + o, p, n), o += n;
                o += (size_t)snprintf(buf + o, cap - o, "%u", with);
                p = e;
                size_t at = strlen(what);
                if (at + 12 < whatSize) snprintf(what + at, whatSize - at, "%s%08lx", at ? " " : "", v);
                changed++;
            }
            q = e;
        }
        slots = close;
    }
    if (!changed) { free(buf); return 0; }
    size_t rest = len - (size_t)(p - text);
    if (o + rest + 1 > cap) { free(buf); return 0; }
    memcpy(buf + o, p, rest), o += rest;
    buf[o] = 0;
    *out = buf;
    return changed;
}

static int Write(const char* path, const char* text)
{
    char tmp[MAX_PATH * 2 + 16];
    snprintf(tmp, sizeof tmp, "%s.soa-tmp", path);
    FILE* f = fopen(tmp, "wb");
    if (!f) return 0;
    size_t n = strlen(text);
    int ok = fwrite(text, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    if (ok) ok = MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileA(tmp);
    return ok;
}

static void Check(const char* when)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(g_path, GetFileExInfoStandard, &a)) return;
    if (!CompareFileTime(&a.ftLastWriteTime, &g_seen)) return;
    g_seen = a.ftLastWriteTime;
    size_t n = 0;
    char* text = ReadAll(g_path, &n);
    if (!text) return;
    char *from, *to, *fixed = NULL, what[96];
    int changed = SightlinerItem(text, &from, &to) ? Fix(text, from, to, &fixed, what, sizeof what) : 0;
    if (changed)
    {
        char backup[MAX_PATH * 2 + 16];
        snprintf(backup, sizeof backup, "%s.soa-backup", g_path);
        CopyFileA(g_path, backup, TRUE);   /* the first one only */
        if (Write(g_path, fixed))
        {
            g_hf->log(g_mod, "R-40 saved attachments (%s): %d attachment(s) (%s) the live Sightliner has not replaced by its own (No "
                "Underbarrel, the 10x, the Drake brake) in %s; it shows from the next game start", when, changed, what, g_path);
            if (GetFileAttributesExA(g_path, GetFileExInfoStandard, &a)) g_seen = a.ftLastWriteTime;
        }
        else g_hf->log(g_mod, "R-40 saved attachments (%s): an attachment the live Sightliner has not (%s) is saved on it, but %s could "
            "not be written (error %lu): pick another in its armory", when, what, g_path, (unsigned long)GetLastError());
    }
    free(fixed);
    free(text);
}

static DWORD WINAPI Watch(LPVOID unused)
{
    (void)unused;
    for (;;)
    {
        Sleep(5000);
        Check("during the session");
    }
    return 0;
}

const char* soa_session_profile(char* profile, size_t size, const char* root);
void sl_saved_init(const HfApi* hf, HfMod* mod)
{
    g_hf = hf, g_mod = mod;
    char root[MAX_PATH], profile[128] = "default", path[MAX_PATH * 2];
    if (!soa_install_root(hf, mod, root, sizeof root)) return;
    (void)path;
    /* 2.21.0: the session's profile (soa_owner.c), not only the launcher's selected one */
    soa_session_profile(profile, sizeof profile, root);
    snprintf(g_path, sizeof g_path, "%s\\profiles\\%s\\profile.json", root, profile);
    if (GetFileAttributesA(g_path) == INVALID_FILE_ATTRIBUTES) { hf->log(mod, "R-40 saved attachments: no %s", g_path); return; }
    Check("at the start");
    HANDLE t = CreateThread(NULL, 0, Watch, NULL, 0, NULL);
    if (t) CloseHandle(t);
}
