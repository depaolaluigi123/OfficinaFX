**English** | [Italiano](SPEC-it.md)

# Officina Shimmer (`Oshm`)

A long reverb whose tail climbs (or descends) by the chosen intervals. VST3 and LV2, Fx Reverb.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Voice A interval / fine / level | -12..+24 st / -50..50 ct / 0..100 % | 12 / 0 / 100 |
| Voice B interval / fine / level | same | 7 / 0 / 0 |
| Shimmer amount | 0..100 % | 40 |
| Build-up delay (delay of the shifted return) | 0..1000 ms | 0 |
| Decay / Size | 0.6..60 s / 0.5..2 | 2.7 / 1.2 |
| Pre delay / sync | 0..500 ms / Off or note value | 0 / Off |
| Diffusion, Low damping, High damping | 0..100 % | 0, 0, 50 |
| Modulation depth / rate | 0..100 % / 0.1..3 Hz | 50 / 0.7 |
| Freeze, Tone, Ducking, Width, Mix | on/off, 0..100 % | off, 50, 0, 100, 30 |

Factory presets: Default, Octave Cloud, Fifth And Octave, Dark Descent, Endless Pad.

## DSP
Pre delay -> diffuser -> 8 line feedback network; the sum of the network passes through two phase-vocoder pitch shifters and
goes back into it through tone filter, return delay and a limiter. The feed is reduced for decays above 12 s and when the
tail is already loud, so the level stays bounded.

## Latency
None on the direct sound (the shifters' delay is part of the tail).

## Known limits
The shifter is not the pedal's, so the plugin does not null against it (it keeps chords much cleaner). Above 50 % amount the
effect is stronger than the pedal's. Once the input stops (below -45 dB) the tail is held under a ceiling that falls 60 dB in four decay times, so it cannot grow,
also with voices at or near unison; there single seconds can still beat by about 2 dB while the tail falls.
