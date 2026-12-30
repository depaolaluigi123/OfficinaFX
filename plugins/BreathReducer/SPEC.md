<details open>
<summary><b>EN English</b></summary>

# Officina Breath Reducer (`Odbr`)

Automatic breath reduction for vocal tracks. VST3 category Fx|Restoration, stereo, fixed 20 ms lookahead (reported as latency, compensated on host bypass). One linked gain for both channels. GPLv3, original code from public techniques.

**Detection.** Every 5 ms the last 25 ms of the mono sum are analysed: RMS level, zero-crossing rate and voicing (peak of the normalised autocorrelation of a copy decimated to about 8 kHz, lags 2.5-12.5 ms). A frame is a breath when it is not silent (above -80 dB), its level is below `energyThreshold` (default -35 dB, frames at or above it are always voice), its voicing is below 0.55 and its score `0.6 x (1 - voicing / 0.6) + 0.4 x min(1, crossings per second / 3000)` reaches `0.3 + 0.6 x breathThreshold`. Two consecutive breath frames are needed to start a reduction.

**Gain.** The target gain is `reduction` (0 to -40 dB, default -12) during a breath and 0 dB otherwise; the gain moves in the dB domain with `fadeIn` towards the reduction and `fadeOut` back to unity (1-100 ms; the time quoted is the time to reach 90 % of the move). `roomTone` (-80 dB = off to 0 dB) adds noise to the reduced regions in proportion to the removed gain: a two-band noise (below and above 500 Hz) whose band levels are the slowly rising minimum of the input band levels, scaled by `roomTone`. `monitor`: Output; Breaths only (the removed share of the input); Voice only (the rest); the two monitors add up to the delayed input.

Defaults reduce breaths by 12 dB with no room tone; material above the energy threshold is passed bit-exactly. Parameter ids are in `src/BreathReducerIds.h`; all plugins also have `mono` and host `bypass`.

**Tests** (`tests/`, 44.1 and 96 kHz): shared checks; a synthetic voice (8 harmonics, -20 dB) is bit-exact (null -100 dB or better); band-limited noise at -45 dB between voice segments is reduced by at least `reduction` - 3 dB (-18 dB set, 15 dB required) and the voice after it returns to unity (null -60 dB); programme-like material (glide, 6 harmonics, light noise) passes at defaults with null -60 dB or better; with `roomTone` 0 dB the level in the reduced region stays within -5 to +1 dB of the original (learned floor between 0.85 and 1 of the true level gives -2.5 to -1.1 dB); breaths-only plus voice-only equals the delayed input; latency is 20 ms and matches an impulse.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Breath Reducer (`Odbr`)

Riduzione automatica dei respiri per tracce vocali. Categoria VST3 Fx|Restoration, stereo, lookahead fisso di 20 ms (comunicato come latenza, compensato dal bypass dell'host). Un solo guadagno collegato per i due canali. GPLv3, codice originale da tecniche pubbliche.

**Rilevamento.** Ogni 5 ms vengono analizzati gli ultimi 25 ms della somma mono: livello RMS, tasso di passaggi per zero e voicing (picco dell'autocorrelazione normalizzata di una copia decimata a circa 8 kHz, ritardi 2,5-12,5 ms). Un frame è un respiro quando non è silenzio (sopra -80 dB), il suo livello è sotto `energyThreshold` (predefinito -35 dB; i frame a questo livello o sopra sono sempre voce), il voicing è sotto 0,55 e il suo punteggio `0,6 x (1 - voicing / 0,6) + 0,4 x min(1, passaggi al secondo / 3000)` raggiunge `0,3 + 0,6 x breathThreshold`. Servono due frame consecutivi di respiro per avviare la riduzione.

**Guadagno.** Il guadagno obiettivo è `reduction` (da 0 a -40 dB, predefinito -12) durante un respiro e 0 dB altrimenti; il guadagno si muove nel dominio dei dB con `fadeIn` verso la riduzione e `fadeOut` di ritorno all'unità (1-100 ms; il tempo indicato è quello per percorrere il 90 % del movimento). `roomTone` (-80 dB = spento fino a 0 dB) aggiunge rumore nelle regioni ridotte in proporzione al guadagno tolto: un rumore a due bande (sotto e sopra 500 Hz) i cui livelli sono il minimo lentamente crescente dei livelli di banda dell'ingresso, scalati da `roomTone`. `monitor`: Output; Breaths only (la parte rimossa dell'ingresso); Voice only (il resto); i due ascolti sommati danno l'ingresso ritardato.

I valori predefiniti riducono i respiri di 12 dB senza tono d'ambiente; il materiale sopra la soglia di energia passa in modo identico bit per bit. Gli id dei parametri sono in `src/BreathReducerIds.h`; tutti i plugin hanno anche `mono` e `bypass` dell'host.

**Test** (`tests/`, 44,1 e 96 kHz): controlli condivisi; una voce sintetica (8 armoniche, -20 dB) è identica bit per bit (null -100 dB o meglio); rumore a banda limitata a -45 dB tra segmenti di voce ridotto di almeno `reduction` - 3 dB (impostati -18 dB, richiesti 15 dB) e la voce successiva torna all'unità (null -60 dB); materiale tipo programma (glissando, 6 armoniche, rumore lieve) passa ai valori predefiniti con null -60 dB o meglio; con `roomTone` a 0 dB il livello nella regione ridotta resta entro da -5 a +1 dB dell'originale (un livello appreso tra 0,85 e 1 di quello vero dà da -2,5 a -1,1 dB); solo respiri più solo voce uguale all'ingresso ritardato; la latenza è 20 ms e coincide con quella di un impulso.

</details>
