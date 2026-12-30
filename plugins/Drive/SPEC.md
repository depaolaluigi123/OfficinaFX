<details open>
<summary><b>EN English</b></summary>

# Officina Drive (`Odrv`)

Multiband saturation: one or four bands, six shapers, even/odd harmonic balance, tilt, dry/wet mix and auto gain. Only the added distortion is summed to the dry signal, so drive 0 is an exact null.

## Parameters

Ids in `src/DriveIds.h`. Defaults in brackets.

- `bands`: 1 band / 4 bands [1 band]. `shape`: Tube / Tape / Transistor / Fuzz / Fold / Rectify [Tube].
- `harmonics` -100..+100 % [0]: negative favours odd, positive favours even harmonics. `tone` -100..+100 % [0]: spectral tilt of the distortion.
- `mix` 0..100 % [100]; `outGain` -24..+12 dB [0]; `autoGain` [on].
- `crossover1` 40..400 Hz [120]; `crossover2` 200..3000 Hz [800]; `crossover3` 1500..12000 Hz [5000] (4-band mode only).
- Per band k = 1..4: `driveK` 0..100 % [30]; `postK` -12..+12 dB [0].
- Plus `mono` and the host `bypass`. Band meters show the peak (dBFS) of the distortion added in each band.

## DSP

The input is oversampled 4x. In 4-band mode it is split by a Linkwitz-Riley 24 dB/oct crossover running at the oversampled rate. Each band goes through the selected shaper; only the difference between the shaped and the original band, times the band post gain, is added to the dry signal. Drive 0 with post 0 dB therefore gives output = input delayed by the latency, and a band drive changes only that band. Harmonics and tone shape the added component, mix blends it, auto gain compensates the level change.

## Latency

Oversampler latency, reported to the host and independent of the controls (the dry path is delayed to match).

## Tests

Run at 44.1 and 96 kHz (`tests/drive_tests.cpp`). Drive 0 null (max difference < 1e-5); every shape gives THD above 1 %; band drive affects only its band (other bands unchanged within 0.1 dB, driven band THD above 1 %); post gain +6 dB reads 6 dB within 0.8 dB at 20 Hz and 0 dB within 0.3 dB at 2 kHz; auto gain keeps the level within 1 dB, off differs by more than 1 dB; even/odd ratio at +80 more than 5x the one at -80, and the one at -80 below 0.05; mix 0 null (< 1e-5); tone tilt above 8 dB between 100 Hz and 8 kHz. Fuzz, state round trip, mono switch, bypass, latency, translations, parameter text, presets, editor render.

## Known limits

- Maximum four bands; each crossover has its own range, so the bands keep their order.
- Bands are processed at 4x, so the CPU cost is highest in 4-band mode.
- Fold and Rectify create strong non-harmonic-looking content; aliasing is limited only by the 4x oversampling.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Drive (`Odrv`)

Saturazione multibanda: una o quattro bande, sei sagomatori, bilanciamento armoniche pari/dispari, inclinazione, mix dry/wet e auto gain. Alla somma con il dry va solo la distorsione aggiunta, quindi drive 0 è un null esatto.

## Parametri

Id in `src/DriveIds.h`. Default fra parentesi.

- `bands`: 1 banda / 4 bande [1 banda]. `shape`: Tube / Tape / Transistor / Fuzz / Fold / Rectify [Tube].
- `harmonics` -100..+100 % [0]: valori negativi favoriscono le dispari, positivi le pari. `tone` -100..+100 % [0]: inclinazione spettrale della distorsione.
- `mix` 0..100 % [100]; `outGain` -24..+12 dB [0]; `autoGain` [on].
- `crossover1` 40..400 Hz [120]; `crossover2` 200..3000 Hz [800]; `crossover3` 1500..12000 Hz [5000] (solo a 4 bande).
- Per banda k = 1..4: `driveK` 0..100 % [30]; `postK` -12..+12 dB [0].
- Inoltre `mono` e il `bypass` dell'host. I misuratori di banda mostrano il picco (dBFS) della distorsione aggiunta in ogni banda.

## DSP

L'ingresso è sovracampionato 4x. A 4 bande viene diviso da un crossover Linkwitz-Riley 24 dB/ott che lavora alla frequenza sovracampionata. Ogni banda passa nel sagomatore scelto; al dry si somma solo la differenza fra banda sagomata e originale, moltiplicata per il post gain della banda. Con drive 0 e post 0 dB l'uscita è quindi l'ingresso ritardato della latenza, e il drive di una banda cambia solo quella banda. Harmonics e tone modellano la componente aggiunta, mix la dosa, l'auto gain compensa la variazione di livello.

## Latenza

Latenza dell'oversampler, comunicata all'host e indipendente dai controlli (il dry è ritardato di conseguenza).

## Test

Eseguiti a 44,1 e 96 kHz (`tests/drive_tests.cpp`). Drive 0 con null (differenza massima < 1e-5); ogni sagomatore dà THD oltre 1 %; il drive di banda agisce solo sulla propria banda (le altre invariate entro 0,1 dB, banda pilotata con THD oltre 1 %); post gain +6 dB misura 6 dB entro 0,8 dB a 20 Hz e 0 dB entro 0,3 dB a 2 kHz; l'auto gain mantiene il livello entro 1 dB, spento differisce di oltre 1 dB; rapporto pari/dispari a +80 oltre 5 volte quello a -80, e quello a -80 sotto 0,05; mix 0 con null (< 1e-5); inclinazione tone oltre 8 dB fra 100 Hz e 8 kHz. Fuzz, round trip dello stato, mono, bypass, latenza, traduzioni, testo parametri, preset, rendering editor.

## Limiti noti

- Massimo quattro bande; le frequenze di crossover hanno intervalli propri, quindi non possono scambiarsi di ordine.
- Le bande lavorano a 4x, quindi il costo CPU è massimo a 4 bande.
- Fold e Rectify generano contenuto molto ricco; l'aliasing è limitato solo dal sovracampionamento 4x.

Testi GUI inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
