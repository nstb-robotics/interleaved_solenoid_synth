# Interleaved Solenoid Synth

A MIDI instrument that plays pitched notes on pneumatic solenoid valves.

A single solenoid valve cannot open and close fast enough to reproduce higher
notes. Four valves are driven 90° out of phase, each switching at **1/4 of the
target frequency**. Their combined pulsation adds up to the target frequency, so
the ensemble plays above any single valve's response limit.

## Hardware

- Arduino Mega 2560
- 4 × high-speed 2-port solenoid valve, 24 V
  (built with SMC SX10 / KOGANEI K2-series valves, but not tied to a specific
  model — any sufficiently fast valve works; a higher switching frequency
  raises the usable top note)
- 1 × low-side N-ch MOSFET driver per valve

Each valve needs a **flyback diode** (e.g. 1N4148) across it. Cheap MOSFET
switch modules usually omit it, and the missing diode is the common cause of
overheating / burnt smell.

Keep the switching edges sharp (low gate resistance, or a gate driver such as
TC4427) so the square wave doesn't round off and dull the tone at high notes.

| Channel | Pin | Timer | Phase |
|---|---|---|---|
| 1 | 11 | Timer1 | 0° |
| 2 | 5  | Timer3 | 90° |
| 3 | 6  | Timer4 | 180° |
| 4 | 46 | Timer5 | 270° |

Pin 13 is a status LED.

## MIDI

- Serial, 38400 bps (e.g. DAW → loopMIDI → Hairless MIDI)
- Channel 1 only, monophonic
- Note on/off and pitch bend
- CC#6 / CC#16–19 set the pitch-bend range; CC#1 maps modulation to duty cycle

## Range

Note 47–95 (B2–B6). B2 is the low limit: below it the 16-bit timer value
exceeds 65535 at this prescaler, so lower notes need a different prescaler.

## Build

1. Keep the four files in a folder named `interleaved_solenoid_synth`.
2. Open `interleaved_solenoid_synth.ino` in the Arduino IDE.
3. Select board **Arduino Mega or Mega 2560** (Timer3/4/5 and pin 46 are Mega-only).
4. Upload.

## Files

- `interleaved_solenoid_synth.ino` — main sketch (MIDI parsing, timers, output)
- `config.h` — pins, note range, duty and timer limits
- `midi_tables.h` — note frequency table
- `duty_tables.h` — per-note duty cycle table

## License

Released under the MIT License — see [LICENSE](LICENSE).
