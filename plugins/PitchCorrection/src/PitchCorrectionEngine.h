// OfficinaFX - Automatic Pitch Corrector: pitch-synchronous overlap-add resynthesis engine (no JUCE). GPLv3.
//
// The engine is driven one sample at a time (so results never depend on the block size). It keeps the input in a
// ring, places analysis marks one per pitch period (each refined by the maximum normalised cross-correlation with the
// previous period, +-T/8), and builds the output lazily: for every output sample it sums the two grains that overlap
// there, each read straight from the input ring with a 8-point interpolator. The output is the input delayed by
// `latency` samples (0.025 s). With a ratio of exactly 1 the epochs coincide with the marks, every grain is an
// undelayed copy of the input and the windows sum to 1: the output is the exact delayed input.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::pitchcorrection
{
/** Control information about the input, produced by the pitch logic every few milliseconds. */
struct ControlFrame
{
    double time = 0.0;   ///< absolute input sample index of the centre of the analysed window
    double hz = 0.0;     ///< pitch of the input (0 when unvoiced)
    bool voiced = false; ///< marks follow the pitch period
    bool active = false; ///< resynthesis wanted
    double ratio = 1.0;  ///< wanted output pitch / input pitch
};

class PsolaEngine
{
public:
    struct Output
    {
        double wetL = 0.0, wetR = 0.0, dryL = 0.0, dryR = 0.0;
    };

    static constexpr double kMinRatio = 0.4, kMaxRatio = 2.5;

    /** Allocates. Supported pitch range of the marks: 55 .. 1600 Hz. */
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        delay = (int) std::lround (0.025 * fs);
        minPeriod = fs / 1600.0;
        maxPeriod = fs / 55.0;
        int size = 4096;
        while (size < delay + (int) (4.0 * maxPeriod) + 512)
            size *= 2;
        ringSize = size;
        mask = size - 1;
        rl.assign ((size_t) size, 0.0);
        rr.assign ((size_t) size, 0.0);
        rg.assign ((size_t) size, 0.0);
        buildKernel();
        nccBuf.assign ((size_t) (2 * (int) (maxPeriod / 8.0) + 16), 0.0);
        fadeStep = 1.0 / std::max (1.0, 0.005 * fs);
        reset();
    }

    int getLatency() const noexcept { return delay; }
    void setFormantPreserve (bool on) noexcept { formant = on; }
    bool isRunning() const noexcept { return running; }
    long long getNextIndex() const noexcept { return newest + 1; }

    void reset() noexcept
    {
        std::fill (rl.begin(), rl.end(), 0.0);
        std::fill (rr.begin(), rr.end(), 0.0);
        std::fill (rg.begin(), rg.end(), 0.0);
        newest = -1;
        markCount = 1;
        marks[0] = 0.0;
        ctlCount = 0;
        running = false;
        gDir = 1.0;
    }

    /** Frames must come in time order. */
    void pushControl (const ControlFrame& f) noexcept
    {
        frames[(size_t) (ctlCount & (kCtl - 1))] = f;
        ++ctlCount;
    }

    /** One sample. `guide` is the signal the marks are placed on (the mono sum). */
    Output step (double inL, double inR, double guide) noexcept
    {
        ++newest;
        const size_t wi = (size_t) (newest & mask);
        rl[wi] = inL;
        rr[wi] = inR;
        rg[wi] = guide;

        for (int guard = 0; guard < 8 && tryNextMark (false); ++guard)
        {
        }

        const double sNow = (double) (newest - delay);
        const Flags fl = flagsAt (sNow);
        if (! running && fl.active)
            tryStart();
        if (running)
        {
            for (int guard = 0; guard < 4 && running && (double) newest >= B.o; ++guard)
            {
                A = B;
                if (! createNext())
                    running = false;
            }
        }

        const double target = (running && fl.active) ? 0.0 : 1.0;
        if (gDir < target)
            gDir = std::min (target, gDir + fadeStep);
        else if (gDir > target)
            gDir = std::max (target, gDir - fadeStep);

        Output o;
        const long long di = newest - delay;
        o.dryL = di >= 0 ? rl[(size_t) (di & mask)] : 0.0;
        o.dryR = di >= 0 ? rr[(size_t) (di & mask)] : 0.0;
        if (running && gDir >= 1.0 && ! fl.active)
            running = false;
        if (running && gDir < 1.0)
        {
            double pl = 0.0, pr = 0.0;
            synth (pl, pr);
            o.wetL = (1.0 - gDir) * pl + gDir * o.dryL;
            o.wetR = (1.0 - gDir) * pr + gDir * o.dryR;
        }
        else
        {
            o.wetL = o.dryL;
            o.wetR = o.dryR;
        }
        return o;
    }

private:
    static constexpr int kCtl = 128;
    static constexpr int kMarks = 512;
    static constexpr int kTaps = 16, kPhases = 2048;
    static constexpr double kPi = 3.14159265358979323846;

    struct Flags
    {
        bool voiced = false, active = false;
    };

    struct Grain
    {
        double o = 0.0;     ///< output epoch
        double m = 0.0;     ///< source mark (input time)
        double period = 1.0; ///< input period after the mark
        double speed = 1.0; ///< read speed (ratio when the formant moves, else 1)
        double w[16] = {};
        double fc = 0.0;
        bool wOk = false;
    };

    // ------------------------------------------------------------------ control history
    /** Index i of the latest frame with time <= t (and u in 0..1 towards i+1), or newest/oldest at the ends. */
    bool bracket (double t, long long& i, double& u) const noexcept
    {
        if (ctlCount == 0)
            return false;
        const long long newestF = ctlCount - 1;
        const long long oldestF = std::max (0LL, ctlCount - kCtl + 1);
        if (frame (newestF).time <= t)
        {
            i = newestF;
            u = 0.0;
            return true;
        }
        long long k = newestF;
        while (k > oldestF && frame (k).time > t)
            --k;
        if (frame (k).time > t)
        {
            i = oldestF;
            u = 0.0;
            return true;
        }
        const double a = frame (k).time, b = frame (k + 1).time;
        i = k;
        u = b > a ? (t - a) / (b - a) : 0.0;
        return true;
    }

    const ControlFrame& frame (long long k) const noexcept { return frames[(size_t) (k & (kCtl - 1))]; }

    Flags flagsAt (double t) const noexcept
    {
        Flags f;
        long long i;
        double u;
        if (! bracket (t, i, u))
            return f;
        const ControlFrame& c = (u > 0.5 && i + 1 < ctlCount) ? frame (i + 1) : frame (i);
        f.voiced = c.voiced;
        f.active = c.active;
        return f;
    }

    ControlFrame controlAt (double t) const noexcept
    {
        long long i;
        double u;
        if (! bracket (t, i, u))
            return {};
        const ControlFrame& a = frame (i);
        if (u <= 0.0 || i + 1 >= ctlCount)
            return a;
        const ControlFrame& b = frame (i + 1);
        ControlFrame r = u > 0.5 ? b : a;
        if (a.voiced && b.voiced && a.hz > 0.0 && b.hz > 0.0)
            r.hz = a.hz * std::pow (b.hz / a.hz, u);
        if (a.active && b.active)
            r.ratio = a.ratio * std::pow (b.ratio / a.ratio, u);
        return r;
    }

    // ------------------------------------------------------------------ marks
    double markAt (long long k) const noexcept { return marks[(size_t) (k & (kMarks - 1))]; }

    /** Creates the next mark. Without `force` it waits until the control is known and the input is long enough. */
    bool tryNextMark (bool force) noexcept
    {
        const double lastM = markAt (markCount - 1);
        if (! force && (ctlCount == 0 || frame (ctlCount - 1).time < lastM))
            return false;
        const ControlFrame c = ctlCount > 0 ? controlAt (lastM) : ControlFrame {};
        double next;
        if (c.voiced && c.hz > 0.0)
        {
            const double period = std::clamp (fs / c.hz, minPeriod, maxPeriod);
            if (! refine (lastM, period, force, next))
                return false;
        }
        else
        {
            next = lastM + 0.005 * fs;
            if (! force && next > (double) newest)
                return false;
        }
        if (next < lastM + 0.5 * minPeriod)
            next = lastM + minPeriod;
        marks[(size_t) (markCount & (kMarks - 1))] = next;
        ++markCount;
        return true;
    }

    double g (long long i) const noexcept { return rg[(size_t) (i & mask)]; }

    bool refine (double lastM, double period, bool force, double& out) noexcept
    {
        const long long cRound = std::llround (lastM + period);
        const int dmax = std::max (1, (int) (period / 8.0));
        int w = std::max (4, (int) (period / 2.0));
        if (newest < cRound + dmax + w)
        {
            if (! force)
                return false;
            w = (int) (newest - (cRound + dmax));
            if (w < std::max (4, (int) (period / 4.0)))
            {
                out = lastM + period;
                return true;
            }
        }
        const long long ref = std::llround (lastM);
        if (ref - w < newest - ringSize + 16)
        {
            out = lastM + period;
            return true;
        }
        double eR = 0.0;
        for (int i = -w; i <= w; ++i)
            eR += g (ref + i) * g (ref + i);
        if (eR < 1.0e-20)
        {
            out = lastM + period;
            return true;
        }
        double best = -2.0;
        double* vals = nccBuf.data();
        const int nd = std::min (2 * dmax + 1, (int) nccBuf.size());
        int bestK = 0;
        for (int k = 0; k < nd; ++k)
        {
            const long long cc = cRound + (k - dmax);
            double dot = 0.0, eC = 0.0;
            for (int i = -w; i <= w; ++i)
            {
                const double a = g (ref + i), b = g (cc + i);
                dot += a * b;
                eC += b * b;
            }
            const double ncc = eC > 1.0e-20 ? dot / std::sqrt (eR * eC) : 0.0;
            vals[k] = ncc;
            if (ncc > best)
            {
                best = ncc;
                bestK = k;
            }
        }
        if (best < 0.1)
        {
            out = lastM + period;
            return true;
        }
        // sub-sample refinement: the candidate segment is interpolated at steps of 1/8 sample around the best lag
        const long long cb = cRound + (bestK - dmax);
        double fine[13];
        int fj = 6;
        double fbest = -2.0;
        for (int j = -6; j <= 6; ++j)
        {
            const double d = 0.125 * j;
            const long long base = d < 0.0 ? cb - 1 : cb;
            const double f = d < 0.0 ? 1.0 + d : d;
            double wt[16];
            fillWeights (f, wt);
            double dot = 0.0, eC = 0.0;
            for (int i = -w; i <= w; ++i)
            {
                double b2 = 0.0;
                for (int k = 0; k < 16; ++k)
                    b2 += wt[k] * g (base + i + k - 7);
                dot += g (ref + i) * b2;
                eC += b2 * b2;
            }
            const double ncc = eC > 1.0e-20 ? dot / std::sqrt (eR * eC) : 0.0;
            fine[j + 6] = ncc;
            if (ncc > fbest)
                fbest = ncc, fj = j + 6;
        }
        double frac = 0.0;
        if (fj > 0 && fj < 12)
        {
            const double a = fine[fj - 1], b = fine[fj], c = fine[fj + 1];
            const double den = a - 2.0 * b + c;
            if (den < -1.0e-12)
                frac = std::clamp (0.5 * (a - c) / den, -0.5, 0.5);
        }
        out = lastM + (double) (cb - ref) + 0.125 * ((double) (fj - 6) + frac);
        return true;
    }

    void ensureMarks (long long k) noexcept
    {
        while (markCount <= k)
            tryNextMark (true);
    }

    /** Index of the mark nearest to time s; marks k and k+1 are guaranteed to exist. */
    long long nearestMark (double s) noexcept
    {
        while (markAt (markCount - 1) < s + 1.0)
            tryNextMark (true);
        long long k = markCount - 1;
        const long long lowest = std::max (0LL, markCount - kMarks + 8);
        while (k > lowest && markAt (k) > s)
            --k;
        if (k + 1 < markCount && std::abs (markAt (k + 1) - s) < std::abs (markAt (k) - s))
            ++k;
        ensureMarks (k + 1);
        return k;
    }

    // ------------------------------------------------------------------ epochs
    void tryStart() noexcept
    {
        const double limit = (double) (newest - delay);
        long long k = markCount - 1;
        const long long lowest = std::max (0LL, markCount - kMarks + 8);
        while (k > lowest && markAt (k) > limit)
            --k;
        if (markAt (k) > limit || markAt (k) <= limit - 1.0)
            return;
        ensureMarks (k + 1);
        A.m = markAt (k);
        A.o = A.m + (double) delay;
        A.period = markAt (k + 1) - markAt (k);
        A.wOk = false;
        const ControlFrame c = controlAt (A.m);
        A.speed = formant ? 1.0 : std::clamp (c.ratio, kMinRatio, kMaxRatio);
        running = true;
        if (! createNext())
            running = false;
        else
        {
            // keep A as the current grain: createNext() filled B
        }
    }

    /** Builds B (the epoch after A) and the window half length. */
    bool createNext() noexcept
    {
        const ControlFrame c = controlAt (A.o - (double) delay);
        const double ratio = std::clamp (c.voiced ? c.ratio : 1.0, kMinRatio, kMaxRatio);
        const double tOut = std::max (2.0, A.period / ratio);
        B.o = A.o + tOut;
        const double sB = B.o - (double) delay;
        const long long kb = nearestMark (sB);
        B.m = markAt (kb);
        B.period = std::max (2.0, markAt (kb + 1) - markAt (kb));
        B.speed = formant ? 1.0 : ratio;
        B.wOk = false;
        const double reach = std::max (std::max (A.period, B.period), 0.5 * tOut);
        h = std::min (tOut, reach);
        return true;
    }

    // ------------------------------------------------------------------ synthesis
    /** 16-point Kaiser-windowed sinc, 2048 fractional phases; taps cover floor (p) - 7 .. floor (p) + 8. */
    void buildKernel()
    {
        kernel.assign ((size_t) (kPhases * kTaps), 0.0);
        const double beta = 7.5;
        auto bessel0 = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k)
            {
                term *= (x / (2.0 * k)) * (x / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        const double norm = bessel0 (beta);
        for (int ph = 0; ph < kPhases; ++ph)
        {
            const double f = (double) ph / kPhases;
            double sum = 0.0;
            for (int k = 0; k < kTaps; ++k)
            {
                const double t = (double) (k - 7) - f; // distance of tap k from the wanted position
                const double sinc = std::abs (t) < 1.0e-12 ? 1.0 : std::sin (kPi * t) / (kPi * t);
                const double u = t / 8.5;
                const double win = std::abs (u) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - u * u)) / norm;
                kernel[(size_t) (ph * kTaps + k)] = sinc * win;
                sum += sinc * win;
            }
            for (int k = 0; k < kTaps; ++k)
                kernel[(size_t) (ph * kTaps + k)] /= sum;
        }
    }

    void fillWeights (double f, double* w) const noexcept
    {
        const int ph = std::min (kPhases - 1, (int) (f * kPhases + 0.5));
        const double* src = kernel.data() + (size_t) ph * kTaps;
        for (int k = 0; k < kTaps; ++k)
            w[k] = src[k];
    }

    void readGrain (Grain& gr, double p, double& l, double& r) noexcept
    {
        p = std::min (p, (double) (newest - 9));
        p = std::max (p, (double) (newest - ringSize + 16));
        const double rounded = std::floor (p + 0.5);
        if (std::abs (p - rounded) < 1.0e-9)
        {
            const size_t i = (size_t) ((long long) rounded & mask);
            l = rl[i];
            r = rr[i];
            return;
        }
        const double fl = std::floor (p);
        const double f = p - fl;
        const long long b = (long long) fl - 7;
        if (! (gr.wOk && std::abs (gr.fc - f) < 1.0e-9))
        {
            fillWeights (f, gr.w);
            gr.fc = f;
            gr.wOk = true;
        }
        double sl = 0.0, sr = 0.0;
        for (int k = 0; k < kTaps; ++k)
        {
            const size_t i = (size_t) ((b + k) & mask);
            sl += gr.w[k] * rl[i];
            sr += gr.w[k] * rr[i];
        }
        l = sl;
        r = sr;
    }

    void synth (double& outL, double& outR) noexcept
    {
        const double n = (double) newest;
        const double dA = std::max (0.0, n - A.o);
        const double dB = n - (B.o - h);
        double wA = dA < h ? 0.5 * (1.0 + std::cos (kPi * dA / h)) : 0.0;
        double wB = dB > 0.0 ? 0.5 * (1.0 - std::cos (kPi * std::min (dB, h) / h)) : 0.0;
        double sum = wA + wB;
        if (sum < 1.0e-9)
        {
            if (n - A.o <= B.o - n)
                wA = 1.0, wB = 0.0;
            else
                wA = 0.0, wB = 1.0;
            sum = 1.0;
        }
        double l = 0.0, r = 0.0, al, ar;
        if (wA > 0.0)
        {
            readGrain (A, A.m + A.speed * (n - A.o), al, ar);
            l += wA * al;
            r += wA * ar;
        }
        if (wB > 0.0)
        {
            readGrain (B, B.m + B.speed * (n - B.o), al, ar);
            l += wB * al;
            r += wB * ar;
        }
        outL = l / sum;
        outR = r / sum;
    }

    double fs = 44100.0;
    int delay = 1102, ringSize = 4096, mask = 4095;
    double minPeriod = 28.0, maxPeriod = 800.0, fadeStep = 0.01;
    std::vector<double> rl, rr, rg, nccBuf, kernel;
    long long newest = -1;
    double marks[kMarks] = {};
    long long markCount = 1;
    ControlFrame frames[kCtl];
    long long ctlCount = 0;
    bool formant = true, running = false;
    double gDir = 1.0, h = 1.0;
    Grain A, B;
};
} // namespace ofx::pitchcorrection
