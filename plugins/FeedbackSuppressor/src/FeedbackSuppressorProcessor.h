#pragma once

#include "FeedbackSuppressorEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::feedbacksuppressor
{
class FeedbackSuppressorProcessor : public core::OfxProcessor
{
public:
    FeedbackSuppressorProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    // GUI side channel
    struct NotchInfo
    {
        float freq = 0.0f, depthDb = 0.0f;
        int state = 0; // 0 free, 1 active, 2 locked, 3 fixed (Setup mode)
    };
    NotchInfo getNotchInfo (int i) const noexcept
    {
        return { uiFreq[i].load(), uiDepth[i].load(), uiState[i].load() };
    }
    int getNumActiveNotches() const noexcept { return numActive.load(); }
    void requestToggleLock (int i) noexcept { lockMask.fetch_or (1u << i); }
    void requestDelete (int i) noexcept { deleteMask.fetch_or (1u << i); }
    bool takeResetDone() noexcept { return resetDone.exchange (false); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    float val (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    double fs = 44100.0;
    Engine engine;
    float prevReset = 0.0f, lastGainDb = 0.0f;
    std::atomic<float> uiFreq[kMaxSlots], uiDepth[kMaxSlots];
    std::atomic<int> uiState[kMaxSlots];
    std::atomic<int> numActive { 0 };
    std::atomic<unsigned> lockMask { 0 }, deleteMask { 0 };
    std::atomic<bool> resetDone { false };
    core::PresetManager presets;
};
} // namespace ofx::feedbacksuppressor
