[English](SPEC.md) | **Italiano**

# Officina Delay (`Odly`, Fx|Delay)

Un unico delay con otto motori, scelti da `engine`: **Single**, **Ping-pong**, **Multi-tap** (6 tap più un
tap di feedback), **Multiband** (3 bande, ciascuna con il proprio ritardo), **Eco a nastro** (quattro testine),
**Eco a tamburo** (tamburo magnetico con due testine di registrazione e quattro di lettura), **Diffuso** e **Disco a olio**. DSP originale, scritto solo con
tecniche pubbliche. Stereo, con i parametri comuni `mono` e `bypass`. Il sync segue il tempo dell'host
(120 BPM se manca).

## Parametri

Comuni a tutti i motori:

| ID | Intervallo | Default | Note |
|---|---|---|---|
| `engine` | Single, Ping-pong, Multi-tap, Multiband, Tape Echo, Drum Echo, Diffuse, Oil Can | Single | in italiano Eco a nastro, Eco a tamburo, Diffuso, Disco a olio |
| `time` | 1 ms .. 4 s (log) | 350 ms | usato con `sync` su Off |
| `sync` | Off + 1/64 .. 8 battute, normale / puntato / terzina | Off | |
| `feedback` | 0 .. 110 % | 35 % | oltre il 100 % lo mantiene limitato solo il limiter |
| `mix` | 0 .. 100 % | 30 % | 0 = segnale dry identico, nessuna latenza |
| `outGain` | -24 .. +12 dB | 0 dB | |
| `hiPass`, `loPass` | 20 .. 2000 Hz, 200 Hz .. 20 kHz | 20 Hz, 20 kHz | nel loop di feedback |
| `character` | Digital, Analog Drive, Tape Tone, LoFi, Analog BBD | Digital | non usato da Eco a nastro, Eco a tamburo, Disco a olio |
| `diffusion` | 0 .. 100 % | 60 % | Diffuso |
| `head1` .. `head4` | bool | on | testine di lettura di Eco a nastro (4), Eco a tamburo (4), Disco a olio (2) |
| `drumRecord` | Short, Long | Short | Eco a nastro ed Eco a tamburo: testina di registrazione attiva (Corta, Lunga) |
| `headLevel1` .. `headLevel4` | 0 .. 100 % | 100, 80, 65, 50 % | Eco a nastro ed Eco a tamburo: volume di ogni testina di lettura; 0 è silenzio |
| `headPan1` .. `headPan4` | -100 .. +100 % | -50, +50, -50, +50 | Eco a nastro ed Eco a tamburo: bilanciamento di ogni testina di lettura; doppio clic = centro |
| `modOn` | bool | spento | interruttore di tutta la modulazione di `modRate` / `modDepth` e delle bande (dissolvenza di 50 ms); spento significa nessuna modulazione |
| `modMono` | bool | spento | spento: il canale destro della modulazione è avanti di un quarto di ciclo (suono largo, ma la somma in mono ha un filtro a pettine mobile). Acceso: i due canali si muovono insieme, anche nel wow del carattere Tape Tone, e la somma in mono non produce flanger (passaggio di 0,5 s) |
| `modRate`, `modDepth` | 0,05 .. 10 Hz, 0 .. 10 ms | 0,5 Hz, 2 ms | |
| `width` | 0 .. 200 % | 100 % | apertura mid/side del segnale wet |
| `phaseL`, `phaseR` | bool | off | polarità dei canali wet |
| `freeze` | bool | off | cicla il buffer corrente, ingresso muto |
| `duck`, `duckRelease` | 0 .. 100 %, 20 ms .. 2 s | 0, 300 ms | |
| `offset` (ping-pong) | 0,25 .. 4 x | 1 | tempo R / tempo L |
| `snap` | bool | off | aggancia i tempi dei tap alla griglia di 1/16 |
| `reverse` (singolo, ping-pong) | bool | spento | ripetizioni riprodotte al contrario; attenuato negli altri motori, Diffuso compreso |

Multi-tap, tap k = 1..6: `tapOnK`, `tapTimeK`, `tapSyncK`, `tapGainK`, `tapPanK`, `tapFilterK` (Off, LP, HP, BP),
`tapFreqK`. Tap di feedback: `fbTapTime`, `fbTapSync`, `fbTapGain`, `fbTapPan`, `fbTapFilter`, `fbTapFreq` e
`fbSource` (quale tap rientra nel feedback).
Multiband: `split1`, `split2` (crossover LR4 con fase compensata); per banda k = 1..3: `bandMuteK`, `bandTimeK`,
`bandSyncK`, `bandFeedbackK`, `bandGainK`, `bandCrossK` (cross-feed L/R), `bandModRateK`, `bandModDepthK`.

