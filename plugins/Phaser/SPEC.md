<details open>
<summary><b>EN English</b></summary>

# Officina Phaser (`Opha`, Fx|Modulation)

A phaser made of 2..8 classic first-order allpass stages or of 2..24 second-order ones (see Structure), the latter mixed with the dry signal so that every stage makes one notch,
with a feedback network (delay, diffusion, filters). Stereo, with the suite-wide `mono` and `bypass` parameters.
Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `notches` | 2 .. 24 | 6 | number of allpass stages = number of notches |
| `structure` | Stages, Notches | Stages (new instance) | Stages: `stages` first-order allpasses; Notches: `notches` second-order ones |
| `stages` | 2, 4, 6, 8 | 4 | used with Stages: N stages give N/2 notches, as the classic pedals count them |
| `minFreq`, `maxFreq` | 20 Hz .. 10 kHz, 100 Hz .. 20 kHz | 200 Hz, 4 kHz | sweep range (maxFreq is kept at least 1.5 x minFreq) |
| `rate` / `sync` | 0.01 .. 20 Hz / Off + 1/64 .. 8 bars | 0.4 Hz / Off | host tempo, fallback 120 BPM |
| `waveform` | Sine, Triangle, Saw up, Saw down, Square, Smooth random | Sine | |
| `depth` | 0 .. 100 % | 100 % | 0 = static notches |
| `feedback`, `invFeedback` | -99 .. +99 %, bool | 30 %, off | |
| `fbDelay` | 0 .. 50 ms | 0 | delayed feedback gives metallic, comb-like resonances |
| `fbDecay` | 0 .. 100 % | 0 | lowers the loop gain by up to 50 % |
| `fbDensity` | 0 .. 100 % | 0 | four allpass diffusers in the loop |
| `fbLowCut`, `fbHighCut` | 20 .. 2000 Hz, 1 .. 20 kHz | 20 Hz, 20 kHz | filters in the loop |
| `stereo` | 0 .. 180 deg | 90 | LFO phase of the right channel |
| `preDelay` | 0 .. 50 ms | 0 | delays the wet path only |
| `wetMode` | Mix, Wet only | Mix | Wet only outputs the allpass chain (flat magnitude) |
| `mix`, `gain` | 0 .. 100 %, -24 .. +12 dB | 50 %, 0 dB | |
| `pause` | bool | off | freezes the LFO |

## Behaviour

- Notch k (0-based) of N sits at `minFreq * (maxFreq / minFreq)^((k + s) / N)`, where `s = 0.5 + 0.5 * depth * lfo`.
  With depth 0 the notches are static at `s = 0.5`; with full depth each notch sweeps one slot of the log range.
- The stage Q follows the notch spacing (`3 / (ratio - 1)`, limited to 0.8 .. 16) so the notches land close to the
  stage centres; the stage frequencies are updated every 16 samples.
- The feedback loop: delay, diffusion, low / high cut, gain, DC blocker, soft limiter (ceiling 4); the output has a
  safety clip.

## Interpretations and deviations

- "Allpass pairs" is read as one second-order allpass per notch.
- The neighbours pull the outermost notches outwards of their stage centres. The stage centres are therefore laid out
  on a slightly narrower log span (solved from the cascade phase, cached per parameter set, not per sample), so the
  outermost notches land on `minFreq` at the lowest sweep position and on `maxFreq` at the highest one; the tests
  check all notches stay within +-2 % of the range at sweep positions 0, 0.5 and 1.
- `fbDecay` is defined as a loop-gain reduction, as the note does not specify its law.
- Latency is 0.

## Tests (`tests/phaser_tests.cpp`, at 44.1 and 96 kHz)

With depth 0 the FFT of the impulse response shows exactly `notches` notches, in increasing order, inside the
range and (up to 6 stages) near the nominal centres, for 2 .. 24 stages; Wet only is an allpass; extreme feedback
with every waveform stays bounded; feedback delay and pre-delay move the echo / signal by the set time; pause
freezes the sweep; sync period at 120 and 75 BPM from a mock playhead; stereo phase; feedback polarity and low cut;
ids; presets; shared checks.

## Structure: stages or notches

The editor's switch shows only the control of the chosen side. With Notches the engine is the one described above,
bit for bit. With Stages the chain is 2..8 first-order allpasses with one common corner that sweeps from `minFreq` to
`maxFreq` (geometrically, by `depth`); notches sit where the summed phase `-2 N atan(f / fc)` (frequency warped) is an
odd multiple of 180 degrees. Feedback network, stereo, pre delay, wet mode and mix work in both; a change of structure
or of the number of stages is cross faded over 20 ms. States and user presets saved without `structure` load as Notches
(declared default); a new instance and the Default preset are Stages, 4. The other factory presets stay on Notches.

Structure tests: 1/2/3/4 notches for 2/4/6/8 stages, stability at +-99 % feedback, default structure and factory presets, no clicks.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Phaser (`Opha`, Fx|Modulation)

