<details open>
<summary><b>EN English</b></summary>

# Officina EnvelopeFX (`Oenv`, Fx|Modulation)

Transient-triggered envelope effects. Every detected transient starts an envelope that falls linearly from 1 to 0 over
`envLength`; the envelope sweeps volume, a low-cut and a high-cut filter, a stutter and a delay at once. Stereo, with
the suite-wide `mono` (input summed, output identical on both channels) and `bypass`. Original DSP from public
techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `envLength` | 10 ms .. 4 s (log) | 300 ms | ignored when `sync` is not Off |
| `sync` | Off + 1/64 .. 8 bars, straight / dotted / triplet | Off | host tempo, fallback 120 BPM; length limited to 8 s |
| `sensitivity` | 0 .. 100 % | 50 | transient detector |
| `volumeRange` | -100 .. +100 % | -50 | gain = 1 + range * e (-100 %: swell from silence; +100 %: boost up to +6 dB) |
| `lowCutRange`, `lowCutRes` | 0 .. 100 %, 0 .. 100 % | 0, 20 | high-pass cutoff `20 Hz * 600^(range * e)` (up to 12 kHz) |
| `highCutRange`, `highCutRes` | 0 .. 100 %, 0 .. 100 % | 0, 20 | low-pass cutoff `20 kHz / 200^(range * e)` (down to 100 Hz) |
| `glitchRange` | 0 .. 100 % | 0 | probability that an envelope stutters |
| `delayRange` | 0 .. 100 % | 0 | delay send (extra: the spec lists no send level) |
| `delayTimeFactor` | 0.0625 .. 1 (log) | 0.25 | delay time = factor * envelope length (max 4 s) |
| `delayFeedback` | 0 .. 95 % | 40 | |
| `delayLowCut`, `delayLowRes` | 20 Hz .. 2 kHz, 0 .. 100 % | 100 Hz, 0 | high-pass in the feedback loop |
| `delayHighCut`, `delayHighRes` | 500 Hz .. 20 kHz, 0 .. 100 % | 8 kHz, 0 | low-pass in the feedback loop |
| `mix` | 0 .. 100 % | 100 | |

Resonance maps to Q = 0.707 .. 4 (exponential).

## Behaviour

- Detector: fast peak follower (instant attack, 10 ms release) against a slow RMS (50 ms). An onset is a fast peak
  above `14 - 9 * sensitivity` dB over the previous slow value and above a floor of `-20 - 40 * sensitivity` dBFS.
  It re-arms when the ratio falls below half the onset ratio; at least 20 ms between triggers. A trigger restarts a
  running envelope. A steady tone triggers only at its start.
- Idle: with no envelope the signal path is exactly the input (filters are cross-faded to zero, gain is 1); with
  `mix` 0, or all ranges 0, the output equals the input bit for bit (apart from the delay tail, which needs
  `delayRange` > 0).
- Stutter: the first slice after the transient (envelope / 8, limited to 5 .. 120 ms) is passed through and recorded,
  then repeated (0.5 ms edge fades, 1.5 ms cross-fade) until the envelope ends. The decision uses a deterministic
  pseudo-random generator.
- Delay: fed by the processed signal times `delayRange * e`; the echo is added to the output. The feedback goes
  through DC blocker, high-pass, low-pass, a soft limiter (ceiling 4) and is scaled by `1 / max(1, Q)` so that
  resonance cannot make the loop unstable. The time follows its target with a 50 ms smoothing.
- Output has a final safety clip; non-finite input samples are replaced by zero.

## Interpretations and deviations

- `delayRange` is an added parameter (send level of the envelope delay).
- The filter ranges are 0 .. 100 % (unipolar); only `volumeRange` is bipolar.
- The envelope shape is a fixed linear decay.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina EnvelopeFX (`Oenv`, Fx|Modulation)

Effetti a inviluppo innescati dai transienti. Ogni transiente rilevato avvia un inviluppo che scende linearmente da 1
a 0 in `envLength`; l'inviluppo muove insieme volume, un taglio dei bassi e uno degli alti, uno stutter e un delay.
Stereo, con i parametri comuni `mono` (ingresso sommato, uscita identica sui due canali) e `bypass`. DSP originale da
tecniche pubbliche.

