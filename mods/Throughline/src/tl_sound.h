/* tl_sound.h (0.1.0): the Throughline's own sounds (sounds\<name>.wav in the mod's folder: port\plasma-lance-model\sound\make_tl_audio.py's takes).
 * Copied from the Impaler's imp_sound.h (0.1.33), the mixer logic unchanged, the Impaler-only fire-latency counters removed. Played through
 * Windows, not the game's sound engine: only this machine hears them, they have no place in the world, the game's mixer does not carry
 * them: hd2_volume.h reads its sliders, TL_SOUND_VOLUME counts on top. A worker thread mixes up to 8 at once into one 44.1 kHz mono stream, 20 ms at a time; the game thread only puts
 * a line in a queue. A sound can be faded out (the charge, when the trigger is let go).
 * Needs before the include: <windows.h> and hellforge_mod.h (HfApi, HfMod, <stdint.h>). Files: 16-bit PCM WAV, any rate 4-192 kHz, 1-8 channels
 * (only the first channel is played; ours are mono 48 kHz). */
#ifndef TL_OWN_SOUNDS
#define TL_OWN_SOUNDS 1                   /* 0: the player never starts */
#endif
#ifndef TL_SOUND_VOLUME
#define TL_SOUND_VOLUME 1.0f              /* master volume of our sounds, 0..1 (the game's sliders count on top) */
#endif
#include <mmsystem.h>
#include "hd2_volume.h"      /* the game's own volume sliders */
#include <stdio.h>
#include <wchar.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

enum { TL_SND_CHARGE, TL_SND_READY, TL_SND_FIRE, TL_SND_EJECT, TL_SND_INSERT, TL_SND_COOL, TL_SND_COUNT };
static const char* const kTlSoundNames[TL_SND_COUNT] = {"tl_charge", "tl_ready", "tl_fire", "tl_eject", "tl_insert", "tl_cool"};

#define TL_MIX_RATE 44100
#define TL_MIX_VOICES 16         /* 0.1.37: 8 -> 16 (teammates' guns) */
#define TL_MIX_BLOCK 882          /* 20 ms */
#define TL_MIX_BUFFERS 3
#define TL_PLAY_QUEUE 32
typedef struct TlPlay { int id; float gain; int stop, who; } TlPlay;          /* stop 1: fade out every voice of sound `id` of that player */
typedef struct TlClip { const unsigned char* data; uint32_t frames; int stride; float rate; } TlClip;
typedef struct TlVoice { int clip; double at; float step, gain; int fade, fadeLeft, who; } TlVoice;   /* clip < 0: free */

typedef MMRESULT (WINAPI* TlWaveOpen)(HWAVEOUT* out, UINT device, const WAVEFORMATEX* format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags);
typedef MMRESULT (WINAPI* TlWaveHeader)(HWAVEOUT out, WAVEHDR* header, UINT size);
static TlClip g_tlClips[TL_SND_COUNT];
static HANDLE g_tlWake;
static TlPlay g_tlPlays[TL_PLAY_QUEUE];
static volatile LONG g_tlHead, g_tlTail, g_tlResult, g_tlRefused;
static volatile LONG g_tlState, g_tlNoVoice, g_tlNoClip, g_tlQueueFull, g_tlStarted;   /* 0.1.29: the mixer's state (kept), and why a sound did not start */
static wchar_t g_tlFolder[1024];
static int g_tlFailed;
static int16_t g_tlOut[TL_MIX_BUFFERS][TL_MIX_BLOCK];
static volatile LONG g_tlWakes, g_tlDoneSeen;

