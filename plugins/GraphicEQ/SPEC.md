**English** | [Italiano](SPEC-it.md)

# Officina Graphic EQ

Graphic equaliser with 4 to 31 bands and editable frequencies. VST3, plugin code `Ogeq`, category Fx | EQ. Stereo, with the suite-wide `mono` switch and host bypass. Zero latency.

## Parameters

- `bands`: number of bands in use: 4, 5, 6, 7, 8, 10, 12, 15, 20, 24, 30 (default) or 31.
- `band1` ... `band31`: gain of each band in dB (-48..+48, effectively limited by `range`). They drive Left (or Mid, or both channels when linked). Bands beyond `bands` are ignored.
- `bandR1` ... `bandR31`: the second set, driving Right (or Side).
- `freq1` ... `freq31`: frequency of each band, common to the two sets: Auto (the bottom of the range, default) or 19.5 Hz..20 kHz. Auto is the default frequency of that band for the current `bands`: ISO third octaves with 30 (25 Hz..20 kHz) and 31 (20 Hz..20 kHz) bands, octaves with 10, two thirds of an octave with 15, half octaves with 20; the other counts are evenly spaced (4 bands: 80, 400, 2000, 10000 Hz).
- `linkMode`: Linked (set 1 drives both channels, set 2 is ignored) | L/R | M/S.
- `range`: 12, 18, 24, 30, 36, 42 or 48 dB. Gains beyond the range are limited to it, and the GUI sliders follow it.
- `qMode`: Constant Q | Proportional Q. Constant uses `q` as is. Proportional multiplies it by a factor that grows with the gain (0.4 at 0 dB, 0.7 at 6 dB, 1.0 at 12 dB, capped at 1.5): bells are wide for small moves and narrow as the gain rises.
- `q`: 1..10 (default 3), referred to third-octave bands. With fewer bands it is multiplied by (3 x spacing in octaves)^-0.6, so that the bells widen with the distance between the bands and leave no holes.
- `scale`: -100..+100 %, multiplies all gains (negative values invert the curve).
- `outGain`: -18..+18 dB.
- `flatten`: momentary button that sets every band of both sets to 0 dB.
- `hpf`, `lpf`: 12 dB/oct Butterworth filters; the bottom of `hpf` (10 Hz) and the top of `lpf` (22 kHz) mean Off.

## Editor

The box under each fader shows the frequency: drag it, use the wheel or right click to type a value; double click goes back to the default. `Default freq.` does it for all the bands. Choosing the number of bands in the editor also restores the default frequencies and puts the new faders on the curve drawn by the old ones. Changing `bands` from the host (automation) only changes the layout, and custom frequencies stay.

## Compatibility

Sessions and presets saved before `bands` existed open with 30 bands at the ISO frequencies and sound the same. The gain range of the bands was +-18 dB and is now +-48 dB: host automation written earlier for the band gains is stored by the host as a fraction of the range and must be rewritten. The same is true for automation of `range`, which had two choices.

## Implementation notes

- Each active band is a peaking biquad (double precision, transposed direct form II). Bands at 0 dB are skipped and their state cleared, so a flat setting (all bands 0, scale or gains zero, filters off, output 0 dB) is a bit-exact null.
- Gains, Q, band frequencies and filter frequencies are smoothed once per 32-sample chunk.
- M/S: Mid = (L+R)/2 and Side = (L-R)/2 are filtered with the first and second set and recombined; the conversion is skipped while both sets are neutral.
- Mono switch: only the mono sum is filtered with the first set; both channels get identical output.
- The output is bounded by a soft limiter above +-16.

## Known limitation

Peaking filters use the shared analogue-matched biquad design (`ofx/dsp/EqKit.h`) instead of the plain bilinear transform, so bands near Nyquist are not squeezed: the 16 kHz / 20 kHz pair at 44.1 kHz meets the 2 dB ripple requirement like every other adjacent pair, which is verified for all pairs.

## Tests

Shared checks at 44.1 and 96 kHz, plus: flat setting is a bit-exact null in every link and Q mode, band response against the analytic curve, adjacent bands at +6 dB with Proportional Q have a combined ripple of at most 2 dB between centres (every adjacent pair of every band count, and a full row of 30 bands up to 8 kHz), Proportional Q narrows with gain while Constant Q does not, routing of the sets in Linked, L/R and M/S, every range, scale and output gain, few bands and custom frequencies against the analytic curve, change of the band count keeping the curve, sessions without `bands`, flatten, high-pass / low-pass corner frequencies, click-free changes, zero latency.
