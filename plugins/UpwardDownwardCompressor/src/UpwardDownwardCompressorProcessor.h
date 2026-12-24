#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::upwarddownwardcompressor
{
/** Gate guard -> slow leveling AGC -> upward compressor -> downward compressor -> peak limiter. */
class UpwardDownwardCompressorProcessor : public core::OfxProcessor
{
public:
    UpwardDownwardCompressorProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    std::atomic<float>* p[10] {};
    double fs = 44100.0;
    double pwFast = 0.0, pwSlow = 0.0;       // mean-square detectors
    double gLev = 0.0, gUp = 0.0, gDn = 0.0; // dB
    double limGain = 1.0;
    core::PresetManager presets;
};
} // namespace ofx::upwarddownwardcompressor
