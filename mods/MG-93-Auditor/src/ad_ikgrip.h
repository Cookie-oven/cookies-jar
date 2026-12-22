/* MG-93 Auditor 0.2.6: the left hand on OUR front grip in first person, with our model as it is (user 12-16: "first person still has
 * weird grip", "make it work with our model").
 * Why: in third person the game's left-arm IK (chain 0C92A44D) pulls the hand to the gun's IK_left node, which build_auditor.py put on
 * our front grip. Aiming down the sights the game switches that IK off (the Maxigun's sights pose holds its side handle by itself), so
 * the fist floats where the Maxigun's handle would be.
 * What: the engine's IK switch (exe+0x203A80, the one Dual-Wield 2 hooks; HellForge chains hooks) is watched for your Helldiver's left
 * arm, so we always know what the game last asked for. Once a frame, before the world's scene update, while the Auditor is in your
 * hands, layer 3 sits in its sights state (59) and neither a throw / melee (layer 9 idle 235) nor a reload (layer 10 idle 585) is on, the
 * left-arm IK is held on; otherwise it is exactly what the game asked for. Layer states are read as offsets into the machine's data
 * (animlab sm.py, 4D1C334D294DFA97); our reload copy has the same layout. */
#pragma once

#define AD_X_IKSET 0x203A80u
/* 0.2.8: Dual-Wield 2 hooks this switch first (MinHook: its first instruction, exactly 5 bytes, becomes a jump), so the pin is also checked
 * from byte 5 on when byte 0 is a jump; HellForge chains our hook after theirs */
#define AD_X_IKSET_PIN_REST "48 89 74 24 10 57 48 83 EC 20 41 0F B6 F8 8B F2 E8 26 9E E9 FF 48 8B C8 48 8B D8 4C 8B 08 41 FF 91 B0 01 00 00"
#define AD_X_IKSET_PIN "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 41 0F B6 F8 8B F2 E8 26 9E E9 FF 48 8B C8 48 8B D8 4C 8B 08 41 FF 91 B0 01 00 00"
#define AD_SM_BLENDER 0x30u
#define AD_SM_IK_NAMES 0x188u
#define AD_IK_LEFT 0x0C92A44Du
#define AD_L3_SIGHTS 0x96290u        /* layer 3 state 59 (sights); 60 hip is 0x967E0 */
#define AD_L9_IDLE 0x281D80u         /* layer 9 state 235 */
#define AD_L10_IDLE 0x859BC0u        /* layer 10 state 585 */

typedef void (*AdIkSetFn)(uint32_t unit, uint32_t index, uint8_t on);
static struct { int state, idx, game, forced, told; uint32_t unit; uintptr_t sm; AdIkSetFn next; } g_ik = {0, -1, 1, 0, 0, 0, 0, NULL};

