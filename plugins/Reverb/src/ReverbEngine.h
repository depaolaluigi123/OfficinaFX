// Officina Reverb - DSP engine: early reflections, 16-line feedback delay network, spring model, shaped
// envelopes, dynamics, output EQ. Everything is pre-allocated in prepare(); process() never allocates.
#pragma once

#include "ReverbIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/ReverbBlocks.h>

#include <array>
#include <cstdint>
#include <vector>

namespace ofx::reverb
{
/** Engine parameters in real units (percentages already divided by 100, times in ms / s, gains in dB). */
struct Params
{
    int algorithm = kHall;
    int plateType = 1;       // 0..3 = bright short, neutral, warm, dark long
    double damper = 0.0;     // 0..1
    double preDelayMs = 20.0;
    double size = 0.5;       // 0..1
    double decay = 2.0;      // RT60 at the mid band, seconds
    double buildupMs = 0.0;
    double diffusion = 0.8;  // 0..1
    double density = 0.7;    // 0..1
    double earlyDb = -8.0, tailDb = 0.0;
    int erModel = kErLargeRoom;
    double distance = 0.3, roomSize = 0.5, roomVariation = 0.3, erAbsorb = 0.3, erLowCut = 20.0;
    double lowRatio = 1.0, lowFreq = 250.0, highRatio = 1.0, highFreq = 4000.0;
    double modRate = 0.6, modDepth = 0.3;
    double width = 1.0, decorrelation = 0.3;
    double inLowCut = 20.0, inHighCut = 20000.0;
    double lsFreq = 150.0, lsGain = 0.0;
    double lbFreq = 400.0, lbGain = 0.0, lbQ = 1.0;
    double hbFreq = 3000.0, hbGain = 0.0, hbQ = 1.0;
    double hsFreq = 8000.0, hsGain = 0.0;
    int dynMode = kDynOff;
    double dynThr = -30.0, dynRange = 12.0, dynRecoveryMs = 300.0;
    bool freeze = false;
    double drive = 0.0, analog = 0.0;
    double wetDry = 0.3, dryDb = 0.0, wetDb = 0.0;
    bool wetOnly = false;
    bool mono = false;
};

struct BlockMeters
{
    double inPeak[2] = { 0.0, 0.0 };
    double outPeak[2] = { 0.0, 0.0 };
    double dynReductionDb = 0.0;
    double tailPeak = 0.0;
    bool shapeOpen = false;
};

namespace detail
{
    /** Small deterministic generator (xorshift32): no allocation, identical on every platform. */
    struct Rng
    {
        explicit Rng (uint32_t seed = 1u) : s (seed != 0 ? seed : 1u) {}
        uint32_t next() noexcept
        {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            return s;
        }
        double uniform() noexcept { return (double) (next() >> 8) * (1.0 / 16777216.0); }
        double bipolar() noexcept { return 2.0 * uniform() - 1.0; }
        uint32_t s;
    };

    /** Circular buffer with Hermite (Catmull-Rom) fractional reads. read() is meant to be called
        BEFORE the push of the current sample: read (d) returns the signal d samples ago (d >= 2). */
    class DelayBuf
    {
    public:
        void prepare (int maxDelay)
        {
            int size = 16;
            while (size < maxDelay + 8)
                size <<= 1;
            buf.assign ((size_t) size, 0.0);
            mask = size - 1;
            maxD = (double) maxDelay;
            w = 0;
        }
        void clear() noexcept
        {
            std::fill (buf.begin(), buf.end(), 0.0);
            w = 0;
        }
        void push (double x) noexcept
        {
            buf[(size_t) w] = x;
            w = (w + 1) & mask;
        }
        double readInt (int d) const noexcept { return buf[(size_t) ((w - d) & mask)]; }
        double read (double d) const noexcept
        {
            d = d < 2.0 ? 2.0 : (d > maxD ? maxD : d);
            const int i = (int) d;
            const double u = 1.0 - (d - (double) i);
            const double p3 = buf[(size_t) ((w - i + 1) & mask)];
            const double p2 = buf[(size_t) ((w - i) & mask)];
            const double p1 = buf[(size_t) ((w - i - 1) & mask)];
            const double p0 = buf[(size_t) ((w - i - 2) & mask)];
            return p1 + 0.5 * u * (p2 - p0 + u * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3 + u * (3.0 * (p1 - p2) + p3 - p0)));
        }
        double maxDelay() const noexcept { return maxD; }

    private:
        std::vector<double> buf;
        int mask = 15, w = 0;
        double maxD = 8.0;
    };

