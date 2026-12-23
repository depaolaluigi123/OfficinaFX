#include "VCACompressorPresets.h"

#include "VCACompressorIds.h"

namespace ofx::vcacompressor
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Bus Glue", { { i::model, (float) kModelStepped }, { i::threshold, -12.0f }, { i::ratio, 2.0f }, { i::attack, 30.0f },
                        { i::release, 300.0f }, { i::autoRelease, 1.0f }, { i::knee, (float) kSoft },
                        { i::detectorTopology, (float) kFeedback }, { i::scHpf, 1.0f }, { i::autoMakeup, 1.0f } } },
        { "Drum Punch", { { i::model, (float) kModelPeak }, { i::threshold, -10.0f }, { i::ratio, 4.0f }, { i::attack, 20.0f },
                          { i::release, 120.0f }, { i::knee, (float) kMedium }, { i::scTilt, 1.0f }, { i::autoMakeup, 1.0f },
                          { i::analog, 30.0f } } },
        { "Classic Clean", { { i::model, (float) kModelRms }, { i::threshold, -14.0f }, { i::ratio, 3.0f },
                             { i::attack, 12.0f }, { i::release, 180.0f }, { i::knee, (float) kMedium } } },
        { "Vocal Gentle", { { i::model, (float) kModelRms }, { i::threshold, -18.0f }, { i::ratio, 2.5f }, { i::attack, 6.0f },
                            { i::release, 200.0f }, { i::knee, (float) kSoft }, { i::scHpf, 2.0f }, { i::makeup, 3.0f } } },
        { "Bass Even", { { i::model, (float) kModelPeak }, { i::threshold, -16.0f }, { i::ratio, 5.0f }, { i::attack, 35.0f },
                         { i::release, 250.0f }, { i::knee, (float) kMedium }, { i::linkMode, (float) kStereo },
                         { i::makeup, 4.0f } } },
        { "Mid/Side Tame", { { i::model, (float) kModelRms }, { i::threshold, -20.0f }, { i::ratio, 2.0f },
                             { i::linkMode, (float) kMidSide }, { i::knee, (float) kSoft }, { i::autoRelease, 1.0f } } },
        { "Limiter-ish", { { i::model, (float) kModelRms }, { i::threshold, -6.0f }, { i::ratio, 20.0f }, { i::attack, 0.3f },
                           { i::release, 80.0f }, { i::knee, (float) kHard }, { i::detectorTopology, (float) kFeedForward } } },
    };
}
} // namespace ofx::vcacompressor
