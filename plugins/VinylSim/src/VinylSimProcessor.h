#pragma once

#include "VinylSimEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::vinylsim
{
class VinylSimProcessor : public core::OfxProcessor
{
public:
    VinylSimProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override { engine.clearAudio(); }
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const;

    std::vector<std::atomic<float>*> raw; // in the order of kIds
    Engine engine;
    core::PresetManager presets;
};
} // namespace ofx::vinylsim
