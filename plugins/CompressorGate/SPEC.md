<details open>
<summary><b>EN English</b></summary>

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

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Compressor Gate — specifica

Compressore + gate/expander stereo con filtro sul sidechain, modalità "split" (dinamica su una sola banda,
utile per ridurre le sibilanti) e ingresso sidechain esterno. Un solo plugin (niente varianti separate
comp / gate / sc / mono).

Codice plugin JUCE: `PLUGIN_CODE Ocmp`, `PLUGIN_MANUFACTURER_CODE Ofxs`, nome prodotto `Officina Compressor Gate`,
azienda `OfficinaFX`. Categoria VST3 `Fx|Dynamics`.

## Bus
- Main: stereo in / stereo out.
- Sidechain: stereo in, opzionale (disattivabile). Se il parametro `scSource = External` ma l'host non
  fornisce il bus o è disattivato, si usa l'ingresso principale.

## Flusso del segnale
```
in ─► input trim (L,R) ─► [mono sum se mono] ─┬─► lookahead delay ─► gain ─► mix dry/wet ─► output gain ─► out
                                              │                       ▲
sidechain (int/ext) ─► key routing ─► SC filter (se mode≠Wideband) ─► detector ─► gate computer ─┐
                                                                                   comp computer ─┴─► ballistics ─► gain
```
- Il dry per il mix va ritardato della stessa latenza del lookahead (nessun effetto comb).
- **Modalità filtro (`filterMode`)**
  - `Wideband`: il detector vede il sidechain non filtrato; il gain si applica a tutto il segnale.
  - `Sidechain`: il detector vede il sidechain filtrato; il gain si applica a tutto il segnale.
  - `Split`: il detector vede il sidechain filtrato; il gain si applica **solo alla banda filtrata**:
    `out = (x − f(x)) + g · f(x)` dove `f` è lo stesso filtro applicato all'audio (istanza separata).
    Con `g = 1` l'uscita deve essere identica all'ingresso (test di null).
- **Key routing (`keyMode`)**: `Linked` (detector = max(|L|,|R|), stesso gain su entrambi i canali),
  `Left` (il canale L comanda entrambi), `Right`, `Dual` (due detector e due gain indipendenti).
- **Listen**: se attivo, in uscita si sente il segnale del sidechain filtrato (per regolare il filtro).

## Parametri (ID stabili: non cambiarli mai dopo il rilascio)

| ID | Nome | Range | Default | Note |
|---|---|---|---|---|
| `inGainL` | Input L | −24 … +12 dB | 0 | |
| `inGainR` | Input R | −24 … +12 dB | 0 | |
| `compOn` | Compressor | bool | true | |
| `threshold` | Threshold | −80 … 0 dB | −18 | |
| `ratio` | Ratio | 0.5 … 50 (skew logaritmico; 50 mostrato come "∞") | 3 | <1 = espansione verso l'alto sopra soglia |
| `knee` | Knee | 0 … 24 dB | 6 | knee morbido quadratico |
| `attack` | Attack | 0.05 … 500 ms (log) | 5 | |
| `release` | Release | 5 … 5000 ms (log) | 120 | |
| `autoRelease` | Auto Release | 0 … 100 % | 0 | rilascio program-dependent, vedi sotto |
| `makeup` | Makeup | −24 … +36 dB | 0 | |
| `autoMakeup` | Auto Makeup | bool | false | compensa il guadagno perso a −12 dBFS (vedi sotto) |
| `gateOn` | Gate | bool | false | |
| `gateMode` | Gate Mode | Gate, Expander | Gate | |
| `gateOpen` | Open | −90 … 0 dB | −50 | |
| `gateClose` | Close | −90 … 0 dB | −56 | sempre forzato ≤ `gateOpen` (isteresi) |
| `gateRange` | Range | −90 … 0 dB | −40 | attenuazione massima (floor) |
| `expRatio` | Exp Ratio | 1 … 10 | 2 | solo modalità Expander |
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
| `lookahead` | Lookahead | bool | false | 2 ms fissi; latenza riportata all'host |
| `detector` | Detector | Peak, RMS | Peak | RMS con finestra 10 ms |
| `mix` | Mix | 0 … 100 % | 100 | |
| `outGain` | Output | −24 … +24 dB | 0 | |
| `mono` | Mono | bool | false | comune a tutta la suite |

Tutti i parametri continui vanno smussati (gain lineare ~20 ms, frequenza/Q del filtro ~30 ms con
ricalcolo coefficienti ogni 32 campioni al massimo).

