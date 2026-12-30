<p align="center">
  <a href="README.md">English</a> | <b>Italiano</b>
</p>

<p align="center">
  <img src="docs/images/officinafx-icon-256.png" width="128" height="128" alt="Icona OfficinaFX">
</p>

<h1 align="center">OfficinaFX</h1>

<p align="center">
  <b>OfficinaFX</b> è una suite libera e open source di <b>81 plugin audio</b> nei formati <b>VST3</b> e <b>LV2</b> per Linux, Windows e macOS: dinamica, equalizzazione, modulazione, riverbero, saturazione, strumenti stereo e di misura, restauro audio.
</p>

Ogni plugin è stereo, con interruttore Mono, preset e un'interfaccia vettoriale ridimensionabile. L'interfaccia è disponibile in inglese (predefinito) e in italiano; la lingua si sceglie per ciascun plugin dal menu nella barra superiore.

La suite comprende 81 plugin:

| Gruppo | Plugin |
|---|---|
| Dinamica | Compressor Gate, Multiband Compressor, Limiter, VCA Compressor, Opto Compressor, FET Compressor, Tube Comp, Diode Compressor, Smooth Compressor, Upward Downward Compressor, Transient Shaper, Sibilance Reducer, Auto Level |
| EQ e tono | Parametric EQ, Graphic EQ, Proportional EQ, Console EQ, Inductor EQ, Passive EQ, Filter, EQ Match, String Resonator |
| Tempo e modulazione | Delay, ADT Sim, Flanger, Phaser, Tremolo Vibrato Pan, Chorus, Frequency Shifter, Moving Sound Source, Pitch Shifter, Pitch Correction, Vocoder, EnvelopeFX, Rotary Speaker, Vibe, Octaver, Swell, Slicer |
| Riverbero | Reverb, Shimmer |
| Armoniche e colore del suono | Preamp, Analogizer, Exciter, Parallel Harmonics, Bass Harmonics, Loudness Waveshaper, Single Knob FX |
| Nastro, dischi e saturazione | Tape Sim, Vinyl Sim, RIAA Phono EQ, Console Saturation, Drive, Amp, Lo-Fi, Feedback |
| Catena per chitarra e basso con modelli neurali e risposte all'impulso | Neural Amp, Rig Chain, Impulse Response Loader |
| MIDI e sintesi | Audio to MIDI (da chitarra o basso a note MIDI), Synth (strumento) |
| Stereo e misura | Stereo Width, Pseudo Stereo, Stereo Router, Mid Side Balance, Phase Align, Headphones Speaker Sim, Spectrum Analyzer, Loudness Meter, Tuner, Sound Generator |
| Restauro | Click Reducer, Clipping Repair, Hum Reducer, Broadband Noise Reducer, Noise Profile Reduction, Feedback Suppressor, Breath Reducer, Plosive Reducer, Reverb Reducer, Resonance Suppressor |

Ogni plugin è descritto in `plugins/<Nome>/SPEC-it.md`.

## Installazione

