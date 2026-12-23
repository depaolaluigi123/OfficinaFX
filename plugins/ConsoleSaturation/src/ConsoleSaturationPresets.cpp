#include "ConsoleSaturationPresets.h"

#include "ConsoleSaturationIds.h"

namespace ofx::consolesaturation
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Clean Channel", { { i::model, (float) kClean }, { i::drive, 22.0f }, { i::highPass, 30.0f } } },
        { "Warm Bus", { { i::model, (float) kWarm }, { i::drive, 45.0f }, { i::bassLift, 20.0f }, { i::variation, 25.0f } } },
        { "Bright Vocal", { { i::model, (float) kBright }, { i::drive, 40.0f }, { i::highPass, 80.0f }, { i::style, (float) kStrong } } },
        { "Crunch Amp", { { i::model, (float) kTubeAmp }, { i::drive, 62.0f }, { i::toneLow, 2.0f }, { i::toneHigh, -1.5f } } },
        { "Mojo Drums", { { i::model, (float) kWarm }, { i::style, (float) kStrong }, { i::drive, 58.0f }, { i::bassLift, 35.0f },
                          { i::outputTrim, -3.0f } } },
        { "Wide Console", { { i::model, (float) kClean }, { i::drive, 30.0f }, { i::spread, 45.0f }, { i::crosstalk, -28.0f },
                            { i::variation, 40.0f } } },
    };
}
} // namespace ofx::consolesaturation
