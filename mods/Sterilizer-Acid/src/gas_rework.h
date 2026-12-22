/* Sterilizer / Re-Educator gas rework (cookie.sterilizer-acid 0.3.0, 2026-11-19), the part of the user's rework a mod can
 * reach. Everything here is the mod's own book-keeping: no shared row is written, so no other gas source changes.
 *
 *   60 damage a second   the gas ticks of OUR guns (damage over time, kind 2, element 5, dealt by a Sterilizer or a
 *                        Re-Educator) are rewritten as they land (HF_ON_DAMAGE_PRE) to GAS_DPS per second for each
 *                        target, whatever the game's shared gas damage row (532) says.
 *   stripped: x2         a target our guns have hit counts as armour-stripped for GAS_STRIP_SECONDS after the last hit:
 *                        every other hit it takes meanwhile, from anyone, deals GAS_STRIP_MULT times its damage. (The
 *                        real Acid Storm status cannot be read back or made stronger from a mod; this is what makes the
 *                        strip pay off, and it runs whether or not the game's own armour drop shows.)
 *   numb                 the same target is slowed for GAS_NUMB_SECONDS after the last hit: the game's slow status
 *                        (67, the only slow apply_status takes) re-applied every GAS_NUMB_REFRESH s, on the host (0.5.0:
 *                        twice a second, since the Acid Storm linger rides on it and Acid Storm lasts 1 s). The
 *                        guns' damage rows carry slow instead of gas confusion (hellforge-stats.json), so gassed
 *                        enemies keep coming for the player, slowly, instead of wandering off confused.
 *   gas for 15 s         0.6.0: our guns' gas (status 43, the game's 10 s) stays on a target GAS_SECONDS after their last
 *                        DIRECT hit: 43 re-applied with the slow's rhythm for the difference, then the row's own time runs
 *                        out. Gas ticks never renew it, so it cannot feed itself. The ticks of the re-applied gas name
 *                        this machine's Helldiver instead of the gun (expected, unplayed): they are ours too, 60 a second.
 * Helldivers are never touched (teammates.h). Not reachable from a mod, so not here: a fixed "80% slower", "cannot
 * attack" without a full stun, a wider spray cone, and any change to how an enemy looks (veins, outlines).
 *
 * Included by sterilizer_acid.c after `now`. gun: the hit was dealt by one of our guns. */
#pragma once
#include "teammates.h"

#define GR_TARGETS 256
#define GR_KIND_DOT 2u
#define GR_ELEMENT_GAS 5u
#define GR_NO_NETWORK 0x7FFFu   /* HfDamageEvent's dealer / owner: none */
typedef struct { uint32_t entity; float until, numbUntil, lastTick, carry; uint32_t owner; float gasUntil; int kept, enemy; } GrTarget;   /* enemy: faction.h found it to be one */   /* gasUntil: re-apply gas until then; kept: we did */   /* owner: the network id of who owns the gun that hit it */
static GrTarget grT[GR_TARGETS];
static int grCount;
static float grSinceNumb;
static int grStats[7];   /* gas ticks rewritten, hits doubled, slows applied, slows refused, table full,
                          * 0.3.1: dealerless gas ticks taken as ours (same owner), dealerless gas ticks left alone */
static int grRefusedSaid;
/* 0.6.1: every refused apply_status writes a line into the mod's log (HellForge), and a target that is gone was asked
 * about again every round for up to 30 s: 379 of 500 log lines in one session. A gone target is dropped at once; any
 * other refusal (not the host, no Helldiver while dead, a full queue) holds all requests for GR_QUIET_SECONDS. */
#define GR_QUIET_SECONDS 5.0f
static float grQuietUntil;
static int grGone, grQuiets;   /* targets dropped as gone, quiet periods started */
static float grGasKeep = GAS_SECONDS - GAS_ROW_SECONDS;   /* s of re-applying after a direct hit (GrGasRow) */
static int grGas[3], grGasRefusedSaid;                     /* gas re-applied, refused, the re-applied gas's own ticks set to 60 a second */

