// Officina Phaser - DSP engine: allpass notch network with a diffused, delayed, filtered feedback path. GPLv3.
#pragma once

#include "PhaserCommon.h"
#include "PhaserIds.h"

#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Lfo.h>
#include <ofx/dsp/SvfFilter.h>
#include <ofx/dsp/TempoSync.h>

#include <array>
#include <vector>

namespace ofx::phaser
{
struct Params
{
    bool classic = false; ///< true: `stages` first order all-pass stages; false: `notches` second order ones
    int stages = 4;       ///< 2, 4, 6 or 8 (classic)
    int notches = 6;
    double minFreq = 200.0, maxFreq = 4000.0;
    double rate = 0.4;
    int sync = 0;
    int waveform = kSine;
    double depth = 1.0; ///< 0 .. 1
    double feedback = 0.0; ///< -0.99 .. 0.99 (sign already includes invFeedback)
    double fbDelayMs = 0.0, fbDecay = 0.0, fbDensity = 0.0;
    double fbLowCut = 20.0, fbHighCut = 20000.0;
    double stereoDegrees = 90.0;
    double preDelayMs = 0.0;
    int wetMode = kMixMode;
    double mix = 0.5, gain = 1.0;
    bool pause = false, mono = false;
    double sweepHold = -1.0; ///< >= 0 forces the sweep position 0..1 (tests); negative = LFO
};

struct BlockMeters
{
    double inPeak[2] = { 0.0, 0.0 };
    double outPeak[2] = { 0.0, 0.0 };
};

/** First order all-pass, -90 degrees at its corner frequency. */
struct AllPass1
{
    double z = 0.0;
    static double coefficient (double fs, double hz) noexcept
    {
        const double g = std::tan (dsp::kPi * std::min (hz, 0.45 * fs) / fs);
        return (g - 1.0) / (g + 1.0);
    }
    double process (double x, double a) noexcept
    {
        const double y = a * x + z;
        z = dsp::flushTiny (x - a * y);
        return y;
    }
};

class Engine
{
public:
    static constexpr int kMaxNotches = 24;
    static constexpr int kMaxStages = 8;
    static constexpr int kControlInterval = 16;

    void prepare (double sampleRate);
    void reset();
    void process (const Params& p, const dsp::HostTempo& tempo, float* left, float* right, int numSamples,
                  BlockMeters& meters);

    /** Centre frequency of notch k (0-based) for sweep position s in 0..1 (used by the GUI and the tests). */
    static double notchFrequency (double minF, double maxF, int notches, int k, double s) noexcept;
    /** Q of the allpass stages, tied to the spacing between the notches. */
    static double stageQ (double minF, double maxF, int notches) noexcept;
    /** Geometry of the allpass stage centres: stage k sits at f0 * exp ((k + s) * step). The span is narrowed so that
        the outermost notches (pulled outwards by their neighbours) reach minF at s = 0 and maxF at s = 1 and never
        leave the range. fs <= 0 uses the analogue prototype (no frequency warping). */
    static void stageGeometry (double fs, double minF, double maxF, int notches, double& f0, double& step) noexcept;

private:
    struct Diffuser
    {
        std::vector<double> buf;
        size_t pos = 0;
        double process (double x, double g) noexcept
        {
            const double d = buf[pos];
            const double w = x + g * d;
            buf[pos] = w;
            if (++pos >= buf.size())
                pos = 0;
            return d - g * w;
        }
    };

    struct Chan
    {
        std::array<dsp::SvfFilter, kMaxNotches> stage;
        std::array<AllPass1, kMaxStages> ap;
        dsp::FractionalDelay pre, fbLine;
        std::array<Diffuser, 4> diffuser;
        dsp::SvfFilter hp, lp;
        dsp::Lfo lfo;
        util::DcBlocker dc;
        double fbPrev = 0.0, sweep = 0.0;
    };

    /** A chain and, for the classic one, its number of stages. */
    struct Chain
    {
        bool classic = false;
        int stages = 4;
    };

    void updateStages (Chan& c, const Params& p, double s) noexcept;
    static double runNotches (Chan& c, double y, int notches) noexcept;
    static double runClassic (Chan& c, double y, double a, int stages) noexcept;

    Chain now, next;          ///< chain that plays and, while `fade` runs, the one taking over
    double fade = -1.0, fadeStep = 0.001;

    double fs = 44100.0, smooth = 0.999;
    std::array<Chan, 2> chan;
    double mixSm = 0.5, gainSm = 1.0;
    double hpLast = -1.0, lpLast = -1.0;
    bool firstBlock = true;
    double geoMin = -1.0, geoMax = -1.0, geoFs = -1.0, geoF0 = 1.0, geoStep = 0.0; ///< cached stageGeometry
    int geoN = -1;
};
} // namespace ofx::phaser
