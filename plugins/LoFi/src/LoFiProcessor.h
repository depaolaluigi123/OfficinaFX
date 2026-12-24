#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>

#include <array>
#include <cstdint>

namespace ofx::lofi
{
class LoFiProcessor : public core::OfxProcessor
{
public:
    LoFiProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    struct Channel
    {
        std::array<ofx::dsp::Biquad, 2> pre, alias, post; // 4th-order low-passes (two 2nd-order sections)
        double acc = 1.0, held = 0.0;
    };

    std::atomic<float>*bits, *rate, *alias, *jit, *sat, *lpPre, *lpPost, *link, *power, *mix, *inG, *outG;
    double fs = 44100.0;
    std::array<Channel, 2> ch;
    uint32_t rng = 1;
    core::PresetManager presets;
};
} // namespace ofx::lofi
