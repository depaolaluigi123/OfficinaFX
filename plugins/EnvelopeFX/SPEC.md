**English** | [Italiano](SPEC-it.md)

# Officina EnvelopeFX (`Oenv`, Fx|Modulation)

Transient-triggered envelope effects. Every detected transient starts an envelope that falls linearly from 1 to 0 over
`envLength`; the envelope sweeps volume, a low-cut and a high-cut filter, a stutter and a delay at once. Stereo, with
the suite-wide `mono` (input summed, output identical on both channels) and `bypass`. Original DSP from public
techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `envLength` | 10 ms .. 4 s (log) | 300 ms | ignored when `sync` is not Off |
| `sync` | Off + 1/64 .. 8 bars, straight / dotted / triplet | Off | host tempo, fallback 120 BPM; length limited to 8 s |
| `sensitivity` | 0 .. 100 % | 50 | transient detector |
| `volumeRange` | -100 .. +100 % | -50 | gain = 1 + range * e (-100 %: swell from silence; +100 %: boost up to +6 dB) |
| `lowCutRange`, `lowCutRes` | 0 .. 100 %, 0 .. 100 % | 0, 20 | high-pass cutoff `20 Hz * 600^(range * e)` (up to 12 kHz) |
| `highCutRange`, `highCutRes` | 0 .. 100 %, 0 .. 100 % | 0, 20 | low-pass cutoff `20 kHz / 200^(range * e)` (down to 100 Hz) |
| `glitchRange` | 0 .. 100 % | 0 | probability that an envelope stutters |
| `delayRange` | 0 .. 100 % | 0 | delay send (extra: the spec lists no send level) |
| `delayTimeFactor` | 0.0625 .. 1 (log) | 0.25 | delay time = factor * envelope length (max 4 s) |
| `delayFeedback` | 0 .. 95 % | 40 | |
| `delayLowCut`, `delayLowRes` | 20 Hz .. 2 kHz, 0 .. 100 % | 100 Hz, 0 | high-pass in the feedback loop |
| `delayHighCut`, `delayHighRes` | 500 Hz .. 20 kHz, 0 .. 100 % | 8 kHz, 0 | low-pass in the feedback loop |
| `mix` | 0 .. 100 % | 100 | |

Resonance maps to Q = 0.707 .. 4 (exponential).

## Behaviour

- Detector: fast peak follower (instant attack, 10 ms release) against a slow RMS (50 ms). An onset is a fast peak
  above `14 - 9 * sensitivity` dB over the previous slow value and above a floor of `-20 - 40 * sensitivity` dBFS.
  It re-arms when the ratio falls below half the onset ratio; at least 20 ms between triggers. A trigger restarts a
  running envelope. A steady tone triggers only at its start.
- Idle: with no envelope the signal path is exactly the input (filters are cross-faded to zero, gain is 1); with
  `mix` 0, or all ranges 0, the output equals the input bit for bit (apart from the delay tail, which needs
  `delayRange` > 0).
- Stutter: the first slice after the transient (envelope / 8, limited to 5 .. 120 ms) is passed through and recorded,
  then repeated (0.5 ms edge fades, 1.5 ms cross-fade) until the envelope ends. The decision uses a deterministic
  pseudo-random generator.
- Delay: fed by the processed signal times `delayRange * e`; the echo is added to the output. The feedback goes
  through DC blocker, high-pass, low-pass, a soft limiter (ceiling 4) and is scaled by `1 / max(1, Q)` so that
  resonance cannot make the loop unstable. The time follows its target with a 50 ms smoothing.
- Output has a final safety clip; non-finite input samples are replaced by zero.

## Interpretations and deviations

- `delayRange` is an added parameter (send level of the envelope delay).
- The filter ranges are 0 .. 100 % (unipolar); only `volumeRange` is bipolar.
- The envelope shape is a fixed linear decay.
