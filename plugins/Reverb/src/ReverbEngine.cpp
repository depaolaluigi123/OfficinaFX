#include "ReverbEngine.h"

#include <algorithm>
#include <cmath>

namespace ofx::reverb
{
using namespace ofx::dsp;
using detail::Rng;

// ------------------------------------------------------------------------------------------------ tables
struct ReverbEngine::Voice
{
    double baseMs;      // shortest FDN line at size scale 1
    double apMs;        // shortest in-loop allpass
    double lowRatio;    // multiplies the user's low ratio
    double highRatio;   // multiplies the user's high ratio
    double modScale;
    double apGainMax;
    double diffScale;
    double tailTrimDb, earlyTrimDb;
    double decayMul;
    int shape; // 0 none, 1 reverse, 2 gated, 3 non-linear
};

namespace
{
    struct PlateVoicing
    {
        double highMul, highFreqMul, lowMul, decayMul;
    };
    constexpr PlateVoicing kPlateVoicing[4] = {
        { 1.35, 1.40, 0.80, 0.80 }, // Bright short
        { 1.00, 1.00, 1.00, 1.00 }, // B
        { 0.70, 0.85, 1.10, 1.20 }, // C
        { 0.45, 0.70, 1.25, 1.50 }, // Dark long
    };

    // ratios of the 16 line lengths (mutually unrelated, after prime rounding) and of the loop allpasses
    constexpr double kLineRatio[16] = { 1.00, 1.13, 1.31, 1.44, 1.62, 1.77, 1.93, 2.10,
                                        2.31, 2.46, 2.66, 2.84, 3.05, 3.22, 3.43, 3.62 };
    constexpr double kApHash[16] = { 0.37, 0.91, 0.12, 0.66, 0.53, 0.04, 0.78, 0.29,
                                     0.97, 0.45, 0.20, 0.83, 0.61, 0.08, 0.72, 0.50 };
    constexpr double kModHash[16] = { 0.62, 0.15, 0.88, 0.41, 0.97, 0.27, 0.73, 0.06,
                                      0.55, 0.34, 0.81, 0.19, 0.69, 0.44, 0.93, 0.01 };
    constexpr double kDiffMsL[6] = { 1.3, 2.3, 3.9, 6.1, 8.9, 12.7 };
    constexpr double kDiffMsR[6] = { 1.5, 2.7, 4.3, 6.7, 9.7, 13.9 };
    constexpr double kDecorMsL[4] = { 3.1, 5.3, 7.9, 11.3 };
    constexpr double kDecorMsR[4] = { 3.7, 6.1, 9.1, 13.7 };
    constexpr double kSpringBaseMs[3] = { 29.3, 37.7, 49.1 };
    constexpr double kMaxSizeScale = 2.0;
    constexpr double kMaxLineSeconds = 0.30;

    int nextPrime (int v) noexcept
    {
        v = std::max (v, 3) | 1;
        for (;; v += 2)
        {
            bool prime = true;
            for (int d = 3; d * d <= v; d += 2)
                if (v % d == 0)
                {
                    prime = false;
                    break;
                }
            if (prime)
                return v;
        }
    }

    inline double sizeToScale (double size01) noexcept { return 0.4 * std::pow (5.0, std::clamp (size01, 0.0, 1.0)); }

