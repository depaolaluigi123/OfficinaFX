// OfficinaFX Rig Chain - table of the pedal types and of their knobs. GPLv3.
#include "PedalDefs.h"

#include <ofx/rig/KnobLaws.h>

#include <algorithm>
#include <cmath>

namespace ofx::rigchain
{
namespace
{
constexpr KnobDef lin (const char* label, float lo, float hi, float defValue, const char* unit = "")
{
    return { label, lo, hi, Law::Linear, (defValue - lo) / (hi - lo), unit, "" };
}
constexpr KnobDef ten (const char* label, float def01 = 0.5f) { return { label, 0.0f, 10.0f, Law::Linear, def01, "", "" }; }
/** 0..10 inside, shown as the dB value of the amp knobs (-20..+20 dB, 0 dB at 5). */
constexpr const char* kBipolar = "bipolar dB";
constexpr KnobDef tenDb (const char* label) { return { label, 0.0f, 10.0f, Law::Linear, 0.5f, kBipolar, "" }; }
constexpr KnobDef pct (const char* label, float def01 = 0.5f) { return { label, 0.0f, 100.0f, Law::Linear, def01, "%", "" }; }
constexpr KnobDef logk (const char* label, float lo, float hi, float def01, const char* unit)
{
    return { label, lo, hi, Law::Log, def01, unit, "" };
}
constexpr KnobDef steps (const char* label, const char* names, int count, int defIndex)
{
    return { label, 0.0f, (float) (count - 1), Law::Steps, (float) defIndex / (float) (count - 1), "", names };
}

/** A step knob where 0.5, what a knob holds before the pedal is inserted, means the last step (the Input of the synth). */
constexpr const char* kUntouchedLast = "untouched is the last step";
constexpr KnobDef untouchedLast (KnobDef d)
{
    d.unit = kUntouchedLast;
    return d;
}
constexpr KnobDef db (const char* label, float range) { return lin (label, -range, range, 0.0f, "dB"); }
constexpr const char* kNotes = "C|C#|D|D#|E|F|F#|G|G#|A|A#|B";
constexpr const char* kTremoloSync = "Off|1/2|1/4|1/8|1/8T|1/16";
constexpr const char* kCharacters = "Digital|Analog Drive|Tape Tone|Analog BBD|LoFi";
constexpr const char* kDelaySync = "Off|1/2|1/4|1/4D|1/8|1/8D|1/8T|1/16";
/** The subdivisions of the Delay: the list of the delay plugin (straight, dotted, triplet of each value). */
constexpr const char* kDivisions = "1/64|1/64 dotted|1/64 triplet|1/32|1/32 dotted|1/32 triplet|1/16|1/16 dotted|1/16 triplet|1/8|1/8 dotted|1/8 triplet|1/4|1/4 dotted|1/4 triplet|1/2|1/2 dotted|1/2 triplet|1/1|1/1 dotted|1/1 triplet|2 bars|2 bars dotted|2 bars triplet|4 bars|4 bars dotted|4 bars triplet|8 bars|8 bars dotted|8 bars triplet";
constexpr const char* kStepRates = "1/4|1/8|1/8T|1/16|1/32";

PedalInfo sliderEq (const char* name)
{
    static constexpr const char* gains[eq::kBands] = { "Gain 1", "Gain 2", "Gain 3", "Gain 4", "Gain 5", "Gain 6", "Gain 7", "Gain 8", "Gain 9", "Gain 10" };
    static constexpr const char* freqs[eq::kBands] = { "Freq 1", "Freq 2", "Freq 3", "Freq 4", "Freq 5", "Freq 6", "Freq 7", "Freq 8", "Freq 9", "Freq 10" };
    constexpr const char* ranges = "6|12|18|24|30|36|42|48";
    PedalInfo info { name, Category::Filter, 24, {} };
    for (int b = 0; b < eq::kBands; ++b)
    {
        info.knobs[eq::kGain + b] = db (gains[b], (float) eq::kSpan);
        info.knobs[eq::kFreq + b] = { freqs[b], 20.0f, 20000.0f, Law::AutoHz, 0.0f, "Hz", "" };
    }
    info.knobs[eq::kLevel] = db ("Level", (float) eq::kSpan);
    info.knobs[eq::kCount] = steps ("Bands", "3|4|5|6|7|8|9|10", 8, 4);
    info.knobs[eq::kRange] = steps ("Band range", ranges, 8, 1);
    info.knobs[eq::kLevelRange] = steps ("Level range", ranges, 8, 1);
    return info;
}

const PedalInfo kTable[kNumPedalTypes] = {
    { "Empty", Category::None, 0, {} },
    { "Tuner", Category::Utility, 2, { lin ("Reference", 430.0f, 450.0f, 440.0f, "Hz"), steps ("Mute", "Off|On", 2, 0) } },
    { "Noise Gate", Category::Dynamics, 2, { lin ("Threshold", -80.0f, -20.0f, -55.0f, "dB"), logk ("Release", 20.0f, 500.0f, 0.5f, "ms") } },
    { "Compressor", Category::Dynamics, 4, { ten ("Sustain"), logk ("Attack", 1.0f, 50.0f, 0.5f, "ms"), ten ("Tone"), ten ("Level") } },
    { "Boost", Category::Drive, 2, { lin ("Boost", 0.0f, 24.0f, 6.0f, "dB"), ten ("Tone") } },
    { "Overdrive", Category::Drive, 3, { ten ("Drive"), ten ("Tone"), ten ("Level") } },
    { "Distortion", Category::Drive, 4, { ten ("Drive"), ten ("Contour"), ten ("Tone"), ten ("Level") } },
    { "Fuzz", Category::Drive, 3, { ten ("Fuzz"), ten ("Tone"), ten ("Level") } },
    { "Wah", Category::Filter, 5, { steps ("Mode", "Manual|Auto|LFO", 3, 0), pct ("Position"), ten ("Sens/Rate"), ten ("Resonance"),
                                    steps ("Voice", "Modern|Vintage", 2, 0) } },
    { "Octaver", Category::Pitch, 6, { steps ("Mode", "Mono|Poly", 2, 0), ten ("Oct -1"), ten ("Oct -2", 0.25f), ten ("Direct"),
                                       ten ("Oct +1", 0.0f), ten ("Oct +2", 0.0f) } },
    { "Equalizer", Category::Filter, 5, { lin ("Low", -15.0f, 15.0f, 0.0f, "dB"), lin ("Mid", -15.0f, 15.0f, 0.0f, "dB"),
                                               logk ("Mid Freq", 200.0f, 4000.0f, 0.5f, "Hz"), lin ("High", -15.0f, 15.0f, 0.0f, "dB"),
                                               lin ("Level", -15.0f, 15.0f, 0.0f, "dB") } },
    { "Chorus", Category::Modulation, 4, { logk ("Rate", 0.1f, 5.0f, 0.5f, "Hz"), pct ("Depth"), ten ("Tone"), pct ("Mix") } },
    { "Flanger", Category::Modulation, 5, { logk ("Rate", 0.05f, 5.0f, 0.4f, "Hz"), pct ("Depth"), pct ("Manual", 0.4f), pct ("Feedback"), pct ("Mix") } },
    { "Phaser", Category::Modulation, 5, { logk ("Rate", 0.05f, 6.0f, 0.5f, "Hz"), pct ("Depth", 0.7f), pct ("Feedback", 0.4f),
                                           steps ("Stages", "2|4|6|8", 4, 1), pct ("Mix") } },
    { "Vibe", Category::Modulation, 4, { logk ("Speed", 0.5f, 10.0f, 0.5f, "Hz"), pct ("Intensity", 0.7f), steps ("Mode", "Chorus|Vibrato", 2, 0), ten ("Level") } },
    { "Vibrato", Category::Modulation, 3, { logk ("Rate", 0.5f, 10.0f, 0.6f, "Hz"), pct ("Depth", 0.4f), steps ("Shape", "Sine|Triangle", 2, 0) } },
    { "Tremolo", Category::Modulation, 5, { logk ("Rate", 0.5f, 15.0f, 0.65f, "Hz"), pct ("Depth", 0.6f), steps ("Shape", "Sine|Triangle|Square", 3, 0),
                                            steps ("Sync", "Off|1/2|1/4|1/8|1/8T|1/16", 6, 0), pct ("Stereo", 0.0f) } },
    { "Delay", Category::Time, 22, { logk ("Time", 20.0f, 2000.0f, 0.65f, "ms"), steps ("Sync", "Tap|Host", 2, 0),
                                     pct ("Feedback", 0.35f), ten ("Tone"), pct ("Mix", 0.35f),
                                     steps ("Mode", "Single|Ping-pong|Tape Echo|Drum Echo|Diffuse|Oil Can", 6, 0),
                                     steps ("Division", kDivisions, 30, 12),
                                     steps ("Character", kCharacters, 5, 0), steps ("Reverse", "Off|On", 2, 0),
                                     steps ("Modulation", "Off|On", 2, 0), logk ("Mod Rate", 0.05f, 10.0f, 0.4346f, "Hz"),
                                     lin ("Mod Depth", 0.0f, 10.0f, 2.0f, "ms"),
                                     steps ("Record Head", "Short|Long", 2, 0),
                                     pct ("Volume 1", 1.0f), pct ("Volume 2", 0.8f), pct ("Volume 3", 0.65f), pct ("Volume 4", 0.5f),
                                     lin ("Pan 1", -100.0f, 100.0f, -50.0f, "%"), lin ("Pan 2", -100.0f, 100.0f, 50.0f, "%"),
                                     lin ("Pan 3", -100.0f, 100.0f, -50.0f, "%"), lin ("Pan 4", -100.0f, 100.0f, 50.0f, "%"),
                                     steps ("Mono", "Off|On", 2, 0) } },
    { "Reverb", Category::Time, 4, { steps ("Type", "Spring|Room|Plate Bright|Plate Neutral|Plate Warm|Plate Dark|Hall|Bloom|Vintage Digital|Chamber|Ambience|Church|Gated|Non-linear|Reverse", 15, 0),
                                     ten ("Decay"), ten ("Tone"), pct ("Mix", 0.3f) } },
    { "NAM Pedal", Category::Nam, 5, { ten ("Gain"), tenDb ("Bass"), tenDb ("Mid"), tenDb ("Treble"), tenDb ("Level") } },
    // Dynamics
    { "Limiter", Category::Dynamics, 3, { lin ("Threshold", -40.0f, 0.0f, -12.0f, "dB"), logk ("Release", 20.0f, 1000.0f, 0.4f, "ms"), db ("Output", 12.0f) } },
    { "Multiband Comp", Category::Dynamics, 4, { pct ("Low"), pct ("Mid"), pct ("High"), db ("Output", 12.0f) } },
    { "Swell", Category::Dynamics, 3, { logk ("Attack", 20.0f, 3000.0f, 0.6f, "ms"), ten ("Sensitivity"), pct ("Depth", 1.0f) } },
    { "Volume", Category::Dynamics, 3, { pct ("Volume", 1.0f), lin ("Minimum", -80.0f, 0.0f, -80.0f, "dB"), steps ("Taper", "Audio|Linear", 2, 0) } },
    { "Transient", Category::Dynamics, 3, { db ("Attack", 12.0f), db ("Sustain", 12.0f), db ("Output", 12.0f) } },
    { "Noise Reducer", Category::Dynamics, 2, { lin ("Threshold", -80.0f, -20.0f, -55.0f, "dB"), pct ("Amount") } },
    // Drive
    { "Treble Booster", Category::Drive, 4, { ten ("Boost", 0.4f), ten ("Range"), ten ("Level"),
                                              steps ("Type", "Standard|OC44 (Germanium)|OC71 (Germanium)|BC108 (Silicon)|JFET (Silicon)|MOSFET (Silicon)", 6, 0) } },
    { "High Gain", Category::Drive, 6, { ten ("Drive"), db ("Low", 15.0f), db ("Mid", 15.0f), logk ("Mid Freq", 250.0f, 2500.0f, 0.45f, "Hz"),
                                         db ("High", 15.0f), ten ("Level") } },
    { "Bass Drive", Category::Drive, 5, { ten ("Drive"), pct ("Blend"), db ("Low", 15.0f), db ("High", 15.0f), ten ("Level") } },
    { "Octave Fuzz", Category::Drive, 4, { ten ("Fuzz"), pct ("Octave", 0.7f), ten ("Tone"), ten ("Level") } },
    { "Preamp", Category::Drive, 6, { ten ("Drive", 0.3f), db ("Bass", 15.0f), db ("Mid", 15.0f), db ("Treble", 15.0f),
                                      steps ("Speaker", "Off|On", 2, 0), ten ("Level") } },
    { "Bit Crusher", Category::Drive, 4, { lin ("Bits", 2.0f, 16.0f, 8.0f), logk ("Rate", 500.0f, 48000.0f, 0.696f, "Hz"), ten ("Tone", 0.8f), pct ("Mix", 1.0f) } },
    { "Tape", Category::Drive, 5, { ten ("Drive"), pct ("Wow", 0.2f), ten ("Tone"), pct ("Age", 0.3f), ten ("Level") } },
    { "Feedback", Category::Drive, 5, { ten ("Drive", 0.4f), pct ("Feedback"), steps ("Pitch", "Unison|Octave|Fifth", 3, 0), ten ("Tone", 0.6f), ten ("Level") } },
    // Filter & EQ
    { "Envelope Filter", Category::Filter, 6, { steps ("Mode", "Low-pass|Band-pass|High-pass", 3, 0), steps ("Direction", "Up|Down", 2, 0), ten ("Sensitivity"),
                                               logk ("Frequency", 80.0f, 2000.0f, 0.5f, "Hz"), ten ("Resonance"), pct ("Mix", 1.0f) } },
    { "Vowel Filter", Category::Filter, 4, { pct ("Vowel"), steps ("Mode", "Manual|Auto|LFO", 3, 0), ten ("Sens/Rate"), pct ("Mix", 0.8f) } },
    { "Step Filter", Category::Filter, 6, { steps ("Pattern", "Up|Down|Up-Down|Random|Pulse", 5, 0), steps ("Rate", kStepRates, 5, 1),
                                           logk ("Frequency", 100.0f, 2000.0f, 0.5f, "Hz"), pct ("Range", 0.7f), ten ("Resonance"), pct ("Mix", 1.0f) } },
    { "Graphic EQ", Category::Filter, 6, { db ("100", 15.0f), db ("200", 15.0f), db ("400", 15.0f), db ("800", 15.0f), db ("1.6k", 15.0f), db ("3.2k", 15.0f) } },
    { "Parametric EQ", Category::Filter, 6, { logk ("Freq 1", 40.0f, 1000.0f, 0.5f, "Hz"), db ("Gain 1", 15.0f), logk ("Freq 2", 400.0f, 10000.0f, 0.5f, "Hz"),
                                             db ("Gain 2", 15.0f), ten ("Width"), db ("Level", 15.0f) } },
    { "Acoustic Sim", Category::Filter, 4, { steps ("Body", "Large|Small|12-string", 3, 0), ten ("Body Level"), ten ("Top"), ten ("Level") } },
    // Pitch
    { "Pitch Shifter", Category::Pitch, 4, { lin ("Semitones", -24.0f, 24.0f, 12.0f, "st"), lin ("Fine", -50.0f, 50.0f, 0.0f, "ct"), pct ("Mix"), ten ("Tone", 0.7f) } },
    { "Harmonizer", Category::Pitch, 5, { steps ("Key", kNotes, 12, 0), steps ("Scale", "Major|Minor|Pentatonic|Harm. minor", 4, 0),
                                          steps ("Interval", "-Oct|-6th|-5th|-4th|-3rd|+3rd|+4th|+5th|+6th|+Oct", 10, 5), pct ("Mix"), ten ("Tone", 0.7f) } },
    { "Resonator", Category::Pitch, 5, { steps ("Root", kNotes, 12, 0), steps ("Chord", "Unison|5th|Major|Minor|Sus4|7th", 6, 2),
                                         ten ("Decay"), ten ("Tone"), pct ("Mix", 0.4f) } },
    { "Guitar Synth", Category::Pitch, 21, { pct ("Sub", 0.4f), pct ("Octave", 0.0f), pct ("Voice", 0.7f), logk ("Filter", 60.0f, 12000.0f, 0.704f, "Hz"),
                                             ten ("Sensitivity", 0.3f), pct ("Mix", 0.6f), pct ("Detune", 0.2f), pct ("Shape", 0.0f),
                                             ten ("Resonance", 0.15f), logk ("Attack", 1.0f, 2000.0f, 0.212f, "ms"), pct ("Sustain", 0.3f),
                                             logk ("Release", 10.0f, 3000.0f, 0.475f, "ms"), lin ("Glide", 0.0f, 500.0f, 10.0f, "ms"),
                                             logk ("LFO Rate", 0.05f, 12.0f, 0.84f, "Hz"), pct ("LFO Depth", 0.0f),
                                             steps ("Wave", "Sine|Triangle|Saw|Square|Pulse|Organ|Bell|Breath", 8, 1),
                                             steps ("Sub wave", "Sine|Triangle|Saw|Square", 4, 0),
                                             steps ("Filter type", "Low-pass 12|Low-pass 24|Band-pass|High-pass", 4, 0),
                                             steps ("LFO target", "Pitch|Filter|Shape|Volume", 4, 0),
                                             steps ("Mode", "Mono|Poly", 2, 0),
                                             untouchedLast (steps ("Input", "Guitar|Bass", 2, 0)) } },
    // Modulation
        { "Rotary", Category::Modulation, 10, { steps ("Speed", "Brake|Slow|Fast", 3, 1),
                                            logk ("Slow", 0.2f, 2.0f, 0.6020600f, "Hz"), logk ("Fast", 3.0f, 10.0f, 0.6673699f, "Hz"),
                                            logk ("Spin up", 0.05f, 5.0f, 0.3890756f, "s"), logk ("Spin down", 0.05f, 5.0f, 0.3890756f, "s"),
                                            lin ("Doppler", 0.0f, 200.0f, 100.0f, "%"),
                                            ten ("Drive", 0.2f), pct ("Balance"), pct ("Distance", 0.3f), pct ("Mix", 1.0f) } },
    { "Ring Modulator", Category::Modulation, 5, { logk ("Frequency", 20.0f, 4000.0f, 0.511f, "Hz"), ten ("Tone", 0.8f), logk ("LFO Rate", 0.05f, 10.0f, 0.5f, "Hz"),
                                                   pct ("LFO Depth", 0.0f), pct ("Mix") } },
    { "Doubler", Category::Modulation, 5, { lin ("Detune", 0.0f, 25.0f, 8.0f, "ct"), lin ("Delay", 5.0f, 100.0f, 15.0f, "ms"), pct ("Feedback", 0.0f),
                                            pct ("Stereo"), pct ("Mix") } },
    { "Auto Pan", Category::Modulation, 4, { logk ("Rate", 0.05f, 20.0f, 0.5f, "Hz"), steps ("Sync", kTremoloSync, 6, 0),
                                             steps ("Shape", "Sine|Triangle|Square", 3, 0), pct ("Width") } },
    { "Ensemble", Category::Modulation, 5, { logk ("Speed", 0.3f, 3.0f, 0.45f, "Hz"), pct ("Depth"), steps ("Voices", "3|6", 2, 0), ten ("Tone", 0.6f), pct ("Mix") } },
    { "Slicer", Category::Modulation, 5, { steps ("Pattern", "1|2|3|4|5|6|7|8", 8, 0), steps ("Rate", kStepRates, 5, 3), pct ("Depth", 1.0f),
                                           pct ("Length", 0.6f), ten ("Smooth", 0.3f) } },
    { "Stereo Widener", Category::Modulation, 3, { pct ("Width"), pct ("Spread", 0.3f), logk ("Low Cut", 50.0f, 1000.0f, 0.5f, "Hz") } },
    // Time
    { "Multi Delay", Category::Time, 8, { logk ("Time", 50.0f, 2000.0f, 0.6f, "ms"), steps ("Sync", kDelaySync, 8, 0), steps ("Taps", "2|3|4|6", 4, 2),
                                          steps ("Pattern", "Even|Dotted|Rising", 3, 0), pct ("Feedback", 0.3f), pct ("Mix", 0.35f), steps ("Character", kCharacters, 5, 0), steps ("Ping-pong", "Off|On", 2, 0) } },
    { "Pitch Delay", Category::Time, 6, { logk ("Time", 50.0f, 2000.0f, 0.55f, "ms"), steps ("Sync", kDelaySync, 8, 0), lin ("Semitones", -12.0f, 12.0f, 12.0f, "st"),
                                          pct ("Feedback", 0.35f), ten ("Tone", 0.6f), pct ("Mix", 0.35f) } },
    { "Shimmer", Category::Time, 5, { ten ("Decay"), pct ("Shimmer", 0.4f), steps ("Pitch", "+5th|+Oct|+2 Oct", 3, 1), ten ("Tone"), pct ("Mix", 0.3f) } },
    { "Stutter", Category::Time, 5, { steps ("Length", kStepRates, 5, 1), steps ("Every", "1 bar|1/2|1/4", 3, 1), pct ("Decay", 0.2f),
                                      steps ("Direction", "Forward|Reverse", 2, 0), pct ("Mix", 1.0f) } },
    // Drive, added later
    { "Clear Drive", Category::Drive, 3, { ten ("Gain", 0.35f), ten ("Treble"), ten ("Level") } },
    { "Raw Drive", Category::Drive, 4, { ten ("Drive"), ten ("Tone"), steps ("Voice", "Warm|Bright", 2, 0), ten ("Level") } },
    { "Raw Distortion", Category::Drive, 4, { ten ("Drive"), logk ("Focus", 300.0f, 4000.0f, 0.5016f, "Hz"), pct ("Amount", 0.7f), ten ("Level") } },
    { "Sustain Fuzz", Category::Drive, 4, { ten ("Sustain", 0.6f), ten ("Tone"), ten ("Level"),
                                            steps ("Version", "Delta '70|Aries '73|Classic '78|East '94", 4, 2) } },
    // Filter, added later
    sliderEq ("Guitar EQ"),
    sliderEq ("Bass EQ"),
    // Drive, added later
    { "Transistor Fuzz", Category::Drive, 5, { ten ("Fuzz"), ten ("Bias"), ten ("Tone"), ten ("Level"),
                                               steps ("Type", "AC128 (Germanium)|NKT275 (Germanium)|OC75 (Germanium)|BC108 (Silicon)|BC109 (Silicon)|2N3904 (Silicon)", 6, 0) } },
    { "Tube Overdrive", Category::Drive, 6, { ten ("Drive"), db ("Bass", 12.0f), db ("Treble", 12.0f), ten ("Bias"), ten ("Level"),
                                              steps ("Tube", "12AX7|12AT7|12AY7|12AU7|5751|6SN7", 6, 0) } },
    { "Multiband Delay", Category::Time, 15, { logk ("Time", 20.0f, 2000.0f, 0.6366f, "ms"), pct ("Feedback", 0.3f), lin ("Level", -24.0f, 12.0f, 0.0f, "dB"),
                                               logk ("Time", 20.0f, 2000.0f, 0.5485f, "ms"), pct ("Feedback", 0.3f), lin ("Level", -24.0f, 12.0f, 0.0f, "dB"),
                                               logk ("Time", 20.0f, 2000.0f, 0.3979f, "ms"), pct ("Feedback", 0.3f), lin ("Level", -24.0f, 12.0f, 0.0f, "dB"),
                                               pct ("Mix", 0.35f), steps ("Sync", kDelaySync, 8, 0), steps ("Sync", kDelaySync, 8, 0),
                                               steps ("Sync", kDelaySync, 8, 0), steps ("Character", kCharacters, 5, 0),
                                               steps ("Ping-pong", "Off|On", 2, 0) } },
};

/** AutoHz: the lowest positions are "Auto". */
constexpr float kAutoEnd = 0.005f, kFirstHz = 0.01f;
} // namespace

const PedalInfo& pedalInfo (int type) noexcept
{
    return kTable[type > 0 && type < kNumPedalTypes ? type : 0];
}

juce::StringArray stepNames (const KnobDef& d)
{
    return juce::StringArray::fromTokens (d.steps, "|", "");
}

int stepIndex (const KnobDef& d, float k01) noexcept
{
    if (k01 == 0.5f && juce::String (d.unit) == kUntouchedLast)
        return (int) d.max;
    return (int) std::ceil (juce::jlimit (0.0f, 1.0f, k01) * d.max - 0.5f);
}

float knobValue (const KnobDef& d, float k01) noexcept
{
    const float k = std::isfinite (k01) ? juce::jlimit (0.0f, 1.0f, k01) : d.def;
    if (d.law == Law::Steps)
        return (float) stepIndex (d, k);
    if (d.law == Law::Log)
        return d.min * std::pow (d.max / d.min, k);
    if (d.law == Law::AutoHz)
        return k < kAutoEnd ? 0.0f : d.min * std::pow (d.max / d.min, juce::jlimit (0.0f, 1.0f, (k - kFirstHz) / (1.0f - kFirstHz)));
    return d.min + k * (d.max - d.min);
}

float knobPosition (const KnobDef& d, float value) noexcept
{
    if (d.law == Law::AutoHz)
        return value <= 0.0f ? 0.0f
                             : kFirstHz + (1.0f - kFirstHz) * std::log (juce::jlimit (d.min, d.max, value) / d.min) / std::log (d.max / d.min);
    const float v = juce::jlimit (d.min, d.max, value);
    if (d.law == Law::Log)
        return std::log (v / d.min) / std::log (d.max / d.min);
    return (v - d.min) / (d.max - d.min);
}

juce::String knobText (const KnobDef& d, float k01)
{
    if (d.law == Law::Steps)
        return stepNames (d)[stepIndex (d, k01)];
    const float v = knobValue (d, k01);
    if (d.law == Law::AutoHz && v <= 0.0f)
        return "Auto";
    const juce::String unit (d.unit);
    if (unit == kBipolar)
        return rig::formatDb (rig::bipolarDb (v));
    const int decimals = unit == "%" || unit == "st" || unit == "ct" || std::abs (v) >= 100.0f ? 0 : (d.law == Law::Log && v < 1.0f ? 2 : 1);
    if (juce::String (d.label) == "Bits")
        return juce::String (juce::roundToInt (v));
    auto text = decimals == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals);
    return unit.isEmpty() ? text : unit == "%" ? text + unit : text + " " + unit;
}

