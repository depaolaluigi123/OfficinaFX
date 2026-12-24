OfficinaFX - VST3 and LV2 plugins for macOS (Apple Silicon and Intel)
======================================================================

Each format has its own archive: the "-VST3" one holds the OfficinaFX folder (VST3 plugins), the
"-LV2" one the OfficinaFX-LV2 folder (LV2 plugins). Both contain this file.
Install the format your DAW uses (or both), then rescan the plugins in your DAW
(remove older copies of the same plugins there first, or the DAW will show them twice).

VST3: copy the whole OfficinaFX folder into

    ~/Library/Audio/Plug-Ins/VST3

LV2: copy the .lv2 folders inside OfficinaFX-LV2 (not OfficinaFX-LV2 itself: LV2 hosts do not
look into subfolders) into

    ~/Library/Audio/Plug-Ins/LV2

The plugins are not notarized by Apple. If macOS blocks them after a download, run:

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/OfficinaFX
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/LV2/Officina*.lv2

Copyright (C) 2026 Luigi De Paola
OfficinaFX is free software under the GNU GPL version 3. The full license text is in LICENSE.txt.
The notices of the libraries it contains are in THIRD_PARTY_NOTICES.txt.
