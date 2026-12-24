// Officina Impulse Response Loader - processor: zero-latency convolution of two impulse-response slots (A / B) with a
// background builder thread; impulse responses never load on the audio thread.
#pragma once

#include "ImpulseResponseLoaderEngine.h"
#include "IrTools.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>

#include <array>
#include <atomic>
#include <functional>
#include <memory>

namespace ofx::impulseresponseloader
{
/** Information about a slot for the editor. */
struct SlotInfo
{
    int status = kStatusEmpty;
    juce::String name;          ///< file name (or "memory") of the loaded impulse response
    double seconds = 0.0;       ///< length of the processed kernels
    std::vector<float> envelope; ///< coarse peak envelope, 0..1
};

class ImpulseResponseLoaderProcessor : public core::OfxProcessor
{
public:
    ImpulseResponseLoaderProcessor();
    ~ImpulseResponseLoaderProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 12.0; }

    core::PresetManager& getPresets() noexcept override { return presets; }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- impulse response slots (message thread)
    /** Selects "File" as the source of the slot and loads the file in the background. */
    void setSlotFile (int slot, const juce::File& file);
    juce::File getSlotFile (int slot) const;
    SlotInfo getSlotInfo (int slot) const;

    /** Uses the given audio as the "File" source of the slot (tests, or data decoded by the host). */
    void setImpulseResponseBuffer (int slot, const std::vector<std::vector<float>>& channels, double sampleRate);

    /** Replaces the file decoder (tests). Called on the builder thread. */
    void setFileLoader (std::function<SourceIr (const juce::File&)> loader);
    /** Makes every build take at least this long (tests of the "never blocks" rule). */
    void setBuildDelayMs (int ms) noexcept { buildDelayMs = ms; }

    /** Waits until the builder has finished everything requested so far. False on timeout. */
    bool waitUntilIdle (int timeoutMs = 20000);

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static APVTS::ParameterLayout createLayout();
    static BusesProperties makeBuses();

    /** Everything that decides what the builder produces. */
    struct BuildKey
    {
        int source[2] = {};
        juce::String path[2];
        int injected[2] = {};
        double fs = 0.0;
        int format = 0;
        float start = 0, length = 0, stretch = 0;
        bool reverse = false, normalize = false;
        bool operator== (const BuildKey& o) const noexcept;
    };
    struct EngineSet
    {
        ConvEngine eng[2];
        bool has[2] = { false, false };
    };

    class Builder;
    BuildKey makeKey() const;
    void builderLoop (Builder& thread);
    SourceIr obtainSource (int slot, const BuildKey& key, int& status, juce::String& name);
    void publish (EngineSet* set);
    void clearEngines();

    struct Raw
    {
        std::atomic<float> *sourceA = nullptr, *sourceB = nullptr, *crossfadeAB = nullptr, *irFormat = nullptr,
                           *inGain = nullptr, *preDelay = nullptr, *irStart = nullptr, *irLength = nullptr,
                           *stretch = nullptr, *reverse = nullptr, *normalize = nullptr, *phaseInvL = nullptr,
                           *phaseInvR = nullptr, *lowFreq = nullptr, *lowGain = nullptr, *lowQ = nullptr,
                           *midFreq = nullptr, *midGain = nullptr, *midQ = nullptr, *highFreq = nullptr,
                           *highGain = nullptr, *highQ = nullptr, *delayL = nullptr, *delayR = nullptr,
                           *lowCut = nullptr, *highCut = nullptr, *dryGain = nullptr, *wetGain = nullptr,
                           *mix = nullptr, *outGain = nullptr;
    } raw {};
    std::atomic<float>* monoP = nullptr;
    core::PresetManager presets;

    // ---- shared with the builder (guarded by `lock`)
    mutable juce::CriticalSection lock;
    juce::String filePath[2];
    int injectedSerial[2] = { 0, 0 };
    SourceIr injected[2];
    SlotInfo info[2];
    BuildKey builtKey;
    bool built = false;
    std::function<SourceIr (const juce::File&)> loader;
    std::atomic<int> buildDelayMs { 0 };
    std::atomic<bool> busy { false };
    std::atomic<bool> wakeNow { false };
    std::atomic<double> hostRate { 0.0 };
    std::unique_ptr<Builder> builder;

    // ---- engine hand-over (builder -> audio thread)
    static constexpr int kRetireSlots = 8;
    std::atomic<EngineSet*> pending { nullptr };
    std::array<std::atomic<EngineSet*>, kRetireSlots> retired {};
    EngineSet* current = nullptr;
    EngineSet* fading = nullptr;
    int fadePos = 0, fadeLen = 1;

    // ---- audio-thread state
    struct VarDelay
    {
        void prepare (int maxSamples);
        void clear() noexcept;
        float process (float x, float target) noexcept;
        std::vector<float> buf;
        int mask = 0, w = 0;
        float cur = 0.0f;
    };
    struct EqChannel
    {
        ofx::dsp::Biquad ls, pk, hs, hp, lp;
    };
    void updateFilters (double fs);

    double fs = 44100.0;
    int blockMax = 0;
    VarDelay pre[2], dly[2];
    EqChannel eq[2];
    bool eqOn[3] = {}, hpOn = false, lpOn = false;
    float lastEq[12] = {};
    float lastCut[2] = {};
    bool filtersValid = false;
    std::vector<float> scratch[12];
    float gIn = 1, gDry = 1, gWet = 1, gOut = 1, wA = 1, wB = 0, gMix = 0.3f;
    bool smoothInit = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImpulseResponseLoaderProcessor)
};
} // namespace ofx::impulseresponseloader
