#include "AmpPresets.h"

#include "AmpIds.h"

namespace ofx::amp
{
std::vector<core::FactoryPreset> makeFactoryPresets()
{
    namespace i = ids;
    auto v = [] (int x) { return (float) x; };
    return {
        { "Default", {} },
        { "Glass Clean",
          { { i::channel, v (kClean) }, { i::gain, 3.5f }, { i::treble, 6.5f }, { i::mid, 4.5f }, { i::presence, 5.5f },
            { i::sag, 20.0f }, { i::bright, 1.0f }, { i::cabinet, v (kCabOpen1x12) }, { i::micPosition, 30.0f } } },
        { "Chime Funk",
          { { i::channel, v (kClean) }, { i::gain, 4.5f }, { i::treble, 6.0f }, { i::bass, 4.0f }, { i::compOn, 1.0f },
            { i::compAmount, 55.0f }, { i::bright, 1.0f }, { i::cabinet, v (kCabCombo2x10) }, { i::sag, 15.0f } } },
        { "Edge of Breakup",
          { { i::channel, v (kClean) }, { i::gain, 7.0f }, { i::mid, 5.5f }, { i::treble, 5.5f }, { i::sag, 45.0f },
            { i::cabinet, v (kCabCombo2x10) }, { i::micPosition, 40.0f } } },
        { "Blues Push",
          { { i::channel, v (kCrunch) }, { i::gain, 4.0f }, { i::pedal, v (kPedalOverdrive) }, { i::pedalDrive, 30.0f },
            { i::pedalTone, 55.0f }, { i::pedalLevel, -2.0f }, { i::sag, 50.0f }, { i::cabinet, v (kCabCombo2x10) } } },
        { "Crunch Rhythm",
          { { i::channel, v (kCrunch) }, { i::gain, 5.5f }, { i::bass, 5.5f }, { i::mid, 6.0f }, { i::treble, 5.5f },
            { i::cabinet, v (kCabClosed4x12) } } },
        { "Singing Lead",
          { { i::channel, v (kLead) }, { i::gain, 6.5f }, { i::mid, 6.5f }, { i::presence, 5.0f }, { i::pedal, v (kPedalBoost) },
            { i::pedalDrive, 30.0f }, { i::compOn, 1.0f }, { i::compAmount, 30.0f }, { i::cabinet, v (kCabClosed4x12) },
            { i::micDistance, 25.0f } } },
        { "Tight Metal",
          { { i::channel, v (kLead) }, { i::gain, 8.5f }, { i::bass, 6.0f }, { i::mid, 3.5f }, { i::treble, 6.0f },
            { i::presence, 6.0f }, { i::gateOn, 1.0f }, { i::gateThreshold, -52.0f }, { i::sag, 10.0f },
            { i::cabinet, v (kCabClosed4x12) }, { i::micPosition, 20.0f }, { i::quality, v (kQuality8x) } } },
        { "Slow Burn",
          { { i::channel, v (kLead) }, { i::gain, 6.0f }, { i::master, 7.0f }, { i::sag, 70.0f }, { i::bass, 6.0f },
            { i::cabinet, v (kCabClosed4x12) }, { i::micDistance, 35.0f } } },
        { "Fuzz Furnace",
          { { i::channel, v (kCrunch) }, { i::gain, 3.0f }, { i::pedal, v (kPedalFuzz) }, { i::pedalDrive, 70.0f },
            { i::pedalTone, 45.0f }, { i::pedalLevel, -6.0f }, { i::cabinet, v (kCabOpen1x12) } } },
        { "Auto Wah Groove",
          { { i::channel, v (kClean) }, { i::gain, 4.5f }, { i::wahMode, v (kWahAuto) }, { i::wahPosition, 30.0f },
            { i::wahSens, 65.0f }, { i::compOn, 1.0f }, { i::compAmount, 35.0f }, { i::cabinet, v (kCabCombo2x10) } } },
        { "Pedal Wah Solo",
          { { i::channel, v (kCrunch) }, { i::gain, 6.0f }, { i::wahMode, v (kWahPedal) }, { i::wahPosition, 45.0f },
            { i::cabinet, v (kCabClosed4x12) } } },
        { "Bass Clean",
          { { i::channel, v (kBassChannel) }, { i::gain, 4.0f }, { i::bass, 6.0f }, { i::mid, 5.0f }, { i::treble, 5.0f },
            { i::compOn, 1.0f }, { i::compAmount, 50.0f }, { i::cabinet, v (kCabBass4x10) }, { i::micPosition, 25.0f } } },
        { "Bass Driven",
          { { i::channel, v (kBassChannel) }, { i::gain, 7.0f }, { i::pedal, v (kPedalOverdrive) }, { i::pedalDrive, 35.0f },
            { i::pedalTone, 40.0f }, { i::compOn, 1.0f }, { i::compAmount, 40.0f }, { i::cabinet, v (kCabBass4x10) } } },
    };
}
} // namespace ofx::amp