static GrTarget* GrFind(uint32_t entity)
{
    for (int i = 0; i < grCount; i++) if (grT[i].entity == entity) return &grT[i];
    return NULL;
}
static GrTarget* GrMark(uint32_t entity, float t)
{
    GrTarget* g = GrFind(entity);
    if (g == NULL)
    {
        if (grCount >= GR_TARGETS) { grStats[4]++; return NULL; }
        g = &grT[grCount++];
        memset(g, 0, sizeof *g);
        g->entity = entity;
        g->owner = GR_NO_NETWORK;
    }
    g->until = t + GAS_STRIP_SECONDS;
    g->numbUntil = t + GAS_NUMB_SECONDS;
    return g;
}
static void GrForget(uint32_t entity)
{
    for (int i = 0; i < grCount; i++) if (grT[i].entity == entity) { grT[i] = grT[--grCount]; return; }
}
static void GrReset(void)
{
    grCount = 0; grSinceNumb = 0; grRefusedSaid = grGasRefusedSaid = 0; grQuietUntil = 0; grGone = grQuiets = 0;
    memset(grStats, 0, sizeof grStats); memset(grGas, 0, sizeof grGas);
}

/* Mission start: how long gas status 43 lasts by itself here (the game's 10 s, or what another mod made of it). */
static void GrGasRow(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HfField field = HF_FIELD(StatusEffectSettings, duration);
    HfLiveValue v;
    float row = GAS_ROW_SECONDS;
    if (!GAS_KEEP) return;
    memset(&v, 0, sizeof v);
    if (hf->get_live(mod, HF_STATUS_GAS_2, &field, &v) && v.now.number > 0) row = (float)v.now.number;
    else hf->log(mod, "gas: status 43's duration is not readable: taken as %.0f s", (double)row);
    grGasKeep = row < GAS_SECONDS ? GAS_SECONDS - row : 0;
    hf->log(mod, "gas: status 43 lasts %.1f s by itself; our guns' gas is re-applied for %.1f s after a direct hit (%.0f s in all)", (double)row, (double)grGasKeep,
        (double)(row < GAS_SECONDS ? GAS_SECONDS : row));
}

/* Before a hit applies. */
/* One of our gas ticks on g: GAS_DPS a second for the target, however many ticks land (the time since the last one counts). */
static void GrGasTick(HfDamagePreEvent* pre, GrTarget* g, float t)
{
    float dt = g->lastTick > 0 ? t - g->lastTick : 0.11f;   /* the game ticks gas about 9 times a second */
    if (dt < 0.02f) dt = 0.02f;
    if (dt > 0.5f) dt = 0.5f;
    g->lastTick = t;
    float want = (float)GAS_DPS * dt + g->carry;
    int32_t whole = (int32_t)want;
    g->carry = want - (float)whole;
    if (whole < 1) pre->cancel = 1; else pre->damage.amount = whole;
}

/* self: a gas tick dealt by this machine's Helldiver itself (sterilizer_acid.c, DamagePre).
 * What was done: 0 nothing, 1 our gun's hit, 2 the re-applied gas's tick (60 a second), 3 a dealerless tick of ours (60 a
 * second), 4 a dealerless tick left alone, 5 doubled. */
