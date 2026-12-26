/* hy_sound.h (0.6.3): the Hydra's lock-on sounds: the FAF-14 Spear's own, remastered (sounds\lock_*.wav, made by
 * port\smart-rocket-launcher-model\sound\make_lock_remaster.py). Played through Windows, not the game's sound engine: only
 * this machine hears them, the game's sliders count (hd2_volume.h), on top of HY_SOUND_VOLUME. The mixer is the Impaler's
 * (imp_sound.h), with a loop added: the game thread only puts a hit in a queue and says which loop should run (none, scan,
 * hold); a worker thread mixes 20 ms at a time. The loop stops by itself when the game thread has not said so again for
 * HY_SND_STALE_MS (a loading screen, a hang), so it can never drone on. */
#pragma once
#include <mmsystem.h>
#include "hd2_volume.h"      /* the game's own volume sliders */
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

static const char* const kHySounds[HY_SND_COUNT] = {"lock_step1", "lock_step2", "lock_step3", "lock_step4", "lock_full", "lock_lost", "lock_scan", "lock_hold"};
#define HY_MIX_RATE 44100
#define HY_MIX_VOICES 6
#define HY_MIX_BLOCK 882           /* 20 ms */
#define HY_MIX_BUFFERS 3
#define HY_SND_QUEUE 16
#define HY_SND_STALE_MS 300u
#define HY_LOOP_IN (1.0f / (0.04f * HY_MIX_RATE))      /* a loop's gain a sample: in over 40 ms, out over 90 ms */
#define HY_LOOP_OUT (1.0f / (0.09f * HY_MIX_RATE))
typedef struct HyClip { const unsigned char* data; uint32_t frames; int stride; float rate; } HyClip;
typedef struct HyVoice { int clip; double at; } HyVoice;                    /* clip < 0: free */
typedef struct HyLooper { double at; float gain; } HyLooper;
typedef struct HyMixer { HyVoice v[HY_MIX_VOICES]; HyLooper loop[2]; } HyMixer;      /* loop 0: scan, 1: hold */
static HyClip g_sndClips[HY_SND_COUNT];
static HANDLE g_sndWake;
static int g_sndQueue[HY_SND_QUEUE];
static volatile LONG g_sndHead, g_sndTail, g_sndLoop, g_sndResult, g_sndRefused, g_sndDropped;
static volatile LONG64 g_sndBeat;               /* when the game thread last said which loop should run */
static wchar_t g_sndFolder[1024];
static int g_sndFailed;

