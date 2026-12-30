<details open>
<summary><b>EN English</b></summary>

# Officina Loudness Meter (`Olou`, Fx|Analyzer)

Loudness meter after ITU-R BS.1770 and EBU R128, implemented from the public standards on the shared `LoudnessMeter`
(K-weighting, 400 ms momentary, 3 s short-term, gated integration, loudness range). Stereo in/out with the suite-wide
`mono` and `bypass` parameters.

## Audio path and latency
The audio is delayed by a fixed lookahead (about 1.6 ms, reported to the host as latency; bypass compensates it) and is
otherwise unchanged, bit-exact, unless `truePeakLimiter` is on. Non-finite samples become 0; the suite-wide `mono`
switch only affects the output, never the measurement.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `preset` | EBU R128 -23, ATSC -24, Streaming -14, Podcast -16, Custom | EBU R128 -23 | the editor loads target, ceiling and warning range when a standard is chosen; the DSP never reads it |
| `target` | -40 .. -5 LUFS | -23 | marker on the display and history |
| `truePeakMax` | -9 .. 0 dBTP | -1 | ceiling of the limiter |
| `shortMax`, `shortMin` | -40 .. 0, -50 .. -10 LUFS | -20, -26 | warning band drawn on the history |
| `momentaryScale` | EBU +9, EBU +18 | EBU +9 | history range: target -18 .. +9 LU or -36 .. +18 LU |
| `channels` | Stereo, Mono | Stereo | Mono measures (L+R)/2 as a single channel |
| `followTransport` | bool | off | a new run starts when the host starts playing; integration pauses while stopped |
| `integration` | Play, Pause, Reset | Play | Reset clears the measurement once, then behaves as Pause |
| `inputGain` | -24 .. +24 dB | 0 | applied to the measurement only, the audio is not changed |
| `truePeakLimiter` | bool | off | lookahead limiter at `truePeakMax` |
| `hpOn`, `hpFreq` | bool, 20 .. 500 Hz | off, 80 | 2nd-order high-pass before the K-weighting (dialogue-style checks) |
| `lpOn`, `lpFreq` | bool, 2 .. 20 kHz | off, 8000 | 2nd-order low-pass before the K-weighting |
| `meterMode` | L/R, Sum/Diff | L/R | channels of the PPM-style bars (Sum = (L+R)/2, Diff = (L-R)/2) |

## Displays
Momentary, short-term, integrated, loudness range and true-peak maximum (numeric panel with the Reset button); a history
graph (one point per second, up to one hour) with the target, the warning band and the chosen scale; stereo PPM-style bars
(3 ms attack, 20 dB per 1.5 s fall) and an overload counter (number of excursions to full scale or more). The bars and the
counter read the delayed output, so they are aligned with what is heard (this is the display delay compensation).
The true-peak maximum is taken from the unfiltered signal, after input gain and the limiter, with 4x oversampling.

## Limiter
Four-times oversampled peak detection (the shared detector, 6 samples of detection delay), the required gain is passed
through a running minimum over 2W-1 samples and a mean over W samples (W = 1 ms), so the gain is at or below the
requirement for every point in a W-sample window around the audio sample (the lookahead sits in the middle of it), then
an 80 ms release.

## Presets
Default, Broadcast ATSC, Streaming, Podcast, Dialogue Check, Safe Ceiling, Mono Check, Wide Scale.

## Tests
Shared checks plus: 1 kHz sine at -23 dBFS peak on both channels reads -23.0 +-0.1 LUFS; on one channel -26.0 +-0.1;
Mono mode; gating ignores 10 s of silence and a passage 22 LU lower; momentary and short-term of a steady tone;
true peak of a full-scale fs/4 sine at 45 degrees phase within +-0.1 dB of 0 dBTP while its sample peak is -3.01 dB;
limiter off = pure delay; limiter keeps a band-limited over-full-scale signal under the ceiling (+0.1 dB, the detector
accuracy); pause, reset and Reset state; input gain and filters; bar meters and overload counter; history. All at 44.1
and 96 kHz.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Loudness Meter (`Olou`, Fx|Analyzer)

Misuratore di loudness secondo ITU-R BS.1770 ed EBU R128, realizzato dagli standard pubblici sul `LoudnessMeter` condiviso
(pesatura K, momentaneo 400 ms, breve termine 3 s, integrazione con gate, gamma di loudness). Ingresso/uscita stereo con
i parametri `mono` e `bypass` comuni a tutta la suite.

