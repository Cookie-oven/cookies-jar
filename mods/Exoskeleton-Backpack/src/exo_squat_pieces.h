/* exo_squat_pieces.h (0.0.61): the squat on the armour you SEE (included once, by exo_k.c, after exo_squat_draw.h).
 *
 * The user (11-24, after 0.0.53..0.0.58): "animation seems to apply to the exosuit model, not the player as well".
 * Why (RE, 11-24, side-session note helldiver-body-is-armour-pieces.md): the Helldiver you see is not the avatar unit
 * but separate armour PIECE units (torso, hip, legs, arms, shoulders, helmet), each with its own partial skeleton named
 * like the avatar's (root > boss > hips > r_thigh > r_knee > r_foot ...). The game copies the avatar's pose into them
 * BEFORE the render step, so the squat written on the avatar in the render step moved only what hangs on the avatar (the
 * frames), not the pieces.
 *
 * squat_pieces (settings):
 *   0  nothing.
 *   1  (default) the diagnostic, nothing visible: once every 5 s in a mission, finds the pieces on your Helldiver and logs
 *      them (T0); compares their bones to the avatar's (T2: copies of the locals? chained as read?); and moves one piece
 *      knee 0.5 mm for one frame (T3: does update_unit move the piece's foot; does the game write the knee again
 *      next frame?).
 *   2  also draws the squat on the pieces (only with squat_pose = 1): the avatar's squat bones written into each piece
 *      whose bones are copies of the avatar's, then update_unit on it. Logs how far the pieces were off the drawn avatar
 *      before (T1) and after (T3). */

#define SPC_MAX 24
#define SPC_WORLD_UNITS 0x2305B8u   /* main world: u32 unit count; at +8 the Unit* array (HellForge's terminal_camera.c) */
#define SPC_MARK 0.0005f            /* the marker test: 0.5 mm */
/* 0.0.65: the avatar's bones under boss (all 88 of its 107 nodes there, read from the avatar unit 4D1C334D294DFA97): a
 * piece's node of one of these names is placed where the avatar's is, after the squat is drawn on the avatar. */
static const uint32_t kSpcCopy[] = {
    0x9b115563u, 0x3aa35d36u, 0x668f6a68u, 0x748f4281u, 0xccf501c7u, 0x3ac8154au, 0x46ddad11u, 0x68bbeb52u,
    0xa7eef23fu, 0x8e1c9de6u, 0x8fd2dfecu, 0x8eb19d6au, 0xecd5bb39u, 0x2439f45fu, 0x58d886fbu, 0x000922d7u,
    0x8464fb0eu, 0x019cd5f2u, 0x96f77332u, 0x5a4bbaa2u, 0xec864c61u, 0x37ef0820u, 0x7778af66u, 0x07fa5adau,
    0xe80d437bu, 0xb298a52au, 0x17cc8a35u, 0x8f5f24eeu, 0xf60f949au, 0x6da25ec6u, 0x24e80249u, 0x41225fd0u,
    0x23d310e7u, 0xba2e9532u, 0x19079487u, 0xc4787b4eu, 0xf172a6b0u, 0x03752c98u, 0x154cc798u, 0x1ca2cd66u,
    0x5c0c68d3u, 0x4194399du, 0x7a19e054u, 0xd5371e86u, 0x30545cb9u, 0x7881f640u, 0x2db8f964u, 0xa2917eeau,
    0xe4767875u, 0xda6cc994u, 0x83e16077u, 0xc7d1ff28u, 0xb15bab98u, 0x6cd7940du, 0xb7d89ff0u, 0xc2235d63u,
    0xdf1f5d92u, 0xf6786e3cu, 0xb2bcd839u, 0x062582dbu, 0x1620b2ceu, 0x82403d12u, 0x31e34dacu, 0x9310b36cu,
    0x248004f5u, 0xaeabde5fu, 0x73993beau, 0x37afb85cu, 0xe547e5d3u, 0x9fec40e2u, 0x45a97d42u, 0x681590e9u,
    0x64e43eaeu, 0x9ff1abbau, 0x460b4ae6u, 0x439fbe77u, 0xc00a02c6u, 0x4fdd3337u, 0x89723b1eu, 0xd6c13eb5u,
    0xf355b296u, 0x6f6e4346u, 0xe9ecca21u, 0x8c5570c9u, 0x8ae2e60au, 0x75275facu, 0x1a2a6ef2u, 0x9da9fbc6u,
};
#define SPC_COPY (int)(sizeof kSpcCopy / sizeof kSpcCopy[0])
typedef struct
{
    uint32_t ref;
    int32_t node[SP_N];
    uint16_t has, wrote;            /* bits by SP_ */
    uint8_t copy;                   /* its squat bones were copies of the avatar's (T2) */
    uint8_t drawn;                  /* 0.0.65: its world poses are the drawn squat's (given back as the avatar's at the end) */
    int pairs;                      /* 0.0.65: its nodes of kSpcCopy names, and the avatar's node of that name */
    uint16_t pn[SPC_COPY], an[SPC_COPY];
    float last[SP_N][16];
} SpcPiece;
static struct
{
    uint32_t avatarRef; double next; int n, scans, lines, t2, more;
    int16_t av[SPC_COPY];            /* 0.0.65: the avatar's node of each kSpcCopy name (0: none) */
    SpcPiece p[SPC_MAX];
    int mark, markTries; uint32_t markRef; int32_t markKnee, markFoot; float markSet[16], markOrig[16];
    struct { unsigned frames; float before, after; int pieces; } stat;
} g_spc;

