**English** | [Italiano](SPEC-it.md)

# Officina Reverb Reducer (`Odvb`)

Three-band reverb-tail reducer / enhancer. VST3 category Fx|Restoration, stereo, latency = one STFT frame (2048 samples up to 64 kHz, 4096 above; reported). GPLv3, original code from public techniques.

**Model.** Hann STFT, 75 % overlap. The late-reverberation power of each bin is predicted from the smoothed power `P_s` of the same bin `T_d` = 50 ms (a whole number of hops) earlier, decayed by the statistical exponential model: `R = rho * P_s(n - N_d)`, `rho = exp(-2 * delta * T_d)`, `delta = 3 ln10 / RT60`. `P_s` is smoothed in time (one pole, 0.5-0.8) and across +-2...10 bins (box average) from `smoothing`. A reverberant tail only decays, so the prediction is weighted by `w = clamp(2 (1 - q) / (1 - rho), 0, 1)` with `q = P_s(n) / P_s(n - N_d)`: stationary or rising energy (sustained notes, onsets) gets `w = 0` and is passed untouched. Direct gain `Gd = clamp(1 - rho * w * P_s(n - N_d) / P_s(n), 0.1, 1)` (Wiener-like, floor -20 dB), smoothed in time (attack 2-20 ms, instant for gains near 1; release 10-100 ms).

**Bands.** Crossovers `xoverLowMid` (80-1000 Hz, label EN "Low/Mid", IT "Basse/Medie") and `xoverMidHigh` (1-10 kHz, EN "Mid/High", IT "Medie/Alte") act on the bins through smooth weights (smoothstep over +-0.5 octave, sum 1). Per band: `reduce` 0-100 % (100 % = -30 dB on the reverberant component), `enhance` 0-100 % (100 % = +12 dB), `bandGain` -24...+12 dB. The reverberant component `(1 - Gd) X` is scaled by `gReduce * gEnhance` (so both together balance each other) and added to the direct component `Gd X`; the sum is scaled by the band gain. With all amounts 0 and gains 0 the output is the input delayed by the latency.

**Reverb time.** `reverbAuto` on: an envelope tracker finds energy onsets and, after each, fits a line to the dB envelope from 0.1 s after the peak until the next onset or until it has fallen 45 dB (at least 15 dB of fall and 8 points required); RT60 = 60 / slope, clamped to 0.2-6 s, averaged with the previous estimate (start value 0.8 s). Off: `reverbTime` 0.2-6 s. `listen`: Output, Reverb only (`(1 - Gd) X`), Direct only (`Gd X`). `outGain` -24...+24 dB. With `mono` the sum is processed.

Parameter ids are in `src/ReverbReducerIds.h`; all plugins also have `mono` and host `bypass`.

**Tests** (`tests/`, 44.1 and 96 kHz): shared checks; exact crossover labels in both languages; impulses every second with an RT60 = 1 s noise tail, reduce 100 %: tail energy 200-800 ms after the impulses drops at least 10 dB (spec) and the first 10 ms change at most 2 dB (spec); enhance 100 % raises the tail by at least 4 dB (spec); zero settings are a null (error below 1e-5 after latency compensation); sustained chords with 20 ms cross-fades keep every partial within 0.2 dB at default settings (theory: q = 1 gives gain 1); Reverb only + Direct only equals the input; Auto estimates RT60 = 1 s within +-30 %; latency is reported.