/* the samples (`at`, `bytes`), channels and rate of a 16-bit PCM WAV file; 0: not such a file */
static int HyWav(const unsigned char* f, size_t size, size_t* at, size_t* bytes, int* channels, int* rate)
{
    if (size < 12 || memcmp(f, "RIFF", 4) != 0 || memcmp(f + 8, "WAVE", 4) != 0) return 0;
    int ok = 0;
    for (size_t p = 12; p + 8 <= size;)
    {
        uint32_t n; memcpy(&n, f + p + 4, 4);
        if (n > size - p - 8) n = (uint32_t)(size - p - 8);
        if (memcmp(f + p, "fmt ", 4) == 0 && n >= 16)
        {
            uint16_t format, ch, bits; uint32_t hz;
            memcpy(&format, f + p + 8, 2); memcpy(&ch, f + p + 10, 2); memcpy(&hz, f + p + 12, 4); memcpy(&bits, f + p + 22, 2);
            ok = format == 1 && bits == 16 && ch >= 1 && ch <= 8 && hz >= 4000 && hz <= 192000;
            *channels = ch; *rate = (int)hz;
        }
        else if (memcmp(f + p, "data", 4) == 0) { if (!ok) return 0; *at = p + 8; *bytes = n & ~(size_t)1; return 1; }
        p += 8 + (size_t)n + (n & 1);
    }
    return 0;
}
static void HyWavLoad(HyClip* c, const char* name)
{
    wchar_t path[1200], wide[64];
    if (MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 64) <= 0) return;
    _snwprintf(path, 1200, L"%ls\\sounds\\%ls.wav", g_sndFolder, wide); path[1199] = 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(file, NULL), got = 0;
    unsigned char* data = size >= 44 && size <= 8u * 1024u * 1024u ? malloc(size) : NULL;
    size_t at = 0, bytes = 0; int channels = 0, rate = 0;
    if (data && ReadFile(file, data, size, &got, NULL) && got == size && HyWav(data, size, &at, &bytes, &channels, &rate))
    {   /* kept for the session: the mixer plays straight from it (the first channel) */
        c->stride = 2 * channels; c->frames = (uint32_t)(bytes / (size_t)c->stride); c->rate = (float)rate / (float)HY_MIX_RATE; c->data = data + at;
    }
    else free(data);
    CloseHandle(file);
}
static float HySoftClip(float x)
{
    float a = fabsf(x);
    if (!(a > 0.7f)) return x == x ? x : 0.0f;
    a = 0.7f + 0.3f * tanhf((a - 0.7f) / 0.3f);
    return x < 0.0f ? -a : a;
}
static float HySample(const HyClip* c, uint32_t k) { int16_t s; memcpy(&s, c->data + (size_t)k * (size_t)c->stride, 2); return (float)s; }
static void HyMixerReset(HyMixer* m) { memset(m, 0, sizeof *m); for (int i = 0; i < HY_MIX_VOICES; i++) m->v[i].clip = -1; }
static void HyHitStart(HyMixer* m, int id)
{
    if (id < 0 || id >= HY_SND_SCAN || !g_sndClips[id].data || g_sndClips[id].frames < 2) return;
    int at = 0;                                                   /* none free: the one furthest along makes room */
    for (int i = 0; i < HY_MIX_VOICES; i++) { if (m->v[i].clip < 0) { at = i; break; } if (m->v[i].at > m->v[at].at) at = i; }
    m->v[at].clip = id; m->v[at].at = 0.0;
}
/* One block. want: the loop that should run (0 none, 1 scan, 2 hold). Returns whether anything still sounds. */
static int HyMix(HyMixer* m, int want, int16_t* out, float master)
{
    float sum[HY_MIX_BLOCK]; int active = 0;
    memset(sum, 0, sizeof sum);
    for (int n = 0; n < HY_MIX_VOICES; n++)
    {
        HyVoice* v = &m->v[n];
        if (v->clip < 0) continue;
        const HyClip* c = &g_sndClips[v->clip];
        for (int i = 0; i < HY_MIX_BLOCK; i++)
        {
            if (!(v->at + 1.0 < (double)c->frames)) { v->clip = -1; break; }
            uint32_t k = (uint32_t)v->at; float a = HySample(c, k);
            sum[i] += a + (HySample(c, k + 1) - a) * (float)(v->at - (double)k);
            v->at += (double)c->rate;
        }
        active |= v->clip >= 0;
    }
    for (int n = 0; n < 2; n++)
    {
        HyLooper* l = &m->loop[n]; const HyClip* c = &g_sndClips[HY_SND_SCAN + n]; int on = want == n + 1;
        if (!c->data || c->frames < 2) continue;
        if (!on && !(l->gain > 0.0f)) continue;
        if (on && !(l->gain > 0.0f)) l->at = 0.0;                   /* from its start, not from the middle of a blip */
        for (int i = 0; i < HY_MIX_BLOCK; i++)
        {
            l->gain = on ? fminf(1.0f, l->gain + HY_LOOP_IN) : fmaxf(0.0f, l->gain - HY_LOOP_OUT);
            uint32_t k = (uint32_t)l->at; float a = HySample(c, k);
            sum[i] += (a + (HySample(c, k + 1 < c->frames ? k + 1 : 0) - a) * (float)(l->at - (double)k)) * l->gain;
            l->at += (double)c->rate;
            while (l->at >= (double)c->frames) l->at -= (double)c->frames;
        }
        active |= on || l->gain > 0.0f;
    }
    master = (master < 0.0f ? 0.0f : master > 1.0f ? 1.0f : master) / 32768.0f;
    for (int i = 0; i < HY_MIX_BLOCK; i++) out[i] = (int16_t)(HySoftClip(sum[i] * master) * 32767.0f);
    return active;
}
static void HyQueueTake(HyMixer* m)
{
    for (LONG tail = g_sndTail; tail != g_sndHead; )
    {
        HyHitStart(m, g_sndQueue[tail]);
        tail = (tail + 1) % HY_SND_QUEUE; InterlockedExchange(&g_sndTail, tail);
    }
}
static int HyLoopWanted(ULONGLONG now)
{
    ULONGLONG beat = (ULONGLONG)InterlockedCompareExchange64(&g_sndBeat, 0, 0);
    return beat != 0 && now <= beat + HY_SND_STALE_MS ? (int)g_sndLoop : 0;
}
typedef MMRESULT (WINAPI* HyWaveOpen)(HWAVEOUT* out, UINT device, const WAVEFORMATEX* format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags);
typedef MMRESULT (WINAPI* HyWaveHeader)(HWAVEOUT out, WAVEHDR* header, UINT size);
static DWORD WINAPI HySoundThread(void* unused)
{
    (void)unused;
    static HyMixer mixer; static WAVEHDR headers[HY_MIX_BUFFERS]; static int16_t block[HY_MIX_BUFFERS][HY_MIX_BLOCK];
    HMODULE winmm = LoadLibraryA("winmm.dll");
    HyWaveOpen open = winmm ? (HyWaveOpen)(void*)GetProcAddress(winmm, "waveOutOpen") : NULL;
    HyWaveHeader prepare = winmm ? (HyWaveHeader)(void*)GetProcAddress(winmm, "waveOutPrepareHeader") : NULL;
    HyWaveHeader write = winmm ? (HyWaveHeader)(void*)GetProcAddress(winmm, "waveOutWrite") : NULL;
    HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL);
    HWAVEOUT out = NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, HY_MIX_RATE, HY_MIX_RATE * 2, 2, 16, 0};
    int ready = open && prepare && write && done && open(&out, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR;
    for (int i = 0; ready && i < HY_MIX_BUFFERS; i++)
    {
        headers[i].lpData = (LPSTR)block[i]; headers[i].dwBufferLength = sizeof block[i];
        ready = prepare(out, &headers[i], sizeof headers[i]) == MMSYSERR_NOERROR;
    }
    int found = 0;
    HyMixerReset(&mixer);
    if (ready) for (int i = 0; i < HY_SND_COUNT; i++) { HyWavLoad(&g_sndClips[i], kHySounds[i]); found += g_sndClips[i].data != NULL; }
    InterlockedExchange(&g_sndResult, ready ? 1 + found : -1);
    if (!ready) return 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);   /* a late buffer is a click */
    int active = 0;
    for (;;)
    {
        HANDLE events[2] = {g_sndWake, done};
        DWORD why = WaitForMultipleObjects(2, events, FALSE, INFINITE);
        if (why == WAIT_FAILED) { Sleep(20); continue; }
        if (why == WAIT_OBJECT_0) active = 1;
        HyQueueTake(&mixer);
        for (int i = 0; active && i < HY_MIX_BUFFERS; i++)
        {
            if (headers[i].dwFlags & WHDR_INQUEUE) continue;
            active = HyMix(&mixer, HyLoopWanted(GetTickCount64()), block[i], HY_SOUND_VOLUME * Hd2Volume());
            if (write(out, &headers[i], sizeof headers[i]) != MMSYSERR_NOERROR) { InterlockedExchange(&g_sndRefused, 1); active = 0; }
        }
    }
}
/* starts the worker once; 0: no sounds this session */
static int HySoundRealStart(const HfApi* hf, HfMod* mod)
{
    if (g_sndWake) return 1;
    if (g_sndFailed) return 0;
    const char* folder = hf->size >= offsetof(HfApi, mod_folder) + sizeof hf->mod_folder && hf->mod_folder ? hf->mod_folder(mod) : NULL;
    HANDLE thread = NULL;
    if (folder && MultiByteToWideChar(CP_UTF8, 0, folder, -1, g_sndFolder, 1024) > 0 && (g_sndWake = CreateEventW(NULL, FALSE, FALSE, NULL)) != NULL)
        thread = CreateThread(NULL, 0, HySoundThread, NULL, 0, NULL);
    if (!thread)
    {
        g_sndFailed = 1; if (g_sndWake) { CloseHandle(g_sndWake); g_sndWake = NULL; }
        hf->log(mod, "lock sounds: the player could not be started (error %lu): locks are silent this session", GetLastError());
        return 0;
    }
    CloseHandle(thread);
    return 1;
}
static int (*HySoundStart)(const HfApi* hf, HfMod* mod) = HySoundRealStart;      /* the bench swaps it: no thread, no device */
/* game thread, every update: the loop that should run, and a hit (-1: none). Never waits. */
static void HySound(const HfApi* hf, HfMod* mod, int loop, int hit)
{
    if (!HY_OWN_SOUNDS) return;
    if (loop == 0 && hit < 0) { InterlockedExchange(&g_sndLoop, 0); return; }        /* nothing to say: the worker fades what runs */
    if (!HySoundStart(hf, mod)) return;
    InterlockedExchange(&g_sndLoop, loop);
    InterlockedExchange64(&g_sndBeat, (LONG64)GetTickCount64());
    if (hit >= 0)
    {
        LONG head = g_sndHead, next = (head + 1) % HY_SND_QUEUE;
        if (next == g_sndTail) InterlockedIncrement(&g_sndDropped);
        else { g_sndQueue[head] = hit; InterlockedExchange(&g_sndHead, next); }
    }
    if (g_sndWake) SetEvent(g_sndWake);
}
/* what the worker found, said once */
static void HySoundReport(const HfApi* hf, HfMod* mod)
{
    static int saidRefused;
    LONG r = InterlockedExchange(&g_sndResult, 0);
    if (r < 0) hf->log(mod, "lock sounds: Windows' sound output could not be opened: locks are silent this session");
    else if (r > 0) hf->log(mod, "lock sounds: %ld of %d files found in the mod's sounds folder; the mixer runs", r - 1, HY_SND_COUNT);
    if (InterlockedExchange(&g_sndRefused, 0) && !saidRefused) { saidRefused = 1; hf->log(mod, "lock sounds: Windows would not play one (no sound device?)"); }
}
