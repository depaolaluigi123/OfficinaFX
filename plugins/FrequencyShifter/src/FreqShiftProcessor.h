#pragma once

#include "FreqShiftDsp.h"
#include "FreqShiftIds.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/AlignedOversampler.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/SmoothedParam.h>

#include <atomic>
#include <vector>

namespace ofx::fshift
{
/** Frequency shifter (single sideband, 90 degree IIR pair) and ring modulator, with a shifted feedback delay.

    Everything between the sanitised input and the output mix runs at twice the sampling rate through
    ofx::dsp::AlignedOversampler, so the reported latency is a whole number of samples and the dry signal is the
    input delayed by the same amount (mix 0 is an exact delayed copy). */
class FrequencyShifterProcessor : public core::OfxProcessor
{
public:
    FrequencyShifterProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    struct Channel
    {
        HilbertPair hilbert;
        dsp::FractionalDelay delay;
        double phase = 0.0;   ///< shifter phase, radians
        double carrier = 0.0; ///< carrier phase, cycles
        double dcX = 0.0, dcY = 0.0;
        double fbIn = 0.0;    ///< feedback signal added to the next input sample

        void reset() noexcept
        {
            hilbert.reset();
            delay.reset();
            phase = carrier = dcX = dcY = fbIn = 0.0;
        }
    };

    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();

    void readParams (double bpm) noexcept;
    void processChunk (float* left, float* right, int len) noexcept;
    void runChannel (int k, float* data, int len) noexcept;
    void resetAll() noexcept;

    // parameters
    std::atomic<float>*pMode = nullptr, *pFreq = nullptr, *pFine = nullptr, *pSpread = nullptr, *pFeedback = nullptr,
    *pDelay = nullptr, *pSync = nullptr, *pDivision = nullptr, *pLfoRate = nullptr, *pLfoDepth = nullptr,
    *pWaveform = nullptr, *pMix = nullptr, *pOutGain = nullptr;

    // configuration
    double fs = 44100.0, fs2 = 88200.0;
    int maxBlock = 0, latency = 0;
    int ringSize = 0, ringMask = 0, ringPos = 0;
    dsp::AlignedOversampler os;

    // audio-thread state
    Channel chan[2];
    int nProc = 2;
    bool monoState = false;
    std::vector<double> ring[2], xin[2], wet[2];
    std::vector<double> fCtl[2], fbCtl, dlyCtl, modeCtl, wfCtl;
    juce::AudioBuffer<float> eBuf;
    dsp::Lfo lfo;
    dsp::SmoothedParam sFreq, sSpread, sFeedback, sDelay, sDepth, sMode, sWave, sMix, sGain;
    int wfCur = kSine, wfPrev = kSine;
    double peakIn[2] = { 0.0, 0.0 }, peakOut[2] = { 0.0, 0.0 };
    bool bad = false;

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FrequencyShifterProcessor)
};
} // namespace ofx::fshift
