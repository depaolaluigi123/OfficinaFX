#pragma once

#include "BroadbandNoiseReducerEngine.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::broadbandnoisereducer
{
class BroadbandNoiseReducerProcessor : public core::OfxProcessor, private juce::AudioProcessorValueTreeState::Listener, private juce::Timer
{
public:
    BroadbandNoiseReducerProcessor();
    ~BroadbandNoiseReducerProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    void getStateInformation (juce::MemoryBlock& dest) override;
    void setStateInformation (const void* data, int size) override;

    // GUI side channel (message thread polls these; the GUI writes the parameters back)
    bool takeLearnDone() noexcept { return learnDone.exchange (false); }
    bool takeSuggestion (float* out6) noexcept
    {
        if (! suggestReady.exchange (false))
            return false;
        for (int i = 0; i < 6; ++i)
            out6[i] = suggested[i].load();
        return true;
    }
    bool isLearning() const noexcept { return learningFlag.load(); }
    bool hasProfile() const noexcept { return profileValid.load(); }
    const AnalyzerData& getAnalyzer() const noexcept { return analyzer; }
    Settings readSettings() const; // from the parameters; safe on any thread

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void parameterChanged (const juce::String& id, float value) override;
    void timerCallback() override; // message thread: applies a latency change requested off-thread
    float val (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void finishLearning (int sizeIdx);
    void rebuildCells();

    double fs = 44100.0;
    Channel channels[2];
    Shape shape;
    Profile profile;
    Profile staged;
    std::atomic<int> pendingLatency { -1 };
    std::atomic<bool> stagedPending { false };
    std::atomic<bool> profileValid { false };
    std::atomic<bool> learnDone { false }, suggestReady { false }, learningFlag { false };
    std::atomic<float> suggested[6];
    std::vector<int> cells[kNumSizes];
    GridTable grids[kNumSizes];
    AnalyzerData analyzer;
    int curSize = 2, learnTarget = 0;
    bool learning = false;
    float prevLearn = 0.0f, prevSuggest = 0.0f;
    Settings lastSettings;
    core::PresetManager presets;
};
} // namespace ofx::broadbandnoisereducer
