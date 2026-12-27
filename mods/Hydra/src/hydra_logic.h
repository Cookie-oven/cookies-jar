/* MLS-5H Hydra: the parts with no game in them, so they can be tested offline (_tools\hydra-test). */
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define HY_PI 3.14159265358979f

static inline float HyDot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static inline float HyLen(const float v[3]) { return sqrtf(HyDot(v, v)); }
static inline int HyFinite3(const float v[3]) { return isfinite(v[0]) && isfinite(v[1]) && isfinite(v[2]); }
/* v to unit length; 0 (v untouched) when it has none. */
static inline int HyNorm(float v[3])
{
    float l = HyLen(v);
    if (!(l > 1e-6f) || !isfinite(l)) return 0;
    v[0] /= l; v[1] /= l; v[2] /= l;
    return 1;
}
static inline void HyCross(const float a[3], const float b[3], float out[3])
{
    out[0] = a[1] * b[2] - a[2] * b[1]; out[1] = a[2] * b[0] - a[0] * b[2]; out[2] = a[0] * b[1] - a[1] * b[0];
}
/* The right and up of a flight direction (unit), world Z up: right = dir x up. Straight up or down: right is +X. */
static inline void HyBasis(const float dir[3], float right[3], float up[3])
{
    const float z[3] = {0, 0, 1};
    HyCross(dir, z, right);
    if (!HyNorm(right)) { right[0] = 1; right[1] = 0; right[2] = 0; }
    HyCross(right, dir, up);
    HyNorm(up);
}
/* 0.7.2: how fast to turn (degrees a second): `base`, or what a circle through the target needs (and a third more) when it is
 * nearer than `within` and still ahead, up to `most` times the base. */
static inline float HyCloseTurn(const float v[3], const float to[3], float base, float within, float most)
{
    float speed = HyLen(v), d = HyLen(to);
    if (!(speed >= 1.0f) || !(d >= 0.05f) || !(d <= within) || !isfinite(speed)) return base;
    float c = HyDot(v, to) / (speed * d);
    if (!(c > 0.0f)) return base;
    float need = c >= 1.0f ? 0.0f : 2.0f * speed * sqrtf(1.0f - c * c) / d * 1.33f * 180.0f / HY_PI;
    return need > base ? fminf(need, base * most) : base;
}
/* 0.7.2: the point a rocket aims at. root: the enemy's root pose (16 floats). head: its head bone's place, or NULL. A big one at the head
 * (`sink` metres under it), the others `share` of the way up to it. No head: `body` in the root's own axes, or NULL: `height`
 * above the root. Never lower than `low` above the root where there is a head. */
static inline void HyAimPoint(const float root[16], const float* head, int big, float share, float sink, const float* body, float height, float low, float most, float out[3])
{
    out[0] = root[12]; out[1] = root[13]; out[2] = root[14] + height;
    if (head != NULL && HyFinite3(head))
    {
        float d[3] = {head[0] - root[12], head[1] - root[13], head[2] - root[14]};
        if (HyLen(d) <= most)
        {
            for (int k = 0; k < 3; k++) out[k] = root[12 + k] + d[k] * (big ? 1.0f : share);
            if (big) out[2] -= sink;
            if (!(out[2] >= root[14] + low)) out[2] = root[14] + low;
            return;
        }
    }
    if (body != NULL) for (int k = 0; k < 3; k++) out[k] = root[12 + k] + body[0] * root[k] + body[1] * root[4 + k] + body[2] * root[8 + k];
}
/* Turns v towards `to` by at most `angle` radians, keeping its length (HellForge's own homing step, actions.c ActTurn). */
static inline void HyTurn(float v[3], const float to[3], float angle)
{
    float speed = HyLen(v), length = HyLen(to);
    if (!(speed >= 1e-3f) || !(length >= 1e-3f) || !(angle > 0) || !isfinite(speed) || !isfinite(length)) return;   /* NaN and infinity leave v alone */
    float a[3] = {v[0] / speed, v[1] / speed, v[2] / speed}, b[3] = {to[0] / length, to[1] / length, to[2] / length};
    float cosine = HyDot(a, b);
    if (cosine > 1) cosine = 1;
    if (cosine < -1) cosine = -1;
    float between = acosf(cosine);
    if (between < 0.05f * HY_PI / 180.0f) return;
    float t = angle >= between ? 1.0f : angle / between, s = sinf(between);
    if (s <= 1e-4f && between > 1.0f)
    {
        /* the target is straight behind: no plane to turn in, so one is taken (across the flight, level) */
        float side[3], up[3], step = t * between;
        HyBasis(a, side, up);
        for (int k = 0; k < 3; k++) v[k] = (a[k] * cosf(step) + side[k] * sinf(step)) * speed;
        return;
    }
    float wa = s > 1e-4f ? sinf((1 - t) * between) / s : 1 - t, wb = s > 1e-4f ? sinf(t * between) / s : t;
    for (int k = 0; k < 3; k++) v[k] = (wa * a[k] + wb * b[k]) * speed;
}
/* The i-th of n launch directions around dir (unit): a fan `spreadDeg` wide in all, left (i = 0) to right, lifted by
 * `liftDeg`. Unit length. */
