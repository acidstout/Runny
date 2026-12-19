/*
 * Audio: classic 8-bit sound. Everything is synthesized at startup by a tiny chip-style
 * synthesizer (pulse waves with 50/25/12.5 % duty, a 4-bit stepped triangle and LFSR
 * noise, with pitch and volume changed in 60 Hz steps like an old console sound chip):
 *   - the ten sound effects, each rendered once into its own 16-bit buffer;
 *   - one original 96-second chiptune in five sections (lead, arpeggio, triangle bass,
 *     noise drums), rendered once at 22.05 kHz into a 16-bit loop buffer (4.2 MB) on the
 *     audio thread.
 * Nothing is loaded from files or resources. One mixer thread feeds winmm waveOut
 * (44.1 kHz, 16-bit stereo, sounds centred).
 *
 * Per sound there is a small fixed voice pool (as in the original AudioPlayer pools):
 * replaying a sound whose pool is busy restarts its oldest voice.
 * If no audio device is present the game simply runs silent.
 */
#include "runny.h"
#include <mmsystem.h>
#include <math.h>

#define MIX_RATE     44100
#define MIX_FRAMES   512          /* ~11.6 ms per buffer */
#define MIX_BUFFERS  4
#define MAX_VOICES   12
#define TICK_HZ      60.0         /* the chip updates pitch and volume this often */
#define PI_D         3.14159265358979323846

typedef struct { int16_t *pcm; int len; int pool; int cursor; } Sound;
typedef struct { int sound; int pos; bool active; } Voice;

static Sound s_sounds[SFX_COUNT];
static Voice s_voices[MAX_VOICES];
static int16_t *s_music;                    /* the rendered loop */
static int s_music_len, s_music_pos;        /* s_music_pos: mixer thread only */
static SRWLOCK s_lock = SRWLOCK_INIT;       /* voices */
static HWAVEOUT s_wave;
static WAVEHDR s_hdr[MIX_BUFFERS];
static int16_t s_buf[MIX_BUFFERS][MIX_FRAMES * 2];
static HANDLE s_event, s_thread;
static volatile LONG s_quit;
static volatile LONG s_enabled = 1;
static volatile LONG s_sfx_gain = 128;      /* 0..256 */
static volatile LONG s_music_gain = 77;     /* 0..256 */
static volatile LONG s_music_on = 1;        /* the player's on/off setting */
static volatile LONG s_music_active;        /* window in front and game not paused */
static bool s_ready;

/* ---------------------------------------------------------------- chip synthesizer */

enum { W_SQ50, W_SQ25, W_SQ12, W_TRI, W_NOISE };
enum { ENV_SFX, ENV_LEAD, ENV_PLUCK, ENV_BASS, ENV_DRUM };

static double midi_hz(int m) { return 440.0 * pow(2.0, (m - 69) / 12.0); }

/* Adds one note to a float buffer. Pitch glides from f0 to f1 and the volume envelope are
   both updated in 60 Hz steps, which gives the stepped "8-bit" character. For noise, the
   frequency is the shift-register clock rate. */
static void synth(float *buf, size_t len, int rate, size_t start, double dur, double f0, double f1,
                  double level, int wave, int env, bool vibrato)
{
    if (start >= len || dur <= 0 || f0 <= 0 || f1 <= 0) return;
    size_t n = (size_t)(dur * rate);
    if (n > len - start) n = len - start;
    int ticks = (int)(dur * TICK_HZ);
    if (ticks < 1) ticks = 1;
    double phase = 0;
    unsigned lfsr = 1;
    for (size_t i = 0; i < n; i++) {
        double t = (double)i / rate;
        int tick = (int)(t * TICK_HZ);
        double k = ticks > 1 ? (double)(tick < ticks - 1 ? tick : ticks - 1) / (ticks - 1) : 0;
        double f = f0 * pow(f1 / f0, k);
        if (vibrato && t > 0.15) f *= 1.0 + 0.006 * sin(2 * PI_D * 5.5 * (t - 0.15));

        double v;   /* volume, quantized to 15 steps per tick like a 4-bit chip */
        double tt = (double)tick / TICK_HZ;
        switch (env) {
        case ENV_SFX: v = 1.0 - tt / dur; break;
        case ENV_LEAD: v = tt < 0.12 ? 1.0 - 2.5 * tt : 0.7; if (dur - t < 0.03) v *= (dur - t) / 0.03; break;
        case ENV_PLUCK: v = exp(-tt * 14.0); break;
        case ENV_BASS: v = 1.0; if (dur - t < 0.012) v = (dur - t) / 0.012; break;
        default: v = exp(-tt * 22.0); break;   /* ENV_DRUM */
        }
        if (v < 0) v = 0;
        v = floor(v * 15.0 + 0.5) / 15.0;
        if (v <= 0) continue;

        double s;
        if (wave == W_NOISE) {
            phase += f / rate;
            while (phase >= 1.0) {
                phase -= 1.0;
                unsigned bit = (lfsr ^ (lfsr >> 1)) & 1u;
                lfsr = (lfsr >> 1) | (bit << 14);
            }
            s = (lfsr & 1u) ? 1.0 : -1.0;
        } else {
            phase += f / rate;
            phase -= floor(phase);
            if (wave == W_TRI) {
                int step = (int)(phase * 32.0);                 /* 4-bit stepped triangle */
                int lvl = step < 16 ? 15 - step : step - 16;
                s = lvl / 7.5 - 1.0;
            } else {
                double duty = wave == W_SQ50 ? 0.5 : wave == W_SQ25 ? 0.25 : 0.125;
                s = phase < duty ? 1.0 : -1.0;
            }
        }
        buf[start + i] += (float)(s * v * level);
    }
}

