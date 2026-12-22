/* 0.1.28 the Epoch warning-beep hunt, round 2 (config.h TL_CHARGE_MUTE). Played 0.1.27: "beeps still on" (0.1.26 zeroed six
 * id-like words of the charge record's per-level blocks: they were not sounds). Found offline (hd2q, 12-21): the Epoch's own
 * sound bank (content/audio/wep_plasma_blaster, 85D9C997EA4BE242, in the Epoch's archive a7b23b55209766ae) holds 25 Wwise
 * events, and NONE of them is referenced by the Epoch's unit, state machine or animations; the charge record's unknown words
 * are in no Epoch bank either. So the beep is posted from a record of the gun's game data, as the firing sound is
 * (ProjectileWeapon fire_single_audio_event = 0000e3d1, the first of the 25). This sweep reads every weapon component record
 * the SDK maps, the Epoch's (read only, to log where its events sit) and OUR gun's: any of the 25 events in OUR own record
 * (never one the Epoch shares) is zeroed. Our own sounds (tl_charge / tl_ready / tl_fire ...) play through our own player,
 * not these fields, so they stay. Every hit is logged with its component and offset, to undo one if a wanted sound goes. */
static const uint32_t kEpochEvents[25] = {
    0x0000e3d1u, 0x22dbab48u, 0x23428c82u, 0x32adba12u, 0x370e0778u, 0x464412e0u, 0x56d001dcu, 0x5c77b61cu, 0x6032e41au,
    0x61f0a1b5u, 0x6b9b9e83u, 0x84f6e501u, 0x8d4464e2u, 0x8f4467cbu, 0x8f4c654cu, 0x90b5c8cdu, 0xa95c5529u, 0xab4a9e0fu,
    0xbace6c7au, 0xbf3ce793u, 0xccb04b8cu, 0xd909b5b7u, 0xd959ce8bu, 0xe53f7c05u, 0xfe3d1117u};
static int BeepIsEvent(uint32_t v) { for (int i = 0; i < 25; i++) if (kEpochEvents[i] == v) return 1; return 0; }

/* one component: log the Epoch's events in it; zero them in ours (when ours is its own) */
static int BeepSweepOne(HfMod* mod, HfRef ours, const char* comp, uint32_t layout, uint32_t size, int* seenEpoch)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* r = (uint8_t*)hf->record(mod, ours, comp, layout, size);
    const uint8_t* e = (const uint8_t*)hf->record(mod, HF_ENTITY_PLAS45_EPOCH, comp, layout, size);
    int zeroed = 0;
    for (uint32_t o = 0; e != NULL && o + 4 <= size; o += 4)
    {
        uint32_t v; memcpy(&v, e + o, 4);
        if (v == 0 || !BeepIsEvent(v)) continue;
        (*seenEpoch)++;
        const char* fate = r == NULL ? "ours has no record of its own: LEFT" : r == e ? "ours IS the Epoch's: LEFT" : TL_CHARGE_MUTE ? "ZEROED on ours" : "left (TL_CHARGE_MUTE 0)";
        hf->log(mod, "beep hunt: Epoch %s +0x%03x = sound event %08x: %s", comp, o, v, fate);
    }
    if (r == NULL || r == e) return 0;
    for (uint32_t o = 0; o + 4 <= size; o += 4)
    {
        uint32_t v; memcpy(&v, r + o, 4);
        if (v == 0 || !BeepIsEvent(v)) continue;
        uint32_t ev = 0; if (e != NULL) memcpy(&ev, e + o, 4);
        int inherited = ev == v;   /* only what our copy took from the Epoch at the same place: a chance match elsewhere is no sound */
        if (TL_CHARGE_MUTE && inherited) { memset(r + o, 0, 4); zeroed++; }
        else hf->log(mod, "beep hunt: OUR %s +0x%03x = %08x, not at that place in the Epoch's record: left (no sound field)", comp, o, v);
    }
    return zeroed;
}

#define TL_BEEP_ONE(T) n += BeepSweepOne(mod, ours, T##_INFO, (uint32_t)sizeof(T), &seen); comps++;
static void BeepSweep(HfMod* mod, HfRef ours)
{
    int n = 0, seen = 0, comps = 0;
    TL_BEEP_ONE(HfProjectileWeapon) TL_BEEP_ONE(HfWeaponData) TL_BEEP_ONE(HfWeaponMagazine) TL_BEEP_ONE(HfWeaponCharge)
    TL_BEEP_ONE(HfWeaponReload) TL_BEEP_ONE(HfWeaponRounds) TL_BEEP_ONE(HfWeaponHeat) TL_BEEP_ONE(HfWeaponWindUp)
    TL_BEEP_ONE(HfWeaponCustomization) TL_BEEP_ONE(HfEquipment) TL_BEEP_ONE(HfWieldable) TL_BEEP_ONE(HfAttachable)
    TL_BEEP_ONE(HfLoadoutEntry) TL_BEEP_ONE(HfUnit)
    HF_API(mod)->log(mod, "beep hunt: %d components read, %d Epoch sound-event fields found in the Epoch's records, %d zeroed on OUR gun", comps, seen, n);
}

