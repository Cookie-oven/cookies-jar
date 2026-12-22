/* LAS-98 Laser Cannon ramp (cookie.las98-ramp) 0.1.0, HellForge SDK 16. 2026-11-17.
 *
 * The idea of ymir's Laser Cannon Ramp 0.4.0 (its Lua crashed the game), rebuilt on HellForge's safe calls: the longer
 * the beam stays on, the harder it burns. Stages (config.h): base -> x1.2 -> x1.4 AP6 -> sweet spot x2.0 AP6 -> x1.4 AP6.
 *
 *   damage  HF_ON_DAMAGE_PRE (this machine's hits): only the local player's own LAS-98 beam is multiplied, so the Laser
 *           Sentry and the crewed mount, which share damage row 507, keep the base damage.
 *   AP      a live edit of row 507's armour penetration (set_live, HF_LIVE_SHARED, by row id), made only at a stage
 *           change and undone when the run ends: while the beam is ramped, the sentry and mount share the AP too.
 * The beam is known by its dealer: the LAS-98 entity the local Helldiver holds (HF_ON_WEAPON). */
#include <math.h>
#include "hellforge_mod.h"
#include "config.h"

#define LAS98 HF_ENTITY_LAS98_LASER_CANNON
#define LAS98_DAMAGE 507u
#define NONE 0xFFFFFFFFu

static uint32_t held;          /* the LAS-98 entity in the local Helldiver's hands (0: none) */
static float now, lastHit, runStart;
static int running, stage, apNow, diagLeft, runsLogged;

static int StageAt(float t)
{
    float s2 = LR_S1_SECONDS, s3 = s2 + LR_S2_SECONDS, s4 = s3 + LR_S3_SECONDS, end = s4 + LR_S4_SECONDS;
    if (t >= end) return 3;
    if (t >= s4) return 4;
    if (t >= s3) return 3;
    if (t >= s2) return 2;
    return 1;
}
static float DamageOf(int s) { return s == 4 ? LR_S4_DAMAGE : s == 3 ? LR_S3_DAMAGE : s == 2 ? LR_S2_DAMAGE : 1.0f; }
static unsigned ApOf(int s) { return s == 4 ? LR_S4_AP : s == 3 ? LR_S3_AP : s == 2 ? LR_S2_AP : LR_BASE_AP; }

static void SetAp(HfMod* mod, unsigned ap)
{
    if ((int)ap == apNow) return;
    const HfApi* hf = HF_API(mod);
    for (int lane = 0; lane < 3; lane++)
    {
        HfField f = HF_FIELD_AT(DamageInfo, armor_penetration, lane);
        HfValue v = HF_U32(ap);
        if (!hf->set_live(mod, LAS98_DAMAGE, &f, ap == LR_BASE_AP ? NULL : &v, HF_LIVE_SHARED))
        {
            hf->log(mod, "AP %u refused on row %u: %s", ap, LAS98_DAMAGE, hf->last_log(mod));
            return;
        }
    }
    apNow = (int)ap;
}

static void Weapon(HfMod* mod, const HfEventInfo* e, void* u)
{
    const HfWeaponEvent* w = (const HfWeaponEvent*)e; (void)u;
    held = w->resource == LAS98 ? w->entity : 0;
    if (!held && running) { running = 0; stage = 1; SetAp(mod, LR_BASE_AP); }
}

static void DamagePre(HfMod* mod, const HfEventInfo* e, void* u)
{
    HfDamagePreEvent* pre = (HfDamagePreEvent*)e; (void)u;
    HfDamageEvent* d = &pre->damage;
    if (!held || d->amount <= 0 || d->dealer == 0x7FFF || d->kind == 2) return; /* kind 2: burn damage over time */
    const HfApi* hf = HF_API(mod);
    uint32_t dealer = hf->entity_of_network(mod, d->dealer);
    if (dealer != held)
    {
        uint32_t owner = d->owner != 0x7FFF ? hf->entity_of_network(mod, d->owner) : NONE;
        if (diagLeft > 0 && owner != NONE && d->kind == 3) { diagLeft--; hf->log(mod, "diag: beam-kind hit not matched: dealer %u->%u owner %u held %u", d->dealer, dealer, owner, held); }
        return;
    }
    if (!running || now - lastHit > LR_GAP) { running = 1; runStart = now; stage = 1; }
    lastHit = now;
    int s = StageAt(now - runStart);
    if (s != stage)
    {
        stage = s;
        SetAp(mod, ApOf(s));
        if (LR_DIAG && runsLogged < 6) { runsLogged++; hf->log(mod, "stage %d at %.1f s: damage x%.2f, AP %u", s, (double)(now - runStart), (double)DamageOf(s), ApOf(s)); }
    }
    if (diagLeft > 0) { diagLeft--; hf->log(mod, "diag: LAS-98 hit kind %u amount %d -> x%.2f", d->kind, d->amount, (double)DamageOf(stage)); }
    if (stage > 1) d->amount = (int32_t)lroundf((float)d->amount * DamageOf(stage));
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    now += dt;
    if (running && now - lastHit > LR_GAP) { running = 0; stage = 1; SetAp(mod, LR_BASE_AP); }
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* u) { (void)mod; (void)e; (void)u; diagLeft = LR_DIAG ? 10 : 0; runsLogged = 0; }
static void MissionEnd(HfMod* mod, const HfEventInfo* e, void* u) { (void)e; (void)u; running = 0; stage = 1; SetAp(mod, LR_BASE_AP); }

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    apNow = LR_BASE_AP;
    stage = 1;
    hf->subscribe(mod, HF_ON_WEAPON, Weapon, NULL, 0);
    hf->subscribe(mod, HF_ON_DAMAGE_PRE, DamagePre, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    if (hf_on_game_thread(mod, Tick, NULL) != 0) { hf->log(mod, "no game-thread tick: the ramp is off"); return 1; }
    hf->log(mod, "LAS-98 ramp 0.1.0: x%.2f / x%.2f AP%u / sweet spot x%.2f AP%u after %.0f s", (double)LR_S2_DAMAGE, (double)LR_S3_DAMAGE,
        LR_S3_AP, (double)LR_S4_DAMAGE, LR_S4_AP, (double)(LR_S1_SECONDS + LR_S2_SECONDS + LR_S3_SECONDS));
    return 0;
}
