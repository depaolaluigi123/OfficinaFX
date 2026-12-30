<details open>
<summary><b>EN English</b></summary>

# Officina Preamp (`Opre`)

First plugin on a track: the colour of a studio preamplifier. One big central knob works as a density control: quiet and medium parts rise, peaks near 0 dBFS stay where they are. Five characters (British, Tape, American, Clipper, German), optional high-pass, level match for fair comparisons, and a small per-instance and per-channel drift.

## Parameters

Ids in `src/PreampIds.h`. Defaults in brackets.

- `input`, `output` -24..+24 dB [0].
- `color` 0..100 % [50]; 0 is an exact delay (transparent), 100 is the full effect.
- `style`: British / Tape / American / Clipper / German [American].
- `highPass` 15..500 Hz, logarithmic [15]; below 20 Hz it shows "Off" and there is no filter at all.
- `matchLevel` on/off [off]: the output loudness follows the loudness of the signal before the input gain.
- `drift` 0..100 % [25]: small fixed differences between the two channels and between instances.
- `quality`: 1x / 2x / 4x oversampling [2x]; the latency follows it.
- Plus `mono` and the host `bypass`. Meters (not parameters): input after the input gain L/R, output L/R.
- The state also holds the property `driftSeed` (a 32 bit number created once per instance).

## DSP

Per channel, in this order: sanitise (NaN/Inf to 0), mono sum (`(L+R)/2`, processed once and copied), high-pass (2nd order, Q 0.707, 10 ms cross-fade when switched on or off; when Off the signal does not touch it), input gain, colour stage, voicing EQ, drift gain, match gain, output gain, safety limit at +-16.

**Colour stage.** With `c = color / 100` (linear ramp of 30 ms), `e = PRE (x)`, `d = c (s (e) - e)` computed at the oversampled rate, the output is `y = x_delayed + POST (d)`. PRE is a peak or shelf biquad at the base rate before the upsampler, POST is its exact inverse (numerator and denominator swapped) after the downsampler, so `POST (e + d) = x + POST (d)`: the linear path is only a delay by the reported latency, and at colour 0 (with drift and voicing at zero) the plugin is an exact null against the delayed input. A one-pole DC blocker (4 Hz) acts on `d`. At colour 0 and steady the upsampling is skipped altogether (after the oversampler tail has drained).

Curves `s(e)`, all with `s(0) = 0`, monotonic, bounded; `poly(e) = e (15 - 10 e^2 + 3 e^4) / 8` for |e| <= 1, sign(e) beyond (slope 1.875 at 0, flat with zero curvature at +-1):

| Style | Curve s(e) | PRE / POST (weighting) | Voicing at colour 100 |
|---|---|---|---|
| British | `poly(e) + 0.24 e^2 (1 - e^2)^3` (second harmonic) | low shelf 200 Hz +5 dB | peak 120 Hz Q 0.7 +1.0 dB, high shelf 10 kHz -0.6 dB |
| Tape | `tanh (1.7 e) / tanh (1.7)` | high shelf 5 kHz +6 dB | peak 80 Hz Q 0.9 +1.2 dB, high shelf 12 kHz -1.8 dB |
| American | `poly(e)` | peak 2.5 kHz Q 0.6 +4 dB | peak 3 kHz Q 0.6 +1.0 dB |
| Clipper | hard clip of `1.875 e` at +-1 with a quadratic knee between 0.9 and 1.1 | none | none |
| German | `0.75 (poly(e) + 0.1 e^2 (1 - e^2)^3) + 0.25 clamp(e)` | none | high shelf 12 kHz +0.9 dB |

The small-signal gain is the slope at 0 mixed with the linear path: `1 + 0.875 c` (British, American, Clipper: +5.46 dB at colour 100), Tape +5.2 dB, German +4.4 dB. The weighting makes the curve react more to the lows (British), the highs (Tape) or the upper mids (American) as the level rises.

**Voicing.** Filters whose gains are the table values times `c`, applied as a difference (`EQ(y) - y`), coefficients refreshed every 32 samples only while something moves, states never reset by a refresh.

**Style and quality changes.** The colour and the voicing are faded out in 10 ms, held at zero for at least the latency, the new style (and oversampler) is switched, and faded back in 10 ms.

**Match level.** Reference = mono power of the high-passed signal before the input gain; measured = mono power before the match and output gains (no feedback loop). Both use the same one-pole average whose time constant starts at 50 ms after reset or enable and grows to 1.5 s. Gain = square root of reference / measured, clamped to +-18 dB, frozen while the reference is below -60 dBFS, smoothed over 50 ms and brought back to 0 dB when switched off. One gain for both channels.

