/*
 * Sound effects: WAV files embedded as RCDATA resources, decoded once into 16-bit mono
 * at 22050 Hz, then mixed in software by a dedicated thread that feeds winmm waveOut.
 *
 * Per sound there is a small fixed voice pool (as in the original AudioPlayer pools):
 * replaying a sound whose pool is busy restarts its oldest voice. If no audio device is
 * present the game simply runs silent.
 */
#include "runny.h"
#include <mmsystem.h>

#define MIX_RATE     22050
#define MIX_FRAMES   256          /* ~11.6 ms per buffer */
#define MIX_BUFFERS  4
#define MAX_VOICES   12
#define SFX_VOLUME   180          /* 0.7 * 256 */
#define MAX_SFX_SAMPLES (MIX_RATE * 4)

typedef struct { int16_t *pcm; int len; int pool; int cursor; } Sound;
typedef struct { int sound; int pos; bool active; } Voice;

static Sound s_sounds[SFX_COUNT];
static Voice s_voices[MAX_VOICES];
static SRWLOCK s_lock = SRWLOCK_INIT;
static HWAVEOUT s_wave;
static WAVEHDR s_hdr[MIX_BUFFERS];
static int16_t s_buf[MIX_BUFFERS][MIX_FRAMES];
static HANDLE s_event, s_thread;
static volatile LONG s_quit;
static volatile LONG s_enabled = 1;
static bool s_ready;

/* ---------------------------------------------------------------- WAV decoding */

