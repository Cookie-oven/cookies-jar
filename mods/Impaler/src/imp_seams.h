/* imp_seams.h - 0.1.35 (user picked K3 "glowing seams" from sketch\clip_heat_K123.gif; the game version is look 4 of
 * port\impaler-model\sketch\heat_clips.py, clip_heat_K34.gif). Pure math, no game calls: tested by
 * port\impaler-model\game\tests\seam_test.c.
 *
 * The gun model (build_gun.py, IMP_HEAT_SEAMS) has each heat colour (dull red, orange, white hot) as a V-ridge laid along
 * the dart's three helical lands: edges at (1 - e[level]) and the ridge line at (1 + a) of the dart's own radius. Scaling a
 * level out from the bore axis by s shows more of it above the dart's skin: the strip it shows widens from its ridge line.
 * A hotter level is steeper, so once its scale puts its ridge line above the cooler one it covers that one from the ridge
 * line outward. In a ridge with profile k(u) = 1 + a - (a + e) u (u = 0 ridge line .. 1 edge):
 *   the skin crossing sits at u = f when s = 1 / k(f)                (f > 1: the edges stand clear of the skin)
 *   a hotter level h covers a cooler one c out to u when s_h = s_c k_c(u) / k_h(u).
 * The charge (hv = heat, seconds of hold; it runs back down after a let-go, so all of this plays in reverse):
 *   0.3 .. 0.6 s  red runs into the seams from the dart's rear to its tip (squeezed along the bore, sweep 0 -> 1), already
 *                 45 % wide so it shows as one unbroken line (the land's 7.8 mm steps would break a thinner one into dashes)
 *   0.6 .. 0.8 full  red widens to 1.3 (edges just clear of the skin: no beads between the steps)
 *   1.0 .. full   orange fills the seams from the ridge line out, all of it by full charge
 *   full .. over  a white-hot core grows to 40 % of the seam, and to 70 % by the blast limit */
#ifndef IMP_SEAMS_H
#define IMP_SEAMS_H

static float ImpSeamSs(float e0, float e1, float x)
{
    if (!(e1 > e0)) return x >= e0 ? 1.0f : 0.0f;          /* a zero or backward span (charge times set to 0): a step, never NaN */
    float f = (x - e0) / (e1 - e0);
    f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
    return f * f * (3.0f - 2.0f * f);
}

/* out[level][0] = radial scale (0 = hidden), out[level][1] = squeeze along the bore toward the lands' rear (1 = whole length) */
static void ImpSeamScales(float hv, float full, float over, float limit, float a, const float e[3], float out[3][2])
{
    float k0 = 1.0f + a;
    float sweep = ImpSeamSs(0.3f, 0.6f, hv);
    float fr = sweep > 0.01f ? 0.45f + 0.85f * ImpSeamSs(0.6f, 0.8f * full, hv) : 0.0f;
    float uo = ImpSeamSs(1.0f, full, hv);
    float uw = 0.40f * ImpSeamSs(full, over, hv) + 0.30f * ImpSeamSs(over, limit, hv);
    float sr = 0.0f, so = 0.0f, sw = 0.0f;
    if (fr > 0.0f) sr = 1.0f / (k0 - (a + e[0]) * fr);
    if (sr > 0.0f && uo > 0.02f) so = sr * (k0 - (a + e[0]) * uo) / (k0 - (a + e[1]) * uo);
    if (so > 0.0f && uw > 0.02f) sw = so * (k0 - (a + e[1]) * uw) / (k0 - (a + e[2]) * uw);
    out[0][0] = sr; out[0][1] = sweep;
    out[1][0] = so; out[1][1] = 1.0f;
    out[2][0] = sw; out[2][1] = 1.0f;
}

