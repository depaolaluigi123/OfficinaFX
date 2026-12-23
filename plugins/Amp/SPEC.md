**English** | [Italiano](SPEC-it.md)

# Officina Amp (`Oamp`)

Guitar and bass amplifier chain: noise gate, compressor, wah, pedal (boost, overdrive, fuzz), four amplifier channels (Clean, Crunch, Lead, Bass) with a passive tone stack, a push-pull power stage with supply sag, a cabinet and microphone model (built-in or a user impulse response), and a tuner. VST3 (Fx, Distortion), receives MIDI (wah by controller). Mono sum at the input, identical signal on both outputs.

## Signal flow

input gain -> mono sum -> gate -> compressor -> wah -> [oversampler: pedal -> head: coupling, bright, stage 1, stage 2, (Lead: stage 3), tone stack, master, power stage] -> power output (presence, transformer limits) -> cabinet -> output gain -> L/R.
With the tuner on, the raw mono input feeds the pitch detector and the output is muted.

## Parameters

| Id | Name | Range | Default |
|---|---|---|---|
| input | Input | -24..+24 dB | 0 |
| gateOn, gateThreshold | Gate | off/on, -80..-20 dB | off, -60 |
| compOn, compAmount | Compressor | off/on, 0..100 % | off, 40 |
| wahMode | Wah mode | Off, Pedal, Auto, MIDI | Off |
| wahPosition | Wah position | 0..100 % | 50 |
| wahSens | Wah sensitivity (Auto) | 0..100 % | 50 |
| pedal | Pedal | Off, Boost, Overdrive, Fuzz | Off |
| pedalDrive, pedalTone, pedalLevel | Pedal controls | 0..100 %, 0..100 %, -24..+24 dB | 40, 50, 0 |
| channel | Channel | Clean, Crunch, Lead, Bass | Crunch |
| gain, bass, mid, treble, presence, master | Head | 0..10 | 5 |
| sag | Supply sag | 0..100 % | 30 |
| bright | Bright | off/on | off |
| cabinet | Cabinet | Off, Open 1x12, Combo 2x10, Closed 4x12, Bass 4x10, File | Closed 4x12 |
| micPosition | Mic position (centre to edge) | 0..100 % | 35 |
| micDistance | Mic distance | 0..100 % | 15 |
| quality | Oversampling | 2x, 4x, 8x | 4x |
| tunerOn | Tuner (mutes the output) | off/on | off |
| output | Output | -24..+24 dB | 0 |

The gate and the compressor are off by default. `tunerOn` is not stored in presets. The impulse response path is stored in the plugin state (property `irPath`), not as a parameter.

## DSP

All state is double precision. Control rate work (smoothers, tone stack, filter coefficients) is done on a fixed 32-sample grid, so the output does not depend on the host block size (null test against 480-sample, mixed and 8192-sample blocks: below -240 dB). Gains and frequencies are smoothed over about 20 ms.

