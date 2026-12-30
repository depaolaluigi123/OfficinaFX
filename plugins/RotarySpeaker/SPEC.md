**English** | [Italiano](SPEC-it.md)

# Officina Rotary Speaker (`Orot`)

The sound of a speaker with a rotating high-frequency horn and a rotating low-frequency drum, picked up by two microphones.
VST3 and LV2, Fx Modulation, mono/stereo.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Speed | Brake, Slow, Fast | Slow |
| Horn slow / fast | 0.2..2 / 3..10 Hz | 0.8 / 6.7 |
| Drum slow / fast | 0.2..2 / 3..10 Hz | 0.7 / 5.7 |
| Horn spin up / down | 0.05..5 s | 0.3 |
| Drum spin up / down | 0.05..8 s | 1.3 |
| Crossover | 300..2000 Hz | 800 |
| Drive | 0..100 % | 20 |
| Tone | -12..+12 dB high shelf at 2.5 kHz | 0 |
| Horn/drum balance | 0..100 % | 50 |
| Mic distance / angle / width | 0..100 % / 0..180 deg / 0..100 % | 30 / 90 / 100 |
| Cabinet (colour and early reflections) | 0..100 % | 0 |
| Horn and drum doppler, level depth | 0..200 % | 100 |
| Mix, Output | 0..100 %, -24..+12 dB | 100, 0 |
| MIDI switch | Off, Mod wheel (64 and above = fast), Sustain pedal (each press toggles) | Off |

Changing Speed cancels the MIDI choice. Factory presets: Default, Fast Organ, Gentle Guitar, Overdriven Cabinet, Wide Room.

## DSP
Drive (4x oversampled) -> crossover -> each band through a modulated delay (doppler) and level modulation, computed for both
microphones -> balance, cabinet, width, tone, mix. Rotor speeds approach their target with separate spin up and down times.

## Latency
That of the oversampler (60 samples at 44.1 kHz), reported; the dry signal is delayed to match.

## Known limits
The model is geometric and simplified: no directivity filtering of the horn and only three early reflections per side.
