#include "MultibandCompressorPresets.h"

#include "MultibandCompressorIds.h"

namespace ofx::multibandcompressor
{
namespace
{
    using Values = std::vector<std::pair<juce::String, float>>;

    /** Same compression settings on bands 1..n (thr, ratio, range, attack, release). */
    void allBands (Values& v, int n, float thr, float ratio, float range, float attack, float release)
    {
        for (int k = 0; k < n; ++k)
        {
            v.push_back ({ ids::thr[k], thr });
            v.push_back ({ ids::ratio[k], ratio });
            v.push_back ({ ids::range[k], range });
            v.push_back ({ ids::attack[k], attack });
            v.push_back ({ ids::release[k], release });
        }
    }
}

std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    std::vector<core::FactoryPreset> presets;
    presets.push_back ({ "Default", {} });

    {
        Values v { { i::knee, 10.0f }, { i::releaseMode, (float) kAuto }, { i::character, (float) kSmooth } };
        allBands (v, 4, -18.0f, 2.0f, -6.0f, 25.0f, 200.0f);
        presets.push_back ({ "Mix Bus Glue", v });
    }
    {
        Values v { { i::bands, 3.0f }, { i::xover[0], 180.0f }, { i::xover[1], 4500.0f }, { i::knee, 8.0f } };
        allBands (v, 3, -24.0f, 3.0f, -10.0f, 8.0f, 120.0f);
        v.push_back ({ i::thr[2], -30.0f });
        v.push_back ({ i::ratio[2], 4.0f });
        presets.push_back ({ "Vocal Control", v });
    }
    {
        Values v { { i::bands, 4.0f }, { i::xover[0], 90.0f }, { i::xover[1], 500.0f }, { i::xover[2], 4000.0f },
                   { i::lookahead, 2.0f } };
        allBands (v, 4, -14.0f, 4.0f, -12.0f, 4.0f, 90.0f);
        presets.push_back ({ "Drum Bus", v });
    }
    {
        Values v { { i::bands, 5.0f }, { i::xoverMode, (float) kLinearPhase }, { i::xover[0], 100.0f },
                   { i::xover[1], 400.0f }, { i::xover[2], 1800.0f }, { i::xover[3], 6500.0f },
                   { i::knee, 12.0f }, { i::releaseMode, (float) kAuto }, { i::character, (float) kSmooth } };
        allBands (v, 5, -20.0f, 1.8f, -4.0f, 30.0f, 250.0f);
        presets.push_back ({ "Mastering Gentle", v });
    }
    {
        Values v { { i::bands, 2.0f }, { i::xover[0], 140.0f }, { i::thr[0], -22.0f }, { i::ratio[0], 5.0f },
                   { i::range[0], -14.0f }, { i::attack[0], 15.0f }, { i::release[0], 180.0f }, { i::thr[1], 0.0f } };
        presets.push_back ({ "De-Boom", v });
    }
    {
        Values v { { i::bands, 3.0f }, { i::xover[0], 250.0f }, { i::xover[1], 5000.0f }, { i::thr[0], 0.0f },
                   { i::thr[1], 0.0f }, { i::thr[2], -38.0f }, { i::ratio[2], 2.5f }, { i::range[2], 6.0f },
                   { i::attack[2], 5.0f }, { i::release[2], 120.0f } };
        presets.push_back ({ "Upward Air", v });
    }
    {
        Values v { { i::dynOn[0], 1.0f }, { i::dynFreq[0], 3200.0f }, { i::dynQ[0], 4.0f }, { i::dynThr[0], -26.0f },
                   { i::dynRange[0], -9.0f }, { i::dynAttack[0], 3.0f }, { i::dynRelease[0], 80.0f },
                   { i::dynOn[1], 1.0f }, { i::dynFreq[1], 250.0f }, { i::dynQ[1], 2.0f }, { i::dynThr[1], -22.0f },
                   { i::dynRange[1], -6.0f } };
        for (int k = 0; k < 6; ++k)
            v.push_back ({ i::thr[k], 0.0f });
        presets.push_back ({ "Resonance Tamer", v });
    }
    return presets;
}
} // namespace ofx::multibandcompressor
