#include "VinylSimPresets.h"

#include "VinylSimIds.h"

namespace ofx::vinylsim
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    return {
        { "Default", {} },
        { "Clean Pressing", { { i::noise, -37.0f }, { i::crackle, -20.0f }, { i::cartridge, 1.0f } } },
        { "Dusty Attic", { { i::turntable, 1.0f }, { i::noise, -18.0f }, { i::crackle, -8.5f }, { i::clicks, -12.0f },
                           { i::clicksDensity, 40.0f }, { i::wowDepth, 8.0f }, { i::flutterDepth, 6.0f }, { i::cartridge, 2.0f } } },
        { "Worn Out", { { i::turntable, 2.0f }, { i::generation, 2.0f }, { i::noise, -10.5f }, { i::crackle, -5.0f },
                        { i::clicks, -6.0f }, { i::scratches, -9.0f }, { i::wowDepth, 20.0f }, { i::flutterDepth, 15.0f },
                        { i::armPosition, 60.0f }, { i::needleQuality, 55.0f } } },
        { "Radio Hum", { { i::hum, -14.0f }, { i::noise, -33.0f }, { i::cableQuality, 60.0f }, { i::ampQuality, 70.0f }, { i::riaaStage, 1.0f } } },
        { "Warped Disc", { { i::turntable, 1.0f }, { i::wowRate, 0.45f }, { i::wowDepth, 45.0f }, { i::flutterDepth, 10.0f }, { i::noise, -28.0f } } },
        { "Dubbed Tape Copy", { { i::generation, 3.0f }, { i::noise, -24.0f }, { i::drive, 20.0f }, { i::phaseDistortion, 30.0f } } },
        { "Noise Bed", { { i::noise, -14.0f }, { i::crackle, -7.0f }, { i::monitor, 1.0f }, { i::duckNoise, 40.0f } } },
    };
}
} // namespace ofx::vinylsim
