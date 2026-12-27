**English** | [Italiano](SPEC-it.md)

# Officina Rig Chain (`Orig`)

**For electric guitar and bass.** A complete rig in one plugin: up to 16 pedals before the amp (8 places unless you choose more), an amp (neural model), up to 16 pedals in the send / return, a cabinet. With nothing loaded the output is bit-identical to the input. Output peaks above +24 dBFS are bent so that they never pass +30 dBFS.

The pedals work with both instruments. Bass Drive is made for bass (the clean low end stays under the distortion), Acoustic Sim for electric guitar. The pedals that follow the note (Harmonizer, Guitar Synth, Feedback) reach the low E of a 4-string bass (41 Hz), not the low B of a 5-string (31 Hz).

## Chain

input -> `pre1`..`pre16` -> amp -> `loop1`..`loop16` -> cabinet -> output

Each section shows 8 to 16 places (8 by default, chosen with its PLACES button). Every pedal takes one place, the Guitar Synth and the two graphic EQ pedals two. A smaller number than the pedals need is refused with a notice that asks to remove some first.

## Parameters

Ids in `src/RigChainIds.h`. Defaults in brackets.

- For every place `<s>` (`pre1`..`pre16`, `loop1`..`loop16`): `<s>.type` [Empty], `<s>.on` [on], `<s>.k1`..`<s>.k26` 0..1 [0.5; an inserted pedal gets the defaults of its type]. The meaning of the knobs depends on the type (table below, `src/PedalDefs.cpp`). The order of the types is part of saved sessions: new types are only appended. The parameters of version 1 (places 1..8, `k1`..`k6`, the amp) keep their order; the newer ones follow.
- Amp: `ampOn` [on], `ampGain` 0..10 [5], `ampEqOn` [off], `ampBass`, `ampMid`, `ampTreble` (used only with `ampEqOn`; off is flat), `ampLevel` -20..+20 dB [0].
- Plus `mono` and the host `bypass`.
- State properties (not parameters, never touched by presets): `rig_version` (2), `pre_places`, `loop_places`, `pre1_nam` .. `loop16_nam`, `amp_nam`, `cab_file` with the full file paths. A missing file stays set and is shown as missing.

Inserting a pedal in the editor switches it on and sets its default knobs. Host automation of a type does not change the knobs.

## States saved by version 1

A state without `rig_version` is converted when it is loaded: 8 places per section, new knobs at their defaults, amp EQ on only if Bass, Mid or Treble were away from 5, Octaver with no upper octave and in Mono, Delay with the same time (old Sync choice becomes Tap or Host plus a Division), Phaser with the same number of stages, Wah with the Modern voice, Guitar Synth set to sound as before (square waves, one low-pass, no sustain or LFO, Mono, Input Bass), Treble Booster with the Standard type. User preset files saved by version 1 are loaded without this conversion, and host automation recorded for the old Delay Sync, Phaser Stages or filter of the Guitar Synth has to be drawn again. States of version 2 saved before the synth had Mode and Input load as Mono with Input Bass, and the Treble Booster of those states as Standard. An Octaver saved before it had Oct +2 and Mode (both at 0.5) loads with Oct +2 at 0 and Mono.

## Pedals

| Type | Knobs |
|---|---|
| Tuner | Reference 430..450 Hz [440], Mute [Off] |
| Noise Gate | Threshold -80..-20 dB [-55], Release 20..500 ms |
| Compressor | Sustain, Attack 1..50 ms, Tone, Level |
| Boost | Boost 0..24 dB [6], Tone |
| Overdrive | Drive, Tone, Level. Full range |
| Distortion | Drive, Contour, Tone, Level |
| Fuzz | Fuzz, Tone, Level |
| Wah | Mode Manual / Auto / LFO, Position, Sens/Rate, Resonance, Voice Modern / Vintage. Modern: peak 350..2200 Hz. Vintage: mid focused and vowel like, 450..1500 Hz with more of the travel around the middle, broader peak, some body below, dark above |
| Octaver | Oct -1, Oct -2, Direct, Oct +1 [0], Oct +2 [0], Mode Mono/Poly [Mono] (the engine of Officina Octaver: in Poly the octaves below work on chords; the octaves above always do) |
| Equalizer | Low, Mid, Mid Freq 200..4000 Hz, High, Level (+-15 dB) |
| Chorus | Rate, Depth, Tone, Mix |
| Flanger | Rate, Depth, Manual, Feedback, Mix |
| Phaser | Rate, Depth, Feedback, Stages 2 / 4 / 6 / 8 [4] (one notch per two stages), Mix |
| Vibe | Speed, Intensity, Mode Chorus / Vibrato, Level |
| Vibrato | Rate, Depth, Shape Sine / Triangle |
| Tremolo | Rate, Depth, Shape, Sync Off / 1/2 / 1/4 / 1/8 / 1/8T / 1/16, Stereo |
| Delay | Time 20..2000 ms, Sync Tap / Host, Feedback, Tone, Mix, Mode Digital / Analog / Tape / Ping-pong, Division 1/64 to 8 bars, straight, dotted and triplet [1/4]; TAP button and division menu. The repeat is the division of the beat given by Time (Tap) or by the host tempo (Host), at most 4 s |
| Reverb | Type Spring / Room / Plate / Hall, Decay, Tone, Mix |
| NAM Pedal | Gain 0..10; Bass, Mid, Treble, Level -20..+20 dB; a `.nam` file |

