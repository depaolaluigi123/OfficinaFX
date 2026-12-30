<details open>
<summary><b>EN English</b></summary>

# Officina Opto Compressor (`Oopt`)

Optical-cell style leveling amplifier: two main knobs and a mode switch.

## Parameters

- `peakReduction` 0...100 (sidechain gain 0...+40 dB against a fixed -20 dBFS threshold), `gain` 0...40 dB output makeup, `mode` (Compress: ~3:1 with a 10 dB knee | Limit: very high ratio, 3 dB knee).
- `cell` (A: two-stage release, about 60 ms to half of the reduction, then 1...5 s depending on how long and how hard the signal was compressed | B: single, faster and more linear release of 0.3...1.5 s).
- `hfEmphasis` 0...100 % (sidechain high shelf up to +10 dB at 2 kHz and low shelf down to -6 dB at 200 Hz), `analog` 0...100 % (soft tube-like saturation and a little hiss, none at 0), `mix`, `outGain`, `vuMode` (GR | In | Out: what the lamp ring shows; GUI only).

All plugins of the suite also have `mono` and the host `bypass`. Parameter names are English; GUI texts are English/Italian.

## Implementation notes

- Detector: 5 ms RMS-like on the stereo-linked sidechain. The cell model keeps a slow memory of the applied reduction; attack is level dependent (about 10 ms, faster when far above). Zero latency.
- Cell A splits the reduction into a fast part (60 ms release) and a slow part (half of the target, charged with a 350 ms time constant) whose release lasts 1...5 s according to the memory.

## GUI

Original round 'cell lamp' with a 28-segment LED ring whose glow follows the optical cell; amber accent.

## Tests

Two-stage release (recovery to 3 dB takes longer after 2 s than after 0.2 s); cell B releases faster than A after long compression; Limit reduces more than Compress; peak reduction scales the amount; HF emphasis makes highs trigger more; mix 0 = dry and no noise by default; analog is bounded; plus the shared checks. They run at 44.1 and 96 kHz.

Licence: GPLv3. All code is original and written from public techniques.

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Officina Opto Compressor (`Oopt`)

Amplificatore livellatore in stile cella ottica: due manopole principali e un selettore di modo.

## Parametri

- `peakReduction` 0...100 (guadagno del sidechain 0...+40 dB rispetto a una soglia fissa di -20 dBFS), `gain` 0...40 dB di makeup in uscita, `mode` (Compress: ~3:1 con knee da 10 dB | Limit: rapporto molto alto, knee da 3 dB).
- `cell` (A: rilascio a due stadi, circa 60 ms per dimezzare la riduzione, poi 1...5 s in base a quanto a lungo e quanto forte e' stato compresso | B: rilascio singolo piu' rapido e lineare, 0,3...1,5 s).
- `hfEmphasis` 0...100 % (shelf alto nel sidechain fino a +10 dB a 2 kHz e shelf basso fino a -6 dB a 200 Hz), `analog` 0...100 % (saturazione morbida tipo valvola e un po' di fruscio, niente a 0), `mix`, `outGain`, `vuMode` (GR | In | Out: cosa mostra l'anello della lampada; solo GUI).

Tutti i plugin della suite hanno anche `mono` e il `bypass` dell'host. I nomi dei parametri sono in inglese; i testi della GUI sono in inglese/italiano.

## Note di implementazione

- Rilevatore: tipo RMS da 5 ms sul sidechain collegato stereo. Il modello della cella tiene una memoria lenta della riduzione applicata; l'attacco dipende dal livello (circa 10 ms, piu' rapido se si e' molto sopra). Latenza zero.
- La cella A divide la riduzione in una parte rapida (rilascio 60 ms) e una lenta (meta' del bersaglio, caricata con costante 350 ms) il cui rilascio dura 1...5 s in base alla memoria.

## GUI

Originale 'lampada della cella' circolare con anello a 28 segmenti, il cui bagliore segue la cella ottica; accento ambra.

## Test

Rilascio a due stadi (il recupero a 3 dB richiede piu' tempo dopo 2 s che dopo 0,2 s); la cella B rilascia piu' in fretta della A dopo una compressione lunga; Limit riduce piu' di Compress; peak reduction scala la quantita'; l'enfasi HF fa scattare di piu' gli acuti; mix 0 = dry e nessun rumore di default; analog resta limitato; piu' i controlli generici. Girano a 44,1 e 96 kHz.

Licenza: GPLv3. Tutto il codice e' originale e scritto con tecniche pubbliche.

</details>
