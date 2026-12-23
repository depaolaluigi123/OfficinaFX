#include "FreqShiftPresets.h"

#include "FreqShiftIds.h"

namespace ofx::fshift
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Slow Drift", { { i::frequency, 0.5f }, { i::mix, 50.0f } } },
        { "Wide Beating", { { i::frequency, 3.0f }, { i::spread, 100.0f }, { i::mix, 50.0f } } },
        { "Metallic", { { i::mode, (float) kRing }, { i::frequency, 340.0f }, { i::feedback, 20.0f }, { i::mix, 60.0f } } },
        { "Barber Pole",
          { { i::frequency, 4.0f }, { i::feedback, 70.0f }, { i::delayTime, 12.0f }, { i::mix, 50.0f } } },
        { "Robot Ring",
          { { i::mode, (float) kRing }, { i::frequency, 110.0f }, { i::waveform, (float) kSquare }, { i::mix, 100.0f } } },
        { "Falling Echo",
          { { i::frequency, -80.0f }, { i::feedback, 60.0f }, { i::delayTime, 350.0f }, { i::mix, 45.0f } } },
    };
}
} // namespace ofx::fshift
