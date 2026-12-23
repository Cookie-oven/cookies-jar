/* Scope of Authority's page in the Universal Mod Menu (ESC > OPTIONS > MODS), registered through UMM's own cross-DLL
 * ABI (umm_api.h: the Mod Options Menu's register_option / get / on_change, as the megapack's addons call them), or
 * (2.19.6) without UMM in CowboyBingus' Vanilla Plus Megapack's own Mod Options Menu (its C API, vpm_mom_api). Four
 * choices, each changing only the mod's own weapons:
 *   Apex knockdown    a small blast at the shooter on each Apex shot, its damage cancelled (apex_kd.c), off by default.
 *   (Apex round size: removed in 2.24.1; the round is always the live game's 20 mm, set by amw20_apex.c. A saved
 *    soa_apex_round is no longer read.)
 *   Nova charge       its charge rate (WeaponHeat charge_gain_per_second, named in its definition): the newer
 *                     build's 63 a second (about 1.6 s to fire) or instant.
 *   Camouflage        each armour set's camouflage (cos.c): auto (the mission planet's) or fixed standard, desert,
 *                     forest or arctic; auto leaves soa-cosmetics.ini's choice until it is changed here.
 *   Sightliner        its damage row: the newer build's 350 / 205, or 455 / 267, just enough to destroy a Hulk's eye
 *                     (250 health, 25% durable, heavy armour: AP 4 deals 65%) in one hit.
 * The menu saves the choices (its own file); soa-menu.ini keeps a copy, used without the menu. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <windows.h>
#include "hellforge_mod.h"
#include "soa_u8.h"   /* 2.24.2: UTF-8 paths (HellForge's folders) */
int soa_on_game_thread(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user);
#include "umm_api.h"

uint64_t nova_entity(void);
uint32_t apex_round(void);
uint32_t sightliner_damage(void);
int apex_kd_apply(int on);
void cos_set_camo(int marshal, int focal, int pale);

#define MOD_NAME "Scope of Authority"
static HfMod* g_mod;

enum { R_KNOCK, R_CHARGE, R_HULK, R_CAMO_MARSHAL, R_CAMO_FOCAL, R_CAMO_PALE };
static const char* const kOnOff[] = {"Off", "On"};
static const char* const kCharge[] = {"Vanilla", "Instant"};
static const char* const kCamo[] = {"Auto (the planet's)", "Standard", "Desert", "Forest", "Arctic"};
static const int kCamoSet[] = {-1, 0, 2, 1, 3};   /* cos.c: 0 default, 1 forest, 2 desert, 3 arctic */
static const char* const kHulk[] = {"Vanilla (350 / 205)", "One-shot Hulk eye (455 / 267)"};
typedef struct Row { const char* id; const char* label; const char* const* choices; int count; int value; } Row;
static Row kRows[] = {
    {"soa_apex_knockdown", "AMW-20 Apex: knockdown when fired standing", kOnOff, 2, 0},
    {"soa_nova_charge", "LAS-44 Nova: charge-up time", kCharge, 2, 0},
    {"soa_sight_hulk", "R-40 Sightliner: damage", kHulk, 2, 0},
    {"soa_camo_marshal", "SS-33 Mimetic Marshal: camouflage", kCamo, 5, 0},
    {"soa_camo_focal", "SS-15 Focal Point: camouflage", kCamo, 5, 0},
    {"soa_camo_pale", "SS-500 Pale Prosecutor: camouflage", kCamo, 5, 0},
};
#define NROWS (sizeof kRows / sizeof kRows[0])
/* With the HellForge editor enabled, the Sightliner's damage and the Nova's charge are left to it (their pages edit the
 * same fields): those rows are not on the MODS page and their saved choices are not applied. */
static int g_editor;
static int Skipped(unsigned i) { return g_editor && (i == R_CHARGE || i == R_HULK); }

