// Broadband Noise Reducer DSP: spectral Wiener-style noise reduction with decision-directed a-priori SNR. GPLv3.
// Public techniques only: STFT, decision-directed estimation, minimum-statistics noise tracking.
#pragma once

#include <ofx/dsp/Math.h>
#include <ofx/dsp/Stft.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>

namespace ofx::broadbandnoisereducer
{
inline constexpr int kNumSizes = 5;      // 512 ... 8192
inline constexpr int kCells = 96;        // noise-profile cells on a log-frequency axis (resolution independent)
inline constexpr int kMaxBins = 4097;
inline constexpr double kBeta = 3.0;     // Wiener over-subtraction: gain = xi / (xi + beta)
inline constexpr double kTrackerBias = 1.8; // minimum-statistics bias compensation (see SPEC)
inline constexpr int kTrackerSubWindows = 4;

inline int frameOrder (int sizeIdx) { return 9 + sizeIdx; }
inline int frameSize (int sizeIdx) { return 512 << sizeIdx; }

/** Control settings for one block. Only doubles, so two of them can be compared with memcmp. */
struct Settings
{
    double mode = 0, adaptive = 0, deHiss = 0, noiseOnly = 0, amount = 0, thr = 0, red = 0, attackMs = 0,
           releaseMs = 0, smoothing = 0, transients = 0, hfFreq = 0, hfGain = 0, bandQ = 1, hissRed = 0,
           hissCut = 0, warmth = 0;
    double bandFreq[5] = {}, bandThr[5] = {}, bandRed[5] = {}, dband[6] = {};
    bool same (const Settings& o) const noexcept { return std::memcmp (this, &o, sizeof (Settings)) == 0; }
};

struct Profile
{
    float psd[kCells] = {}; // mean of |X|^2 / N per cell (linear power, independent of the frame size)
    bool valid = false;
};

inline int cellOfFrequency (double hz, double nyquist) noexcept
{
    if (hz < 50.0)
        return 0;
    const double t = std::log (hz / 50.0) / std::log (nyquist / 50.0);
    return std::clamp (1 + (int) (t * (kCells - 1)), 1, kCells - 1);
}

/** Threshold offset (dB, +-80) and maximum reduction (dB, 0..80) that the settings give at one frequency. */
struct BinShape
{
    double thrDb = 0.0, redDb = 0.0;
};

inline double smooth01 (double t) { t = std::clamp (t, 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

inline BinShape shapeAt (const Settings& s, double hz) noexcept
{
    static constexpr double dCentres[6] = { 80.0, 250.0, 630.0, 1600.0, 4000.0, 9000.0 };
    const double baseRed = s.mode < 0.5 ? 0.4 * s.amount : s.red; // Simple: amount 0..100 -> 0..40 dB
    const double f = std::max (1.0, hz);
    const double l2 = std::log2 (f);
    double thrDb = s.mode < 0.5 ? 0.0 : s.thr, extra = 0.0;
    for (int b = 0; b < 5; ++b)
    {
        const double d = (l2 - std::log2 (std::max (20.0, s.bandFreq[b]))) * 1.5 * s.bandQ;
        const double w = std::exp (-0.5 * d * d);
        thrDb += s.bandThr[b] * w;
        extra += s.bandRed[b] * w;
    }
    if (s.mode > 2.5) // Dialogue: six band offsets, interpolated on a log-frequency axis
    {
        const double c0 = std::log2 (dCentres[0]), c5 = std::log2 (dCentres[5]);
        if (l2 <= c0) thrDb += s.dband[0];
        else if (l2 >= c5) thrDb += s.dband[5];
        else
            for (int j = 0; j < 5; ++j)
            {
                const double a = std::log2 (dCentres[j]), b = std::log2 (dCentres[j + 1]);
                if (l2 >= a && l2 < b)
                    thrDb += s.dband[j] + (s.dband[j + 1] - s.dband[j]) * (l2 - a) / (b - a);
            }
    }
    const double hf = s.hfGain * smooth01 (std::log2 (f / std::max (500.0, s.hfFreq)) + 0.5);
    thrDb += 0.5 * hf;
    extra += hf;
    if (s.deHiss > 0.5)
    {
        const double h = s.hissRed * smooth01 (std::log2 (f / std::max (1000.0, s.hissCut)) + 0.5);
        thrDb += 0.5 * h;
        extra += h;
    }
    const double wd = (l2 - std::log2 (320.0)) / 0.8;
    extra -= s.warmth * 0.01 * 6.0 * std::exp (-0.5 * wd * wd);
    return { std::clamp (thrDb, -80.0, 80.0), std::clamp (baseRed + extra, 0.0, 80.0) };
}

/** Per-bin threshold multiplier and gain floor, derived from the settings (shared by the channels). */
struct Shape
{
    std::vector<double> thrMul, floorLin;
    int sizeIdx = -1;
    double fs = 0;
    Settings key;

    void prepare() { thrMul.assign (kMaxBins, 1.0); floorLin.assign (kMaxBins, 0.1); }

    void update (const Settings& s, int size, double sampleRate)
    {
        if (size == sizeIdx && sampleRate == fs && s.same (key))
            return;
        sizeIdx = size;
        fs = sampleRate;
        key = s;
        const int N = frameSize (size), nb = N / 2 + 1;
        for (int k = 0; k < nb; ++k)
        {
            const auto b = shapeAt (s, k * fs / N);
            thrMul[(size_t) k] = std::pow (10.0, b.thrDb / 10.0);
            floorLin[(size_t) k] = std::pow (10.0, -b.redDb / 20.0);
        }
    }
};

// ------------------------------------------------------------------------------------------- graph data
inline constexpr int kPoints = 160;
inline constexpr double kGraphLo = 20.0, kGraphHi = 20000.0;
inline constexpr double kNoLevelDb = -200.0;

inline double graphFrequency (int p) noexcept
{
    return kGraphLo * std::pow (kGraphHi / kGraphLo, (double) p / (kPoints - 1));
}

/** What the graph shows: written by the audio thread (left channel), read by the editor. Levels are dB of the
    power per bin (a white noise of variance v reads 10 log10 v). `noise` is the estimate of the noise and `line`
    what is compared with the signal (noise x threshold multiplier), both from the engine. */
struct AnalyzerData
{
    std::array<std::atomic<float>, kPoints> input, output, noise, line;
    std::atomic<int> source { 0 };       // 0 none, 1 learned profile, 2 tracker
    std::atomic<unsigned> frames { 0 };

    AnalyzerData()
    {
        for (auto* a : { &input, &output, &noise, &line })
            for (auto& v : *a)
                v.store ((float) kNoLevelDb);
    }
};

/** Bin ranges of the graph points for one frame size. */
struct GridTable
{
    std::array<int, kPoints> lo {}, hi {};

    void prepare (int sizeIdx, double fs)
    {
        const int N = frameSize (sizeIdx), nb = N / 2 + 1;
        const double half = std::pow (kGraphHi / kGraphLo, 0.5 / (kPoints - 1));
        for (int p = 0; p < kPoints; ++p)
        {
            const double f = graphFrequency (p) * N / fs;
            lo[(size_t) p] = std::clamp ((int) std::lround (f / half), 1, nb - 1);
            hi[(size_t) p] = std::clamp ((int) std::lround (f * half), lo[(size_t) p], nb - 1);
        }
    }
};

struct FrameContext
{
    int sizeIdx = 2;
    double fs = 44100.0;
    const Settings* settings = nullptr;
    const Shape* shape = nullptr;
    const Profile* profile = nullptr;
    const int* cellOf = nullptr; // bin -> cell, for the current size
    bool learning = false;
    bool useTracker = false;
    bool haveSource = false;
    AnalyzerData* analyzer = nullptr; // only the first channel publishes
    const GridTable* grid = nullptr;
};

class Channel
{
public:
    void prepare()
    {
        for (int i = 0; i < kNumSizes; ++i)
            stft[i].prepare (frameOrder (i), 4);
        auto sz = [] (std::vector<double>& v) { v.assign (kMaxBins, 0.0); };
        for (auto* v : { &pw, &gt, &gs, &prevTerm, &xi, &xs, &lam, &trkSmooth, &curMin, &noiseEst, &gApplied })
            sz (*v);
        prefix.assign (kMaxBins + 1, 0.0); // running sum: one more entry than the bins
        for (auto& v : subMin)
            sz (v);
        resetState (2);
    }

    void resetState (int sizeIdx)
    {
        stft[sizeIdx].reset();
        std::fill (gt.begin(), gt.end(), 1.0);
        std::fill (gs.begin(), gs.end(), 1.0);
        std::fill (prevTerm.begin(), prevTerm.end(), 1.0);
        trackerFrames = 0;
        trackerPrimed = false;
        eSlow = -1.0;
        std::fill (cellSum.begin(), cellSum.end(), 0.0);
        std::fill (cellCnt.begin(), cellCnt.end(), 0.0);
        learnFrames = learnSkip = 0;
    }

    /** Host reset: audio history of the resolution in use (frames, gains, noise tracker). A capture in progress is kept. */
    void resetAudio (int sizeIdx) noexcept
    {
        stft[sizeIdx].reset();
        std::fill (gt.begin(), gt.end(), 1.0);
        std::fill (gs.begin(), gs.end(), 1.0);
        std::fill (prevTerm.begin(), prevTerm.end(), 1.0);
        trackerFrames = 0;
        trackerPrimed = false;
        eSlow = -1.0;
    }

    void startLearning (int sizeIdx)
    {
        std::fill (cellSum.begin(), cellSum.end(), 0.0);
        std::fill (cellCnt.begin(), cellCnt.end(), 0.0);
        learnFrames = 0;
        learnSkip = 4; // frames still containing audio from before the capture started
        (void) sizeIdx;
    }

    float process (float x, const FrameContext& c) noexcept
    {
        return stft[c.sizeIdx].process (x, [&] (dsp::Cpx* b, int nb) { frame (b, nb, c); });
    }

    /** Only one channel publishes the graph data. */
    void setPublisher (bool on) noexcept { publisher = on; }

    double getReductionDb() const noexcept { return lastReductionDb; }
    int getLearnFrames() const noexcept { return learnFrames; }
    const std::array<double, kCells>& getCellSum() const noexcept { return cellSum; }
    const std::array<double, kCells>& getCellCnt() const noexcept { return cellCnt; }

    /** Mean noise level (dB, power per bin normalised by the frame size) in the six dialogue bands. */
    void bandNoiseDb (const FrameContext& c, double* out6) const
    {
        static constexpr double edges[5] = { 150.0, 400.0, 1000.0, 2500.0, 6000.0 };
        const int N = frameSize (c.sizeIdx), nb = N / 2 + 1;
        double sum[6] = {}, cnt[6] = {};
        for (int k = 1; k < nb; ++k)
        {
            const double f = k * c.fs / N;
            int b = 0;
            while (b < 5 && f >= edges[b]) ++b;
            const double v = c.useTracker ? noiseEst[(size_t) k] / N
                                          : (double) c.profile->psd[c.cellOf[k]];
            sum[b] += v;
            cnt[b] += 1.0;
        }
        for (int b = 0; b < 6; ++b)
            out6[b] = 10.0 * std::log10 (std::max (1.0e-20, cnt[b] > 0 ? sum[b] / cnt[b] : 1.0e-20));
    }

private:
    void frame (dsp::Cpx* bins, int nb, const FrameContext& c) noexcept
    {
        const Settings& s = *c.settings;
        const int N = (nb - 1) * 2;
        const double hopSec = (N / 4) / c.fs;
        const bool noiseOnly = s.noiseOnly > 0.5;
        double eTot = 0.0;
        for (int k = 0; k < nb; ++k)
        {
            pw[(size_t) k] = bins[k].re * bins[k].re + bins[k].im * bins[k].im;
            eTot += pw[(size_t) k];
        }
        updateTracker (nb, hopSec);

        if (c.learning)
        {
            if (learnSkip > 0)
                --learnSkip;
            else
            {
                // mean power per cell for this frame, accumulated over frames
                double fs_[kCells] = {}, fc[kCells] = {};
                for (int k = 1; k < nb; ++k)
                {
                    const int cell = c.cellOf[k];
                    fs_[cell] += pw[(size_t) k] / N;
                    fc[cell] += 1.0;
                }
                for (int j = 0; j < kCells; ++j)
                    if (fc[j] > 0.0)
                    {
                        cellSum[(size_t) j] += fs_[j] / fc[j];
                        cellCnt[(size_t) j] += 1.0;
                    }
                ++learnFrames;
            }
            publish (c, nb, false);
            if (noiseOnly)
                for (int k = 0; k < nb; ++k) bins[k] = {};
            lastReductionDb = 0.0;
            return;
        }
        if (! c.haveSource)
        {
            publish (c, nb, false);
            if (noiseOnly)
                for (int k = 0; k < nb; ++k) bins[k] = {};
            lastReductionDb = 0.0;
            return;
        }

        const double alpha = 0.90 + 0.08 * s.smoothing * 0.01;
        for (int k = 0; k < nb; ++k)
        {
            const double noise = c.useTracker ? noiseEst[(size_t) k] : (double) c.profile->psd[c.cellOf[k]] * N;
            lam[(size_t) k] = std::max (noise * c.shape->thrMul[(size_t) k], 1.0e-14 * N);
        }
        for (int k = 0; k < nb; ++k)
        {
            const double gamma = pw[(size_t) k] / lam[(size_t) k];
            xi[(size_t) k] = alpha * prevTerm[(size_t) k] + (1.0 - alpha) * std::max(gamma - 1.0, 0.0);
            gammaNow = gamma;
            gt[(size_t) k] = gamma; // temporarily keeps gamma, replaced by the gain below
        }
        // smooth the a-priori SNR across frequency (protects tonal peaks, calms isolated bins)
        const int w = (int) std::lround (s.smoothing * N / 25600.0);
        prefix[0] = 0.0;
        for (int k = 0; k < nb; ++k)
            prefix[(size_t) k + 1] = prefix[(size_t) k] + xi[(size_t) k];
        for (int k = 0; k < nb; ++k)
        {
            const int lo = std::max(0, k - w), hi = std::min(nb - 1, k + w);
            xs[(size_t) k] = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (hi - lo + 1);
        }

        // transient detection from the broadband energy jump
        if (eSlow < 0.0)
            eSlow = eTot;
        const double tr = std::clamp ((eTot / (eSlow + 1.0e-30) - 2.0) / 3.0, 0.0, 1.0) * s.transients * 0.01;
        eSlow = 0.9 * eSlow + 0.1 * eTot;

        const double cr = 1.0 - std::exp (-hopSec / std::max (1.0e-3, s.attackMs * 1.0e-3));
        const double cf = 1.0 - std::exp (-hopSec / std::max (1.0e-3, s.releaseMs * 1.0e-3));
        double meanG = 0.0;
        for (int k = 0; k < nb; ++k)
        {
            const double gamma = gt[(size_t) k];
            const double fl = c.shape->floorLin[(size_t) k];
            double target = std::max (fl, xs[(size_t) k] / (xs[(size_t) k] + kBeta));
            prevTerm[(size_t) k] = target * target * gamma;
            target += (1.0 - target) * tr;
            gt[(size_t) k] = target;
            double& g = gs[(size_t) k];
            // strong evidence of signal (target near 1) opens the gate at once; noise-level bins keep the slow attack
            g += (target - g) * (target > g ? cr + (1.0 - cr) * target * target : cf);
            g = std::clamp (g, fl, 1.0);
            gApplied[(size_t) k] = g;
            const double out = noiseOnly ? 1.0 - g : g;
            bins[k].re *= out;
            bins[k].im *= out;
            meanG += g;
        }
        lastReductionDb = -dsp::gainToDb (meanG / nb);
        publish (c, nb, true);
    }

    /** Graph data of this frame: input, output (input x applied gain), the noise estimate and what is compared with
        the signal. Plain stores: it changes nothing in the audio path. */
    void publish (const FrameContext& c, int nb, bool processed) noexcept
    {
        if (! publisher || c.analyzer == nullptr || c.grid == nullptr)
            return;
        auto& a = *c.analyzer;
        const int N = (nb - 1) * 2;
        const double norm = 1.0 / (0.375 * N); // power per bin of a white noise = its variance
        const bool src = c.haveSource;
        auto db = [] (double v) { return (float) std::max (kNoLevelDb, 10.0 * std::log10 (std::max (1.0e-30, v))); };
        for (int p = 0; p < kPoints; ++p)
        {
            double in = 0.0, out = 0.0, nz = 0.0, ln = 0.0;
            const int lo = c.grid->lo[(size_t) p], hi = c.grid->hi[(size_t) p];
            for (int k = lo; k <= hi; ++k)
            {
                const double x = pw[(size_t) k];
                const double g = processed ? gApplied[(size_t) k] : 1.0;
                in += x;
                out += x * g * g;
                if (src)
                {
                    const double noise = c.useTracker ? noiseEst[(size_t) k] : (double) c.profile->psd[c.cellOf[k]] * N;
                    nz += noise;
                    ln += std::max (noise * c.shape->thrMul[(size_t) k], 1.0e-14 * N);
                }
            }
            const double inv = norm / (hi - lo + 1);
            a.input[(size_t) p].store (db (in * inv), std::memory_order_relaxed);
            a.output[(size_t) p].store (db (out * inv), std::memory_order_relaxed);
            a.noise[(size_t) p].store (src ? db (nz * inv) : (float) kNoLevelDb, std::memory_order_relaxed);
            a.line[(size_t) p].store (src ? db (ln * inv) : (float) kNoLevelDb, std::memory_order_relaxed);
        }
        a.source.store (src ? (c.useTracker ? 2 : 1) : 0, std::memory_order_relaxed);
        a.frames.fetch_add (1, std::memory_order_relaxed);
    }

    void updateTracker (int nb, double hopSec) noexcept
    {
        const int V = std::max (3, (int) std::lround (0.75 / hopSec));
        if (! trackerPrimed)
        {
            for (int k = 0; k < nb; ++k)
            {
                trkSmooth[(size_t) k] = curMin[(size_t) k] = pw[(size_t) k];
                for (auto& v : subMin)
                    v[(size_t) k] = pw[(size_t) k];
            }
            trackerPrimed = true;
            trackerFrames = 0;
        }
        for (int k = 0; k < nb; ++k)
        {
            double& sm = trkSmooth[(size_t) k];
            sm = 0.85 * sm + 0.15 * pw[(size_t) k];
            curMin[(size_t) k] = std::min (curMin[(size_t) k], sm);
        }
        if (++trackerFrames >= V)
        {
            trackerFrames = 0;
            for (int k = 0; k < nb; ++k)
            {
                for (int j = kTrackerSubWindows - 1; j > 0; --j)
                    subMin[(size_t) j][(size_t) k] = subMin[(size_t) j - 1][(size_t) k];
                subMin[0][(size_t) k] = curMin[(size_t) k];
                curMin[(size_t) k] = trkSmooth[(size_t) k];
            }
        }
        for (int k = 0; k < nb; ++k)
        {
            double m = curMin[(size_t) k];
            for (auto& v : subMin)
                m = std::min (m, v[(size_t) k]);
            noiseEst[(size_t) k] = kTrackerBias * m;
        }
    }

    dsp::Stft stft[kNumSizes];
    std::vector<double> pw, gt, gs, prevTerm, xi, xs, lam, gApplied, trkSmooth, curMin, noiseEst, prefix;
    std::vector<double> subMin[kTrackerSubWindows];
    std::array<double, kCells> cellSum {}, cellCnt {};
    double gammaNow = 0.0, eSlow = -1.0, lastReductionDb = 0.0;
    int trackerFrames = 0, learnFrames = 0, learnSkip = 0;
    bool trackerPrimed = false, publisher = false;
};
} // namespace ofx::broadbandnoisereducer
