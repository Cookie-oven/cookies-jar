/* Icons (original lines 2648-2943): the preset icon catalog (title icons, faction emblems, stratagem tiles, and the
 * bundled vector meshes of resources, passives, environments and factions) and their drawing.
 *
 * HellForge differences (the overlay has no game renderer):
 *   - available() (engine.Application.can_get) asks the index of the game's own archives (dk_res.h) whether the
 *     texture or material exists; the title shader material counts as present once that index is ready, because the
 *     shader is reproduced here. dk_ui_can_get replaces the answer in tests.
 *   - Drawing: the texture is read from the game's data folder and drawn into the overlay as a picture. Title and
 *     stratagem art goes through the title shader's three RGB masks (red, green and blue channels times the three
 *     colours the game passes it); faction art is a monochrome mask tinted with the faction colour; player cards are
 *     their material's texture as it is. Atlas sub-rectangles come from the game's own atlas query, as before. When
 *     the picture can't be made, the original's errors are raised ('Title/Faction/Player card material
 *     unavailable'), so callers show their fallback as for any failed icon.
 *   - The atlas query checks the target with tm_mem_executable_image (committed, executable, no guard) instead of
 *     VirtualQuery's MEM_COMMIT + exact execute protections. */
#include "dk_ui.h"
#include "dk_res.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int (*dk_ui_can_get)(const char* kind, const char* hash);

static tv resourceMeshes, factionMeshes, factions;

/* ---- diagnostics: the first pictures, raw and composed, as .tga files in the session's log folder ---------------------- */
char dk_icons_dump_dir[1024];
static int dumped;
static void Tga(const char* name, int w, int h, const uint8_t* rgba, const uint32_t* bgra)
{
    char path[1200];
    snprintf(path, sizeof path, "%s/%s", dk_icons_dump_dir, name);
    FILE* f = fopen(path, "wb");
    if (!f) return;
    uint8_t hd[18] = {0, 0, 2};
    hd[12] = (uint8_t)w, hd[13] = (uint8_t)(w >> 8), hd[14] = (uint8_t)h, hd[15] = (uint8_t)(h >> 8), hd[16] = 32, hd[17] = 0x28;
    fwrite(hd, 1, 18, f);
    for (int i = 0; i < w * h; i++)
    {
        uint8_t p[4];
        if (rgba) p[0] = rgba[i * 4 + 2], p[1] = rgba[i * 4 + 1], p[2] = rgba[i * 4], p[3] = rgba[i * 4 + 3];
        else p[0] = (uint8_t)bgra[i], p[1] = (uint8_t)(bgra[i] >> 8), p[2] = (uint8_t)(bgra[i] >> 16), p[3] = (uint8_t)(bgra[i] >> 24);
        fwrite(p, 1, 4, f);
    }
    fclose(f);
}
static char diag[32768];
static int stratDiagDone;
static size_t diagLen;
static void Diag(const char* fmt, double a, double b, double c, double d, double e, const char* text)
{
    if (diagLen + 200 >= sizeof diag) return;
    diagLen += (size_t)snprintf(diag + diagLen, sizeof diag - diagLen, fmt, a, b, c, d, e, text ? text : "");
}


static void Init(void)
{
    if (tm_istab(resourceMeshes)) return;
    resourceMeshes = tm_tab();
    TM_IPAIRS(dk_data("ResourceIcons"), i, icon) tm_set(resourceMeshes, tm_gets(icon, "id"), icon);
    TM_IPAIRS(dk_data("GameIcons"), j, icon2) tm_set(resourceMeshes, tm_gets(icon2, "id"), icon2);
    factionMeshes = tm_tab();
    TM_IPAIRS(dk_json_data("FactionIcons"), k, icon3) tm_set(factionMeshes, tm_gets(icon3, "id"), icon3);
}