static int16_t *to_pcm(const float *f, size_t n, double peak_target)
{
    double peak = 1e-9;
    for (size_t i = 0; i < n; i++) if (fabs(f[i]) > peak) peak = fabs(f[i]);
    double scale = (peak > peak_target ? peak_target / peak : 1.0) * 32767.0;
    int16_t *out = (int16_t *)HeapAlloc(GetProcessHeap(), 0, n * sizeof(int16_t));
    if (!out) return NULL;
    for (size_t i = 0; i < n; i++) out[i] = (int16_t)lround(f[i] * scale);
    return out;
}

/* ---------------------------------------------------------------- sound effects */

typedef struct { float at, f0, f1, dur, level; int wave; } Blip;
typedef struct { const Blip *b; int n; } Effect;

#define FX(arr) {arr, (int)COUNT_OF(arr)}
static const Blip k_coin[] = {{0, 988, 988, .06f, 1, W_SQ25}, {.06f, 1319, 1319, .24f, 1, W_SQ25}};
static const Blip k_jump[] = {{0, 280, 640, .16f, 1, W_SQ50}};
static const Blip k_double[] = {{0, 420, 840, .10f, 1, W_SQ25}, {.08f, 560, 1120, .12f, .8f, W_SQ25}};
static const Blip k_stomp[] = {{0, 520, 110, .14f, 1, W_SQ50}, {0, 9000, 1500, .10f, .7f, W_NOISE}};
static const Blip k_spring[] = {{0, 220, 1100, .30f, 1, W_SQ12}};
static const Blip k_powerup[] = {{0, 523, 523, .08f, 1, W_SQ25}, {.055f, 659, 659, .08f, 1, W_SQ25},
                                 {.11f, 784, 784, .08f, 1, W_SQ25}, {.165f, 1047, 1047, .08f, 1, W_SQ25},
                                 {.22f, 1319, 1319, .22f, 1, W_SQ25}};
static const Blip k_shield[] = {{0, 7000, 1800, .25f, 1, W_NOISE}, {0, 880, 220, .25f, .8f, W_SQ50}};
static const Blip k_game_over[] = {{0, 587, 587, .18f, 1, W_SQ50}, {.2f, 494, 494, .18f, 1, W_SQ50},
                                   {.4f, 440, 440, .18f, 1, W_SQ50}, {.6f, 392, 370, .55f, 1, W_SQ50},
                                   {.6f, 98, 98, .55f, 1, W_TRI}};
static const Blip k_slam[] = {{0, 300, 60, .20f, 1, W_SQ50}, {0, 2500, 400, .20f, .9f, W_NOISE}};
static const Blip k_fever[] = {{0, 440, 440, .07f, 1, W_SQ12}, {.04f, 554, 554, .07f, 1, W_SQ12},
                               {.08f, 659, 659, .07f, 1, W_SQ12}, {.12f, 880, 880, .07f, 1, W_SQ12},
                               {.16f, 1109, 1109, .07f, 1, W_SQ12}, {.20f, 1319, 1319, .07f, 1, W_SQ12},
                               {.24f, 1760, 1760, .24f, 1, W_SQ12}};
