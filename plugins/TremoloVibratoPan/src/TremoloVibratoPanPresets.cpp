#include "TremoloVibratoPanPresets.h"

#include "TremoloVibratoPanIds.h"

namespace ofx::tremolovibratopan
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    std::vector<core::FactoryPreset> presets;

    presets.push_back ({ "Default", {} });

    presets.push_back ({ "Soft Tremolo",
                         { { i::rate, 5.0f }, { i::amDepth, 45.0f }, { i::waveform, (float) kSine } } });

    presets.push_back ({ "Chopper",
                         { { i::sync, 1 + 3 * 3 }, { i::amDepth, 100.0f }, { i::waveform, (float) kSquare },
                           { i::mix, 100.0f } } });

    presets.push_back ({ "Slow Vibrato",
                         { { i::amOn, 0.0f }, { i::fmOn, 1.0f }, { i::rate, 4.5f }, { i::fmDepth, 25.0f } } });

    presets.push_back ({ "Wobble Tape",
                         { { i::amOn, 0.0f }, { i::fmOn, 1.0f }, { i::rate, 0.8f }, { i::fmDepth, 18.0f },
                           { i::waveform, (float) kSmoothRandom } } });

    presets.push_back ({ "Auto Pan Sweep",
                         { { i::amOn, 0.0f }, { i::panOn, 1.0f }, { i::rate, 0.5f }, { i::panRange, 90.0f },
                           { i::waveform, (float) kTriangle } } });

    presets.push_back ({ "Tremolo Pan",
                         { { i::amDepth, 60.0f }, { i::panOn, 1.0f }, { i::sync, 1 + 3 * 4 }, { i::panRange, 70.0f },
                           { i::xFactor, 0.5f }, { i::amPhase, 90.0f } } });

    presets.push_back ({ "Random Motion",
                         { { i::rate, 2.5f }, { i::amDepth, 55.0f }, { i::fmOn, 1.0f }, { i::fmDepth, 40.0f },
                           { i::panOn, 1.0f }, { i::panRange, 60.0f }, { i::waveform, (float) kSampleHold },
                           { i::xFactor, 1.5f }, { i::mix, 85.0f } } });

    return presets;
}
} // namespace ofx::tremolovibratopan
