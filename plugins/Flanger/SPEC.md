<details open>
<summary><b>EN English</b></summary>

# Officina Flanger (`Ofla`, Fx|Modulation)

A flanger built on a modulated comb filter with bounded, filtered feedback and a through-zero (tape) mode.
Stereo, with the suite-wide `mono` and `bypass` parameters. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `delay` | 0.1 .. 20 ms (log) | 2 ms | centre delay of the sweep |
| `depth` | 0 .. 100 % | 60 % | |
| `rate` | 0.01 .. 20 Hz (log) | 0.4 Hz | used when `sync` is Off |
| `sync` | Off + 1/64 .. 8 bars, straight / dotted / triplet | Off | host tempo, fallback 120 BPM |
| `waveform` | Sine, Triangle, Exp, Random | Sine | |
| `feedback` | -99 .. +99 % | 40 % | |
| `invertMix` | bool | off | wet polarity inverted |
| `stereo` | 0 .. 180 deg | 90 | LFO phase of the right channel |
| `independentLR` | bool | off | right channel uses `rateR`, `depthR`, `feedbackR` |
| `filterOn`, `filterType`, `filterFreq` | bool, LP / HP, 40 Hz .. 18 kHz | off, LP, 6 kHz | filter inside the feedback loop |
| `tapeMode` | bool | off | through-zero: the dry signal is delayed by the centre delay |
| `stop` | bool | off | freezes the sweep position |
| `mix` | 0 .. 100 % | 50 % | |
| `gain` | -24 .. +12 dB | 0 dB | |

## Behaviour

- Delay of the sweep: `d = centre * (1 + depth * lfo)`; Exp uses `centre * 2^(1.5 * depth * lfo)`. The read is
  taken before the write, so the loop delay is exactly `d` samples and the comb notches sit at odd multiples of
  `1 / (2 d)` (multiples of `1 / d` with `invertMix`).
- The feedback goes through the optional LP / HP, a DC blocker and a soft limiter (identity up to 1, ceiling 4); the
  output has a final safety clip, so +-99 % never blows up.
- In tape mode dry and wet both pass through a delay: with `invertMix` the output nulls when the wet delay equals the
  centre, so the sweep crosses zero.
- The Random waveform is a smooth random LFO.

## Interpretations and deviations

- `rate` stays in Hz for unsynced use and `sync` picks the note value; tape mode needs delay lines up to 75 ms.
- Latency is 0 in every setting (the through-zero dry delay is part of the sound, not compensated).
- `gain` is capped at +12 dB.

## Tests (`tests/flanger_tests.cpp`, at 44.1 and 96 kHz)

Comb notches at the expected frequencies for a fixed delay (depth 0, both mix polarities, with feedback levels);
bounded output with feedback +-99 % on every waveform; tape mode equals a delayed input and nulls with inverted
mix; stop freezes the sweep; sync period at 120 and 75 BPM from a mock playhead; stereo phase and independent
channels; feedback filter; ids; presets; shared checks.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Flanger (`Ofla`, Fx|Modulation)

Un flanger basato su un filtro a pettine modulato, con feedback limitato e filtrabile e una modalità through-zero
(a nastro). Stereo, con i parametri comuni `mono` e `bypass`. DSP originale con tecniche pubbliche.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `delay` | 0,1 .. 20 ms (log) | 2 ms | ritardo centrale dello sweep |
| `depth` | 0 .. 100 % | 60 % | |
| `rate` | 0,01 .. 20 Hz (log) | 0,4 Hz | usato con `sync` su Off |
| `sync` | Off + 1/64 .. 8 battute, normale / puntato / terzina | Off | tempo dell'host, 120 BPM se manca |
| `waveform` | Sine, Triangle, Exp, Random | Sine | |
| `feedback` | -99 .. +99 % | 40 % | |
| `invertMix` | bool | off | polarità del wet invertita |
| `stereo` | 0 .. 180 gradi | 90 | fase dell'LFO del canale destro |
| `independentLR` | bool | off | il canale destro usa `rateR`, `depthR`, `feedbackR` |
| `filterOn`, `filterType`, `filterFreq` | bool, LP / HP, 40 Hz .. 18 kHz | off, LP, 6 kHz | filtro nel loop di feedback |
| `tapeMode` | bool | off | through-zero: il dry è ritardato del ritardo centrale |
| `stop` | bool | off | congela la posizione dello sweep |
| `mix` | 0 .. 100 % | 50 % | |
| `gain` | -24 .. +12 dB | 0 dB | |

## Comportamento

- Ritardo dello sweep: `d = centro * (1 + depth * lfo)`; Exp usa `centro * 2^(1,5 * depth * lfo)`. La lettura avviene
  prima della scrittura, quindi il ritardo del loop è esattamente `d` campioni e i notch del pettine cadono sui
  multipli dispari di `1 / (2 d)` (sui multipli di `1 / d` con `invertMix`).
- Il feedback passa dal filtro LP / HP opzionale, da un blocco DC e da un soft limiter (identità fino a 1, tetto 4);
  l'uscita ha un clip di sicurezza finale, quindi +-99 % non esplode mai.
- In modalità tape dry e wet passano entrambi da un ritardo: con `invertMix` l'uscita si annulla quando il ritardo wet
  eguaglia quello centrale, cioè lo sweep attraversa lo zero.
- La forma d'onda Random è un LFO casuale morbido.

## Interpretazioni e scostamenti

- `rate` resta in Hz senza sync e `sync` sceglie il valore di nota; le linee di ritardo arrivano a 75 ms.
- La latenza è 0 in ogni impostazione (il ritardo through-zero del dry fa parte del suono, non è compensato).
- `gain` è limitato a +12 dB.

## Test (`tests/flanger_tests.cpp`, a 44,1 e 96 kHz)

Notch del pettine alle frequenze attese con ritardo fisso (depth 0, entrambe le polarità del mix, con feedback);
uscita limitata con feedback +-99 % su ogni forma d'onda; il tape mode equivale a un ingresso ritardato e si annulla
con mix invertito; stop congela lo sweep; periodo del sync a 120 e 75 BPM da playhead simulato; fase stereo e
canali indipendenti; filtro di feedback; id; preset; controlli condivisi.

</details>
