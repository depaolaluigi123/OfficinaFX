[English](SPEC.md) | **Italiano**

# Officina Feedback (`Ohwl`)

Il fischio musicale di uno strumento vicino a un amplificatore forte: tieni una nota e cresce. VST3 e LV2, Fx Distortion.

## Parametri
| Parametro | Intervallo | Predefinito |
|---|---|---|
| Motore | Tono, Corda | Tono |
| Armonica | Unisono, Ottava, Quinta, Due ottave, Automatica (unisono, poi ottava, poi 3x se la nota è tenuta) | Unisono |
| Inizio / Crescendo / Decadimento | 50..3000 / 50..3000 / 20..3000 ms | 300 / 400 / 100 |
| Quantità / Sensibilità | 0..100 % | 50 / 50 |
| Vibrato velocità / profondità | 0,5..10 Hz / 0..100 cent | 5,5 / 0 |
| Drive e tono acceso / Drive / Tono (suono diretto) | sì/no, 0..100 % | sì / 40 / 60 |
| Tono del fischio | 500..12000 Hz (12000 = aperto) | 12000 |
| Tieni | acceso, il fischio resta com'è (a schermo: attivo finché il mouse è premuto; Fisso lo rende un interruttore) | spento |
| Strumento | Chitarra (70..1400 Hz), Basso (30..500), Ampio (40..1400) | Ampio |
| Mix / Uscita | 0..100 % / -24..+12 dB | 100 / 0 |

Preset: Default, Singing Sustain, Quick Octave, Bass Drone.

## DSP
Un inseguitore di note (lo stesso di Octaver e Rig Chain: finestre da 22 a 80 ms) prende l'intonazione della nota tenuta; passato il tempo di inizio il fischio cresce, con un livello che segue il
suono. Tono: una sinusoide sull'armonica (uguale al pedale della Rig Chain con le regolazioni predefinite). Corda: un anello
risonante accordato sull'armonica, eccitato dal segnale e limitato dalla saturazione. Per la quinta, assente nell'ingresso,
l'anello è eccitato da una sinusoide a quell'altezza. Ingresso muto, uscita muta (salvo con Tieni acceso).

## Latenza
Nessuna.

## Limiti noti
Una nota alla volta: gli accordi non vengono seguiti in modo affidabile. Tieni resta un normale parametro acceso/spento, quindi si può automatizzare
o assegnare a un controllo nell'host.
