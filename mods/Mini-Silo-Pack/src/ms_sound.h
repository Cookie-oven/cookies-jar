/* Mini-Silo Pack 0.3.1 (user 12-16 "no sounds for the rockets"): its launches, sounds\launch_*.wav in the mod's folder (port/rocket-silo-pack-model/
 * sound/make_launch.py: the Solo Silo's own launch recordings remixed to a pack-sized missile). The player is the Backhand's (bh_sound.h, its
 * own copy, renamed): through Windows, not the game's sound engine, so only this machine hears it and MS_SOUND_VOLUME is its slider. A worker
 * thread mixes 20 ms at a time; the game thread only puts a line in a queue and never waits. */
#ifndef MS_SOUND_H
#define MS_SOUND_H
#include <mmsystem.h>
#include "hd2_volume.h"      /* the game's own volume sliders */
#include <stdlib.h>
#include <wchar.h>
#define MSS_CLIPS 6
#define MSS_MIX_RATE 44100
#define MSS_MIX_VOICES 16
#define MSS_MIX_BLOCK 882                    /* 20 ms */
#define MSS_MIX_BUFFERS 3
#define MSS_MIX_QUEUE 32
typedef struct { const uint8_t* data; uint32_t frames; int stride; float rate; } MsClip;
typedef struct { int clip; double at; float gain; } MsVoice;        /* clip < 0: free */
typedef struct { int clip; float gain; } MsPlay;
typedef MMRESULT (WINAPI* MsWaveOpen)(HWAVEOUT*, UINT, const WAVEFORMATEX*, DWORD_PTR, DWORD_PTR, DWORD);
typedef MMRESULT (WINAPI* MsWaveHead)(HWAVEOUT, WAVEHDR*, UINT);
static MsClip g_msClips[MSS_CLIPS];
static MsPlay g_msPlays[MSS_MIX_QUEUE]; static volatile LONG g_msPlayHead, g_msPlayTail;
static HANDLE g_msWake; static int g_msMute; static wchar_t g_msFolder[1024];
static volatile LONG g_msSoundResult, g_msSounds, g_msSoundsLost;

