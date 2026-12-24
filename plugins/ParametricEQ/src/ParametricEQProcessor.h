#pragma once

#include "ParametricEQAccess.h"
#include "ParametricEQIds.h"
#include "ParametricEQIir.h"
#include "ParametricEQLinear.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Spectrum.h>

#include <atomic>
#include <vector>

namespace ofx::parametriceq
{
class ParametricEQProcessor : public core::OfxProcessor,
                       private juce::AudioProcessorParameter::Listener,
                       private juce::AudioProcessorValueTreeState::Listener,
                       private juce::AsyncUpdater
{
public:
    ParametricEQProcessor();
    ~ParametricEQProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    void releaseResources() override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Current host parameters (any thread). */
    void readSnapshot (Snapshot& s) const noexcept { access.read (s); }
    /** Incremented on every parameter change; the editor repaints the curve when it moves. */
    uint32_t getParameterGeneration() const noexcept { return generation.load(); }
    double getCurrentSampleRate() const noexcept { return sampleRateValue.load(); }

    /** A/B: copies the active band set to the other slot ("A->B" when A is active). */
    void copyActiveToOther();

    /** GUI thread: pulls new audio into the analysers; copies the spectrum (dB, bin 0 = DC) of the pre
        or post signal into `dbOut`. Returns false when no data is available right now. */
    void updateAnalysers();
    bool getAnalyserSpectrum (bool post, std::vector<float>& dbOut, double& sampleRateOut);

    /** Latency a mode / quality combination reports at this sample rate. */
    static int latencyFor (int phaseMode, int quality, double sampleRate) noexcept;

    /** Blocks (up to timeoutMs) until the linear-phase kernels match the current parameters. Used by tests
        and offline renderers; the audio thread never waits. */
    bool waitForLinearPhase (int timeoutMs = 10000) { return linear.waitUntilSettled (timeoutMs); }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    // listeners
    void parameterValueChanged (int index, float newValue) override;
    void parameterGestureChanged (int, bool) override {}
    void parameterChanged (const juce::String& parameterId, float newValue) override;
    void handleAsyncUpdate() override;

    void updateLinearWanted();
    void updateLatency (bool force);
    void abChanged();
    juce::String captureBands() const;
    void applyBands (const juce::String& values);

    void updateMode (int chunk) noexcept;
    void performSwitch() noexcept;

    ParamAccess access;
    IirEngine iir;
    LinearEngine linear;

    juce::AudioParameterChoice* phaseChoice = nullptr;
    juce::AudioParameterChoice* qualityChoice = nullptr;
    int phaseIndex = -1, qualityIndex = -1;
    std::atomic<uint32_t> generation { 1 };
    std::atomic<double> sampleRateValue { 44100.0 };
    std::atomic<int> pendingLatency { 0 };
    bool restoring = false, swappingAb = false;

    // audio-thread state
    Snapshot snap;
    int curMode = -1;
    bool switching = false;
    double swGain = 1.0, swStart = 1.0, swEnd = 1.0;
    double fs = 44100.0;
    double inGainCur = 1.0, outGainCur = 1.0, panLCur = 1.0, panRCur = 1.0, autoDb = 0.0;
    uint32_t lastAutoGeneration = 0;
    int lastAutoMode = -2;
    bool lastAutoMono = false;
    bool lastAutoOn = false;

    struct Saturator
    {
        double x1 = 0.0, dcX = 0.0, dcY = 0.0;
        void reset() noexcept { x1 = dcX = dcY = 0.0; }
        double process (double x, double k, double bias, double dcCoeff) noexcept;
    };
    Saturator sat[2];

    // analysers (feed: audio thread; update / read: GUI thread)
    dsp::SpectrumAnalyser preAnalyser, postAnalyser;
    juce::SpinLock analyserLock;

    core::PresetManager presets;
};
} // namespace ofx::parametriceq