Estrai il file `.tar.xz` del tuo sistema: su Linux e macOS con `tar -xf <file>` (o dal file manager), su Windows 11 (23H2 o successivo) da Esplora file (tasto destro, Estrai tutto), sulle versioni precedenti di Windows con [7-Zip](https://www.7-zip.org). Per ogni sistema ci sono due archivi, uno per formato: `…-VST3.tar.xz` contiene la cartella `OfficinaFX` con i plugin VST3, `…-LV2.tar.xz` direttamente le cartelle `.lv2` dei plugin, senza una cartella che le racchiuda. Scarica il formato che usa la tua DAW, oppure entrambi.

Su Linux puoi anche installare i plugin dai repository dei pacchetti: vedi [Pacchetti per Linux](#pacchetti-per-linux-apt-dnf-aur).

**VST3.** Copia la cartella `OfficinaFX`, così com'è, in una di queste cartelle:

| Sistema | Solo per te | Per tutti gli utenti (servono i permessi di amministratore) |
|---|---|---|
| Linux | `~/.vst3/` | `/usr/lib/vst3/` o `/usr/local/lib/vst3/` |
| Windows (64 bit) | `%LOCALAPPDATA%\Programs\Common\VST3\` | `C:\Program Files\Common Files\VST3\` |
| Windows (32 bit) | - | `C:\Program Files (x86)\Common Files\VST3\` |
| macOS | `~/Library/Audio/Plug-Ins/VST3/` | `/Library/Audio/Plug-Ins/VST3/` |

Scegli il file a 64 o a 32 bit in base alla tua DAW: un plugin a 32 bit funziona solo in un host a 32 bit (e uno a 64 bit solo in un host a 64 bit). Le versioni a 32 bit richiedono un processore con SSE2. Per macOS esistono solo plugin a 64 bit (Apple ha eliminato il supporto a 32 bit), e i file a 32 bit per Linux e Windows non sostituiscono quelli a 64 bit: non installarli entrambi nella stessa cartella.

Ogni plugin è una cartella intera (per esempio `OfficinaFX/Officina Delay.vst3`): non estrarne i singoli file. Se la cartella di destinazione non esiste, creala; poi fai una nuova scansione dei plugin nella DAW. Se hai copie più vecchie degli stessi plugin (per esempio direttamente nella cartella VST3), eliminale, altrimenti la DAW li mostra due volte.

**LV2.** Estrai l'archivio LV2 in una di queste cartelle, oppure copiaci le cartelle `.lv2` (gli host LV2 non guardano nelle sottocartelle):

| Sistema | Solo per te | Per tutti gli utenti (servono i permessi di amministratore) |
|---|---|---|
| Linux | `~/.lv2/` | `/usr/lib/lv2/` o `/usr/local/lib/lv2/` |
| Windows | `%APPDATA%\LV2\` | `%COMMONPROGRAMFILES%\LV2\` |
| macOS | `~/Library/Audio/Plug-Ins/LV2/` | `/Library/Audio/Plug-Ins/LV2/` |

Valgono le stesse regole: scegli 64 o 32 bit in base alla tua DAW, tieni intera ogni cartella `.lv2` ed elimina le copie più vecchie degli stessi plugin.

In LV2 l'ingresso sidechain di un plugin è sempre presente, anche quando non vi è collegato nulla. Phase Align ed EQ Match lo usano quindi solo quando porta un segnale: fino ad allora Phase Align allinea il canale sinistro con il destro ed EQ Match impara il riferimento dall'ingresso principale, come in VST3 senza sidechain. I preset di fabbrica compaiono anche nel menu dei preset degli host LV2.

Per esempio, su Linux:

```
mkdir -p ~/.vst3 ~/.lv2
tar -xf OfficinaFX-linux-64bit-VST3.tar.xz -C ~/.vst3
tar -xf OfficinaFX-linux-64bit-LV2.tar.xz -C ~/.lv2
```

I plugin per macOS non sono autenticati da Apple. Se macOS li blocca dopo un download, esegui:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/OfficinaFX
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/LV2/Officina*.lv2
```

### Pacchetti per Linux (APT, DNF, AUR)

Su Linux (x86) i plugin sono disponibili anche come pacchetti: `officinafx-vst3` installa i plugin VST3 in `/usr/lib/vst3/OfficinaFX/`, `officinafx-lv2` i plugin LV2 in `/usr/lib/lv2/` (`/usr/lib64/lv2/` su Fedora, RHEL e openSUSE). Gli aggiornamenti arrivano poi dal gestore dei pacchetti insieme al resto del sistema. Rimuovi le copie installate a mano dagli archivi, altrimenti la DAW mostra i plugin due volte. I file `.deb` e `.rpm` sono allegati anche a ogni release GitHub.

Debian 11, Ubuntu 20.04 e successive (64 e 32 bit):

```
sudo install -d -m 0755 /etc/apt/keyrings
curl -fsSL https://depaolaluigi123.github.io/OfficinaFX/officinafx.gpg | sudo tee /etc/apt/keyrings/officinafx.gpg >/dev/null
echo "deb [signed-by=/etc/apt/keyrings/officinafx.gpg] https://depaolaluigi123.github.io/OfficinaFX/apt stable main" | sudo tee /etc/apt/sources.list.d/officinafx.list
sudo apt update
sudo apt install officinafx-vst3 officinafx-lv2
```

Fedora, RHEL / Rocky / Alma 8 e successive (64 bit):

```
sudo curl -fsSL -o /etc/yum.repos.d/officinafx.repo https://depaolaluigi123.github.io/OfficinaFX/rpm/officinafx.repo
sudo dnf install officinafx-vst3 officinafx-lv2
```

openSUSE: `sudo zypper addrepo https://depaolaluigi123.github.io/OfficinaFX/rpm/officinafx.repo`, poi `sudo zypper install officinafx-vst3 officinafx-lv2`.

Arch Linux e derivate, dall'AUR, con un helper AUR come `yay`. Due versioni, che si sostituiscono a vicenda:

- `yay -S officinafx-vst3-bin officinafx-lv2-bin` (package base `officinafx-bin`): i plugin della release, pronti in un minuto;
- `yay -S officinafx-vst3 officinafx-lv2` (package base `officinafx`): compilati sul tuo computer dal sorgente della release, con JUCE. Richiede un po' di tempo (tutti i 70 plugin) e i test non vengono eseguiti.

## Compilazione

Un plugin compilato funziona solo sul sistema per cui è stato creato, ma il codice sorgente è lo stesso per tutti. I plugin di ogni sistema vanno compilati su quel sistema.

| Sistema | Requisiti |
|---|---|
| Windows (64 e 32 bit) | Visual Studio 2022 o i suoi Build Tools, CMake, Git (lo script va avviato in Git Bash, che contiene tar e xz) |
| Linux (x86 a 64 e a 32 bit) | Docker |
| macOS 10.15+ (Apple Silicon e Intel, solo 64 bit) | strumenti da riga di comando di Xcode, CMake, xz (`brew install xz`) |

Serve CMake 3.22 o successivo (le immagini Docker lo contengono già). La prima compilazione richiede una connessione internet, perché scarica JUCE 7.0.12.

```
./build.sh                # tutte le versioni possibili su questo computer, compresse in dist/
./build_and_install_user.sh          # solo la versione per questo computer, installata per l'utente corrente
./build_and_install_user_vst3.sh     # lo stesso, ma compila e installa solo i plugin VST3
./build_and_install_user_lv2.sh      # lo stesso, ma compila e installa solo i plugin LV2
./build_and_install_system.sh        # come sopra, ma installa per tutti gli utenti (serve l'amministratore)
./build_and_install_system_vst3.sh   # per tutti gli utenti, solo VST3
./build_and_install_system_lv2.sh    # per tutti gli utenti, solo LV2
```

**Attenzione:** prima di copiare i nuovi plugin, gli script `build_and_install_*` cancellano tutto il contenuto della cartella `OfficinaFX` dentro la cartella VST3, compresi eventuali file tuoi, e tutti i plugin `Officina *.lv2` nella cartella LV2, così non restano plugin vecchi. Gli altri plugin non vengono toccati. Con `--only` vengono sostituiti solo i plugin scelti; con gli script `_vst3` e `_lv2` viene pulita solo la cartella di quel formato.

Richiamano gli script con lo stesso nome in `scripts/` e accettano le opzioni indicate sotto. Su Linux `build_and_install_user.sh` compila una sola variante: la `standard`, o una più vecchia se il tuo sistema lo richiede. Installa tutti i plugin VST3 nella sottocartella `OfficinaFX` della tua cartella VST3 (su Linux `~/.vst3/OfficinaFX/`, la stessa cartella degli archivi) e i plugin LV2 direttamente nella tua cartella LV2 (su Linux `~/.lv2/`, su macOS `~/Library/Audio/Plug-Ins/LV2/`, su Windows `%APPDATA%\LV2\`), e sostituisce quelli già installati con lo stesso nome (anche i VST3 che si trovano direttamente nella cartella VST3); se un test fallisce, non installa nulla. `build_and_install_user_vst3.sh` e `build_and_install_user_lv2.sh` compilano, testano e installano solo il loro formato (passano `--format vst3` o `--format lv2`), quindi sono più veloci; i plugin dell'altro formato già installati restano come sono.

Gli script `build_and_install_system*.sh` fanno lo stesso per tutti gli utenti del computer: VST3 in `/usr/local/lib/vst3/OfficinaFX/` e LV2 in `/usr/local/lib/lv2/` su Linux, in `/Library/Audio/Plug-Ins/VST3/OfficinaFX/` e `/Library/Audio/Plug-Ins/LV2/` su macOS, in `C:\Program Files\Common Files\VST3\OfficinaFX\` e `C:\Program Files\Common Files\LV2\` su Windows. Avviali senza `sudo`: la password viene chiesta solo per copiare i plugin; su Windows apri Git Bash con "Esegui come amministratore". Le copie installate per l'utente corrente restano: eliminale, altrimenti la DAW può mostrare i plugin due volte.

`build.sh` compila per tutti i sistemi possibili sul tuo computer, esegue i test e mette in `dist/` due file compressi per sistema, uno con i plugin VST3 e uno con i plugin LV2, ciascuno con un `README-OfficinaFX.txt`, le licenze e la versione. Per scegliere un solo sistema basta nominarlo: `bash scripts/build.sh linux`. Si può anche avviare direttamente `scripts/<sistema>/build.sh`.

| Sistema | File (`<formato>` è `VST3` o `LV2`) |
|---|---|
| Linux 64 bit | `dist/linux-<variante>/OfficinaFX-linux-64bit[-<variante>]-<formato>.tar.xz` |
| Linux 32 bit | `dist/linux-<variante>-32bit/OfficinaFX-linux-32bit[-<variante>]-<formato>.tar.xz` |
| Windows 64 bit | `dist/windows/OfficinaFX-windows-64bit-<formato>.tar.xz` |
| Windows 32 bit | `dist/windows-32bit/OfficinaFX-windows-32bit-<formato>.tar.xz` |
| macOS (solo 64 bit) | `dist/macos/OfficinaFX-macos-64bit-universal-<formato>.tar.xz` |

Una compilazione Debug aggiunge `-debug` alla fine, ad esempio `OfficinaFX-windows-64bit-VST3-debug.tar.xz`.

`build.sh` compila le versioni a 64 bit. Quelle a 32 bit si compilano a richiesta (vedi sotto) e le compila GitHub Actions.

I plugin non compressi restano in `package/OfficinaFX/` (VST3) e `package/OfficinaFX-LV2/` (LV2) dentro la cartella di compilazione. Se un test fallisce, i file di quel sistema o di quella variante non vengono creati.

### Varianti per Linux

I plugin per Linux vengono compilati in container Docker, in tre varianti:

| Variante | Compilata su | Funziona con |
|---|---|---|
| `standard` | Debian 11 | glibc 2.31 o successiva |
| `old_distros` | Debian 10 | glibc 2.28 o successiva |
| `manylinux2014` | CentOS 7 | glibc 2.17 o successiva (massima compatibilità) |

`bash scripts/build.sh linux` le compila tutte e tre; `bash scripts/build.sh linux standard` solo una. Con `--install`, quando si compilano tutte, viene installata la `standard`. La compilazione si ferma se un plugin richiede una glibc più recente di quella ammessa dalla variante.

Ogni variante esiste anche a 32 bit (`standard-32bit`, `old_distros-32bit`, `manylinux2014-32bit`, con gli stessi limiti di glibc), compilata in container a 32 bit: `bash scripts/build.sh linux all-32bit` le compila tutte e tre, `bash scripts/build.sh linux standard-32bit` una sola. Le varianti a 32 bit non si possono usare con `--install` (sostituirebbero i plugin a 64 bit). Su Windows, `bash scripts/build.sh windows 32bit` compila i plugin a 32 bit (cartella di compilazione `build-windows-32bit`); anche qui `--install` viene rifiutato.

`bash scripts/build.sh linux native` compila senza Docker, con il compilatore e le librerie del tuo sistema (vedi sotto): il risultato è pensato per il tuo computer. Su Windows vengono compilati anche i plugin Linux, se WSL ha una distribuzione Linux; se lì manca Docker, si usa la compilazione `native`.

### Opzioni

| Opzione | Effetto |
|---|---|
| `--only "Delay;Reverb"` | compila solo questi plugin (nomi delle cartelle in `plugins/`) |
| `--format vst3` / `--format lv2` | compila, testa, comprime e installa solo quel formato (predefinito: entrambi). In `dist/` viene creato solo l'archivio di quel formato; quello dell'altro, di una compilazione precedente, resta |
| `--no-tests` | salta i test |
| `--build-only` | compila plugin e test senza eseguirli |
| `--unit` / `--vst3` / `--lv2` | esegue solo i test unitari / solo i controlli VST3 / solo i controlli LV2 |
| `--no-editor` | i controlli VST3 e LV2 non aprono gli editor |
| `--install` | copia i plugin anche nella sottocartella `OfficinaFX` della tua cartella VST3 personale e nella tua cartella LV2 personale |
| `--system` | come `--install`, ma nelle cartelle per tutti gli utenti (servono i permessi di amministratore) |
| `--debug` | compilazione Debug |
| `--clean` | riparte da una cartella di compilazione vuota |
| `--jobs N` | numero di processi in parallelo |

Librerie per la compilazione `native` su Linux (Debian/Ubuntu):

```
sudo apt install build-essential cmake git pkg-config libasound2-dev libfreetype6-dev \
  libfontconfig1-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev \
  libxcomposite-dev libxrender-dev libgl1-mesa-dev xvfb xz-utils
```

Si può usare anche CMake direttamente: vedi la sezione "Build" di `docs/ARCHITECTURE-it.md`.

### Build e release automatiche (GitHub Actions)

`.github/workflows/build.yml` compila e prova le tre varianti Linux (a 64 e a 32 bit), macOS (solo 64 bit) e Windows (a 64 e a 32 bit) sulle macchine di GitHub, a ogni push su `main` e a ogni pull request. Pubblicando un tag (per esempio `v1.0`) crea anche una release GitHub con tutti i file compressi e i loro checksum (`SHA256SUMS.txt`), se tutte le build e i test riescono. La versione viene dal tag Git; senza tag, da `CMakeLists.txt`.

## Test

Per ogni plugin girano tre tipi di test, tutti registrati in CTest: i test unitari (`<Nome>_44100`, `<Nome>_96000`, etichetta `unit`), un controllo VST3 (`<Nome>_vst3`, etichetta `vst3`) e un controllo LV2 (`<Nome>_lv2`, etichetta `lv2`). I controlli, `scripts/plugin_check`, caricano il `.vst3` o il `.lv2` finito come farebbe un host e verificano dati di scansione, stereo, parametri, audio con più frequenze e dimensioni di blocco (valori finiti, limitati, non silenzio), modifiche casuali dei parametri, salvataggio e caricamento dello stato, i preset di fabbrica in LV2 (elencati dall'host, caricati uno per uno), nuova preparazione, cicli di creazione e distruzione ed editor. Il tempo di elaborazione è stampato solo a titolo informativo.

```
bash scripts/build.sh --build-only   # compila plugin e test senza eseguire nulla
bash scripts/test.sh                 # esegue i test della build esistente di questo sistema
bash scripts/test.sh old_distros     # Linux: indica la variante da provare (predefinita: standard)
```

`scripts/test.sh` accetta `--only "A;B"` (nomi interi dei plugin), `--unit`, `--vst3`, `--lv2`, `--jobs N`, `--debug` e `--no-editor`. Scrive XML JUnit in `test-results/<sistema>/` (su Linux `test-results/linux-<variante>/`), stampa i test falliti e restituisce un codice diverso da zero se uno fallisce o se non ne gira nessuno. Sotto GitHub Actions scrive anche annotazioni di errore e una tabella riassuntiva. Su Linux senza display usa `xvfb-run`. `scripts/build.sh` senza `--build-only` esegue gli stessi test dopo la compilazione.

## Struttura del repository

- `plugins/`: una cartella per plugin, con sorgenti, test e SPEC.
- `libs/`: codice condiviso (`ofx_dsp`, `ofx_core`, `ofx_gui`, `ofx_test`).
- `build.sh`, `build_and_install_user*.sh`, `build_and_install_system*.sh`: scorciatoie per gli script con lo stesso nome in `scripts/`.
- `scripts/`: script di compilazione.
- `.github/workflows/`: build e release automatiche.
- `templates/`: punto di partenza per un nuovo plugin.
- `docs/`: architettura e come aggiungere un plugin; `docs/images/`: icona della suite.

## Licenza

Copyright (C) 2026 Luigi De Paola

OfficinaFX è software libero: puoi redistribuirlo e/o modificarlo secondo i termini della GNU General Public License v3.0 (GPL-3.0).

Si basa su JUCE 7, disponibile con licenza GPLv3. Neural Amp e Rig Chain usano anche NeuralAmpModelerCore (MIT), nlohmann/json (MIT) ed Eigen (MPL-2.0), scaricati durante la compilazione, per riprodurre i modelli `.nam`. Con OfficinaFX non è distribuito alcun modello né alcuna risposta all'impulso, e OfficinaFX non è affiliato al progetto Neural Amp Modeler. Gli avvisi delle librerie incluse nei plugin compilati sono in `THIRD_PARTY_NOTICES.txt`. VST è un marchio registrato di Steinberg Media Technologies GmbH. Ogni altro nome di prodotto o di azienda eventualmente citato è un marchio del rispettivo proprietario ed è usato solo per indicare la compatibilità; OfficinaFX non è affiliato né approvato da nessuno di loro.

## Originalità

Tutto il codice sorgente, la grafica e i preset di questo repository sono stati scritti da zero per questo progetto, con tecniche DSP pubbliche (ad esempio i filtri dell'"Audio EQ Cookbook" di RBJ e un compressore feed-forward nel dominio logaritmico). Il repository non contiene codice o risorse proprietarie di terzi; le librerie da cui dipende vengono scaricate in fase di configurazione e sono elencate in `THIRD_PARTY_NOTICES.txt`.

