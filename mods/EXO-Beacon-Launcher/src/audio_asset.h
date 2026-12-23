/* Original EXO audio asset playback code, MIT licensed.
 * Reads one packaged asset during load; play/stop perform no filesystem work.
 * No game callbacks, custom threads, processes, writes or global PlaySound state.
 * Microsoft WinMM docs define the owned device/header/buffer lifetime contract.
 */
#ifndef EXO_AUDIO_ASSET_H
#define EXO_AUDIO_ASSET_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>

#define EXO_AUDIO_MAX_FILE (2u * 1024u * 1024u)
#define EXO_AUDIO_MAX_BYTES 1920000u
#define EXO_AUDIO_VOICES 4u
#define EXO_AUDIO_PATH_CHARS 32768u

/* Compile-time dependency substitution is for offline tests only. */
#ifndef EXO_AUDIO_LOAD_LIBRARY
#define EXO_AUDIO_LOAD_LIBRARY LoadLibraryExW
#endif
#ifndef EXO_AUDIO_FIND_SYMBOL
#define EXO_AUDIO_FIND_SYMBOL GetProcAddress
#endif
#ifndef EXO_AUDIO_FREE_LIBRARY
#define EXO_AUDIO_FREE_LIBRARY FreeLibrary
#endif
#ifndef EXO_AUDIO_ALLOC
#define EXO_AUDIO_ALLOC malloc
#endif
#ifndef EXO_AUDIO_FREE
#define EXO_AUDIO_FREE free
#endif

enum {
    EXO_AUDIO_OK = 1,
    EXO_AUDIO_BUSY = 0,
    EXO_AUDIO_ARGUMENT = -1,
    EXO_AUDIO_IO = -2,
    EXO_AUDIO_FORMAT = -3,
    EXO_AUDIO_TOO_LARGE = -4,
    EXO_AUDIO_MEMORY = -5,
    EXO_AUDIO_API = -6,
    EXO_AUDIO_DEVICE = -7,
    EXO_AUDIO_STATE = -8
};

typedef struct { const unsigned char *samples; size_t bytes; } ExoAudioWav;
typedef MMRESULT (WINAPI *ExoAudioOpen)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX,
                                       DWORD_PTR, DWORD_PTR, DWORD);
typedef MMRESULT (WINAPI *ExoAudioHeader)(HWAVEOUT, LPWAVEHDR, UINT);
typedef MMRESULT (WINAPI *ExoAudioDevice)(HWAVEOUT);
typedef struct {
    ExoAudioOpen open;
    ExoAudioHeader prepare, write, unprepare;
    ExoAudioDevice reset, close;
} ExoAudioApi;
typedef struct {
    HWAVEOUT handle;
    WAVEHDR header;
    int prepared, submitted, faulted;
} ExoAudioVoice;
/* Zero-initialize and keep this object's address stable until close succeeds.
 * Calls must be serialized by the mod. Session lifetime storage is suitable.
 * An error can retain driver-owned storage; never overwrite or free that state.
 */
typedef struct {
    HMODULE library;
    ExoAudioApi api;
    unsigned char *file;
    ExoAudioWav wav;
    ExoAudioVoice voices[EXO_AUDIO_VOICES];
    MMRESULT last_mmresult;
    int ready;
} ExoAudio;

static inline uint32_t exo_audio_u32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static inline unsigned exo_audio_u16(const unsigned char *p) {
    return (unsigned)p[0] | (unsigned)p[1] << 8;
}

/* This intentionally accepts one fixed shipping format, not arbitrary codecs.
 * Every subtraction is guarded before forming a chunk end or reading a field. */