static void SpcLog(const char* fmt, ...)
{
    if (g_spc.lines >= 80) return;
    g_spc.lines++;
    char text[600];
    va_list ap;
    va_start(ap, fmt); vsnprintf(text, sizeof text, fmt, ap); va_end(ap);
    FrLog("squat pieces: %s", text);
}
static int SpcGraph(uintptr_t unit, uintptr_t* locals, uintptr_t* worlds)
{
    uintptr_t table, graph, sg;
    if (!FrPtr(unit, &table) || !FrPtr(table + 0xE8u, &graph)) return 0;
    return (sg = ((ApGraphFn)graph)(unit)) != 0 && FrPtr(sg + 0x20u, locals) && FrPtr(sg + 0x28u, worlds);
}
static int SpcBones(SpcPiece* p, char* out, size_t cap)
{
    int k = 0; size_t at = 0; out[0] = 0;
    for (int n = 0; n < SP_N; n++)
        if (p->has & (1u << n)) { k++; if (at < cap) at += (size_t)snprintf(out + at, cap - at, "%s%s", at ? " " : "", kSpLabel[n]); }
    if (!k) snprintf(out, cap, "none of the squat bones");
    return k;
}

/* T0: the units of the main world whose boss bone sits on your Helldiver's boss (1 mm), not your Helldiver itself. Only
 * units of the avatar's own class are looked at (their scene-graph call is the one already used on the avatar). */
