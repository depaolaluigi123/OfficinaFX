#include <ofx/gui/FilePicker.h>

#include <juce_audio_formats/juce_audio_formats.h>

namespace ofx::gui
{
using namespace theme;

FilePicker::FilePicker (juce::Colour a) : accent (a)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
}

bool FilePicker::isAudioFile (const juce::File& f)
{
    const auto ext = f.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".ogg";
}

juce::String FilePicker::getDisplayText() const
{
    if (showUnsupported)
        return tr ("gui.fileUnsupported");
    if (file == juce::File())
        return tr ("gui.noFile");
    if (problem == Problem::None)
        return file.getFileName();
    return file.getFileName() + " - " + tr (problem == Problem::Missing ? "gui.fileMissing" : "gui.fileInvalid");
}

void FilePicker::setExtensions (const juce::StringArray& list)
{
    extensions = list;
    juce::StringArray patterns;
    for (const auto& e : extensions)
        patterns.add ("*." + e);
    wildcard = patterns.joinIntoString (";");
    setTooltip (file.getFullPathName());
}

void FilePicker::setClearable (bool shouldBeClearable)
{
    clearable = shouldBeClearable;
    repaint();
}

void FilePicker::setProblem (Problem newProblem)
{
    if (problem == newProblem)
        return;
    problem = newProblem;
    repaint();
}

bool FilePicker::accepts (const juce::File& f) const
{
    if (extensions.isEmpty())
        return isAudioFile (f);
    return extensions.contains (f.getFileExtension().trimCharactersAtStart ("."), true);
}

void FilePicker::offerFile (const juce::File& f)
{
    if (f == juce::File())
        return;
    if (! extensions.isEmpty() && ! accepts (f))
    {
        showUnsupported = true;
        startTimer (2500);
        repaint();
        return;
    }
    setFile (f, true);
}

void FilePicker::clearFile()
{
    setFile ({});
    if (onFileCleared)
        onFileCleared();
}

juce::Rectangle<int> FilePicker::getClearArea() const
{
    if (! clearable || file == juce::File())
        return {};
    return getLocalBounds().removeFromRight (22);
}

void FilePicker::timerCallback()
{
    stopTimer();
    showUnsupported = false;
    repaint();
}

void FilePicker::setFile (const juce::File& f, bool notify)
{
    file = f;
    problem = Problem::None;
    showUnsupported = false;
    stopTimer();
    if (! extensions.isEmpty())
        setTooltip (file.getFullPathName());
    repaint();
    if (notify && onFileChosen && file != juce::File())
        onFileChosen (file);
}

void FilePicker::browse()
{
    const auto start = file != juce::File() ? file.getParentDirectory()
                                            : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> (tr (extensions.isEmpty() ? "gui.chooseFile" : "gui.chooseAnyFile"),
                                                   start, wildcard);
    juce::Component::SafePointer<FilePicker> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self] (const juce::FileChooser& fc)
                          {
                              if (self == nullptr)
                                  return;
                              self->offerFile (fc.getResult());
                          });
}

void FilePicker::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasClicked() || e.mods.isPopupMenu())
        return;
    if (getClearArea().contains (e.getPosition()))
        clearFile();
    else
        browse();
}

bool FilePicker::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (accepts (juce::File (f)))
            return true;
    return ! extensions.isEmpty() && ! files.isEmpty(); // taken too, to say that the type is wrong
}

void FilePicker::filesDropped (const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
        if (accepts (juce::File (f)))
        {
            offerFile (juce::File (f));
            return;
        }
    if (! extensions.isEmpty() && ! files.isEmpty())
        offerFile (juce::File (files[0]));
}

void FilePicker::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (isMouseOver() ? accent : border);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    auto inner = getLocalBounds().reduced (8, 0);
    if (const auto cross = getClearArea(); ! cross.isEmpty())
    {
        const auto c = cross.toFloat().withSizeKeepingCentre (8.0f, 8.0f);
        g.setColour (textDim);
        g.drawLine (c.getX(), c.getY(), c.getRight(), c.getBottom(), 1.6f);
        g.drawLine (c.getX(), c.getBottom(), c.getRight(), c.getY(), 1.6f);
        inner.removeFromRight (cross.getWidth() - 4);
    }
    g.setColour (accent);
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    const auto browseText = tr ("gui.browse");
    const int browseW = juce::jmin (inner.getWidth() / 2, 12 + (int) g.getCurrentFont().getStringWidthFloat (browseText));
    g.drawText (browseText, inner.removeFromRight (browseW), juce::Justification::centredRight, false);
    g.setColour (showUnsupported || problem != Problem::None ? juce::Colour (0xffe0705c) : file == juce::File() ? textDim : text);
    g.setFont (juce::Font (12.0f));
    g.drawText (getDisplayText(), inner, juce::Justification::centredLeft, true);
}
} // namespace ofx::gui