/* the samples (`at`, `bytes`), channels and rate of a 16-bit PCM WAV file; 0: not such a file */
static int TlWav(const unsigned char* f, size_t size, size_t* at, size_t* bytes, int* channels, int* rate)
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
static void TlWavLoad(TlClip* c, const char* name)
{
    wchar_t path[1200], wide[64];
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 64);
    _snwprintf(path, 1200, L"%ls\\sounds\\%ls.wav", g_tlFolder, wide); path[1199] = 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(file, NULL), got = 0;
    unsigned char* data = size >= 44 && size <= 8u * 1024u * 1024u ? malloc(size) : NULL;
    size_t at = 0, bytes = 0; int channels = 0, rate = 0;
    if (data && ReadFile(file, data, size, &got, NULL) && got == size && TlWav(data, size, &at, &bytes, &channels, &rate))
    {   /* kept for the session: the mixer plays straight from it (the first channel) */
        c->stride = 2 * channels; c->frames = (uint32_t)(bytes / (size_t)c->stride); c->rate = (float)rate / (float)TL_MIX_RATE; c->data = data + at;
    }
    else free(data);
    CloseHandle(file);
}
static float TlSoftClip(float x)
{
    float a = fabsf(x);
    if (!(a > 0.7f)) return x == x ? x : 0.0f;
    a = 0.7f + 0.3f * tanhf((a - 0.7f) / 0.3f);
    return x < 0.0f ? -a : a;
}
static void TlVoiceStart(TlVoice* v, const TlPlay* p)
{
    if (p->id < 0 || p->id >= TL_SND_COUNT) return;
    if (p->stop)
    {   /* 120 ms fade */
        for (int i = 0; i < TL_MIX_VOICES; i++) if (v[i].clip == p->id && v[i].who == p->who && v[i].fade == 0) { v[i].fade = TL_MIX_RATE * 12 / 100; v[i].fadeLeft = v[i].fade; }
        return;
    }
    const TlClip* c = &g_tlClips[p->id];
    if (!(p->gain > 0.0f)) return;
    if (!c->data || c->frames < 2) { InterlockedIncrement(&g_tlNoClip); return; }
    for (int i = 0; i < TL_MIX_VOICES; i++)
        if (v[i].clip < 0) { v[i].clip = p->id; v[i].at = 0.0; v[i].step = c->rate; v[i].gain = p->gain < 4.0f ? p->gain : 4.0f; v[i].fade = v[i].fadeLeft = 0; v[i].who = p->who; InterlockedIncrement(&g_tlStarted); return; }
    InterlockedIncrement(&g_tlNoVoice);
}
static int TlMix(TlVoice* voices, int16_t* out, float master)
{
    float sum[TL_MIX_BLOCK]; int active = 0;
    memset(sum, 0, sizeof sum);
    for (int n = 0; n < TL_MIX_VOICES; n++)
    {
        TlVoice* v = &voices[n];
        if (v->clip < 0) continue;
        const TlClip* c = &g_tlClips[v->clip];
        for (int i = 0; i < TL_MIX_BLOCK; i++)
        {
            if (!(v->at + 1.0 < (double)c->frames) || (v->fade > 0 && v->fadeLeft <= 0)) { v->clip = -1; break; }
            uint32_t k = (uint32_t)v->at; float f = (float)(v->at - (double)k), g = v->gain; int16_t a, b;
            memcpy(&a, c->data + (size_t)k * (size_t)c->stride, 2); memcpy(&b, c->data + ((size_t)k + 1) * (size_t)c->stride, 2);
            if (v->fade > 0) { g *= (float)v->fadeLeft / (float)v->fade; v->fadeLeft--; }
            sum[i] += ((float)a + ((float)b - (float)a) * f) * g;
            v->at += (double)v->step;
        }
        active += v->clip >= 0;
    }
    master = (master < 0.0f ? 0.0f : master > 1.0f ? 1.0f : master) / 32768.0f;
    for (int i = 0; i < TL_MIX_BLOCK; i++) out[i] = (int16_t)(TlSoftClip(sum[i] * master) * 32767.0f);
    return active;
}
static DWORD WINAPI TlSoundThread(void* unused)
{
    (void)unused;
    static TlVoice voices[TL_MIX_VOICES];
    static WAVEHDR headers[TL_MIX_BUFFERS];
    HMODULE winmm = LoadLibraryA("winmm.dll");
    TlWaveOpen open = winmm ? (TlWaveOpen)(void*)GetProcAddress(winmm, "waveOutOpen") : NULL;
    TlWaveHeader prepare = winmm ? (TlWaveHeader)(void*)GetProcAddress(winmm, "waveOutPrepareHeader") : NULL;
    TlWaveHeader write = winmm ? (TlWaveHeader)(void*)GetProcAddress(winmm, "waveOutWrite") : NULL;
    HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL);
    HWAVEOUT out = NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, TL_MIX_RATE, TL_MIX_RATE * 2, 2, 16, 0};
    int ready = open && prepare && write && done && open(&out, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR;
    for (int i = 0; ready && i < TL_MIX_BUFFERS; i++)
    {
        headers[i].lpData = (LPSTR)g_tlOut[i]; headers[i].dwBufferLength = sizeof g_tlOut[i];
        ready = prepare(out, &headers[i], sizeof headers[i]) == MMSYSERR_NOERROR;
    }
    for (int i = 0; i < TL_MIX_VOICES; i++) voices[i].clip = -1;
    int found = 0;
    if (ready) for (int i = 0; i < TL_SND_COUNT; i++) { TlWavLoad(&g_tlClips[i], kTlSoundNames[i]); found += g_tlClips[i].data != NULL; }
    InterlockedExchange(&g_tlResult, ready ? 1 + found : -1); InterlockedExchange(&g_tlState, ready ? 1 + found : -1);
    if (!ready) return 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);   /* a late buffer is a click */
    int active = 0;
    for (;;)
    {
        HANDLE events[2] = {g_tlWake, done};
        DWORD why = WaitForMultipleObjects(2, events, FALSE, INFINITE);
        InterlockedIncrement(why == WAIT_OBJECT_0 + 1 ? &g_tlDoneSeen : &g_tlWakes);
        for (LONG tail = g_tlTail; tail != g_tlHead; )
        {
            TlVoiceStart(voices, &g_tlPlays[tail]); active = 1;
            tail = (tail + 1) % TL_PLAY_QUEUE; InterlockedExchange(&g_tlTail, tail);
        }
        for (int i = 0; active && i < TL_MIX_BUFFERS; i++)
        {
            if (headers[i].dwFlags & WHDR_INQUEUE) continue;
            active = TlMix(voices, g_tlOut[i], TL_SOUND_VOLUME * Hd2Volume()) > 0;
            MMRESULT wr = write(out, &headers[i], sizeof headers[i]);
            if (wr != MMSYSERR_NOERROR) InterlockedExchange(&g_tlRefused, 1);
        }
    }
}
/* queue a sound (stop 0) or its fade-out (stop 1); never waits */
static void TlSound(const HfApi* hf, HfMod* mod, int id, float gain, int stop)
{
    if (!TL_OWN_SOUNDS || g_tlFailed) return;
    if (!g_tlWake)
    {
        HANDLE thread = NULL;
        if (MultiByteToWideChar(CP_UTF8, 0, hf->mod_folder(mod), -1, g_tlFolder, 1024) > 0 && (g_tlWake = CreateEventW(NULL, FALSE, FALSE, NULL)) != NULL)
            thread = CreateThread(NULL, 0, TlSoundThread, NULL, 0, NULL);
        if (!thread) { g_tlFailed = 1; hf->log(mod, "sounds: the player could not be started (error %lu): no own sounds this session", GetLastError()); return; }
        CloseHandle(thread);
    }
    LONG head = g_tlHead, next = (head + 1) % TL_PLAY_QUEUE;
    if (next == g_tlTail) { InterlockedIncrement(&g_tlQueueFull); return; }
    g_tlPlays[head] = (TlPlay){id, gain, stop, g_who};
    InterlockedExchange(&g_tlHead, next);
    SetEvent(g_tlWake);
}
/* what the worker found, said once */
static void TlSoundReport(const HfApi* hf, HfMod* mod)
{
    LONG r = InterlockedExchange(&g_tlResult, 0);
    if (r < 0) hf->log(mod, "sounds: Windows' sound output could not be opened: no own sounds this session");
    else if (r > 0) hf->log(mod, "sounds: %ld of %d files found in the mod's sounds folder; the mixer runs", r - 1, TL_SND_COUNT);
    if (InterlockedExchange(&g_tlRefused, 0)) hf->log(mod, "sounds: Windows would not play one (no sound device?)");
}
/* the mixer in one line, for the shot's log line */
static void TlSoundState(char* out, size_t size)
{
    LONG st = g_tlState;
    _snprintf(out, size, "mixer %s, %ld started, %ld no free voice, %ld no file, %ld queue full", st < 0 ? "FAILED (no Windows sound output)" : st == 0 ? "NOT STARTED" : "running",
        (long)g_tlStarted, (long)g_tlNoVoice, (long)g_tlNoClip, (long)g_tlQueueFull);
    out[size - 1] = 0;
}