static inline void HyFan(const float dir[3], int i, int n, float spreadDeg, float liftDeg, float out[3])
{
    float right[3], up[3];
    HyBasis(dir, right, up);
    float yaw = (n > 1 ? ((float)i / (float)(n - 1) - 0.5f) * spreadDeg : 0.0f) * HY_PI / 180.0f, pitch = liftDeg * HY_PI / 180.0f;
    for (int k = 0; k < 3; k++) out[k] = dir[k] * cosf(yaw) * cosf(pitch) + right[k] * sinf(yaw) * cosf(pitch) + up[k] * sinf(pitch);
    HyNorm(out);
}
/* Binary search in a sorted table. */
static inline int HyIsEnemy(uint64_t resource, const uint64_t* table, size_t count)
{
    size_t lo = 0, hi = count;
    while (lo < hi) { size_t mid = (lo + hi) / 2; if (table[mid] < resource) lo = mid + 1; else hi = mid; }
    return lo < count && table[lo] == resource;
}

typedef struct HyCand { uint32_t entity, unit; float pos[3]; int big; float aim[3]; } HyCand;      /* pos its root, aim where a rocket goes (0.7.2) */
/* 0.6.6: may this mode (0 SINGLE TARGET, 1 MULTI TARGET, else not known) take a target of this size: big ones are SINGLE's, the
 * small and medium ones MULTI's; a mode that does not read takes both. */
static inline int HySizeFits(int mode, int big) { return mode == 0 ? big != 0 : mode == 1 ? big == 0 : 1; }
/* Keeps the candidates that fit, in their order. Returns how many. */
static inline int HyFitting(HyCand* c, int count, int mode)
{
    int n = 0;
    for (int i = 0; i < count; i++) if (HySizeFits(mode, c[i].big)) c[n++] = c[i];
    return n;
}
/* Up to `want` (at most 16) candidates inside the cone (half-angle coneDeg) around dir (unit) seen from `from`, between
 * 3 m and `range`: the ones most in line first, then the chosen ones ordered left to right across the line. out: indexes
 * into c. Returns how many. */
static inline int HyPick(const HyCand* c, int count, const float from[3], const float dir[3], float coneDeg, float range, int want, int* out)
{
    float bestCos[16], side[16], right[3], up[3];
    int n = 0;
    const float limit = cosf(coneDeg * HY_PI / 180.0f);
    if (want > 16) want = 16;
    if (want <= 0) return 0;
    HyBasis(dir, right, up);
    for (int i = 0; i < count; i++)
    {
        float to[3] = {c[i].pos[0] - from[0], c[i].pos[1] - from[1], c[i].pos[2] - from[2]};
        float d = HyLen(to);
        if (!isfinite(d) || d < 3.0f || d > range) continue;
        float cs = HyDot(to, dir) / d;
        if (cs < limit) continue;
        int at = n < want ? n : -1;
        if (at < 0) { int worst = 0; for (int k = 1; k < n; k++) if (bestCos[k] < bestCos[worst]) worst = k; if (cs > bestCos[worst]) at = worst; }
        if (at < 0) continue;
        out[at] = i; bestCos[at] = cs; side[at] = HyDot(to, right) / d;
        if (at == n) n++;
    }
    for (int a = 1; a < n; a++)      /* left to right */
        for (int b = a; b > 0 && side[b] < side[b - 1]; b--)
        {
            float s = side[b]; side[b] = side[b - 1]; side[b - 1] = s;
            float q = bestCos[b]; bestCos[b] = bestCos[b - 1]; bestCos[b - 1] = q;
            int o = out[b]; out[b] = out[b - 1]; out[b - 1] = o;
        }
    return n;
}
/* Which of `have` targets (ordered left to right) the i-th of n rockets (fanned left to right) takes; -1 with none. */
static inline int HyAssign(int i, int n, int have) { return have > 0 && n > 0 && i >= 0 && i < n ? (i * have) / n : -1; }

