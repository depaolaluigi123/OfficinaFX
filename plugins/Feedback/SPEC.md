**English** | [Italiano](SPEC-it.md)

# Officina Feedback (`Ohwl`)

The musical howl of an instrument close to a loud amplifier: hold a note and it grows. VST3 and LV2, Fx Distortion.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Engine | Tone, String | Tone |
| Harmonic | Unison, Octave, Fifth, Two octaves, Auto (unison, then octave, then 3x while the note is held) | Unison |
| Onset / Swell / Decay time | 50..3000 / 50..3000 / 20..3000 ms | 300 / 400 / 100 |
| Amount / Sensitivity | 0..100 % | 50 / 50 |
| Vibrato rate / depth | 0.5..10 Hz / 0..100 ct | 5.5 / 0 |
| Drive and tone on / Drive / Tone (direct sound) | on/off, 0..100 % | on / 40 / 60 |
| Feedback tone | 500..12000 Hz (12000 = open) | 12000 |
| Hold | on keeps the howl as it is (on screen: held while the mouse is down; Latch makes it a switch) | off |
| Instrument range | Guitar (70..1400 Hz), Bass (30..500), Wide (40..1400) | Wide |
| Mix / Output | 0..100 % / -24..+12 dB | 100 / 0 |

Factory presets: Default, Singing Sustain, Quick Octave, Bass Drone.

## DSP
A note follower (shared with the Octaver and the Rig Chain: windows of 22 to 80 ms) takes the pitch of the held note; after the onset time the howl swells in, at a level that follows the playing.
Tone: a sine at the harmonic (equal to the Rig Chain pedal at default settings). String: a resonant loop tuned to the
harmonic, excited by the signal and limited by saturation. For the fifth, which the input does not contain, the String loop is
excited by a sine at that pitch. Silent input gives silent output (except while Hold is on).

## Latency
None.

## Known limits
One note at a time: chords are not followed reliably. Hold stays a plain on/off parameter, so it can be automated or mapped
to a controller in the host.
