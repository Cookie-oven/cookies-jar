/* PLAS-3 Cerberus 0.7.0: the overheat's own sounds (2026-12-21; the user: "explosion sound and maybe a lead up to it").
 *   sounds\cerb_lead.wav  the build-up: from White Heat (68 of 90) to the lock, 2.2 s of held fire. Its place in the file follows the
 *                         heat, so it is always at its top when the gun is; let go and it winds down (slower, lower, gone in 0.35 s).
 *   sounds\cerb_boom.wav  the explosion, at every lock of yours: it cuts the build-up off. 0.7.5: a teammate's too, by the distance
 *                         (CsFar), beside whatever yours is doing.
 * Both from port\plasma-minigun-model\sound\make_overheat.py. Played through Windows, not the game's sound engine, with the Hydra's
 * mixer (hy_sound.h, heard in game): only this machine hears them, the game's sliders count (hd2_volume.h), on top of our own (CERB_LEAD_VOLUME and
 * CERB_BOOM_VOLUME). 0.6.0 wrote an event of our bank into the nova's explosion row instead; the row it was made from has no sound
 * at all there, and nobody could say it was ever played: taken out again.
 * The game thread only leaves numbers (where the build-up should be, how many explosions there were); a worker thread mixes 20 ms at a
 * time. The build-up stops by itself when the game thread has said nothing for CS_STALE_MS (a loading screen, a hang). */
#ifndef CERB_SOUND_H
#define CERB_SOUND_H
#include <mmsystem.h>
#include "hd2_volume.h"      /* the game's own volume sliders */
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

enum { CS_LEAD, CS_BOOM, CS_COUNT };
static const char* const kCsNames[CS_COUNT] = {"cerb_lead", "cerb_boom"};
#define CS_RATE 44100
#define CS_BLOCK 882               /* 20 ms */
#define CS_BUFFERS 3
#define CS_STALE_MS 300u
#define CS_SHOT_GAP 0.17f          /* seconds without a round (they come every 0.1): the trigger is let go */
#define CS_IN (1.0f / (0.04f * CS_RATE))        /* the build-up's gain a sample: in over 40 ms, */
#define CS_DOWN (1.0f / (0.35f * CS_RATE))      /* wound down over 350, */
#define CS_CUT (1.0f / (0.03f * CS_RATE))       /* cut off by the explosion over 30 */
typedef struct CsClip { const unsigned char* data; uint32_t frames; int stride; float rate; } CsClip;
typedef struct CsMixer { struct { double at; float gain; int cut; } lead; double boom; LONG booms; double mate; float mateGain; LONG mates; } CsMixer;      /* boom, mate < 0: none */
static CsClip g_csClips[CS_COUNT];
static HANDLE g_csWake;
static volatile LONG g_csLead, g_csBooms, g_csFars, g_csResult, g_csRefused;      /* lead: 0 off, else 1 + the milliseconds into the file; fars: teammates' explosions x 1024 + the last one's gain in thousandths */
static volatile LONG64 g_csBeat;
static wchar_t g_csFolder[1024];
static int g_csFailed;

static ULONGLONG CsRealNow(void) { return GetTickCount64(); }
static ULONGLONG (*CsNow)(void) = CsRealNow;                            /* the bench swaps it */

/* Seconds into the build-up for this heat, or -1: silent. */
static float CsWant(float heat, float sinceShot, int locked, int holding)
{
    const float a_second = CERB_RPM / 60.0f;
    if (locked || !holding || !(heat >= CERB_WHITE_HEAT) || !(sinceShot < CS_SHOT_GAP)) return -1.0f;
    float into = sinceShot > 0.0f ? sinceShot * a_second : 0.0f;       /* between two rounds */
    return (heat - CERB_WHITE_HEAT + (into < 1.0f ? into : 1.0f)) / a_second;
}

