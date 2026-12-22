/* PLAS-60 Throughline 0.1.4: the charge ring round the crosshair (user 12-16: "some sort of crosshair charge to know when it's
 * ready, i like the circular design of the crosshair"). Drawn on HellForge's overlay (the Cerberus heat bar's way): a thin
 * ring centred on the screen, filling clockwise from the top in plasma blue while you charge; full, it turns the sight's
 * warm amber and breathes (0.1.5: no blast, so no red warning; the danger term stays 0). Only while our gun is in your hands and charging; nothing else on screen.
 * Included once by throughline.c before its Tick. */
#pragma once

#define TL_RING_R 30.0f          /* units (the screen is 1080 high): just outside the game's crosshair */
#define TL_RING_W 3.0f
#define TL_RING_SEGS 72

static volatile LONG g_ringFill;    /* charge x 1000, 0 = not charging */
static volatile LONG g_ringAt;      /* GetTickCount of the last update: stale (a loading screen) = nothing drawn */
static int g_ringScreen;
static float g_ringClock;

/* game thread, every tick: the charge as a share of TL_CHARGE_S (0: not charging; past 1 = past full, toward the blast) */
static void RingSet(float share)
{
    if (share < 0.0f) share = 0.0f;
    if (share > 2.0f) share = 2.0f;
    InterlockedExchange(&g_ringFill, (LONG)(share * 1000.0f + 0.5f));
    InterlockedExchange(&g_ringAt, (LONG)GetTickCount());
}

static void RingArc(const HfDraw* d, float cx, float cy, float r, float from, float to, HfColour c, float w)
{
    HfPoint p[TL_RING_SEGS + 1]; int n = 0;
    int segs = (int)((to - from) * TL_RING_SEGS) + 1;
    if (segs > TL_RING_SEGS) segs = TL_RING_SEGS;
    for (int k = 0; k <= segs; k++)
    {
        float a = 6.2831853f * (from + (to - from) * (float)k / (float)segs) - 1.5707963f;   /* 0 = the top, clockwise */
        p[n].x = cx + r * cosf(a); p[n].y = cy + r * sinf(a); n++;
    }
    d->lines(p, (uint32_t)n, c, w, 0);
}

static int RingDraw(void* user, const HfDraw* d, const HfInput* in, float dt)
{
    (void)user;
    if (in != NULL && in->closing) return 0;
    if (d == NULL || d->size < offsetof(HfDraw, circle) + sizeof d->circle || d->lines == NULL || d->circle == NULL) return 1;
    if ((DWORD)(GetTickCount() - (DWORD)g_ringAt) > 300u) return 1;
    float f = (float)g_ringFill / 1000.0f;
    if (f <= 0.0f) { g_ringClock = 0.0f; return 1; }
    float cx = d->width * 0.5f, cy = d->height * 0.5f;
    d->circle(cx, cy, TL_RING_R, 0, HF_RGBA(0, 0, 0, 90), TL_RING_W + 2.0f);          /* a faint dark track */
    if (f < 1.0f)
    {
        g_ringClock = 0.0f;
        RingArc(d, cx, cy, TL_RING_R, 0.0f, f, HF_RGBA(90, 190, 255, 235), TL_RING_W);
    }
    else
    {
        /* ready: amber, breathing; then toward the overcharge blast (TL_HOLD_LIMIT_S) it reddens and blinks faster */
        float danger = (f - 1.0f) * TL_CHARGE_S / (TL_HOLD_LIMIT_S - TL_CHARGE_S);
        if (danger > 1.0f) danger = 1.0f;
        g_ringClock += dt * (1.2f + 6.0f * danger);
        float b = 0.75f + 0.25f * cosf(g_ringClock * 6.2831853f);
        int g = (int)((150.0f * b + 40.0f) * (1.0f - 0.85f * danger));
        d->circle(cx, cy, TL_RING_R, 0, HF_RGBA(255, g, (int)(40 * (1.0f - danger)), (int)(255 * b)), TL_RING_W + 1.0f + 2.0f * danger);
    }
    return 1;
}

static void RingRegister(HfMod* mod)
{
    static HfScreen screen;
    const HfApi* hf = HF_API(mod);
    if (hf->size < offsetof(HfApi, screen_show) + sizeof hf->screen_show || hf->add_screen == NULL || hf->screen_show == NULL)
    { hf->log(mod, "charge ring: this loader has no overlay screens: the gun works, no ring"); return; }
    screen.size = sizeof screen; screen.name = "Throughline charge ring"; screen.draw = RingDraw;
    g_ringScreen = hf->add_screen(mod, &screen);
    if (g_ringScreen <= 0) { hf->log(mod, "charge ring: the screen was refused (%s): no ring", hf->last_log(mod)); return; }
    hf->screen_show(mod, g_ringScreen, 1);
    hf->log(mod, "charge ring: screen %d, always open, drawn while you charge the Throughline", g_ringScreen);
}