/* SfxId order */
static const Effect k_effects[SFX_COUNT] = {
    FX(k_coin), FX(k_jump), FX(k_double), FX(k_stomp), FX(k_spring),
    FX(k_powerup), FX(k_shield), FX(k_game_over), FX(k_slam), FX(k_fever),
};

static void build_effect(const Effect *e, Sound *out)
{
    double end = 0;
    for (int i = 0; i < e->n; i++) end = fmax(end, (double)e->b[i].at + e->b[i].dur);
    size_t n = (size_t)(end * MIX_RATE) + 1;
    float *f = (float *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * sizeof(float));
    if (!f) return;
    for (int i = 0; i < e->n; i++) {
        const Blip *b = &e->b[i];
        double amp = (b->wave == W_TRI ? 0.4 : b->wave == W_NOISE ? 0.22 : 0.28) * b->level;
        synth(f, n, MIX_RATE, (size_t)(b->at * MIX_RATE), b->dur, b->f0, b->f1, amp, b->wave, ENV_SFX, false);
    }
    out->pcm = to_pcm(f, n, 0.5);
    out->len = out->pcm ? (int)n : 0;
    HeapFree(GetProcessHeap(), 0, f);
}

/* ---------------------------------------------------------------- music: "Pocket Parade" */

/* An original 60-bar song (96 s at 150 BPM) in five sections, each with its own lead sound,
   arpeggio, bass and drum style. Rendered once at MUSIC_RATE (half the mixer rate, which
   keeps it at 4.2 MB) on the audio thread, then looped. */
#define MUSIC_RATE (MIX_RATE / 2)
#define STEP_SEC 0.1              /* one 16th note at 150 BPM */

/* Melodies: note+octave:length in 16ths, "-" = rest; every bar adds up to 16. */
static const char k_lead_a[] =
    "A4:4 C5:2 E5:2 A5:4 G5:2 E5:2 "      /* Am */
    "F5:4 E5:2 C5:2 A4:6 -:2 "            /* F  */
    "G4:2 C5:2 E5:2 G5:2 E5:2 C5:2 E5:4 " /* C  */
    "D5:6 B4:2 G4:4 -:4 "                 /* G  */
    "A4:2 B4:2 C5:2 E5:2 A5:3 G5:1 E5:4 " /* Am */
    "F5:2 A5:2 G5:2 F5:2 E5:4 C5:4 "      /* F  */
    "D5:2 E5:2 F5:2 G5:2 B5:4 G5:4 "      /* G  */
    "G#5:6 E5:2 B4:4 -:4 "                /* E  */
    "C6:4 A5:2 F5:2 C5:4 F5:4 "           /* F  */
    "D6:4 B5:2 G5:2 D5:4 G5:4 "           /* G  */
    "E5:2 G5:2 B5:2 E6:2 D6:2 B5:2 G5:4 " /* Em */
    "A5:6 E5:2 C5:4 A4:4 "                /* Am */
    "D5:2 F5:2 A5:4 G5:2 F5:2 D5:4 "      /* Dm */
    "B4:2 D5:2 G5:4 F5:2 D5:2 B4:4 "      /* G  */
    "C5:2 E5:2 G5:2 C6:2 B5:2 G5:2 E5:4 " /* C  */
    "E5:4 G#5:4 B5:4 -:4";                /* E  */

static const char k_lead_b[] =       /* brighter, syncopated, in C major */
    "E5:3 E5:3 G5:2 C6:4 G5:4 "           /* C  */
    "B5:3 A5:3 G5:2 D5:8 "                /* G  */
    "C5:2 E5:2 A5:2 C6:2 B5:2 A5:2 E5:4 " /* Am */
    "F5:6 A5:2 C6:4 A5:4 "                /* F  */
    "G5:2 G5:1 A5:1 G5:2 E5:2 C5:4 E5:4 " /* C  */
    "D5:2 D5:1 E5:1 D5:2 B4:2 G4:8 "      /* G  */
    "A4:2 C5:2 F5:2 A5:2 G5:4 F5:4 "      /* F  */
    "D5:4 G5:4 B5:4 D6:4 "                /* G  */
    "E6:6 D6:2 C6:4 B5:4 "                /* Am */
    "B5:6 A5:2 G5:4 E5:4 "                /* Em */
    "A5:3 G5:3 F5:2 C5:8 "                /* F  */
    "E5:2 G5:2 C6:2 E6:2 D6:4 C6:4 "      /* C  */
    "D6:4 A5:2 F5:2 D5:4 F5:4 "           /* Dm */
    "G5:4 B5:2 D6:2 G6:4 F6:4 "           /* G  */
    "E6:6 D6:2 B5:4 G#5:4 "               /* E  */
    "E5:2 G#5:2 B5:2 E6:2 -:8";           /* E  */

