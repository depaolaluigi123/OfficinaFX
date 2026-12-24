#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>

namespace ofx::autolevel
{
/** Automatic level control: measures the RMS level, moves its own fader towards the target inside the
    allowed range, and holds the fader while the level is below the sensitivity threshold. An optional
    sidechain (music bus) raises the target when the music is louder than the target. */
class AutoLevelProcessor : public core::OfxProcessor, private juce::Timer
{
public:
    AutoLevelProcessor();
    ~AutoLevelProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Current fader value in dB (for the editor). */
    float getControlGainDb() const noexcept { return currentGain.load(); }

    /** Message thread: pushes the fader value published by the audio thread to the host parameter, inside
        a change gesture. Called by the internal timer; public so tests can run it without a message loop. */
    void flushHostWrites();

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    void timerCallback() override { flushHostWrites(); }
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    double pwA = 0.0, pwB = 0.0, pwMusic = 0.0, pwIdle = 0.0, gDb = 0.0;
    std::atomic<float>* p[9] {};
    juce::RangedAudioParameter* controlParam = nullptr;
    std::atomic<float> currentGain { 0.0f };
    std::atomic<float> pendingWrite { 0.0f };    // audio thread -> message thread
    std::atomic<bool> pendingDirty { false };
    bool gestureOpen = false;                    // message thread only
    int idleTicks = 0;
    double fs = 44100.0;
    dsp::Biquad lowpass;
    core::PresetManager presets;
};
} // namespace ofx::autolevel