- Gate: peak opens, RMS closes with 6 dB hysteresis, hold 40 ms, attack 1 ms, release 120 ms.
- Compressor: feed-forward, soft knee in the log domain, attack 6 ms, release 140 ms; the one control moves threshold (-6 to -40 dB) and ratio (2:1 to 6:1) together, with make-up gain. A 20 dB input step gives 6.1 dB at 100 %.
- Wah: band-pass state variable filter, centre 350 Hz to 2.2 kHz (exponential in position), Q 3 to 6. Auto follows an envelope of the input; MIDI uses controller 11 (or 4), keeps the last value, and never writes the parameter.
- Pedals: Boost is a high-passed (85 Hz) gain up to +18 dB with soft saturation; Overdrive clips only the part above 720 Hz and mixes it back with the low part, tone is a low-pass 900 Hz to 8 kHz; Fuzz is a strongly asymmetric clipper with an envelope-dependent bias (starved response), a 1.1 kHz tilt for tone and a 28 Hz high-pass.
- Head: every nonlinearity is an asymmetric tanh tube stage with first-order antiderivative anti-aliasing, grid conduction bias (20 ms), and 2-pole low-pass filters between stages. Per-channel voicing (stage drives, coupling frequencies, master level, level trim) is in `AmpVoicing.h`.
- Tone stack: a passive network (two capacitor/resistor paths, treble potentiometer, bass and mid potentiometers) solved sample by sample with trapezoidal nodal analysis; the 3x3 matrix inverse is refreshed when a knob moves. Component values per channel are in `AmpVoicing.h`. Measured range of each control on Crunch: bass 19.4, mid 12.0, treble 20.8 dB.
- Power stage: push-pull tanh with crossover softness; the sag supply envelope (attack 8 ms, release 120 ms) lowers headroom and gain, presence is a post shelf that shrinks with load.
- Oversampling: JUCE polyphase IIR half-band cascades (2x, 4x, 8x), no dry path. Quality changes are applied through a fade.
- Cabinet: IIR biquads (high-pass, low resonance, body dips, presence peak, three cascaded low-passes for the steep roll-off at 4 to 5.5 kHz). The mic position morphs the presence peak and the low-pass cutoff; the distance adds a low shelf loss and one short floor reflection. File: a background thread decodes the file (any format JUCE reads), sums channels, resamples with a windowed sinc to the host rate, keeps the first 100 ms (no normalisation) and hands it to a `PartitionedConvolver` with 64-sample partitions; the IIR path is delayed by 64 samples so both have the same latency. A missing or unreadable file shows a message and plays Closed 4x12.
- Switching channel, pedal, cabinet or quality: 8 ms fade out, switch while silent, 8 ms warm up, 8 ms fade in. The first settings of a session apply at once.
- Tuner: `ofx::dsp::PitchDetector` on the raw mono input, results shown in the editor.
- Safety: non-finite input is cleaned, a non-finite internal value resets the processor, the output is clamped to +-32.

## Latency

Constant at every setting: 70 samples at 44.1 kHz (1.59 ms) and at 96 kHz (0.73 ms): 6 samples of oversampler (the largest of the three qualities, the others are padded), plus 64 samples of the cabinet. The impulse peak sits within 70 microseconds of this value (the band limits of the head shift it by up to 5 samples at 96 kHz).

## Measured values (test suite)

At 44.1 kHz, cabinet Off, -12 dBFS, 220 Hz, gain 5: THD Clean 1.60 %, Crunch 12.32 %, Lead 33.45 %, Bass 2.30 %. With Closed 4x12 inserted the figures are lower (Clean 0.94, Crunch 7.67, Lead 24.79, Bass 1.36 %), because the cabinet filters the harmonics. Lead at gain 2 / 5 / 8: 30.5 / 33.5 / 35.6 %.
Aliasing, Lead, gain 10, 1245 Hz: 4x -62.5 dBc (strongest line -73.2), 8x -87.6 dBc (-101.8) at 44.1 kHz; at 96 kHz -91.7 and -94.1.
Channels on a synthetic plucked guitar at default settings: output within 0.4 dB of the input and of each other. Idle noise: below -240 dBFS; gate reduces -70 dBFS hiss by 71.7 dB. Cabinets: 10 kHz versus 2 kHz between -45 and -58 dB, every pair differs by at least 3.6 dB. Wah peak follows the position within 2 %. Cost: 4.3 % of one core at 4x (44.1 kHz), 9.3 % at 96 kHz.

## Known limits

- The THD targets are met with the cabinet Off; the Lead target (above 30 %) is not met with the default cabinet in the signal path (24.8 %).
- Aliasing at 4x and 44.1 kHz has a small margin (-62.5 dBc against -60).
- The file impulse response is limited to the first 100 ms and is not normalised, so a loud file is loud.
- Only the first file path is stored; relative paths are not tried.
- MIDI controller values are applied once per block.
- Bypassed Amp passes audio delayed by the latency (the host bypass), not the mono sum.
