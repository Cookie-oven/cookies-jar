/* P-3 Triumvir: our two sights, made to work on a sidearm.
 *
 * 1. The model. HellForge copies a stock sight for us, but the copy's settings go on naming the STOCK sight's model (it can only
 *    swap a model it finds under the stock sight's own name; first play 12-23: the stock red dot on our gun). So our own unit is
 *    written into the copy's settings (component 271: +0x78 the model, +0xA8 its projected mark, which both our sights
 *    do without: their dots are part of the model). The settings are found through our sight's own definition, and left alone
 *    if anything else shares them. The tables are made again when the game reloads: looked at every 2 s.
 * 2. The Customize button. The armory opens that screen only for a weapon with a mastery track that offers something, and no
 *    sidearm has one. Only for our gun, the lookup answers with a small track of our own: one level, offering our two sights,
 *    free. Nothing is a REWARD in it: the screen crashes on a reward it cannot match, but skips an offer. */
#ifndef RV_SIGHTS_H
#define RV_SIGHTS_H
#include <stdio.h>
#include <string.h>
#include "hellforge_mod.h"
#include "config.h"
#include "spent_rounds.h"
#define ST_BLOCKS 0x37C5B50u              /* attachment definitions: pointers to {rows, count}; 88-byte rows, item id +8, settings key +32 */
#define ST_BLOCK_COUNT 0x348DA98u
#define ST_MANAGER 0x346BF98u             /* ... +0xF12E98: the entity delta table's header */
#define ST_TABLE 0xF12E98u
#define ST_CUSTOMIZATION 271u
#define ST_PROGRESS 0x347CEF8u            /* the progression manager; +0x4D4: 24-byte rows, level +8 */
#define ST_TRACK 0x11F4F00u               /* (weapon item) -> its mastery track */
#define ST_TRACK_PIN "48 83 EC 28 E8 57 2C FF FF 8B D0 48 8B 05 D6 1A 13 02 44 8B 84 90 40 1B"
#define ST_BADGE 0x18CC870u               /* the caller that draws a weapon tile's level badge: no badge for us */
#define ST_BADGE_END 0x18CCB43u
#define ST_LEVEL 0x848u
typedef uint8_t* (*StTrack)(uint32_t weapon);
typedef struct StSight { uint32_t item; uint64_t unit; int done, said; } StSight;
static struct { HfMod* mod; const HfApi* hf; uintptr_t game; uint32_t gun; StSight sight[2]; StTrack track; float wait; int active, asked; } st;
static uint8_t stRoot[112], stLevel[ST_LEVEL], stOffers[2][48];

static uint32_t StChild(uint32_t item, uint32_t weapon) { uint32_t k = item * 0x5BD1E995u; k ^= k >> 24; return k * 0x5BD1E995u ^ weapon * 0x5BD1E995u; }
static int StRd(uintptr_t at, void* out, size_t n) { return at >= 0x10000 && SrRead(st.hf, at, out, n); }

/* The settings key of our sight's definition; 0: not there yet. *shared: how many other definitions use the same. */
static uint64_t StKey(uint32_t item, int* shared)
{
    uint32_t blocks = 0; uint64_t key = 0; *shared = 0;
    if (!StRd(st.game + ST_BLOCK_COUNT, &blocks, 4) || blocks < 9 || blocks > 64) return 0;
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t b = 0; b < blocks; b++)
        {
            uint64_t p = 0, h[2];
            if (!StRd(st.game + ST_BLOCKS + b * 8u, &p, 8) || !StRd((uintptr_t)p, h, 16) || h[1] > 4096) return 0;
            for (uint64_t i = 0; i < h[1]; i++)
            {
                uint8_t row[40]; uint32_t id; uint64_t k;
                if (!StRd((uintptr_t)(h[0] + i * 88), row, sizeof row)) return 0;
                memcpy(&id, row + 8, 4); memcpy(&k, row + 32, 8);
                if (pass == 0 && id == item) key = k; else if (pass == 1 && id != item && k == key) (*shared)++;
            }
            if (pass == 1 && key == 0) return 0;
        }
    return key;
}
/* Where one member of these settings has its data; 0: it has none. t = the table's five {place, count} pairs. */
static uintptr_t StMember(const uint64_t t[10], uint64_t key, uint32_t type, uint32_t off, uint32_t size)
{
    int64_t set = -1; uint32_t s[2];
    for (uint64_t i = 0; i < t[1]; i++) { uint8_t row[16]; uint64_t k; if (!StRd((uintptr_t)(t[0] + i * 16), row, 16)) return 0; memcpy(&k, row, 8); if (k == key) { uint32_t v; memcpy(&v, row + 8, 4); if (set >= 0) return 0; set = v; } }
    if (set < 0 || (uint64_t)set >= t[3] || !StRd((uintptr_t)(t[2] + (uint64_t)set * 8), s, 8) || s[0] == 0 || s[0] > 32 || (uint64_t)s[1] + s[0] > t[5]) return 0;
    for (uint32_t c = 0; c < s[0]; c++)
    {
        uint32_t comp[3]; if (!StRd((uintptr_t)(t[4] + (uint64_t)(s[1] + c) * 12), comp, 12)) return 0;
        if (comp[0] != type) continue;
        if (comp[2] == 0 || comp[2] > 128 || (uint64_t)comp[1] + comp[2] > t[7]) return 0;
        for (uint32_t k = 0; k < comp[2]; k++) { uint32_t m[3]; if (!StRd((uintptr_t)(t[6] + (uint64_t)(comp[1] + k) * 12), m, 12)) return 0; if (m[0] == off) return m[1] == size && (uint64_t)m[2] + size <= t[9] ? (uintptr_t)(t[8] + m[2]) : 0; }
    }
    return 0;
}
static void StModel(StSight* s, int nth)
{
    uint64_t manager = 0, header = 0, t[10], key, now = 0; float mark[2], none[2] = {0.0f, 0.0f}; int shared = 0;
    if (s->item == 0 || s->unit == 0 || !StRd(st.game + ST_MANAGER, &manager, 8) || !StRd((uintptr_t)manager + ST_TABLE, &header, 8) || !StRd((uintptr_t)header, t, sizeof t)) return;
    if (t[1] < 64 || t[1] > 65536 || t[3] > 65536 || t[5] > 65536 || t[7] > 1000000 || t[9] > 64u * 1024u * 1024u) return;
    if ((key = StKey(s->item, &shared)) == 0) return;
    uintptr_t unit = StMember(t, key, ST_CUSTOMIZATION, 0x78, 8), at = StMember(t, key, ST_CUSTOMIZATION, 0xA8, 8);
    if (shared || unit == 0 || !StRd(unit, &now, 8)) { if (!s->said++) st.hf->log(st.mod, "sight %d: settings %016llx %s: the stock model stays", nth, (unsigned long long)key, shared ? "are used by another attachment too" : "name no model"); return; }
    if (now != s->unit)
    {
        int ok = st.hf->write(unit, &s->unit, 8) == 0;
        if (s->said++ < 4) st.hf->log(st.mod, "sight %d: model %016llx -> %016llx in settings %016llx%s", nth, (unsigned long long)now, (unsigned long long)s->unit, (unsigned long long)key, ok ? "" : " (REFUSED)");
    }
    if (at != 0 && StRd(at, mark, 8) && (mark[0] != 0.0f || mark[1] != 0.0f)) { int ok = st.hf->write(at, none, 8) == 0; if (s->done++ < 4) st.hf->log(st.mod, "sight %d: its projected mark %.2f / %.2f -> none%s", nth, (double)mark[0], (double)mark[1], ok ? "" : " (REFUSED)"); }
}
static void StTick(float dt) { if (st.game == 0 || (st.wait -= dt) > 0.0f) return; st.wait = 2.0f; for (int i = 0; i < 2; i++) StModel(&st.sight[i], i + 1); }