static int GrDamagePre(HfDamagePreEvent* pre, int gun, int self, float t)
{
    HfDamageEvent* d = &pre->damage;
    if (d->amount <= 0 || d->target == 0 || TmIs(d->target)) return 0;
    int gasTick = d->kind == GR_KIND_DOT && d->element == GR_ELEMENT_GAS;
    if (gun)
    {
        GrTarget* g = GrMark(d->target, t);
        if (g != NULL && d->owner != GR_NO_NETWORK) g->owner = d->owner;
        if (g != NULL && GAS_KEEP && !gasTick) g->gasUntil = t + grGasKeep;   /* 0.6.0: a direct hit; a gas tick never renews the gas */
        if (g != NULL && GAS_DPS > 0 && gasTick)
        {
            GrGasTick(pre, g, t);
            grStats[0]++;
            return 1;   /* our own gas is not doubled: it is 60 a second */
        }
        return 1;   /* our guns mark the target; their own hits are never doubled */
    }
    GrTarget* g = GrFind(d->target);
    if (g == NULL || g->until <= t) return 0;
    if (gasTick && self && g->kept)
    {
        /* 0.6.0: the gas we re-applied ticks in the Helldiver's name: our gas, so 60 a second and never doubled */
        if (GAS_DPS > 0) GrGasTick(pre, g, t);
        grGas[2]++;
        return 2;
    }
    if (gasTick && d->dealer == GR_NO_NETWORK)
    {
        /* 0.3.1: the game stops naming a dealer for part of a gas source's ticks (2026-11-19: 519 of 1785 ticks of one
         * source came with the owner only). Such a tick may be our own gas: it was doubled as "another hit". With the
         * owner of the gun that marked the target it is ours (60 a second, shared with the named ticks); any other is
         * left exactly as the game sent it. Neither renews the strip. */
        if (GAS_DPS > 0 && d->owner != GR_NO_NETWORK && d->owner == g->owner) { GrGasTick(pre, g, t); grStats[5]++; return 3; }
        grStats[6]++;
        return 4;
    }
    int64_t more = (int64_t)((float)d->amount * GAS_STRIP_MULT + 0.5f);
    d->amount = more > 0x3FFFFFFF ? 0x3FFFFFFF : (int32_t)more;
    grStats[1]++;
    return 5;
}

/* Why apply_status just refused: 1 the entity no longer exists (HellForge: "apply_status: entity N is gone"), 2 anything else. */
static int GrRefusal(HfMod* mod)
{
    const char* why = HF_API(mod)->last_log(mod);
    return why != NULL && strstr(why, "is gone") != NULL ? 1 : 2;
}

/* One target's requests for this round: 0 fine, 1 it is gone, 2 refused for another reason. */
static int GrKeep(HfMod* mod, GrTarget* g, float t)
{
    const HfApi* hf = HF_API(mod);
    if (GAS_KEEP && g->gasUntil > t)
    {
        /* 0.6.0: our gas kept on (43 is one of HellForge's own apply_status statuses) */
        if (hf->apply_status(mod, g->entity, HF_STATUS_GAS_2, GAS_KEEP_BUILDUP)) { grGas[0]++; g->kept = 1; }
        else
        {
            int why = GrRefusal(mod);
            if (why == 1) return 1;
            grGas[1]++;
            if (!grGasRefusedSaid) { grGasRefusedSaid = 1; hf->log(mod, "gas: the re-apply was refused (target %u): %s", g->entity, hf->last_log(mod)); }
            return 2;
        }
    }
    if (GAS_NUMB && g->numbUntil > t)
    {
        if (hf->apply_status(mod, g->entity, HF_STATUS_FLAMER_SLOWED, GAS_NUMB_BUILDUP))
        {
            grStats[2]++;
            if (g->until > t) GaApply(mod, g->entity);   /* 0.5.0: Acid Storm while it counts as stripped; rides on the slow's checks */
            GmApply(mod, g->entity);                      /* 0.4.0: the mark, likewise */
        }
        else
        {
            int why = GrRefusal(mod);
            if (why == 1) return 1;
            grStats[3]++;
            if (!grRefusedSaid) { grRefusedSaid = 1; hf->log(mod, "numb: the slow was refused (target %u): %s", g->entity, hf->last_log(mod)); }
            return 2;
        }
    }
    return 0;
}

/* Game thread: the slow, the gas, the Acid Storm and the mark kept on our targets; expired and gone ones dropped. */
static void GrTick(HfMod* mod, float dt, float t, int inMission)
{
    if (!inMission || grCount == 0) return;
    grSinceNumb += dt;
    if (grSinceNumb < GAS_NUMB_REFRESH) return;
    grSinceNumb = 0;
    int quiet = t < grQuietUntil;
    if (!quiet) GmCheckAvatar(mod);
    for (int i = 0; i < grCount; )
    {
        GrTarget* g = &grT[i];
        if (g->until <= t && g->numbUntil <= t) { grT[i] = grT[--grCount]; continue; }
        if (!quiet)
        {
            int did = GrKeep(mod, g, t);
            if (did == 1) { grGone++; grT[i] = grT[--grCount]; continue; }
            if (did == 2) { quiet = 1; grQuiets++; grQuietUntil = t + GR_QUIET_SECONDS; }
        }
        i++;
    }
}
