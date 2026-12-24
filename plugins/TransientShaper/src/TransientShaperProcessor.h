// Officina Transient Shaper - processor.
#pragma once

#include "TransientShaperEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::transientshaper
{
class TransientShaperProcessor : public core::OfxProcessor
{
public:
    TransientShaperProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    struct Raw
    {
        std::atomic<float> *mode, *attack, *attackSens, *attackDuration, *attackShape, *sustain, *sustainSens,
            *sustainDuration, *sustainShape, *guard, *mix, *outGain, *listen, *mono;
        std::atomic<float>* xover[3];
        std::atomic<float>* bandOn[4];
        std::atomic<float>* bandAttack[4];
        std::atomic<float>* bandSustain[4];
    };

    Engine engine;
    Raw raw {};
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransientShaperProcessor)
};
} // namespace ofx::transientshaper
