/*
 * 24 VAC calling bell for ESP32-S3 (Arduino core 3.x).
 *
 * Signal path:
 *   24 VAC bell loop -> 4.7k resistor -> optocoupler input (PC817 behind a
 *   1N4007, or an AC-input PC814/EL814) -> optocoupler output -> SENSE_PIN
 *   (falling edges, one or two per AC cycle, see SENSE_HALF_WAVE)
 *   -> ISR timestamps edges into a queue
 *   -> press detector (debounce and release timeout)
 *   -> lockout check -> audio task plays a synthesized two-note chime
 *   through a MAX98357A I2S amplifier.
 *
 * The BOOT button plays the chime too, for bench testing without 24 VAC.
 *
 * Arduino IDE settings:
 *   Board:            ESP32S3 Dev Module (esp32 core 3.0.0 or newer)
 *   USB CDC On Boot:  Disabled if you flash through the UART port, or
 *                     Enabled if you flash through the USB port
 *   Serial Monitor:   115200 baud
 */
#include <Arduino.h>
#include <math.h>

#include "driver/i2s_std.h"
#include "esp_timer.h"

#include "chime_synth.h"
#include "press_detector.h"

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------
static const int SENSE_PIN = 10;      // optocoupler output (module terminal V1)
static const int TEST_PIN = 0;        // BOOT button
static const int I2S_BCLK_PIN = 8;    // MAX98357A BCLK
static const int I2S_LRCK_PIN = 9;    // MAX98357A LRC
static const int I2S_DOUT_PIN = 7;    // MAX98357A DIN
static const int AMP_EN_PIN = 5;      // MAX98357A SD, high = amplifier on
// With the amplifier mounted right above the header, its LRC, BCLK, DIN, GAIN
// and SD pads sit over GPIO9, 8, 7, 6 and 5. GAIN stays unconnected, so GPIO6
// is unused.

static const float CHIME_VOLUME = 0.6f;       // 0.0 to 1.0
static const uint32_t SAMPLE_RATE = 22050;    // Hz
static const uint32_t RING_LOCKOUT_MS = 4000; // minimum time between chimes

// Optocoupler circuit you built:
//   1 = PC817 (DC-input) behind a series 1N4007. Only the positive half-cycles
//       reach the LED, so there is one edge per AC cycle (20 ms apart on 50 Hz,
//       16.7 ms on 60 Hz).
//   0 = PC814 or EL814 (AC-input). Both half-cycles light the LED, so there are
//       two edges per cycle (10 ms apart on 50 Hz, 8.3 ms on 60 Hz).
#define SENSE_HALF_WAVE 1

// A press needs 4 edges inside PD_WINDOW_US and ends after PD_RELEASE_US
// without an edge. The release time tolerates one missing edge.
#if SENSE_HALF_WAVE
static const uint32_t PD_WINDOW_US = 100000;
static const uint32_t PD_RELEASE_US = 55000;
#else
static const uint32_t PD_WINDOW_US = 60000;
static const uint32_t PD_RELEASE_US = 35000;
#endif
static const uint8_t PD_MIN_EDGES = 4;

// ---------------------------------------------------------------------------
// Sense input
// ---------------------------------------------------------------------------
static QueueHandle_t edgeQueue;
static pd_t detector;

static void IRAM_ATTR senseIsr() {
  uint64_t t = (uint64_t)esp_timer_get_time();
  xQueueSendFromISR(edgeQueue, &t, NULL);
}

// ---------------------------------------------------------------------------
// Audio
// ---------------------------------------------------------------------------
static const size_t BLOCK_FRAMES = 256;

static i2s_chan_handle_t txChan;
static TaskHandle_t audioTaskHandle;

static void setupI2S() {
  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  ESP_ERROR_CHECK(i2s_new_channel(&chanCfg, &txChan, NULL));

  i2s_std_config_t stdCfg = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                    I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
      .mclk = I2S_GPIO_UNUSED,
      .bclk = (gpio_num_t)I2S_BCLK_PIN,
      .ws = (gpio_num_t)I2S_LRCK_PIN,
      .dout = (gpio_num_t)I2S_DOUT_PIN,
      .din = I2S_GPIO_UNUSED,
      .invert_flags = {
        .mclk_inv = false,
        .bclk_inv = false,
        .ws_inv = false,
      },
    },
  };
  ESP_ERROR_CHECK(i2s_channel_init_std_mode(txChan, &stdCfg));
  ESP_ERROR_CHECK(i2s_channel_enable(txChan));
}

