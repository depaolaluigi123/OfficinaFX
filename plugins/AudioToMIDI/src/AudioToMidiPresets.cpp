#include "AudioToMidiPresets.h"

#include "AudioToMidiIds.h"

namespace ofx::a2m
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Guitar Chords", { { i::mode, (float) kPoly }, { i::response, (float) kStudio }, { i::channel, 0.0f } } },
        { "Guitar Solo", { { i::mode, (float) kMono }, { i::response, (float) kLive } } },
        { "Bass Line", { { i::mode, (float) kMono }, { i::instrument, (float) kBass }, { i::maxNotes, 4.0f } } },
    };
}
} // namespace ofx::a2m
