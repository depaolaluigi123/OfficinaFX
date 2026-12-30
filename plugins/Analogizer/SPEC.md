<details open>
<summary><b>EN English</b></summary>

# Officina Analogizer (`Oang`)

"Analog feel" master chain driven by a single Intensity knob: gentle transient rounding, low-order colour, density lift and a tone tilt, all scaled together. One switch turns the effect on and off. Intensity 0 is transparent.

## Parameters

Ids in `src/AnalogizerIds.h`.

- `active`: on/off [on]. Off is an exact null (dry path delayed by the latency).
- `intensity`: 0..100 % [50], step 1. Scales every stage of the chain (table below). 15 % is light; 100 % is clearly coloured.
- Plus `mono` and the host `bypass`.
- Meters (not parameters): input peaks L/R, output peaks L/R, and two activity LEDs (CH1/CH2) that light when the effect changes that channel by more than 0.1 dB over the last ~20 ms.
- Presets: Default (50 %), Subtle (15 %), Strong (75 %), Extreme (100 %).

## Amounts

Every amount is a piecewise-linear function of i = intensity / 100 with anchors at i = 0, 0.15, 0.5 and 1 (`tuning::kTable` and `tuning::amountsFor` in `src/AnalogizerEngine.h`).

| Amount | 0 % | 15 % | 50 % | 100 % |
|---|---|---|---|---|
| Max gain reduction (dB) | 0 | 1.5 | 3 | 5 |
| Dead band, fast/slow ratio (dB) | 5 | 5 | 3.75 | 2.5 |
| Density lift (dB) | 0 | 0.8 | 2 | 3.5 |
| Density centre (dBFS) | -32 | -32 | -29 | -26 |
| Density width (dB) | 2.5 | 2.5 | 3.5 | 5 |
| Saturator q (2nd order term) | 0 | 0.0239 | 0.08 | 0.24 |
| Saturator k (inverse softness) | 0 | 1/3 | 1/2 | 1/1.2 |
| Presence bell 6.5 kHz, Q 0.6 (dB) | 0 | 0 | +1.0 | +2.0 |
| High shelf 14 kHz (dB) | 0 | -0.4 | -1.5 | -2.5 |
| Bell 100 Hz, Q 0.7 (dB) | 0 | +0.3 | +0.8 | +1.5 |
| Output trim (dB) | 0 | +0.11 | 0 | 0 |

The trims at 50 % and 100 % are placeholders to be calibrated with the loudness test.

## DSP

1. Transient rounding: dual envelope (0.3 ms fast / 15 ms slow), stereo linked, smooth gain reduction up to the maximum above, starting past the dead band on the fast/slow ratio; the reduction reaches its maximum over about 6 dB.
2. Colour: 4x oversampled asymmetric soft saturator followed by a DC blocker. With k = max(k, 1e-3), t = clamp(q/k, 0, 0.9), b = atanh(t): y = (tanh(k x + b) - t) / (k (1 - t^2)). Unit slope at 0, monotonic and bounded for any input; the quadratic term is negative (same harmonics). At intensity 0 the formula is bypassed (y = x).
3. Density: level-dependent lift of low-level detail with the amount, centre and width above; returns in 25 ms, drops in 1 ms when the level rises; stereo linked.
4. Tone: high shelf at 14 kHz, bell at 100 Hz, presence bell at 6.5 kHz.
5. Output trim.
6. Below 2 % intensity the wet path is faded into the delayed dry signal, so intensity 0 is an exact null against the delayed input.

Intensity smoothing: one pole of about 30 ms. While the smoothed value is still moving, the host block is processed in chunks of at most 32 samples through all three passes, and the amounts and filter coefficients are refreshed for each chunk (filter states are never reset, so there are no clicks). When it is within 1e-4 of the target it snaps, and the whole block is processed at once. After `prepare` or `reset` the first call snaps to the parameter value (no ramp from a stale value).

## Latency

Oversampler latency (linear-phase FIR, 4x), reported to the host. The dry path is delayed by the same amount.

## Tests

Run at 44.1 and 96 kHz (`tests/analogizer_tests.cpp`):

