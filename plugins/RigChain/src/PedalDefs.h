// OfficinaFX Rig Chain - table of the pedal types and of their knobs. GPLv3.
#pragma once

#include <juce_core/juce_core.h>

namespace ofx::rigchain
{
inline constexpr int kMaxKnobs = 26;

/** Values of the `<slot>.type` parameter. The order is part of saved sessions. */
enum PedalType
{
    Empty = 0, Tuner, NoiseGate, Compressor, Boost, Overdrive, Distortion, Fuzz, Wah, Octaver,
    Equalizer, Chorus, Flanger, Phaser, Vibe, Vibrato, Tremolo, Delay, Reverb, NamPedal,
    Limiter, MultiComp, Swell, Volume, Transient, NoiseReducer,
    TrebleBooster, HighGain, BassDrive, OctaveFuzz, Preamp, BitCrusher, TapeSat, Feedbacker,
    EnvFilter, Formant, StepFilter, GraphicEq, ParametricEq, AcousticSim,
    PitchShift, Harmonizer, Resonator, GuitarSynth,
    Rotary, RingMod, Doubler, AutoPan, Ensemble, Slicer, Widener,
    MultiDelay, GrainDelay, Shimmer, Stutter,
    ClearDrive, RawDrive, RawDist, SustainFuzz, GuitarEq, BassEq, TransistorFuzz, TubeDrive,
    MultibandDelay,
    kNumPedalTypes
};

enum class Category { None, Utility, Dynamics, Drive, Filter, Pitch, Modulation, Time, Nam };
enum class Law { Linear, Log, Steps, AutoHz }; ///< AutoHz: position 0 = "Auto" (value 0), the rest min..max log

struct KnobDef
{
    const char* label = "";  ///< translation key suffix and English text
    float min = 0.0f, max = 10.0f;
    Law law = Law::Linear;
    float def = 0.5f;        ///< default position, 0..1
    const char* unit = "";
    const char* steps = "";  ///< Law::Steps: names separated by '|'
};

struct PedalInfo
{
    const char* name = "";
    Category category = Category::None;
    int numKnobs = 0;
    KnobDef knobs[kMaxKnobs];
};

/** Places of a section taken by a pedal of this type (an empty place takes one). */
inline bool isSliderEq (int type) noexcept { return type == GuitarEq || type == BassEq; }
inline int pedalWidth (int type) noexcept { return type == GuitarSynth || type == Rotary || type == Delay || type == MultibandDelay || isSliderEq (type) ? 2 : 1; }
/** A knob with the two positions Off and On: a lit button on the pedal. */
inline bool isSwitch (const KnobDef& d) noexcept { return juce::StringRef (d.steps) == juce::StringRef ("Off|On"); }

// ---- the two equalisers with sliders: k1..k10 band gains, k11..k20 band frequencies, then these
namespace eq
{
inline constexpr int kBands = 10, kMinBands = 3;
inline constexpr int kGain = 0, kFreq = 10, kLevel = 20, kCount = 21, kRange = 22, kLevelRange = 23;
/** Gains and Level are stored in dB over this span, whatever range is chosen. */
inline constexpr double kSpan = 48.0;
inline double gainDb (float k01) noexcept { return ((double) k01 - 0.5) * 2.0 * kSpan; }
inline float gainPosition (double db) noexcept { return (float) (0.5 + db / (2.0 * kSpan)); }
/** Default frequency of band 0..count-1 when `count` (3..10) bands are in use. */
double defaultHz (bool bass, int count, int band) noexcept;
/** Q of a band from the distance to the neighbouring ones. */
double bandQ (const double* hz, int count, int band) noexcept;

struct Settings
{
    int bands = 7;
    double range = 12.0, levelRange = 12.0, level = 0.0; ///< dB, level already limited
    double hz[kBands] = {}, gain[kBands] = {};           ///< Hz in force, dB already limited
};
Settings read (bool bass, const float* knobs) noexcept;
} // namespace eq

/** Out of range types give the Empty entry. */
const PedalInfo& pedalInfo (int type) noexcept;

juce::StringArray stepNames (const KnobDef&);
int stepIndex (const KnobDef&, float k01) noexcept;
/** Real value of a knob at position k01 (for Law::Steps: the step index). */
float knobValue (const KnobDef&, float k01) noexcept;
/** Position 0..1 that gives `value` (inverse of knobValue). */
float knobPosition (const KnobDef&, float value) noexcept;
juce::String knobText (const KnobDef&, float k01);
/** Position for a typed value: a number in the unit of the knob (also "1.5 s", "2k", "3,5"), "Auto", or the
    name of a step (`names`: as shown, in the language of the user). False: the text means nothing. */
bool parseKnob (const KnobDef&, const juce::String& typed, const juce::StringArray& names, float& k01);
} // namespace ofx::rigchain
