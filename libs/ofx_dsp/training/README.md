<details open>
<summary><b>EN English</b></summary>

# Training of the note recognition

Scripts behind `src/PolyPitchWeights.h` (first network) and `src/PolyPitchVerify.h` (second classifier). Python 3 with numpy only. No audio is kept in the repository, only the weights.

## Material

Synthetic (`gen.py`, `gen2.py` in the same style with more variety: weak fundamentals, palm mute, body resonances, compression, drive, more noise and more bass) and two sets of clean direct recordings of electric and acoustic guitar with note annotations:

- Guitar-TECHS, H. Pedroza, W. Abreu, R. M. Corey, I. R. Roman, CC BY 4.0, https://zenodo.org/records/14963133 (direct input and MIDI only; MIDI times shifted per file by the constant that puts them on the attacks).
- GuitarSet, Q. Xi, R. M. Bittner, J. Pauwels, X. Ye, J. P. Bello, CC BY 4.0, https://zenodo.org/records/3371780 (mono pickup mix and JAMS notes).

A third set, of bass lines under a non-commercial no-derivatives licence, was **never used to train the weights**. It was measured on during development, though, next to the development player, so it had a part in choosing the thresholds and the longer listening time for bass: its figures are not held out.

Split by player. Training: Guitar-TECHS P1, P2; GuitarSet players 00-03. Development (thresholds, listening times): GuitarSet player 04. Final figures only: Guitar-TECHS P3, GuitarSet player 05.

Only the Guitar-TECHS note times are moved (one constant per file); GuitarSet times are used as published.

## Steps

`R` is a folder of recordings laid out as `prep.py` expects (`R/techs`, `R/guitarset/audio`, `R/guitarset/ann`). Build the tools with `cmake -S . -B b && cmake --build b --config Release`.

1. `python prep.py R` writes `real/` (12 kHz float audio and `index.json`).
2. Synthetic frames: `python gen2.py data2/trN 1100 S` for N = 1..6 with seeds S = 21..26, and `python gen2.py data2/val 200 40`.
3. Real frames: `python realfeat.py` writes `data3/trr` (every second frame was kept: 311380 frames).
4. First network. Starting point: `python gen.py data/trN 1100 S` for N = 1..4 with S = 11..14 and `python gen.py data/val 200 7`, then `train.py 90000 m2.npz`. Final: `LR=1.6e-3 python train.py 55000 m4.npz m2.npz` on data2 and data3 (seed 1, real frames weighted twice; move `data/tr*` away first), then `python export.py m4.npz`.
5. Second classifier (every other clip is cut from the training players' recordings, the rest are synthetic; step 1 first), rebuilding `trackdump` and `track` after every round: `python fitver.py 0 3000 0` (with `kTrained = false` in the header), `python fitver.py 1 6000 0`, `python fitver.py 2 6000 0`, `python fitver.py 3 3000 0` (40000 steps, seed 0, at most 900000 rows; clip seeds 3000000 + 100000 x round + clip).

numpy on a CPU is enough: about half an hour for the networks, a quarter for the rounds (16 threads).

</details>

<details>
<summary><b>IT Italiano</b></summary>

# Addestramento del riconoscimento delle note

Script da cui derivano `src/PolyPitchWeights.h` (prima rete) e `src/PolyPitchVerify.h` (secondo classificatore). Python 3 con il solo numpy. Nel repository non è conservato alcun audio, solo i pesi.

## Materiale

Materiale sintetico (`gen.py`, e `gen2.py` nello stesso stile ma con più varietà: fondamentali deboli, palm mute, risonanze della cassa, compressione, saturazione, più rumore e più basso) e due raccolte di registrazioni dirette e pulite di chitarra elettrica e acustica, con le note annotate:

- Guitar-TECHS, H. Pedroza, W. Abreu, R. M. Corey, I. R. Roman, CC BY 4.0, https://zenodo.org/records/14963133 (solo ingresso diretto e MIDI; i tempi MIDI sono spostati, file per file, della costante che li porta sugli attacchi).
- GuitarSet, Q. Xi, R. M. Bittner, J. Pauwels, X. Ye, J. P. Bello, CC BY 4.0, https://zenodo.org/records/3371780 (mix mono del pickup e note JAMS).

Una terza raccolta, di linee di basso con licenza non commerciale e senza opere derivate, **non è mai stata usata per addestrare i pesi**. È stata però usata per le misure durante lo sviluppo, insieme al chitarrista di sviluppo, quindi ha contribuito alla scelta delle soglie e del tempo di ascolto più lungo per il basso: i suoi risultati non sono indipendenti.

Suddivisione per chitarrista. Addestramento: Guitar-TECHS P1, P2; GuitarSet, chitarristi 00-03. Sviluppo (soglie, tempi di ascolto): GuitarSet, chitarrista 04. Solo risultati finali: Guitar-TECHS P3, GuitarSet, chitarrista 05.

Sono spostati solo i tempi delle note di Guitar-TECHS (una costante per file); quelli di GuitarSet sono usati come pubblicati.

## Passaggi

`R` è una cartella di registrazioni organizzata come si aspetta `prep.py` (`R/techs`, `R/guitarset/audio`, `R/guitarset/ann`). Compila gli strumenti con `cmake -S . -B b && cmake --build b --config Release`.

1. `python prep.py R` scrive `real/` (audio float a 12 kHz e `index.json`).
2. Frame sintetici: `python gen2.py data2/trN 1100 S` per N = 1..6 con i semi S = 21..26, e `python gen2.py data2/val 200 40`.
3. Frame reali: `python realfeat.py` scrive `data3/trr` (è stato tenuto un frame su due: 311380 frame).
4. Prima rete. Punto di partenza: `python gen.py data/trN 1100 S` per N = 1..4 con S = 11..14 e `python gen.py data/val 200 7`, poi `train.py 90000 m2.npz`. Finale: `LR=1.6e-3 python train.py 55000 m4.npz m2.npz` su data2 e data3 (seme 1, frame reali con peso doppio; prima sposta altrove `data/tr*`), poi `python export.py m4.npz`.
5. Secondo classificatore (una clip su due è ritagliata dalle registrazioni dei chitarristi di addestramento, le altre sono sintetiche; prima esegui il passaggio 1), ricompilando `trackdump` e `track` dopo ogni ciclo: `python fitver.py 0 3000 0` (con `kTrained = false` nell'header), `python fitver.py 1 6000 0`, `python fitver.py 2 6000 0`, `python fitver.py 3 3000 0` (40000 passi, seme 0, al massimo 900000 righe; semi delle clip 3000000 + 100000 x ciclo + clip).

Basta numpy su una CPU: circa mezz'ora per le reti, un quarto d'ora per i cicli (16 thread).

</details>