- Off nulls (max difference < 1e-6); intensity 0 with the switch on is transparent (difference < 1e-4 of the peak, LEDs dark).
- Pink noise at -18 dBFS keeps its loudness within 0.5 LU at 15, 50 and 100 %.
- THD of 1 kHz at -12 dBFS: 0.3 % at 15 %, 1.0 % at 50 %, 3.0 % at 100 % (each within 25 % relative), second harmonic more than twice the third; THD grows monotonically over 0, 15, 30, 50, 75, 100 %.
- Drum-burst peak reduction at 100 % greater than at 15 %, and between 1 and 4.5 dB at 50 %.
- Low-level lift of a 1 kHz sine at -55 dBFS relative to intensity 0: 0.8, 2 and 3.5 dB at 15, 50 and 100 % (tolerance 0.5 dB).
- Tone at 50 % relative to 1 kHz: 100 Hz +0.3..+1.3 dB, 6.5 kHz +0.3..+1.3 dB, 18 kHz -2.2..-0.6 dB.
- Intensity jumps 0 -> 100 -> 0 on a 200 Hz sine do not click; a moving intensity stays smooth with odd block sizes.
- Output identical (null < -100 dB) for block sizes 64 and 512 at a steady intensity.
- Output bounded (|y| < 16) at 100 %; LEDs stay below 0.1 dB when quiet or off, light when active, and follow each channel independently.
- Fuzz, state round trip, mono switch, bypass, latency, translations, parameter text, presets, editor render.

## Known limits

- The LEDs show change over a 20 ms window, so very short events may not light them.
- The effect is not level-calibrated for material far below -40 dBFS or above 0 dBFS.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Analogizer (`Oang`)

Catena master "carattere analogico" governata da una sola manopola Intensity: arrotondamento dolce dei transienti, colore di ordine basso, sollevamento della densità e inclinazione tonale, tutto scalato insieme. Un interruttore attiva e disattiva l'effetto. Con intensità 0 l'effetto è trasparente.

## Parametri

Id in `src/AnalogizerIds.h`.

- `active`: on/off [on]. Off è un null esatto (percorso dry ritardato della latenza).
- `intensity`: 0..100 % [50], passo 1. Scala ogni stadio della catena (tabella sotto). Il 15 % è leggero; il 100 % è decisamente colorato.
- Più `mono` e il `bypass` dell'host.
- Meter (non parametri): picchi di ingresso L/R, picchi di uscita L/R e due LED di attività (CH1/CH2) che si accendono quando l'effetto modifica quel canale di più di 0.1 dB nelle ultime ~20 ms.
- Preset: Default (50 %), Subtle (15 %), Strong (75 %), Extreme (100 %).

## Quantità

Ogni quantità è una funzione lineare a tratti di i = intensity / 100 con ancore a i = 0, 0.15, 0.5 e 1 (`tuning::kTable` e `tuning::amountsFor` in `src/AnalogizerEngine.h`).

| Quantità | 0 % | 15 % | 50 % | 100 % |
|---|---|---|---|---|
| Riduzione di guadagno massima (dB) | 0 | 1.5 | 3 | 5 |
| Zona morta, rapporto veloce/lento (dB) | 5 | 5 | 3.75 | 2.5 |
| Sollevamento densità (dB) | 0 | 0.8 | 2 | 3.5 |
| Centro densità (dBFS) | -32 | -32 | -29 | -26 |
| Larghezza densità (dB) | 2.5 | 2.5 | 3.5 | 5 |
| Saturatore q (termine di 2° ordine) | 0 | 0.0239 | 0.08 | 0.24 |
| Saturatore k (inverso della morbidezza) | 0 | 1/3 | 1/2 | 1/1.2 |
| Bell di presenza 6.5 kHz, Q 0.6 (dB) | 0 | 0 | +1.0 | +2.0 |
| Shelf alto 14 kHz (dB) | 0 | -0.4 | -1.5 | -2.5 |
| Bell 100 Hz, Q 0.7 (dB) | 0 | +0.3 | +0.8 | +1.5 |
| Trim in uscita (dB) | 0 | +0.11 | 0 | 0 |

I trim al 50 % e al 100 % sono provvisori, da tarare con il test di loudness.

