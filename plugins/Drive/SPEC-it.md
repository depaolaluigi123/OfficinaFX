[English](SPEC.md) | **Italiano**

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
