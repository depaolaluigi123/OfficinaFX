// Officina Parametric EQ - lock-free read access to the host parameters (cached raw atomic pointers). GPLv3.
#pragma once

#include "ParametricEQBands.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace ofx::parametriceq
{
class ParamAccess
{
public:
    void bind (juce::AudioProcessorValueTreeState& apvts)
    {
        auto get = [&apvts] (const char* id)
        {
            auto* p = apvts.getRawParameterValue (id);
            jassert (p != nullptr);
            return p;
        };
        phaseMode = get (ids::phaseMode);
        quality = get (ids::linearQuality);
        inGain = get (ids::inGain);
        outGain = get (ids::outGain);
        autoGain = get (ids::autoGain);
        gainScale = get (ids::gainScale);
        analyzer = get (ids::analyzer);
        analyzerSpeed = get (ids::analyzerSpeed);
        analyzerRange = get (ids::analyzerRange);
        ab = get (ids::abState);
        character = get (ids::character);
        outPan = get (ids::outPan);
        invL = get (ids::phaseInvL);
        invR = get (ids::phaseInvR);
        mono = get ("mono");
        for (int b = 0; b < kNumBands; ++b)
            for (int p = 0; p < kNumBandParams; ++p)
                band[b][p] = get (ids::band (b, p));
    }

    /** Safe from any thread. */
    void read (Snapshot& s) const noexcept
    {
        auto& g = s.g;
        g.phaseMode = (int) phaseMode->load();
        g.quality = (int) quality->load();
        g.inGain = inGain->load();
        g.outGain = outGain->load();
        g.autoGain = autoGain->load() > 0.5f;
        g.gainScale = gainScale->load();
        g.analyzer = (int) analyzer->load();
        g.analyzerSpeed = (int) analyzerSpeed->load();
        g.analyzerRange = (int) analyzerRange->load();
        g.ab = (int) ab->load();
        g.character = (int) character->load();
        g.outPan = outPan->load();
        g.invL = invL->load() > 0.5f;
        g.invR = invR->load() > 0.5f;
        g.mono = mono->load() > 0.5f;
        for (int b = 0; b < kNumBands; ++b)
        {
            auto& d = s.b[b];
            const auto& a = band[b];
            d.on = a[bpOn]->load() > 0.5f;
            d.type = (int) a[bpType]->load();
            d.freq = a[bpFreq]->load();
            d.gain = a[bpGain]->load();
            d.q = a[bpQ]->load();
            d.slope = (int) a[bpSlope]->load();
            d.place = (int) a[bpPlace]->load();
            d.dyn = a[bpDyn]->load() > 0.5f;
            d.thr = a[bpDynThr]->load();
            d.range = a[bpDynRange]->load();
            d.attack = a[bpDynAttack]->load();
            d.release = a[bpDynRelease]->load();
        }
    }

private:
    std::atomic<float>*phaseMode = nullptr, *quality = nullptr, *inGain = nullptr, *outGain = nullptr, *autoGain = nullptr,
                      *gainScale = nullptr, *analyzer = nullptr, *analyzerSpeed = nullptr, *analyzerRange = nullptr,
                      *ab = nullptr, *character = nullptr, *outPan = nullptr, *invL = nullptr, *invR = nullptr,
                      *mono = nullptr;
    std::atomic<float>* band[kNumBands][kNumBandParams] = {};
};
} // namespace ofx::parametriceq
