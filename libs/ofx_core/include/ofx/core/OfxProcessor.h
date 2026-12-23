// OfficinaFX - base class of every plugin processor in the suite. GPLv3.
#pragma once

#include <ofx/core/MeterSource.h>
#include <ofx/core/ParamHelpers.h>

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

namespace ofx::core
{
/** Handles buses (stereo main + optional stereo sidechain), the value tree state with the
    suite-wide `mono` and `bypass` parameters, state (de)serialisation and the common
    real-time safety scaffolding. A plugin implements prepareDsp()/processDsp().

    Bypass: the `bypass` parameter IS the host bypass parameter (getBypassParameter()), so the
    DAW shows a single bypass control. While bypassed the dry input is delayed by the latency
    the plugin reports (getLatencySamples()), so engaging bypass never shifts the timing, and
    switching is cross-faded (about 5 ms) to avoid clicks. Plugins that report more than one
    second of latency must call reserveBypassLatency() with their maximum. */
class OfxProcessor : public juce::AudioProcessor
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    static constexpr int kStateVersion = 1;

    /** `layout` holds the plugin's own parameters; mono and bypass are appended here. */
    OfxProcessor (const BusesProperties& buses, const juce::String& pluginName, APVTS::ParameterLayout layout);
    ~OfxProcessor() override = default;

    APVTS& getState() noexcept { return apvts; }
    MeterSource& getMeters() noexcept { return meters; }

    // AudioProcessor
    const juce::String getName() const override { return pluginName; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) final;
    void releaseResources() override {}
    /** Called by the host when processing stops (VST3 setProcessing(false)), e.g. on transport stop:
        clears the bypass delay line and calls onHostReset(), so the next start does not replay old audio. */
    void reset() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) final;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) final;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

protected:
    /** Optional MIDI hook, called on the audio thread at the start of every block (also when bypassed),
        before processDsp(). Default: ignores MIDI. A plugin that uses it also overrides acceptsMidi()
        and declares MIDI_INPUT in ofx_add_plugin(). */
    virtual void processMidi (const juce::MidiBuffer&) noexcept {}

    virtual void prepareDsp (double sampleRate, int maxBlockSize) = 0;
    /** Clears the plugin's audio history (delay lines, filter and oversampler states) without allocating.
        Called on the audio thread or while processing is stopped. Default: nothing. */
    virtual void onHostReset() noexcept {}
    /** Called with the full buffer (main channels first, then sidechain channels if enabled). */
    virtual void processDsp (juce::AudioBuffer<float>& buffer) = 0;

    bool isMonoOn() const noexcept { return monoValue->load() > 0.5f; }

    /** Sidechain bus buffer if the host enabled it, otherwise nullptr-equivalent (0 channels). */
    bool isSidechainActive() const;

    /** Largest latency (samples) the plugin will ever report; the default covers one second at
        the current sample rate. Call before prepareToPlay() finishes (e.g. from prepareDsp()). */
    void reserveBypassLatency (int maxLatencySamples);

    APVTS apvts;
    MeterSource meters;

private:
    static APVTS::ParameterLayout finishLayout (APVTS::ParameterLayout layout);
    void processInternal (juce::AudioBuffer<float>& buffer, bool bypassed);
    void pushDry (const juce::AudioBuffer<float>& buffer, int numSamples) noexcept;
    void readDry (float* dest, int channel, int numSamples, int delay) const noexcept;

    juce::String pluginName;
    std::atomic<float>* monoValue = nullptr;
    std::atomic<float>* bypassValue = nullptr;
    juce::AudioProcessorParameter* bypassParam = nullptr;

    // bypass path (pre-allocated in prepareToPlay)
    std::vector<float> dryRing[2];
    int dryMask = 0, dryWrite = 0, reservedLatency = 0, maxBlock = 0;
    juce::AudioBuffer<float> dryScratch;
    float bypassMix = 0.0f; // 0 = processed, 1 = bypassed
    float fadeStep = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OfxProcessor)
};
} // namespace ofx::core
