#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/Oversampler.h>

namespace ofx::exciter
{
/** Harmonic brightener. Classic: tune high-pass -> saturator (2x oversampled) -> high-pass -> mix.
    Multiband: five Linkwitz-Riley bands, per-band enhancement x - tanh(g x)/g (2x oversampled) and
    per-band side gain; all generated signal is added to the (latency-compensated) dry signal, so
    mix 0 gives an exact null; in multiband the dry is the band sum (allpass, flat magnitude). */
class ExciterProcessor : public core::OfxProcessor
{
public:
    ExciterProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;
    void onHostReset() noexcept override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void processChunk (juce::AudioBuffer<float>& buffer);

    static constexpr int kBands = 5, kCh = 2 * kBands;
    std::atomic<float>* pType {}, *pTune {}, *pHarm {}, *pMix {}, *pDrive {}, *pNoise {}, *pMode {};
    std::atomic<float>* pBD[kBands] {}, *pBW[kBands] {}, *pPunch {}, *pDirect {}, *pOut {};
    dsp::Oversampler os;
    dsp::Crossover xo[2];
    dsp::Biquad scHp[2][2], poHp[2][2];
    juce::AudioBuffer<float> scratch;
    std::vector<float> wring, ring[2];
    double fs = 44100.0, fast[2] {}, slow[2] {};
    float lastTune = -1.f;
    int ringPos = 0, ringMask = 0, latency = 0, maxChunk = 1; // the dry ring holds a whole block plus the latency
    uint32_t rng = 12345u;
    juce::SmoothedValue<float> sMix, sNoise, sDirect, sOut, sPunch;
    juce::SmoothedValue<float> sG, sDrv[kBands]; // run at the oversampled rate
    core::PresetManager presets;
};
} // namespace ofx::exciter
