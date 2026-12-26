/* SkinPreviews' nested Thumbnails (original lines 6521-6710): one group of the game's thumbnail renderer for the
 * visible album page. Jobs are submitted to the native renderer, polled until their group is ready, and each ready job
 * becomes an `art` record whose bind() hands the atlas to PreviewBinding.
 *
 * prepare() first checks the engine for Material.set_resource (the original's `api_unavailable` branch): a HellForge
 * C mod has no Stingray Lua engine, so with the engine absent (NIL, or a table without Material.set_resource) it
 * returns false, 'api_unavailable' before any native job exists, as the original did on an engine without it. The
 * rest is translated in full; the ffi buffers (config, each job's 88-byte descriptor, the uv floats) are collected
 * blocks whose addresses are passed to the natives. */
#include "dk_pv.h"

#include <math.h>
#include <string.h>

static tv thumbsM;
tv dk_pv_thumbnails_table(void)
{
    if (!tm_istab(thumbsM))
        thumbsM = T("enabled", B(1), "resource", S("thumbnail_canvas"), "poll_interval", N(0.2), "watch_interval", N(1), "timeout", N(12),
                    "skin_capacity", N(4));
    return thumbsM;
}
#define MF(k) tm_gets(dk_pv_thumbnails_table(), (k))

static double U32(tv s, double o) { return tm_num(X1(DK_Native_u32, s, N(o))); }
static tv Pack(double n) { return X1(DK_Native_pack, N(n)); }
static tv Invalid(void) { return CAT(Pack(4294967295.0), Pack(0)); }
static int ModelType(tv t) { return tm_isnum(t) && (t.n == 1 || t.n == 3 || t.n == 4); }

/* env: self, n, api, context, allocate, generate, enqueue_skin, submit, release, uv */
#define E(k) tm_gets(env, (k))
#define SELF() E("self")
static tv NGet(tv env, double at, double len) { return tm_call1(tm_gets(E("n"), "get"), 2, A(N(at), N(len))); }

static double Manager(tv env)
{
    tv thumbnail = tm_path(E("context"), "targets", "thumbnail", NULL);
    if (!tm_truthy(thumbnail)) tm_error("assertion failed!");
    return tm_num(tm_call1(tm_gets(E("n"), "ptr"), 1, A(N(tm_num(tm_gets(E("context"), "base")) + tm_num(thumbnail)))));
}
static int ManagerFn(tv env, int argc, const tv* argv, tv* rets) { RET1(N(Manager(env))); }

static int Owns(tv env, double m, double g)
{
    tv self = SELF();
    if (!tm_truthy(tm_gets(self, "submitted"))) return 1;
    tv jobs = tm_gets(self, "jobs");
    if (U32(NGet(env, m + g * 0x718 + 0x72c, 4), 0) != (double)tm_len(jobs)) return 0;
    TM_IPAIRS(jobs, i, j)
    {
        tv token = NGet(env, m + g * 0x718 + tm_num(tm_gets(j, "index")) * 0x78 + 0x38, 8);
        if (!tm_eq(token, tm_gets(j, "token")) && !tm_eq(token, Invalid())) return 0;
    }
    return 1;
}

static int Clear(tv env)
{
    int changed = 0;
    TM_IPAIRS(tm_gets(SELF(), "jobs"), i, j)
    {
        tv row = tm_gets(j, "row");
        if (tm_truthy(tm_gets(row, "thumbnail"))) { changed = 1; tm_sets(row, "thumbnail", NIL); }
        tm_sets(j, "art", NIL);
    }
    return changed;
}

static int Close(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = SELF(), release_allowed = ARG(1);
    Clear(env);
    if (tm_truthy(tm_gets(self, "group")))
    {
        tv old = tm_gets(self, "group");
        tm_sets(self, "group", NIL);
        /* Never release through a manager destroyed by a UI transition. */
        tv r[TM_MAXRET];
        int nr;
        int ok = tm_pcall(tm_fn(ManagerFn, env), 0, NULL, r, &nr);
        if (!tm_isfalse(release_allowed) && ok && tm_eq(r[0], tm_gets(self, "manager")) &&
            U32(NGet(env, r[0].n + old.n * 0x718 + 0x728, 4), 0) != 0 && Owns(env, r[0].n, old.n))
        {
            tm_call(tm_gets(E("n"), "verify"), 0, NULL, NULL);
            tm_call(E("release"), 2, A(r[0], old), NULL);
        }
    }
    tm_sets(self, "jobs", tm_tab());
    tm_sets(self, "key", NIL);
    tm_sets(self, "resource", NIL);
    tm_sets(self, "ready", B(0));
    tm_sets(self, "next_poll", N(0));
    tm_sets(self, "submitted", B(0));
    tm_sets(self, "wait_state", NIL);
    return 0;
}