## Parametri

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `envLength` | 10 ms .. 4 s (log) | 300 ms | ignorata se `sync` non e' Off |
| `sync` | Off + 1/64 .. 8 battute, normale / puntato / terzina | Off | tempo dell'host, ripiego 120 BPM; durata limitata a 8 s |
| `sensitivity` | 0 .. 100 % | 50 | rilevatore di transienti |
| `volumeRange` | -100 .. +100 % | -50 | guadagno = 1 + range * e (-100 %: crescendo dal silenzio; +100 %: spinta fino a +6 dB) |
| `lowCutRange`, `lowCutRes` | 0 .. 100 %, 0 .. 100 % | 0, 20 | taglio del passa-alto `20 Hz * 600^(range * e)` (fino a 12 kHz) |
| `highCutRange`, `highCutRes` | 0 .. 100 %, 0 .. 100 % | 0, 20 | taglio del passa-basso `20 kHz / 200^(range * e)` (fino a 100 Hz) |
| `glitchRange` | 0 .. 100 % | 0 | probabilita' che un inviluppo faccia stutter |
| `delayRange` | 0 .. 100 % | 0 | mandata al delay (extra: la specifica non indica un livello) |
| `delayTimeFactor` | 0.0625 .. 1 (log) | 0.25 | tempo del delay = fattore * durata inviluppo (max 4 s) |
| `delayFeedback` | 0 .. 95 % | 40 | |
| `delayLowCut`, `delayLowRes` | 20 Hz .. 2 kHz, 0 .. 100 % | 100 Hz, 0 | passa-alto nel loop di feedback |
| `delayHighCut`, `delayHighRes` | 500 Hz .. 20 kHz, 0 .. 100 % | 8 kHz, 0 | passa-basso nel loop di feedback |
| `mix` | 0 .. 100 % | 100 | |

La risonanza corrisponde a Q = 0.707 .. 4 (esponenziale).

## Comportamento

- Rilevatore: inseguitore di picco veloce (attacco istantaneo, rilascio 10 ms) contro un RMS lento (50 ms). Un attacco
  e' un picco veloce sopra `14 - 9 * sensitivity` dB rispetto al valore lento precedente e sopra una soglia di
  `-20 - 40 * sensitivity` dBFS. Si riarma quando il rapporto scende sotto meta' di quello di attacco; almeno 20 ms
  tra due avvii. Un nuovo avvio riparte da capo. Un tono costante avvia solo al suo inizio.
- A riposo: senza inviluppo il percorso del segnale e' esattamente l'ingresso (i filtri sfumano a zero, il guadagno e'
  1); con `mix` 0, o con tutti i range a 0, l'uscita e' identica all'ingresso bit per bit (a parte la coda del delay,
  che richiede `delayRange` > 0).
- Stutter: la prima fetta dopo il transiente (inviluppo / 8, limitata a 5 .. 120 ms) passa e viene registrata, poi
  ripetuta (dissolvenze di 0.5 ms ai bordi, crossfade 1.5 ms) fino alla fine dell'inviluppo. La scelta usa un
  generatore pseudo-casuale deterministico.
- Delay: alimentato dal segnale elaborato per `delayRange * e`; l'eco si somma all'uscita. Il feedback passa da
  blocco DC, passa-alto, passa-basso, limitatore morbido (tetto 4) ed e' scalato di `1 / max(1, Q)`, cosi' la
  risonanza non puo' rendere instabile il loop. Il tempo segue l'obiettivo con smussamento di 50 ms.
- L'uscita ha un clip di sicurezza finale; i campioni non finiti in ingresso diventano zero.

## Interpretazioni e deviazioni

- `delayRange` e' un parametro aggiunto (livello di mandata del delay a inviluppo).
- I range dei filtri sono 0 .. 100 % (unipolari); solo `volumeRange` e' bipolare.
- La forma dell'inviluppo e' un decadimento lineare fisso.

</details>
