// Officina Reverb - processor.
#pragma once

#include "ReverbEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <array>

/** Every automatable parameter except mono / bypass (names = parameter ids). */
#define OFX_RVB_PARAMS(X) X(algorithm) X(plateType) X(damper) X(preDelay) X(preDelaySync) X(size) X(decay) \
    X(buildup) X(diffusion) X(density) X(earlyLevel) X(tailLevel) X(erModel) X(distance) X(roomSize) \
    X(roomVariation) X(erAbsorb) X(erLowCut) X(lowRatio) X(lowFreq) X(highRatio) X(highFreq) X(modRate) \
    X(modDepth) X(width) X(decorrelation) X(inLowCut) X(inHighCut) X(eqLsFreq) X(eqLsGain) X(eqLbFreq) \
    X(eqLbGain) X(eqLbQ) X(eqHbFreq) X(eqHbGain) X(eqHbQ) X(eqHsFreq) X(eqHsGain) X(dynMode) X(dynThr) \
    X(dynRange) X(dynRecovery) X(freeze) X(drive) X(analog) X(wetDry) X(dry) X(wet) X(wetOnly)

namespace ofx::reverb
{
class ReverbProcessor : public core::OfxProcessor
{
public:
    ReverbProcessor();
    ~ReverbProcessor() override = default;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 31.0; }

    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Parameters as the engine sees them (also used by the editor's displays). */
    Params readParams (double bpm) const noexcept;
    static BusesProperties makeBuses();

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static APVTS::ParameterLayout createLayout();

    ReverbEngine engine;
    struct Raw
    {
#define X(n) std::atomic<float>* n = nullptr;
        OFX_RVB_PARAMS (X)
#undef X
    } raw {};
    std::atomic<float>* monoP = nullptr;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbProcessor)
};
} // namespace ofx::reverb
