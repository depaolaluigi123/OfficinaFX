// Officina Smooth Compressor - processor.
#pragma once

#include "SmoothCompressorEngine.h"
#include "SmoothCompressorIds.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <array>

namespace ofx::smoothcompressor
{
/** Meter slots (dB): the peaks are levels, the gain reduction slots positive dB of reduction. */
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR,
    kMeterGr,
    kMeterGr2,
    kMeterGr3
};

class SmoothCompressorProcessor : public core::OfxProcessor
{
public:
    SmoothCompressorProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }
    static APVTS::ParameterLayout createLayout();

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();

    Engine engine;
    std::array<std::atomic<float>*, (size_t) kNumParams> raw {};
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SmoothCompressorProcessor)
};
} // namespace ofx::smoothcompressor
