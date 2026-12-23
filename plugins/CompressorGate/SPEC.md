**English** | [Italiano](SPEC-it.md)

# Officina Compressor Gate — specification

Stereo compressor + gate/expander with a sidechain filter, a "split" mode (dynamics on a single band,
useful to reduce sibilance) and an external sidechain input. A single plugin (no separate
comp / gate / sc / mono variants).

JUCE plugin code: `PLUGIN_CODE Ocmp`, `PLUGIN_MANUFACTURER_CODE Ofxs`, product name `Officina Compressor Gate`,
company `OfficinaFX`. VST3 category `Fx|Dynamics`.

## Buses
- Main: stereo in / stereo out.
- Sidechain: stereo in, optional (can be disabled). If the `scSource = External` parameter is set but the host does not
  provide the bus or it is disabled, the main input is used.

## Signal flow
```
in ─► input trim (L,R) ─► [mono sum if mono] ─┬─► lookahead delay ─► gain ─► mix dry/wet ─► output gain ─► out
                                              │                       ▲
sidechain (int/ext) ─► key routing ─► SC filter (if mode≠Wideband) ─► detector ─► gate computer ─┐
                                                                                   comp computer ─┴─► ballistics ─► gain
```
- The dry signal for the mix must be delayed by the same latency as the lookahead (no comb effect).
- **Filter mode (`filterMode`)**
  - `Wideband`: the detector sees the unfiltered sidechain; the gain is applied to the whole signal.
  - `Sidechain`: the detector sees the filtered sidechain; the gain is applied to the whole signal.
  - `Split`: the detector sees the filtered sidechain; the gain is applied **only to the filtered band**:
    `out = (x − f(x)) + g · f(x)` where `f` is the same filter applied to the audio (separate instance).
    With `g = 1` the output must be identical to the input (null test).
- **Key routing (`keyMode`)**: `Linked` (detector = max(|L|,|R|), same gain on both channels),
  `Left` (the L channel drives both), `Right`, `Dual` (two independent detectors and two independent gains).
- **Listen**: when enabled, the output carries the filtered sidechain signal (to adjust the filter).

## Parameters (stable IDs: never change them after release)

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `inGainL` | Input L | −24 … +12 dB | 0 | |
| `inGainR` | Input R | −24 … +12 dB | 0 | |
| `compOn` | Compressor | bool | true | |
| `threshold` | Threshold | −80 … 0 dB | −18 | |
| `ratio` | Ratio | 0.5 … 50 (logarithmic skew; 50 displayed as "∞") | 3 | <1 = upward expansion above threshold |
| `knee` | Knee | 0 … 24 dB | 6 | quadratic soft knee |
| `attack` | Attack | 0.05 … 500 ms (log) | 5 | |
| `release` | Release | 5 … 5000 ms (log) | 120 | |
| `autoRelease` | Auto Release | 0 … 100 % | 0 | program-dependent release, see below |
| `makeup` | Makeup | −24 … +36 dB | 0 | |
| `autoMakeup` | Auto Makeup | bool | false | compensates the gain lost at −12 dBFS (see below) |
| `gateOn` | Gate | bool | false | |
| `gateMode` | Gate Mode | Gate, Expander | Gate | |
| `gateOpen` | Open | −90 … 0 dB | −50 | |
| `gateClose` | Close | −90 … 0 dB | −56 | always forced ≤ `gateOpen` (hysteresis) |
| `gateRange` | Range | −90 … 0 dB | −40 | maximum attenuation (floor) |
| `expRatio` | Exp Ratio | 1 … 10 | 2 | Expander mode only |
| `gateAttack` | Gate Attack | 0.05 … 100 ms (log) | 1 | |
| `gateHold` | Hold | 0 … 2000 ms | 20 | |
| `gateRelease` | Gate Release | 5 … 5000 ms (log) | 150 | |
| `filterMode` | SC Filter | Wideband, Sidechain, Split | Wideband | |
| `filterType` | Filter Type | Low-pass, High-pass, Band-pass, Notch | High-pass | |
| `filterFreq` | Freq | 20 … 20000 Hz (log) | 1000 | |
| `filterQ` | Q | 0.2 … 10 (log) | 0.707 | |
| `listen` | Listen | bool | false | |
| `scSource` | SC Source | Internal, External | Internal | |
| `keyMode` | Key | Linked, Left, Right, Dual | Linked | |
| `lookahead` | Lookahead | bool | false | fixed 2 ms; latency reported to the host |
| `detector` | Detector | Peak, RMS | Peak | RMS with 10 ms window |
| `mix` | Mix | 0 … 100 % | 100 | |
| `outGain` | Output | −24 … +24 dB | 0 | |
| `mono` | Mono | bool | false | common to the whole suite |

All continuous parameters must be smoothed (linear gain ~20 ms, filter frequency/Q ~30 ms with
coefficient recalculation at most every 32 samples).

## Detailed DSP
1. **Detector** (in dB, floor −200): Peak = tracker of `|x|` with instantaneous attack and
   20 ms exponential decay (avoids gain ripple within each cycle); RMS = exponential moving average of `x²`
   with a 10 ms constant, then `10·log10`.
