/* Exo-K core: the parts with no game in them, so the offline harness can test them alone.
 *   ExoSettings  every number of the prototype, read from exo-k-settings.txt (reread while the game runs)
 *   ExoState     the battery and the toggle
 *   ExoClash     whether two stratagem codes collide (equal, or one the start of the other)
 *   ExoSoundFor  which sound an event makes; ExoWav... reading a WAV file and turning its volume down
 *   ExoMix       0.0.18: several sounds at once; ExoStepTick / ExoStepPlays: when a step falls and what it sounds like */
#ifndef EXO_CORE_H
#define EXO_CORE_H
#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct ExoSettings
{
    int key;             /* the toggle: 0 = the game's own backpack action (1.0.3), else a Windows virtual key code */
    char key_name[16];
    int route;           /* how the boost is applied: 1 the Helldiver's speed fields, 2 (0.0.47) as 1 but jog and sprint through the
                          * game's bonus lookup, for your Helldiver only, 3 a velocity push, 0 nothing */
    float speed;         /* jog speed factor while powered */
    float sprint_speed;  /* sprint speed factor while powered (1: untouched) */
    float aim_speed;     /* 0.0.29: aiming and walking speed factor while powered (moving while aiming or shooting; 1: untouched) */
    float push_cap;      /* route 3: never push beyond this ground speed, m/s */
    float drain;         /* battery % a second while on and moving */
    float drain_idle;    /* battery % a second while on and standing still (0: none) */
    float drain_sprint;  /* 0.0.91: drain x this while sprinting (1: as a jog) */
    float drain_aim;     /* 0.0.92: drain x this while moving aimed / shooting / walking (1: as a jog) */
    float refill;        /* battery % a second while off */
    float refill_empty;  /* 0.0.14: battery % a second while off after it ran EMPTY, until it is full, switched on or a jump is paid (0: as refill) */
    float restart;       /* after running empty: the % it needs before it switches on again */
    float spin;          /* seconds between the key and the boost */
    float jump_launch;   /* x the pack's vertical launch velocity */
    float jump_takeoff;  /* x its takeoff speeds */
    float jump_sustain;  /* x its sustain thrust */
    float jump_cutoff;   /* 0.0.45: x the stock sustain_cutoff_speed (1 m/s): 0 = the game never ends a jump for being slow in its first second */
    float jump_forward;  /* x its forward ratios and forward takeoff speed (near 0: straight up) */
    float jump_air;      /* 0.0.27: x its air control (how hard a held direction steers the flight) */
    float jump_drift;    /* 0.0.29: most sideways speed (m/s) in the pack's own flight; 0: no limit */
    float jump_fall;     /* 0.0.29: fastest fall (m/s) in the pack's own flight: every landing comes in at this; 0: no limit */
    float jump_carry;    /* 0.0.30: share of the ground speed at the key the pack's own flight keeps (1: all of the run; 0: none) */
    int slam;            /* 0.0.27: 1 a hard landing after the pack's own jump sets off a shockwave and its own hits are taken away; 0 off */
    float slam_speed;    /* the fall (m/s) from which a landing is a slam */
    float slam_radius;   /* how far the shockwave reaches (m); read when the game starts */
    int slam_look;       /* the game's explosion the shockwave looks like; read when the game starts */
    int slam_mute;       /* 0.0.33: 1 = our explosion row's +0x40 (a 32-bit hash: the sound, we think) is zeroed */
    int slam_ring;       /* 0.0.37: the shockwave as this many blasts in a ring round the Helldiver (3..8; 0: one at the feet, which hits you); read when the game starts */
    float slam_clear;    /* 0.0.37: metres round the Helldiver no ring blast reaches; read when the game starts */
    int slam_quiet;      /* 0.0.31: 1 = the shockwave has no flash, smoke, dirt or camera shake, and its carrier shot no effects */
    int slam_drop;       /* 0.0.47: 1 = the ring's shots are fired down from 2.5 m and strike the ground (0.0.38: they throw up dust);
                          * 0 = made 0.4 m over the feet, they go off there; read when the game starts */
    int squat;           /* 0.0.28: 1 the Helldiver crouches before the pack's own jump and lands into a crouch; 0 off */
    float squat_windup;  /* seconds in the crouch before the jump starts (the jump comes that much later); 0: none before it */
    int squat_skip;      /* 0.0.32: what of the game's crouch the squat leaves out: 1 the stance, 2 the state refresh, 4 the animation event (any sum; 0 none); 8: the animation only (0.0.33) */
    float squat_land;    /* seconds in the crouch after the landing; 0: none there */
    float squat_rise;    /* 0.0.36: seconds before liftoff the stand-up begins (inside squat_windup); 0: up and off together */
    float recharge;      /* the jump's recharge in seconds (0: the Jump Pack's own) */
    float jump_cost;     /* battery % one jump takes (0: jumps are free) */
    int jump_needs_on;   /* 0.0.47: 1 = the pack jumps only while the exo is switched on; 0 = the battery alone decides */
    int jump_detect;     /* what counts as a jump: 1 any launch above 5 m/s; 2 only one that builds up as the pack's thrust does;
                          * 3 the pack's own launch ability (2 where that does not read) */
    int jump_block;      /* with less battery than a jump costs: 2 (0.0.19) the game itself refuses the jump, its own cooldown is held;
                          * 1 the pack's jump has no push (the jump still plays); 0 nothing stops it */
    int flames;          /* 1: keep the Jump Pack's thruster flame where our jump record names it; 0: take it out */
    float beep_volume;   /* 0.0.67: the overload warning beeps (0 = none); a calm beep through the safe window, quick alarm bursts closing in while it degrades */
    float launch_volume; /* 0.0.63: the jump's launch sound against the others (1.6; the user: launch "too quiet / weak"; the mixer's soft limit keeps it from clipping) */
    float squat_run_speed;   /* 0.0.73: squat_anim 3 counts a jump as running above this ground speed, m/s */
    float squat_run_blend;   /* 0.0.81: squat_run_crouch 4: the seconds the running jump's land_medium blends in over (the game's own: 0.1) */
    float squat_run_windup;  /* 0.0.73: a running jump's wait before liftoff, s (the standing squat keeps squat_windup) */
    float squat_run_rise;    /* 0.0.75: squat_run_crouch 2: the stand-up is asked this many seconds before liftoff (the crouch is let go before it is deep) */
    int squat_run_crouch;    /* 0.0.81: 4 = a running jump gets the standing squat (land_medium) blended in over squat_run_blend s, no game crouch (0.0.80's stance crouch fired but read as a run at a boosted sprint); 0.0.80: 3 = as 2, but that crouch keeps its stance (squat_skip bit 1 not applied): the stance-less crouch never showed at a sprint; 0.0.75: 2 = a running jump gets a short half crouch: the game's crouch alone, let go after (squat_run_windup - squat_run_rise) s, no landing anim (the user, 11-24: "Short half crouch"); 0.0.73: 1 = a running jump also asks the game's crouch (0.0.70/0.0.72); 0 = only the light dip (the user, 11-24: "just looks like im slamming my ass to the ground", "squat is too deep maybe") */
    int land_soft;       /* 0.0.80: 1 = the game's heavy landing (land_medium, a 1.65 s crouch it picks at 11 m/s) is swapped for its light dip (land_light) while worn; 0 = the game's own */
    int dust;            /* 0.0.86: 1 = a dust burst at your feet on a slam landing (zero damage, no push) */
    int dust_look;       /* 0.0.86: 1 tentacle burst (203), 2 Rupture Charger spray (10), 3 hellpod landing (183), 4 Bile Titan crash (352); read live */
    int jump_brake;      /* 0.0.85: 0 = the jump's sustain (brake) phase never begins (its jets and dust before touchdown); 1 = the game's */
    float fx_ground;     /* 0.0.85: the thrusters' second float in our row (10 = the game's, read as a ground-dust range in m); 0 = none */
    int trigger_sounds;  /* 0.0.89: 1 = the running jump's wind-up, the hard landing's slam and the soaked fall's cushion are heard; 0 = as before */
    int slow_guard;      /* 0.0.87: 2 = every slowing status refused on you (bushes, barbwire and acid splash too, their damage with them), 1 = the pure slows only, 0 = off */
    int slow_when;       /* 0.0.87: 1 = while the exoskeleton is on, 2 = whenever the pack is worn */
    int fall_guard;      /* 0.0.79: 2 = fall damage taken away whenever the pack is worn, 1 = only with the exoskeleton on, 0 = off */
    int squat_anim;      /* 0.0.68: the jump's squat as your Helldiver's own landing animation (armour follows): 0 off, 1 land_medium (full-body landing crouch), 2 fall + land_light (the game's own pair, a lighter dip added on top); 3 (0.0.70) auto: 2 while moving over 2 m/s (the run goes on under the dip: the user wanted "a smooth animation between running and going into jump"), 1 standing */
    int aim_hook;        /* 0.0.62: 1 (route 2) aiming / walking / crouched speed through the locomotion hook, yours only, the same frame; 0 the shared fields (next respawn) */
    int squat_pieces;    /* 0.0.61: 0 off, 1 the armour-piece diagnostic (nothing visible), 2 + the squat drawn on the pieces (with squat_pose 1) */
    int jet_sounds;      /* 0.0.58: 1 the Jump Pack's own jet sounds (start, launch, brake); 0 our pack's jump is silent but for the mod's own */
    int fx_land;         /* 0.0.72: 1 = our pack's jet effects (D89F5D3C, 85EB23B9) are not switched again after the launch (the touchdown smoke); 0 = the game's way */
    int fx_log;          /* 0.0.71: 1 = log the named effects the game starts / switches on your Helldiver and our pack (the landing smoke hunt) */
    uint32_t fx_block[8]; int fx_blocks;   /* 0.0.71: effect names (32-bit) never STARTED on your Helldiver or our pack; empty = none */
    int flame_test;      /* an experiment (0.0.9): bit n (1 .. 9) set = the n-th unnamed field of OUR jump record is zeroed */
    int sounds;          /* 1: play the pack's sounds (sounds\*.wav in the mod's folder) */
    float volume;        /* 0 .. 1 */
    int steps;           /* 0.0.18: the exoskeleton's own movement sounds: 0 none; 1 while the boost is on; 2 whenever the pack is worn */
    float step_volume;   /* how loud they are next to the other sounds, 0 .. 1.5 */
    float step_servo;    /* how much of the mechanism is heard, 0 .. 2 (0: steps only; 0.45: as shipped, the user's pick O-soft-whirr; 1: up front) */
    float step_rate;     /* x the steps a second, 0.5 .. 2 */
    int step_density;    /* 0.0.24: 3 a servo, a settling servo and a step every stride; 2 one short servo and the step; 1 the servo only every second stride */
    float knockdown;     /* 0.0.21: x the push it takes to knock you down while the pack works (1 = as the game) */
    int knockdown_when;  /* 1 while the boost is on; 2 whenever the pack is worn (0.0.22: the default, the user's choice) */
    int bar;             /* 1: draw the battery bar (needs Cookie Overlay) */
    float bar_x, bar_y, bar_w, bar_h;   /* fractions of the screen, from the top left */
    int bar_text;        /* 1: "EXO-K 85% ON" above the bar; 0: a clean bar, like the game's own */
    float log_every;     /* seconds between measuring lines in the log */
    int lights;          /* 0.0.15: 1: find the numbers of the pack's own light bars in the game's memory and log what the game does to them;
                          * 0.0.16: 2: and write the battery (charge and colour) into our own material's numbers */
    int light_fill;      /* 0.0.17: with lights = 3, 1: the mod sets how full the bars are (the engine's own call); 0: the game's cooldown stays */
    int light_probe;     /* 0.0.15: 1: the first five jumps of a session are a measuring run (see exo_k.c, the pack's lights) */
    int overload;        /* 0.0.39: 1 the battery running empty with the boost on overloads the pack (the user's rules, 2026-11-18); 0 it just runs empty */
    float over_safe;     /* seconds of overload while the bar fills red: safe */
    float over_burn;     /* seconds of degrading after the bar is fully red, then the pack burns out */
    float over_speed;    /* x the boost's speed factors while overloaded (the upside) */
    float over_restart;  /* after an overload (cooled for over_safe + over_burn s): the % it needs before it switches on again */
    float over_fire;     /* seconds between the burnt pack's fire on its wearer */
    float over_flame;    /* the fire's buildup each time (100: a full hit) */
    int attr_log;        /* 0.0.39: 1 hook the game's attribute reader and log which keys it is asked for you (changes nothing); read when the game starts */
    int icon_log;        /* 0.0.43: 1 log which game code asks for the pack's encyclopedia record (changes nothing) */
    int over_lock;       /* 0.0.42: 1 a burnt pack off your back can't be picked up (the game's own interaction switch) */
    int over_pack_fire;  /* 0.0.41: 1 the burnt pack itself is set on fire too (worn or on the ground), for its flames */
    int hud_icon;        /* 0.0.40: 1 the pack shows the EXO-K icon in the HUD and on the ground (its own encyclopedia record); 0 the Jump Pack's */
    int anim_boost;      /* 0.0.52: 2 the run animation is told your measured ground speed while the boost is on; 1 (0.0.51) its speed variable x the boost; 0 the game's own */
    int anim_var;        /* 0.0.51: the index of that variable in the Helldiver's animation (42, read in the 11-24 play) */
    int squat_pose;      /* 0.0.53: 1 the squat is drawn on your bones (hips down, legs bent, back leaning); 0 only the game's crouch */
    float squat_dip;     /* 0.0.53: how far under a straight-legged stand the hips go in the jump's squat, m (the user's pick: 0.48) */
    float squat_lean;    /* 0.0.53: how far the back leans forward in it, degrees (32) */
    float squat_land_dip;/* 0.0.53: the same for the landing, m (0.22) */
    int hud_bar;         /* 0.0.53: the pack's HUD bar: 2 always the battery (an experiment), 1 the battery while a jump is held back
                          * (full when one is ready), 0 as before (the jump's cost) */
} ExoSettings;

