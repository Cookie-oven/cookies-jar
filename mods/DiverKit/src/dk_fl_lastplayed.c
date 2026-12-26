/* LastPlayed (original lines 5948-6123): read-only deployment observation. A verified apply is merely a candidate;
 * only mission mode with the loadout screen gone can commit its stable ID. */
#include "dk_fl.h"

#include <stdio.h>
#include <string.h>

static tv Encoded(tv value) { return dk_json_encode(tm_isnil(value) ? dk_json_null() : value); }
static tv Preset(tv db, tv id)
{
    TM_IPAIRS(tm_gets(db, "presets"), i, p)
    {
        (void)i;
        if (tm_eq(tm_gets(p, "id"), id)) return p;
    }
    return NIL;
}
static tv Definition(tv p) { return dk_json_encode(T("loadout", tm_gets(p, "loadout"), "fields", tm_gets(p, "apply_fields"))); }

/* readers(context) */
typedef struct Rd { tv context, spans; } Rd;
static Rd RdNew(tv context) { Rd r = {context, tm_tab()}; return r; }
static tv RRead(Rd* r, double at, double n)
{
    tv b = dk_read(N(at), n);
    if (!tm_truthy(b)) tm_error("Deployment data unavailable");
    if (!((double)tm_slen(b) == n)) tm_error("Partial deployment data");
    tm_push(r->spans, ARR(N(at), N(n), b));
    return b;
}
static double RU32(Rd* r, double at)
{
    tv v = dk_u32(RRead(r, at, 4), 0);
    if (!tm_truthy(v)) tm_error("Invalid deployment value");
    return tm_num(v);
}
static double RPointer(Rd* r, double at)
{
    tv v = dk_pointer(RRead(r, at, 8), 0);
    if (!tm_truthy(v)) tm_error("Deployment pointer unavailable");
    return tm_num(v);
}
static double RGlobal(Rd* r, double rva) { return tm_num(fl_global(r->context, rva)); }
static void RCheck(Rd* r)
{
    TM_IPAIRS(r->spans, i, v)
    {
        (void)i;
        if (!tm_eq(dk_read(tm_geti(v, 1), tm_num(tm_geti(v, 2))), tm_geti(v, 3))) tm_error("Deployment changed during sample");
    }
}

TM_EXPORT(DK_LastPlayed_mode)
{
    /* Guard this optional observer independently; never call a native function. */
    tv context = ARG(0);
    int proven = 0;
    TM_IPAIRS(tm_gets(tm_gets(context, "compat"), "proofs"), i, p)
    {
        (void)i;
        if (tm_eqs(tm_gets(p, "name"), "last_played_mission_mode"))
        {
            tv bytes = tm_gets(p, "bytes");
            if (!tm_eq(dk_read(N(tm_num(tm_gets(context, "game")) + tm_num(tm_gets(p, "rva"))), (double)tm_slen(bytes)), bytes))
                tm_error("Deployment mode evidence changed");
            proven = 1;
            break;
        }
    }
    if (!proven) tm_error("Deployment mode unresolved");
    Rd r = RdNew(context);
    double mode = RU32(&r, RPointer(&r, RGlobal(&r, 0x3326340)) + 0xac21c);
    RCheck(&r);
    RET1(N(mode));
}

TM_EXPORT(DK_LastPlayed_identity)
{
    Rd r = RdNew(ARG(0));
    tv peer = RRead(&r, RPointer(&r, RGlobal(&r, 0x347cef0)) + 0xb398, 8);
    if (fl_zero8(peer)) tm_error("Local player unavailable");
    RCheck(&r);
    RET1(peer);
}

