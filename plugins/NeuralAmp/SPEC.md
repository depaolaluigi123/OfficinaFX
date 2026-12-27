**English** | [Italiano](SPEC-it.md)

# Officina Neural Amp (`Onam`)

**For electric guitar and bass.** Player for neural amplifier and pedal models (`.nam` files, Neural Amp Modeler format) with a cabinet impulse response,
noise gate, compressor, tone control and reverb. VST3 (Fx, Distortion) and LV2. Stereo; with Mono on, the sum of the
inputs is processed once. No model and no impulse response is included.

## Signal flow

input -> compressor -> gain -> neural model -> gate gain (keyed by the raw input) -> EQ -> impulse response -> reverb ->
level.

## Parameters

Knobs go from 0 to 10. Gain, Level, Comp Level, Bass, Mid and Treble are -20..+20 dB with 0 dB at 5.

| Id | Name | Range | Default |
|---|---|---|---|
| gateOn, gateThreshold | Gate | off/on, -80..-20 dB | off, -50 dB |
| compOn, compThreshold, compLevel | Compressor | off/on, -40..0 dB, -20..+20 dB | off, -20 dB, 0 dB |
| gain | Gain (before the model) | 0..10 | 5 |
| eqOn, bass, mid, treble | EQ | off/on, -20..+20 dB | on, 0 dB |
| level | Level | -20..+20 dB | 0 dB |
| reverb, reverbType | Reverb | 0..10; Spring, Room, Plate, Hall | 0, Spring |
| mono, bypass | suite parameters | off/on | off |

With the default values and no file loaded the output is the input, bit for bit. Output peaks above +24 dBFS, which only several boosts together can reach, are bent so that they never pass +30 dBFS.

## Details

- **Compressor:** 4:1, 6 dB knee, 5 ms attack, 120 ms release, peak detector shared by the channels, no automatic make-up.
- **Gate:** 6 dB hysteresis, 1 ms opening, 50 ms hold, 120 ms closing. Its gain is delayed by the model's latency.
- **EQ:** low shelf 130 Hz, peak 650 Hz (Q 0.6), high shelf 2.8 kHz; exactly bypassed with all knobs at 5.
- **Reverb:** 0 is exactly dry; at 10 the reverberated signal is about 3 dB below the dry one.

## Files

- The model and the impulse response are saved with the session as file paths; presets never change them. A missing or
  unusable file stays listed, with a message, and can be replaced or removed with the "x"; the signal passes unchanged.
- **Models:** mono models. A file that states its loudness is matched to -18 dB. A 5 Hz high-pass removes the constant offset many models add. If the host rate differs from the
  model's rate (48 kHz if the file does not say), the audio is resampled and the latency is reported to the host.
- **Impulse responses:** wav, aiff, flac or ogg; channels are averaged; only the first second is used; the energy is
  normalised. No added latency.
- Files are loaded in the background and swapped in with a short fade; before playback or an offline render starts they
  are loaded completely.

## Presets

Default, Clean Compressed, Tight High Gain, Spring Ambience.
