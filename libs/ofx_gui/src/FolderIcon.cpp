// OfficinaFX - applies the logo as icon of the presets folders (Linux and Windows). GPLv3.
#if JUCE_WINDOWS || defined(_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

#include <ofx/gui/Logo.h>

namespace ofx::gui
{
namespace
{
    juce::MemoryBlock renderPng (int size)
    {
        juce::MemoryOutputStream out;
        juce::PNGImageFormat().writeImageToStream (renderLogoImage (size), out);
        return juce::MemoryBlock (out.getData(), out.getDataSize());
    }

    // Writes the icon files into one folder; false if anything failed.
    bool applyTo (const juce::File& folder)
    {
        if (! folder.isDirectory())
            return false;

#if JUCE_WINDOWS
        const auto ico = folder.getChildFile ("officinafx.ico");
        const auto ini = folder.getChildFile ("desktop.ini");
        if (ico.existsAsFile() && ini.existsAsFile())
            return true;

        // An ICO file can wrap a PNG directly: header, one 16-byte entry, then the PNG (256 px is stored as 0).
        const auto png = renderPng (256);
        juce::MemoryOutputStream out;
        out.writeShort (0);
        out.writeShort (1);
        out.writeShort (1);
        out.writeByte (0);
        out.writeByte (0);
        out.writeByte (0);
        out.writeByte (0);
        out.writeShort (1);
        out.writeShort (32);
        out.writeInt ((int) png.getSize());
        out.writeInt (22);
        out.write (png.getData(), png.getSize());

        const bool ok = ico.replaceWithData (out.getData(), out.getDataSize())
                        && ini.replaceWithText ("[.ShellClassInfo]\r\nIconResource=officinafx.ico,0\r\n", false, false, "\r\n");
        if (ok)
        {
            SetFileAttributesW (ini.getFullPathName().toWideCharPointer(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);
            SetFileAttributesW (ico.getFullPathName().toWideCharPointer(), FILE_ATTRIBUTE_HIDDEN);
            // Windows reads desktop.ini only for folders with the read-only (or system) attribute.
            SetFileAttributesW (folder.getFullPathName().toWideCharPointer(), FILE_ATTRIBUTE_READONLY);
        }
        return ok;
#elif JUCE_LINUX
        const auto png = folder.getChildFile (".officinafx.png");
        const auto directory = folder.getChildFile (".directory");
        if (png.existsAsFile() && directory.existsAsFile())
            return true;

        const auto data = renderPng (256);
        return png.replaceWithData (data.getData(), data.getSize())
               && directory.replaceWithText ("[Desktop Entry]\nIcon=./.officinafx.png\n", false, false, "\n");
#else
        // macOS: a folder icon needs Objective-C (NSWorkspace setIcon:); not done.
        return false;
#endif
    }
} // namespace

void applyFolderIcon (const juce::File& folder)
{
    try
    {
        applyTo (folder);
        applyTo (folder.getParentDirectory());
    }
    catch (...)
    {
    }
}
} // namespace ofx::gui
