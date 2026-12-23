**English** | [Italiano](SPEC-it.md)

# Officina Feedback Suppressor (`Ofdb`)

Automatic acoustic feedback suppressor for live use. VST3 category Fx|Restoration, stereo, zero latency (the STFT only analyses; the audio passes through IIR filters). GPLv3, original code from public techniques.

**Detection.** A Hann STFT (2048 points, 4096 above 64 kHz, 75 % overlap) of the mono sum of the input. A bin is a candidate when it is a local maximum, above a -90 dBFS sine level, and its power exceeds the mean power of the bins 4-16 away on both sides by a threshold of `30 - 0.18 * sensitivity` dB (Setup mode: 4 dB lower). Live mode also requires that the peak is not decaying (at least half the power of 3 frames earlier). A peak must persist at the same bin (+-1) for 5 frames in Live mode, 3 in Setup mode (the "aggressive" mode). Live mode rejects peaks that belong to a harmonic series (another candidate at half the frequency, or at both 2x and 3x the frequency): these are musical, not feedback. The frequency is refined by a parabola on the log power of three bins.

**Notches.** Each detected peak gets a peaking IIR filter (`notchDepth` -3 to -40 dB, width `notchWidth` 1/80 to 1/5 octave) whose depth is ramped in at 400 dB/s. A peak that falls within the width of an existing notch only refreshes it. Up to `maxNotches` (4-24) are used; when full, Live mode replaces the unlocked notch seen longest ago, Setup mode ignores new peaks. Setup notches become fixed. Live notches that have not been seen for `release` (0.5-30 s) ramp out and are freed. `reset` clears all notches. The GUI lists active notches with frequency and depth; click locks (never released), right-click deletes. `gainOut` is applied after the filters; with `mono` the sum is filtered.

Parameter ids are in `src/FeedbackSuppressorIds.h`; all plugins also have `mono` and host `bypass`.

**Tests** (`tests/`, 44.1 and 96 kHz): shared checks; a 2.5 kHz sine growing from -60 to -15 dBFS over music-like noise is reduced by at least 20 dB within 300 ms of the end of the ramp (theory above 29 dB with depth -30 dB) and the notch lies within 5 Hz of 2.5 kHz; a sudden sine is notched in Setup mode; 10 s of broadband noise at the highest sensitivity creates no notch and the output is the input (zero latency, error below 1e-6); a sustained harmonic series of 233 Hz over noise creates no notch and passes unchanged; release in Live mode, lock, delete and reset; the notch limit is respected; latency is zero.
