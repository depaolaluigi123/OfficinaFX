**English** | [Italiano](SPEC-it.md)

# Officina String Resonator (`Orsn`)

Six tuned feedback delay lines that make any sound ring like strings (Strings) or like coloured combs (Comb). VST3 category Fx Filter, MIDI input, latency 0.

## Parameters

Ids in `src/StringResonatorIds.h`. Defaults in brackets.

- `mode`: Strings / Comb [Strings].
- `chord`: Custom / Unison / Octaves / Fifths / Major / Minor / Sus4 / Major 7 / Minor 7 / Dominant 7 [Fifths]. `root` 24..72 (MIDI note, shown as a note name, A4 = 440 Hz) [45 = A2]. The chord gives the six voices their offsets from the root (clamped to notes 12..108).
- `note1..6` 24..96 [45, 52, 57, 61, 64, 69]: used only with chord Custom (and MIDI off).
- `level1..6` -60..0 dB [0, -2, -3, -4, -5, -6]; -60 is Off (the voice does not run). `pan1..6` -100..100 % [-20, 20, -50, 50, -80, 80].
- `midi` [off]: the held notes replace the chord.
- `decay` 0.05..20 s, logarithmic [2]: time for the fundamental to lose 60 dB. `brightness` 0..100 % [60]. `detune` 0..50 cents [4]. `polarity` Positive / Negative. `lowCut` 20..1000 Hz on the wet signal [60]. `mix` 0..100 % [40]. `outGain` -24..+12 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input and output L/R, level of each string.

## DSP

Per voice and channel: a delay line in a feedback loop with a first-order all-pass (fractional delay), a one-pole low-pass (unity gain at DC) and a signed loop gain. The total loop delay at the pitch f0 (integer part + all-pass phase delay + low-pass phase delay, both computed exactly at f0) is fs/f0, so the pitch is exact by construction. Positive: loop of one period. Negative: loop of half a period with inverted sign: same pitch, only odd harmonics.

Loop gain: the fundamental loses 60 dB in `decay` seconds (`g * |LP(f0)| = 10^(-3 * loopSeconds / decay)`), and `g * max|LP|` never exceeds 0.99998. The brightness sets the cutoff of the low-pass (2 kHz..18 kHz, geometric). If that cutoff would make the requested decay unreachable (g above the limit), the cutoff is raised just enough: the decay time is honoured first, the brightness second. Therefore at high pitches and long decays the brightness knob has less effect. At decay times where even an open loop cannot reach the target (f0 above about 10 kHz at 20 s) the limit 0.99998 applies and the decay is shorter than requested.

Input gain `sqrt(1 - gEff^2)` keeps the wet level comparable for every decay. Inside the loop a soft clip is transparent up to +-2.0 (+6 dBFS) and bounded by +-4.0. Wet sum is scaled by 0.5, then low cut (2nd order, 12 dB/oct), then mix and output gain; output clamp +-32. Non-finite input is cleaned; a non-finite output resets the DSP and gives silence for that block.

Strings: the input goes through an excitation filter (high-pass 60 Hz, low-pass 8 kHz). Comb: raw input, brighter loop (brightness mapped to the upper half of its range), decay limited to 2 s. Switching the mode cross-fades the excitation and smooths decay and brightness (20 ms): no click.

Detune: voice offsets in the fixed pattern -1, +1, -0.6, +0.6, -0.3, +0.3 times `detune` cents (symmetric, deterministic). Pan is a constant-power balance (centre = unity on both sides); with `mono` the pan is ignored (L = R).

Note changes (chord, root, notes, MIDI): the pitch glides with a time constant of 7.5 ms (about 30 ms to settle). Control values are updated every 16 samples on an absolute sample grid, so the result does not depend on the block size. Changing `polarity` fades the wet signal out (10 ms), swaps the loops (clearing them: the ring is lost) and fades back in.

MIDI: the held notes go to the six voices (a new note takes a free voice, then the oldest released one, then the oldest held one). After a release the voice keeps its pitch and its input gate closes (5 ms): the string rings out with its decay time. Events are applied with sample accuracy. With MIDI on and no note ever received the chord is used. Voices without a note are silent.

## Latency

0 samples. Dry and wet are not delayed.

## GUI

780 x 430, accent #D4B45A. Six animated strings (vibration follows each voice level, note names on top); a click selects a string and shows its note, level and pan knobs. Chord, root, MIDI and mode in the Tuning panel; polarity and the global knobs in the Sound panel; IN/OUT meters. The note knobs are dimmed when the chord is not Custom or MIDI is on (the root is dimmed when the chord is Custom or MIDI is on). English and Italian texts.

## Tests

Run at 44.1 and 96 kHz (`tests/stringresonator_tests.cpp`); values are printed. Pitch within +-2 cents from 55 to 880 Hz at brightness 10, 50, 100, both polarities (phase advance); T60 of the fundamental within 10 % for 0.2, 1, 5 s at brightness 100 and 60, 110..880 Hz; Negative: even harmonics at least 30 dB under odd ones; MIDI 60/64/67 ring at their pitch, also after release; mix 0 exact null; decay 20 s with full-scale noise for 10 s bounded (both modes); no clicks on chord, root, mode, polarity and decay changes (derived threshold: step after the change at most 1.5 times the larger of the steps before it and in the settled state); block size independence (null below -100 dB); exact loop delay; generic checks (fuzz, state, mono, bypass, latency, translations, parameter text, presets, editor); CPU printed.

## Known limits

- Decay is honoured before brightness (see DSP); the 0.99998 loop gain limit applies for very high pitches with very long decays.
- A polarity change clears the strings.
- MIDI notes outside 12..108 are clamped; sustain pedal and velocity are ignored.
- Strings are tuned to equal temperament, A4 = 440 Hz; there is no tuning control.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
