[English](SPEC.md) | **Italiano**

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