tv dk_icons_factions(void)
{
    if (tm_istab(factions)) return factions;
    static const struct { const char* id; const char* label; const char* material; int r, g, b, sub; } F[] = {
        {"faction:terminids", "Terminids", "69df23ffca2cbb8d", 255, 198, 0, 0},
        {"faction:illuminate", "Illuminate", "add2ecc40dee7c3e", 166, 112, 255, 0},
        {"faction:automatons", "Automatons", "fad9c776c98dcc7d", 255, 67, 67, 0},
        {"subfaction:predator_strain", "Predator Strain", "066c089c2704860a", 255, 198, 0, 1},
        {"subfaction:spore_burst_strain", "Spore Burst Strain", "8462c8cc56c250b3", 255, 198, 0, 1},
        {"subfaction:rupture_strain", "Rupture Strain", "027231b4a8f64fc9", 255, 198, 0, 1},
        {"subfaction:jet_brigade", "Jet Brigade", "910a413657e8b7a9", 255, 67, 67, 1},
        {"subfaction:incineration_corps", "Incineration Corps", "dca19632ecb66e9a", 255, 67, 67, 1},
        {"subfaction:cyborg_legion", "Cyborg Legion", "880169ffbe209b72", 255, 67, 67, 1},
        {"subfaction:appropriators", "Appropriators", "887b639e269e6046", 166, 112, 255, 1},
        {"subfaction:vote_snatchers", "Vote Snatchers", "ceaf95e452c20f98", 166, 112, 255, 1},
        {"subfaction:mindless_masses", "Mindless Masses", "2ca5e306d6fbc174", 166, 112, 255, 1},
        {"subfaction:invasion_fleet", "Invasion Fleet", "9da9785b0d2f5b98", 166, 112, 255, 1},
    };
    factions = tm_tab();
    for (size_t i = 0; i < sizeof F / sizeof F[0]; i++)
    {
        tv f = T("id", S(F[i].id), "label", S(F[i].label), "material", S(F[i].material), "rgb", ARR(N(F[i].r), N(F[i].g), N(F[i].b)));
        if (F[i].sub) tm_sets(f, "subfaction", B(1));
        tm_push(factions, f);
    }
    return factions;
}

TM_EXPORT(DK_Icons_is_mesh)
{
    Init();
    tv icon = ARG(0);
    tv kind = tm_gets(icon, "kind"), id = tm_gets(icon, "id");
    RET1(B((tm_eqs(kind, "resource") && !tm_isnil(tm_get(resourceMeshes, id))) || (tm_eqs(kind, "faction") && !tm_isnil(tm_get(factionMeshes, id)))));
}

/* hash(bytes): the bytes reversed as lowercase hex */
static tv Hash(tv bytes)
{
    size_t n = tm_slen(bytes);
    char out[64];
    size_t w = 0;
    for (size_t i = n; i >= 1 && w + 2 < sizeof out; i--)
    {
        static const char d[] = "0123456789abcdef";
        unsigned c = tm_su8(bytes, i - 1);
        out[w++] = d[c >> 4], out[w++] = d[c & 15];
    }
    return SL(out, w);
}

static double Rva(tv context, double rva) { return tm_num(X1(DK_Compat_address, context, N(rva))); }

static tv ReadPointer(double at) { return dk_pointer(dk_read(N(at), 8), 0); }

/* the query closure: function(bytes) -> hash, coords | nil */
static int AtlasQuery(tv env, int argc, const tv* argv, tv* rets)
{
    double address = tm_num(env);
    tv bytes = ARG(0);
    uint64_t key = 0, out = 0;
    float uv[4] = {0, 0, 0, 0};
    memcpy(&key, tm_cstr(bytes), tm_slen(bytes) < 8 ? tm_slen(bytes) : 8);
    uint64_t r = DK_NATIVE(address, key, (uint64_t)(uintptr_t)&out, (uint64_t)(uintptr_t)uv);
    if ((int32_t)(uint32_t)r == 0 || out == 0) RET1(NIL);
    tv coords = dk_json_array(NIL);
    double c[4];
    for (int i = 0; i < 4; i++)
    {
        double n = (double)uv[i];
        if (n != n || n < 0 || n > 1) RET1(NIL);
        c[i] = n;
    }
    if (c[2] <= 0 || c[3] <= 0) RET1(NIL);
    c[2] = c[0] + c[2], c[3] = c[1] + c[3];
    if (c[2] > 1.00001 || c[3] > 1.00001) RET1(NIL);
    for (int i = 0; i < 4; i++) tm_seti(coords, i + 1, N(c[i]));
    RET2(Hash(SL(&out, 8)), coords);
}

TM_EXPORT(DK_Icons_atlas_resolver)
{
    tv context = ARG(0), material_query = ARG(1);
    tv game = tm_gets(context, "game");
    tv root = ReadPointer(tm_num(game) + Rva(context, 0x3326308));
    if (!tm_truthy(root)) RET1(NIL);
    tv gui = ReadPointer(root.n + 0xd0);
    if (!tm_truthy(gui)) RET1(NIL);
    tv address = ReadPointer(gui.n + (tm_truthy(material_query) ? 0x350 : 0x348));
    if (!tm_truthy(address)) RET1(NIL);
    if (!tm_mem_executable_image((uint64_t)address.n)) RET1(NIL);
    RET1(tm_fn(AtlasQuery, address));
}

