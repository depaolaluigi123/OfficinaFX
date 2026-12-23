#include "SingleKnobFXPresets.h"

#include "SingleKnobFXIds.h"

namespace ofx::singleknobfx
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Air Lift", { { i::type, (float) kTrebleBoost }, { i::knob, 4.0f } } },
        { "Warm Push", { { i::type, (float) kSaturation }, { i::knob, 4.5f } } },
        { "Low-pass Sweep", { { i::type, (float) kFilterSweep }, { i::knob, 2.5f }, { i::resonance, 40.0f } } },
        { "Loud Master", { { i::type, (float) kLimiter }, { i::knob, 5.0f } } },
        { "Sub Weight", { { i::type, (float) kLowBoost }, { i::knob, 6.0f } } },
        { "Gentle Squeeze", { { i::type, (float) kAutoCompressor }, { i::knob, 4.0f } } },
        { "Quarter Pump", { { i::type, (float) kTempoDucking }, { i::knob, 7.0f }, { i::rate, 0.0f } } },
        { "Small Room", { { i::type, (float) kRoomReverb }, { i::knob, 3.0f } } },
    };
}
} // namespace ofx::singleknobfx