static void ExoDefaults(ExoSettings* s)
{
    memset(s, 0, sizeof *s);
    s->key = 0; snprintf(s->key_name, sizeof s->key_name, "BACKPACK");   /* 1.0.3 */
    s->route = 1;
    s->speed = 1.33f; s->sprint_speed = 1.33f; s->aim_speed = 1.33f; s->push_cap = 9.0f;
    s->drain = 4.0f; s->drain_sprint = 1.0f; s->drain_aim = 1.0f; s->refill = 2.5f; s->restart = 15.0f; s->spin = 0.15f;
    s->jump_launch = 1.00f; s->jump_takeoff = 1.00f; s->jump_sustain = 0.0f; s->jump_forward = 0.10f; s->jump_cutoff = 0.0f; s->jump_air = 1.0f; s->jump_drift = 4.0f; s->jump_fall = 11.0f; s->jump_carry = 1.0f; s->slam = 1; s->slam_speed = 9.0f; s->slam_radius = 6.0f; s->slam_look = 175; s->slam_quiet = 1; s->slam_mute = 1; s->slam_ring = 6; s->slam_clear = 0.8f; s->squat = 1; s->squat_skip = 1; s->squat_windup = 0.30f; s->squat_land = 0.45f; s->squat_rise = 0.15f; s->recharge = 0.1f; s->jump_cost = 15.0f;
    s->jump_detect = 3; s->jump_block = 2; s->drain_idle = 0.5f; s->refill_empty = 0.0f; s->lights = 1; s->light_probe = 0; s->light_fill = 1;
    s->sounds = 1; s->volume = 0.6f; s->steps = 1; s->step_volume = 0.8f; s->step_servo = 0.45f; s->step_rate = 1.0f; s->step_density = 3; s->knockdown = 2.0f; s->knockdown_when = 2;
    s->overload = 1; s->over_safe = 5.0f; s->over_burn = 4.0f; s->over_speed = 1.15f; s->over_restart = 100.0f; s->over_fire = 1.0f; s->over_flame = 100.0f; s->attr_log = 1;   /* 0.0.39 */
    s->hud_icon = 1;   /* 0.0.40 */
    s->jet_sounds = 0;   /* 0.0.58 */
    s->squat_pieces = 1;   /* 0.0.61 */
    s->aim_hook = 1;   /* 0.0.62 */
    s->fx_log = 1;     /* 0.0.71 */
    s->fx_land = 1;    /* 0.0.72 */
    s->squat_anim = 3; /* 0.0.68; 0.0.70: auto */
    s->fall_guard = 2; /* 0.0.79 */
    s->slow_guard = 2; s->slow_when = 1;   /* 0.0.87 */
    s->trigger_sounds = 1;   /* 0.0.89 */
    s->jump_brake = 0; s->fx_ground = 0.0f;   /* 0.0.85 */
    s->dust = 1; s->dust_look = 1;   /* 0.0.86 */
    s->land_soft = 1;  /* 0.0.80 */
    s->squat_run_speed = 2.0f; s->squat_run_windup = 0.20f; s->squat_run_crouch = 2; s->squat_run_rise = 0.12f; s->squat_run_blend = 0.30f;   /* 0.0.73; 0.0.75: 2 + rise */
    s->launch_volume = 1.6f;   /* 0.0.63 */
    s->beep_volume = 0.8f;     /* 0.0.67 */
    s->anim_boost = 2; s->anim_var = 42;   /* 0.0.51 */
    s->squat_pose = 1; s->squat_dip = 0.48f; s->squat_lean = 32.0f; s->squat_land_dip = 0.22f; s->hud_bar = 2;   /* 0.0.53 */
    s->over_pack_fire = 1;   /* 0.0.41 */
    s->over_lock = 1;   /* 0.0.42 */
    s->icon_log = 1;   /* 0.0.43 */
    s->jump_needs_on = 1;   /* 0.0.47 */
    /* 0.0.8: a thin bar in the HUD's own manner, meant to sit just above the health and stamina bars (bottom left).
     * The place is a GUESS from memory at 1920x1080, not measured from the user's HUD. */
    s->bar = 1; s->bar_x = 0.4010f; s->bar_y = 0.9120f; s->bar_w = 0.1979f; s->bar_h = 0.0037f;   /* 0.0.12: measured, just above the stamina bar */
    s->log_every = 3.0f;
}

/* "T", "V", "7", "F6", "CAPSLOCK", "MOUSE3" .. "MOUSE5": its virtual key code, or 0. */
static int ExoKey(const char* name)
{
    char up[16];
    size_t n = strlen(name);
    if (n == 0 || n >= sizeof up) return 0;
    for (size_t i = 0; i <= n; i++) up[i] = (char)toupper((unsigned char)name[i]);
    if (n == 1 && ((up[0] >= 'A' && up[0] <= 'Z') || (up[0] >= '0' && up[0] <= '9'))) return up[0];
    if (up[0] == 'F' && n <= 3)
    {
        int f = atoi(up + 1);
        if (f >= 1 && f <= 12 && (n == 2 || isdigit((unsigned char)up[2]))) return 0x70 + f - 1;
    }
    if (strcmp(up, "CAPSLOCK") == 0 || strcmp(up, "CAPS") == 0) return 0x14;
    if (strcmp(up, "MOUSE3") == 0) return 0x04;
    if (strcmp(up, "MOUSE4") == 0) return 0x05;
    if (strcmp(up, "MOUSE5") == 0) return 0x06;
    return 0;
}

static float ExoClamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

/* "0": 0. "258": bits 2, 5 and 8 (each digit 1 .. 9 names one thing). Anything else: -1. */
static int ExoDigits(const char* text)
{
    int bits = 0;
    if (!*text || strlen(text) > 9) return -1;
    if (strcmp(text, "0") == 0) return 0;
    for (; *text; text++) { if (*text < '1' || *text > '9') return -1; bits |= 1 << (*text - '0'); }
    return bits;
}

/* Reads "name = value" lines ('#' starts a comment) over what `s` holds. Values outside their safe range are pulled
 * into it. Returns how many lines were not understood (their names in `bad`, comma separated). */
