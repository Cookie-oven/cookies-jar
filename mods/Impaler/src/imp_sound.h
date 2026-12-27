/* imp_sound.h (0.1.10): the Impaler's own sounds (sounds\<name>.wav in the mod's folder: port\impaler-model\sound\
 * make_demo_audio.py's takes, the user's G3 reload). Played through Windows, not the game's sound engine: only this
 * machine hears them, they have no place in the world, the game's sliders count (hd2_volume.h), on top of IMP_SOUND_VOLUME.
 * A worker thread mixes up to 8 at once into one 44.1 kHz mono stream, 20 ms at a time; the game thread only
 * puts a line in a queue. The mixer is the EXO-K's (exo_core.h 0.0.18), copied, with a stop: a sound can be faded out
 * (the charge, when the trigger is let go). */
#include <mmsystem.h>
#include "hd2_volume.h"      /* the game's own volume sliders */
#include <stdio.h>
#include <wchar.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

enum { IMP_SND_CHARGE, IMP_SND_CHARGE_MAX, IMP_SND_WARNING, IMP_SND_FIRE, IMP_SND_FIRE_MAX, IMP_SND_RELOAD, IMP_SND_BLAST, IMP_SND_OVERLOAD, IMP_SND_COUNT };
static const char* const kImpSoundNames[IMP_SND_COUNT] = {"impaler_charge_normal", "impaler_charge_max", "impaler_warning",
    "impaler_fire_normal", "impaler_fire_max", "impaler_reload", "impaler_blast", "impaler_overload"};

#define IMP_MIX_RATE 44100
#define IMP_MIX_OWN 8              /* 0.1.67: your own gun's voices, as before; */
#define IMP_MIX_VOICES 16          /* the rest are the teammates': theirs never take one of yours */
#define IMP_MIX_BLOCK 882          /* 20 ms */
#define IMP_MIX_BUFFERS 3
#define IMP_PLAY_QUEUE 32
typedef struct ImpPlay { int id; float gain; int stop; int owner; float from; } ImpPlay;   /* stop 1: fade out the owner's voices of sound `id`; owner 0: you, 1..3 a teammate; from: seconds into it */
typedef struct ImpClip { const unsigned char* data; uint32_t frames; int stride; float rate; } ImpClip;
typedef struct ImpVoice { int clip; double at; float step, gain; int fade, fadeLeft, owner; } ImpVoice;   /* clip < 0: free */

typedef MMRESULT (WINAPI* ImpWaveOpen)(HWAVEOUT* out, UINT device, const WAVEFORMATEX* format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags);
typedef MMRESULT (WINAPI* ImpWaveHeader)(HWAVEOUT out, WAVEHDR* header, UINT size);
static ImpClip g_impClips[IMP_SND_COUNT];
static HANDLE g_impWake;
static ImpPlay g_impPlays[IMP_PLAY_QUEUE];
static volatile LONG g_impHead, g_impTail, g_impResult, g_impRefused;
static volatile LONG g_impState, g_impNoVoice, g_impNoClip, g_impQueueFull, g_impStarted;   /* 0.1.29: the mixer's state (kept), and why a sound did not start */
static wchar_t g_impFolder[1024];
static int g_impFailed;
static int16_t g_impOut[IMP_MIX_BUFFERS][IMP_MIX_BLOCK];
/* 0.1.33 (fire sound still unheard in game, plays offline): what the worker did with the last shot's sound, read 2.5 s after it */
static volatile LONG g_impFireLat = -1, g_impFireBlocks, g_impFirePeak, g_impFireWrites, g_impFireFails;
static volatile LONG64 g_impFireQueued;
static volatile LONG g_impWakes, g_impDoneSeen;

