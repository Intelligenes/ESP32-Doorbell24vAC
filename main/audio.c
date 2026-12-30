#include "audio.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "config.h"

static const char *TAG = "audio";
static TaskHandle_t s_task;

/* Implemented per output type below. */
static void out_init(void);
static void out_play(void);

static void audio_task(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        out_play();
        /* Drop any request that arrived while the chime was playing. */
        (void)ulTaskNotifyTake(pdTRUE, 0);
    }
}

void audio_init(void)
{
    out_init();
    BaseType_t ok = xTaskCreate(audio_task, "audio", 4096, NULL, 5, &s_task);
    configASSERT(ok == pdPASS);
}

void audio_play_chime(void)
{
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
}

/* ======================================================================== */
#if CHIME_OUTPUT == CHIME_OUTPUT_I2S

#include "driver/i2s_std.h"
#include "chime_synth.h"

#define BLOCK_FRAMES 256

static i2s_chan_handle_t s_tx;

static void out_init(void)
{
    gpio_config_t en = {
        .pin_bit_mask = 1ULL << AMP_EN_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&en));
    gpio_set_level(AMP_EN_GPIO, 0);

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &s_tx, NULL));

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(CHIME_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                        I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCLK_GPIO,
            .ws   = I2S_LRCK_GPIO,
            .dout = I2S_DOUT_GPIO,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_tx, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(s_tx));
    ESP_LOGI(TAG, "I2S ready, %d Hz, BCLK=%d LRCK=%d DOUT=%d", CHIME_SAMPLE_RATE,
             I2S_BCLK_GPIO, I2S_LRCK_GPIO, I2S_DOUT_GPIO);
}

static void write_frames(const int16_t *stereo, size_t frames)
{
    size_t written = 0;
    esp_err_t err = i2s_channel_write(s_tx, stereo, frames * 2 * sizeof(int16_t),
                                      &written, 1000);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "i2s write: %s", esp_err_to_name(err));
    }
}

static void out_play(void)
{
    static int16_t mono[BLOCK_FRAMES];
    static int16_t stereo[BLOCK_FRAMES * 2];

    chime_synth_t syn;
    chime_synth_init(&syn, CHIME_SAMPLE_RATE, CHIME_VOLUME);

    gpio_set_level(AMP_EN_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(20)); /* let the amplifier wake against running clocks */

    size_t n;
    while ((n = chime_synth_render(&syn, mono, BLOCK_FRAMES)) > 0) {
        for (size_t i = 0; i < n; i++) {
            stereo[2 * i] = mono[i];
            stereo[2 * i + 1] = mono[i];
        }
        write_frames(stereo, n);
    }

    /* Flush the DMA ring with silence (about 65 ms of buffering) before the
     * amplifier is shut down, so the last samples are not cut off. */
    memset(stereo, 0, sizeof(stereo));
    for (int i = 0; i < (CHIME_SAMPLE_RATE / 10) / BLOCK_FRAMES + 1; i++) {
        write_frames(stereo, BLOCK_FRAMES);
    }
    gpio_set_level(AMP_EN_GPIO, 0);
}

/* ======================================================================== */
#elif CHIME_OUTPUT == CHIME_OUTPUT_BUZZER

#include "driver/ledc.h"

#define BUZ_MODE  LEDC_LOW_SPEED_MODE
#define BUZ_TIMER LEDC_TIMER_0
#define BUZ_CHAN  LEDC_CHANNEL_0

/* {frequency in Hz (0 = rest), duration in ms}. Piezo discs are loudest near
 * their resonance, typically 2 to 4 kHz. */
static const struct { uint16_t hz; uint16_t ms; } k_seq[] = {
    { 3100, 180 },
    {    0,  40 },
    { 2400, 380 },
};

static void out_init(void)
{
    ledc_timer_config_t t = {
        .speed_mode = BUZ_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = BUZ_TIMER,
        .freq_hz = 2000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&t));

    ledc_channel_config_t c = {
        .gpio_num = BUZZER_GPIO,
        .speed_mode = BUZ_MODE,
        .channel = BUZ_CHAN,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = BUZ_TIMER,
        .duty = 0,
        .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&c));
    ESP_LOGI(TAG, "Buzzer ready on GPIO%d", BUZZER_GPIO);
}

static void set_tone(uint32_t hz)
{
    if (hz > 0) {
        ledc_set_freq(BUZ_MODE, BUZ_TIMER, hz);
        ledc_set_duty(BUZ_MODE, BUZ_CHAN, 512); /* 50 % of 10 bits */
    } else {
        ledc_set_duty(BUZ_MODE, BUZ_CHAN, 0);
    }
    ledc_update_duty(BUZ_MODE, BUZ_CHAN);
}

static void out_play(void)
{
    for (size_t i = 0; i < sizeof(k_seq) / sizeof(k_seq[0]); i++) {
        set_tone(k_seq[i].hz);
        vTaskDelay(pdMS_TO_TICKS(k_seq[i].ms));
    }
    set_tone(0);
}

#else
#error "CHIME_OUTPUT must be CHIME_OUTPUT_I2S or CHIME_OUTPUT_BUZZER"
#endif
