/*
 * AC press detector.
 *
 * The AC-input optocoupler turns a closed 24 VAC bell loop into a train of
 * falling edges, one per half-cycle (100 Hz on 50 Hz mains, 120 Hz on 60 Hz).
 * This module converts that edge train into debounced PRESS and RELEASE
 * events. It has no hardware dependency, so it is unit-tested on the host.
 *
 * A press is declared when the last `min_edges` edges all fall inside
 * `window_us` and the newest edge is recent. A release is declared when no
 * edge has arrived for `release_us`. Isolated noise edges cannot satisfy the
 * first condition, and a single missing half-cycle cannot satisfy the second.
 */
#ifndef PRESS_DETECTOR_H
#define PRESS_DETECTOR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PD_MAX_EDGES 16

typedef enum {
    PD_EVENT_NONE = 0,
    PD_EVENT_PRESS,
    PD_EVENT_RELEASE,
} pd_event_t;

typedef struct {
    uint32_t window_us;   /* the last min_edges edges must span at most this */
    uint32_t release_us;  /* silence that ends a press */
    uint8_t  min_edges;   /* 2..PD_MAX_EDGES */
} pd_config_t;

typedef struct {
    pd_config_t cfg;
    uint64_t    edges[PD_MAX_EDGES]; /* circular buffer of timestamps */
    uint8_t     head;                /* index of the next write */
    uint8_t     count;               /* valid entries, saturates at min_edges */
    uint64_t    newest_us;
    bool        pressed;
} pd_t;

/* Defaults tuned for 50 and 60 Hz mains: 4 edges inside 60 ms, 35 ms release. */
pd_config_t pd_default_config(void);

void pd_init(pd_t *pd, const pd_config_t *cfg);

/* Record one falling edge. Timestamps must be non-decreasing. */
void pd_on_edge(pd_t *pd, uint64_t t_us);

/* Evaluate state at `now_us` (>= the newest edge). Call at least every few ms. */
pd_event_t pd_update(pd_t *pd, uint64_t now_us);

static inline bool pd_is_pressed(const pd_t *pd) { return pd->pressed; }


#ifdef __cplusplus
}
#endif

#endif /* PRESS_DETECTOR_H */