static int Attach(tv env, int argc, const tv* argv, tv* rets)
{
    /* Fresh ownership tables do not require regenerating unchanged models. */
    tv rows = ARG(1);
    double first = tm_num(ARG(2)), last = tm_num(ARG(3));
    tv by_id = tm_tab();
    int changed = 0;
    for (double i = first; i <= fmin(last, (double)tm_len(rows)); i++)
    {
        tv row = tm_geti(rows, i);
        tm_set(by_id, tm_gets(row, "id"), row);
    }
    TM_IPAIRS(tm_gets(SELF(), "jobs"), k, j)
    {
        tv row = tm_get(by_id, tm_gets(j, "id"));
        if (tm_truthy(row) && tm_eq(tm_gets(row, "item_id"), tm_gets(j, "item")) && !tm_eq(row, tm_gets(j, "row")))
        {
            tm_sets(tm_gets(j, "row"), "thumbnail", NIL);
            tm_sets(j, "row", row);
            tm_sets(row, "thumbnail", tm_gets(j, "art"));
            changed = 1;
        }
    }
    RET1(B(changed));
}

static double Ptr(void* p) { return (double)(uintptr_t)p; }

static int Prepare(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = SELF();
    tv rows = ARG(1), key = ARG(4), e = ARG(5);
    double first = tm_num(ARG(2)), last = tm_num(ARG(3));
    if (!tm_truthy(MF("enabled"))) { tm_method(self, "close", 0, NULL, NULL); RET2(B(0), S("disabled")); }
    if (tm_eq(key, tm_gets(self, "key"))) return tm_method(self, "attach", 3, A(rows, ARG(2), ARG(3)), rets);
    tm_method(self, "close", 0, NULL, NULL);
    tm_sets(self, "key", key);
    double now = tm_truthy(ARG(6)) ? tm_num(ARG(6)) : 0;
    /* the C build's engine (NIL) has no Material.set_resource (see the file comment) */
    tv material = tm_istab(e) ? tm_gets(e, "Material") : NIL;
    if (!tm_truthy(material) || !tm_truthy(tm_gets(material, "set_resource"))) RET2(B(0), S("api_unavailable"));
    tv candidates = tm_tab();
    for (double i = first; i <= fmin(last, (double)tm_len(rows)); i++)
    {
        tv row = tm_geti(rows, i);
        if (tm_truthy(tm_gets(row, "item_id")) && ModelType(tm_gets(row, "preview_type"))) tm_push(candidates, row);
    }
    if (tm_len(candidates) == 0) RET2(B(0), S("static_only"));
    double skins = 0;
    TM_IPAIRS(candidates, k, row) { if (tm_numeq(tm_gets(row, "preview_type"), 4)) skins++; }
    if (skins > tm_num(MF("skin_capacity"))) RET2(B(0), S("skin_batch_limit"));
    /* Resolve the bridge before allocating jobs. A missing binding leaves the album on static art without generating
     * unusable models. */
    if (!tm_truthy(tm_gets(self, "binding"))) tm_sets(self, "binding", X1(DK_PreviewBinding_new, E("api"), E("context"), e));
    tm_call(tm_gets(E("n"), "verify"), 0, NULL, NULL);
    double m = Manager(env);
    double cols = U32(NGet(env, m + 0x2b5c, 4), 0), height = U32(NGet(env, m + 0x2b60, 4), 0);
    if (cols < 1 || height < 1 || cols * height > 15 || (double)tm_len(candidates) > cols * height) RET2(B(0), S("layout_unavailable"));
    int free_ = 0;
    for (int i = 0; i <= 5; i++)
        if (U32(NGet(env, m + i * 0x718 + 0x728, 4), 0) == 0) { free_ = 1; break; }
    if (!free_) RET2(B(0), S("pool_busy"));
    double group = tm_num(TM_CALL0(E("allocate")));
    if (!(group >= 0 && group < 6)) tm_error("thumbnail_group_invalid");
    tm_sets(self, "group", N(group));
    tm_sets(self, "manager", N(m));
    tm_sets(self, "deadline", N(now + tm_num(MF("timeout"))));
    unsigned char* config = (unsigned char*)tm_raw_new(80);
    double count = 0;
    TM_IPAIRS(candidates, c, row)
    {
        /* Retain an individual descriptor for each job, matching the native caller's layout. The binding guard reads 0x58
         * bytes. */
        unsigned char* out = (unsigned char*)tm_raw_new(88);
        memset(config, 0, 80);
        tv place = CAT(Pack(tm_fmod_lua(count, cols)), Pack(floor(count / cols)), Pack(1), Pack(1));
        memcpy(config + 0x3c, tm_cstr(place), 16);
        tv category = tm_gets(row, "skin_category");
        if (!tm_isnil(category))
        {
            /* Match the native vehicle branch (thumb_skin_call proof). Reward generation expects an inventory offer ID, not
             * a saved paint ID, and resolves shared paints to the first vehicle. Supply the exact category + paint to its
             * renderer. */
            if (!(tm_isnum(category) && category.n == floor(category.n) && category.n >= 0 && category.n < 12)) tm_error("thumbnail_skin_category");
            tv head = CAT(Pack(tm_num(tm_gets(row, "item_id"))), Pack(category.n));
            memcpy(config, tm_cstr(head), 8);
            memcpy(config + 0x4c, tm_cstr(Pack(5)), 4);
            double index = tm_num(tm_call1(E("enqueue_skin"), 3, A(NIL, N(group), N(Ptr(config)))));
            memcpy(out + 8, tm_cstr(Pack(3)), 4);
            tv slot = CAT(Pack(group), Pack(index));
            memcpy(out + 0x3c, tm_cstr(slot), 8);
            out[0x44] = 1;
        }
        else tm_call(E("generate"), 5, A(tm_gets(row, "item_id"), N(group), N(Ptr(config)), N(Ptr(out)), B(1)), NULL);
        tv data = SL(out, 80);
        double kind = U32(data, 8);
        if (kind == 3)
        {
            double owner = U32(data, 0x3c), index = U32(data, 0x40);
            if (!(owner == group && index == count && index < 15)) tm_error("thumbnail_job_invalid");
            tv token = NGet(env, m + group * 0x718 + index * 0x78 + 0x38, 8);
            tm_push(tm_gets(self, "jobs"), T("row", row, "id", tm_gets(row, "id"), "item", tm_gets(row, "item_id"), "index", N(index), "descriptor",
                                            tm_rawv(out), "token", token));
            count++;
        }
        /* Static images, palette masks and swatches keep their existing renderer. In particular, masks must never use an RGB
         * shader. */
    }
    if (count == 0)
    {
        tm_method(self, "close", 0, NULL, NULL);
        tm_sets(self, "key", key);
        RET2(B(0), S("no_models"));
    }
    tm_sets(self, "submitted", B(1));
    tm_call(E("submit"), 2, A(NIL, N(group)), NULL);
    RET2(B(0), CAT(S("submitted; jobs="), N(count), S("; group="), N(group)));
}

