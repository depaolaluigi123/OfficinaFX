// Resonant Peak Reducer DSP: spectral resonance suppressor. GPLv3.
// Public techniques only: STFT, smoothed periodogram, local level against a log-average reference, soft knee.
#pragma once

#include <ofx/dsp/Fft.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace ofx::resonancesuppressor
{
inline constexpr int kPoints = 160; // points of the analyzer curves
inline constexpr double kGraphLo = 20.0, kGraphHi = 20000.0;
inline constexpr double kFloorDb = -140.0;
inline constexpr double kKneeDb = 3.0;              // soft knee of the excess (dB)
inline constexpr double kSlope = 1.6;               // dB of reduction per dB of excess at depth 100 %
inline constexpr double kMaxReductionDb = 30.0;     // at depth 100 %
inline constexpr double kMinThresholdDb = 3.0, kThresholdSpanDb = 9.0; // T = 3 .. 12 dB
inline constexpr double kSmoothMs = 20.0;           // smoothing of the per-frame controls

/** Frame size: 2048 up to 50 kHz, 4096 up to 100 kHz, 8192 above (the same resolution in Hz). */
inline int frameOrderFor (double fs) noexcept { return fs <= 50000.0 ? 11 : fs <= 100000.0 ? 12 : 13; }
inline int frameSizeFor (double fs) noexcept { return 1 << frameOrderFor (fs); }

/** Controls read once per block. depth, sharpness, selectivity and link are 0..1. */
struct Settings
{
    double depth = 0.5, sharpness = 0.5, selectivity = 0.5, attackMs = 15.0, releaseMs = 120.0;
    double lowHz = 100.0, highHz = 16000.0, link = 1.0;
    double notes = 1.0; ///< 1: a peak is also compared with the peaks around it, so the partials of a note are kept
};

/** What the analyzer draws: written by the audio thread, read by the GUI. */
struct AnalyzerData
{
    std::array<std::atomic<float>, kPoints> level, reduction; // dB, dB (positive)
    std::atomic<unsigned> frames { 0 };

    AnalyzerData()
    {
        for (auto& v : level)
            v.store ((float) kFloorDb);
        for (auto& v : reduction)
            v.store (0.0f);
    }
    static double frequency (int point) noexcept
    {
        return kGraphLo * std::pow (kGraphHi / kGraphLo, (double) point / (kPoints - 1));
    }
};

/** Reduction (dB) asked by an excess (dB over the threshold) at depth 0..1: soft knee, slope kSlope, ceiling. */
inline double reductionFor (double excess, double depth) noexcept
{
    const double h = 0.5 * kKneeDb;
    const double e = excess <= -h ? 0.0 : excess < h ? (excess + h) * (excess + h) / (2.0 * kKneeDb) : excess;
    return std::min (depth * kSlope * e, depth * kMaxReductionDb);
}

/** Weight of a frequency inside the zone: 0 at the limits, 1 one third of an octave inside them. */
inline double zoneWeight (double log2Hz, double log2Low, double log2High) noexcept
{
    auto ramp = [] (double x)
    {
        return x <= 0.0 ? 0.0 : x >= 1.0 ? 1.0 : 0.5 - 0.5 * std::cos (ofx::dsp::kPi * x);
    };
    return ramp ((log2Hz - log2Low) * 3.0) * ramp ((log2High - log2Hz) * 3.0);
}

/** Overlap-add STFT of two channels at once (overlap 4, Hann). The two real signals travel in one complex FFT
    (left real, right imaginary) and are separated by symmetry, so a stereo frame costs one forward and one
    inverse transform, and the callback sees both spectra before any of them is changed (needed by Link).
    With gains of 1 the output is the input delayed by getLatencySamples() (== the frame size). */
class StereoStft
{
public:
    using Cpx = dsp::Cpx;

    void prepare (int frameOrder)
    {
        N = 1 << frameOrder;
        hop = N / 4;
        fft.setOrder (frameOrder);
        window.resize ((size_t) N);
        dsp::makeHannWindow (window.data(), N);
        double sum = 0.0;
        for (int k = 0; k < N; k += hop)
            sum += window[(size_t) k] * window[(size_t) k];
        norm = 1.0 / sum;
        frame.assign ((size_t) N, Cpx {});
        const size_t bins = (size_t) N / 2 + 1;
        specL.assign (bins, Cpx {});
        specR.assign (bins, Cpx {});
        gainL.assign (bins, 1.0);
        gainR.assign (bins, 1.0);
        for (auto* v : { &inL, &inR, &outL, &outR })
            v->assign ((size_t) N, 0.0);
        reset();
    }

    int getFrameSize() const noexcept { return N; }
    int getHopSize() const noexcept { return hop; }
    int getNumBins() const noexcept { return N / 2 + 1; }
    int getLatencySamples() const noexcept { return N; }

    void reset() noexcept
    {
        for (auto* v : { &inL, &inR, &outL, &outR })
            std::fill (v->begin(), v->end(), 0.0);
        inPos = outPos = hopCount = 0;
    }

    /** onFrame (const Cpx* left, const Cpx* right, int numBins, double* gainLeft, double* gainRight): the gains
        (real, per bin 0 .. N/2) are 1 on entry. */
    template <class FrameCallback>
    void process (float l, float r, float& yl, float& yr, FrameCallback&& onFrame) noexcept
    {
        yl = (float) outL[(size_t) outPos];
        yr = (float) outR[(size_t) outPos];
        outL[(size_t) outPos] = outR[(size_t) outPos] = 0.0;
        outPos = (outPos + 1) & (N - 1);

        inL[(size_t) inPos] = (double) l;
        inR[(size_t) inPos] = (double) r;
        inPos = (inPos + 1) & (N - 1);
        if (++hopCount >= hop)
        {
            hopCount = 0;
            runFrame (onFrame);
        }
    }

private:
    template <class FrameCallback>
    void runFrame (FrameCallback& onFrame) noexcept
    {
        for (int i = 0; i < N; ++i)
        {
            const size_t j = (size_t) ((inPos + i) & (N - 1));
            frame[(size_t) i] = { inL[j] * window[(size_t) i], inR[j] * window[(size_t) i] };
        }
        fft.forward (frame.data());

        const int nb = N / 2 + 1;
        for (int k = 0; k < nb; ++k)
        {
            const Cpx a = frame[(size_t) k];
            const Cpx b = dsp::conj (frame[(size_t) ((N - k) & (N - 1))]);
            specL[(size_t) k] = { 0.5 * (a.re + b.re), 0.5 * (a.im + b.im) };
            specR[(size_t) k] = { 0.5 * (a.im - b.im), -0.5 * (a.re - b.re) };
        }
        std::fill (gainL.begin(), gainL.end(), 1.0);
        std::fill (gainR.begin(), gainR.end(), 1.0);
        onFrame (specL.data(), specR.data(), nb, gainL.data(), gainR.data());

        for (int k = 0; k < nb; ++k)
        {
            const double gl = gainL[(size_t) k], gr = gainR[(size_t) k];
            const Cpx l = specL[(size_t) k], r = specR[(size_t) k];
            if (k == 0 || k == N / 2)
                frame[(size_t) k] = { gl * l.re, gr * r.re };
            else
            {
                frame[(size_t) k] = { gl * l.re - gr * r.im, gl * l.im + gr * r.re };
                frame[(size_t) (N - k)] = { gl * l.re + gr * r.im, -gl * l.im + gr * r.re };
            }
        }
        fft.inverse (frame.data());

        for (int i = 0; i < N; ++i)
        {
            const size_t j = (size_t) ((outPos + i) & (N - 1));
            outL[j] += frame[(size_t) i].re * window[(size_t) i] * norm;
            outR[j] += frame[(size_t) i].im * window[(size_t) i] * norm;
        }
    }

    int N = 2048, hop = 512, inPos = 0, outPos = 0, hopCount = 0;
    double norm = 1.0;
    dsp::Fft fft;
    std::vector<double> window, inL, inR, outL, outR, gainL, gainR;
    std::vector<Cpx> frame, specL, specR;
};

/** The whole processing of a stereo pair. */
class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int order = frameOrderFor (fs);
        stft.prepare (order);
        N = stft.getFrameSize();
        nb = stft.getNumBins();
        hop = stft.getHopSize();
        binHz = fs / N;
        for (auto& c : ch)
        {
            c.smooth.assign ((size_t) nb, 0.0);
            c.prefix.assign ((size_t) nb + 1, 0.0);
            c.db.assign ((size_t) nb, 0.0);
            c.dbSum.assign ((size_t) nb + 1, 0.0);
            c.raw.assign ((size_t) nb, 0.0);
            c.red.assign ((size_t) nb, 0.0);
            c.ref.assign ((size_t) nb, kFloorDb);
            c.peak.assign ((size_t) nb, kNoPeak);
            c.queue.assign ((size_t) nb, 0);
        }
        log2Bin.assign ((size_t) nb, 0.0);
        for (int k = 1; k < nb; ++k)
            log2Bin[(size_t) k] = std::log2 (k * binHz);
        const double half = std::pow (kGraphHi / kGraphLo, 0.5 / (kPoints - 1));
        for (int p = 0; p < kPoints; ++p)
        {
            const double f = AnalyzerData::frequency (p) / binHz;
            pointLo[(size_t) p] = std::clamp ((int) std::lround (f / half), 1, nb - 1);
            pointHi[(size_t) p] = std::clamp ((int) std::lround (f * half), pointLo[(size_t) p], nb - 1);
        }
        reset();
    }

    int getLatencySamples() const noexcept { return stft.getLatencySamples(); }
    int getFrameSize() const noexcept { return N; }
    void setAnalyzer (AnalyzerData* a) noexcept { analyzer = a; }

    void reset() noexcept
    {
        stft.reset();
        for (auto& c : ch)
        {
            std::fill (c.smooth.begin(), c.smooth.end(), 0.0);
            std::fill (c.red.begin(), c.red.end(), 0.0);
        }
        primed = false;
    }

    void process (float l, float r, float& yl, float& yr, const Settings& s) noexcept
    {
        stft.process (l, r, yl, yr,
                      [&] (const dsp::Cpx* a, const dsp::Cpx* b, int bins, double* ga, double* gb)
                      { frame (a, b, bins, ga, gb, s); });
    }

