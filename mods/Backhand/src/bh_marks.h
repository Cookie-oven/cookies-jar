/* B/MLS-6 Backhand: what you see on the screen while it is out, drawn over the game: the corners of the lock area round your crosshair, and a
 * cyan rhombus on every enemy it has: open and closing in while it locks, shut with a point in the middle once locked, solid while a rocket is
 * on its way. */
#ifndef BH_MARKS_H
#define BH_MARKS_H
static int g_bhScreen; static volatile LONG g_bhScreenClosed, g_bhDraws;
static HfColour BhCyan(float a) { return HF_RGBA(88, 232, 255, (int)a); }
static HfColour BhDark(float a) { return HF_RGBA(2, 26, 34, (int)a); }
static void BhCorner(const HfDraw* d, HfPoint a, HfPoint b, HfPoint c, float wide, float alpha) { HfPoint p[3] = {a, b, c}; d->lines(p, 3, BhDark(alpha * 0.6f), wide + 1.8f, 0); d->lines(p, 3, BhCyan(alpha), wide, 0); }
static void BhRhombus(const HfDraw* d, const BhMark* m, float cx)
{
    float k = m->k * m->k * (3 - 2 * m->k), r = m->half * (1.7f - 0.7f * (m->locked ? 1 : k)), arm = m->locked ? 0.5f : 0.22f, a = m->locked ? 240 : 120 + 80 * k, x = cx + m->dx, y = 540.0f + m->dy, s = bhClamp(r * 0.16f, 3.0f, 9.0f);
    HfPoint q[4] = {{x, y - r}, {x + 0.8f * r, y}, {x, y + r}, {x - 0.8f * r, y}};
    for (int i = 0; i < 4; i++)
    {
        HfPoint b = q[(i + 3) & 3], c = q[(i + 1) & 3], o = q[i];
        BhCorner(d, (HfPoint){o.x + (b.x - o.x) * arm, o.y + (b.y - o.y) * arm}, o, (HfPoint){o.x + (c.x - o.x) * arm, o.y + (c.y - o.y) * arm}, m->locked ? 2.6f : 1.8f, a);
    }
    if (!m->locked) return;
    if (m->air > 0) s = bhClamp(r * 0.42f, 6.0f, 26.0f);
    HfPoint p[4] = {{x, y - s}, {x + 0.8f * s, y}, {x, y + s}, {x - 0.8f * s, y}}; d->polygon(p, 4, BhCyan(m->air > 0 ? 150 : 235));
}
static int BhDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    BhMark m[BH_LOCKS]; int n, area; ULONGLONG at; (void)user; (void)dt;
    if (in != NULL && in->closing) { InterlockedExchange(&g_bhScreenClosed, 1); return 0; }
    if (d == NULL || d->size < offsetof(HfDraw, polygon) + sizeof d->polygon || d->lines == NULL || d->polygon == NULL) return 1;
    AcquireSRWLockShared(&g_bhLock); memcpy(m, g_bhMarks, sizeof m); n = g_bhMarkN; area = g_bhArea; at = g_bhMarkAt; ReleaseSRWLockShared(&g_bhLock);
    if (at == 0 || GetTickCount64() - at > 200) return 1;
    float cx = d->width * 0.5f, cy = 540.0f, W = BH_AREA_W, H = BH_AREA_H, l = 34.0f; int any = 0;
    for (int i = 0; i < n; i++) { any |= m[i].locked; if (m[i].show) BhRhombus(d, &m[i], cx); }
    if (area) for (int i = 0; i < 4; i++)
    { float sx = i & 1 ? 1.0f : -1.0f, sy = i & 2 ? 1.0f : -1.0f, x = cx + sx * W, y = cy + sy * H; BhCorner(d, (HfPoint){x - sx * l, y}, (HfPoint){x, y}, (HfPoint){x, y - sy * l * 0.7f}, 2.0f, any ? 175 : 105); }
    InterlockedIncrement(&g_bhDraws);
    return 1;
}
static void BhMarkSetUp(HfMod* mod)
{
    static HfScreen screen; const HfApi* hf = HF_API(mod);
    int hook = hf_hook_CameraWorldToScreen(mod, BhW2S, &g_bhW2SNext, 0) == 0;
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || hf->add_screen == NULL || hf->screen_show == NULL) { hf->log(mod, "marks: this loader draws no screens: it aims and fires, nothing is marked"); return; }
    screen.size = sizeof screen; screen.name = "Backhand targets"; screen.draw = BhDraw;
    g_bhScreen = hf->add_screen(mod, &screen);
    if (g_bhScreen > 0) hf->screen_show(mod, g_bhScreen, 1);
    hf->log(mod, "marks: screen %d%s, your camera %s", g_bhScreen, g_bhScreen > 0 ? "" : " REFUSED", hook ? "asked for" : "REFUSED: nothing is marked, front and back go by the pack");
}
static void BhMarkKeep(HfMod* mod)
{
    static int said;
    if (g_bhScreen > 0 && InterlockedExchange(&g_bhScreenClosed, 0)) HF_API(mod)->screen_show(mod, g_bhScreen, 1);       /* something closed it: open again */
    if (!said && g_bhDraws > 0) { said = 1; HF_API(mod)->log(mod, "marks: the overlay draws them"); }
}
#endif
