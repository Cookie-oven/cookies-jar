/* Helldivers of this mission, as the ids a damage event's target carries: the Helldiver (avatar) ENTITY, which is not
 * the "player entity" HF_ON_PLAYER_SPAWN reports (SDK: HfStatEvent.player "not its Helldiver"). Two sources, both every
 * player's on every machine:
 *   HF_ON_SPAWN  an entity whose resource is the Helldiver's (HellForge's own test for one: actions.c ACT_AVATAR)
 *   HF_ON_HEAL   HfHealEvent.entity, "the Helldiver (avatar) entity" (a second way in, should a spawn be missed)
 * Kept until the mission ends. A ring: when full, the oldest (long-dead bodies) go first.
 * Shared by Liberator Explosive and Lightning Pacifier (one copy in each src folder; keep them the same). */
#pragma once
#include <string.h>
#include "hellforge_mod.h"

#define TM_MAX 32
#define TM_HELLDIVER 0x4D1C334D294DFA97ull   /* the Helldiver's entity resource, build 25480438 */
static uint32_t tmList[TM_MAX];
static unsigned tmNext;

static int TmIs(uint32_t entity)
{
    if (entity == 0 || entity == 0xFFFFFFFFu) return 0;
    for (int i = 0; i < TM_MAX; i++) if (tmList[i] == entity) return 1;
    return 0;
}
static void TmAdd(uint32_t entity)
{
    if (entity == 0 || entity == 0xFFFFFFFFu || TmIs(entity)) return;
    tmList[tmNext++ % TM_MAX] = entity;
}
static void TmClear(void) { memset(tmList, 0, sizeof tmList); tmNext = 0; }
static void TmEntitySpawn(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)mod; (void)user;
    const HfSpawnEvent* s = (const HfSpawnEvent*)e;
    if (s->resource == TM_HELLDIVER) TmAdd(s->entity);
}
static void TmHealed(HfMod* mod, const HfEventInfo* e, void* user)
{
    (void)mod; (void)user;
    TmAdd(((const HfHealEvent*)e)->entity);
}
static inline void TmMissionEnd(HfMod* mod, const HfEventInfo* e, void* user) { (void)mod; (void)e; (void)user; TmClear(); }
/* How many Helldivers are known (for a log line). */
static inline int TmCount(void) { int n = 0; for (int i = 0; i < TM_MAX; i++) n += tmList[i] != 0; return n; }
/* A teammate's share of a hit: at least 1 when the share is above 0, 0 (cancel) when it is 0. */
static inline int32_t TmShare(int32_t amount, float share)
{
    if (share <= 0.0f || amount <= 0) return 0;
    int32_t v = (int32_t)((float)amount * share + 0.5f);
    return v < 1 ? 1 : v;
}
