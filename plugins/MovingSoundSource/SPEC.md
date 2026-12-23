**English** | [Italiano](SPEC-it.md)

# Officina Moving Sound Source (`Odop`, Fx|Spatial)

Moving-source simulation. A virtual source travels along a path on an X/Y plane that passes the listener (at the
origin); distance and direction drive gain, pan, motion pitch shift, air absorption and a small room. Stereo, with the
suite-wide `mono` (input summed, output identical on both channels) and `bypass`. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `startX`, `startY`, `endX`, `endY` | -1 .. 1 | -1, 0.3, 1, 0.3 | path end points (world units; Y up) |
| `bend` | -1 .. 1 | 0 | quadratic bow of the path (left of travel for positive values) |
| `trackTime` | 0.1 .. 20 s (log) | 2 s | duration of one pass; ignored when `sync` is not Off |
| `sync` | Off + 1/64 .. 8 bars, straight / dotted / triplet | Off | host tempo, fallback 120 BPM |
| `centerTime` | 0 .. 100 % | 50 % | moment of one pass at which the source is closest to the listener |
| `direction` | Forward, Reverse, Ping-pong | Forward | Ping-pong = forward pass, then a reverse pass |
| `trigger` | Manual, Host play, Input level | Manual | what starts a pass |
| `manualPad` | bool | off | every change of this switch starts a pass (when `trigger` is Manual) |
| `trigThreshold` | -60 .. 0 dB | -30 dB | level that starts a pass in Input level mode (extra) |
| `scale` | 1 .. 300 m (log) | 30 m | metres per world unit |
| `gainAmt` | 0 .. 100 % | 100 | distance attenuation |
| `panAmt` | 0 .. 100 % | 100 | pan from the azimuth of the source |
| `pitchAmt` | 0 .. 100 % | 100 | pitch shift from motion |
| `airDampAmt` | 0 .. 100 % | 50 | distance low-pass |
| `reverbAmt`, `reverbTime`, `reverbBright` | 0..100 %, 0.1 .. 5 s, 0..100 % | 30 %, 0.8 s, 50 % | room send, decay, high-frequency decay |
| `outGain` | -24 .. +12 dB | 0 | |

## Behaviour

- Position along the path: `u(tau)` with `tau` = time / pass length, piecewise linear so that the point closest to the
  listener (searched numerically on the path) is reached at `tau = centerTime`.
- Before the first pass the source is parked at the start of the path (the end for Reverse); after a pass it stays at
  the final position. A new trigger restarts the pass.
- Motion pitch shift: the signal goes through a delay line whose delay is `pitchAmt * distance_m / 343` s, so the pitch ratio is
  `1 - d(delay)/dt` (up when approaching, down when receding). The delay change per sample is limited to 0.9 samples
  (pitch ratio 0.1 .. 1.9) so that jumps (retrigger) never produce unbounded artefacts.
- Gain: `min(1, 0.25 / r) ^ gainAmt` with `r` in world units. Pan: balance law driven by `x / r` times `panAmt`
  (unity gain at the centre). Gain and pan are smoothed (5 ms).
- Air: two one-pole low-passes at `18 kHz * exp(-airDampAmt * distance_m / 60)` (min 600 Hz).
- Room: 8-line FDN (shared `Fdn`), send `reverbAmt * 2r / (r + 0.5)`, so the room stays while the direct sound fades.
- Trigger modes: Host play starts a pass when the transport starts; Input level starts a pass when the input peak
  exceeds `trigThreshold` while idle and re-arms once it drops below half that level.
- Output has a final safety clip; non-finite input samples are replaced by zero.

## Interpretations and deviations

- `trigThreshold` is an added parameter (the spec's energy trigger needs a level).
- The `manualPad` button is a switch: any change fires (the audio thread must not write parameters back).
- `scale` has an upper bound of 300 m so that the longest delay (2.6 s) is bounded.
