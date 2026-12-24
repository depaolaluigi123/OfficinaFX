[English](SPEC.md) | **Italiano**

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