2. **Compressor gain computer** (dB domain, threshold T, ratio R, knee W, level x):
   - `x − T < −W/2` → 0
   - `|x − T| ≤ W/2` → `(1/R − 1) · (x − T + W/2)² / (2W)`
   - `x − T > W/2` → `(1/R − 1) · (x − T)`
   (with R = 50 treat as ∞, i.e. `1/R = 0`).
3. **Gate/Expander computer** (static, with hysteresis): the `open` state becomes true when the level
   exceeds `gateOpen`, false when it falls below `gateClose`; when it closes the hold starts, and once the hold ends
   the target attenuation is `gateRange` (Gate) or, in Expander mode,
   `max(gateRange, (1 − expRatio) · (gateOpen − x))` for x < gateOpen.
4. **Ballistics**: smoothing of the gain reduction in dB with coefficients
   `a = exp(−1 / (t · fs))`; the attack is used when the reduction increases, the release when it decreases.
   **Auto Release** (k = autoRelease/100): the effective release is
   `release · (1 + 3k · min(1, compressionDuration / 1 s)) ` — the longer the signal has been compressed,
   the slower the release (avoids pumping on sustained sounds, fast release on isolated transients).
   Gate: same scheme with gateAttack (opening) and gateRelease (closing).
5. **Total gain** = `compGR + gateGR + makeup` (dB) → linear.
   **Auto Makeup**: additional makeup = `−compGainComputer(−12 dB) / 2` computed from the static parameters
   (compensates half of the theoretical reduction at −12 dBFS, avoids excessive jumps).
6. **Lookahead**: 2 ms delay (rounded to samples) on the audio path and on the dry; `setLatencySamples`
   updated in `prepareToPlay` and when the parameter changes.
7. **Mono**: when enabled, `m = (L+R)/2`, only the L channel is processed with keyMode forced to `Left`,
   then copied to R.

## Metering (atomics, read by the GUI at 30 Hz)
Peak in L/R, peak out L/R, compressor reduction (dB), gate reduction (dB), gate open/closed state,
detector level (dB) — to draw the operating point on the curve.

## GUI (original, see docs/ARCHITECTURE.md for the style)
Base size 860 × 500.
- Common suite header.
- Left column: Input meters (L/R) and Input L/R knobs.
- Top center: **transfer curve graph** (input dB → output dB, −90…0) combining
  gate/expander and compressor, with a grid every 10 dB, a dashed reference diagonal and
  an animated dot at the detector level.
- Bottom center: two rows of knobs — "Compressor" row (copper accent: Threshold, Ratio, Knee, Attack,
  Release, Auto Rel, Makeup + Auto toggle, On) and "Gate" row (sage accent: Open, Close, Range,
  Exp Ratio, Attack, Hold, Release + Gate/Expander selector, On).
- Right column: "Sidechain" panel (SC Source, Key, Filter Mode, Type, Freq, Q, Listen, Detector,
  Lookahead), below it the reduction meters (Comp, Gate) and Output (L/R) with Mix and Output knobs.
- All controls are connected with `SliderAttachment`/`ButtonAttachment`/`ComboBoxAttachment`.

## Factory presets (created by us)
- "Default"
- "Gentle Leveling" (thr −20, ratio 2, knee 12, att 10, rel 200, autoRel 50, autoMakeup)
- "Punchy Drums" (thr −16, ratio 4, knee 4, att 15, rel 80, mix 70)
- "Bus Glue" (thr −10, ratio 1.8, knee 10, att 25, rel 300, autoRel 60)
- "Brickwall-ish" (thr −6, ratio 50, knee 0, att 0.05, rel 50, lookahead on)
- "Sibilance Tamer" (Split, Band-pass 6500 Hz Q 2, thr −30, ratio 6, att 0.5, rel 60)
- "Noise Gate" (comp off, gate on, open −45, close −52, range −80, hold 40, rel 120)
- "Soft Expander" (comp off, gate Expander, open −40, ratio 2, range −30)

## Mandatory tests (tests/compressorgate_tests.cpp, run by CTest) — fs 44.1 and 96 kHz
1. **Transparency**: comp and gate off, mix 100, gain 0 → output == input (max diff < 1e-6).
2. **Static ratio**: 1 kHz sine at −10 dBFS, thr −20, ratio 4, knee 0, makeup 0 →
   after settling, the output level is −17.5 dB ± 0.3.
3. **Knee**: with knee 10 an input exactly at the threshold has a reduction of 0.9375 dB ± 0.1 (ratio 4).
4. **Gate**: −60 dBFS sine, gate on, open −40, range −40 → output ≈ −100 dB ± 1;
   −20 dBFS sine → passes unchanged (± 0.1 dB).
5. **Hysteresis**: level between close and open after having been above open → gate stays open.
6. **Split null**: Split + BP 5 kHz, threshold 0 (no reduction) → null against the input < −90 dB.
7. **Mono**: mono on, L = sine, R = silence → L and R outputs identical.
8. **Lookahead/latency**: reported latency = round(0.002·fs); with mix 50 and no compression
   the output is the input delayed by exactly the latency (no comb).
9. **Robustness**: silence, denormals, full-scale noise, DC, impulses; 2000 blocks with parameters
   randomized every block and variable block sizes (1…4096) → no NaN/Inf, |y| < 64.
10. **State**: getStateInformation → setStateInformation on a new instance restores all parameters.
11. **External sidechain**: constant main signal, sidechain with bursts → the reduction follows the sidechain.