/* art.bind(engine, gui, material); env: self, g, m, job, art, snapshot */
static int ArtBind(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = SELF();
    if (!(tm_eq(tm_gets(self, "group"), E("g")) && tm_eq(tm_gets(self, "manager"), E("m")) && tm_eq(tm_gets(E("job"), "art"), E("art"))))
        tm_error("thumbnail_binding_expired");
    /* The descriptor buffer stays alive with the job. Native manager, resource, group and slot are rechecked by bind. */
    return tm_method(tm_gets(self, "binding"), "bind", 4, A(ARG(0), ARG(1), ARG(2), E("snapshot")), rets);
}

static int Poll(tv env, int argc, const tv* argv, tv* rets)
{
    tv self = SELF();
    double now = tm_truthy(ARG(1)) ? tm_num(ARG(1)) : 0;
    if (!tm_truthy(tm_gets(self, "group")) || now < tm_num(tm_gets(self, "next_poll"))) RET1(B(0));
    tm_sets(self, "next_poll", N(now + tm_num(tm_truthy(tm_gets(self, "ready")) ? MF("watch_interval") : MF("poll_interval"))));
    tv r[TM_MAXRET];
    int nr;
    int ok = tm_pcall(tm_fn(ManagerFn, env), 0, NULL, r, &nr);
    if (!ok || !tm_eq(r[0], tm_gets(self, "manager"))) { tm_sets(self, "group", NIL); RET2(B(Clear(env)), S("manager_changed")); }
    double m = r[0].n;
    double selfgroup = tm_num(tm_gets(self, "group"));
    double group = m + selfgroup * 0x718;
    double state = U32(NGet(env, group + 0x728, 4), 0);
    tm_sets(self, "wait_state", N(state));
    if (state != 8)
    {
        if (tm_truthy(tm_gets(self, "ready"))) { tm_sets(self, "group", NIL); RET2(B(Clear(env)), S("group_invalidated")); }
        if (now >= tm_num(tm_gets(self, "deadline")))
        {
            tm_method(self, "close", 0, NULL, NULL);
            RET2(B(1), S("timeout")); /* no automatic retries */
        }
        RET1(B(0));
    }
    if (!Owns(env, m, selfgroup)) { tm_sets(self, "group", NIL); RET2(B(Clear(env)), S("group_replaced")); }
    tv resource = NGet(env, m + 0x2b68, 16);
    if (tm_truthy(tm_gets(self, "ready")) && tm_eq(resource, tm_gets(self, "resource"))) RET1(B(0));
    double pointer = U32(resource, 0) + U32(resource, 4) * 4294967296.0;
    if (pointer < 65536 || pointer >= 140737488355328.0)
    {
        if (now >= tm_num(tm_gets(self, "deadline"))) { tm_method(self, "close", 0, NULL, NULL); RET2(B(1), S("resource_unavailable")); }
        RET1(B(Clear(env)));
    }
    float size[2];
    memcpy(size, tm_cstr(resource) + 8, 8);
    double aw = size[0], ah = size[1];
    if (!(aw > 0 && ah > 0 && aw <= 32768 && ah <= 32768)) tm_error("thumbnail_dimensions_invalid");
    float* out = (float*)tm_raw_new(16);
    double valid = 0;
    tv jobs = tm_gets(self, "jobs");
    TM_IPAIRS(jobs, i, job)
    {
        double index = tm_num(tm_gets(job, "index"));
        /* Native thumb_global also checks this sentinel, not just state 8. */
        if (!tm_eq(NGet(env, group + index * 0x78 + 0x38, 8), Invalid()))
        {
            tm_call(tm_gets(E("n"), "verify"), 0, NULL, NULL);
            tm_call(E("uv"), 4, A(NIL, N(Ptr(out)), N(selfgroup), N(index)), NULL);
            double c[4] = {out[0], out[1], (double)out[0] + (double)out[2], (double)out[1] + (double)out[3]};
            for (int k = 0; k < 4; k++)
                if (!(c[k] == c[k] && c[k] >= 0 && c[k] <= 1)) tm_error("thumbnail_uv_invalid");
            double aspect = aw * fabs(c[2] - c[0]) / (ah * fabs(c[3] - c[1]));
            if (!(aspect > 0 && aspect < 100)) tm_error("thumbnail_aspect_invalid");
            double g = selfgroup;
            tv descriptor = tm_gets(job, "descriptor");
            tv snapshot = T("manager", N(m), "resource", N(pointer), "preview",
                            T("at", N(Ptr(tm_rawp(descriptor))), "group", N(g), "index", N(index), "token", tm_gets(job, "token")));
            tv art = T("render_resource", MF("resource"), "native_ready", B(1), "uv", ARR(N(c[0]), N(c[1]), N(c[2]), N(c[3])), "aspect", N(aspect));
            tm_sets(art, "bind", tm_fn(ArtBind, T("self", self, "g", N(g), "m", N(m), "job", job, "art", art, "snapshot", snapshot)));
            tm_sets(job, "art", art);
            tm_sets(tm_gets(job, "row"), "thumbnail", art);
            valid++;
        }
        else { tm_sets(job, "art", NIL); tm_sets(tm_gets(job, "row"), "thumbnail", NIL); }
    }
    tv event = S(tm_truthy(tm_gets(self, "ready")) ? "atlas_rebound" : "ready");
    tm_sets(self, "ready", B(1));
    tm_sets(self, "resource", resource);
    RET2(B(1), CAT(event, S("; models="), N(valid), S("/"), N((double)tm_len(jobs)), S("; atlas="), N(aw), S("x"), N(ah)));
}

