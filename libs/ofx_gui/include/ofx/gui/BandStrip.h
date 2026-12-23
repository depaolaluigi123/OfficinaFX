// OfficinaFX - per-band column for multiband plugins. GPLv3.
#pragma once

#include <ofx/gui/OfxControls.h>

#include <memory>

namespace ofx::gui
{
/** A framed column with a coloured header (band number or name) and Solo / Mute / Bypass toggles bound
    to parameters. The plugin places its own controls (knobs, meters) in getContentArea().
    Leave a parameter id empty to omit that toggle.

        BandStrip strip (state, 2, copper, "solo2", "mute2", "byp2");
        for (auto* c : { &knobA, &knobB }) strip.addAndMakeVisible (*c);   // child coordinates
        knobA.setBounds (strip.getContentArea().removeFromTop (80));       // content area is in the strip's coordinates */
class BandStrip : public juce::Component
{
public:
    /** `bandNumber` is shown in the header when `titleKey` is empty (otherwise tr (titleKey) + number). */
    BandStrip (APVTS& state, int bandNumber, juce::Colour colour, const juce::String& soloParamId,
               const juce::String& muteParamId, const juce::String& bypassParamId,
               const juce::String& titleKey = {});

    /** Area below the header and toggles, in this component's coordinates. */
    juce::Rectangle<int> getContentArea() const;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String titleKey;
    int bandNumber;
    juce::Colour colour;
    std::unique_ptr<OfxToggle> solo, mute, bypass;
};
} // namespace ofx::gui
