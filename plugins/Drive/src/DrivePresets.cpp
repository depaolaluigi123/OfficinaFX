#include "DrivePresets.h"

#include "DriveIds.h"

namespace ofx::drive
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Warm Tube", { { i::shape, (float) kTube }, { i::driveK (1).c_str(), 40.0f }, { i::harmonics, 35.0f }, { i::tone, -15.0f } } },
        { "Tape Squash", { { i::shape, (float) kTape }, { i::driveK (1).c_str(), 55.0f }, { i::tone, -25.0f } } },
        { "Bass Grit", { { i::bands, (float) kFourBands }, { i::shape, (float) kTransistor }, { i::driveK (1).c_str(), 65.0f },
                         { i::driveK (2).c_str(), 25.0f }, { i::driveK (3).c_str(), 0.0f }, { i::driveK (4).c_str(), 0.0f },
                         { i::crossover (1).c_str(), 150.0f } } },
        { "Fuzz Effect", { { i::shape, (float) kFuzz }, { i::driveK (1).c_str(), 80.0f }, { i::harmonics, 40.0f },
                         { i::outGain, -4.0f } } },
        { "Fold Lead", { { i::shape, (float) kFold }, { i::driveK (1).c_str(), 50.0f }, { i::mix, 70.0f }, { i::tone, 20.0f } } },
        { "Octave Rect", { { i::shape, (float) kRectify }, { i::driveK (1).c_str(), 45.0f }, { i::mix, 55.0f } } },
        { "Bright Air", { { i::bands, (float) kFourBands }, { i::shape, (float) kTape }, { i::driveK (1).c_str(), 0.0f },
                           { i::driveK (2).c_str(), 0.0f }, { i::driveK (3).c_str(), 20.0f }, { i::driveK (4).c_str(), 60.0f },
                           { i::postK (4).c_str(), 2.0f }, { i::mix, 60.0f } } },
    };
}
} // namespace ofx::drive
