// Officina Feedback - processor.
#pragma once

#include "FeedbackEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <array>
#include <atomic>

namespace ofx::feedback
{
class FeedbackProcessor : public core::OfxProcessor
{
public:
    FeedbackProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    double getTailLengthSeconds() const override { return 2.0; }

    float getNoteHz() const noexcept { return noteHz.load(); }
    float getHowlHz() const noexcept { return howlHz.load(); }
    float getGrowth() const noexcept { return growth.load(); }

    static constexpr int kHistory = 150, kHistoryHz = 30;
    /** For the editor: the growth of the howl `age` steps of 1/30 s ago. */
    float history (int age) const noexcept { return trail[(size_t) ((written.load() - 1 - age + 2 * kHistory) % kHistory)].load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    Engine engine;
    double sampleRate = 44100.0;
    int untilHistory = 0;
    std::array<std::atomic<float>, kHistory> trail {};
    std::atomic<int> written { 0 };
    std::atomic<float> noteHz { 0.0f }, howlHz { 0.0f }, growth { 0.0f };
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FeedbackProcessor)
};
} // namespace ofx::feedback