/* 0.1.29 round 3 (played 0.1.28: "still beeps when the normal epoch would detonate"; the sweep above zeroed 5 Epoch events in
 * our WeaponData + ProjectileWeapon, the beep stayed). The Epoch's other 19 events are in no game file readable on disk (hd2q
 * full scan 12-21: only the sound tables hold them), so the records that post them live in the game's rule tables, which
 * exist only in memory: tables HellForge does not map. Each table is a private read-write allocation that starts
 * {index, type, "LDLD", 1, type} (as Dune-Warbond-Fix / Scope of Authority find them), then 16-byte hash rows
 * {entity u64, record u32, ..}, then the records. Our gun's records are byte copies of the Epoch's, so an Epoch event v at A1
 * in the Epoch's record has its twin at A2 = A1 + (our record - Epoch's record) x stride. A2 is zeroed only when that holds:
 * another word with the same value, the step a whole multiple of the record-number gap, a stride of 4..8192 bytes. Anything
 * else is only logged. */
static int BeepRow(const uint8_t* b, size_t n, uint64_t ent, uint32_t* rec)
{
    for (size_t o = 32; o + 16 <= n; o += 8)
        if (memcmp(b + o, &ent, 8) == 0) { memcpy(rec, b + o + 8, 4); return 1; }
    return 0;
}
static void BeepTables(HfMod* mod, uint64_t ours)
{
    const HfApi* hf = HF_API(mod);
    MEMORY_BASIC_INFORMATION mbi; uintptr_t at = 0x10000;
    int tables = 0, found = 0, zeroed = 0, lines = 0;
    const uint64_t epoch = HF_ENTITY_PLAS45_EPOCH;
    while (VirtualQuery((LPCVOID)at, &mbi, sizeof mbi) == sizeof mbi)
    {
        uintptr_t base = (uintptr_t)mbi.BaseAddress; size_t n = mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE && mbi.Protect == PAGE_READWRITE && mbi.AllocationBase == mbi.BaseAddress && n >= 64)
        {
            uint8_t* b = (uint8_t*)base; uint32_t h[5]; memcpy(h, b, sizeof h);
            if (memcmp(&h[2], "LDLD", 4) == 0 && h[3] == 1 && h[1] == h[4])
            {
                tables++;
                uint32_t iE = 0, iO = 0; int hasE = BeepRow(b, n, epoch, &iE), hasO = BeepRow(b, n, ours, &iO);
                for (size_t a1 = 32; a1 + 4 <= n; a1 += 4)
                {
                    uint32_t v; memcpy(&v, b + a1, 4);
                    if (v == 0 || !BeepIsEvent(v)) continue;
                    found++;
                    int done = 0;
                    if (hasE && hasO && iO != iE)
                        for (size_t a2 = 32; a2 + 4 <= n && !done; a2 += 4)
                        {
                            uint32_t w; memcpy(&w, b + a2, 4);
                            if (a2 == a1 || w != v) continue;
                            long long step = (long long)a2 - (long long)a1, gap = (long long)iO - (long long)iE;
                            if (step % gap != 0) continue;
                            long long s = step / gap;
                            if (s < 4 || s > 8192) continue;
                            if (TL_CHARGE_MUTE) { memset(b + a2, 0, 4); zeroed++; }
                            done = 1;
                            if (lines++ < 40) hf->log(mod, "beep hunt 3: table %08x: Epoch event %08x at +0x%zx (record %u), our copy at +0x%zx (record %u, stride %lld): %s",
                                h[1], v, a1, iE, a2, iO, s, TL_CHARGE_MUTE ? "ZEROED" : "left");
                        }
                    if (!done && lines++ < 40) hf->log(mod, "beep hunt 3: table %08x: event %08x at +0x%zx: no copy of ours paired (Epoch row %s, our row %s)",
                        h[1], v, a1, hasE ? "found" : "missing", hasO ? "found" : "missing");
                }
            }
        }
        uintptr_t next = base + n; if (next <= at) break; at = next;
    }
    hf->log(mod, "beep hunt 3: %d rule tables read, %d Epoch sound events in them, %d zeroed on our gun's copies", tables, found, zeroed);
}
