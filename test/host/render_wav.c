/* Render the chime to a 16-bit mono WAV so it can be auditioned on a PC.
 * Usage: render_wav [volume 0..1] [output.wav] */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chime_synth.h"

#define FS 22050

static void put32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
static void put16(FILE *f, uint16_t v) { fwrite(&v, 2, 1, f); }

int main(int argc, char **argv)
{
    float volume = argc > 1 ? (float)atof(argv[1]) : 0.6f;
    const char *path = argc > 2 ? argv[2] : "chime.wav";

    chime_synth_t s;
    chime_synth_init(&s, FS, volume);
    size_t total = chime_synth_length(&s) + FS / 2; /* half a second of silence */
    int16_t *buf = calloc(total, sizeof(int16_t));
    size_t pos = 0, n;
    while ((n = chime_synth_render(&s, buf + pos, 512)) > 0) {
        pos += n;
    }

    FILE *f = fopen(path, "wb");
    if (!f) {
        perror(path);
        return 1;
    }
    uint32_t bytes = (uint32_t)(total * 2);
    fwrite("RIFF", 1, 4, f);
    put32(f, 36 + bytes);
    fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16);
    put16(f, 1);          /* PCM */
    put16(f, 1);          /* mono */
    put32(f, FS);
    put32(f, FS * 2);
    put16(f, 2);
    put16(f, 16);
    fwrite("data", 1, 4, f);
    put32(f, bytes);
    fwrite(buf, 2, total, f);
    fclose(f);
    printf("wrote %s (%.2f s, volume %.2f)\n", path, (double)total / FS, (double)volume);
    free(buf);
    return 0;
}
