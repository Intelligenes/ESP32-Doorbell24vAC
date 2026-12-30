# Arduino sketch: 24 VAC calling bell (PC814 / EL814 build)

Open `arduino/doorbell24vac/doorbell24vac.ino` in the Arduino IDE (the four `press_detector` and `chime_synth` files in the same folder load as extra tabs and compile with it).

## Arduino IDE setup

1. Boards Manager: install **esp32 by Espressif Systems**, version 3.0.0 or newer. Version 2.x will not compile, because the sketch uses the ESP-IDF 5 I2S driver.
2. Board: **ESP32S3 Dev Module**.
3. Plug the phone charger or a computer into either USB-C port of the dev board. Flash through the port marked UART, or through the one marked USB with **USB CDC On Boot: Enabled**.
4. Upload, open the Serial Monitor at 115200 baud.

## Wiring for the parts you bought

The phone charger powers the ESP32-S3 and the amplifier, so the bridge rectifier, fuse and buck converter from the earlier design are not needed. The 24 VAC only feeds the button-sense circuit.

**Amplifier (MAX98357A)**

| MAX98357A | ESP32-S3 |
|---|---|
| VIN | 5V |
| GND | GND |
| BCLK | GPIO8 |
| LRC | GPIO9 |
| DIN | GPIO7 |
| SD | GPIO5 |
| GAIN | leave open |

These pins match an ESP32-S3 board whose header is silk-screened with plain GPIO numbers, with the amplifier mounted directly above the header: the LRC, BCLK, DIN, GAIN and SD pads then sit over GPIO9, 8, 7, 6 and 5, so each signal needs only a short jumper. GAIN stays unconnected (GPIO6 unused). The GND and VIN pads sit over GPIO4 and GPIO3, which must **not** be connected to them. Wire GND to a `G` pin and VIN to the `5V` pin instead. Any free GPIO works if you change the constants at the top of the sketch.

Connect the speaker (4 or 8 ohm, 3 W) to the two screw pads or solder pads marked + and -. A 470 uF capacitor across VIN and GND helps if you ever raise the volume.

**Button sense (PC814 / EL814 AC-input optocoupler)**

```
24 VAC leg A --- push button --- R1 4.7k --- pin 1
24 VAC leg B ----------------------------- pin 2

pin 4 (collector) --- ESP32 GPIO10, and R2 10k to ESP32 3V3
pin 3 (emitter)   --- ESP32 GND
```

- **No diode is needed.** The two anti-parallel LEDs conduct on both half-cycles, so the sketch expects two edges per AC cycle (`SENSE_HALF_WAVE 0`).
- **Package.** These parts are mostly sold as SOP-4. Mount one on a SOP-to-DIP adapter board, or look for a DIP-4 LTV-814 or EL814.
- **Resistor.** R1 should be rated 1/2 W. R2 is the collector pull-up. The sketch also enables the internal pull-up.
- **Retrofit.** The old chime's TRANS wire is leg B, and its FRONT wire (the wire coming back from the button) takes the place of "push button" above.

## Bring-up in two stages

**Stage 1, sound only.** Wire the amplifier and speaker, upload, and press the BOOT button. The serial monitor prints `ring (test button)` and the chime plays for about 3.5 s. A second press within 4 s prints `ignored (lockout)`. If the chime is too quiet or too loud, change `CHIME_VOLUME` near the top of the sketch.

**Stage 2, button sense.** Wire the sense circuit and connect 24 VAC (the real transformer, or any 12 to 24 VAC source, through a switch). Close the switch. The monitor should print `sense: 100 edges in the last second` (120 on a 60 Hz supply) and `ring (bell loop)`, followed by `bell loop released` when you open it.

| Symptom | Likely cause |
|---|---|
| No `sense:` lines at all | Collector not on GPIO10, emitter not on GND, or LED side open |
| About 50 edges per second | One LED direction is not conducting. Check the part is AC-input (PC814, not PC817) |
| Fewer than 80 edges per second | Too little LED current: check R1 and the supply voltage |
| Constant edges with the button open | An illuminated button (its lamp passes current), or leakage in long wire runs |
| Chime distorted or ESP32 resets on loud chimes | Charger rated below 1 A, or no capacitor across the amplifier supply. Lower `CHIME_VOLUME` |

## Not used

The PAM8403 board is an analog amplifier. The ESP32-S3 has no DAC, so it cannot drive that board with this code.

## Keeping the files in sync

`press_detector.*` and `chime_synth.*` in the sketch folder are copies of the files in `main/`. `make test` in `test/host` checks that the copies match and runs the unit tests against them, including the full-wave and half-wave cases at 50 Hz and 60 Hz.
