#include "PitchCorrectionPresets.h"

#include "PitchCorrectionIds.h"

namespace ofx::pitchcorrection
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Natural Voice", { { i::speed, 120.0f }, { i::amount, 80.0f }, { i::humanize, 60.0f }, { i::vibrato, 100.0f } } },
        { "Pop Tight", { { i::speed, 15.0f }, { i::amount, 100.0f }, { i::vibrato, 70.0f } } },
        { "Robot", { { i::speed, 0.0f }, { i::amount, 100.0f }, { i::vibrato, 0.0f } } },
        { "Octave Up", { { i::amount, 0.0f }, { i::transpose, 12.0f }, { i::formant, 1.0f } } },
        { "Gentle Choir", { { i::scale, (float) kMajor }, { i::speed, 200.0f }, { i::amount, 70.0f }, { i::humanize, 100.0f } } },
        { "MIDI Harmony Lead", { { i::midi, 1.0f }, { i::speed, 30.0f }, { i::amount, 100.0f }, { i::vibrato, 100.0f } } },
    };
}
} // namespace ofx::pitchcorrection
