# Bill of materials: PC817 build (branch `pc817`)

Tick each line you already own. Quantities are for one unit.

## Common to every build

| Done | Part | Spec that matters | Qty |
|---|---|---|---|
| [ ] | ESP32-S3 dev board | ESP32-S3-DevKitC-1 (N8, N8R2, N16R8) or equivalent. Needs 3V3, 5V, GND and GPIO 0, 4, 5, 6, 7, 10 | 1 |
| [ ] | USB phone charger and cable | 5 V, 1 A or more, with a cable to the board's USB-C port | 1 |
| [ ] | MAX98357A I2S amplifier breakout | The Adafruit-style 7-pin board (VIN, GND, SD, GAIN, DIN, BCLK, LRC) | 1 |
| [ ] | Speaker | 4 or 8 ohm, 3 W, 40 to 57 mm full range | 1 |
| [ ] | 24 VAC doorbell transformer | Class 2, 10 VA or more. A 16 VAC unit also works. Reuse the existing one | 1 |
| [ ] | Push button | Unlit type (an illuminated button keeps the loop conducting) | 1 |
| [ ] | Hookup wire | 22 to 24 AWG, plus bell wire for the button run | as needed |
| [ ] | Perfboard and 2-position screw terminals, or a breadboard for a first test | | 1 |
| [ ] | Enclosure | Needs speaker holes and room for the dev board | 1 |
| [ ] | Electrolytic capacitor (optional) | 470 uF, 10 V or higher, across the amplifier's VIN and GND | 1 |

## Sense circuit for this branch

| Done | Part | Spec that matters | Qty |
|---|---|---|---|
| [ ] | PC817 optocoupler module | 2-channel isolation board (only one channel is used). A bare PC817 (DIP-4) with a 10 kohm pull-up to 3V3 also works | 1 |
| [ ] | Diode | 1N4007. It blocks the negative half-cycles that would break the LED. Mandatory | 1 |
| [ ] | Resistor R1 | 4.7 kohm, 1/4 W. See the note below about the module's own resistor | 1 |

**Resistor value.** Boards of this type carry a series resistor on the LED input, usually a small SMD part marked `331` (330 ohm), `102` (1 kohm) or `472` (4.7 kohm). Aim for about 5 kohm in total. With `331` or `102`, use 4.7 kohm for R1. With `472` or higher, replace R1 with a wire.

## Not used

- **PAM8403 amplifier boards.** They take an analog input, and the ESP32-S3 has no DAC.
- **Bridge rectifier, fuse and buck converter.** Only needed if you power the unit from the bell transformer instead of a charger. See [`hardware.md`](hardware.md).

## Alternative sound output

The ESP-IDF firmware can drive a passive piezo buzzer on GPIO15 instead of the amplifier (set `CHIME_OUTPUT_BUZZER` in `main/config.h`). Use a passive buzzer with resonance near 2 to 4 kHz. A passive magnetic buzzer needs a transistor driver. The Arduino sketch supports the I2S chime only.