static int ExoParse(ExoSettings* s, const char* text, char* bad, size_t badSize)
{
    static const struct { const char* name; size_t at; float lo, hi; } kFloats[] = {
        {"speed", offsetof(ExoSettings, speed), 1.0f, 2.0f},
        {"sprint_speed", offsetof(ExoSettings, sprint_speed), 1.0f, 2.0f},
        {"aim_speed", offsetof(ExoSettings, aim_speed), 1.0f, 2.0f},
        {"launch_volume", offsetof(ExoSettings, launch_volume), 0.0f, 3.0f},   /* 0.0.63 */
        {"beep_volume", offsetof(ExoSettings, beep_volume), 0.0f, 3.0f},       /* 0.0.67 */
        {"push_cap", offsetof(ExoSettings, push_cap), 1.0f, 20.0f},
        {"drain", offsetof(ExoSettings, drain), 0.0f, 100.0f},
        {"drain_idle", offsetof(ExoSettings, drain_idle), 0.0f, 100.0f},
        {"drain_sprint", offsetof(ExoSettings, drain_sprint), 0.0f, 10.0f},
        {"drain_aim", offsetof(ExoSettings, drain_aim), 0.0f, 10.0f},
        {"refill", offsetof(ExoSettings, refill), 0.0f, 100.0f},
        {"refill_empty", offsetof(ExoSettings, refill_empty), 0.0f, 100.0f},
        {"restart", offsetof(ExoSettings, restart), 0.0f, 100.0f},
        {"spin", offsetof(ExoSettings, spin), 0.0f, 2.0f},
        {"jump_launch", offsetof(ExoSettings, jump_launch), 0.1f, 4.0f},
        {"jump_takeoff", offsetof(ExoSettings, jump_takeoff), 0.1f, 4.0f},
        {"jump_sustain", offsetof(ExoSettings, jump_sustain), 0.0f, 4.0f},
        {"jump_forward", offsetof(ExoSettings, jump_forward), 0.0f, 2.0f},
        {"jump_cutoff", offsetof(ExoSettings, jump_cutoff), 0.0f, 2.0f},   /* 0.0.45 */
        {"jump_air", offsetof(ExoSettings, jump_air), 0.0f, 10.0f},
        {"jump_drift", offsetof(ExoSettings, jump_drift), 0.0f, 30.0f},
        {"jump_fall", offsetof(ExoSettings, jump_fall), 0.0f, 40.0f},
        {"jump_carry", offsetof(ExoSettings, jump_carry), 0.0f, 1.5f},
        {"slam_speed", offsetof(ExoSettings, slam_speed), 3.0f, 40.0f},
        {"slam_radius", offsetof(ExoSettings, slam_radius), 1.0f, 15.0f},
        {"slam_clear", offsetof(ExoSettings, slam_clear), 0.3f, 3.0f},
        {"squat_windup", offsetof(ExoSettings, squat_windup), 0.0f, 1.5f},
        {"squat_land", offsetof(ExoSettings, squat_land), 0.0f, 3.0f},
        {"squat_rise", offsetof(ExoSettings, squat_rise), 0.0f, 1.5f},
        {"squat_run_speed", offsetof(ExoSettings, squat_run_speed), 0.0f, 30.0f},   /* 0.0.73 */
        {"squat_run_windup", offsetof(ExoSettings, squat_run_windup), 0.0f, 1.5f},
        {"fx_ground", offsetof(ExoSettings, fx_ground), 0.0f, 10.0f},   /* 0.0.85 */
        {"squat_run_blend", offsetof(ExoSettings, squat_run_blend), 0.05f, 1.0f},   /* 0.0.81 */
        {"squat_run_rise", offsetof(ExoSettings, squat_run_rise), 0.0f, 1.0f},   /* 0.0.75 */
        {"squat_dip", offsetof(ExoSettings, squat_dip), 0.0f, 0.7f},   /* 0.0.53 */
        {"squat_lean", offsetof(ExoSettings, squat_lean), 0.0f, 60.0f},
        {"squat_land_dip", offsetof(ExoSettings, squat_land_dip), 0.0f, 0.7f},
        {"recharge", offsetof(ExoSettings, recharge), 0.0f, 600.0f},
        {"jump_cost", offsetof(ExoSettings, jump_cost), 0.0f, 100.0f},
        {"volume", offsetof(ExoSettings, volume), 0.0f, 1.0f},
        {"step_volume", offsetof(ExoSettings, step_volume), 0.0f, 1.5f},
        {"step_servo", offsetof(ExoSettings, step_servo), 0.0f, 2.0f},
        {"step_rate", offsetof(ExoSettings, step_rate), 0.5f, 2.0f},
        {"knockdown", offsetof(ExoSettings, knockdown), 1.0f, 1000.0f},
        {"bar_x", offsetof(ExoSettings, bar_x), 0.0f, 1.0f},
        {"bar_y", offsetof(ExoSettings, bar_y), 0.0f, 1.0f},
        {"bar_w", offsetof(ExoSettings, bar_w), 0.01f, 1.0f},
        {"bar_h", offsetof(ExoSettings, bar_h), 0.002f, 0.2f},
        {"log_every", offsetof(ExoSettings, log_every), 0.5f, 60.0f},
        {"over_safe", offsetof(ExoSettings, over_safe), 1.0f, 30.0f},
        {"over_burn", offsetof(ExoSettings, over_burn), 0.5f, 30.0f},
        {"over_speed", offsetof(ExoSettings, over_speed), 1.0f, 1.5f},
        {"over_restart", offsetof(ExoSettings, over_restart), 0.0f, 100.0f},
        {"over_fire", offsetof(ExoSettings, over_fire), 0.2f, 10.0f},
        {"over_flame", offsetof(ExoSettings, over_flame), 0.0f, 1000.0f},
    };
    int unknown = 0;
    if (bad && badSize) bad[0] = 0;
    while (*text)
    {
        char line[160], name[40], value[40];
        size_t n = strcspn(text, "\r\n");
        size_t take = n < sizeof line - 1 ? n : sizeof line - 1;
        memcpy(line, text, take); line[take] = 0;
        text += n; while (*text == '\r' || *text == '\n') text++;
        char* hash = strchr(line, '#'); if (hash) *hash = 0;
        if (sscanf(line, " %39[A-Za-z_0-9] = %39s", name, value) != 2)
        {
            char* p = line; while (*p == ' ' || *p == '\t') p++;
            if (*p) { unknown++; if (bad && strlen(bad) + strlen(p) + 3 < badSize) { if (bad[0]) strcat(bad, ", "); strcat(bad, p); } }
            continue;
        }
        int known = 0;
        if (strcmp(name, "key") == 0)
        {
            int vk = ExoKey(value);
            if (vk) { s->key = vk; snprintf(s->key_name, sizeof s->key_name, "%s", value); known = 1; }
            else if (_stricmp(value, "BACKPACK") == 0) { s->key = 0; snprintf(s->key_name, sizeof s->key_name, "BACKPACK"); known = 1; }   /* 1.0.3 */
        }
        else if (strcmp(name, "route") == 0) { int r = atoi(value); if (r >= 0 && r <= 3) { s->route = r; known = 1; } }
        else if (strcmp(name, "jump_detect") == 0) { int d = atoi(value); if (d >= 1 && d <= 3) { s->jump_detect = d; known = 1; } }
        else if (strcmp(name, "jump_block") == 0) { int v = atoi(value); if (v >= 0 && v <= 2) { s->jump_block = v; known = 1; } }
        else if (strcmp(name, "step_density") == 0) { int v = atoi(value); if (v >= 1 && v <= 3) { s->step_density = v; known = 1; } }
        else if (strcmp(name, "slam") == 0) { s->slam = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "squat") == 0) { s->squat = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "squat_skip") == 0) { int v = atoi(value); s->squat_skip = v < 0 ? 0 : v > 8 ? 8 : v; known = 1; }
        else if (strcmp(name, "slam_mute") == 0) { s->slam_mute = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "slam_quiet") == 0) { s->slam_quiet = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "slam_look") == 0) { int v = atoi(value); if (v >= 1 && v <= 5000) { s->slam_look = v; known = 1; } }
        else if (strcmp(name, "slam_ring") == 0) { int v = atoi(value); s->slam_ring = v < 0 ? 0 : v > 8 ? 8 : v; known = 1; }   /* 0.0.37 */
        else if (strcmp(name, "slam_drop") == 0) { s->slam_drop = atoi(value) != 0; known = 1; }   /* 0.0.47 */
        else if (strcmp(name, "jump_needs_on") == 0) { s->jump_needs_on = atoi(value) != 0; known = 1; }   /* 0.0.47 */
        else if (strcmp(name, "knockdown_when") == 0) { int v = atoi(value); if (v == 1 || v == 2) { s->knockdown_when = v; known = 1; } }
        else if (strcmp(name, "bar") == 0) { s->bar = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "overload") == 0) { s->overload = atoi(value) != 0; known = 1; }   /* 0.0.39 */
        else if (strcmp(name, "attr_log") == 0) { s->attr_log = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "icon_log") == 0) { s->icon_log = atoi(value) != 0; known = 1; }   /* 0.0.43 */
        else if (strcmp(name, "over_lock") == 0) { s->over_lock = atoi(value) != 0; known = 1; }   /* 0.0.42 */
        else if (strcmp(name, "over_pack_fire") == 0) { s->over_pack_fire = atoi(value) != 0; known = 1; }   /* 0.0.41 */
        else if (strcmp(name, "hud_icon") == 0) { s->hud_icon = atoi(value) != 0; known = 1; }   /* 0.0.40 */
        else if (strcmp(name, "anim_boost") == 0) { int v = atoi(value); s->anim_boost = v < 0 ? 0 : v > 2 ? 2 : v; known = 1; }   /* 0.0.51; 0.0.52: 2 */
        else if (strcmp(name, "squat_pose") == 0) { s->squat_pose = atoi(value) != 0; known = 1; }   /* 0.0.53 */
        else if (strcmp(name, "hud_bar") == 0) { int v = atoi(value); s->hud_bar = v < 0 ? 0 : v > 2 ? 2 : v; known = 1; }   /* 0.0.53 */
        else if (strcmp(name, "anim_var") == 0) { int v = atoi(value); if (v >= 0 && v < 512) s->anim_var = v; known = 1; }   /* 0.0.51 */
        else if (strcmp(name, "bar_text") == 0) { s->bar_text = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "sounds") == 0) { s->sounds = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "steps") == 0) { int v = atoi(value); if (v >= 0 && v <= 2) { s->steps = v; known = 1; } }
        else if (strcmp(name, "flames") == 0) { s->flames = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "land_soft") == 0) { int v = atoi(value); s->land_soft = v ? 1 : 0; known = 1; }   /* 0.0.80 */
        else if (strcmp(name, "dust") == 0) { s->dust = atoi(value) != 0; known = 1; }   /* 0.0.86 */
        else if (strcmp(name, "dust_look") == 0) { int v = atoi(value); s->dust_look = v < 1 ? 1 : v > 4 ? 4 : v; known = 1; }
        else if (strcmp(name, "jump_brake") == 0) { s->jump_brake = atoi(value) != 0; known = 1; }   /* 0.0.85 */
        else if (strcmp(name, "trigger_sounds") == 0) { s->trigger_sounds = atoi(value) != 0; known = 1; }   /* 0.0.89 */
        else if (strcmp(name, "slow_guard") == 0) { int v = atoi(value); s->slow_guard = v < 0 ? 0 : v > 2 ? 2 : v; known = 1; }   /* 0.0.87 */
        else if (strcmp(name, "slow_when") == 0) { int v = atoi(value); if (v == 1 || v == 2) { s->slow_when = v; known = 1; } }
        else if (strcmp(name, "fall_guard") == 0) { int v = atoi(value); s->fall_guard = v < 0 ? 0 : v > 2 ? 2 : v; known = 1; }   /* 0.0.79 */
        else if (strcmp(name, "squat_anim") == 0) { int v = atoi(value); s->squat_anim = v < 0 ? 0 : v > 3 ? 3 : v; known = 1; }   /* 0.0.68; 0.0.70: 3 */
        else if (strcmp(name, "squat_run_crouch") == 0) { int v = atoi(value); s->squat_run_crouch = v < 0 ? 0 : v > 4 ? 4 : v; known = 1; }   /* 0.0.73; 0.0.75: 0..2; 0.0.80: 3; 0.0.81: 4 */
        else if (strcmp(name, "aim_hook") == 0) { s->aim_hook = atoi(value) != 0; known = 1; }   /* 0.0.62 */
        else if (strcmp(name, "squat_pieces") == 0) { int v = atoi(value); s->squat_pieces = v < 0 ? 0 : v > 2 ? 2 : v; known = 1; }   /* 0.0.61 */
        else if (strcmp(name, "jet_sounds") == 0) { s->jet_sounds = atoi(value) != 0; known = 1; }   /* 0.0.58 */
        else if (strcmp(name, "lights") == 0) { int v = atoi(value); if (v >= 0 && v <= 3) { s->lights = v; known = 1; } }
        else if (strcmp(name, "light_fill") == 0) { s->light_fill = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "light_probe") == 0) { s->light_probe = atoi(value) != 0; known = 1; }
        else if (strcmp(name, "fx_land") == 0) { s->fx_land = atoi(value) != 0; known = 1; }   /* 0.0.72 */
        else if (strcmp(name, "fx_log") == 0) { int v = atoi(value); s->fx_log = v < 0 ? 0 : v > 2 ? 2 : v; known = 1; }   /* 0.0.78: 2 = also any entity near our landing */   /* 0.0.71 */
        else if (strcmp(name, "fx_block") == 0)   /* 0.0.71: up to 8 hex names, by commas or spaces; 0 / none = empty */
        {
            int n = 0; const char* c = strchr(line, '=');   /* the whole line: `value` stops at a space and at 39 characters */
            c = c ? c + 1 : value;
            while (*c && n < 8)
            {
                while (*c == ' ' || *c == ',' || *c == '\t') c++;
                if (!*c) break;
                char* end = NULL; unsigned long v = strtoul(c, &end, 16);
                if (end == c) break;
                if (v) s->fx_block[n++] = (uint32_t)v;
                c = end;
            }
            s->fx_blocks = n; known = 1;
        }
        else if (strcmp(name, "flame_test") == 0) { int bits = ExoDigits(value); if (bits >= 0) { s->flame_test = bits; known = 1; } }
        else for (size_t i = 0; i < sizeof kFloats / sizeof kFloats[0]; i++) if (strcmp(name, kFloats[i].name) == 0)
        {
            char* end; float v = strtof(value, &end);
            if (end != value && *end == 0 && v == v) { *(float*)((char*)s + kFloats[i].at) = ExoClamp(v, kFloats[i].lo, kFloats[i].hi); known = 1; }
        }
        if (!known) { unknown++; if (bad && strlen(bad) + strlen(name) + 3 < badSize) { if (bad[0]) strcat(bad, ", "); strcat(bad, name); } }
    }
    return unknown;
}

