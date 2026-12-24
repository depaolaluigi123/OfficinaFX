#pragma once

#include "DriveEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::drive
{
class DriveProcessor : public core::OfxProcessor
{
public:
    DriveProcessor();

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

    std::atomic<float>*bandsP, *shapeP, *harmonicsP, *toneP, *mixP, *outGainP, *autoGainP;
    std::atomic<float>* crossoverP[3];
    std::atomic<float>* driveP[kMaxBands];
    std::atomic<float>* postP[kMaxBands];
    DriveEngine engine;
    core::PresetManager presets;
};
} // namespace ofx::drive
