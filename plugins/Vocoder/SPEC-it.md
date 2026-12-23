[English](SPEC.md) | **Italiano**

# Officina Vocoder (`Ovoc`, Fx|Modulation, ingresso MIDI)

Il MIDI arriva al sintetizzatore tramite `OfxProcessor::processMidi`, chiamato all'inizio di ogni blocco (anche in bypass); gli eventi sono applicati a inizio blocco (non a precisione di campione). Il plugin e' compilato con `MIDI_INPUT`, quindi l'host vede un ingresso MIDI.

Vocoder a canali. Il **modulatore** e' l'ingresso principale (L+R). La **portante** e' il sintetizzatore interno (8 voci MIDI,
oppure le altezze fisse `voicePitch1..8` quando nessun tasto MIDI e' premuto), l'ingresso sidechain opzionale e/o rumore
filtrato. Stereo, con `mono` e `bypass` comuni alla suite, nessuna latenza. DSP originale basato su tecniche pubbliche.

## Parametri

| ID | Intervallo | Predefinito | Note |
|---|---|---|---|
| `bands` | 8 .. 40 | 20 | centri logaritmici da 100 Hz a 12 kHz (o 0.42 fs) |
| `formantShift` | -12 .. +12 st | 0 | sposta i centri delle bande di sintesi (portante) |
| `smoothing` | 1 .. 50 ms | 5 | attacco dell'inviluppo |
| `release` | 10 .. 1000 ms (log) | 100 | rilascio dell'inviluppo |
| `spread` | 0 .. 100 % | 50 | bande pari/dispari a sinistra/destra (potenza costante) |
| `synthWave` | Saw, Square, Pulse, Supersaw | Saw | PolyBLEP a banda limitata |
| `tune` | -12 .. +12 st | 0 | |
| `detune`, `pulseWidth` (extra) | 0..50 ct, 5..50 % | 15, 25 | Supersaw (7 saw), ciclo di lavoro del Pulse |
| `synthLevel`, `scLevel`, `noiseMix` | 0..100 % | 100, 0, 8 | sorgenti della portante |
| `noiseFilter` | 500 Hz .. 16 kHz | 4 kHz | passa-alto sul rumore (sibilanti) |
| `modulatorMix`, `carrierMix`, `vocoderMix` | 0..100 % | 0, 0, 100 | voce secca, portante grezza, segnale vocodificato |
| `muteMod/Car/Voc`, `soloMod/Car/Voc` | bool | off | un percorso in mute e' muto; con un solo attivo suonano solo i percorsi in solo |
| `sustain` | 0 .. 100 % | 0 | con un tasto MIDI premuto i livelli delle bande non scendono sotto `sustain` x il loro picco a decadimento lento (3 s) |
| `voicePitch1..8` | 0 (spento) .. 96 (nota MIDI) | Do3, Sol3, Mi4, spente... | accordo fisso della portante |
| `eqGain1..5`, `eqFreq1..5`, `eqQ1..5` | -18..18 dB, 40 Hz..16 kHz, 0.3..8 | 0, 120/400/1200/3500/8000, 0.8 | pre-EQ del modulatore: shelf bassa, 3 picchi, shelf alta |
| `outGain` | -24 .. +12 dB | 0 | |

## Comportamento

- Analisi: per banda due filtri passa-banda del 2o ordine in cascata (larghezza = distanza tra le bande), raddrizzatore e
  inviluppo con attacco/rilascio (media di |x|). Sintesi: la portante attraversa gli stessi filtri ai centri traslati; ogni
  banda e' normalizzata dal proprio inseguitore di picco (attacco immediato, rilascio 60 ms) e scalata di
  `inviluppo del modulatore * pi/2`, cosi' il livello d'uscita segue la voce qualunque sia lo spettro della portante.
- Con modulatore muto l'uscita vocodificata e' esattamente muta (la portante si sente solo dal percorso `carrierMix`).
- MIDI: `VocoderProcessor::handleMidi()` gestisce note on/off, all-notes-off, all-sound-off. La classe base condivisa non
  consegna ancora il MIDI ai plugin (vedi rapporto): finche' non lo fara', in un host sono suonabili solo le voci fisse.

## Test (44.1 e 96 kHz)

Controlli comuni (fuzz anche con sidechain, stato, mono, bypass, traduzioni, testo dei parametri, preset, editor) piu':
modulatore muto < -80 dB (con portanti rumore e sidechain attive), la banda k di un tono al suo centro e' il massimo (>= 6 dB
sopra le vicine, >= 12 dB sopra le altre; teoria: -14 / -25 dB), >= 80 % dell'energia d'uscita entro +-0.5 ottave dal tono,
portante MIDI on/off, tenuta del sustain (teoria: -2.6 dB contro < -30 dB), spread, solo che isola un percorso, portante sidechain.
