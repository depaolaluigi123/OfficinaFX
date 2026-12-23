#include "StringResonatorPresets.h"

#include "StringResonatorIds.h"

namespace ofx::stringresonator
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Open Fifths", { { i::chord, (float) kFifths }, { i::root, 38.0f }, { i::decay, 3.0f }, { i::brightness, 55.0f }, { i::mix, 45.0f } } },
        { "Minor Halo", { { i::chord, (float) kMinor7 }, { i::root, 45.0f }, { i::decay, 6.0f }, { i::brightness, 40.0f }, { i::detune, 9.0f }, { i::mix, 50.0f } } },
        { "Metal Comb", { { i::mode, (float) kComb }, { i::chord, (float) kFifths }, { i::root, 52.0f }, { i::decay, 1.5f }, { i::brightness, 90.0f }, { i::detune, 18.0f }, { i::mix, 55.0f } } },
        { "Hollow Pipe", { { i::chord, (float) kOctaves }, { i::root, 40.0f }, { i::polarity, (float) kNegative }, { i::decay, 2.5f }, { i::brightness, 45.0f }, { i::mix, 55.0f } } },
        { "Long Drone", { { i::chord, (float) kSus4 }, { i::root, 33.0f }, { i::decay, 15.0f }, { i::brightness, 35.0f }, { i::detune, 6.0f }, { i::lowCut, 80.0f }, { i::mix, 35.0f } } },
        { "MIDI Strings", { { i::midi, 1.0f }, { i::decay, 3.0f }, { i::brightness, 65.0f }, { i::mix, 50.0f } } },
    };
}
} // namespace ofx::stringresonator
