# Precisione di Audio to MIDI: che cosa resta da fare

Aggiornato al 28 dicembre 2026.

## Il problema

Due piccole reti neurali riconoscono le note: la prima le trova, la seconda le accetta o le scarta. Sono usate da **Audio to MIDI** e dal **Synth chitarra in Poli di Rig Chain**.

Punteggio F1 (100 = perfetto: conta sia le note mancate sia quelle di troppo) su registrazioni DI di chitarristi non usati per l'addestramento:

| Materiale | Dal vivo | Studio | Traguardo | Stima dopo un nuovo addestramento |
|---|---|---|---|---|
| Accordi | 86 | 89 | 92 | 90-92 |
| Assoli | 83 | 82 | 92 | 85-88 |
| Basso | 88 | 88 | 92 | 90 |

- Le stime sono ipotesi, non misure. Le cifre del basso sono un po' ottimistiche: quelle linee sono state guardate mentre si sceglievano le soglie.
- Ritardo mediano in Dal vivo: circa 43 ms con la chitarra, 89 ms con il basso.
- **Mono:** circa il 10 % delle note ha l'altezza sbagliata (traguardo: 3 %). Con Pitch bend acceso va molto peggio (F1 59 sugli assoli, 31 sul basso).
- **Note in ritardo:** su 10 note pizzicate artificiali a 48 kHz, 5 arrivano dopo 150-300 ms in Dal vivo e 2 dopo 190-410 ms in Studio. La seconda rete dà loro 0,54-0,61, appena sotto la soglia di 0,62: vengono accettate solo da una regola di riserva, circa 240 ms dopo.
- **Assoli di uno dei chitarristi di verifica** (Guitar-TECHS P3): F1 68 in Studio, contro 93 dell'altro. Causa non accertata: può dipendere in parte dai tempi delle annotazioni.

## I test

I test **non usano registrazioni**: i suoni sono sintetici, generati dal codice. Le registrazioni vere sono servite solo ad addestrare e misurare, e non sono nel repository.

In `libs/ofx_dsp/tests/poly_pitch_tests.cpp` la costante `kLowBar` vale **0,2**: i test di precisione segnalano solo un guasto grave, **non un peggioramento**. Valori da rimettere:

| Test | Soglia originale | Misurato |
|---|---|---|
| Note singole, chitarra e basso | 0,97 | passava |
| Tutti gli accordi insieme | 0,92 | circa 0,95 |
| Accordo peggiore | 0,80 | 0,727 a 44,1 kHz; 0,667 a 48; 0,750 a 96 (**falliva**) |
| Arpeggi, note ripetute, ascolto lungo | 0,90 | passava |
| Dinamica | 0,80 | passava |

## Da dove ripartire, in ordine

1. **Note in ritardo, senza riaddestrare.** Provare una soglia di accettazione poco sotto 0,62 in `libs/ofx_dsp/src/PolyPitchDetector.cpp`. Oggi Sensibilità al 70 % le porta tutte in tempo, al 60 % no. Verificare che non aumentino le note di troppo.
2. **Mono, senza riaddestrare.** Provare l'inseguimento tradizionale già usato da Pitch Shifter e Octaver (`plugins/Octaver/src/NoteFollower.h`) al posto di `plugins/AudioToMIDI/src/MonoNoteTracker.h`. Sulle note singole di chitarra Pitch Shifter arriva al 99,9 %; sugli assoli va misurato.
3. **Assoli di P3.** Controllare a mano se sbaglia il riconoscimento o l'annotazione.
4. **Nuovo addestramento**, solo se i punti 1-3 non bastano: 4-10 ore di PC (stima), una rete più grande e altre registrazioni DI pulite con tempi esatti, soprattutto assoli, legati e bending. Per il basso serve una raccolta la cui licenza permetta l'addestramento: oggi manca.
5. Rimettere le soglie originali dei test.

## Regole per questo lavoro

- Solo registrazioni DI pulite, senza effetti, con licenza compatibile e citate in `THIRD_PARTY_NOTICES.txt` e in `libs/ofx_dsp/training/README.md`.
- Dal vivo deve essere precisa quanto possibile, solo più veloce; Studio può essere lenta.
- Musicisti separati tra addestramento, scelta delle soglie e verifica finale. Per il basso serve materiale di verifica nuovo.
- Il riconoscimento è condiviso: dopo ogni modifica rieseguire i test di `ofx_dsp`, AudioToMIDI e RigChain, e provare in Reaper almeno tre riproduzioni di fila.
- Limiti sulla CPU larghi: i server di GitHub sono più lenti.

I passaggi per ripetere l'addestramento e i link alle registrazioni sono in `libs/ofx_dsp/training/README.md`.
- Prima di riaddestrare i modelli, chiedere all'autore.

I programmi di misura sono in `ripresa/`, con i link a tutte le registrazioni in `ripresa/LEGGIMI.md`.

## Regole valide per tutto il progetto

- Nomi generici ovunque: nessun nome di pedali, marchi, plugin, musicisti, album o canzoni reali in codice, documenti, preset e commit. Pochi preset. I nomi delle versioni di Sustain Fuzz non si cambiano.
- Gli effetti sono per chitarra e basso.
- Nessuna retrocompatibilità: i plugin e gli effetti di Rig Chain si considerano pubblicati per la prima volta (regola 7 di `docs/ARCHITECTURE-it.md`).
- Limiti sulla CPU larghi, e saltati su GitHub (`ofxtest::skipCpuCheck()`).
- Su Windows non compilare da sorgenti nella cartella temporanea: MSBuild lì non segue le modifiche agli header.
- Commit, push e installazione solo su richiesta dell'autore.
