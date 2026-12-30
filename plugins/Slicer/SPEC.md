**English** | [Italiano](SPEC-it.md)

# Officina Slicer (`Oslc`)

A rhythmic gate with a step sequencer for level, pan and filter. VST3 and LV2, Fx Modulation.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Pattern | 16 ready patterns (Straight sixteenths, Eighths, Three and a rest, Quarters, Gallop, Dotted eighths, Two and a rest, Break: those of the Rig Chain pedal; Tied pairs, Soft accents, Offbeats, Long and short, Falling, Rising, Syncopated, Hold and stutter), Custom | Straight sixteenths |
| Steps | 1..32 | 16 |
| Step length / Free rate (used when Step length is Off) | note value / 0.5..40 Hz | 1/16 / 8 |
| Swing / Gate length | 0..75 % / 5..100 % | 0 / 62 |
| Attack / Release | 0.5..200 / 0.5..500 ms | 8 / 8 |
| Depth / Accent | 0..100 % / 0..9 dB | 100 / 3 |
| Pan lane, Filter lane / Resonance | on/off / 0..100 % | off, off / 20 |
| Retrigger | Host, Input (a new note restarts the pattern) | Host |
| Mix / Output | 0..100 % / -24..+12 dB | 100 / 0 |
| Per step 1..32 | level, tie, probability, pan, filter, accent | 100, off, 100, 0, 100, off |

Level and tie of the steps are used by the Custom pattern; editing them on a ready pattern copies it into Custom first.
Probability, pan, filter and accent apply to every pattern. A probability draw depends only on the position in the song, so
playback repeats identically. Factory presets: Default, Eighth Pulse, Swung Groove, Moving Filter.

## DSP
A step clock (locked to the host position while playing) opens and closes a smoothed gain; the pan and filter lanes are
applied after it. Patterns 1..8 at default settings equal the pedal.

## Latency
None.

## Known limits
Ready patterns are 16 steps long and repeat over longer lengths. With Retrigger = Input the pattern is not locked to the host.
