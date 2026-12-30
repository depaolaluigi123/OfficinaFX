[English](ARCHITECTURE.md) | **Italiano**

# Architettura della suite

Nome provvisorio della suite: **OfficinaFX** (prefisso codice `ofx`). Licenza: GPLv3.
Framework: JUCE **7.0.12** (ultima versione GPLv3), scaricato da CMake con FetchContent. C++20.

## Regole non negoziabili
1. Nessun codice, grafica, testo, preset, IR o nome di prodotto di terzi. Il DSP si scrive da zero
   usando tecniche pubbliche (filtri RBJ "Audio EQ Cookbook", compressori feed-forward in dominio log,
   ecc.). Nessun nome di marchio nel codice, nei commenti, nei nomi dei file o nel README.
   Un'eccezione: si possono usare librerie con licenza compatibile con la GPLv3 dove un formato di file le richiede. Oggi
   si tratta della riproduzione dei modelli neurali `.nam` (NeuralAmpModelerCore, MIT, con nlohmann/json, MIT, ed Eigen,
   MPL-2.0); i loro avvisi sono in `THIRD_PARTY_NOTICES.txt` e non viene distribuito alcun modello né risposta
   all'impulso. Il formato e la libreria NAM sono l'unico nome di terzi che compare, come attribuzione.
2. Un solo sorgente per tutte le piattaforme (Windows, Linux, macOS; x86/x64/arm64). Nessun codice
   specifico di piattaforma fuori da JUCE. Nessuna intrinsics SIMD scritta a mano.
3. Ogni plugin è **stereo 2-in/2-out** (più un bus sidechain stereo opzionale dove serve) con un parametro
   `mono` (casella "Mono"): quando attivo, l'ingresso viene sommato `(L+R)/2`, elaborato una sola volta e
   copiato su entrambe le uscite.
4. Formati: **VST3 e LV2** (nessun VST2, AU, CLAP o Standalone), entrambi compilati dallo stesso codice su ogni piattaforma.
5. Thread audio: niente allocazioni, lock, I/O o log in `processBlock`. Tutto pre-allocato in `prepareToPlay`.
6. Robustezza: flush dei denormali (`juce::ScopedNoDenormals`), stato dei filtri in `double`,
   protezione da NaN/Inf (se un'uscita non è finita, reset dello stato DSP e silenzio per quel blocco).
7. Nessuna retrocompatibilità: ogni plugin, e ogni effetto dentro Rig Chain, si considera pubblicato per la prima
   volta. Ordine, scale e valori predefiniti dei parametri sono quelli più sensati oggi, e il valore predefinito
   dichiarato di un parametro è quello di un'istanza nuova. Niente versioni dello stato, conversioni di sessioni o preset
   precedenti, né note che ne parlano. L'unica eccezione è una protezione che non deriva da versioni
   precedenti: Preamp tiene il proprio numero casuale quando in uno stato manca. La regola cambia solo
   per decisione dell'autore, per esempio dopo una pubblicazione.

## Lingue (inglese predefinito, italiano)
- **Plugin:** un solo binario con selettore lingua nel menu dell'header (English / Italiano).
  Predefinito: inglese. La suite è composta da N plugin indipendenti (un VST3 e un LV2 per effetto) e la lingua
  è **del singolo plugin**: cambiarla nel Compressor Gate non cambia gli altri plugin della suite.
  Salvata nel file impostazioni di quel plugin (`juce::PropertiesFile`,
  cartella dati utente `OfficinaFX/<NomePlugin>/settings.xml`), quindi ricordata alla prossima apertura
  di quel plugin; applicata subito, senza riavvio, all'editor e alle altre istanze aperte dello stesso plugin.
- Le stringhe dell'interfaccia stanno in una tabella di traduzione in `ofx_core` (`ofx::tr("key")` →
  testo nella lingua corrente). Ogni plugin aggiunge le proprie chiavi; un test verifica che ogni chiave
  abbia entrambe le traduzioni.
- I **nomi dei parametri visibili all'host** (automazione) restano sempre in inglese: VST3 non permette
  di cambiarli in modo affidabile durante l'uso. Nomi dei preset di fabbrica: in inglese.
