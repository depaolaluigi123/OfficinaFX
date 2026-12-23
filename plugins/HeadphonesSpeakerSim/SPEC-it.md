[English](SPEC.md) | **Italiano**

# Officina Headphones Speaker Sim (`Ohph`)

Aiuto all'ascolto: fa sembrare le cuffie due altoparlanti davanti a te. Toglilo o bypassalo prima di esportare o fare il bounce (nella finestra c'e' un promemoria).

## Parametri

Id in `src/HeadphonesSpeakerSimIds.h`. Valori predefiniti tra parentesi.

- `angle` 20..90 gradi [60]: angolo tra i due altoparlanti.
- `distance` 0.5..4 m [1.5]: distanza degli altoparlanti (regola il livello delle riflessioni).
- `room` 0..100 % [20]: prime riflessioni.
- `headSize` 7..11 cm [8.75]: raggio della testa.
- `bassTone` -6..+6 dB [0]: shelf basso a 120 Hz (Q 0.707) sul segnale elaborato.
- `amount` 0..100 % [100]: miscela con il segnale originale; 0 e' un null esatto.
- `check`: Stereo / Mono / Sides [Stereo]: Mono = solo centro, Sides = solo laterale come (S, -S). Applicato prima di tutto, quindi anche il segnale originale e' controllato.
- `outGain` -24..+24 dB [0].
- Piu' `mono` e il `bypass` dell'host. Indicatori (non parametri): ingresso e uscita L/R.

## DSP

Latenza 0. Stato in double, tutti i parametri smussati (circa 20 ms), valori di controllo aggiornati ogni 16 campioni contati dall'inizio del flusso (il risultato non dipende dalla dimensione del blocco).

Mid/side: M = (L+R)/2, S = (L-R)/2. Con theta = angle/2, a = headSize/100, c = 343 m/s:
- Ombra della testa a un orecchio con incidenza b: `H_b(s) = (1 + alpha(b) s/(2 w0)) / (1 + s/(2 w0))`, `w0 = c/a`, `alpha(b) = 1.05 + 0.95 cos(1.2 b gradi)`; orecchio vicino b = 90 - theta, lontano b = 90 + theta. Trasformata bilineare senza pre-warping.
- Ritardo interaurale `itd = a/c (theta + sin theta)`, frazionario, interpolazione passa-tutto, con scorrimento quando cambia.
- `Rr = 0.85 (Hlontano/Hvicino) z^-itd` (filtro del primo ordine: il polo comune si cancella). Una sorgente solo a sinistra da vicino = 1/(1+Rr), lontano = Rr/(1+Rr): il centro passa invariato e il laterale e' filtrato da (1-Rr)/(1+Rr), calcolato come `y = S - Rr (S + y)` (stabile perche' |Rr| <= 0.85).

Stanza: 6 sorgenti immagine di primo ordine per altoparlante in una stanza rettangolare (7 m di larghezza, 5 m davanti e 2.4 m dietro l'ascoltatore, 1.2 m sotto e 1.6 m sopra le orecchie), ritardi 3..25 ms dopo il suono diretto (distanziati di almeno 0.8 ms in ordine), riflessione delle superfici 0.5..0.75, un passa-basso a un polo per superficie (3..5.5 kHz). Ogni riflessione arriva a entrambe le orecchie con un semplice ritardo interaurale, differenza di livello e passa-basso secondo la direzione laterale; l'altoparlante destro e' l'immagine speculare esatta del sinistro. Le riflessioni passano per un passa-alto a 200 Hz (sotto si sommerebbero tutte in fase e alzerebbero solo i bassi). La loro energia e' `E = 0.15 * room * d/(d+1)` dell'energia diretta e il segnale elaborato e' scalato di `1/sqrt(1+E)`, cosi' la variazione di livello sul rumore rosa resta sotto 1 dB (misurati 0.2 dB, rumore centrale e scorrelato).

Ordine: check, crossfeed e stanza, shelf dei bassi (solo segnale elaborato), miscela con l'uscita del check, guadagno di uscita, limite a +-32. L'ingresso non finito diventa 0; un valore interno non finito azzera lo stato.

## Limiti noti

- Con materiale stereo scorrelato il filtro dell'orecchio lontano alza il laterale tra 1 e 3 kHz e lo toglie in basso: il livello puo' variare di una frazione di dB su materiale a banda larga (misurato -0.2 dB su rumore rosa).
- Il ritardo interaurale misurato su un click a 5 kHz e' 3.5..9 % sopra la formula (l'ombra della testa aggiunge un po' di ritardo di gruppo).
- Il modello e' una semplice testa sferica, non una misura individuale.
