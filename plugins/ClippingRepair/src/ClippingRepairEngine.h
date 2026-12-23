// Officina Clipping Repair - peak rebuilding engine (no JUCE). GPLv3.
//
// Frames of N samples every N/2 (sqrt-Hann at analysis and synthesis). A frame that holds samples at or above
// the threshold is rebuilt by an accelerated, shrinkage-based iteration: spectral shrinkage with a falling noise
// floor, then a projection that keeps the reliable samples and lets the flagged ones only grow in magnitude
// (same sign). The work of one frame is spread over the hop that follows its capture, in slices of at most 64
// samples, so the cost per host block is flat; the result does not depend on the block size.
#pragma once

#include "ClippingRepairLevels.h"

#include <ofx/dsp/Fft.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::clippingrepair
{
enum Quality
{
    kFast = 0,
    kNormal,
    kHigh
};

struct Params
{
    double thresholdDb = -0.3;
    int quality = kNormal;
    double strength = 1.0; ///< 0..1
    double outGainDb = 0.0;
    bool addedOnly = false;
};

/** Real FFT of a power-of-two size through a complex FFT of half the size. Bins 0 .. N/2. */
class RealFft
{
public:
    void prepare (int size)
    {
        n = size;
        m = size / 2;
        int order = 0;
        while ((1 << order) < m)
            ++order;
        half.setOrder (order);
        buf.assign ((size_t) m, dsp::Cpx {});
        tw.resize ((size_t) m + 1);
        for (int k = 0; k <= m; ++k)
        {
            const double a = -dsp::kTwoPi * k / n;
            tw[(size_t) k] = { std::cos (a), std::sin (a) };
        }
    }

    int numBins() const noexcept { return m + 1; }

    /** x: N real samples, out: N/2 + 1 bins. */
    void forward (const double* x, dsp::Cpx* out) noexcept
    {
        for (int k = 0; k < m; ++k)
            buf[(size_t) k] = { x[2 * k], x[2 * k + 1] };
        half.forward (buf.data());
        for (int k = 0; k <= m; ++k)
        {
            const dsp::Cpx a = buf[(size_t) (k % m)];
            const dsp::Cpx b = dsp::conj (buf[(size_t) ((m - k) % m)]);
            const dsp::Cpx even { 0.5 * (a.re + b.re), 0.5 * (a.im + b.im) };
            const dsp::Cpx d { 0.5 * (a.re - b.re), 0.5 * (a.im - b.im) };
            const dsp::Cpx odd { d.im, -d.re }; // d / i
            out[k] = even + tw[(size_t) k] * odd;
        }
    }

    /** bins: N/2 + 1 bins (their imaginary parts at 0 and N/2 are ignored), out: N real samples. */
    void inverse (const dsp::Cpx* bins, double* out) noexcept
    {
        for (int k = 0; k < m; ++k)
        {
            const dsp::Cpx a = bins[k];
            const dsp::Cpx b = dsp::conj (bins[m - k]);
            const dsp::Cpx even { 0.5 * (a.re + b.re), 0.5 * (a.im + b.im) };
            const dsp::Cpx d { 0.5 * (a.re - b.re), 0.5 * (a.im - b.im) };
            const dsp::Cpx odd = d * dsp::conj (tw[(size_t) k]);
            buf[(size_t) k] = { even.re - odd.im, even.im + odd.re }; // even + i * odd
        }
        half.inverse (buf.data());
        for (int k = 0; k < m; ++k)
        {
            out[2 * k] = buf[(size_t) k].re;
            out[2 * k + 1] = buf[(size_t) k].im;
        }
    }

private:
    int n = 0, m = 0;
    dsp::Fft half;
    std::vector<dsp::Cpx> buf, tw;
};

class Engine
{
public:
    static constexpr int kSlice = 64;          ///< most samples between two top-ups of the iterations
    static constexpr double kRangeDb = 65.0;   ///< how far the shrinkage floor falls over the iterations
    static constexpr double kSafety = 32.0;    ///< output bound
    static constexpr double kFlagMargin = 0.999;

    static int frameSizeFor (double fs) noexcept { return fs <= 50000.0 ? 2048 : fs <= 100000.0 ? 4096 : 8192; }

    static int iterationsFor (int quality, double fs) noexcept
    {
        if (quality == kFast)
            return 15;
        if (quality == kNormal)
            return 30;
        return fs > 50000.0 ? 45 : 60;
    }

    static double momentumFor (int quality) noexcept { return quality == kFast ? 0.6 : 0.85; }

    /** Allocates everything (not for the audio thread). */
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        N = frameSizeFor (fs);
        hop = N / 2;
        mask = 2 * N - 1;
        rfft.prepare (N);
        win.resize ((size_t) N);
        for (int i = 0; i < N; ++i)
            win[(size_t) i] = std::sin (dsp::kPi * i / N); // sqrt of the periodic Hann window
        spec.assign ((size_t) N / 2 + 1, dsp::Cpx {});
        for (auto& c : ch)
        {
            c.ring.assign ((size_t) (2 * N), 0.0f);
            c.sgn.assign ((size_t) (2 * N), (std::int8_t) 0);
            c.acc.assign ((size_t) (2 * N), 0.0);
            c.xw.assign ((size_t) N, 0.0);
            c.z.assign ((size_t) N, 0.0);
            c.y.assign ((size_t) N, 0.0);
            c.v.assign ((size_t) N, 0.0);
            c.fsg.assign ((size_t) N, (std::int8_t) 0);
        }
        const double c20 = 1.0 - std::exp (-1.0 / (0.02 * fs));
        strength.c = gain.c = c20;
        reset();
    }

    /** Clears the audio state and the statistics (not the level histogram, see histogram()). */
    void reset() noexcept
    {
        for (auto& c : ch)
        {
            std::fill (c.ring.begin(), c.ring.end(), 0.0f);
            std::fill (c.sgn.begin(), c.sgn.end(), (std::int8_t) 0);
            std::fill (c.acc.begin(), c.acc.end(), 0.0);
            std::fill (c.xw.begin(), c.xw.end(), 0.0);
            std::fill (c.z.begin(), c.z.end(), 0.0);
            std::fill (c.y.begin(), c.y.end(), 0.0);
            std::fill (c.v.begin(), c.v.end(), 0.0);
            std::fill (c.fsg.begin(), c.fsg.end(), (std::int8_t) 0);
            c.active = false;
            c.setupDone = false;
            c.done = c.total = 0;
        }
        writePos = 0;
        hopPos = 0;
        frameEnd = 0;
        loudCount = 0;
        stats = {};
        maxUnits.store (0, std::memory_order_relaxed);
    }

    /** Makes the smoothed values equal to the given ones (after prepare). */
    void snap (const Params& p) noexcept
    {
        strength.snap (clamp01 (p.strength));
        gain.snap (std::pow (10.0, p.outGainDb * 0.05));
    }

    int getLatency() const noexcept { return N + hop; }
    int getHop() const noexcept { return hop; }
    int getFrameSize() const noexcept { return N; }

    /** In place. `right` may be null: one channel only (the other is fed with silence and not written). */
    void process (float* left, float* right, int n, const Params& p) noexcept
    {
        thLin = std::pow (10.0, p.thresholdDb * 0.05);
        thFlag = thLin * kFlagMargin;
        quality = std::min ((int) kHigh, std::max ((int) kFast, p.quality));
        addedOnly = p.addedOnly;
        strength.tgt = clamp01 (p.strength);
        gain.tgt = std::pow (10.0, p.outGainDb * 0.05);
        float* io[2] = { left, right };

        int pos = 0;
        while (pos < n)
        {
            const int sl = std::min ({ kSlice, n - pos, hop - hopPos });
            pushSlice (io, pos, sl);
            hopPos += sl;
            topUp();
            if (hopPos == hop) // end of the hop: the frame must be complete; the next one starts
            {
                finishFrames();
                captureFrames();
                hopPos = 0;
            }
            emitSlice (io, pos, sl);
            pos += sl;
        }
    }

    struct Stats
    {
        std::uint64_t flagged = 0, total = 0;
        double maxBoostDb = -200.0; ///< largest rebuilt |sample| over the threshold
    };

    /** Statistics since the last call (audio thread). */
    Stats takeStats() noexcept
    {
        const Stats s = stats;
        stats = {};
        return s;
    }

    const LevelHistogram& histogram() const noexcept { return hist; }
    LevelHistogram& histogram() noexcept { return hist; }

    /** Largest number of work units (iterations, plus 1 for the start of a frame) done by one channel in one
        slice of at most 64 samples since the last reset. For tests. */
    int getMaxUnitsPerSlice() const noexcept { return maxUnits.load (std::memory_order_relaxed); }

private:
    struct Channel
    {
        std::vector<float> ring;        // input samples (sanitised), 2N
        std::vector<std::int8_t> sgn;   // 0 = reliable, +1 / -1 = flagged with the sign of the sample
        std::vector<double> acc;        // overlap-add of the rebuilt frames, 2N
        std::vector<double> xw, z, y, v; // frame work buffers
        std::vector<std::int8_t> fsg;   // flags of the frame
        bool active = false, setupDone = false;
        int done = 0, total = 0;
        double momentum = 0.85, t0 = 1.0;
    };

    struct Smooth
    {
        double cur = 0.0, tgt = 0.0, c = 0.01;
        void snap (double v) noexcept { cur = tgt = v; }
        double next() noexcept
        {
            cur += c * (tgt - cur);
            return cur;
        }
    };

    static double clamp01 (double v) noexcept { return std::min (1.0, std::max (0.0, v)); }

    // ---- input
    void pushSlice (float* const* io, int pos, int sl) noexcept
    {
        int loud[2] = { 0, 0 };
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            const float* src = io[c];
            for (int j = 0; j < sl; ++j)
            {
                float x = 0.0f;
                if (src != nullptr)
                {
                    x = src[pos + j];
                    x = std::isfinite (x) ? std::min ((float) kSafety, std::max (-(float) kSafety, x)) : 0.0f;
                    hist.add (x);
                    if (std::abs (x) > 0.001f)
                        ++loud[c];
                }
                const size_t idx = (size_t) ((writePos + j) & mask);
                s.ring[idx] = x;
                s.sgn[idx] = (std::int8_t) (std::abs ((double) x) >= thFlag ? (x > 0.0f ? 1 : -1) : 0);
            }
        }
        writePos += sl;
        loudCount += std::max (loud[0], loud[1]);
        if (loudCount >= (std::int64_t) (10.0 * fs)) // every 10 s of signal above -60 dBFS
        {
            hist.halve();
            loudCount = 0;
        }
    }

    // ---- the frame work
    void setupFrame (Channel& c) noexcept
    {
        rfft.forward (c.xw.data(), spec.data());
        double mx = 0.0;
        for (const auto& b : spec)
            mx = std::max (mx, b.re * b.re + b.im * b.im);
        c.t0 = std::sqrt (mx);
        c.setupDone = true;
    }

    void iterate (Channel& c) noexcept
    {
        const double t = c.t0 * std::exp (-(double) (c.done + 1) / (double) c.total * kRangeDb * 0.115129254649702);
        const double t2 = t * t;
        rfft.forward (c.y.data(), spec.data());
        for (auto& b : spec)
        {
            const double m2 = b.re * b.re + b.im * b.im;
            const double g = m2 > t2 ? 1.0 - t2 / m2 : 0.0;
            b.re *= g;
            b.im *= g;
        }
        rfft.inverse (spec.data(), c.v.data());
        const double mom = c.momentum;
        for (size_t n = 0; n < (size_t) N; ++n)
        {
            double zn = c.xw[n];
            const double v = c.v[n];
            if (c.fsg[n] > 0)
                zn = std::max (v, zn);
            else if (c.fsg[n] < 0)
                zn = std::min (v, zn);
            c.y[n] = zn + mom * (zn - c.z[n]);
            c.z[n] = zn;
        }
        ++c.done;
    }

    void topUp() noexcept
    {
        for (auto& c : ch)
        {
            if (! c.active)
                continue;
            const int target = std::min (c.total, (c.total * hopPos + hop - 1) / hop);
            int units = 0;
            while (c.done < target)
            {
                if (! c.setupDone)
                {
                    setupFrame (c);
                    ++units;
                }
                iterate (c);
                ++units;
            }
            if (units > maxUnits.load (std::memory_order_relaxed))
                maxUnits.store (units, std::memory_order_relaxed);
        }
    }

    void addFrame (Channel& c, const double* frame) noexcept
    {
        const std::int64_t start = frameEnd - N;
        for (int n = 0; n < N; ++n)
            c.acc[(size_t) ((start + n) & mask)] += frame[n] * win[(size_t) n];
    }

    void finishFrames() noexcept
    {
        for (auto& c : ch)
        {
            if (! c.active)
                continue;
            while (c.done < c.total) // normally nothing is left: the schedule ends exactly here
            {
                if (! c.setupDone)
                    setupFrame (c);
                iterate (c);
            }
            addFrame (c, c.z.data());
            c.active = false;
        }
    }

    void captureFrames() noexcept
    {
        frameEnd = writePos;
        const int its = iterationsFor (quality, fs);
        const double mom = momentumFor (quality);
        const std::int64_t start = frameEnd - N;
        for (auto& c : ch)
        {
            bool flagged = false;
            for (int n = 0; n < N; ++n)
            {
                const size_t idx = (size_t) ((start + n) & mask);
                c.xw[(size_t) n] = (double) c.ring[idx] * win[(size_t) n];
                c.fsg[(size_t) n] = c.sgn[idx];
                flagged = flagged || c.sgn[idx] != 0;
            }
            if (! flagged) // nothing to rebuild: the frame is the input itself
            {
                addFrame (c, c.xw.data());
                continue;
            }
            c.z = c.xw;
            c.y = c.xw;
            c.active = true;
            c.setupDone = false;
            c.done = 0;
            c.total = its;
            c.momentum = mom;
        }
    }

    // ---- output
    void emitSlice (float* const* io, int pos, int sl) noexcept
    {
        const std::int64_t first = writePos - sl - (N + hop);
        for (int j = 0; j < sl; ++j)
        {
            const double g = gain.next();
            const double st = strength.next();
            const size_t idx = (size_t) ((first + j) & mask);
            for (int c = 0; c < 2; ++c)
            {
                auto& s = ch[c];
                const double x = (double) s.ring[idx];
                const int sg = s.sgn[idx];
                double e = s.acc[idx];
                s.acc[idx] = 0.0;
                if (io[c] == nullptr)
                    continue;
                double processed = x;
                if (sg != 0)
                {
                    const double ax = std::abs (x);
                    double mag = std::isfinite (e) ? std::abs (e) : ax;
                    mag = std::min (std::max (mag, ax), 4.0 * std::max (thLin, ax));
                    e = sg > 0 ? mag : -mag;
                    processed = x + st * (e - x);
                    ++stats.flagged;
                    stats.maxBoostDb = std::max (stats.maxBoostDb, 20.0 * std::log10 (std::max (1.0e-9, std::abs (processed) / thLin)));
                }
                ++stats.total;
                double o = addedOnly ? (processed - x) * g : processed * g;
                o = std::isfinite (o) ? std::min (kSafety, std::max (-kSafety, o)) : 0.0;
                io[c][pos + j] = (float) o;
            }
        }
    }

    double fs = 44100.0;
    int N = 2048, hop = 1024;
    std::int64_t mask = 4095;
    RealFft rfft;
    std::vector<double> win;
    std::vector<dsp::Cpx> spec;
    Channel ch[2];
    std::int64_t writePos = 0, frameEnd = 0, loudCount = 0;
    int hopPos = 0, quality = kNormal;
    double thLin = 0.966, thFlag = 0.965;
    bool addedOnly = false;
    Smooth strength, gain;
    Stats stats;
    LevelHistogram hist;
    std::atomic<int> maxUnits { 0 };
};
} // namespace ofx::clippingrepair
