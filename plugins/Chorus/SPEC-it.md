[English](SPEC.md) | **Italiano**

# Officina Chorus (`Ochr`)

Chorus ed ensemble costruiti su linee di ritardo modulate. In modalità Chorus ci sono da una a quattro voci distribuite nel campo stereo; in modalità Ensemble tre prese, ciascuna mossa da una sinusoide lenta e da una veloce e leggera, per il movimento spesso delle string machine. Il segnale elaborato ha un taglio dei bassi e un passa-basso di tono. Nessuna latenza.

## Parametri

Id in `src/ChorusIds.h`. Default fra parentesi.

- `mode`: Chorus / Ensemble [Chorus].
- `voices` 1..4, intero [2]. Ignorato in Ensemble (la manopola è disabilitata).
- `rate` 0,05..8 Hz, logaritmico [0,6].
- `depth` 0..100 % [40].
- `delay` 2..30 ms, ritardo centrale delle voci [10].
- `width` 0..100 % [100]: apertura delle voci nel campo stereo e sfasamento fra i canali.
- `lowCut` 20..500 Hz, logaritmico [100]: passa-alto a 12 dB/ottava solo sul segnale elaborato.
- `tone` 1..20 kHz, logaritmico [12 kHz]: passa-basso a 6 dB/ottava solo sul segnale elaborato.
- `mix` 0..100 % [50]; `outGain` -24..+12 dB [0].
- Più `mono` e il `bypass` dell'host. Indicatori (non parametri): ingresso L/R, uscita L/R.

Preset: Default, Slow And Wide, Subtle Vocal, Twelve Strings, Ensemble, Dense Ensemble, Mono Safe.

## DSP

Per ogni canale una linea di ritardo frazionaria Hermite (stato in double). Ritardo di una presa: `delay(t) = delay + A sin (fase)`, con l'ampiezza di modulazione

`A (ms) = depth/100 * min (5, 0,9 (delay - 0,5)) / max (1, rate)`

così l'escursione non raggiunge mai l'inizio della linea e le velocità alte non stonano. Deviazione di intonazione di picco di una presa modulata da una sinusoide: `2 pi * rate * A(s)` (come frazione della frequenza; 3,1 % a 1 Hz, depth 100 %, delay 10 ms). Sopra 1 Hz la deviazione resta costante perché A scende come 1/rate.

**Chorus.** La voce k di N ha fase `k/N`; il canale destro è sfasato di `0,25 * width` cicli. Le voci sono distribuite in pan da -width a +width (una voce sola resta al centro) con una legge di bilanciamento a guadagno unitario al centro. La somma elaborata è divisa per `sqrt (N)`. A width 0 sinistro e destro sono identici con un ingresso mono.

**Ensemble.** Tre prese con fasi 0, 1/3, 2/3. Ogni presa si muove con `(sin (lenta) + 0,12 sin (veloce)) / 1,12`: la sinusoide lenta va a `rate`, quella veloce a `8,7 * rate` limitata a 7 Hz. Il canale destro usa le fasi ruotate di `width / 6` cicli. Le prese sono distribuite in pan come tre voci chorus. La componente veloce aggiunge fino a `2 pi * 7 * 0,12 * A` alla deviazione.

**Percorso elaborato.** Prese -> passa-alto (`lowCut`) -> passa-basso a un polo (`tone`) -> mix. Legge del mix: `dry = cos (mix pi/2)`, `wet = sin (mix pi/2)`: a mix 0 l'uscita è una copia esatta dell'ingresso (identica bit per bit con guadagno di uscita 0 dB) e a mix 100 c'è solo il segnale elaborato; al centro i due valgono -3 dB ciascuno (potenza costante).

**Smussamento.** Delay, depth, rate, width e le fasi delle voci scorrono in 100 ms (l'intonazione si sposta un po' mentre scorrono, senza click); mix, guadagno di uscita, filtri e guadagni delle voci in 20 ms. Cambiando `mode` il segnale elaborato sfuma verso zero (15 ms), si cambia e risale (15 ms). Cambiando `voices` le voci entrano o escono in dissolvenza mentre le fasi delle altre scorrono verso le nuove posizioni. Il risultato non dipende dalla dimensione del blocco (i coefficienti dei filtri si aggiornano ogni 16 campioni contati dall'inizio).

`mono`: l'ingresso è sommato (L+R)/2, elaborato una sola volta con tutte le voci allo stesso guadagno e copiato su entrambe le uscite. Un ingresso non finito è sostituito da 0; se il percorso elaborato diventasse non finito lo stato viene azzerato e il blocco è muto. L'uscita è limitata a +-32.

## Latenza

0 campioni a ogni frequenza di campionamento. Il segnale diretto non viene mai ritardato, quindi non serve alcun allineamento.

## Limiti noti

- La vista nell'editor disegna le curve di ritardo dai parametri; i punti seguono la vera fase dell'LFO e, in Ensemble, la sinusoide veloce del disegno è agganciata a quella reale solo in modo approssimato.
- A mix 50 % con width 100 % la somma in mono presenta buchi a pettine (segnale diretto contro copia ritardata); il test della somma in mono accetta al massimo 6 dB di scostamento di ogni banda di terzo d'ottava dalla tendenza mediana, per ogni preset di fabbrica. Per materiale spesso sommato in mono usare `width` e `mix` più bassi, oppure il preset Mono Safe.
- Le variazioni di delay o rate piegano l'intonazione del segnale elaborato mentre scorrono.