/* ---- the battery ---------------------------------------------------------------------------------------------------- */
typedef struct ExoState
{
    float charge;    /* 0 .. 100 */
    int on;          /* the toggle */
    int locked;      /* it ran empty: stays off until it has `restart` % again */
    float spun;      /* seconds since it was switched on */
    int moving;      /* set before each ExoStep: the wearer is moving (standing still, the boost costs drain_idle) */
    int sprinting;   /* 0.0.91: set before each ExoStep: moving at sprint speed (the drain is x drain_sprint) */
    int aiming;      /* 0.0.92: set before each ExoStep: moving in the aim / walk / crouched bands (the drain is x drain_aim) */
    int quick;       /* 0.0.14: it ran empty: it refills at refill_empty until it is full, switched on or a jump is paid */
    int over;        /* 0.0.39: overloaded: empty, the boost still running */
    float heat;      /* seconds in this overload */
    float cool;      /* seconds of cooling left after an overload (no recharge meanwhile) */
    int burnt;       /* burnt out: dead, and on fire, until it leaves your back */
    int after;       /* after an overload: it unlocks at over_restart, not restart */
    int armed;       /* the overload setting, as the last ExoStep saw it (ExoSpend has no settings) */
    int dead;        /* 0.0.43: the burnt pack was dropped: 0%, no recharge, until a new pack comes */
} ExoState;

#define EXO_SWITCHED_ON 1
#define EXO_SWITCHED_OFF 2
#define EXO_RAN_EMPTY 4
#define EXO_REFUSED 8      /* the key was pressed while it could not switch on */
#define EXO_UNLOCKED 16
#define EXO_OVERLOAD 32       /* 0.0.39: empty with the boost on: overloaded */
#define EXO_DEGRADING 64      /* the bar is fully red: the pack degrades */
#define EXO_BURNT 128         /* burnt out */
#define EXO_COOLING 256       /* switched off (or taken off) in overload: it cools */
#define EXO_COOLED 512        /* cooled down: it recharges */
#define EXO_DROPPED_BURNT 1024 /* the burnt pack left your back */

static void ExoReset(ExoState* st) { memset(st, 0, sizeof *st); st->charge = 100.0f; st->moving = 1; }

/* 0.0.91: the ground speed (m/s) from which the boosted Helldiver counts as sprinting: halfway between the boosted jog and
 * the boosted sprint (12-01 play: 5.6-5.8 and 8.25 -> 7.0). Stock speeds the game has not shown yet are 3.2 jog, 5.5 sprint. */
static float ExoSprintLine(const ExoSettings* s, float jog_stock, float sprint_stock)
{
    if (!(jog_stock > 0.5f)) jog_stock = 3.2f;
    if (!(sprint_stock > jog_stock)) sprint_stock = 5.5f;
    float jog = jog_stock * (s->speed > 0.0f ? s->speed : 1.0f), sprint = sprint_stock * (s->sprint_speed > 0.0f ? s->sprint_speed : 1.0f);
    if (sprint <= jog) sprint = jog * 1.3f;   /* settings that make the jog outrun the sprint: only the top 15 % counts */
    return 0.5f * (jog + sprint);
}

/* The battery's drain this update, % a second (the boost on, no overload). 0.0.91: a sprint x drain_sprint; 0.0.92: moving
 * in the aim / walk / crouched bands (aiming, shooting on the move, walking) x drain_aim. Standing still: drain_idle. */
static float ExoDrainRate(const ExoState* st, const ExoSettings* s)
{
    if (!st->moving) return s->drain_idle;
    if (st->sprinting) return s->drain * s->drain_sprint;
    if (st->aiming) return s->drain * s->drain_aim;
    return s->drain;
}

/* A fixed cost taken at once (a jump). Running empty this way switches it off and locks it, as draining does.
 * Returns EXO_... of what happened. */
static int ExoSpend(ExoState* st, float amount)
{
    if (!(amount > 0.0f)) return 0;
    st->charge -= amount;
    if (st->charge > 0.0f) { st->quick = 0; return 0; }
    st->charge = 0.0f; st->quick = 1;
    if (st->over) return 0;
    if (st->on && st->armed) { st->over = 1; st->heat = 0.0f; return EXO_OVERLOAD; }   /* 0.0.39 */
    if (st->locked && !st->on) return 0;
    int what = EXO_RAN_EMPTY | (st->on ? EXO_SWITCHED_OFF : 0);
    st->on = 0; st->locked = 1;
    return what;
}

/* One game update. `worn`: our pack is on the player's back; `pressed`: the key went down this update.
 * Returns EXO_... of what happened. The boost itself is on while ExoBoost says so. */
/* 0.0.39: switched off (or taken off) while overloaded: it cools for the whole overload window, then recharges, locked
 * until over_restart. */
static void ExoCoolStart(ExoState* st, const ExoSettings* s) { st->over = 0; st->on = 0; st->locked = 1; st->after = 1; st->heat = 0.0f; st->cool = s->over_safe + s->over_burn; }
static int ExoStep(ExoState* st, const ExoSettings* s, int worn, int pressed, float dt)
{
    int what = 0, fresh = 0;
    if (!(dt > 0.0f)) dt = 0.0f;
    if (dt > 0.25f) dt = 0.25f;   /* a loading hitch never eats the battery */
    st->armed = s->overload;
    if (!worn)
    {
        if (st->burnt) { st->burnt = 0; st->dead = 1; st->charge = 0.0f; st->locked = 1; what |= EXO_DROPPED_BURNT; }   /* 0.0.39: the fire stops with the pack off your back; 0.0.43: it stays dead */
        if (st->over) { ExoCoolStart(st, s); fresh = 1; what |= EXO_SWITCHED_OFF | EXO_COOLING; }
        else if (st->on) { st->on = 0; what |= EXO_SWITCHED_OFF; }
    }
    else if (pressed)
    {
        if (st->over) { ExoCoolStart(st, s); fresh = 1; what |= EXO_SWITCHED_OFF | EXO_COOLING; }
        else if (st->on) { st->on = 0; what |= EXO_SWITCHED_OFF; }
        else if (st->burnt || st->locked || st->charge <= 0.0f) what |= EXO_REFUSED;
        else { st->on = 1; st->spun = 0.0f; st->quick = 0; what |= EXO_SWITCHED_ON; }
    }
    if (st->on)
    {
        st->spun += dt;
        if (st->over)
        {
            float was = st->heat;
            st->heat += dt;
            if (was < s->over_safe && st->heat >= s->over_safe) what |= EXO_DEGRADING;
            if (st->heat >= s->over_safe + s->over_burn) { st->over = 0; st->on = 0; st->burnt = 1; st->locked = 1; st->after = 0; what |= EXO_BURNT | EXO_SWITCHED_OFF; }
        }
        else
        {
            st->charge -= ExoDrainRate(st, s) * dt;
            if (st->charge <= 0.0f)
            {
                st->charge = 0.0f; st->quick = 1;
                if (s->overload) { st->over = 1; st->heat = 0.0f; what |= EXO_OVERLOAD; }
                else { st->on = 0; st->locked = 1; what |= EXO_RAN_EMPTY | EXO_SWITCHED_OFF; }
            }
        }
    }
    else if (st->burnt || st->dead) { }   /* dead on your back; 0.0.43: or dropped dead */
    else if (st->cool > 0.0f)
    {
        if (!fresh) { st->cool -= dt; if (st->cool <= 0.0f) { st->cool = 0.0f; what |= EXO_COOLED; } }
    }
    else
    {
        st->charge += (st->quick && s->refill_empty > 0.0f ? s->refill_empty : s->refill) * dt;
        if (st->charge >= 100.0f) { st->charge = 100.0f; st->quick = 0; }
        if (st->locked && st->charge >= (st->after ? s->over_restart : s->restart)) { st->locked = 0; st->after = 0; what |= EXO_UNLOCKED; }
    }
    return what;
}
static int ExoBoost(const ExoState* st, const ExoSettings* s) { return st->on && st->spun >= s->spin; }

/* ---- the bar's colour (0.0.12) ------------------------------------------------------------------------------------- */
/* 0.0.63 (the user, 11-24: "make it go to a nice orange and lowers down through yellow red, blinking red when overloaded"):
 * orange when full, through yellow at half, to red when empty (0.0.12 had green at the top); grey while
 * the battery is locked (run empty, refilling); a little see-through while the boost is off. 0xAARRGGBB. */
static uint32_t ExoBarColor(float charge, int on, int locked)
{
    static const float stops[3][3] = {{0xFF, 0x4A, 0x3D}, {0xFF, 0xD8, 0x4A}, {0xFF, 0x8C, 0x1A}};   /* at 0, 50 and 100 %; 0.0.63: full is orange (was green) */
    if (locked) return 0xC0909090u;
    if (!(charge > 0.0f)) charge = 0.0f;
    if (charge > 100.0f) charge = 100.0f;
    int from = charge >= 50.0f && charge < 100.0f, top = charge >= 100.0f;
    float t = top ? 1.0f : (charge - 50.0f * (float)from) / 50.0f;
    if (top) from = 1;
    uint32_t c = on ? 0xFF000000u : 0xB0000000u;
    for (int i = 0; i < 3; i++) c |= (uint32_t)(stops[from][i] + (stops[from + 1][i] - stops[from][i]) * t + 0.5f) << (16 - 8 * i);
    return c;
}

/* ---- the overload's bar (0.0.39) ---------------------------------------------------------------------------------- */
/* The user: a soft red ("soft on the eyes") that pulses and fills up red; fully red, the pack degrades. Cooling: a steady
 * dim red that drains. Burnt: full, dark. -1 / 0: no overload, the battery bar as before. */
#define EXO_OVER_RGB 0xFFE0605Au
#define EXO_COOL_COLOR 0xA0B05050u
#define EXO_BURNT_COLOR 0xFF4A1C12u
/* Pulses a second: 0.8 at the start of the safe window, 3.0 near full red, 4.0 while degrading. */
static float ExoOverPulse(const ExoState* st, const ExoSettings* s)
{
    if (st->heat >= s->over_safe) return 4.0f;
    return 0.8f + 2.2f * ExoClamp(s->over_safe > 0.0f ? st->heat / s->over_safe : 1.0f, 0.0f, 1.0f);
}
static float ExoOverFill(const ExoState* st, const ExoSettings* s)
{
    if (st->burnt) return 1.0f;
    if (st->over) return ExoClamp(s->over_safe > 0.0f ? st->heat / s->over_safe : 1.0f, 0.0f, 1.0f);
    if (st->cool > 0.0f) return ExoClamp(st->cool / (s->over_safe + s->over_burn), 0.0f, 1.0f);
    return -1.0f;
}
/* `phase`: the pulse's cycles so far (the mod adds ExoOverPulse x dt each update, so a quicker pulse never jumps). The
 * brightness comes in 8 steps, so the overlay is not redrawn every frame. */
static uint32_t ExoOverColor(const ExoState* st, const ExoSettings* s, double phase)
{
    (void)s;
    if (st->burnt) return EXO_BURNT_COLOR;
    if (st->over)
    {
        float p = 0.5f + 0.5f * sinf((float)(6.283185307 * (phase - floor(phase))));
        p = floorf(p * 8.0f + 0.5f) / 8.0f;
        uint32_t alpha = 0x90u + (uint32_t)((float)(0xFF - 0x90) * p + 0.5f);
        return (alpha << 24) | (EXO_OVER_RGB & 0x00FFFFFFu);
    }
    if (st->cool > 0.0f) return EXO_COOL_COLOR;
    return 0;
}

/* ---- the attribute reader's keys (0.0.39) ---------------------------------------------------------------------------- */
/* game.dll 0x11D9DF0(entity, key, 3) answers "what bonus does this Helldiver's kit give for key" (RESEARCH-2026-11-21.md
 * parts 2 and 3). 0.0.39 only counts which keys it is asked for you, per state: 0 pack off, 1 worn with the boost off,
 * 2 boost on. The count runs on the game's worker threads: atomics only, no locks. */
