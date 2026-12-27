# Audio to MIDI: da dove riprendere

Situazione al 27 dicembre 2026. Il riconoscimento funziona ma non ha raggiunto i traguardi. I modelli restano quelli attuali; le soglie dei test sono state abbassate per non bloccare la build.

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

## Regole da rispettare

- Solo registrazioni DI pulite, senza effetti, con licenza compatibile e citate in `THIRD_PARTY_NOTICES.txt` e in `libs/ofx_dsp/training/README.md`.
- Dal vivo deve essere precisa quanto possibile, solo più veloce; Studio può essere lenta.
- Musicisti separati tra addestramento, scelta delle soglie e verifica finale. Per il basso serve materiale di verifica nuovo.
- Il riconoscimento è condiviso: dopo ogni modifica rieseguire i test di `ofx_dsp`, AudioToMIDI e RigChain, e provare in Reaper almeno tre riproduzioni di fila.
- Limiti sulla CPU larghi: i server di GitHub sono più lenti.

I passaggi per ripetere l'addestramento e i link alle registrazioni sono in `libs/ofx_dsp/training/README.md`.

## Stato della suite: compilazione finale da rifare

Il codice degli 81 plugin è finito, ma la compilazione finale è stata interrotta. **Nessuna delle novità è installata** e nulla è stato inserito in un commit.

- La compilazione precedente dava un crash in Audio to MIDI e quattro test falliti (Audio to MIDI in VST3 e LV2, `ofx_dsp` a 44,1 e 96 kHz). Causa: file oggetto vecchi mescolati ai nuovi. Le sorgenti erano una copia nella cartella temporanea di Windows, dove MSBuild non segue le modifiche agli header.
- **Alla ripresa:** compilare da zero in una cartella di build nuova, con le sorgenti di questo progetto e non con una copia nella cartella temporanea. Non riusare `build-neuralamp/all`.
- Poi: tutti i test (330), di nuovo con `GITHUB_ACTIONS=true`, prova in Reaper e installazione (Reaper chiuso, conferma di Windows).
- Con le soglie nuove `ofx_dsp` non è ancora stato eseguito.

## Riprendere da un altro computer

Il codice, i pesi delle reti, i test, gli script di addestramento e gli strumenti di misura sono nel repository. Non ci sono la cartella privata, le registrazioni e la memoria dell'assistente: quello che conta è riassunto qui.

### Compilare e provare

Comandi in `docs/ARCHITECTURE-it.md`; le librerie si scaricano da sole. In breve, su Windows:

```powershell
cmake -S . -B build-finale -G "Visual Studio 17 2022" -A x64
cmake --build build-finale --config Release --parallel
ctest --test-dir build-finale -C Release -j 8 --output-on-failure
```

Devono risultare 81 VST3 e 81 LV2. Il workflow di GitHub parte da solo su `main`, sui tag e sulle pull request, non su un altro branch: lì va avviato a mano.

Da controllare in Reaper, dopo la compilazione finale: Audio to MIDI verso Synth su un'altra traccia (Dal vivo e Studio, tre riproduzioni di fila), Octaver sugli accordi, tipi del Treble Booster in Rig Chain (devono avere livelli simili), Synth chitarra in Poli.

### Su Linux

I pacchetti di sistema necessari (Debian/Ubuntu) sono elencati in `scripts/linux/debian.Dockerfile`.

```bash
cmake -S . -B build-finale -DCMAKE_BUILD_TYPE=Release
cmake --build build-finale --parallel
ctest --test-dir build-finale -j 8 --output-on-failure
GITHUB_ACTIONS=true ctest --test-dir build-finale -j 8 --output-on-failure
```

Per l'installazione ci sono `scripts/build_and_install_vst3.sh` e `scripts/build_and_install_lv2.sh`. Le cartelle dell'utente sono `~/.vst3` e `~/.lv2`: non servono permessi di amministratore.

Le modifiche di questa fase sono state compilate e provate **solo su Windows**. Su Linux verificare quindi prima la compilazione, e in Reaper il ritardo del MIDI: l'anticipo automatico è stato provato solo con Reaper 6.28 per Windows. Se le note arrivano troppo presto, usare Tempi MIDI = Standard.

### Prima di unire il branch a `main`

Togliere la cartella `ripresa/` e questo file, che servono solo al lavoro in corso: `git rm -r ripresa RIPRESA_AUDIO_TO_MIDI.md`, sistemare il commento che lo cita in `libs/ofx_dsp/tests/poly_pitch_tests.cpp`, poi usare "Squash and merge".

### Che cosa è cambiato

- Plugin nuovi: Audio to MIDI, Synth, Rotary Speaker, Octaver, Shimmer, Vibe, Swell, Slicer, Feedback.
- Aggiornati: Rig Chain, Pitch Shifter (segue una scala), Delay (ripetizioni al contrario), Phaser (stadi o avvallamenti).
- Reaper 6.28 ritarda il MIDI in uscita di un VST3 della latenza dichiarata, pur compensando l'audio. Per questo esiste "Tempi MIDI": Auto anticipa gli eventi solo in Reaper VST3.
- Ottave e armonie sul basso restano sotto il 95 % di note giuste voluto: Octaver 76 %, Harmonizer 90 %, Synth Mono e Feedback 89 %. Sulla chitarra sono tra 98,6 e 99,4 %.
- Suoni e livelli sono stati misurati, non ascoltati.

### Che cosa va rifatto o copiato a parte

- **Registrazioni:** servono solo per misurare o riaddestrare. I link di tutte e tre le raccolte sono in `ripresa/LEGGIMI.md`.
- **Programmi di misura e script di Reaper:** sono in `ripresa/`, con le istruzioni in `ripresa/LEGGIMI.md`. **I percorsi vanno aggiornati** sul nuovo computer.
- **Registrazione dell'autore** usata nelle prove con gli accordi: non è nel repository, va copiata a parte o rifatta.
- **Mappa privata dei plugin:** va aggiornata sul computer che la contiene. Lì, dopo l'installazione, gli stati passano da "da installare" a "installata".

### Decisioni prese

- Modelli attuali tenuti; prima di riaddestrarli, chiedere all'autore.
- Crediti delle registrazioni: in `THIRD_PARTY_NOTICES.txt` (nota iniziale e ultima sezione) e in `libs/ofx_dsp/training/README.md`.
- Nomi generici ovunque: nessun nome di pedali, marchi, plugin, musicisti, album o canzoni reali in codice, documenti, preset e commit. Pochi preset. I nomi delle versioni di Sustain Fuzz non si cambiano.
- Gli effetti sono per chitarra e basso.
- Limiti sulla CPU larghi, e saltati su GitHub (`ofxtest::skipCpuCheck()`).
- Commit, push e installazione solo su richiesta dell'autore.
