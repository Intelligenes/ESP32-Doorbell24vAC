# Arduino sketch: 24 VAC calling bell (PC817 build)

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
| BCLK | GPIO4 |
| LRC | GPIO5 |
| DIN | GPIO6 |
| SD | GPIO7 |
| GAIN | leave open |

Connect the speaker (4 or 8 ohm, 3 W) to the two screw pads or solder pads marked + and -. A 470 uF capacitor across VIN and GND helps if you ever raise the volume.

**Button sense (PC817 module, channel 1)**

```
24 VAC leg A --- push button --- 4.7k resistor ---|>|--- IN+ (module, channel 1)
                                                 1N4007
                                         (band toward the module)
24 VAC leg B -------------------------------------------- IN- (module, channel 1)

module VCC  --- ESP32 3V3        (not 5V)
module GND  --- ESP32 GND
module OUT1 --- ESP32 GPIO10
```

- **The diode is mandatory.** A PC817 LED tolerates 6 V in reverse and 24 VAC reaches 34 V. The 1N4007 blocks the negative half-cycles. This makes the circuit half-wave, so the sketch is tuned for one edge per AC cycle.
- **Module output voltage.** If the module has yellow jumpers that choose a 3.3 V or 5 V output pull-up, set them to 3.3 V. A 5 V pull-up would drive 5 V into a GPIO that tolerates 3.3 V.
- **Resistor value.** The module has its own series resistor on the input, usually a small SMD part marked `331` (330 ohm), `102` (1 kohm) or `472` (4.7 kohm). The total of that resistor and the external one should be about 5 kohm. With a `102` module the 4.7 kohm external resistor is correct. If your module reads `472` or higher, replace the external resistor with a wire. A 1/4 W resistor is enough for the external part.
- **Retrofit.** The old chime's TRANS wire is leg B, and its FRONT wire (the wire coming back from the button) takes the place of "push button" above.

## Bring-up in two stages

**Stage 1, sound only.** Wire the amplifier and speaker, upload, and press the BOOT button. The serial monitor prints `ring (test button)` and the chime plays for about 3.5 s. A second press within 4 s prints `ignored (lockout)`. If the chime is too quiet or too loud, change `CHIME_VOLUME` near the top of the sketch.

**Stage 2, button sense.** Wire the sense circuit and connect 24 VAC (the real transformer, or any 12 to 24 VAC source, through a switch). Close the switch. The monitor should print `sense: 50 edges in the last second` (60 on a 60 Hz supply) and `ring (bell loop)`, followed by `bell loop released` when you open it.

| Symptom | Likely cause |
|---|---|
| No `sense:` lines at all | Module VCC not on 3V3, OUT1 not on GPIO10, or the diode is reversed |
| About 100 edges per second | The module output is inverted or the diode is missing. Add or reverse the diode |
| Fewer than 40 edges per second | Too little LED current: reduce the external resistor |
| Constant edges with the button open | An illuminated button (its lamp passes current), or leakage in long wire runs |
| Chime distorted or ESP32 resets on loud chimes | Charger rated below 1 A, or no capacitor across the amplifier supply. Lower `CHIME_VOLUME` |

## Not used

The PAM8403 board is an analog amplifier. The ESP32-S3 has no DAC, so it cannot drive that board with this code.

## Keeping the files in sync

`press_detector.*` and `chime_synth.*` in the sketch folder are copies of the files in `main/`. `make test` in `test/host` checks that the copies match and runs the unit tests against them, including the half-wave 50 Hz and 60 Hz cases used by this sketch.
