**English** | [Italiano](SPEC-it.md)

# Officina Hum Reducer (`Odhm`)

Mains hum and buzz removal. VST3 category Fx|Restoration, stereo, zero latency. GPLv3, original code from public techniques.

**Signal path.** `inGain`, optional `testTone` (a -30 dB sine at `frequency`, added before the filters so its removal shows the calibration), optional high-pass (`hpfOn`, `hpfFrequency` 20-120 Hz, 12/24/48 dB per octave as Butterworth sections), then the hum filter, then `outGain`. `listen` outputs what was removed (signal before the filters minus signal after them).

**Hum filter.** Harmonics 1 to `harmonics` (1-16) of `frequency` (40-70 Hz, 0.01 Hz steps); `includeEven` off keeps odd harmonics only. The depth of harmonics 1-8 is set individually (`notchGain1`-`8`, 0 to -60 dB, default -50 dB); harmonics 9-16 follow the depth of harmonic 8 plus `slope` dB per harmonic. All notches have the same bandwidth in hertz, `frequency / q` (default q 10: 5 Hz at 50 Hz), so a tone between two harmonics is left alone. `filterType` Notch comb: one biquad per harmonic with finite depth (numerator damping scaled by the depth, -3 dB width unchanged). `filterType` Adaptive: a least-mean-squares canceller with a cosine/sine reference per harmonic (step 2 pi bw / fs) subtracts the estimated sinusoids, scaled to the same depth.

**Auto frequency.** When `autoFrequency` is on, a background tracker scores candidates from 45 to 65 Hz (0.1 Hz grid, parabolic refinement) on harmonics 1-3 of a decimated 1 s window of the mono sum, a few candidate/harmonic pairs per decimated sample (bounded cost). The estimate is accepted only if its peak exceeds the mean score by a ratio that falls as `sensitivity` rises (4 to 24); the used frequency glides towards it with a 0.3 s time constant.

Parameter ids are in `src/HumReducerIds.h`; all plugins also have `mono` and host `bypass`.

**Tests** (`tests/`, 44.1 and 96 kHz): shared checks; 16 harmonics of 50 Hz (to 800 Hz, the parameter limit) and of 60 Hz (to 960 Hz) removed by at least 40 dB with the comb, 50 Hz also with the adaptive filter; a 440 Hz tone changes by at most 0.5 dB with both filters (theory: 0.3 dB); programme-like material with partials of 233 Hz keeps its level within 0.3 dB at defaults (theory: 0.1 dB); a 24 dB/oct high-pass at 100 Hz attenuates 30 Hz by at least 40 dB (theory 41.8 dB) and 1 kHz by less than 0.1 dB; listen plus output equals the input; auto tracking of a 52 Hz hum (4 harmonics) removes at least 20 dB; latency is zero.