## DSP

1. Arrotondamento dei transienti: doppio inviluppo (0.3 ms veloce / 15 ms lento), collegato in stereo, riduzione di guadagno morbida fino al massimo indicato, che inizia oltre la zona morta sul rapporto veloce/lento; la riduzione raggiunge il massimo su circa 6 dB.
2. Colore: saturatore morbido asimmetrico sovracampionato 4x, seguito da un blocco DC. Con k = max(k, 1e-3), t = clamp(q/k, 0, 0.9), b = atanh(t): y = (tanh(k x + b) - t) / (k (1 - t^2)). Pendenza unitaria in 0, monotono e limitato per qualsiasi ingresso; il termine quadratico è negativo (stesse armoniche). Con intensità 0 la formula è esclusa (y = x).
3. Densità: sollevamento del dettaglio a basso livello dipendente dal livello, con quantità, centro e larghezza indicati; torna in 25 ms, scende in 1 ms quando il livello sale; collegato in stereo.
4. Tono: shelf alto a 14 kHz, bell a 100 Hz, bell di presenza a 6.5 kHz.
5. Trim in uscita.
6. Sotto il 2 % di intensità il percorso wet sfuma nel dry ritardato, così con intensità 0 si ha un null esatto rispetto all'ingresso ritardato.

Smorzamento dell'intensità: un polo di circa 30 ms. Finché il valore smorzato si muove, il blocco dell'host è elaborato a pezzi di al massimo 32 campioni attraverso tutti e tre i passaggi, e quantità e coefficienti dei filtri sono aggiornati a ogni pezzo (gli stati dei filtri non vengono mai azzerati, quindi niente click). Quando è entro 1e-4 dal bersaglio vi si aggancia e l'intero blocco è elaborato in una volta. Dopo `prepare` o `reset` la prima chiamata si aggancia al valore del parametro (nessuna rampa da un valore vecchio).

## Latenza

Latenza del sovracampionatore (FIR a fase lineare, 4x), comunicata all'host. Il percorso dry è ritardato della stessa quantità.

## Test

Eseguiti a 44.1 e 96 kHz (`tests/analogizer_tests.cpp`):

- Off annulla (differenza massima < 1e-6); intensità 0 con interruttore acceso è trasparente (differenza < 1e-4 del picco, LED spenti).
- Rumore rosa a -18 dBFS mantiene la loudness entro 0.5 LU a 15, 50 e 100 %.
- THD di 1 kHz a -12 dBFS: 0.3 % al 15 %, 1.0 % al 50 %, 3.0 % al 100 % (ognuno entro il 25 % relativo), seconda armonica oltre il doppio della terza; la THD cresce in modo monotono su 0, 15, 30, 50, 75, 100 %.
- Riduzione del picco di un burst di batteria al 100 % maggiore che al 15 %, e tra 1 e 4.5 dB al 50 %.
- Sollevamento a basso livello di una sinusoide a 1 kHz a -55 dBFS rispetto a intensità 0: 0.8, 2 e 3.5 dB a 15, 50 e 100 % (tolleranza 0.5 dB).
- Tono al 50 % rispetto a 1 kHz: 100 Hz +0.3..+1.3 dB, 6.5 kHz +0.3..+1.3 dB, 18 kHz -2.2..-0.6 dB.
- Salti di intensità 0 -> 100 -> 0 su una sinusoide a 200 Hz senza click; un'intensità in movimento resta liscia con dimensioni di blocco irregolari.
- Uscita identica (null < -100 dB) con blocchi da 64 e 512 a intensità stabile.
- Uscita limitata (|y| < 16) al 100 %; i LED restano sotto 0.1 dB quando c'è silenzio o l'effetto è spento, si accendono quando è attivo e seguono ogni canale in modo indipendente.
- Fuzz, round trip dello stato, mono, bypass, latenza, traduzioni, testo dei parametri, preset, rendering dell'editor.

## Limiti noti

- I LED mostrano la variazione su una finestra di 20 ms, quindi eventi molto brevi possono non accenderli.
- L'effetto non è tarato per materiale molto sotto -40 dBFS o sopra 0 dBFS.

Testi GUI inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
