/* SkinPreviews (original lines 6124-6816): the optional, isolated preview controller of the vehicle-skin editor.
 * Failures never disable saved loadouts. Its nested modules are dk_pv_probe.c (Probe, Native), dk_pv_binding.c
 * (PreviewBinding; PreviewBindingProof is dk_data("PreviewBindingProof")) and dk_pv_thumbs.c (Thumbnails); SPEC is
 * dk_json_data("SkinPreviewsSpec").
 *
 * In the HellForge build the engine is absent (dk.h): Probe still resolves the renderer against game.dll and
 * Thumbnails still checks its functions, but Thumbnails.prepare answers 'api_unavailable' (no Material.set_resource
 * to bind an atlas to), so the controller shows 'Preview unavailable', as the original did on such an engine. */
#include "dk_pv.h"

#include <math.h>
#include <string.h>

#define E(k) tm_gets(env, (k))

/* api.check / api.read */
static int ApiCheck(tv env, int argc, const tv* argv, tv* rets)
{
    if (!(dk_game_base() == tm_num(tm_gets(E("context"), "game")))) tm_error("preview_module_changed");
    return 0;
}
static int ApiRead(tv env, int argc, const tv* argv, tv* rets)
{
    tv at = ARG(0);
    if (!tm_isnum(at)) return 0;
    double n = tm_num(ARG(1));
    if (at.n < 65536 || at.n + n >= 140737488355328.0 || n < 1 || n > 262144) return 0;
    return tm_call(tm_gets(tm_gets(E("context"), "api"), "read"), 2, A(at, N(n)), rets);
}

static int Clear(tv env)
{
    tv r[TM_MAXRET];
    int n;
    int ok = tm_pcall(E("clear_gui"), 0, NULL, r, &n);
    if (!ok) TM_CALL(E("report"), S("skin_preview.gui_cleanup"), r[0]);
    return ok;
}

static int Close(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = E("self");
    if (tm_truthy(tm_gets(self, "jobs")))
    {
        int safe = Clear(env);
        tv jobs = tm_gets(self, "jobs");
        tm_sets(self, "jobs", NIL);
        tv r[TM_MAXRET];
        int n;
        if (!tm_pcall(tm_gets(jobs, "close"), 2, A(jobs, B(safe)), r, &n))
        {
            TM_CALL(E("report"), S("skin_preview.cleanup_error"), r[0]);
            tm_sets(self, "disabled", B(1));
        }
    }
    tm_sets(self, "rows", NIL);
    tm_sets(self, "key", NIL);
    tm_sets(self, "started", B(0));
    tm_sets(self, "wait_state", NIL);
    tm_sets(self, "revision", N(tm_num(tm_gets(self, "revision")) + 1));
    return 0;
}

static int Get(tv env, int argc, const tv* argv, tv* rets)
{
    tv rows = tm_or(tm_gets(E("self"), "rows"), tm_tab());
    TM_IPAIRS(rows, i, row) { if (tm_eq(tm_gets(row, "id"), ARG(1))) RET1(tm_gets(row, "thumbnail")); }
    return 0;
}

static int Yield(tv env, int argc, const tv* argv, tv* rets) { tm_yield(); return 0; }
static int Scan(tv env, int argc, const tv* argv, tv* rets)
{
    tv api = E("api");
    tm_call(tm_gets(api, "check"), 0, NULL, NULL);
    return XN(DK_Probe_resolve, rets, tm_gets(api, "read"), N(tm_num(tm_gets(E("context"), "game"))), tm_fn(Yield, NIL));
}