#define EXO_ATTR_SLOTS 64
typedef struct ExoAttr { uint32_t key; int32_t asked[3]; int32_t found; uint32_t op; float value; int32_t told; } ExoAttr;
static uint32_t ExoAttrHome(uint32_t key) { return (key * 2654435761u) >> 26; }   /* 0 .. 63 */
__attribute__((unused)) static int ExoAttrFind(const ExoAttr* t, uint32_t key)   /* the bench's */
{
    if (key == 0) return -1;
    for (uint32_t i = 0, j = ExoAttrHome(key); i < EXO_ATTR_SLOTS; i++, j = (j + 1) % EXO_ATTR_SLOTS)
    {
        uint32_t k = __atomic_load_n(&t[j].key, __ATOMIC_ACQUIRE);
        if (k == key) return (int)j;
        if (k == 0) return -1;
    }
    return -1;
}
/* Counts one question for `key` in state `ctx`; `rec` the reader's answer (NULL: the kit has no such bonus), its op at
 * +4 and value at +8 kept the first time. The slot, or -1 (key 0, a bad state, or the table full). */
static int ExoAttrCount(ExoAttr* t, uint32_t key, int ctx, const void* rec)
{
    if (key == 0 || ctx < 0 || ctx > 2) return -1;
    for (uint32_t i = 0, j = ExoAttrHome(key); i < EXO_ATTR_SLOTS; i++, j = (j + 1) % EXO_ATTR_SLOTS)
    {
        uint32_t k = __atomic_load_n(&t[j].key, __ATOMIC_ACQUIRE);
        if (k == 0)
        {
            uint32_t zero = 0;
            k = __atomic_compare_exchange_n(&t[j].key, &zero, key, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE) ? key : zero;
        }
        if (k != key) continue;
        __atomic_fetch_add(&t[j].asked[ctx], 1, __ATOMIC_RELAXED);
        if (rec && __atomic_fetch_add(&t[j].found, 1, __ATOMIC_RELAXED) == 0)
        { memcpy(&t[j].op, (const uint8_t*)rec + 4, 4); memcpy(&t[j].value, (const uint8_t*)rec + 8, 4); }
        return (int)j;
    }
    return -1;
}
/* 0.0.47: route 2. The locomotion code (game+0x9CABB9) asks the attribute reader for the speed tier's key and multiplies
 * the tier's speed by the answer's value; the Oxygenator's rows name the keys (608 jog, 609 sprint). For your Helldiver,
 * while the boost is on, the answer becomes a multiply record of our own: the kit's own multiply (op 2) times the boost,
 * or the boost alone where the kit has none. A kit record of another kind (set or add) is handed back as it is: 0. */
#define EXO_KEY_JOG 0xCD79A687u
#define EXO_KEY_SPRINT 0xF6D67313u
static int ExoSpeedBonus(const void* kit, float factor, uint32_t* op, float* value)
{
    if (!(factor > 1.0001f)) return 0;
    float base = 1.0f;
    if (kit)
    {
        uint32_t kop; float kv;
        memcpy(&kop, (const uint8_t*)kit + 4, 4); memcpy(&kv, (const uint8_t*)kit + 8, 4);
        if (kop != 2 || !(kv > 0.0f) || !(kv < 100.0f)) return 0;
        base = kv;
    }
    *op = 2; *value = base * factor;
    return 1;
}
/* 0.0.47: does the boost bite? n samples of the ground speed with the boost on (their sum and top) against the speed held
 * without it: +1 faster than 1.15 x that; -1 no faster (the top within 5%, the average at least 85% of it: running, not
 * jogging); 0 no verdict (too few samples, no measure yet, or neither). */
static int ExoBiteVerdict(int n, float sum, float top, float plainTop, int minN)
{
    if (n < minN || n <= 0 || !(plainTop > 0.0f)) return 0;
    float avg = sum / (float)n;
    if (top > 1.15f * plainTop) return 1;
    if (avg >= 0.85f * plainTop && top <= 1.05f * plainTop) return -1;
    return 0;
}
/* 0.0.41: the game's resource hash of a name (MurmurHash64A, seed 0), as HellForge hashes a stratagem's icon name. */
static uint64_t ExoMurmur64(const char* key, size_t length)
{
    const uint64_t m = 0xC6A4A7935BD1E995ull;
    uint64_t h = (uint64_t)length * m;
    size_t whole = length / 8 * 8;
    for (size_t i = 0; i < whole; i += 8)
    {
        uint64_t k;
        memcpy(&k, key + i, 8);
        k *= m; k ^= k >> 47; h = (h ^ (k * m)) * m;
    }
    if (whole != length)
    {
        uint64_t tail = 0;
        for (size_t i = length; i > whole; i--) tail = (tail << 8) | (uint8_t)key[i - 1];
        h = (h ^ tail) * m;
    }
    h ^= h >> 47; h *= m;
    return h ^ (h >> 47);
}
/* The keys cracked so far (id32 of the name; the melee one from HellForge's perk table), or "". */
static const char* ExoAttrName(uint32_t key)
{
    static const struct { uint32_t key; const char* name; } k[] = {
        {0xC36935A9u, "recoil_stance_multiplier"}, {0x2559B40Du, "melee damage"}, {0xAF8B7112u, "movement_noise"},
        {0x1F98D152u, "explosive_damage_resistance"}, {0x25A59469u, "impact_damage_resistance"}, {0x4DF29271u, "fire_damage_resistance"},
        {0x86A99BB9u, "limb_health"}, {0xCB814D05u, "survive_chance"}, {0x26C969A1u, "throw_range"}, {0x2875F44Au, "stim_capacity"},
        {0xF6FA9626u, "grenade_capacity"}, {0x432A7993u, "poi_range"}, {0x11A3C04Cu, "knock-down"}};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) if (k[i].key == key) return k[i].name;
    return "";
}

/* ---- is it a jump? (0.0.11) ------------------------------------------------------------------------------------------ */
/* The pack lifts by thrust: its vertical speed builds up over many updates (the third test: 9.5 m high at 10.7 m/s,
 * which fits the record's launch value as an acceleration, not as a speed). A blast or a hit throws the Helldiver in one
 * update. So the update in which the upward speed passes 5 m/s tells them apart by how much speed it added.
 * ExoJumpStep: the most the pack's own thrust adds in one update (its launch value x the time x 1.5, plus 0.5 m/s). */
static float ExoJumpStep(float dt, float launch)
{
    if (!(dt > 0.0f)) dt = 0.0f;
    if (dt > 0.25f) dt = 0.25f;
    return launch * dt * 1.5f + 0.5f;
}
/* 1: the pack's jump; 0: thrown by something else. `launch` and `takeoff` are our record's values (takeoff is the hop
 * the jump starts with, given at once: above 4 m/s it would look like a blow itself, so then every launch counts). */
static int ExoIsJump(float vzBefore, float vz, float dt, float launch, float takeoff, int detect)
{
    if (detect != 2 || !(launch > 0.0f) || takeoff > 4.0f) return 1;
    return vz - vzBefore <= ExoJumpStep(dt, launch);
}

/* 0.0.12, from the fourth test's log: the pack entity has an ability record of its own, and it turns to the id its jump
 * record names at +0x54 (2060 in this build) some 50 ms before the speed shows a launch. A blast never does that.
 * `before` 0 is the first reading after the pack is put on: no jump. */
static int ExoAbilityJump(uint32_t before, uint32_t now, uint32_t launch) { return launch != 0 && now == launch && before != launch && before != 0; }
/* 0.0.19: while the battery cannot pay for a jump the pack's own cooldown is kept running. The seconds it is held at:
 * the game shows 1 - seconds / span as the cooldown's progress, so the pack's own display fills as the battery nears
 * a jump's cost. Never under 0.3 s: the game counts it down between our updates. */
#define EXO_HOLD_SPAN 2.0f
static float ExoHoldTime(float charge, float cost, float span) { return cost > 0.0f ? ExoClamp(span * (1.0f - charge / cost), 0.3f, span) : 0.0f; }
/* 0.0.53 (the user: the HUD bar "goes red when jumping and refreshes only when the pack is full again instead of going up
 * and down with the charge of the backpack"): the worn pack's cooldown seconds *s and our recharge record's time *T, so
 * the game's bar (1 - s / T) shows the battery itself. Not ready (a jump held back, or the exo off): s never under 0.3
 * (the game counts it down between our updates), T grows past span to keep the fill. Ready: mode 1 s = 0 (a full bar;
 * returns 0: T is the record's own); mode 2, an experiment, s = -1 and T = -1 / (1 - charge): still ready (s <= 0), the
 * fill is the charge. 1: T is ours. */
static int ExoHudBar(float charge, int ready, int mode, float span, float* s, float* T)
{
    float c = ExoClamp(charge / 100.0f, 0.0f, 0.999f);
    if (!ready) { *T = fmaxf(span, 0.3f / (1.0f - c)); *s = *T * (1.0f - c); return 1; }
    if (mode >= 2 && c < 0.995f) { *s = -1.0f; *T = -1.0f / (1.0f - c); return 1; }
    *s = 0.0f; *T = span;
    return 0;
}
/* 0.0.53: the squat drawn on the bones (exo_squat_pose.h), its depth over time: 0..1 of squat_dip. kind 1 the jump's
 * wind-up: down in `down` s (0.6 of squat_windup, 0.08..0.25), held until the jump starts (`end` s after the start; < 0
 * not yet), then up in EXO_SP_RELEASE s; no jump within EXO_SP_TIMEOUT s: up all the same. kind 2 the landing: down in
 * 0.08 s to `landShare`, held to 35 % of `land` s, up by its end. */
