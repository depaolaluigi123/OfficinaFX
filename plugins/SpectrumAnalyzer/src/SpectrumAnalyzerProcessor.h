#pragma once

#include "SpectrumAnalyzerDisplay.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Spectrum.h>
#include <ofx/dsp/StereoCorrelation.h>
#include <ofx/dsp/TruePeakDetector.h>

#include <array>
#include <atomic>
#include <vector>

namespace ofx::spectrumanalyzer
{
struct MeterValues
{
    float peakL = -200.0f, peakR = -200.0f, truePeakL = -200.0f, truePeakR = -200.0f; ///< dBFS, maximum since the last take
    float rmsL = -200.0f, rmsR = -200.0f;                                             ///< dBFS, 300 ms window
    float correlation = 0.0f;                                                         ///< -1 .. +1
    float balance = 0.0f;                                                             ///< -1 (left) .. +1 (right), from the RMS levels
};

/** Analysis plugin: the audio passes through unchanged (except non-finite samples and the suite-wide mono switch).
    The audio thread only measures levels and copies the input into a lock-free FIFO; all spectrum work is done by
    the GUI thread in pump(). */
class SpectrumAnalyzerProcessor : public core::OfxProcessor
{
public:
    SpectrumAnalyzerProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

    // ---- GUI thread API
    /** Reads (and clears the peak fields of) the level meters. */
    MeterValues takeMeters() noexcept;
    /** Moves up to maxSamples queued input samples into l/r. Returns the count. */
    int drainFifo (float* l, float* r, int maxSamples) noexcept;
    /** Feeds the four analysers (L, R, mid, side) and runs the FFTs. Allocates when the resolution changes. */
    void feedAnalysers (const float* l, const float* r, int n);
    /** (Re)prepares the analysers for the current resolution and sample rate (GUI thread). */
    void configureAnalysers();
    void updateAnalysers();
    /** Drains the whole FIFO into the analysers (what the editor timer does, minus the goniometer). */
    void pump();
    void resetAnalysers();
    void discardPending() noexcept;
    const dsp::SpectrumAnalyser& getAnalyser (int index) const noexcept { return analysers[(size_t) index]; } ///< 0 L, 1 R, 2 mid, 3 side

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    static void atomicMax (std::atomic<float>& a, float v) noexcept
    {
        float cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }

    std::atomic<float>* resolutionParam = nullptr;
    std::atomic<float>* responseParam = nullptr;
    std::atomic<float>* detectorParam = nullptr;
    std::atomic<float>* holdParam = nullptr;

    // audio thread
    double fs = 44100.0;
    double msL = 0.0, msR = 0.0, msCoeff = 0.999;
    std::array<dsp::TruePeakDetector, 2> truePeak;
    dsp::StereoCorrelation correlation;
    std::atomic<float> aPeakL { 0.0f }, aPeakR { 0.0f }, aTpL { 0.0f }, aTpR { 0.0f };
    std::atomic<float> aRmsL { -200.0f }, aRmsR { -200.0f }, aCorr { 0.0f }, aBal { 0.0f };
    static constexpr size_t kFifo = 1u << 17;
    std::vector<float> fifoL, fifoR;
    std::atomic<size_t> fifoWrite { 0 }, fifoRead { 0 };

    // GUI thread
    std::array<dsp::SpectrumAnalyser, 4> analysers;
    int preparedOrder = -1;
    double preparedRate = 0.0;
    std::vector<float> midScratch, sideScratch;

    core::PresetManager presets;
};
} // namespace ofx::spectrumanalyzer
