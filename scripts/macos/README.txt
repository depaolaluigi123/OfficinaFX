OfficinaFX - VST3 plugins for macOS (Apple Silicon and Intel)
==============================================================

Copy this whole OfficinaFX folder into this folder, then rescan the plugins in your DAW
(remove older copies of the same plugins there first, or the DAW will show them twice):

    ~/Library/Audio/Plug-Ins/VST3

The plugins are not notarized by Apple. If macOS blocks them after a download, run:

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/OfficinaFX

Copyright (C) 2026 Luigi De Paola
OfficinaFX is free software under the GNU GPL version 3. The full license text is in LICENSE.txt.
The notices of the libraries it contains are in THIRD_PARTY_NOTICES.txt.