TM_EXPORT(DK_Thumbnails_new)
{
    tv api = ARG(0), context = ARG(1);
    tv n = X1(DK_Native_new, api, context);
    tv self = T("jobs", tm_tab(), "next_poll", N(0));
    tv env = T("self", self, "n", n, "api", api, "context", context);
    tv fn = tm_gets(n, "fn");
    tm_sets(env, "allocate", tm_call1(fn, 2, A(S("thumb_allocate"), S("int (*)(void)"))));
    tm_sets(env, "generate", tm_call1(fn, 2, A(S("thumb_generate"), S("void (*)(uint32_t,uint32_t,void *,void *,bool)"))));
    tm_sets(env, "enqueue_skin", tm_call1(fn, 2, A(S("thumb_enqueue"), S("uint32_t (*)(void *,uint32_t,void *)"))));
    tm_sets(env, "submit", tm_call1(fn, 2, A(S("thumb_submit"), S("void (*)(void *,uint32_t)"))));
    tm_sets(env, "release", tm_call1(fn, 2, A(S("thumb_release"), S("void (*)(void *,uint32_t)"))));
    tm_sets(env, "uv", tm_call1(fn, 2, A(S("thumb_uv"), S("void *(*)(void *,float *,uint32_t,uint32_t)"))));
    tm_sets(self, "close", tm_fn(Close, env));
    tm_sets(self, "attach", tm_fn(Attach, env));
    tm_sets(self, "prepare", tm_fn(Prepare, env));
    tm_sets(self, "poll", tm_fn(Poll, env));
    RET1(self);
}