    /** Schroeder allpass with a fixed integer delay. */
    class Allpass
    {
    public:
        void prepare (int maxLen)
        {
            int size = 8;
            while (size < maxLen + 2)
                size <<= 1;
            buf.assign ((size_t) size, 0.0);
            mask = size - 1;
            pos = 0;
            len = 1;
        }
        void setLength (int l) noexcept { len = l < 1 ? 1 : (l > mask ? mask : l); }
        void clear() noexcept
        {
            std::fill (buf.begin(), buf.end(), 0.0);
            pos = 0;
        }
        double process (double x, double g) noexcept
        {
            const double d = buf[(size_t) ((pos - len) & mask)];
            const double wv = x + g * d;
            buf[(size_t) pos] = wv;
            pos = (pos + 1) & mask;
            return d - g * wv;
        }

    private:
        std::vector<double> buf;
        int mask = 7, pos = 0, len = 1;
    };

    /** First-order allpass (spring dispersion). */
    struct Ap1
    {
        double z = 0.0;
        double process (double x, double a) noexcept
        {
            const double y = a * x + z;
            z = x - a * y;
            return y;
        }
    };

    struct OneZeroHp // DC blocker
    {
        double x1 = 0.0, y1 = 0.0, r = 0.999;
        double process (double x) noexcept
        {
            const double y = x - x1 + r * y1;
            x1 = x;
            y1 = std::abs (y) < 1.0e-18 ? 0.0 : y;
            return y1;
        }
    };

    struct Smooth
    {
        double v = 0.0;
        void snap (double t) noexcept { v = t; }
        double step (double t, double c) noexcept
        {
            v += (t - v) * c;
            return v;
        }
    };
} // namespace detail

class ReverbEngine
{
public:
    static constexpr int kLines = 16;
    static constexpr int kMaxErTaps = 28;
    static constexpr int kControl = 32; ///< samples between control updates

    struct Voice; // per-algorithm design constants (private to ReverbEngine.cpp)

    struct ErTap
    {
        double timeMs, gain, pan; // pan -1..1
        int source;               // 0 = left input, 1 = right input
        double jitterT, jitterG;  // -1..1, deterministic
    };
    struct ErPattern
    {
        int count = 0;
        std::array<ErTap, kMaxErTaps> taps {};
    };
    /** The designed reflection patterns (identical in every instance; built once). */
    static const std::array<ErPattern, kNumErModels>& erPatternTable();

    /** Band settings after the algorithm's own voicing is applied (used by the engine and by the decay display). */
    struct Bands
    {
        double decay;      ///< RT60 of the mid band (shaped algorithms: the loop's RT60)
        double window;     ///< length of the shaped envelope in seconds (shaped algorithms only)
        double lowRatio, highRatio, highFreq;
    };
    static Bands resolveBands (int algorithm, int plateType, double damper, double decay, double lowRatio,
                               double highRatio, double highFreq) noexcept;

    void prepare (double sampleRate, int maxBlock);
    void reset() noexcept;

    /** Processes n samples in place (stereo). */
    void process (float* l, float* r, int n, const Params& p, BlockMeters& meters) noexcept;

private:
    // ---- structures
    struct Spring
    {
        detail::DelayBuf delay;
        std::array<detail::Ap1, 30> disp {};
        ofx::dsp::Biquad lp, hp;
        double len = 1000.0, lenTarget = 1000.0, gain = 0.9, last = 0.0;
    };

    void applyAlgorithm (int algo, bool snap) noexcept;
    void clearTailState() noexcept;
    void updateControl (const Params& p) noexcept;
    void updateLineFilters() noexcept;
    void updateShapers (const Params& p) noexcept;
    void updateEq (const Params& p) noexcept;
    void updateSprings (const Params& p) noexcept;
    void updateErFilters (const Params& p) noexcept;
    double erSample (int channel) noexcept;
    void mixHadamard (std::array<double, kLines>& v) const noexcept;
    double shapeGain() noexcept;
    void onsetDetect (double x) noexcept;

    // ---- global
    double fs = 44100.0;
    int maxBlockSize = 512;
    bool prepared = false, firstBlock = true;
    int activeAlgo = -1, pendingAlgo = -1;
    double algoFade = 1.0; // wet gain used while switching algorithm
    int activeEr = -1, pendingEr = -1;
    double erFade = 1.0;
    double cBlock = 0.3; // smoothing coefficient per control block

    // ---- control grid: control steps run every kControl samples counted across host blocks (block-size independent)
    int ctrlPos = 0;     // samples already processed in the current control chunk
    struct Ramp          // per-sample gain ramps of the current control chunk (carried across process() calls)
    {
        double gTail = 0.0, gEarly = 0.0, gWet = 0.0, gDry = 1.0, gWidth = 1.0, gDec = 0.0, gPre = 2.0, gDyn = 1.0;
        double gInject = 0.3, gApG = 0.5, gAnalog = 0.0, gDrive = 0.0;
        double dTail = 0.0, dEarly = 0.0, dWet = 0.0, dDry = 0.0, dWidth = 0.0, dDec = 0.0, dPre = 0.0, dDyn = 0.0;
        double dApG = 0.0, dAnalog = 0.0, dDrive = 0.0, dInj = 0.0;
        double newDyn = 1.0, injTarget = 0.3;
    } rp;

