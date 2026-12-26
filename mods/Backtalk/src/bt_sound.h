/* B/AR-23 Backtalk: its shots (sounds\*.wav in the mod's folder: port/shoulder-turret-model/sound/make_open.py, the Liberator's own
 * recordings remixed). The player is the Impaler's (imp_sound.h, proven in game) cut down: through Windows, not the game's sound engine, so
 * only this machine hears it, it has no place in the world, and BT_SOUND_VOLUME is its slider. A worker thread mixes 20 ms at a time; the
 * game thread only puts a line in a queue and never waits. */
#ifndef BT_SOUND_H
#define BT_SOUND_H
#include <mmsystem.h>
#include "hd2_volume.h"      /* the game's own volume sliders */
#include <stdlib.h>
#include <wchar.h>
#define BT_SHOTS 6
#define BT_TAILS 2
#define BT_CLIPS (BT_SHOTS + BT_TAILS)
#define BT_MIX_RATE 44100
#define BT_MIX_VOICES 16
#define BT_MIX_BLOCK 882                    /* 20 ms */
#define BT_MIX_BUFFERS 3
#define BT_MIX_QUEUE 32
typedef struct { const uint8_t* data; uint32_t frames; int stride; float rate; } BtClip;
typedef struct { int clip; double at; float gain; } BtVoice;        /* clip < 0: free */
typedef struct { int clip; float gain; } BtPlay;
typedef MMRESULT (WINAPI* BtWaveOpen)(HWAVEOUT*, UINT, const WAVEFORMATEX*, DWORD_PTR, DWORD_PTR, DWORD);
typedef MMRESULT (WINAPI* BtWaveHead)(HWAVEOUT, WAVEHDR*, UINT);
static BtClip g_btClips[BT_CLIPS];
static BtPlay g_btPlays[BT_MIX_QUEUE]; static volatile LONG g_btPlayHead, g_btPlayTail;
static HANDLE g_btWake; static int g_btMute; static wchar_t g_btFolder[1024];
static volatile LONG g_btSoundResult, g_btSounds, g_btSoundsLost;

