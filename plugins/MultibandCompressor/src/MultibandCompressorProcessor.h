// Officina Multiband Compressor - processor.
#pragma once

#include "MultibandCompressorEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::multibandcompressor
{
class MultibandCompressorProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    MultibandCompressorProcessor();
    ~MultibandCompressorProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Latency reported to the host for the current crossover mode and look-ahead. */
    int computeLatency() const noexcept;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;
    Params readParams() const noexcept;
    std::atomic<float>* get (const char* id) const { return apvts.getRawParameterValue (id); }

    Engine engine;
    double currentSampleRate = 44100.0;
    std::atomic<float> *pBands, *pXoverMode, *pXover[5], *pKnee, *pReleaseMode, *pCharacter, *pScSource, *pLookahead,
        *pOutGain, *pMix, *pMono;
    struct BandRaw
    {
        std::atomic<float> *thr, *range, *ratio, *attack, *release, *gain, *solo, *bypass, *mute, *sc;
    } bandRaw[kMaxBands];
    struct DynRaw
    {
        std::atomic<float> *on, *freq, *q, *thr, *range, *attack, *release, *gain, *solo;
    } dynRaw[kNumDyn];
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandCompressorProcessor)
};
} // namespace ofx::multibandcompressor