/* hash_bytes(value): the 16-digit hex as its 8 bytes, reversed */
static tv HashBytes(tv value)
{
    char out[8];
    int n = 0;
    for (int i = 15; i >= 1; i -= 2)
    {
        tv pair = tm_sub(value, i, i + 1);
        tv v = tm_tonumber_base(pair, 16);
        if (!tm_isnum(v)) tm_error("bad argument #1 to 'char' (number expected, got nil)");
        out[n++] = (char)(int)v.n;
    }
    return SL(out, 8);
}

static int Available(tv available, const char* kind, tv hash)
{
    return tm_truthy(TM_CALL(available, S(kind), hash));
}

TM_EXPORT(DK_Icons_read_factions)
{
    Init();
    tv context = ARG(0), available = ARG(2);
    tv list = tm_tab();
    tv material_query = X1(DK_Icons_atlas_resolver, context, B(1));
    tv texture_query = X1(DK_Icons_atlas_resolver, context, NIL);
    TM_IPAIRS(dk_icons_factions(), i, f)
    {
        tv id = tm_gets(f, "id");
        if (!tm_isnil(tm_get(factionMeshes, id)))
        {
            /* engine.Gui.triangle exists: the overlay draws triangles */
            tm_push(list, T("id", id, "label", tm_gets(f, "label"), "kind", S("faction")));
        }
        else if (Available(available, "material", tm_gets(f, "material")))
        {
            tv texture = NIL, uv = NIL, r[TM_MAXRET];
            if (tm_truthy(material_query))
            {
                tm_call(material_query, 1, A(HashBytes(tm_gets(f, "material"))), r);
                texture = r[0], uv = r[1];
            }
            if (tm_truthy(texture) && tm_truthy(texture_query))
            {
                tm_call(texture_query, 1, A(HashBytes(texture)), r);
                if (tm_truthy(r[0])) texture = r[0], uv = r[1];
            }
            if (!tm_truthy(texture) || Available(available, "texture", texture))
            {
                tv entry = T("id", id, "label", tm_gets(f, "label"), "kind", S("faction"), "material", tm_gets(f, "material"),
                             "texture", tm_truthy(texture) ? texture : dk_json_null(), "uv", tm_truthy(uv) ? uv : dk_json_null());
                if (tm_truthy(tm_gets(f, "subfaction"))) tm_sets(entry, "subfaction", tm_gets(f, "subfaction"));
                tm_push(list, entry);
            }
        }
    }
    RET1(list);
}

static tv Vector(double at)
{
    tv bytes = tm_assert(dk_read(N(at), 16), S("Stratagem icon color unavailable"));
    float values[4];
    memcpy(values, tm_cstr(bytes), 16);
    tv out = dk_json_array(NIL);
    for (int i = 0; i < 4; i++)
    {
        double n = (double)values[i];
        if (!(n == n && fabs(n) <= 16)) tm_error("Invalid stratagem icon color");
        tm_seti(out, i + 1, N(n));
    }
    return out;
}

static int TintFn(tv env, int argc, const tv* argv, tv* rets)
{
    tv colors = tm_geti(env, 1);
    double tint = tm_num(tm_geti(env, 2)), base = tm_num(tm_geti(env, 3));
    if (!tm_truthy(tm_get(colors, N(tint)))) tm_set(colors, N(tint), Vector(base + tint * 16));
    RET1(tm_get(colors, N(tint)));
}