static void Apply(int i)
{
    const HfApi* hf = HF_API(g_mod);
    Row* r = &kRows[i];
    if (Skipped((unsigned)i)) return;
    switch (i)
    {
    case R_KNOCK:
        if (!apex_kd_apply(r->value)) return;
        break;
    case R_CHARGE:
    {
        HfRef e = nova_entity();
        HfField f = HF_FIELD(WeaponHeat, charge_gain_per_second);
        HfValue v = HF_F32(10000.0f);
        if (!e) return;
        if (!(r->value ? hf->set_live(g_mod, e, &f, &v, 0) : hf->set_live(g_mod, e, &f, NULL, 0)) && r->value)
            hf->log(g_mod, "SoA menu: Nova charge: HellForge refused the change (%s)", hf->last_log ? hf->last_log(g_mod) : "");
        break;
    }
    case R_CAMO_MARSHAL:
        cos_set_camo(kCamoSet[r->value], -2, -2);
        break;
    case R_CAMO_FOCAL:
        cos_set_camo(-2, kCamoSet[r->value], -2);
        break;
    case R_CAMO_PALE:
        cos_set_camo(-2, -2, kCamoSet[r->value]);
        break;
    case R_HULK:
    {
        HfRef d = sightliner_damage();
        HfField fs = HF_FIELD(DamageInfo, standard_damage), fd = HF_FIELD(DamageInfo, durable_damage);
        HfValue vs = HF_I32(455), vd = HF_I32(267);
        if (!d) return;
        int ok = r->value ? hf->set_live(g_mod, d, &fs, &vs, 0) && hf->set_live(g_mod, d, &fd, &vd, 0)
                          : (hf->set_live(g_mod, d, &fs, NULL, 0), hf->set_live(g_mod, d, &fd, NULL, 0), 1);
        if (!ok) hf->log(g_mod, "SoA menu: Sightliner damage: HellForge refused the change (%s)", hf->last_log ? hf->last_log(g_mod) : "");
        break;
    }
    }
    hf->log(g_mod, "SoA menu: %s = %s", r->id, r->choices[r->value]);
}

/* ---- soa-menu.ini (a copy of the values: used when the menu is not installed) ---------------------------------- */
static void IniPath(char* out, size_t n) { snprintf(out, n, "%s\\soa-menu.ini", HF_API(g_mod)->mod_folder(g_mod)); }
static int Valid(const Row* r, double v) { return v >= 0 && v < r->count && v == (double)(int)v; }
static void Load(void)
{
    char path[MAX_PATH], line[160];
    IniPath(path, sizeof path);
    FILE* f = fopen(path, "r");
    while (f && fgets(line, sizeof line, f))
    {
        char* eq = strchr(line, '=');
        if (!eq || line[0] == ';' || line[0] == '#') continue;
        *eq = 0;
        char* key = line;
        while (*key == ' ') key++;
        for (char* e = eq - 1; e >= key && (*e == ' ' || *e == '\t'); e--) *e = 0;
        double v = strtod(eq + 1, NULL);
        for (unsigned i = 0; i < NROWS; i++)
            if (!strcmp(kRows[i].id, key) && Valid(&kRows[i], v)) kRows[i].value = (int)v;
    }
    if (f) fclose(f);
}
static void Save(void)
{
    char path[MAX_PATH];
    IniPath(path, sizeof path);
    FILE* f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "; Scope of Authority options (a copy of the Universal Mod Menu's MODS page; used without the menu).\n"
               "; soa_apex_knockdown 0 off, 1 on; soa_nova_charge 0 vanilla, 1 instant;\n"
               "; soa_sight_hulk 0 vanilla, 1 one-shot Hulk eye; soa_camo_marshal / _focal / _pale 0 auto, 1 standard, 2 desert, 3 forest, 4 arctic.\n");
    for (unsigned i = 0; i < NROWS; i++) fprintf(f, "%s = %d\n", kRows[i].id, kRows[i].value);
    fclose(f);
}