/* the samples of a 16-bit PCM WAV; 0: not such a file */
static int MsWav(const uint8_t* f, size_t size, size_t* at, size_t* bytes, int* channels, int* rate)
{
    int ok = 0;
    if (size < 12 || memcmp(f, "RIFF", 4) != 0 || memcmp(f + 8, "WAVE", 4) != 0) return 0;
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
        else if (memcmp(f + p, "data", 4) == 0) { if (!ok) return 0; *at = p + 8; *bytes = n; return 1; }
        p += 8 + (size_t)n + (n & 1);
    }
    return 0;
}
static int MsClipLoad(MsClip* c, const wchar_t* path)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    DWORD size = GetFileSize(file, NULL), got = 0; size_t at = 0, bytes = 0; int channels = 0, rate = 0;
    uint8_t* data = size >= 44 && size <= 4u << 20 ? malloc(size) : NULL;
    if (data && ReadFile(file, data, size, &got, NULL) && got == size && MsWav(data, size, &at, &bytes, &channels, &rate))
    { c->stride = 2 * channels; c->frames = (uint32_t)(bytes / (size_t)c->stride); c->rate = (float)rate / MSS_MIX_RATE; c->data = data + at; }
    else free(data);
    CloseHandle(file);
    return c->data != NULL;
}
static void MsVoiceStart(MsVoice* v, const MsPlay* p)
{
    if (p->clip < 0 || p->clip >= MSS_CLIPS || g_msClips[p->clip].data == NULL || g_msClips[p->clip].frames < 2 || !(p->gain > 0)) return;
    for (int i = 0; i < MSS_MIX_VOICES; i++) if (v[i].clip < 0) { v[i].clip = p->clip; v[i].at = 0; v[i].gain = p->gain < 2.0f ? p->gain : 2.0f; return; }
    InterlockedIncrement(&g_msSoundsLost);
}
static int MsMix(MsVoice* voices, int16_t* out, float master)
{
    float sum[MSS_MIX_BLOCK]; int active = 0;
    memset(sum, 0, sizeof sum);
    for (int n = 0; n < MSS_MIX_VOICES; n++)
    {
        MsVoice* v = &voices[n];
        if (v->clip < 0) continue;
        const MsClip* c = &g_msClips[v->clip];
        for (int i = 0; i < MSS_MIX_BLOCK; i++)
        {
            if (!(v->at + 1.0 < (double)c->frames)) { v->clip = -1; break; }
            uint32_t k = (uint32_t)v->at; float f = (float)(v->at - (double)k); int16_t a, b;
            memcpy(&a, c->data + (size_t)k * (size_t)c->stride, 2); memcpy(&b, c->data + ((size_t)k + 1) * (size_t)c->stride, 2);
            sum[i] += ((float)a + ((float)b - (float)a) * f) * v->gain; v->at += (double)c->rate;
        }
        active += v->clip >= 0;
    }
    for (int i = 0; i < MSS_MIX_BLOCK; i++)
    {
        float x = sum[i] * master / 32768.0f, a = fabsf(x);
        if (a > 0.7f) a = 0.7f + 0.3f * tanhf((a - 0.7f) / 0.3f);       /* soft at the top, never a crack */
        out[i] = (int16_t)((x < 0 ? -a : a) * 32767.0f);
    }
    return active;
}
static DWORD WINAPI MsSoundThread(void* unused)
{
    static MsVoice voices[MSS_MIX_VOICES]; static WAVEHDR heads[MSS_MIX_BUFFERS]; static int16_t block[MSS_MIX_BUFFERS][MSS_MIX_BLOCK];
    HMODULE winmm = LoadLibraryA("winmm.dll"); HWAVEOUT out = NULL; HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL); int found = 0, active = 0;
    MsWaveOpen open = winmm ? (MsWaveOpen)(void*)GetProcAddress(winmm, "waveOutOpen") : NULL;
    MsWaveHead prepare = winmm ? (MsWaveHead)(void*)GetProcAddress(winmm, "waveOutPrepareHeader") : NULL, write = winmm ? (MsWaveHead)(void*)GetProcAddress(winmm, "waveOutWrite") : NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, MSS_MIX_RATE, MSS_MIX_RATE * 2, 2, 16, 0};
    int ready = open && prepare && write && done && open(&out, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR;
    (void)unused;
    for (int i = 0; ready && i < MSS_MIX_BUFFERS; i++) { heads[i].lpData = (LPSTR)block[i]; heads[i].dwBufferLength = sizeof block[i]; ready = prepare(out, &heads[i], sizeof heads[i]) == MMSYSERR_NOERROR; }
    for (int i = 0; i < MSS_MIX_VOICES; i++) voices[i].clip = -1;
    for (int i = 0; ready && i < MSS_CLIPS; i++)
    {
        wchar_t path[1200];
        _snwprintf(path, 1200, L"%ls\\sounds\\launch_%d.wav", g_msFolder, i);
        path[1199] = 0; found += MsClipLoad(&g_msClips[i], path);
    }
    InterlockedExchange(&g_msSoundResult, ready ? 1 + found : -1);
    if (!ready) return 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);     /* a late block is a click */
    for (;;)
    {
        HANDLE events[2] = {g_msWake, done};
        WaitForMultipleObjects(2, events, FALSE, INFINITE);
        for (LONG tail = g_msPlayTail; tail != g_msPlayHead;) { MsVoiceStart(voices, &g_msPlays[tail]); active = 1; tail = (tail + 1) % MSS_MIX_QUEUE; InterlockedExchange(&g_msPlayTail, tail); }
        for (int i = 0; active && i < MSS_MIX_BUFFERS; i++)
            if (!(heads[i].dwFlags & WHDR_INQUEUE)) { active = MsMix(voices, block[i], MS_SOUND_VOLUME * Hd2Volume()) > 0; write(out, &heads[i], sizeof heads[i]); }
    }
}
/* Once a session, from Ready(): the files are read before the first launch needs them. */
static void MsSoundStart(HfMod* mod)
{
    const HfApi* hf = HF_API(mod); HANDLE thread = NULL; const char* folder;
    if (!MS_OWN_SOUNDS || g_msMute || g_msWake) return;
    if (hf->mod_folder != NULL && (folder = hf->mod_folder(mod)) != NULL && MultiByteToWideChar(CP_UTF8, 0, folder, -1, g_msFolder, 1024) > 0 && (g_msWake = CreateEventW(NULL, FALSE, FALSE, NULL)) != NULL)
        thread = CreateThread(NULL, 0, MsSoundThread, NULL, 0, NULL);
    if (thread) CloseHandle(thread); else { g_msMute = 1; hf->log(mod, "sound: the player could not be started: it fires in silence"); }
}
static void MsSound(int clip, float gain)
{
    if (g_msMute || !g_msWake) return;
    LONG head = g_msPlayHead, next = (head + 1) % MSS_MIX_QUEUE;
    if (next == g_msPlayTail) { InterlockedIncrement(&g_msSoundsLost); return; }
    g_msPlays[head] = (MsPlay){clip, gain};
    InterlockedExchange(&g_msPlayHead, next); InterlockedIncrement(&g_msSounds); SetEvent(g_msWake);
}
static void MsSoundTell(HfMod* mod)         /* what the worker found, said once */
{
    LONG r = InterlockedExchange(&g_msSoundResult, 0);
    if (r < 0) HF_API(mod)->log(mod, "sound: Windows' sound output could not be opened: it fires in silence");
    else if (r > 0) HF_API(mod)->log(mod, "sound: %ld of %d files found; the player runs", (long)r - 1, MSS_CLIPS);
}
#endif
