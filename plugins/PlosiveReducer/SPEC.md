<details open>
<summary><b>EN English</b></summary>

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

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Plosive Reducer (`Odpl`)

Riduce i colpi bassi delle "p" e delle "b" su un microfono. Tocca solo la banda bassa e solo finché dura il colpo; tutto il resto passa intatto (l'uscita è l'ingresso ritardato di 30 ms, campione per campione, ogni volta che non si riduce nulla).

## Parametri

Id in `src/PlosiveReducerIds.h`. Default fra parentesi.

- `sensitivity` 0..100 % [50]; 0 non scatta mai. Valori alti reagiscono a colpi più deboli.
- `reduction` 0..30 dB [18]: la riduzione massima della banda bassa.
- `frequency` 60..300 Hz, logaritmica [150]: lo spigolo della banda bassa (circa -6 dB lì, circa -0,1 dB a un terzo).
- `recovery` 20..300 ms [80]: quanto in fretta torna il guadagno dopo un colpo.
- `monitor`: Result / Removed [Result] (Risultato / Rimosso). Rimosso è ciò che è stato tolto dal segnale.
- `outGain` -24..+12 dB [0].
- Più `mono` e il `bypass` dell'host. Indicatori (non parametri): ingresso L/R, uscita L/R, livello della banda bassa, riduzione, segnale di colpo.

## DSP

Tutto lo stato è in double. L'ingresso è ripulito (NaN/Inf a 0, limite +-1000), il mono è la media `(L+R)/2` elaborata una volta e copiata, l'uscita è limitata a +-32.

**Banda bassa.** A fase lineare, costruita con medie mobili (O(1) per campione): un box di lunghezza `M = max (2, round (0.443 fs / frequency))`, `H = box^2` (ritardo `M - 1`), banda bassa rinforzata `3 H^2 - 2 H^3` (sei box in catena; la presa `H^2` è ritardata di `M - 1` perché i due rami si allineino). Ritardo totale `3 (M - 1)`. Le somme correnti sono ricalcolate esattamente ogni `M` campioni, quindi gli errori di arrotondamento non si accumulano. La banda bassa è ritardata in modo da allinearsi con l'ingresso ritardato della latenza fissa.

**Uscita.** `Result = xd - (1 - g) low`, `Removed = (1 - g) low`, con `xd` l'ingresso ritardato della latenza e `g` il guadagno lineare della banda bassa. Quando `g` vale esattamente 1 il risultato è esattamente `xd` (identico bit per bit). Il cambio di ascolto e il guadagno d'uscita sono addolciti (10 ms e 20 ms).

**Rilevatore (con anticipo).** Lavora sull'ingresso non ritardato, i due canali insieme (la maggiore delle due potenze). Un passa-basso Butterworth causale del 4° ordine a 0,65 x `frequency` (ripido e basso, per lasciare fuori la fondamentale della voce) dà gli inviluppi bassi, una banda 2,5 x `frequency` .. 5 kHz (passa-alto e passa-basso del 2° ordine) dà quelli alti. Ciascuno ha un inviluppo di potenza veloce (4 ms) e uno lento (salita 200 ms, discesa 100 ms). `Lf, Ls, Hf, Hs` sono i quattro livelli in dB di potenza (una sinusoide a fondo scala vale -3 dB). `rise = Lf - max (Ls, -60)`, `riseHigh = Hf - max (Hs, -70)`.
Un colpo parte quando `Lf > -45`, `rise > 24 - 0.18 sensitivity`, `rise - riseHigh > 6` e `Lf - Hf > 3` (salita della banda bassa nettamente maggiore di quella della banda alta, e segnale dominato dai bassi). Finisce quando `rise < 3`, così una nota bassa tenuta si rilascia da sola man mano che il livello lento la raggiunge. Con sensibilità 0 non parte mai. I filtri del rilevatore seguono `frequency` con uno scorrimento di 20 ms. Altre due condizioni proteggono i suoni normali: `Lf` deve superare il livello del programma (media di 3 s della potenza totale, ferma nelle pause) `+ 6 - 0,18 sensitivity` dB, così un suono basso e mormorato dopo una pausa non viene toccato; e `riseHigh` conserva il suo picco per 25 ms, così il colpo iniziale di un tamburo conta ancora quando arriva la sua parte bassa.
Finché un colpo è attivo la riduzione voluta è `min (reduction, amount)` dB con `amount = Lf - max (Ls', -60)`, dove `Ls'` è il livello lento di 25 ms prima (vedi Limiti noti). Il guadagno in dB la segue con un attacco a un polo di 3 ms e un rilascio a un polo di `recovery`; sotto 0,01 dB scatta esattamente a 1.