/* ---- the menu (umm_api.h) -------------------------------------------------------------------------------------- */
typedef struct Arena { umm_arena a; void* blocks[4096]; int n; } Arena;
static void* ArenaAlloc(umm_arena* self, size_t bytes)
{
    Arena* A = (Arena*)self->impl;
    if (A->n >= (int)(sizeof A->blocks / sizeof A->blocks[0])) return NULL;
    void* p = _aligned_malloc(bytes ? bytes : 1, 16);
    if (!p) return NULL;
    memset(p, 0, bytes ? bytes : 1);
    A->blocks[A->n++] = p;
    return p;
}
static void ArenaInit(Arena* A) { A->a.alloc = ArenaAlloc; A->a.impl = A; A->n = 0; }
static void ArenaFree(Arena* A) { for (int i = 0; i < A->n; i++) _aligned_free(A->blocks[i]); A->n = 0; }

static umm_value Str(const char* s) { umm_value v = {UMM_STR, (uint32_t)strlen(s), {0}}; v.u.s = s; return v; }
static umm_value Num(double n) { umm_value v = {UMM_NUM, 0, {0}}; v.u.n = n; return v; }
static const umm_value* Field(const umm_value* tab, const char* key)
{
    if (!tab || tab->type != UMM_TAB || !tab->u.t) return NULL;
    for (uint32_t i = 0; i < tab->u.t->count; i++)
    {
        const umm_pair* p = &tab->u.t->pairs[i];
        if (p->key.type == UMM_STR && !strcmp(p->key.u.s, key)) return &p->value;
    }
    return NULL;
}

/* on_change: callback(value, id), owned here */
static const char g_owner = 0;
static void CbRetain(umm_callback* self) { self->refs++; }
static void CbRelease(umm_callback* self) { if (self->refs) self->refs--; }
static int g_ready;
static int CbCall(umm_callback* self, int argc, umm_value* argv, umm_arena* out, umm_value* rets, int maxrets, uint32_t flags)
{
    (void)out; (void)rets; (void)maxrets; (void)flags;
    unsigned i = (unsigned)self->user;
    if (i >= NROWS || argc < 1) return 0;
    Row* r = &kRows[i];
    double v = argv[0].type == UMM_NUM ? argv[0].u.n - 1 : r->value;   /* a choice's 1-based index */
    if (!Valid(r, v)) return 0;
    r->value = (int)v;
    Save();
    if (g_ready) Apply((int)i);
    return 0;
}
static umm_callback g_cb[NROWS];

static int Call(const umm_value* fn, int argc, umm_value* argv, Arena* out, umm_value* rets, int maxrets)
{
    if (!fn || fn->type != UMM_FN || !fn->u.fn) return -2;
    return fn->u.fn->call(fn->u.fn, argc, argv, &out->a, rets, maxrets, 0);
}

