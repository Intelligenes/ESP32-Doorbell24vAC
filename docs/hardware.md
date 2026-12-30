# Hardware notes: PC814 / EL814 build

See [`wiring.svg`](wiring.svg) for the connection diagram and [`BOM.md`](BOM.md) for the parts list.

## Button sense circuit

```
24 VAC leg A --- push button --- R1 4.7k --- pin 1  (PC814 / EL814)
24 VAC leg B ------------------------------- pin 2

pin 4 (collector) -> GPIO10, and R2 10k to 3V3        pin 3 (emitter) -> GND
```

**Why this part.** The PC814 family has two LEDs in anti-parallel inside one package, so both half-cycles of the AC drive the photo-transistor and no diode or rectifier is needed. The collector falls once per half-cycle: 100 edges per second on 50 Hz, 120 on 60 Hz.

**Current.** With 24 VAC (34 V peak) across R1 = 4.7 kohm and the LED (about 1.2 V), the LED sees roughly 5 mA RMS and 7 mA peak. R1 dissipates about 0.11 W at 24 V and 0.15 W on a 28 V unloaded transformer, so a 1/2 W part gives comfortable margin. The photo-transistor saturates against the 10 kohm pull-up with a large reserve, and it still switches on a 12 VAC source (about 3.4 mA peak).

**Edge train.** The LED conducts except within a few volts of each zero crossing, so the collector rises for about 0.7 ms every half-cycle. That is far longer than the optocoupler turn-off time at this load. The firmware counts edges rather than reading a level, which also rejects a stray interference pulse.

**Detector timing.** Edges are 10 ms apart at 50 Hz and 8.3 ms at 60 Hz. A press needs 4 edges inside 60 ms (the fourth edge, 30 ms after the first, on 50 Hz). A release is declared after 35 ms without an edge, which tolerates one dropped half-cycle. These are the `SENSE_HALF_WAVE 0` values in the sketch and in `main/config.h`.

**Isolation.** The optocoupler is the only connection between the bell loop and the logic side. In a retrofit the loop can come from an unrelated transformer with no shared reference.

## Audio

The MAX98357A receives I2S at 22.05 kHz, 16-bit, the same sample in both slots. Its SD pin (GPIO5) is driven low between chimes, which silences idle hiss and cuts standby current. The default volume of 0.6 keeps the estimated amplifier peak near 1.5 W into 4 ohm. A 1 A charger covers that. At volume 1.0 into 4 ohm the amplifier can draw about 0.65 A at the 5 V rail, so use a charger rated 1 A or more and add the optional 470 uF capacitor.

## Wiring the bell loop

**Retrofit, replacing a mechanical chime.** The chime's TRANS terminal is transformer leg B. Its FRONT terminal (and REAR, wired in parallel if you use two buttons) is the wire coming back from the button, so it takes the place of "push button" in the diagram. Because the sense circuit draws only a few milliamps, no extra power connection is needed at the chime location.

**New installation.** Transformer leg A goes to one side of each push button (buttons wire in parallel). The other side of the button goes to R1. Transformer leg B goes straight to optocoupler pin 2.

## Limitations

- **Illuminated push buttons** place a lamp across the contacts. The lamp passes a continuous few milliamps through the sense branch, so the loop always reads as closed and the unit chimes once at power-up and never again. Use an unlit button or remove the lamp.
- **DC or low-voltage buttons** produce no edge train. The detector is built for AC.
- **Very long wire runs** add resistance in series with R1. A 100 m run of 22 AWG adds about 6 ohm, which is negligible against 5 kohm.

## Option: power the unit from the bell transformer

Skip the phone charger by adding a second 24 VAC tap (the unit then needs both transformer legs permanently, which a retrofit chime location often lacks).

| Part | Spec | Role |
|---|---|---|
| Bridge rectifier | 1 A, 100 V or higher (DB107, MB10S) | AC to DC |
| PTC resettable fuse | 0.5 A hold, 30 V or higher | Overcurrent protection |
| Capacitor | 220 uF, 63 V | Bulk filter |
| Buck module | Input range reaching 40 V or more, 1 A, adjustable. XL7015 or LM2596HV. Not MP1584 or Mini360 (28 V and 17 V input limits) | 24 V rail to 5.0 V |
| Schottky diode | 1N5819 | Keeps USB from back-feeding the buck module |

Connect the transformer through the fuse to the bridge AC pins, the bridge output through the capacitor to the buck input, and the buck output (trimmed to exactly 5.0 V on a multimeter before connecting anything else) to the ESP32-S3 5V pin through the Schottky diode and to the amplifier VIN. Peak voltage after the bridge is about 32 V from a nominal 24 VAC transformer and up to 40 V unloaded, which is why the buck module needs the higher input rating.
