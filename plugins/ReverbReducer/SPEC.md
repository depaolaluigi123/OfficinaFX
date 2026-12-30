<details open>
<summary><b>EN English</b></summary>

# Officina Reverb Reducer (`Odvb`)

Three-band reverb-tail reducer / enhancer. VST3 category Fx|Restoration, stereo, latency = one STFT frame (2048 samples up to 64 kHz, 4096 above; reported). GPLv3, original code from public techniques.

**Model.** Hann STFT, 75 % overlap. The late-reverberation power of each bin is predicted from the smoothed power `P_s` of the same bin `T_d` = 50 ms (a whole number of hops) earlier, decayed by the statistical exponential model: `R = rho * P_s(n - N_d)`, `rho = exp(-2 * delta * T_d)`, `delta = 3 ln10 / RT60`. `P_s` is smoothed in time (one pole, 0.5-0.8) and across +-2...10 bins (box average) from `smoothing`. A reverberant tail only decays, so the prediction is weighted by `w = clamp(2 (1 - q) / (1 - rho), 0, 1)` with `q = P_s(n) / P_s(n - N_d)`: stationary or rising energy (sustained notes, onsets) gets `w = 0` and is passed untouched. Direct gain `Gd = clamp(1 - rho * w * P_s(n - N_d) / P_s(n), 0.1, 1)` (Wiener-like, floor -20 dB), smoothed in time (attack 2-20 ms, instant for gains near 1; release 10-100 ms).

**Bands.** Crossovers `xoverLowMid` (80-1000 Hz, label EN "Low/Mid", IT "Basse/Medie") and `xoverMidHigh` (1-10 kHz, EN "Mid/High", IT "Medie/Alte") act on the bins through smooth weights (smoothstep over +-0.5 octave, sum 1). Per band: `reduce` 0-100 % (100 % = -30 dB on the reverberant component), `enhance` 0-100 % (100 % = +12 dB), `bandGain` -24...+12 dB. The reverberant component `(1 - Gd) X` is scaled by `gReduce * gEnhance` (so both together balance each other) and added to the direct component `Gd X`; the sum is scaled by the band gain. With all amounts 0 and gains 0 the output is the input delayed by the latency.

**Reverb time.** `reverbAuto` on: an envelope tracker finds energy onsets and, after each, fits a line to the dB envelope from 0.1 s after the peak until the next onset or until it has fallen 45 dB (at least 15 dB of fall and 8 points required); RT60 = 60 / slope, clamped to 0.2-6 s, averaged with the previous estimate (start value 0.8 s). Off: `reverbTime` 0.2-6 s. `listen`: Output, Reverb only (`(1 - Gd) X`), Direct only (`Gd X`). `outGain` -24...+24 dB. With `mono` the sum is processed.

Parameter ids are in `src/ReverbReducerIds.h`; all plugins also have `mono` and host `bypass`.

**Tests** (`tests/`, 44.1 and 96 kHz): shared checks; exact crossover labels in both languages; impulses every second with an RT60 = 1 s noise tail, reduce 100 %: tail energy 200-800 ms after the impulses drops at least 10 dB (spec) and the first 10 ms change at most 2 dB (spec); enhance 100 % raises the tail by at least 4 dB (spec); zero settings are a null (error below 1e-5 after latency compensation); sustained chords with 20 ms cross-fades keep every partial within 0.2 dB at default settings (theory: q = 1 gives gain 1); Reverb only + Direct only equals the input; Auto estimates RT60 = 1 s within +-30 %; latency is reported.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Reverb Reducer (`Odvb`)

Riduttore / enfatizzatore di code di riverbero a tre bande. Categoria VST3 Fx|Restoration, stereo, latenza pari a un frame STFT (2048 campioni fino a 64 kHz, 4096 oltre; comunicata). GPLv3, codice originale da tecniche pubbliche.

**Modello.** STFT di Hann, sovrapposizione 75 %. La potenza del riverbero tardo di ogni bin è predetta dalla potenza smussata `P_s` dello stesso bin `T_d` = 50 ms (un numero intero di hop) prima, attenuata dal modello statistico esponenziale: `R = rho * P_s(n - N_d)`, `rho = exp(-2 * delta * T_d)`, `delta = 3 ln10 / RT60`. `P_s` è smussata nel tempo (un polo, 0,5-0,8) e su +-2...10 bin (media a finestra) in base a `smoothing`. Una coda di riverbero può solo decadere, quindi la predizione è pesata con `w = clamp(2 (1 - q) / (1 - rho), 0, 1)` e `q = P_s(n) / P_s(n - N_d)`: energia stazionaria o crescente (note tenute, attacchi) ha `w = 0` e passa intatta. Guadagno diretto `Gd = clamp(1 - rho * w * P_s(n - N_d) / P_s(n), 0.1, 1)` (tipo Wiener, pavimento -20 dB), smussato nel tempo (attacco 2-20 ms, immediato per guadagni vicini a 1; rilascio 10-100 ms).

**Bande.** I crossover `xoverLowMid` (80-1000 Hz, etichetta EN "Low/Mid", IT "Basse/Medie") e `xoverMidHigh` (1-10 kHz, EN "Mid/High", IT "Medie/Alte") agiscono sui bin con pesi morbidi (smoothstep su +-0,5 ottave, somma 1). Per banda: `reduce` 0-100 % (100 % = -30 dB sulla componente riverberante), `enhance` 0-100 % (100 % = +12 dB), `bandGain` da -24 a +12 dB. La componente riverberante `(1 - Gd) X` è moltiplicata per `gReduce * gEnhance` (quindi i due si bilanciano) e sommata alla componente diretta `Gd X`; la somma è scalata dal guadagno di banda. Con tutte le quantità a 0 e i guadagni a 0 l'uscita è l'ingresso ritardato della latenza.

**Tempo di riverbero.** Con `reverbAuto` attivo un inseguitore dell'inviluppo trova gli attacchi di energia e, dopo ciascuno, adatta una retta all'inviluppo in dB da 0,1 s dopo il picco fino al successivo attacco o fino a una caduta di 45 dB (servono almeno 15 dB di caduta e 8 punti); RT60 = 60 / pendenza, limitato a 0,2-6 s, mediato con la stima precedente (valore iniziale 0,8 s). Spento: `reverbTime` 0,2-6 s. `listen`: Output, Reverb only (`(1 - Gd) X`), Direct only (`Gd X`). `outGain` da -24 a +24 dB. Con `mono` viene elaborata la somma.

Gli id dei parametri sono in `src/ReverbReducerIds.h`; tutti i plugin hanno anche `mono` e `bypass` dell'host.

**Test** (`tests/`, 44,1 e 96 kHz): controlli condivisi; etichette dei crossover esatte nelle due lingue; impulsi ogni secondo con coda di rumore RT60 = 1 s, reduce 100 %: l'energia della coda 200-800 ms dopo gli impulsi cala di almeno 10 dB (specifica) e i primi 10 ms cambiano al massimo 2 dB (specifica); enhance 100 % alza la coda di almeno 4 dB (specifica); impostazioni a zero sono un nullo (errore sotto 1e-5 a latenza compensata); accordi sostenuti con dissolvenze da 20 ms mantengono ogni parziale entro 0,2 dB alle impostazioni predefinite (teoria: q = 1 dà guadagno 1); Reverb only + Direct only dà l'ingresso; Auto stima RT60 = 1 s entro +-30 %; la latenza è comunicata.

</details>
