<details open>
<summary><b>EN English</b></summary>

<p align="center">
  <img src="docs/images/officinafx-icon-256.png" width="128" height="128" alt="OfficinaFX icon">
</p>

<h1 align="center">OfficinaFX</h1>

<p align="center">
  <b>OfficinaFX</b> is a free and open-source suite of <b>81 audio plugins</b> in <b>VST3</b> and <b>LV2</b> formats for Linux, Windows and macOS: dynamics, EQ, modulation, reverb, saturation, stereo and metering tools, and audio restoration.
</p>

Every plugin is stereo, with a Mono switch, presets and a resizable vector GUI. The interface is available in English (default) and Italian; the language is chosen per plugin from the menu in the header bar.

The suite has 81 plugins:

| Group | Plugins |
|---|---|
| Dynamics | Compressor Gate, Multiband Compressor, Limiter, VCA Compressor, Opto Compressor, FET Compressor, Tube Comp, Diode Compressor, Smooth Compressor, Upward Downward Compressor, Transient Shaper, Sibilance Reducer, Auto Level |
| EQ and tone | Parametric EQ, Graphic EQ, Proportional EQ, Console EQ, Inductor EQ, Passive EQ, Filter, EQ Match, String Resonator |
| Time and modulation | Delay, ADT Sim, Flanger, Phaser, Tremolo Vibrato Pan, Chorus, Frequency Shifter, Moving Sound Source, Pitch Shifter, Pitch Correction, Vocoder, EnvelopeFX, Rotary Speaker, Vibe, Octaver, Swell, Slicer |
| Reverb | Reverb, Shimmer |
| Harmonics and sound colour | Preamp, Analogizer, Exciter, Parallel Harmonics, Bass Harmonics, Loudness Waveshaper, Single Knob FX |
| Tape, records and saturation | Tape Sim, Vinyl Sim, RIAA Phono EQ, Console Saturation, Drive, Amp, Lo-Fi, Feedback |
| Guitar and bass rig with neural models and impulse responses | Neural Amp, Rig Chain, Impulse Response Loader |
| MIDI and synthesis | Audio to MIDI (guitar or bass to MIDI notes), Synth (instrument) |
| Stereo and metering | Stereo Width, Pseudo Stereo, Stereo Router, Mid Side Balance, Phase Align, Headphones Speaker Sim, Spectrum Analyzer, Loudness Meter, Tuner, Sound Generator |
| Restoration | Click Reducer, Clipping Repair, Hum Reducer, Broadband Noise Reducer, Noise Profile Reduction, Feedback Suppressor, Breath Reducer, Plosive Reducer, Reverb Reducer, Resonance Suppressor |

Each plugin is described in `plugins/<Name>/SPEC.md`.

## Installing

