/* FLK-28: our own feed belt and spent casing (2026-11-26, flak shell rework: C3 rounds in the belt, the E3 fired casing).
 *
 * The GL-28's feed belt (unit 0xBF7082F0287C254F) and the casing its gun ejects (particle effect 0xCBA5983612DACE3F, which
 * spawns the unit of the same name) are named in the GL-28's entity records. Our gun and pack are own_all copies, so they
 * hold copies of those records: this swaps the two names for our own resources in OUR records only (the GL-28 keeps its
 * belt and casings). The data spec adds the resources: cookie/flak_cannon/belt (unit), cookie/flak_cannon/casing (unit)
 * and cookie/flak_cannon/casing_fx (a copy of the casing effect that spawns our casing unit).
 *
 * Where the belt is named is not documented, so every component record HellForge can reach for our two entities is
 * scanned for the two 64-bit names; each swap is logged with its component and offset (a 64-bit name hash does not occur
 * by chance). A name not found in any of them is logged too: that part then stays the GL-28's. */
#ifndef FLAK_FEED_SWAP_H
#define FLAK_FEED_SWAP_H

#define FS_BELT 0xBF7082F0287C254Full      /* the GL-28's feed belt unit */
#define FS_CASING 0xCBA5983612DACE3Full    /* the GL-28's casing effect (and the unit it spawns) */

static const char* const kFsComponents[] = {
    "AbilityWeaponComponentData", "ArcWeaponComponentData", "BackpackComponentData", "BeamWeaponComponentData",
    "DepositComponentData", "ExplosiveComponentData", "HealthComponentData", "InventoryComponentData",
    "LoadoutEntryComponentData", "LoadoutPackageComponentData", "MeleeWeaponComponentData", "MountComponentData",
    "ProjectileWeaponComponentData", "RechargeComponentData", "RotationComponentData", "SprayWeaponComponentData",
    "TagComponentData", "ThrowableComponentData", "ThrowerComponentData", "UnitComponentData",
    "WeaponChargeComponentData", "WeaponCustomizationComponentData", "WeaponDataComponentData", "WeaponHeatComponentData",
    "WeaponLinkedAmmoComponentData", "WeaponMagazineComponentData", "WeaponReloadComponentData",
    "WeaponRoundsComponentData", "WeaponWindUpComponentData", "JumppackComponentData", "ShieldComponentData",
    "HellpodPayloadComponentData", "StatusEffectReceiverComponentData", "TargetingComponentData",
    "AttachableComponentData", "AvatarComponentData", "EquipmentComponentData", "WieldableComponentData",
    "LocomotionComponentData", "DisplacementComponentData", "GoreComponentData", "HellpodRackComponentData",
    "TurretComponentData", "SeekingMissileComponentData", "SensorEyeComponentData", "StratagemBlockerComponentData",
    "BehaviorComponentData", "BombardmentComponentData", "EagleComponentData", "OrbitalAbilityComponentData",
    "VehicleMotionComponentData", "AiEnemyComponentData", "AiSpawnerComponentData", "BugholeComponentData",
    "HiveMindComponentData", "SquadTransportComponentData", "SquadTransportFormationComponentData", NULL};

/* Swaps `from` for `to` in one entity's own records; returns how many it changed. */
static int FsSwapIn(HfMod* mod, uint64_t entity, const char* who, uint64_t from, uint64_t to, const char* what)
{
    const HfApi* hf = HF_API(mod);
    int n = 0;
    for (int c = 0; kFsComponents[c] != NULL; c++)
    {
        uint32_t stride = 0;
        uintptr_t rec = hf->component_record(kFsComponents[c], entity, &stride);
        if (rec == 0 || stride < 8 || stride > 0x4000) continue;
        for (uint32_t at = 0; at + 8 <= stride; at += 4)
        {
            uint64_t v;
            memcpy(&v, (const void*)(rec + at), 8);
            if (v == to) { hf->log(mod, "feed: %s %s +0x%X already names our %s", who, kFsComponents[c], at, what); n++; }
            else if (v == from)
            {
                memcpy((void*)(rec + at), &to, 8);
                hf->log(mod, "feed: %s %s +0x%X: the GL-28's %s %016llx -> ours %016llx", who, kFsComponents[c], at, what,
                    (unsigned long long)from, (unsigned long long)to);
                n++;
            }
        }
    }
    return n;
}

/* 11-27 DIAGNOSTIC (read-only; played: no documented record names the belt): once per session, walk the game's committed
 * private read-write memory through hf->read and log where the belt id and the four entity ids sit, so the record that
 * names the belt (a component HellForge has no name for) can be found offline. Nothing is written. */
