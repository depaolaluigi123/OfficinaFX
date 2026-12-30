<details open>
<summary><b>EN English</b></summary>

# Officina Tape Sim (`Otap`)

Tape machine (2-track reel, multitrack reel, cassette) with an optional tape delay: record emphasis, 4x oversampled soft saturation with memory, head bump, bias tilt, wow/flutter, hiss, asperity, drop-outs, crosstalk and a slap / feedback / 4-head echo.

## Parameters

Ids are in `src/TapeSimIds.h` (stable). Defaults in brackets.

- Transport: `machine` Reel 2-track / Reel multitrack / Cassette [Reel 2-track]; `speed` 1.875 / 7.5 / 15 / 30 ips [15]; `tapeType` Low output / Standard / High output [Standard]; `preEmphasis` NAB / IEC [NAB].
- Level: `inputLevel`, `outputLevel` -24..+24 dB [0]; `linkIO` [off] makes the output follow the input gain inversely; `outClip` [off] hard-clips the output at 0 dBFS.
- Colour: `bias` -50..+50 % [0]; `saturation` 0..100 % [50]; `headroom` 0..24 dB [12]; `headBump` 0..100 % [30]; `hiss`, `asperity`, `crosstalk` 0..100 % [0].
- Motion: `wowDepth`, `flutterDepth` 0..100 % [0]; `wowRate` 0.1..3 Hz [0.8]; `flutterRate` 3..20 Hz [9]; `motorQuality`, `headQuality`, `tapeQuality` 0..100 % [100].
- Delay: `delayMode` Off / Slap / Feedback / Multi-head [Off]; `delayTimeL` 1..2000 ms [180]; `delayTimeR` 1..2000 ms [270]; `delaySync` Free, 1/16, 1/8, 1/8T, 1/8D, 1/4, 1/4D, 1/2, 1/1 [Free]; `delayFeedback` 0..95 % [35]; `delayHP` 20..2000 Hz [100]; `delayLP` 500..20000 Hz [5000]; `delayWet` 0..100 % [50].
- Heads 1-4: `headLevel1..4` -60..0 dB [0, -4, -8, -12]; `headPan1..4` -100..+100 % [-60, 60, -30, 30]; `headDistance1..4` 0.25..4 x [1, 2, 3, 4].
- Plus `mono` and the host `bypass`.

## DSP

1. Base rate: input sanitising, mono, input gain, record emphasis (first-order sections with the public IEC/NAB time constants per speed; the replay section is the exact digital inverse, so the linear path cancels). The low-frequency part of the NAB/IEC curves is not modelled.
2. 4x oversampled: saturation `u / (1 + |u|^p)^(1/p)` with a one-sample memory of its own error (hysteresis-like lag), run on the emphasised signal so high frequencies saturate first. The ceiling depends on tape type, speed and headroom and is smoothed across the block.
3. Base rate: replay de-emphasis, speed-dependent head bump (peaking filter), bias-dependent HF tilt, speed/type/machine HF loss, wow and flutter (sine plus smoothed noise) on a modulated delay line, modulation noise, drop-outs (shared by both channels), hiss, asperity, crosstalk, then the tape delay section, which records the coloured signal.

## Latency

Fixed: oversampler latency + 8 ms (wow delay line), reported to the host and independent of the controls.

## Tests

Run at 44.1 and 96 kHz (`tests/tapesim_tests.cpp`). Clean setting (all colour at 0, High output, 15 ips) is flat within 0.5 dB from 30 Hz to 16 kHz; THD rises with level and with negative bias; saturation 0 gives THD < 0.02 % and 80 % at least 10x more; head bump above 2.5 dB at 15 ips, 6 kHz unchanged within 0.5 dB, bump follows speed; bias tilts HF by more than 2 dB each way; cassette at least 4 dB duller than reel; low quality settings lose more than 5 dB at 14 kHz; steady output is a pure line (> 99 %) and wow/flutter output below 97 %; noise silent (< -140 dB) by default, hiss between -70 and -35 dB and independent per channel; linkIO keeps the gain within 0.2 dB; output clip peaks within 1.0001 and above 0.9; crosstalk bleed between -30 and -18 dB; slap echo at the set time within 1 ms, no second repeat above 10 %; feedback repeats decay; multi-head taps at 50 ms per distance step within 1 ms; sync fallback 500 ms within 1.5 ms; delay off null below -100 dB; fuzz, state round trip, mono switch, bypass, latency match, translations, parameter text, presets, editor render.

## Known limits

- The low-frequency part of the NAB/IEC record/replay curves is not modelled (time constants only).
- Wow and flutter are synthetic (sine plus noise), not a measured transport model.
- Sync uses a host-tempo fallback when no tempo is available.

GUI texts are English/Italian. Licence: GPLv3, original code from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Tape Sim (`Otap`)

Macchina a nastro (bobina 2 tracce, bobina multitraccia, cassetta) con eco a nastro opzionale: enfasi in registrazione, saturazione morbida con memoria a 4x, bump di testina, inclinazione da bias, wow/flutter, fruscio, asperità, drop-out, diafonia ed eco slap / feedback / 4 testine.