TM_EXPORT(DK_LastPlayed_mission_matches)
{
    tv context = ARG(0), candidate = ARG(1);
    Rd r = RdNew(context);
    tv peer = RRead(&r, RPointer(&r, RGlobal(&r, 0x347cef0)) + 0xb398, 8);
    if (!tm_eq(peer, tm_gets(candidate, "peer"))) RET1(B(0));
    double players = RPointer(&r, RGlobal(&r, 0x347ce50));
    double count = RU32(&r, players + 0x2d200);
    if (!(count >= 1 && count <= 32)) tm_error("Player records unavailable");
    double payload = 0;
    int have = 0;
    for (double i = 0; i <= count - 1; i++)
    {
        double at = players + i * 0x1690;
        if (tm_eq(RRead(&r, at, 8), peer))
        {
            if (have) tm_error("Ambiguous local player");
            payload = at + 0x38, have = 1;
        }
    }
    if (!have) tm_error("Local mission equipment unavailable");
    tv fields = tm_gets(candidate, "fields"), snapshot = tm_gets(candidate, "snapshot");
    tv values = tm_tab();
    /* the original iterates pairs() of this table (hash order); the result does not depend on the order */
    static const char* const names[12] = {"primary", "pistol", "grenade", "body_type", "helmet", "cape", "armor", "booster", "voice_pack",
                                          "victory_pose", "player_card", "title"};
    static const int offsets[12] = {0, 0x60, 0xc0, 0x120, 0x124, 0x128, 0x12c, 0x130, 0x134, 0x138, 0x13c, 0x144};
    for (int k = 0; k < 12; k++)
        if (tm_truthy(tm_gets(fields, names[k])) && !tm_isnil(tm_gets(snapshot, names[k])))
        {
            char b[16];
            snprintf(b, sizeof b, "0x%08X", (unsigned)RU32(&r, payload + offsets[k]));
            tm_sets(values, names[k], S(b));
        }
    if (tm_truthy(tm_gets(values, "voice_pack")) && tm_byte(RRead(&r, payload + 0x148, 1), 1) == 1) tm_sets(values, "voice_pack", S("random"));
    if (tm_truthy(tm_gets(fields, "vehicle_skins")) && tm_truthy(tm_gets(snapshot, "vehicle_skins")))
    {
        if (RU32(&r, payload + 0x14c) != 12) tm_error("Unknown mission paint layout");
        tv skins = dk_json_array(NIL);
        for (int i = 1; i <= 12; i++)
        {
            char b[16];
            snprintf(b, sizeof b, "0x%08X", (unsigned)RU32(&r, payload + 0x14c + i * 4));
            tm_seti(skins, i, S(b));
        }
        tm_sets(values, "vehicle_skins", skins);
    }
    TM_PAIRS(values, name, value)
        if (!tm_eq(dk_json_encode(value), dk_json_encode(tm_get(snapshot, name)))) RET1(B(0));
    if (tm_truthy(tm_gets(fields, "stratagems")))
    {
        /* Session payload includes mission-issued calls as well as selected calls. Check multiplicity, not array
         * position; UI order was captured at apply. */
        double n = RU32(&r, payload + 0x788);
        if (!(n <= 32)) tm_error("Mission stratagem count rejected");
        tv have_ = tm_tab();
        double scount = tm_num(tm_gets(tm_gets(context, "compat"), "stratagem_count"));
        for (double i = 0; i <= n - 1; i++)
        {
            double en = RU32(&r, payload + 0x188 + i * 0x30);
            if (!(en < scount)) tm_error("Mission stratagem enum rejected");
            tm_set(have_, N(en), N(tm_numor(tm_get(have_, N(en)), 0) + 1));
        }
        TM_IPAIRS(tm_gets(snapshot, "stratagems"), i, v)
        {
            (void)i;
            tv en = tm_gets(v, "enum");
            if (!tm_numeq(en, 0))
            {
                tv h = tm_get(have_, en);
                if (!tm_truthy(h) || tm_num(h) < 1) RET1(B(0));
                tm_set(have_, en, N(tm_num(h) - 1));
            }
        }
    }
    if (tm_truthy(tm_gets(fields, "primary")) && tm_truthy(tm_gets(snapshot, "primary_mod_slot")) &&
        !tm_truthy(X1(DK_WeaponMods_mission_matches, context, N(payload), snapshot)))
        RET1(B(0));
    RCheck(&r);
    RET1(B(1));
}

/* ---- the observer ----------------------------------------------------------------------------------------------- */
typedef struct LP { tv context, store, report; } LP;
#define LPENV LP* m = (LP*)tm_rawp(env); tv self = ARG(0)
#define G(k) tm_gets(self, k)
#define SET(k, v) tm_sets(self, k, v)
static void Report(LP* m, const char* key, tv value) { TM_CALL(m->report, S(key), value); }
static tv Settings(LP* m) { return DK_CALLT(dk_model_table(), "settings", tm_gets(m->store, "db")); }