static uint8_t* StTrackHook(uint32_t weapon)
{
    uintptr_t from = (uintptr_t)__builtin_return_address(0); uint8_t* r = st.track(weapon);
    if (r != NULL || weapon != st.gun || (from >= st.game + ST_BADGE && from < st.game + ST_BADGE_END)) return r;
    /* the screen reads the gun's level from the player's rows: the lowest started one, so that nothing here looks locked */
    uint64_t player = 0; uint32_t best = 0, low = 0xFFFFFFFFu;
    if (StRd(st.game + ST_PROGRESS, &player, 8)) for (uint32_t i = 0; i < 48; i++) { uint32_t level = 0; if (StRd((uintptr_t)player + 0x4D4u + i * 24u + 8u, &level, 4) && level >= 1 && level < low) { low = level; best = i; } }
    memcpy(stRoot + 4, &best, 4);
    if (!st.asked++) st.hf->log(st.mod, "customize: the armory asked for our gun's track (level row %u)", best);
    return stRoot;
}
/* Once the game's code is there. */
static void StInstall(HfMod* mod, uint32_t gun, uint32_t fin, uint32_t scope)
{
    const HfApi* hf = HF_API(mod); const char* why = NULL; uint32_t items[2] = {fin, scope}, one = 1, n = 0; uint64_t p;
    st.mod = mod; st.hf = hf; st.gun = gun; st.sight[0].item = fin; st.sight[1].item = scope;
    st.sight[0].unit = hf->resource_hash("cookie/heavy-revolver/fin"); st.sight[1].unit = hf->resource_hash("cookie/heavy-revolver/scope");
    if (hf->build_id == NULL || strcmp(hf->build_id(), SR_BUILD) != 0 || (st.game = hf->module_base("game.dll", NULL)) == 0) { st.game = 0; hf->log(mod, "sights: another game build, left as HellForge makes them"); return; }
    if (fin == 0 || scope == 0) why = "our sights were not added";
    else if (!hf->code_matches(st.game + ST_TRACK, ST_TRACK_PIN)) why = "the lookup is not the known one";
    else
    {
        for (int i = 0; i < 2; i++) if (items[i] != 0) { uint32_t child = StChild(items[i], gun); memcpy(stOffers[n++], &child, 4); }
        memcpy(stLevel, &one, 4); memcpy(stLevel + 8, &one, 4); p = (uint64_t)(uintptr_t)stOffers; memcpy(stLevel + 0x838, &p, 8); memcpy(stLevel + 0x840, &n, 4);
        uint32_t id = 0x50335452u; memcpy(stRoot, &id, 4); p = (uint64_t)(uintptr_t)stLevel; memcpy(stRoot + 96, &p, 8); memcpy(stRoot + 104, &one, 4);
        if (hf->hook(mod, st.game + ST_TRACK, (void*)StTrackHook, (void**)&st.track) != 0) why = "the hook was refused";
    }
    st.active = why == NULL; hf->log(mod, why ? "customize: no screen for this gun (%s); the Fin sight stays on" : "customize: our gun's own track, %s", why ? why : "two sights");
}
#endif
