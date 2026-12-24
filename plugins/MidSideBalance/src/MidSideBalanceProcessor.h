#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/StereoCorrelation.h>

#include <atomic>

namespace ofx::midsidebalance
{
class MidSideBalanceProcessor : public core::OfxProcessor
{
public:
    MidSideBalanceProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    float getCorrelation() const noexcept { return correlationOut.load(); }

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

    std::atomic<float>* p[8] = {};
    core::PresetManager presets;

    double fs = 44100.0;
    Smooth sC, sS, sLow, sHigh, sPunch, sMaster, sBand;
    dsp::Crossover xm, xs;
    float lastLo = -1.0f, lastHi = -1.0f;
    double detSq = 0.0, fast = 0.0, slow = 0.0, trans = 0.0;
    double detC = 0.0, fastA = 0.0, fastR = 0.0, slowA = 0.0, slowR = 0.0, transC = 0.0;
    dsp::StereoCorrelation correlation;
    std::atomic<float> correlationOut { 0.0f };
};
} // namespace ofx::midsidebalance
