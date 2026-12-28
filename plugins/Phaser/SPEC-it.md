[English](SPEC.md) | **Italiano**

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
