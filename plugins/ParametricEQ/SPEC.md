**English** | [Italiano](SPEC-it.md)

# Officina Parametric EQ

Flagship parametric equaliser of the OfficinaFX suite. VST3, plugin code `Opeq`, category Fx | EQ. Stereo, with the suite-wide `mono` switch and host bypass.

## Features

- 24 bands. Types: Bell, Low shelf, High shelf, Low cut, High cut, Notch, Band-pass, Tilt shelf, All pass.
- Cut slopes 6, 12, 18, 24, 30, 36, 48, 72, 96 dB/oct (Butterworth cascades; the Q knob adds resonance on the most resonant section). Shelves: slope 6 dB/oct is first order, anything else is second order.
- Per-band placement: Stereo, Left, Right, Mid, Side.
- Dynamic bands (Bell, Low shelf, High shelf): threshold, range, attack, release.
- Three phase modes: Zero latency (bilinear designs), Natural (analogue-matched designs, still zero latency), Linear (symmetric FIR through partitioned convolution, quality Low/Medium/High/Max).
- Analyzer (Off, Pre, Post, Pre+Post; speed; range), A/B slots with copy, auto gain, gain scale (-200..+200 %), input/output gain, output pan, polarity invert L/R, character (Clean, Subtle, Warm).
- English / Italian interface, 8 factory presets.

## Parameters

Global: `phaseMode`, `linearQuality`, `inGain`, `outGain`, `autoGain`, `gainScale`, `analyzer`, `analyzerSpeed`, `analyzerRange`, `abState`, `character`, `outPan`, `phaseInvL`, `phaseInvR`, plus `mono` and `bypass`.

Per band k = 1..24: `on<k>`, `type<k>`, `freq<k>`, `gain<k>`, `q<k>`, `slope<k>`, `place<k>`, `dyn<k>`, `dynThr<k>`, `dynRange<k>`, `dynAttack<k>`, `dynRelease<k>`.

## Implementation notes

- Every band is derived from an analogue prototype. Zero latency uses the prewarped bilinear transform. Natural uses the shared analogue-matched biquad design (`ofx/dsp/EqKit.h`) for bells and second-order shelves; cuts use matched poles. Against the analogue curve the 18 kHz bell at 44.1 kHz stays within 0.5 dB up to 0.9 x Nyquist (tests).
- IIR engine: 32-sample chunks, double precision, transposed direct form II, 12 ms smoothing of frequency, Q and gain. Mid/Side bands run in the M/S domain, Left/Right bands in L/R.
- Linear mode: four partitioned convolvers (L, R, Mid, Side) with kernels designed on a worker thread from the matched magnitudes (Blackman-Harris window) and swapped lock-free with a cross-fade. Taps 2047 / 8191 / 16383 / 32767 (scaled with the sample rate); latency = partition size + (taps - 1) / 2, reported to the host. Dynamic bands are static in Linear mode (the GUI says so).
- Mode and quality changes use a 4 ms fade out / fade in.
- Mono switch: only the mono sum is processed; Left, Right and Side bands are skipped and the output is identical on both channels.
- Auto gain compensates the average response (64 log-spaced points, 20 Hz - 20 kHz, power average), limited to +-24 dB.
- Output is bounded by a soft limiter above +-16.

## Deviations from the design note

- Character uses an anti-derivative anti-aliased tanh saturator instead of 2x oversampling.
- The linear-phase "FFT size" of the note is realised as kernel length (taps) with a separate partition latency.

## Tests

Shared checks (fuzz, state round trip, mono, bypass, latency, translations, parameter text, presets, editor) at 44.1 and 96 kHz, plus: bell against the cookbook response (+-0.1 dB), matched design against the analogue prototype, linear-phase impulse symmetry and latency, flat linear = pure delay, all cut slopes one octave beyond cutoff (+-1.5 dB, both low and high cut, Zero latency and Natural), Side band leaves a mono input unchanged, auto gain keeps pink-noise RMS within 1 dB, dynamic band, A/B, gain scale, output stage, character.
