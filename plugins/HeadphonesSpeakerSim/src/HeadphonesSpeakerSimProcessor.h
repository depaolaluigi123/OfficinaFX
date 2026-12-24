#pragma once

#include "HeadphonesSpeakerSimDsp.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::headphonesspeakersim
{
/** Listening aid: renders a stereo signal on headphones as if it came from two loudspeakers in front of the
    listener (head shadow, interaural delay, a few early reflections of a small room). Latency 0. */
class HeadphonesSpeakerSimProcessor : public core::OfxProcessor
{
public:
    HeadphonesSpeakerSimProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    Params readParams() const noexcept;

    std::atomic<float>* pAngle = nullptr;
    std::atomic<float>* pDistance = nullptr;
    std::atomic<float>* pRoom = nullptr;
    std::atomic<float>* pHead = nullptr;
    std::atomic<float>* pBass = nullptr;
    std::atomic<float>* pAmount = nullptr;
    std::atomic<float>* pCheck = nullptr;
    std::atomic<float>* pOut = nullptr;

    HeadphonesSpeakerSimEngine engine;
    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeadphonesSpeakerSimProcessor)
};
} // namespace ofx::headphonesspeakersim
