#include "DelayPresets.h"

#include "DelayIds.h"

namespace ofx::delay
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    // Sync choice indexes: 0 = Off, then 1 + 3 * division + modifier (0 straight, 1 dotted, 2 triplet);
    // divisions: 0 = 1/64 ... 3 = 1/8, 4 = 1/4, 5 = 1/2, 6 = 1/1.
    constexpr float kEighthDotted = 1 + 3 * 3 + 1, kQuarter = 1 + 3 * 4, kEighth = 1 + 3 * 3;
    std::vector<core::FactoryPreset> presets;

    presets.push_back ({ "Default", {} });

    presets.push_back ({ "Slapback",
                         { { i::time, 95.0f }, { i::feedback, 12.0f }, { i::mix, 28.0f }, { i::hiPass, 180.0f },
                           { i::loPass, 7500.0f }, { i::character, (float) kAnalog } } });

    presets.push_back ({ "Dotted Eighth Pulse",
                         { { i::sync, kEighthDotted }, { i::feedback, 42.0f }, { i::mix, 30.0f },
                           { i::hiPass, 250.0f }, { i::loPass, 6000.0f }, { i::character, (float) kAnalog },
                           { i::duck, 45.0f }, { i::duckRelease, 250.0f } } });

    presets.push_back ({ "Wide Ping-Pong",
                         { { i::engine, (float) kPingPong }, { i::sync, kQuarter }, { i::feedback, 55.0f },
                           { i::mix, 32.0f }, { i::width, 160.0f }, { i::loPass, 9000.0f }, { i::offset, 1.0f } } });

    presets.push_back ({ "Worn Tape Echo",
                         { { i::time, 420.0f }, { i::feedback, 58.0f }, { i::mix, 34.0f }, { i::hiPass, 140.0f },
                           { i::loPass, 4800.0f }, { i::character, (float) kTape }, { i::modRate, 0.6f },
                           { i::modDepth, 0.5f }, { i::modOn, 1.0f } } });

    presets.push_back ({ "Rhythmic Taps",
                         { { i::engine, (float) kMultiTap }, { i::feedback, 30.0f }, { i::mix, 38.0f },
                           { i::snap, 1.0f }, { i::tapTime (1), 180.0f }, { i::tapTime (2), 360.0f },
                           { i::tapTime (3), 540.0f }, { i::tapTime (4), 720.0f }, { i::tapGain (1), 0.0f },
                           { i::tapGain (2), -4.0f }, { i::tapGain (3), -8.0f }, { i::tapGain (4), -12.0f },
                           { i::tapPan (1), -70.0f }, { i::tapPan (2), 70.0f }, { i::tapPan (3), -35.0f },
                           { i::tapPan (4), 35.0f }, { i::fbTapTime, 900.0f }, { i::fbSource, 3.0f } } });

    presets.push_back ({ "Split Band Space",
                         { { i::engine, (float) kMultiband }, { i::mix, 36.0f }, { i::split1, 250.0f },
                           { i::split2, 2500.0f }, { i::bandTime (1), 520.0f }, { i::bandTime (2), 340.0f },
                           { i::bandTime (3), 190.0f }, { i::bandFeedback (1), 22.0f },
                           { i::bandFeedback (2), 38.0f }, { i::bandFeedback (3), 48.0f },
                           { i::bandCross (2), 60.0f }, { i::bandCross (3), 100.0f },
                           { i::bandModDepth (3), 0.8f }, { i::modOn, 1.0f } } });

    presets.push_back ({ "Crushed Memory",
                         { { i::time, 260.0f }, { i::feedback, 62.0f }, { i::mix, 40.0f }, { i::hiPass, 300.0f },
                           { i::loPass, 3800.0f }, { i::character, (float) kLoFi }, { i::width, 120.0f } } });

    presets.push_back ({ "Four Head Tape",
                         { { i::engine, (float) kTapeEcho }, { i::time, 320.0f }, { i::feedback, 40.0f },
                           { i::mix, 34.0f }, { i::hiPass, 120.0f }, { i::loPass, 6000.0f }, { i::modRate, 0.7f },
                           { i::modDepth, 0.3f }, { i::modOn, 1.0f } } });

    presets.push_back ({ "Magnetic Drum Echo",
                         { { i::engine, (float) kDrumEcho }, { i::time, 300.0f }, { i::feedback, 45.0f },
                           { i::mix, 36.0f }, { i::hiPass, 100.0f }, { i::width, 130.0f },
                           { i::drumRecord, (float) kRecordShort }, // heads at 150, 300, 450 and 600 ms
                           { i::headLevel (1), 100.0f }, { i::headLevel (2), 85.0f }, { i::headLevel (3), 70.0f },
                           { i::headLevel (4), 55.0f }, { i::headPan (1), -60.0f }, { i::headPan (2), 60.0f },
                           { i::headPan (3), -40.0f }, { i::headPan (4), 40.0f } } });

    presets.push_back ({ "Diffuse Wash",
                         { { i::engine, (float) kDiffuse }, { i::time, 520.0f }, { i::feedback, 62.0f },
                           { i::mix, 38.0f }, { i::diffusion, 85.0f }, { i::hiPass, 160.0f }, { i::loPass, 7000.0f },
                           { i::modRate, 0.4f }, { i::modDepth, 1.2f }, { i::width, 130.0f }, { i::modOn, 1.0f } } });

    presets.push_back ({ "Bucket Brigade",
                         { { i::time, 330.0f }, { i::feedback, 48.0f }, { i::mix, 32.0f }, { i::character, (float) kBbd },
                           { i::modRate, 0.8f }, { i::modDepth, 0.4f }, { i::modOn, 1.0f } } });

    presets.push_back ({ "Oil Can Wobble",
                         { { i::engine, (float) kOilCan }, { i::time, 280.0f }, { i::feedback, 42.0f },
                           { i::mix, 38.0f } } });

    (void) kEighth;
    return presets;
}
} // namespace ofx::delay