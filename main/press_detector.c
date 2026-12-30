#include "press_detector.h"

pd_config_t pd_default_config(void)
{
    pd_config_t c = {
        .window_us  = 60000,
        .release_us = 35000,
        .min_edges  = 4,
    };
    return c;
}

void pd_init(pd_t *pd, const pd_config_t *cfg)
{
    pd->cfg = *cfg;
    if (pd->cfg.min_edges < 2) {
        pd->cfg.min_edges = 2;
    }
    if (pd->cfg.min_edges > PD_MAX_EDGES) {
        pd->cfg.min_edges = PD_MAX_EDGES;
    }
    pd->head = 0;
    pd->count = 0;
    pd->newest_us = 0;
    pd->pressed = false;
}

void pd_on_edge(pd_t *pd, uint64_t t_us)
{
    pd->edges[pd->head] = t_us;
    pd->head = (uint8_t)((pd->head + 1) % pd->cfg.min_edges);
    if (pd->count < pd->cfg.min_edges) {
        pd->count++;
    }
    pd->newest_us = t_us;
}

pd_event_t pd_update(pd_t *pd, uint64_t now_us)
{
    if (pd->count == 0) {
        return PD_EVENT_NONE;
    }

    uint64_t age = (now_us >= pd->newest_us) ? (now_us - pd->newest_us) : 0;

    if (pd->pressed) {
        if (age > pd->cfg.release_us) {
            pd->pressed = false;
            pd->count = 0;
            pd->head = 0;
            return PD_EVENT_RELEASE;
        }
        return PD_EVENT_NONE;
    }

    if (pd->count < pd->cfg.min_edges || age > pd->cfg.release_us) {
        return PD_EVENT_NONE;
    }

    /* The buffer holds exactly min_edges entries, so the oldest one sits at
     * `head` (the slot the next edge will overwrite). */
    uint64_t oldest = pd->edges[pd->head];
    if (pd->newest_us - oldest <= pd->cfg.window_us) {
        pd->pressed = true;
        return PD_EVENT_PRESS;
    }
    return PD_EVENT_NONE;
}