- **Documentazione:** ogni file Markdown pubblicato esiste in due versioni: `NOME.md` (inglese) e
  `NOME-it.md` (italiano), con un link in cima a ciascuno verso l'altra lingua
  (es. `README.md` ↔ `README-it.md`).

## Struttura del repository
```
CMakeLists.txt            # root: FetchContent JUCE, opzioni, scopre da sola plugins/*/
cmake/OfxJuce.cmake       # compila i moduli JUCE UNA SOLA VOLTA nella libreria statica ofx_juce
cmake/OfxPlugin.cmake     # funzione ofx_add_plugin(NAME ... ): plugin + <Nome>_core + <Nome>_tests
libs/
  ofx_dsp/                # DSP (header + .cpp), test in libs/ofx_dsp/tests
  ofx_core/               # base processor, parametri, mono, preset manager, meter atomici, traduzioni
  ofx_gui/                # LookAndFeel della suite, knob, meter, header, grafici; test in libs/ofx_gui/tests
  ofx_rig/                # in comune tra i plugin per chitarra e basso (vedi sotto); test in libs/ofx_rig/tests
  ofx_test/               # harness di test condiviso (helper header-only + main), vedi "Test"
plugins/
  <NomePlugin>/           # una cartella per plugin, con SPEC.md / SPEC-it.md
    CMakeLists.txt  src/  tests/  [tools/]
templates/
  PluginTemplate/         # plugin minimo che compila, da copiare; NON compilato di default
docs/
```

## ofx_dsp (componenti condivisi)
- `Biquad` (RBJ cookbook: LP, HP, BP, Notch, Peak, LowShelf, HighShelf), coefficienti e stato in double,
  forma Transposed Direct Form II.
- `OnePole` smoother/filtri a un polo, `SmoothedParam` (rampa lineare/esponenziale per gain e frequenze).
- `DelayLine` (buffer circolare pre-allocato, per lookahead e delay).
- `LevelDetector`: peak / RMS (finestra configurabile), in dB.
- `GainComputer`: soglia, ratio, knee morbido, in dB (formula standard a curva quadratica nel knee).
- `Ballistics`: smoothing del guadagno in dB con attacco/rilascio separati e rilascio
  program-dependent opzionale.
- `Diffuser`: catena di filtri all-pass che sparpaglia il suono nel tempo (delay Diffuse); testato in
  `libs/ofx_dsp/tests/reverb_tests.cpp`.
- `DelayBlocks.h`: blocchi comuni a Delay e Rig Chain (stadi BBD e LoFi, lettura al contrario, lunghezze di diffusione).
- `ReverbBlocks.h`: blocchi comuni a Reverb e `ofx_rig` per gli algoritmi Bloom e Vintage Digital.
- Utility: `dbToGain`, `gainToDb` (con pavimento a -200 dB), costanti.

## Pronti ma non ancora usati
Questi componenti condivisi sono completi, ma oggi nessun plugin li usa. Sono tenuti apposta:
un nuovo plugin che ne ha bisogno può includerli invece di riscriverli.
- `ofx/dsp/OnePole.h`: passa-basso a un polo, come smoother (`setTimeMs`) o come filtro (`setCutoff`).
- `ofx/gui/GainReductionMeter.h`: barra che mostra quanti dB toglie un compressore; testato in
  `libs/ofx_gui/tests/gui_component_tests.cpp`.
- `ofx/gui/XYPad.h`: riquadro in cui si trascina un punto su due assi; testato in `libs/ofx_gui/tests/gui_component_tests.cpp`.

## ofx_rig (plugin per chitarra e basso: Neural Amp, Rig Chain)
Si collega con `LINK ofx_rig` in `ofx_add_plugin`.
- `NamSlot`: un modello `.nam` come processore stereo. Caricamento in background su un unico thread condiviso, scambio
  senza lock con dissolvenze di 10 ms, livello portato a -18 dB quando il file dichiara il proprio loudness,
  ricampionamento alla frequenza del modello (con latenza costante) e una delle due istanze ferma mentre gli ingressi
  sono identici. `NamEngine` è un modello mono ed è l'unico codice che vede la libreria dei modelli.
