**English** | [Italiano](SPEC-it.md)

# Officina Mid Side Balance (`Ocen`, Fx|Spatial)

Mid/side processor with a frequency split and transient routing. Stereo in/out, suite-wide `mono` and `bypass`.
No latency. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `center` | -inf (<= -99.9 dB) .. +12 dB | 0 | mid gain (M = (L+R)/2) |
| `sides` | -inf .. +12 dB | 0 | side gain (S = (L-R)/2) |
| `low` | -100 .. +100 % | 0 | -100: lows only in the centre (side lows removed); +100: lows of the centre follow the side gain |
| `high` | -100 .. +100 % | 0 | same for the highs |
| `punch` | 0 .. 100 % | 0 | transients to the centre, sustain to the sides |
| `crossoverLow` / `crossoverHigh` | 40 .. 600 Hz / 1 .. 16 kHz | 150 / 5000 | 4th-order Linkwitz-Riley, 3 bands on mid and on side (high >= 1.5 x low) |
| `masterGain` | -24 .. +24 dB | 0 | |

## Behaviour

- Bands: gain of the low band is `gc(1-t)+gs*t` on the mid and `gs(1+t)` on the side for `t = low/100` (t > 0 for the mid,
  t < 0 for the side, otherwise the plain gain); the high band likewise. With `low` and `high` at 0 the band path is
  crossfaded out (10 ms), so default settings are an exact null and `center` -inf is exact silence for a mono signal.
- Punch: transient amount `t` = (fast - slow) / fast of a smoothed level (fast: 0.5 ms attack, slow: 25 ms attack, both
  10 ms release). Side gain is multiplied by `1 - punch * t`; mid gain by `1 - 0.5 * punch * (1 - t)`.
- Output is bounded to +/-30 dBFS. Editor: all controls and a correlation bar.

## Tests (44.1 and 96 kHz)

Default is a null (< -110 dB); `center` -inf removes a mono signal (>= 60 dB, in practice exact); `sides` -inf gives
L == R; `low` -100 removes 50 Hz side content (>= 35 dB, theory -38.2 dB) and leaves the centre; `low` +100 with `sides`
-inf removes 50 Hz mono (>= 35 dB); punch 100 gives -6.02 dB mid and 0 dB side on a steady tone (+/- 0.3 dB) and removes
>= 6 dB of side in the first 5 ms of a noise burst; master gain; shared checks.
