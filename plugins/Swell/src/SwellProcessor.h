// Officina Swell - processor.
#pragma once

#include "SwellEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <array>
#include <atomic>

namespace ofx::swell
{
class SwellProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    static constexpr int kHistory = 512, kHistoryHz = 100;

    SwellProcessor();
    ~SwellProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    double getTailLengthSeconds() const override { return 0.05; }

    /** For the editor: input level (linear) and gain, `age` steps of 10 ms ago. */
    std::pair<float, float> history (int age) const noexcept
    {
        const auto i = (size_t) ((writeIndex.load() - 1 - age + 4 * kHistory) % kHistory);
        return { levels[i].load(), gains[i].load() };
    }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override;
    int lookAheadSamples() const noexcept;

    Engine engine;
    double sampleRate = 44100.0;
    int untilHistory = 0;
    float peakInStep = 0.0f;
    std::array<std::atomic<float>, kHistory> levels {}, gains {};
    std::atomic<int> writeIndex { 0 };
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SwellProcessor)
};
} // namespace ofx::swell