bool parseKnob (const KnobDef& d, const juce::String& typed, const juce::StringArray& names, float& k01)
{
    const auto t = typed.trim().toLowerCase();
    if (d.law == Law::Steps)
    {
        for (const auto& list : { names, stepNames (d) })
            for (int i = 0; i < list.size(); ++i)
                if (t == list[i].toLowerCase())
                {
                    k01 = (float) i / d.max;
                    return true;
                }
        return false;
    }
    if (d.law == Law::AutoHz && t == "auto")
    {
        k01 = 0.0f;
        return true;
    }
    const auto number = t.replaceCharacter (',', '.');
    if (number.isEmpty() || ! juce::String ("+-.0123456789").containsChar (number[0]) || ! number.containsAnyOf ("0123456789"))
        return false;
    double v = number.getDoubleValue();
    const auto suffix = number.trimCharactersAtStart ("+-.0123456789 ");
    const juce::String unit (d.unit);
    if ((unit == "ms" && suffix == "s") || (unit == "Hz" && suffix.startsWithChar ('k')))
        v *= 1000.0;
    if (unit == kBipolar)
        v = 5.0 + v / 4.0; // the inverse of rig::bipolarDb()
    k01 = knobPosition (d, juce::jlimit (d.min, d.max, (float) v));
    return true;
}

