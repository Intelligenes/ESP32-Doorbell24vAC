/*
 * 24 VAC calling bell, ESP32-S3.
 *
 * Signal path:
 *   bell loop (24 VAC) -> series resistor -> optocoupler (PC817 behind a diode,
 *   or an AC-input PC814/EL814)
 *   -> SENSE_GPIO (falling edge once per AC half-cycle)
 *   -> ISR timestamps edges into a queue
 *   -> press detector (debounce, release timeout)
 *   -> lockout check -> audio task plays the chime.
 *
 * The BOOT button triggers the same path for bench testing.
 */
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "audio.h"
#include "config.h"
#include "press_detector.h"

static const char *TAG = "bell";
static QueueHandle_t s_edge_q;

static void IRAM_ATTR sense_isr(void *arg)
{
    (void)arg;
    uint64_t t = (uint64_t)esp_timer_get_time();
    xQueueSendFromISR(s_edge_q, &t, NULL);
}

static void sense_init(void)
{
    s_edge_q = xQueueCreate(64, sizeof(uint64_t));
    configASSERT(s_edge_q);

    gpio_config_t io = {
        .pin_bit_mask = 1ULL << SENSE_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,   /* backs up the external 10 k */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(SENSE_GPIO, sense_isr, NULL));

    gpio_config_t tb = {
        .pin_bit_mask = 1ULL << TEST_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&tb));
}

static int64_t s_last_ring_us = -((int64_t)RING_LOCKOUT_MS * 1000);

static void ring(const char *source)
{
    int64_t now = esp_timer_get_time();
    if (now - s_last_ring_us < (int64_t)RING_LOCKOUT_MS * 1000) {
        ESP_LOGI(TAG, "press from %s ignored (lockout)", source);
        return;
    }
    s_last_ring_us = now;
    ESP_LOGI(TAG, "ring (%s)", source);
    audio_play_chime();
}

void app_main(void)
{
    ESP_LOGI(TAG, "24 VAC calling bell starting");

    audio_init();
    sense_init();

    pd_config_t cfg = pd_default_config(); /* 60 ms window, 35 ms release */
#if SENSE_HALF_WAVE
    cfg.window_us = 100000;  /* edges are one AC cycle apart, not one half-cycle */
    cfg.release_us = 55000;
#endif
    pd_t det;
    pd_init(&det, &cfg);

    int test_low_polls = 0; /* consecutive polls with the BOOT button down */

    for (;;) {
        uint64_t t;
        if (xQueueReceive(s_edge_q, &t, pdMS_TO_TICKS(5)) == pdTRUE) {
            pd_on_edge(&det, t);
            while (xQueueReceive(s_edge_q, &t, 0) == pdTRUE) {
                pd_on_edge(&det, t);
            }
        }

        switch (pd_update(&det, (uint64_t)esp_timer_get_time())) {
        case PD_EVENT_PRESS:
            ring("bell loop");
            break;
        case PD_EVENT_RELEASE:
            ESP_LOGI(TAG, "bell loop released");
            break;
        default:
            break;
        }

        /* BOOT button: three consecutive 5 ms polls (about 15 ms) to debounce. */
        if (gpio_get_level(TEST_BUTTON_GPIO) == 0) {
            if (++test_low_polls == 3) {
                ring("test button");
            }
        } else {
            test_low_polls = 0;
        }
    }
}
