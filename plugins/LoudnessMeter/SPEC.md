**English** | [Italiano](SPEC-it.md)

# Officina Loudness Meter (`Olou`, Fx|Analyzer)

Loudness meter after ITU-R BS.1770 and EBU R128, implemented from the public standards on the shared `LoudnessMeter`
(K-weighting, 400 ms momentary, 3 s short-term, gated integration, loudness range). Stereo in/out with the suite-wide
`mono` and `bypass` parameters.

## Audio path and latency
The audio is delayed by a fixed lookahead (about 1.6 ms, reported to the host as latency; bypass compensates it) and is
otherwise unchanged, bit-exact, unless `truePeakLimiter` is on. Non-finite samples become 0; the suite-wide `mono`
switch only affects the output, never the measurement.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `preset` | EBU R128 -23, ATSC -24, Streaming -14, Podcast -16, Custom | EBU R128 -23 | the editor loads target, ceiling and warning range when a standard is chosen; the DSP never reads it |
| `target` | -40 .. -5 LUFS | -23 | marker on the display and history |
| `truePeakMax` | -9 .. 0 dBTP | -1 | ceiling of the limiter |
| `shortMax`, `shortMin` | -40 .. 0, -50 .. -10 LUFS | -20, -26 | warning band drawn on the history |
| `momentaryScale` | EBU +9, EBU +18 | EBU +9 | history range: target -18 .. +9 LU or -36 .. +18 LU |
| `channels` | Stereo, Mono | Stereo | Mono measures (L+R)/2 as a single channel |
| `followTransport` | bool | off | a new run starts when the host starts playing; integration pauses while stopped |
| `integration` | Play, Pause, Reset | Play | Reset clears the measurement once, then behaves as Pause |
| `inputGain` | -24 .. +24 dB | 0 | applied to the measurement only, the audio is not changed |
| `truePeakLimiter` | bool | off | lookahead limiter at `truePeakMax` |
| `hpOn`, `hpFreq` | bool, 20 .. 500 Hz | off, 80 | 2nd-order high-pass before the K-weighting (dialogue-style checks) |
| `lpOn`, `lpFreq` | bool, 2 .. 20 kHz | off, 8000 | 2nd-order low-pass before the K-weighting |
| `meterMode` | L/R, Sum/Diff | L/R | channels of the PPM-style bars (Sum = (L+R)/2, Diff = (L-R)/2) |

## Displays
Momentary, short-term, integrated, loudness range and true-peak maximum (numeric panel with the Reset button); a history
graph (one point per second, up to one hour) with the target, the warning band and the chosen scale; stereo PPM-style bars
(3 ms attack, 20 dB per 1.5 s fall) and an overload counter (number of excursions to full scale or more). The bars and the
counter read the delayed output, so they are aligned with what is heard (this is the display delay compensation).
The true-peak maximum is taken from the unfiltered signal, after input gain and the limiter, with 4x oversampling.

## Limiter
Four-times oversampled peak detection (the shared detector, 6 samples of detection delay), the required gain is passed
through a running minimum over 2W-1 samples and a mean over W samples (W = 1 ms), so the gain is at or below the
requirement for every point in a W-sample window around the audio sample (the lookahead sits in the middle of it), then
an 80 ms release.

## Presets
Default, Broadcast ATSC, Streaming, Podcast, Dialogue Check, Safe Ceiling, Mono Check, Wide Scale.

## Tests
Shared checks plus: 1 kHz sine at -23 dBFS peak on both channels reads -23.0 +-0.1 LUFS; on one channel -26.0 +-0.1;
Mono mode; gating ignores 10 s of silence and a passage 22 LU lower; momentary and short-term of a steady tone;
true peak of a full-scale fs/4 sine at 45 degrees phase within +-0.1 dB of 0 dBTP while its sample peak is -3.01 dB;
limiter off = pure delay; limiter keeps a band-limited over-full-scale signal under the ceiling (+0.1 dB, the detector
accuracy); pause, reset and Reset state; input gain and filters; bar meters and overload counter; history. All at 44.1
and 96 kHz.