TM_EXPORT(DK_Icons_read_stratagems)
{
    tv context = ARG(0), available = ARG(2);
    tv api = tm_gets(context, "api");
    double game = tm_num(tm_gets(context, "game"));
    if (tm_istab(api) && !tm_truthy(tm_gets(api, "pointer"))) RET1(tm_tab());
    tv count = tm_gets(tm_gets(context, "compat"), "stratagem_count");
    if (!(tm_truthy(count) && count.n >= 1 && count.n <= 4096)) tm_error("Stratagem icon catalog bounds rejected");
    tv resolve = X1(DK_Icons_atlas_resolver, context, NIL);
    tv secondary = Vector(game + Rva(context, 0x21e89b0));
    tv tertiary = Vector(game + Rva(context, 0x21e89e0));
    tv list = tm_tab(), seen = tm_tab(), colors = tm_tab();
    if (!stratDiagDone)
        Diag("secondary=%.3f,%.3f,%.3f,%.3f tertiary.r=%.3f%s\n", tm_num(tm_geti(secondary, 1)), tm_num(tm_geti(secondary, 2)), tm_num(tm_geti(secondary, 3)),
             tm_num(tm_geti(secondary, 4)), tm_num(tm_geti(tertiary, 1)), ""),
        Diag("tertiary=%.3f,%.3f,%.3f,%.3f %.0f%s\n", tm_num(tm_geti(tertiary, 1)), tm_num(tm_geti(tertiary, 2)), tm_num(tm_geti(tertiary, 3)),
             tm_num(tm_geti(tertiary, 4)), 0, "");
    for (double e = 1; e <= count.n - 1; e++)
    {
        tv bytes = dk_read(N(game + Rva(context, 0x37cb600) + e * 8), 8);
        tv at = tm_truthy(bytes) ? dk_pointer(bytes, 0) : bytes;
        tv descriptor = tm_truthy(at) ? dk_read(at, 0xbc) : at;
        if (tm_truthy(descriptor) && tm_numeq(dk_u32(descriptor, 0), e))
        {
            tv name = X1(DK_Compat_stratagem_name, context, N(e));
            tv resource = tm_sub(descriptor, 0xb1, 0xb8);
            tv texture = Hash(resource);
            double tint = tm_num(dk_u32(descriptor, 0xb8));
            if (tm_truthy(name) && !tm_eqs(texture, "0000000000000000") && tint < 64)
            {
                tv r[TM_MAXRET];
                int n;
                tv fenv = ARR(colors, N(tint), N(game + Rva(context, 0x331b610)));
                if (tm_pcall(tm_fn(TintFn, fenv), 0, NULL, r, &n))
                {
                    tv color = r[0], uv = NIL;
                    if (!stratDiagDone) Diag("strat %.0f tint=%.0f c=%.3f,%.3f,%.3f %s\n", e, tint, tm_num(tm_geti(color, 1)), tm_num(tm_geti(color, 2)), tm_num(tm_geti(color, 3)), tm_cstr(name));
                    if (tm_truthy(resolve))
                    {
                        tm_call(resolve, 1, A(resource), r);
                        if (tm_truthy(r[0])) texture = r[0], uv = r[1];
                    }
                    if (Available(available, "texture", texture))
                    {
                        if (tm_truthy(tm_get(seen, name))) tm_error("Ambiguous stratagem icon name");
                        tm_set(seen, name, B(1));
                        tv label = tm_gsub(tm_gsub(name, S("_"), S(" "), -1, NULL), S("(%l)(%u)"), S("%1 %2"), -1, NULL);
                        tm_push(list, T("id", CAT(S("stratagem:"), name), "kind", S("stratagem"), "label", label, "texture", texture,
                                        "uv", tm_truthy(uv) ? uv : dk_json_null(), "colors", dk_json_array(ARR(color, secondary, tertiary))));
                    }
                }
            }
        }
    }
    if (!stratDiagDone && dk_icons_dump_dir[0] && getenv("DK_ICON_DUMP"))
    {
        stratDiagDone = 1;
        char path[1200];
        snprintf(path, sizeof path, "%s/dk-icons.txt", dk_icons_dump_dir);
        FILE* f = fopen(path, "wb");
        if (f) fwrite(diag, 1, diagLen, f), fclose(f);
    }
    RET1(list);
}

int dk_icons_available(const char* kind, const char* hash)
{
    if (dk_ui_can_get) return dk_ui_can_get(kind, hash);
    uint64_t id = dk_res_hex(hash);
    if (!id) return 0;
    if (!strcmp(kind, "material"))
        return id == dk_res_hex(DK_ICONS_MATERIAL) ? dk_res_ready() == 1 : dk_res_has(DK_RES_MATERIAL, id);
    if (!strcmp(kind, "texture")) return dk_res_has(DK_RES_TEXTURE, id);
    return 0;
}

static int AvailableFn(tv env, int argc, const tv* argv, tv* rets)
{
    /* pcall(engine.Application.can_get, kind, engine.IdString64.from_hex(hash)): ok and value */
    tv kind = ARG(0), hash = ARG(1);
    if (!tm_isstr(kind) || !tm_isstr(hash)) RET1(B(0));
    RET1(B(dk_icons_available(tm_cstr(kind), tm_cstr(hash))));
}

static void Inc(tv stats, const char* key) { tm_sets(stats, key, N(tm_num(tm_gets(stats, key)) + 1)); }

