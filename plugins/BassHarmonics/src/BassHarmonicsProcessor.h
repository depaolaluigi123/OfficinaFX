#pragma once

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/Biquad.h>

namespace ofx::bassharmonics
{
/** Bass enhancer. The band below `frequency` is split off with a Linkwitz-Riley 4th-order crossover (low = band,
    high = direct, plus the allpass residual so that unity gains give an exact null). Harmonics: envelope-normalised Chebyshev polynomials T2..T5 of the band,
    band-passed. Sub: flip-flop octave divider at falling zero crossings of the low-passed band, smoothed
    by a low-pass and scaled by the band envelope. No latency; with amounts at 0 the plugin is a null. */
class BassHarmonicsProcessor : public core::OfxProcessor
{
public:
    BassHarmonicsProcessor();

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void onHostReset() noexcept override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void updateFilters (bool force);

    struct Chan
    {
        dsp::Biquad lp[2], xh[2], hp, hpR, dc, gLp[2], det, sLp[2];
        double e2 = 0.0, prevSl = 0.0;
        bool armed = false, flip = false;
        std::vector<float> ring;
        int pos = 0;
    };

    static constexpr int kRing = 4096;
    std::atomic<float>* p[13] {};
    Chan ch[2];
    double fs = 44100.0;
    double envCoef = 0.0, decayR = 0.5;
    int delaySamples = 0;
    float lastFreq = -1.f, lastRange = -1.f, lastHp = -1.f, lastResp = -1.f, lastDecay = -1.f, lastAlign = -1.f;
    juce::SmoothedValue<float> sDirect, sOrig, sHarm, sSub, sOut;
    core::PresetManager presets;
};
} // namespace ofx::bassharmonics