## Percorso audio e latenza
L'audio è ritardato di un lookahead fisso (circa 1,6 ms, comunicato all'host come latenza; il bypass la compensa) e per il
resto è invariato bit per bit, a meno che `truePeakLimiter` sia attivo. I campioni non finiti diventano 0; l'interruttore
`mono` della suite agisce solo sull'uscita, mai sulla misura.

## Parametri

| ID | Intervallo | Predefinito | Note |
|---|---|---|---|
| `preset` | EBU R128 -23, ATSC -24, Streaming -14, Podcast -16, Personalizzato | EBU R128 -23 | l'editor carica obiettivo, tetto e intervallo di avviso quando si sceglie uno standard; il DSP non lo legge |
| `target` | -40 .. -5 LUFS | -23 | indicatore sul display e sullo storico |
| `truePeakMax` | -9 .. 0 dBTP | -1 | tetto del limiter |
| `shortMax`, `shortMin` | -40 .. 0, -50 .. -10 LUFS | -20, -26 | fascia di avviso disegnata sullo storico |
| `momentaryScale` | EBU +9, EBU +18 | EBU +9 | intervallo dello storico: obiettivo -18 .. +9 LU oppure -36 .. +18 LU |
| `channels` | Stereo, Mono | Stereo | Mono misura (L+R)/2 come canale singolo |
| `followTransport` | bool | off | una nuova misura parte quando l'host avvia la riproduzione; l'integrazione è in pausa a trasporto fermo |
| `integration` | Avvia, Pausa, Azzera | Avvia | Azzera cancella la misura una volta, poi si comporta come Pausa |
| `inputGain` | -24 .. +24 dB | 0 | applicato solo alla misura, l'audio non cambia |
| `truePeakLimiter` | bool | off | limiter con lookahead a `truePeakMax` |
| `hpOn`, `hpFreq` | bool, 20 .. 500 Hz | off, 80 | passa-alto del 2° ordine prima della pesatura K (controlli tipo dialogo) |
| `lpOn`, `lpFreq` | bool, 2 .. 20 kHz | off, 8000 | passa-basso del 2° ordine prima della pesatura K |
| `meterMode` | S/D, Somma/Diff | S/D | canali delle barre tipo PPM (Somma = (L+R)/2, Diff = (L-R)/2) |

## Visualizzazioni
Momentaneo, breve termine, integrato, gamma di loudness e massimo del picco reale (pannello numerico con pulsante Azzera);
un grafico dello storico (un punto al secondo, fino a un'ora) con obiettivo, fascia di avviso e scala scelta; barre stereo
tipo PPM (attacco 3 ms, caduta di 20 dB in 1,5 s) e contatore di overload (numero di escursioni a fondo scala o oltre). Le
barre e il contatore leggono l'uscita ritardata, quindi sono allineate a ciò che si ascolta (compensazione del ritardo
del display). Il massimo del picco reale è preso dal segnale non filtrato, dopo il guadagno d'ingresso e il limiter, con
sovracampionamento 4x.

## Limiter
Rilevamento del picco con sovracampionamento 4x (rivelatore condiviso, 6 campioni di ritardo di rilevamento); il guadagno
richiesto passa in un minimo mobile su 2W-1 campioni e in una media su W campioni (W = 1 ms), così il guadagno è pari o
inferiore alla richiesta in tutta una finestra di W campioni attorno al campione audio (il lookahead lo pone al centro),
poi un rilascio di 80 ms.

## Preset
Default, Broadcast ATSC, Streaming, Podcast, Dialogue Check, Safe Ceiling, Mono Check, Wide Scale.

## Test
Controlli comuni più: una sinusoide a 1 kHz a -23 dBFS di picco su entrambi i canali legge -23,0 +-0,1 LUFS; su un solo
canale -26,0 +-0,1; modo Mono; il gate ignora 10 s di silenzio e un passaggio 22 LU più basso; momentaneo e breve termine
di un tono stazionario; picco reale di una sinusoide a fondo scala a fs/4 con fase 45 gradi entro +-0,1 dB da 0 dBTP mentre
il picco di campione è -3,01 dB; limiter spento = solo ritardo; il limiter mantiene sotto il tetto (+0,1 dB, precisione
del rivelatore) un segnale a banda limitata oltre il fondo scala; pausa, azzeramento e stato Azzera; guadagno d'ingresso e
filtri; barre e contatore di overload; storico. Tutti a 44,1 e 96 kHz.

</details>
