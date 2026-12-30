<p align="center">
  <b>English</b> | <a href="README-it.md">Italiano</a>
</p>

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