static const char k_lead_c[] =       /* breakdown: slow and soft */
    "A5:8 C6:8 "                          /* F  */
    "B5:8 D6:8 "                          /* G  */
    "G5:12 B5:4 "                         /* Em */
    "A5:16 "                              /* Am */
    "F5:8 A5:8 "                          /* Dm */
    "G5:8 B5:8 "                          /* Em */
    "C6:8 A5:4 F5:4 "                     /* F  */
    "G#5:8 B5:4 E6:4";                    /* E  */

enum { ARP_NONE, ARP_UP, ARP_DOWN, ARP_EIGHTHS };
enum { BASS_NONE, BASS_OCTAVES, BASS_SYNCOPATED, BASS_LONG };
enum { DRUM_NONE, DRUM_BASIC, DRUM_BUSY, DRUM_HATS, DRUM_INTRO };

typedef struct {
    const char *lead;         /* NULL = no melody */
    const char *chords;       /* one chord name per bar */
    int lead_wave;
    float lead_level;
    bool echo;                /* a quieter copy of the lead three 16ths later */
    int arp, bass, drums;
} Section;

static const Section k_song[] = {
    {NULL, "Am F C G", W_SQ50, 0, false, ARP_EIGHTHS, BASS_OCTAVES, DRUM_INTRO},
    {k_lead_a, "Am F C G Am F G E F G Em Am Dm G C E", W_SQ50, .20f, false, ARP_UP, BASS_OCTAVES, DRUM_BASIC},
    {k_lead_b, "C G Am F C G F G Am Em F C Dm G E E", W_SQ50, .20f, false, ARP_DOWN, BASS_SYNCOPATED, DRUM_BUSY},
    {k_lead_c, "F G Em Am Dm Em F E", W_SQ25, .17f, false, ARP_EIGHTHS, BASS_LONG, DRUM_HATS},
    {k_lead_a, "Am F C G Am F G E F G Em Am Dm G C E", W_SQ25, .19f, true, ARP_UP, BASS_OCTAVES, DRUM_BUSY},
};

/* chord name -> three MIDI notes around middle C, root first */
static const int *chord_notes(const char *name, size_t len)
{
    static const struct { const char *n; int t[3]; } k[] = {
        {"Am", {57, 60, 64}}, {"F", {53, 57, 60}}, {"C", {60, 64, 67}}, {"G", {55, 59, 62}},
        {"E", {52, 56, 59}}, {"Em", {52, 55, 59}}, {"Dm", {50, 53, 57}},
    };
    for (size_t i = 0; i < COUNT_OF(k); i++)
        if (strlen(k[i].n) == len && memcmp(k[i].n, name, len) == 0) return k[i].t;
    return k[0].t;
}

static int count_bars(const char *chords)
{
    int bars = 0;
    for (const char *p = chords; *p;) {
        while (*p == ' ') p++;
        if (!*p) break;
        bars++;
        while (*p && *p != ' ') p++;
    }
    return bars;
}

static int parse_note(const char **pp, int *len)
{
    const char *p = *pp;
    int midi = -1;
    if (*p == '-') {
        p++;
    } else {
        static const int pc[7] = {9, 11, 0, 2, 4, 5, 7};   /* A..G */
        int s = pc[(*p - 'A') % 7];
        p++;
        if (*p == '#') { s++; p++; } else if (*p == 'b') { s--; p++; }
        int oct = *p++ - '0';
        midi = 12 * (oct + 1) + s;
    }
    *len = 0;
    if (*p == ':') p++;
    while (*p >= '0' && *p <= '9') *len = *len * 10 + (*p++ - '0');
    while (*p == ' ') p++;
    *pp = p;
    return midi;
}

