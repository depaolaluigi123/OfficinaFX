#pragma once

#include "RIAAPhonoEQEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::riaaphonoeq
{
class RiaaProcessor : public core::OfxProcessor
{
public:
    RiaaProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }
    /** Response of the current curve (dB) at a frequency; used by the editor graph. GUI thread only. */
    double getCurveDb (int mode, int curve, double hz) const noexcept { return curveEngine.responseDb (mode, curve, hz); }
    double getSampleRate() const noexcept { return sampleRate; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override { engine.reset(); }
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    std::atomic<float>* modeP = nullptr;
    std::atomic<float>* curveP = nullptr;
    std::atomic<float>* gainP = nullptr;
    RiaaEngine engine;
    RiaaEngine curveEngine; // read by the GUI only (coefficients never change after prepare)
    double sampleRate = 44100.0;
    core::PresetManager presets;
};
} // namespace ofx::riaaphonoeq
