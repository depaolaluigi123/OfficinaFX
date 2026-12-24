#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/DelayLine.h>
#include <ofx/dsp/StereoCorrelation.h>

#include <atomic>
#include <vector>

namespace ofx::pseudostereo
{
class PseudoStereoProcessor : public core::OfxProcessor
{
public:
    PseudoStereoProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    float getCorrelation() const noexcept { return correlationOut.load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    struct Smooth
    {
        double cur = 0.0, tgt = 0.0, c = 0.01;
        void snap (double v) noexcept { cur = tgt = v; }
        double next() noexcept { cur += c * (tgt - cur); return cur; }
    };

    static constexpr int kMaxFingers = 16;

    std::atomic<float>* p[16] = {};
    core::PresetManager presets;

    double fs = 44100.0, lfoPhase = 0.0;
    Smooth sSpread, sWidth, sRot, sInGain, sLf, sShape, sXFeed, sD;
    std::vector<double> ring;
    int ringMask = 0, ringPos = 0;
    dsp::Crossover split;
    dsp::Biquad lpA, hpA, lowS;
    dsp::DelayLine crossDelay;
    float lastFc = -1.0f, lastDelay = -1.0f;
    dsp::StereoCorrelation correlation;
    std::atomic<float> correlationOut { 0.0f };
};
} // namespace ofx::pseudostereo
