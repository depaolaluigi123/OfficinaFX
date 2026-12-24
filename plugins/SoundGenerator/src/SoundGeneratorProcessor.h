#pragma once

#include "SoundGeneratorDsp.h"
#include "SoundGeneratorIds.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>
#include <cstdint>

namespace ofx::soundgenerator
{
/** Test signal generator (see SPEC.md). Starts off, always: a state saved with `on` = 1 is loaded with `on` = 0, and
    presets never touch `on`. When `on` is off the input passes bit-exact. When on, the generator is cross-faded in over
    20 ms and replaces the input (or is added to it with `addInput`). No latency. */
class SoundGeneratorProcessor : public core::OfxProcessor
{
public:
    SoundGeneratorProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Loads the state with `on` forced to 0. */
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Seed of the three noise generators (default is fixed). Takes effect at the next block. */
    void setNoiseSeed (std::uint32_t seed) noexcept { noiseSeed.store (seed); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    struct Params
    {
        bool on = false, loop = false, addInput = false, mono = false;
        int signal = 0, channels = 0;
        double f1 = 1000.0, f2 = 7000.0, level = -20.0;
        double sweepStart = 20.0, sweepEnd = 20000.0, sweepTime = 10.0, rate = 2.0;
    };
    Params readParams() const noexcept;

    void resetSignal (const Params& p) noexcept;
    void resetAllState() noexcept;
    double nextGenerated (double amp) noexcept;
    double nextSweep (double amp) noexcept;
    void reseedNoise() noexcept;
    bool stateIsFinite() const noexcept;

    std::atomic<float>*pOn = nullptr, *pSignal = nullptr, *pFreq = nullptr, *pFreq2 = nullptr, *pLevel = nullptr,
                       *pChannels = nullptr, *pSweepStart = nullptr, *pSweepEnd = nullptr, *pSweepTime = nullptr,
                       *pSweepLoop = nullptr, *pRate = nullptr, *pAddInput = nullptr;

    // configuration
    double fs = 44100.0;
    int rampSamples = 882, fadeSamples = 441;
    WaveTables tables;
    PinkFilter pink;
    BrownFilter brown;
    WaveOsc osc;
    GaussianNoise whiteSrc, pinkSrc, brownSrc;
    std::atomic<std::uint32_t> noiseSeed { 0x0ff1ce5eu };
    std::uint32_t seedUsed = 0u;

    // audio thread state
    LinRamp genG, inG, swG, chL, chR, amp;
    GeoRamp f1r, f2r;
    bool wasOn = false, fading = false, restartRequested = false;
    int curSignal = 0, targetSignal = 0;

    // sweep, impulses, tones
    double phase1 = 0.0, phase2 = 0.0;
    std::int64_t sweepN = 0;
    double sweepPhase = 0.0;
    bool sweepDone = false;
    double impulseAcc = 1.0;
    // parameters of the current block, used by the per-sample generators
    double blockSweepStart = 20.0, blockSweepEnd = 20000.0, blockSweepTime = 10.0, blockRate = 2.0;
    bool blockLoop = false;

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoundGeneratorProcessor)
};
} // namespace ofx::soundgenerator
