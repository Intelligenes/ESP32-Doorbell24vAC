# ESP32-S3 24 VAC calling bell

A doorbell or call-bell unit that works with a standard 24 VAC bell transformer and push button. Pressing the button closes the bell loop, an optocoupler turns the AC into a signal the ESP32-S3 can read, and the ESP32-S3 plays a synthesized two-note "ding-dong" through a small I2S amplifier and speaker. A USB phone charger powers the whole unit, and the 24 VAC loop is used only for sensing the button.

![Wiring diagram](docs/wiring.svg)

## Pick your branch

The two builds differ only in the optocoupler circuit and one firmware constant.

| Branch | Optocoupler | Extra part | Edges per AC cycle |
|---|---|---|---|
| [`pc817`](../../tree/pc817) (also `main`) | PC817 (DC-input), often sold as a 2-channel module | one 1N4007 in series | 1 (half-wave) |
| [`pc814`](../../tree/pc814) | PC814, EL814 or LTV-814 (AC-input), mostly SOP-4 | none | 2 (full-wave) |

The PC817 build is the easier one to source and wire. AC-input parts are mostly SMD, so they need a SOP-to-DIP adapter board. You are on the **pc814** branch.

## What you need

The full checklist is in [`docs/BOM.md`](docs/BOM.md). In short:

- ESP32-S3 dev board (ESP32-S3-DevKitC-1 or equivalent)
- 5 V USB phone charger, 1 A or more, and a USB-C cable
- MAX98357A I2S amplifier breakout and a 4 or 8 ohm, 3 W speaker
- AC-input optocoupler (PC814, EL814 or LTV-814), one 4.7 kohm resistor and one 10 kohm resistor
- 24 VAC doorbell transformer and an unlit push button

[`docs/hardware.md`](docs/hardware.md) explains why each value was chosen and how to power the unit from the bell transformer instead of a charger.

## Build the firmware

### Arduino IDE (simplest)

Follow [`arduino/README.md`](arduino/README.md). In short: install the **esp32 by Espressif Systems** core 3.0.0 or newer, select **ESP32S3 Dev Module**, open `arduino/doorbell24vac/doorbell24vac.ino` and upload.

### ESP-IDF 5.x

```
. $IDF_PATH/export.sh
idf.py set-target esp32s3
idf.py build flash monitor
```

Pins, volume, output type (I2S chime or passive buzzer) and the lockout time are in `main/config.h`.

## Test sequence

1. Wire only the amplifier and speaker, upload, and press the BOOT button. The chime should play and the serial monitor (115200 baud) shows `ring (test button)`.
2. Wire the sense circuit and connect 24 VAC through a switch. The monitor prints `sense: N edges in the last second` (about 100 on 50 Hz mains, 120 on 60 Hz), then `ring (bell loop)`.

A DC supply cannot test the sense input. The detector needs an AC edge train.

## How it works

1. The bell loop runs through R1 to the optocoupler LED. While the button is held, the photo-transistor falls once per half-cycle of the AC (twice per full cycle).
2. A GPIO interrupt on GPIO10 timestamps every falling edge into a queue.
3. `press_detector` declares a press when four edges land inside a time window and a release after a short silence. A lone noise pulse, a short contact-bounce burst or one missing cycle cannot cause a false press or a false release.
4. A 4 s lockout means a held or hammered button rings once.
5. `chime_synth` renders the chime in real time: two struck-bar notes (E5 then C5), each built from three decaying partials at the ratios of a free-free metal bar. No audio file is stored. The amplifier is enabled through its SD pin only while the chime plays.

The detector and synthesizer are plain C with no ESP-IDF dependency, so they are unit-tested on a PC.

## Repository layout

```
arduino/doorbell24vac/   Arduino sketch plus the two C logic modules
main/                    ESP-IDF firmware (same logic, same pins)
docs/                    BOM, wiring diagram, hardware notes
test/host/               PC unit tests and a WAV renderer
```

## Tests and chime preview

```
cd test/host
make test        # detector and synthesizer tests, plus a check that the sketch copies match main/
make wav         # writes chime.wav so you can hear it on a PC
```

The detector tests cover full-wave and half-wave edge trains at 50 and 60 Hz with jitter, isolated noise, a contact-bounce burst, a dropped cycle, two separate presses and a stray edge before a real press. The synthesizer tests check both note frequencies, onset click, peak level, tail decay, volume scaling and agreement with the closed-form sum of decaying sinusoids.

## Verification status

- Unit tests: passing.
- Firmware: compiles without warnings for the esp32s3 target under ESP-IDF 5.4.1. The Arduino sketch was compile-checked as C++ against the same ESP-IDF headers that Arduino core 3.x wraps, with stubs for the basic Arduino calls. It has not been built with the Arduino IDE itself.
- Chime audio: rendered and checked spectrally (659.3 Hz and 523.3 Hz fundamentals, 3.55 s, no onset click). Not yet judged by ear on a speaker.
- Circuit: calculated, not yet built or measured. Check the optocoupler edge rate first (the serial monitor prints it), then loudness.

Reports from people who build it are welcome.

## Safety

The sense circuit connects only to the Class 2 secondary (30 VAC or less) of a listed doorbell transformer. Its mains primary and any change to building wiring are outside this project and belong to a qualified electrician working to local code. Isolate the transformer at the breaker before touching any bell wire, and keep the unit in an enclosure.

## License

Released under the GNU Affero General Public License v3.0. See [`LICENSE`](LICENSE).