    // ---- input
    std::array<ofx::dsp::Biquad, 2> inHp, inLp;
    double lastInLow = -1.0, lastInHigh = -1.0;
    bool inHpOn = false, inLpOn = false;
    detail::DelayBuf preL, preR;
    detail::Smooth preSamples;

    // ---- early reflections
    detail::DelayBuf erBuf[2];
    detail::Smooth erScale, erVar, erDist;
    std::array<ofx::dsp::Biquad, 2> erHp, erLp;
    double lastErLow = -1.0, lastErAbs = -1.0, lastErDist = -1.0;
    bool erHpOn = false;

    // ---- late field (FDN)
    struct Line
    {
        detail::DelayBuf delay;
        detail::Allpass ap;
        ofx::dsp::Biquad low, high;
        double curLen = 100.0, tgtLen = 100.0, dNow = 100.0, dStep = 0.0;
        double phase = 0.0, phaseInc = 0.0;
        double gain = 0.9;
        int apLen = 10;
    };
    std::array<Line, kLines> lines;
    std::array<double, kLines> inP {}, inQ {}, outA {}, outB {};
    std::array<double, kLines> apRatio {}, modRatio {};
    std::array<detail::Allpass, 12> diffuser; // 0..5 left, 6..11 right
    detail::OneZeroHp dcL, dcR;
    double sizeScaleNow = 1.0;
    double lineLoss = 1.0;
    std::array<double, kLines> lineSamplesTarget {};
    double modPhaseOffset = 0.0;
    double injectGain = 0.3, injectNow = 0.3;
    double apGainNow = 0.5, diffGainNow = 0.5, diffMixNow = 1.0;
    double freezeIn = 1.0; // input ramp (0 while frozen)
    bool frozenNow = false;
    double modDepthNow = 0.0, modRateNow = 0.5;
    detail::Smooth sSize, sDecay, sLowRatio, sHighRatio, sLowFreq, sHighFreq, sDamper, sDensity, sDiffusion, sDrive;
    double highFreqUsed = 4000.0;
    bool filtersDirty = true;
    double lastDecayEff = -1.0, lastLowR = -1.0, lastHighR = -1.0, lastLowF = -1.0, lastHighF = -1.0;

    // ---- springs: 3 per channel
    std::array<Spring, 6> springs;
    double springDensity = 0.5;
    double springDispA = 0.6;
    int springStages = 24;

    // ---- bloom (swell ahead of the tank) and vintage digital (converters around it)
    std::array<ofx::dsp::BloomFir, 2> bloom;
    std::array<ofx::dsp::VintageConverter, 2> convIn, convOut;

    // ---- shaped envelope / buildup
    double fastEnv = 0.0, slowEnv = 0.0;
    int quietCount = 0, lockout = 0;
    double shapeT = 1.0e9;      // samples since the last trigger
    double shapeFadeState = 0.0;
    bool shapeActive = false;
    double buildT = 1.0e9;      // samples since the last build-up trigger
    double shapeLenSamples = 1.0, buildTau = 1.0;
    int shapeKind = 0;          // 0 none, 1 reverse, 2 gated, 3 non-linear
    double shapeGainNow = 1.0;

    // ---- dynamics
    double dynEnv = 0.0, dynGainDb = 0.0;
    int dynMode = 0;
    double dynThr = -30.0, dynRange = 12.0, dynRelCoef = 0.999;
    double dynAtkCoef = 0.99;

    // ---- output stage
    std::array<ofx::dsp::Biquad, 2> eqLs, eqLb, eqHb, eqHs;
    bool eqOn[4] = { false, false, false, false };
    double lastEq[10] = {};
    detail::Smooth sWidth, sDecor, sTailG, sEarlyG, sWetG, sDryG, sAnalog;
    std::array<detail::Allpass, 4> decorL, decorR;
    detail::Rng noiseRng { 7u };
    double noiseHp[2] = { 0.0, 0.0 };
    double noisePrev[2] = { 0.0, 0.0 };
    double dryGainNow = 1.0, wetGainNow = 0.0;

    // ---- per-sample scratch values updated by control step
    double tailGainLin = 1.0, earlyGainLin = 1.0, rtMid = 2.0, rtLowEff = 1.0, rtHighEff = 1.0;
    double decayEff = 2.0;
    const Voice* voice = nullptr;
    Params cur;
    double wetBlockTailPeak = 0.0;
};
} // namespace ofx::reverb
