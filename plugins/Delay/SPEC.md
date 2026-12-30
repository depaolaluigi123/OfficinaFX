<details open>
<summary><b>EN English</b></summary>

# Officina Delay (`Odly`, Fx|Delay)

One delay with eight engines, selected by `engine`: **Single**, **Ping-pong**, **Multi-tap** (6 taps plus a
feedback tap), **Multiband** (3 bands, each with its own delay), **Tape Echo** (four heads), **Drum Echo**
(magnetic drum with two record heads and four playback heads), **Diffuse** and **Oil Can**. Original DSP, written from public
techniques only. Stereo, with the suite-wide `mono` and `bypass` parameters. Tempo sync follows the host
(fallback 120 BPM).

## Parameters

Common (all engines):

| ID | Range | Default | Notes |
|---|---|---|---|
| `engine` | Single, Ping-pong, Multi-tap, Multiband, Tape Echo, Drum Echo, Diffuse, Oil Can | Single | |
| `time` | 1 ms .. 4 s (log) | 350 ms | used when `sync` is Off |
| `sync` | Off + 1/64 .. 8 bars, straight / dotted / triplet | Off | |
| `feedback` | 0 .. 110 % | 35 % | above 100 % only the limiter keeps it bounded |
| `mix` | 0 .. 100 % | 30 % | 0 = bit-exact dry, no latency |
| `outGain` | -24 .. +12 dB | 0 dB | |
| `hiPass`, `loPass` | 20 .. 2000 Hz, 200 Hz .. 20 kHz | 20 Hz, 20 kHz | in the feedback loop |
| `character` | Digital, Analog Drive, Tape Tone, LoFi, Analog BBD | Digital | not used by Tape Echo, Drum Echo, Oil Can |
| `diffusion` | 0 .. 100 % | 60 % | Diffuse |
| `head1` .. `head4` | bool | on | playback heads of Tape Echo (4), Drum Echo (4), Oil Can (2) |
| `drumRecord` | Short, Long | Short | Tape Echo and Drum Echo: the active record head |
| `headLevel1` .. `headLevel4` | 0 .. 100 % | 100, 80, 65, 50 % | Tape Echo and Drum Echo: volume of each playback head; 0 is silent |
| `headPan1` .. `headPan4` | -100 .. +100 % | -50, +50, -50, +50 | Tape Echo and Drum Echo: balance of each playback head; double click = centre |
| `modOn` | bool | off | switches all the modulation of `modRate` / `modDepth` and of the bands (50 ms fade); off is exactly no modulation |
| `modMono` | bool | off | off: the right channel of the modulation is a quarter cycle ahead (wide, but the mono sum gets a moving comb filter). On: both channels move together, also the wow of the Tape Tone character, so the mono sum does not flange (0.5 s glide) |
| `modRate`, `modDepth` | 0.05 .. 10 Hz, 0 .. 10 ms | 0.5 Hz, 2 ms | |
| `width` | 0 .. 200 % | 100 % | mid/side spread of the wet signal |
| `phaseL`, `phaseR` | bool | off | polarity of the wet channels |
| `freeze` | bool | off | loops the current buffer, input muted |
| `duck`, `duckRelease` | 0 .. 100 %, 20 ms .. 2 s | 0, 300 ms | |
| `offset` (ping-pong) | 0.25 .. 4 x | 1 | R time / L time |
| `snap` | bool | off | snaps tap times to the 1/16 note grid |
| `reverse` (single, ping-pong) | bool | off | repeats played backwards; dimmed in the other engines, Diffuse included |

Multi-tap, tap k = 1..6: `tapOnK`, `tapTimeK`, `tapSyncK`, `tapGainK`, `tapPanK`, `tapFilterK` (Off, LP, HP,
BP), `tapFreqK`. Feedback tap: `fbTapTime`, `fbTapSync`, `fbTapGain`, `fbTapPan`, `fbTapFilter`, `fbTapFreq`,
and `fbSource` (which tap feeds back).
Multiband: `split1`, `split2` (LR4 crossovers, phase compensated); per band k = 1..3: `bandMuteK`, `bandTimeK`,
`bandSyncK`, `bandFeedbackK`, `bandGainK`, `bandCrossK` (L/R cross feed), `bandModRateK`, `bandModDepthK`.

## Machine engines, Diffuse, BBD