static inline int exo_audio_parse_wav(const unsigned char *data, size_t size,
                                    ExoAudioWav *out) {
    const unsigned char *samples = NULL;
    size_t bytes = 0, at = 12;
    int have_format = 0;
    if (out) *out = (ExoAudioWav){0};
    if (!data || !out) return EXO_AUDIO_ARGUMENT;
    if (size > EXO_AUDIO_MAX_FILE) return EXO_AUDIO_TOO_LARGE;
    if (size < 12 || memcmp(data, "RIFF", 4) || memcmp(data + 8, "WAVE", 4) ||
        exo_audio_u32(data + 4) != size - 8) return EXO_AUDIO_FORMAT;
    while (at < size) {
        if (size - at < 8) return EXO_AUDIO_FORMAT;
        const unsigned char *chunk = data + at;
        size_t length = exo_audio_u32(chunk + 4);
        at += 8;
        if (length > size - at) return EXO_AUDIO_FORMAT;
        size_t padding = length & 1u;
        if (padding > size - at - length) return EXO_AUDIO_FORMAT;
        if (!memcmp(chunk, "fmt ", 4)) {
            if (have_format || (length != 16 && length != 18) ||
                exo_audio_u16(data + at) != 1 ||
                exo_audio_u16(data + at + 2) != 2 ||
                exo_audio_u32(data + at + 4) != 48000 ||
                exo_audio_u32(data + at + 8) != 192000 ||
                exo_audio_u16(data + at + 12) != 4 ||
                exo_audio_u16(data + at + 14) != 16 ||
                (length == 18 && exo_audio_u16(data + at + 16) != 0))
                return EXO_AUDIO_FORMAT;
            have_format = 1;
        } else if (!memcmp(chunk, "data", 4)) {
            if (samples || !length || (length & 3u)) return EXO_AUDIO_FORMAT;
            if (length > EXO_AUDIO_MAX_BYTES) return EXO_AUDIO_TOO_LARGE;
            samples = data + at;
            bytes = length;
        }
        at += length + padding;
    }
    if (!have_format || !samples) return EXO_AUDIO_FORMAT;
    out->samples = samples;
    out->bytes = bytes;
    return EXO_AUDIO_OK;
}

static inline int exo_audio_resources(const ExoAudio *audio) {
    if (audio->file || audio->library) return 1;
    for (unsigned i = 0; i < EXO_AUDIO_VOICES; ++i)
        if (audio->voices[i].handle) return 1;
    return 0;
}

static inline int exo_audio_reset_voice(ExoAudio *audio, ExoAudioVoice *voice) {
    MMRESULT result = audio->api.reset(voice->handle);
    if (result != MMSYSERR_NOERROR) {
        audio->last_mmresult = result;
        voice->faulted = 1;
        return EXO_AUDIO_DEVICE;
    }
    voice->submitted = 0;
    voice->faulted = 0;
    return EXO_AUDIO_OK;
}

/* Stop affects only this mod's handles, retains prepared storage, and is safe
 * to retry. A failed reset quarantines that voice until a later successful reset. */
static inline int exo_audio_stop(ExoAudio *audio) {
    int result = EXO_AUDIO_OK;
    if (!audio) return EXO_AUDIO_ARGUMENT;
    audio->last_mmresult = MMSYSERR_NOERROR;
    for (unsigned i = 0; i < EXO_AUDIO_VOICES; ++i) {
        ExoAudioVoice *voice = &audio->voices[i];
        if (voice->handle && exo_audio_reset_voice(audio, voice) != EXO_AUDIO_OK)
            result = EXO_AUDIO_DEVICE;
    }
    return result;
}

/* Close is optional during a session. Call outside DllMain if unloading is
 * supported by the host. Failure retains all remaining handles, headers, sample
 * storage and WinMM module for retry; the ExoAudio object must remain alive. */