private:
    static constexpr double kNoPeak = -1.0e6;
    static constexpr double kTiltDb = 6.0;         // usual fall of the partials of a note, dB per octave
    static constexpr double kPeakProminence = 8.0; // dB over the surroundings to count as a neighbouring peak

    struct Channel
    {
        std::vector<double> smooth, prefix, db, dbSum, raw, red;
        std::vector<double> ref;  // log-average of the surroundings
        std::vector<double> peak; // level of the bins that stand out, tilted by kTiltDb per octave
        std::vector<int> queue;   // sliding maximum
    };

    void frame (const dsp::Cpx* a, const dsp::Cpx* b, int bins, double* ga, double* gb, const Settings& s) noexcept
    {
        // Controls move at the hop rate through a 20 ms one-pole, so they never step.
        const double hopMs = 1000.0 * hop / fs;
        const double lowL2 = std::log2 (std::clamp (s.lowHz, 10.0, 24000.0));
        const double highL2 = std::log2 (std::clamp (s.highHz, 10.0, 24000.0));
        if (! primed)
        {
            pDepth = s.depth;
            pSharp = s.sharpness;
            pSel = s.selectivity;
            pLink = s.link;
            pNotes = s.notes;
            pLow = lowL2;
            pHigh = highL2;
        }
        else
        {
            const double c = 1.0 - std::exp (-hopMs / kSmoothMs);
            pDepth += (s.depth - pDepth) * c;
            pSharp += (s.sharpness - pSharp) * c;
            pSel += (s.selectivity - pSel) * c;
            pLink += (s.link - pLink) * c;
            pNotes += (s.notes - pNotes) * c;
            pLow += (lowL2 - pLow) * c;
            pHigh += (highL2 - pHigh) * c;
        }
        const double attack = 1.0 - std::exp (-hopMs / std::max (0.1, s.attackMs));
        const double release = 1.0 - std::exp (-hopMs / std::max (0.1, s.releaseMs));

        // Zone: bins strictly between the limits can be touched.
        const int kLo = std::clamp ((int) std::floor (std::exp2 (pLow) / binHz) + 1, 1, bins - 1);
        const int kHi = std::clamp ((int) std::ceil (std::exp2 (pHigh) / binHz) - 1, 0, bins - 1);

        analyse (ch[0], a, bins, attack, release, kLo, kHi);
        analyse (ch[1], b, bins, attack, release, kLo, kHi);
        primed = true;

        std::array<double*, 2> gains { ga, gb };
        const double link = std::clamp (pLink, 0.0, 1.0);
        for (int k = kLo; k <= kHi; ++k)
        {
            double r0 = ch[0].red[(size_t) k], r1 = ch[1].red[(size_t) k];
            if (r0 > 0.0 || r1 > 0.0)
            {
                const double top = std::max (r0, r1);
                r0 += link * (top - r0);
                r1 += link * (top - r1);
                ch[0].red[(size_t) k] = r0;
                ch[1].red[(size_t) k] = r1;
            }
        }
        // Fade at the limits (after every smoothing, so outside the zone the gain is exactly 1).
        for (int k = kLo; k <= kHi; ++k)
        {
            const double l2 = log2Bin[(size_t) k];
            if (l2 >= pLow + 1.0 / 3.0 && l2 <= pHigh - 1.0 / 3.0)
                continue;
            const double w = zoneWeight (l2, pLow, pHigh);
            ch[0].red[(size_t) k] *= w;
            ch[1].red[(size_t) k] *= w;
        }
        constexpr double kDbToNeper = 0.11512925464970229; // ln (10) / 20
        for (int c = 0; c < 2; ++c)
            for (int k = kLo; k <= kHi; ++k)
            {
                const double red = ch[(size_t) c].red[(size_t) k];
                if (red > 1.0e-6)
                    gains[(size_t) c][k] = std::exp (-red * kDbToNeper);
            }
        publish (bins);
    }

    /** Level of every bin, its excess over the surroundings, and the reduction it asks for (not yet linked). */
    void analyse (Channel& c, const dsp::Cpx* x, int bins, double attack, double release, int kLo, int kHi) noexcept
    {
        const double scale = 16.0 / ((double) N * (double) N); // a full-scale sine has about 1 in its bin
        c.prefix[0] = 0.0;
        for (int k = 0; k < bins; ++k)
        {
            const double p = (x[k].re * x[k].re + x[k].im * x[k].im) * scale + 1.0e-16;
            double& v = c.smooth[(size_t) k];
            v = primed ? v + (p - v) * (p > v ? attack : release) : p;
            c.prefix[(size_t) k + 1] = c.prefix[(size_t) k] + v;
        }
        std::fill (c.red.begin(), c.red.end(), 0.0);
        if (pDepth <= 0.0 || kHi < kLo)
            return;

        // Narrow level: the smoothed power averaged over 1/24 (Sharpness 100 %) .. 1/6 octave (0 %), in dB.
        const double width = 1.0 / 24.0 + (1.0 / 6.0 - 1.0 / 24.0) * (1.0 - std::clamp (pSharp, 0.0, 1.0));
        const double up = std::exp2 (0.5 * width) - 1.0, down = 1.0 - std::exp2 (-0.5 * width);
        c.dbSum[0] = 0.0;
        for (int k = 0; k < bins; ++k)
        {
            const int hl = std::max (1, (int) (k * down + 0.5)), hh = std::max (1, (int) (k * up + 0.5));
            const int lo = std::max (0, k - hl), hi = std::min (bins - 1, k + hh);
            const double mean = (c.prefix[(size_t) hi + 1] - c.prefix[(size_t) lo]) / (hi - lo + 1);
            const double db = 3.0102999566398120 * std::log2 (mean);
            c.db[(size_t) k] = db;
            c.dbSum[(size_t) k + 1] = c.dbSum[(size_t) k] + db;
        }

        // Reference: log-average of that level over +-0.75 octave around the bin, without the central +-1/6 octave
        // (at least +-3 bins, the main lobe of the window and its smoothing). Both sides are averaged, so a
        // spectral tilt cancels. Averaging the same smoothed level on both sides of the comparison removes the
        // bias that noise would have (log of a mean against mean of logs): noise gives an excess of 0.
        const double threshold = kMinThresholdDb + kThresholdSpanDb * std::clamp (pSel, 0.0, 1.0);
        const double depth = std::clamp (pDepth, 0.0, 1.0);
        const double exclude = std::exp2 (1.0 / 6.0) - 1.0, farUp = std::exp2 (0.75), farDown = std::exp2 (-0.75);
        constexpr int kMinSide = 2;
        for (int k = 1; k < bins; ++k)
        {
            const int ex = std::max (3, (int) (k * exclude + 0.5));
            const int a1 = std::max (1, (int) (k * farDown + 0.5)), b1 = k - ex;
            const int a2 = k + ex, b2 = std::min (bins - 1, (int) (k * farUp + 0.5));
            const int n1 = b1 - a1 + 1, n2 = b2 - a2 + 1;
            const bool has1 = n1 >= kMinSide, has2 = n2 >= kMinSide;
            c.raw[(size_t) k] = 0.0;
            c.ref[(size_t) k] = c.db[(size_t) k] + 1000.0; // no surroundings: nothing can stand out
            if (! has1 && ! has2)
                continue;
            const double m1 = has1 ? (c.dbSum[(size_t) b1 + 1] - c.dbSum[(size_t) a1]) / n1 : 0.0;
            const double m2 = has2 ? (c.dbSum[(size_t) b2 + 1] - c.dbSum[(size_t) a2]) / n2 : 0.0;
            c.ref[(size_t) k] = has1 && has2 ? 0.5 * (m1 + m2) : has1 ? m1 : m2;
        }
        if (pNotes > 1.0e-3)
            compareWithPeaks (c, bins);
        for (int k = kLo; k <= kHi; ++k)
            c.raw[(size_t) k] = reductionFor (c.db[(size_t) k] - c.ref[(size_t) k] - threshold, depth);

        // Smooth over frequency with a small triangle (1 2 3 2 1) so the reduction covers the lobe of a tone.
        for (int k = kLo; k <= kHi; ++k)
        {
            double sum = 0.0;
            for (int j = -2; j <= 2; ++j)
            {
                const int q = k + j;
                if (q >= kLo && q <= kHi)
                    sum += (3 - std::abs (j)) * c.raw[(size_t) q];
            }
            c.red[(size_t) k] = sum * (1.0 / 9.0);
        }
    }

    /** Raises the reference to the neighbouring peaks: the partials of a note stand far above the gaps between them,
        but not above each other. Peaks are the bins at least kPeakProminence over their surroundings (so noise has
        none), compared after removing a fall of kTiltDb per octave; from 3/4 octave below to just over an octave
        above, where the second partial of a fundamental lies. */
    void compareWithPeaks (Channel& c, int bins) noexcept
    {
        for (int k = 1; k < bins; ++k)
        {
            const double over = c.db[(size_t) k] - c.ref[(size_t) k];
            const double missing = std::max (0.0, kPeakProminence - over);
            c.peak[(size_t) k] = missing > 20.0 ? kNoPeak : c.db[(size_t) k] + kTiltDb * log2Bin[(size_t) k] - 4.0 * missing;
        }
        const double exclude = std::exp2 (1.0 / 6.0) - 1.0, farUp = std::exp2 (1.08), farDown = std::exp2 (-0.75);
        auto side = [&] (auto first, auto last)
        {
            int head = 0, tail = 0, next = 1; // the ends of the window never move back: sliding maximum
            for (int k = 1; k < bins; ++k)
            {
                for (const int end = std::min (bins - 1, last (k)); next <= end; ++next)
                {
                    while (tail > head && c.peak[(size_t) c.queue[(size_t) tail - 1]] <= c.peak[(size_t) next])
                        --tail;
                    c.queue[(size_t) tail++] = next;
                }
                while (tail > head && c.queue[(size_t) head] < first (k))
                    ++head;
                if (tail > head)
                    c.raw[(size_t) k] = std::max (c.raw[(size_t) k], c.peak[(size_t) c.queue[(size_t) head]]);
            }
        };
        auto gap = [=] (int k) { return std::max (3, (int) (k * exclude + 0.5)); };
        std::fill (c.raw.begin(), c.raw.end(), kNoPeak);
        side ([=] (int k) { return (int) (k * farDown + 0.5); }, [=] (int k) { return k - gap (k); });
        side ([=] (int k) { return k + gap (k); }, [=] (int k) { return (int) (k * farUp + 0.5); });
        for (int k = 1; k < bins; ++k)
        {
            const double level = c.raw[(size_t) k] - kTiltDb * log2Bin[(size_t) k];
            c.ref[(size_t) k] += pNotes * std::max (0.0, level - c.ref[(size_t) k]);
        }
    }

    void publish (int bins) noexcept
    {
        if (analyzer == nullptr)
            return;
        for (int p = 0; p < kPoints; ++p)
        {
            const int lo = pointLo[(size_t) p], hi = pointHi[(size_t) p];
            double level = 0.0, red = 0.0;
            for (int k = lo; k <= hi && k < bins; ++k)
            {
                red = std::max (red, std::max (ch[0].red[(size_t) k], ch[1].red[(size_t) k]));
                level += ch[0].smooth[(size_t) k] + ch[1].smooth[(size_t) k];
            }
            level /= 2.0 * (hi - lo + 1);
            analyzer->level[(size_t) p].store ((float) std::max (kFloorDb, 10.0 * std::log10 (level + 1.0e-16)),
                                               std::memory_order_relaxed);
            analyzer->reduction[(size_t) p].store ((float) red, std::memory_order_relaxed);
        }
        analyzer->frames.fetch_add (1);
    }

    double fs = 44100.0, binHz = 21.5;
    int N = 2048, nb = 1025, hop = 512;
    bool primed = false;
    double pDepth = 0.5, pSharp = 0.5, pSel = 0.5, pLink = 1.0, pNotes = 1.0, pLow = 6.64, pHigh = 13.97;
    StereoStft stft;
    Channel ch[2];
    std::vector<double> log2Bin;
    std::array<int, kPoints> pointLo {}, pointHi {};
    AnalyzerData* analyzer = nullptr;
};
} // namespace ofx::resonancesuppressor
