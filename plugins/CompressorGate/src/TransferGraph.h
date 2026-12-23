// Officina Compressor Gate - transfer curve display (input dB -> output dB).
#pragma once

#include <ofx/gui/OfxControls.h>

namespace ofx::compressorgate
{
class TransferGraph : public juce::Component, private gui::LanguageAware
{
public:
    explicit TransferGraph (juce::AudioProcessorValueTreeState& state);

    void setDetectorDb (float db);
    void paint (juce::Graphics&) override;

    /** Static output level for an input level, from the current parameter values. */
    double outputDb (double inputDb) const;

private:
    void languageChanged() override { repaint(); }
    float value (const char* id) const;

    juce::AudioProcessorValueTreeState& apvts;
    float detectorDb = -100.0f;
};
} // namespace ofx::compressorgate
