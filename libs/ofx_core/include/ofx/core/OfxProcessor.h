// OfficinaFX - base class of every plugin processor in the suite. GPLv3.
#pragma once

#include <ofx/core/MeterSource.h>
#include <ofx/core/ParamHelpers.h>
#include <ofx/core/PresetManager.h>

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
    /** The plugin's presets (factory first, then the user's), shown by the editor's preset bar. */
    virtual PresetManager& getPresets() noexcept = 0;

    // AudioProcessor
    const juce::String getName() const override { return pluginName; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    /** Programs: in LV2 the factory presets are also the plugin's programs, which JUCE lists as LV2
        presets (pset:Preset) in the manifest, so that hosts show them in their preset menu. In every
        other format there is a single unnamed program, as before: the VST3 side does not change. */
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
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

    /** Optional MIDI output, called on the audio thread at the end of every block (also when bypassed) if
        producesMidi() is overridden to return true. `midi` arrives empty and holds what the host gets
        for this block: sample positions 0 .. numSamples - 1. Such a plugin declares MIDI_OUTPUT in
        ofx_add_plugin(). When bypassed, end the notes that are still on and send nothing else. */
    virtual void writeMidi (juce::MidiBuffer& /*midi*/, int /*numSamples*/, bool /*bypassed*/) noexcept {}

    virtual void prepareDsp (double sampleRate, int maxBlockSize) = 0;
    /** Clears the plugin's audio history (delay lines, filter and oversampler states) without allocating.
        Called on the audio thread or while processing is stopped. Default: nothing. */
    virtual void onHostReset() noexcept {}
    /** Called with the full buffer (main channels first, then sidechain channels if enabled). */
    virtual void processDsp (juce::AudioBuffer<float>& buffer) = 0;

    bool isMonoOn() const noexcept { return monoValue->load() > 0.5f; }

    /** Sidechain bus buffer if the host enabled it, otherwise nullptr-equivalent (0 channels). */
    bool isSidechainActive() const;

    /** Like isSidechainActive(), but in LV2 also requires that the sidechain has carried a signal
        since the last prepareToPlay(). In LV2 the sidechain ports always exist and the plugin cannot
        tell whether the host routed anything to them (an unconnected port is silence), so a plugin
        that switches its behaviour on the sidechain (Phase Align, EQ Match) uses this instead. */
    bool isSidechainConnected() const;

    /** Largest latency (samples) the plugin will ever report; the default covers one second at
        the current sample rate. Call before prepareToPlay() finishes (e.g. from prepareDsp()). */
    void reserveBypassLatency (int maxLatencySamples);

    APVTS apvts;
    MeterSource meters;

private:
    static APVTS::ParameterLayout finishLayout (APVTS::ParameterLayout layout);
    void processInternal (juce::AudioBuffer<float>& buffer, bool bypassed);
    void finishMidi (juce::MidiBuffer&, int numSamples, bool bypassed) noexcept;
    void pushDry (const juce::AudioBuffer<float>& buffer, int numSamples) noexcept;
    void readDry (float* dest, int channel, int numSamples, int delay) const noexcept;

    bool programsArePresets() const noexcept { return wrapperType == wrapperType_LV2; }

    juce::String pluginName;
    bool sidechainSignalSeen = false; // LV2: the sidechain carried a signal (audio thread)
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