static void SpcScan(uint32_t aref, uintptr_t aunit, uintptr_t world, const float aroot[16], const float aboss[16])
{
    uint32_t count = U32(world + SPC_WORLD_UNITS, 0);
    uintptr_t units = 0, atab = 0;
    double t0 = SdNow();
    g_spc.n = 0; g_spc.more = 0; g_spc.avatarRef = aref; g_spc.next = t0 + 5.0; g_spc.scans++; g_spc.t2 = 0;
    if (!FrPtr(aunit, &atab) || count == 0 || count > 200000 || !FrPtr(world + SPC_WORLD_UNITS + 8u, &units))
    { if (g_spc.scans <= 3) SpcLog("the world's unit list does not read (count %u): no pieces looked for", count); return; }
    for (int c = 0; c < SPC_COPY; c++)   /* 0.0.65: the avatar's own node of each name */
    {
        uint32_t k = g_frHasNode(aref, kSpcCopy[c]) ? g_frNodeIndex(aref, kSpcCopy[c]) : 0;
        g_spc.av[c] = (int16_t)(k > 0 && k <= 1024 ? k : 0);
    }
    unsigned close3 = 0, boss = 0, off = 0, other = 0;
    float offMin = 1e9f;
    for (uint32_t i = 0; i < count; i++)
    {
        uintptr_t unit, tab, locals, worlds;
        float r[16], bw[16];
        if (!FrPtr(units + 8u * (uintptr_t)i, &unit) || unit == aunit) continue;
        if (!FrPtr(unit, &tab) || tab != atab) { other++; continue; }
        if (!SpcGraph(unit, &locals, &worlds) || !Rd(worlds, r, sizeof r) || !(ApDist(r + 12, aroot + 12) < 3.0f)) continue;
        close3++;
        uint32_t ref = U32(unit + 8u, 0);
        if (!ref || ref == aref || !g_frHasNode(ref, kSpName[SP_BOSS])) continue;
        boss++;
        uint32_t bi = g_frNodeIndex(ref, kSpName[SP_BOSS]);
        float e = bi > 0 && bi <= 1024 && Rd(worlds + (uintptr_t)bi * 64u, bw, sizeof bw) ? ApDist(bw + 12, aboss + 12) : 9.0f;
        if (!(e <= 0.001f)) { off++; if (e < offMin) offMin = e; continue; }
        if (g_spc.n >= SPC_MAX) { g_spc.more++; continue; }
        SpcPiece* p = &g_spc.p[g_spc.n++];
        memset(p, 0, sizeof *p);
        p->ref = ref;
        for (int n = 0; n < SP_N; n++)
        {
            p->node[n] = -1;
            if (!g_frHasNode(ref, kSpName[n])) continue;
            uint32_t k = g_frNodeIndex(ref, kSpName[n]);
            if (k > 0 && k <= 1024) { p->node[n] = (int32_t)k; p->has |= (uint16_t)(1u << n); }
        }
        for (int c = 0; c < SPC_COPY; c++)   /* 0.0.65 */
        {
            if (!g_spc.av[c] || !g_frHasNode(ref, kSpcCopy[c])) continue;
            uint32_t k = g_frNodeIndex(ref, kSpcCopy[c]);
            if (k > 0 && k <= 1024) { p->pn[p->pairs] = (uint16_t)k; p->an[p->pairs] = (uint16_t)g_spc.av[c]; p->pairs++; }
        }
    }
    if (g_spc.scans > 3 && g_spc.scans % 60 != 0) return;   /* the first three, then one every 5 min */
    SpcLog("scan %d: %u unit(s) in the world (%u of another class), %u within 3 m of your Helldiver (unit %08X), %u with a boss bone; "
           "%d piece(s) ON your boss (1 mm)%s, %u off it (closest %.1f cm); %.2f ms",
        g_spc.scans, count, other, close3, aref, boss, g_spc.n, g_spc.more ? " (more not kept)" : "", off, off ? 100.0 * offMin : 0.0, 1000.0 * (SdNow() - t0));
    if (g_spc.scans <= 1)
        for (int i = 0; i < g_spc.n; i++)
        {
            char bones[160];
            int k = SpcBones(&g_spc.p[i], bones, sizeof bones);
            SpcLog("  piece unit %08X: %d squat bone(s): %s; %d bone(s) it shares with the avatar", g_spc.p[i].ref, k, bones, g_spc.p[i].pairs);
        }
}

/* T2 (an unposed frame): each piece's bones against the avatar's: the locals (all 15 numbers), the world positions, and
 * the piece's own chain (a bone's world = its local on its parent's world, where the piece has the parent). */