/* ---- 0.2.0 the lock ------------------------------------------------------------------------------------------------ */
/* Up to HY_LOCKS targets, taken one after the other: the enemy in the window nearest its centre that is not locked yet.
 * The first takes `first` seconds, each further one `next`. A lock whose target leaves the window is kept `grace` seconds
 * (one still being taken is dropped at once); one whose target is not seen at all (dead, or one read of it failed) is kept
 * half that long. Not active: none. */
#define HY_LOCKS 5
typedef struct HyLock { uint32_t entity, unit; float t, gone; int locked, big; } HyLock;
typedef struct HyLockState { HyLock l[HY_LOCKS]; int n; } HyLockState;
typedef struct HySeen { uint32_t entity, unit; float off; int in, keep, big; } HySeen;     /* off: how far from the centre; in: where a lock is taken; keep (0.6.0): where a lock already locked is kept */
/* 0.4.0: at most `max` (SINGLE TARGET 1, MULTI TARGET HY_LOCKS). Lowered, the first `max` stay as they are (a switch to
 * SINGLE TARGET while locked keeps the first lock, locked); raised, the next ones are taken after them. */
static inline int HyLockStepMax(HyLockState* s, int active, const HySeen* seen, int count, float dt, float first, float next, float grace, int max)
{
    int locked = 0;
    if (!active) { s->n = 0; return 0; }
    if (s->n < 0 || s->n > HY_LOCKS) s->n = 0;
    if (max < 1) max = 1;
    if (max > HY_LOCKS) max = HY_LOCKS;
    if (s->n > max) s->n = max;
    if (!(dt >= 0.0f)) dt = 0.0f;                 /* not a number, or backwards: no time passed */
    if (dt > 1.0f) dt = 1.0f;
    for (int i = 0; i < s->n;)
    {
        HyLock* l = &s->l[i]; int at = -1;
        for (int k = 0; k < count; k++) if (seen[k].entity == l->entity) { at = k; break; }
        int in = at >= 0 && (seen[at].in || (l->locked && seen[at].keep));     /* 0.6.0: a locked one is kept in the wider zone */
        if (in) l->gone = 0; else l->gone += dt;
        if (!in && (!l->locked || l->gone > (at < 0 ? grace * 0.5f : grace)))
        {
            s->n--;
            for (int k = i; k < s->n; k++) s->l[k] = s->l[k + 1];
            continue;
        }
        i++;
    }
    if (s->n > 0 && !s->l[s->n - 1].locked)
    {
        HyLock* l = &s->l[s->n - 1];
        l->t += dt;
        if (l->t >= (s->n == 1 ? first : next)) l->locked = 1;
    }
    if (s->n < max && (s->n == 0 || s->l[s->n - 1].locked))
    {
        int best = -1;
        for (int k = 0; k < count; k++)
        {
            int taken = 0;
            if (!seen[k].in || seen[k].entity == 0) continue;
            for (int i = 0; i < s->n; i++) if (s->l[i].entity == seen[k].entity) taken = 1;
            if (!taken && (best < 0 || seen[k].off < seen[best].off)) best = k;
        }
        if (best >= 0)
        {
            HyLock* l = &s->l[s->n++];
            l->entity = seen[best].entity; l->unit = seen[best].unit; l->t = 0; l->gone = 0; l->locked = 0; l->big = seen[best].big;
        }
    }
    for (int i = 0; i < s->n; i++) locked += s->l[i].locked;
    return locked;
}
static inline int HyLockStep(HyLockState* s, int active, const HySeen* seen, int count, float dt, float first, float next, float grace)
{ return HyLockStepMax(s, active, seen, count, dt, first, next, grace, HY_LOCKS); }
/* 0.6.3 the lock's sounds: which one a change of the locks calls for, and which loop runs. The Spear's manner: a hum while
 * a target is being taken (0.6.4, the user: not while there is none), a hit when a target is locked, a blipping tone while it is. view: 0 not aiming, 1 the sight, 3 third person, 2 no
 * camera could be read (the lock runs whenever the launcher is in hand: hits only, no loops). heard: the game's window is in
 * front. alive: at least one target this rule last heard as locked still lives. Nothing sounds for a lock that ends out of
 * view, is cut by the switch to SINGLE TARGET, or whose target died. */