static int g_registered;
static int Register(const umm_api* api)
{
    const HfApi* hf = HF_API(g_mod);
    static Arena snap, out;
    ArenaInit(&snap);
    umm_value mom;
    uint64_t instance = 0;
    if (!api->snapshot("ModOptionsMenu", &snap.a, &mom, &instance)) { ArenaFree(&snap); return 0; }
    const umm_value* menu = Field(&mom, "api");   /* ModOptionsMenu.api (a table), or the api itself (api = 1, its version) */
    if (!menu || menu->type != UMM_TAB) menu = &mom;
    const umm_value *reg = Field(menu, "register_option"), *get = Field(menu, "get"), *onChange = Field(menu, "on_change");
    if (!reg || !get || !onChange)
    {   /* published before its api is set up (its chunk runs later): try again */
        static int logged;
        if (!logged++ || logged == 30)
        {
            char keys[512] = "";
            size_t at = 0;
            for (int pass = 0; pass < 2; pass++)
            {
                const umm_value* t = pass ? Field(&mom, "api") : &mom;
                if (!t || t->type != UMM_TAB || !t->u.t) continue;
                at += (size_t)snprintf(keys + at, sizeof keys - at, "%s", pass ? " | api:" : "");
                for (uint32_t k = 0; k < t->u.t->count && at < sizeof keys - 40; k++)
                    if (t->u.t->pairs[k].key.type == UMM_STR) at += (size_t)snprintf(keys + at, sizeof keys - at, " %s", t->u.t->pairs[k].key.u.s);
            }
            hf->log(g_mod, "SoA menu: the Mod Options Menu is not set up yet (no register_option / get / on_change): waiting; it has%s", keys);
        }
        ArenaFree(&snap);
        return 0;
    }
    int ok = 0;
    for (unsigned i = 0; i < NROWS; i++)
    {
        Row* r = &kRows[i];
        if (Skipped(i)) continue;
        umm_pair pairs[8];
        int np = 0;
#define PAIR(K, V) do { pairs[np].key = Str(K); pairs[np].value = (V); np++; } while (0)
        PAIR("mod", Str(MOD_NAME));
        PAIR("label", Str(r->label));
        if (i == R_KNOCK)
            PAIR("description", Str(g_editor ? "Firing the Apex standing knocks you over (crouched or prone it does not; you must be the host). "
                "The round size applies from the next shot. The Sightliner's damage and the Nova's charge are in the HellForge editor (F8)."
                : "Firing the Apex standing knocks you over (crouched or prone it does not; you must be the host). "
                "The round size and Sightliner damage apply from the next shot, the charge time from the next call-in."));
        umm_pair choicePairs[8];
        for (int c = 0; c < r->count; c++) { choicePairs[c].key = Num(c + 1); choicePairs[c].value = Str(r->choices[c]); }
        umm_table choices = {(uint32_t)r->count, UMM_TF_ARRAY, choicePairs};
        umm_value cv = {UMM_TAB, 0, {0}};
        cv.u.t = &choices;
        PAIR("type", Str("choice"));
        PAIR("choices", cv);
        PAIR("default", Num(1));
#undef PAIR
        umm_table spec = {(uint32_t)np, 0, pairs};
        umm_value args[2] = {Str(r->id), {UMM_TAB, 0, {0}}};
        args[1].u.t = &spec;
        umm_value rets[UMM_MAXRETS];
        ArenaInit(&out);
        int n = Call(reg, 2, args, &out, rets, UMM_MAXRETS);
        int added = n >= 1 && rets[0].type == UMM_BOOL && rets[0].u.b;
        if (!added) hf->log(g_mod, "SoA menu: %s refused (%s)", r->id, n >= 2 && rets[1].type == UMM_STR ? rets[1].u.s : "no reason given");
        ArenaFree(&out);
        if (!added) continue;
        ok++;
        g_cb[i] = (umm_callback){sizeof(umm_callback), 0, CbCall, CbRetain, CbRelease, &g_owner, (uintptr_t)i};
        umm_value cbArgs[2] = {Str(r->id), {UMM_FN, 0, {0}}};
        cbArgs[1].u.fn = &g_cb[i];
        ArenaInit(&out);
        Call(onChange, 2, cbArgs, &out, rets, UMM_MAXRETS);
        ArenaFree(&out);
        umm_value idArg = Str(r->id);
        ArenaInit(&out);
        n = Call(get, 1, &idArg, &out, rets, UMM_MAXRETS);
        if (n >= 1 && rets[0].type == UMM_NUM && Valid(r, rets[0].u.n - 1)) r->value = (int)rets[0].u.n - 1;
        ArenaFree(&out);
        if (g_ready == 1) Apply((int)i);
    }
    ArenaFree(&snap);
    Save();
    hf->log(g_mod, "SoA menu: %d of %u rows on the MODS page (UMM %s)%s", ok, (unsigned)NROWS, api->build ? api->build : "",
        g_editor ? "; the Nova charge and Sightliner damage rows are left to the HellForge editor" : "");
    return 1;
}