static void SpcCompare(uintptr_t alocals, uintptr_t aworlds, const int32_t anode[SP_N])
{
    int copies = 0;
    for (int i = 0; i < g_spc.n; i++)
    {
        SpcPiece* p = &g_spc.p[i];
        uintptr_t unit = g_frUnit(p->ref), locals, worlds;
        if (!unit || U32(unit + 8u, ~p->ref) != p->ref || !SpcGraph(unit, &locals, &worlds)) { SpcLog("  piece %08X: gone before the compare", p->ref); continue; }
        float lMax = 0, wMax = 0, cMax = 0;
        int shared = 0, chained = 0, bad = 0;
        for (int n = 0; n < SP_N; n++)
        {
            if (!(p->has & (1u << n))) continue;
            float pl[16], pw[16], al[16], aw[16];
            if (!Rd(locals + (uintptr_t)p->node[n] * 64u, pl, 64) || !Rd(worlds + (uintptr_t)p->node[n] * 64u, pw, 64) ||
                !Rd(alocals + (uintptr_t)anode[n] * 64u, al, 64) || !Rd(aworlds + (uintptr_t)anode[n] * 64u, aw, 64)) { bad++; continue; }
            shared++;
            for (int k = 0; k < 15; k++) { float d = fabsf(pl[k] - al[k]); if (!(d <= 9.0f)) d = 9.0f; if (d > lMax) lMax = d; }
            float dw = ApDist(pw + 12, aw + 12);
            if (!(dw <= 9.0f)) dw = 9.0f;
            if (dw > wMax) wMax = dw;
            int up = kSpParent[n];
            float upw[16];
            if (up >= 0 && (p->has & (1u << up)) && Rd(worlds + (uintptr_t)p->node[up] * 64u, upw, 64))
            {
                ApXf l, w, g;
                ApFromLocal(pl, &l); ApFromWorld(upw, &w); ApMul(&l, &w, &g);
                float e = ApDist(g.t, pw + 12);
                if (!(e <= 9.0f)) e = 9.0f;
                if (e > cMax) cMax = e;
                chained++;
            }
        }
        p->copy = shared > 0 && !bad && lMax < 1e-3f && wMax < 0.001f;
        copies += p->copy;
        SpcLog("  T2 piece %08X: %d bone(s) read%s; locals off the avatar's up to %.5f, world positions up to %.2f mm; %d bone(s) chained on their parent, worst %.2f mm -> %s",
            p->ref, shared, bad ? " (some did not read)" : "", (double)lMax, 1000.0 * wMax, chained, 1000.0 * cMax,
            p->copy ? "a COPY of the avatar's pose (drawn on in squat_pieces 2)" : "NOT a copy (left alone)");
    }
    SpcLog("T2: %d of %d piece(s) carry the avatar's own locals", copies, g_spc.n);
}

/* T3, nothing visible: one piece knee moved 0.5 mm for one frame. Stage 1 writes it and updates the piece (does its foot
 * move?); stage 2, the next render step, reads it again (did the game write it back from the avatar?) and puts it back. */