/* the pcall'd body of step; env: the controller's env + now, key, batch, batches, category */
static int StepBody(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = E("self"), report = E("report"), api = E("api");
    double now = tm_num(E("now"));
    tv key = E("key");
    if (!tm_truthy(tm_gets(self, "context")))
    {
        if (!tm_truthy(tm_gets(self, "scan"))) tm_sets(self, "scan", tm_co_new(tm_fn(Scan, env)));
        tv r[TM_MAXRET];
        int n;
        int resumed = tm_co_resume(tm_gets(self, "scan"), 0, NULL, r, &n);
        if (!resumed) tm_throw(r[0]);
        if (strcmp(tm_co_status(tm_gets(self, "scan")), "dead")) return 0;
        tm_sets(self, "context", r[0]);
        TM_CALL(report, S("skin_preview.compat"), S("resolved"));
    }
    if (!tm_truthy(tm_gets(self, "started")))
    {
        tm_sets(self, "started", B(1));
        tm_sets(self, "next_start", N(now + 1000));
        tm_sets(self, "jobs", X1(DK_Thumbnails_new, api, tm_gets(self, "context")));
        tv rows = tm_gets(self, "rows");
        tv r[TM_MAXRET];
        tm_method(tm_gets(self, "jobs"), "prepare", 6, A(rows, N(1), N((double)tm_len(rows)), key, E("engine"), N(now / 1000)), r);
        tv event = r[1];
        if (tm_truthy(event))
        {
            TM_CALL(report, S("skin_preview.status"), event);
            TM_CALL(report, S("skin_preview.category"), tm_gets(E("category"), "category"));
        }
        TM_CALL(report, S("skin_preview.batch"), CAT(N(tm_num(E("batch")) + 1), S("/"), E("batches"), S("; jobs="), N((double)tm_len(rows))));
        if (!tm_truthy(tm_gets(tm_gets(self, "jobs"), "group")))
        {
            tm_sets(self, "status", S("Preview unavailable"));
            tm_sets(self, "revision", N(tm_num(tm_gets(self, "revision")) + 1));
        }
    }
    tv jobs = tm_gets(self, "jobs");
    tv r[TM_MAXRET];
    tm_method(jobs, "poll", 1, A(N(now / 1000)), r);
    tv changed = r[0], event = r[1];
    if (!tm_eq(tm_gets(jobs, "wait_state"), tm_gets(self, "wait_state")))
    {
        tm_sets(self, "wait_state", tm_gets(jobs, "wait_state"));
        if (!tm_isnil(tm_gets(self, "wait_state"))) TM_CALL(report, S("skin_preview.wait_state"), tm_gets(self, "wait_state"));
    }
    if (tm_truthy(event)) TM_CALL(report, S("skin_preview.status"), event);
    /* A pool/manager loss can occur before any image existed, so its clear() returns false. Still end the loading
     * indication. */
    if (tm_truthy(changed) || (tm_truthy(event) && !tm_truthy(tm_gets(jobs, "group"))))
    {
        tm_sets(self, "revision", N(tm_num(tm_gets(self, "revision")) + 1));
        tm_sets(self, "status", S(tm_truthy(tm_gets(jobs, "group")) && tm_truthy(tm_gets(jobs, "ready")) ? "Preview" : "Preview unavailable"));
    }
    return 0;
}