- `IrSlot`: lo stesso per le risposte all'impulso (fino a 1 s), normalizzate in energia, senza latenza.
- `ToneStack`, `KnobLaws` (manopole 0..10), `GuitarReverb` (molle, stanza, piastra, sala), `StreamResampler`.
- La libreria dei modelli ed Eigen sono scaricati da CMake, fissati a un commit, e compilati in `ofx_nam`. Le opzioni di
  cache `OFX_NAM_DIR` e `OFX_EIGEN_DIR` indicano invece sorgenti già presenti. Con `OFX_ONLY`, CMake configura
  `ofx_rig` (e scarica le due librerie) solo se uno dei plugin scelti lo collega.

## ofx_core
- `OfxProcessor` (deriva da `juce::AudioProcessor`): gestisce bus (main stereo, sidechain opzionale),
  `AudioProcessorValueTreeState`, parametro `mono`, parametro `bypass` interno, salvataggio stato
  (XML con attributo `ofxVersion`), latenza. Solo in LV2 i preset di fabbrica sono anche i programmi del plugin
  (JUCE li elenca come preset LV2) e `isSidechainConnected()` considera collegato il sidechain solo dopo che ha
  portato un segnale (LV2 non distingue una porta non collegata dal silenzio); in VST3 c'è un solo programma senza
  nome, come prima.
- `PresetManager`: preset di fabbrica definiti nel codice (valori scelti da noi) + preset utente in
  `<Documenti utente>/OfficinaFX/<Plugin>/*.ofxpreset` (XML).
- `MeterSource`: valori atomici (peak in/out, riduzione di guadagno) scritti dall'audio thread e letti dalla GUI a 30 Hz.

## ofx_gui (identità visiva originale della suite)
- Tema scuro "officina": sfondo grafite `#17191D`, pannelli `#22262C`, bordi `#30353D`,
  testo `#E6E8EB`, testo secondario `#8A93A0`. Ogni plugin ha un colore d'accento proprio
  (Compressor Gate: rame `#D9844A` per il compressore, verde salvia `#7FB38A` per gate/expander).
- Font: quello di sistema di JUCE (nessun font di terzi incluso).
- Knob piatti vettoriali: cerchio pieno del pannello, arco di valore nel colore d'accento, tacca bianca;
  etichetta sopra, valore sotto (doppio clic = valore di default, Ctrl+trascinamento = fine, clic destro = scrivi il valore).
- Header comune: nome suite + nome plugin a sinistra, selettore preset (◀ nome ▶, salva), casella **Mono**,
  pulsante di bypass, menu (info, licenza GPLv3).
- Meter verticali a segmenti continui (non LED), riduzione di guadagno dall'alto verso il basso.
- Finestra ridimensionabile in proporzione (scala 75%–200%). Un editor che da più largo può mostrare di più passa
  `maxBaseWidth` a `OfxEditorBase`: le proporzioni sono allora libere, la scala è quella che fa stare entrambi i lati e
  `layoutWidthChanged()` comunica la larghezza da disporre. Lo usa solo Rig Chain (più posti dei pedali in vista).

## Test
- Ogni plugin tiene i suoi test in `plugins/<Nome>/tests/*.cpp` (ogni file entra nell'unico eseguibile
  `<Nome>_tests`; CTest lo esegue a 44,1 kHz e 96 kHz come `<Nome>_44100` e `<Nome>_96000`). Le librerie condivise
  hanno i propri: `libs/ofx_dsp/tests`, `libs/ofx_gui/tests` (`ofx_dsp_tests`, `ofx_gui_tests`).
- Ogni plugin ha anche due controlli da host sui bundle finiti, `<Nome>_vst3` e `<Nome>_lv2` (etichette `vst3`
  e `lv2`): `scripts/plugin_check` carica il `.vst3` o il `.lv2` con il codice di hosting di JUCE e controlla dati di
  scansione, stereo, parametri, audio, stato, i preset LV2, ciclo di vita ed editor. Non serve scrivere nulla per averli.