static void SpcMark(uintptr_t world, uintptr_t alocals, const int32_t anode[SP_N])
{
    if (g_spc.mark == 2 || g_spc.markTries >= 3) return;
    if (g_spc.mark == 1)
    {
        g_spc.mark = 2;
        uintptr_t unit = g_frUnit(g_spc.markRef), locals, worlds;
        float cur[16], av[16];
        if (!unit || U32(unit + 8u, ~g_spc.markRef) != g_spc.markRef || !SpcGraph(unit, &locals, &worlds) ||
            !Rd(locals + (uintptr_t)g_spc.markKnee * 64u, cur, 64)) { SpcLog("T3: the marked piece is gone a frame later"); return; }
        int kept = SdSame(cur, g_spc.markSet), back = SdSame(cur, g_spc.markOrig);
        int avSame = Rd(alocals + (uintptr_t)anode[SP_RKNEE] * 64u, av, 64) && SdSame(cur, av);
        SpcLog("T3 next frame: the piece knee %s%s",
            kept ? "STILL holds our 0.5 mm (the game does not write piece bones each frame: what we write stays, and must be put back)"
                 : back ? "is back to its old value (the game writes piece bones each frame)"
                        : "holds a new value (the game writes piece bones each frame)",
            avSame ? "; it equals the avatar's knee" : "; it is not the avatar's knee");
        if (kept) { g_frSetPose(g_spc.markRef, g_spc.markKnee, g_spc.markOrig); g_frUpdate(world, unit); }
        return;
    }
    for (int i = 0; i < g_spc.n; i++)   /* stage 1: the first piece with a right knee and foot */
    {
        SpcPiece* p = &g_spc.p[i];
        if (!(p->has & (1u << SP_RKNEE)) || !(p->has & (1u << SP_RFOOT))) continue;
        uintptr_t unit = g_frUnit(p->ref), locals, worlds;
        float l[16], f0[16], f1[16], k1[16];
        if (!unit || !SpcGraph(unit, &locals, &worlds) || !Rd(locals + (uintptr_t)p->node[SP_RKNEE] * 64u, l, 64) ||
            !Rd(worlds + (uintptr_t)p->node[SP_RFOOT] * 64u, f0, 64)) continue;
        g_spc.markTries++;
        memcpy(g_spc.markOrig, l, 64); memcpy(g_spc.markSet, l, 64);
        g_spc.markSet[9] += SPC_MARK;
        g_frSetPose(p->ref, p->node[SP_RKNEE], g_spc.markSet);
        g_frUpdate(world, unit);
        int set = Rd(locals + (uintptr_t)p->node[SP_RKNEE] * 64u, k1, 64) && SdSame(k1, g_spc.markSet);
        float moved = Rd(worlds + (uintptr_t)p->node[SP_RFOOT] * 64u, f1, 64) ? ApDist(f1 + 12, f0 + 12) : -1.0f;
        g_spc.markRef = p->ref; g_spc.markKnee = p->node[SP_RKNEE]; g_spc.markFoot = p->node[SP_RFOOT];
        g_spc.mark = 1;
        SpcLog("T3: piece %08X's r_knee moved %.1f mm: the write %s; after update_unit on the piece its r_foot moved %.2f mm (%s)",
            p->ref, 1000.0 * SPC_MARK, set ? "landed" : "did NOT land", 1000.0 * moved,
            moved > 0.0002f ? "the piece's bones follow its locals: writing pieces can draw the squat" : "the foot did not follow");
        return;
    }
}

/* Each render step, before the squat is drawn on the avatar (exo_k.c's SqBeforeFrames): T0 / T2 / T3, unposed frames only. */
static void SpcStep(void)
{
    if (g_set.squat_pieces <= 0 || !g_frHasNode || !g_frNodeIndex || !g_frSetPose || !g_frUpdate || !g_frUnit || !g_frWorld) return;
    for (int n = 0; n < SP_N; n++) if (g_sd[0].wrote[n]) return;   /* our squat is on the avatar now: not an unposed frame */
    if (g_sd[0].kind) return;
    uint64_t who = (uint64_t)InterlockedCompareExchange64(&g_frWho, 0, 0);
    uint32_t avatar = (uint32_t)(who >> 32), aref = avatar ? FrRefOf(avatar) : 0;
    uintptr_t world = g_frWorld(), aunit, alocals, aworlds;
    float aroot[16], aboss[16];
    int32_t anode[SP_N];
    if (!aref || !world || !SdGraph(aref, &aunit, &alocals, &aworlds) || !Rd(aworlds, aroot, sizeof aroot)) return;
    for (int n = 0; n < SP_N; n++)
    {
        uint32_t k = g_frHasNode(aref, kSpName[n]) ? g_frNodeIndex(aref, kSpName[n]) : 0;
        if (k == 0 || k > 1024) return;
        anode[n] = (int32_t)k;
    }
    if (!Rd(aworlds + (uintptr_t)anode[SP_BOSS] * 64u, aboss, sizeof aboss)) return;
    if (g_spc.mark == 1) { SpcMark(world, alocals, anode); return; }   /* the marker's second frame first */
    if (aref != g_spc.avatarRef || SdNow() >= g_spc.next) { SpcScan(aref, aunit, world, aroot, aboss); return; }
    if (!g_spc.t2 && g_spc.n) { g_spc.t2 = 1; if (g_spc.scans <= 3) SpcCompare(alocals, aworlds, anode); return; }
    if (g_spc.n) SpcMark(world, alocals, anode);
}

