**English** | [Italiano](SPEC-it.md)

# Officina Vibe (`Ovib`)

The pulsing chorus and vibrato of four staggered all-pass stages lit by a lamp. VST3 and LV2, Fx Modulation.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Mode | Chorus, Vibrato | Chorus |
| Speed / Sync | 0.5..10 Hz / Off or note value | 2.24 / Off |
| Intensity, Wave asymmetry | 0..100 % | 70, 50 |
| Lamp inertia | 0..300 % | 100 |
| Centre / Stage spread | -2..+2 oct / 0..200 % | 0 / 100 |
| Feedback / Input drive | -90..+90 % / 0..100 % | 0 / 0 |
| Stereo phase (right side) | 0..180 deg | 0 |
| Mix / Volume | 0..100 % / -12..+12 dB | 100 / 0 |

Factory presets: Default, Slow Throb, Deep Vibrato, Wide Swirl.

## DSP
An oscillator shaped by the asymmetry lights a lamp that rises faster than it falls; its brightness moves the corners of four
first order all-pass stages. Chorus mixes the result with the input, Vibrato gives the shifted signal alone. With Sync and the
host playing, the phase follows the song position.

## Latency
None.

## Known limits
A behavioural model: the light cells are not simulated component by component.
