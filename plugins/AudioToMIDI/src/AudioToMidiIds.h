// OfficinaFX - Audio to MIDI: parameter ids (stored in sessions, never rename) and choice indices. GPLv3.
#pragma once

namespace ofx::a2m
{
namespace ids
{
    inline constexpr const char* mode = "mode";
    inline constexpr const char* instrument = "instrument";
    inline constexpr const char* rangeLow = "rangeLow";
    inline constexpr const char* rangeHigh = "rangeHigh";
    inline constexpr const char* response = "response";
    inline constexpr const char* sensitivity = "sensitivity";
    inline constexpr const char* gate = "gate";
    inline constexpr const char* minLength = "minLength";
    inline constexpr const char* retrigger = "retrigger";
    inline constexpr const char* maxNotes = "maxNotes";
    inline constexpr const char* release = "release";
    inline constexpr const char* velocityMode = "velocityMode";
    inline constexpr const char* fixedVelocity = "fixedVelocity";
    inline constexpr const char* velocityCurve = "velocityCurve";
    inline constexpr const char* dynamics = "dynamics";
    inline constexpr const char* octave = "octave";
    inline constexpr const char* semitone = "semitone";
    inline constexpr const char* channel = "channel";
    inline constexpr const char* bend = "bend";
    inline constexpr const char* bendRange = "bendRange";
    inline constexpr const char* quantise = "quantise";
    inline constexpr const char* strength = "strength";
    inline constexpr const char* tuning = "tuning";
    inline constexpr const char* audio = "audio";
    inline constexpr const char* midiTiming = "midiTiming";
} // namespace ids

enum Mode { kMono = 0, kPoly = 1 };
enum Instrument { kGuitar = 0, kBass = 1 };
enum Response { kLive = 0, kStudio = 1 };
enum MidiTiming { kTimingAuto = 0, kTimingStandard = 1, kTimingEarly = 2 };
constexpr int kChannelPerVoice = 16; ///< channel choice index: 0..15 = channel 1..16
constexpr int kVoiceChannels = 6;
constexpr int kRangeAuto = 25;       ///< value of rangeLow / rangeHigh that means the instrument's range
constexpr int kRangeMax = 88;
enum Meter { kMeterIn = 0 };
} // namespace ofx::a2m
