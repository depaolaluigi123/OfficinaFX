**English** | [Italiano](SPEC-it.md)

# Officina Phaser (`Opha`, Fx|Modulation)

A phaser made of 2..8 classic first-order allpass stages or of 2..24 second-order ones (see Structure), the latter mixed with the dry signal so that every stage makes one notch,
with a feedback network (delay, diffusion, filters). Stereo, with the suite-wide `mono` and `bypass` parameters.
Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `notches` | 2 .. 24 | 6 | number of allpass stages = number of notches |
| `structure` | Stages, Notches | Stages (new instance) | Stages: `stages` first-order allpasses; Notches: `notches` second-order ones |
| `stages` | 2, 4, 6, 8 | 4 | used with Stages: N stages give N/2 notches, as the classic pedals count them |
| `minFreq`, `maxFreq` | 20 Hz .. 10 kHz, 100 Hz .. 20 kHz | 200 Hz, 4 kHz | sweep range (maxFreq is kept at least 1.5 x minFreq) |
| `rate` / `sync` | 0.01 .. 20 Hz / Off + 1/64 .. 8 bars | 0.4 Hz / Off | host tempo, fallback 120 BPM |
| `waveform` | Sine, Triangle, Saw up, Saw down, Square, Smooth random | Sine | |
| `depth` | 0 .. 100 % | 100 % | 0 = static notches |
| `feedback`, `invFeedback` | -99 .. +99 %, bool | 30 %, off | |
| `fbDelay` | 0 .. 50 ms | 0 | delayed feedback gives metallic, comb-like resonances |
| `fbDecay` | 0 .. 100 % | 0 | lowers the loop gain by up to 50 % |
| `fbDensity` | 0 .. 100 % | 0 | four allpass diffusers in the loop |
| `fbLowCut`, `fbHighCut` | 20 .. 2000 Hz, 1 .. 20 kHz | 20 Hz, 20 kHz | filters in the loop |
| `stereo` | 0 .. 180 deg | 90 | LFO phase of the right channel |
| `preDelay` | 0 .. 50 ms | 0 | delays the wet path only |
| `wetMode` | Mix, Wet only | Mix | Wet only outputs the allpass chain (flat magnitude) |
| `mix`, `gain` | 0 .. 100 %, -24 .. +12 dB | 50 %, 0 dB | |
| `pause` | bool | off | freezes the LFO |

## Behaviour

- Notch k (0-based) of N sits at `minFreq * (maxFreq / minFreq)^((k + s) / N)`, where `s = 0.5 + 0.5 * depth * lfo`.
  With depth 0 the notches are static at `s = 0.5`; with full depth each notch sweeps one slot of the log range.
- The stage Q follows the notch spacing (`3 / (ratio - 1)`, limited to 0.8 .. 16) so the notches land close to the
  stage centres; the stage frequencies are updated every 16 samples.
- The feedback loop: delay, diffusion, low / high cut, gain, DC blocker, soft limiter (ceiling 4); the output has a
  safety clip.

## Interpretations and deviations

- "Allpass pairs" is read as one second-order allpass per notch.
- The neighbours pull the outermost notches outwards of their stage centres. The stage centres are therefore laid out
  on a slightly narrower log span (solved from the cascade phase, cached per parameter set, not per sample), so the
  outermost notches land on `minFreq` at the lowest sweep position and on `maxFreq` at the highest one; the tests
  check all notches stay within +-2 % of the range at sweep positions 0, 0.5 and 1.
- `fbDecay` is defined as a loop-gain reduction, as the note does not specify its law.
- Latency is 0.

## Tests (`tests/phaser_tests.cpp`, at 44.1 and 96 kHz)

With depth 0 the FFT of the impulse response shows exactly `notches` notches, in increasing order, inside the
range and (up to 6 stages) near the nominal centres, for 2 .. 24 stages; Wet only is an allpass; extreme feedback
with every waveform stays bounded; feedback delay and pre-delay move the echo / signal by the set time; pause
freezes the sweep; sync period at 120 and 75 BPM from a mock playhead; stereo phase; feedback polarity and low cut;
ids; presets; shared checks.

## Structure: stages or notches

The editor's switch shows only the control of the chosen side. With Notches the engine is the one described above,
bit for bit. With Stages the chain is 2..8 first-order allpasses with one common corner that sweeps from `minFreq` to
`maxFreq` (geometrically, by `depth`); notches sit where the summed phase `-2 N atan(f / fc)` (frequency warped) is an
odd multiple of 180 degrees. Feedback network, stereo, pre delay, wet mode and mix work in both; a change of structure
or of the number of stages is cross faded over 20 ms. States and user presets saved without `structure` load as Notches
(declared default); a new instance and the Default preset are Stages, 4. The other factory presets stay on Notches.

Structure tests: 1/2/3/4 notches for 2/4/6/8 stages, stability at +-99 % feedback, default structure and factory presets, no clicks.
