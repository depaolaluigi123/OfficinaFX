[English](SPEC.md) | **Italiano**

# Officina VCA Compressor (`Ovca`)

Compressore in stile VCA, con rilevatore feed-forward o feedback e tre voicing (Stepped, Peak, RMS).

## Parametri

- `model` (Stepped | Peak | RMS): Stepped arrotonda il rapporto a 1,5/2/4/10/20, l'attacco a 0,1/0,3/1/3/10/30 ms e il rilascio a 100/300/600/1200 ms con rilevatore di picco; Peak limita il rapporto a 1,5...10 con rilevatore di picco; RMS usa un rilevatore tipo RMS da 10 ms, rapporto libero 1...20 (20 = infinito) e attacco dipendente dalla velocita' (piu' si supera la soglia, piu' e' rapido).
- `threshold` -40...+20 dB, `ratio`, `attack` 0,1...100 ms, `release` 10...3000 ms, `autoRelease` (rilascio dipendente dal programma: rapido dopo brevi picchi, lento dopo una riduzione prolungata), `knee` (Hard 0 dB | Medium 6 dB | Soft 14 dB).
- `detectorTopology` (Feed-forward | Feedback: il rilevatore ascolta il segnale dopo lo stadio di guadagno, quindi a parita' di impostazioni la riduzione e' minore), `scHpf` (Off, 60, 90, 150 Hz), `thrust` (inclinazione del sidechain: le basse frequenze attivano meno), `linkMode` (Stereo | Dual | M/S).
- `makeup` -10...+30 dB, `autoMakeup` (meta' del guadagno statico che le impostazioni toglierebbero a 0 dBFS), `mix` 0...100 %, `analog` 0...100 % (leggera 2a armonica piu' fruscio fino a -100 dBFS; niente a 0), `outGain` -24...+24 dB.

Tutti i plugin della suite hanno anche `mono` e il `bypass` dell'host. I nomi dei parametri sono in inglese; i testi della GUI sono in inglese/italiano.

## Note di implementazione

- Calcolo del guadagno in dominio logaritmico, attacco/rilascio applicati alla riduzione in dB. Latenza zero. Filtri del rilevatore, smoothing del guadagno e generatore di rumore lavorano campione per campione in doppia precisione.
- Differenza dalla specifica: i valori predefiniti per modello (Stepped = feedback, knee morbido, rilascio auto...) non vengono applicati automaticamente al cambio di modello; li forniscono i preset di fabbrica (Bus Glue, Drum Punch, Classic Clean...). I passi di rapporto/attacco/rilascio del modello Stepped sono applicati dentro il motore, le manopole restano continue.
- Lo stadio `analog` e' un leggero generatore di armoniche pari (a quel livello non serve sovracampionare); l'uscita e' limitata rigidamente a +24 dBFS come sicurezza finale.

## GUI

Indicatore di riduzione di guadagno originale a lancetta (scala semicircolare con ago smorzato e marcatore di picco), indicatori di livello ingresso/uscita, sezioni dinamica, rilevatore e colore.

## Test

Rapporto statico 4:1 (RMS, knee netto, +-0,5 dB); modelli a picco; il feedback produce meno riduzione del feed-forward; il rilascio auto recupera piu' in fretta dopo brevi picchi; mix 0 = dry; arrotondamento del modello Stepped; Dual non tocca il canale silenzioso; SC tilt; rumore analogico solo se alzato; makeup automatico; piu' i controlli generici (fuzz, stato, mono, bypass, latenza, traduzioni, testo parametri, preset, editor). Girano a 44,1 e 96 kHz.

Licenza: GPLv3. Tutto il codice e' originale e scritto con tecniche pubbliche.
