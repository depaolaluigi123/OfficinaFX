#pragma once

#include "GraphicEQDsp.h"
#include "GraphicEQIds.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>

#include <atomic>

namespace ofx::graphiceq
{
enum MeterSlot
{
    kMeterInL = 0,
    kMeterInR,
    kMeterOutL,
    kMeterOutR
};

class GraphicEQProcessor : public core::OfxProcessor,
                           private juce::AudioProcessorValueTreeState::Listener,
                           private juce::AsyncUpdater
{
public:
    GraphicEQProcessor();
    ~GraphicEQProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    /** Current host parameters (any thread). */
    void readSettings (Settings& s) const noexcept;
    double getCurrentSampleRate() const noexcept { return sampleRateValue.load(); }

    /** Sets every band of both sets to 0 dB (what the Flatten button does). Message thread. */
    void flattenBands();
    /** Changes the number of bands as the user expects from the GUI: the frequencies go back to the
        defaults of the new count and the sliders are placed on the curve drawn by the old ones.
        (The host can also automate `bands`: then only the layout changes.) Message thread. */
    void changeBandCount (int countIndex);
    /** Sets every frequency back to its default. Message thread. */
    void resetFrequencies();

    /** Runs a flatten requested through the parameter and still waiting for the message loop. */
    void finishPendingFlatten() { handleUpdateNowIfNeeded(); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static constexpr int kChunk = 32;

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    void parameterChanged (const juce::String& parameterId, float newValue) override;
    void handleAsyncUpdate() override;

    void resetState() noexcept;
    void updateLayout (const Settings& s, bool snap) noexcept;
    void updateSet (int set, const Settings& s) noexcept;
    void updateFilters (const Settings& s) noexcept;

    struct Section
    {
        double z1 = 0.0, z2 = 0.0;
    };

    std::atomic<float>* bandPtr[kNumSets][kMaxBands] = {};
    juce::RangedAudioParameter* bandParam[kNumSets][kMaxBands] = {};
    std::atomic<float>* freqPtr[kMaxBands] = {};
    std::atomic<float> *bandsPtr = nullptr, *linkPtr = nullptr, *rangePtr = nullptr, *qModePtr = nullptr, *qPtr = nullptr,
                       *scalePtr = nullptr, *outPtr = nullptr, *hpfPtr = nullptr, *lpfPtr = nullptr;
    juce::RangedAudioParameter* flattenParam = nullptr;
    std::atomic<double> sampleRateValue { 44100.0 };
    bool flattening = false;

    // audio-thread state
    double fs = 44100.0;
    Coeffs coef[kNumSets][kMaxBands];
    double curDb[kNumSets][kMaxBands] = {};
    double lastDb[kNumSets][kMaxBands] = {};
    double lastHz[kNumSets][kMaxBands] = {};
    double curHz[kMaxBands] = {}; ///< smoothed frequency of each band
    double curQ = kQDefault;      ///< smoothed `q`, already scaled for the number of bands
    double lastQ[kNumSets][kMaxBands] = {};
    bool active[kNumSets][kMaxBands] = {};
    Section st[2][kMaxBands];
    Section hpSt[2], lpSt[2];
    Coeffs hpC, lpC;
    double hpCur = 0.0, lpCur = 0.0, hpDesigned = -1.0, lpDesigned = -1.0;
    bool hpOn = false, lpOn = false;
    double outGainCur = 1.0;
    int lastLink = -1;

    core::PresetManager presets;
};
} // namespace ofx::graphiceq
