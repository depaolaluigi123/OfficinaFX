[English](SPEC.md) | **Italiano**

# Officina Tremolo Vibrato Pan (`Omod`, Fx|Modulation)

Modulazione di ampiezza (tremolo), di frequenza (vibrato) e auto-pan sincronizzabili al tempo, da LFO che
condividono velocità e forma d'onda. Stereo, con i parametri comuni `mono` e `bypass`. DSP originale con tecniche
pubbliche.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `rate` | 0,05 .. 30 Hz (log) | 4 Hz | usato con `sync` su Off |
| `sync` | Off + 1/64 .. 8 battute, normale / puntato / terzina | Off | tempo dell'host, 120 BPM se manca |
| `waveform` | Sine, Triangle, Square, Saw up, Sample & hold, Smooth random | Sine | |
| `amOn`, `amDepth`, `amPhase` | bool, 0 .. 100 %, 0 .. 360 gradi | on, 50 %, 0 | |
| `fmOn`, `fmDepth`, `fmPhase` | bool, 0 .. 400 cent, 0 .. 360 gradi | off, 30, 0 | |
| `panOn`, `panRange`, `panCenter` | bool, 0 .. 100 %, -100 .. +100 % | off, 50 %, 0 | |
| `xFactor` | 0,25 .. 4 x | 1 | velocità dell'LFO del pan = rate x xFactor |
| `mix`, `gain` | 0 .. 100 %, -24 .. +12 dB | 100 %, 0 dB | |

## Comportamento

- Il guadagno AM è `1 - depth * (0,5 - 0,5 * lfo)`: 1 sul picco dell'LFO, `1 - depth` sul minimo, quindi il periodo
  dell'inviluppo coincide con quello dell'LFO.
- L'FM è un ritardo la cui variazione è `1 - 2^(cent * lfo / 1200)`: l'intonazione devia di `cent` attorno a quella
  originale. Un integratore con perdita (0,3 Hz) tiene il ritardo attorno al centro di 40 ms, quindi sotto circa
  0,3 Hz la deviazione cala. Il percorso dry è ritardato degli stessi 40 ms quando l'FM è attivo, e quella latenza
  è comunicata all'host (0 con FM spento).
- L'auto-pan usa una legge di bilanciamento a potenza costante con guadagno unitario al centro (fino a +3 dB su un
  lato estremo), guidata da un LFO proprio a `rate * xFactor`; in mono viene saltato.
- Le velocità in sync si agganciano al PPQ dell'host quando questo è in riproduzione.

## Interpretazioni e scostamenti

- I tre LFO condividono velocità, forma d'onda e sync; AM e FM hanno ciascuno la propria fase, l'LFO del pan no.
- `fmDepth` arriva a 400 cent; il buffer di ritardo è di 90 ms.

## Test (`tests/tremolovibratopan_tests.cpp`, a 44,1 e 96 kHz)

AM 100 % sinusoidale a 2 e 5 Hz ha periodo d'inviluppo di 0,5 s e 0,2 s e scende al silenzio; profondità e fase
dell'AM; FM da 50 e 120 cent dà una deviazione misurata entro +-5 %; latenza FM comunicata solo se attiva; legge di
bilanciamento del pan e sweep a pieno campo; xFactor scala la velocità del pan; periodo del sync a 120 e 75 BPM da
playhead simulato; mix 0 è un null; ogni forma d'onda resta limitata; id; preset; controlli condivisi.