/* the samples (`at`, `bytes`), channels and rate of a 16-bit PCM WAV file; 0: not such a file */
static int CsWav(const unsigned char* f, size_t size, size_t* at, size_t* bytes, int* channels, int* rate)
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
static void CsLoad(CsClip* c, const char* name)
{
    wchar_t path[1200], wide[64];
    if (MultiByteToWideChar(CP_UTF8, 0, name, -1, wide, 64) <= 0) return;
    _snwprintf(path, 1200, L"%ls\\sounds\\%ls.wav", g_csFolder, wide); path[1199] = 0;
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD size = GetFileSize(file, NULL), got = 0;
    unsigned char* data = size >= 44 && size <= 8u * 1024u * 1024u ? malloc(size) : NULL;
    size_t at = 0, bytes = 0; int channels = 0, rate = 0;
    if (data && ReadFile(file, data, size, &got, NULL) && got == size && CsWav(data, size, &at, &bytes, &channels, &rate))
    {   /* kept for the session: the mixer plays straight from it (the first channel) */
        c->stride = 2 * channels; c->frames = (uint32_t)(bytes / (size_t)c->stride); c->rate = (float)rate / (float)CS_RATE; c->data = data + at;
    }
    else free(data);
    CloseHandle(file);
}
static float CsSoftClip(float x)
{
    float a = fabsf(x);
    if (!(a > 0.8f)) return x == x ? x : 0.0f;
    a = 0.8f + 0.19f * tanhf((a - 0.8f) / 0.19f);
    return x < 0.0f ? -a : a;
}
static float CsSample(const CsClip* c, uint32_t k) { int16_t s; memcpy(&s, c->data + (size_t)k * (size_t)c->stride, 2); return (float)s; }
static float CsAt(const CsClip* c, double at) { uint32_t k = (uint32_t)at; float a = CsSample(c, k); return a + (CsSample(c, k + 1) - a) * (float)(at - (double)k); }
static void CsReset(CsMixer* m) { memset(m, 0, sizeof *m); m->boom = m->mate = -1.0; }
/* One block. Returns whether anything still sounds. */
static int CsMix(CsMixer* m, int16_t* out)
{
    const LONG booms = InterlockedCompareExchange(&g_csBooms, 0, 0);     /* before the build-up: that was told to stop before this was counted */
    LONG want = InterlockedCompareExchange(&g_csLead, 0, 0); const ULONGLONG beat = (ULONGLONG)InterlockedCompareExchange64(&g_csBeat, 0, 0);
    if (beat == 0 || CsNow() > beat + CS_STALE_MS) want = 0;
    if (booms != m->booms) { m->booms = booms; m->boom = 0.0; m->lead.cut = 1; want = 0; }
    const LONG fars = InterlockedCompareExchange(&g_csFars, 0, 0); if (fars != m->mates) { m->mates = fars; m->mate = 0.0; m->mateGain = (float)(fars & 1023) * 0.001f; }
    float sum[CS_BLOCK]; memset(sum, 0, sizeof sum);
    const CsClip *l = &g_csClips[CS_LEAD], *b = &g_csClips[CS_BOOM];
    if (l->data && l->frames >= 2 && (want > 0 || m->lead.gain > 0.0f))
    {
        const double place = (double)(want - 1) * 0.001 * CS_RATE;       /* in 44.1 kHz samples */
        if (want > 0 && !(m->lead.gain > 0.0f)) m->lead.at = place * (double)l->rate;
        if (want > 0) m->lead.cut = 0;
        double off = want > 0 ? place - m->lead.at / (double)l->rate : 0.0, speed = 1.0;      /* it runs by itself; over 0.12 s from the heat it hurries or waits a little */
        if (fabs(off) > 0.12 * CS_RATE) speed = off > 0.0 ? 1.15 : 0.85;
        const int astray = want > 0 && fabs(off) > 0.35 * CS_RATE;           /* single rounds near the top: a short fade, then again from where the heat is */
        if (astray) m->lead.cut = 1;
        for (int i = 0; i < CS_BLOCK; i++)
        {
            m->lead.gain = want > 0 && !astray ? fminf(1.0f, m->lead.gain + CS_IN) : fmaxf(0.0f, m->lead.gain - (m->lead.cut ? CS_CUT : CS_DOWN));
            if (!(m->lead.at + 1.0 < (double)l->frames)) { m->lead.gain = 0.0f; break; }      /* past its end (the file fades there): silent until the heat is back inside it */
            sum[i] += CsAt(l, m->lead.at) * m->lead.gain * CERB_LEAD_VOLUME;
            m->lead.at += (double)l->rate * (want > 0 || m->lead.cut ? speed : 0.55 + 0.45 * (double)m->lead.gain);
        }
    }
    if (m->boom >= 0.0 && !(b->data && b->frames >= 2)) m->boom = -1.0;
    for (int i = 0; i < CS_BLOCK && m->boom >= 0.0; i++)
    {
        if (!(m->boom + 1.0 < (double)b->frames)) { m->boom = -1.0; break; }
        sum[i] += CsAt(b, m->boom) * CERB_BOOM_VOLUME; m->boom += (double)b->rate;
    }
    if (m->mate >= 0.0 && !(b->data && b->frames >= 2)) m->mate = -1.0;
    for (int i = 0; i < CS_BLOCK && m->mate >= 0.0; i++)
    {
        if (!(m->mate + 1.0 < (double)b->frames)) { m->mate = -1.0; break; }
        sum[i] += CsAt(b, m->mate) * CERB_BOOM_VOLUME * m->mateGain; m->mate += (double)b->rate;
    }
    const float player = Hd2Volume();          /* the game's own sliders */
    for (int i = 0; i < CS_BLOCK; i++) out[i] = (int16_t)(CsSoftClip(sum[i] * player / 32768.0f) * 32767.0f);
    return want > 0 || m->lead.gain > 0.0f || m->boom >= 0.0 || m->mate >= 0.0;
}
typedef MMRESULT (WINAPI* CsWaveOpen)(HWAVEOUT* out, UINT device, const WAVEFORMATEX* format, DWORD_PTR callback, DWORD_PTR instance, DWORD flags);
typedef MMRESULT (WINAPI* CsWaveHeader)(HWAVEOUT out, WAVEHDR* header, UINT size);
static DWORD WINAPI CsThread(void* unused)
{
    (void)unused;
    static CsMixer mixer; static WAVEHDR headers[CS_BUFFERS]; static int16_t block[CS_BUFFERS][CS_BLOCK];
    HMODULE winmm = LoadLibraryA("winmm.dll");
    CsWaveOpen open = winmm ? (CsWaveOpen)(void*)GetProcAddress(winmm, "waveOutOpen") : NULL;
    CsWaveHeader prepare = winmm ? (CsWaveHeader)(void*)GetProcAddress(winmm, "waveOutPrepareHeader") : NULL;
    CsWaveHeader write = winmm ? (CsWaveHeader)(void*)GetProcAddress(winmm, "waveOutWrite") : NULL;
    HANDLE done = CreateEventW(NULL, FALSE, FALSE, NULL);
    HWAVEOUT out = NULL;
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, CS_RATE, CS_RATE * 2, 2, 16, 0};
    int ready = open && prepare && write && done && open(&out, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR;
    for (int i = 0; ready && i < CS_BUFFERS; i++)
    {
        headers[i].lpData = (LPSTR)block[i]; headers[i].dwBufferLength = sizeof block[i];
        ready = prepare(out, &headers[i], sizeof headers[i]) == MMSYSERR_NOERROR;
    }
    int found = 0;
    CsReset(&mixer);
    if (ready) for (int i = 0; i < CS_COUNT; i++) { CsLoad(&g_csClips[i], kCsNames[i]); found += g_csClips[i].data != NULL; }
    InterlockedExchange(&g_csResult, ready ? 1 + found : -1);
    if (!ready) return 0;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);      /* a late buffer is a click */
    int active = 0;
    for (;;)
    {
        HANDLE events[2] = {g_csWake, done};
        DWORD why = WaitForMultipleObjects(2, events, FALSE, INFINITE);
        if (why == WAIT_FAILED) { Sleep(20); continue; }
        if (why == WAIT_OBJECT_0) active = 1;
        for (int i = 0; active && i < CS_BUFFERS; i++)
        {
            if (headers[i].dwFlags & WHDR_INQUEUE) continue;
            active = CsMix(&mixer, block[i]);
            if (write(out, &headers[i], sizeof headers[i]) != MMSYSERR_NOERROR) { InterlockedExchange(&g_csRefused, 1); active = 0; }
        }
    }
}
/* starts the worker once; 0: no sounds this session */
static int CsRealStart(const HfApi* hf, HfMod* mod)
{
    if (g_csWake) return 1;
    if (g_csFailed) return 0;
    const char* folder = hf->size >= offsetof(HfApi, mod_folder) + sizeof hf->mod_folder && hf->mod_folder ? hf->mod_folder(mod) : NULL;
    HANDLE thread = NULL;
    if (folder && MultiByteToWideChar(CP_UTF8, 0, folder, -1, g_csFolder, 1024) > 0 && (g_csWake = CreateEventW(NULL, FALSE, FALSE, NULL)) != NULL)
        thread = CreateThread(NULL, 0, CsThread, NULL, 0, NULL);
    if (!thread)
    {
        g_csFailed = 1; if (g_csWake) { CloseHandle(g_csWake); g_csWake = NULL; }
        hf->log(mod, "overheat sounds: the player could not be started (error %lu): silent this session", GetLastError());
        return 0;
    }
    CloseHandle(thread);
    return 1;
}
static int (*CsStart)(const HfApi* hf, HfMod* mod) = CsRealStart;        /* the bench swaps it: no thread, no device */
/* A teammate's explosion, metres away. The game thread. */
static void CsFar(HfMod* mod, float metres)
{
    static int lines; const HfApi* hf = HF_API(mod);
    if (!CERB_OVERHEAT_SOUND || !CERB_MATE_BOOM) return;
    const float gain = metres >= 0.0f && metres < 1e5f ? 1.0f / (1.0f + metres / 12.0f) : 0.0f;
    const int can = gain > 0.06f && CsStart(hf, mod);
    if (can) { InterlockedExchange(&g_csFars, (LONG)((((ULONG)g_csFars >> 10) + 1u) << 10 | (ULONG)(gain * 1000.0f))); if (g_csWake) SetEvent(g_csWake); }
    if (lines++ < 20) hf->log(mod, "overheat sound: a teammate's explosion %.0f m away: %s", (double)metres, can ? "played" : gain > 0.06f ? "none, the player is not running" : "too far to hear");
}
/* The game thread, every update of the heat. Never waits. holding: the Cerberus is in your hands (the player starts then, so its files
 * are in long before the first build-up); boom: a lock has just begun. */
