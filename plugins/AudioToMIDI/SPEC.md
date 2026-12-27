**English** | [Italiano](SPEC-it.md)

# Officina Audio to MIDI (`Oa2m`)

Turns what a guitar or a bass plays into MIDI notes, one at a time or in chords. In **Studio** the audio goes through (or is muted) delayed by the reported latency and every MIDI event is placed on its true attack plus that latency, so that after the host's delay compensation the notes sit on the audio. In **Live** nothing is delayed (latency 0) and each note is sent as soon as it is known.

## Parameters

Ids in `src/AudioToMidiIds.h`. Defaults in brackets.

- `mode` Mono / Poly [Poly].
- `instrument` Guitar / Bass [Guitar]: range (guitar D2..E6, bass D1..G4, MIDI 38..88 and 26..67) and analysis.
- `rangeLow`, `rangeHigh`: Auto or a note [Auto].
- `response` Live / Studio [Live]. Live listens 45 ms after an attack (bass 70 ms) before naming the note. Its latency is reported as 0, so its true delay is heard: measured on recorded players, from pick to note on, median 41 to 45 ms on guitar (9 in 10 within 64 ms) and 89 ms on bass (9 in 10 within 116 ms), plus the host's audio buffers. Studio listens 0.4 s (reported latency about 413 ms): fewer wrong notes, onsets on the pick.
- `sensitivity` 0..100 % [50]: higher finds softer notes and more ghosts.
- `gate` -80..-20 dB [-60]: nothing starts below this input level.
- `minLength` 0..250 ms [30]: a note off is never sent sooner than this after its note on.
- `retrigger` 0..100 % [50]: how readily a new pluck of a sounding note is taken for a new note.
- `maxNotes` 1..6 [6] (bass at most 4).
- `release` 12..60 dB [34]: a note ends this far below its peak.
- `velocityMode` Dynamic / Fixed [Dynamic], `fixedVelocity` 1..127 [100], `velocityCurve` -100..100 % [0], `dynamics` 0..100 % [100]: with Dynamic, velocity = 100 + dynamics x (127 x strength^curve - 100).
- `octave` -2..+2, `semitone` -12..+12 [0].
- `channel` 1..16 or "Per voice" [1]; per voice gives each sounding note the first free channel of 1..6.
- `bend` on/off [off], `bendRange` 1..24 semitones [2]. In Mono bends and vibrato are followed; in Poly only with one channel per voice. The range is also sent as RPN 0 before the first note of a channel.
- `quantise` Off, 1/4 .. 1/32 with triplets [Off], `strength` 0..100 % [100]. **Only the exported file is quantised**, not the live stream (a late note could be moved earlier only within the latency). Note starts move towards the grid and keep their length.
- `tuning` A4 430..450 Hz [440]; the editor also shows the reference heard from the last notes.
- `audio` Pass / Mute [Pass].
- `midiTiming` Auto / Standard / Early [Auto]. Early sends every message ahead by the reported latency, for hosts that delay a plugin's MIDI output by that latency; Auto does so only for the VST3 in Reaper. With delay compensation turned off in Reaper, choose Standard.
- Plus `mono` (the output is the two channels summed; the analysis always listens to their sum) and the host `bypass`, which ends every note.

Presets: Default, Guitar Chords (poly, studio), Guitar Solo (mono, live), Bass Line (mono, bass).

## Stream

A note off is only sent for a note that is on, a note on for a note that is still on is preceded by its off, and all notes are ended (and bends centred) on bypass, host reset and changes of mode, instrument, response, MIDI timing, transposition, channel or bend settings.

## Last take

The notes sent are kept (the last 10 minutes); a new take starts when the transport starts or with Clear. "Drag MIDI" writes a .mid file in the temporary folder and drags it out; "Save MIDI..." asks for a name. The file has one track, 960 ticks per quarter, the host's tempo and time signature (taken when the take starts; later tempo changes are not followed) and the place of the start inside its bar.

## Editor

Piano roll of the last 8 seconds (colour = velocity) with a keyboard that lights the sounding notes, the name of the note or chord (major, minor, 5, 7, maj7, m7, sus2, sus4, dim, aug, add9, with slash bass), input meter with the gate, and the controls in panels.

## Recognition

`ofx/dsp/PolyPitchDetector` (shared): the input is decimated to about 12 kHz; every 8 ms spectra over the last 40, 90 and 220 ms are read at every note's sub harmonics and harmonics by a small neural network of our own (one network shared by all notes, then one looking at harmonic neighbours), which proposes notes. A second small network looks at each proposal and at how it developed since the attack, and accepts or rejects it, both for new notes and for a new pluck of a sounding one. With the long look of Studio a note is decided early, held back, and judged again 0.4 s after its attack. The networks were trained on audio synthesised by the scripts in `libs/ofx_dsp/training` and on clean recordings listed there. The result does not depend on the block size.

Mono is the same detector limited to one note. With bend on it uses `ofx/dsp/PitchDetector` with an attack detector instead: a new note after an attack, or without one when the pitch steps (hammer-on, pull-off, slide), and gradual moves become pitch bend.

Studio analyses what is heard while it is selected: a take recorded in Live is exported with the Live notes.

## Limits

- Chords: expect some wrong extra notes (mostly the same note twice, and a harmonic or a neighbour), more with soft, muted or distorted playing. Clean signal from the pickups works best; put the plugin before effects.
- Strings strummed a few ms apart can be given the attack of the first one.
- Very low notes are less reliable than the middle register.
- Mono with bend on uses a different tracker that is much less accurate on real playing: keep bend off unless the bends matter.
