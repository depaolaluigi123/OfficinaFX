**English** | [Italiano](SPEC-it.md)

# Officina VCA Compressor (`Ovca`)

Feed-forward / feedback VCA-style compressor with three voicings (Stepped, Peak, RMS).

## Parameters

- `model` (Stepped | Peak | RMS): Stepped snaps ratio to 1.5/2/4/10/20, attack to 0.1/0.3/1/3/10/30 ms and release to 100/300/600/1200 ms and uses a peak detector; Peak limits the ratio to 1.5...10 with a peak detector; RMS uses a 10 ms RMS-like detector, any ratio 1...20 (20 = infinity) and a rate-dependent attack (the further above the threshold, the faster).
- `threshold` -40...+20 dB, `ratio`, `attack` 0.1...100 ms, `release` 10...3000 ms, `autoRelease` (program-dependent release: fast after short bursts, slow after sustained reduction), `knee` (Hard 0 dB | Medium 6 dB | Soft 14 dB).
- `detectorTopology` (Feed-forward | Feedback: the detector listens to the signal after the gain stage, so the same settings give less reduction), `scHpf` (Off, 60, 90, 150 Hz), `thrust` (sidechain tilt: low frequencies trigger less), `linkMode` (Stereo | Dual | M/S).
- `makeup` -10...+30 dB, `autoMakeup` (half of the static gain the settings would remove at 0 dBFS), `mix` 0...100 %, `analog` 0...100 % (subtle 2nd harmonic plus hiss at up to -100 dBFS; nothing at 0), `outGain` -24...+24 dB.

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Log-domain gain computer, attack/release applied to the gain reduction in dB. Zero latency. Detector filters, gain smoothing and noise generator all run per sample in double precision.
- Deviation: the per-model defaults of the specification (Stepped = feedback, soft knee, auto release...) are not applied automatically when the model changes; they are provided by the factory presets (Bus Glue, Drum Punch, Classic Clean...). The ratio/attack/release steps of the Stepped model are applied inside the engine, the knobs stay continuous.
- The `analog` stage is a mild even-harmonic shaper (no oversampling needed at that level); the output is hard-bounded to +24 dBFS as a last-resort safety.

## GUI

Original needle-style gain-reduction meter (semicircular scale with a damped needle and peak marker), input/output level meters, dynamics, detector and colour sections.

## Tests

Static 4:1 ratio (RMS, hard knee, +-0.5 dB); peak models; feedback produces less reduction than feed-forward; auto release recovers faster after short bursts; mix 0 = dry; Stepped snapping; Dual leaves the quiet channel alone; SC tilt; analog noise only when raised; auto makeup; plus fuzz, state, mono, bypass, latency, translations, parameter text, presets and editor checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.
