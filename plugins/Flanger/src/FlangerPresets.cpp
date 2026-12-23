#include "FlangerPresets.h"

#include "FlangerIds.h"

namespace ofx::flanger
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    std::vector<core::FactoryPreset> presets;

    presets.push_back ({ "Default", {} });

    presets.push_back ({ "Slow Jet",
                         { { i::delay, 3.5f }, { i::depth, 85.0f }, { i::rate, 0.12f }, { i::feedback, 65.0f },
                           { i::stereo, 120.0f }, { i::mix, 50.0f }, { i::waveform, (float) kTriangle } } });

    presets.push_back ({ "Metallic Comb",
                         { { i::delay, 0.9f }, { i::depth, 25.0f }, { i::rate, 0.7f }, { i::feedback, 85.0f },
                           { i::invertMix, 1.0f }, { i::filterOn, 1.0f }, { i::filterType, (float) kLowPass },
                           { i::filterFreq, 7500.0f } } });

    presets.push_back ({ "Through-Zero Sweep",
                         { { i::delay, 4.0f }, { i::depth, 100.0f }, { i::rate, 0.25f }, { i::feedback, 30.0f },
                           { i::tapeMode, 1.0f }, { i::invertMix, 1.0f }, { i::stereo, 180.0f } } });

    presets.push_back ({ "Subtle Shimmer",
                         { { i::delay, 1.4f }, { i::depth, 35.0f }, { i::rate, 0.9f }, { i::feedback, 18.0f },
                           { i::mix, 35.0f }, { i::stereo, 90.0f } } });

    presets.push_back ({ "Tempo Swoosh",
                         { { i::delay, 5.0f }, { i::depth, 90.0f }, { i::sync, 1 + 3 * 6 }, { i::feedback, 55.0f },
                           { i::waveform, (float) kExp }, { i::stereo, 60.0f } } });

    presets.push_back ({ "Dual Motion",
                         { { i::delay, 2.5f }, { i::independentLR, 1.0f }, { i::rate, 0.21f }, { i::rateR, 0.33f },
                           { i::depth, 70.0f }, { i::depthR, 55.0f }, { i::feedback, 45.0f },
                           { i::feedbackR, -45.0f }, { i::filterOn, 1.0f }, { i::filterType, (float) kHighPass },
                           { i::filterFreq, 220.0f } } });

    presets.push_back ({ "Random Drift",
                         { { i::delay, 6.0f }, { i::depth, 60.0f }, { i::rate, 0.6f }, { i::waveform, (float) kRandom },
                           { i::feedback, 50.0f }, { i::mix, 45.0f } } });

    return presets;
}
} // namespace ofx::flanger