- Tape Echo has two record heads, only one active, and four playback heads at the same distances as in Drum Echo below, with volume and pan each
  (the sum is normalised by the default volumes of the heads that are on; the volume does not change the loop). Oil Can has two, at 1/2
  and 1. All three machines have one motor that glides between speeds, their own tone on the record side and a
  moving picture of the machine in the GUI. In Tape Echo and Drum Echo only the last head that is on feeds the loop,
  with gain `feedback`: every repeat comes from one path, so the pattern of the heads returns as it was, only softer.
  In Oil Can the loop gets the mean of the two heads and the residue below, 0.25 x (1 - `feedback`), so its total
  never passes 1 while `feedback` is at most 100 %. Tape Echo: wow and flutter, tape saturation. Oil Can: vibrato
  locked to the disc, dull top, and a faint charge of the previous turn left on the disc.
- Drum Echo has two record heads, only one active, and four stereo playback heads, evenly spaced by half of `time`.
  From the short record head they play at 1/2, 1, 3/2 and 2 times `time`; the long record head sits two `time`
  farther, so from it they play at 5/2, 3, 7/2 and 4 times. The lines hold 8 s: above 2 s with the long head
  (4 s with the short one) the machine turns no slower.
  Changing the record head cross fades the two sets of read positions over 30 ms. Output: the sum of on x volume x
  pan x head, over the square root of the number of heads on; the volume does not change the loop. Very little
  wobble, growing with the distance of a head from the long record head. A frozen loop is as long as the last head.
  In the picture the drum turns clockwise from the long head (top) to the short head (0.375 turn), the playback
  heads and the erase head (0.9 turn).
- The wow of the machines and of the Tape Tone character is not affected by `modOn`.
- Diffuse smears each repeat through four all-passes per channel (amount `diffusion`); the centre of each repeat
  stays at the delay time. At 0 it is Single.
- Analog BBD: the band of a bucket brigade line falls as the delay gets longer, up to about half a second; beyond
  that it stays as it is (the clock does not go under 8 kHz). Six-pole filters before and after, soft saturation and
  a faint noise that follows the signal.

## Behaviour

- Delay times are smoothed (40 ms) and read with Hermite interpolation. Repeats go through a high-pass / low-pass
  and a per-repeat character stage; the loop is limited (soft limiter plus DC blocker) so no setting can blow up.
- Ping-pong alternates the repeats between the channels; `offset` scales the right time.
- Multi-tap draws six taps (and the feedback tap) on a draggable timeline in the GUI; the tap tempo button
  sets `time`.
- Freeze latches the current loop content and mutes the input; duck lowers the wet signal while the input is loud.

## Interpretations and deviations from the design note

- `time` / `feedback` are not used by Multiband (each band has its own time / feedback).
- Multi-tap reads a mono sum of the input; the tap pan places each tap.
- Tap filters use frequency only (no filter gain). A tap whose gain is at or below -59.9 dB is off, and so is the
  feedback tap.
- `outGain` is limited to +12 dB so that the test bound of the fuzz check holds. `mono` sums the input and
  averages the output.
- Tail length reported to the host: 8 s.

## Tests (`tests/delay_tests.cpp`, at 44.1 and 96 kHz)

First repeat at `time` (+-1 sample) unsynced and synced from a mock playhead; feedback 100 % and 110 % bounded for
60 s of noise; multi-tap positions, pan and gain; snap and feedback tap; mix 0 is a null; ping-pong, freeze, duck,
multiband, characters and filters, the machine engines (head positions, bounded feedback, freeze,
click free head and record head switches, volume and pan per head, drum surface, editor), modulation switch, Diffuse, Oil Can, BBD, every engine in both languages, modulation, parameter ids, tap tempo, presets; shared fuzz / state round trip /
mono / bypass / latency / translations / parameter text / editor checks.

## Reverse

In Single and Ping-pong the delay line is read backwards by two grains half a length apart under sin^2 windows (they add
up to one); the length is the delay time or the synced division (R time in ping-pong uses `offset`), so a sound comes back
mirrored 0 .. 2 lengths later, one length on average. Feedback, filters, character, modulation, width and ducking act as
usual; the fed back signal is the reversed one, so successive repeats alternate direction. A change of length or of the
switch is cross faded over 30 ms (the engine does not glide the reverse length). Freeze with reverse: the loop keeps
recirculating forwards, untouched, and the output plays it backwards once per period. With `reverse` off the
engine is not used. The delay lines hold twice the longest time. No factory preset uses it.

Reverse tests: a chirp comes back mirrored at the set and the synced time (against the two-grain definition), a ramp
comes back falling, feedback bounded, freeze, click free switching, the other engines unaffected.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