- L'harness è `libs/ofx_test` (`#include <ofx/test/OfxTest.h>` e `<ofx/test/ProcessorTests.h>`): `OFX_TEST`,
  `OFX_CHECK`, `OFX_CHECK_NEAR`, generatori di segnali (`sine`, `noise`, `impulse`, `silence`, `constant`, `denormal`),
  misure (`peakDb`, `rmsDb`, `peakDbTail`, ...), `ofxtest::Rig<Processor>` (processor preparato, `set(id, valore)`,
  `run(segnale)` con blocchi di dimensione qualsiasi) e verifiche generiche in una riga: `checkFuzz`,
  `checkStateRoundTrip`, `checkMonoSwitch`, `checkBypass`, `checkLatencyMatchesImpulse`, `checkTranslations`,
  `checkParameterText`, `checkPresetsProcess`, `checkEditorRenders`. Non scrivere un `main()`: lo fornisce l'harness.
- Gli eseguibili extra che non sono test (strumenti per snapshot ecc.) vanno in `plugins/<Nome>/tools/`, mai in `tests/`.
- Verifica manuale finale in una DAW.

## Build
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64        # tutto (Windows; altrove ometti -G/-A)
cmake --build build --config Release --parallel
ctest --test-dir build -C Release
```
- I moduli JUCE sono compilati una sola volta in `ofx_juce`; i plugin compilano solo i propri sorgenti, quindi
  dopo la prima build un plugin si compila in pochi secondi.
- Opzioni di cache: `OFX_ONLY` (elenco di nomi di cartelle plugin, build parziale), `OFX_EXTRA_PLUGINS` (cartelle
  di plugin fuori da `plugins/`, es. `templates/PluginTemplate`), `OFX_BUILD_TESTS` (default ON),
  `OFX_BUILD_LIB_TESTS` (compila anche `libs/*/tests` quando `OFX_ONLY` è impostato; altrimenti in quel caso
  vengono saltati), `OFX_COPY_AFTER_BUILD` (default OFF, copia i plugin VST3 e LV2 nelle cartelle dei plugin
  dell'utente), `OFX_JUCE_DIR` (cartella sorgente JUCE esistente; viene trovata da sola in `build/_deps/juce-src` se
  esiste, così le altre cartelle di build non riscaricano JUCE).
- LV2: JUCE scrive i file `.ttl` di ogni bundle dopo il link, caricando il plugin con il suo `juce_lv2_helper`
  (quindi LV2 si compila sul sistema a cui è destinato, come tutto il resto). `cmake/OfxJuce.cmake` compila i plugin
  con una copia del wrapper LV2 di JUCE con tre correzioni per la 7.0.12: un ingresso opzionale non collegato, come il
  sidechain, è silenzio invece di un crash; un valore dell'host che il plugin arrotonda al suo passo viene rimandato
  all'host; i parametri continui con un passo lineare dichiarano `pprop:rangeSteps`. La cartella di JUCE non viene
  modificata. Su Linux ogni
  formato esporta solo i propri punti di ingresso (`cmake/vst3-linux.map`, `cmake/lv2-linux.map`).

## Come aggiungere un plugin
Aggiungere un plugin non richiede mai di modificare un file condiviso (CMake radice, liste di test, tabella
delle traduzioni). Più persone possono lavorare in parallelo su plugin diversi, ognuna nella propria cartella di build.

**1. Cartella.** Copia `templates/PluginTemplate` in `plugins/<Nome>` e rinomina (PowerShell, dalla radice del repo):
```
Copy-Item templates\PluginTemplate plugins\MyFx -Recurse
cd plugins\MyFx
Get-ChildItem -Recurse -File -Filter *PluginTemplate* | Rename-Item -NewName { $_.Name -replace 'PluginTemplate','MyFx' }
Get-ChildItem -Recurse -File | ForEach-Object { $p = $_.FullName; [IO.File]::WriteAllText($p, ([IO.File]::ReadAllText($p) -replace 'PluginTemplate','MyFx' -replace 'pluginTemplate','myFx' -replace 'Officina Template','Officina MyFx')) }
```
Poi imposta un **`PLUGIN_CODE` di 4 caratteri univoco** in `CMakeLists.txt` (la configurazione fallisce se è duplicato)
e controlla il titolo dell'header nell'editor. Struttura risultante:
```
plugins/MyFx/
  CMakeLists.txt        # ofx_add_plugin(...)
  SPEC.md               # (+ SPEC-it.md) cosa fa il plugin
  src/PluginEntry.cpp   # createPluginFilter() - l'unico file escluso da <Nome>_core
  src/*.cpp, *.h        # processor, editor, id, stringhe, preset, DSP di questo plugin
  tests/*.cpp           # test (raccolti in automatico)
  tools/                # eseguibili extra opzionali (non test)
```
Non serve modificare nient'altro: il `CMakeLists.txt` radice trova da solo `plugins/*/CMakeLists.txt`
(riesegui CMake dopo aver aggiunto una cartella).

**2. CMakeLists.txt** (è tutto qui):
```cmake
ofx_add_plugin(
  NAME MyFx                       # = nome cartella; target: MyFx_VST3, MyFx_LV2, MyFx_core, MyFx_tests
  PRODUCT_NAME "Officina MyFx"
  PLUGIN_CODE Omfx                # univoco, 4 caratteri
  DESCRIPTION "Cosa fa"
  VST3_CATEGORIES Fx)             # es. Fx Dynamics / Fx EQ / Fx Reverb
