#include "FeedbackPresets.h"

#include "FeedbackIds.h"

namespace ofx::feedback
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Singing Sustain",
          { { i::engine, (float) kString }, { i::harmonic, (float) kAuto }, { i::swell, 800.0f }, { i::amount, 65.0f },
            { i::vibDepth, 18.0f }, { i::drive, 65.0f }, { i::tone, 50.0f } } },
        { "Quick Octave",
          { { i::harmonic, (float) kOctave }, { i::onset, 150.0f }, { i::swell, 200.0f }, { i::amount, 55.0f }, { i::decay, 250.0f } } },
        { "Bass Drone",
          { { i::engine, (float) kString }, { i::range, (float) kBass }, { i::harmonic, (float) kOctave }, { i::swell, 1200.0f },
            { i::amount, 60.0f }, { i::decay, 800.0f }, { i::drive, 25.0f } } },
    };
}
} // namespace ofx::feedback