FL_FN(CancelAuto) { tm_sets(ARG(0), "spent", B(1)); RET0(); }
FL_FN(ClearCandidate) { tm_sets(ARG(0), "candidate", NIL); RET0(); }

FL_FN(Accepted)
{
    LPENV;
    tv id = ARG(1), snapshot = ARG(2);
    SET("candidate", NIL);
    tv p = Preset(tm_gets(m->store, "db"), id);
    if (!tm_truthy(p) || !tm_truthy(snapshot) || !tm_truthy(G("scope"))) RET0();
    tv Model = dk_model_table();
    tv fields = DK_CALLT(Model, "mask", tm_gets(p, "apply_fields"), S("apply"));
    tv loadout = tm_gets(p, "loadout");
    TM_PAIRS(fields, k, v)
    {
        (void)v;
        if (tm_isnil(tm_get(loadout, k))) tm_set(fields, k, B(0));
    }
    if (!tm_truthy(DK_CALLT(Model, "any", fields, loadout))) RET0();
    if (tm_truthy(tm_gets(fields, "stratagems")))
        TM_IPAIRS(tm_gets(snapshot, "stratagems"), i, v)
        {
            (void)i;
            if (tm_numeq(tm_gets(v, "enum"), 0)) RET0();
        }
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_export_fn(DK_LastPlayed_identity), 1, &m->context, r, &n)) { Report(m, "last_played.capture_error", r[0]); RET0(); }
    tv peer = r[0];
    tv candidate = T("id", id, "snapshot", DK_CALLT(Model, "copy_snapshot", snapshot), "fields", fields, "peer", peer, "definition", Definition(p));
    SET("candidate", candidate);
    if (tm_truthy(tm_gets(fields, "primary")))
    {
        tv slot = tm_gets(loadout, "primary_mod_slot");
        tm_sets(tm_gets(candidate, "snapshot"), "primary_mod_slot", tm_truthy(slot) ? slot : N(1));
    }
    Report(m, "last_played.candidate", id);
    RET0();
}

FL_FN(Sample)
{
    LPENV;
    tv snapshot = ARG(1);
    tv c = G("candidate");
    if (!tm_truthy(c) || !tm_truthy(snapshot)) RET0();
    tv cs = tm_gets(c, "snapshot");
    TM_PAIRS(tm_gets(c, "fields"), k, on)
        if (tm_truthy(on) && !tm_isnil(tm_get(cs, k)) && !tm_eq(Encoded(tm_get(cs, k)), Encoded(tm_get(snapshot, k))))
        {
            SET("candidate", NIL);
            Report(m, "last_played.candidate_cleared", S("equipment_changed"));
            RET0();
        }
    if (tm_truthy(tm_gets(tm_gets(c, "fields"), "armor")) && !tm_eq(Encoded(tm_gets(cs, "transmog")), Encoded(tm_gets(snapshot, "transmog"))))
    {
        SET("candidate", NIL);
        Report(m, "last_played.candidate_cleared", S("transmog_changed"));
    }
    RET0();
}

