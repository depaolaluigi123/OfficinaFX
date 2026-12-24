#pragma once

#include "EQMatchCurves.h"
#include "EQMatchEngine.h"
#include "EQMatchIds.h"
#include "EQMatchLoader.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/SmoothedParam.h>

#include <array>
#include <atomic>
#include <memory>

namespace ofx::eqmatch
{
/** Moves the tonal balance of a track towards a reference.

    Two curves (source, reference) are measured while playing, or the reference from an audio file. The
    EQ curve is derived from them by a worker thread, which designs a linear-phase and a minimum-phase
    kernel and hands them to the audio thread (cross-faded swap). Without both curves the plugin is a
    plain delay of the reported latency. */
class EQMatchProcessor : public core::OfxProcessor,
                         private juce::AudioProcessorParameter::Listener,
                         private juce::AsyncUpdater
{
public:
    struct LoadInfo
    {
        int state = ReferenceLoader::kIdle;
        int error = ReferenceLoader::kNoError;
        float progress = 0.0f;
    };

    EQMatchProcessor();
    ~EQMatchProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    void getStateInformation (juce::MemoryBlock& dest) override;
    void setStateInformation (const void* data, int size) override;

    // ---- for the GUI (message thread)
    const CurveSlot& getSlot (int slot) const noexcept { return slots[(size_t) slot]; }
    /** The EQ curve in dB per band (as designed, before the output gain). */
    void getCorrection (Curve& out) const noexcept;
    bool isLearning (int slot) const noexcept;
    void clearCurve (int slot);
    void swapCurves();
    void loadReferenceFile (const juce::File& file);
    LoadInfo getLoadInfo() const noexcept;
    /** Name of the file the reference comes from ("" if it was learned from audio). */
    juce::String getReferenceName() const;

    // ---- for the tests
    /** True when the filters match the current curves and settings and the audio thread has picked them up. */
    bool isDesignSettled() const noexcept;
    int getLatencyFor (int phase) const noexcept { return latencies[(size_t) juce::jlimit (0, 1, phase)].load(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    struct Signature
    {
        unsigned source = 0, reference = 0;
        float amount = 0, smoothing = 0, lowFreq = 0, highFreq = 0, maxGain = 0, levelMatch = 0;
        bool operator== (const Signature& o) const noexcept
        {
            return source == o.source && reference == o.reference && amount == o.amount && smoothing == o.smoothing
                   && lowFreq == o.lowFreq && highFreq == o.highFreq && maxGain == o.maxGain && levelMatch == o.levelMatch;
        }
        std::uint64_t hash() const noexcept;
    };

    class Worker : public juce::Thread
    {
    public:
        explicit Worker (EQMatchProcessor& o) : juce::Thread ("EQMatch design"), owner (o) {}
        void run() override
        {
            while (! threadShouldExit())
            {
                owner.service();
                wait (12);
            }
        }

    private:
        EQMatchProcessor& owner;
    };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    // parameter listener / async
    void parameterValueChanged (int index, float newValue) override;
    void parameterGestureChanged (int, bool) override {}
    void handleAsyncUpdate() override;
    /** phase < 0: the current value of the parameter. */
    void applyLatency (int phase = -1);
    void turnOff (const char* id);

    // worker thread
    Signature currentSignature() const noexcept;
    MatchSettings currentSettings() const noexcept;
    void service();

    // audio thread
    void learnBlock (int slot, bool want, const float* a, const float* b, int n, bool mono) noexcept;
    void publish (int slot) noexcept;

    void setReference (const Curve& curve, float seconds, const juce::String& name);

    std::atomic<float> *learnSrcPtr, *learnRefPtr, *amountPtr, *smoothPtr, *lowPtr, *highPtr, *maxGainPtr, *phasePtr,
        *levelPtr, *outGainPtr;
    int learnSrcIndex = 0, learnRefIndex = 0, phaseIndex = 0;

    std::array<CurveSlot, (size_t) kNumSlots> slots;
    std::array<std::atomic<float>, (size_t) kBands> correction;
    std::atomic<int> latencies[2] = { 0, 0 };

    // audio thread
    double fs = 44100.0;
    MatchEngine engine;
    std::array<Learner, (size_t) kNumSlots> learners;
    std::array<bool, (size_t) kNumSlots> learnActive {};
    std::array<unsigned, (size_t) kNumSlots> ownVersion {};
    std::array<int, (size_t) kNumSlots> sincePublish {}, publishedFrames {};
    std::array<bool, (size_t) kNumSlots> publishPending {};
    dsp::SmoothedParam outGain;

    // worker thread
    Worker worker { *this };
    Signature designed;
    bool haveDesigned = false, linearFlat = true, minimumFlat = true;
    unsigned correctionVersion = 0, linearVersion = 0, minimumVersion = 0;
    Curve corr {};
    std::atomic<std::uint64_t> settledHash { 0 };

    // message thread / loader
    mutable juce::CriticalSection nameLock;
    juce::String referenceName;
    unsigned referenceNameVersion = 0;
    ReferenceLoader loader { [this] (const Curve& c, float s, const juce::String& n) { setReference (c, s, n); } };

    std::atomic<bool> needLatency { false }, needSourceOff { false }, needReferenceOff { false };

    core::PresetManager presets;
};
} // namespace ofx::eqmatch
