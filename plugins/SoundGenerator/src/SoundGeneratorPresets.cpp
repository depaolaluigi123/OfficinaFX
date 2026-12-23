#include "SoundGeneratorPresets.h"

#include "SoundGeneratorIds.h"

namespace ofx::soundgenerator
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Pink Noise -20", { { i::signal, (float) kPinkNoise }, { i::level, -20.0f } } },
        { "Sweep 10 s",
          { { i::signal, (float) kSweep }, { i::sweepStart, 20.0f }, { i::sweepEnd, 20000.0f }, { i::sweepTime, 10.0f },
            { i::level, -20.0f } } },
        { "Two Tones",
          { { i::signal, (float) kTwoTones }, { i::frequency, 60.0f }, { i::frequency2, 7000.0f }, { i::level, -20.0f } } },
        { "Low Tone 50 Hz", { { i::signal, (float) kSine }, { i::frequency, 50.0f }, { i::level, -20.0f } } },
        { "Speaker Check",
          { { i::signal, (float) kPinkNoise }, { i::channels, (float) kLeft }, { i::level, -20.0f } } },
    };
}
} // namespace ofx::soundgenerator
