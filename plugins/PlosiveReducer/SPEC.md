**English** | [Italiano](SPEC-it.md)

# Officina Plosive Reducer (`Odpl`)

Reduces the low thumps of "p" and "b" sounds on a microphone. It touches only the low band and only while a thump lasts; everything else passes untouched (the output is the input delayed by 30 ms, sample for sample, whenever nothing is reduced).

## Parameters

Ids in `src/PlosiveReducerIds.h`. Defaults in brackets.

- `sensitivity` 0..100 % [50]; 0 never triggers. Higher values react to weaker thumps.
- `reduction` 0..30 dB [18]: the largest reduction of the low band.
- `frequency` 60..300 Hz, logarithmic [150]: the corner of the low band (about -6 dB there, about -0.1 dB at a third of it).
- `recovery` 20..300 ms [80]: how fast the gain comes back after a thump.
- `monitor`: Result / Removed [Result]. Removed is what was taken out of the signal.
- `outGain` -24..+12 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input L/R, output L/R, low-band level, reduction, thump flag.

## DSP

All state is in double. Input is cleaned (NaN/Inf to 0, clamp +-1000), mono is the average `(L+R)/2` processed once and copied, output is clamped to +-32.

**Low band.** Linear phase, built from running averages (O(1) per sample): a box of length `M = max (2, round (0.443 fs / frequency))`, `H = box^2` (delay `M - 1`), sharpened low band `3 H^2 - 2 H^3` (six boxes in a chain; the `H^2` tap is delayed by `M - 1` so both branches line up). Total delay `3 (M - 1)`. The running sums are recomputed exactly once every `M` samples, so rounding errors never accumulate. The low band is delayed so that it lines up with the input delayed by the fixed latency.

**Output.** `Result = xd - (1 - g) low`, `Removed = (1 - g) low`, with `xd` the input delayed by the latency and `g` the linear gain of the low band. When `g` is exactly 1 the result is exactly `xd` (bit exact). Monitor switching and output gain are smoothed (10 ms and 20 ms).

**Detector (look-ahead).** It works on the undelayed input, both channels together (the larger of the two powers). A causal 4th-order Butterworth low-pass at 0.65 x `frequency` (steep and low, to keep the fundamental of the voice out) gives the low envelopes, a band 2.5 x `frequency` .. 5 kHz (2nd-order high-pass and low-pass) gives the high ones. Each has a fast power envelope (4 ms) and a slow one (200 ms rise, 100 ms fall). `Lf, Ls, Hf, Hs` are the four levels in dB of power (a full-scale sine reads -3 dB). `rise = Lf - max (Ls, -60)`, `riseHigh = Hf - max (Hs, -70)`.
A thump starts when `Lf > -45`, `rise > 24 - 0.18 sensitivity`, `rise - riseHigh > 6` and `Lf - Hf > 3` (low-band rise clearly larger than the high-band rise, and a low-dominated signal). It ends when `rise < 3`, so a held low note releases by itself as the slow level catches up. Sensitivity 0 never starts one. The detector's filters follow `frequency` through a 20 ms glide. Two more conditions protect normal sound: `Lf` must exceed the programme level (3 s average of the total power, held in pauses) `+ 6 - 0.18 sensitivity` dB, so a murmured low sound after a pause is left alone; and `riseHigh` is held at its peak for 25 ms, so the click of a drum still counts when its low part arrives.
While a thump is active the wanted reduction is `min (reduction, amount)` dB with `amount = Lf - max (Ls', -60)`, where `Ls'` is the slow level as it was 25 ms earlier (see Known limits). The gain in dB follows it with a one-pole attack of 3 ms and a one-pole release of `recovery`; below 0.01 dB it snaps to exactly 1.

**Look-ahead.** The output sample at time T is the input of time T - 30 ms, and it is multiplied by the gain the detector computed at time T - 18 ms, i.e. 12 ms after that input sample arrived. So the gain is already down when the start of a thump reaches the output, even though the detector needs a few milliseconds to find it.

**Frequency changes.** The new low-band filter is primed from the stored input history (so it is exactly the filter that would have been running all along) and cross-faded linearly with the old one over 30 ms, whether or not a reduction is running. At most one change per 30 ms is taken up. A sweep of `frequency` never restarts a filter from silence.

## Latency

Fixed `round (0.030 fs)` samples (1323 at 44.1 kHz, 2880 at 96 kHz), reported with `setLatencySamples`. The host bypass delays the dry signal by the same amount.

## GUI

Base size 560 x 320, accent #C98F6B. Left panel IN (meter), history panel (about 4 s of low-band level as a line and reduction as bars hanging from the top, 30 values per second) with the "Thump" lamp, control panel with Sensitivity, the big Reduction knob, Frequency and Recovery, right panel OUTPUT with the meter, output gain and the Listen-to selector (Result / Removed). English and Italian texts.

## Tests

Run at 44.1 and 96 kHz (`tests/plosivereducer_tests.cpp`), values are printed. Low band: unit DC gain, exact symmetry and peak at `3 (M - 1)` for several `M`, about -6 dB at the chosen frequency, below -40 dB at 400 Hz; a synthetic thump (70 Hz decaying burst, 60 ms, -8 dBFS peak) over a synthetic voice (12 harmonics of 140 Hz, formant-like amplitudes, -20 dBFS peak) at default settings: thump energy in 40..110 Hz down at least 12 dB, level above 400 Hz changed less than 0.5 dB; a steady 80 Hz tone changed less than 1.5 dB at every 50 ms window after 400 ms; a synthetic kick (4 ms broadband click and a 60 Hz decay) changed less than 1.5 dB in energy; sensitivity 0, reduction 0 and quiet noise give an exact delayed input (null below -200 dB); the gain comes back to exactly 1 after a thump; sensitivity ordering on a weak thump; latency exact and the impulse peak sits at it for several frequencies; the frequency cross-fade equals the steady filter after the fade (primed) and stays inside the bound of a linear blend while it runs; no click when `frequency` jumps or sweeps during a reduction; Result + Removed equals the delayed input; output gain; block size independence (1, mixed, 8192: null below -200 dB); a thump in one channel reduces both; non-finite input; fuzz, state round trip, mono switch (also with a thump), bypass, translations, parameter text, presets, editor render (also with a filled history).

## Known limits

- Deviation from the design brief: the amount of reduction is measured against the slow level of 25 ms earlier, not the current one. With the current level the thump lifts the slow envelope (200 ms rise) within a few milliseconds and the amount stops at roughly 11 dB, which gives only about 8..11 dB of reduction on the test thump (estimated with an offline simulation of the detector, not measured in the plugin); with the delayed level the plugin measures about 14.6 dB at default settings. Start and end of a thump use the current level, as in the brief.
- Test material is synthetic. With voices at -20 dBFS RMS (fundamental 100, 140, 220 Hz) a -5 dBFS thump goes down by about 15 dB at default settings.
- A low-frequency event that is broadband enough (a kick with a strong click) is left alone at the default sensitivity (measured: 0.000 dB change), but (offline simulation) at sensitivity 70 and above a kick can still start the detector: once started a thump lasts until its level is within 3 dB of the slow level.
- Reduction acts on a linked pair: a thump in one channel lowers both. The low band is the same for the two channels (no per-channel reduction).
- The gain is already down when the start of the thump reaches the output, so the low band of material within a few milliseconds before it is lowered too.
- 30 ms of latency is fixed, whatever the settings.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.