static void AdIkSet(uint32_t unit, uint32_t index, uint8_t on)
{
    if (unit != 0 && unit == g_ik.unit && g_ik.idx >= 0 && index == (uint32_t)g_ik.idx)
    {
        if (g_ik.told < 12) { g_ik.told++; HF_API(g_rl.mod)->log(g_rl.mod, "first-person grip: the game turns your left-hand IK %s%s", on ? "on" : "off", g_ik.forced ? " (we hold it on while you aim)" : ""); }
        g_ik.game = on != 0;
        if (g_ik.forced) on = 1;
    }
    g_ik.next(unit, index, on);
}
static uintptr_t AdIkFlag(uintptr_t sm)
{
    uintptr_t b = RlPtr(sm + AD_SM_BLENDER), list = b ? RlPtr(b + 0x380u) : 0; uint32_t n = 0;
    return list && g_ik.idx >= 0 && Rd(g_rl.mod, b + 0x378u, &n, 4) && (uint32_t)g_ik.idx < n ? list + 0x58u * (uint32_t)g_ik.idx + 0x34u : 0;
}
static int AdIkLearn(uintptr_t sm)
{
    uintptr_t b = RlPtr(sm + AD_SM_BLENDER), names = RlPtr(sm + AD_SM_IK_NAMES); uint32_t n = 0, h = 0;
    g_ik.idx = -1;
    if (!b || !names || !Rd(g_rl.mod, b + 0x378u, &n, 4)) return 0;
    for (uint32_t i = 0; i < n && i < 64; i++) if (Rd(g_rl.mod, names + 4u * i, &h, 4) && h == AD_IK_LEFT) g_ik.idx = (int)i;
    uintptr_t f = AdIkFlag(sm); uint8_t v = 1;
    if (f && Rd(g_rl.mod, f, &v, 1)) g_ik.game = v != 0;
    return g_ik.idx >= 0;
}
/* 0.4.3 probe: a unit's node world pose by node name (16 floats, rows 0..2 the axes, row 3 the position) */
static int AdNodeOf(uint32_t unit, uint32_t name, float w[16])
{
    /* 0.4.4 verify pass: the unit is checked live first (its handle read back, as UnitWorld does) BEFORE the engine's has-node is asked:
     * 0.4.4 asks this of enemies, and a round's target may have just been removed */
    if (g_ad.state <= 0 || !g_ad.has || !g_ad.node || unit == 0 || unit == 0xFFFFFFFFu || g_unitOf == NULL) return 0;
    void* u = g_unitOf(unit); uint8_t head[12]; uint64_t table = 0; uint32_t back = 0;
    if (u == NULL || !Rd(g_rl.mod, (uintptr_t)u, head, sizeof head)) return 0;
    memcpy(&table, head, 8); memcpy(&back, head + 8, 4);
    if (back != unit || !g_ad.has(unit, name)) return 0;
    if (!NodeWorld(g_rl.mod, unit, (uintptr_t)u, table, (int)g_ad.node(unit, name), w)) return 0;
    for (int k = 0; k < 16; k++) if (!isfinite(w[k])) return 0;
    return 1;
}
/* 0.4.4: where on an enemy to aim, in metres above its root: from its own skeleton (see AD_AIM_BY_BODY); logged once per node kind found */
static float AdAimUp(uint32_t unit, float rootZ, int big)
{
    static const struct { uint32_t h; float k; const char* nm; } kN[6] = {{0x8C5570C9u, 0.75f, "head"}, {0x8A4D2905u, 0.75f, "Head"}, {0xE9ECCA21u, 0.75f, "neck"},
        {0x37EF0820u, 1.0f, "chest"}, {0x5A4BBAA2u, 1.0f, "spine2"}, {0x4B9E7B38u, 1.0f, "spine"}};
    static int said[7], lines;
    float fb = big ? AD_AIM_BIG : AD_AIM_HEIGHT, w[16];
    if (!AD_AIM_BY_BODY || unit == 0 || g_ad.state <= 0) return fb;
    for (int i = 0; i < 6; i++)
        if (AdNodeOf(unit, kN[i].h, w))
        {
            float up = (w[14] - rootZ) * kN[i].k;
            if (!(up >= 0.5f)) up = 0.5f;   /* low enough for small bugs, high enough that a round coming in flat clears the ground */ if (up > 3.0f) up = 3.0f;
            if (said[i] < 6 && lines < 40) { said[i]++; lines++; HF_API(g_rl.mod)->log(g_rl.mod, "aim: an enemy (unit %u%s) has '%s' %.2f m above its root: aimed %.2f m up (was %.2f)", unit, big ? ", big" : "", kN[i].nm, (double)(w[14] - rootZ), (double)up, (double)AD_AIM_HEIGHT); }
            return up;
        }
    if (said[6] < 6 && lines < 40) { said[6]++; lines++; HF_API(g_rl.mod)->log(g_rl.mod, "aim: an enemy (unit %u%s) has none of head / neck / chest / spine: aimed %.2f m up", unit, big ? ", big" : "", (double)fb); }
    return fb;
}
static void AdToGun(const float g[16], const float p[3], float out[3])     /* world point -> gun space (axes as rows, unit length assumed) */
{
    float d[3] = {p[0] - g[12], p[1] - g[13], p[2] - g[14]};
    for (int i = 0; i < 3; i++) out[i] = d[0] * g[4 * i] + d[1] * g[4 * i + 1] + d[2] * g[4 * i + 2];
}
static void AdHandProbe(uint32_t me, uintptr_t sm, uint64_t l3, uint64_t l10)
{
    static int lines; static uint64_t was3; static LARGE_INTEGER last, qf;
    if (!AD_HAND_PROBE || !g_heldGun || lines >= 160) return;
    LARGE_INTEGER now; QueryPerformanceCounter(&now); if (!qf.QuadPart) QueryPerformanceFrequency(&qf);
    int changed = l3 != was3, due = (now.QuadPart - last.QuadPart) > qf.QuadPart * 3 / 2;
    if (!changed && !due) return;
    was3 = l3; last = now;
    float g[16], ik[16], hand[16], palm[16], fin[16], a[3], b[3], c[3], e[3];
    if (!UnitWorld(g_rl.mod, g_adOut.ref, g) || !AdNodeOf(g_adOut.ref, 0x67C94E4Bu, ik) || !AdNodeOf(me, 0x5C0C68D3u, hand) || !AdNodeOf(me, 0x4194399Du, palm) || !AdNodeOf(me, 0xE4767875u, fin))
    { if (lines++ < 4) HF_API(g_rl.mod)->log(g_rl.mod, "hand probe: a node does not read (gun %u, you %u)", g_adOut.ref, me); return; }
    AdToGun(g, ik + 12, a); AdToGun(g, hand + 12, b); AdToGun(g, palm + 12, c); AdToGun(g, fin + 12, e);
    float dx = c[0] - a[0], dy = c[1] - a[1], dz = c[2] - a[2];
    uint8_t ent[0x58] = {0}; uintptr_t f = AdIkFlag(sm); if (f) Rd(g_rl.mod, f - 0x34u, ent, sizeof ent);
    char hex[0x58 * 2 + 1]; for (int i = 0; i < 0x58; i++) snprintf(hex + 2 * i, 3, "%02X", ent[i]);
    lines++;
    HF_API(g_rl.mod)->log(g_rl.mod, "hand probe: L3 +%llX L10 +%llX held %d fold %.2f | gun space cm: IK_left %.1f %.1f %.1f, attach_hand_l %.1f %.1f %.1f (off %.1f %.1f %.1f = %.1f), l_hand %.1f %.1f %.1f, middle1 %.1f %.1f %.1f",
        (unsigned long long)l3, (unsigned long long)l10, g_ik.forced, (double)g_handleFold, a[0] * 100, a[1] * 100, a[2] * 100, c[0] * 100, c[1] * 100, c[2] * 100,
        dx * 100, dy * 100, dz * 100, sqrtf(dx * dx + dy * dy + dz * dz) * 100, b[0] * 100, b[1] * 100, b[2] * 100, e[0] * 100, e[1] * 100, e[2] * 100);
    if (changed) HF_API(g_rl.mod)->log(g_rl.mod, "hand probe: IK entry %s", hex);
}
/* the scene hook, once a frame, before the game's scene update */
static void AdIkFrame(uintptr_t world)
{
    static int lines;
    if (g_ik.state <= 0 || world == 0) return;
    uint32_t unit = 0; uintptr_t sm = RlMachine(world, &unit);
    if (!sm) return;                     /* 0.3.1: another world's pass (the scene hook runs for more than one), or no Helldiver */
    if (sm != g_ik.sm || unit != g_ik.unit)
    {
        g_ik.forced = 0; g_ik.sm = sm; g_ik.unit = unit;
        if (sm && !AdIkLearn(sm) && lines < 20) { lines++; HF_API(g_rl.mod)->log(g_rl.mod, "first-person grip: your Helldiver has no left-arm IK chain here: left as the game has it"); }
    }
    if (!sm || g_ik.idx < 0) return;
    uintptr_t res = RlPtr(sm + AD_SM_RESOURCE), cur = RlPtr(sm + AD_SM_CURRENT); uint64_t p[AD_SM_LAYER_COUNT];
    if (!res || !cur || !Rd(g_rl.mod, cur, p, sizeof p)) return;
    /* 0.3.1 (play 12-16: "hand in first person isnt fixed", "holding R ... hand goes off the handle"): held on our grip whenever the
     * Auditor is in your hands, at the hip, aiming or checking it, except while the reload (layer 10, 590 / 591) or a throw / melee
     * (layer 9 not idle) needs the hand */
    uint64_t l10 = p[10] - res; int reload = l10 == AD_L10_RELOAD || l10 == AD_L10_RELOAD_FAST, busy = p[9] - res != AD_L9_IDLE || reload;
    /* 0.4.2 (hold always on again, pre-flight of the 0.3.1 logs): held only in the plain hip idle (layer 10 state 585; aiming is layer 3, hold R
     * stays in 585) and once the handle is 90 % open. Drawing (534 / 564), picking up (616), stratagems (803), prone and every other state
     * the game's own hand moves the left hand */
    if (l10 != AD_L10_IDLE || g_handleFold > 0.1f) busy = 1;
    int want = g_heldGun != 0 && !g_shared && !busy;
    { static uint64_t was[4]; uint64_t now[4] = {p[3] - res, p[9] - res, p[10] - res, p[11] - res}; static int said;      /* which layers move, for the next fix */
      if (g_heldGun && memcmp(was, now, sizeof now) != 0 && said < 80) { said++; HF_API(g_rl.mod)->log(g_rl.mod, "grip layers: 3 +%llX, 9 +%llX, 10 +%llX, 11 +%llX (held on: %d)", (unsigned long long)now[0], (unsigned long long)now[1], (unsigned long long)now[2], (unsigned long long)now[3], want); }
      memcpy(was, now, sizeof now); }
    uintptr_t f = AdIkFlag(sm);
    if (!f) return;
    if (want) *(volatile uint8_t*)f = 1;
    else if (g_ik.forced) *(volatile uint8_t*)f = (uint8_t)g_ik.game;
    if (want != g_ik.forced && lines < 40)
    {
        lines++;
        HF_API(g_rl.mod)->log(g_rl.mod, "first-person grip: %s (layers 3 / 9 / 10 at +%llX / +%llX / +%llX; the game's left-hand IK %s)",
            want ? "left hand held on our grip (you aim with the Auditor)" : "left hand back to the game", (unsigned long long)(p[3] - res),
            (unsigned long long)(p[9] - res), (unsigned long long)(p[10] - res), g_ik.game ? "on" : "off");
    }
    g_ik.forced = want;
    AdHandProbe(unit, sm, p[3] - res, l10);
}
static void AdIkRegister(HfMod* mod, int buildOk)
{
    const HfApi* hf = HF_API(mod); const char* why = NULL;
    uintptr_t exe = buildOk && hf->code_matches && hf->module_base ? hf->module_base("helldivers2.exe", NULL) : 0;
    g_ik.state = -1;
    if (!AD_FP_GRIP) why = "switched off (AD_FP_GRIP 0)";
    else if (!exe) why = "another game build, or a loader that cannot check code";
    else if (!hf->code_matches(exe + AD_X_IKSET, AD_X_IKSET_PIN) && !(*(const uint8_t*)(exe + AD_X_IKSET) == 0xE9 && hf->code_matches(exe + AD_X_IKSET + 5, AD_X_IKSET_PIN_REST)))
    {
        uint8_t b[12] = {0}; hf->read_code(exe + AD_X_IKSET, b, sizeof b);
        hf->log(mod, "first-person grip: the IK switch reads %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X", b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7], b[8], b[9], b[10], b[11]);
        why = "the engine's IK switch is not the code it was made for";
    }
    else if (hf->hook(mod, exe + AD_X_IKSET, (void*)AdIkSet, (void**)&g_ik.next) != 0 || !g_ik.next) why = "the IK switch hook was refused";
    else g_ik.state = 1;
    if (g_ik.state > 0 && *(const uint8_t*)(exe + AD_X_IKSET) == 0xE9) hf->log(mod, "first-person grip: another mod hooks the IK switch too (Dual-Wield 2): ours is chained with it");
    hf->log(mod, "first-person grip: %s%s", why ? "OFF: " : "ready (left hand on our grip while you aim)", why ? why : "");
}
