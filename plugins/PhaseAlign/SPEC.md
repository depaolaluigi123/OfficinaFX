<details open>
<summary><b>EN English</b></summary>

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

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Phase Align (`Opal`, Fx|Utility)

Allineamento di fase e di tempo per registrazioni multi-microfono e sistemi sub/alti. Ingresso/uscita stereo più un
ingresso sidechain stereo opzionale, con i parametri `mono` e `bypass` comuni a tutta la suite. Nessuna latenza. DSP
originale basato su tecniche pubbliche.

## Parametri

| ID | Intervallo | Predefinito | Note |
|---|---|---|---|
| `mode` | Align, Sub/Top | Align | |
| `monitor` | A, B, Sum, Difference | Sum | Somma = (A+B)/2, Differenza = (A-B)/2 |
| `capture` | bool | off | registra 2 s di A e B; l'editor esegue l'analisi e lo riporta a off |
| `aPhaseFlip`, `bPhaseFlip` | bool | off | inversione di polarità del percorso |
| `aGain`, `bGain` | -24 .. +24 dB | 0 | |
| `aDelay`, `bDelay` | -10 .. +50 ms | 0 | arrotondato al campione; il valore più basso (negativo) è realizzato ritardando l'altro percorso |
| `aApType1/2`, `bApType1/2` | Off, 1° ordine, 2° ordine, Shelf | Off | due sezioni passa-tutto per percorso |
| `aApFreq1/2`, `bApFreq1/2` | 20 .. 20000 Hz | 200 / 1000 | |
| `aApQ1/2`, `bApQ1/2` | 0.3 .. 8 | 0.71 | 2° ordine: Q del passa-tutto. Shelf: apertura, i due poli stanno a f/(1+Q) e f*(1+Q) |
| `xover` | 40 .. 200 Hz | 100 | divisione Sub/Top, Linkwitz-Riley del 4° ordine (basso + alto danno un passa-tutto) |
| `subLink` | bool | on | il lato destro segue il sinistro |
| `subPhaseL/R` | bool | off | polarità della banda sub |
| `subDelayL/R` | 0 .. 20 ms | 0 | |
| `subGainL/R` | -24 .. +12 dB | 0 | |
| `soloTops`, `soloSubs` | bool | off | ascolta una sola banda (entrambi attivi = segnale completo) |

## Comportamento

- Align: A = ingresso principale, B = ingresso sidechain se attivo (in LV2: dopo che ha
  portato un segnale, perché LV2 non distingue un sidechain non collegato dal silenzio), altrimenti A = canale sinistro e B = canale destro
  dell'ingresso principale (il segnale di ascolto va su entrambe le uscite). Per percorso: guadagno e polarità, due
  sezioni passa-tutto, ritardo. Le sezioni passa-tutto hanno modulo esattamente unitario (1° ordine, 2° ordine RBJ,
  shelf = due sezioni del 1° ordine).
- Ritardo negativo: il percorso più anticipato non scende mai sotto zero; se il ritardo minore è negativo, entrambi i
  percorsi vengono ritardati del suo valore assoluto, quindi conta solo il tempo relativo e il plugin non introduce latenza.
- Cattura: dopo 2 s l'editor calcola la cross-correlazione (FFT) fra A e B per ritardi da -10 a +50 ms. Il risultato è il
  ritardo da applicare ad A (positivo se B arriva dopo), la correlazione normalizzata (il segno indica la polarità) e una
  sovrapposizione delle forme d'onda con B spostato del valore suggerito. Applica imposta `aDelay`, azzera `bDelay` e
  inverte B se la correlazione è negativa.
- Sub/Top: ingresso diviso per canale con il crossover Linkwitz-Riley; la banda sub ha polarità, guadagno e ritardo.
- I campioni non finiti in ingresso diventano 0. L'uscita è limitata a +/-32.

## Preset
Default, Polarity Check, Close and Room Mic, Top and Bottom Mic, Difference View, Sub Top 80 Hz, Sub Top 120 Hz Flip, Phase Rotation.

## Test
Controlli comuni (fuzz con e senza sidechain, stato, mono, bypass, traduzioni, testo dei parametri, preset, editor) e:
la cattura trova un ritardo di 37 campioni (+-1) e la polarità, ritardo negativo; le sezioni passa-tutto mantengono il
modulo entro +-0,01 dB e un passa-tutto del 2° ordine inverte alla sua frequenza; ritardi al campione e regola del
ritardo negativo; cancellazione somma/differenza; risposta Sub/Top piatta entro +-0,05 dB; isolamento dei solo (> 45 dB);
polarità del sub. Tutti a 44,1 e 96 kHz.

</details>