static void CsTick(HfMod* mod, float heat, float sinceShot, int locked, int holding, int boom)
{
    static int saidRefused, lines, booms, on; const HfApi* hf = HF_API(mod);
    if (!CERB_OVERHEAT_SOUND) return;
    static float last; static ULONGLONG rose; const ULONGLONG now = CsNow();
    if (heat > last) rose = now;      /* by the real clock: the game may go on updating with its own standing still */
    last = heat;
    const float want = now <= rose + CS_STALE_MS ? CsWant(heat, sinceShot, locked, holding) : -1.0f; int can = holding || boom ? CsStart(hf, mod) : 0;
    InterlockedExchange(&g_csLead, can && want >= 0.0f ? 1 + (LONG)(want * 1000.0f) : 0);
    if (can && want >= 0.0f) InterlockedExchange64(&g_csBeat, (LONG64)now);
    if (can && boom) InterlockedIncrement(&g_csBooms);
    if (can && (boom || want >= 0.0f) && g_csWake) SetEvent(g_csWake);
    if (boom && booms++ < 40) hf->log(mod, "overheat sound: %s", can ? "explosion" : "none, the player is not running");
    if ((want >= 0.0f) != on) { on = !on; if (lines++ < 20) hf->log(mod, "overheat sound: build-up %s at %.0f heat", on ? "on" : boom ? "cut by the lock" : "off", (double)heat); }
    LONG r = InterlockedExchange(&g_csResult, 0);
    if (r < 0) hf->log(mod, "overheat sounds: Windows' sound output could not be opened: silent this session");
    else if (r > 0) hf->log(mod, "overheat sounds: %ld of %d files found in the mod's sounds folder; the mixer runs", r - 1, CS_COUNT);
    if (InterlockedExchange(&g_csRefused, 0) && !saidRefused) { saidRefused = 1; hf->log(mod, "overheat sounds: Windows would not play one (no sound device?)"); }
}
#endif
