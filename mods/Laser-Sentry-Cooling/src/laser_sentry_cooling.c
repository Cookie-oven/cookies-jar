/* A/LAS-98 Laser Sentry cooling (cookie.laser-sentry-cooling) 0.1.0, HellForge SDK 16. 2026-11-18.
 *
 * The Laser Sentry "always dies": with CowboyBingus's Laser Sentry Cooldown (Vanilla Plus Megapack) an overheated
 * sentry no longer explodes, but it sits silent while it cools at its idle rate, 5 heat/s: 50 s from full heat (250).
 * This mod raises the sentry's cooling to config.h's LSC_COOL_PER_SECOND, idle and overheated, so it is back sooner.
 *
 * Why code and not a stats line: the megapack checks the sentry's heat record against the game's own bytes before it
 * changes it and stands down when "already changed by something else". A stats edit is in before the megapack looks.
 * So the cooling is a live edit made when a mission starts (long after the megapack's check at boot) and undone when
 * the mission ends: outside missions the record reads as the megapack left it.
 *
 * Nothing shared: WeaponHeatComponentData record 11 is the Laser Sentry's alone (HellForge's key map; the LAS-98 Laser
 * Cannon has record 27), so no other weapon or sentry changes. The overheated rate is only raised when it is above 0
 * already (the megapack's work, or another mod's): without that, an overheated sentry explodes as in the stock game
 * and this mod only shortens the cooling between bursts. Only ever raises a rate, never lowers one. */
#include <string.h>
#include "hellforge_mod.h"
#include "config.h"

#define LSC_VERSION "0.1.0"
#define SENTRY HF_ENTITY_ALAS98_LASER_SENTRY

enum { IDLE, OVERHEATED, FIELDS };
static const char* const kName[FIELDS] = {"idle", "overheated"};
static int g_held[FIELDS];      /* 1: our live edit is in */
static int g_inMission, g_pending, g_saidUnreadable;
static float g_waited, g_retry;

static HfField Field(int which)
{
    HfField idle = HF_FIELD(WeaponHeat, cool_per_second), hot = HF_FIELD(WeaponHeat, cool_per_second_overheated);
    return which == IDLE ? idle : hot;
}

/* Raises one rate. 1: done or nothing to do; 0: the record cannot be read yet (try again). */
static int Raise(HfMod* mod, int which)
{
    const HfApi* hf = HF_API(mod);
    if (g_held[which]) return 1;
    HfField field = Field(which);
    HfLiveValue v;
    memset(&v, 0, sizeof v);
    if (!hf->get_live(mod, SENTRY, &field, &v)) return 0;
    double was = v.now.number;
    if (which == OVERHEATED && was <= 0.0)
    {
        hf->log(mod, "%s cooling reads %.1f: left alone (no Laser Sentry Cooldown mod active: an overheated sentry still explodes)", kName[which], was);
        return 1;
    }
    if (was >= (double)LSC_COOL_PER_SECOND)
    {
        hf->log(mod, "%s cooling is already %.1f heat/s (%s): left alone", kName[which], was, v.mod ? v.mod : "game");
        return 1;
    }
    HfValue value = HF_F32(LSC_COOL_PER_SECOND);
    int applies = hf->set_live(mod, SENTRY, &field, &value, 0);
    if (!applies)
    {
        hf->log(mod, "%s cooling %.1f -> %.1f refused: %s", kName[which], was, (double)LSC_COOL_PER_SECOND, hf->last_log(mod));
        return 1;
    }
    g_held[which] = 1;
    hf->log(mod, "%s cooling %.1f -> %.1f heat/s for this mission (%s)", kName[which], was, (double)LSC_COOL_PER_SECOND,
        applies == HF_APPLIES_NOW ? "applies now" : "applies to sentries called in from now");
    return 1;
}

static void Apply(HfMod* mod)
{
    int done = 1;
    for (int i = 0; i < FIELDS; i++) done &= Raise(mod, i);
    g_pending = !done;
    if (!done && !g_saidUnreadable)
    {
        g_saidUnreadable = 1;
        HF_API(mod)->log(mod, "the Laser Sentry's heat record is not readable yet: trying again for %.0f s", (double)LSC_RETRY_FOR);
    }
}

static void Undo(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    for (int i = 0; i < FIELDS; i++)
    {
        if (!g_held[i]) continue;
        HfField field = Field(i);
        int undone = hf->set_live(mod, SENTRY, &field, NULL, 0);
        if (undone) g_held[i] = 0;   /* refused: stays held, tried again at the next mission end */
        hf->log(mod, undone ? "%s cooling put back" : "%s cooling could not be put back (tried again at the next mission end)", kName[i]);
    }
}

static void MissionStart(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)e; (void)user;
    g_inMission = 1;
    g_waited = g_retry = 0;
    g_saidUnreadable = 0;
    Apply(mod);
}

static void MissionEnd(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)e; (void)user;
    g_inMission = 0;
    g_pending = 0;
    Undo(mod);
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (!g_inMission || !g_pending) return;
    g_waited += dt;
    g_retry += dt;
    if (g_retry < LSC_RETRY_SECONDS) return;
    g_retry = 0;
    Apply(mod);
    if (g_pending && g_waited >= LSC_RETRY_FOR)
    {
        g_pending = 0;
        HF_API(mod)->log(mod, "the Laser Sentry's heat record stayed unreadable for %.0f s: cooling unchanged this mission", (double)LSC_RETRY_FOR);
    }
}

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 16) return 1;
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    if (!hf->on_game_thread(mod, Tick, NULL)) hf->log(mod, "no game-thread hook: one try per mission start only");
    hf->log(mod, "Laser Sentry cooling " LSC_VERSION ": %.1f heat/s (idle and overheated) during missions", (double)LSC_COOL_PER_SECOND);
    return 0;
}
