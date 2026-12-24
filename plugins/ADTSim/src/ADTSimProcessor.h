// Officina ADT Sim - processor.
#pragma once

#include "ADTSimEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::adtsim
{
class ADTSimProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    ADTSimProcessor();
    ~ADTSimProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 0.5; }

    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Latency for the current settings: the Tape ADT mode with the copy in front of the source delays the source. */
    int computeLatency() const noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    struct RawVoice
    {
        std::atomic<float> *on, *gain, *pan, *delay, *detune, *depth, *rate, *feedback, *octave;
    };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;
    Params readParams() const noexcept;

    Engine engine;
    double currentSampleRate = 44100.0;
    RawVoice voices[kNumVoices] {};
    std::atomic<float> *modeP, *directP, *directGainP, *directPanP, *eqLowP, *eqHighP, *alignP, *outGainP, *adtTimeP,
        *varispeedP, *positionP, *lfoOnP, *lfoRateP, *lfoSyncP, *lfoShapeP, *lfoRangeP, *flutterP, *flutterRateP,
        *srcPanP, *srcDriveP, *srcMuteP, *srcPhaseP, *srcLevelP, *cpyPanP, *cpyDriveP, *cpyMuteP, *cpyPhaseP,
        *cpyLevelP, *monoP;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ADTSimProcessor)
};
} // namespace ofx::adtsim