```
L'URI LV2 è `urn:officinafx:<nome in minuscolo>` (qui `urn:officinafx:myfx`): gli host lo salvano nelle sessioni,
quindi, come `PLUGIN_CODE`, non deve mai cambiare dopo che il plugin è stato pubblicato.
`src/*.cpp` (tranne `PluginEntry.cpp`) finisce nella libreria statica `MyFx_core` (collegata a `ofx_gui`, `ofx_core`,
`ofx_dsp`; la sua `src/` è una cartella include pubblica, quindi i test possono fare `#include <MyFxProcessor.h>`).
Argomenti opzionali: `SOURCES` (file extra), `LINK` (librerie extra), `TEST_RATES` (default `44100 96000`) e il flag `MIDI_INPUT`
(default spento: il plugin dichiara `acceptsMidi() == false`). Un plugin che usa il MIDI passa `MIDI_INPUT`, fa override di
`acceptsMidi()` restituendo true e dell'hook protetto `OfxProcessor::processMidi (const juce::MidiBuffer&)`, eseguito sul
thread audio all'inizio di ogni blocco (anche in bypass), prima di `processDsp()`.
Un plugin che invia MIDI passa `MIDI_OUTPUT`, fa override di `producesMidi()` restituendo true e di
`OfxProcessor::writeMidi (juce::MidiBuffer&, int numSamples, bool bypassed)`, eseguito alla fine di ogni blocco (anche in
bypass: chiude le note ancora accese e non invia altro). Il flag `INSTRUMENT` presenta il plugin come strumento e
implica `MIDI_INPUT`. `plugin_check` suona un accordo agli strumenti invece di inviare loro del rumore.

**3. Parametri** (`src/MyFxIds.h` per gli id stringa: sono salvati nelle sessioni; fino alla prima pubblicazione possono ancora cambiare, vedi regola 7):
```cpp
juce::AudioProcessor::BusesProperties makeBuses();          // stereo in/out (+ eventuale bus sidechain)
APVTS::ParameterLayout layout;
layout.add (core::makeFloat (ids::gain, "Gain", core::linearRange (-24.f, 24.f, 0.1f), 0.f, "dB", 1));
layout.add (core::makeBool (ids::on, "On", true));
layout.add (core::makeChoice (ids::mode, "Mode", { "Clean", "Soft" }, 0));
```
Esiste anche `core::logRange (lo, hi)` e funzioni opzionali di testo/parsing (`core::formatFrequency`,
`formatMilliseconds`...). I nomi dei parametri sono in inglese. Il processor deriva da `core::OfxProcessor` e chiama
`OfxProcessor (buses, "MyFx", layout)`, che **aggiunge `mono` e `bypass`** (`bypass` è il parametro di bypass del
host; la latenza è compensata automaticamente in bypass). Implementa `prepareDsp (fs, maxBlock)` (alloca qui;
`setLatencySamples()` se serve) e `processDsp (buffer)`; leggi i parametri con
`apvts.getRawParameterValue (id)->load()` (salva i puntatori nel costruttore), rispetta `isMonoOn()` (somma L+R,
elabora una volta, copia su entrambe), non produrre mai NaN/Inf, nessuna allocazione o lock in `processDsp`.
Pubblica i valori dei meter con `meters.holdMax (slot, dB)` (audio thread) e leggili nell'editor con `meters.take (slot)`.

**4. Preset.** `std::vector<core::FactoryPreset>` con `{ "Nome", { { id, valoreReale }, ... } }` (prima voce `"Default"`,
`{}`); i parametri non elencati restano al default; le scelte usano l'indice della voce. Crea
`core::PresetManager presets (apvts, "MyFx", makeFactoryPresets())` come membro del processor e ridefinisci `getPresets()`
(dichiarato da `OfxProcessor`; in LV2 i preset di fabbrica diventano i preset LV2 del plugin).

**5. Stringhe (inglese + italiano), registrate dal plugin stesso.** In `src/MyFxStrings.cpp`:
```cpp
const ofx::StringEntry kStrings[] = { { "k.gain", "Gain", "Guadagno" }, { "choice.Soft", "Soft", "Morbido" } };
void registerStrings() { ofx::core::Translations::get().registerStrings (kStrings); }
```
Chiama `registerStrings()` nel costruttore del processor. Le chiavi usate dai componenti: titoli dei pannelli,
etichette di knob/toggle/choice e **`choice.<testo inglese della voce>` per ogni voce di una scelta** (le voci comuni
come Off, On, Stereo, Mid, Side, Low-pass, High-pass, Left, Right... sono già fornite da `ofx_core`). Usa
`ofx::tr ("chiave")` nel tuo disegno. `ofxtest::checkTranslations<MyFxProcessor>()` verifica che esistano entrambe le lingue.

**6. Editor.** Deriva da `gui::OfxEditorBase (processor, baseW, baseH)`, aggiungi i figli a `content` con coordinate
della dimensione base, chiama `finishSetup()` per ultimo, usa un `juce::Timer` a 30 Hz per i meter. Componenti condivisi
in `libs/ofx_gui/include/ofx/gui/`: `OfxHeaderBar` (selettore preset, Mono, Bypass, menu - sempre per primo),
`OfxPanel`, `OfxKnob`, `OfxToggle`, `OfxChoice`, `OfxMeter`, `GainReductionMeter`, `SpectrumView`, `EqCurveView`,
`XYPad`, `StepSequencerView`, `Goniometer`, `CorrelationMeter`, `LoudnessDisplay`, `TabBar`, `BandStrip`, `FilePicker`.
Tutti prendono i colori da `gui::theme` e i testi da `ofx::tr`.

**7. Test** (`tests/*.cpp`, vedi "Test"): come minimo
```cpp
#include <ofx/test/ProcessorTests.h>
#include <MyFxProcessor.h>
using Plugin = ofx::myFx::MyFxProcessor;
OFX_TEST (fuzz)         { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state)        { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono)         { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass)       { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (editor)       { ofxtest::checkEditorRenders<Plugin>(); }
```
più i test del comportamento DSP con `ofxtest::Rig<Plugin> rig; rig.set (ids::gain, 6.f); auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, -20.0));`.

**8. Compilare e testare solo il tuo plugin** (una cartella di build separata per plugin):
```
cmake -S . -B build-myfx -G "Visual Studio 17 2022" -A x64 -DOFX_ONLY=MyFx
cmake --build build-myfx --config Release --parallel
ctest --test-dir build-myfx -C Release --output-on-failure
```
Il VST3 si trova in `build-myfx/plugins/MyFx/MyFx_artefacts/Release/VST3/`, l'LV2 in `.../Release/LV2/`. Per eseguire anche i test delle librerie
condivise aggiungi `-DOFX_BUILD_LIB_TESTS=ON`. Per provare il template stesso:
`-DOFX_ONLY=CompressorGate -DOFX_EXTRA_PLUGINS=templates/PluginTemplate` e compila i target `PluginTemplate_tests` / `PluginTemplate_VST3` / `PluginTemplate_LV2`.
