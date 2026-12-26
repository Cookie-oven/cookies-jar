/* Performance (original lines 207-237), ApplyEvents (5907-5947) and the art data modules ResourceIcons, GameIcons,
 * FactionIcons, MinistryIcon, DefenseIcon (377-423). */
#include "dk_sup.h"

#include <math.h>

/* ---- Performance ------------------------------------------------------------------------------------------------- */
/* Bounded counters only; no per-frame log writes or forced garbage collection. */
static void Report(tv report, const char* key, tv value) { tm_call(report, 2, A(S(key), value), NULL); }

static int PerfFlush(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), now = ARG(1), report = tm_gets(env, "report");
    tv buckets = tm_gets(self, "buckets");
    TM_PAIRS(buckets, phase, b)
    {
        double n = tm_num(tm_gets(b, "n")), total = tm_num(tm_gets(b, "total")), maximum = tm_num(tm_gets(b, "maximum"));
        tv row = T("phase", phase, "samples", N(n), "mean_ms", N(floor(total / n * 1000000 + 0.5) / 1000),
                   "max_ms", N(floor(maximum * 1000000 + 0.5) / 1000), "over_8ms", tm_gets(b, "slow"));
        Report(report, "perf.tick", dk_json_encode(row));
    }
    if (!tm_empty(buckets))
    {
        double kib = (double)tm_gc_bytes() / 1024.0;
        Report(report, "perf.shared_lua_heap_kib", N(floor(kib + 0.5)));
    }
    tm_sets(self, "buckets", tm_tab());
    tm_sets(self, "next_report", N(tm_num(now) + 30000));
    return 0;
}

static int PerfSample(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), phase = ARG(1);
    double seconds = tm_num(ARG(2)), now = tm_num(ARG(3));
    if (tm_numeq(tm_gets(self, "next_report"), 0)) tm_sets(self, "next_report", N(now + 30000));
    tv buckets = tm_gets(self, "buckets");
    tv b = tm_get(buckets, phase);
    if (!tm_truthy(b))
    {
        b = T("n", N(0), "total", N(0), "maximum", N(0), "slow", N(0));
        tm_set(buckets, phase, b);
    }
    seconds = fmax(0, seconds);
    tm_sets(b, "n", N(tm_num(tm_gets(b, "n")) + 1));
    tm_sets(b, "total", N(tm_num(tm_gets(b, "total")) + seconds));
    tm_sets(b, "maximum", N(fmax(tm_num(tm_gets(b, "maximum")), seconds)));
    if (seconds > 0.008) tm_sets(b, "slow", N(tm_num(tm_gets(b, "slow")) + 1));
    if (now >= tm_num(tm_gets(self, "next_report"))) tm_method(self, "flush", 1, A(N(now)), NULL);
    return 0;
}

TM_EXPORT(DK_Performance_new)
{
    tv env = T("report", ARG(0));
    tv self = T("buckets", tm_tab(), "next_report", N(0));
    tm_sets(self, "flush", tm_fn_arity(tm_fn(PerfFlush, env), 2, 0));
    tm_sets(self, "sample", tm_fn_arity(tm_fn(PerfSample, env), 4, 0));
    RET1(self);
}

/* ---- ApplyEvents ------------------------------------------------------------------------------------------------- */
/* The complete operation can include a Transmog phase after native equipment. */
static int AeReport(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = tm_gets(env, "self"), key = ARG(0), value = ARG(1);
    if (tm_eqs(key, "apply.booster")) tm_sets(self, "booster_incomplete", B(tm_eqs(value, "skipped_squad_incomplete")));
    if (tm_eqs(key, "apply.vehicle_skins_skipped")) tm_sets(self, "skin_skipped", B(1));
    if (tm_eqs(key, "apply.result") && tm_eqs(value, "verified")) return 0;
    tm_call(tm_gets(env, "report"), 2, A(key, value), NULL);
    return 0;
}
static int AeAccepted(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0);
    tm_sets(self, "active", B(1));
    tm_sets(self, "id", ARG(1));
    tm_sets(self, "started", ARG(2));
    return 0;
}
static int AeReset(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0);
    tm_sets(self, "active", B(0));
    tm_sets(self, "id", NIL);
    tm_sets(self, "skin_skipped", NIL);
    tm_sets(self, "booster_incomplete", NIL);
    tm_sets(self, "started", NIL);
    return 0;
}
static int AeCompleted(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = ARG(0), message = ARG(1), busy = ARG(2), now = ARG(3), report = tm_gets(env, "report");
    if (!tm_truthy(tm_gets(self, "active")) || tm_truthy(busy) || !tm_truthy(message)) return 0;
    tv started = tm_gets(self, "started");
    if (tm_truthy(started) && tm_truthy(now)) Report(report, "apply.total_elapsed_ms", N(tm_num(now) - tm_num(started)));
    tv verified_id = NIL;
    if (tm_eqs(message, "Preset applied") || tm_eqs(message, "Preset applied; booster in use - skipped"))
    {
        verified_id = tm_gets(self, "id");
        if (!tm_isnil(tm_gets(self, "id"))) Report(report, "apply.preset", tm_gets(self, "id"));
        Report(report, "apply.result", S("verified"));
        /* Keep the native success strings understood by Transmog until its complete operation finishes. Only the
         * final UI notice gains this warning; failed or pending armor operations never look successful. */
        if (tm_truthy(tm_gets(self, "booster_incomplete"))) message = S("Preset applied; booster skipped - squad data incomplete");
        if (tm_truthy(tm_gets(self, "skin_skipped"))) message = CAT(message, S("; vehicle skins skipped (catalog mismatch)"));
    }
    else
    {
        Report(report, "apply.error", message);
        Report(report, "apply.result", S("not_verified"));
    }
    tm_method(self, "reset", 0, NULL, NULL);
    RET2(message, verified_id);
}