**Drift.** The seed is created once per instance, stored as the `driftSeed` property of the state, restored by `setStateInformation` (an own seed is kept when a state has none) and never changed by presets. For each channel it gives values in [-1, 1] that scale: gain offset +-0.4 dB, colour amount +-8 %, weighting frequency +-6 %, high shelf 10 kHz +-0.3 dB (inside the voicing difference). Everything is multiplied by `drift / 100` and by `min (1, c / 0.1)`, so colour 0 stays transparent. With the mono switch on both channels use the left values. A new seed takes effect immediately (no glide), so two instances with the same state sound identical.

## Latency

The oversampler latency of the selected quality (1x: 0 samples; 2x and 4x: a few samples, queried at prepare time), reported to the host. The message thread applies a change of `quality` at once (a listener, with a timer for changes made on other threads); the audio thread follows after the 10 ms fade. The dry path of the colour stage is delayed by the same amount.

## GUI

Base size 640 x 350, accent teal. Left panel INPUT: meter, input knob, high-pass knob. Centre panel CHARACTER: row of five style buttons, the big colour knob, drift knob and quality selector. Right panel OUTPUT: output knob, Match switch and meter. English and Italian texts.

## Tests

Run at 44.1 and 96 kHz (`tests/preamp_tests.cpp`), values are printed. Curves (zero, monotonic, bounded, slopes, clipper knee) and the exact inverse of the weighting filters; colour 0 against the delayed input below -100 dB for every style and quality (also with drift 100); small-signal gain 1 kHz at -50 dBFS (British/American/Clipper 5.46 +-1 dB, Tape 5.2 +-1, German 4.4 +-1, American at 50 % 3.2 +-0.8); a 0 dBFS sine peaks at most 1 dB above the input; peak-limited pink noise at -12 dBFS RMS gains 1.5..4 dB at 50 % and 3..6.5 dB at 100 %, monotonic over 0/25/50/75/100; THD at -12 dBFS rises with colour (not Clipper), Clipper below 0.1 % at -20 dBFS and 50 %, British second harmonic above twice the third at -20 dBFS, American third above 5 times the second; every pair of styles differs by at least 1 dB in an EQ feature or 6 dB in a harmonic feature; high-pass at 100 Hz (50 Hz at least -10 dB, 1 kHz within 0.2 dB, Off exact, no click when switched); Match within 0.7 dB after 6 s for every style at colour 100 and input +12 dB; two seeds differ, a transferred state gives a null below -100 dB, presets and foreign states keep the seed, L/R gain difference at drift 100 within 1.3 dB over 24 seeds; style and colour jumps do not click; non-harmonic products at 4x below -60 dBc; the quality changes the reported latency and the impulse peak sits at it for every quality; block size independence; fuzz, state round trip, mono switch (also with drift, high-pass and Match), bypass, latency, translations, parameter text, presets, editor render.

## Known limits

- Thresholds that differ from the design brief (see the maths in the tests): the British second harmonic is above twice the third only at moderate levels (ratio 1.3 at -12 dBFS, 3.7 at -20 dBFS), so the 2x check runs at -20 dBFS; the L/R gain difference at drift 100 can reach about 1.25 dB for an unlucky seed (offsets +-0.4 dB each plus the +-8 % colour amount), so the check uses 1.3 dB.
- The oversampler uses linear-phase half-band filters, so the colour path lines up with the delayed input at every frequency. A change of quality shifts the delay of the dry path by a few samples.
- Match is an average, not a servo: after a sudden change of material it needs up to a couple of seconds to settle, and below -60 dBFS it holds its last gain.
- The characters are generic colour curves, not measurements of specific hardware.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Preamp (`Opre`)

Primo plugin su ogni traccia: il colore di un preamplificatore da studio. Una grande manopola centrale funziona da controllo di densità: le parti basse e medie salgono, i picchi vicini a 0 dBFS restano dove sono. Cinque caratteri (British, Tape, American, Clipper, German), passa-alto opzionale, pareggio del livello per confronti onesti e una piccola variazione per istanza e per canale.

## Parametri

Id in `src/PreampIds.h`. Default fra parentesi.

