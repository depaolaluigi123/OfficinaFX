**English** | [Italiano](SPEC-it.md)

# Officina Swell (`Oswl`)

An automatic volume swell: every new note starts from silence and grows. VST3 and LV2, Fx Dynamics, optional sidechain.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Attack / Attack sync | 5..8000 ms / Off or note value (at most 16 s) | 404 / Off |
| Curve | Linear, Exponential, S shape | Linear |
| Sensitivity | 0..100 % | 50 |
| Retrigger | Every note, After silence | Every note |
| Threshold / Hold / Release | -80..-10 dB / 0..500 ms / 5..2000 ms | -50 / 0 / 50 |
| Depth | 0..100 % | 100 |
| Filter amount / Resonance (opens with the swell) | 0..100 % | 0 / 20 |
| Look ahead | 0..10 ms | 0 |
| Trigger source | Input, Sidechain | Input |
| Mix / Output | 0..100 % / -24..+12 dB | 100 / 0 |

Factory presets: Default, Bowed, Soft Pick, Opening Filter.

## DSP
A fast and a slow envelope follower find new notes (at least 120 ms apart); each one restarts a ramp that drives the gain.
Below the threshold, after the hold time, the ramp returns to zero in the release time. At its default settings it equals the
Swell pedal of the Rig Chain.

## Latency
The look ahead time, reported to the host; 0 by default. It delays the sound so the ramp is already at zero when the attack
arrives.

## Known limits
Notes closer than 120 ms share one swell. Legato notes without a level jump do not retrigger. Without look ahead a short part
of the pick is heard.
