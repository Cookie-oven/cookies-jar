/* LAS-98 Laser Cannon ramp (cookie.las98-ramp) 0.3.0, HellForge SDK 16. 2026-12-27 (0.1.0: 2026-11-17).
 *
 * The idea of ymir's Laser Cannon Ramp 0.4.0 (its Lua crashed the game), rebuilt on HellForge's safe calls: the longer
 * the beam stays on, the harder it burns. Stages (config.h): base -> x1.2 -> x1.4 AP6 -> sweet spot x2.0 AP6 -> x1.4 AP6.
 *
 *   damage  HF_ON_DAMAGE_PRE: a hit dealt by any player's LAS-98 is multiplied by that gun's own ramp. The Laser Sentry and
 *           the crewed mount, which share damage row 507, are other guns and keep the base damage.
 *   AP      a live edit of row 507's armour penetration (set_live, HF_LIVE_SHARED, by row id), made only when it changes and
 *           undone when no beam is ramped: the highest stage running decides, for every LAS-98, the sentry and the mount.
 *
 * 0.2.0, co-op: 0.1.0 knew only the LAS-98 in its own Helldiver's hands. A hit counts on the machine that owns the enemy (as a
 * rule the host's), so a player who joined got next to no ramp. Now every machine keeps a run for every LAS-98 that hits
 * something there. The gun is known by what the hit's dealer IS (the game's own entity record), not by who holds it.
 *
 * 0.3.0: the ramp never ran before. A beam that stays on sends its hits as kind 2, damage over time (game.dll+0x13BB29D: kind 3
 * only for a beam with its single-shot switch, +0x2D0), every 0.1 s; 0.1.0 and 0.2.0 took kind 3 alone and left kind 2 out as
 * fire. The laser also sets its target on fire (row 507's status 5), and that burning is kind 2 too, element 1, every 0.25 s. A
 * hit's element is its damage row's (+0x28, copied at game.dll+0x12A2408), so the beam is told from the fire by row 507's own
 * element; should that be fire as well, by the beat: only the beam hits one target twice within LR_BEAT. */
#include <math.h>
#include <string.h>
#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include "config.h"

#define LAS98 HF_ENTITY_LAS98_LASER_CANNON
#define LAS98_DAMAGE 507u
#define NONE 0xFFFFFFFFu
#define NO_NETWORK 0x7FFFu
#define KIND_OVER_TIME 2u /* burning: the beam's fire, not the beam */
#define KIND_BEAM 3u      /* a single-shot beam; a held one is KIND_OVER_TIME */
#define ELEMENT_AT 0x28u  /* in a DamageInfo row (76 bytes); not in the SDK's struct */
#define ELEMENT_FIRE 1u
#define ELEMENT_UNREAD 0xFFFFFFFFu
#define BEATS 64          /* targets under beams at once */
#define RUNS 8            /* beams at once: four players, and some to spare */

typedef struct Run { uint32_t gun; float start, last; int stage; } Run; /* gun 0: free */
static Run runs[RUNS];
typedef struct Beat { uint32_t gun, target; float last; } Beat; /* gun 0: free */
static Beat beats[BEATS];
static uint32_t element = ELEMENT_UNREAD; /* row 507's */
static int elementAsked;
static HfFn_EntityDescriptor descriptor;
static float now;
static int apNow, diagLeft, fireLeft, runsLogged, othersLogged, asked;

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
/* The armour penetration of the highest stage any beam is at. */
static void ApplyAp(HfMod* mod)
{
    unsigned ap = LR_BASE_AP;
    for (int i = 0; i < RUNS; i++) if (runs[i].gun != 0 && ApOf(runs[i].stage) > ap) ap = ApOf(runs[i].stage);
    SetAp(mod, ap);
}

/* Whether an entity of this machine's world is a LAS-98, whoever holds it. */
static int IsLas98(HfMod* mod, uint32_t entity)
{
    uint8_t r[12]; /* +0 its resource, +8 the entity itself */
    uint64_t resource;
    uint32_t check;
    const uint8_t* d;
    if (entity == 0 || entity == NONE) return 0;
    if (descriptor == NULL && !asked) /* asked at the first hit: when the mod starts, the game's code is not loaded yet */
    {
        asked = 1;
        descriptor = hf_fn_EntityDescriptor(mod);
        if (descriptor == NULL) HF_API(mod)->log(mod, "this HellForge cannot say what an entity is: no beam is ramped");
    }
    if (descriptor == NULL || (d = descriptor(entity)) == NULL) return 0;
    if (HF_API(mod)->read((uintptr_t)d, r, sizeof r) != 0) return 0;
    memcpy(&resource, r, 8); memcpy(&check, r + 8, 4);
    return check == entity && resource == LAS98;
}

