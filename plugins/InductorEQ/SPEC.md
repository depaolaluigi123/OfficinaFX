**English** | [Italiano](SPEC-it.md)

# Officina Inductor EQ (`Oinq`, Fx|EQ)

Four EQ models behind one model selector, with an optional preamp stage. Rust-coloured GUI (820 x 500).

## Models (`model`)
| Model | Controls |
|---|---|
| Three-band | `hpf3`, `lf3Freq`/`lf3Gain` (shelf, Q 0.6), `mf3Freq`/`mf3Gain` (bell, Q 1.4), `hf3Gain` (shelf at 12 kHz) |
| Four-band | `hpf4`, `lf4*` (shelf), `lmf4*`, `hmf4*` (bells, Q 0.8 or 2.5 with `lmf4HiQ`/`hmf4HiQ`), `hf4Gain` (shelf), `lpf4` |
| Mastering | three bands bass `mb*`, treble `mt*`, top `mx*`, each with `Freq`, gain A `Gain` and gain B `GainB`, `Width` (narrow, medium, wide) and `Bell` (shelf or bell); `stereoMode` Linked / L,R / M,S decides what A and B address |
| Tube shelf | `tlFreq` with `tlBoost` and `tlCut` (cut shelf sits at 2.5 x the boost corner, so a boost and a cut at the same frequency give a lift with a dip above it), `tmFreq`/`tmGain` bell, `thFreq`/`thGain` high shelf |

Common: `preampDrive` and `preampOn` (anti-aliased saturation with low-frequency emphasis, zero latency), `inGain`,
`outGain`, `phase`, `noise` (very quiet hiss), `stereoMode` for the mastering model, `mono`, host `bypass`.
Frequency selectors are list indices (float parameters with step 1) shown as frequencies.

## DSP notes
Same fitted-biquad design as the other EQs in the suite (within 0.5 dB of the analog prototype up to 0.9 x Nyquist).
The saturation uses first-order anti-derivative anti-aliasing instead of oversampling.

## Tests
Shared checks plus: shapes of each model, tube boost/cut interaction (dip above the boost), mastering stereo modes
(Linked, L, R, M, S), width mapping, drive distorts lows more than highs, high-frequency accuracy, flat null.

## Presets
Default and seven factory presets (all four models represented).