#define FS_HUNT 0   /* 11-28: done (it found the belt beside our pack id, see FsBeltNearPack) */
#define FS_GL28 0x88C2D09AD85A7C9Full                    /* HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER */
#define FS_GL28_PACK HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK
static void FsHunt(HfMod* mod, uint64_t weapon, uint64_t pack)
{
    const HfApi* hf = HF_API(mod);
    static int done = 0;
    if (!FS_HUNT || done) return;
    done = 1;
    const uint64_t want[5] = {FS_BELT, weapon, pack, FS_GL28, (uint64_t)FS_GL28_PACK};
    const char* const wname[5] = {"BELT", "our gun", "our pack", "GL-28", "GL-28 pack"};
    int hits[5] = {0, 0, 0, 0, 0};
    const size_t CH = 1u << 20;
    uint8_t* buf = (uint8_t*)VirtualAlloc(NULL, CH + 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (buf == NULL) { hf->log(mod, "feed hunt: no buffer"); return; }
    ULONGLONG t0 = GetTickCount64();
    unsigned long long scanned = 0;
    MEMORY_BASIC_INFORMATION mi;
    for (uintptr_t a = 0x10000; a < 0x7FFFFFFF0000ull && VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi;
         a = (uintptr_t)mi.BaseAddress + mi.RegionSize)
    {
        if (mi.State != MEM_COMMIT || mi.Type != MEM_PRIVATE || (mi.Protect & 0xFF) != PAGE_READWRITE || (mi.Protect & PAGE_GUARD)) continue;
        if ((uintptr_t)mi.BaseAddress == (uintptr_t)buf) continue;
        for (uintptr_t p = (uintptr_t)mi.BaseAddress; p < (uintptr_t)mi.BaseAddress + mi.RegionSize; p += CH)
        {
            size_t n = (uintptr_t)mi.BaseAddress + mi.RegionSize - p; if (n > CH) n = CH;
            if (hf->read(p, buf, n) != 0) continue;
            scanned += n;
            for (size_t o = 0; o + 8 <= n; o += 8)
            {
                uint64_t v; memcpy(&v, buf + o, 8);
                for (int w = 0; w < 5; w++)
                {
                    if (v != want[w] || want[w] == 0 || hits[w] >= 48) continue;
                    hits[w]++;
                    uint64_t ctx[8] = {0};       /* 32 bytes before and 24 after the hit */
                    hf->read(p + o - 32, ctx, 64);
                    hf->log(mod, "feed hunt: %s at %p (region %p +0x%llX, size 0x%llX): %016llx %016llx %016llx %016llx [%016llx] %016llx %016llx %016llx",
                        wname[w], (void*)(p + o), mi.BaseAddress, (unsigned long long)(p + o - (uintptr_t)mi.BaseAddress), (unsigned long long)mi.RegionSize,
                        (unsigned long long)ctx[0], (unsigned long long)ctx[1], (unsigned long long)ctx[2], (unsigned long long)ctx[3],
                        (unsigned long long)ctx[4], (unsigned long long)ctx[5], (unsigned long long)ctx[6], (unsigned long long)ctx[7]);
                }
            }
        }
    }
    VirtualFree(buf, 0, MEM_RELEASE);
    hf->log(mod, "feed hunt: %llu MB scanned in %llu ms; hits belt %d, our gun %d, our pack %d, GL-28 %d, GL-28 pack %d (cap 48 each)",
        scanned >> 20, (unsigned long long)(GetTickCount64() - t0), hits[0], hits[1], hits[2], hits[3], hits[4]);
    /* reference points: some of our records and the GL-28's, to place the hits */
    static const char* const ref[] = {"ProjectileWeaponComponentData", "BackpackComponentData", "DepositComponentData", "UnitComponentData", "InventoryComponentData", NULL};
    for (int r = 0; ref[r] != NULL; r++)
    {
        uint32_t s1 = 0, s2 = 0, s3 = 0, s4 = 0;
        hf->log(mod, "feed hunt ref: %s our gun %p, our pack %p, GL-28 %p, GL-28 pack %p", ref[r],
            (void*)hf->component_record(ref[r], weapon, &s1), (void*)hf->component_record(ref[r], pack, &s2),
            (void*)hf->component_record(ref[r], FS_GL28, &s3), (void*)hf->component_record(ref[r], (uint64_t)FS_GL28_PACK, &s4));
    }
}

/* 11-28 (user: "shells in belt dont work"; read from the 11-27 hunt): the belt is named in a record HellForge has no name
 * for, laid out {43eb1c3c1a1860e0, 1, OUR PACK ID, 3, BELT UNIT, ...}, in a 4 KB block of private memory. This swaps a belt
 * id only where our pack's own id sits 16 bytes before it (with a small count between), so a GL-28 record, which carries
 * the GL-28 pack's id, is never touched. Other belt ids in a block that holds our pack id are only logged, with context. */
/* 12-21: OFF. The record swap never changed what spawns (the belt comes from the spawn hooks below), and this search
 * reads every small block of private memory ON THE GAME THREAD: 1 s at each data load and, through FsBeltLate, at the
 * first three pack spawns of a mission: 3,969 ms for 4,128 MB in the 12-21 play (user: "it lagged as i spawned it").
 * 1 = the old search, for research only. */
#define FS_BELT_SCAN 0
static int fsBeltDone = 0, fsBeltTries = 0, fsBeltDumped = 0, fsBeltN = 0, fsBeltChecks = 0;
static uintptr_t fsBeltAt[8];                         /* where we wrote our belt (checked again at pack spawn) */
static int FsBeltNearPack(HfMod* mod, uint64_t pack, uint64_t belt, const char* when)
{
    const HfApi* hf = HF_API(mod);
    if (!FS_BELT_SCAN) return 0;
    if (fsBeltDone || pack == 0 || belt == 0 || fsBeltTries >= 4) return 0;
    fsBeltTries++;
    const size_t MAXR = 4u << 20;                         /* the record sat in a 4 KB block: small blocks only */
    uint8_t* buf = (uint8_t*)VirtualAlloc(NULL, MAXR, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (buf == NULL) { hf->log(mod, "feed belt: no buffer"); return 0; }
    ULONGLONG t0 = GetTickCount64();
    unsigned long long scanned = 0;
    int swapped = 0, already = 0, logged = 0;
    uintptr_t here = (uintptr_t)&swapped;                 /* skip our own stack */
    MEMORY_BASIC_INFORMATION mi;
    for (uintptr_t a = 0x10000; a < 0x7FFFFFFF0000ull && VirtualQuery((LPCVOID)a, &mi, sizeof mi) == sizeof mi;
         a = (uintptr_t)mi.BaseAddress + mi.RegionSize)
    {
        uintptr_t base = (uintptr_t)mi.BaseAddress; size_t n = mi.RegionSize;
        if (mi.State != MEM_COMMIT || mi.Type != MEM_PRIVATE || (mi.Protect & 0xFF) != PAGE_READWRITE || (mi.Protect & PAGE_GUARD)) continue;
        if (n > MAXR || base == (uintptr_t)buf || (here >= base && here < base + n)) continue;
        if (hf->read(base, buf, n) != 0) continue;
        scanned += n;
        int hasPack = 0;
        for (size_t o = 0; o + 0x18 <= n; o += 8)
        {
            uint64_t v, c, w; memcpy(&v, buf + o, 8);
            if (v != pack) continue;
            hasPack = 1;
            memcpy(&c, buf + o + 8, 8); memcpy(&w, buf + o + 0x10, 8);
            if (w == belt) { already++; continue; }
            if (w != FS_BELT || c == 0 || c > 16) continue;
            if (hf->write(base + o + 0x10, &belt, 8) == 0)
            {
                swapped++; if (fsBeltN < 8) fsBeltAt[fsBeltN++] = base + o + 0x10;
                hf->log(mod, "feed belt (%s): %p +0x10 beside our pack id (count %llu): the GL-28's belt %016llx -> ours %016llx",
                    when, (void*)(base + o), (unsigned long long)c, (unsigned long long)FS_BELT, (unsigned long long)belt);
            }
        }
        if (!hasPack) continue;
        /* 11-28 played: the +0x10 swap alone left the stock rounds in the belt. The block names the belt a second time
         * (+0x218, beside floats 0.6 / 0.2 and the same node hashes): swap the block's other belt ids too, but only when
         * the block names no GL-28 entity (then it is our pack's alone). The block is dumped once for offline reading. */
        int gl = 0;
        for (size_t o = 0; o + 8 <= n; o += 8)
        {
            uint64_t v; memcpy(&v, buf + o, 8);
            if (v == FS_GL28 || v == (uint64_t)FS_GL28_PACK) { gl = 1; break; }
        }
        if (!fsBeltDumped)
        {
            fsBeltDumped = 1;
            size_t dn = n < 0x400 ? n : 0x400;
            hf->log(mod, "feed belt (%s): block %p size 0x%llX names a GL-28 entity: %s; its first 0x%llX bytes:", when, (void*)base,
                (unsigned long long)n, gl ? "YES" : "no", (unsigned long long)dn);
            for (size_t o = 0; o + 64 <= dn; o += 64)
            {
                uint64_t q[8]; memcpy(q, buf + o, 64);
                hf->log(mod, "feed belt dump +0x%03llX: %016llx %016llx %016llx %016llx %016llx %016llx %016llx %016llx", (unsigned long long)o,
                    (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3],
                    (unsigned long long)q[4], (unsigned long long)q[5], (unsigned long long)q[6], (unsigned long long)q[7]);
            }
        }
        for (size_t o = 0; o + 8 <= n && logged < 8; o += 8)   /* the block's other belt ids */
        {
            uint64_t v; memcpy(&v, buf + o, 8);
            if (v != FS_BELT || (o >= 0x10 && memcmp(buf + o - 0x10, &pack, 8) == 0)) continue;
            uint64_t ctx[12] = {0};
            hf->read(base + o - 64, ctx, sizeof ctx);
            logged++;
            int done = !gl && hf->write(base + o, &belt, 8) == 0;
            if (done) { swapped++; if (fsBeltN < 8) fsBeltAt[fsBeltN++] = base + o; }
            hf->log(mod, "feed belt (%s): other belt id at %p (block +0x%llX) %s: %016llx %016llx %016llx %016llx %016llx %016llx %016llx %016llx [%016llx] %016llx %016llx %016llx",
                when, (void*)(base + o), (unsigned long long)o, done ? "-> OURS" : (gl ? "left alone (the block names a GL-28 entity)" : "left alone (write failed)"),
                (unsigned long long)ctx[0], (unsigned long long)ctx[1], (unsigned long long)ctx[2], (unsigned long long)ctx[3],
                (unsigned long long)ctx[4], (unsigned long long)ctx[5], (unsigned long long)ctx[6], (unsigned long long)ctx[7],
                (unsigned long long)ctx[8], (unsigned long long)ctx[9], (unsigned long long)ctx[10], (unsigned long long)ctx[11]);
        }
    }
    VirtualFree(buf, 0, MEM_RELEASE);
    hf->log(mod, "feed belt (%s): %llu MB of small blocks scanned in %llu ms: %d swapped, %d already ours%s", when, scanned >> 20,
        (unsigned long long)(GetTickCount64() - t0), swapped, already, swapped + already ? "" : " (the belt stays the GL-28's)");
    if (swapped + already) fsBeltDone = 1;
    return swapped + already;
}

/* Our pack spawned and the belt was not swapped at the data load yet: try again (the record may be built later). */
static void FsBeltLate(HfMod* mod)
{
    if (g_pack == 0) return;
    if (fsBeltDone)                                       /* swapped at the data load: are our names still there? */
    {
        if (fsBeltChecks++ >= 3) return;
        uint64_t belt = HF_API(mod)->resource_hash("cookie/flak_cannon/belt");
        for (int i = 0; i < fsBeltN; i++)
        {
            uint64_t v = 0; HF_API(mod)->read(fsBeltAt[i], &v, 8);
            HF_API(mod)->log(mod, "feed belt (pack spawn): %p %s (%016llx)", (void*)fsBeltAt[i], v == belt ? "still ours" : (v == FS_BELT ? "BACK TO THE GL-28's" : "changed"), (unsigned long long)v);
        }
        return;
    }
    FsBeltNearPack(mod, g_pack, HF_API(mod)->resource_hash("cookie/flak_cannon/belt"), "pack spawn");
}

/* 11-28 (played twice: both record swaps left the stock belt, our name stayed in the record): the belt unit is spawned
 * through WorldSpawnUnit. While SpawnEntity runs for OUR pack or OUR gun, a WorldSpawnUnit of the GL-28's belt spawns
 * our belt unit instead (it sits in the same archive as the GL-28's, so it is loaded with it); a GL-28's spawn is never
 * touched. The first belt spawns are logged with what was spawning, so a belt spawned outside our spawns shows. */
static HfFn_SpawnEntity fsSpawnEntityOrig;
static HfFn_WorldSpawnUnit fsSpawnUnitOrig;
static HfMod* fsMod;
static int fsInOurs = 0, fsBeltLogs = 0, fsHooked = 0;
static uint64_t fsOurBelt = 0, fsPackId = 0, fsGunId = 0, fsCurRes = 0;
static ULONGLONG fsCurAt = 0;
static uint64_t FsSpawnEntity(void* manager, uint32_t entity, uint64_t resource, const uint8_t* info, uint64_t s5, uint64_t s6)
{
    int ours = resource != 0 && (resource == fsPackId || resource == fsGunId);
    uint64_t prev = fsCurRes;
    fsCurRes = resource; fsCurAt = GetTickCount64();
    if (ours) fsInOurs++;
    uint64_t r = fsSpawnEntityOrig(manager, entity, resource, info, s5, s6);
    if (ours) fsInOurs--;
    (void)prev;
    return r;
}
static void* FsSpawnUnit(void* world, const uint64_t* resource, const uint64_t* name, const float* pose, uint32_t s5, uint64_t s6, uint8_t s7, uint64_t s8)
{
    if (resource != NULL && *resource == FS_BELT)
    {
        int swap = fsInOurs > 0 && fsOurBelt != 0;
        if (fsBeltLogs++ < 12)
            HF_API(fsMod)->log(fsMod, "feed belt spawn: the GL-28's belt unit is spawning %s (entity spawning last: %016llx, %llu ms ago)",
                swap ? "inside our pack/gun's spawn -> OUR belt" : "outside our pack/gun's spawns: left alone",
                (unsigned long long)fsCurRes, (unsigned long long)(GetTickCount64() - fsCurAt));
        if (swap) return fsSpawnUnitOrig(world, &fsOurBelt, name, pose, s5, s6, s7, s8);
    }
    return fsSpawnUnitOrig(world, resource, name, pose, s5, s6, s7, s8);
}
static void FsHookSpawns(HfMod* mod, uint64_t weapon, uint64_t pack, uint64_t belt)
{
    fsMod = mod; fsPackId = pack; fsGunId = weapon; fsOurBelt = belt;
    if (fsHooked) return;
    fsHooked = 1;
    int a = hf_hook_SpawnEntity(mod, FsSpawnEntity, &fsSpawnEntityOrig, 0);
    int b = hf_hook_WorldSpawnUnit(mod, FsSpawnUnit, &fsSpawnUnitOrig, 0);
    HF_API(mod)->log(mod, "feed belt spawn: hooks SpawnEntity %d, WorldSpawnUnit %d (0 = in place); our belt unit %016llx", a, b, (unsigned long long)belt);
}

/* After each entity-data load: our gun and pack name our belt and casing. */
static void FeedSwap(HfMod* mod, uint64_t weapon, uint64_t pack)
{
    const HfApi* hf = HF_API(mod);
    uint64_t belt = hf->resource_hash("cookie/flak_cannon/belt"), fx = hf->resource_hash("cookie/flak_cannon/casing_fx");
    int nb = 0, nc = 0, beltOk = 1;
    uint32_t s = 0;
    /* our belt is a unit (with its skeleton, ragdoll and state machine): if the GL-28's belt is an entity of its own (a
     * record names its unit), a record naming it means the entity, which we have no copy of: leave the belt alone */
    if (hf->component_record("UnitComponentData", FS_BELT, &s) != 0)
    {
        hf->log(mod, "feed: the GL-28's belt %016llx is an entity of its own (it has a unit record): the belt is NOT swapped", (unsigned long long)FS_BELT);
        beltOk = 0;
    }
    if (weapon != 0) { if (beltOk) nb += FsSwapIn(mod, weapon, "gun", FS_BELT, belt, "belt"); nc += FsSwapIn(mod, weapon, "gun", FS_CASING, fx, "casing effect"); }
    if (pack != 0) { if (beltOk) nb += FsSwapIn(mod, pack, "pack", FS_BELT, belt, "belt"); nc += FsSwapIn(mod, pack, "pack", FS_CASING, fx, "casing effect"); }
    if (beltOk) FsHookSpawns(mod, weapon, pack, belt);
    if (beltOk && nb == 0)
    {
        hf->log(mod, "feed: no documented record of our gun or pack names the GL-28's belt %016llx: %s", (unsigned long long)FS_BELT,
            FS_BELT_SCAN ? "looking beside our pack id" : "the belt comes from the spawn hooks (memory search off)");
        fsBeltDone = 0; fsBeltTries = 0; fsBeltN = 0; fsBeltChecks = 0;   /* a new data load: its records are fresh */
        if (FsBeltNearPack(mod, pack, belt, "data load") == 0) FsHunt(mod, weapon, pack);
    }
    if (nc == 0) hf->log(mod, "feed: no record of our gun or pack names the GL-28's casing effect %016llx: the casings stay the GL-28's", (unsigned long long)FS_CASING);
}

#endif