- `input`, `output` -24..+24 dB [0].
- `color` 0..100 % [50]; 0 è un ritardo esatto (trasparente), 100 è l'effetto pieno.
- `style`: British / Tape / American / Clipper / German [American].
- `highPass` 15..500 Hz, logaritmico [15]; sotto 20 Hz appare "Off" e non c'è alcun filtro.
- `matchLevel` acceso/spento [spento]: la sonorità in uscita segue quella del segnale prima del guadagno d'ingresso.
- `drift` 0..100 % [25]: piccole differenze fisse fra i due canali e fra le istanze.
- `quality`: oversampling 1x / 2x / 4x [2x]; la latenza lo segue.
- Inoltre `mono` e il `bypass` dell'host. Misuratori (non parametri): ingresso dopo il guadagno d'ingresso L/R, uscita L/R.
- Lo stato contiene anche la proprietà `driftSeed` (un numero a 32 bit creato una volta per istanza).

## DSP

Per canale, in quest'ordine: pulizia (NaN/Inf a 0), somma mono (`(L+R)/2`, elaborata una volta e copiata), passa-alto (2° ordine, Q 0,707, dissolvenza di 10 ms quando si accende o si spegne; da spento il segnale non lo attraversa), guadagno d'ingresso, stadio colore, EQ di voicing, guadagno drift, guadagno di pareggio, guadagno d'uscita, limite di sicurezza a +-16.