TM_EXPORT(DK_Icons_read)
{
    Init();
    tv context = ARG(0), engine = ARG(1);
    tv list = tm_tab();
    tv game = tm_gets(context, "game");
    tv stats = T("descriptors", N(0), "textures", N(0), "atlased", N(0), "unresolved", N(0), "invalid_colors", N(0));
    tv available = tm_fn(AvailableFn, NIL);
    tv r[TM_MAXRET];
    int n;
    if (tm_pcall(tm_export_fn(DK_Icons_read_factions), 3, A(context, engine, available), r, &n))
    {
        TM_IPAIRS(r[0], i, f) tm_push(list, f);
    }
    else tm_sets(stats, "faction_error", tm_tostring(r[0]));
    tm_sets(stats, "factions", N(0)), tm_sets(stats, "subfactions", N(0));
    tm_sets(stats, "faction_renderer", S("panel_mesh_v2"));
    TM_IPAIRS(list, j, f2) Inc(stats, tm_truthy(tm_gets(f2, "subfaction")) ? "subfactions" : "factions");
    tm_sets(stats, "resources", N(0));
    {
        tv resources = dk_data("ResourceIcons"), game_icons = dk_data("GameIcons");
        TM_IPAIRS(resources, k, icon) tm_push(list, T("id", tm_gets(icon, "id"), "label", tm_gets(icon, "label"), "kind", S("resource")));
        tm_sets(stats, "resources", N((double)tm_len(resources)));
        tm_sets(stats, "passives", N(0)), tm_sets(stats, "environments", N(0));
        TM_IPAIRS(game_icons, m, icon2)
        {
            tm_push(list, T("id", tm_gets(icon2, "id"), "label", tm_gets(icon2, "label"), "kind", tm_gets(icon2, "kind")));
            Inc(stats, tm_eqs(tm_gets(icon2, "category"), "passive") ? "passives" : "environments");
        }
    }
    if (!Available(available, "material", S(DK_ICONS_MATERIAL))) { tm_sets(stats, "material_missing", N(1)); RET2(list, stats); }
    tv resolve = X1(DK_Icons_atlas_resolver, context, NIL);
    tm_sets(stats, "atlas_query", B(!tm_isnil(resolve)));
    double title_count = tm_num(tm_gets(tm_gets(context, "compat"), "title_count"));
    for (double i = 0; i <= title_count - 1; i++)
    {
        tv b = dk_read(N(tm_num(game) + Rva(context, 0x32af3e0) + i * 104), 104);
        if (!tm_truthy(b)) continue;
        double id = tm_num(dk_u32(b, 0));
        tv resource = tm_sub(b, 25, 32);
        if (tm_eq(resource, tm_rep(SL("\0", 1), 8))) resource = tm_sub(b, 17, 24);
        tv texture = Hash(resource);
        tv colors = dk_json_array(NIL);
        int valid = 1;
        for (int c = 0; c <= 2; c++)
        {
            tv color = dk_json_array(NIL);
            for (int k = 0; k <= 3; k++)
            {
                size_t at = (size_t)(32 + c * 16 + k * 4);
                float v;
                memcpy(&v, tm_cstr(b) + at, 4);
                double value = (double)v;
                if (value != value || fabs(value) > 16) valid = 0;
                tm_seti(color, k + 1, N(value));
            }
            tm_seti(colors, c + 1, color);
        }
        if (id != 0)
        {
            Inc(stats, "descriptors");
            tv uv = NIL;
            if (valid && tm_truthy(resolve) && !tm_eqs(texture, "0000000000000000"))
            {
                tm_call(resolve, 1, A(resource), r);
                if (tm_truthy(r[0])) texture = r[0], uv = r[1];
            }
            if (valid && !tm_eqs(texture, "0000000000000000") && Available(available, "texture", texture))
            {
                Inc(stats, "textures");
                if (tm_truthy(uv)) Inc(stats, "atlased");
                tm_push(list, T("id", TM_FORMAT("0x%08X", N(id)), "texture", texture, "uv", tm_truthy(uv) ? uv : dk_json_null(), "colors", colors,
                                "index", N(i)));
            }
            else Inc(stats, "unresolved");
            if (!valid) Inc(stats, "invalid_colors");
            if (i < 3)
                tm_set(stats, CAT(S("sample_"), N(i)),
                       CAT(Hash(resource), S(" -> "), texture, S(" colors="), S(valid ? "true" : "false"), S(" atlas="), S(tm_truthy(uv) ? "true" : "false")));
        }
    }
    tv strat_ok_r[TM_MAXRET];
    int ok = tm_pcall(tm_export_fn(DK_Icons_read_stratagems), 3, A(context, engine, available), strat_ok_r, &n);
    tm_sets(stats, "stratagems", N(0));
    if (ok)
    {
        TM_IPAIRS(strat_ok_r[0], q, icon3) tm_push(list, icon3);
        tm_sets(stats, "stratagems", N((double)tm_len(strat_ok_r[0])));
    }
    else tm_sets(stats, "stratagem_error", tm_tostring(strat_ok_r[0]));
    RET2(list, stats);
}