## Parametri

Gli id sono in `src/TapeSimIds.h` (stabili). Default fra parentesi.

- Trasporto: `machine` Bobina 2 tracce / Bobina multitraccia / Cassetta [Bobina 2 tracce]; `speed` 1,875 / 7,5 / 15 / 30 ips [15]; `tapeType` Bassa uscita / Standard / Alta uscita [Standard]; `preEmphasis` NAB / IEC [NAB].
- Livello: `inputLevel`, `outputLevel` -24..+24 dB [0]; `linkIO` [off] fa seguire all'uscita l'inverso del guadagno d'ingresso; `outClip` [off] taglia l'uscita a 0 dBFS.
- Colore: `bias` -50..+50 % [0]; `saturation` 0..100 % [50]; `headroom` 0..24 dB [12]; `headBump` 0..100 % [30]; `hiss`, `asperity`, `crosstalk` 0..100 % [0].
- Moto: `wowDepth`, `flutterDepth` 0..100 % [0]; `wowRate` 0,1..3 Hz [0,8]; `flutterRate` 3..20 Hz [9]; `motorQuality`, `headQuality`, `tapeQuality` 0..100 % [100].
- Eco: `delayMode` Off / Slap / Feedback / Multi-testina [Off]; `delayTimeL` 1..2000 ms [180]; `delayTimeR` 1..2000 ms [270]; `delaySync` Libero, 1/16, 1/8, 1/8T, 1/8D, 1/4, 1/4D, 1/2, 1/1 [Libero]; `delayFeedback` 0..95 % [35]; `delayHP` 20..2000 Hz [100]; `delayLP` 500..20000 Hz [5000]; `delayWet` 0..100 % [50].
- Testine 1-4: `headLevel1..4` -60..0 dB [0, -4, -8, -12]; `headPan1..4` -100..+100 % [-60, 60, -30, 30]; `headDistance1..4` 0,25..4 x [1, 2, 3, 4].
- Inoltre `mono` e il `bypass` dell'host.

## DSP

1. Frequenza base: pulizia dell'ingresso, mono, guadagno d'ingresso, enfasi in registrazione (sezioni del primo ordine con le costanti di tempo IEC/NAB pubbliche per velocità; la sezione di riproduzione è l'inversa digitale esatta, quindi il percorso lineare si annulla). La parte a bassa frequenza delle curve NAB/IEC non è modellata.
2. A 4x: saturazione `u / (1 + |u|^p)^(1/p)` con memoria di un campione del proprio errore (ritardo tipo isteresi), applicata al segnale enfatizzato così le alte saturano per prime. Il tetto dipende da tipo di nastro, velocità e headroom ed è interpolato nel blocco.
3. Frequenza base: de-enfasi in riproduzione, bump di testina dipendente dalla velocità (filtro peaking), inclinazione HF da bias, perdita HF da velocità/tipo/macchina, wow e flutter (sinusoide più rumore filtrato) su linea di ritardo modulata, rumore di modulazione, drop-out (comuni ai due canali), fruscio, asperità, diafonia, poi la sezione eco, che registra il segnale colorato.

## Latenza

Fissa: latenza dell'oversampler + 8 ms (linea di ritardo del wow), comunicata all'host e indipendente dai controlli.

## Test

Eseguiti a 44,1 e 96 kHz (`tests/tapesim_tests.cpp`). Impostazione pulita (colore a 0, Alta uscita, 15 ips) piatta entro 0,5 dB da 30 Hz a 16 kHz; THD cresce con livello e con bias negativo; saturation 0 dà THD < 0,02 % e 80 % almeno 10 volte di più; bump oltre 2,5 dB a 15 ips, 6 kHz invariato entro 0,5 dB, bump segue la velocità; il bias inclina le alte di oltre 2 dB per lato; cassetta almeno 4 dB più opaca della bobina; qualità basse perdono oltre 5 dB a 14 kHz; uscita stabile = riga pura (> 99 %) e con wow/flutter sotto 97 %; rumore assente (< -140 dB) di default, hiss fra -70 e -35 dB e indipendente per canale; linkIO entro 0,2 dB; output clip con picchi entro 1,0001 e oltre 0,9; diafonia fra -30 e -18 dB; eco slap al tempo impostato entro 1 ms, nessuna seconda ripetizione oltre il 10 %; ripetizioni del feedback decrescenti; prese multi-testina a 50 ms per passo entro 1 ms; fallback sync 500 ms entro 1,5 ms; eco off con null sotto -100 dB; fuzz, round trip dello stato, mono, bypass, latenza, traduzioni, testo parametri, preset, rendering editor.

## Limiti noti

- La parte a bassa frequenza delle curve NAB/IEC di registrazione/riproduzione non è modellata (solo costanti di tempo).
- Wow e flutter sono sintetici (sinusoide più rumore), non un modello misurato del trasporto.
- Il sync usa un tempo di ripiego quando l'host non fornisce il tempo.

Testi GUI inglese/italiano. Licenza: GPLv3, codice originale da tecniche pubbliche.

</details>
