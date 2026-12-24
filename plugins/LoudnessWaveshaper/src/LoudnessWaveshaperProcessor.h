#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/AlignedOversampler.h>

namespace ofx::loudnesswaveshaper
{
/** Static polynomial waveshaper at 4x oversampling. Only the shaper's difference from the input is
    oversampled and filtered, the linear part goes through a plain delay: effect 0 is an exact null. */
class LoudnessWaveshaperProcessor : public core::OfxProcessor
{
public:
    LoudnessWaveshaperProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;
    void onHostReset() noexcept override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, float* inPeak, float* outPeak);

    std::atomic<float>* p[7] {};
    dsp::AlignedOversampler os;
    dsp::Crossover xo[2];
    std::vector<float> ring[2]; // dry delay line: holds a whole block plus the latency
    int ringPos = 0, ringMask = 0, latency = 0, maxChunk = 1;
    juce::SmoothedValue<float> sIn, sOut;
    juce::SmoothedValue<double> sEffect;
    core::PresetManager presets;
};
} // namespace ofx::loudnesswaveshaper
