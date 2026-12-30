# Hardware notes: PC817 build

See [`wiring.svg`](wiring.svg) for the connection diagram and [`BOM.md`](BOM.md) for the parts list.

## Button sense circuit

```
24 VAC leg A --- push button --- R1 4.7k ---|>|--- IN+  (PC817 module, channel 1, terminal IN1)
                                           D1 1N4007, band toward the module
24 VAC leg B ------------------------------------- G (input side)

module V1 -> GPIO10             module G (output side) -> ESP32 GND
```

**Why the diode.** A PC817 LED is rated for 6 V of reverse voltage, and 24 VAC reaches 34 V peak. D1 blocks every negative half-cycle (it sees up to 34 V in reverse and is rated for 1000 V). The LED conducts on the positive half-cycles only, so the output falls once per AC cycle: 50 edges per second on 50 Hz, 60 on 60 Hz.

**Current.** The module carries a series resistor of about 2 kohm on its LED input (the SMD parts read `202`). With R1 = 4.7 kohm that makes about 6.7 kohm, so the LED peaks at about 4.9 mA ((34 V - 1.2 V) / 6.7 kohm) and averages under 2 mA. R1 dissipates about 0.03 W and the onboard resistor about 0.012 W. R1 must stay: without it the peak would reach 17 mA and the small SMD resistor would dissipate about 0.15 W. The PC817 current transfer ratio (50 percent or higher at 5 mA) is far more than needed to pull GPIO10 low against the internal pull-up of about 45 kohm (under 0.1 mA).

**Output side.** The module has only two output terminals per channel, `V` and `G`: the open-collector output and its ground, with no supply terminal. Power is not needed there. The ESP32's internal pull-up holds GPIO10 high between pulses, and the output pulls it to ground while the LED is lit. Input and output grounds are separate, which preserves the isolation.

**Detector timing.** Edges are one AC cycle apart (20 ms at 50 Hz, 16.7 ms at 60 Hz). A press needs 4 edges inside 100 ms, so the earliest detection is the fourth edge, 60 ms after the first on 50 Hz. A release is declared after 55 ms without an edge, which tolerates one dropped cycle (a 40 ms gap). These are the `SENSE_HALF_WAVE 1` values in the sketch and in `main/config.h`.

**Isolation.** The optocoupler is the only connection between the bell loop and the logic side. In a retrofit the loop can come from an unrelated transformer with no shared reference.

## Audio

The MAX98357A receives I2S at 22.05 kHz, 16-bit, the same sample in both slots. Its SD pin (GPIO5) is driven low between chimes, which silences idle hiss and cuts standby current. The default volume of 0.6 keeps the estimated amplifier peak near 1.5 W into 4 ohm. A 1 A charger covers that. At volume 1.0 into 4 ohm the amplifier can draw about 0.65 A at the 5 V rail, so use a charger rated 1 A or more and add the optional 470 uF capacitor.

## Wiring the bell loop

**Retrofit, replacing a mechanical chime.** The chime's TRANS terminal is transformer leg B. Its FRONT terminal (and REAR, wired in parallel if you use two buttons) is the wire coming back from the button, so it takes the place of "push button" in the diagram. Because the sense circuit draws only a few milliamps, no extra power connection is needed at the chime location.

**New installation.** Transformer leg A goes to one side of each push button (buttons wire in parallel). The other side of the button goes to R1. Transformer leg B goes straight to IN-.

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
