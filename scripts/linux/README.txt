OfficinaFX - VST3 and LV2 plugins for Linux (x86, 64-bit and 32-bit)
=====================================================================

Each format has its own archive: the "-VST3" one holds the OfficinaFX folder (VST3 plugins), the
"-LV2" one the OfficinaFX-LV2 folder (LV2 plugins). Both contain this file.
Install the format your DAW uses (or both), then rescan the plugins in your DAW.
From the folder where you extracted the archives:

    mkdir -p ~/.vst3 ~/.lv2
    cp -r OfficinaFX ~/.vst3/                 # VST3: this whole folder
    cp -r OfficinaFX-LV2/*.lv2 ~/.lv2/        # LV2: the .lv2 folders, not OfficinaFX-LV2 itself

Remove older copies of the same plugins (for example directly in ~/.vst3), or the DAW will show
them twice.

If the plugins do not load on an older distribution, use the "old_distros" or the
"manylinux2014" archive.

Copyright (C) 2026 Luigi De Paola
OfficinaFX is free software under the GNU GPL version 3. The full license text is in LICENSE.txt.
The notices of the libraries it contains are in THIRD_PARTY_NOTICES.txt.
