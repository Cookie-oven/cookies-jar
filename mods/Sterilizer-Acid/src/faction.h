/* Friend or enemy (0.7.0, 2026-11-20): what our gas hits is only treated as a gassed enemy when it is not on the
 * Helldivers' side. Until now everything that was not a Helldiver counted: a sentry, an exosuit or a SEAF soldier caught
 * in the spray took x2 from everything for 20 s and got the slow, the Acid Storm and the kept gas.
 *
 * The game keeps a faction mask per entity: the faction manager [game.dll + 0x3326CB8], a map of entity ids at +0x12050
 * (header {u64 buckets, u32 capacity, u32 empty key, u32 multiplier}, 8-byte buckets {u32 entity, u32 index}, probed
 * from entity * multiplier) and a u32 mask per index at [+0x12078]. HellForge's own turret code reads it the same way to
 * tell what to shoot (behaviours.c BHV_FACTIONS, behaviour_turret.c Acceptable: "faction & the perceiver's mask" is a
 * friend). Here: a target whose mask shares a bit with a Helldiver's own mask is a friend and is left alone entirely.
 *
 * UNPLAYED, and which values the masks really hold is not known yet. So it fails open: when the Helldiver's own mask
 * cannot be read (which also proves the lookup works here), when a target has no entry (props, some parts of big
 * enemies), or on another game build, everything is as before. The log names each mask it meets and what it took it for.
 * Reads only; build 25480438 only. Included by sterilizer_acid.c after gas_rework.h. */
#pragma once

#define FC_MANAGER 0x3326CB8u
#define FC_MAP 0x12050u
#define FC_MASKS 0x12078u
#define FC_FRIENDS 32
#define FC_SAY 10

static uint32_t fcDiver;            /* a Helldiver's own mask, once read this mission (0: not yet) */
static float fcDiverNext;           /* when to try again */
static int fcDiverTries;
static uint32_t fcFriends[FC_FRIENDS];   /* entities found to be friends this mission (a ring) */
static unsigned fcFriendNext;
static uint32_t fcSaid[FC_SAY];     /* masks the log has named */
static int fcSaidCount;
static int fcStats[4];              /* hits left alone on friends, hits on things with no entry, hits while the Helldiver's mask was unknown, targets found to be enemies */

static void FcReset(void)
{
    fcDiver = 0; fcDiverNext = 0; fcDiverTries = 0; fcFriendNext = 0; fcSaidCount = 0;
    memset(fcFriends, 0, sizeof fcFriends); memset(fcStats, 0, sizeof fcStats);
}

/* An entity's faction mask: 1 with *mask, 0 when it has none or something does not read. */
static int FcMask(HfMod* mod, uint32_t entity, uint32_t* mask)
{
    const HfApi* hf = HF_API(mod);
    uintptr_t game = hf->module_base("game.dll", NULL);
    uint64_t manager = 0, buckets = 0, masks = 0;
    uint32_t head[3], bucket[2];
    if (entity == 0 || entity == 0xFFFFFFFFu || game == 0 || !GmBuild(mod)) return 0;
    if (hf->read(game + FC_MANAGER, &manager, 8) || manager < 0x10000 || (manager >> 47) != 0) return 0;
    if (hf->read((uintptr_t)manager + FC_MAP, &buckets, 8) || buckets < 0x10000 || (buckets >> 47) != 0) return 0;
    if (hf->read((uintptr_t)manager + FC_MAP + 8, head, sizeof head)) return 0;
    uint32_t capacity = head[0], empty = head[1], start = entity * head[2];
    if (capacity == 0 || capacity > 1048576) return 0;
    for (uint32_t i = 0; i < capacity && i < 256; i++)
    {
        if (hf->read((uintptr_t)buckets + (uintptr_t)((start + i) % capacity) * 8, bucket, sizeof bucket)) return 0;
        if (bucket[0] == entity)
        {
            if (bucket[1] == 0xFFFFFFFFu || bucket[1] >= 0x100000) return 0;
            if (hf->read((uintptr_t)manager + FC_MASKS, &masks, 8) || masks < 0x10000 || (masks >> 47) != 0) return 0;
            return hf->read((uintptr_t)masks + (uintptr_t)bucket[1] * 4, mask, 4) == 0;
        }
        if (bucket[0] == empty) return 0;
    }
    return 0;
}

/* A Helldiver's own mask (this machine's, else any known one), read once a mission; tried again at most once a second,
 * 60 times. 0: not known. */
static uint32_t FcDiverMask(HfMod* mod, float t)
{
    if (fcDiver != 0) return fcDiver;
    if (fcDiverTries >= 60 || t < fcDiverNext) return 0;
    fcDiverNext = t + 1.0f;
    fcDiverTries++;
    uint32_t mask = 0, who = gmAvatar;
    if (!FcMask(mod, who, &mask) || mask == 0)
    {
        mask = 0;
        for (int i = 0; i < TM_MAX && mask == 0; i++) if (tmList[i] != 0 && FcMask(mod, tmList[i], &mask) && mask != 0) who = tmList[i]; else mask = 0;
    }
    if (mask != 0) { fcDiver = mask; HF_API(mod)->log(mod, "faction: Helldiver %u has mask 0x%X: what shares a bit with it is left alone by the gas rework", who, mask); }
    else if (fcDiverTries == 60) HF_API(mod)->log(mod, "faction: no Helldiver's mask could be read in 60 tries: everything our gas hits counts, as before 0.7.0");
    return fcDiver;
}

static int FcIsFriend(uint32_t entity)
{
    for (int i = 0; i < FC_FRIENDS; i++) if (fcFriends[i] == entity) return 1;
    return 0;
}

/* A hit of one of our guns on `entity`: 1 when it is a friend (leave the hit exactly as the game sent it). *enemy: 1
 * when it was just found to be an enemy (the caller notes it on the target, so it is not looked up again). */
static int FcFriendly(HfMod* mod, uint32_t entity, float t, int* enemy)
{
    *enemy = 0;
    if (!GAS_FRIENDS || entity == 0 || TmIs(entity)) return 0;
    if (FcIsFriend(entity)) { fcStats[0]++; return 1; }
    GrTarget* g = GrFind(entity);
    if (g != NULL && g->enemy) return 0;
    uint32_t diver = FcDiverMask(mod, t), mask = 0;
    if (diver == 0) { fcStats[2]++; return 0; }
    if (!FcMask(mod, entity, &mask)) { fcStats[1]++; return 0; }
    int friendly = (mask & diver) != 0, said = 0;
    for (int i = 0; i < fcSaidCount; i++) said |= fcSaid[i] == mask;
    if (!said && fcSaidCount < FC_SAY)
    {
        fcSaid[fcSaidCount++] = mask;
        HF_API(mod)->log(mod, "faction: mask 0x%X first met on target %u: %s (the Helldiver's is 0x%X)", mask, entity, friendly ? "a friend, left alone" : "an enemy", diver);
    }
    if (!friendly) { *enemy = 1; fcStats[3]++; return 0; }
    fcFriends[fcFriendNext++ % FC_FRIENDS] = entity;
    if (g != NULL) GrForget(entity);   /* tracked while the Helldiver's mask was not known yet */
    fcStats[0]++;
    return 1;
}
