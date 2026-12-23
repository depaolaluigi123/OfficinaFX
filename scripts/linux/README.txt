OfficinaFX - VST3 plugins for Linux (x86, 64-bit and 32-bit)
=============================================================

Copy this whole OfficinaFX folder to your personal VST3 folder, then rescan the plugins in your DAW.
From the folder where you extracted the archive:

    mkdir -p ~/.vst3
    cp -r OfficinaFX ~/.vst3/

Remove older copies of the same plugins (for example directly in ~/.vst3), or the DAW will show
them twice.

If the plugins do not load on an older distribution, use the "old_distros" or the
"manylinux2014" archive.

Copyright (C) 2026 Luigi De Paola
OfficinaFX is free software under the GNU GPL version 3. The full license text is in LICENSE.txt.
The notices of the libraries it contains are in THIRD_PARTY_NOTICES.txt.