static inline int exo_audio_close(ExoAudio *audio) {
    int result = EXO_AUDIO_OK, retained = 0;
    if (!audio) return EXO_AUDIO_ARGUMENT;
    audio->ready = 0;
    audio->last_mmresult = MMSYSERR_NOERROR;
    for (unsigned i = 0; i < EXO_AUDIO_VOICES; ++i) {
        ExoAudioVoice *voice = &audio->voices[i];
        if (!voice->handle) continue;
        if ((voice->submitted || voice->faulted) &&
            exo_audio_reset_voice(audio, voice) != EXO_AUDIO_OK) {
            result = EXO_AUDIO_DEVICE;
            retained = 1;
            continue;
        }
        if (voice->prepared) {
            MMRESULT status = audio->api.unprepare(voice->handle, &voice->header,
                                                  sizeof(voice->header));
            if (status != MMSYSERR_NOERROR) {
                audio->last_mmresult = status;
                result = EXO_AUDIO_DEVICE;
                retained = 1;
                continue;
            }
            voice->prepared = 0;
        }
        MMRESULT status = audio->api.close(voice->handle);
        if (status != MMSYSERR_NOERROR) {
            audio->last_mmresult = status;
            result = EXO_AUDIO_DEVICE;
            retained = 1;
            continue;
        }
        *voice = (ExoAudioVoice){0};
    }
    if (retained) return result;
    EXO_AUDIO_FREE(audio->file);
    audio->file = NULL;
    audio->wav = (ExoAudioWav){0};
    if (audio->library && !EXO_AUDIO_FREE_LIBRARY(audio->library))
        return EXO_AUDIO_API;
    audio->library = NULL;
    audio->api = (ExoAudioApi){0};
    return result;
}

static inline int exo_audio_read_asset(ExoAudio *audio, const char *folder) {
    static const wchar_t suffix[] = L"\\sounds\\launcher.wav";
    wchar_t path[EXO_AUDIO_PATH_CHARS];
    size_t length = 0;
    while (length < EXO_AUDIO_PATH_CHARS && folder[length]) ++length;
    if (!length || length == EXO_AUDIO_PATH_CHARS) return EXO_AUDIO_ARGUMENT;
    int wide = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, folder, (int)length,
                                   path, (int)(EXO_AUDIO_PATH_CHARS - sizeof(suffix) / sizeof(suffix[0])));
    if (wide < 3) return EXO_AUDIO_ARGUMENT;
    int drive = ((path[0] >= L'A' && path[0] <= L'Z') ||
                 (path[0] >= L'a' && path[0] <= L'z')) && path[1] == L':' &&
                (path[2] == L'\\' || path[2] == L'/');
    int unc = path[0] == L'\\' && path[1] == L'\\';
    if (!drive && !unc) return EXO_AUDIO_ARGUMENT;
    memcpy(path + wide, suffix, sizeof(suffix));
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) return EXO_AUDIO_IO;
    LARGE_INTEGER size;
    int result = EXO_AUDIO_OK;
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0) result = EXO_AUDIO_IO;
    else if (size.QuadPart > EXO_AUDIO_MAX_FILE) result = EXO_AUDIO_TOO_LARGE;
    else if (size.QuadPart < 12) result = EXO_AUDIO_FORMAT;
    else {
        audio->file = EXO_AUDIO_ALLOC((size_t)size.QuadPart);
        if (!audio->file) result = EXO_AUDIO_MEMORY;
        else {
            DWORD read = 0;
            if (!ReadFile(file, audio->file, (DWORD)size.QuadPart, &read, NULL) ||
                read != (DWORD)size.QuadPart) result = EXO_AUDIO_IO;
            else result = exo_audio_parse_wav(audio->file, (size_t)size.QuadPart, &audio->wav);
        }
    }
    if (!CloseHandle(file) && result == EXO_AUDIO_OK) result = EXO_AUDIO_IO;
    return result;
}

static inline int exo_audio_bind(ExoAudio *audio) {
    audio->library = EXO_AUDIO_LOAD_LIBRARY(L"winmm.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!audio->library) return EXO_AUDIO_API;
    /* FARPROC and each exact WinMM signature have the same representation on
     * the supported Windows x64 ABI. memcpy avoids incompatible function casts. */
#define EXO_AUDIO_BIND(member, symbol) do { \
    FARPROC address = EXO_AUDIO_FIND_SYMBOL(audio->library, symbol); \
    _Static_assert(sizeof(audio->api.member) == sizeof(address), "WinMM pointer ABI"); \
    if (!address) return EXO_AUDIO_API; \
    memcpy(&audio->api.member, &address, sizeof(address)); \
} while (0)
    EXO_AUDIO_BIND(open, "waveOutOpen");
    EXO_AUDIO_BIND(prepare, "waveOutPrepareHeader");
    EXO_AUDIO_BIND(write, "waveOutWrite");
    EXO_AUDIO_BIND(unprepare, "waveOutUnprepareHeader");
    EXO_AUDIO_BIND(reset, "waveOutReset");
    EXO_AUDIO_BIND(close, "waveOutClose");
#undef EXO_AUDIO_BIND
    return EXO_AUDIO_OK;
}

