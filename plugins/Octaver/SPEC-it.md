[English](SPEC.md) | **Italiano**

# Officina Octaver (`Ooct`)

Due ottave sotto e due sopra il segnale, ognuna con livello, interruttore e posizione. VST3 e LV2, Fx Pitch Shift.

## Parametri
| Parametro | Intervallo | Predefinito |
|---|---|---|
| Motore | Mono, Poly | Mono |
| Livello di -2, -1, Diretto, +1, +2 | 0..200 % | 50, 100, 100, 0, 0 |
| Acceso, Pan di ogni voce | sì/no, -100..+100 | acceso, 0 |
| Tono sub / Drive sub | 100..5000 Hz (5000 = escluso) / 0..100 % | 5000 / 0 |
| Taglio bassi del diretto | 20..1000 Hz (20 = escluso) | 20 |
| Tono alte | 500..12000 Hz (12000 = escluso) | 12000 |
| Sensibilità di aggancio | 0..100 % | 50 |
| Mix, Uscita | 0..100 %, -24..+12 dB | 100, 0 |

Preset: Default, Chord Organ, Deep Synth Bass, Octave Shine.

## DSP
Mono: la nota viene seguita e un divisore ne inverte la polarità un periodo sì e uno no (una nota alla volta); un inseguitore
di note (l'intonazione su finestre da 22 a 80 ms, fino al Si grave del basso a cinque corde) regola i filtri del divisore e,
sentita la nota, il suo periodo comanda la commutazione: un passaggio per lo zero della fondamentale vicino all'istante
previsto mantiene la fase della corda, uno lontano viene ignorato, e se non ne arriva nessuno la polarità si inverte
all'istante previsto in 4 ms, poi si sposta a poco a poco verso la corda. Così armoniche forti, note brevi o sovrapposte
e il decadimento non spostano l'ottava. Subito dopo un attacco decidono i soli passaggi per lo zero, quindi nulla è
ritardato. Una nota non più sentita che si spegne in fretta chiude le voci sotto; un suono che continua senza altezza chiara (un accordo) le mantiene. Il pedale della Rig Chain usa
questo stesso motore. Poly: un banco di 81 filtri complessi (da 25 Hz); la fase di ogni banda viene dimezzata
per le ottave sotto, così gli accordi restano accordi. Le ottave sopra vengono dallo stesso banco (fase raddoppiata).

## Latenza
Nessuna.

## Limiti noti
Il banco arriva a circa 1,6 kHz: oltre non vengono aggiunte ottave. In Poly gli accordi fitti sono meno puliti delle note
singole (livelli entro circa -1,4..+1 dB dall'ingresso negli accordi misurati). Le note basse richiedono alcuni periodi.