static void build_music(void)
{
    int total_bars = 0;
    for (size_t i = 0; i < COUNT_OF(k_song); i++) total_bars += count_bars(k_song[i].chords);
    size_t n = (size_t)(total_bars * 16 * STEP_SEC * MUSIC_RATE);
    size_t tail = MUSIC_RATE;     /* notes ringing past the loop end wrap around to its start */
    size_t len = n + tail;
    float *f = (float *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, len * sizeof(float));
    if (!f) return;
#define AT(step) ((size_t)((step) * STEP_SEC * MUSIC_RATE))
#define NOTE(step, steps, midi, level, wave, env, vib) \
    synth(f, len, MUSIC_RATE, AT(step), (steps) * STEP_SEC, midi_hz(midi), midi_hz(midi), (level), (wave), (env), (vib))

    int bar0 = 0;
    for (size_t si = 0; si < COUNT_OF(k_song); si++) {
        const Section *sec = &k_song[si];
        int bars = count_bars(sec->chords);
        int first = bar0 * 16, last = (bar0 + bars) * 16;

        /* lead (and its echo) */
        if (sec->lead) {
            const char *p = sec->lead;
            int step = first;
            while (*p && step < last) {
                int l, m = parse_note(&p, &l);
                if (l <= 0) break;
                if (m > 0) {
                    NOTE(step, l, m, sec->lead_level, sec->lead_wave, ENV_LEAD, l >= 4);
                    if (sec->echo) NOTE(step + 3, l, m, sec->lead_level * 0.35, W_SQ12, ENV_LEAD, false);
                }
                step += l;
            }
        }

        const char *cp = sec->chords;
        for (int b = 0; b < bars; b++) {
            while (*cp == ' ') cp++;
            const char *ce = cp;
            while (*ce && *ce != ' ') ce++;
            const int *c = chord_notes(cp, (size_t)(ce - cp));
            cp = ce;
            int base = (bar0 + b) * 16;
            bool last_bar = b == bars - 1;

            /* arpeggio on the 12.5 % pulse */
            if (sec->arp == ARP_UP || sec->arp == ARP_DOWN) {
                for (int s = 0; s < 16; s++) {
                    int k = sec->arp == ARP_UP ? s % 4 : 3 - s % 4;
                    int tone = k == 3 ? c[0] + 12 : c[k];
                    NOTE(base + s, 1, tone, 0.065, W_SQ12, ENV_PLUCK, false);
                }
            } else if (sec->arp == ARP_EIGHTHS) {
                static const int order[4] = {0, 2, 3, 2};   /* root, fifth, octave, fifth */
                for (int e = 0; e < 8; e++) {
                    int k = order[e % 4];
                    int tone = k == 3 ? c[0] + 12 : c[k];
                    NOTE(base + 2 * e, 2, tone, 0.06, W_SQ12, ENV_PLUCK, false);
                }
            }

            /* triangle bass */
            int root = 40 + ((c[0] % 12) - 4 + 12) % 12;   /* E2..D#3 */
            if (sec->bass == BASS_OCTAVES) {
                for (int e = 0; e < 8; e++) NOTE(base + 2 * e, 2, root + ((e % 2) ? 12 : 0), 0.30, W_TRI, ENV_BASS, false);
            } else if (sec->bass == BASS_SYNCOPATED) {
                static const int at[6] = {0, 3, 6, 8, 11, 14}, dur[6] = {3, 3, 2, 3, 3, 2}, up[6] = {0, 0, 12, 0, 0, 7};
                for (int k = 0; k < 6; k++) NOTE(base + at[k], dur[k], root + up[k], 0.30, W_TRI, ENV_BASS, false);
            } else if (sec->bass == BASS_LONG) {
                NOTE(base, 8, root, 0.28, W_TRI, ENV_BASS, false);
                NOTE(base + 8, 8, root + 7, 0.28, W_TRI, ENV_BASS, false);
            }

            /* drums: triangle-drop kick, noise snare and hats, a snare fill closing each section */
            for (int s = 0; s < 16; s++) {
                bool kick = false, snare = false, hat = false;
                switch (sec->drums) {
                case DRUM_INTRO: kick = s == 0 || s == 8; snare = b >= 2 && (s == 4 || s == 12); hat = s % 2 == 0; break;
                case DRUM_BASIC: kick = s == 0 || s == 8 || (b % 2 && s == 6); snare = s == 4 || s == 12; hat = s % 2 == 0; break;
                case DRUM_BUSY: kick = s % 4 == 0 || (s == 10 && b % 2); snare = s == 4 || s == 12; hat = true; break;
                case DRUM_HATS: hat = s % 4 == 2; kick = s == 0 && b % 2 == 0; break;
                default: break;
                }
                if (last_bar && sec->drums != DRUM_NONE && s >= 12) {
                    if (sec->drums == DRUM_HATS) { kick = s == 12 || s == 14; hat = true; }
                    else snare = true;
                }
                if (kick) synth(f, len, MUSIC_RATE, AT(base + s), 0.09, 160, 45, 0.40, W_TRI, ENV_DRUM, false);
                if (snare) synth(f, len, MUSIC_RATE, AT(base + s), 0.13, 6000, 6000, 0.17, W_NOISE, ENV_DRUM, false);
                else if (hat) synth(f, len, MUSIC_RATE, AT(base + s), 0.03, 15000, 15000, s % 2 ? 0.04 : 0.06, W_NOISE, ENV_DRUM, false);
            }
        }
        bar0 += bars;
    }
#undef NOTE
#undef AT
    for (size_t i = 0; i < tail; i++) f[i] += f[n + i];
    s_music = to_pcm(f, n, 0.7);
    s_music_len = s_music ? (int)n : 0;
    HeapFree(GetProcessHeap(), 0, f);
}

