#include "TapeSimPresets.h"

#include "TapeSimIds.h"

namespace ofx::tapesim
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Clean Reel 30", { { i::speed, (float) kIps30 }, { i::tapeType, (float) kHighOutput }, { i::saturation, 18.0f },
                             { i::headBump, 20.0f }, { i::bias, 10.0f } } },
        { "Warm Mix Glue", { { i::speed, (float) kIps15 }, { i::tapeType, (float) kStandard }, { i::saturation, 48.0f },
                             { i::headBump, 45.0f }, { i::inputLevel, 2.0f }, { i::outputLevel, -1.5f },
                             { i::wowDepth, 6.0f }, { i::flutterDepth, 5.0f } } },
        { "Hot Drums", { { i::speed, (float) kIps7_5 }, { i::tapeType, (float) kLowOutput }, { i::saturation, 72.0f },
                         { i::bias, -15.0f }, { i::headBump, 60.0f }, { i::inputLevel, 3.0f }, { i::outputLevel, -4.0f },
                         { i::headroom, 9.0f } } },
        { "Cassette Demo", { { i::machine, (float) kCassette }, { i::tapeType, (float) kLowOutput }, { i::saturation, 55.0f },
                             { i::wowDepth, 35.0f }, { i::flutterDepth, 30.0f }, { i::hiss, 22.0f }, { i::asperity, 25.0f },
                             { i::motorQuality, 60.0f }, { i::headQuality, 65.0f }, { i::tapeQuality, 65.0f },
                             { i::crosstalk, 20.0f }, { i::headBump, 50.0f } } },
        { "Worn Reel", { { i::machine, (float) kReelMulti }, { i::speed, (float) kIps7_5 }, { i::tapeType, (float) kStandard },
                         { i::saturation, 42.0f }, { i::wowDepth, 45.0f }, { i::flutterDepth, 25.0f }, { i::hiss, 25.0f },
                         { i::asperity, 30.0f }, { i::tapeQuality, 50.0f }, { i::motorQuality, 55.0f },
                         { i::headBump, 55.0f } } },
        { "Slapback", { { i::saturation, 30.0f }, { i::delayMode, (float) kSlap }, { i::delayTimeL, 95.0f },
                        { i::delayTimeR, 120.0f }, { i::delayWet, 28.0f }, { i::delayLP, 4500.0f },
                        { i::delayHP, 150.0f } } },
        { "Tape Echo", { { i::saturation, 40.0f }, { i::wowDepth, 10.0f }, { i::flutterDepth, 8.0f },
                         { i::delayMode, (float) kFeedback }, { i::delayTimeL, 340.0f }, { i::delayTimeR, 460.0f },
                         { i::delayFeedback, 48.0f }, { i::delayWet, 32.0f }, { i::delayLP, 3800.0f } } },
    };
}
} // namespace ofx::tapesim
