/* hd2_volume.h: how loud the player set the game, for sounds a mod plays itself through Windows (waveOut).
 * Those never pass the game's mixer, so its sliders do not reach them. This reads the sliders, live.
 * game.dll 25480438: Game = [game.dll+3326340]; +AC3DC master (audio_volume), +AC3E8 effects (sfx_volume), floats 0..1.
 * The stored value already has the game's curve in it (menu 14F1DD0: slider squared, then stored) and the mixer uses it as a plain
 * factor (RTPC sfx_bus_level / master_bus_level: straight line, 0..100), so master x effects is the gain the game's own shots get.
 * Usage: in the mixer thread, for every block: MY_VOLUME * Hd2Volume(). It finds and checks the game by itself, reads only.
 * Anything unexpected (other build, unreadable, not 0..1): 1.0, the mod sounds as it did before. */
#ifndef HD2_VOLUME_H
#define HD2_VOLUME_H
#include <windows.h>
#include <stdint.h>
#include <string.h>
#define HD2_VOL_GAME   0x3326340u
#define HD2_VOL_MASTER 0xAC3DCu
#define HD2_VOL_SFX    0xAC3E8u
#define HD2_VOL_PIN_M  0xAB13BAu    /* movss xmm1,[rsi+AC3DC]: the game's start-up hands master to the mixer */
#define HD2_VOL_PIN_S  0xAB141Au    /* movss xmm1,[rsi+AC3E8]: and the effects */
#ifndef HD2_VOL_MODULE
#define HD2_VOL_MODULE() ((uintptr_t)GetModuleHandleA("game.dll"))      /* the tests put their own in */
#endif
static uintptr_t g_hd2VolDll; static int g_hd2VolState;     /* 0 not looked yet, 1 known build, -1 another one. One thread only: the mixer's */
static int Hd2VolRead(uintptr_t at, void* to, size_t n)
{
    SIZE_T got = 0;
    return at >= 0x10000 && ReadProcessMemory(GetCurrentProcess(), (const void*)at, to, n, &got) && got == n;
}
/* 1: this is the build we know, the sliders count from now on */
static int Hd2VolumePin(uintptr_t gameDll)
{
    static const uint8_t m[8] = {0xF3, 0x0F, 0x10, 0x8E, 0xDC, 0xC3, 0x0A, 0x00}, s[8] = {0xF3, 0x0F, 0x10, 0x8E, 0xE8, 0xC3, 0x0A, 0x00};
    uint8_t a[8], b[8];
    if (!gameDll || !Hd2VolRead(gameDll + HD2_VOL_PIN_M, a, 8) || !Hd2VolRead(gameDll + HD2_VOL_PIN_S, b, 8) || memcmp(a, m, 8) || memcmp(b, s, 8)) return 0;
    g_hd2VolDll = gameDll; return 1;
}
static float Hd2Volume(void)
{
    uint64_t game = 0; float v[4];     /* master, voice, music, effects */
    if (g_hd2VolState == 0) { uintptr_t dll = HD2_VOL_MODULE(); if (dll) g_hd2VolState = Hd2VolumePin(dll) ? 1 : -1; }
    if (g_hd2VolState != 1 || !Hd2VolRead(g_hd2VolDll + HD2_VOL_GAME, &game, 8) || !Hd2VolRead((uintptr_t)game + HD2_VOL_MASTER, v, sizeof v)) return 1.0f;
    if (!(v[0] >= 0.0f && v[0] <= 1.0f && v[3] >= 0.0f && v[3] <= 1.0f)) return 1.0f;      /* NaN fails too */
    return v[0] * v[3];
}
#endif
