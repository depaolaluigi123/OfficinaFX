// Parameter ids of Officina Amp. Stable: they are stored in sessions.
#pragma once

namespace ofx::amp::ids
{
inline constexpr const char* input = "input";
inline constexpr const char* gateOn = "gateOn";
inline constexpr const char* gateThreshold = "gateThreshold";
inline constexpr const char* compOn = "compOn";
inline constexpr const char* compAmount = "compAmount";
inline constexpr const char* wahMode = "wahMode";
inline constexpr const char* wahPosition = "wahPosition";
inline constexpr const char* wahSens = "wahSens";
inline constexpr const char* pedal = "pedal";
inline constexpr const char* pedalDrive = "pedalDrive";
inline constexpr const char* pedalTone = "pedalTone";
inline constexpr const char* pedalLevel = "pedalLevel";
inline constexpr const char* channel = "channel";
inline constexpr const char* gain = "gain";
inline constexpr const char* bass = "bass";
inline constexpr const char* mid = "mid";
inline constexpr const char* treble = "treble";
inline constexpr const char* presence = "presence";
inline constexpr const char* master = "master";
inline constexpr const char* sag = "sag";
inline constexpr const char* bright = "bright";
inline constexpr const char* cabinet = "cabinet";
inline constexpr const char* micPosition = "micPosition";
inline constexpr const char* micDistance = "micDistance";
inline constexpr const char* quality = "quality";
inline constexpr const char* tunerOn = "tunerOn";
inline constexpr const char* output = "output";
} // namespace ofx::amp::ids

namespace ofx::amp
{
/** Property of the value tree state that holds the path of the cabinet impulse response. */
inline constexpr const char* kIrPathProperty = "irPath";

enum Channel
{
    kClean = 0,
    kCrunch,
    kLead,
    kBassChannel,
    kNumChannels
};

enum WahMode
{
    kWahOff = 0,
    kWahPedal,
    kWahAuto,
    kWahMidi
};

enum PedalType
{
    kPedalOff = 0,
    kPedalBoost,
    kPedalOverdrive,
    kPedalFuzz,
    kNumPedals
};

enum CabinetType
{
    kCabOff = 0,
    kCabOpen1x12,
    kCabCombo2x10,
    kCabClosed4x12,
    kCabBass4x10,
    kCabFile,
    kNumCabinets
};

/** Indices of the `quality` choice (oversampling 2x / 4x / 8x). */
enum Quality
{
    kQuality2x = 0,
    kQuality4x,
    kQuality8x,
    kNumQualities
};

/** State of the impulse response file (cabinet "File"). */
enum IrStatus
{
    kIrNone = 0,   ///< no path chosen
    kIrLoading,
    kIrReady,
    kIrMissing     ///< the file is missing or cannot be read: the Closed 4x12 cabinet is used instead
};

enum MeterSlot
{
    kMeterIn = 0,
    kMeterOut
};
} // namespace ofx::amp