FL_FN(Observe)
{
    LPENV;
    tv scope = ARG(1);
    double now = tm_num(ARG(2));
    if (!tm_eq(scope, G("scope")))
    {
        if (tm_truthy(scope))
        {
            /* A single failed registry read must not reapply a preset. */
            if (!tm_eq(scope, G("previous_scope")) || !tm_truthy(G("left")) || now - tm_num(G("left")) >= 1500)
            {
                SET("candidate", NIL), SET("mission_since", NIL), SET("entered", NIL);
                SET("spent", tm_not(tm_gets(Settings(m), "auto_apply_last_played")));
                SET("auto_id", tm_gets(Settings(m), "last_played_preset_id"));
            }
        }
        else SET("left", N(now)), SET("previous_scope", G("scope"));
        SET("scope", scope);
    }
    if (now < tm_num(G("next_poll"))) RET0();
    SET("next_poll", N(now + 500));
    /* A few small guarded reads per half second; no catalogs or GUI work. */
    tv r[TM_MAXRET];
    int n;
    if (!tm_pcall(tm_export_fn(DK_LastPlayed_mode), 1, &m->context, r, &n))
    {
        tv why = tm_tostring(r[0]);
        if (!tm_eq(G("error"), why)) { SET("error", why); Report(m, "last_played.observer_error", r[0]); }
        SET("mission_since", NIL);
        RET0();
    }
    tv mode = r[0];
    SET("error", NIL);
    if (!tm_eq(G("mode"), mode)) { SET("mode", mode); Report(m, "last_played.game_mode", mode); }
    if (tm_truthy(scope) || !tm_numeq(mode, 4) || !tm_truthy(G("candidate"))) { SET("mission_since", NIL); RET0(); }
    if (!tm_truthy(G("left")) || now - tm_num(G("left")) > 120000) { SET("candidate", NIL); RET0(); }
    tv p = Preset(tm_gets(m->store, "db"), tm_gets(G("candidate"), "id"));
    if (!tm_truthy(p) || !tm_eq(Definition(p), tm_gets(G("candidate"), "definition"))) { SET("candidate", NIL); RET0(); }
    if (!tm_truthy(G("mission_since"))) SET("mission_since", N(now));
    double since = tm_num(G("mission_since"));
    if (now - since < 2000) RET0();
    int matched = tm_pcall(tm_export_fn(DK_LastPlayed_mission_matches), 2, A(m->context, G("candidate")), r, &n);
    tv why = r[0];
    if (matched && tm_truthy(why))
    {
        tv id = tm_gets(G("candidate"), "id");
        SET("candidate", NIL);
        tv s[TM_MAXRET];
        tm_method(m->store, "remember_played", 1, A(id), s);
        Report(m, "last_played.mission_confirmed", id);
        Report(m, "last_played.saved", s[0]);
        if (!tm_truthy(s[0])) Report(m, "last_played.save_error", s[1]);
    }
    else if (now - since >= 30000)
    {
        SET("candidate", NIL);
        Report(m, "last_played.not_remembered", matched ? S("mission_equipment_changed") : tm_tostring(why));
    }
    RET0();
}

FL_FN(Due)
{
    LPENV;
    double now = tm_num(ARG(1));
    tv ready = ARG(2);
    if (tm_truthy(G("spent")) || !tm_truthy(G("scope"))) RET0();
    if (!tm_truthy(tm_gets(Settings(m), "auto_apply_last_played")) || tm_truthy(tm_gets(m->store, "locked"))) { SET("spent", B(1)); RET0(); }
    if (!tm_truthy(G("auto_id"))) { SET("spent", B(1)); RET0(); }
    /* Start waiting on the equipment screen, not the landing map. */
    if (!tm_truthy(G("entered"))) SET("entered", N(now));
    double entered = tm_num(G("entered"));
    if (now - entered > 30000) { SET("spent", B(1)); Report(m, "auto_apply.skipped", S("screen_not_ready")); RET0(); }
    if (now - entered < 1000 || !tm_truthy(ready)) RET0();
    SET("spent", B(1));
    tv p = Preset(tm_gets(m->store, "db"), G("auto_id"));
    if (!tm_truthy(p)) { Report(m, "auto_apply.skipped", S("preset_missing")); RET0(); }
    Report(m, "auto_apply.preset", tm_gets(p, "id"));
    RET1(p);
}

TM_EXPORT(DK_LastPlayed_new)
{
    LP* m = (LP*)tm_raw_new(sizeof(LP));
    m->context = ARG(0), m->store = ARG(1), m->report = ARG(2);
    tv env = tm_rawv(m);
    tv self = T("next_poll", N(0), "spent", B(1));
    tm_sets(self, "cancel_auto", tm_fn(CancelAuto, env));
    tm_sets(self, "clear_candidate", tm_fn(ClearCandidate, env));
    tm_sets(self, "accepted", tm_fn(Accepted, env));
    tm_sets(self, "sample", tm_fn(Sample, env));
    tm_sets(self, "observe", tm_fn(Observe, env));
    tm_sets(self, "due", tm_fn(Due, env));
    RET1(self);
}
