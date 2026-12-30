#include "PhaserPresets.h"

#include "PhaserIds.h"

namespace ofx::phaser
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    std::vector<core::FactoryPreset> presets;

    presets.push_back ({ "Default", {} });

    presets.push_back ({ "Slow Wash",
                         { { i::structure, (float) kByNotches }, { i::notches, 8.0f }, { i::minFreq, 150.0f }, { i::maxFreq, 3500.0f }, { i::rate, 0.12f },
                           { i::feedback, 45.0f }, { i::stereo, 150.0f }, { i::mix, 50.0f } } });

    presets.push_back ({ "Four Notch Classic",
                         { { i::structure, (float) kByNotches }, { i::notches, 4.0f }, { i::minFreq, 300.0f }, { i::maxFreq, 2800.0f }, { i::rate, 0.5f },
                           { i::feedback, 35.0f }, { i::stereo, 60.0f } } });

    presets.push_back ({ "Deep Spiral",
                         { { i::structure, (float) kByNotches }, { i::notches, 16.0f }, { i::minFreq, 100.0f }, { i::maxFreq, 8000.0f }, { i::rate, 0.2f },
                           { i::feedback, 70.0f }, { i::fbDensity, 40.0f }, { i::fbHighCut, 9000.0f },
                           { i::waveform, (float) kTriangle } } });

    presets.push_back ({ "Feedback Resonator",
                         { { i::structure, (float) kByNotches }, { i::notches, 6.0f }, { i::feedback, 80.0f }, { i::fbDelay, 18.0f }, { i::fbDecay, 25.0f },
                           { i::fbDensity, 60.0f }, { i::fbLowCut, 180.0f }, { i::fbHighCut, 6000.0f },
                           { i::rate, 0.15f }, { i::mix, 55.0f } } });

    presets.push_back ({ "Inverted Swirl",
                         { { i::structure, (float) kByNotches }, { i::notches, 12.0f }, { i::feedback, 60.0f }, { i::invFeedback, 1.0f }, { i::rate, 0.35f },
                           { i::minFreq, 250.0f }, { i::maxFreq, 5000.0f }, { i::stereo, 180.0f } } });

    presets.push_back ({ "Tempo Throb",
                         { { i::structure, (float) kByNotches }, { i::notches, 6.0f }, { i::sync, 1 + 3 * 4 }, { i::waveform, (float) kTriangle },
                           { i::feedback, 50.0f }, { i::depth, 90.0f }, { i::preDelay, 6.0f } } });

    presets.push_back ({ "Send Shimmer",
                         { { i::structure, (float) kByNotches }, { i::notches, 10.0f }, { i::wetMode, (float) kWetOnly }, { i::feedback, 55.0f },
                           { i::rate, 0.3f }, { i::stereo, 120.0f }, { i::fbDensity, 30.0f } } });

    return presets;
}
} // namespace ofx::phaser