/* ---------------------------------------------------------------- mixer */

static void mix(int16_t *out, int frames)
{
    int acc[MIX_FRAMES];
    memset(acc, 0, sizeof(int) * (size_t)frames);
    if (s_enabled) {
        int gain = (int)s_sfx_gain;
        AcquireSRWLockExclusive(&s_lock);
        for (int v = 0; v < MAX_VOICES; v++) {
            Voice *vo = &s_voices[v];
            if (!vo->active) continue;
            const Sound *s = &s_sounds[vo->sound];
            int n = s->len - vo->pos;
            if (n > frames) n = frames;
            for (int i = 0; i < n; i++) acc[i] += (s->pcm[vo->pos + i] * gain) >> 8;
            vo->pos += n;
            if (vo->pos >= s->len) vo->active = false;
        }
        ReleaseSRWLockExclusive(&s_lock);
    }
    if (s_music && s_music_on && s_music_active && s_music_gain > 0) {
        /* s_music_pos counts output frames: two per music sample (linear interpolation) */
        int gain = (int)s_music_gain;
        for (int i = 0; i < frames; i++) {
            int k = s_music_pos >> 1;
            int a = s_music[k];
            int v = (s_music_pos & 1) ? (a + s_music[k + 1 < s_music_len ? k + 1 : 0]) >> 1 : a;
            acc[i] += (v * gain) >> 8;
            if (++s_music_pos >= 2 * s_music_len) s_music_pos = 0;   /* seamless loop */
        }
    }
    for (int i = 0; i < frames; i++) {
        int16_t v = (int16_t)clampi(acc[i], -32768, 32767);
        out[2 * i] = v;
        out[2 * i + 1] = v;
    }
}

static DWORD WINAPI audio_thread(LPVOID arg)
{
    (void)arg;
    build_music();   /* ~0.1 s; done here so the window does not wait for it */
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
    (void)inst;
    static const int pools[SFX_COUNT] = {2, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    for (int i = 0; i < SFX_COUNT; i++) {
        s_sounds[i].pool = pools[i];
        build_effect(&k_effects[i], &s_sounds[i]);
    }

    WAVEFORMATEX wf = {0};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = MIX_RATE;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = MIX_RATE * 4;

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
        bool joined = WaitForSingleObject(s_thread, 5000) == WAIT_OBJECT_0;
        CloseHandle(s_thread);
        if (!joined) return;   /* never free buffers a stuck thread may still touch */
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
    if (s_music) HeapFree(GetProcessHeap(), 0, s_music);
    s_music = NULL;
    s_music_len = 0;
}

void audio_play(SfxId id)
{
    if (!s_ready || !s_enabled || s_sfx_gain <= 0 || (int)id < 0 || id >= SFX_COUNT || !s_sounds[id].pcm) return;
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

void audio_set_sfx_volume(int percent)
{
    InterlockedExchange(&s_sfx_gain, (LONG)(clampi(percent, 0, 100) * 256 / 100));
}

void audio_set_music_volume(int percent)
{
    InterlockedExchange(&s_music_gain, (LONG)(clampi(percent, 0, 100) * 256 / 100));
}

void audio_music_enable(bool on)
{
    InterlockedExchange(&s_music_on, on ? 1 : 0);
}

void audio_music_active(bool on)
{
    InterlockedExchange(&s_music_active, on ? 1 : 0);
}
