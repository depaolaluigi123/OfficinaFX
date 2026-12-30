<details open>
<summary><b>EN English</b></summary>

# Officina Octaver (`Ooct`)

Two octaves below and two above the input, each with its own level, switch and position. VST3 and LV2, Fx Pitch Shift.

## Parameters
| Parameter | Range | Default |
|---|---|---|
| Engine | Mono, Poly | Mono |
| Level of -2, -1, Direct, +1, +2 | 0..200 % | 50, 100, 100, 0, 0 |
| On, Pan of each voice | on/off, -100..+100 | on, 0 |
| Sub tone / Sub drive | 100..5000 Hz (5000 = off) / 0..100 % | 5000 / 0 |
| Direct low cut | 20..1000 Hz (20 = off) | 20 |
| Up tone | 500..12000 Hz (12000 = off) | 12000 |
| Tracking sensitivity | 0..100 % | 50 |
| Mix, Output | 0..100 %, -24..+12 dB | 100, 0 |

Factory presets: Default, Chord Organ, Deep Synth Bass, Octave Shine.

## DSP
Mono: the input is tracked and a divider flips its polarity every other period (one note at a time); a note follower (the pitch over windows of 22 to 80 ms,
down to the low B of a five string bass) sets the divider's filters and, once it has heard the note, its period commands
the switching: a zero crossing of the fundamental near the due time keeps the phase of the string, one far from it is
ignored, and when none comes the polarity turns over at the due time in 4 ms, then moves a little at a time towards
the string. So strong harmonics, short and overlapping notes and the decay do not move the octave. Right after an attack
the zero crossings alone decide, so nothing is delayed. A note that is no longer heard and dies away quickly closes the voices
below; a sound that rings on without a clear pitch (a chord) keeps them. The pedal of the Rig Chain runs this same engine. Poly: a bank of 81 complex band filters (from 25 Hz); the phase of each band is halved for the
octaves below, so chords stay chords. Octaves above come from the same bank in both engines (squared phase).

## Latency
None.

## Known limits
The bank reaches about 1.6 kHz: content above it gets no added octaves. In Poly, dense chords are less clean than single
notes (levels within about -1.4..+1 dB of the input in the measured chords). Low notes take some periods to be followed.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
