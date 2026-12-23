**English** | [Italiano](SPEC-it.md)

# Officina ADT Sim (`Odbl`, Fx|Delay)

Voice doubling with up to four voices, and a tape-style automatic double tracking (ADT) mode, selected by `mode`
(Voices | Tape double). Original DSP written from public techniques. Stereo, with the suite-wide `mono` and `bypass`
parameters; tempo sync (ADT LFO) follows the host (fallback 120 BPM).

## Parameters

Voices mode, per voice k = 1..4:

| ID | Range | Notes |
|---|---|---|
| `onK` | bool | |
| `gainK` | -24 .. +6 dB | default -3 dB |
| `panK` | -100 .. +100 % | |
| `delayK` | 0 .. 60 ms | exact delayed copy when no detune and no modulation |
| `detuneK` | -50 .. +50 cents | |
| `depthK`, `rateK` | 0 .. 100 %, 0.05 .. 10 Hz | slow pitch / time modulation of the voice |
| `feedbackK` | 0 .. 70 % | bounded (limiter + DC blocker) |
| `octaveK` | -1, 0, +1 | |

Global: `direct` (on), `directGain`, `directPan`, `eqLow`, `eqHigh` (+-12 dB shelves at 250 Hz and 5 kHz on the
voices), `alignDirect`, `outGain` (-24 .. +12 dB).

Tape double mode: `adtTime` (1 .. 40 ms), `varispeed` (-20 .. +20 %, changes the copy delay), `position` (Behind | In
front), `lfoOn`, `lfoRate` / `lfoSync` / `lfoShape` (Sine, Triangle, Smooth random, Sample & hold) / `lfoRange`
(wow), `flutter` / `flutterRate`; per path (source `src*`, copy `cpy*`): `Pan`, `Drive`, `Mute`, `Phase`, `Level`.

## Behaviour

- Voices use a write-then-read delay (exact copy with zero detune); detune and octave use a two-tap sweeping
  grain (3..24 ms). The voices are summed, panned and shaped by the shelves.
- ADT: the copy is the source delayed by `adtTime` * (1 + varispeed); `position` In front delays the source by a fixed 56 ms
  so the copy can lead, and the plugin reports that latency to the host (only in that setting).
- Latency in Voices mode and in Behind position is 0.

## Interpretations and deviations from the design note

- `alignDirect` delays the direct signal by the mean delay of the active voices (our reading of "latency-aligned
  dry").
- `adtTime` and `outGain` are additions to the listed parameters.
- The fixed 56 ms of the In front position is our choice (it exceeds the largest copy delay, 40 ms plus 20 % varispeed).

## Tests (`tests/adtsim_tests.cpp`, at 44.1 and 96 kHz)

Zero-detune 10 ms voice is an exact delayed copy; +10 cents shifts a 1 kHz sine by 5.8 Hz (+-1 Hz); octave voices;
pan, gain and direct; alignDirect; shelves; bounded feedback; ADT delay, position and latency, varispeed, mute and
phase; ADT LFO period at 120 and 60 BPM from a mock playhead; ids, presets and the shared checks.
