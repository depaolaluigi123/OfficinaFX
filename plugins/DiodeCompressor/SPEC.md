<details open>
<summary><b>EN English</b></summary>

# Officina Diode Compressor (`Odio`)

Diode-bridge style compressor with a peak limiter and a sibilance emphasis in the sidechain.

## Parameters

- `input` -20...+20 dB, `compress` 0...100 (threshold = -0.4 dB per step), `ratio` 1.5...20 (20 = infinity), `attack` 0.1...20 ms, `releaseComp` 50...2000 ms, `output` -24...+24 dB, `mix`.
- `limit` + `limitLevel` -20...0 dBFS + `releaseLimit` 20...800 ms: brickwall peak limiter after the output gain (the ceiling is never exceeded by the wet signal).
- `deEss` (Off | 4k | 6k | 8k | 10k): +12 dB peaking emphasis in the compressor sidechain only, so sibilance triggers more reduction; `analog` 0...100 % (odd-harmonic diode-style saturation).

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Stereo-linked peak detector, 6 dB knee, attack/release applied to the reduction in dB. The limiter reaches ceiling/peak instantly and recovers smoothly (zero latency, no look-ahead). Zero latency overall. No noise source.

## GUI

Two 'bead' lanes (compressor and limiter reduction) with tick marks, compressor and limiter sections; violet accent.

## Tests

Limiter ceiling respected (sine and full-scale noise, brickwall); sibilance emphasis increases the reduction for 8 kHz vs 500 Hz and is neutral when off; static ratio; compress knob moves the threshold; analog adds odd harmonics only; mix 0 = dry; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Diode Compressor (`Odio`)

Compressore in stile ponte a diodi con limitatore di picco ed enfasi delle sibilanti nel sidechain.

## Parametri

- `input` -20...+20 dB, `compress` 0...100 (soglia = -0,4 dB per passo), `ratio` 1,5...20 (20 = infinito), `attack` 0,1...20 ms, `releaseComp` 50...2000 ms, `output` -24...+24 dB, `mix`.
- `limit` + `limitLevel` -20...0 dBFS + `releaseLimit` 20...800 ms: limitatore di picco brickwall dopo il guadagno d'uscita (il segnale wet non supera mai il tetto).
- `deEss` (Off | 4k | 6k | 8k | 10k): enfasi peaking da +12 dB solo nel sidechain del compressore, cosi' le sibilanti provocano piu' riduzione; `analog` 0...100 % (saturazione a diodi con armoniche dispari).

Tutti i plugin della suite hanno anche `mono` e il `bypass` dell'host. I nomi dei parametri sono in inglese; i testi della GUI sono in inglese/italiano.

## Note di implementazione

- Rilevatore di picco collegato stereo, knee 6 dB, attacco/rilascio applicati alla riduzione in dB. Il limitatore raggiunge subito tetto/picco e recupera dolcemente (latenza zero, niente look-ahead). Latenza complessiva zero. Nessuna sorgente di rumore.

## GUI

Due corsie con 'perla' (riduzione di compressore e limitatore) con tacche, sezioni compressore e limitatore; accento viola.

## Test

Tetto del limitatore rispettato (sinusoide e rumore a fondo scala, brickwall); l'enfasi delle sibilanti aumenta la riduzione a 8 kHz rispetto a 500 Hz ed e' neutra se spenta; rapporto statico; la manopola compress sposta la soglia; analog aggiunge solo armoniche dispari; mix 0 = dry; piu' i controlli generici. Girano a 44,1 e 96 kHz.

Licenza: GPLv3. Tutto il codice e' originale e scritto con tecniche pubbliche.

</details>
