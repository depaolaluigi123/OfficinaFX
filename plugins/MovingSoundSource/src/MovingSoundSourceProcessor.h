#pragma once

#include "MovingSoundSourceEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::movingsoundsource
{
class MovingSoundSourceProcessor : public core::OfxProcessor
{
public:
    MovingSoundSourceProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Current source position on the plane and run state (for the editor and the tests). */
    float getDotX() const noexcept { return engine.dotX.load (std::memory_order_relaxed); }
    float getDotY() const noexcept { return engine.dotY.load (std::memory_order_relaxed); }
    bool isRunning() const noexcept { return engine.running.load (std::memory_order_relaxed); }
    int getRunCount() const noexcept { return engine.runCount.load (std::memory_order_relaxed); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    std::atomic<float>* startXP = nullptr;
    std::atomic<float>* startYP = nullptr;
    std::atomic<float>* endXP = nullptr;
    std::atomic<float>* endYP = nullptr;
    std::atomic<float>* bendP = nullptr;
    std::atomic<float>* trackTimeP = nullptr;
    std::atomic<float>* syncP = nullptr;
    std::atomic<float>* centerP = nullptr;
    std::atomic<float>* directionP = nullptr;
    std::atomic<float>* triggerP = nullptr;
    std::atomic<float>* padP = nullptr;
    std::atomic<float>* thresholdP = nullptr;
    std::atomic<float>* scaleP = nullptr;
    std::atomic<float>* gainAmtP = nullptr;
    std::atomic<float>* panAmtP = nullptr;
    std::atomic<float>* pitchAmtP = nullptr;
    std::atomic<float>* airP = nullptr;
    std::atomic<float>* reverbAmtP = nullptr;
    std::atomic<float>* reverbTimeP = nullptr;
    std::atomic<float>* reverbBrightP = nullptr;
    std::atomic<float>* outGainP = nullptr;

    Engine engine;
    core::PresetManager presets;
};
} // namespace ofx::movingsoundsource