/* ---- CowboyBingus' Vanilla Plus Megapack (its HellForge build, 0.1.0+): its Mod Options Menu's C API -------------
 * vanilla_plus_megapack.dll exports `vpm_mom_api(1)`, a table { u32 version 1, u32 size 56, u32 spec size 112, u32 64,
 * register(id, spec, &error), get(id, &value), set(id, value, &error), on_change(id, fn(id, value, user), user),
 * ready() }. Read from the pack's DLL (0.1.0): the option ids are global, a choice's value is its 1-based index, a
 * toggle's 0 or 1; the menu keeps the values itself (its mod_options_menu.values) and calls on_change on a change. */
typedef struct VpmSpec
{
    const char* type;                 /* "toggle", "choice" or "slider" */
    const char* label;
    const char* mod;                  /* the category's name (40 characters at most) */
    const char* mod_id;               /* letters, digits and _.-/: (64 at most) */
    const char* description;
    const char* const* choices;       /* 2 .. 16 */
    int32_t count;
    int32_t has_default;
    double def;                       /* choice: 1-based */
    int32_t has_min, has_max, has_step, pad;
    double min, max, step;            /* slider only */
    int32_t flags, pad2;
} VpmSpec;
_Static_assert(sizeof(VpmSpec) == 112, "VpmSpec is the pack's 112 bytes");
typedef void (*VpmChanged)(const char* id, double value, void* user);
typedef struct VpmMomApi
{
    uint32_t version, size, spec_size, reserved;
    int (*register_option)(const char* id, const VpmSpec* spec, const char** error);
    int (*get)(const char* id, double* value);
    int (*set)(const char* id, double value, const char** error);
    int (*on_change)(const char* id, VpmChanged fn, void* user);
    int (*ready)(void);
} VpmMomApi;

static const VpmMomApi* VpmFind(void)
{
    HMODULE m = GetModuleHandleA("vanilla_plus_megapack.dll");
    if (!m) return NULL;
    typedef const VpmMomApi* (*Get)(int);
    Get get = (Get)(void*)GetProcAddress(m, "vpm_mom_api");
    const VpmMomApi* api = get ? get(1) : NULL;
    if (!api || api->version != 1 || api->size < sizeof(VpmMomApi) || api->spec_size != sizeof(VpmSpec)) return NULL;
    return api;
}

static int VpmValue(const Row* r, double v)   /* the menu's value as the row's 0-based choice, or -1 */
{
    double c = r->choices == kOnOff ? v : v - 1;
    return Valid(r, c) ? (int)c : -1;
}
static void VpmChangedCb(const char* id, double value, void* user)
{
    (void)id;
    unsigned i = (unsigned)(uintptr_t)user;
    if (i >= NROWS) return;
    int v = VpmValue(&kRows[i], value);
    if (v < 0 || v == kRows[i].value) return;
    kRows[i].value = v;
    Save();
    if (g_ready) Apply((int)i);
}

