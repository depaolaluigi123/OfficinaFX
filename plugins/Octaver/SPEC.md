**English** | [Italiano](SPEC-it.md)

# Officina Octaver (`Ooct`)

Two octaves below and two above the input, each with its own level, switch and position. VST3 and LV2, Fx Pitch Shift.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Engine | Mono, Poly | Mono |
| Level of -2, -1, Direct, +1, +2 | 0..200 % | 50, 100, 100, 0, 0 |
| On, Pan of each voice | on/off, -100..+100 | on, 0 |
| Sub tone / Sub drive | 100..5000 Hz (5000 = off) / 0..100 % | 5000 / 0 |
| Direct low cut | 20..1000 Hz (20 = off) | 20 |
| Up tone | 500..12000 Hz (12000 = off) | 12000 |
| Tracking sensitivity | 0..100 % | 50 |
| Mix, Output | 0..100 %, -24..+12 dB | 100, 0 |

Factory presets: Default, Chord Organ, Deep Synth Bass, Octave Shine.

## DSP
Mono: the input is tracked and a divider flips its polarity every other period (one note at a time); a note follower (the pitch over windows of 22 to 80 ms,
down to the low B of a five string bass) sets the divider's filters and, once it has heard the note, its period commands
the switching: a zero crossing of the fundamental near the due time keeps the phase of the string, one far from it is
ignored, and when none comes the polarity turns over at the due time in 4 ms, then moves a little at a time towards
the string. So strong harmonics, short and overlapping notes and the decay do not move the octave. Right after an attack
the zero crossings alone decide, so nothing is delayed. A note that is no longer heard and dies away quickly closes the voices
below; a sound that rings on without a clear pitch (a chord) keeps them. The pedal of the Rig Chain runs this same engine. Poly: a bank of 81 complex band filters (from 25 Hz); the phase of each band is halved for the
octaves below, so chords stay chords. Octaves above come from the same bank in both engines (squared phase).

## Latency
None.

## Known limits
The bank reaches about 1.6 kHz: content above it gets no added octaves. In Poly, dense chords are less clean than single
notes (levels within about -1.4..+1 dB of the input in the measured chords). Low notes take some periods to be followed.
