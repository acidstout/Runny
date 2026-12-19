/*
 * Renders the Android sound assets from the Windows chip synthesizer (win32/src/audio.c),
 * so both versions sound the same:
 *   assets/audio/<effect>.wav    10 effects, 44.1 kHz 16-bit mono
 *   pocket_parade.wav            the 96 s music loop, 22.05 kHz 16-bit mono
 *                                (convert with ffmpeg, see render_audio.bat)
 *
 * Build and run from the repository root:  tools\render_audio.bat
 */
#include "../win32/src/audio.c"
#include <stdio.h>

SaveData g_save;   /* audio.c links against the save data; unused here */

static int write_wav(const char *name, const int16_t *pcm, int n, uint32_t rate)
{
    FILE *f = NULL;
    if (fopen_s(&f, name, "wb") || !f) { fprintf(stderr, "cannot write %s\n", name); return 1; }
    uint32_t data = (uint32_t)n * 2, riff = 36 + data, fmt = 16, br = rate * 2;
    uint16_t pcmfmt = 1, ch = 1, align = 2, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&fmt, 4, 1, f); fwrite(&pcmfmt, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&rate, 4, 1, f);
    fwrite(&br, 4, 1, f); fwrite(&align, 2, 1, f); fwrite(&bits, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&data, 4, 1, f); fwrite(pcm, 2, (size_t)n, f);
    fclose(f);
    printf("%s\n", name);
    return 0;
}

int main(void)
{
    /* SfxId order (runny.h) */
    static const char *names[SFX_COUNT] = {"coin", "jump", "double_jump", "stomp", "spring",
                                           "powerup", "shield_break", "game_over", "slam", "fever"};
    int err = 0;
    char fn[96];
    for (int i = 0; i < SFX_COUNT; i++) {
        build_effect(&k_effects[i], &s_sounds[i]);
        if (!s_sounds[i].pcm) return 1;
        snprintf(fn, sizeof fn, "assets/audio/%s.wav", names[i]);
        err |= write_wav(fn, s_sounds[i].pcm, s_sounds[i].len, MIX_RATE);
    }
    build_music();
    if (!s_music) return 1;
    err |= write_wav("pocket_parade.wav", s_music, s_music_len, MUSIC_RATE);
    return err;
}