static void writeFrames(const int16_t *stereo, size_t frames) {
  size_t written = 0;
  esp_err_t err = i2s_channel_write(txChan, stereo, frames * 2 * sizeof(int16_t), &written, 1000);
  if (err != ESP_OK) {
    Serial.printf("i2s write failed: %s\n", esp_err_to_name(err));
  }
}

static void playChime() {
  static int16_t mono[BLOCK_FRAMES];
  static int16_t stereo[BLOCK_FRAMES * 2];

  chime_synth_t synth;
  chime_synth_init(&synth, SAMPLE_RATE, CHIME_VOLUME);

  digitalWrite(AMP_EN_PIN, HIGH);
  vTaskDelay(pdMS_TO_TICKS(20));  // amplifier wakes against the running clocks

  size_t n;
  while ((n = chime_synth_render(&synth, mono, BLOCK_FRAMES)) > 0) {
    for (size_t i = 0; i < n; i++) {
      stereo[2 * i] = mono[i];
      stereo[2 * i + 1] = mono[i];
    }
    writeFrames(stereo, n);
  }

  // Flush the DMA ring with silence before the amplifier is shut down.
  memset(stereo, 0, sizeof(stereo));
  for (size_t i = 0; i < (SAMPLE_RATE / 10) / BLOCK_FRAMES + 1; i++) {
    writeFrames(stereo, BLOCK_FRAMES);
  }
  digitalWrite(AMP_EN_PIN, LOW);
}

static void audioTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    playChime();
    (void)ulTaskNotifyTake(pdTRUE, 0);  // drop requests that arrived mid-chime
  }
}

// ---------------------------------------------------------------------------
// Ring handling
// ---------------------------------------------------------------------------
static int64_t lastRingUs = -(int64_t)RING_LOCKOUT_MS * 1000;

static void ring(const char *source) {
  int64_t now = esp_timer_get_time();
  if (now - lastRingUs < (int64_t)RING_LOCKOUT_MS * 1000) {
    Serial.printf("press from %s ignored (lockout)\n", source);
    return;
  }
  lastRingUs = now;
  Serial.printf("ring (%s)\n", source);
  xTaskNotifyGive(audioTaskHandle);
}

// ---------------------------------------------------------------------------
// Arduino entry points
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("24 VAC calling bell starting");

  pinMode(AMP_EN_PIN, OUTPUT);
  digitalWrite(AMP_EN_PIN, LOW);
  setupI2S();
  xTaskCreate(audioTask, "audio", 4096, NULL, 5, &audioTaskHandle);

  pd_config_t cfg = {PD_WINDOW_US, PD_RELEASE_US, PD_MIN_EDGES};
  pd_init(&detector, &cfg);

  edgeQueue = xQueueCreate(64, sizeof(uint64_t));
  pinMode(SENSE_PIN, INPUT_PULLUP);
  attachInterrupt(SENSE_PIN, senseIsr, FALLING);
  pinMode(TEST_PIN, INPUT_PULLUP);

  Serial.println("ready: press BOOT to test the chime");
}

void loop() {
  static int testLowPolls = 0;      // consecutive polls with BOOT held
  static uint32_t edgesThisSecond = 0;
  static uint32_t lastReportMs = 0;

  uint64_t t;
  if (xQueueReceive(edgeQueue, &t, pdMS_TO_TICKS(5)) == pdTRUE) {
    do {
      pd_on_edge(&detector, t);
      edgesThisSecond++;
    } while (xQueueReceive(edgeQueue, &t, 0) == pdTRUE);
  }

  switch (pd_update(&detector, (uint64_t)esp_timer_get_time())) {
    case PD_EVENT_PRESS:
      ring("bell loop");
      break;
    case PD_EVENT_RELEASE:
      Serial.println("bell loop released");
      break;
    default:
      break;
  }

  // BOOT button: three consecutive 5 ms polls (about 15 ms) as debounce.
  if (digitalRead(TEST_PIN) == LOW) {
    if (++testLowPolls == 3) {
      ring("test button");
    }
  } else {
    testLowPolls = 0;
  }

  // Bring-up aid: edge rate while the loop is active. Expect about 50 or 60
  // per second with SENSE_HALF_WAVE 1, and about 100 or 120 with 0.
  uint32_t nowMs = millis();
  if (nowMs - lastReportMs >= 1000) {
    if (edgesThisSecond > 0) {
      Serial.printf("sense: %u edges in the last second\n", (unsigned)edgesThisSecond);
    }
    edgesThisSecond = 0;
    lastReportMs = nowMs;
  }
}
