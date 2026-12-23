**English** | [Italiano](SPEC-it.md)

# Officina Bass Harmonics (`Obas`)

Bass enhancer: psychoacoustic harmonics and subharmonic synthesis, so low notes stay audible on small speakers. VST3 category Fx|Other, stereo, no latency, no oversampling needed (all processing is band-limited below about 1.5 kHz).

**Signal flow** (per channel). The band below `frequency` (20-250 Hz) is split with a Linkwitz-Riley 4th-order crossover: `direct` is the high output, `origBass` scales the low output, and an allpass residual (input - low - high) is added at min(direct, origBass) so that unity gains give an exact null. An optional 2nd-order high-pass (`highpass`: Off, 20...60 Hz) cleans the band that feeds the generators and the `origBass` path.
Output = `direct` x high + `origBass` x low + `harmonics` x H + `subAmount` x S, then `outGain`. With all generator amounts at 0, `origBass` 0 dB and `direct` 0 dB the plugin is an exact null.

- **Harmonics**: the band is normalised by a tracked envelope (`response`: Tight 15 ms, Loose 60 ms), then Chebyshev polynomials T2...T5 produce the 2nd-5th harmonics at a level that does not depend on the input level. `harmonicsDecay` sets the ratio r between successive harmonics (r = 0.95 - 0.9 x decay; weights 1, r, r^2, r^3, normalised). The result is DC-blocked and low-passed at 6 x `frequency`.
- **Subharmonic**: an octave divider (flip-flop toggled at the falling zero crossings of the band low-passed at 2 x `subRange`, with hysteresis) gives a square wave at half the frequency; it is smoothed by a 4th-order low-pass at `subRange` (25-80 Hz), scaled by the envelope, and delayed by `subAlign` (0-10 ms).
- `origBass` (-inf...0 dB) and `direct` (-inf...+6 dB) scale the original band and the rest. `monitor` (Off / Harmonics only / Sub only) solos a generator. `mode` chooses Harmonics, Subharmonic or Both.

Parameter ids are in `src/BassHarmonicsIds.h`; all plugins also have `mono` and the host `bypass`. Tests (`tests/`) run at 44.1 and 96 kHz: shared checks plus null with zero amounts, 120/180 Hz energy of a 60 Hz sine (>= -30 dB), 40 Hz of an 80 Hz sine (>= -20 dB), original bass removal, monitor routing. GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