## Motori a macchina, Diffuso, BBD

- Eco a nastro ha due testine di registrazione, di cui una sola attiva, e quattro di lettura alle stesse distanze di Eco a tamburo (sotto), ognuna con
  volume e pan (la somma è normalizzata sui volumi iniziali delle testine accese; il volume non cambia il loop). Disco a olio ne ha
  due, a 1/2 e 1. Le tre macchine hanno un solo motore che scivola tra le velocità, un proprio timbro in
  registrazione e un disegno animato nell'interfaccia. In Eco a nastro ed Eco a tamburo rientra nel loop solo
  l'ultima testina accesa, con guadagno `feedback`: ogni ripetizione arriva da un solo percorso, quindi il disegno
  delle testine torna uguale, solo più debole. In Disco a olio rientrano la media delle due testine e il residuo
  descritto sotto, 0,25 x (1 - `feedback`), quindi il totale non supera 1 finché `feedback` è al massimo 100 %.
  Nastro: wow e flutter, saturazione del nastro. Disco a olio: vibrato agganciato al disco, acuti smorzati e una
  debole carica del giro precedente che resta sul disco.
- Eco a tamburo ha due testine di registrazione, di cui una sola attiva, e quattro testine di lettura stereo,
  distanziate di mezzo `time`. Dalla testina di registrazione corta suonano a 1/2, 1, 3/2 e 2 volte `time`; quella
  lunga sta due `time` più lontano, quindi da lì suonano a 5/2, 3, 7/2 e 4 volte. Le linee tengono 8 s: sopra i 2 s
  con la testina lunga (4 s con la corta) la macchina non rallenta oltre. Il cambio di testina di registrazione incrocia in 30 ms le due serie di posizioni
  di lettura. Uscita: somma di accesa x volume x pan x testina, divisa per la radice del numero di testine accese;
  il volume non cambia il loop. Pochissima oscillazione, che cresce con la distanza di una testina dalla testina di
  registrazione lunga. Il loop congelato è lungo quanto l'ultima testina. Nel disegno il tamburo gira in senso
  orario dalla testina lunga (in alto) a quella corta (0,375 giri), alle testine di lettura e a quella di
  cancellazione (0,9 giri).
- `modOn` non tocca il wow delle macchine né quello del carattere Timbro nastro.
- Diffuso sfuma ogni ripetizione con quattro all-pass per canale (quantità `diffusion`); il centro di ogni
  ripetizione resta al tempo di ritardo. A 0 è Single.
- Analog BBD: la banda di una linea a bucket brigade si restringe al crescere del ritardo, fino a circa mezzo
  secondo; oltre resta com'è (il clock non scende sotto 8 kHz). Filtri a sei poli prima e dopo, saturazione morbida e
  un debole rumore che segue il segnale.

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
duck, multiband, caratteri e filtri, motori a macchina (posizione delle testine, feedback limitato, freeze,
cambio di testine e di testina di registrazione senza click, volume e pan per testina, superficie del tamburo, editor), interruttore della modulazione, Diffuso, Disco a olio, BBD, tutti i motori nelle due lingue, modulazione, id dei parametri, tap tempo, preset; controlli condivisi di fuzz,
salvataggio dello stato, mono, bypass, latenza, traduzioni, testo dei parametri ed editor.

## Al contrario

In Singolo e Ping-pong la linea di ritardo è letta all'indietro da due grani sfasati di mezza lunghezza sotto finestre
sin^2 (la somma fa uno); la lunghezza è il tempo di ritardo o la divisione sincronizzata (il tempo destro del ping-pong
usa `offset`), quindi un suono torna specchiato dopo 0 .. 2 lunghezze, in media una. Feedback, filtri, carattere,
modulazione, ampiezza e ducking agiscono come sempre; in retroazione va il segnale rovesciato, perciò le ripetizioni
successive alternano la direzione. Il cambio di lunghezza o dello switch è in dissolvenza di 30 ms (la lunghezza al
contrario non scivola). Congela con al contrario: il loop continua a ricircolare in avanti, intatto, e l'uscita lo
riproduce all'indietro una volta per periodo. Con `reverse` spento questo motore non è usato. Le linee
di ritardo contengono il doppio del tempo più lungo. Nessun preset di fabbrica lo usa.

Test di Al contrario: un chirp torna specchiato al tempo impostato e sincronizzato (rispetto alla definizione a due
grani), una rampa torna discendente, feedback limitato, congela, cambio senza click, altri motori invariati.
