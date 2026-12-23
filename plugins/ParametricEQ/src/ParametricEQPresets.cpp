#include "ParametricEQPresets.h"

#include "ParametricEQIds.h"

namespace ofx::parametriceq
{
namespace
{
    using Values = std::vector<std::pair<juce::String, float>>;

    void band (Values& v, int k, int type, float freq, float gain, float q, int slope = 1, int place = kStereo)
    {
        v.push_back ({ ids::band (k, bpOn), 1.0f });
        v.push_back ({ ids::band (k, bpType), (float) type });
        v.push_back ({ ids::band (k, bpFreq), freq });
        v.push_back ({ ids::band (k, bpGain), gain });
        v.push_back ({ ids::band (k, bpQ), q });
        v.push_back ({ ids::band (k, bpSlope), (float) slope });
        v.push_back ({ ids::band (k, bpPlace), (float) place });
    }

    void global (Values& v, const char* id, float value)
    {
        v.push_back ({ id, value });
    }
} // namespace

std::vector<core::FactoryPreset> makeFactoryPresets()
{
    std::vector<core::FactoryPreset> presets;
    presets.push_back ({ "Default", {} });

    {
        Values v;
        band (v, 0, kLowCut, 90.0f, 0.0f, 0.7071f, 1);
        band (v, 1, kBell, 260.0f, -2.5f, 1.2f);
        band (v, 2, kBell, 3200.0f, 3.0f, 1.0f);
        band (v, 3, kHighShelf, 11000.0f, 2.5f, 0.7f);
        presets.push_back ({ "Vocal Presence", v });
    }
    {
        Values v;
        band (v, 0, kLowCut, 30.0f, 0.0f, 0.7071f, 3);
        band (v, 1, kBell, 5000.0f, 1.5f, 0.7f);
        band (v, 2, kHighShelf, 12000.0f, 4.0f, 0.6f);
        global (v, ids::phaseMode, (float) kNatural);
        presets.push_back ({ "Air and Clarity", v });
    }
    {
        Values v;
        band (v, 0, kLowShelf, 120.0f, 3.0f, 0.7f);
        band (v, 1, kBell, 320.0f, -2.0f, 1.0f);
        band (v, 2, kHighCut, 16000.0f, 0.0f, 0.7071f, 0);
        global (v, ids::character, (float) kWarm);
        presets.push_back ({ "Warm Low End", v });
    }
    {
        Values v;
        band (v, 0, kLowCut, 30.0f, 0.0f, 0.7071f, 3);
        band (v, 1, kBell, 60.0f, 4.0f, 1.4f);
        band (v, 2, kBell, 350.0f, -4.0f, 1.5f);
        band (v, 3, kBell, 3500.0f, 2.0f, 2.0f);
        presets.push_back ({ "Kick Punch", v });
    }
    {
        Values v;
        band (v, 0, kLowShelf, 80.0f, 1.5f, 0.7f);
        band (v, 1, kBell, 400.0f, -1.0f, 0.8f);
        band (v, 2, kHighShelf, 9000.0f, 1.8f, 0.5f);
        global (v, ids::phaseMode, (float) kLinear);
        global (v, ids::linearQuality, 1.0f);
        global (v, ids::autoGain, 1.0f);
        presets.push_back ({ "Mix Bus Smile (Linear)", v });
    }
    {
        Values v;
        band (v, 0, kBell, 7000.0f, 0.0f, 3.0f);
        v.push_back ({ ids::band (0, bpDyn), 1.0f });
        v.push_back ({ ids::band (0, bpDynThr), -28.0f });
        v.push_back ({ ids::band (0, bpDynRange), -8.0f });
        v.push_back ({ ids::band (0, bpDynAttack), 1.0f });
        v.push_back ({ ids::band (0, bpDynRelease), 60.0f });
        presets.push_back ({ "Sibilance Cut (Dynamic)", v });
    }
    {
        Values v;
        band (v, 0, kTiltShelf, 1000.0f, 3.0f, 1.0f);
        presets.push_back ({ "Tilt Brighter", v });
    }
    {
        Values v;
        band (v, 0, kLowCut, 400.0f, 0.0f, 0.7071f, 6);
        band (v, 1, kHighCut, 3400.0f, 0.0f, 0.7071f, 3);
        band (v, 2, kBell, 1000.0f, 3.0f, 1.0f);
        presets.push_back ({ "Telephone", v });
    }
    return presets;
}
} // namespace ofx::parametriceq
