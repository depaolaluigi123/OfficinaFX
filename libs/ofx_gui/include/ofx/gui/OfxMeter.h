// OfficinaFX - vertical continuous meter (level or gain reduction). GPLv3.
#pragma once

#include <ofx/gui/LanguageAware.h>
#include <ofx/gui/Theme.h>

#include <vector>

namespace ofx::gui
{
class OfxMeter : public juce::Component, private LanguageAware
{
public:
    enum class Kind
    {
        Level,     ///< fills from the bottom, value in dBFS
        Reduction  ///< fills from the top downwards, value = reduction in dB (positive)
    };

    OfxMeter (Kind kind, int numChannels, const juce::String& captionKey, juce::Colour reductionColour = theme::copper);

    /** Feed at the GUI rate. Rises instantly, falls at a fixed rate per call. */
    void setValue (int channel, float db);
    void paint (juce::Graphics&) override;

private:
    struct Channel
    {
        float value = -100.0f;
        float peak = -100.0f;
        int holdCounter = 0;
    };

    void languageChanged() override { repaint(); }
    float toFraction (float db) const;

    Kind kind;
    juce::String captionKey;
    juce::Colour reductionColour;
    std::vector<Channel> channels;
    float rangeDb = 60.0f;
};
} // namespace ofx::gui

