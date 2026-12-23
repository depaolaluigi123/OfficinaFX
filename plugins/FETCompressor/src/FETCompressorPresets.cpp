#include "FETCompressorPresets.h"

#include "FETCompressorIds.h"

namespace ofx::fetcompressor
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Snare Smack", { { i::input, 18.0f }, { i::attack, 4.5f }, { i::release, 5.0f }, { i::ratio, (float) kR8 },
                           { i::analog, 40.0f } } },
        { "Vocal Edge", { { i::input, 14.0f }, { i::attack, 3.0f }, { i::release, 4.0f }, { i::ratio, (float) kR4 },
                          { i::revision, (float) kDirty }, { i::analog, 35.0f } } },
        { "Drum Room Crush", { { i::input, 24.0f }, { i::attack, 2.0f }, { i::release, 6.0f }, { i::ratio, (float) kAll },
                               { i::mix, 40.0f }, { i::analog, 60.0f } } },
        { "Bass Grab", { { i::input, 12.0f }, { i::attack, 3.5f }, { i::release, 3.0f }, { i::ratio, (float) kR12 } } },
        { "Guitar Bite", { { i::input, 16.0f }, { i::attack, 5.0f }, { i::release, 5.0f }, { i::ratio, (float) kR8 },
                           { i::revision, (float) kDirty } } },
        { "Colour Only", { { i::input, 8.0f }, { i::compOff, 1.0f }, { i::revision, (float) kDirty }, { i::analog, 55.0f },
                           { i::output, -4.0f } } },
        { "Fast Limiter", { { i::input, 20.0f }, { i::attack, 7.0f }, { i::release, 7.0f }, { i::ratio, (float) kR20 },
                            { i::analog, 15.0f }, { i::output, -3.0f } } },
    };
}
} // namespace ofx::fetcompressor
