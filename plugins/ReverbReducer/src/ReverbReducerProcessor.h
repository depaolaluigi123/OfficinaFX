#pragma once

#include "ReverbReducerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::reverbreducer
{
class ReverbReducerProcessor : public core::OfxProcessor
{
public:
    ReverbReducerProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    /** Reverberation time (s) currently used by the estimator (the Auto estimate or the parameter). */
    double getRt60InUse() const noexcept { return rtInUse.load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    float val (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    double fs = 44100.0;
    int order = 11;
    Channel channels[2];
    Shape shape;
    std::atomic<double> rtInUse { 0.8 };
    float lastGainDb = 0.0f;
    core::PresetManager presets;
};
} // namespace ofx::reverbreducer