/* Read/validate/open/prepare exactly once, before publishing the state to the
 * game callback. An already loaded state is idempotent. A partially retained
 * failed state refuses another load until exo_audio_close succeeds. */
static inline int exo_audio_load(ExoAudio *audio, const char *mod_folder_utf8) {
    if (!audio || !mod_folder_utf8) return EXO_AUDIO_ARGUMENT;
    if (audio->ready) return EXO_AUDIO_OK;
    if (exo_audio_resources(audio)) return EXO_AUDIO_STATE;
    *audio = (ExoAudio){0};
    int result = exo_audio_read_asset(audio, mod_folder_utf8);
    if (result == EXO_AUDIO_OK) result = exo_audio_bind(audio);
    if (result == EXO_AUDIO_OK) {
        const WAVEFORMATEX format = {WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0};
        for (unsigned i = 0; i < EXO_AUDIO_VOICES; ++i) {
            ExoAudioVoice *voice = &audio->voices[i];
            HWAVEOUT opened = NULL;
            MMRESULT status = audio->api.open(&opened, WAVE_MAPPER, &format,
                                              0, 0, CALLBACK_NULL);
            if (status == MMSYSERR_NOERROR) {
                voice->handle = opened;
                voice->header.lpData = (LPSTR)audio->wav.samples;
                voice->header.dwBufferLength = (DWORD)audio->wav.bytes;
                status = audio->api.prepare(voice->handle, &voice->header, sizeof(voice->header));
                if (status == MMSYSERR_NOERROR) voice->prepared = 1;
            }
            if (status != MMSYSERR_NOERROR) {
                audio->last_mmresult = status;
                result = EXO_AUDIO_DEVICE;
                break;
            }
        }
    }
    if (result != EXO_AUDIO_OK) {
        MMRESULT failure = audio->last_mmresult;
        (void)exo_audio_close(audio);
        audio->last_mmresult = failure;
        return result;
    }
    audio->ready = 1;
    return EXO_AUDIO_OK;
}

/* No backlog: play once in the first free owned voice, otherwise return BUSY.
 * WHDR_DONE is the documented completion signal with CALLBACK_NULL. A failed
 * write quarantines its header until stop/close successfully resets that voice. */
static inline int exo_audio_play(ExoAudio *audio) {
    unsigned usable = 0;
    if (!audio) return EXO_AUDIO_ARGUMENT;
    if (!audio->ready) return EXO_AUDIO_STATE;
    for (unsigned i = 0; i < EXO_AUDIO_VOICES; ++i) {
        ExoAudioVoice *voice = &audio->voices[i];
        if (voice->faulted) continue;
        ++usable;
        const volatile WAVEHDR *header = &voice->header;
        if (voice->submitted && !(header->dwFlags & WHDR_DONE)) continue;
        voice->submitted = 1;
        MMRESULT status = audio->api.write(voice->handle, &voice->header, sizeof(voice->header));
        if (status != MMSYSERR_NOERROR) {
            audio->last_mmresult = status;
            voice->faulted = 1;
            return EXO_AUDIO_DEVICE;
        }
        audio->last_mmresult = MMSYSERR_NOERROR;
        return EXO_AUDIO_OK;
    }
    if (!usable) return EXO_AUDIO_DEVICE;
    audio->last_mmresult = MMSYSERR_NOERROR;
    return EXO_AUDIO_BUSY;
}

#endif
