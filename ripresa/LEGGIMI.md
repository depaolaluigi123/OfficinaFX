# Materiale di lavoro (non deve arrivare su `main`)

Serve per continuare il lavoro sulla precisione descritto in `../RIPRESA_AUDIO_TO_MIDI.md`. Non serve per compilare o usare la suite.

**Prima di unire il branch a `main`:** `git rm -r ripresa RIPRESA_AUDIO_TO_MIDI.md`, togliere il riferimento al file nel commento di `libs/ofx_dsp/tests/poly_pitch_tests.cpp`, fare un commit e unire con "Squash and merge", così non restano nemmeno nella storia di `main`.

Servono Python 3 con `numpy`, CMake e un compilatore C++. I comandi sono per Linux; su Windows i programmi finiscono in `.exe`. Provato solo su Windows.

## Registrazioni

Cartella a scelta, fuori dal repository, indicata con `export OFX_REC=/percorso/registrazioni`:

| Raccolta | Link | Dove metterla |
|---|---|---|
| Guitar-TECHS (CC BY 4.0) | https://zenodo.org/records/14963133 | `techs/P1_singlenotes/audio/directinput/...` e `.../midi/...`, una cartella per ogni zip; bastano `directinput` e `midi` |
| GuitarSet (CC BY 4.0) | https://zenodo.org/records/3371780 | `guitarset/audio/` (mono pickup mix), `guitarset/ann/` (JAMS) |
| IDMT-SMT-Bass-Single-Track (CC BY-NC-ND 4.0) | https://zenodo.org/records/7544099 | `bass_check_only/audio/`, `bass_check_only/annotation/` |

La raccolta di basso serve **solo a misurare**: mai per addestrare. Le registrazioni non vanno nel repository.

## `note/`: riconoscimento di Audio to MIDI

```bash
cd ripresa/note
cmake -S . -B build-note -DCMAKE_BUILD_TYPE=Release && cmake --build build-note
python3 ../../libs/ofx_dsp/training/prep.py "$OFX_REC"   # crea real/
python3 evreal.py P3,G05,B 0.045      # Dal vivo, chitarra
python3 evreal.py P3,G05,B 0.07       # Dal vivo, basso
python3 evreal.py P3,G05,B 0.4        # Studio
python3 evreal.py G04 0.045           # chitarrista su cui si scelgono le soglie
python3 evalsyn.py make               # suoni sintetici
```

`final.py` ripete tutta la tabella. P3 e G05 sono la verifica finale: non usarli per scegliere le soglie.

## `ottave/`: Octaver, Harmonizer, Synth Mono, Feedback

```bash
cd ripresa/ottave
cmake -S . -B build-ottave -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR_SRC=/percorso/build-finale/_deps/juce-src && cmake --build build-ottave
python3 prep.py "$OFX_REC" > list.txt
./build-ottave/trk_artefacts/Release/trk list.txt   # note seguite
./build-ottave/up_artefacts/Release/up list.txt     # ottave alte
```

## `scala/`: Pitch Shifter

```bash
cd ripresa/scala
cmake -S . -B build-scala -DCMAKE_BUILD_TYPE=Release && cmake --build build-scala
mkdir -p out && python3 score.py P2 now singlenotes
```

Con `-DALTRO=/percorso/ScaleFollower.h` si confronta un'altra versione (`altro` al posto di `now`).

## `reaper/`: prove in Reaper

**I percorsi vanno aggiornati** per ogni computer: sono in cima a `start.py`, oppure nelle variabili `REAPER_EXE`, `REAPER_CFG`, `OFX_VST`. Lo script apre un Reaper separato, con una copia delle impostazioni in `reaper/work/` (ignorata da git: può contenere la licenza di Reaper).

```bash
cd ripresa/reaper
export REAPER_EXE=/opt/REAPER/reaper REAPER_CFG=~/.config/REAPER
mkdir -p work/vst      # copiarci i .vst3 da provare
python3 start.py       # deve stampare "params ... presets ..."
cd work && python3 ../gen_plucks.py
sh ../go.sh a2r.lua 40
```

I risultati sono in `work/out/`. Su Linux controllare che `start.py` abbia scritto la cartella giusta nella riga `vstpath` di `work/cfg/reaper.ini`; se il plugin non viene trovato, indicarla dalle preferenze di quel Reaper.

| Script | Che cosa prova |
|---|---|
| `a2r.lua` | Audio to MIDI, tre riproduzioni di fila in Dal vivo e Studio (10 note ogni volta) |
| `a2s.lua`, `a2f.lua` | Audio to MIDI verso Synth su un'altra traccia; poi `cmpnotes.py`, `lat.py` |
| `lat3.lua` | tempo del MIDI rispetto all'audio |
| `oc.lua`, `hs.lua` | pedale Octaver, scala di Pitch Shifter |
| `rc2.lua` | tipi del Treble Booster e Synth chitarra in Rig Chain; poi `rc2.py` |
| `fx.lua` | tutti gli effetti nuovi |

Gli script Python vanno lanciati da `work/` (per esempio `python3 ../lat.py a2f_plucks0`). Quelli con `user_clip` vogliono in `work/out/user_clip.wav` una registrazione DI propria, a 48 kHz: quattro accordi, La, Re, Mi, La, che iniziano circa a 0,2, 1,5, 3,1 e 4,5 secondi.
