// Officina ADT Sim - DSP engine: up to four doubling voices and a tape-style automatic double tracker. GPLv3.
#pragma once

#include "ADTSimCommon.h"
#include "ADTSimIds.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/dsp/TempoSync.h>

#include <array>

namespace ofx::adtsim
{
struct VoiceParams
{
    bool on = false;
    double gain = 1.0;        ///< linear
    double pan = 0.0;         ///< -1 .. +1
    double delayMs = 20.0;    ///< 0 .. 60
    double detuneCents = 0.0; ///< -50 .. +50
    double depth = 0.0;       ///< 0 .. 1 (time modulation, up to +-3 ms)
    double rate = 0.5;        ///< Hz
    double feedback = 0.0;    ///< 0 .. 0.7
    int octave = kOctaveSame;
};

struct PathParams
{
    double pan = 0.0;
    double driveDb = 0.0;
    bool mute = false, phase = false;
    double level = 1.0;
};

struct Params
{
    int mode = kVoices;
    std::array<VoiceParams, kNumVoices> voices;
    bool directOn = true;
    double directGain = 1.0, directPan = 0.0;
    double eqLowDb = 0.0, eqHighDb = 0.0;
    bool alignDirect = false;
    double outGain = 1.0;

    double adtTimeMs = 20.0;
    double varispeed = 0.0; ///< -0.2 .. +0.2
    int position = kBehind;
    bool lfoOn = false;
    double lfoRate = 0.5;
    int lfoSync = 0, lfoShape = kShapeSine;
    double lfoRangeMs = 1.0;
    double flutter = 0.0, flutterRate = 9.0;
    PathParams src, cpy;
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] = { 0.0, 0.0 };
    double outPeak[2] = { 0.0, 0.0 };
};

/** One doubling voice (stereo): a delay line with optional pitch offset (two cross-faded read taps sweeping
    through the line), slow time modulation and a bounded feedback path. With no pitch offset the voice is
    an exact delayed copy of the input. */
class Voice
{
public:
    static constexpr double kMaxSeconds = 0.1;

    void prepare (double sampleRate);
    void reset() noexcept;
    void process (const VoiceParams& p, double inL, double inR, double& outL, double& outR) noexcept;
    bool isActive() const noexcept { return active; }
    void deactivate() noexcept { active = false; }

private:
    double fs = 44100.0, dSm = 0.0, grainSm = 0.0, sweep = 0.0, modPhase = 0.0;
    std::array<dsp::FractionalDelay, 2> line;
    std::array<util::DcBlocker, 2> dc;
    std::array<double, 2> fbPrev { 0.0, 0.0 };
    double smooth = 0.999;
    bool active = false;
};

class Engine
{
public:
    static constexpr double kAdtMaxSeconds = 0.056;

    /** Latency reported for the given settings (samples). */
    static int latencyFor (int mode, int position, double sampleRate) noexcept
    {
        return mode == kTapeDouble && position == kInFront ? (int) std::lround (kAdtMaxSeconds * sampleRate) : 0;
    }

    void prepare (double sampleRate);
    void reset() noexcept;
    void process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                  BlockMeters& meters);

private:
    void processVoices (const Params& p, double inL, double inR, double& outL, double& outR) noexcept;
    void processAdt (const Params& p, double inL, double inR, double& outL, double& outR) noexcept;

    double fs = 44100.0, smooth = 0.999;
    std::array<Voice, kNumVoices> voices;
    std::array<std::array<dsp::SvfFilter, 2>, 2> shelves; // [channel][low/high]
    double lowLast = 1.0e9, highLast = 1.0e9;
    std::array<dsp::FractionalDelay, 2> alignLine;
    double alignSm = 0.0, alignTarget = 0.0;
    bool firstBlock = true;

    // tape ADT
    std::array<dsp::FractionalDelay, 2> adtLine;
    dsp::Lfo lfo, flutterLfo;
    double copyBaseSm = 0.0, copyBaseTarget = 0.0;
    int adtMaxSamples = 0;
};
} // namespace ofx::adtsim