**Stadio colore.** Con `c = color / 100` (rampa lineare di 30 ms), `e = PRE (x)`, `d = c (s (e) - e)` calcolato alla frequenza sovracampionata, l'uscita è `y = x_ritardato + POST (d)`. PRE è un biquad peak o shelf alla frequenza base prima dell'upsampler, POST ne è l'inverso esatto (numeratore e denominatore scambiati) dopo il downsampler, quindi `POST (e + d) = x + POST (d)`: il percorso lineare è solo un ritardo pari alla latenza dichiarata e a colore 0 (con drift e voicing a zero) il plugin è un null esatto rispetto all'ingresso ritardato. Un blocca-DC a un polo (4 Hz) agisce su `d`. A colore 0 stabile il sovracampionamento viene saltato del tutto (dopo che la coda dell'oversampler si è svuotata).

Curve `s(e)`, tutte con `s(0) = 0`, monotone, limitate; `poly(e) = e (15 - 10 e^2 + 3 e^4) / 8` per |e| <= 1, sign(e) oltre (pendenza 1,875 in 0, piatta con curvatura nulla a +-1):

| Stile | Curva s(e) | PRE / POST (ponderazione) | Voicing a colore 100 |
|---|---|---|---|
| British | `poly(e) + 0.24 e^2 (1 - e^2)^3` (seconda armonica) | low shelf 200 Hz +5 dB | peak 120 Hz Q 0,7 +1,0 dB, high shelf 10 kHz -0,6 dB |
| Tape | `tanh (1.7 e) / tanh (1.7)` | high shelf 5 kHz +6 dB | peak 80 Hz Q 0,9 +1,2 dB, high shelf 12 kHz -1,8 dB |
| American | `poly(e)` | peak 2,5 kHz Q 0,6 +4 dB | peak 3 kHz Q 0,6 +1,0 dB |
| Clipper | taglio netto di `1.875 e` a +-1 con ginocchio quadratico fra 0,9 e 1,1 | nessuna | nessuno |
| German | `0.75 (poly(e) + 0.1 e^2 (1 - e^2)^3) + 0.25 clamp(e)` | nessuna | high shelf 12 kHz +0,9 dB |

Il guadagno per piccoli segnali è la pendenza in 0 sommata al percorso lineare: `1 + 0.875 c` (British, American, Clipper: +5,46 dB a colore 100), Tape +5,2 dB, German +4,4 dB. La ponderazione fa reagire la curva di più ai bassi (British), agli alti (Tape) o ai medio-alti (American) al crescere del livello.

**Voicing.** Filtri i cui guadagni sono i valori della tabella per `c`, applicati come differenza (`EQ(y) - y`); i coefficienti si aggiornano ogni 32 campioni solo mentre qualcosa si muove e gli stati non vengono mai azzerati da un aggiornamento.

**Cambio di stile e qualità.** Colore e voicing escono in dissolvenza in 10 ms, restano a zero per almeno la latenza, si cambia stile (e oversampler) e rientrano in 10 ms.

**Pareggio.** Riferimento = potenza mono del segnale passa-alto prima del guadagno d'ingresso; misura = potenza mono prima dei guadagni di pareggio e d'uscita (nessun anello di retroazione). Entrambe usano la stessa media a un polo, con costante di tempo che parte da 50 ms dopo reset o accensione e cresce fino a 1,5 s. Guadagno = radice quadrata di riferimento / misura, limitato a +-18 dB, congelato mentre il riferimento è sotto -60 dBFS, lisciato su 50 ms e riportato a 0 dB allo spegnimento. Un solo guadagno per entrambi i canali.

**Drift.** Il seme viene creato una volta per istanza, salvato come proprietà `driftSeed` dello stato, ripristinato da `setStateInformation` (se uno stato non lo contiene si tiene il proprio) e mai cambiato dai preset. Per ogni canale dà valori in [-1, 1] che scalano: scarto di guadagno +-0,4 dB, quantità di colore +-8 %, frequenza della ponderazione +-6 %, high shelf 10 kHz +-0,3 dB (dentro la differenza del voicing). Tutto è moltiplicato per `drift / 100` e per `min (1, c / 0.1)`, così il colore 0 resta trasparente. Con il mono acceso entrambi i canali usano i valori del sinistro. Un nuovo seme ha effetto subito (senza glide), quindi due istanze con lo stesso stato suonano identiche.

## Latenza

Latenza dell'oversampler della qualità scelta (1x: 0 campioni; 2x e 4x: pochi campioni, letti in fase di prepare), comunicata all'host. Il thread dei messaggi applica subito un cambio di `quality` (un listener, con un timer per i cambi fatti da altri thread); il thread audio lo segue dopo la dissolvenza di 10 ms. Il percorso lineare dello stadio colore è ritardato della stessa quantità.

## GUI

Dimensione base 640 x 350, accento verde acqua. Pannello sinistro INGRESSO: misuratore, manopola ingresso, manopola passa-alto. Pannello centrale CARATTERE: fila di cinque pulsanti di stile, la grande manopola Colore, la manopola Variazione e il selettore Qualità. Pannello destro USCITA: manopola uscita, interruttore Pareggia e misuratore. Testi in inglese e italiano.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/preamp_tests.cpp`), i valori vengono stampati. Curve (zero, monotone, limitate, pendenze, ginocchio del clipper) e inverso esatto dei filtri di ponderazione; colore 0 contro l'ingresso ritardato sotto -100 dB per ogni stile e qualità (anche con drift 100); guadagno per piccoli segnali a 1 kHz e -50 dBFS (British/American/Clipper 5,46 +-1 dB, Tape 5,2 +-1, German 4,4 +-1, American al 50 % 3,2 +-0,8); una sinusoide a 0 dBFS supera l'ingresso al massimo di 1 dB; rumore rosa limitato nei picchi a -12 dBFS RMS guadagna 1,5..4 dB al 50 % e 3..6,5 dB al 100 %, in modo monotono su 0/25/50/75/100; THD a -12 dBFS cresce col colore (non Clipper), Clipper sotto 0,1 % a -20 dBFS e 50 %, seconda armonica British oltre il doppio della terza a -20 dBFS, terza American oltre 5 volte la seconda; ogni coppia di stili differisce di almeno 1 dB in una caratteristica EQ o 6 dB in una armonica; passa-alto a 100 Hz (50 Hz almeno -10 dB, 1 kHz entro 0,2 dB, Off esatto, nessuno scatto nel commutarlo); Pareggia entro 0,7 dB dopo 6 s per ogni stile a colore 100 e ingresso +12 dB; due semi differiscono, uno stato trasferito dà un null sotto -100 dB, preset e stati estranei mantengono il seme, differenza di guadagno L/R a drift 100 entro 1,3 dB su 24 semi; i salti di stile e colore non fanno click; prodotti non armonici a 4x sotto -60 dBc; la qualità cambia la latenza dichiarata e il picco dell'impulso cade lì per ogni qualità; indipendenza dalla dimensione del blocco; fuzz, round trip dello stato, mono (anche con drift, passa-alto e Pareggia), bypass, latenza, traduzioni, testo parametri, preset, rendering editor.

## Limiti noti

- Soglie diverse dal progetto iniziale (vedi i conti nei test): la seconda armonica British supera il doppio della terza solo a livelli moderati (rapporto 1,3 a -12 dBFS, 3,7 a -20 dBFS), quindi la verifica del doppio gira a -20 dBFS; la differenza di guadagno L/R a drift 100 può arrivare a circa 1,25 dB con un seme sfortunato (scarti +-0,4 dB ciascuno più il +-8 % di colore), quindi la verifica usa 1,3 dB.
- L'oversampler usa filtri half-band a fase lineare, quindi il percorso del colore resta allineato all'ingresso ritardato a ogni frequenza. Un cambio di qualità sposta di pochi campioni il ritardo del percorso dry.
- Pareggia è una media, non un servo: dopo un cambio improvviso di materiale servono un paio di secondi per assestarsi e sotto -60 dBFS mantiene l'ultimo guadagno.
- I caratteri sono curve di colore generiche, non misure di apparecchi specifici.

I testi della GUI sono in inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
