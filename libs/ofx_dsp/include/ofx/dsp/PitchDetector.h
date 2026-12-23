// OfficinaFX - monophonic pitch detector (normalised square difference + multiple refinement), header only, no JUCE. GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::dsp
{
/** Streaming pitch detector for one voice or instrument.

    Method
    1. The input is decimated by the integer factor D = floor (fs / internalRate) (at least 1) with a linear-phase
       windowed-sinc low-pass (Blackman-Harris, 40 D + 1 taps, cut-off 0.4 * internal rate, stop band from 0.6 * internal rate,
       alias below -90 dB), then a 5 Hz one-pole high-pass removes the DC.
    2. Every `hopSeconds` the last W = periodsInWindow / minHz seconds are analysed: n (tau) = 2 acf (tau) / m (tau), with
       m (tau) = sum of the squares of the two overlapping parts (the normalised square difference). The ACF is computed with
       a zero padded FFT (ofx/dsp/Fft.h), m (tau) recursively.
    3. Key maxima are the maxima between a positive-going and the next negative-going zero crossing of n. The result is the
       first key maximum (period between 1 / maxHz and 1 / minHz) whose height is at least 0.9 of the highest one, refined by
       parabolic interpolation.
    4. Refinement: the lags k * tau (k = 2, 3, ...) are searched around the multiples of the current estimate, as long as
       they stay inside the usable lags (0 .. W / 2) and the peak there is high (>= 0.6 of the first one and >= 0.5); each one
       is interpolated and divided by k, so the interpolation error shrinks as 1 / k. The last accepted one is the result.
    5. voiced = clarity >= 0.8 (0.7 once voiced: hysteresis) and rms > -60 dBFS (0.001). Below that level no FFT is done.

    Cost: one hop = two complex FFTs of the smallest power of two >= 1.5 W (4096 points at 22.05 and 24 kHz with the default
    configuration, about 0.15 ms on a desktop core), plus about 40 multiply-adds per input sample for the decimation.
    With the default hop (20 ms) that is 50 analyses per second, independent of the block size; push() does the
    whole analysis on the call that completes a hop, so one block of n samples contains at most n / hop + 1 analyses.
    prepare() allocates; reset(), push() and get() do not. */
class PitchDetector
{
public:
    struct Config
    {
        double minHz = 27.5;
        double maxHz = 1400.0;
        double hopSeconds = 0.02;
        double periodsInWindow = 3.0;
        double internalRate = 22050.0;
    };

    struct Result
    {
        double hz = 0.0;       ///< frequency of the last analysis, 0 if no period was found
        double clarity = 0.0;  ///< height of the chosen maximum of n (tau), 0..1
        bool voiced = false;
        double rms = 0.0;      ///< linear RMS of the analysed window (after DC removal), 1.0 = full scale sine * 1.414
    };

    PitchDetector() = default;

    /** Allocates everything; not real-time safe. */
    void prepare (double sampleRate, const Config& c)
    {
        cfg = c;
        fs = std::max (1000.0, sampleRate);
        decim = std::max (1, (int) std::floor (fs / std::max (1000.0, cfg.internalRate) + 1.0e-9));
        fsi = fs / decim;

        // anti-alias FIR
        if (decim == 1)
            kernel.assign (1, 1.0);
        else
        {
            taps = 40 * decim + 1;
            kernel.assign ((size_t) taps, 0.0);
            const double fc = 0.4 / decim; // cycles per input sample
            const double centre = 0.5 * (taps - 1);
            double sum = 0.0;
            for (int i = 0; i < taps; ++i)
            {
                const double t = i - centre;
                const double x = kTwoPi * fc * t;
                const double sinc = std::abs (t) < 1.0e-9 ? 2.0 * fc : std::sin (x) / (kPi * t);
                kernel[(size_t) i] = sinc * blackmanHarris (i, taps);
                sum += kernel[(size_t) i];
            }
            for (auto& k : kernel)
                k /= sum;
        }
        taps = (int) kernel.size();
        hist.assign ((size_t) taps * 2, 0.0);

        winLen = std::max (64, (int) std::lround (cfg.periodsInWindow / cfg.minHz * fsi));
        tauUse = winLen / 2;
        tauMin = std::max (2, (int) std::floor (fsi / (cfg.maxHz * 1.05)));
        tauPeriodMax = std::min (tauUse - 2, (int) std::ceil (fsi / (cfg.minHz) * 1.05));
        hop = std::max (1, (int) std::lround (cfg.hopSeconds * fsi));

        int order = 6;
        while ((1 << order) < winLen + tauUse)
            ++order;
        fft.setOrder (order);
        fftBuf.assign ((size_t) fft.size(), Cpx {});
        ring.assign ((size_t) winLen, 0.0);
        frame.assign ((size_t) winLen, 0.0);
        nsdf.assign ((size_t) tauUse + 2, 0.0);
        hpCoef = std::exp (-kTwoPi * 5.0 / fsi);
        reset();
    }

    void reset() noexcept
    {
        std::fill (hist.begin(), hist.end(), 0.0);
        std::fill (ring.begin(), ring.end(), 0.0);
        histPos = 0;
        decCount = 0;
        ringPos = 0;
        filled = 0;
        hopCount = 0;
        hpX = hpY = 0.0;
        result = Result {};
    }

    /** Feeds one input sample (non-finite values count as 0). Returns true when a new result is ready. */
    bool push (double x) noexcept
    {
        if (! std::isfinite (x))
            x = 0.0;
        const int n = taps;
        hist[(size_t) histPos] = x;
        hist[(size_t) (histPos + n)] = x;
        histPos = histPos + 1 == n ? 0 : histPos + 1;
        if (++decCount < decim)
            return false;
        decCount = 0;

        double y;
        if (n == 1)
            y = x;
        else
        {
            const double* h = hist.data() + histPos; // oldest .. newest (kernel is symmetric)
            const double* k = kernel.data();
            y = 0.0;
            const int half = n / 2;
            for (int i = 0; i < half; ++i)
                y += k[i] * (h[i] + h[n - 1 - i]);
            y += k[half] * h[half];
        }

        const double v = y - hpX + hpCoef * hpY; // DC removal
        hpX = y;
        hpY = std::abs (v) < 1.0e-30 ? 0.0 : v;

        ring[(size_t) ringPos] = hpY;
        ringPos = ringPos + 1 == winLen ? 0 : ringPos + 1;
        if (filled < winLen)
            ++filled;
        if (++hopCount < hop || filled < winLen)
            return false;
        hopCount = 0;
        analyse();
        return true;
    }

    const Result& get() const noexcept { return result; }

    /** Age (seconds) of the centre of the last analysed window, at the moment push() returned true. */
    double getAnalysisDelaySeconds() const noexcept
    {
        return 0.5 * (taps - 1) / fs + 0.5 * winLen / fsi;
    }

    double getHopSeconds() const noexcept { return hop / fsi; }
    int getWindowSamples() const noexcept { return winLen; }
    double getInternalRate() const noexcept { return fsi; }

private:
    static double parabola (double a, double b, double c, double& value) noexcept
    {
        const double den = a - 2.0 * b + c;
        if (den > -1.0e-12)
        {
            value = b;
            return 0.0;
        }
        const double d = std::clamp (0.5 * (a - c) / den, -0.5, 0.5);
        value = b - 0.25 * (a - c) * d;
        return d;
    }

    /** Calls fn (peakIndex) for each key maximum with tauMin <= index <= tauPeriodMax; stops when fn returns true. */
    template <class Fn>
    void forEachKeyMaximum (Fn fn) const noexcept
    {
        const int last = tauPeriodMax;
        int t = 1;
        while (t <= last && nsdf[(size_t) t] > 0.0) // initial lobe
            ++t;
        while (t <= last)
        {
            while (t <= last && nsdf[(size_t) t] <= 0.0)
                ++t;
            if (t > last)
                break;
            int best = t;
            while (t <= tauUse && nsdf[(size_t) t] > 0.0)
            {
                if (nsdf[(size_t) t] > nsdf[(size_t) best])
                    best = t;
                ++t;
            }
            if (best >= tauMin && best <= last && best >= 2 && nsdf[(size_t) best] >= nsdf[(size_t) best + 1]
                && nsdf[(size_t) best] >= nsdf[(size_t) best - 1])
                if (fn (best))
                    return;
        }
    }

    void analyse() noexcept
    {
        // oldest .. newest
        double e0 = 0.0;
        for (int i = 0; i < winLen; ++i)
        {
            const double v = ring[(size_t) ((ringPos + i) % winLen)];
            frame[(size_t) i] = v;
            e0 += v * v;
        }
        result.rms = std::sqrt (e0 / winLen);
        result.hz = 0.0;
        result.clarity = 0.0;
        if (result.rms <= kMinRms)
        {
            result.voiced = false;
            return;
        }

        const int nfft = fft.size();
        for (int i = 0; i < nfft; ++i)
            fftBuf[(size_t) i] = { i < winLen ? frame[(size_t) i] : 0.0, 0.0 };
        fft.forward (fftBuf.data());
        for (int i = 0; i < nfft; ++i)
            fftBuf[(size_t) i] = { fftBuf[(size_t) i].re * fftBuf[(size_t) i].re + fftBuf[(size_t) i].im * fftBuf[(size_t) i].im, 0.0 };
        fft.inverse (fftBuf.data());

        double m = 2.0 * e0;
        nsdf[0] = 1.0;
        for (int tau = 1; tau <= tauUse + 1 && tau < winLen; ++tau)
        {
            m -= frame[(size_t) (tau - 1)] * frame[(size_t) (tau - 1)] + frame[(size_t) (winLen - tau)] * frame[(size_t) (winLen - tau)];
            nsdf[(size_t) tau] = m > 1.0e-18 * e0 ? std::clamp (2.0 * fftBuf[(size_t) tau].re / m, -1.0, 1.0) : 0.0;
        }

        double highest = 0.0;
        forEachKeyMaximum ([&] (int i) {
            highest = std::max (highest, nsdf[(size_t) i]);
            return false;
        });
        int chosen = -1;
        forEachKeyMaximum ([&] (int i) {
            if (nsdf[(size_t) i] >= 0.9 * highest)
            {
                chosen = i;
                return true;
            }
            return false;
        });
        if (chosen < 0 || highest <= 0.0)
        {
            result.voiced = false;
            return;
        }

        double clarity = 0.0;
        double tau = chosen + parabola (nsdf[(size_t) chosen - 1], nsdf[(size_t) chosen], nsdf[(size_t) chosen + 1], clarity);
        const double firstClarity = clarity;

        for (int k = 2; k < 100000; ++k)
        {
            const double expect = k * tau;
            const int radius = std::max (2, (int) (0.1 * tau));
            const int centre = (int) std::lround (expect);
            const int lo = centre - radius, hi = centre + radius;
            if (hi + 1 > tauUse || lo < 2)
                break;
            int idx = lo;
            for (int j = lo; j <= hi; ++j)
                if (nsdf[(size_t) j] > nsdf[(size_t) idx])
                    idx = j;
            if (idx == lo || idx == hi)
                break;
            double nk = 0.0;
            const double tk = idx + parabola (nsdf[(size_t) idx - 1], nsdf[(size_t) idx], nsdf[(size_t) idx + 1], nk);
            if (nk < 0.5 || nk < 0.6 * firstClarity)
                break;
            const double cand = tk / k;
            if (std::abs (cand - tau) > 0.02 * tau)
                break;
            tau = cand;
        }

        result.hz = fsi / tau;
        result.clarity = std::clamp (firstClarity, 0.0, 1.0);
        result.voiced = result.clarity >= (result.voiced ? 0.7 : 0.8);
    }

    static constexpr double kMinRms = 0.001; // -60 dBFS

    Config cfg;
    double fs = 44100.0, fsi = 22050.0;
    int decim = 1, taps = 1, winLen = 0, tauUse = 0, tauMin = 2, tauPeriodMax = 0, hop = 1;
    std::vector<double> kernel, hist, ring, frame, nsdf;
    std::vector<Cpx> fftBuf;
    Fft fft { 6 };
    int histPos = 0, decCount = 0, ringPos = 0, filled = 0, hopCount = 0;
    double hpCoef = 0.99, hpX = 0.0, hpY = 0.0;
    Result result;
};
} // namespace ofx::dsp
