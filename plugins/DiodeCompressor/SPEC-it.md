[English](SPEC.md) | **Italiano**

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