More pedals, by menu category (type ids follow the order of `PedalType`, after NAM Pedal):

| Type | Knobs |
|---|---|
| **Dynamics** | |
| Limiter | Threshold -40..0 dB [-12], Release 20..1000 ms, Output +-12 dB. Stereo linked, no latency, ceiling at the threshold |
| Multiband Comp | Low, Mid, High (amount, 0 = none), Output +-12 dB. Bands split at 150 Hz and 1.6 kHz, 4:1; flat magnitude at 0 |
| Swell | Attack 20..3000 ms, Sensitivity, Depth |
| Volume | Volume, Minimum -80..0 dB, Taper Audio / Linear. Bit exact at 100 % |
| Transient | Attack, Sustain, Output (+-12 dB). Bit exact at 0 |
| Noise Reducer | Threshold -80..-20 dB [-55], Amount. Expander and a low-pass closing from 12 to 1.5 kHz |
| **Drive** | |
| Treble Booster | Boost, Range (high-pass 1.5 kHz..200 Hz), Level, Type Standard / OC44 (Germanium) / OC71 (Germanium) / BC108 (Silicon) / JFET (Silicon) / MOSFET (Silicon) [Standard]. The types differ in corner, gain, clipping curve, bias movement and top end, at about the same loudness; Standard is the sound of the earlier versions |
| Clear Drive | Gain [0.35], Treble (+-12 dB), Level. A clean full range path with a low, rounded clipper beside it |
| Raw Drive | Drive, Tone (moves a mid emphasis 500 Hz..3.8 kHz), Voice Warm / Bright, Level. Lows driven less than mids |
| Raw Distortion | Drive, Focus 300..4000 Hz, Amount (0 = full range), Level. Hard clipping leaning on one band |
| Sustain Fuzz | Sustain, Tone, Version Delta '70 / Aries '73 / Classic '78 / East '94, Level. Two soft clipping stages and a tone network with a dip in the middle; long sustain, no gate |
| Tube Overdrive | Drive, Bass (+-12 dB, 100 Hz), Treble (+-12 dB, 2.5 kHz), Bias (cold and gated .. centred .. hot and compressed), Level, Tube 12AX7 / 12AT7 / 12AY7 / 12AU7 / 5751 / 6SN7 [12AX7]. A softly limited gain stage into a two half triode stage; full range |
| Transistor Fuzz | Fuzz, Bias (starved and gated .. 5 .. towards saturation), Tone, Level, Type AC128 (Germanium) / NKT275 (Germanium) / OC75 (Germanium) / BC108 (Silicon) / BC109 (Silicon) / 2N3904 (Silicon) [AC128]. Two asymmetric stages (three for OC75) whose operating point follows the level; germanium types clean up more as the input drops |
| High Gain | Drive, Low, Mid, Mid Freq 250..2500 Hz, High (+-15 dB), Level. Two clippers, 100 Hz before, 7 kHz after |
| Bass Drive | Drive, Blend, Low, High (+-15 dB), Level. The clean path is delayed like the driven one |
| Octave Fuzz | Fuzz, Octave (full wave rectifier), Tone, Level |
| Preamp | Drive, Bass, Mid, Treble (+-15 dB), Speaker Off / On, Level |
| Bit Crusher | Bits 2..16, Rate 500..48000 Hz, Tone, Mix. Not oversampled |
| Tape | Drive, Wow, Tone, Age (narrower band, no noise), Level |
| Feedback | Drive, Feedback, Pitch Unison / Octave / Fifth, Tone, Level. A tracked sine grows while a note is held |
| **Filter & EQ** | |
| Envelope Filter | Mode Low / Band / High-pass, Direction, Sensitivity, Frequency 80..2000 Hz, Resonance, Mix |
| Vowel Filter | Vowel (o, a, e), Mode Manual / Auto / LFO, Sens/Rate, Mix |
| Step Filter | Pattern, Rate 1/4..1/32, Frequency, Range (up to 4 octaves), Resonance, Mix. 8 steps |
| Graphic EQ | 100, 200, 400, 800 Hz, 1.6, 3.2 kHz (+-15 dB). Bit exact when flat |
| Parametric EQ | Freq 1, Gain 1, Freq 2, Gain 2, Width, Level. Bit exact when flat |
| Acoustic Sim | Body Large / Small / 12-string, Body Level, Top, Level |
| Guitar EQ, Bass EQ | Two places each. Bands 3..10 [7]; a slider and a frequency per band (Auto, or 20..20000 Hz), Level; Band range and Level range +-6..48 dB in steps of 6 [12]. Bells matched to their analog response; bit exact when flat |
| **Pitch** | |
| Pitch Shifter | Semitones -24..+24 (whole steps), Fine +-50 ct, Mix, Tone |
| Harmonizer | Key, Scale Major / Minor / Pentatonic / Harmonic minor, Interval, Mix, Tone |
| Resonator | Root, Chord, Decay, Tone, Mix |
| Guitar Synth | Two places. Sub, Octave, Voice (levels); Wave Sine / Triangle / Saw / Square / Pulse / Organ / Bell / Breath; Sub wave Sine / Triangle / Saw / Square; Shape; Detune (up to +-25 ct, one side each way); Filter 60..12000 Hz, Filter type Low-pass 12 / Low-pass 24 / Band-pass / High-pass, Resonance, Sensitivity (picking opens the filter); Attack 1..2000 ms, Sustain (0 follows the picking, 100 holds while the note lasts), Release 10..3000 ms; Glide 0..500 ms; LFO Rate, LFO Depth, LFO target Pitch / Filter / Shape / Volume; Mix (both at full level at 50 %); Mode Mono / Poly [Mono]; Input Guitar / Bass [Guitar]. Mono plays one note at a time; Poly up to 6 notes (4 with Input Bass) |
| **Modulation** | |
| Rotary | Speed Slow / Fast / Brake, Drive, Balance, Distance, Mix |
| Ring Modulator | Frequency 20..4000 Hz, Tone, LFO Rate, LFO Depth, Mix |
| Doubler | Detune 0..25 ct, Delay 5..100 ms, Feedback, Stereo, Mix. Left voice up, right voice down |
| Auto Pan | Rate, Sync, Shape, Width. Constant power; bit exact at width 0 |
| Ensemble | Speed, Depth, Voices 3 / 6, Tone, Mix |
| Slicer | Pattern 1..8 (16 steps), Rate, Depth, Length, Smooth |
| Stereo Widener | Width (50 % = unchanged), Spread, Low Cut. The mono sum never changes |
| **Time** | |
| Reverse Delay | Time 50..2000 ms, Sync, Feedback, Tone, Mix; TAP |
| Multi Delay | Time (last tap), Sync, Taps 2 / 3 / 4 / 6, Pattern Even / Dotted / Rising, Feedback, Mix; TAP |
| Pitch Delay | Time, Sync, Semitones +-12, Feedback, Tone, Mix; TAP |
| Shimmer | Decay, Shimmer, Pitch +5th / +Oct / +2 Oct, Tone, Mix |
| Reverse Reverb | Time 100..1500 ms, Tone, Mix |
| Stutter | Length 1/4..1/32, Every 1 bar / 1/2 / 1/4, Decay, Direction, Mix |