/* the samples of a 16-bit PCM WAV; 0: not such a file */
static int BtWav(const uint8_t* f, size_t size, size_t* at, size_t* bytes, int* channels, int* rate)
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
static int BtClipLoad(BtClip* c, const wchar_t* path)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return 0;
    DWORD size = GetFileSize(file, NULL), got = 0; size_t at = 0, bytes = 0; int channels = 0, rate = 0;
    uint8_t* data = size >= 44 && size <= 4u << 20 ? malloc(size) : NULL;
    if (data && ReadFile(file, data, size, &got, NULL) && got == size && BtWav(data, size, &at, &bytes, &channels, &rate))
    { c->stride = 2 * channels; c->frames = (uint32_t)(bytes / (size_t)c->stride); c->rate = (float)rate / BT_MIX_RATE; c->data = data + at; }
    else free(data);
    CloseHandle(file);
    return c->data != NULL;
}
static void BtVoiceStart(BtVoice* v, const BtPlay* p)
{
    if (p->clip < 0 || p->clip >= BT_CLIPS || g_btClips[p->clip].data == NULL || g_btClips[p->clip].frames < 2 || !(p->gain > 0)) return;
    for (int i = 0; i < BT_MIX_VOICES; i++) if (v[i].clip < 0) { v[i].clip = p->clip; v[i].at = 0; v[i].gain = p->gain < 2.0f ? p->gain : 2.0f; return; }
    InterlockedIncrement(&g_btSoundsLost);
}
static int BtMix(BtVoice* voices, int16_t* out, float master)
{
    float sum[BT_MIX_BLOCK]; int active = 0;
    memset(sum, 0, sizeof sum);
    for (int n = 0; n < BT_MIX_VOICES; n++)
    {
        BtVoice* v = &voices[n];
        if (v->clip < 0) continue;
        const BtClip* c = &g_btClips[v->clip];
        for (int i = 0; i < BT_MIX_BLOCK; i++)
        {
            if (!(v->at + 1.0 < (double)c->frames)) { v->clip = -1; break; }
            uint32_t k = (uint32_t)v->at; float f = (float)(v->at - (double)k); int16_t a, b;
            memcpy(&a, c->data + (size_t)k * (size_t)c->stride, 2); memcpy(&b, c->data + ((size_t)k + 1) * (size_t)c->stride, 2);
            sum[i] += ((float)a + ((float)b - (float)a) * f) * v->gain; v->at += (double)c->rate;
        }
        active += v->clip >= 0;
    }
    for (int i = 0; i < BT_MIX_BLOCK; i++)
    {
        float x = sum[i] * master / 32768.0f, a = fabsf(x);
        if (a > 0.7f) a = 0.7f + 0.3f * tanhf((a - 0.7f) / 0.3f);       /* soft at the top, never a crack */
        out[i] = (int16_t)((x < 0 ? -a : a) * 32767.0f);
    }
    return active;
}
static DWORD WINAPI BtSoundThread(void* unused)
{
    static BtVoice voices[BT_MIX_VOICES]; static WAVEHDR heads[BT_MIX_BUFFERS]; static int16_t block[BT_MIX_BUFFERS][BT_MIX_BLOCK];
    HMODULE winmm = LoadLibraryA("winmm.dll"); HWAVEOUT out = NULL; HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL); int found = 0, active = 0;
    BtWaveOpen open = winmm ? (BtWaveOpen)(void*)GetProcAddress(winmm, "waveOutOpen") : NULL;
    BtWaveHead prepare = winmm ? (BtWaveHead)(void*)GetProcAddress(winmm, "waveOutPrepareHeader") : NULL, write = winmm ? (BtWaveHead)(void*)GetProcAddress(winmm, "waveOutWrite") : NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, BT_MIX_RATE, BT_MIX_RATE * 2, 2, 16, 0};
    int ready = open && prepare && write && done && open(&out, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR;
    (void)unused;
    for (int i = 0; ready && i < BT_MIX_BUFFERS; i++) { heads[i].lpData = (LPSTR)block[i]; heads[i].dwBufferLength = sizeof block[i]; ready = prepare(out, &heads[i], sizeof heads[i]) == MMSYSERR_NOERROR; }
    for (int i = 0; i < BT_MIX_VOICES; i++) voices[i].clip = -1;
    for (int i = 0; ready && i < BT_CLIPS; i++)
    {
        wchar_t path[1200];
        if (i < BT_SHOTS) _snwprintf(path, 1200, L"%ls\\sounds\\shot_%d.wav", g_btFolder, i); else _snwprintf(path, 1200, L"%ls\\sounds\\tail_%d.wav", g_btFolder, i - BT_SHOTS);
        path[1199] = 0; found += BtClipLoad(&g_btClips[i], path);
    }
    InterlockedExchange(&g_btSoundResult, ready ? 1 + found : -1);
    if (!ready) return 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);     /* a late block is a click */
    for (;;)
    {
        HANDLE events[2] = {g_btWake, done};
        WaitForMultipleObjects(2, events, FALSE, INFINITE);
        for (LONG tail = g_btPlayTail; tail != g_btPlayHead;) { BtVoiceStart(voices, &g_btPlays[tail]); active = 1; tail = (tail + 1) % BT_MIX_QUEUE; InterlockedExchange(&g_btPlayTail, tail); }
        for (int i = 0; active && i < BT_MIX_BUFFERS; i++)
            if (!(heads[i].dwFlags & WHDR_INQUEUE)) { active = BtMix(voices, block[i], BT_SOUND_VOLUME * Hd2Volume()) > 0; write(out, &heads[i], sizeof heads[i]); }
    }
}
/* Once, when a Backtalk is first put on: the files are read before the first shot needs them. */
static void BtSoundStart(HfMod* mod)
{
    const HfApi* hf = HF_API(mod); HANDLE thread = NULL; const char* folder;
    if (!BT_OWN_SOUNDS || g_btMute || g_btWake) return;
    if (hf->mod_folder != NULL && (folder = hf->mod_folder(mod)) != NULL && MultiByteToWideChar(CP_UTF8, 0, folder, -1, g_btFolder, 1024) > 0 && (g_btWake = CreateEventW(NULL, FALSE, FALSE, NULL)) != NULL)
        thread = CreateThread(NULL, 0, BtSoundThread, NULL, 0, NULL);
    if (thread) CloseHandle(thread); else { g_btMute = 1; hf->log(mod, "sound: the player could not be started: it fires in silence"); }
}
static void BtSound(int clip, float gain)
{
    if (g_btMute || !g_btWake) return;
    LONG head = g_btPlayHead, next = (head + 1) % BT_MIX_QUEUE;
    if (next == g_btPlayTail) { InterlockedIncrement(&g_btSoundsLost); return; }
    g_btPlays[head] = (BtPlay){clip, gain};
    InterlockedExchange(&g_btPlayHead, next); InterlockedIncrement(&g_btSounds); SetEvent(g_btWake);
}
static void BtSoundTell(HfMod* mod)         /* what the worker found, said once */
{
    LONG r = InterlockedExchange(&g_btSoundResult, 0);
    if (r < 0) HF_API(mod)->log(mod, "sound: Windows' sound output could not be opened: it fires in silence");
    else if (r > 0) HF_API(mod)->log(mod, "sound: %ld of %d files found; the player runs", (long)r - 1, BT_CLIPS);
}
#endif
