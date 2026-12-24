#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Oversampler.h>

namespace ofx::parallelharmonics
{
/** Two parallel harmonic generators (Edge, Body). Each has a 4-band pre-EQ (RBJ biquads), a send
    gain feeding u = tanh(g x) at 2x oversampling, and a polynomial mix of u^2 (even), u^3 (odd),
    u^4, u^5 chosen by `harmonicsMode`. Outputs are DC-blocked, scaled by their return, passed
    through an optional tape stage and added to the latency-compensated dry signal. */
class ParallelHarmonicsProcessor : public core::OfxProcessor
{
public:
    ParallelHarmonicsProcessor();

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
    void updateEq (bool force);
    void updateTape (float speed);

    std::atomic<float>* pBand[2][4][4] {};
    std::atomic<float>* pSend[2] {}, *pRet[2] {}, *pMode {}, *pSpeed {}, *pDepth {}, *pEqByp {}, *pMix {}, *pOut {};
    float lastBand[2][4][4] {};
    float lastEqByp = -1.f, lastSpeed = -1.f;
    dsp::Oversampler os;
    dsp::Biquad eq[2][2][4];   // [gen][channel][band]
    dsp::Biquad dcb[2][2];     // [gen][channel] DC blocker
    dsp::Biquad tapeLp[2];
    bool bandOn[2][4] {};
    juce::AudioBuffer<float> scratch;
    std::vector<float> ring[2];
    double fs = 44100.0, wowPhase = 0.0, flutPhase = 0.0, wowInc = 0.0, flutInc = 0.0;
    int ringPos = 0, ringMask = 0, latency = 0, maxChunk = 1; // the dry ring holds a whole block plus the latency
    juce::SmoothedValue<float> sRet[2], sMix, sOut, sDepth;
    juce::SmoothedValue<float> sSend[2], sW[4]; // oversampled rate
    core::PresetManager presets;
};
} // namespace ofx::parallelharmonics