/* ---- pictures ------------------------------------------------------------------------------------------------------ */
#define TEXTURE_SLOT 0x3aa8b87eu /* the materials' texture slot ('3aa8b87e00000000') */
enum { MODE_MASKS = 1, MODE_MONO = 2, MODE_PLAIN = 3 };

static tv pictures; /* key -> the picture's address (0: it can't be made) */


static double Clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* a texture region made into a premultiplied picture; *border receives the mean coverage of its outermost pixels */
static tm_image* ComposeRegion(uint64_t texture, double u0, double v0, double u1, double v1, int mode, const double colors[3][4],
                               double* border)
{
    int w, h, ch, alpha;
    uint8_t* px = dk_res_texture_rgba(texture, u0, v0, u1, v1, 96, &w, &h, &ch, &alpha);
    if (!px) return NULL;
    int varying = 0;
    for (size_t i = 0; i < (size_t)w * (size_t)h && !varying; i++) varying = px[i * 4 + 3] != 255;
    tm_image* img = tm_image_new(w, h);
    if (!img) { free(px); return NULL; }
    double edge = 0;
    int edges = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            const uint8_t* s = px + ((size_t)y * (size_t)w + (size_t)x) * 4;
            double R = s[0] / 255.0, G = ch >= 2 ? s[1] / 255.0 : 0, Bv = ch >= 4 ? s[2] / 255.0 : 0, Av = s[3] / 255.0;
            double a, r, g, b;
            if (mode == MODE_MASKS)
            {
                double m[3] = {R, G, Bv};
                a = 0, r = g = b = 0;
                /* the shader's colours are stored alpha first: (a, r, g, b), as engine.Color keeps them */
                for (int k = 0; k < 3; k++)
                {
                    double ca = Clamp01(colors[k][0]);
                    a += m[k] * ca;
                    r += m[k] * Clamp01(colors[k][1]) * ca, g += m[k] * Clamp01(colors[k][2]) * ca, b += m[k] * Clamp01(colors[k][3]) * ca;
                }
                a = Clamp01(a);
                if (alpha && varying) a *= Av, r *= Av, g *= Av, b *= Av;
            }
            else if (mode == MODE_MONO)
            {
                double l = ch == 1 ? R : (R > G ? (R > Bv ? R : Bv) : (G > Bv ? G : Bv));
                a = ch != 1 && alpha && varying ? Av * l : l;
                r = g = b = a;
            }
            else
            {
                a = alpha && varying ? Av : 1;
                if (ch == 1) G = Bv = R;
                r = R * a, g = G * a, b = Bv * a;
            }
            if (r > a) r = a;
            if (g > a) g = a;
            if (b > a) b = a;
            if (x == 0 || y == 0 || x == w - 1 || y == h - 1) edge += a, edges++;
            img->px[(size_t)y * (size_t)w + (size_t)x] = (uint32_t)(b * 255 + 0.5) | (uint32_t)(g * 255 + 0.5) << 8 |
                                                          (uint32_t)(r * 255 + 0.5) << 16 | (uint32_t)(a * 255 + 0.5) << 24;
        }
    if (dk_icons_dump_dir[0] && getenv("DK_ICON_DUMP") && dumped < 40)
    {
        char n1[96], n2[96];
        snprintf(n1, sizeof n1, "dk-icon-%02d-%016llx-raw.tga", dumped, (unsigned long long)texture);
        snprintf(n2, sizeof n2, "dk-icon-%02d-%016llx-mode%d.tga", dumped, (unsigned long long)texture, mode);
        Tga(n1, w, h, px, NULL);
        Tga(n2, w, h, NULL, img->px);
        Diag("pic %.0f uv=%.4f,%.4f,%.4f,%.4f ", dumped, u0, v0, u1, v1, NULL);
        Diag("ch=%.0f alpha=%.0f varying=%.0f c1=%.3f,%.3f %s\n", ch, alpha, varying, colors[0][0], colors[0][1], dk_res_last_format);
        Diag("    colors c1=%.3f,%.3f,%.3f,%.3f c2.r=%.3f%s\n", colors[0][0], colors[0][1], colors[0][2], colors[0][3], colors[1][0], NULL);
        Diag("    c2=%.3f,%.3f,%.3f,%.3f c3.r=%.3f%s\n", colors[1][0], colors[1][1], colors[1][2], colors[1][3], colors[2][0], NULL);
        Diag("    c3=%.3f,%.3f,%.3f,%.3f %.0f%s\n", colors[2][0], colors[2][1], colors[2][2], colors[2][3], 0, NULL);
        dumped++;
        if (dumped == 40 || dumped % 5 == 0)
        {
            char path[1200];
            snprintf(path, sizeof path, "%s/dk-icons.txt", dk_icons_dump_dir);
            FILE* f = fopen(path, "wb");
            if (f) fwrite(diag, 1, diagLen, f), fclose(f);
        }
    }
    free(px);
    *border = edges ? edge / edges : 0;
    return img;
}