enum { HY_SND_STEP1, HY_SND_STEP2, HY_SND_STEP3, HY_SND_STEP4, HY_SND_FULL, HY_SND_LOST, HY_SND_SCAN, HY_SND_HOLD, HY_SND_COUNT };
typedef struct HyHear { uint32_t had[HY_LOCKS]; int n, loop; float taking; } HyHear;      /* loop 0 none, 1 scan, 2 hold */
#define HY_HEAR_SCAN_S 0.08f        /* the hum starts once a target has been taken this long: longer than one scan (0.05 s, up to 0.067 with whole frames), so one that only brushes the window is silent */
#define HY_HEAR_BACK_S 0.12f        /* from hold back to scan (MULTI: a further target) only once one has been taken this long */
static inline int HyHearStep(HyHear* s, int view, int heard, const HyLockState* l, int max, int alive, float dt)
{
    int hit = -1, locked = 0, fresh = 0, n = l->n < 0 || l->n > HY_LOCKS ? 0 : l->n, had = s->n;
    if (!(dt > 0.0f)) dt = 0.0f;
    for (int i = 0; i < n; i++)
    {
        int old = 0;
        if (!l->l[i].locked) continue;
        locked++;
        for (int k = 0; k < s->n; k++) old |= s->had[k] == l->l[i].entity;
        fresh |= !old;
    }
    if (view != 0 && heard)
    {
        if (fresh) hit = locked >= max || locked >= HY_LOCKS ? HY_SND_FULL : HY_SND_STEP1 + locked - 1;
        else if (had > 0 && locked == 0 && alive) hit = HY_SND_LOST;
    }
    s->n = 0;
    for (int i = 0; i < n; i++) if (l->l[i].locked) s->had[s->n++] = l->l[i].entity;
    s->taking = n > locked ? s->taking + dt : 0.0f;
    if (!heard || (view != 1 && view != 3)) s->loop = 0;
    else if (n == locked) s->loop = n > 0 ? 2 : 0;                  /* all of them locked, or nothing to lock: silent */
    else if (s->taking >= (s->loop == 2 && locked > 0 ? HY_HEAR_BACK_S : HY_HEAR_SCAN_S)) s->loop = 1;
    else if (locked == 0) s->loop = 0;
    return hit;
}
/* 0.6.6: the switch to the other mode: locks it may not hold go at once, and silently (they are forgotten by the sounds too);
 * the rest stay in their order. Returns how many went. */
static inline int HyLockRefit(HyLockState* s, HyHear* h, int mode)
{
    int n = 0, was = s->n;
    if (was < 0 || was > HY_LOCKS) { s->n = 0; h->n = 0; return 0; }
    for (int i = 0; i < was; i++) if (HySizeFits(mode, s->l[i].big)) s->l[n++] = s->l[i];
    if (n == was) return 0;
    s->n = n; h->n = 0;
    for (int i = 0; i < n; i++) if (s->l[i].locked) h->had[h->n++] = s->l[i].entity;
    return was - n;
}
/* A view from a world pose (16 floats: three axis rows, then the position) that looks along `along`: the axis nearest it is
 * its forward (within about 37 degrees, else no view), the other axis that points most up or down is its up. No axis
 * convention of the engine's is assumed. k: screen units (1080 a screen high) for a slope of one. */
typedef struct HyView { float pos[3], fwd[3], right[3], up[3], k; } HyView;
static inline int HyViewFrom(const float w[16], const float along[3], float vfov, HyView* v)
{
    float ax[3][3], best = 0.8f, bz = 0.0f, sf = 1.0f, su = 1.0f;
    int f = -1, u = -1;
    if (!(vfov > 0.05f && vfov < 3.0f) || !HyFinite3(w + 12)) return 0;
    for (int a = 0; a < 3; a++)
    {
        for (int k = 0; k < 3; k++) ax[a][k] = w[4 * a + k];
        if (!HyFinite3(ax[a]) || !HyNorm(ax[a])) return 0;
    }
    for (int a = 0; a < 3; a++) { float d = HyDot(ax[a], along); if (fabsf(d) > best) { best = fabsf(d); f = a; sf = d < 0 ? -1.0f : 1.0f; } }
    if (f < 0) return 0;
    for (int a = 0; a < 3; a++) if (a != f && fabsf(ax[a][2]) > bz) { bz = fabsf(ax[a][2]); u = a; su = ax[a][2] < 0 ? -1.0f : 1.0f; }
    if (u < 0) return 0;
    for (int k = 0; k < 3; k++) { v->fwd[k] = ax[f][k] * sf; v->up[k] = ax[u][k] * su; v->pos[k] = w[12 + k]; }
    HyCross(v->fwd, v->up, v->right);
    if (!HyNorm(v->right)) return 0;
    HyCross(v->right, v->fwd, v->up);
    v->k = 540.0f / tanf(vfov * 0.5f);
    return isfinite(v->k) && HyNorm(v->up);
}
/* 0.7.12: the view a camera has itself, whatever the launcher does: the engine's cameras look along their second axis (+y), up is
 * the third (measured in play by the Mini Silo Pack, read in the game's CameraWorldToScreen). HyViewFrom takes the axis nearest the
 * launcher's: with the launcher 53 deg or more to the side that was the camera's side, and with it turned back its back. */
