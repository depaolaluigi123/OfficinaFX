**English** | [Italiano](SPEC-it.md)

# Officina Sound Generator (`Ogen`)

Test signal generator for checking levels, speakers, rooms and chains: tones, three noises, a sweep, impulses and a two-tone signal. Safety first: the generator always starts off, also when a session saved with it on is loaded, and presets never switch it on. A "Lower the volume first" warning sits next to the power button.

## Parameters

Ids in `src/SoundGeneratorIds.h`. Defaults in brackets.

- `on` [off]. Never restored as on (see Safety). Not changed by presets.
- `signal`: Sine / Square / Triangle / Saw / White Noise / Pink Noise / Brown Noise / Sweep / Impulses / Two Tones [Sine].
- `frequency` 10..20000 Hz, logarithmic [1000]; `frequency2` 10..20000 Hz [7000] (Two Tones, second tone).
- `level` -60..0 dBFS [-20].
- `channels`: Both / Left / Right / Opposite [Both]. Opposite: the right channel is the left one inverted (shown as "Fase opposta" in Italian).
- `sweepStart` [20 Hz], `sweepEnd` [20 kHz] (10..20000 Hz), `sweepTime` 0.5..60 s [10], `sweepLoop` [off].
- `impulseRate` 0.5..20 Hz [2].
- `addInput` [off]: off = the generator replaces the input while on; on = it is added to the input.
- Plus `mono` and the host `bypass`. Meters (not parameters): input L/R, output L/R.
- The GUI shows only the controls of the chosen signal: frequency (single tones), frequency 1 and 2 (Two Tones), start / end / time / loop (Sweep), rate (Impulses), nothing for the noises.

## Behaviour

- `on` off: the input passes bit-exact (only NaN/Inf become 0 and values beyond +-32 are clamped). With `mono` on the input is averaged and copied, as in every plugin of the suite.
- `on` turned on: the generator starts from the beginning (phase 0, sweep start, first impulse) and fades in over 20 ms while the input fades out over 20 ms (or stays, with `addInput`). Turning off reverses it. A change of `signal` while running fades the old signal out in 10 ms, switches and fades the new one in (10 ms). Level, frequency, channels and `addInput` change with 20 ms ramps. Turning `on` off and on again within the fade restarts the signal cleanly.
- `mono` on: the generator is sent to both outputs whatever `channels` says (the right channel cannot be different in a mono result).
- Sweep, `sweepLoop` off: one pass, then silence; `on` stays on. Switch off and on again to repeat (or choose Sweep again). On: it restarts at once at the end.
- Bypass is the suite bypass: the dry input, no latency.

## Safety

`setStateInformation` clears `on` inside the loaded data before anything is applied, so not even one block can run with the generator on, then forces the parameter to 0. Factory and user presets exclude `on`. The value `on` = 1 is still written when a state is saved (the host sees the true state), it is just never restored. Output clamp +-32.

## DSP

Latency 0. State in double.