    inline double softLimit (double x) noexcept
    {
        const double a = std::abs (x);
        if (a <= 4.0)
            return x;
        const double y = 4.0 + 4.0 * std::tanh ((a - 4.0) / 4.0);
        return x < 0.0 ? -y : y;
    }
} // namespace

// Defined after the struct so the table can name it.
namespace
{
    //                                                 base  ap   low   high  mod  apG   diff trimT trimE decay shape
    const ReverbEngine::Voice kVoices[kNumAlgorithms] = {
        /* Room      */ { 10.0, 3.0, 1.00, 0.55, 0.60, 0.60, 1.00, 0.0, 0.0, 1.0, 0 },
        /* Hall      */ { 36.0, 6.0, 1.15, 0.55, 1.00, 0.66, 1.00, 0.0, 0.0, 1.0, 0 },
        /* Chamber   */ { 20.0, 4.0, 1.00, 0.75, 0.80, 0.70, 1.00, 0.0, 0.0, 1.0, 0 },
        /* Plate     */ { 6.5, 1.4, 0.90, 0.95, 1.00, 0.72, 1.10, 0.0, 0.0, 1.0, 0 },
        /* Ambience  */ { 7.0, 2.0, 0.90, 0.50, 0.40, 0.50, 0.90, -4.0, 3.0, 1.0, 0 },
        /* Church    */ { 38.0, 3.0, 1.30, 0.45, 0.70, 0.50, 0.60, 0.0, 0.0, 1.0, 0 },
        /* Spring    */ { 12.0, 3.0, 1.00, 0.70, 0.50, 0.60, 1.00, 0.0, 0.0, 1.0, 0 },
        /* Reverse   */ { 11.0, 1.8, 1.00, 0.70, 0.80, 0.68, 1.00, 0.0, 0.0, 1.0, 1 },
        /* Gated     */ { 9.0, 1.6, 1.00, 0.75, 0.80, 0.70, 1.00, 0.0, 0.0, 1.0, 2 },
        /* NonLinear */ { 10.0, 1.7, 1.00, 0.70, 0.80, 0.68, 1.00, 0.0, 0.0, 1.0, 3 },
        /* Bloom     */ { 34.0, 6.0, 1.15, 0.55, 1.10, 0.72, 1.20, 0.0, 0.0, 1.0, 0 },
        /* Vintage   */ { 24.0, 3.5, 1.00, 0.70, 2.20, 0.55, 0.70, 0.0, 0.0, 1.0, 0 },
    };
} // namespace

// ------------------------------------------------------------------------------------------------ prepare
const std::array<ReverbEngine::ErPattern, kNumErModels>& ReverbEngine::erPatternTable()
{
    static const auto table = []
    {
        std::array<ErPattern, kNumErModels> erPatterns {};
    struct Spec
    {
        int count;
        double t0, tMax, tau, spread;
        uint32_t seed;
    };
    const Spec specs[kNumErModels] = {
        { 0, 0, 0, 1, 0, 1u },
        { 18, 2.7, 38.0, 22.0, 0.80, 11u },   // small room
        { 22, 5.5, 85.0, 45.0, 0.85, 23u },   // large room
        { 26, 14.0, 150.0, 85.0, 0.95, 37u }, // hall
        { 14, 1.8, 26.0, 14.0, 0.60, 53u },   // studio
        { 20, 8.0, 70.0, 40.0, 1.00, 71u },   // stage
    };
    for (int m = 0; m < kNumErModels; ++m)
    {
        auto& pat = erPatterns[(size_t) m];
        const auto& s = specs[m];
        pat.count = s.count;
        Rng rng (s.seed * 2654435761u + 17u);
        double energy = 0.0;
        for (int k = 0; k < s.count; ++k)
        {
            auto& t = pat.taps[(size_t) k];
            const double u = s.count > 1 ? (double) k / (double) (s.count - 1) : 0.0;
            const double jitter = k == 0 ? 0.0 : 0.012 * rng.bipolar();
            t.timeMs = s.t0 + (s.tMax - s.t0) * std::pow (std::clamp (u + jitter, 0.0, 1.0), 0.62);
            t.gain = std::exp (-(t.timeMs - s.t0) / s.tau) * (0.75 + 0.25 * rng.uniform());
            double side = (k % 2 == 0) ? -1.0 : 1.0;
            if (rng.uniform() < 0.2)
                side = -side;
            t.pan = side * s.spread * (0.35 + 0.65 * rng.uniform());
            t.source = t.pan < 0.0 ? 0 : 1;
            t.jitterT = rng.bipolar();
            t.jitterG = rng.bipolar();
            energy += t.gain * t.gain;
        }
        const double norm = energy > 0.0 ? 1.0 / std::sqrt (energy) : 1.0;
        for (int k = 0; k < s.count; ++k)
            pat.taps[(size_t) k].gain *= norm;
    }
        return erPatterns;
    }();
    return table;
}

ReverbEngine::Bands ReverbEngine::resolveBands (int algorithm, int plateType, double damper, double decay,
                                                double lowRatio, double highRatio, double highFreq) noexcept
{
    const auto& v = kVoices[std::clamp (algorithm, 0, (int) kNumAlgorithms - 1)];
    double plateHigh = 1.0, plateLow = 1.0, plateDecay = 1.0, plateHf = 1.0;
    if (algorithm == kPlate)
    {
        const auto& pv = kPlateVoicing[std::clamp (plateType, 0, 3)];
        plateHigh = pv.highMul;
        plateLow = pv.lowMul;
        plateDecay = pv.decayMul;
        plateHf = pv.highFreqMul;
    }
    const double damp = (algorithm == kPlate || algorithm == kSpring) ? std::clamp (damper, 0.0, 1.0) : 0.0;
    Bands b {};
    if (v.shape == 0)
    {
        b.decay = std::clamp (decay * v.decayMul * plateDecay, 0.05, 60.0);
        b.window = 0.0;
    }
    else
    {
        b.window = v.shape == 1 ? std::clamp (decay, 0.1, 4.0) : v.shape == 2 ? std::clamp (decay, 0.05, 2.0)
                                                                              : std::clamp (decay, 0.1, 3.0);
        b.decay = std::max ((v.shape == 2 ? 8.0 : v.shape == 1 ? 6.0 : 5.0) * b.window, 1.2);
    }
    b.lowRatio = std::clamp (lowRatio * v.lowRatio * plateLow, 0.1, 6.0);
    b.highRatio = std::clamp (highRatio * v.highRatio * plateHigh * (1.0 - 0.75 * damp), 0.08, 6.0);
    b.highFreq = highFreq * plateHf * (1.0 - 0.45 * damp);
    return b;
}

void ReverbEngine::prepare (double sampleRate, int maxBlock)
{
    fs = sampleRate;
    maxBlockSize = maxBlock;
    cBlock = 1.0 - std::exp (-(double) kControl / (0.06 * fs));

    const int preMax = (int) std::ceil (0.5 * fs) + 16;
    preL.prepare (preMax);
    preR.prepare (preMax);
    const int erMax = (int) std::ceil (0.75 * fs) + 16;
    erBuf[0].prepare (erMax);
    erBuf[1].prepare (erMax);

    const int lineMax = (int) std::ceil (kMaxLineSeconds * fs) + 64;
    for (int i = 0; i < kLines; ++i)
    {
        lines[(size_t) i].delay.prepare (lineMax);
        lines[(size_t) i].ap.prepare ((int) std::ceil (0.03 * fs));
        apRatio[(size_t) i] = 1.0 + 2.2 * kApHash[i];
        modRatio[(size_t) i] = 0.7 + 0.6 * kModHash[i];
        lines[(size_t) i].phase = detail::Rng ((uint32_t) (i * 7919 + 13)).uniform() * kTwoPi;
    }

    // fixed +-1 patterns: input injection (p for the mid signal, q for the side signal) and the two output taps
    {
        Rng rng (20240611u);
        auto balanced = [&rng] (std::array<double, kLines>& v)
        {
            std::array<int, kLines> idx {};
            for (int i = 0; i < kLines; ++i)
                idx[(size_t) i] = i;
            for (int i = kLines - 1; i > 0; --i)
                std::swap (idx[(size_t) i], idx[(size_t) (rng.next() % (uint32_t) (i + 1))]);
            for (int i = 0; i < kLines; ++i)
                v[(size_t) idx[(size_t) i]] = i < kLines / 2 ? 1.0 : -1.0;
        };
        balanced (inP);
        balanced (inQ);
        // the two output patterns are orthogonal: sum a*b == 0
        for (int attempt = 0; attempt < 5000; ++attempt)
        {
            balanced (outA);
            balanced (outB);
            double dot = 0.0;
            for (int i = 0; i < kLines; ++i)
                dot += outA[(size_t) i] * outB[(size_t) i];
            if (dot == 0.0)
                break;
        }
    }
    for (int i = 0; i < 6; ++i)
    {
        diffuser[(size_t) i].prepare ((int) std::ceil (0.03 * fs));
        diffuser[(size_t) i].setLength (nextPrime ((int) std::lround (kDiffMsL[i] * 0.001 * fs)));
        diffuser[(size_t) (6 + i)].prepare ((int) std::ceil (0.03 * fs));
        diffuser[(size_t) (6 + i)].setLength (nextPrime ((int) std::lround (kDiffMsR[i] * 0.001 * fs)));
    }
    for (int i = 0; i < 4; ++i)
    {
        decorL[(size_t) i].prepare ((int) std::ceil (0.03 * fs));
        decorL[(size_t) i].setLength (nextPrime ((int) std::lround (kDecorMsL[i] * 0.001 * fs)));
        decorR[(size_t) i].prepare ((int) std::ceil (0.03 * fs));
        decorR[(size_t) i].setLength (nextPrime ((int) std::lround (kDecorMsR[i] * 0.001 * fs)));
    }
    const double r = std::exp (-kTwoPi * 12.0 / fs);
    dcL.r = dcR.r = r;

    for (int s = 0; s < 6; ++s)
        springs[(size_t) s].delay.prepare ((int) std::ceil (0.35 * fs));

    for (int c = 0; c < 2; ++c)
    {
        bloom[(size_t) c].prepare (fs, c == 0 ? 0x1f2e3d4cu : 0x7a6b5c4du);
        convIn[(size_t) c].prepare (fs);
        convOut[(size_t) c].prepare (fs);
    }

    prepared = true;
    firstBlock = true;
    activeAlgo = -1;
    activeEr = -1;
    reset();
}

void ReverbEngine::clearTailState() noexcept
{
    for (auto& l : lines)
    {
        l.delay.clear();
        l.ap.clear();
        l.low.reset();
        l.high.reset();
    }
    for (auto& d : diffuser)
        d.clear();
    for (auto& s : springs)
    {
        s.delay.clear();
        for (auto& a : s.disp)
            a.z = 0.0;
        s.lp.reset();
        s.hp.reset();
        s.last = 0.0;
    }
    for (int c = 0; c < 2; ++c)
    {
        bloom[(size_t) c].reset();
        convIn[(size_t) c].reset();
        convOut[(size_t) c].reset();
    }
    dcL = detail::OneZeroHp { 0.0, 0.0, dcL.r };
    dcR = detail::OneZeroHp { 0.0, 0.0, dcR.r };
}

void ReverbEngine::reset() noexcept
{
    preL.clear();
    preR.clear();
    erBuf[0].clear();
    erBuf[1].clear();
    clearTailState();
    for (auto& b : inHp)
        b.reset();
    for (auto& b : inLp)
        b.reset();
    for (auto& b : erHp)
        b.reset();
    for (auto& b : erLp)
        b.reset();
    for (auto* arr : { &eqLs, &eqLb, &eqHb, &eqHs })
        for (auto& b : *arr)
            b.reset();
    for (auto& a : decorL)
        a.clear();
    for (auto& a : decorR)
        a.clear();
    fastEnv = slowEnv = 0.0;
    quietCount = 0;
    lockout = 0;
    shapeT = 1.0e9;
    shapeActive = false;
    buildT = 1.0e9;
    dynEnv = 0.0;
    dynGainDb = 0.0;
    noiseHp[0] = noiseHp[1] = 0.0;
    noisePrev[0] = noisePrev[1] = 0.0;
    freezeIn = frozenNow ? 0.0 : 1.0;
    ctrlPos = 0; // the next block starts a fresh control chunk
}

// ------------------------------------------------------------------------------------------------ algorithm switch
void ReverbEngine::applyAlgorithm (int algo, bool) noexcept
{
    algo = std::clamp (algo, 0, (int) kNumAlgorithms - 1);
    activeAlgo = algo;
    voice = &kVoices[algo];
    shapeKind = voice->shape;
    const double scale = sizeToScale (sSize.v);
    sizeScaleNow = scale;
    for (int i = 0; i < kLines; ++i)
    {
        auto& l = lines[(size_t) i];
        const int len = std::max (24, nextPrime ((int) std::lround (voice->baseMs * scale * kLineRatio[i] * 0.001 * fs)));
        l.tgtLen = l.curLen = l.dNow = (double) len;
        l.dStep = 0.0;
        l.apLen = std::max (5, nextPrime ((int) std::lround (voice->apMs * apRatio[(size_t) i] * 0.001 * fs)));
        l.ap.setLength (l.apLen);
    }
    clearTailState();
    for (int s = 0; s < 6; ++s)
    {
        auto& sp = springs[(size_t) s];
        const double ms = kSpringBaseMs[s % 3] * (s < 3 ? 1.0 : 1.07) * (0.55 * std::pow (3.0, sSize.v));
        sp.len = sp.lenTarget = std::max(4.0, ms * 0.001 * fs);
    }
    shapeT = 1.0e9;
    shapeActive = false;
    buildT = 1.0e9;
    filtersDirty = true;
    lastDecayEff = -1.0;
}

// ------------------------------------------------------------------------------------------------ control rate
void ReverbEngine::updateErFilters (const Params& p) noexcept
{
    const double absorb = std::clamp (p.erAbsorb, 0.0, 1.0);
    const double distance = std::clamp (p.distance, 0.0, 1.0);
    const double lp = std::clamp (20000.0 * std::pow (0.13, absorb) * (1.0 - 0.45 * distance), 1500.0, fs * 0.45);
    if (std::abs (lp - lastErAbs) > 1.0 || std::abs (p.erLowCut - lastErLow) > 0.01)
    {
        lastErAbs = lp;
        lastErLow = p.erLowCut;
        const auto clp = makeBiquadCoeffs (BiquadType::LowPass, fs, lp, 0.7071);
        const auto chp = makeBiquadCoeffs (BiquadType::HighPass, fs, std::clamp (p.erLowCut, 20.0, 2000.0), 0.7071);
        for (auto& b : erLp)
            b.setCoeffs (clp);
        for (auto& b : erHp)
            b.setCoeffs (chp);
        erHpOn = p.erLowCut > 21.0;
    }
}

void ReverbEngine::updateEq (const Params& p) noexcept
{
    const double v[10] = { p.lsFreq, p.lsGain, p.lbFreq, p.lbGain, p.lbQ, p.hbFreq, p.hbGain, p.hbQ, p.hsFreq, p.hsGain };
    bool changed = false;
    for (int i = 0; i < 10; ++i)
        if (v[i] != lastEq[i])
            changed = true;
    if (! changed)
        return;
    for (int i = 0; i < 10; ++i)
        lastEq[i] = v[i];
    const double fmax = fs * 0.45;
    const auto ls = makeBiquadCoeffs (BiquadType::LowShelf, fs, std::min (p.lsFreq, fmax), 0.7071, p.lsGain);
    const auto lb = makeBiquadCoeffs (BiquadType::Peak, fs, std::min (p.lbFreq, fmax), p.lbQ, p.lbGain);
    const auto hb = makeBiquadCoeffs (BiquadType::Peak, fs, std::min (p.hbFreq, fmax), p.hbQ, p.hbGain);
    const auto hs = makeBiquadCoeffs (BiquadType::HighShelf, fs, std::min (p.hsFreq, fmax), 0.7071, p.hsGain);
    for (int c = 0; c < 2; ++c)
    {
        eqLs[(size_t) c].setCoeffs (ls);
        eqLb[(size_t) c].setCoeffs (lb);
        eqHb[(size_t) c].setCoeffs (hb);
        eqHs[(size_t) c].setCoeffs (hs);
    }
    eqOn[0] = std::abs (p.lsGain) > 0.04;
    eqOn[1] = std::abs (p.lbGain) > 0.04;
    eqOn[2] = std::abs (p.hbGain) > 0.04;
    eqOn[3] = std::abs (p.hsGain) > 0.04;
}

void ReverbEngine::updateLineFilters() noexcept
{
    const double lowFreq = std::clamp (sLowFreq.v, 30.0, fs * 0.25);
    const double highFreq = std::clamp (highFreqUsed, 500.0, fs * 0.45);
    double sumL = 0.0;
    for (int i = 0; i < kLines; ++i)
    {
        auto& l = lines[(size_t) i];
        const double loop = l.curLen + (double) l.apLen;
        sumL += loop;
        const double lossMid = -60.0 * loop / (fs * rtMid);
        const double lossLow = -60.0 * loop / (fs * rtMid * rtLowEff);
        const double lossHigh = -60.0 * loop / (fs * rtMid * rtHighEff);
        l.gain = dbToGain (lossMid);
        l.low.setCoeffs (makeBiquadCoeffs (BiquadType::LowShelf, fs, lowFreq, 0.7071, lossLow - lossMid));
        l.high.setCoeffs (makeBiquadCoeffs (BiquadType::HighShelf, fs, highFreq, 0.7071, lossHigh - lossMid));
    }
    // injection normalisation: constant loudness for a noise input, whatever the decay time
    const double meanDelay = sumL / (double) kLines / fs;
    // band weights by octaves between 20 Hz and 20 kHz (pink-like programme material, independent of the sample rate)
    const double wLow = std::clamp (std::log2 (lowFreq / 20.0) / 10.0, 0.0, 1.0);
    const double wHigh = std::clamp (std::log2 (20000.0 / highFreq) / 10.0, 0.0, 1.0);
    const double avgRatio = std::max (0.05, wLow * rtLowEff + wHigh * rtHighEff + (1.0 - wLow - wHigh));
    // x = loss per pass (natural log of the power ratio); the taps read the END of each line, where the energy
    // has already decayed, hence the division by r (r -> 1 for long decays)
    const double x = 13.8 * meanDelay / (rtMid * avgRatio);
    const double r = std::exp (-x) * x / std::max (1.0e-9, 1.0 - std::exp (-x));
    injectGain = std::clamp (1.1 * std::sqrt (x / std::max (0.02, r)), 0.02, 4.0);
    lastDecayEff = rtMid;
    lastLowR = rtLowEff;
    lastHighR = rtHighEff;
    lastLowF = lowFreq;
    lastHighF = highFreq;
    filtersDirty = false;
}

void ReverbEngine::updateSprings (const Params& p) noexcept
{
    const double scale = 0.55 * std::pow (3.0, sSize.v);
    const double damp = std::clamp (p.damper, 0.0, 1.0);
    const double lpHz = std::clamp (3600.0 * std::clamp (sHighRatio.v, 0.25, 4.0) * (1.0 - 0.5 * damp) * 1.3, 1200.0, fs * 0.42);
    springStages = 8 + (int) std::lround (22.0 * std::clamp (sDiffusion.v, 0.0, 1.0));
    const double fc = 1400.0 + 3600.0 * (1.0 - std::clamp (sDiffusion.v, 0.0, 1.0) * 0.5);
    const double t = std::tan (kPi * std::min (fc, fs * 0.4) / fs);
    springDispA = (1.0 - t) / (1.0 + t);
    springDensity = std::clamp (sDensity.v, 0.0, 1.0);
    const double w[3] = { 1.0, 0.25 + 0.75 * springDensity, 0.12 + 0.88 * springDensity * springDensity };
    const double wNorm = std::sqrt (w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
    const auto clp = makeBiquadCoeffs (BiquadType::LowPass, fs, lpHz, 0.7071);
    const auto chp = makeBiquadCoeffs (BiquadType::HighPass, fs, 110.0, 0.7071);
    for (int s = 0; s < 6; ++s)
    {
        auto& sp = springs[(size_t) s];
        sp.lenTarget = std::max (4.0, kSpringBaseMs[s % 3] * (s < 3 ? 1.0 : 1.07) * scale * 0.001 * fs);
        sp.len += std::clamp (sp.lenTarget - sp.len, -0.5, 0.5);
        sp.gain = std::pow (10.0, -3.0 * sp.len / (fs * rtMid));
        sp.lp.setCoeffs (clp);
        sp.hp.setCoeffs (chp);
        (void) wNorm;
    }
}

void ReverbEngine::updateShapers (const Params& p) noexcept
{
    const double T = decayEff; // for shaped algorithms decayEff holds the window length
    shapeLenSamples = std::max (1.0, T * fs);
    buildTau = p.buildupMs > 1.0 ? (p.buildupMs * 0.001 * fs) / 3.0 : 0.0;
}

void ReverbEngine::updateControl (const Params& p) noexcept
{
    const double step = (double) kControl;

    if (firstBlock)
    {
        sSize.snap (p.size);
        sDecay.snap (std::log (p.decay));
        sLowRatio.snap (p.lowRatio);
        sHighRatio.snap (p.highRatio);
        sLowFreq.snap (p.lowFreq);
        sHighFreq.snap (p.highFreq);
        sDamper.snap (p.damper);
        sDensity.snap (p.density);
        sDiffusion.snap (p.diffusion);
        sDrive.snap (p.drive);
        erScale.snap (0.5 * std::pow (4.0, p.roomSize));
        erVar.snap (p.roomVariation);
        erDist.snap (p.distance);
        sWidth.snap (p.width);
        sDecor.snap (p.decorrelation);
        sTailG.snap (0.0);
        sEarlyG.snap (0.0);
        sWetG.snap (0.0);
        sDryG.snap (1.0);
        sAnalog.snap (p.analog);
        preSamples.snap (std::max (2.0, p.preDelayMs * 0.001 * fs));
        modDepthNow = p.modDepth;
        modRateNow = p.modRate;
        activeEr = p.erModel;
        applyAlgorithm (p.algorithm, true);
        algoFade = 1.0;
        erFade = 1.0;
        frozenNow = p.freeze;
        freezeIn = p.freeze ? 0.0 : 1.0;
        lastInLow = lastInHigh = -1.0;
        lastErAbs = lastErLow = -1.0;
        for (double& v : lastEq)
            v = -12345.0;
        dynGainDb = 0.0;
        firstBlock = false;
    }

    cur = p;

    // ---- algorithm / ER model switching (cross-fades through silence)
    if (p.algorithm != activeAlgo)
    {
        algoFade = std::max (0.0, algoFade - step / (0.02 * fs));
        if (algoFade <= 0.0)
            applyAlgorithm (p.algorithm, false);
    }
    else
        algoFade = std::min (1.0, algoFade + step / (0.04 * fs));

    if (p.erModel != activeEr)
    {
        erFade = std::max (0.0, erFade - step / (0.012 * fs));
        if (erFade <= 0.0)
            activeEr = p.erModel;
    }
    else
        erFade = std::min (1.0, erFade + step / (0.03 * fs));

    // ---- smoothed scalars
    sSize.step (p.size, cBlock);
    sDecay.step (std::log (std::max (0.05, p.decay)), cBlock);
    sLowRatio.step (p.lowRatio, cBlock);
    sHighRatio.step (p.highRatio, cBlock);
    sLowFreq.step (p.lowFreq, cBlock);
    sHighFreq.step (p.highFreq, cBlock);
    sDamper.step (p.damper, cBlock);
    sDensity.step (p.density, cBlock);
    sDiffusion.step (p.diffusion, cBlock);
    sDrive.step (p.drive, cBlock);
    erScale.step (0.5 * std::pow (4.0, p.roomSize), cBlock);
    erVar.step (p.roomVariation, cBlock);
    erDist.step (p.distance, cBlock);
    sWidth.step (p.width, cBlock);
    sDecor.step (p.decorrelation, cBlock);
    sAnalog.step (p.analog, cBlock);
    modDepthNow += (p.modDepth - modDepthNow) * cBlock;
    modRateNow += (p.modRate - modRateNow) * cBlock;

    const auto& v = *voice;
    const double damp = (activeAlgo == kPlate || activeAlgo == kSpring) ? sDamper.v : 0.0;
    (void) damp;

    // ---- decay and band ratios (the algorithm's own voicing is applied here)
    const double userDecay = std::exp (sDecay.v);
    const Bands bands = resolveBands (activeAlgo, p.plateType, sDamper.v, userDecay, sLowRatio.v, sHighRatio.v, sHighFreq.v);
    decayEff = v.shape == 0 ? bands.decay : bands.window; // shaped algorithms: window length
    rtMid = bands.decay * (activeAlgo == kSpring ? 0.85 : 1.0); // the dispersion chains lengthen the springs' loops
    rtLowEff = bands.lowRatio;
    rtHighEff = bands.highRatio;
    const double highFreqEff = bands.highFreq;

    // ---- late-field line lengths (slewed) and modulation
    const double scale = sizeToScale (sSize.v);
    const bool scaleChanged = std::abs (scale - sizeScaleNow) > 1.0e-5;
    const double depthMax = v.modScale * 0.0007 * fs;
    for (int i = 0; i < kLines; ++i)
    {
        auto& l = lines[(size_t) i];
        if (scaleChanged)
            l.tgtLen = (double) std::max (24, nextPrime ((int) std::lround (v.baseMs * scale * kLineRatio[i] * 0.001 * fs)));
        const double d = std::clamp (l.tgtLen - l.curLen, -0.96, 0.96);
        if (d != 0.0)
        {
            l.curLen += d;
            filtersDirty = true;
        }
        l.phaseInc = kTwoPi * modRateNow * modRatio[(size_t) i] / fs;
        l.phase += l.phaseInc * step;
        if (l.phase > kTwoPi)
            l.phase -= kTwoPi;
        const double depth = std::min (depthMax * modDepthNow * modRatio[(size_t) i], 0.08 * l.curLen);
        const double target = l.curLen + depth * std::sin (l.phase);
        l.dStep = (target - l.dNow) / step;
    }
    if (scaleChanged)
        sizeScaleNow = scale;

    if (std::abs (rtMid - lastDecayEff) > 1.0e-3 * rtMid || std::abs (rtLowEff - lastLowR) > 1.0e-3
        || std::abs (rtHighEff - lastHighR) > 1.0e-3 || std::abs (sLowFreq.v - lastLowF) > 0.1
        || std::abs (highFreqEff - lastHighF) > 0.5)
        filtersDirty = true;
    if (filtersDirty)
    {
        highFreqUsed = highFreqEff;
        updateLineFilters();
    }

    if (activeAlgo == kSpring)
        updateSprings (p);

    // ---- diffusion / density (loop allpass) / drive
    const double diffEff = std::clamp (sDiffusion.v * v.diffScale, 0.0, 1.0);
    diffMixNow = activeAlgo == kSpring ? 0.0 : std::min (1.0, 3.0 * diffEff);
    diffGainNow = 0.15 + 0.57 * diffEff;
    apGainNow = v.apGainMax * std::pow (std::clamp (sDensity.v, 0.0, 1.0), 0.8);

    // ---- freeze
    frozenNow = p.freeze;
    const double inTarget = frozenNow ? 0.0 : 1.0;
    freezeIn += std::clamp (inTarget - freezeIn, -step / (0.02 * fs), step / (0.02 * fs));

    // ---- filters
    if (p.inLowCut != lastInLow || p.inHighCut != lastInHigh)
    {
        lastInLow = p.inLowCut;
        lastInHigh = p.inHighCut;
        inHpOn = p.inLowCut > 21.0;
        inLpOn = p.inHighCut < 19900.0;
        const auto chp = makeBiquadCoeffs (BiquadType::HighPass, fs, std::clamp (p.inLowCut, 20.0, 2000.0), 0.7071);
        const auto clp = makeBiquadCoeffs (BiquadType::LowPass, fs, std::clamp (p.inHighCut, 1000.0, fs * 0.45), 0.7071);
        for (auto& b : inHp)
            b.setCoeffs (chp);
        for (auto& b : inLp)
            b.setCoeffs (clp);
    }
    updateErFilters (p);
    updateEq (p);
    updateShapers (p);

    // ---- gains (applied with per-sample ramps in process())
    const double tailDbEff = (p.tailDb <= -59.9 ? -200.0 : p.tailDb) + v.tailTrimDb;
    const double earlyDbEff = (p.earlyDb <= -59.9 ? -200.0 : p.earlyDb) + v.earlyTrimDb;
    tailGainLin = dbToGain (tailDbEff);
    earlyGainLin = dbToGain (earlyDbEff) * (1.0 - 0.5 * erDist.v);
    sTailG.step (tailGainLin * algoFade, 1.0);
    sEarlyG.step (earlyGainLin * erFade * algoFade, 1.0);
    const double wetLin = p.wetDb <= -59.9 ? 0.0 : dbToGain (p.wetDb);
    const double dryLin = p.dryDb <= -59.9 ? 0.0 : dbToGain (p.dryDb);
    const double mixV = std::clamp (p.wetDry, 0.0, 1.0);
    sWetG.step (p.wetOnly ? wetLin : mixV * wetLin, 1.0);
    sDryG.step (p.wetOnly ? 0.0 : (1.0 - mixV) * dryLin, 1.0);

    // ---- dynamics (level at control rate)
    dynMode = p.dynMode;
    if (p.dynMode == kDynOff)
    {
        dynGainDb += (0.0 - dynGainDb) * 0.2;
        if (std::abs (dynGainDb) < 1.0e-4)
            dynGainDb = 0.0;
    }
    else
    {
        const double lvl = 20.0 * std::log10 (std::max (dynEnv, 1.0e-6));
        const double over = lvl - p.dynThr;
        const double x = std::clamp ((over + 3.0) / 6.0, 0.0, 1.0);
        const double s = x * x * (3.0 - 2.0 * x);
        const double target = p.dynMode == kDynDuck ? p.dynRange * s : p.dynRange * (1.0 - s);
        const double fast = 1.0 - std::exp (-step / (0.005 * fs));
        const double slow = 1.0 - std::exp (-step / (std::max (5.0, p.dynRecoveryMs) * 0.001 * fs));
        const bool rising = target > dynGainDb;
        const double c = p.dynMode == kDynDuck ? (rising ? fast : slow) : (rising ? slow : fast);
        dynGainDb += (target - dynGainDb) * c;
    }
}

// ------------------------------------------------------------------------------------------------ helpers
void ReverbEngine::mixHadamard (std::array<double, kLines>& v) const noexcept
{
    for (int len = 1; len < kLines; len <<= 1)
        for (int i = 0; i < kLines; i += len << 1)
            for (int j = i; j < i + len; ++j)
            {
                const double a = v[(size_t) j], b = v[(size_t) (j + len)];
                v[(size_t) j] = a + b;
                v[(size_t) (j + len)] = a - b;
            }
    for (auto& x : v)
        x *= 0.25;
}

void ReverbEngine::onsetDetect (double x) noexcept
{
    const double relFast = std::exp (-1.0 / (0.008 * fs));
    fastEnv = std::max (x, fastEnv * relFast);
    const double aSlow = 1.0 - std::exp (-1.0 / (0.15 * fs));
    slowEnv += (x - slowEnv) * aSlow;

    const bool wasQuiet = quietCount >= (int) (0.15 * fs);
    if (fastEnv < 0.001)
        ++quietCount;
    else
        quietCount = 0;
    if (lockout > 0)
        --lockout;

    const bool onset = fastEnv > 3.0 * slowEnv && fastEnv > 0.005;
    if (shapeKind != 0)
    {
        if (onset && lockout == 0)
        {
            shapeT = 0.0;
            shapeActive = true;
            lockout = (int) (0.05 * fs);
        }
    }
    else if (onset && wasQuiet && lockout == 0)
    {
        buildT = 0.0;
        lockout = (int) (0.05 * fs);
    }
}

double ReverbEngine::shapeGain() noexcept
{
    shapeT += 1.0;
    buildT += 1.0;
    if (frozenNow)
        return 1.0;
    if (shapeKind == 0)
    {
        if (buildTau <= 0.0)
            return 1.0;
        return 1.0 - std::exp (-buildT / buildTau);
    }
    if (! shapeActive)
        return 0.0;
    const double T = shapeLenSamples, t = shapeT;
    const double atk = std::max (1.0, 0.002 * fs);
    const double att = t < atk ? t / atk : 1.0;
    double g = 0.0;
    if (shapeKind == 1) // reverse: exponential swell (-40 dB .. 0 dB), then cut
    {
        const double fade = std::max (1.0, 0.006 * fs);
        if (t < T)
            g = std::exp (-4.605 * (1.0 - t / T));
        else if (t < T + fade)
            g = 1.0 - (t - T) / fade;
        else
            shapeActive = false;
        return g;
    }
    if (shapeKind == 2) // gated: flat window, fast release
    {
        const double rel = std::max (1.0, 0.025 * fs);
        if (t < T)
            g = att;
        else if (t < T + rel)
            g = 1.0 - (t - T) / rel;
        else
            shapeActive = false;
        return g;
    }
    // non-linear: straight line down to zero over the window
    if (t < T)
        g = (1.0 - t / T) * att;
    else
        shapeActive = false;
    return g;
}

// ------------------------------------------------------------------------------------------------ process
void ReverbEngine::process (float* l, float* r, int n, const Params& p, BlockMeters& m) noexcept
{
    if (! prepared)
        return;

    const double step = (double) kControl;
    bool bad = false;
    double inPk[2] = { 0.0, 0.0 }, outPk[2] = { 0.0, 0.0 }, tailPk = 0.0;

    // per-sample ramps of the gains (linear within a control chunk; chunks are aligned to a grid carried across blocks)
    double gTail = rp.gTail, gEarly = rp.gEarly, gWet = rp.gWet, gDry = rp.gDry, gWidth = rp.gWidth, gDec = rp.gDec;
    double gPre = rp.gPre, gDyn = rp.gDyn, gInject = rp.gInject, gApG = rp.gApG, gAnalog = rp.gAnalog, gDrive = rp.gDrive;
    double dTail = rp.dTail, dEarly = rp.dEarly, dWet = rp.dWet, dDry = rp.dDry, dWidth = rp.dWidth, dDec = rp.dDec;
    double dPre = rp.dPre, dDyn = rp.dDyn, dApG = rp.dApG, dAnalog = rp.dAnalog, dDrive = rp.dDrive, dInj = rp.dInj;
    double newDyn = rp.newDyn, injTarget = rp.injTarget;

    for (int n0 = 0; n0 < n;)
    {
        if (ctrlPos == 0)
        {
            // new control chunk: ramps run from the previous to the new target
            gTail = sTailG.v, gEarly = sEarlyG.v, gWet = sWetG.v, gDry = sDryG.v, gWidth = sWidth.v, gDec = sDecor.v;
            gPre = preSamples.v;
            gDyn = dbToGain (-dynGainDb);
            gInject = injectNow;
            gApG = apGainNow;
            gAnalog = sAnalog.v;
            gDrive = sDrive.v;

            const bool wasFirst = firstBlock;
            updateControl (p);
            if (wasFirst) // start from the settings instead of ramping up from silence
            {
                gTail = sTailG.v;
                gEarly = sEarlyG.v;
                gWet = sWetG.v;
                gDry = sDryG.v;
                gWidth = sWidth.v;
                gDec = sDecor.v;
                gPre = preSamples.v;
                gDyn = dbToGain (-dynGainDb);
                gInject = injectGain;
                gApG = apGainNow;
                gAnalog = sAnalog.v;
                gDrive = sDrive.v;
            }
            const double inv = 1.0 / step;
            const double preTarget = std::max (2.0, p.preDelayMs * 0.001 * fs);
            preSamples.step (preTarget, cBlock);
            dPre = (preSamples.v - gPre) * inv;
            dTail = (sTailG.v - gTail) * inv;
            dEarly = (sEarlyG.v - gEarly) * inv;
            dWet = (sWetG.v - gWet) * inv;
            dDry = (sDryG.v - gDry) * inv;
            dWidth = (sWidth.v - gWidth) * inv;
            dDec = (sDecor.v - gDec) * inv;
            newDyn = dbToGain (-dynGainDb);
            dDyn = (newDyn - gDyn) * inv;
            dApG = (apGainNow - gApG) * inv;
            dAnalog = (sAnalog.v - gAnalog) * inv;
            dDrive = (sDrive.v - gDrive) * inv;
            injTarget = injectGain;
            dInj = (injTarget - gInject) * inv;
        }
        const int cnt = std::min (kControl - ctrlPos, n - n0);

        const int alg = activeAlgo;
        const bool spring = alg == kSpring;
        const ErPattern& pat = erPatternTable()[(size_t) std::clamp (activeEr, 0, (int) kNumErModels - 1)];
        const double distMs = erDist.v * 8.0;
        const double erS = erScale.v, erV = erVar.v;
        const double analogAmp = std::pow (10.0, (-90.0 + 32.0 * sAnalog.v) / 20.0);
        const double inGainFreeze = freezeIn;
        const double driveK = 1.0 + 5.0 * sDrive.v;
        const bool blooming = alg == kBloom, vintage = alg == kVintageDigital;
        if (blooming)
            for (auto& b : bloom)
                b.setWindow (ofx::dsp::BloomFir::window (decayEff));
        const bool driveOn = sDrive.v > 0.002;

        for (int s = 0; s < cnt; ++s)
        {
            const int idx = n0 + s;
            double inL = (double) l[idx], inR = (double) r[idx];
            if (! std::isfinite (inL))
                inL = 0.0;
            if (! std::isfinite (inR))
                inR = 0.0;
            if (p.mono)
                inL = inR = 0.5 * (inL + inR);
            inPk[0] = std::max (inPk[0], std::abs (inL));
            inPk[1] = std::max (inPk[1], std::abs (inR));

            // ---- input filters
            double xl = inL, xr = inR;
            if (inHpOn)
            {
                xl = inHp[0].process (xl);
                xr = inHp[1].process (xr);
            }
            if (inLpOn)
            {
                xl = inLp[0].process (xl);
                xr = inLp[1].process (xr);
            }
            const double lvl = 0.5 * (std::abs (xl) + std::abs (xr));
            onsetDetect (lvl);
            {
                const double rel = lvl > dynEnv ? 0.2 : 1.0 - std::exp (-1.0 / (0.08 * fs));
                dynEnv += (lvl - dynEnv) * rel;
            }

            // ---- pre-delay
            gPre += dPre;
            const double pdL = preL.read (gPre), pdR = preR.read (gPre);
            preL.push (xl);
            preR.push (xr);

            // ---- early reflections
            double eL = 0.0, eR = 0.0;
            for (int k = 0; k < pat.count; ++k)
            {
                const auto& t = pat.taps[(size_t) k];
                const double ms = t.timeMs * (1.0 + 0.25 * erV * t.jitterT) * erS + distMs;
                const double g = t.gain * (1.0 + 0.3 * erV * t.jitterG);
                const double v = erBuf[t.source].read (ms * 0.001 * fs) * g;
                const double a = (std::clamp (t.pan, -1.0, 1.0) + 1.0) * kPi * 0.25;
                eL += v * std::cos (a);
                eR += v * std::sin (a);
            }
            erBuf[0].push (pdL);
            erBuf[1].push (pdR);
            if (pat.count > 0)
            {
                if (erHpOn)
                {
                    eL = erHp[0].process (eL);
                    eR = erHp[1].process (eR);
                }
                eL = erLp[0].process (eL);
                eR = erLp[1].process (eR);
            }

            // ---- late field input
            gDrive += dDrive;
            double aL = pdL, aR = pdR;
            if (driveOn)
            {
                aL = std::tanh (driveK * aL) / driveK;
                aR = std::tanh (driveK * aR) / driveK;
            }
            aL = dcL.process (aL);
            aR = dcR.process (aR);
            if (blooming)
            {
                aL = bloom[0].process (aL);
                aR = bloom[1].process (aR);
            }
            else if (vintage)
            {
                aL = convIn[0].process (aL);
                aR = convIn[1].process (aR);
            }

            double tailL = 0.0, tailR = 0.0;
            double directL = 0.0, directR = 0.0;
            if (spring)
            {
                // spring model: three dispersive loops per channel; their output also excites the (short) network
                // below, which fills the gaps between the chirps
                const double w[3] = { 1.0, 0.25 + 0.75 * springDensity, 0.12 + 0.88 * springDensity * springDensity };
                const double wNorm = std::sqrt (w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
                const double inSrc[2] = { 0.85 * aL + 0.15 * aR, 0.85 * aR + 0.15 * aL };
                double out[2] = { 0.0, 0.0 };
                for (int c = 0; c < 2; ++c)
                    for (int k = 0; k < 3; ++k)
                    {
                        auto& sp = springs[(size_t) (c * 3 + k)];
                        sp.len += std::clamp (sp.lenTarget - sp.len, -0.01, 0.01);
                        double v = sp.delay.read (sp.len);
                        for (int a = 0; a < springStages; ++a)
                            v = sp.disp[(size_t) a].process (v, springDispA * (0.94 + 0.12 * kApHash[a % 16]));
                        v = sp.lp.process (v);
                        v = sp.hp.process (v);
                        out[c] += w[k] * v;
                        const double g2 = std::min (0.999, sp.gain);
                        const double inG = 1.4 * std::sqrt (std::max (0.001, 1.0 - g2 * g2)) / wNorm;
                        sp.delay.push (inGainFreeze * inG * inSrc[c] + (frozenNow ? 0.99999 : sp.gain) * v);
                    }
                directL = out[0];
                directR = out[1];
                aL = directL;
                aR = directR;
            }
            {
                if (diffMixNow > 0.0)
                {
                    double dl = aL, dr = aR;
                    for (int k = 0; k < 6; ++k)
                    {
                        dl = diffuser[(size_t) k].process (dl, diffGainNow);
                        dr = diffuser[(size_t) (6 + k)].process (dr, diffGainNow);
                    }
                    aL += diffMixNow * (dl - aL);
                    aR += diffMixNow * (dr - aR);
                }
                gInject += dInj;
                gApG += dApG;
                const double mid = 0.5 * (aL + aR), side = 0.5 * (aL - aR);
                const double inj = gInject * (spring ? 1.0 : inGainFreeze);

                std::array<double, kLines> y;
                double oL = 0.0, oR = 0.0;
                for (int i = 0; i < kLines; ++i)
                {
                    auto& ln = lines[(size_t) i];
                    ln.dNow += ln.dStep;
                    double v = ln.delay.read (ln.dNow);
                    v = ln.ap.process (v, gApG);
                    if (! frozenNow)
                    {
                        v = ln.low.process (v);
                        v = ln.high.process (v);
                        v *= ln.gain;
                    }
                    else
                        v *= 0.99999;
                    y[(size_t) i] = v;
                    oL += outA[(size_t) i] * v;
                    oR += outB[(size_t) i] * v;
                }
                mixHadamard (y);
                for (int i = 0; i < kLines; ++i)
                {
                    const double in = inj * (mid * inP[(size_t) i] + side * inQ[(size_t) i]);
                    lines[(size_t) i].delay.push (y[(size_t) i] + in);
                }
                tailL = oL * 0.25;
                tailR = oR * 0.25;
                if (spring)
                {
                    tailL = 0.62 * directL + 1.06 * tailL;
                    tailR = 0.62 * directR + 1.06 * tailR;
                }
            }

            if (vintage)
            {
                tailL = convOut[0].process (tailL);
                tailR = convOut[1].process (tailR);
            }

            const double shape = shapeGain();
            tailPk = std::max (tailPk, std::max (std::abs (tailL), std::abs (tailR)) * shape);

            // ---- sum, dynamics, output EQ
            gTail += dTail;
            gEarly += dEarly;
            gDyn += dDyn;
            double wl = (eL * gEarly + tailL * gTail * shape) * gDyn;
            double wr = (eR * gEarly + tailR * gTail * shape) * gDyn;
            if (eqOn[0])
            {
                wl = eqLs[0].process (wl);
                wr = eqLs[1].process (wr);
            }
            if (eqOn[1])
            {
                wl = eqLb[0].process (wl);
                wr = eqLb[1].process (wr);
            }
            if (eqOn[2])
            {
                wl = eqHb[0].process (wl);
                wr = eqHb[1].process (wr);
            }
            if (eqOn[3])
            {
                wl = eqHs[0].process (wl);
                wr = eqHs[1].process (wr);
            }

            // ---- stereo: decorrelation then width
            gDec += dDec;
            if (gDec > 0.005)
            {
                double dl = wl, dr = wr;
                for (int k = 0; k < 4; ++k)
                {
                    dl = decorL[(size_t) k].process (dl, 0.55);
                    dr = decorR[(size_t) k].process (dr, 0.55);
                }
                wl += gDec * (dl - wl);
                wr += gDec * (dr - wr);
            }
            gWidth += dWidth;
            {
                const double mid = 0.5 * (wl + wr), side = 0.5 * (wl - wr) * gWidth;
                wl = mid + side;
                wr = mid - side;
            }

            // ---- analog noise floor
            gAnalog += dAnalog;
            if (gAnalog > 0.002)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const double nz = noiseRng.bipolar();
                    const double hp = nz - noisePrev[c];
                    noisePrev[c] = nz;
                    (c == 0 ? wl : wr) += hp * 0.5 * analogAmp;
                }
            }

            gWet += dWet;
            gDry += dDry;
            double outL, outR;
            if (p.mono)
            {
                const double wm = 0.5 * (wl + wr) * gWet;
                outL = outR = inL * gDry + wm;
            }
            else
            {
                outL = inL * gDry + wl * gWet;
                outR = inR * gDry + wr * gWet;
            }
            outL = softLimit (outL);
            outR = softLimit (outR);
            if (! std::isfinite (outL) || ! std::isfinite (outR))
            {
                bad = true;
                outL = outR = 0.0;
            }
            l[idx] = (float) outL;
            r[idx] = (float) outR;
            outPk[0] = std::max (outPk[0], std::abs (outL));
            outPk[1] = std::max (outPk[1], std::abs (outR));
        }

        n0 += cnt;
        ctrlPos += cnt;
        if (ctrlPos >= kControl) // chunk complete: land exactly on the targets
        {
            ctrlPos = 0;
            gTail = sTailG.v;
            gEarly = sEarlyG.v;
            gWet = sWetG.v;
            gDry = sDryG.v;
            gWidth = sWidth.v;
            gDec = sDecor.v;
            gPre = preSamples.v;
            gDyn = newDyn;
            gApG = apGainNow;
            gInject = injTarget;
            gAnalog = sAnalog.v;
            gDrive = sDrive.v;
            injectNow = gInject;
        }
    }
    rp.gTail = gTail, rp.gEarly = gEarly, rp.gWet = gWet, rp.gDry = gDry, rp.gWidth = gWidth, rp.gDec = gDec;
    rp.gPre = gPre, rp.gDyn = gDyn, rp.gInject = gInject, rp.gApG = gApG, rp.gAnalog = gAnalog, rp.gDrive = gDrive;
    rp.dTail = dTail, rp.dEarly = dEarly, rp.dWet = dWet, rp.dDry = dDry, rp.dWidth = dWidth, rp.dDec = dDec;
    rp.dPre = dPre, rp.dDyn = dDyn, rp.dApG = dApG, rp.dAnalog = dAnalog, rp.dDrive = dDrive, rp.dInj = dInj;
    rp.newDyn = newDyn, rp.injTarget = injTarget;

    if (bad)
        reset();

    m.inPeak[0] = inPk[0];
    m.inPeak[1] = inPk[1];
    m.outPeak[0] = outPk[0];
    m.outPeak[1] = outPk[1];
    m.dynReductionDb = dynGainDb;
    m.tailPeak = tailPk;
    m.shapeOpen = shapeKind == 0 ? true : shapeActive;
}
} // namespace ofx::reverb
