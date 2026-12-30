# Bill of materials: PC814 / EL814 build (branch `pc814`)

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
| [ ] | AC-input optocoupler | PC814, EL814 or LTV-814 (two anti-parallel LEDs, 4 pins). Most vendors stock only the SOP-4 package | 1 |
| [ ] | SOP-4 to DIP adapter board | Only if the optocoupler is SMD. Skip for a DIP part | 1 |
| [ ] | Resistor R1 | 4.7 kohm, 1/2 W (it dissipates about 0.11 W at 24 VAC, 0.15 W on an unloaded 28 V transformer) | 1 |
| [ ] | Resistor R2 | 10 kohm, 1/4 W, pull-up from the collector to 3V3 | 1 |

A PC817 does not work here without extra parts. See the `pc817` branch for a build around it.

## Not used

- **PAM8403 amplifier boards.** They take an analog input, and the ESP32-S3 has no DAC.
- **Bridge rectifier, fuse and buck converter.** Only needed if you power the unit from the bell transformer instead of a charger. See [`hardware.md`](hardware.md).

## Alternative sound output

The ESP-IDF firmware can drive a passive piezo buzzer on GPIO15 instead of the amplifier (set `CHIME_OUTPUT_BUZZER` in `main/config.h`). Use a passive buzzer with resonance near 2 to 4 kHz. A passive magnetic buzzer needs a transistor driver. The Arduino sketch supports the I2S chime only.
