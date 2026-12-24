#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

namespace ofx::stereoRouter
{
/** 2 x 2 channel matrix: outL = L * LL + R * RL, outR = L * LR + R * RR, then the output gain.
    Levels and gain are smoothed over 20 ms. No latency. */
class StereoRouterProcessor : public core::OfxProcessor
{
public:
    StereoRouterProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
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

    static constexpr int kNumParams = 7;
    std::atomic<float>* p[kNumParams] = {};
    Smooth sLL, sLR, sRL, sRR, sGain, sPolL, sPolR;
    core::PresetManager presets;
};
} // namespace ofx::stereoRouter
