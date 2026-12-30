/*
 * Build-time configuration. Edit here, then `idf.py build flash`.
 */
#ifndef CONFIG_H
#define CONFIG_H

/* ---- Sound output -------------------------------------------------------
 * CHIME_OUTPUT_I2S    MAX98357A amplifier and speaker, synthesized ding-dong.
 * CHIME_OUTPUT_BUZZER Passive buzzer on BUZZER_GPIO, two-tone beep.
 */
#define CHIME_OUTPUT_I2S    1
#define CHIME_OUTPUT_BUZZER 2
#define CHIME_OUTPUT        CHIME_OUTPUT_I2S

/* Chime loudness, 0.0 to 1.0. Full scale into a 4 ohm speaker at 5 V is about
 * 3 W, which a small 5 V buck module can only just supply. Start at 0.6. */
#define CHIME_VOLUME        0.6f
#define CHIME_SAMPLE_RATE   22050

/* ---- Pins -----------------------------------------------------------------
 * The amplifier pads LRC, BCLK, DIN, GAIN and SD sit over GPIO9, 8, 7, 6 and 5
 * when the breakout is mounted directly above the header (GAIN is unused).
 * Avoided on purpose: GPIO0/3/45/46 (strapping, except the BOOT test button),
 * GPIO19/20 (USB), GPIO26 to 37 (flash and PSRAM).
 */
#define SENSE_GPIO          10   /* optocoupler collector, pulled up to 3V3 */
#define TEST_BUTTON_GPIO    0    /* BOOT button, bench test without 24 VAC */

#define I2S_BCLK_GPIO       8
#define I2S_LRCK_GPIO       9
#define I2S_DOUT_GPIO       7
#define AMP_EN_GPIO         5    /* MAX98357A SD pin, high = amplifier on */

#define BUZZER_GPIO         15

/* ---- Press handling ------------------------------------------------------
 * 1 = PC817 (DC-input) behind a series 1N4007: one edge per AC cycle.
 * 0 = PC814 or EL814 (AC-input): two edges per AC cycle.
 */
#define SENSE_HALF_WAVE     1

/* Ignore further presses for this long after a chime starts. */
#define RING_LOCKOUT_MS     4000

#endif /* CONFIG_H */