## DSP dettagliato
1. **Detector** (in dB, pavimento −200): Peak = inseguitore di `|x|` con attacco istantaneo e
   decadimento esponenziale di 20 ms (evita l'ondulazione del guadagno dentro ogni ciclo); RMS = media mobile esponenziale di `x²`
   con costante 10 ms, poi `10·log10`.
2. **Gain computer compressore** (dominio dB, soglia T, ratio R, knee W, livello x):
   - `x − T < −W/2` → 0
   - `|x − T| ≤ W/2` → `(1/R − 1) · (x − T + W/2)² / (2W)`
   - `x − T > W/2` → `(1/R − 1) · (x − T)`
   (con R = 50 trattare come ∞, cioè `1/R = 0`).
3. **Gate/Expander computer** (statico, con isteresi): stato `open` diventa vero quando il livello
   supera `gateOpen`, falso quando scende sotto `gateClose`; quando si chiude parte l'hold, finito l'hold
   l'attenuazione target è `gateRange` (Gate) oppure, in Expander,
   `max(gateRange, (1 − expRatio) · (gateOpen − x))` per x < gateOpen.
4. **Ballistics**: smoothing della riduzione di guadagno in dB con coefficienti
   `a = exp(−1 / (t · fs))`; si usa l'attacco quando la riduzione aumenta, il rilascio quando diminuisce.
   **Auto Release** (k = autoRelease/100): il rilascio effettivo è
   `release · (1 + 3k · min(1, durataCompressione / 1 s)) ` — più a lungo il segnale è stato compresso,
   più lento il rilascio (evita il pompaggio sui sustain, rilascio rapido sui transienti isolati).
   Gate: stesso schema con gateAttack (apertura) e gateRelease (chiusura).
5. **Gain totale** = `compGR + gateGR + makeup` (dB) → lineare.
   **Auto Makeup**: makeup aggiuntivo = `−compGainComputer(−12 dB) / 2` calcolato dai parametri statici
   (compensa metà della riduzione teorica a −12 dBFS, evita salti eccessivi).
6. **Lookahead**: delay di 2 ms (arrotondato a campioni) sul percorso audio e sul dry; `setLatencySamples`
   aggiornato in `prepareToPlay` e quando cambia il parametro.
7. **Mono**: se attivo, `m = (L+R)/2`, si elabora solo il canale L con keyMode forzato a `Left`,
   poi si copia su R.

## Metering (atomici, letti dalla GUI a 30 Hz)
Peak in L/R, peak out L/R, riduzione compressore (dB), riduzione gate (dB), stato gate aperto/chiuso,
livello del detector (dB) — per disegnare il punto di lavoro sulla curva.

## GUI (original, vedi docs/ARCHITECTURE.md per lo stile)
Dimensione base 860 × 500.
- Header comune della suite.
- Colonna sinistra: meter Input (L/R) e knob Input L/R.
- Centro in alto: **grafico della curva di trasferimento** (ingresso dB → uscita dB, −90…0) che combina
  gate/expander e compressore, con griglia ogni 10 dB, diagonale di riferimento tratteggiata e
  pallino animato sul livello del detector.
- Centro in basso: due righe di knob — riga "Compressor" (accento rame: Threshold, Ratio, Knee, Attack,
  Release, Auto Rel, Makeup + toggle Auto, On) e riga "Gate" (accento salvia: Open, Close, Range,
  Exp Ratio, Attack, Hold, Release + selettore Gate/Expander, On).
- Colonna destra: pannello "Sidechain" (SC Source, Key, Filter Mode, Type, Freq, Q, Listen, Detector,
  Lookahead), sotto i meter di riduzione (Comp, Gate) e Output (L/R) con knob Mix e Output.
- Tutti i controlli collegati con `SliderAttachment`/`ButtonAttachment`/`ComboBoxAttachment`.

## Preset di fabbrica (creati da noi)
- "Default"
- "Gentle Leveling" (thr −20, ratio 2, knee 12, att 10, rel 200, autoRel 50, autoMakeup)
- "Punchy Drums" (thr −16, ratio 4, knee 4, att 15, rel 80, mix 70)
- "Bus Glue" (thr −10, ratio 1.8, knee 10, att 25, rel 300, autoRel 60)
- "Brickwall-ish" (thr −6, ratio 50, knee 0, att 0.05, rel 50, lookahead on)
- "Sibilance Tamer" (Split, Band-pass 6500 Hz Q 2, thr −30, ratio 6, att 0.5, rel 60)
- "Noise Gate" (comp off, gate on, open −45, close −52, range −80, hold 40, rel 120)
- "Soft Expander" (comp off, gate Expander, open −40, ratio 2, range −30)

## Test obbligatori (tests/compressorgate_tests.cpp, eseguiti da CTest) — fs 44.1 e 96 kHz
1. **Trasparenza**: comp e gate off, mix 100, gain 0 → uscita == ingresso (diff max < 1e-6).
2. **Rapporto statico**: sinusoide 1 kHz a −10 dBFS, thr −20, ratio 4, knee 0, makeup 0 →
   dopo l'assestamento il livello d'uscita è −17.5 dB ± 0.3.
3. **Knee**: con knee 10 un ingresso esattamente sulla soglia ha riduzione 0.9375 dB ± 0.1 (ratio 4).
4. **Gate**: sinusoide −60 dBFS, gate on, open −40, range −40 → uscita ≈ −100 dB ± 1;
   sinusoide −20 dBFS → passa invariata (± 0.1 dB).
5. **Isteresi**: livello tra close e open dopo essere stato sopra open → gate resta aperto.
6. **Split null**: Split + BP 5 kHz, threshold 0 (nessuna riduzione) → null con l'ingresso < −90 dB.
7. **Mono**: mono on, L = sinusoide, R = silenzio → uscite L e R identiche.
8. **Lookahead/latenza**: latenza riportata = round(0.002·fs); con mix 50 e nessuna compressione
   l'uscita è l'ingresso ritardato esattamente della latenza (nessun comb).
9. **Robustezza**: silenzio, denormali, rumore a fondo scala, DC, impulsi; 2000 blocchi con parametri
   randomizzati ogni blocco e dimensioni di blocco variabili (1…4096) → nessun NaN/Inf, |y| < 64.
10. **Stato**: getStateInformation → setStateInformation su una nuova istanza ripristina tutti i parametri.
11. **Sidechain esterno**: segnale principale costante, sidechain con burst → la riduzione segue il sidechain.

</details>