static int RegisterVpm(const VpmMomApi* api)
{
    const HfApi* hf = HF_API(g_mod);
    int ok = 0;
    for (unsigned i = 0; i < NROWS; i++)
    {
        Row* r = &kRows[i];
        if (Skipped(i)) continue;
        VpmSpec spec;
        memset(&spec, 0, sizeof spec);
        int toggle = r->choices == kOnOff;
        spec.type = toggle ? "toggle" : "choice";
        spec.label = r->label;
        spec.mod = MOD_NAME;
        spec.mod_id = "giblett.scope_of_authority";
        if (i == R_KNOCK)
            spec.description = g_editor ? "Firing the Apex standing knocks you over (crouched or prone it does not; you must be the host). "
                "The round size applies from the next shot. The Sightliner's damage and the Nova's charge are in the HellForge editor (F8)."
                : "Firing the Apex standing knocks you over (crouched or prone it does not; you must be the host). "
                "The round size and Sightliner damage apply from the next shot, the charge time from the next call-in.";
        if (!toggle) { spec.choices = r->choices; spec.count = r->count; }
        spec.has_default = 1;
        spec.def = toggle ? r->value : r->value + 1;
        const char* error = NULL;
        if (!api->register_option(r->id, &spec, &error))
        {
            hf->log(g_mod, "SoA menu: %s refused by the Megapack's Mod Options Menu (%s)", r->id, error ? error : "no reason given");
            continue;
        }
        ok++;
        api->on_change(r->id, VpmChangedCb, (void*)(uintptr_t)i);
        double now = 0;
        int v;
        if (api->get(r->id, &now) && (v = VpmValue(r, now)) >= 0) r->value = v;   /* the menu's saved value */
        if (g_ready == 1) Apply((int)i);
    }
    Save();
    hf->log(g_mod, "SoA menu: %d of %u rows in the Vanilla Plus Megapack's Mod Options Menu (MODS tab)%s", ok, (unsigned)NROWS,
        g_editor ? "; the Nova charge and Sightliner damage rows are left to the HellForge editor" : "");
    return 1;
}

/* the saved values may only be read once the menu has loaded its values file: read them again for a while */
static const VpmMomApi* g_vpm;
static void VpmSync(void)
{
    for (unsigned i = 0; i < NROWS; i++)
    {
        double now = 0;
        int v;
        if (Skipped(i) || !g_vpm->get(kRows[i].id, &now) || (v = VpmValue(&kRows[i], now)) < 0 || v == kRows[i].value) continue;
        kRows[i].value = v;
        Save();
        if (g_ready == 1) Apply((int)i);
    }
}

static int g_events;
static void Data(HfMod* mod, HfEvent event, void* user)
{
    (void)mod; (void)user;
    g_events |= event == HF_EVENT_ENTITIES_READY ? 1 : 2;
    if (g_ready == 1) g_ready = -1;   /* the rows were (re)written: apply again */
    if (g_events == 3 && g_ready == 0) g_ready = -1;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)mod; (void)user;
    static float wait;
    if (!g_registered)
    {
        wait -= dt;
        if (wait <= 0)
        {
            wait = 1.0f;
            const umm_api* api = umm_api_find();
            if (api) g_registered = Register(api) == 1;
            else if ((g_vpm = VpmFind()) != NULL) { RegisterVpm(g_vpm); g_registered = 2; }
        }
    }
    else if (g_registered == 2)
    {   /* the Megapack's menu: its saved values (read with its values file) for the first minute */
        static float t, every;
        t += dt;
        every -= dt;
        if (t < 60.0f && every <= 0) { every = 2.0f; VpmSync(); }
    }
    if (g_ready == -1 && nova_entity() && apex_round() && sightliner_damage())
    {
        g_ready = 1;
        for (unsigned i = 0; i < NROWS; i++)
            if (kRows[i].value || 0) Apply((int)i);
    }
}

void soa_menu_init(const HfApi* hf, HfMod* mod)
{
    g_mod = mod;
    Load();
    if (hf->size > offsetof(HfApi, mods) && hf->mods)
        for (uint32_t i = 0; i < 512; i++)
        {
            HfModInfo info = {sizeof info};
            if (!hf->mods(mod, i, &info)) break;
            if (info.id && !strcmp(info.id, "hellforge.editor")) { g_editor = 1; break; }
        }
    hf->on(mod, HF_EVENT_ENTITIES_READY, Data, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Data, NULL);
    soa_on_game_thread(hf, mod, Tick, NULL);
    hf->log(mod, "SoA menu: %u rows, waiting for the Universal Mod Menu or the Vanilla Plus Megapack's Mod Options Menu", (unsigned)NROWS);
}
