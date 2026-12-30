<details open>
<summary><b>EN English</b></summary>

# Officina Moving Sound Source (`Odop`, Fx|Spatial)

Moving-source simulation. A virtual source travels along a path on an X/Y plane that passes the listener (at the
origin); distance and direction drive gain, pan, motion pitch shift, air absorption and a small room. Stereo, with the
suite-wide `mono` (input summed, output identical on both channels) and `bypass`. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `startX`, `startY`, `endX`, `endY` | -1 .. 1 | -1, 0.3, 1, 0.3 | path end points (world units; Y up) |
| `bend` | -1 .. 1 | 0 | quadratic bow of the path (left of travel for positive values) |
| `trackTime` | 0.1 .. 20 s (log) | 2 s | duration of one pass; ignored when `sync` is not Off |
| `sync` | Off + 1/64 .. 8 bars, straight / dotted / triplet | Off | host tempo, fallback 120 BPM |
| `centerTime` | 0 .. 100 % | 50 % | moment of one pass at which the source is closest to the listener |
| `direction` | Forward, Reverse, Ping-pong | Forward | Ping-pong = forward pass, then a reverse pass |
| `trigger` | Manual, Host play, Input level | Manual | what starts a pass |
| `manualPad` | bool | off | every change of this switch starts a pass (when `trigger` is Manual) |
| `trigThreshold` | -60 .. 0 dB | -30 dB | level that starts a pass in Input level mode (extra) |
| `scale` | 1 .. 300 m (log) | 30 m | metres per world unit |
| `gainAmt` | 0 .. 100 % | 100 | distance attenuation |
| `panAmt` | 0 .. 100 % | 100 | pan from the azimuth of the source |
| `pitchAmt` | 0 .. 100 % | 100 | pitch shift from motion |
| `airDampAmt` | 0 .. 100 % | 50 | distance low-pass |
| `reverbAmt`, `reverbTime`, `reverbBright` | 0..100 %, 0.1 .. 5 s, 0..100 % | 30 %, 0.8 s, 50 % | room send, decay, high-frequency decay |
| `outGain` | -24 .. +12 dB | 0 | |

## Behaviour

- Position along the path: `u(tau)` with `tau` = time / pass length, piecewise linear so that the point closest to the
  listener (searched numerically on the path) is reached at `tau = centerTime`.
- Before the first pass the source is parked at the start of the path (the end for Reverse); after a pass it stays at
  the final position. A new trigger restarts the pass.
- Motion pitch shift: the signal goes through a delay line whose delay is `pitchAmt * distance_m / 343` s, so the pitch ratio is
  `1 - d(delay)/dt` (up when approaching, down when receding). The delay change per sample is limited to 0.9 samples
  (pitch ratio 0.1 .. 1.9) so that jumps (retrigger) never produce unbounded artefacts.
- Gain: `min(1, 0.25 / r) ^ gainAmt` with `r` in world units. Pan: balance law driven by `x / r` times `panAmt`
  (unity gain at the centre). Gain and pan are smoothed (5 ms).
- Air: two one-pole low-passes at `18 kHz * exp(-airDampAmt * distance_m / 60)` (min 600 Hz).
- Room: 8-line FDN (shared `Fdn`), send `reverbAmt * 2r / (r + 0.5)`, so the room stays while the direct sound fades.
- Trigger modes: Host play starts a pass when the transport starts; Input level starts a pass when the input peak
  exceeds `trigThreshold` while idle and re-arms once it drops below half that level.
- Output has a final safety clip; non-finite input samples are replaced by zero.

## Interpretations and deviations