Un phaser composto da 2..8 stadi passa-tutto classici del primo ordine oppure da 2..24 del secondo (vedi Struttura), questi ultimi miscelati al segnale dry in modo che ogni stadio
produca un notch, con una rete di feedback (ritardo, diffusione, filtri). Stereo, con i parametri comuni `mono` e
`bypass`. DSP originale con tecniche pubbliche.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `notches` | 2 .. 24 | 6 | numero di stadi passa-tutto = numero di notch |
| `structure` | Stadi, Avvallamenti | Stadi (nuova istanza) | Stadi: `stages` passa-tutto del primo ordine; Avvallamenti: `notches` del secondo |
| `stages` | 2, 4, 6, 8 | 4 | usato con Stadi: N stadi danno N/2 avvallamenti, come si contano nei pedali classici |
| `minFreq`, `maxFreq` | 20 Hz .. 10 kHz, 100 Hz .. 20 kHz | 200 Hz, 4 kHz | intervallo dello sweep (maxFreq è tenuto ad almeno 1,5 x minFreq) |
| `rate` / `sync` | 0,01 .. 20 Hz / Off + 1/64 .. 8 battute | 0,4 Hz / Off | tempo dell'host, 120 BPM se manca |
| `waveform` | Sine, Triangle, Saw up, Saw down, Square, Smooth random | Sine | |
| `depth` | 0 .. 100 % | 100 % | 0 = notch statici |
| `feedback`, `invFeedback` | -99 .. +99 %, bool | 30 %, off | |
| `fbDelay` | 0 .. 50 ms | 0 | il feedback ritardato crea risonanze metalliche, simili a un pettine |
| `fbDecay` | 0 .. 100 % | 0 | riduce il guadagno del loop fino al 50 % |
| `fbDensity` | 0 .. 100 % | 0 | quattro diffusori passa-tutto nel loop |
| `fbLowCut`, `fbHighCut` | 20 .. 2000 Hz, 1 .. 20 kHz | 20 Hz, 20 kHz | filtri nel loop |
| `stereo` | 0 .. 180 gradi | 90 | fase dell'LFO del canale destro |
| `preDelay` | 0 .. 50 ms | 0 | ritarda solo il percorso wet |
| `wetMode` | Mix, Wet only | Mix | Wet only dà la catena passa-tutto (modulo piatto) |
| `mix`, `gain` | 0 .. 100 %, -24 .. +12 dB | 50 %, 0 dB | |
| `pause` | bool | off | congela l'LFO |

## Comportamento

- Il notch k (da 0) di N cade a `minFreq * (maxFreq / minFreq)^((k + s) / N)`, con `s = 0,5 + 0,5 * depth * lfo`.
  Con depth 0 i notch sono statici a `s = 0,5`; con depth pieno ogni notch percorre una fetta dell'intervallo
  logaritmico.
- Il Q degli stadi segue la spaziatura dei notch (`3 / (rapporto - 1)`, limitato a 0,8 .. 16) così i notch cadono
  vicino ai centri degli stadi; le frequenze degli stadi si aggiornano ogni 16 campioni.
- Il loop di feedback: ritardo, diffusione, taglio basso / alto, guadagno, blocco DC, soft limiter (tetto 4); l'uscita
  ha un clip di sicurezza.

## Interpretazioni e scostamenti

- "Coppie di passa-tutto" è inteso come un passa-tutto del secondo ordine per notch.
- I vicini spingono i notch piu' esterni oltre i centri degli stadi. I centri sono quindi disposti su un intervallo
  logaritmico un po' piu' stretto (risolto dalla fase della cascata, calcolato per insieme di parametri e non per
  campione), cosi' i notch esterni cadono su `minFreq` alla posizione di sweep piu' bassa e su `maxFreq` alla piu' alta;
  i test verificano che tutti i notch restino entro +-2 % dell'intervallo alle posizioni di sweep 0, 0.5 e 1.
- `fbDecay` è definito come riduzione del guadagno del loop, perché la nota non ne specifica la legge.
- La latenza è 0.

## Test (`tests/phaser_tests.cpp`, a 44,1 e 96 kHz)

Con depth 0 la FFT della risposta all'impulso mostra esattamente `notches` notch, in ordine crescente, dentro
l'intervallo e (fino a 6 stadi) vicino ai centri nominali, da 2 a 24 stadi; Wet only è un passa-tutto; il feedback
estremo con ogni forma d'onda resta limitato; ritardo del feedback e pre-delay spostano eco / segnale del tempo
impostato; pause congela lo sweep; periodo del sync a 120 e 75 BPM da playhead simulato; fase stereo; polarità del
feedback e taglio dei bassi; id; preset; controlli condivisi.

## Struttura: stadi o avvallamenti

Lo switch dell'editor mostra solo il controllo del lato scelto. Con Avvallamenti il motore è quello descritto sopra, bit
per bit. Con Stadi la catena è di 2..8 passa-tutto del primo ordine con una frequenza d'angolo comune che si muove da
`minFreq` a `maxFreq` (in modo geometrico, secondo `depth`); gli avvallamenti stanno dove la fase sommata
`-2 N atan(f / fc)` (con la deformazione in frequenza) è un multiplo dispari di 180 gradi. Rete di feedback, stereo,
pre delay, modo uscita e mix valgono in entrambi; il cambio di struttura o di numero di stadi è in dissolvenza di 20 ms.
Stati e preset utente salvati senza `structure` si caricano come Avvallamenti (default dichiarato); una nuova istanza e il
preset Default sono Stadi, 4. Gli altri preset di fabbrica restano su Avvallamenti.

Test della struttura: 1/2/3/4 avvallamenti con 2/4/6/8 stadi, stabilità a +-99 % di feedback, struttura predefinita e preset di fabbrica,
nessun click.

</details>