namespace eq
{
double defaultHz (bool bass, int count, int band) noexcept
{
    static constexpr double guitar[8][kBands] = {
        { 200, 800, 3200 },
        { 100, 400, 1600, 6400 },
        { 100, 250, 800, 2000, 6400 },
        { 100, 200, 400, 800, 1600, 3200 },
        { 100, 200, 400, 800, 1600, 3200, 6400 },
        { 60, 100, 200, 400, 800, 1600, 3200, 6400 },
        { 60, 120, 200, 400, 800, 1600, 3200, 6400, 12800 },
        { 30, 60, 120, 200, 400, 800, 1600, 3200, 6400, 12800 },
    };
    static constexpr double low[8][kBands] = {
        { 60, 500, 4500 },
        { 50, 400, 800, 4500 },
        { 50, 120, 400, 800, 4500 },
        { 50, 120, 400, 500, 800, 4500 },
        { 50, 120, 400, 500, 800, 4500, 10000 },
        { 30, 50, 120, 400, 500, 800, 4500, 10000 },
        { 30, 50, 120, 250, 400, 500, 800, 4500, 10000 },
        { 30, 50, 120, 250, 400, 500, 800, 2000, 4500, 10000 },
    };
    const int n = std::clamp (count, kMinBands, kBands);
    const int row = n - kMinBands, column = std::clamp (band, 0, n - 1);
    return bass ? low[row][column] : guitar[row][column];
}

double bandQ (const double* hz, int count, int band) noexcept
{
    double below = 0.0, above = 0.0; // octaves to the nearest neighbour on each side
    for (int i = 0; i < count; ++i)
    {
        if (i == band)
            continue;
        const double octaves = std::log2 (hz[i] / hz[band]);
        const double d = std::max (0.05, std::abs (octaves));
        double& side = octaves < 0.0 ? below : above;
        if (side == 0.0 || d < side)
            side = d;
    }
    double width = below > 0.0 && above > 0.0 ? 2.0 * below * above / (below + above) : std::max (below, above);
    width = 1.1 * std::clamp (width, 0.3, 2.0);
    const double r = std::pow (2.0, width);
    return std::sqrt (r) / (r - 1.0);
}

Settings read (bool bass, const float* k) noexcept
{
    const auto& info = pedalInfo (bass ? BassEq : GuitarEq);
    Settings s;
    s.bands = kMinBands + stepIndex (info.knobs[kCount], k[kCount]);
    s.range = 6.0 * (1 + stepIndex (info.knobs[kRange], k[kRange]));
    s.levelRange = 6.0 * (1 + stepIndex (info.knobs[kLevelRange], k[kLevelRange]));
    s.level = std::clamp (gainDb (k[kLevel]), -s.levelRange, s.levelRange);
    for (int b = 0; b < kBands; ++b)
    {
        const double chosen = knobValue (info.knobs[kFreq + b], k[kFreq + b]);
        s.hz[b] = chosen > 0.0 ? chosen : defaultHz (bass, s.bands, b);
        s.gain[b] = b < s.bands ? std::clamp (gainDb (k[kGain + b]), -s.range, s.range) : 0.0;
    }
    return s;
}
} // namespace eq
} // namespace ofx::rigchain
