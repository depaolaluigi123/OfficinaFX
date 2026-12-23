**English** | [Italiano](SPEC-it.md)

# Officina Passive EQ (`Opsq`, Fx|EQ)

Passive-style program EQ plus a mid-range section, with interacting boost and cut and an optional tube make-up
stage. Olive-coloured rack GUI (880 x 480) with engraved 0-10 scales.

## Controls
| Id | Meaning |
|---|---|
| `section` | Program, Mid or Both (inactive section glides to zero gain) |
| `lowFreq` | 20, 30, 60, 100 Hz |
| `lowBoost` `lowAtten` | 0-10 each; first-order shelves, 1.8 dB and 1.2 dB per unit. The cut shelf corner is 2.5 x the boost corner, so equal settings give a lift with a dip above it |
| `highFreq` | 3, 4, 5, 8, 10, 12, 16 kHz |
| `highBoost` `bandwidth` | 0-10 bell boost (1.6 dB/unit); bandwidth from sharp (Q 3) to broad (Q 0.5) |
| `highAttenFreq` `highAtten` | 5, 10, 20 kHz first-order high shelf cut, 1.2 dB/unit |
| `lmFreq` `lmPeak` | 200, 300, 500, 700, 1000 Hz; boost 1.2 dB/unit |
| `midFreq` `midDip` | 200, 300, 500, 700, 1k, 1.5k, 2k, 3k, 4k, 5k, 7k Hz; dip 1.2 dB/unit |
| `hmFreq` `hmPeak` | 1.5, 2, 3, 4, 5 kHz; boost 1.2 dB/unit |
| `tubeDrive` `gain` `inOn` | Asymmetric anti-aliased saturation (0-100 %), make-up gain +-18 dB, EQ in/out |

Plus `mono` and host `bypass`. Frequency selectors are step-1 float parameters shown as frequencies.

## DSP notes
Fitted-biquad design shared with the other EQs of the suite (within 0.5 dB of the analog prototype up to 0.9 x Nyquist).
The dial-to-dB laws are our own. Saturation: first-order anti-derivative anti-aliasing, zero latency.

## Tests
Shared checks plus: step lists, boost + cut at 60 Hz (lift below, dip of at least 1 dB between 100 and 300 Hz),
bandwidth, high attenuation, section selection, mid peaks, plugin matches design (0.05 dB) and prototype (0.6 dB),
tube drive, gain, EQ in, flat null (< -120 dB).

## Presets
Default and six factory presets.
