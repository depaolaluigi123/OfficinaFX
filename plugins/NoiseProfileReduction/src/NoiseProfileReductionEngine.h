// Profile Noise Reducer DSP: spectral downward expander whose threshold is a noise profile. GPLv3.
// Public techniques only: STFT, smoothed periodogram, per-bin expander with attack and release.
#pragma once

#include "NoiseProfileReductionCurve.h"
#include "NoiseProfileReductionIds.h"

#include <ofx/dsp/Math.h>
#include <ofx/dsp/Stft.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

namespace ofx::noiseprofilereduction
{
inline constexpr int kNumRes = 3;               // Low, Med, High: 1024, 2048, 4096 points up to 50 kHz
inline constexpr int kMaxBins = (4096 << 2) / 2 + 1;
inline constexpr int kPoints = 160;             // points of the analyzer curves
inline constexpr double kGraphLo = 20.0, kGraphHi = 20000.0;
inline constexpr double kFloorDb = -160.0;
/** Levels are spectral densities referred to 48 kHz; 0 dB is a full-scale sine seen with 2048 points. */
inline constexpr double kLevelOffsetDb = 21.0721;
inline constexpr double kMaxReductionDb = 40.0;                          // at every setting of Reduction
inline constexpr double kMinSlope = 0.57, kMaxSlope = 1.5;               // dB per dB, see slopeFor
inline constexpr double kKneeHalfDb = 4.0;                              // the knee is 2 * this wide
inline constexpr int kStateScale = 2;                                     // marker in the state: scale 1 had built-in profiles 33 dB lower
inline constexpr double kBuiltInOffsetDb = 34.0;                         // built-in profiles sit this much above their old level
// Noise-floor tracker (what is noise and what is sound, even under the line)
inline constexpr double kTrackHopMs = 11.61, kTrackKeep = 0.75;          // slow follower: 25 % of the way per 11.61 ms
inline constexpr int kTrackWindows = 8;                                  // sub-windows of the minimum
inline constexpr double kTrackWindowMs = 371.5;                          // 8 of them: about 3 s
inline constexpr double kTrackFloorDb = -60.0;                           // the floor is never lower than this under the line
inline constexpr double kNowKeep = 0.45;                                  // the snr numerator falls this fast (per 11.61 ms) and rises like `slow`
inline constexpr int kZeroRun = 64;                                      // zeros in a row that count as digital silence
inline constexpr double kSnrBiasDb = 1.2;                                // median of the snr of stationary noise is 0 dB
inline constexpr double kProtectLoDb = 3.0, kProtectWidthDb = 17.0, kProtectDepth = 0.7;
inline constexpr double kProtectRiseMs = 30.0, kProtectFallMs = 200.0; // the protection of a bin moves slowly: no gating

inline double reductionCurve (double percent) noexcept
{
    return std::pow (0.01 * std::clamp (percent, 0.0, 100.0), 1.4);
}

/** Largest reduction: the same at every setting of Reduction (the knob changes only how steeply it grows). */
inline double fullReductionDb (double) noexcept { return kMaxReductionDb; }

/** Steepest growth of the reduction (dB per dB below the line) for a setting of 0..100 %. */
inline double slopeFor (double percent) noexcept
{
    return kMinSlope + (kMaxSlope - kMinSlope) * reductionCurve (percent);
}

/** Reduction (dB) of something `under` dB below the profile. A gentle expander: an 8 dB wide knee centred on the
    line, never grows faster than `slope` dB per dB (so the gain does not jump when the level wavers around the
    line) and rounds off smoothly towards `full`. */
inline double reductionFor (double under, double full, double slope) noexcept
{
    if (under <= -kKneeHalfDb)
        return 0.0;
    const double x = under < kKneeHalfDb ? (under + kKneeHalfDb) * (under + kKneeHalfDb) / (4.0 * kKneeHalfDb) : under;
    const double a = slope * x, q = a / full;
    return a / std::cbrt (1.0 + q * q * q);
}

/** Frame sizes and latency double above 50 kHz and again above 100 kHz (same resolution in Hz). */
inline int rateShift (double fs) noexcept { return fs <= 50000.0 ? 0 : fs <= 100000.0 ? 1 : 2; }
inline int frameOrder (int res, int shift) noexcept { return 10 + res + shift; }
inline int latencyFor (double fs) noexcept { return 5120 << rateShift (fs); }

inline double smooth01 (double t) noexcept
{
    t = std::clamp (t, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

/** |X|^2 of a bin for a level of 0 dB. */
inline double powerAtZeroDb (int frame, double fs) noexcept
{
    return frame * (fs / 48000.0) * std::pow (10.0, 0.1 * kLevelOffsetDb);
}

/** Control settings for one block. Only doubles, so two of them can be compared with memcmp. */
struct Settings
{
    double threshold = 0, reduction = 0, attackMs = 30, releaseMs = 400, shelfFreq = 4000, shelfGain = 0;
    double shelfWidth = 2.0;  ///< octaves from no effect to the full gain
    double curveMode = 0.0;   ///< 1 = the curve of points replaces the shelf
};

/** Level (dB) against frequency, on a linear grid: points at 0, hzPerPoint, 2 hzPerPoint ... */
struct Profile
{
    int count = 0;
    float hzPerPoint = 0.0f;
    std::array<float, kMaxBins> db {};

    bool valid() const noexcept { return count > 1; }

    double at (double hz) const noexcept
    {
        const double x = std::clamp (hz / hzPerPoint, 0.0, (double) (count - 1));
        const int i = std::min ((int) x, count - 2);
        return db[(size_t) i] + (x - i) * (db[(size_t) i + 1] - db[(size_t) i]);
    }
};

/** Built-in profiles: typical shapes, to be placed on the real noise with the threshold. */
inline double builtInShape (int source, double hz) noexcept
{
    const double f = std::max (hz, 10.0);
    auto above = [f] (double corner) { return std::max (0.0, std::log2 (f / corner)); };
    auto below = [f] (double corner) { return std::max (0.0, std::log2 (corner / f)); };
    switch (source)
    {
        case kPink: return -95.0 - 3.01 * std::log2 (f / 1000.0);
        case kTapeHiss: return -106.0 + 14.0 * smooth01 (std::log2 (f / 500.0) / 4.0);
        case kRecordSurface: return -98.0 + 6.0 * std::min (below (200.0), 4.0) - 3.0 * above (3000.0);
        case kVentilation: return std::max (-112.0, -78.0 - 6.0 * above (150.0));
        case kRumble: return std::max (-116.0, -70.0 - 12.0 * above (60.0));
        case kFan:
        {
            const double d = std::log2 (f / 500.0) / 1.6;
            return -106.0 + 22.0 * std::exp (-0.5 * d * d);
        }
        default: return -95.0;
    }
}

inline double builtInLevel (int source, double hz) noexcept { return kBuiltInOffsetDb + builtInShape (source, hz); }

/** High shelf applied to the profile (not to the audio): a first-order analogue shelf whose upper corner is at
    shelfFreq (about 70 % of the gain there with width 2); the slope is set by the width. */
inline double shelfDb (const Settings& s, double hz) noexcept
{
    if (s.shelfGain == 0.0 || hz <= 0.0)
        return 0.0;
    const double g = std::pow (10.0, 0.1 * std::abs (s.shelfGain));
    const double x = std::pow (hz / s.shelfFreq, 4.0 / std::max (s.shelfWidth, 0.01));
    const double db = 10.0 * std::log10 ((1.0 + g * x) / (1.0 + x));
    return s.shelfGain < 0.0 ? -db : db;
}

inline bool curveIsOn (const Settings& s) noexcept { return s.curveMode > 0.5; }

/** What is added to the profile line besides the threshold: the shelf, or in Curve mode the sum of the points. */
inline double shapeDb (const Settings& s, const CurveGrid& curve, double hz) noexcept
{
    return curveIsOn (s) ? curve.at (hz) : shelfDb (s, hz);
}

/** What the analyzer draws: written by the audio thread, read by the GUI. */
struct AnalyzerData
{
    std::array<std::atomic<float>, kPoints> input, output, profile;
    std::atomic<unsigned> frames { 0 };

    AnalyzerData()
    {
        for (auto* a : { &input, &output, &profile })
            for (auto& v : *a)
                v.store ((float) kFloorDb);
    }
    static double frequency (int point) noexcept
    {
        return kGraphLo * std::pow (kGraphHi / kGraphLo, (double) point / (kPoints - 1));
    }
};

/** Everything that depends on the resolution but not on the channel. */
struct Table
{
    int frame = 0, bins = 0, hop = 0;
    double zeroPower = 1.0;
    std::vector<double> profileDb; // profile on the grid of this resolution
    std::vector<double> threshold; // |X|^2 under which a bin is noise
    std::vector<double> hiW, loK, protW; // per bin: highs weight H, lows weight (1 - 0.5 (1 - B)) * (1 + 0.12 H), protection width
    std::array<int, kPoints> lo {}, hi {};
    std::vector<double> gridPos; // position of every bin on the grid of the curve

    void prepare (int res, double fs)
    {
        frame = 1 << frameOrder (res, rateShift (fs));
        bins = frame / 2 + 1;
        hop = frame / 4;
        zeroPower = powerAtZeroDb (frame, fs);
        profileDb.assign ((size_t) bins, -95.0);
        threshold.assign ((size_t) bins, 0.0);
        gridPos.assign ((size_t) bins, 0.0);
        hiW.assign ((size_t) bins, 0.0);
        loK.assign ((size_t) bins, 1.0);
        protW.assign ((size_t) bins, kProtectWidthDb);
        for (int k = 0; k < bins; ++k)
        {
            const double f = std::max (k * fs / frame, 1.0);
            const double h = smooth01 (std::log2 (f / 1500.0) / 1.2), b = smooth01 (std::log2 (f / 300.0) / 2.0);
            hiW[(size_t) k] = h;
            loK[(size_t) k] = (1.0 - 0.5 * (1.0 - b)) * (1.0 + 0.12 * h);
            protW[(size_t) k] = 17.0 - 6.0 * h;
        }
        for (int k = 0; k < bins; ++k)
            gridPos[(size_t) k] = CurveGrid::gridPosition (k * fs / frame);
        const double half = std::pow (kGraphHi / kGraphLo, 0.5 / (kPoints - 1));
        for (int p = 0; p < kPoints; ++p)
        {
            const double f = AnalyzerData::frequency (p) * frame / fs;
            lo[(size_t) p] = std::clamp ((int) std::lround (f / half), 1, bins - 1);
            hi[(size_t) p] = std::clamp ((int) std::lround (f * half), lo[(size_t) p], bins - 1);
        }
    }

    void setProfile (const Profile& learned, int source, double fs) noexcept
    {
        for (int k = 0; k < bins; ++k)
        {
            const double hz = k * fs / frame;
            profileDb[(size_t) k] = source < kNumSlots ? (learned.valid() ? learned.at (hz) : builtInLevel (kWhite, hz))
                                                       : builtInLevel (source, hz);
        }
    }

    void setThreshold (const Settings& s, const CurveGrid& curve, double fs) noexcept
    {
        const bool useCurve = curveIsOn (s);
        for (int k = 0; k < bins; ++k)
        {
            const double shape = useCurve ? curve.atPosition (gridPos[(size_t) k]) : shelfDb (s, k * fs / frame);
            threshold[(size_t) k] = zeroPower
                                    * std::pow (10.0, 0.1 * (std::max (profileDb[(size_t) k], kFloorDb) + s.threshold + shape));
        }
    }
};

/** Averages the power spectrum of the two channels while Learn is on. It reads the input directly, without
    the delay of the processing, so that it hears exactly what is played between the two clicks. */
class Learner
{
public:
    void prepare (int order)
    {
        for (auto& s : stft)
            s.prepare (order, 4);
        framePower.assign ((size_t) stft[0].getNumBins(), 0.0);
        sum = framePower;
        start();
    }

    void start() noexcept
    {
        for (auto& s : stft)
            s.reset();
        std::fill (sum.begin(), sum.end(), 0.0);
        frames = 0;
        skip = kHopsPerFrame - 1; // the first frame without the zeros of the reset is the fourth
        zeroRun = 0;
        clean = false;
        bestPartial = 0.0;
    }

    void process (float l, float r) noexcept
    {
        // Digital silence (stopped transport) is not noise: frames that contain it do not count.
        zeroRun = std::abs (l) + std::abs (r) > 0.0f ? 0 : zeroRun + 1;
        if (zeroRun >= 64)
            skip = kHopsPerFrame;
        stft[0].process (l, [this] (dsp::Cpx* b, int nb) { store (b, nb, 0.0); });
        stft[1].process (r, [this] (dsp::Cpx* b, int nb) { store (b, nb, 1.0); add (nb); });
    }

    int getFrames() const noexcept { return frames; }
    /** Mean |X|^2 of a bin; only with getFrames() > 0. */
    double mean (int k) const noexcept { return sum[(size_t) k] / (2.0 * frames); }

private:
    static constexpr int kHopsPerFrame = 4;

    void store (const dsp::Cpx* b, int nb, double keep) noexcept
    {
        for (int k = 0; k < nb; ++k)
            framePower[(size_t) k] = keep * framePower[(size_t) k] + b[k].re * b[k].re + b[k].im * b[k].im;
    }

    void add (int nb) noexcept
    {
        if (skip > 0)
        {
            // A partly silent frame: only used, the fullest one, if the capture is too short for a whole frame.
            --skip;
            double total = 0.0;
            for (int k = 0; k < nb; ++k)
                total += framePower[(size_t) k];
            if (clean || total <= bestPartial)
                return;
            bestPartial = total;
            sum = framePower; // same size: no allocation
            frames = 1;
            return;
        }
        if (! clean)
        {
            clean = true;
            frames = 0;
            std::fill (sum.begin(), sum.end(), 0.0);
        }
        for (int k = 0; k < nb; ++k)
            sum[(size_t) k] += framePower[(size_t) k];
        ++frames;
    }

    dsp::Stft stft[2];
    std::vector<double> framePower, sum;
    int frames = 0, skip = 0, zeroRun = 0;
    bool clean = false;
    double bestPartial = 0.0;
};

/** One channel at one resolution. */
class Engine
{
public:
    void prepare (int order)
    {
        stft.prepare (order, 4);
        const size_t bins = (size_t) stft.getNumBins();
        for (auto* v : { &power, &smoothed, &reductionDb, &gain, &targetDb, &ew, &slow, &now, &floorPow, &closedMin, &protect, &prot, &snrDb })
            v->assign (bins, 0.0);
        windows.assign (bins * kTrackWindows, 0.0);
        prefix.assign (bins + 1, 0.0);
        reset();
    }

    void reset() noexcept
    {
        stft.reset();
        std::fill (smoothed.begin(), smoothed.end(), 0.0);
        std::fill (reductionDb.begin(), reductionDb.end(), 0.0);
        tracking = false;
        protStarted = false;
        zeroRun = 0;
        sinceZero = 0; // the frames of the first N samples contain the zeros of the reset
    }

    /** snr (dB) of a bin at the last frame; only bins that were under the line at that frame are meaningful. */
    const std::vector<double>& lastSnrDb() const noexcept { return snrDb; }

    /** `publish` is called after every frame with the powers before and after the reduction. */
    template <class Publish>
    float process (float x, const Table& t, const Settings& s, double fs, bool learning, Publish&& publish) noexcept
    {
        // Digital silence is not noise: frames whose window contains a run of zeros do not touch the tracker.
        zeroRun = x == 0.0f ? zeroRun + 1 : 0;
        sinceZero = zeroRun >= kZeroRun ? 0 : std::min (sinceZero + 1, 1 << 30);
        const bool complete = sinceZero >= stft.getLatencySamples();
        return stft.process (x, [&] (dsp::Cpx* bins, int nb)
        {
            frame (bins, nb, t, s, fs, learning, complete);
            publish (power.data(), gain.data());
        });
    }

private:
    /** Followers of the power (a few bins wide) and the minimum of the slow one over about 3 s: the floor of what is always there. */
    void track (int nb, const Table& t, double hopMs) noexcept
    {
        prefix[0] = 0.0;
        for (int k = 0; k < nb; ++k)
            prefix[(size_t) k + 1] = prefix[(size_t) k] + power[(size_t) k];
        const double c = 1.0 - std::pow (kTrackKeep, hopMs / kTrackHopMs);
        const double cNow = 1.0 - std::pow (kNowKeep, hopMs / kTrackHopMs);
        const double low = std::pow (10.0, 0.1 * kTrackFloorDb);
        const size_t n = (size_t) nb;
        const int length = std::max (1, (int) std::lround (kTrackWindowMs / hopMs));
        for (int k = 0; k < nb; ++k)
        {
            const int w = std::max (3, (int) std::lround (0.02 * k));
            const int lo = std::max (0, k - w), hi = std::min (nb - 1, k + w);
            const double mean = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (hi - lo + 1);
            ew[(size_t) k] = mean;
            const double lineFloor = t.threshold[(size_t) k] * low;
            double& sl = slow[(size_t) k];
            double& nw = now[(size_t) k];
            sl = tracking ? sl + (mean - sl) * c : mean;
            nw = tracking ? nw + (mean - nw) * (mean > nw ? c : cNow) : mean; // rises like `slow`, falls faster
            sl = std::max (sl, lineFloor);
            nw = std::max (nw, lineFloor);
        }
        if (! tracking)
        {
            tracking = true;
            for (int k = 0; k < nb; ++k)
            {
                for (int w = 0; w < kTrackWindows; ++w)
                    windows[(size_t) w * n + (size_t) k] = slow[(size_t) k];
                closedMin[(size_t) k] = slow[(size_t) k];
            }
            current = 0;
            inWindow = 0;
        }
        else if (++inWindow >= length)
        {
            inWindow = 0;
            current = (current + 1) % kTrackWindows;
            for (int k = 0; k < nb; ++k)
            {
                windows[(size_t) current * n + (size_t) k] = slow[(size_t) k];
                double m = windows[(size_t) ((current + 1) % kTrackWindows) * n + (size_t) k];
                for (int w = 2; w < kTrackWindows; ++w)
                    m = std::min (m, windows[(size_t) ((current + w) % kTrackWindows) * n + (size_t) k]);
                closedMin[(size_t) k] = m;
            }
        }
        double* curW = &windows[(size_t) current * n];
        for (int k = 0; k < nb; ++k)
        {
            curW[k] = std::min (curW[k], slow[(size_t) k]);
            floorPow[(size_t) k] = std::max (std::min (closedMin[(size_t) k], curW[k]), t.threshold[(size_t) k] * low);
        }
    }

    void frame (dsp::Cpx* b, int nb, const Table& t, const Settings& s, double fs, bool learning, bool complete) noexcept
    {
        for (int k = 0; k < nb; ++k)
            power[(size_t) k] = b[k].re * b[k].re + b[k].im * b[k].im;
        const double hopMs = 1000.0 * t.hop / fs;
        if (complete)
            track (nb, t, hopMs); // otherwise frozen: digital silence in the window does not lower the floor
        if (learning)
        {
            std::fill (reductionDb.begin(), reductionDb.end(), 0.0);
            std::fill (gain.begin(), gain.end(), 1.0);
            return;
        }

        // attack: time to complete about 95 % of the change; release: about 86 % of the return
        const double attack = 1.0 - std::exp (-3.0 * hopMs / std::max (0.01, s.attackMs));
        const double release = 1.0 - std::exp (-2.0 * hopMs / std::max (0.01, s.releaseMs));
        const double full = fullReductionDb (s.reduction), slope = slopeFor (s.reduction);

        // Pass 1: level of every bin against the profile, and the reduction it asks for.
        for (int k = 0; k < nb; ++k)
        {
            // Level estimate: five neighbouring bins, then time (fast when rising). A single bin of noise
            // jumps by tens of dB from frame to frame and would be heard as "musical noise".
            const int lo = std::max (0, k - 2), hi = std::min (nb - 1, k + 2);
            double p = 0.0;
            for (int j = lo; j <= hi; ++j)
                p += power[(size_t) j];
            p /= hi - lo + 1;
            double& sm = smoothed[(size_t) k];
            sm += (p - sm) * (p > sm ? 0.6 : 0.35);

            const double over = 10.0 * std::log10 ((sm + 1.0e-30) / (t.threshold[(size_t) k] + 1.0e-30));
            const double target = reductionFor (-over, full, slope);
            targetDb[(size_t) k] = target;
            // How far over the floor of the noise this bin is: sound that is under the line but is not the noise.
            if (target > 0.0 && complete)
            {
                const double snr = 10.0 * std::log10 (std::max (now[(size_t) k], 0.5 * ew[(size_t) k]) / floorPow[(size_t) k])
                                   - kSnrBiasDb;
                snrDb[(size_t) k] = snr;
                protect[(size_t) k] = smooth01 ((snr - kProtectLoDb) / t.protW[(size_t) k]); // raw, smoothed below
            }
            else
                protect[(size_t) k] = 0.0;
        }

        // Protection of every bin: the raw value is averaged over the neighbouring bins and then followed slowly in time,
        // so that the gain of a bin never moves like a gate. Frozen tracker (digital silence): none.
        if (! complete)
        {
            std::fill (prot.begin(), prot.end(), 0.0);
            protStarted = false;
        }
        else
        {
            prefix[0] = 0.0;
            for (int k = 0; k < nb; ++k)
                prefix[(size_t) k + 1] = prefix[(size_t) k] + protect[(size_t) k];
            const double up = 1.0 - std::exp (-hopMs / kProtectRiseMs), down = 1.0 - std::exp (-hopMs / kProtectFallMs);
            for (int k = 0; k < nb; ++k)
            {
                const int w = std::max (4, (int) std::lround (0.1 * k));
                const int lo = std::max (0, k - w), hi = std::min (nb - 1, k + w);
                const double mean = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (hi - lo + 1);
                double& pr = prot[(size_t) k];
                pr = protStarted ? pr + (mean - pr) * (mean > pr ? up : down) : mean;
            }
            protStarted = true;
        }

        // Pass 2: keep what surrounds audible sound. A bin is reduced no more than the mean of its neighbours
        // (wider at high frequencies), so the bins next to a tone above the line do not become deep holes.
        // It only lowers the reduction: a tone above the line is never touched. What the tracker finds to be
        // sound over the floor of the noise is reduced less, even under the line.
        prefix[0] = 0.0;
        for (int k = 0; k < nb; ++k)
            prefix[(size_t) k + 1] = prefix[(size_t) k] + targetDb[(size_t) k];
        for (int k = 0; k < nb; ++k)
        {
            const int w = std::max (2, (int) std::lround (0.06 * k));
            const int lo = std::max (0, k - w), hi = std::min (nb - 1, k + w);
            const double mean = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (hi - lo + 1);
            targetDb[(size_t) k] = std::min (targetDb[(size_t) k], mean) * t.loK[(size_t) k]
                                    * (1.0 - (kProtectDepth + 0.2 * t.hiW[(size_t) k]) * prot[(size_t) k]);
        }

        // Pass 3: attack is how fast the reduction gives way when sound appears (target below the current
        // reduction; faster the bigger the step), release how slowly it returns afterwards. Then the gain.
        for (int k = 0; k < nb; ++k)
        {
            const double target = targetDb[(size_t) k];
            double& r = reductionDb[(size_t) k];
            const double coeff = target < r ? std::max (attack, smooth01 ((r - target - 9.0) / 6.0)) : release;
            r += (target - r) * coeff;
            const double g = std::pow (10.0, -0.05 * r);
            gain[(size_t) k] = g;
            b[k].re *= g;
            b[k].im *= g;
        }
    }

    dsp::Stft stft;
    std::vector<double> power, smoothed, reductionDb, gain, targetDb, prefix;
    std::vector<double> prot, ew, slow, now, floorPow, closedMin, windows, protect, snrDb;
    int current = 0, inWindow = 0, zeroRun = 0, sinceZero = 0;
    bool tracking = false, protStarted = false;
};
} // namespace ofx::noiseprofilereduction
