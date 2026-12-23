[English](SPEC.md) | **Italiano**

# Officina Smooth Compressor (`Osmc`)

Compressore moderno, pulito e musicale: il cavallo di battaglia di tutti i giorni.

## Parametri

- `threshold` -60...0 dB, `ratio` 1...50 (50 = infinito), `attack` 0,01...500 ms, `release` 1...5000 ms, `autoRelease` (dipendente dal programma), `releaseSync` (Off | 1/64 | 1/32 | 1/16 | 1/8 | 1/4 | 1/2 | 1 bar: il rilascio e' pari alla durata della nota al tempo dell'host, battuta in 4/4).
- `punch` 0...100 %: la riduzione parte solo dopo 0...30 ms dall'inizio di ogni transiente. `character` (Electro: knee stretto da 2 dB, rilascio piu' rapido a bassa riduzione | Opto: knee che cresce col rapporto, rilascio piu' lento ad alta riduzione), `tone` (Warm: armoniche di basso ordine proporzionali alla riduzione | Smooth).
- `limiter` (limitatore di sicurezza a -0,1 dBFS), `makeup` -12...+30 dB + `autoMakeup`, `mix`, `analog` 0...100 % (armoniche e fruscio fino a -100 dBFS), `outGain`, `simple` (vista GUI con solo Soglia, Guadagno e Attacco).

Tutti i plugin della suite hanno anche `mono` e il `bypass` dell'host. I nomi dei parametri sono in inglese; i testi della GUI sono in inglese/italiano.

## Note di implementazione

- Rilevatore di picco collegato stereo (rilascio 10 ms), riduzione lisciata in dB. Un rilascio sincronizzato e' esattamente la durata musicale (il carattere non lo modifica). Il parametro `simple` riguarda solo l'editor. Latenza zero.

## GUI

Storico scorrevole della riduzione di guadagno, curva di trasferimento con punto di lavoro in tempo reale, controlli con vista Semplice; accento menta.

## Test

Rapporti statici entro 0,5 dB; knee Opto piu' morbido; punch ritarda l'inizio (5 ms dopo un gradino); il sync del rilascio segue il tempo dell'host (playhead finto, 500 ms a 120 bpm, 1 s a 60 bpm) e Off lo ignora; rilascio auto piu' rapido dopo brevi picchi; tetto del limitatore; armoniche Warm; makeup automatico e mix 0 = dry; nessun rumore se analog non e' alzato; piu' i controlli generici. Girano a 44,1 e 96 kHz.

Licenza: GPLv3. Tutto il codice e' originale e scritto con tecniche pubbliche.
