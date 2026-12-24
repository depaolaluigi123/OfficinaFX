#pragma once

#include "EnvelopeFXEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::envelopefx
{
class EnvelopeFXProcessor : public core::OfxProcessor
{
public:
    EnvelopeFXProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Envelope state for the editor and the tests. */
    float getEnvValue() const noexcept { return engine.envValue.load (std::memory_order_relaxed); }
    float getEnvProgress() const noexcept { return engine.envProgress.load (std::memory_order_relaxed); }
    int getTriggerCount() const noexcept { return engine.triggerCount.load (std::memory_order_relaxed); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    std::atomic<float>* lengthP = nullptr;
    std::atomic<float>* syncP = nullptr;
    std::atomic<float>* sensP = nullptr;
    std::atomic<float>* volP = nullptr;
    std::atomic<float>* lowP = nullptr;
    std::atomic<float>* lowResP = nullptr;
    std::atomic<float>* highP = nullptr;
    std::atomic<float>* highResP = nullptr;
    std::atomic<float>* glitchP = nullptr;
    std::atomic<float>* delayAmtP = nullptr;
    std::atomic<float>* delayFactorP = nullptr;
    std::atomic<float>* delayFbP = nullptr;
    std::atomic<float>* dLowP = nullptr;
    std::atomic<float>* dLowResP = nullptr;
    std::atomic<float>* dHighP = nullptr;
    std::atomic<float>* dHighResP = nullptr;
    std::atomic<float>* mixP = nullptr;

    Engine engine;
    core::PresetManager presets;
};
} // namespace ofx::envelopefx
