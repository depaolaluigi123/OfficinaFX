#pragma once

#include "ClippingRepairEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::clippingrepair
{
/** Rebuilds the peaks of clipped audio. Fixed latency of one frame plus one hop (reported to the host). */
class ClippingRepairProcessor : public core::OfxProcessor
{
public:
    ClippingRepairProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Pure function on two count arrays (positive and negative samples, 0.1 dB bins from -40 dBFS). */
    static Finding findClipping (const Counts& positive, const Counts& negative) noexcept
    {
        return clippingrepair::findClipping (positive, negative);
    }

    // ---- for the GUI (message thread)
    void copyHistogram (Counts& positive, Counts& negative) const noexcept { engine.histogram().copyTo (positive, negative); }
    /** Share of the samples repaired in the last ~100 ms of signal. */
    float getRepairedPercent() const noexcept { return repairedPercent.load (std::memory_order_relaxed); }
    /** Grows with every published measurement: stops growing when the host stops calling the plugin. */
    unsigned getPublishCount() const noexcept { return publishCount.load (std::memory_order_relaxed); }
    /** For tests: most iterations (plus the frame set-up) one channel did within one slice of 64 samples. */
    int getMaxUnitsPerSlice() const noexcept { return engine.getMaxUnitsPerSlice(); }
    int getIterationsPerFrame() const noexcept { return Engine::iterationsFor ((int) std::lround (p[kQuality]->load()), sampleRateHz); }
    int getHopSize() const noexcept { return engine.getHop(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    enum P { kThreshold, kQuality, kStrength, kOutGain, kMonitor, kNumP };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const;

    std::atomic<float>* p[kNumP] = {};
    Engine engine;
    double sampleRateHz = 44100.0;
    double statFlagged = 0.0, statTotal = 0.0;
    std::atomic<float> repairedPercent { 0.0f };
    std::atomic<unsigned> publishCount { 0 };
    core::PresetManager presets;
};
} // namespace ofx::clippingrepair
