[English](SPEC.md) | **Italiano**

# Officina Filter (`Oflt`, Fx|Filter)

Filtro multimodo risonante creativo con LFO, sequencer a 16 passi, inseguitore d'inviluppo e delay sincronizzato al
tempo. Interfaccia viola (900 x 590) con display della risposta che segue il taglio modulato.

## Filtro (`type`, `slope`, `cutoff`, `resonance`, `drive`, `crush`)
Tipi: passa-basso, passa-alto, passa-banda, elimina-banda, picco, pettine, formante. Pendenza 12 o 24 dB/ott. Taglio
20 Hz-20 kHz. Il nucleo è un filtro a variabile di stato zero-delay-feedback con integratori limitati dolcemente
(lineari sotto 0,9, limitati a 1,4): con risonanza al 100 % autooscilla in una sinusoide limitata senza esplodere.
Risonanza 0 = Butterworth (un passa-basso 24 dB/ott a 1 kHz dà -6 dB a 1 kHz e -24,8 dB a 2 kHz). Pettine: delay
frazionario con feedback; formante: tre passa-banda interpolati su cinque vocali dal taglio. `drive` è un saturatore
prima del filtro, `crush` riduce l'uscita a 16..2 bit (16 = spento).

## Modulazione
`lfoAmt`, `seqAmt`, `envAmt` (+-100 %) spostano il taglio fino a +-4 ottave (sequencer e inviluppo sono unipolari);
`lfoRes`, `seqRes`, `envRes` (+-100 %) si sommano alla risonanza.
* LFO: `lfoRate` 0,02-20 Hz oppure `lfoSync` con `lfoDiv`; `lfoShape` seno, triangolo, dente di sega, quadra, casuale; `stereoPhase` 0-180 gradi.
* Sequencer: `seqSteps` 1-16, `step1`..`step16` (0-1), `seqRate` come valore di nota, `seqSwing`, `seqSmooth`. Segue la
  posizione dell'host in riproduzione, altrimenti gira libero al tempo dell'host.
* Inseguitore d'inviluppo: `envAttack`, `envRelease`, `envSens`.

## Delay e utilità
`delayOn`, `delaySync` con `delayDiv` oppure `delayTime` (10-2000 ms), `delayFeedback` (max 95 %, limitato
dolcemente), `delayMix`, `route` (filtro poi delay, o delay poi filtro). `mix`, `outGain`, filtri di utilità
`hpfL`/`hpfR`/`lpfL`/`lpfR` (12 dB/ott, "Off" agli estremi) con `link`. Più `mono` e `bypass` dell'host. Frequenza di
controllo: ogni 8 campioni. L'uscita è limitata dolcemente a circa +23,5 dBFS.

## Test
Controlli comuni più: pendenza 24 dB (-24 dB a 2 kHz, tolleranza 2 dB), forme dei filtri, crescita della risonanza,
formula del display contro la risposta misurata (< 0,4 dB sopra -70 dB), risonanza limitata e autooscillante, pettine,
formante, indice dei passi e swing, sequencer con `AudioPlayHead` simulato (tagli entro 0,03 ottave), gamma dell'LFO e
fase stereo, inviluppo, instradamento della modulazione, delay sincronizzato (+-3 campioni), decadimento del feedback,
bit crush, drive, filtri di utilità, mix.

## Preset
Default e sette preset di fabbrica.