/* The atlas query's rectangles are in the Gui's texture space, whose v may count from the bottom of the page. Both
 * readings are made and the one that holds a whole icon is kept: an icon's own rectangle has (nearly) empty edges,
 * while the other reading cuts through neighbouring icons. Ties keep the top-down reading. */
static tm_image* Compose(uint64_t texture, const double* uv, int mode, const double colors[3][4])
{
    double b0, b1;
    if (!uv) return ComposeRegion(texture, 0, 0, 1, 1, mode, colors, &b0);
    tm_image* down = ComposeRegion(texture, uv[0], uv[1], uv[2], uv[3], mode, colors, &b0);
    if (mode == MODE_PLAIN || (uv[1] <= 1e-6 && uv[3] >= 1 - 1e-6)) return down;
    tm_image* up = ComposeRegion(texture, uv[0], 1 - uv[3], uv[2], 1 - uv[1], mode, colors, &b1);
    if (!down) return up;
    if (!up) return down;
    if (b1 + 0.02 < b0) { tm_image_free(down); return up; }
    tm_image_free(up);
    return down;
}

static int ReadUV(tv uv, double out[4])
{
    if (!tm_istab(uv)) return 0;
    for (int i = 0; i < 4; i++)
    {
        tv v = tm_geti(uv, i + 1);
        if (!tm_isnum(v)) return 0;
        out[i] = v.n;
    }
    return 1;
}

static const tm_image* Picture(tv icon, int mode)
{
    tv texture = tm_gets(icon, "texture");
    double uv[4];
    int haveUV = ReadUV(tm_gets(icon, "uv"), uv);
    double colors[3][4] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}};
    tv key;
    if (mode == MODE_MASKS)
    {
        tv c = tm_gets(icon, "colors");
        for (int k = 0; k < 3; k++)
        {
            tv v = tm_istab(c) ? tm_geti(c, k + 1) : NIL;
            for (int j = 0; j < 4; j++)
            {
                tv n = tm_istab(v) ? tm_geti(v, j + 1) : NIL;
                colors[k][j] = tm_isnum(n) ? n.n : 1;
            }
        }
        key = TM_FORMAT("m:%s:%s:%s", texture, haveUV ? TM_FORMAT("%.6f,%.6f,%.6f,%.6f", N(uv[0]), N(uv[1]), N(uv[2]), N(uv[3])) : S(""),
                        TM_FORMAT("%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f", N(colors[0][0]), N(colors[0][1]), N(colors[0][2]),
                                  N(colors[0][3]), N(colors[1][0]), N(colors[1][1]), N(colors[1][2]), N(colors[1][3]), N(colors[2][0]),
                                  N(colors[2][1]), N(colors[2][2]), N(colors[2][3])));
    }
    else
    {
        /* a faction or player card: the atlas texture the query gave, else the material's own texture */
        tv material = tm_gets(icon, "material");
        if (!tm_isstr(texture))
        {
            uint64_t t = dk_res_material_texture(dk_res_hex(tm_isstr(material) ? tm_cstr(material) : ""), TEXTURE_SLOT);
            if (!t) t = dk_res_material_texture(dk_res_hex(tm_isstr(material) ? tm_cstr(material) : ""), 0);
            texture = NIL;
            if (t)
            {
                char hex[17];
                snprintf(hex, sizeof hex, "%016llx", (unsigned long long)t);
                texture = S(hex);
            }
        }
        key = TM_FORMAT("%s:%s:%s", S(mode == MODE_MONO ? "f" : "p"), tm_isstr(texture) ? texture : material,
                        haveUV ? TM_FORMAT("%.6f,%.6f,%.6f,%.6f", N(uv[0]), N(uv[1]), N(uv[2]), N(uv[3])) : S(""));
    }
    if (!tm_istab(pictures)) pictures = tm_tab();
    tv have = tm_get(pictures, key);
    if (tm_isnum(have)) return (const tm_image*)(uintptr_t)have.n;
    tm_image* img = NULL;
    if (tm_isstr(texture) && dk_res_ready() == 1) img = Compose(dk_res_hex(tm_cstr(texture)), haveUV ? uv : NULL, mode, colors);
    /* while the index is still being built nothing is remembered, so the picture appears once it is ready */
    if (dk_res_ready() != 0) tm_set(pictures, key, N((double)(uintptr_t)img));
    return img;
}