## DSP

- Rhythmic pedals (Step Filter, Slicer, Stutter) share `StepClock`: locked to the host position while it plays, otherwise running at the host tempo (120 if there is none).
- Shifting pedals: Pitch Shifter, Harmonizer and Pitch Delay use `ofx_dsp` `PitchShifter` (granular); their shifted voice lags by about 23 ms and fades in 70 ms after a reset, the dry signal is never delayed and the reported latency stays 0. Notes are tracked from 40 Hz (low E of a bass). Doubler, Shimmer and the 12-string body use `GrainShifter` (two heads, no splice alignment: the output lines sit within a few tens of hertz of the exact pitch).
- The Guitar Synth waves are band limited (and run at twice the rate below 80 kHz); a note starts when two pitch analyses agree, typically 25 ms after it is played (45..60 ms on the low strings of a bass); the Harmonizer, the Feedbacker, the Mono synth and the divider of the Octaver take the pitch from the same note follower. The upper octave of the Octaver is a bank of 81 band-pass filters that doubles the phase of each band, so chords stay recognisable.
- Graphic EQ pedals: default frequencies are octave spaced for the usual guitar set (7 bands, 100 Hz .. 6.4 kHz) and follow the bass set (50 Hz .. 10 kHz) for Bass EQ. The Q of a bell follows the distance to its neighbours. With irregular or very dense sets the sum of equal boosts ripples (about 2..3 dB with 8..10 guitar bands, more for Bass EQ). Changing the number of bands keeps the curve and sets the frequencies back to Auto.
- Guitar Synth, Poly: notes come from `ofx_dsp` `PolyPitchDetector` (look ahead 30 ms guitar, 40 ms bass), each voice has its own oscillators, filter and envelope; the dry signal is not delayed. In Mono the polyphonic detector does not run. Input sets the range of the Mono detector (Guitar from 70 Hz, Bass from 40 Hz).
- Of the added pedals only Transistor Fuzz, Tube Overdrive, Treble Booster, Clear Drive, Raw Drive, Raw Distortion, Sustain Fuzz, High Gain, Bass Drive, Octave Fuzz, Preamp and Tape are 4x oversampled and report a latency.
- Pedals are small classes (`src/Pedal.h`). Overdrive, distortion and fuzz run 4x oversampled. Overdrive is a soft clipper after a 720 Hz high-pass, in parallel with the clean signal, then a 24 dB/oct low-pass; distortion is a hard clipper with a mid contour; fuzz is two asymmetric stages with a light gate.
- Each place is hosted by `PedalSlot`: a new type is built on a helper thread and swapped in without locks (at once when rendering offline), with a 10 ms fade out and in through silence. Switching off cross-fades in 10 ms to the dry signal delayed by the pedal latency; a switched off pedal is not processed and is reset (20 ms warm-up) when it comes back.
- Amp and NAM pedal: gain, model (`ofx_rig` `NamSlot`), 5 Hz high-pass against constant offsets, three band tone stack, level. Every place has its own file.
- Cabinet: `.nam` goes to a model slot, `wav aif aiff flac ogg` to the impulse response slot (`IrSlot`).

