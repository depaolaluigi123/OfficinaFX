// Officina Flanger - DSP engine: modulated comb filter with bounded, filtered feedback. GPLv3.
#pragma once

#include "FlangerCommon.h"
#include "FlangerIds.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/dsp/TempoSync.h>

#include <array>

namespace ofx::flanger
{
struct Params
{
    double delayMs = 2.0;
    double depth = 0.5; ///< 0 .. 1
    double rate = 0.5;  ///< Hz
    int sync = 0;
    int waveform = kSine;
    double feedback = 0.0; ///< -0.99 .. +0.99
    bool invertMix = false;
    double stereoDegrees = 90.0;
    bool independent = false;
    double rateR = 0.5, depthR = 0.5, feedbackR = 0.0;
    bool filterOn = false;
    int filterType = kLowPass;
    double filterFreq = 5000.0;
    bool tapeMode = false, stop = false;
    double mix = 0.5;
    double gain = 1.0;
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] = { 0.0, 0.0 };
    double outPeak[2] = { 0.0, 0.0 };
};

class Engine
{
public:
    static constexpr double kMaxSeconds = 0.075;

    void prepare (double sampleRate);
    void reset();
    void process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                  BlockMeters& meters);

    /** Multiplier of the centre delay for an LFO value w in -1..1 (also used by the GUI). */
    static double sweepFactor (int waveform, double w, double depth) noexcept;

private:
    struct Chan
    {
        dsp::FractionalDelay line;
        dsp::Lfo lfo;
        dsp::SvfFilter filter;
        util::DcBlocker dc;
        double fbPrev = 0.0, held = 0.0, delaySm = 0.0;
    };

    double fs = 44100.0, smooth = 0.999;
    std::array<Chan, 2> chan;
    double mixSm = 0.5, gainSm = 1.0;
    double filterLast = -1.0;
    int filterTypeLast = -1;
    bool firstBlock = true;
};
} // namespace ofx::flanger