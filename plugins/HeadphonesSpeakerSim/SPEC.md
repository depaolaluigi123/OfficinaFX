<details open>
<summary><b>EN English</b></summary>

# Officina Headphones Speaker Sim (`Ohph`)

Listening aid: makes headphones resemble two loudspeakers in front of you. Remove it or bypass it before exporting or bouncing (a reminder is shown in the window).

## Parameters

Ids in `src/HeadphonesSpeakerSimIds.h`. Defaults in brackets.

- `angle` 20..90 deg [60]: angle between the two speakers.
- `distance` 0.5..4 m [1.5]: speaker distance (it sets the level of the room reflections).
- `room` 0..100 % [20]: early reflections.
- `headSize` 7..11 cm [8.75]: head radius.
- `bassTone` -6..+6 dB [0]: low shelf at 120 Hz (Q 0.707) on the processed signal.
- `amount` 0..100 % [100]: blend with the dry signal; 0 is an exact null.
- `check`: Stereo / Mono / Sides [Stereo]: Mono = mid only, Sides = side only as (S, -S). Applied before everything else, so the dry signal is also checked.
- `outGain` -24..+24 dB [0].
- Plus `mono` and the host `bypass`. Meters (not parameters): input and output L/R.

## DSP

Latency 0. State in double, all parameters smoothed (about 20 ms), control values refreshed every 16 samples counted from the start of the stream (results do not depend on the block size).

Mid/side: M = (L+R)/2, S = (L-R)/2. With theta = angle/2, a = headSize/100, c = 343 m/s:
- Head shadow at an ear for incidence b: `H_b(s) = (1 + alpha(b) s/(2 w0)) / (1 + s/(2 w0))`, `w0 = c/a`, `alpha(b) = 1.05 + 0.95 cos(1.2 b deg)`; near ear b = 90 - theta, far ear b = 90 + theta. Bilinear transform without pre-warping.
- Interaural delay `itd = a/c (theta + sin theta)`, fractional, all-pass interpolation, glides when changed.
- `Rr = 0.85 (Hfar/Hnear) z^-itd` (a first-order filter: the common pole cancels). A left-only source gives near = 1/(1+Rr), far = Rr/(1+Rr): the mid passes unchanged and the side is filtered by (1-Rr)/(1+Rr), computed as `y = S - Rr (S + y)` (stable since |Rr| <= 0.85).

Room: 6 first-order image sources per speaker of a rectangular room (7 m wide, 5 m ahead and 2.4 m behind the listener, 1.2 m below and 1.6 m above the ears), delays 3..25 ms after the direct sound (at least 0.8 ms apart in order), surface reflection 0.5..0.75, a one-pole low-pass per surface (3..5.5 kHz). Each reflection reaches both ears with a simple interaural delay, level difference and low-pass according to its lateral direction; the right speaker is the exact mirror of the left one. The reflections are high-passed at 200 Hz (below it they would all add in phase and only boost the bass). Their energy is `E = 0.15 * room * d/(d+1)` of the direct energy and the processed signal is scaled by `1/sqrt(1+E)`, so the level change on pink noise stays below 1 dB (measured 0.2 dB, centred and uncorrelated noise).

Order: check, crossfeed and room, bass shelf (processed signal only), blend with the dry check output, output gain, clamp at +-32. Non-finite input is replaced by 0; a non-finite internal value resets the state.

## Known limits

- With uncorrelated stereo material the far-ear filter boosts the side around 1-3 kHz and removes it at low frequencies: the level can change by a fraction of a dB on wideband material (measured -0.2 dB on pink noise).
- The measured interaural delay of a 5 kHz click is 3.5..9 % above the formula (the head shadow adds some group delay).
- The model is a simple spherical head, not an individual measurement.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