## Latency

The sum of the drive pedals (oversampler), the models running at another rate than the host (resampling) and the cabinet model. It does not depend on any on/off switch. It is updated while running when a type or a file changes (checked 10 times a second and when a file has loaded).

## Editor

1120x720, resizable. Three rows: before the amp, amp, send / return with the cabinet. A "+" box opens the menu by category. Right click on a pedal: move left or right, move to the other section, replace, remove. Pedals can be dragged between places and sections. A row with more places than fit scrolls, and follows a pedal being dragged. PLACES beside each row chooses 8..16. The amp has an EQ switch (off by default, its knobs dimmed). The Guitar Synth box is two places wide. The Delay has a division menu left of its footswitch and TAP on the right. Treble Booster, Transistor Fuzz and Tube Overdrive have a button for the transistor or tube left of the footswitch. The graphic EQ pedals show their sliders with the frequencies below; a frequency is changed by dragging, the wheel or typing, and set to Auto by a double click. Every menu stays inside the window.

## Presets

Default (empty), Blues Drive, Ambient Clean, Funk. No files.

## Tests

`tests/`, run at 44.1 and 96 kHz: bit-exact empty chain, laws, files (missing, invalid, wrong type, state round trip), insert / remove / move, latency against an impulse and bypass, live latency, type changes under processing, fuzz, state, mono, reset, block sizes, translations, parameter texts, presets, editor, CPU of a full chain, and measurements of every pedal family (gain and harmonics of the drives, gate, compressor ratio, EQ bands, wah peak, delay times, vibrato and chorus excursion, phaser notches, tremolo rate, tuner, octaver (one physical check for each added pedal in `tests/pedal_new_tests.cpp`; `eq_tests.cpp`, `character_tests.cpp` and `poly_tests.cpp` for the graphic EQ, the transistor and tube types and the Poly mode, with loudness at default settings and CPU per pedal)). The test models are written by the tests themselves.

## Known limits

- Moving a NAM pedal reloads its file at the new place: for a moment that place passes the signal unchanged.
- A change of pedal type passes through a short silence.
- The delay and reverb tails are cut when the pedal is switched off.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
