<details open>
<summary><b>EN English</b></summary>

# Officina Vocoder (`Ovoc`, Fx|Modulation, MIDI input)

MIDI reaches the synth through `OfxProcessor::processMidi`, called at the start of each block (also when bypassed); events are applied at the block start (not sample-accurate). The plugin is built with `MIDI_INPUT`, so the host sees a MIDI input.

Channel vocoder. The **modulator** is the main input (L+R). The **carrier** is the internal synthesiser (8 MIDI voices, or
the fixed pitches `voicePitch1..8` while no MIDI key is held), the optional sidechain input and/or filtered noise.
Stereo, suite-wide `mono` and `bypass`, no latency. Original DSP from public techniques.

## Parameters

| ID | Range | Default | Notes |
|---|---|---|---|
| `bands` | 8 .. 40 | 20 | log-spaced centres 100 Hz .. 12 kHz (or 0.42 fs) |
| `formantShift` | -12 .. +12 st | 0 | shifts the carrier (synthesis) band centres |
| `smoothing` | 1 .. 50 ms | 5 | envelope attack |
| `release` | 10 .. 1000 ms (log) | 100 | envelope release |
| `spread` | 0 .. 100 % | 50 | odd/even bands panned left/right (constant power) |
| `synthWave` | Saw, Square, Pulse, Supersaw | Saw | PolyBLEP band-limited |
| `tune` | -12 .. +12 st | 0 | |
| `detune`, `pulseWidth` (extra) | 0..50 ct, 5..50 % | 15, 25 | Supersaw (7 saws), Pulse duty |
| `synthLevel`, `scLevel`, `noiseMix` | 0..100 % | 100, 0, 8 | carrier sources |
| `noiseFilter` | 500 Hz .. 16 kHz | 4 kHz | high-pass on the noise (sibilance) |
| `modulatorMix`, `carrierMix`, `vocoderMix` | 0..100 % | 0, 0, 100 | dry voice, raw carrier, vocoded signal |
| `muteMod/Car/Voc`, `soloMod/Car/Voc` | bool | off | a muted path is silent; with any solo only soloed paths sound |
| `sustain` | 0 .. 100 % | 0 | while a MIDI key is held, band levels fall no lower than `sustain` x their slowly decaying peak (3 s) |
| `voicePitch1..8` | 0 (off) .. 96 (MIDI note) | C3, G3, E4, off... | fixed carrier chord |
| `eqGain1..5`, `eqFreq1..5`, `eqQ1..5` | -18..18 dB, 40 Hz..16 kHz, 0.3..8 | 0, 120/400/1200/3500/8000, 0.8 | modulator pre-EQ: low shelf, 3 peaks, high shelf |
| `outGain` | -24 .. +12 dB | 0 | |

## Behaviour

- Analysis: per band two cascaded 2nd-order band-pass filters (bandwidth = band spacing), rectifier and attack/release
  envelope (average |x|). Synthesis: the carrier goes through the same filter shapes at the shifted centres; each band is
  normalised by its own fast-attack / 60 ms-release peak tracker and scaled by `modulator envelope * pi/2`, so the output
  level follows the voice whatever the carrier spectrum.
- Silent modulator gives exactly silent vocoder output (the carrier is only heard through the `carrierMix` path).
- MIDI: `VocoderProcessor::handleMidi()` handles note on/off, all-notes-off, all-sound-off. The shared base class does not
  yet hand MIDI to plugins (see report): until it does, only the fixed voices are playable in a host.

## Tests (44.1 and 96 kHz)

Shared checks (fuzz incl. sidechain, state, mono, bypass, translations, parameter text, presets, editor) plus: silent
modulator < -80 dB (with noise and sidechain carriers on), band k of a tone at its centre is the maximum (>= 6 dB over
neighbours, >= 12 dB over the rest; theory: -14 / -25 dB), >= 80 % of the output energy within +-0.5 octave of the tone,
MIDI carrier on/off, sustain hold (theory: -2.6 dB vs < -30 dB), spread pans, solo isolates a path, sidechain carrier.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

</details>
