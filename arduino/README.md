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
| BCLK | GPIO8 |
| LRC | GPIO9 |
| DIN | GPIO7 |
| SD | GPIO5 |
| GAIN | leave open |

These pins match an ESP32-S3 board whose header is silk-screened with plain GPIO numbers, with the amplifier mounted directly above the header: the LRC, BCLK, DIN, GAIN and SD pads then sit over GPIO9, 8, 7, 6 and 5, so each signal needs only a short jumper. GAIN stays unconnected (GPIO6 unused). The GND and VIN pads sit over GPIO4 and GPIO3, which must **not** be connected to them. Wire GND to a `G` pin and VIN to the `5V` pin instead. Any free GPIO works if you change the constants at the top of the sketch.

Connect the speaker (4 or 8 ohm, 3 W) to the two screw pads or solder pads marked + and -. A 470 uF capacitor across VIN and GND helps if you ever raise the volume.

**Button sense (PC817 module, channel 1)**

The module has two screw terminals per side for each channel. Hold it so the printed labels `G V2` and `G V1` read upright: the **top** terminals are the inputs (`G IN2`, `G IN1`) and the **bottom** terminals are the outputs (`G V2`, `G V1`). Use channel 1, the right-hand pair in that orientation.

```
24 VAC leg A --- push button --- 4.7k resistor ---|>|--- IN1   (top right terminal)
                                                 1N4007
                                         (band toward the module)
24 VAC leg B -------------------------------------------- G     (top, next to IN1)

V1 (bottom right terminal) --- ESP32 GPIO10
G  (bottom, next to V1)    --- ESP32 GND
```

- **No supply wire is needed.** The output side has only two terminals, `V1` and `G`. `V1` is the open-collector output and `G` its ground. The sketch turns on the ESP32's internal pull-up (about 45 kohm), which holds GPIO10 high until the optocoupler pulls it low. Input `G` and output `G` are separate and isolated from each other.
- **The diode is mandatory.** A PC817 LED tolerates 6 V in reverse and 24 VAC reaches 34 V. The 1N4007 blocks the negative half-cycles. This makes the circuit half-wave, so the sketch is tuned for one edge per AC cycle.
- **Resistor value.** The input side already has a series resistor (the SMD parts next to the input terminals read `202`, about 2 kohm). With the external 4.7 kohm that is about 6.7 kohm in total, which gives the LED a peak of about 5 mA. Keep the external resistor: without it, 24 VAC across a 2 kohm SMD part would overheat it.
- **Jumpers.** Leave the two black jumpers where they are for now. The bench check below shows whether they matter.
- **Retrofit.** The old chime's TRANS wire is leg B, and its FRONT wire (the wire coming back from the button) takes the place of "push button" above.

**Bench check before connecting the output to the ESP32.** With the output terminals unconnected, put 5 V (ESP32 `5V` pin) on `IN1` and the ESP32 `G` on the input-side `G`. The channel's indicator LED should light. With a multimeter on resistance or continuity between `V1` and the output-side `G`, you should read open with the input off and a low resistance with the input on. If instead you read the same value in both cases, stop and send me the readings.

## Bring-up in two stages

**Stage 1, sound only.** Wire the amplifier and speaker, upload, and press the BOOT button. The serial monitor prints `ring (test button)` and the chime plays for about 3.5 s. A second press within 4 s prints `ignored (lockout)`. If the chime is too quiet or too loud, change `CHIME_VOLUME` near the top of the sketch.

**Stage 2, button sense.** Wire the sense circuit and connect 24 VAC (the real transformer, or any 12 to 24 VAC source, through a switch). Close the switch. The monitor should print `sense: 50 edges in the last second` (60 on a 60 Hz supply) and `ring (bell loop)`, followed by `bell loop released` when you open it.

| Symptom | Likely cause |
|---|---|
| No `sense:` lines at all | V1 not on GPIO10, output `G` not on GND, or the diode is reversed. Swap V1 and `G` if the bench check read the other way round |
| About 100 edges per second | The module output is inverted or the diode is missing. Add or reverse the diode |
| Fewer than 40 edges per second | Too little LED current: reduce the external resistor |
| Constant edges with the button open | An illuminated button (its lamp passes current), or leakage in long wire runs |
| Chime distorted or ESP32 resets on loud chimes | Charger rated below 1 A, or no capacitor across the amplifier supply. Lower `CHIME_VOLUME` |

## Not used

The PAM8403 board is an analog amplifier. The ESP32-S3 has no DAC, so it cannot drive that board with this code.

## Keeping the files in sync

`press_detector.*` and `chime_synth.*` in the sketch folder are copies of the files in `main/`. `make test` in `test/host` checks that the copies match and runs the unit tests against them, including the half-wave 50 Hz and 60 Hz cases used by this sketch.
