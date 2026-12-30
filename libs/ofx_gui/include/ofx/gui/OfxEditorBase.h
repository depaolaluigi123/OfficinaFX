// OfficinaFX - resizable editor base: lays out a fixed-size "content" and scales it. GPLv3.
#pragma once

#include <ofx/gui/OfxLookAndFeel.h>

#include <juce_audio_processors/juce_audio_processors.h>

namespace ofx::gui
{
/** Derived editors add their children to `content` using base-size coordinates; the whole
    content is scaled to the window (75% - 200% of the base size, fixed aspect ratio).

    Flexible width, for an editor that can show more when it is wider (`maxBaseWidth` above the base
    width): no fixed aspect ratio; the scale is what fits both sides, the content gets the width left over
    (from the base width to `maxBaseWidth`, told by layoutWidthChanged) and is centred in what remains. */
class OfxEditorBase : public juce::AudioProcessorEditor
{
public:
    OfxEditorBase (juce::AudioProcessor& processor, int baseWidth, int baseHeight, int maxBaseWidth = 0);
    ~OfxEditorBase() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    int getBaseWidth() const noexcept { return baseW; }
    int getBaseHeight() const noexcept { return baseH; }

protected:
    class Content : public juce::Component
    {
    public:
        void paint (juce::Graphics& g) override { g.fillAll (theme::background); }
    };

    /** Flexible width only: the content is now `width` base units wide; lay it out. */
    virtual void layoutWidthChanged (int /*width*/) {}

    /** Call at the end of the derived constructor. */
    void finishSetup();

    Content content;

private:
    OfxLookAndFeel lookAndFeel;
    int baseW, baseH, maxW;
};
} // namespace ofx::gui