/* 1: this gun's last hit of this kind on this target was no longer ago than a held beam's (0.1 s, a frame more at most). */
static int OnTheBeat(uint32_t gun, uint32_t target)
{
    Beat* at = &beats[0];
    for (int i = 0; i < BEATS; i++)
    {
        if (beats[i].gun == gun && beats[i].target == target) { at = &beats[i]; break; }
        if (at->gun != 0 && (beats[i].gun == 0 || beats[i].last < at->last)) at = &beats[i];
    }
    int known = at->gun == gun && at->target == target, yes = known && now - at->last <= LR_BEAT;
    at->gun = gun; at->target = target; at->last = now;
    return yes;
}
/* Whether a LAS-98's hit is its beam, not the fire it lit. */
static int IsBeam(HfMod* mod, const HfDamageEvent* d, uint32_t gun)
{
    if (d->kind == KIND_BEAM) return 1;
    if (d->kind != KIND_OVER_TIME) return 0;
    if (!elementAsked)
    {
        elementAsked = 1;
        HfFn_DamageInfoOf rowOf = hf_fn_DamageInfoOf(mod); uint32_t v[ELEMENT_AT / 4 + 1];   /* hf->damage_row knows only rows mods added */
        uintptr_t row = rowOf != NULL ? (uintptr_t)rowOf(LAS98_DAMAGE) : 0;
        if (row != 0 && HF_API(mod)->read(row, v, sizeof v) == 0 && v[0] == LAS98_DAMAGE) element = v[ELEMENT_AT / 4];
        HF_API(mod)->log(mod, "the beam's element is %d: told from its fire by %s", (int)element, element != ELEMENT_UNREAD && element != ELEMENT_FIRE ? "the element" : "the beat");
    }
    if (d->element != ELEMENT_FIRE) return element == ELEMENT_UNREAD || d->element == element;
    return element == ELEMENT_FIRE || element == ELEMENT_UNREAD ? OnTheBeat(gun, d->target) : 0;
}

/* The gun's run: the one it has, else a new one in a free place (or the place of the beam quiet the longest). */
static Run* RunOf(uint32_t gun)
{
    Run* at = NULL;
    for (int i = 0; i < RUNS; i++) if (runs[i].gun == gun) { at = &runs[i]; break; }
    if (at == NULL)
    {
        at = &runs[0];
        for (int i = 0; i < RUNS && at->gun != 0; i++) if (runs[i].gun == 0 || runs[i].last < at->last) at = &runs[i];
        at->gun = 0;
    }
    if (at->gun == 0 || now - at->last > LR_GAP) { at->gun = gun; at->start = now; at->stage = 1; }
    at->last = now;
    return at;
}

static void DamagePre(HfMod* mod, const HfEventInfo* e, void* u)
{
    HfDamagePreEvent* pre = (HfDamagePreEvent*)e; (void)u;
    HfDamageEvent* d = &pre->damage;
    if (d->amount <= 0 || d->dealer == NO_NETWORK || (d->kind != KIND_BEAM && d->kind != KIND_OVER_TIME)) return;
    const HfApi* hf = HF_API(mod);
    uint32_t gun = hf->entity_of_network(mod, d->dealer);
    if (!IsLas98(mod, gun))
    {
        if (LR_DIAG && othersLogged < 4 && d->kind == KIND_BEAM) { othersLogged++; hf->log(mod, "diag: a beam's hit by something else: dealer %u -> entity %u, owner %u", d->dealer, gun, d->owner); }
        return;
    }
    if (!IsBeam(mod, d, gun))
    {
        if (LR_DIAG && fireLeft > 0) { fireLeft--; hf->log(mod, "diag: LAS-98 %u, not its beam: kind %u element %u amount %d", gun, d->kind, d->element, d->amount); }
        return;
    }
    Run* r = RunOf(gun);
    int s = StageAt(now - r->start);
    if (s != r->stage)
    {
        r->stage = s;
        if (LR_DIAG && runsLogged < 12) { runsLogged++; hf->log(mod, "stage %d at %.1f s: LAS-98 %u (%s), damage x%.2f, AP %u", s, (double)(now - r->start), gun,
            hf->is_authority(mod, gun) == 1 ? "yours" : "a teammate's", (double)DamageOf(s), ApOf(s)); }
    }
    ApplyAp(mod);
    if (diagLeft > 0) { diagLeft--; hf->log(mod, "diag: LAS-98 %u hit kind %u element %u amount %d -> x%.2f", gun, d->kind, d->element, d->amount, (double)DamageOf(s)); }
    if (s > 1) d->amount = (int32_t)lroundf((float)d->amount * DamageOf(s));
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    now += dt;
    int ended = 0;
    for (int i = 0; i < RUNS; i++) if (runs[i].gun != 0 && now - runs[i].last > LR_GAP) { runs[i].gun = 0; ended = 1; }
    if (ended || apNow != (int)LR_BASE_AP) ApplyAp(mod);
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* u) { (void)mod; (void)e; (void)u; diagLeft = LR_DIAG ? 10 : 0; fireLeft = LR_DIAG ? 6 : 0; runsLogged = 0; othersLogged = 0; }
static void MissionEnd(HfMod* mod, const HfEventInfo* e, void* u) { (void)e; (void)u; memset(runs, 0, sizeof runs); memset(beats, 0, sizeof beats); SetAp(mod, LR_BASE_AP); }

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16 || hf->size < offsetof(HfApi, entity_of_network) + sizeof(void*)) return 1;
    apNow = LR_BASE_AP;
    hf->subscribe(mod, HF_ON_DAMAGE_PRE, DamagePre, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    if (hf_on_game_thread(mod, Tick, NULL) != 0) { hf->log(mod, "no game-thread tick: the ramp is off"); return 1; }
    hf->log(mod, "LAS-98 ramp 0.3.0: every player's beam, x%.2f / x%.2f AP%u / sweet spot x%.2f AP%u after %.0f s", (double)LR_S2_DAMAGE, (double)LR_S3_DAMAGE,
        LR_S3_AP, (double)LR_S4_DAMAGE, LR_S4_AP, (double)(LR_S1_SECONDS + LR_S2_SECONDS + LR_S3_SECONDS));
    return 0;
}
