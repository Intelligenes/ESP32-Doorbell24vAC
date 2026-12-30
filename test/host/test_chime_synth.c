/* Host test for the chime synthesizer. Build and run with `make test`. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "chime_synth.h"

#define FS 22050

static int failures;

#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (!(cond)) {                                    \
            printf("  FAIL line %d: ", __LINE__);         \
            printf(__VA_ARGS__);                          \
            printf("\n");                                 \
            failures++;                                   \
        }                                                 \
    } while (0)

static int16_t *render_all(float volume, size_t *len)
{
    chime_synth_t s;
    chime_synth_init(&s, FS, volume);
    size_t total = chime_synth_length(&s);
    int16_t *buf = calloc(total + 1024, sizeof(int16_t));

    /* Render in odd-sized blocks to exercise block-boundary state. */
    size_t pos = 0, n;
    while ((n = chime_synth_render(&s, buf + pos, 333)) > 0) {
        pos += n;
    }
    *len = pos;
    return buf;
}

/* Magnitude of the DFT bin nearest `hz` over [from, to) samples. */
static double tone_level(const int16_t *x, size_t from, size_t to, double hz)
{
    double re = 0, im = 0;
    for (size_t i = from; i < to; i++) {
        double ph = 2.0 * M_PI * hz * (double)i / FS;
        re += x[i] * cos(ph);
        im -= x[i] * sin(ph);
    }
    return sqrt(re * re + im * im) / (double)(to - from);
}

int main(void)
{
    size_t len;
    int16_t *x = render_all(1.0f, &len);
    double secs = (double)len / FS;
    printf("chime length %.2f s (%zu samples)\n", secs, len);

    CHECK(secs > 2.5 && secs < 4.0, "unexpected length %.2f s", secs);

    int peak = 0;
    for (size_t i = 0; i < len; i++) {
        int a = abs(x[i]);
        if (a > peak) peak = a;
    }
    printf("peak at volume 1.0: %d of 32767 (%.1f %%)\n", peak, 100.0 * peak / 32767.0);
    CHECK(peak > 8000, "chime too quiet, peak %d", peak);
    CHECK(peak < 32767, "chime clipped");

    /* The strike starts at zero and follows the sine slope, so there is no step. */
    CHECK(x[0] == 0, "first sample not zero (click at strike): %d", x[0]);

    /* Tail must be quiet: last 50 ms below 0.5 % of full scale. */
    int tail = 0;
    for (size_t i = len - FS / 20; i < len; i++) {
        int a = abs(x[i]);
        if (a > tail) tail = a;
    }
    CHECK(tail < 165, "tail not decayed, peak %d", tail);

    /* Note 1 (E5) dominates 50..300 ms, note 2 (C5) dominates 650..900 ms. */
    size_t a0 = FS * 50 / 1000, a1 = FS * 300 / 1000;
    size_t b0 = FS * 650 / 1000, b1 = FS * 900 / 1000;
    double e5_early = tone_level(x, a0, a1, 659.26);
    double c5_early = tone_level(x, a0, a1, 523.25);
    double c5_late = tone_level(x, b0, b1, 523.25);
    printf("early window: E5 %.0f, C5 %.0f. late window: C5 %.0f\n", e5_early, c5_early,
           c5_late);
    CHECK(e5_early > 10.0 * c5_early, "first note is not E5");
    CHECK(c5_late > 10.0 * tone_level(x, a0, a1, 440.0), "second note is not C5");

    /* Recurrence against the closed form for the first partial of note 1:
     * A * r^k * sin(w k), k counted from the strike. Isolate it by comparing
     * a single note-1 window against the direct sum of all of its partials. */
    {
        const double ratio[3] = {1.000, 2.756, 5.404};
        const double amp[3] = {0.65, 0.25, 0.10};
        const double tau[3] = {0.60, 0.25, 0.10};
        double max_err = 0;
        for (size_t i = 1; i < FS * 500 / 1000; i++) { /* before note 2 starts */
            double acc = 0;
            for (int p = 0; p < 3; p++) {
                double w = 2.0 * M_PI * 659.26 * ratio[p] / FS;
                double r = exp(-1.0 / (tau[p] * FS));
                acc += amp[p] * pow(r, (double)i) * sin(w * (double)i);
            }
            double want = acc * 0.6 * 32767.0;
            double err = fabs(want - x[i]);
            if (err > max_err) max_err = err;
        }
        /* float32 rounding of a1 = 2 r cos(w) detunes the 659 Hz partial by about
         * 0.001 Hz, which accumulates to a small phase offset over 500 ms. That
         * is inaudible, so the bound is 0.25 % of the chime's peak level. */
        double bound = 0.0025 * peak;
        printf("max deviation from closed form over 500 ms: %.2f LSB (bound %.1f)\n",
               max_err, bound);
        CHECK(max_err < bound, "recurrence drifts from closed form by %.2f LSB", max_err);
    }

    /* Volume scaling and clamping. */
    size_t len_half;
    int16_t *h = render_all(0.5f, &len_half);
    int peak_h = 0;
    for (size_t i = 0; i < len_half; i++) {
        int a = abs(h[i]);
        if (a > peak_h) peak_h = a;
    }
    CHECK(len_half == len, "length changed with volume");
    CHECK(abs(peak_h * 2 - peak) < peak / 50 + 4, "volume 0.5 peak %d vs full %d", peak_h, peak);

    chime_synth_t z;
    chime_synth_init(&z, FS, 7.0f); /* clamped to 1.0 */
    CHECK(fabsf(z.gain - 0.6f) < 1e-6f, "volume not clamped");

    free(x);
    free(h);
    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all chime synth tests passed\n");
    return 0;
}