/* 0.1.36 R1 soak (user: "Soak , love it"; look 8 of heat_clips.py). Past full charge a thin skin over the dart (our copy of
 * the laser heat shader: its fill reveals the picture from v 0, the dart's tip, back to its rear) soaks the heat into the
 * whole body; the shader's colour vector warms it from a dim cherry at full charge through orange to a bright yellow-white
 * at the blast limit. *on: the skin shows; *fill: 0..1 of the dart covered; rgb: the colour vector. All of it runs back
 * down with the heat after a let-go. */
static inline void ImpSoak(float hv, float full, float limit, float spread, int* on, float* fill, float rgb[3])
{
    static const float c0[3] = {0.60f, 0.35f, 0.25f}, c1[3] = {0.90f, 0.70f, 0.50f}, c2[3] = {1.20f, 1.10f, 1.00f};
    float f = ImpSeamSs(full, full + spread, hv), k = ImpSeamSs(full, limit, hv);
    *on = hv >= full - 0.05f && f > 0.001f;
    *fill = *on ? f : 0.0f;
    for (int i = 0; i < 3; i++)
        rgb[i] = k < 0.5f ? c0[i] + (c1[i] - c0[i]) * (k * 2.0f) : c1[i] + (c2[i] - c1[i]) * (k * 2.0f - 1.0f);
}

/* 0.1.42 (12-07 play: the soak skin lit only the dart's tip, the heat shader paints only the top of its picture; user picked
 * "Own glow shells"): three lit sleeves over the dart (build_gun.py IMP_HEAT_SHELLS), cherry / orange / yellow-white, each
 * of radius r(t) * k_i(t), k_i(t) = 1 - e[i] (1 - t), t = 0 the dart's rear .. 1 its tip: under the skin except at the tip.
 * Scaled out from the bore axis by s, sleeve 0 stands out of the skin where s k_0(t) > 1: from the tip back to the front
 * t_f where s = 1 / k_0(t_f). A hotter sleeve tapers more (e[i] > e[i - 1]), so it stands above the cooler one where
 * s_i k_i(t) > s_(i-1) k_(i-1)(t): again from the tip back. Each level spreads over `spread` seconds: cherry from full
 * charge, orange from the overcharge, yellow-white up to the blast limit (from when orange is done); m lifts a whole sleeve that far (a fraction of
 * the radius) clear of what it covers. A sleeve wholly covered by the next is hidden. All of it runs back with the heat.
 * out[i]: the radial scale of sleeve i (0 = hidden); f[i]: how far it has spread, 0..1. */
static inline void ImpSoakShells(float hv, float full, float over, float limit, float spread, float m, const float e[3], float out[3], float f[3])
{
    f[0] = ImpSeamSs(full, full + spread, hv);
    f[1] = ImpSeamSs(over, over + spread, hv);
    f[2] = ImpSeamSs(limit - spread > over + spread ? limit - spread : over + spread, limit, hv);   /* after orange has spread */
    if (f[1] > f[0]) f[1] = f[0];                           /* charge times set oddly: a hotter level never runs ahead */
    if (f[2] > f[1]) f[2] = f[1];
    float ps = 1.0f, pe = 0.0f;                             /* what level i rises through: the skin (scale 1, no taper) */
    for (int i = 0; i < 3; i++)
    {
        out[i] = 0.0f;
        if (f[i] <= 0.001f) continue;
        /* the front runs from the tip to the rear over the first 80 % of the spread (u = 1 - t at the front); the last 20 %
         * lifts the whole sleeve m clear (0.1.42 review: a lift from the start ran the front 1.7x ahead of the spread) */
        float u = f[i] < 0.8f ? f[i] / 0.8f : 1.0f, lift = f[i] > 0.8f ? (f[i] - 0.8f) / 0.2f : 0.0f;
        out[i] = ps * (1.0f - pe * u) / (1.0f - e[i] * u) * (1.0f + m * lift);
        ps = out[i]; pe = e[i];
    }
    for (int i = 0; i < 2; i++) if (f[i + 1] >= 0.999f) out[i] = 0.0f;
}

#endif