**Anticipo.** Il campione d'uscita al tempo T è l'ingresso del tempo T - 30 ms, ed è moltiplicato per il guadagno calcolato dal rilevatore al tempo T - 18 ms, cioè 12 ms dopo l'arrivo di quel campione. Così il guadagno è già sceso quando l'inizio del colpo arriva all'uscita, anche se il rilevatore ha bisogno di qualche millisecondo per accorgersene.

**Cambi di frequenza.** Il nuovo filtro della banda bassa è preparato dalla storia dell'ingresso memorizzata (quindi è esattamente il filtro che girava da sempre) e sfumato linearmente con il vecchio in 30 ms, che una riduzione sia in corso o no. Si accetta al massimo un cambio ogni 30 ms. Uno scorrimento di `frequency` non fa mai ripartire un filtro dal silenzio.

## Latenza

Fissa, `round (0.030 fs)` campioni (1323 a 44,1 kHz, 2880 a 96 kHz), comunicata con `setLatencySamples`. Il bypass dell'host ritarda il segnale pulito della stessa quantità.

## GUI

Dimensione base 560 x 320, colore #C98F6B. A sinistra il pannello IN (indicatore), il pannello storico (circa 4 s del livello della banda bassa come linea e della riduzione come barre appese in alto, 30 valori al secondo) con la spia "Botto", il pannello dei controlli con Sensibilità, la grande manopola Riduzione, Frequenza e Recupero, a destra il pannello USCITA con l'indicatore, il guadagno d'uscita e il selettore Ascolta (Risultato / Rimosso). Testi in inglese e italiano.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/plosivereducer_tests.cpp`), i valori sono stampati. Banda bassa: guadagno unitario in continua, simmetria esatta e picco a `3 (M - 1)` per vari `M`, circa -6 dB alla frequenza scelta, sotto -40 dB a 400 Hz; un colpo sintetico (burst a 70 Hz in decadimento, 60 ms, picco -8 dBFS) su una voce sintetica (12 armoniche di 140 Hz, ampiezze tipo formanti, picco -20 dBFS) con le impostazioni di default: energia del colpo in 40..110 Hz giù di almeno 12 dB, livello sopra 400 Hz cambiato meno di 0,5 dB; un tono stabile a 80 Hz cambiato meno di 1,5 dB in ogni finestra di 50 ms dopo 400 ms; una cassa sintetica (click a larga banda di 4 ms e decadimento a 60 Hz) cambiata meno di 1,5 dB in energia; sensibilità 0, riduzione 0 e rumore basso danno un ingresso ritardato esatto (null sotto -200 dB); il guadagno torna esattamente a 1 dopo un colpo; ordine delle sensibilità su un colpo debole; latenza esatta e picco dell'impulso su di essa per varie frequenze; la sfumatura di frequenza è uguale al filtro stabile dopo la sfumatura (preparato) e resta nel limite di una miscela lineare mentre dura; nessun click quando `frequency` salta o scorre durante una riduzione; Result + Removed uguale all'ingresso ritardato; guadagno d'uscita; indipendenza dalla dimensione del blocco (1, misto, 8192: null sotto -200 dB); un colpo in un solo canale riduce entrambi; ingresso non finito; fuzz, salvataggio dello stato, interruttore mono (anche con un colpo), bypass, traduzioni, testo dei parametri, preset, rendering dell'editor (anche con lo storico pieno).

## Limiti noti

- Scostamento dal progetto: la quantità di riduzione è misurata rispetto al livello lento di 25 ms prima, non a quello attuale. Con il livello attuale il colpo stesso alza l'inviluppo lento (salita 200 ms) in pochi millisecondi e la quantità si ferma a circa 11 dB, il che dà solo circa 8..11 dB di riduzione sul colpo di prova (stima con una simulazione offline del rilevatore, non misurata nel plugin); con il livello ritardato il plugin misura circa 14,6 dB con le impostazioni di default. Inizio e fine del colpo usano il livello attuale, come nel progetto.
- Il materiale di prova è sintetico. Con voci a -20 dBFS RMS (fondamentale a 100, 140, 220 Hz) un colpo a -5 dBFS cala di circa 15 dB con i valori iniziali.
- Un evento a bassa frequenza abbastanza a larga banda (una cassa con un click forte) è lasciato in pace con la sensibilità di default (misurato: variazione 0,000 dB), ma (simulazione offline) con sensibilità 70 o più una cassa può ancora far partire il rilevatore: una volta partito un colpo dura finché il suo livello è entro 3 dB dal livello lento.
- La riduzione agisce su una coppia collegata: un colpo in un canale abbassa entrambi. La banda bassa è la stessa per i due canali (nessuna riduzione per canale).
- Il guadagno è già sceso quando l'inizio del colpo arriva all'uscita, quindi si abbassa anche la banda bassa del materiale che lo precede di pochi millisecondi.
- La latenza di 30 ms è fissa, qualunque siano le impostazioni.

I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