/* the samples (`at`, `bytes`), channels and rate of a 16-bit PCM WAV file; 0: not such a file */
static int ImpWav(const unsigned char* f, size_t size, size_t* at, size_t* bytes, int* channels, int* rate)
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
static void ImpWavLoad(ImpClip* c, const char* name)
{
    wchar_t path[1200], wide[64];
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 64);
    _snwprintf(path, 1200, L"%ls\\sounds\\%ls.wav", g_impFolder, wide); path[1199] = 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(file, NULL), got = 0;
    unsigned char* data = size >= 44 && size <= 8u * 1024u * 1024u ? malloc(size) : NULL;
    size_t at = 0, bytes = 0; int channels = 0, rate = 0;
    if (data && ReadFile(file, data, size, &got, NULL) && got == size && ImpWav(data, size, &at, &bytes, &channels, &rate))
    {   /* kept for the session: the mixer plays straight from it (the first channel) */
        c->stride = 2 * channels; c->frames = (uint32_t)(bytes / (size_t)c->stride); c->rate = (float)rate / (float)IMP_MIX_RATE; c->data = data + at;
    }
    else free(data);
    CloseHandle(file);
}
static float ImpSoftClip(float x)
{
    float a = fabsf(x);
    if (!(a > 0.7f)) return x == x ? x : 0.0f;
    a = 0.7f + 0.3f * tanhf((a - 0.7f) / 0.3f);
    return x < 0.0f ? -a : a;
}
static void ImpVoiceStart(ImpVoice* v, const ImpPlay* p)
{
    if (p->id < 0 || p->id >= IMP_SND_COUNT) return;
    if (p->stop)
    {   /* 120 ms fade */
        for (int i = 0; i < IMP_MIX_VOICES; i++) if (v[i].clip == p->id && v[i].owner == p->owner && v[i].fade == 0) { v[i].fade = IMP_MIX_RATE * 12 / 100; v[i].fadeLeft = v[i].fade; }
        return;
    }
    const ImpClip* c = &g_impClips[p->id];
    if (!(p->gain > 0.0f)) return;
    if (!c->data || c->frames < 2) { InterlockedIncrement(&g_impNoClip); return; }
    for (int i = p->owner ? IMP_MIX_OWN : 0; i < (p->owner ? IMP_MIX_VOICES : IMP_MIX_OWN); i++)
        if (v[i].clip < 0) { if (p->owner == 0 && (p->id == IMP_SND_FIRE || p->id == IMP_SND_FIRE_MAX)) InterlockedExchange(&g_impFireLat, (LONG)(GetTickCount64() - (ULONGLONG)g_impFireQueued)); v[i].clip = p->id; v[i].owner = p->owner; v[i].at = p->from > 0.0f ? (double)p->from * IMP_MIX_RATE * (double)c->rate : 0.0; v[i].step = c->rate; v[i].gain = p->gain < 4.0f ? p->gain : 4.0f; v[i].fade = v[i].fadeLeft = 0; InterlockedIncrement(&g_impStarted); return; }
    InterlockedIncrement(&g_impNoVoice);
}
static int ImpMix(ImpVoice* voices, int16_t* out, float master)
{
    float sum[IMP_MIX_BLOCK]; int active = 0;
    memset(sum, 0, sizeof sum);
    for (int n = 0; n < IMP_MIX_VOICES; n++)
    {
        ImpVoice* v = &voices[n];
        if (v->clip < 0) continue;
        const ImpClip* c = &g_impClips[v->clip];
        for (int i = 0; i < IMP_MIX_BLOCK; i++)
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
    for (int i = 0; i < IMP_MIX_BLOCK; i++) out[i] = (int16_t)(ImpSoftClip(sum[i] * master) * 32767.0f);
    return active;
}
static DWORD WINAPI ImpSoundThread(void* unused)
{
    (void)unused;
    static ImpVoice voices[IMP_MIX_VOICES];
    static WAVEHDR headers[IMP_MIX_BUFFERS];
    HMODULE winmm = LoadLibraryA("winmm.dll");
    ImpWaveOpen open = winmm ? (ImpWaveOpen)(void*)GetProcAddress(winmm, "waveOutOpen") : NULL;
    ImpWaveHeader prepare = winmm ? (ImpWaveHeader)(void*)GetProcAddress(winmm, "waveOutPrepareHeader") : NULL;
    ImpWaveHeader write = winmm ? (ImpWaveHeader)(void*)GetProcAddress(winmm, "waveOutWrite") : NULL;
    HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL);
    HWAVEOUT out = NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, IMP_MIX_RATE, IMP_MIX_RATE * 2, 2, 16, 0};
    int ready = open && prepare && write && done && open(&out, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR;
    for (int i = 0; ready && i < IMP_MIX_BUFFERS; i++)
    {
        headers[i].lpData = (LPSTR)g_impOut[i]; headers[i].dwBufferLength = sizeof g_impOut[i];
        ready = prepare(out, &headers[i], sizeof headers[i]) == MMSYSERR_NOERROR;
    }
    for (int i = 0; i < IMP_MIX_VOICES; i++) voices[i].clip = -1;
    int found = 0;
    if (ready) for (int i = 0; i < IMP_SND_COUNT; i++) { ImpWavLoad(&g_impClips[i], kImpSoundNames[i]); found += g_impClips[i].data != NULL; }
    InterlockedExchange(&g_impResult, ready ? 1 + found : -1); InterlockedExchange(&g_impState, ready ? 1 + found : -1);
    if (!ready) return 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);   /* a late buffer is a click */
    int active = 0;
    for (;;)
    {
        HANDLE events[2] = {g_impWake, done};
        DWORD why = WaitForMultipleObjects(2, events, FALSE, INFINITE);
        InterlockedIncrement(why == WAIT_OBJECT_0 + 1 ? &g_impDoneSeen : &g_impWakes);
        for (LONG tail = g_impTail; tail != g_impHead; )
        {
            ImpVoiceStart(voices, &g_impPlays[tail]); active = 1;
            tail = (tail + 1) % IMP_PLAY_QUEUE; InterlockedExchange(&g_impTail, tail);
        }
        for (int i = 0; active && i < IMP_MIX_BUFFERS; i++)
        {
            if (headers[i].dwFlags & WHDR_INQUEUE) continue;
            int fire = 0;
            for (int n = 0; n < IMP_MIX_OWN; n++) fire |= voices[n].clip == IMP_SND_FIRE || voices[n].clip == IMP_SND_FIRE_MAX;
            active = ImpMix(voices, g_impOut[i], IMP_SOUND_VOLUME * Hd2Volume()) > 0;
            MMRESULT wr = write(out, &headers[i], sizeof headers[i]);
            if (wr != MMSYSERR_NOERROR) InterlockedExchange(&g_impRefused, 1);
            if (fire)
            {   /* 0.1.33: the shot's blocks: how many went to Windows, how loud */
                LONG peak = 0;
                for (int k = 0; k < IMP_MIX_BLOCK; k++) { LONG a = g_impOut[i][k] < 0 ? -(LONG)g_impOut[i][k] : g_impOut[i][k]; if (a > peak) peak = a; }
                InterlockedIncrement(&g_impFireBlocks); InterlockedIncrement(wr == MMSYSERR_NOERROR ? &g_impFireWrites : &g_impFireFails);
                if (peak > g_impFirePeak) InterlockedExchange(&g_impFirePeak, peak);
            }
        }
    }
}
/* queue a sound (stop 0) or its fade-out (stop 1); never waits. owner 0: your own gun, 1..3: a teammate's; from: seconds into the clip */
static void ImpSoundOf(const HfApi* hf, HfMod* mod, int id, float gain, int stop, int owner, float from)
{
    if (!IMP_OWN_SOUNDS || g_impFailed) return;
    if (!g_impWake)
    {
        HANDLE thread = NULL;
        if (MultiByteToWideChar(CP_UTF8, 0, hf->mod_folder(mod), -1, g_impFolder, 1024) > 0 && (g_impWake = CreateEventW(NULL, FALSE, FALSE, NULL)) != NULL)
            thread = CreateThread(NULL, 0, ImpSoundThread, NULL, 0, NULL);
        if (!thread) { g_impFailed = 1; hf->log(mod, "sounds: the player could not be started (error %lu): no own sounds this session", GetLastError()); return; }
        CloseHandle(thread);
    }
    if (!stop && owner == 0 && (id == IMP_SND_FIRE || id == IMP_SND_FIRE_MAX))
    {
        InterlockedExchange(&g_impFireLat, -1); InterlockedExchange(&g_impFireBlocks, 0); InterlockedExchange(&g_impFirePeak, 0);
        InterlockedExchange(&g_impFireWrites, 0); InterlockedExchange(&g_impFireFails, 0); InterlockedExchange64(&g_impFireQueued, (LONG64)GetTickCount64());
    }
    LONG head = g_impHead, next = (head + 1) % IMP_PLAY_QUEUE;
    if (next == g_impTail) { InterlockedIncrement(&g_impQueueFull); return; }
    g_impPlays[head] = (ImpPlay){id, gain, stop, owner, from};
    InterlockedExchange(&g_impHead, next);
    SetEvent(g_impWake);
}
static void ImpSound(const HfApi* hf, HfMod* mod, int id, float gain, int stop) { ImpSoundOf(hf, mod, id, gain, stop, 0, 0.0f); }
/* what the worker found, said once */
static void ImpSoundReport(const HfApi* hf, HfMod* mod)
{
    LONG r = InterlockedExchange(&g_impResult, 0);
    if (r < 0) hf->log(mod, "sounds: Windows' sound output could not be opened: no own sounds this session");
    else if (r > 0) hf->log(mod, "sounds: %ld of %d files found in the mod's sounds folder; the mixer runs", r - 1, IMP_SND_COUNT);
    if (InterlockedExchange(&g_impRefused, 0)) hf->log(mod, "sounds: Windows would not play one (no sound device?)");
}
/* 0.1.29 (user 12-05: "firing sound is also gone"): the mixer in one line, for the shot's log line */
static void ImpSoundState(char* out, size_t size)
{
    LONG st = g_impState;
    _snprintf(out, size, "mixer %s, %ld started, %ld no free voice, %ld no file, %ld queue full", st < 0 ? "FAILED (no Windows sound output)" : st == 0 ? "NOT STARTED" : "running",
        (long)g_impStarted, (long)g_impNoVoice, (long)g_impNoClip, (long)g_impQueueFull);
    out[size - 1] = 0;
}
/* 0.1.33: the last shot's sound, as the worker saw it, 6 s after it (1 block = 20 ms: the 5.2 s fire_max ~260 blocks, the 3.9 s fire_normal ~195; peak up to 32767) */
static void ImpFireReport(char* out, size_t size)
{
    LONG lat = g_impFireLat;
    if (lat < 0) _snprintf(out, size, "the worker NEVER started it (queue %ld/%ld, wakes %ld, device returns %ld; so far %ld no free voice, %ld queue full, %ld no file)", (long)g_impHead, (long)g_impTail,
        (long)g_impWakes, (long)g_impDoneSeen, (long)g_impNoVoice, (long)g_impQueueFull, (long)g_impNoClip);
    else _snprintf(out, size, "started %ld ms after the queue, %ld blocks mixed (%ld ms), %ld sent to Windows, %ld refused, loudest sample %ld of 32767 (wakes %ld, device returns %ld)",
        (long)lat, (long)g_impFireBlocks, (long)g_impFireBlocks * 20L, (long)g_impFireWrites, (long)g_impFireFails, (long)g_impFirePeak, (long)g_impWakes, (long)g_impDoneSeen);
    out[size - 1] = 0;
}
