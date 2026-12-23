**English** | [Italiano](SPEC-it.md)

# Officina Pseudo Stereo (`Opst`, Fx|Spatial)

Mono-to-stereo synthesis that stays mono compatible: the input is summed to mono `x` and the output is
`L = x + S`, `R = x - S`, so `(L+R)/2 = x` (before rotation) whatever the synthesised side signal `S` is. Stereo in/out,
suite-wide `mono` and `bypass`. No latency. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `mode` | Comb, Band split, Comb + band split | Comb | how `S` is built |
| `spread` | 0 .. 100 % | 50 | gain of `S` |
| `density` | 2 .. 16 | 6 | number of comb fingers (Comb, and the comb layer of Comb + band split) |
| `centerFreq` | 100 .. 2000 Hz (log) | 500 | first comb peak (delay `D = 1/(2 f)`); split frequency in Band split / Comb + band split |
| `sweeps` | 0 .. 100 % | 0 | slow (0.25 Hz) modulation of the comb delay, up to +/-0.3 octave |
| `lfSpread` | 0 .. 100 % | 30 | keeps lows centred: removes a 300 Hz low-pass of `S` (2nd order) |
| `shape` | 0 .. 100 % | 50 | Band split: 0 = steep 4th-order Linkwitz-Riley split, 100 = gentle 2nd-order Butterworth |
| `delay` | 0 .. 30 ms | 8 | Comb + band split: the highs of `S` arrive this much later |
| `xFeed` | 0 .. 100 % | 0 | Comb + band split: amount of the comb layer added to the split |
| `width` | 0 .. 200 % | 100 | scales `S` (after spread) |
| `rotation` | -45 .. +45 deg | 0 | rotates the mid/side vector (breaks exact mono sum) |
| `invL`, `invR`, `swapLR` | bool | off | output stage |
| `inGain` | -24 .. +12 dB | 0 | |
| `tweak` | 0 .. 100 % | 50 | fine variation: scales the comb delay by up to +/-1/4 octave (50 = none) |

## Behaviour

- Comb: `S = norm * sum_{n<density} (-0.85)^n x(t - n D)` with linear-interpolated fractional delay; `norm` gives
  `S` the power of `x` for white input. Complementary peaks and notches in L and R.
- Band split: `S = LP(x) - HP(x)`: lows to one side, highs to the other. Comb + band split adds the `delay` to the highs.
- Editor: all controls and a correlation bar.

## Tests (44.1 and 96 kHz)

`(L+R)/2` equals the input within -80 dB in all three modes (spread 100, sweeps and cross-feed active);
L/R correlation of noise at spread 100 is below 0.9; spread 0 is dual mono; Band split sends 100 Hz mostly left and 5 kHz
mostly right (> 6 dB, theory 10.5 dB); low-frequency protection lowers 40 Hz side by more than 12 dB (theory 14.5 dB);
rotation, inversion; shared checks.
