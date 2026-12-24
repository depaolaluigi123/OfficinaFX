#pragma once

#include "PlosiveReducerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::plosivereducer
{
/** Reduces the low thumps of "p" and "b" sounds. A linear-phase low band is split off the input delayed by a fixed
    30 ms; a detector that looks at the undelayed input lowers only that band while a thump lasts.
    Result = delayed input - (1 - g) * low band; Removed = (1 - g) * low band. */
class PlosiveReducerProcessor : public core::OfxProcessor
{
public:
    PlosiveReducerProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    EngineParams readParams() const noexcept;

    std::atomic<float>* pSensitivity = nullptr;
    std::atomic<float>* pReduction = nullptr;
    std::atomic<float>* pFrequency = nullptr;
    std::atomic<float>* pRecovery = nullptr;
    std::atomic<float>* pMonitor = nullptr;
    std::atomic<float>* pOutGain = nullptr;

    Engine engine;
    juce::SmoothedValue<double> sOut, sMonitor;

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlosiveReducerProcessor)
};
} // namespace ofx::plosivereducer
