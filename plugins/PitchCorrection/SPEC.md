**English** | [Italiano](SPEC-it.md)

# Officina Pitch Correction (`Otun`)

Automatic pitch correction for one voice or one monophonic instrument. It detects the pitch, chooses the nearest allowed note and re-synthesises the sound at the corrected pitch with a pitch-synchronous overlap-add engine. Formants can be kept (default) or moved with the pitch. Unvoiced sounds (breath, consonants, noise) and silence pass unchanged.

## Parameters

Ids in `src/PitchCorrectionIds.h`. Defaults in brackets.

- `key` C..B [C]; `scale` Chromatic, Major, Natural Minor, Harmonic Minor, Melodic Minor, Major Pentatonic, Minor Pentatonic, Blues, Custom [Chromatic].
- `custom0`..`custom11` on/off [on]: allowed pitch classes (C = 0), used when the scale is Custom. Clicking a key of the on-screen keyboard while another scale is chosen switches to Custom, starting from that scale.
- `speed` 0..400 ms [40]: 0 = hard correction on the instantaneous pitch (vibrato ignored, robot effect); above 0 the corrected centre pitch approaches the new note with a time constant of speed / 3.
- `amount` 0..100 % [100]; `humanize` 0..100 % [0]: after 250 ms on a note the time constant grows up to 4x and up to 30 % of a small deviation (under 25 cents) is left uncorrected.
- `vibrato` 0..100 % [100]: how much of the natural vibrato is kept (0 = flattened).
- `range` Low Voice (75-400 Hz), Mid Voice (100-700), High Voice (150-1100), Instrument (75-1500) [Mid Voice].
- `formant` on/off [on]; `transpose` -12..+12 st [0] (added at the end, also without a scale correction); `reference` 430..450 Hz [440].
- `midi` on/off [off]: the held MIDI note (last note priority) is the target; no note held = no correction (transposition still applies).
- `mix` 0..100 % [100]; `outGain` -24..+12 dB [0]; `mono`, `bypass` (suite).

## DSP

- Pitch: `ofx/dsp/PitchDetector.h` (normalised square difference), hop 5 ms, one detector per range prepared in advance (switching a range restarts that detector: a short unvoiced gap). The window is 2.2 periods of the range's lowest pitch. Octave errors are corrected by a lowest-cost path over the last six frames (cost for octave shifts, weighted by clarity, and for jumps larger than 5 semitones). Correction starts after three voiced frames.
- Note choice: nearest allowed note; it is kept until the pitch is more than min (60 % of the way to the neighbouring allowed note, midpoint + 35 cents) away, and for at least 30 ms. The pitch is split into a slow centre (4th order low-pass at 3 Hz, restarted at every note change) and a vibrato part; output = centre + amount x (glided target - centre) + vibrato x (pitch - centre).
- Resynthesis (`src/PitchCorrectionEngine.h`, no JUCE): analysis marks one per period, each refined by the maximum normalised cross-correlation with the previous period (+-T/8, sub-sample); output epochs spaced T / ratio; each epoch uses a grain read from the input around the nearest mark, with an asymmetric raised-cosine window (halves reach the neighbouring epochs, at most one period, overlapping windows normalised to 1) and a 16-point windowed-sinc interpolator. With formant on the grain is copied as it is, with formant off it is read at speed ratio. When the ratio is exactly 1 the epochs sit on the marks and the output is the exact delayed input. Unvoiced or no target: 5 ms cross-fade to the plain delayed input; on return the epochs restart aligned to a mark, so the cross-fade does not dip. The ratio is limited to 0.4..2.5.
- Marks and grains are computed from the (L+R)/2 sum and are identical for both channels; the engine runs per sample, so the result does not depend on the block size. Work per sample is bounded (cost is printed by the tests: about 1 to 2 % of one core).

## Latency

Constant, round (0.025 x sample rate): 1102 samples at 44.1 kHz, 2400 at 96 kHz, for all ranges. The dry path of `mix` and the host bypass use the same delay.

## Known limits

- One voice only (monophonic). Chords, noisy mixes and very breathy voices are not tracked; they stay uncorrected.
- Only the (L+R)/2 sum is analysed: strongly different material on the two channels is not a supported use.
- Below a ratio of 0.5 (more than an octave down) the grains no longer cover the whole output period and the result sounds hollow; very large upward ratios sound artificial.
- Because the correction must be known before the grain is played, an abrupt change of speed or amount is applied from the next analysis frame (5 ms).
- A note change shorter than 30 ms or a pitch jump of an octave is accepted after about 10-20 ms of confirmation.
- The MIDI target is the exact note, not its pitch class: notes far from the sung pitch are clamped by the ratio limit.