static inline int HyViewCam(const float w[16], float vfov, HyView* v)
{
    if (!(vfov > 0.05f && vfov < 3.0f) || !HyFinite3(w + 4) || !HyFinite3(w + 8) || !HyFinite3(w + 12)) return 0;
    for (int k = 0; k < 3; k++) { v->fwd[k] = w[4 + k]; v->up[k] = w[8 + k]; v->pos[k] = w[12 + k]; }
    if (!HyNorm(v->fwd) || !HyNorm(v->up)) return 0;
    HyCross(v->fwd, v->up, v->right);
    if (!HyNorm(v->right)) return 0;
    HyCross(v->right, v->fwd, v->up);
    v->k = 540.0f / tanf(vfov * 0.5f);
    return isfinite(v->k) && HyNorm(v->up);
}
/* 0.7.12: where a direction points on the screen, from the centre, y down: 1 inside the frame (half sizes hw, hh), 2 put on its
 * edge on that side (behind the camera: the side of the shorter turn; straight behind: the right), 0 not a direction */
static inline int HyGunMark(const HyView* v, const float way[3], float hw, float hh, float* x, float* y)
{
    float rx = HyDot(way, v->right), ry = -HyDot(way, v->up), z = HyDot(way, v->fwd), ax = fabsf(rx), ay = fabsf(ry);
    if (!isfinite(rx) || !isfinite(ry) || !isfinite(z) || !(hw > 0) || !(hh > 0)) return 0;
    if (z > 0.01f && ax / z * v->k <= hw && ay / z * v->k <= hh) { *x = rx / z * v->k; *y = ry / z * v->k; return 1; }
    if (ax < 1e-4f && ay < 1e-4f) { *x = hw; *y = 0; return 2; }
    float s = ax * hh > ay * hw ? hw / ax : hh / ay;
    *x = rx * s; *y = ry * s;
    return 2;
}
/* A world point on the screen: dx to the right of the centre and dy BELOW it, in screen units; 0 when it is behind. */
static inline int HyProject(const HyView* v, const float p[3], float* dx, float* dy, float* depth)
{
    float d[3] = {p[0] - v->pos[0], p[1] - v->pos[1], p[2] - v->pos[2]}, z = HyDot(d, v->fwd);
    if (!HyFinite3(d) || !(z > 0.5f)) return 0;
    *dx = HyDot(d, v->right) / z * v->k; *dy = -HyDot(d, v->up) / z * v->k; *depth = z;
    return isfinite(*dx) && isfinite(*dy);
}

/* Our own blast spares the shooter: explosion damage (kind 4) within `metres` of a blast of ours, up to `ms` after it. */
static inline int HyOwnBlastSafe(uint64_t now, uint64_t at, float distance, uint32_t ms, float metres, uint32_t kind)
{
    return at != 0 && now >= at && now - at <= ms && kind == 4u && isfinite(distance) && distance <= metres;
}

/* 0.6.0 MULTI TARGET's top attack: the point the carrier climbs to and splits at, from where it leaves and the centre of its
 * locks: `share` of the way across, `rise` times that whole distance (within lo .. hi) above the higher of the two. 1 and
 * the point, or 0 for a value that is not a number. */
static inline int HyTopApex(const float from[3], const float centre[3], float share, float rise, float lo, float hi, float apex[3])
{
    if (!HyFinite3(from) || !HyFinite3(centre) || !(share >= 0.0f && share <= 1.0f) || !(lo >= 0.0f && hi >= lo)) return 0;
    float dx = centre[0] - from[0], dy = centre[1] - from[1], across = sqrtf(dx * dx + dy * dy), h = rise * across;
    if (!isfinite(h)) return 0;
    if (h < lo) h = lo;
    if (h > hi) h = hi;
    apex[0] = from[0] + dx * share; apex[1] = from[1] + dy * share;
    apex[2] = (centre[2] > from[2] ? centre[2] : from[2]) + h;
    return HyFinite3(apex);
}
/* The carrier's flight time to that point, flown as Steer flies it: straight for `arm` metres along `way`, then turned
 * towards the point at `turnDeg` a second until it is no longer ahead (steps of 1/120 s). Within lo .. hi. */
