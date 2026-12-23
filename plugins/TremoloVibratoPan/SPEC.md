**English** | [Italiano](SPEC-it.md)

# Officina Tremolo Vibrato Pan (`Omod`, Fx|Modulation)

Tempo-syncable amplitude modulation (tremolo), frequency modulation (vibrato) and auto-pan, from LFOs sharing one
rate and waveform. Stereo, with the suite-wide `mono` and `bypass` parameters. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `rate` | 0.05 .. 30 Hz (log) | 4 Hz | used when `sync` is Off |
| `sync` | Off + 1/64 .. 8 bars, straight / dotted / triplet | Off | host tempo, fallback 120 BPM |
| `waveform` | Sine, Triangle, Square, Saw up, Sample & hold, Smooth random | Sine | |
| `amOn`, `amDepth`, `amPhase` | bool, 0 .. 100 %, 0 .. 360 deg | on, 50 %, 0 | |
| `fmOn`, `fmDepth`, `fmPhase` | bool, 0 .. 400 cents, 0 .. 360 deg | off, 30, 0 | |
| `panOn`, `panRange`, `panCenter` | bool, 0 .. 100 %, -100 .. +100 % | off, 50 %, 0 | |
| `xFactor` | 0.25 .. 4 x | 1 | pan LFO rate = rate x xFactor |
| `mix`, `gain` | 0 .. 100 %, -24 .. +12 dB | 100 %, 0 dB | |

## Behaviour

- AM gain is `1 - depth * (0.5 - 0.5 * lfo)`: 1 at the LFO peak, `1 - depth` at the trough, so the envelope period
  equals the LFO period.
- FM is a delay whose rate of change is `1 - 2^(cents * lfo / 1200)`: the pitch deviates by `cents` around the original
  pitch. A leaky integrator (0.3 Hz) keeps the delay around its 40 ms centre, so below about 0.3 Hz the deviation
  falls. The dry path is delayed by the same 40 ms while FM is on, and that latency is reported to the host (0 when
  FM is off).
- Auto-pan uses an equal-power balance law that is unity at the centre (up to +3 dB at a hard side), driven by its own
  LFO at `rate * xFactor`; in mono mode it is skipped.
- Synced rates lock to the host PPQ when the host plays.

## Interpretations and deviations

- The three LFOs share rate, waveform and sync; AM and FM have their own phase, and the pan LFO has none.
- `fmDepth` goes up to 400 cents; the delay buffer is 90 ms.

## Tests (`tests/tremolovibratopan_tests.cpp`, at 44.1 and 96 kHz)

AM 100 % sine at 2 and 5 Hz has an envelope period of 0.5 s and 0.2 s and falls to silence; AM depth and phase;
FM 50 and 120 cents give a measured deviation within +-5 %; FM latency reported only while on; pan balance law and
full-range sweep; xFactor scales the pan rate; sync period at 120 and 75 BPM from a mock playhead; mix 0 is a null;
every waveform stays bounded; ids; presets; shared checks.
