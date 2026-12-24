**English** | [Italiano](SPEC-it.md)

# Officina EQ Match (`Oeqm`)

Moves the tonal balance of a track towards a reference. The plugin measures the average spectrum of the track (source) and of a reference (played live, from a sidechain, or read from an audio file), builds the EQ curve that turns one into the other, and applies it with a linear-phase or a minimum-phase filter. It is meant to be set once and left alone, not for fast automation.

## Parameters

Ids in `src/EQMatchIds.h`. Defaults in brackets.

- `learnSource`, `learnReference` on/off [off]. Only one can be on: switching one on switches the other off. Both are forced off when a state is loaded or a preset is recalled (presets never touch them).
- `amount` 0..150 % [100].
- `smoothing` 0..100 % [40]: Gaussian smoothing of the curve over frequency, sigma from 1/6 octave (0 %) to 2 octaves (100 %), logarithmic: `sigma = 1/6 * 12^(smoothing/100)` octaves.
- `lowFreq` 20..1000 Hz [40], `highFreq` 1..20 kHz [16 kHz] (logarithmic): the active zone of the correction.
- `maxGain` 3..24 dB [12].
- `phase` Linear / Minimum [Linear].
- `levelMatch` on/off [on]: removes the average level difference over the active zone, so that only the tone changes.
- `outGain` -24..+24 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input and output peak, L/R.
- Not parameters, but saved in the plugin state: the two curves (120 values each, in 0.01 dB steps), the time learned for each, and the name of the reference file (see below).

Buses: stereo in, stereo out, optional stereo sidechain (disabled by default).

## Learning

Both curves are the same kind of measurement: the average power spectrum in 120 logarithmic bands from 20 Hz to 20 kHz (equal ratio of 1.059 between bands).

- STFT frames of 4096 samples up to 50 kHz (8192 up to 100 kHz, 16384 above), Hann window, hop = half a frame, the two channels analysed together (power averaged over L and R; with `mono` on, the average of L and R).
- Frames whose RMS is below -60 dBFS are ignored, so silence and fade-outs do not disturb the measurement. The time learned counts only the frames that were used.
- The power of each band is the mean of the FFT bins inside it; where a band is narrower than one bin (below about 200 Hz at 44.1 kHz) the power is interpolated between the two nearest bins. Powers are accumulated and the result is their cumulative mean in dB. Bands above 97 % of the Nyquist frequency of a low-rate file keep the value of the last band that exists.
- The sums do not depend on the frame size, so learning can continue after a change of sample rate, and a curve learned at one rate works at any other.
- `learnSource` measures the input before the EQ. `learnReference` measures the sidechain when the sidechain bus is active (in LV2: once it has carried a signal, since LV2 cannot tell an unconnected sidechain from silence), otherwise the input. Switching a learn switch off and on again continues the same measurement (cumulative mean); Clear, Swap, loading a file or loading a state starts a new one.
- While learning, the curve is published about every 100 ms, so the EQ line follows the measurement.
- **Load reference file...**: a chooser (WAV, AIFF, FLAC; Ogg when the build supports it) and a background thread with `juce::AudioFormatManager`. Any sample rate; the first 10 minutes are analysed with the same analysis and replace the reference. The name of the file is shown and saved in the state until the reference is replaced. Errors (unreadable file, too quiet or too short) are shown in the editor.
- Buttons: Clear source, Clear reference, Swap.

The curves are stored in `std::atomic<float>` arrays read through a sequence counter. The audio thread never takes a lock: it writes its own measurement, and skips a publication (retrying at the next block) if another thread is writing at that moment.

## The matching curve

Per band, in this order:

1. `D = reference - source` in dB. Without both curves the curve is 0 everywhere.
2. Outside `lowFreq .. highFreq` the difference is held at the value of the zone edge (so far-away bands do not pull in the edges).
3. With `levelMatch`, the mean of `D` over the active zone is subtracted.
4. Gaussian smoothing in octaves (weights renormalised at the two ends).
5. Fade to 0 outside the zone: raised cosine over 1/3 octave below `lowFreq` and above `highFreq`.
6. Multiplied by `amount / 100`.
7. Soft limit to +-`maxGain`: linear up to 60 % of `maxGain`, then `knee + (max - knee) * tanh ((|x| - knee) / (max - knee))`. A plain tanh would already shrink +6 dB to 5.5 dB at the default 12 dB, which would spoil the matching.

## Filter

