#include "PreampPresets.h"

#include "PreampIds.h"

namespace ofx::preamp
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Vocal Warmth", { { i::style, (float) kLowWarm }, { i::color, 45.0f }, { i::highPass, 80.0f } } },
        { "Drum Bus Glue", { { i::style, (float) kTape }, { i::color, 60.0f } } },
        { "Snappy Snare", { { i::style, (float) kMidForward }, { i::color, 70.0f }, { i::input, 3.0f } } },
        { "Peak Tamer", { { i::style, (float) kClipper }, { i::color, 50.0f } } },
        { "Open Acoustic", { { i::style, (float) kBrightFirm }, { i::color, 40.0f }, { i::highPass, 60.0f } } },
        { "Bass Weight", { { i::style, (float) kLowWarm }, { i::color, 65.0f } } },
        { "Full Drive", { { i::style, (float) kMidForward }, { i::color, 100.0f }, { i::input, 6.0f }, { i::output, -4.0f } } },
        { "Subtle Track", { { i::style, (float) kBrightFirm }, { i::color, 25.0f } } },
    };
}
} // namespace ofx::preamp
