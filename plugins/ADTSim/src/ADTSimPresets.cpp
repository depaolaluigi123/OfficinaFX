#include "ADTSimPresets.h"

#include "ADTSimIds.h"

namespace ofx::adtsim
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    std::vector<core::FactoryPreset> presets;

    presets.push_back ({ "Default", {} });

    presets.push_back ({ "Vocal Thickener",
                         { { i::delay (1), 14.0f }, { i::delay (2), 23.0f }, { i::detune (1), 6.0f },
                           { i::detune (2), -6.0f }, { i::pan (1), -70.0f }, { i::pan (2), 70.0f },
                           { i::gain (1), -6.0f }, { i::gain (2), -6.0f }, { i::eqHigh, -3.0f } } });

    presets.push_back ({ "Wide Quad",
                         { { i::on (3), 1.0f }, { i::on (4), 1.0f }, { i::pan (1), -90.0f }, { i::pan (2), 90.0f },
                           { i::pan (3), -35.0f }, { i::pan (4), 35.0f }, { i::gain (1), -5.0f },
                           { i::gain (2), -5.0f }, { i::gain (3), -7.0f }, { i::gain (4), -7.0f },
                           { i::depth (1), 40.0f }, { i::depth (2), 40.0f }, { i::direct, 1.0f } } });

    presets.push_back ({ "Slap Double",
                         { { i::on (2), 0.0f }, { i::delay (1), 38.0f }, { i::detune (1), 0.0f },
                           { i::pan (1), 35.0f }, { i::gain (1), -4.0f }, { i::depth (1), 8.0f },
                           { i::directPan, -20.0f } } });

    presets.push_back ({ "Octave Shadow",
                         { { i::on (3), 1.0f }, { i::octave (1), (float) kOctaveDown }, { i::gain (1), -9.0f },
                           { i::delay (1), 12.0f }, { i::detune (1), 0.0f }, { i::pan (1), -40.0f },
                           { i::octave (3), (float) kOctaveUp }, { i::gain (3), -16.0f }, { i::delay (3), 9.0f },
                           { i::detune (3), 0.0f }, { i::pan (3), 40.0f }, { i::on (2), 0.0f },
                           { i::eqHigh, -4.0f } } });

    presets.push_back ({ "Tape Double",
                         { { i::mode, (float) kTapeDouble }, { i::adtTime, 22.0f }, { i::lfoOn, 1.0f },
                           { i::lfoRate, 0.35f }, { i::lfoRange, 0.8f }, { i::flutter, 20.0f },
                           { i::cpyLevel, -3.0f } } });

    presets.push_back ({ "Lead-In Double",
                         { { i::mode, (float) kTapeDouble }, { i::position, (float) kInFront }, { i::adtTime, 14.0f },
                           { i::varispeed, -8.0f }, { i::lfoOn, 1.0f }, { i::lfoRate, 0.6f }, { i::lfoRange, 1.4f },
                           { i::srcDrive, 3.0f }, { i::cpyDrive, 5.0f }, { i::srcPan, -45.0f },
                           { i::cpyPan, 45.0f } } });

    presets.push_back ({ "Wobbly Tape Pair",
                         { { i::mode, (float) kTapeDouble }, { i::adtTime, 30.0f }, { i::varispeed, 12.0f },
                           { i::lfoOn, 1.0f }, { i::lfoShape, (float) kShapeSmooth }, { i::lfoRate, 0.9f },
                           { i::lfoRange, 2.5f }, { i::flutter, 55.0f }, { i::flutterRate, 7.0f },
                           { i::cpyDrive, 8.0f }, { i::cpyLevel, -4.0f } } });

    return presets;
}
} // namespace ofx::adtsim