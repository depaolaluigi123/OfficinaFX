#include "FilterPresets.h"

#include "FilterIds.h"

namespace ofx::filter
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Slow Sweep", { { i::type, 0 }, { i::cutoff, 700 }, { i::resonance, 45 }, { i::lfoAmt, 60 }, { i::lfoRate, 0.25f }, { i::lfoShape, 1 } } },
        { "Gated Pump", { { i::type, 0 }, { i::cutoff, 400 }, { i::resonance, 30 }, { i::seqAmt, 70 }, { i::seqSteps, 8 }, { i::seqRate, 5 }, { i::seqSmooth, 4 } } },
        { "Auto Wah", { { i::type, 2 }, { i::slope, 0 }, { i::cutoff, 300 }, { i::resonance, 65 }, { i::envAmt, 70 }, { i::envAttack, 3 }, { i::envRelease, 180 }, { i::envSens, 65 } } },
        { "Telephone", { { i::type, 2 }, { i::slope, 1 }, { i::cutoff, 1500 }, { i::resonance, 35 }, { i::drive, 30 } } },
        { "Vowel Motion", { { i::type, 6 }, { i::cutoff, 400 }, { i::resonance, 60 }, { i::lfoAmt, 45 }, { i::lfoRate, 0.4f }, { i::lfoShape, 0 }, { i::stereoPhase, 90 } } },
        { "Comb Shimmer", { { i::type, 5 }, { i::cutoff, 880 }, { i::resonance, 70 }, { i::lfoAmt, 15 }, { i::lfoRate, 0.15f }, { i::mix, 60 } } },
        { "Dub Echo Filter", { { i::type, 0 }, { i::slope, 0 }, { i::cutoff, 1800 }, { i::resonance, 40 }, { i::delayOn, 1 }, { i::delayDiv, 6 }, { i::delayFeedback, 60 }, { i::delayMix, 45 }, { i::route, 1 }, { i::lfoAmt, 20 }, { i::lfoRate, 0.2f } } },
    };
}
} // namespace ofx::filter