void dk_icons_draw(tv gui, tv icon, double x, double y, double z, double w, double h, uint32_t color)
{
    Init();
    tv kind = tm_gets(icon, "kind"), id = tm_gets(icon, "id");
    tv faction_mesh = tm_eqs(kind, "faction") ? tm_get(factionMeshes, id) : B(0);
    if (tm_eqs(kind, "resource") || tm_truthy(faction_mesh))
    {
        tv mesh = tm_truthy(faction_mesh) ? faction_mesh : tm_assert(tm_get(resourceMeshes, id), S("Unknown resource icon"));
        tv layers = tm_gets(mesh, "layers");
        double nl = (double)tm_len(layers);
        TM_IPAIRS(layers, n, layer)
        {
            tv c = tm_gets(layer, "color");
            uint32_t tint = dk_color(tm_num(tm_geti(c, 1)), tm_num(tm_geti(c, 2)), tm_num(tm_geti(c, 3)), tm_num(tm_geti(c, 4)));
            tv v = tm_gets(layer, "vertices");
            size_t nv = tm_len(v);
            for (size_t i = 1; i <= nv; i += 3)
            {
                tv a = tm_geti(v, (double)i), b = tm_geti(v, (double)i + 1), d = tm_geti(v, (double)i + 2);
                tm_gui_triangle(gui, x + tm_num(tm_geti(a, 1)) * w, y + tm_num(tm_geti(a, 2)) * h, x + tm_num(tm_geti(b, 1)) * w,
                                y + tm_num(tm_geti(b, 2)) * h, x + tm_num(tm_geti(d, 1)) * w, y + tm_num(tm_geti(d, 2)) * h, z + (n - 1) / nl, tint);
            }
        }
        return;
    }
    if (tm_eqs(kind, "player_card"))
    {
        const tm_image* img = Picture(icon, MODE_PLAIN);
        if (!img || !tm_gui_image(gui, img, x, y, z, w, h, dk_color(255, 255, 255, 255))) tm_error("Player card material unavailable");
        return;
    }
    if (tm_eqs(kind, "faction"))
    {
        /* These materials are monochrome masks. Use faction-colored vertex tint, not the title shader's three RGB-mask
         * parameters or the panel's white. */
        TM_IPAIRS(dk_icons_factions(), i, f)
        {
            if (tm_eq(tm_gets(f, "id"), id))
            {
                tv rgb = tm_gets(f, "rgb");
                color = dk_color(255, tm_num(tm_geti(rgb, 1)), tm_num(tm_geti(rgb, 2)), tm_num(tm_geti(rgb, 3)));
                break;
            }
        }
        const tm_image* img = Picture(icon, MODE_MONO);
        if (!img || !tm_gui_image(gui, img, x, y, z, w, h, color)) tm_error("Faction material unavailable");
        return;
    }
    const tm_image* img = Picture(icon, MODE_MASKS);
    if (!img || !tm_gui_image(gui, img, x, y, z, w, h, color)) tm_error("Title material unavailable");
}

static double Field(tv v, const char* name, int index)
{
    tv f = tm_gets(v, name);
    if (tm_isnil(f)) f = tm_geti(v, index);
    return tm_num(f);
}

TM_EXPORT(DK_Icons_draw)
{
    tv gui = ARG(1), icon = ARG(2), position = ARG(3), size = ARG(4), color = ARG(5);
    dk_icons_draw(gui, icon, Field(position, "x", 1), Field(position, "y", 2), Field(position, "z", 3), Field(size, "x", 1), Field(size, "y", 2),
                  (uint32_t)tm_numor(color, 0xffffffff));
    RET0();
}
