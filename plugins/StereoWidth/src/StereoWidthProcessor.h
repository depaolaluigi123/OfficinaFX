#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/StereoCorrelation.h>

#include <array>
#include <atomic>
#include <vector>

namespace ofx::stereowidth
{
class StereoWidthProcessor : public core::OfxProcessor
{
public:
    StereoWidthProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** GUI thread: copies up to maxN queued output samples (for the goniometer); returns the count. */
    int popScope (float* l, float* r, int maxN) noexcept;
    float getCorrelation() const noexcept { return correlationOut.load(); }
    /** Side/mid amplitude ratio of the output in percent. */
    float getMeasuredWidth() const noexcept { return widthOut.load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    double midTarget() const noexcept;  // mid gain, 0 when muted
    double sideTarget() const noexcept; // side gain, 0 when muted

    struct Smooth
    {
        double cur = 0.0, tgt = 0.0, c = 0.01;
        void snap (double v) noexcept { cur = tgt = v; }
        double next() noexcept { cur += c * (tgt - cur); return cur; }
    };

    struct TapLine
    {
        std::vector<double> buf;
        int mask = 0, pos = 0;
        void prepare (int n)
        {
            int s = 1;
            while (s < n) s <<= 1;
            buf.assign ((size_t) s, 0.0);
            mask = s - 1;
            pos = 0;
        }
        void push (double x) noexcept { pos = (pos + 1) & mask; buf[(size_t) pos] = x; }
        double read (int d) const noexcept { return buf[(size_t) ((pos - d) & mask)]; }
    };

    static constexpr int kTaps = 16, kBands = 3, kHp = 4, kScope = 8192;

    void updateFilters (bool force);

    std::atomic<float>* p[22] = {};
    core::PresetManager presets;

    double fs = 44100.0;
    Smooth sGain, sWidth, sRot, sAsym, sMid, sSide, sShuf, sTrim, sMix, sLow, sMidB, sHigh;
    dsp::Biquad shufS, shufM, monoHp[kHp];
    dsp::Crossover xover;
    TapLine lines[kBands];
    int delays[kBands][kTaps] = {};
    float lastShufFreq = -1.0f, lastMonoFreq = -1.0f;
    bool wasLowWidth = false;

    dsp::StereoCorrelation correlation;
    double eM = 0.0, eS = 0.0, eCoeff = 0.999;
    std::atomic<float> correlationOut { 0.0f }, widthOut { 0.0f };
    std::array<float, kScope> scopeL {}, scopeR {};
    std::atomic<int> scopeWrite { 0 };
    int scopeRead = 0;
};
} // namespace ofx::stereowidth