TM_EXPORT(DK_ApplyEvents_new)
{
    tv self = tm_tab();
    tv env = T("report", ARG(0), "self", self);
    tm_sets(self, "report", tm_fn_arity(tm_fn(AeReport, env), 2, 0));
    tm_sets(self, "accepted", tm_fn_arity(tm_fn(AeAccepted, env), 3, 0));
    tm_sets(self, "reset", tm_fn_arity(tm_fn(AeReset, env), 1, 0));
    tm_sets(self, "completed", tm_fn_arity(tm_fn(AeCompleted, env), 4, 0));
    RET1(self);
}

/* ---- art data ------------------------------------------------------------------------------------------------------ */
tv dk_resource_icons(void) { return dk_data("ResourceIcons"); }
tv dk_game_icons(void) { return dk_data("GameIcons"); }
tv dk_faction_icons(void) { return dk_json_data("FactionIcons"); }

double dk_ministry_icon_aspect(void) { return tm_num(tm_gets(dk_json_data("MinistryIcon"), "aspect")); }
double dk_ministry_icon_triangle_count(void) { return tm_num(tm_gets(dk_json_data("MinistryIcon"), "triangles")); }
double dk_defense_icon_aspect(void) { return tm_num(tm_gets(dk_json_data("DefenseIcon"), "aspect")); }
double dk_defense_icon_triangle_count(void) { return tm_num(tm_gets(dk_json_data("DefenseIcon"), "triangles")); }

static void DrawArt(tv art, tv gui, double x, double y, double w, double h, double z)
{
    tv layers = tm_gets(art, "layers");
    TM_IPAIRS(layers, n, layer)
    {
        tv c = tm_gets(layer, "color");
        uint32_t color = dk_color(tm_num(tm_geti(c, 1)), tm_num(tm_geti(c, 2)), tm_num(tm_geti(c, 3)), tm_num(tm_geti(c, 4)));
        tv v = tm_gets(layer, "vertices");
        size_t count = tm_len(v);
        for (size_t i = 1; i <= count; i += 3)
        {
            tv a = tm_geti(v, (double)i), b = tm_geti(v, (double)i + 1), d = tm_geti(v, (double)i + 2);
            /* point(v) = Vector3(x + v[1] * w, 0, y + v[2] * h) */
            tm_gui_triangle(gui, x + tm_num(tm_geti(a, 1)) * w, y + tm_num(tm_geti(a, 2)) * h, x + tm_num(tm_geti(b, 1)) * w,
                            y + tm_num(tm_geti(b, 2)) * h, x + tm_num(tm_geti(d, 1)) * w, y + tm_num(tm_geti(d, 2)) * h, z + n - 1, color);
        }
    }
}

/* MinistryIcon.draw(engine, gui, x, y, w, h, z): from Ministry_of_Truth_Icon.svg, traced by Dogo314 */
TM_EXPORT(DK_MinistryIcon_draw)
{
    DrawArt(dk_json_data("MinistryIcon"), ARG(1), tm_num(ARG(2)), tm_num(ARG(3)), tm_num(ARG(4)), tm_num(ARG(5)), tm_num(ARG(6)));
    return 0;
}
/* DefenseIcon.draw(engine, gui, x, y, w, h, z): the original Ministry of Defense poster 80e2f25a3429a56d */
TM_EXPORT(DK_DefenseIcon_draw)
{
    DrawArt(dk_json_data("DefenseIcon"), ARG(1), tm_num(ARG(2)), tm_num(ARG(3)), tm_num(ARG(4)), tm_num(ARG(5)), tm_num(ARG(6)));
    return 0;
}
