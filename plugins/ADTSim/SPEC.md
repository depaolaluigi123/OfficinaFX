<details open>
<summary><b>EN English</b></summary>

# Officina ADT Sim (`Odbl`, Fx|Delay)

Voice doubling with up to four voices, and a tape-style automatic double tracking (ADT) mode, selected by `mode`
(Voices | Tape double). Original DSP written from public techniques. Stereo, with the suite-wide `mono` and `bypass`
parameters; tempo sync (ADT LFO) follows the host (fallback 120 BPM).

## Parameters

Voices mode, per voice k = 1..4:

| ID | Range | Notes |
|---|---|---|
| `onK` | bool | |
| `gainK` | -24 .. +6 dB | default -3 dB |
| `panK` | -100 .. +100 % | |
| `delayK` | 0 .. 60 ms | exact delayed copy when no detune and no modulation |
| `detuneK` | -50 .. +50 cents | |
| `depthK`, `rateK` | 0 .. 100 %, 0.05 .. 10 Hz | slow pitch / time modulation of the voice |
| `feedbackK` | 0 .. 70 % | bounded (limiter + DC blocker) |
| `octaveK` | -1, 0, +1 | |

Global: `direct` (on), `directGain`, `directPan`, `eqLow`, `eqHigh` (+-12 dB shelves at 250 Hz and 5 kHz on the
voices), `alignDirect`, `outGain` (-24 .. +12 dB).

Tape double mode: `adtTime` (1 .. 40 ms), `varispeed` (-20 .. +20 %, changes the copy delay), `position` (Behind | In
front), `lfoOn`, `lfoRate` / `lfoSync` / `lfoShape` (Sine, Triangle, Smooth random, Sample & hold) / `lfoRange`
(wow), `flutter` / `flutterRate`; per path (source `src*`, copy `cpy*`): `Pan`, `Drive`, `Mute`, `Phase`, `Level`.

## Behaviour

- Voices use a write-then-read delay (exact copy with zero detune); detune and octave use a two-tap sweeping
  grain (3..24 ms). The voices are summed, panned and shaped by the shelves.
- ADT: the copy is the source delayed by `adtTime` * (1 + varispeed); `position` In front delays the source by a fixed 56 ms
  so the copy can lead, and the plugin reports that latency to the host (only in that setting).
- Latency in Voices mode and in Behind position is 0.

## Interpretations and deviations from the design note

- `alignDirect` delays the direct signal by the mean delay of the active voices (our reading of "latency-aligned
  dry").
- `adtTime` and `outGain` are additions to the listed parameters.
- The fixed 56 ms of the In front position is our choice (it exceeds the largest copy delay, 40 ms plus 20 % varispeed).

## Tests (`tests/adtsim_tests.cpp`, at 44.1 and 96 kHz)

Zero-detune 10 ms voice is an exact delayed copy; +10 cents shifts a 1 kHz sine by 5.8 Hz (+-1 Hz); octave voices;
pan, gain and direct; alignDirect; shelves; bounded feedback; ADT delay, position and latency, varispeed, mute and
phase; ADT LFO period at 120 and 60 BPM from a mock playhead; ids, presets and the shared checks.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina ADT Sim (`Odbl`, Fx|Delay)

Un raddoppio a voci (fino a quattro) e una modalità di double tracking automatico a nastro (ADT), scelte da `mode`
(Voices | Tape double). DSP originale scritto con tecniche pubbliche. Stereo, con i parametri comuni `mono` e `bypass`;
il sync (LFO dell'ADT) segue l'host (120 BPM se manca).

## Parametri

Modalità Voices, per voce k = 1..4:

| ID | Intervallo | Note |
|---|---|---|
| `onK` | bool | |
| `gainK` | -24 .. +6 dB | default -3 dB |
| `panK` | -100 .. +100 % | |
| `delayK` | 0 .. 60 ms | copia ritardata esatta senza detune e senza modulazione |
| `detuneK` | -50 .. +50 cent | |
| `depthK`, `rateK` | 0 .. 100 %, 0,05 .. 10 Hz | modulazione lenta di intonazione / tempo della voce |
| `feedbackK` | 0 .. 70 % | limitato (limiter + blocco DC) |
| `octaveK` | -1, 0, +1 | |

Globali: `direct` (attivo), `directGain`, `directPan`, `eqLow`, `eqHigh` (shelf di +-12 dB a 250 Hz e 5 kHz sulle
voci), `alignDirect`, `outGain` (-24 .. +12 dB).

Modalità Tape double: `adtTime` (1 .. 40 ms), `varispeed` (-20 .. +20 %, cambia il ritardo della copia), `position`
(Behind | In front), `lfoOn`, `lfoRate` / `lfoSync` / `lfoShape` (Sine, Triangle, Smooth random, Sample & hold) /
`lfoRange` (wow), `flutter` / `flutterRate`; per percorso (sorgente `src*`, copia `cpy*`): `Pan`, `Drive`, `Mute`,
`Phase`, `Level`.

## Comportamento

- Le voci usano un ritardo con scrittura e poi lettura (copia esatta con detune zero); detune e ottava usano un
  doppio grano scorrevole (3..24 ms). Le voci sono sommate, panoramizzate e modellate dagli shelf.
- ADT: la copia è la sorgente ritardata di `adtTime` * (1 + varispeed); `position` In front ritarda la sorgente di 56 ms fissi
  così la copia può anticipare, e il plugin comunica all'host quella latenza (solo con quell'impostazione).
- La latenza in modalità Voices e con posizione Behind è 0.

## Interpretazioni e scostamenti dalla nota di progetto

- `alignDirect` ritarda il segnale diretto del ritardo medio delle voci attive (nostra lettura di "dry allineato in
  latenza").
- `adtTime` e `outGain` sono aggiunte ai parametri elencati.
- I 56 ms fissi della posizione In front sono una nostra scelta (superano il massimo ritardo della copia, 40 ms più 20 % di varispeed).

## Test (`tests/adtsim_tests.cpp`, a 44,1 e 96 kHz)

Voce da 10 ms senza detune è una copia ritardata esatta; +10 cent sposta un seno da 1 kHz di 5,8 Hz (+-1 Hz);
voci d'ottava; pan, guadagno e diretto; alignDirect; shelf; feedback limitato; ritardo, posizione e latenza ADT,
varispeed, mute e fase; periodo dell'LFO ADT a 120 e 60 BPM da playhead simulato; id, preset e controlli condivisi.

</details>