/* squat_pieces 2, in SdPoseBody after the avatar is drawn and updated. 0.0.65: the 0.0.61 test (piece bones a COPY of
 * the avatar's? 0 of 16; a piece knee moved 0.5 mm moved nothing below it, and the game never wrote it back) says the
 * game places each piece's nodes from the avatar's WORLD poses, not from local poses. So the drawn avatar's world pose of
 * every bone a piece shares with it (kSpcCopy) is written straight into the piece's world poses. */
static void SpcDraw(uint32_t aref, uintptr_t world, uintptr_t aworlds, const int32_t anode[SP_N], const float out[SP_N][16])
{
    (void)world; (void)anode; (void)out;
    if (g_set.squat_pieces < 2 || aref != g_spc.avatarRef) return;
    int drawn = 0;
    for (int i = 0; i < g_spc.n; i++)
    {
        SpcPiece* p = &g_spc.p[i];
        uintptr_t unit = g_frUnit(p->ref), locals, worlds;
        if (!p->pairs || !unit || U32(unit + 8u, ~p->ref) != p->ref || !SpcGraph(unit, &locals, &worlds)) continue;
        int wrote = 0;
        for (int k = 0; k < p->pairs; k++)
        {
            float aw[16], pw[16];
            uintptr_t at = worlds + (uintptr_t)p->pn[k] * 64u;
            if (!Rd(aworlds + (uintptr_t)p->an[k] * 64u, aw, 64) || !Rd(at, pw, 64)) continue;
            float e = ApDist(pw + 12, aw + 12);   /* T1: the piece before ours, against the avatar as drawn */
            if (e <= 9.0f && e > g_spc.stat.before) g_spc.stat.before = e;
            memcpy((void*)at, aw, 64);
            if (Rd(at, pw, 64) && memcmp(pw, aw, 64) == 0) wrote++;
        }
        if (wrote) { p->drawn = 1; drawn++; }
    }
    if (drawn) { g_spc.stat.frames++; g_spc.stat.pieces = drawn; }
}
/* 0.0.65: the frame after a squat (the avatar is the game's own again): each drawn piece gets the avatar's world poses once
 * more, in case the game copies them only when something changes. Then the report. */
static void SpcPutBack(uint32_t aref)
{
    int any = 0;
    for (int i = 0; i < g_spc.n; i++) any |= g_spc.p[i].drawn;
    if (!any && !g_spc.stat.frames) return;
    if (g_spc.stat.frames)
    {
        SpcLog("the squat drawn on %d piece(s) for %u frame(s): before ours they were up to %.1f cm off the drawn avatar (T1: how far the game alone was from the squat)",
            g_spc.stat.pieces, g_spc.stat.frames, 100.0 * g_spc.stat.before);
        memset(&g_spc.stat, 0, sizeof g_spc.stat);
    }
    uintptr_t aunit, alocals, aworlds;
    int haveAvatar = aref && aref == g_spc.avatarRef && SdGraph(aref, &aunit, &alocals, &aworlds);
    int stale = 0;
    for (int i = 0; i < g_spc.n; i++)
    {
        SpcPiece* p = &g_spc.p[i];
        if (!p->drawn) continue;
        p->drawn = 0;
        uintptr_t unit = g_frUnit(p->ref), locals, worlds;
        if (!haveAvatar || !unit || U32(unit + 8u, ~p->ref) != p->ref || !SpcGraph(unit, &locals, &worlds)) continue;
        for (int k = 0; k < p->pairs; k++)
        {
            float aw[16], pw[16];
            uintptr_t at = worlds + (uintptr_t)p->pn[k] * 64u;
            if (!Rd(aworlds + (uintptr_t)p->an[k] * 64u, aw, 64) || !Rd(at, pw, 64)) continue;
            if (memcmp(aw, pw, 64) != 0) { stale++; memcpy((void*)at, aw, 64); }
        }
    }
    if (g_spc.lines < 80) SpcLog("after the squat: %d piece bone(s) were not the avatar's own (0: the game places the pieces itself every frame)", stale);
}