Extract the `.tar.xz` file for your system: on Linux and macOS with `tar -xf <file>` (or from the file manager), on Windows 11 (23H2 or newer) from File Explorer (right click, Extract All), on older Windows with [7-Zip](https://www.7-zip.org). Every system has two archives, one per format: `…-VST3.tar.xz` contains the `OfficinaFX` folder with the VST3 plugins, `…-LV2.tar.xz` the `.lv2` plugin folders themselves, without a folder around them. Download the format your DAW uses, or both.

On Linux you can also install the plugins from the package repositories: see [Linux packages](#linux-packages-apt-dnf-aur).

**VST3.** Copy the `OfficinaFX` folder, as it is, to one of these folders:

| System | Only for you | For all users (needs administrator rights) |
|---|---|---|
| Linux | `~/.vst3/` | `/usr/lib/vst3/` or `/usr/local/lib/vst3/` |
| Windows (64-bit) | `%LOCALAPPDATA%\Programs\Common\VST3\` | `C:\Program Files\Common Files\VST3\` |
| Windows (32-bit) | - | `C:\Program Files (x86)\Common Files\VST3\` |
| macOS | `~/Library/Audio/Plug-Ins/VST3/` | `/Library/Audio/Plug-Ins/VST3/` |

Pick the 64-bit or the 32-bit compressed file according to your DAW: a 32-bit plugin works only in a 32-bit host (and a 64-bit one only in a 64-bit host). The 32-bit versions need a processor with SSE2. macOS has only 64-bit plugins (Apple dropped 32-bit support), and the 32-bit Linux and Windows files do not replace the 64-bit ones: do not install both in the same folder.

Every plugin is a whole folder (for example `OfficinaFX/Officina Delay.vst3`): do not take single files out of it. Create the destination folder if it does not exist, then rescan the plugins in your DAW. If you have older copies of the same plugins (for example directly in the VST3 folder), delete them, or the DAW will show them twice.

**LV2.** Extract the LV2 archive into one of these folders, or copy the `.lv2` folders there (LV2 hosts do not look into subfolders):

| System | Only for you | For all users (needs administrator rights) |
|---|---|---|
| Linux | `~/.lv2/` | `/usr/lib/lv2/` or `/usr/local/lib/lv2/` |
| Windows | `%APPDATA%\LV2\` | `%COMMONPROGRAMFILES%\LV2\` |
| macOS | `~/Library/Audio/Plug-Ins/LV2/` | `/Library/Audio/Plug-Ins/LV2/` |

The same rules apply: pick 64 or 32 bits according to your DAW, keep every `.lv2` folder whole, and remove older copies of the same plugins.

In LV2 the sidechain input of a plugin is always there, even when nothing is routed to it. Phase Align and EQ Match therefore use it only once it carries a signal: until then Phase Align aligns the left channel with the right one and EQ Match learns the reference from the main input, as in VST3 without a sidechain. The factory presets also appear in the preset menu of LV2 hosts.

For example, on Linux:

```
mkdir -p ~/.vst3 ~/.lv2
tar -xf OfficinaFX-linux-64bit-VST3.tar.xz -C ~/.vst3
tar -xf OfficinaFX-linux-64bit-LV2.tar.xz -C ~/.lv2
```

The macOS plugins are not notarized by Apple. If macOS blocks them after a download, run:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/OfficinaFX
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/LV2/Officina*.lv2
```

### Linux packages (APT, DNF, AUR)

On Linux (x86) the plugins are also available as packages: `officinafx-vst3` installs the VST3 plugins in `/usr/lib/vst3/OfficinaFX/`, `officinafx-lv2` the LV2 plugins in `/usr/lib/lv2/` (`/usr/lib64/lv2/` on Fedora, RHEL and openSUSE). The package manager then installs the updates with the rest of the system. Remove copies installed by hand from the archives, or the DAW will show the plugins twice. The `.deb` and `.rpm` files are also attached to every GitHub release.

Debian 11, Ubuntu 20.04 and newer (64-bit and 32-bit):

```
sudo install -d -m 0755 /etc/apt/keyrings
curl -fsSL https://depaolaluigi123.github.io/OfficinaFX/officinafx.gpg | sudo tee /etc/apt/keyrings/officinafx.gpg >/dev/null
echo "deb [signed-by=/etc/apt/keyrings/officinafx.gpg] https://depaolaluigi123.github.io/OfficinaFX/apt stable main" | sudo tee /etc/apt/sources.list.d/officinafx.list
sudo apt update
sudo apt install officinafx-vst3 officinafx-lv2
```

Fedora, RHEL / Rocky / Alma 8 and newer (64-bit):

```
sudo curl -fsSL -o /etc/yum.repos.d/officinafx.repo https://depaolaluigi123.github.io/OfficinaFX/rpm/officinafx.repo
sudo dnf install officinafx-vst3 officinafx-lv2
```

openSUSE: `sudo zypper addrepo https://depaolaluigi123.github.io/OfficinaFX/rpm/officinafx.repo`, then `sudo zypper install officinafx-vst3 officinafx-lv2`.

Arch Linux and derivatives, from the AUR, with an AUR helper such as `yay`. Two versions, which replace each other:

- `yay -S officinafx-vst3-bin officinafx-lv2-bin` (package base `officinafx-bin`): the plugins of the release, ready in a minute;
- `yay -S officinafx-vst3 officinafx-lv2` (package base `officinafx`): compiled on your computer from the source of the release, with JUCE. It takes a while (all 70 plugins), and the tests are not run.

## Building

A compiled plugin runs only on the system it was built for, but the source code is the same for all of them. Each system's plugins must be compiled on that system.

| System | Requirements |
|---|---|
| Windows (64-bit and 32-bit) | Visual Studio 2022 or its Build Tools, CMake, Git (run the script in Git Bash, which has tar and xz) |
| Linux (64-bit and 32-bit x86) | Docker |
| macOS 10.15+ (Apple Silicon and Intel, 64-bit only) | Xcode command line tools, CMake, xz (`brew install xz`) |

CMake must be 3.22 or newer (the Docker images already have it). The first build needs an internet connection: it downloads JUCE 7.0.12.

```
./build.sh                # every version this computer can build, compressed in dist/
./build_and_install_user.sh          # only the version for this computer, installed for the current user
./build_and_install_user_vst3.sh     # the same, but builds and installs only the VST3 plugins
./build_and_install_user_lv2.sh      # the same, but builds and installs only the LV2 plugins
./build_and_install_system.sh        # the same as the first, but installs for all users (needs an administrator)
./build_and_install_system_vst3.sh   # for all users, VST3 only
./build_and_install_system_lv2.sh    # for all users, LV2 only
```

**Note:** before copying the new plugins, the `build_and_install_*` scripts delete everything in the `OfficinaFX` folder inside the VST3 folder, including any file of yours, and all the `Officina *.lv2` plugins in the LV2 folder, so that no old plugin stays. The other plugins are not touched. With `--only`, only the chosen plugins are replaced; with the `_vst3` and `_lv2` scripts, only the folder of that format is cleaned.

They call the scripts with the same names in `scripts/` and accept the options below. On Linux `build_and_install_user.sh` builds one variant only: `standard`, or an older one if your system needs it. It installs all the VST3 plugins in the `OfficinaFX` subfolder of your VST3 folder (on Linux `~/.vst3/OfficinaFX/`, the same folder the archives contain) and the LV2 plugins directly in your LV2 folder (on Linux `~/.lv2/`, on macOS `~/Library/Audio/Plug-Ins/LV2/`, on Windows `%APPDATA%\LV2\`), and replaces the installed ones with the same name (also VST3 plugins directly in the VST3 folder); if a test fails, it installs nothing. `build_and_install_user_vst3.sh` and `build_and_install_user_lv2.sh` compile, test and install only their format (they pass `--format vst3` or `--format lv2`), so they are faster; the plugins of the other format already installed are left as they are.

The `build_and_install_system*.sh` scripts do the same for all the users of the computer: VST3 in `/usr/local/lib/vst3/OfficinaFX/` and LV2 in `/usr/local/lib/lv2/` on Linux, in `/Library/Audio/Plug-Ins/VST3/OfficinaFX/` and `/Library/Audio/Plug-Ins/LV2/` on macOS, in `C:\Program Files\Common Files\VST3\OfficinaFX\` and `C:\Program Files\Common Files\LV2\` on Windows. Start them without `sudo`: the password is asked only to copy the plugins; on Windows start Git Bash with "Run as administrator". Copies installed for the current user stay: delete them, or the DAW may show the plugins twice.

`build.sh` builds for every system your computer can build for, runs the tests and puts two compressed files per system in `dist/`, one with the VST3 plugins and one with the LV2 plugins, each with a `README-OfficinaFX.txt`, the licenses and the version. To choose one system, name it: `bash scripts/build.sh linux`. You can also run `scripts/<system>/build.sh` directly.

| System | Files (`<format>` is `VST3` or `LV2`) |
|---|---|
| Linux 64-bit | `dist/linux-<variant>/OfficinaFX-linux-64bit[-<variant>]-<format>.tar.xz` |
| Linux 32-bit | `dist/linux-<variant>-32bit/OfficinaFX-linux-32bit[-<variant>]-<format>.tar.xz` |
| Windows 64-bit | `dist/windows/OfficinaFX-windows-64bit-<format>.tar.xz` |
| Windows 32-bit | `dist/windows-32bit/OfficinaFX-windows-32bit-<format>.tar.xz` |
| macOS (64-bit only) | `dist/macos/OfficinaFX-macos-64bit-universal-<format>.tar.xz` |

A Debug build adds `-debug` at the end, for example `OfficinaFX-windows-64bit-VST3-debug.tar.xz`.

`build.sh` builds the 64-bit versions. The 32-bit ones are built on request (below) and by GitHub Actions.

The unpacked plugins stay in `package/OfficinaFX/` (VST3) and `package/OfficinaFX-LV2/` (LV2) inside the build folder. If a test fails, the files of that system or variant are not created.

### Linux variants

The Linux plugins are compiled in Docker containers, in three variants:

| Variant | Built on | Works with |
|---|---|---|
| `standard` | Debian 11 | glibc 2.31 or newer |
| `old_distros` | Debian 10 | glibc 2.28 or newer |
| `manylinux2014` | CentOS 7 | glibc 2.17 or newer (maximum compatibility) |

`bash scripts/build.sh linux` builds all three; `bash scripts/build.sh linux standard` only one. With `--install`, when all three are built, the `standard` one is installed. The build stops if a plugin needs a newer glibc than its variant allows.

Each variant also exists in a 32-bit form (`standard-32bit`, `old_distros-32bit`, `manylinux2014-32bit`, same glibc limits), built in 32-bit containers: `bash scripts/build.sh linux all-32bit` builds the three, `bash scripts/build.sh linux standard-32bit` one. The 32-bit variants cannot be used with `--install` (they would replace the 64-bit plugins). On Windows, `bash scripts/build.sh windows 32bit` builds the 32-bit plugins (build folder `build-windows-32bit`); `--install` is refused for the same reason.

`bash scripts/build.sh linux native` builds without Docker, with your compiler and libraries (see below): the result is meant for your computer. On Windows, the Linux plugins are also built if WSL has a Linux distribution; without Docker in it, the `native` build is used.

### Options

| Option | Effect |
|---|---|
| `--only "Delay;Reverb"` | builds only these plugins (folder names in `plugins/`) |
| `--format vst3` / `--format lv2` | builds, tests, compresses and installs only that format (default: both). `dist/` then gets only that format's archive; the other one, from an earlier build, stays |
| `--no-tests` | skips the tests |
| `--build-only` | builds plugins and tests but does not run them |
| `--unit` / `--vst3` / `--lv2` | run only the unit tests / only the VST3 checks / only the LV2 checks |
| `--no-editor` | the VST3 and LV2 checks do not open the editors |
| `--install` | also copies the plugins to the `OfficinaFX` subfolder of your personal VST3 folder and to your personal LV2 folder |
| `--system` | like `--install`, but to the folders for all users (needs administrator rights) |
| `--debug` | Debug build |
| `--clean` | starts from an empty build folder |
| `--jobs N` | number of parallel jobs |

Libraries for the `native` Linux build (Debian/Ubuntu):

```
sudo apt install build-essential cmake git pkg-config libasound2-dev libfreetype6-dev \
  libfontconfig1-dev libx11-dev libxext-dev libxinerama-dev libxrandr-dev libxcursor-dev \
  libxcomposite-dev libxrender-dev libgl1-mesa-dev xvfb xz-utils
```

You can also use CMake directly; see the "Build" section of `docs/ARCHITECTURE.md`.

### Automatic builds and releases (GitHub Actions)

`.github/workflows/build.yml` builds and tests the three Linux variants (64-bit and 32-bit), macOS (64-bit only) and Windows (64-bit and 32-bit) on GitHub's machines, for every push to `main` and every pull request. Pushing a tag (for example `v1.0`) also publishes a GitHub release with all the compressed files and their checksums (`SHA256SUMS.txt`), if every build and test succeeds. The version comes from the Git tag; without tags, from `CMakeLists.txt`.

## Testing

Three kinds of test run for every plugin, all registered in CTest: the unit tests (`<Name>_44100`, `<Name>_96000`, label `unit`), a VST3 check (`<Name>_vst3`, label `vst3`) and an LV2 check (`<Name>_lv2`, label `lv2`). The checks, `scripts/plugin_check`, load the finished `.vst3` or `.lv2` as a host and verify scan data, stereo, parameters, audio at several rates and block sizes (finite, bounded, not silent), random parameter changes, state save/load, the factory presets in LV2 (listed by the host, each one loaded), re-preparing, create/destroy cycles and the editor. The processing time is printed for information only.

```
bash scripts/build.sh --build-only   # compile the plugins and the tests, run nothing
bash scripts/test.sh                 # run the tests of the existing build of this system
bash scripts/test.sh old_distros     # Linux: name the variant to test (default: standard)
```

`scripts/test.sh` takes `--only "A;B"` (whole plugin names), `--unit`, `--vst3`, `--lv2`, `--jobs N`, `--debug` and `--no-editor`. It writes JUnit XML to `test-results/<system>/` (on Linux `test-results/linux-<variant>/`), prints the failed tests and exits non-zero if one fails or none ran. Under GitHub Actions it also writes error annotations and a summary table. On Linux without a display it uses `xvfb-run`. `scripts/build.sh` without `--build-only` runs the same tests after building.

## Repository layout

- `plugins/`: one folder per plugin, with its source, tests and SPEC.
- `libs/`: shared code (`ofx_dsp`, `ofx_core`, `ofx_gui`, `ofx_test`).
- `build.sh`, `build_and_install_user*.sh`, `build_and_install_system*.sh`: shortcuts for the scripts with the same names in `scripts/`.
- `scripts/`: build scripts.
- `.github/workflows/`: automatic builds and releases.
- `templates/`: starting point for a new plugin.
- `docs/`: architecture and how to add a plugin; `docs/images/`: suite icon.

## License

Copyright (C) 2026 Luigi De Paola

OfficinaFX is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License v3.0 (GPL-3.0).

It is built on JUCE 7, which is available under the GPLv3. Neural Amp and Rig Chain also use NeuralAmpModelerCore (MIT), nlohmann/json (MIT) and Eigen (MPL-2.0), downloaded when the project is built, to play `.nam` models. No model and no impulse response is distributed with OfficinaFX, which is not affiliated with the Neural Amp Modeler project. The notices of the libraries included in the compiled plugins are in `THIRD_PARTY_NOTICES.txt`. VST is a registered trademark of Steinberg Media Technologies GmbH. Any other product or company name that may appear is a trademark of its owner and is used only to describe compatibility; OfficinaFX is not affiliated with or endorsed by any of them.

## Originality

All source code, graphics and presets in this repository were written from scratch for this project, using public DSP techniques (for example the RBJ "Audio EQ Cookbook" filters and a log-domain feed-forward compressor). The repository contains no third-party proprietary code or assets; the libraries it depends on are fetched at configure time and listed in `THIRD_PARTY_NOTICES.txt`.

</details>

<details>
<summary><b>IT Italiano</b></summary>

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

Ogni plugin è descritto in `plugins/<Nome>/SPEC.md`.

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

Si può usare anche CMake direttamente: vedi la sezione "Build" di `docs/ARCHITECTURE.md`.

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

</details>