Both filters have the same number of taps: 4095 up to 50 kHz, 16383 above (the resolution in Hz stays about the same). Both are always fed with the input; the output is a 20 ms cross-fade between them, so switching `phase` never clicks.

- **Linear**: `LinearPhaseEq` (symmetric FIR designed by frequency sampling, Blackman-Harris window, partitioned convolution). Latency: partition + (taps - 1) / 2 = 3071 samples (69.6 ms at 44.1 kHz) up to 50 kHz, 10239 samples (106.7 ms at 96 kHz) above.
- **Minimum**: the same magnitude, turned into a minimum-phase kernel with the real cepstrum (FFT of at least 4 times the taps, folded cepstrum, exponential, the last 10 % of the taps faded out), run with `PartitionedConvolver`. Latency = its partition only: 512 samples (11.6 ms at 44.1 kHz) up to 50 kHz, 1024 samples (10.7 ms at 96 kHz) above.
- The reported latency follows `phase` (at once on the message thread, asynchronously when the host automates it).
- Kernels are designed by a worker thread (never on the audio thread) whenever the curves or the settings change, and handed to the audio thread through the cross-faded kernel swap of the convolvers (a kernel not yet taken over makes the next design wait for the next 12 ms tick).
- Without both curves, or when the curve is flat (amount 0), the kernel is a unit impulse and the plugin is an exact delay of the reported latency.
- `mono`: L and R both receive the average, one channel is copied to the other, so the outputs are identical.
- Output: `outGain` (20 ms smoothing), clamp +-32, non-finite values cleaned and the state reset.

## GUI

Base size 840 x 470, accent green `#8FBF7A`. Graph with the source (copper), the reference (blue) and the applied EQ curve (green), legend, -24..+24 dB scale; source and reference are drawn without their common mean level, so only their shape and relative level show. IN / OUT meters. Panel Learn: two buttons that show the time learned (a bar fills in 30 s) and blink while learning, Clear buttons, Swap, Load reference file, the file name or the error, and a one-line hint. Panel Matching curve: Amount, Smoothing, Max gain, Level match, Phase. Panel Range and level: Low freq, High freq, Output.

Presets: Default, Half Way, Gentle Broad, Detailed, Low Latency.

## Tests

Run at 44.1 and 96 kHz (`tests/eqmatch_tests.cpp`), values are printed. Generic: fuzz (with and without sidechain), mono, bypass (both phases), translations, parameter text, presets, editor (also with curves, English and Italian), state round trip (with the two learn switches kept off, see below). Specific: white noise as source and the same noise through a +6 dB high shelf at 5 kHz and a -5 dB bell at 400 Hz as reference: reconstructed curve within 1 dB from 60 Hz to 14 kHz (measured 0.07 dB over 20 s); processed source against the reference within 1 dB in both phase modes (about 0.3 dB); learned at one rate and run at another (0.3 to 0.4 dB); level match ignores a +12 dB offset (curves identical, output level equal); amount 0, no curves and only one curve are an exact delay (null below -100 dB, measured exact); state round trip of the curves (0.005 dB, the quantisation of the format); file loading from a WAV written by the test, at another rate, mono at 22.05 kHz, unreadable and silent files; sidechain as reference; learning independent of block size; latency of both modes against an impulse and against a tone; minimum phase latency smaller than linear; clean phase switch; limits (`maxGain`, zone, smoothing); results independent of block size.

## Known limits

- The frequency resolution of the correction is limited by the kernel: about 40 Hz (44.1 kHz) or 25 Hz (96 kHz) at the low end, so very narrow features below 100 Hz are smoothed. Linear phase costs 70-107 ms of latency; Minimum has 11 ms but changes the phase.
- The curves are measured on whole programme material: a short or very different passage gives a different curve. The correction is static: it is not a dynamic EQ.
- The generic state check of the test harness randomises every parameter and compares the live values with the restored ones; since a restored session never resumes learning (both switches are forced off), `state_round_trip` is a copy of that check that leaves the two learn switches out.
- The gate at -60 dBFS RMS is fixed. With `mono` on the sidechain is also summed to mono.
- Changing the curves or settings while the audio runs updates the filter within about 25-60 ms; during a big change the sound moves between two kernels with a cross-fade of one partition.
- `LinearPhaseEq.h` (shared library) produces a `-Wswitch-enum` warning on GCC; the include is wrapped in a diagnostic pragma in `EQMatchEngine.h`.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
