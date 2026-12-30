/* Host test for the AC press detector. Build and run with `make test`. */
#include <stdio.h>
#include <stdlib.h>

#include "press_detector.h"

#define MAX_EVENTS 64

typedef struct {
    int      n_press, n_release;
    uint64_t press_us[MAX_EVENTS];
    uint64_t release_us[MAX_EVENTS];
} result_t;

static int failures;
static pd_config_t g_cfg; /* config under test, set in main() */

#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (!(cond)) {                                    \
            printf("  FAIL line %d: ", __LINE__);         \
            printf(__VA_ARGS__);                          \
            printf("\n");                                 \
            failures++;                                   \
        }                                                 \
    } while (0)

/* Feed a sorted list of edge timestamps and poll every 1 ms, as the firmware
 * effectively does with its 5 ms loop plus per-edge updates. */
static result_t run(const uint64_t *edges, int n_edges, uint64_t end_us)
{
    result_t r = {0};
    pd_config_t cfg = g_cfg;
    pd_t pd;
    pd_init(&pd, &cfg);

    int next = 0;
    for (uint64_t now = 0; now <= end_us; now += 1000) {
        while (next < n_edges && edges[next] <= now) {
            pd_on_edge(&pd, edges[next++]);
        }
        pd_event_t e = pd_update(&pd, now);
        if (e == PD_EVENT_PRESS && r.n_press < MAX_EVENTS) {
            r.press_us[r.n_press++] = now;
        } else if (e == PD_EVENT_RELEASE && r.n_release < MAX_EVENTS) {
            r.release_us[r.n_release++] = now;
        }
    }
    return r;
}

/* Edge train at `half_cycle_us` spacing with deterministic jitter, `count` edges. */
static int make_train(uint64_t *out, uint64_t start, double half_cycle_us, int count,
                      int jitter_us)
{
    srand(12345);
    for (int i = 0; i < count; i++) {
        int j = jitter_us ? (rand() % (2 * jitter_us + 1)) - jitter_us : 0;
        out[i] = start + (uint64_t)(i * half_cycle_us) + (uint64_t)(j + jitter_us);
    }
    return count;
}

static void test_mains(const char *name, double half_cycle_us)
{
    printf("%s\n", name);
    uint64_t e[256];
    int n = make_train(e, 100000, half_cycle_us, 40, 300);
    uint64_t last = e[n - 1];
    result_t r = run(e, n, last + 200000);

    CHECK(r.n_press == 1, "expected 1 press, got %d", r.n_press);
    CHECK(r.n_release == 1, "expected 1 release, got %d", r.n_release);
    if (r.n_press == 1) {
        /* Fourth edge is the earliest legal trigger. */
        CHECK(r.press_us[0] <= e[3] + 2000, "press late: %llu us vs 4th edge %llu us",
              (unsigned long long)r.press_us[0], (unsigned long long)e[3]);
        CHECK(r.press_us[0] >= e[3], "press before the 4th edge");
    }
    if (r.n_release == 1) {
        uint64_t gap = r.release_us[0] - last;
        CHECK(gap > 35000 && gap <= 38000, "release %llu us after last edge",
              (unsigned long long)gap);
    }
}

static void test_noise_rejected(void)
{
    printf("isolated noise edges\n");
    uint64_t e[32];
    int n = 0;
    for (int i = 0; i < 20; i++) {
        e[n++] = 50000 + (uint64_t)i * 90000; /* one edge every 90 ms */
    }
    result_t r = run(e, n, 2500000);
    CHECK(r.n_press == 0, "noise produced %d presses", r.n_press);
}

static void test_short_burst_rejected(void)
{
    printf("three-edge burst (contact bounce)\n");
    uint64_t e[] = {100000, 103000, 109000};
    result_t r = run(e, 3, 500000);
    CHECK(r.n_press == 0, "burst produced %d presses", r.n_press);
}

static void test_dropout_tolerated(void)
{
    printf("one missing half-cycle during a press\n");
    uint64_t e[64];
    int n = 0;
    for (int i = 0; i < 30; i++) {
        if (i == 15) continue; /* dropped edge, 20 ms gap on 50 Hz */
        e[n++] = 100000 + (uint64_t)i * 10000;
    }
    result_t r = run(e, n, 800000);
    CHECK(r.n_press == 1, "expected 1 press, got %d", r.n_press);
    CHECK(r.n_release == 1, "expected 1 release, got %d", r.n_release);
}

