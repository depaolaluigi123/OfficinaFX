[English](SPEC.md) | **Italiano**

# Officina Shimmer (`Oshm`)

Un riverbero lungo la cui coda sale (o scende) degli intervalli scelti. VST3 e LV2, Fx Reverb.

## Parametri
| Parametro | Intervallo | Predefinito |
|---|---|---|
| Voce A intervallo / fine / livello | -12..+24 st / -50..50 ct / 0..100 % | 12 / 0 / 100 |
| Voce B intervallo / fine / livello | idem | 7 / 0 / 0 |
| Quantità di shimmer | 0..100 % | 40 |
| Ritardo salita (ritardo del ritorno trasposto) | 0..1000 ms | 0 |
| Decadimento / Dimensione | 0,6..60 s / 0,5..2 | 2,7 / 1,2 |
| Pre ritardo / sync | 0..500 ms / Spento o valore di nota | 0 / Spento |
| Diffusione, Smorza bassi, Smorza alti | 0..100 % | 0, 0, 50 |
| Modulazione profondità / velocità | 0..100 % / 0,1..3 Hz | 50 / 0,7 |
| Blocca, Tono, Ducking, Larghezza, Mix | sì/no, 0..100 % | no, 50, 0, 100, 30 |

Preset: Default, Octave Cloud, Fifth And Octave, Dark Descent, Endless Pad.

## DSP
Pre ritardo -> diffusore -> rete in retroazione a 8 linee; la somma della rete passa per due trasposizioni a vocoder di fase
e rientra attraverso filtro di tono, ritardo del ritorno e limitatore. L'alimentazione si riduce per decadimenti oltre 12 s
e quando la coda è già forte, così il livello resta limitato.

## Latenza
Nessuna sul suono diretto (il ritardo delle trasposizioni fa parte della coda).

## Limiti noti
La trasposizione non è quella del pedale, quindi il plugin non si annulla contro di esso (tiene gli accordi molto più puliti).
Oltre il 50 % l'effetto è più forte di quello del pedale. Quando l'ingresso tace (sotto -45 dB) la coda resta sotto un tetto che scende di 60 dB in quattro tempi di decadimento,
quindi non può crescere, anche con le voci all'unisono o quasi; lì possono restare battimenti di circa 2 dB mentre cala.
