**English** | [Italiano](SPEC-it.md)

# Officina Proportional EQ (`Oprq`, Fx|EQ)

Stepped console-style EQ whose Q follows the amount of boost or cut ("proportional Q"): small moves are broad
and gentle, large moves become narrow and focused. Three layouts share one set of controls.

## Layouts (`layout`)
| Layout | Bands (low to high) | Frequency steps |
|---|---|---|
| 3-Band | low (shelf or peak), mid peak, high (shelf or peak) | low 50, 100, 200, 300, 400 Hz; mid 0.4, 0.8, 1.5, 3, 5, 8, 12 kHz; high 7, 10, 12.5, 15, 20 kHz |
| 4-Band | low (shelf/peak), low-mid, high-mid, high (shelf/peak) | low 30, 40, 50, 100, 200, 300, 400 Hz; low-mid 75, 150, 180, 240, 500, 700, 1000 Hz; high-mid 0.8, 1.5, 3, 5, 8, 10, 12.5 kHz; high 5, 7, 10, 12.5, 15, 20 kHz |
| 10-Band | octave graphic: 31, 63, 125, 250, 500 Hz, 1, 2, 4, 8, 16 kHz | fixed |

Frequencies are list indices (host parameters `lf3Freq`, `mf3Freq`, ... step 1, shown as the frequency).
Gains are +-12 dB; with `stepped` on they snap to 2 dB, otherwise they are continuous.

## Proportional Q
Q = 0.5 up to +-2 dB, rising linearly with |gain| to 2.5 at +-12 dB (bells). Shelves use a gentler version
(0.5 to 1.0) and the graphic bands use 0.9 to 2.5 so that neighbouring octave bands do not smear.

## Other controls
`bandLimit` (3-band and 4-band: 50 Hz high-pass and 15 kHz low-pass, 12 dB/oct), `polarity`, `analog`
(0-100 %, subtle level-dependent saturation placed after the EQ), `outGain` (+-18 dB), `inOn` (EQ in/out, cross-faded),
plus the suite-wide `mono` and host `bypass`.

## DSP notes
* Every band is a biquad designed from its analog prototype. Below about 1/16 of the sample rate the pre-warped
  bilinear transform is used; above that the biquad (poles and numerator) is fitted to the prototype's log
  magnitude over 20 Hz to 0.45 fs, so bells and shelves do not cramp near Nyquist (within 0.5 dB up to 0.9 x Nyquist
  at 44.1 and 96 kHz; tested).
* Parameter changes glide (about 12 ms) so stepped controls do not click. Bands with no gain cost nothing.
* `analog` uses a first-order anti-derivative anti-aliased soft saturator (zero latency) instead of oversampling.
* Double-precision state, denormal protection, bounded output, zero latency.

## Factory presets
Default, Air Lift, Warm Low End, Vocal Presence, Drum Punch, Smile Curve, Mid Focus.
