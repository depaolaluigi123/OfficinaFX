**English** | [Italiano](SPEC-it.md)

# Officina Drive (`Odrv`)

Multiband saturation: one or four bands, six shapers, even/odd harmonic balance, tilt, dry/wet mix and auto gain. Only the added distortion is summed to the dry signal, so drive 0 is an exact null.

## Parameters

Ids in `src/DriveIds.h`. Defaults in brackets.

- `bands`: 1 band / 4 bands [1 band]. `shape`: Tube / Tape / Transistor / Fuzz / Fold / Rectify [Tube].
- `harmonics` -100..+100 % [0]: negative favours odd, positive favours even harmonics. `tone` -100..+100 % [0]: spectral tilt of the distortion.
- `mix` 0..100 % [100]; `outGain` -24..+12 dB [0]; `autoGain` [on].
- `crossover1` 40..400 Hz [120]; `crossover2` 200..3000 Hz [800]; `crossover3` 1500..12000 Hz [5000] (4-band mode only).
- Per band k = 1..4: `driveK` 0..100 % [30]; `postK` -12..+12 dB [0].
- Plus `mono` and the host `bypass`. Band meters show the peak (dBFS) of the distortion added in each band.

## DSP

The input is oversampled 4x. In 4-band mode it is split by a Linkwitz-Riley 24 dB/oct crossover running at the oversampled rate. Each band goes through the selected shaper; only the difference between the shaped and the original band, times the band post gain, is added to the dry signal. Drive 0 with post 0 dB therefore gives output = input delayed by the latency, and a band drive changes only that band. Harmonics and tone shape the added component, mix blends it, auto gain compensates the level change.

## Latency

Oversampler latency, reported to the host and independent of the controls (the dry path is delayed to match).

## Tests

Run at 44.1 and 96 kHz (`tests/drive_tests.cpp`). Drive 0 null (max difference < 1e-5); every shape gives THD above 1 %; band drive affects only its band (other bands unchanged within 0.1 dB, driven band THD above 1 %); post gain +6 dB reads 6 dB within 0.8 dB at 20 Hz and 0 dB within 0.3 dB at 2 kHz; auto gain keeps the level within 1 dB, off differs by more than 1 dB; even/odd ratio at +80 more than 5x the one at -80, and the one at -80 below 0.05; mix 0 null (< 1e-5); tone tilt above 8 dB between 100 Hz and 8 kHz. Fuzz, state round trip, mono switch, bypass, latency, translations, parameter text, presets, editor render.

## Known limits

- Maximum four bands; each crossover has its own range, so the bands keep their order.
- Bands are processed at 4x, so the CPU cost is highest in 4-band mode.
- Fold and Rectify create strong non-harmonic-looking content; aliasing is limited only by the 4x oversampling.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