- `trigThreshold` is an added parameter (the spec's energy trigger needs a level).
- The `manualPad` button is a switch: any change fires (the audio thread must not write parameters back).
- `scale` has an upper bound of 300 m so that the longest delay (2.6 s) is bounded.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Moving Sound Source (`Odop`, Fx|Spatial)

Simulazione di una sorgente in movimento. Una sorgente virtuale percorre un tracciato su un piano X/Y che passa
accanto all'ascoltatore (nell'origine); distanza e direzione guidano guadagno, pan, variazione di pitch dal moto, assorbimento
dell'aria e una piccola stanza. Stereo, con i parametri comuni `mono` (ingresso sommato, uscita identica sui due
canali) e `bypass`. DSP originale da tecniche pubbliche.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `startX`, `startY`, `endX`, `endY` | -1 .. 1 | -1, 0.3, 1, 0.3 | estremi del tracciato (unita' del mondo; Y in alto) |
| `bend` | -1 .. 1 | 0 | curvatura quadratica (a sinistra del moto se positiva) |
| `trackTime` | 0.1 .. 20 s (log) | 2 s | durata di un passaggio; ignorata se `sync` non e' Off |
| `sync` | Off + 1/64 .. 8 battute, normale / puntato / terzina | Off | tempo dell'host, ripiego 120 BPM |
| `centerTime` | 0 .. 100 % | 50 % | istante del passaggio in cui la sorgente e' piu' vicina |
| `direction` | Forward, Reverse, Ping-pong | Forward | Ping-pong = passaggio avanti e poi indietro |
| `trigger` | Manual, Host play, Input level | Manual | cosa avvia un passaggio |
| `manualPad` | bool | off | ogni cambio dell'interruttore avvia un passaggio (con `trigger` Manual) |
| `trigThreshold` | -60 .. 0 dB | -30 dB | livello che avvia il passaggio in modo Input level (extra) |
| `scale` | 1 .. 300 m (log) | 30 m | metri per unita' del mondo |
| `gainAmt` | 0 .. 100 % | 100 | attenuazione con la distanza |
| `panAmt` | 0 .. 100 % | 100 | pan dall'azimut della sorgente |
| `pitchAmt` | 0 .. 100 % | 100 | variazione di pitch dal moto |
| `airDampAmt` | 0 .. 100 % | 50 | passa-basso con la distanza |
| `reverbAmt`, `reverbTime`, `reverbBright` | 0..100 %, 0.1 .. 5 s, 0..100 % | 30 %, 0.8 s, 50 % | mandata stanza, decadimento, decadimento alte |
| `outGain` | -24 .. +12 dB | 0 | |

## Comportamento

- Posizione lungo il tracciato: `u(tau)` con `tau` = tempo / durata, lineare a tratti in modo che il punto piu'
  vicino all'ascoltatore (cercato numericamente) sia raggiunto a `tau = centerTime`.
- Prima del primo passaggio la sorgente e' ferma all'inizio del tracciato (alla fine per Reverse); dopo un passaggio
  resta nella posizione finale. Un nuovo avvio riparte da capo.
- Variazione di pitch dal moto: il segnale passa in una linea di ritardo il cui ritardo e' `pitchAmt * distanza_m / 343` s, quindi il
  rapporto di pitch e' `1 - d(ritardo)/dt` (su in avvicinamento, giu' in allontanamento). La variazione del ritardo
  per campione e' limitata a 0.9 campioni (rapporto 0.1 .. 1.9) cosi' i salti (riavvio) non producono artefatti
  illimitati.
- Guadagno: `min(1, 0.25 / r) ^ gainAmt` con `r` in unita' del mondo. Pan: legge di bilanciamento guidata da `x / r`
  per `panAmt` (guadagno unitario al centro). Guadagno e pan sono smussati (5 ms).
- Aria: due passa-basso a un polo a `18 kHz * exp(-airDampAmt * distanza_m / 60)` (min 600 Hz).
- Stanza: FDN a 8 linee (`Fdn` condiviso), mandata `reverbAmt * 2r / (r + 0.5)`: la stanza resta mentre il suono
  diretto cala.
- Modi di avvio: Host play avvia un passaggio all'avvio del trasporto; Input level lo avvia quando il picco in
  ingresso supera `trigThreshold` a riposo e si riarma sotto meta' di quel livello.
- L'uscita ha un clip di sicurezza finale; i campioni non finiti in ingresso diventano zero.

## Interpretazioni e deviazioni

- `trigThreshold` e' un parametro aggiunto (il trigger a energia della specifica richiede un livello).
- Il pulsante `manualPad` e' un interruttore: ogni cambio avvia (il thread audio non puo' riscrivere parametri).
- `scale` ha un massimo di 300 m per limitare il ritardo massimo (2.6 s).

</details>
