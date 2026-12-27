[English](SPEC.md) | **Italiano**

# Officina Delay (`Odly`, Fx|Delay)

Un unico delay con quattro motori, scelti da `engine`: **Single**, **Ping-pong**, **Multi-tap** (6 tap più un
tap di feedback) e **Multiband** (3 bande, ciascuna con il proprio ritardo). DSP originale, scritto solo con
tecniche pubbliche. Stereo, con i parametri comuni `mono` e `bypass`. Il sync segue il tempo dell'host
(120 BPM se manca).

## Parametri

Comuni a tutti i motori:

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `engine` | Single, Ping-pong, Multi-tap, Multiband | Single | |
| `time` | 1 ms .. 4 s (log) | 350 ms | usato con `sync` su Off |
| `sync` | Off + 1/64 .. 8 battute, normale / puntato / terzina | Off | |
| `feedback` | 0 .. 110 % | 35 % | oltre il 100 % lo mantiene limitato solo il limiter |
| `mix` | 0 .. 100 % | 30 % | 0 = segnale dry identico, nessuna latenza |
| `outGain` | -24 .. +12 dB | 0 dB | |
| `hiPass`, `loPass` | 20 .. 2000 Hz, 200 Hz .. 20 kHz | 20 Hz, 20 kHz | nel loop di feedback |
| `character` | Digital, Analog, Tape, LoFi | Digital | |
| `modRate`, `modDepth` | 0,05 .. 10 Hz, 0 .. 10 ms | 0,5 Hz, 0 | |
| `width` | 0 .. 200 % | 100 % | apertura mid/side del segnale wet |
| `phaseL`, `phaseR` | bool | off | polarità dei canali wet |
| `freeze` | bool | off | cicla il buffer corrente, ingresso muto |
| `duck`, `duckRelease` | 0 .. 100 %, 20 ms .. 2 s | 0, 300 ms | |
| `offset` (ping-pong) | 0,25 .. 4 x | 1 | tempo R / tempo L |
| `snap` | bool | off | aggancia i tempi dei tap alla griglia di 1/16 |
| `reverse` (singolo, ping-pong) | bool | spento | ripetizioni riprodotte al contrario; attenuato negli altri motori |

Multi-tap, tap k = 1..6: `tapOnK`, `tapTimeK`, `tapSyncK`, `tapGainK`, `tapPanK`, `tapFilterK` (Off, LP, HP, BP),
`tapFreqK`. Tap di feedback: `fbTapTime`, `fbTapSync`, `fbTapGain`, `fbTapPan`, `fbTapFilter`, `fbTapFreq` e
`fbSource` (quale tap rientra nel feedback).
Multiband: `split1`, `split2` (crossover LR4 con fase compensata); per banda k = 1..3: `bandMuteK`, `bandTimeK`,
`bandSyncK`, `bandFeedbackK`, `bandGainK`, `bandCrossK` (cross-feed L/R), `bandModRateK`, `bandModDepthK`.

## Comportamento

- I tempi di ritardo sono smussati (40 ms) e letti con interpolazione di Hermite. Le ripetizioni passano da un
  passa-alto / passa-basso e da uno stadio di carattere a ogni ripetizione; il loop è limitato (soft limiter e
  blocco DC), quindi nessuna impostazione può esplodere.
- Il ping-pong alterna le ripetizioni tra i canali; `offset` scala il tempo destro.
- Il multi-tap mostra sei tap (e il tap di feedback) su una timeline trascinabile; il pulsante tap tempo imposta
  `time`.
- Freeze blocca il contenuto del loop e silenzia l'ingresso; duck abbassa il wet mentre l'ingresso è forte.

## Interpretazioni e scostamenti dalla nota di progetto

- `time` e `feedback` non sono usati dal Multiband (ogni banda ha tempo e feedback propri).
- Il multi-tap legge la somma mono dell'ingresso; il pan di ogni tap lo colloca nel campo stereo.
- I filtri dei tap usano solo la frequenza (nessun guadagno). Un tap con guadagno pari o inferiore a -59,9 dB è
  spento, così come il tap di feedback.
- `outGain` è limitato a +12 dB affinché valga il limite del test fuzz. `mono` somma l'ingresso e fa la media
  dell'uscita.
- Coda comunicata all'host: 8 s.

## Test (`tests/delay_tests.cpp`, a 44,1 e 96 kHz)

Prima ripetizione a `time` (+-1 campione) senza sync e con sync da playhead simulato; feedback 100 % e 110 % limitato
per 60 s di rumore; posizioni, pan e guadagno dei tap; snap e tap di feedback; mix 0 è un null; ping-pong, freeze,
duck, multiband, caratteri e filtri, modulazione, id dei parametri, tap tempo, preset; controlli condivisi di fuzz,
salvataggio dello stato, mono, bypass, latenza, traduzioni, testo dei parametri ed editor.

## Al contrario

In Singolo e Ping-pong la linea di ritardo è letta all'indietro da due grani sfasati di mezza lunghezza sotto finestre
sin^2 (la somma fa uno); la lunghezza è il tempo di ritardo o la divisione sincronizzata (il tempo destro del ping-pong
usa `offset`), quindi un suono torna specchiato dopo 0 .. 2 lunghezze, in media una. Feedback, filtri, carattere,
modulazione, ampiezza e ducking agiscono come sempre; in retroazione va il segnale rovesciato, perciò le ripetizioni
successive alternano la direzione. Il cambio di lunghezza o dello switch è in dissolvenza di 30 ms (la lunghezza al
contrario non scivola). Congela con al contrario: il loop continua a ricircolare in avanti, intatto, e l'uscita lo
riproduce all'indietro una volta per periodo. Con `reverse` spento l'uscita è identica alla versione precedente. Le linee
di ritardo sono lunghe il doppio di prima. Non è stato aggiunto alcun preset di fabbrica.

Test di Al contrario: un chirp torna specchiato al tempo impostato e sincronizzato (rispetto alla definizione a due
grani), una rampa torna discendente, feedback limitato, congela, cambio senza click, altri motori invariati.
