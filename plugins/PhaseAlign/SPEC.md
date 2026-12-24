**English** | [Italiano](SPEC-it.md)

# Officina Phase Align (`Opal`, Fx|Utility)

Phase and time alignment for multi-mic recordings and sub/top systems. Stereo in/out plus an optional stereo sidechain
input, with the suite-wide `mono` and `bypass` parameters. No latency. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `mode` | Align, Sub/Top | Align | |
| `monitor` | A, B, Sum, Difference | Sum | Sum = (A+B)/2, Difference = (A-B)/2 |
| `capture` | bool | off | records 2 s of A and B; the editor then runs the analysis and switches it off |
| `aPhaseFlip`, `bPhaseFlip` | bool | off | polarity inversion of the path |
| `aGain`, `bGain` | -24 .. +24 dB | 0 | |
| `aDelay`, `bDelay` | -10 .. +50 ms | 0 | rounded to whole samples; the smaller (negative) one is realised by delaying the other path |
| `aApType1/2`, `bApType1/2` | Off, 1st order, 2nd order, Shelf | Off | two allpass sections per path |
| `aApFreq1/2`, `bApFreq1/2` | 20 .. 20000 Hz | 200 / 1000 | |
| `aApQ1/2`, `bApQ1/2` | 0.3 .. 8 | 0.71 | 2nd order: allpass Q. Shelf: spread, the two poles sit at f/(1+Q) and f*(1+Q) |
| `xover` | 40 .. 200 Hz | 100 | Sub/Top split, 4th-order Linkwitz-Riley (low + high sum to an allpass) |
| `subLink` | bool | on | right side follows the left side |
| `subPhaseL/R` | bool | off | polarity of the sub band |
| `subDelayL/R` | 0 .. 20 ms | 0 | |
| `subGainL/R` | -24 .. +12 dB | 0 | |
| `soloTops`, `soloSubs` | bool | off | listen to one band (both on = full signal) |

## Behaviour

- Align: A = main input, B = sidechain input when it is enabled (in LV2: once it
  has carried a signal, since LV2 cannot tell an unconnected sidechain from silence), otherwise A = left and B = right channel of the main
  input (the monitor signal is then sent to both outputs). Per path: gain and polarity, two allpass sections, delay.
  Allpass sections have exactly unity magnitude (1st order, RBJ 2nd order, shelf = two 1st-order sections).
- Negative delay: the earliest path never goes below zero; if the smaller delay is negative, both paths are delayed by its
  absolute value, so only the relative timing matters and the plugin adds no latency.
- Capture: after 2 s the editor computes the FFT cross-correlation of A and B over lags -10 .. +50 ms. The result is the
  delay to apply on A (positive when B arrives later), the normalised correlation (sign = polarity) and a waveform
  overlay with B shifted by the suggestion. Apply sets `aDelay`, clears `bDelay` and flips B if the correlation is negative.
- Sub/Top: input split per channel with the Linkwitz-Riley crossover; the sub band gets polarity, gain and delay.
- Non-finite input samples become 0. Output is bounded to +/-32.

## Presets
Default, Polarity Check, Close and Room Mic, Top and Bottom Mic, Difference View, Sub Top 80 Hz, Sub Top 120 Hz Flip, Phase Rotation.

## Tests
Shared checks (fuzz with and without sidechain, state, mono, bypass, translations, parameter text, presets, editor) and:
capture finds a 37-sample lag (+-1) and the polarity, negative lag; allpass sections keep magnitude within +-0.01 dB
and invert a 2nd-order allpass at its frequency; sample-accurate delays and the negative-delay rule; sum/difference
cancellation; Sub/Top response flat within +-0.05 dB; solo isolation (> 45 dB); sub polarity. All at 44.1 and 96 kHz.
