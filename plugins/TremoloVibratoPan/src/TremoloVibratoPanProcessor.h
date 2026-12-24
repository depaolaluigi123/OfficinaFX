// Officina Tremolo Vibrato Pan - processor.
#pragma once

#include "TremoloVibratoPanEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::tremolovibratopan
{
class TremoloVibratoPanProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    TremoloVibratoPanProcessor();
    ~TremoloVibratoPanProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.1; }

    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;
    void parameterChanged (const juce::String& id, float value) override;
    int computeLatency() const noexcept;

    Engine engine;
    double currentSampleRate = 44100.0;
    std::atomic<float> *rateP, *syncP, *waveP, *amOnP, *amDepthP, *amPhaseP, *fmOnP, *fmDepthP, *fmPhaseP, *panOnP,
        *panRangeP, *panCenterP, *xFactorP, *mixP, *gainP, *monoP;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TremoloVibratoPanProcessor)
};
} // namespace ofx::tremolovibratopan
