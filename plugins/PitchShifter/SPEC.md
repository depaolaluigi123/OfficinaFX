**English** | [Italiano](SPEC-it.md)

# Officina Pitch Shifter (`Opit`, Fx|Pitch Shift)

Pitch shifter with up to 6 harmony voices, with formant control. Stereo, suite-wide `mono` (input summed, identical
output on both channels) and `bypass` (host bypass, delayed by the reported latency). Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `mode` | Shift, Harmony | Shift | |
| `quality` | Low latency, High quality | High quality | latency is reported: High quality = one STFT frame (2048 samples at 44.1/48 kHz, 4096 at 88.2/96 kHz), Low latency = half a 46 ms grain + 2 samples |
| `formant` | bool | off | preserve the spectral envelope (High quality only) |
| `formantShift` | -12 .. +12 st | 0 | moves the spectral envelope (High quality only) |
| `semitones`, `cents` | -24 .. +24, -100 .. +100 | 0 | Shift mode; the editor shows the musical interval |
| `mix` | 0 .. 100 % | 100 | Shift mode, dry/wet (dry is delayed by the latency) |
| `direct`, `directLevel`, `directPan`, `directDelay` | bool, -60..+12 dB, -100..100 %, 0..500 ms | on, 0, 0, 0 | Harmony mode: unshifted signal (also latency-aligned) |
| `on1..6`, `level1..6`, `pan1..6`, `delay1..6` | bool, -60..+12 dB, -100..100 %, 0..500 ms | voices 1-2 on, -3 dB | Harmony voices (fed with L+R) |
| `pitch1..6`, `cents1..6`, `formant1..6` | -24..+24 st, -100..100 ct, -12..+12 st | 4, 7, -5, 12, -12, 9 / 0 / 0 | formant1..6 add to `formantShift` |
| `animation` | 0 .. 100 % | 0 | random slow pitch (up to +-18 ct) and time (0..12 ms) variation per voice |
| `link` | bool | off | all voices use the level of voice 1 |
| `outGain` | -24 .. +12 dB | 0 | |

## Behaviour

- High quality: own phase vocoder (Hann STFT, hop = frame/4) with spectral-peak detection; each peak's region of
  influence is translated by `round(f*ratio)-bin` and rotated by one common phase that advances at the shifted true
  frequency (identity phase locking, so partials stay coherent). At exactly 0 st and no formant processing the frames
  pass through unchanged. Formants: a "true envelope" cepstral estimate (lifter = fs/450, two refinement iterations)
  is divided out and re-applied at `bin / formantRatio` (gain limited to 0.03..30).
- Low latency: two-tap granular delay-line shifter (46 ms grain, complementary Hann windows). Each time a tap restarts its
  grain it is placed, within `fs/120` samples further inside the delay line (never closer to the write head, so the
  reported latency is unchanged), at the offset with the best normalised correlation against the other tap's recent
  output (96 points, stride 2), so the two taps stay phase-aligned at the cross-fade. This removes the frequency offset
  that unaligned hand-overs produce; the tests check the dominant frequency at +-1 % of the true target and +-5 cents at
  220 and 880 Hz. Formant controls do not apply: the editor greys them out while Low latency is selected.
- Changing `quality` or `mode` resets the shifters. The reported latency follows `quality` (updated from the message
  thread; hosts that automate `quality` from the audio thread get the new latency at the next editor update).
- Output is sanitised (NaN/Inf to 0) and limited to +-8.

## Tests (44.1 and 96 kHz)

Shared checks (fuzz, state, mono, bypass for both qualities, translations, parameter text, presets, editor) plus: +12/-12 st
on 440 Hz -> 880/220 Hz (+-1 %, both modes), fractional shift, spectral purity (High quality >= 95 % of energy within +-2 %
of the target) and no clicks (max sample step <= 1.5 peak 2 pi f / fs, both modes), formant-filtered pulse train envelope
peak within +-15 % with preservation (and moving > 15 % without), exact delayed pass-through at 0 st, harmony voices.
