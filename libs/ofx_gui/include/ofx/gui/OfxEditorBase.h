// OfficinaFX - resizable editor base: lays out a fixed-size "content" and scales it. GPLv3.
#pragma once

#include <ofx/gui/OfxLookAndFeel.h>

#include <juce_audio_processors/juce_audio_processors.h>

namespace ofx::gui
{
/** Derived editors add their children to `content` using base-size coordinates; the whole
    content is scaled to the window (75% - 200% of the base size, fixed aspect ratio). */
class OfxEditorBase : public juce::AudioProcessorEditor
{
public:
    OfxEditorBase (juce::AudioProcessor& processor, int baseWidth, int baseHeight);
    ~OfxEditorBase() override;

    void resized() override;

    int getBaseWidth() const noexcept { return baseW; }
    int getBaseHeight() const noexcept { return baseH; }

protected:
    class Content : public juce::Component
    {
    public:
        void paint (juce::Graphics& g) override { g.fillAll (theme::background); }
    };

    /** Call at the end of the derived constructor. */
    void finishSetup();

    Content content;

private:
    OfxLookAndFeel lookAndFeel;
    int baseW, baseH;
};
} // namespace ofx::gui
