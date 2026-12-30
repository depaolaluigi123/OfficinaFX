<details open>
<summary><b>EN English</b></summary>

# Officina Smooth Compressor (`Osmc`)

Modern, clean, musical compressor: the everyday workhorse.

## Parameters

- `threshold` -60...0 dB, `ratio` 1...50 (50 = infinity), `attack` 0.01...500 ms, `release` 1...5000 ms, `autoRelease` (program-dependent), `releaseSync` (Off | 1/64 | 1/32 | 1/16 | 1/8 | 1/4 | 1/2 | 1 bar: release equals the note length at the host tempo, 4/4 bar).
- `punch` 0...100 %: the reduction starts only after 0...30 ms from the onset of each transient. `character` (Electro: tight 2 dB knee, release faster at low reduction | Opto: knee growing with the ratio, release slower at high reduction), `tone` (Warm: low-order harmonics proportional to the reduction | Smooth).
- `limiter` (safety limiter at -0.1 dBFS), `makeup` -12...+30 dB + `autoMakeup`, `mix`, `analog` 0...100 % (harmonics and hiss up to -100 dBFS), `outGain`, `simple` (GUI view with only Threshold, Gain and Attack).

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Stereo-linked peak detector (10 ms release), reduction smoothed in dB. A synced release is the exact musical length (the character does not modify it). The `simple` parameter only affects the editor. Zero latency.

## GUI

Scrolling gain-reduction history, transfer curve with a live operating point, controls with a Simple view; mint accent.

## Tests

Static ratios within 0.5 dB; Opto knee softer; punch delays the onset (5 ms after a step); release sync follows the host tempo (mock playhead, 500 ms at 120 bpm, 1 s at 60 bpm) and Off ignores it; auto release faster after short bursts; limiter ceiling; warm harmonics; auto makeup and mix 0 = dry; no noise unless analog is raised; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