static inline float HyTopTime(const float from[3], const float apex[3], const float way[3], float speed, float turnDeg, float arm, float lo, float hi)
{
    float p[3] = {from[0], from[1], from[2]}, v[3] = {way[0], way[1], way[2]}, d[3] = {apex[0] - from[0], apex[1] - from[1], apex[2] - from[2]}, up[3], flown = 0, t = 0;
    const float dt = 1.0f / 120.0f;
    if (!(speed > 0.0f) || !HyFinite3(p) || !HyFinite3(d) || !(hi >= lo)) return lo;
    memcpy(up, d, sizeof up);
    if (!HyNorm(up)) return lo;
    if (!HyFinite3(v) || !HyNorm(v)) memcpy(v, up, sizeof v);
    for (int k = 0; k < 3; k++) v[k] *= speed;
    while (t < hi)
    {
        float to[3] = {apex[0] - p[0], apex[1] - p[1], apex[2] - p[2]};
        if (HyDot(to, up) <= 0.0f || HyLen(to) < speed * dt) break;      /* there (or past it) */
        if (flown >= arm && turnDeg > 0.0f) HyTurn(v, to, turnDeg * HY_PI / 180.0f * dt);
        for (int k = 0; k < 3; k++) p[k] += v[k] * dt;
        flown += speed * dt; t += dt;
    }
    if (!(t >= lo)) t = lo;
    if (t > hi) t = hi;
    return t;
}

/* ---- 0.7.0 co-op: what the shooter's machine tells the others (HellForge's mod channel) ---------------------------------
 * Every machine flies its own copy of every shot, so without a word the others see your rockets fly straight and your
 * carrier never split. Positions are the world's (the same everywhere); targets go as the game's network ids.
 *   SHOT   a rocket of ours left the launcher: its lock; a carrier's point to climb to and its time to the split
 *   SPLIT  our carrier split: where, which way, and the small rockets' targets, in their order */
#define HY_NET_MAGIC 0x52445948u    /* "HYDR" */
#define HY_NET_VERSION 1u
#define HY_NET_SHOT 1u
#define HY_NET_SPLIT 2u
#define HY_NET_CARRIER 1u           /* flags: SHOT, the carrier (else the big rocket) */
#define HY_NET_TOP 2u               /* flags: SHOT, it climbs to `dir` (a point); SPLIT, the rockets dive onto their targets */
#define HY_NET_TARGETS 5
#define HY_NET_NONE 0x7FFFu         /* the game's "no network id" */
typedef struct HyMsg
{
    uint32_t magic; uint8_t version, kind, flags, count;
    float life;                     /* SHOT, the carrier: seconds from the shot to its split */
    float pos[3], dir[3];           /* where the shot / the split is; SPLIT: its direction (unit); SHOT that climbs: the point */
    uint32_t net[HY_NET_TARGETS];
} HyMsg;
/* A message from another player's machine is not to be trusted to be whole: 1 only when every field is usable. */
static inline int HyMsgOk(const HyMsg* m, size_t bytes)
{
    if (m == NULL || bytes != sizeof *m || m->magic != HY_NET_MAGIC || m->version != HY_NET_VERSION) return 0;
    if ((m->kind != HY_NET_SHOT && m->kind != HY_NET_SPLIT) || (m->flags & ~(HY_NET_CARRIER | HY_NET_TOP)) != 0 || m->count > HY_NET_TARGETS) return 0;
    for (int k = 0; k < 3; k++) if (!isfinite(m->pos[k]) || fabsf(m->pos[k]) > 100000.0f || !isfinite(m->dir[k]) || fabsf(m->dir[k]) > 100000.0f) return 0;
    if (!isfinite(m->life) || m->life < 0.0f || m->life > 10.0f) return 0;
    if (m->kind == HY_NET_SPLIT && fabsf(HyLen(m->dir) - 1.0f) > 0.01f) return 0;
    if (m->kind == HY_NET_SHOT && (m->flags & HY_NET_CARRIER) && !(m->life > 0.05f)) return 0;
    return 1;
}