static uint32_t rd32(const u8 *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t rd16(const u8 *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

/* Decodes PCM 8/16-bit, mono/stereo, any sane rate into 16-bit mono @ MIX_RATE. */
static bool decode_wav(const u8 *data, size_t size, Sound *out)
{
    if (!data || size < 12 || memcmp(data, "RIFF", 4) != 0 || memcmp(data + 8, "WAVE", 4) != 0) return false;
    size_t riff_end = (size_t)rd32(data + 4) + 8;
    if (riff_end > size) riff_end = size;

    uint16_t fmt_tag = 0, channels = 0, bits = 0;
    uint32_t rate = 0;
    const u8 *pcm = NULL;
    size_t pcm_bytes = 0;

    size_t off = 12;
    while (off + 8 <= riff_end) {
        uint32_t csize = rd32(data + off + 4);
        size_t body = off + 8;
        if (csize > riff_end - body) break;              /* chunk runs past the end */
        if (memcmp(data + off, "fmt ", 4) == 0 && csize >= 16) {
            fmt_tag = rd16(data + body);
            channels = rd16(data + body + 2);
            rate = rd32(data + body + 4);
            bits = rd16(data + body + 14);
        } else if (memcmp(data + off, "data", 4) == 0) {
            pcm = data + body;
            pcm_bytes = csize;
        }
        off = body + csize + (csize & 1u);
    }
    if (fmt_tag != 1 || !pcm || (channels != 1 && channels != 2) || (bits != 8 && bits != 16) ||
        rate < 4000 || rate > 192000)
        return false;

    size_t frame_bytes = (size_t)channels * (bits / 8u);
    size_t in_frames = pcm_bytes / frame_bytes;
    if (in_frames == 0) return false;
    uint64_t out_frames64 = ((uint64_t)in_frames * MIX_RATE) / rate;
    if (out_frames64 == 0) return false;
    if (out_frames64 > MAX_SFX_SAMPLES) out_frames64 = MAX_SFX_SAMPLES;
    int out_frames = (int)out_frames64;

    int16_t *dst = (int16_t *)HeapAlloc(GetProcessHeap(), 0, (size_t)out_frames * sizeof(int16_t));
    if (!dst) return false;
    for (int i = 0; i < out_frames; i++) {
        size_t src = (size_t)(((uint64_t)i * rate) / MIX_RATE);
        if (src >= in_frames) src = in_frames - 1;
        const u8 *f = pcm + src * frame_bytes;
        int acc = 0;
        for (int c = 0; c < channels; c++) {
            int s = (bits == 16) ? (int)(int16_t)rd16(f + c * 2) : ((int)f[c] - 128) << 8;
            acc += s;
        }
        dst[i] = (int16_t)(acc / channels);
    }
    out->pcm = dst;
    out->len = out_frames;
    return true;
}

/* ---------------------------------------------------------------- mixer */

static void mix(int16_t *out, int frames)
{
    int acc[MIX_FRAMES];
    memset(acc, 0, sizeof(int) * (size_t)frames);
    if (s_enabled) {
        AcquireSRWLockExclusive(&s_lock);
        for (int v = 0; v < MAX_VOICES; v++) {
            Voice *vo = &s_voices[v];
            if (!vo->active) continue;
            const Sound *s = &s_sounds[vo->sound];
            int n = s->len - vo->pos;
            if (n > frames) n = frames;
            for (int i = 0; i < n; i++) acc[i] += s->pcm[vo->pos + i];
            vo->pos += n;
            if (vo->pos >= s->len) vo->active = false;
        }
        ReleaseSRWLockExclusive(&s_lock);
    }
    for (int i = 0; i < frames; i++) {
        int v = (acc[i] * SFX_VOLUME) >> 8;
        out[i] = (int16_t)clampi(v, -32768, 32767);
    }
}

static DWORD WINAPI audio_thread(LPVOID arg)
{
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    for (int b = 0; b < MIX_BUFFERS; b++) {
        mix(s_buf[b], MIX_FRAMES);
        waveOutWrite(s_wave, &s_hdr[b], sizeof(WAVEHDR));
    }
    while (!InterlockedCompareExchange(&s_quit, 0, 0)) {
        WaitForSingleObject(s_event, 50);
        for (int b = 0; b < MIX_BUFFERS; b++) {
            if (InterlockedCompareExchange(&s_quit, 0, 0)) break;
            if (s_hdr[b].dwFlags & WHDR_DONE) {
                s_hdr[b].dwFlags &= ~(DWORD)WHDR_DONE;
                mix(s_buf[b], MIX_FRAMES);
                waveOutWrite(s_wave, &s_hdr[b], sizeof(WAVEHDR));
            }
        }
    }
    return 0;
}

void audio_init(HINSTANCE inst)
{
    static const int pools[SFX_COUNT] = {2, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    bool any = false;
    for (int i = 0; i < SFX_COUNT; i++) {
        s_sounds[i].pool = pools[i];
        HRSRC r = FindResourceW(inst, MAKEINTRESOURCEW(101 + i), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
        if (!r) continue;
        DWORD size = SizeofResource(inst, r);
        HGLOBAL g = LoadResource(inst, r);
        const u8 *data = g ? (const u8 *)LockResource(g) : NULL;
        if (data && size > 0 && decode_wav(data, size, &s_sounds[i])) any = true;
    }
    if (!any) return;

    WAVEFORMATEX wf = {0};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 1;
    wf.nSamplesPerSec = MIX_RATE;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2;
    wf.nAvgBytesPerSec = MIX_RATE * 2;

    s_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!s_event) return;
    if (waveOutOpen(&s_wave, WAVE_MAPPER, &wf, (DWORD_PTR)s_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(s_event);
        s_event = NULL;
        return;
    }
    for (int b = 0; b < MIX_BUFFERS; b++) {
        s_hdr[b].lpData = (LPSTR)s_buf[b];
        s_hdr[b].dwBufferLength = sizeof s_buf[b];
        waveOutPrepareHeader(s_wave, &s_hdr[b], sizeof(WAVEHDR));
    }
    s_thread = CreateThread(NULL, 64 * 1024, audio_thread, NULL, 0, NULL);
    if (!s_thread) {
        for (int b = 0; b < MIX_BUFFERS; b++) waveOutUnprepareHeader(s_wave, &s_hdr[b], sizeof(WAVEHDR));
        waveOutClose(s_wave);
        CloseHandle(s_event);
        s_event = NULL;
        return;
    }
    s_ready = true;
}

void audio_shutdown(void)
{
    if (s_ready) {
        InterlockedExchange(&s_quit, 1);
        SetEvent(s_event);
        WaitForSingleObject(s_thread, 2000);
        CloseHandle(s_thread);
        waveOutReset(s_wave);
        for (int b = 0; b < MIX_BUFFERS; b++) waveOutUnprepareHeader(s_wave, &s_hdr[b], sizeof(WAVEHDR));
        waveOutClose(s_wave);
        CloseHandle(s_event);
        s_ready = false;
    }
    for (int i = 0; i < SFX_COUNT; i++) {
        if (s_sounds[i].pcm) HeapFree(GetProcessHeap(), 0, s_sounds[i].pcm);
        s_sounds[i].pcm = NULL;
        s_sounds[i].len = 0;
    }
}

void audio_play(SfxId id)
{
    if (!s_ready || !s_enabled || (int)id < 0 || id >= SFX_COUNT || !s_sounds[id].pcm) return;
    AcquireSRWLockExclusive(&s_lock);
    Sound *s = &s_sounds[id];
    /* Find this sound's voices; restart the one at the pool cursor (like the original). */
    int mine[MAX_VOICES], n = 0, free_slot = -1;
    for (int v = 0; v < MAX_VOICES; v++) {
        if (s_voices[v].active && s_voices[v].sound == (int)id) mine[n++] = v;
        else if (!s_voices[v].active && free_slot < 0) free_slot = v;
    }
    int slot;
    if (n < s->pool && free_slot >= 0) slot = free_slot;
    else if (n > 0) slot = mine[s->cursor % n];
    else slot = -1;
    s->cursor = (s->cursor + 1) % (s->pool > 0 ? s->pool : 1);
    if (slot >= 0) s_voices[slot] = (Voice){(int)id, 0, true};
    ReleaseSRWLockExclusive(&s_lock);
}

void audio_stop_all(void)
{
    AcquireSRWLockExclusive(&s_lock);
    for (int v = 0; v < MAX_VOICES; v++) s_voices[v].active = false;
    ReleaseSRWLockExclusive(&s_lock);
}

void audio_set_enabled(bool on)
{
    InterlockedExchange(&s_enabled, on ? 1 : 0);
    if (!on) audio_stop_all();
}