#define EXO_SP_RELEASE 0.10f
#define EXO_SP_TIMEOUT 1.5f
static float ExoEase(float x) { x = ExoClamp(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static float ExoSquatDepth(int kind, float t, float end, float windup, float land, float landShare)
{
    if (!(t >= 0.0f)) return 0.0f;
    if (kind == 1)
    {
        float down = ExoClamp(windup * 0.6f, 0.08f, 0.25f);
        float from = end >= 0.0f ? end : EXO_SP_TIMEOUT;
        if (t < from) return ExoEase(t / down);
        float r = (t - from) / EXO_SP_RELEASE;
        return r >= 1.0f ? 0.0f : ExoEase(from / down) * (1.0f - ExoEase(r));
    }
    if (kind == 2)
    {
        float in = 0.08f, hold = land * 0.35f;
        if (land <= 0.0f || t >= land) return 0.0f;
        if (hold < in) hold = in;
        float k = t < in ? ExoEase(t / in) : t < hold ? 1.0f : 1.0f - ExoEase((t - hold) / (land - hold));
        return ExoClamp(landShare, 0.0f, 1.5f) * k;
    }
    return 0.0f;
}
/* Enough battery for a jump? */
static int ExoCanJump(const ExoState* st, const ExoSettings* s) { return !(s->jump_cost > 0.0f) || (!st->locked && st->charge >= s->jump_cost); }
/* 0.0.47 (the user: "pack is turned off, yet i can still jump"): may the pack jump at all? With jump_needs_on only while
 * the exo is switched on, and then only with enough battery. */
static int ExoJumpAllowed(const ExoState* st, const ExoSettings* s) { return (!s->jump_needs_on || st->on) && ExoCanJump(st, s); }
/* 0.0.47: a paid jump that never launched gets its cost back (never past 100%; a dead or burnt pack gets nothing). */
static void ExoRefund(ExoState* st, float amount)
{
    if (!(amount > 0.0f) || st->dead || st->burnt) return;
    st->charge += amount;
    if (st->charge > 100.0f) st->charge = 100.0f;
}

/* ---- sounds --------------------------------------------------------------------------------------------------------- */
#define EXO_LOW_AT 20.0f   /* under this % the bar turns amber and the pack beeps once */
/* 0.0.18: the jump, the landing, the leg's servo and the step each have several files; one is picked each time. */
#define EXO_JUMPS 2
#define EXO_LANDS 2
#define EXO_SERVOS 8
#define EXO_STEPS 6
enum { EXO_SOUND_ON, EXO_SOUND_OFF, EXO_SOUND_LOW, EXO_SOUND_EMPTY, EXO_SOUND_READY, EXO_SOUND_REFUSED, EXO_SOUND_JUMP,
       EXO_SOUND_LAND = EXO_SOUND_JUMP + EXO_JUMPS, EXO_SOUND_SERVO = EXO_SOUND_LAND + EXO_LANDS, EXO_SOUND_STEP = EXO_SOUND_SERVO + EXO_SERVOS,
       EXO_SOUND_WARN = EXO_SOUND_STEP + EXO_STEPS, EXO_SOUND_ALARM,
       EXO_SOUND_WINDUP, EXO_SOUND_SLAM, EXO_SOUND_CUSHION = EXO_SOUND_SLAM + EXO_LANDS,   /* 0.0.89 */
       EXO_SOUND_MELTDOWN, EXO_SOUND_COUNT };   /* 1.0.0: the burn-out. 1.0.2 (the user): the frames fold and unfold without a sound */
static const char* const kExoSoundNames[EXO_SOUND_COUNT] = {"on", "off", "low", "empty", "ready", "refused", "jump_1", "jump_2", "land_1", "land_2",
    "servo_1", "servo_2", "servo_3", "servo_4", "servo_5", "servo_6", "servo_7", "servo_8", "step_1", "step_2", "step_3", "step_4", "step_5", "step_6",
    "over_warn", "over_alarm", "windup", "slam_1", "slam_2", "cushion", "meltdown"};
/* 0.0.67 (the user: "a slow beep noise and some agitated beeps before it sets on fire"): the overload's warning beep due
 * now, or -1. `wait`: seconds to the next one (the mod keeps it). The first comes 0.5 s after the overload's own sound;
 * through the safe window a calm beep every 1.0 s, quickening to 0.6 s; degrading, an alarm burst (0.30 s long) every
 * 0.6 s closing to 0.32 s just before it burns. */
static int ExoOverBeep(const ExoState* st, const ExoSettings* s, float* wait, float dt)
{
    if (!st->over || s->beep_volume <= 0.0f) { *wait = 0.5f; return -1; }
    *wait -= dt;
    if (*wait > 0.0f) return -1;
    if (st->heat < s->over_safe)
    {
        *wait = 1.0f - 0.4f * ExoClamp(s->over_safe > 0.0f ? st->heat / s->over_safe : 1.0f, 0.0f, 1.0f);
        return EXO_SOUND_WARN;
    }
    *wait = 0.6f - 0.28f * ExoClamp(s->over_burn > 0.0f ? (st->heat - s->over_safe) / s->over_burn : 1.0f, 0.0f, 1.0f);
    return EXO_SOUND_ALARM;
}

/* The one sound for what happened (the most important wins), or -1.
 * `before`: the battery before this update; `jumped`: a jump was just paid for. */
static int ExoSoundFor(int what, const ExoState* st, float before, int jumped)
{
    if (what & EXO_BURNT) return EXO_SOUND_MELTDOWN;   /* 0.0.39: the empty sound; 1.0.0: its own */
    if (what & EXO_OVERLOAD) return EXO_SOUND_LOW;
    if (what & EXO_RAN_EMPTY) return EXO_SOUND_EMPTY;
    if (what & EXO_REFUSED) return EXO_SOUND_REFUSED;
    if (what & EXO_SWITCHED_ON) return EXO_SOUND_ON;
    if (what & EXO_SWITCHED_OFF) return EXO_SOUND_OFF;
    if (what & EXO_UNLOCKED) return EXO_SOUND_READY;
    if (jumped) return EXO_SOUND_JUMP;
    if (st->on && before >= EXO_LOW_AT && st->charge < EXO_LOW_AT) return EXO_SOUND_LOW;
    return -1;
}

/* Finds the samples of a 16-bit PCM WAV file. 1: `at` and `bytes` are its data chunk; 0: not such a file (it can
 * is not played). */
static int ExoWavData(const unsigned char* file, size_t size, size_t* at, size_t* bytes)
{
    if (size < 12 || memcmp(file, "RIFF", 4) != 0 || memcmp(file + 8, "WAVE", 4) != 0) return 0;
    int pcm16 = 0;
    for (size_t p = 12; p + 8 <= size;)
    {
        uint32_t n; memcpy(&n, file + p + 4, 4);
        if (n > size - p - 8) n = (uint32_t)(size - p - 8);   /* a cut-off file: what is there */
        if (memcmp(file + p, "fmt ", 4) == 0 && n >= 16)
        {
            uint16_t format, bits; memcpy(&format, file + p + 8, 2); memcpy(&bits, file + p + 22, 2);
            pcm16 = format == 1 && bits == 16;
        }
        else if (memcmp(file + p, "data", 4) == 0)
        {
            if (!pcm16) return 0;
            *at = p + 8; *bytes = n & ~(size_t)1;
            return 1;
        }
        p += 8 + (size_t)n + (n & 1);
    }
    return 0;
}
/* The same file's channels and sample rate. 0: not a 16-bit PCM WAV file. */
static int ExoWavFormat(const unsigned char* file, size_t size, int* channels, int* rate)
{
    if (size < 12 || memcmp(file, "RIFF", 4) != 0 || memcmp(file + 8, "WAVE", 4) != 0) return 0;
    for (size_t p = 12; p + 8 <= size;)
    {
        uint32_t n; memcpy(&n, file + p + 4, 4);
        if (n > size - p - 8) n = (uint32_t)(size - p - 8);
        if (memcmp(file + p, "fmt ", 4) == 0 && n >= 16)
        {
            uint16_t format, ch, bits; uint32_t hz;
            memcpy(&format, file + p + 8, 2); memcpy(&ch, file + p + 10, 2); memcpy(&hz, file + p + 12, 4); memcpy(&bits, file + p + 22, 2);
            if (format != 1 || bits != 16 || ch < 1 || ch > 8 || hz < 4000 || hz > 192000) return 0;
            *channels = ch; *rate = (int)hz;
            return 1;
        }
        p += 8 + (size_t)n + (n & 1);
    }
    return 0;
}

/* ---- the mixer (0.0.18) ------------------------------------------------------------------------------------------------ */
/* Windows' PlaySound plays one sound at a time; steps, servos, beeps and a jump overlap. So the mod mixes its own: up
 * to EXO_MIX_VOICES sounds at once into one mono 16-bit stream. A sound can start late (delay), be played a little
 * faster or slower (rate: higher and shorter, the way games vary a footstep) and be cut short with a fade (length). */
#define EXO_MIX_RATE 44100
#define EXO_MIX_VOICES 16
#define EXO_MIX_BLOCK 882   /* 20 ms */
typedef struct ExoPlay { int id; float gain, rate; int delay_ms, length_ms; } ExoPlay;   /* length_ms 0: the whole sound */
typedef struct ExoClip { const unsigned char* data; uint32_t frames; int stride; float rate; } ExoClip;   /* 16-bit samples, `stride` bytes a frame (the first channel is played); rate: the file's sample rate / the mixer's */
typedef struct ExoVoice { int clip; double at; float step, gain; int wait, left, fade; } ExoVoice;       /* clip < 0: free */

/* Starts `p` on a free voice: its number, or -1 (no such sound, nothing to hear, or all voices busy). */
static int ExoVoiceStart(ExoVoice* voices, int count, const ExoClip* clips, int nclips, const ExoPlay* p)
{
    if (p->id < 0 || p->id >= nclips || !clips[p->id].data || clips[p->id].frames < 2 || !(p->gain > 0.0f) || !(clips[p->id].rate > 0.0f)) return -1;
    for (int i = 0; i < count; i++)
    {
        ExoVoice* v = &voices[i];
        if (v->clip >= 0) continue;
        v->clip = p->id; v->at = 0.0; v->gain = p->gain < 4.0f ? p->gain : 4.0f;
        v->step = clips[p->id].rate * ExoClamp(p->rate == p->rate ? p->rate : 1.0f, 0.5f, 2.0f);
        v->wait = p->delay_ms > 0 ? (int)((int64_t)(p->delay_ms < 5000 ? p->delay_ms : 5000) * EXO_MIX_RATE / 1000) : 0;
        v->left = p->length_ms > 0 ? (int)((int64_t)(p->length_ms < 60000 ? p->length_ms : 60000) * EXO_MIX_RATE / 1000) : -1;
        v->fade = v->left > 0 ? v->left * 3 / 10 + 1 : 0;
        return i;
    }
    return -1;
}
/* Up to 0.7 of full scale untouched; above that pressed in gently, so several loud sounds together never crackle. */
static float ExoSoftClip(float x)
{
    float a = fabsf(x);
    if (!(a > 0.7f)) return x == x ? x : 0.0f;
    a = 0.7f + 0.3f * tanhf((a - 0.7f) / 0.3f);
    return x < 0.0f ? -a : a;
}
/* The next `frames` samples (at most EXO_MIX_BLOCK) of every voice into `out`. Returns how many voices go on. */
static int ExoMix(ExoVoice* voices, int count, const ExoClip* clips, int16_t* out, int frames, float master)
{
    float sum[EXO_MIX_BLOCK];
    int active = 0;
    if (frames > EXO_MIX_BLOCK) frames = EXO_MIX_BLOCK;
    if (frames <= 0) return 0;
    memset(sum, 0, sizeof(float) * (size_t)frames);
    for (int n = 0; n < count; n++)
    {
        ExoVoice* v = &voices[n];
        if (v->clip < 0) continue;
        const ExoClip* c = &clips[v->clip];
        for (int i = 0; i < frames; i++)
        {
            if (v->wait > 0) { v->wait--; continue; }
            if (v->left == 0 || !(v->at + 1.0 < (double)c->frames)) { v->clip = -1; break; }
            uint32_t k = (uint32_t)v->at;
            float f = (float)(v->at - (double)k), g = v->gain;
            int16_t a, b;
            memcpy(&a, c->data + (size_t)k * (size_t)c->stride, 2); memcpy(&b, c->data + ((size_t)k + 1) * (size_t)c->stride, 2);
            if (v->left > 0) { if (v->left < v->fade) g *= (float)v->left / (float)v->fade; v->left--; }
            sum[i] += ((float)a + ((float)b - (float)a) * f) * g;
            v->at += (double)v->step;
        }
        active += v->clip >= 0;
    }
    master = ExoClamp(master, 0.0f, 1.0f) / 32768.0f;
    for (int i = 0; i < frames; i++) out[i] = (int16_t)(ExoSoftClip(sum[i] * master) * 32767.0f);
    return active;
}

/* ---- the exoskeleton is heard (0.0.18) --------------------------------------------------------------------------------- */
/* The mod knows the ground speed, not the animation: a step is counted from the distance covered, the way a stride gets
 * longer and quicker with speed. So the sounds follow how fast you move, not the moment a boot touches the ground: that
 * is why the leg's servo leads and the step itself is soft (the game's own footsteps are still there). */
#define EXO_STEP_MIN 1.2f   /* m/s: slower than this is shuffling, no steps */
#define EXO_RUN_AT 4.0f     /* m/s: from here the steps are running steps */
typedef struct ExoSteps { float phase; int lastServo, lastStep, lastJump, lastLand; uint32_t rng; int strides; } ExoSteps;
#define EXO_STEPS_START {0.6f, -1, -1, -1, -1, 0x2545F491u}

static uint32_t ExoRandom(uint32_t* state) { uint32_t x = *state ? *state : 0x9E3779B9u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *state = x; }
static float ExoRandomIn(uint32_t* state, float lo, float hi) { return lo + (hi - lo) * (float)(ExoRandom(state) >> 8) / 16777216.0f; }
/* One of `count` variations, never the one before (`last`: -1 at first). */
static int ExoVary(uint32_t* state, int count, int* last)
{
    int pick = (int)(ExoRandom(state) % (uint32_t)count);
    if (count > 1 && pick == *last) pick = (pick + 1 + (int)(ExoRandom(state) % (uint32_t)(count - 1))) % count;
    return *last = pick;
}
/* Steps a second at a ground speed: 1.9 strolling, 2.9 at a jog of 5 m/s, 3.7 at a boosted sprint of 8. */
static float ExoCadence(float speed, float rate) { return ExoClamp(1.5f + 0.27f * speed, 1.6f, 3.8f) * ExoClamp(rate, 0.5f, 2.0f); }
/* One update. 0: no step now; 1: a walking step; 2: a running step. */
static int ExoStepTick(ExoSteps* s, float speed, float dt, int ground, float rate)
{
    if (!ground || !(speed >= EXO_STEP_MIN) || !(dt > 0.0f)) { s->phase = 0.6f; return 0; }   /* the first step comes soon after setting off */
    s->phase += ExoCadence(speed, rate) * (dt < 0.25f ? dt : 0.25f);
    if (s->phase < 1.0f) return 0;
    s->phase -= 1.0f;
    if (s->phase >= 1.0f) s->phase = 0.0f;   /* a long frame is one step, not a burst */
    return speed >= EXO_RUN_AT ? 2 : 1;
}
/* What one step sounds like: the leg's servo now, the joint settling after it, the foot coming down between them (the
 * layers and levels of sketches I and K, the user's pick). `volume`, `servo`: the settings. Returns how many. */
/* 0.0.24, density: 3 as made (a servo, a second one settling, the step); 2 one servo, cut short, and the step; 1 the
 * step every stride and the servo only every second one. */
static int ExoStepPlays(ExoSteps* s, int kind, float volume, float servo, int density, ExoPlay out[3])
{
    int run = kind == 2, n = 0, stride = s->strides++;
    float r = ExoRandomIn(&s->rng, 0.95f, 1.05f);
    if (servo > 0.0f && (density >= 2 || !(stride & 1)))
    {
        float g = volume * servo * ExoRandomIn(&s->rng, 0.9f, 1.1f);
        out[n++] = (ExoPlay){EXO_SOUND_SERVO + ExoVary(&s->rng, EXO_SERVOS, &s->lastServo), g * (run ? 0.69f : 0.60f), r * (run ? 1.08f : 1.0f), 0,
            density >= 3 ? (run ? 235 : 0) : run ? 170 : 260};
        if (density >= 3) out[n++] = (ExoPlay){EXO_SOUND_SERVO + ExoVary(&s->rng, EXO_SERVOS, &s->lastServo), g * (run ? 0.24f : 0.30f), r * (run ? 1.20f : 1.12f), run ? 150 : 230, run ? 145 : 250};
    }
    out[n++] = (ExoPlay){EXO_SOUND_STEP + ExoVary(&s->rng, EXO_STEPS, &s->lastStep), volume * (run ? 0.62f : 0.52f), r * (run ? 1.06f : 1.0f), run ? 110 : 170, 0};
    return n;
}
static ExoPlay ExoJumpPlay(ExoSteps* s) { return (ExoPlay){EXO_SOUND_JUMP + ExoVary(&s->rng, EXO_JUMPS, &s->lastJump), 1.0f, ExoRandomIn(&s->rng, 0.96f, 1.04f), 0, 0}; }
/* A fall that just stopped: the vertical speed one update ago and now, and the fastest fall of this time in the air. */
/* 0.0.27, the slam. A hit on the Helldiver that the mod takes away: 2 our own shockwave (an explosion no bigger than
 * our row deals, just after we set it off), 1 the landing's own (the game's kinds 5 impact and 7 flat, while the guard
 * of the pack's own jump is up), 0 neither: bullets, fire, a bigger blast and everything outside those moments hurt. */
/* 0.0.37 (the user, of the one blast at the feet: "flinch and hitmark on my helldiver, no damage to me": a cancelled hit
 * still flinches): the shockwave as n blasts (3 or more; under 3: one, at the middle) in a ring round the Helldiver.
 * Each reaches `blast` metres and sits `dist` out, `clear` more than its reach: none touches the middle. With slam_radius
 * 6 and six blasts (3 m each, 3.8 m out) every place from about 1 m to 5.6 m out is in one or two of them. */
static void ExoSlamRingPoint(const float c[3], int n, float dist, int i, float out[3])
{
    out[0] = c[0]; out[1] = c[1]; out[2] = c[2];
    if (n < 3) return;
    float a = 6.2831853f * (float)i / (float)n;
    out[0] += dist * cosf(a); out[1] += dist * sinf(a);
}
/* 0.0.38: a ring's shots go off on the ground, not at the Helldiver's height (on a slope the downhill blasts sat in the
 * air, the uphill ones in the ground): each is fired straight down from DROP_FROM over the feet, fast, and goes off
 * where it meets the ground or an enemy (or at the end of its life, 3.5 m under the feet: over a drop). */
#define EXO_SLAM_DROP_FROM 2.5f
#define EXO_SLAM_DROP_SPEED 40.0f
#define EXO_SLAM_DROP_LIFE 0.15f
static void ExoSlamRingShape(float radius, int n, float clear, float* blast, float* dist)
{
    if (n < 3) { *blast = radius; *dist = 0.0f; return; }
    *blast = radius * 0.5f; *dist = *blast + clear;
}
/* A ring blast's damage: the blasts overlap (a place is in one to three), so each deals 2.5/n of the one blast's. */
static int32_t ExoSlamRingDamage(int32_t total, int n) { return n < 3 ? total : (int32_t)((float)total * 2.5f / (float)n); }
/* 0.0.79 (the user, 11-25: "fall damage reduction doesnt happen when the suit is turned on"; 0.0.76's log: a plain 5 m drop
 * off a ledge, the pack worn, two 25-point impact hits left on): an impact hit (kind 5) on you while you fall, or up to
 * 0.4 s after you land, is taken away: fall_guard 2 = whenever the pack is worn, 1 = only with the exoskeleton ON, 0 = off
 * (then only the pack's own jumps' landings, with slam on). Any fall, not only the pack's own jumps. */
/* 0.0.80 (the user, 0.0.79: "landing squat is back"): the game's own animation event on your Helldiver (game+0x831CD0), as
 * it should go: land_medium 47F619C5 (L8 st313 from every state, the heavy 1.65 s crouch) becomes land_light FE265687 (L8
 * st312, a 0.63 s dip, taken from hover 246 and fall 237/238/239, where a pack flight is) while worn, in the air or under
 * 0.5 s after the landing; never while the mod's own crouch call runs (ours). Anything else goes through unchanged. */
/* 0.0.81: the avatar state machine resource (4D1C334D294DFA97) as loaded: +0 0x16, +8 0x50 (the layer table); at +0x50 the
 * layer count, then each layer's offset from +0x50; a layer: magic, default state, state count, then each state's offset from
 * the layer; a state at +0x28: pair count, pair offset (event, transition index: 8 bytes each), transition count, transition
 * offset (target, blend seconds as a float, two words: 16 bytes each), offsets from the state. Finds every transition of
 * `layer` that `event` takes to `target` and writes the offsets (from the start) of their blend floats. Returns how many
 * there are (more than max are counted, not written), or -1 when the bytes do not read as that layout. */
static uint32_t ExoSmU32(const uint8_t* b, size_t o) { uint32_t v; memcpy(&v, b + o, 4); return v; }
static int ExoSmBlends(const uint8_t* b, size_t n, uint32_t layer, uint32_t event, uint32_t target, uint32_t* out, int max)
{
    if (!b || n < 0x60 || ExoSmU32(b, 0) != 0x16u || ExoSmU32(b, 8) != 0x50u) return -1;
    uint32_t lc = ExoSmU32(b, 0x50);
    if (lc == 0 || lc > 64 || layer >= lc || 0x54u + 4u * lc > n) return -1;
    size_t L = 0x50u + (size_t)ExoSmU32(b, 0x54u + 4u * layer);
    if (L + 12u > n) return -1;
    uint32_t ns = ExoSmU32(b, L + 8u);
    if (ns == 0 || ns > 4096u || L + 12u + 4u * (size_t)ns > n) return -1;
    int found = 0;
    for (uint32_t k = 0; k < ns; k++)
    {
        size_t s = L + (size_t)ExoSmU32(b, L + 12u + 4u * k);
        if (s + 0x38u > n) return -1;
        uint32_t c1 = ExoSmU32(b, s + 0x28u), o1 = ExoSmU32(b, s + 0x2Cu), c2 = ExoSmU32(b, s + 0x30u), o2 = ExoSmU32(b, s + 0x34u);
        if (c1 > 4096u || c2 > 4096u || s + o1 + 8u * (size_t)c1 > n || s + o2 + 16u * (size_t)c2 > n) return -1;
        for (uint32_t i = 0; i < c1; i++)
        {
            uint32_t e = ExoSmU32(b, s + o1 + 8u * i), t = ExoSmU32(b, s + o1 + 8u * i + 4u);
            if (e != event || t >= c2) continue;
            size_t tr = s + o2 + 16u * (size_t)t;
            if (ExoSmU32(b, tr) != target) continue;
            if (found < max) out[found] = (uint32_t)(tr + 4u);
            found++;
        }
    }
    return found;
}
/* 0.0.83: every transition of `layer` (any state, any event, selectors' picks included: they index the same list) whose
 * target is one of `from`: writes the offsets of their target words and what they hold. Count as ExoSmBlends; -1 = not
 * that layout. Layer 8: land_heavy 68896BAB (a selector per state, its picks st309 / st310: a 2.08 s landing, hips 1.06 ->
 * 0.35 m) and land_medium (st313, hips 0.94 -> 0.61) are pointed at land_light's st312 (hips 0.88 -> 0.77, 0.79 s). */
static int ExoSmTargets(const uint8_t* b, size_t n, uint32_t layer, const uint32_t* from, int nfrom, uint32_t* out, uint32_t* was, int max)
{
    if (!b || n < 0x60 || ExoSmU32(b, 0) != 0x16u || ExoSmU32(b, 8) != 0x50u) return -1;
    uint32_t lc = ExoSmU32(b, 0x50);
    if (lc == 0 || lc > 64 || layer >= lc || 0x54u + 4u * lc > n) return -1;
    size_t L = 0x50u + (size_t)ExoSmU32(b, 0x54u + 4u * layer);
    if (L + 12u > n) return -1;
    uint32_t ns = ExoSmU32(b, L + 8u);
    if (ns == 0 || ns > 4096u || L + 12u + 4u * (size_t)ns > n) return -1;
    int found = 0;
    for (uint32_t k = 0; k < ns; k++)
    {
        size_t s = L + (size_t)ExoSmU32(b, L + 12u + 4u * k);
        if (s + 0x38u > n) return -1;
        uint32_t c2 = ExoSmU32(b, s + 0x30u), o2 = ExoSmU32(b, s + 0x34u);
        if (c2 > 4096u || s + o2 + 16u * (size_t)c2 > n) return -1;
        for (uint32_t t = 0; t < c2; t++)
        {
            size_t tr = s + o2 + 16u * (size_t)t; uint32_t to = ExoSmU32(b, tr);
            int hit = 0;
            for (int f = 0; f < nfrom; f++) hit |= to == from[f];
            if (!hit) continue;
            if (found < max) { out[found] = (uint32_t)tr; if (was) was[found] = to; }
            found++;
        }
    }
    return found;
}
static uint32_t ExoLandSoft(int land_soft, int worn, int air, double sinceLand, int ours, uint32_t name)
{
    if (name != 0x47F619C5u || !land_soft || !worn || ours) return name;
    if (!air && !(sinceLand >= 0.0 && sinceLand < 0.5)) return name;
    return 0xFE265687u;
}
/* 0.0.87: the user: "enemy slow down and environmental effects" while the exo is active, "i dont want that at all". The game's
 * slows are statuses (StatusEffectSettings rows by name, read 11-20): pure slows 8 Slowed, 15 Sand, 16 Mud, 17 Snow, 22 BushSmall,
 * 23 BushLarge, 53 Sandstorm, 54 Blizzard, 67 FlamerSlowed; slows with a damage tick 10 Acid Splash, 19 Thornbush, 21 Barbwire.
 * ctx: 0 pack off, 1 worn, 2 exoskeleton on. 1 = refuse this status on you. */
static int ExoSlowStatus(uint32_t status)
{
    switch (status) { case 8: case 15: case 16: case 17: case 22: case 23: case 53: case 54: case 67: return 1; case 10: case 19: case 21: return 2; default: return 0; }
}
static int ExoSlowBlocked(int guard, int when, int ctx, uint32_t status)
{
    int k = ExoSlowStatus(status);
    if (!k || guard <= 0 || k > guard || ctx <= 0 || (when != 2 && ctx < 2)) return 0;
    return 1;
}
static int ExoFallCancels(int fall_guard, int worn, int on, int air, double sinceLand, uint32_t kind)
{
    if (kind != 5u || !worn || fall_guard <= 0 || (fall_guard == 1 && !on)) return 0;
    return air || (sinceLand >= 0.0 && sinceLand < 0.4);
}
static int ExoSlamCancels(int guard, int shock, uint32_t kind, int32_t amount, int32_t ours)
{
    if (shock && kind == 4u && amount <= ours) return 2;
    if (guard && (kind == 5u || kind == 7u)) return 1;
    return 0;
}
/* Where the shockwave goes: 1 where the game says the Helldiver is, 2 where the flight took it (the takeoff point plus
 * the speed added up), 0 nowhere. The game's place wins unless the two are more than 4 m apart: the position record
 * did not follow a jump in 0.0.2, and a shockwave 20 m behind you is worse than one a metre off. */
static int ExoSlamPlace(int haveRead, const float read[3], int haveFlown, const float flown[3])
{
    if (!haveRead) return haveFlown ? 2 : 0;
    if (!haveFlown) return 1;
    float x = read[0] - flown[0], y = read[1] - flown[1], z = read[2] - flown[2];
    return x * x + y * y + z * z <= 16.0f ? 1 : 2;
}
/* 0.0.28, the squat: the Helldiver bends the knees before the pack's own jump and lands into the same crouch. One
 * machine for both. The game is asked (its own crouch and stand-up) and what it then shows decides the next step. */
enum { EXO_SQ_IDLE = 0, EXO_SQ_GOING, EXO_SQ_DOWN, EXO_SQ_UP, EXO_SQ_RISE };   /* RISE (0.0.36): standing up, the jump still held */
enum { EXO_SQ_WINDUP = 1, EXO_SQ_LANDING = 2 };
enum { EXO_SQ_CROUCH = 1, EXO_SQ_STAND = 2, EXO_SQ_JUMP = 4, EXO_SQ_WENT_DOWN = 8, EXO_SQ_REFUSED = 16, EXO_SQ_BROKEN = 32, EXO_SQ_STUCK = 64, EXO_SQ_DONE = 128, EXO_SQ_RISING = 256 };
#define EXO_SQ_TRY_WINDUP 0.12    /* seconds the game gets to take the crouch before a jump: after that the jump goes without */
#define EXO_SQ_TRY_LANDING 1.0    /* ... after a landing (0.0.28 gave 0.6 s: the game refused 4 landings of 5; 0.0.29 1 s) */
#define EXO_SQ_TRY_UP 2.0         /* seconds of asking to stand up before the mod lets go */
typedef struct { int state, why, ours; double at; float hold, lead; } ExoSquat;   /* lead (0.0.36): the stand-up's head start before a jump */
/* A squat begins. 0: not begun, the Helldiver crouches by the player's own doing and is left alone. */
static int ExoSquatBegin(ExoSquat* q, int why, double now, float hold, int crouching)
{
    if (!crouching) q->ours = 0;
    else if (!q->ours) return 0;
    q->state = crouching ? EXO_SQ_DOWN : EXO_SQ_GOING; q->why = why; q->at = now; q->hold = hold;
    return 1;
}
static void ExoSquatAbort(ExoSquat* q) { q->state = EXO_SQ_IDLE; q->ours = 0; }
/* One update; `crouching` is what the game shows. Returns what to do (CROUCH, STAND: ask the game; JUMP: the jump that
 * was held back starts now) and what happened (the rest). */
static int ExoSquatStep(ExoSquat* q, double now, int crouching)
{
    int jump = q->why == EXO_SQ_WINDUP ? EXO_SQ_JUMP : 0;
    switch (q->state)
    {
    case EXO_SQ_GOING:
        if (crouching) { q->state = EXO_SQ_DOWN; q->at = now; q->ours = 1; return EXO_SQ_WENT_DOWN; }
        if (now - q->at > (q->why == EXO_SQ_WINDUP ? EXO_SQ_TRY_WINDUP : EXO_SQ_TRY_LANDING)) { q->state = EXO_SQ_IDLE; return EXO_SQ_REFUSED | jump; }
        return EXO_SQ_CROUCH;
    case EXO_SQ_DOWN:
        if (!crouching) { q->state = EXO_SQ_IDLE; q->ours = 0; return EXO_SQ_BROKEN | jump; }
        {   /* 0.0.36 (the user: "the helldiver seems to squat in midair after it launched him"): before a jump the stand-up
             * begins `lead` seconds early, so the Helldiver straightens on the ground and the jump comes at the hold's end */
            double lead = jump && q->lead > 0.0f ? (q->lead < q->hold ? (double)q->lead : (double)q->hold) : 0.0;
            if (now - q->at < (double)q->hold - lead) return 0;
            if (lead > 0.0) { q->state = EXO_SQ_RISE; q->at += (double)q->hold - lead; q->hold = (float)lead; return EXO_SQ_STAND | EXO_SQ_RISING; }
        }
        q->state = EXO_SQ_UP; q->at = now;
        return EXO_SQ_STAND | jump;
    case EXO_SQ_RISE:
        if (now - q->at < (double)q->hold) return crouching ? EXO_SQ_STAND : 0;
        if (crouching) { q->state = EXO_SQ_UP; q->at = now; return EXO_SQ_JUMP | EXO_SQ_STAND; }
        q->state = EXO_SQ_IDLE; q->ours = 0;
        return EXO_SQ_JUMP | EXO_SQ_DONE;
    case EXO_SQ_UP:
        if (!crouching) { q->state = EXO_SQ_IDLE; q->ours = 0; return EXO_SQ_DONE; }
        if (now - q->at > EXO_SQ_TRY_UP) { q->state = EXO_SQ_IDLE; return EXO_SQ_STUCK; }   /* still ours: the next landing takes it over */
        return EXO_SQ_STAND;
    default: return 0;
    }
}
/* 0.0.29: the pack's own flight kept to its shape (the first play of 0.0.27/0.0.28: flights of 30 to 93 m over the
 * ground, landings from 9.6 to 12.9 m/s). Sideways speed above `drift` is taken away (a share each update, so it
 * fades rather than stops), and a fall faster than `fall` is held at `fall`: every landing comes in at the same speed.
 * 0 switches either off. 1: out holds the push to make (each part at most 25 m/s, as add_velocity takes). */
static int ExoFlightTrim(const float v[3], float drift, float fall, float dt, float out[3])
{
    out[0] = out[1] = out[2] = 0.0f;
    float h = sqrtf(v[0] * v[0] + v[1] * v[1]);
    if (drift > 0.0f && h > drift + 0.05f)
    {
        float cut = (h - drift) * ExoClamp(8.0f * dt, 0.0f, 1.0f);
        if (cut > 25.0f) cut = 25.0f;
        out[0] = -v[0] / h * cut; out[1] = -v[1] / h * cut;
    }
    if (fall > 0.0f && v[2] < -fall - 0.05f) out[2] = ExoClamp(-fall - v[2], 0.0f, 25.0f);
    return out[0] != 0.0f || out[1] != 0.0f || out[2] != 0.0f;
}
/* 0.0.30: the run carried into the pack's own jump (the user: "sprinting is too vertical, it should be more horizontal
 * since ill have forward momentum"). `carry` is the ground speed when the jump was asked for (before the squat's crouch
 * slows the Helldiver), `share` how much of it the flight keeps (jump_carry). 1: out holds the push that brings the
 * speed along that heading up to it (nothing for less than 0.3 m/s missing; each part at most 25). */
static float ExoCarrySpeed(const float carry[2], float share) { return sqrtf(carry[0] * carry[0] + carry[1] * carry[1]) * share; }
static int ExoCarry(const float v[3], const float carry[2], float share, float out[3])
{
    out[0] = out[1] = out[2] = 0.0f;
    float c = sqrtf(carry[0] * carry[0] + carry[1] * carry[1]), want = c * share;
    if (c < 0.5f || want < 0.5f) return 0;
    float dx = carry[0] / c, dy = carry[1] / c, along = v[0] * dx + v[1] * dy, miss = want - along;
    if (miss < 0.3f) return 0;
    if (miss > 25.0f) miss = 25.0f;
    out[0] = dx * miss; out[1] = dy * miss;
    return 1;
}
/* The limit on sideways speed in the flight: jump_drift, or the run carried into it if that is more (0: no limit). */
static float ExoDriftLimit(float drift, float carried) { return drift <= 0.0f ? 0.0f : carried > drift ? carried : drift; }
/* 0.0.30: the slam's damage row follows its look: the blast's own row, copied with our numbers (the first play of 0.0.29:
 * the copy of 335 "StunMassive" stunned the Helldiver and threw him over). 335 -> 428, 342 -> 358, anything else -> 357
 * (the G-12 HE grenade's: explosion 175). */
static uint32_t ExoSlamDamageBase(int look) { return look == 335 ? 428u : look == 342 ? 358u : 357u; }
static int ExoLanding(float before, float now, float down) { return down < -3.0f && before < -1.0f && now > -1.0f; }
/* A harder landing is louder: full from 12 m/s. */
/* 0.0.89: a landing at slam speed or faster, after the pack's own jump: the heavy slam files instead (full from 14 m/s). */
static ExoPlay ExoSlamPlay(ExoSteps* s, float down, float volume)
{
    return (ExoPlay){EXO_SOUND_SLAM + ExoVary(&s->rng, EXO_LANDS, &s->lastLand), volume * ExoClamp(-down / 14.0f, 0.7f, 1.0f), ExoRandomIn(&s->rng, 0.96f, 1.04f), 0, 0};
}
static ExoPlay ExoLandPlay(ExoSteps* s, float down, float volume)
{
    return (ExoPlay){EXO_SOUND_LAND + ExoVary(&s->rng, EXO_LANDS, &s->lastLand), volume * ExoClamp(-down / 12.0f, 0.45f, 1.0f), ExoRandomIn(&s->rng, 0.96f, 1.04f), 0, 0};
}

/* ---- stratagem codes ------------------------------------------------------------------------------------------------ */
/* 1: the codes collide (equal, or one is the start of the other). */
static int ExoClash(const char* a, const char* b)
{
    size_t na = strlen(a), nb = strlen(b), n = na < nb ? na : nb;
    return n > 0 && strncmp(a, b, n) == 0;
}
/* The game's directions (1 up, 2 right, 3 down, 4 left) as letters; 0 when one is not a direction. */
static int ExoCodeText(const unsigned* dirs, unsigned count, char* out, size_t outSize)
{
    static const char kLetters[] = "?URDL";
    if (count == 0 || count + 1 > outSize) return 0;
    for (unsigned i = 0; i < count; i++) { if (dirs[i] < 1 || dirs[i] > 4) return 0; out[i] = kLetters[dirs[i]]; }
    out[count] = 0;
    return 1;
}

#endif