static int Step(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = E("self");
    double now = tm_num(ARG(1));
    tv state = ARG(2), saved_skins = ARG(3);
    double capacity = tm_num(tm_gets(dk_pv_thumbnails_table(), "skin_capacity"));
    tv category = NIL;
    if (tm_truthy(tm_gets(state, "visible")) && !tm_truthy(tm_gets(state, "collapsed")) && tm_eqs(tm_gets(state, "editor"), "skins"))
    {
        TM_IPAIRS(tm_or(tm_gets(state, "skin_catalog"), tm_tab()), i, row)
        {
            if (tm_eq(tm_gets(row, "category"), tm_gets(state, "skin_category"))) { category = row; break; }
        }
    }
    if (!tm_truthy(category))
    {
        if (tm_truthy(tm_gets(self, "key"))) tm_method(self, "close", 0, NULL, NULL);
        return 0;
    }
    if (tm_truthy(tm_gets(self, "disabled"))) return 0;
    tv choices = tm_gets(category, "choices");
    double page = fmin(tm_num(tm_or(tm_gets(state, "skin_page"), N(1))), fmax(1, ceil((double)tm_len(choices) / 7)));
    double first = (page - 1) * 7 + 1;
    tv rows = tm_tab();
    tv key = tm_tab();
    tm_push(key, tm_tostring(tm_gets(category, "category")));
    tv wanted = NIL, hovered = NIL;
    tv saved = tm_truthy(saved_skins) ? tm_geti(saved_skins, tm_num(tm_gets(category, "category")) + 1) : saved_skins;
    for (double i = first; i <= fmin(first + 6, (double)tm_len(choices)); i++)
    {
        tv choice = tm_geti(choices, i);
        tv id = tm_gets(choice, "id");
        tv item = tm_tonumber_base(tm_sub1(id, 3), 16);
        tm_push(key, id);
        if (!tm_numeq(item, 0))
            tm_push(rows, T("id", id, "item_id", item, "preview_type", N(4), "skin_category", tm_gets(category, "category")));
        /* Match Panel's displayed image: hovered, then saved, then first visible choice. Default paint remains a deliberate
         * empty preview. */
        if (!tm_truthy(wanted) || tm_eq(id, saved)) wanted = id;
        if (tm_eq(tm_gets(state, "hover"), CAT(S("skin:pick:"), id))) hovered = id;
    }
    wanted = tm_or(hovered, wanted);
    double wanted_index = 1;
    TM_IPAIRS(rows, k, row) { if (tm_eq(tm_gets(row, "id"), wanted)) { wanted_index = k; break; } }
    double batch = floor((wanted_index - 1) / capacity);
    tm_push(key, CAT(S("batch"), N(batch)));
    double batches = fmax(1, ceil((double)tm_len(rows) / capacity));
    tv subset = tm_tab();
    for (double i = batch * capacity + 1; i <= fmin((batch + 1) * capacity, (double)tm_len(rows)); i++) tm_push(subset, tm_geti(rows, i));
    rows = subset;
    tv keys = tm_tconcat(key, ":", 1, -1);
    if (!tm_eq(keys, tm_gets(self, "key")))
    {
        tm_method(self, "close", 0, NULL, NULL);
        tm_sets(self, "key", keys);
        tm_sets(self, "rows", rows);
        tm_sets(self, "started", B(0));
        tm_sets(self, "due", N(fmax(now + 350, tm_num(tm_gets(self, "next_start")))));
        tm_sets(self, "status", S(tm_len(rows) > 0 ? "Preview loading" : "No preview for the default paint"));
    }
    if (tm_len(tm_gets(self, "rows")) == 0 || now < tm_num(tm_gets(self, "due"))) return 0;
    tv body = tm_copy(env);
    tm_sets(body, "now", N(now));
    tm_sets(body, "key", keys);
    tm_sets(body, "batch", N(batch));
    tm_sets(body, "batches", N(batches));
    tm_sets(body, "category", category);
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_fn(StepBody, body), 0, NULL, r, &n))
    {
        tm_method(self, "close", 0, NULL, NULL);
        tm_sets(self, "disabled", B(1));
        tm_sets(self, "status", S("Preview unavailable"));
        TM_CALL(E("report"), S("skin_preview.error"), tm_tostring(r[0]));
    }
    return 0;
}

TM_EXPORT(DK_SkinPreviews_new)
{
    tv context = ARG(0), engine = ARG(1), report = ARG(2), clear_gui = ARG(3);
    tv self = T("revision", N(0), "status", S("Preview loading"), "next_start", N(0));
    tv api = T("ffi", tm_gets(context, "ffi"), "kernel", tm_gets(context, "kernel"));
    tv env = T("self", self, "context", context, "engine", engine, "report", report, "clear_gui", clear_gui, "api", api);
    tm_sets(api, "check", tm_fn(ApiCheck, env));
    tm_sets(api, "read", tm_fn(ApiRead, env));
    tm_sets(self, "close", tm_fn(Close, env));
    tm_sets(self, "get", tm_fn(Get, env));
    tm_sets(self, "step", tm_fn(Step, env));
    RET1(self);
}
