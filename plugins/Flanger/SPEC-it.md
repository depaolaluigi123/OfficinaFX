[English](SPEC.md) | **Italiano**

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
