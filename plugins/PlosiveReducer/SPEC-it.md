[English](SPEC.md) | **Italiano**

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
