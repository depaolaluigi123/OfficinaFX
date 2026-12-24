OfficinaFX - VST3 and LV2 plugins for Windows (64-bit and 32-bit)
==================================================================

Each format has its own archive: the "-VST3" one holds the OfficinaFX folder (VST3 plugins), the
"-LV2" one the OfficinaFX-LV2 folder (LV2 plugins). Both contain this file.
Install the format your DAW uses (or both), then rescan the plugins in your DAW
(remove older copies of the same plugins there first, or the DAW will show them twice).

VST3: copy the whole OfficinaFX folder into one of these folders:

    C:\Program Files\Common Files\VST3              (all users)
    %LOCALAPPDATA%\Programs\Common\VST3             (only you)

LV2: copy the .lv2 folders inside OfficinaFX-LV2 (not OfficinaFX-LV2 itself: LV2 hosts do not
look into subfolders) into one of these folders:

    %COMMONPROGRAMFILES%\LV2                         (all users)
    %APPDATA%\LV2                                    (only you)

To see the OfficinaFX icon on the folders, run once: attrib +r "<folder>" (Windows only shows it for read-only folders).

Copyright (C) 2026 Luigi De Paola
OfficinaFX is free software under the GNU GPL version 3. The full license text is in LICENSE.txt.
The notices of the libraries it contains are in THIRD_PARTY_NOTICES.txt.