- **Level.** Sine, Square, Triangle, Saw: the peak of the ideal wave is `level`. Noises: the RMS is that of a sine of that level (`level - 3.01 dB`), samples limited to +-1 (0 dBFS), so a white noise at 0 dBFS is clipped on about 14 % of the samples. Two Tones: 0.8 of the peak at f1 plus 0.2 at f2 (4:1, 12.04 dB), the sum never exceeds the peak. Impulses: single samples (positive) of `level`, at `impulseRate`, the first one at the start.
- **Sine / Two Tones.** Double phase accumulators (cycles), `std::sin`. Frequencies are smoothed geometrically over 20 ms; in steady state the frequency is exact.
- **Square, Triangle, Saw.** Band-limited wavetables built in `prepare`, one per third of an octave from 10 Hz (34 tables). A table serves fundamentals up to its top frequency and holds the harmonics of the ideal wave below `min (20 kHz, 0.49 fs)` at that top frequency; the size is the next power of two of 8 times the harmonics (at least 2048), up to 16384 points. Built with an inverse FFT, amplitudes are those of the ideal waves (saw `2/(pi h)`, square `4/(pi h)` odd h, triangle `8/(pi^2 h^2)` odd h), the same for every table. 4-point Hermite interpolation. When a gliding frequency crosses a table boundary the two tables are cross-faded over 5 ms (going up switches at the boundary, going down 0.15 table steps below it). Gibbs overshoot of the truncated series is kept: the saw peaks about +0.7 dB and the square about +1.4 dB above `level` at low frequencies, the triangle does not overshoot. At high frequencies a wave has fewer harmonics, so its peak and RMS are lower than the ideal (at 7 kHz the triangle is a pure sine of 8/pi^2 of the amplitude).
- **White.** Gaussian (Box-Muller on a PCG32 generator). **Pink.** White through a sum of 22-26 one-pole low-pass filters, two per octave from 10 Hz up to 0.4 fs; the gains are fitted at prepare time for the actual sample rate (iterated least squares on the response phase) so that the magnitude follows `1/sqrt (f)` within 0.07 dB from 30 Hz to 15 kHz, and normalised analytically to unit variance. **Brown.** White through a one-pole low-pass at 6 Hz (-6.02 dB/octave above it, within 0.2 dB/octave from 20 Hz), unit variance. The three generators are independent (own seeds, fixed by default, `setNoiseSeed` changes them); the same noise goes to both channels.
- **Sweep.** Exponential, `f (p) = start * (end/start)^p`; the phase is the exact integral per sample, so it equals `start T / ln (end/start) (k^(t/T) - 1)` to double precision. 10 ms raised-cosine fades at start and end. Start above end gives a downward sweep. At mid time it passes `sqrt (start end)` (632 Hz for 20 Hz..20 kHz). A change of the sweep parameters while running keeps the phase continuous.
- **Channels.** Gains left/right: Both 1/1, Left 1/0, Right 0/1, Opposite 1/-1 (exactly L + R = 0), 20 ms ramps.
- **Robustness.** Non-finite input becomes 0; a non-finite generator state resets the generator and gives silence for that sample.

## Latency

0 samples.

## GUI

Base size 620 x 360, accent amber. Left panel GENERATOR: big round power button (dark when off, red with a glow when running) and the warning. Centre panel SIGNAL: ten buttons with a drawn picture of each waveform and the controls of the chosen signal. Right panel OUTPUT: level knob, channels choice, IN and OUT meters, "Add input" switch. English and Italian texts.

## Tests

Run at 44.1 and 96 kHz (`tests/soundgenerator_tests.cpp`), values are printed: starts off and passes bit-exact (also after on/off); a state saved with `on` = 1 loads with `on` = 0 (also while running) and gives silence; presets never switch on and do not touch `on`; sine RMS within 0.05 dB at -60, -20 and 0 dB and four frequencies, peak at 997 Hz, frequency within 0.01 % for all tones, sine against the ideal sine (error 4e-9); square/triangle/saw RMS and peak at 100 Hz; non-harmonic content (aliasing) of saw, square and triangle at 997, 3007, 7001, 60 and 15000 Hz below -80 dB (measured -90 dB and lower); wavetable sizes, band limits, content and peaks; Two Tones levels and 4:1; impulses are single samples of the level at the right rate; white, pink and brown RMS within 0.3 dB over 10 s; 100 s Welch spectra: white flat, pink -3 dB/octave, brown -6 dB/octave within 0.3 dB, each octave band within 0.3 dB of the line; pink filter response within 0.3 dB and unit variance; sweep against the exact phase (4e-9), mid-time frequency, silence after one pass, retrigger, loop, fades; Left/Right/Opposite (L + R == 0 exactly); input replaced / added; no clicks on on/off, signal, channels, frequency and level changes (with and without input); block size independence (bit-exact) for all ten signals; NaN/Inf input; fuzz, mono (also with the generator running), bypass, latency, translations, parameter text, presets, editor render (and the editor with other signals chosen).

## Known limits

- The brown noise RMS over 10 s varies by about +-0.5 dB between realisations (the power sits at a few Hz, where a 10 s window holds few independent values); the test uses fixed seeds and passes (0.03 and 0.29 dB off at 44.1 and 96 kHz), but 0.3 dB is not guaranteed for other seeds.
- Square and saw exceed `level` by their Gibbs overshoot; at the highest levels they can pass 0 dBFS by up to 1.4 dB.
- Above about 2 kHz the band-limited waves have few harmonics and their level is below the ideal.
- Noise samples are clipped at 0 dBFS, which lowers the RMS of loud white noise (`level` above about -8 dB).
- With `mono` on, the `channels` choice has no effect.
- Pink below 20 Hz and brown below about 6 Hz are flat, not extended; 10 Hz is the lowest corner.
