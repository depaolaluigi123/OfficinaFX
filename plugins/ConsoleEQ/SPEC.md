**English** | [Italiano](SPEC-it.md)

# Officina Console EQ (`Ocnq`, Fx|EQ)

Four-band channel-strip EQ with high-pass and low-pass filters and two flavours. Brass-coloured GUI (800 x 480).

## Controls
| Id | Meaning |
|---|---|
| `flavour` | Gain-dependent Q (shelves overshoot slightly, bell Q narrows with gain) or Constant Q (shelf Q 0.6, constant bell Q) |
| `hpf` | High-pass, 15-350 Hz, 18 dB/oct (1st + 2nd order); "Off" below 15.7 Hz |
| `lpf` | Low-pass, 3-24 kHz, 12 dB/oct; "Off" at 23 kHz and above |
| `lfGain` `lfFreq` `lfBell` | Low band, +-16 dB, shelf or bell |
| `lmfGain` `lmfFreq` `lmfQ` `lmfDiv3` | Low-mid bell; `lmfDiv3` divides the frequency by 3 |
| `hmfGain` `hmfFreq` `hmfQ` `hmfMul3` | High-mid bell; `hmfMul3` multiplies the frequency by 3 |
| `hfGain` `hfFreq` `hfBell` | High band, shelf or bell |
| `eqIn` | EQ in/out (the four bands are cross-faded, the filters stay) |
| `phaseRev` | Polarity reverse |
| `outGain` `analog` | Output gain (+-20 dB) and a subtle saturation (anti-aliased, zero latency) |

Plus the suite-wide `mono` and host `bypass`.

## DSP notes
Biquad bands designed from their analog prototypes: bilinear below 1/16 of the sample rate, a log-magnitude fit above,
so bells and shelves stay within 0.5 dB of the prototype up to 0.9 x Nyquist at 44.1 and 96 kHz. Parameter changes glide
over about 12 ms. The saturation is first-order anti-derivative anti-aliased (no oversampling, no latency).

## Tests
Shared checks (fuzz, state round trip, mono, bypass, latency, translations, parameter text, presets, editor) plus: filter
slopes and corner frequencies, shelf overshoot (Gain-dependent Q 0.78 dB, Constant Q about 0), Q behaviour of both flavours, the
frequency range switches, high-frequency accuracy, flat null (< -120 dB), eqIn, polarity, analog.

## Presets
Default, plus six factory presets with our own values.
