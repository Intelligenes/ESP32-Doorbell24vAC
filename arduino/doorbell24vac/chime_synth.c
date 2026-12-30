#include "chime_synth.h"

#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* The chime is cut at 5 time constants of the slowest partial (about -43 dB),
 * with a linear fade over the last CHIME_FADE_MS so the cut is inaudible. */
#define CHIME_END_TAUS 5.0f
#define CHIME_FADE_MS  80.0f

/* Worst-case overlap of the first note's tail with the second note is about
 * 1.6x a single note, so 0.6 keeps the sum inside full scale at volume 1.0. */
#define CHIME_HEADROOM 0.6f

typedef struct {
    float ratio;  /* partial frequency / fundamental */
    float amp;    /* relative amplitude, the three sum to 1.0 */
    float tau_s;  /* amplitude decay time constant in seconds */
} partial_t;

static const partial_t k_partials[] = {
    { 1.000f, 0.65f, 0.60f },
    { 2.756f, 0.25f, 0.25f },
    { 5.404f, 0.10f, 0.10f },
};

typedef struct {
    float freq_hz;
    float start_ms;
    float level;
} note_t;

/* Descending major third, E5 then C5. */
static const note_t k_notes[] = {
    { 659.26f,   0.0f, 1.00f },
    { 523.25f, 550.0f, 1.00f },
};

#define N_PARTIALS (sizeof(k_partials) / sizeof(k_partials[0]))
#define N_NOTES    (sizeof(k_notes) / sizeof(k_notes[0]))

void chime_synth_init(chime_synth_t *s, uint32_t fs, float volume)
{
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;

    s->n_res = 0;
    s->pos = 0;
    s->total = 0;
    s->gain = volume * CHIME_HEADROOM;
    s->fade = (uint32_t)(CHIME_FADE_MS * 0.001f * (float)fs);

    for (size_t n = 0; n < N_NOTES; n++) {
        for (size_t p = 0; p < N_PARTIALS; p++) {
            float f = k_notes[n].freq_hz * k_partials[p].ratio;
            if (f >= 0.45f * (float)fs || s->n_res >= CHIME_MAX_RESONATORS) {
                continue; /* would alias, or no room left */
            }
            float w = 2.0f * (float)M_PI * f / (float)fs;
            float r = expf(-1.0f / (k_partials[p].tau_s * (float)fs));
            float amp = k_notes[n].level * k_partials[p].amp;

            chime_res_t *c = &s->res[s->n_res++];
            c->start = (uint32_t)(k_notes[n].start_ms * 0.001f * (float)fs);
            uint32_t end = c->start + (uint32_t)(CHIME_END_TAUS * k_partials[p].tau_s * (float)fs);
            c->a1 = 2.0f * r * cosf(w);
            c->a2 = -r * r;
            c->y1 = 0.0f;
            c->y2 = 0.0f;
            c->seed = -amp * sinf(w) / r;
            if (end > s->total) {
                s->total = end;
            }
        }
    }
}

size_t chime_synth_render(chime_synth_t *s, int16_t *out, size_t frames)
{
    size_t n = 0;
    while (n < frames && s->pos < s->total) {
        float acc = 0.0f;
        for (size_t i = 0; i < s->n_res; i++) {
            chime_res_t *c = &s->res[i];
            if (s->pos < c->start) {
                continue;
            }
            if (s->pos == c->start) {
                /* Strike: y[0] = 0 contributes nothing, so the onset has no step. */
                c->y1 = 0.0f;
                c->y2 = c->seed;
                continue;
            }
            float y = c->a1 * c->y1 + c->a2 * c->y2;
            c->y2 = c->y1;
            c->y1 = y;
            acc += y;
        }
        float g = s->gain;
        if (s->pos + s->fade > s->total) {
            g *= (float)(s->total - s->pos) / (float)s->fade;
        }
        float v = acc * g * 32767.0f;
        if (v > 32767.0f) v = 32767.0f;
        if (v < -32768.0f) v = -32768.0f;
        out[n++] = (int16_t)v;
        s->pos++;
    }
    return n;
}