static void test_two_presses(void)
{
    printf("two presses 300 ms apart\n");
    uint64_t e[128];
    int n = 0;
    for (int i = 0; i < 20; i++) e[n++] = 100000 + (uint64_t)i * 10000;
    for (int i = 0; i < 20; i++) e[n++] = 600000 + (uint64_t)i * 10000;
    result_t r = run(e, n, 1200000);
    CHECK(r.n_press == 2, "expected 2 presses, got %d", r.n_press);
    CHECK(r.n_release == 2, "expected 2 releases, got %d", r.n_release);
}

static void test_noise_before_press(void)
{
    printf("stray edge then a real press\n");
    uint64_t e[64];
    int n = 0;
    e[n++] = 20000;
    for (int i = 0; i < 25; i++) e[n++] = 100000 + (uint64_t)i * 8333;
    result_t r = run(e, n, 800000);
    CHECK(r.n_press == 1, "expected 1 press, got %d", r.n_press);
}


/* Half-wave sensing (PC817 behind a series diode): one edge per AC cycle, so
 * 20 ms apart on 50 Hz and 16.7 ms on 60 Hz. Uses the .ino configuration. */
static void test_half_wave(const char *name, double cycle_us)
{
    printf("%s\n", name);
    uint64_t e[128];
    int n = make_train(e, 100000, cycle_us, 20, 400);
    uint64_t last = e[n - 1];
    result_t r = run(e, n, last + 300000);
    CHECK(r.n_press == 1, "expected 1 press, got %d", r.n_press);
    CHECK(r.n_release == 1, "expected 1 release, got %d", r.n_release);
    if (r.n_press == 1) {
        CHECK(r.press_us[0] >= e[3] && r.press_us[0] <= e[3] + 2000, "press at wrong time");
        CHECK(r.press_us[0] - e[0] < 100000, "press took %llu us",
              (unsigned long long)(r.press_us[0] - e[0]));
    }
    if (r.n_release == 1) {
        uint64_t gap = r.release_us[0] - last;
        CHECK(gap > 55000 && gap <= 58000, "release %llu us after last edge",
              (unsigned long long)gap);
    }

    /* One cycle dropped (40 ms gap) must not end the press. */
    uint64_t d[64];
    int m = 0;
    for (int i = 0; i < 25; i++) {
        if (i == 12) continue;
        d[m++] = 100000 + (uint64_t)(i * cycle_us);
    }
    result_t q = run(d, m, d[m - 1] + 300000);
    CHECK(q.n_press == 1 && q.n_release == 1, "dropout: %d presses, %d releases",
          q.n_press, q.n_release);

    /* Stray edges every 90 ms and a 3-edge bounce burst must be ignored. */
    uint64_t z[24];
    int k = 0;
    for (int i = 0; i < 12; i++) z[k++] = 50000 + (uint64_t)i * 90000;
    result_t nz = run(z, k, 1500000);
    CHECK(nz.n_press == 0, "noise produced %d presses", nz.n_press);
    uint64_t b[] = {100000, 112000, 130000};
    result_t bb = run(b, 3, 600000);
    CHECK(bb.n_press == 0, "bounce burst produced %d presses", bb.n_press);
}

int main(void)
{
    g_cfg = pd_default_config();
    test_mains("50 Hz mains (10.0 ms half-cycle)", 10000.0);
    test_mains("60 Hz mains (8.33 ms half-cycle)", 8333.3);
    test_noise_rejected();
    test_short_burst_rejected();
    test_dropout_tolerated();
    test_two_presses();
    test_noise_before_press();

    /* The Arduino sketch's configuration. */
    g_cfg.window_us = 100000;
    g_cfg.release_us = 55000;
    g_cfg.min_edges = 4;
    test_half_wave("half-wave, 50 Hz (20.0 ms per cycle)", 20000.0);
    test_half_wave("half-wave, 60 Hz (16.7 ms per cycle)", 16666.7);

    if (failures) {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all press detector tests passed\n");
    return 0;
}
