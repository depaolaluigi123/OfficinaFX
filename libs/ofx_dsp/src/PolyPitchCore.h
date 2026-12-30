// OfficinaFX - analysis and classifier of the polyphonic note tracker (internal to PolyPitchDetector). GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>
#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::dsp::polyimpl
{
constexpr int kLow = 26, kHigh = 88, kPitches = kHigh - kLow + 1; ///< MIDI notes the classifier knows
constexpr int kHarm = 13;
constexpr double kHarmonics[kHarm] = { 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 12.0 };
constexpr int kWin = 3;                                     ///< short, medium, long
constexpr double kWinSeconds[kWin] = { 0.040, 0.090, 0.220 };
constexpr double kHopSeconds = 0.008;
constexpr int kNfft = 4096, kBins = kNfft / 2 + 1;
constexpr int kHistory = 64;                                ///< frames kept
constexpr int kPast[kWin] = { 3, 6, 20 };                   ///< age (frames) of the older look of each window
constexpr int kValues = 3;                                  ///< kept per harmonic and frame: S, M, L
constexpr int kPerHarm = 10;
constexpr int kFeatures = kPerHarm * kHarm + 3;

/** Forward FFT in single precision with real and imaginary parts apart (autosorting radix 2), which compilers turn
    into vector code; all the tables are made by prepare(). */
class FloatFft
{
public:
    void prepare (int size)
    {
        n = size;
        for (auto* v : { &re, &im, &otherRe, &otherIm, &cosine, &sine })
            v->assign ((size_t) n, 0.0f);
        // the factors of the stage with half length h start at index h
        for (int h = 1; h < n; h *= 2)
            for (int p = 0; p < h; ++p)
            {
                cosine[(size_t) (h + p)] = (float) std::cos (-kPi * p / h);
                sine[(size_t) (h + p)] = (float) std::sin (-kPi * p / h);
            }
    }

    float* real() noexcept { return re.data(); }
    float* imaginary() noexcept { return im.data(); }

    /** Transforms real() / imaginary() in place (the result is found through the same calls). */
    void forward() noexcept
    {
        for (int half = n / 2, stride = 1; half >= 1; half /= 2, stride *= 2)
        {
            const float* c = cosine.data() + half;
            const float* d = sine.data() + half;
            if (stride >= 4)
                for (int p = 0; p < half; ++p)
                    butterflies (re.data() + stride * p, im.data() + stride * p, re.data() + stride * (p + half),
                                 im.data() + stride * (p + half), otherRe.data() + stride * 2 * p, otherIm.data() + stride * 2 * p,
                                 otherRe.data() + stride * (2 * p + 1), otherIm.data() + stride * (2 * p + 1), c[p], d[p], stride);
            else
                for (int q = 0; q < stride; ++q)
                    for (int p = 0; p < half; ++p)
                    {
                        const int a = q + stride * p, b = q + stride * (p + half), o = q + stride * 2 * p;
                        const float dr = re[(size_t) a] - re[(size_t) b], di = im[(size_t) a] - im[(size_t) b];
                        otherRe[(size_t) o] = re[(size_t) a] + re[(size_t) b];
                        otherIm[(size_t) o] = im[(size_t) a] + im[(size_t) b];
                        otherRe[(size_t) (o + stride)] = dr * c[p] - di * d[p];
                        otherIm[(size_t) (o + stride)] = dr * d[p] + di * c[p];
                    }
            re.swap (otherRe);
            im.swap (otherIm);
        }
    }

private:
    static void butterflies (const float* ar, const float* ai, const float* br, const float* bi, float* xr, float* xi,
                             float* yr, float* yi, float c, float d, int count) noexcept
    {
        for (int q = 0; q < count; ++q)
        {
            const float dr = ar[q] - br[q], di = ai[q] - bi[q];
            xr[q] = ar[q] + br[q];
            xi[q] = ai[q] + bi[q];
            yr[q] = dr * c - di * d;
            yi[q] = dr * d + di * c;
        }
    }

    int n = 0;
    std::vector<float> re, im, otherRe, otherIm, cosine, sine;
};

/** Decimation to about 11..12.5 kHz, three windowed spectra every 8 ms and, for every note, the magnitudes found at
    its sub harmonics, fundamental and harmonics. */
class Analyzer
{
public:
    void prepare (double sampleRate)
    {
        fs = std::max (8000.0, sampleRate);
        decim = std::max (1, (int) std::floor (fs / 11000.0 + 1.0e-9));
        fsi = fs / decim;
        taps = decim == 1 ? 1 : 32 * decim + 1;
        kernel.assign ((size_t) taps, 1.0);
        if (taps > 1)
        {
            const double fc = 0.43 / decim, centre = 0.5 * (taps - 1);
            double sum = 0.0;
            for (int i = 0; i < taps; ++i)
            {
                const double t = i - centre;
                const double sinc = std::abs (t) < 1.0e-9 ? 2.0 * fc : std::sin (kTwoPi * fc * t) / (kPi * t);
                kernel[(size_t) i] = sinc * blackmanHarris (i, taps);
                sum += kernel[(size_t) i];
            }
            for (auto& k : kernel)
                k /= sum;
        }
        hist.assign ((size_t) taps * 2, 0.0);
        hop = std::max (1, (int) std::lround (kHopSeconds * fsi));
        for (int w = 0; w < kWin; ++w)
        {
            const int n = std::min (kNfft, (int) std::lround (kWinSeconds[w] * fsi));
            const int rise = w == 0 ? n / 2 : (int) std::lround (0.65 * n); // the long ones favour recent audio
            window[w].assign ((size_t) n, 0.0);
            double sum = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double v = i < rise ? 0.5 - 0.5 * std::cos (kPi * (i + 0.5) / rise)
                                          : 0.5 + 0.5 * std::cos (kPi * (i - rise + 0.5) / (n - rise));
                window[w][(size_t) i] = v;
                sum += v;
            }
            for (auto& v : window[w])
                v *= 2.0 / sum; // a sine of amplitude a reads a
            mag[w].assign ((size_t) kBins, 0.0f);
        }
        ringLen = (int) window[kWin - 1].size();
        ring.assign ((size_t) ringLen, 0.0);
        both.prepare (kNfft);
        lone.prepare (kNfft / 2);
        unfold.assign ((size_t) kNfft / 2 + 1, Cpx {});
        for (int k = 0; k <= kNfft / 2; ++k)
            unfold[(size_t) k] = { std::cos (-kTwoPi * k / kNfft), std::sin (-kTwoPi * k / kNfft) };
        values.assign ((size_t) kHistory * kPitches * kHarm * kValues, 0.0f);
        lookups.assign ((size_t) kPitches * kHarm, Lookup {});
        setTuning (a4);
        hpCoef = std::exp (-kTwoPi * 25.0 / fsi);
        reset();
    }

    /** Real-time safe. */
    void setTuning (double referenceHz) noexcept
    {
        a4 = referenceHz;
        if (lookups.empty())
            return;
        const double perHz = kNfft / fsi;
        auto bins = [&] (double f, double cents, int& lo, int& hi)
        {
            const double r = std::pow (2.0, cents / 1200.0);
            lo = std::max (1, (int) std::ceil (f / r * perHz));
            hi = std::min (kBins - 2, (int) std::floor (f * r * perHz));
            if (hi < lo)
                lo = hi = std::clamp ((int) std::lround (f * perHz), 1, kBins - 2);
        };
        for (int p = 0; p < kPitches; ++p)
        {
            const double f0 = a4 * std::pow (2.0, (kLow + p - 69) / 12.0);
            for (int h = 0; h < kHarm; ++h)
            {
                auto& l = lookups[(size_t) (p * kHarm + h)];
                const double f = f0 * kHarmonics[h];
                l.valid = f < 0.46 * fsi && f > 18.0;
                if (! l.valid)
                    continue;
                const double semi = std::pow (2.0, 1.0 / 12.0);
                bins (f, 40.0, l.lo, l.hi);
                l.bin = (float) (f * perHz);
                bins (f / semi, 15.0, l.belowLo, l.belowHi);
                bins (f * semi, 15.0, l.aboveLo, l.aboveHi);
            }
        }
    }

    void reset() noexcept
    {
        std::fill (hist.begin(), hist.end(), 0.0);
        std::fill (ring.begin(), ring.end(), 0.0);
        std::fill (values.begin(), values.end(), 0.0f);
        for (auto& m : mag)
            std::fill (m.begin(), m.end(), 0.0f);
        std::fill (std::begin (peak), std::end (peak), 0.0f);
        histPos = decCount = ringPos = hopCount = 0;
        frames = 0;
        hpX = hpY = 0.0;
    }

    /** Feeds one input sample; true when a decimated sample was produced (see last()). */
    bool decimate (double x) noexcept
    {
        hist[(size_t) histPos] = x;
        hist[(size_t) (histPos + taps)] = x;
        histPos = histPos + 1 == taps ? 0 : histPos + 1;
        if (++decCount < decim)
            return false;
        decCount = 0;
        const double* h = hist.data() + histPos;
        double y = 0.0;
        if (taps == 1)
            y = x;
        else
        {
            const int half = taps / 2;
            for (int i = 0; i < half; ++i)
                y += kernel[(size_t) i] * (h[i] + h[taps - 1 - i]);
            y += kernel[(size_t) half] * h[half];
        }
        const double v = y - hpX + hpCoef * hpY;
        hpX = y;
        hpY = std::abs (v) < 1.0e-25 ? 0.0 : v;
        return true;
    }

    double last() const noexcept { return hpY; }

    /** Stores a decimated sample; true when a new frame was analysed. */
    bool push (double y) noexcept
    {
        ring[(size_t) ringPos] = y;
        ringPos = ringPos + 1 == ringLen ? 0 : ringPos + 1;
        if (++hopCount < hop)
            return false;
        hopCount = 0;
        analyse();
        return true;
    }

    /** Group delay of the decimation filter, input samples. */
    int filterDelay() const noexcept { return (taps - 1) / 2; }
    int getDecimation() const noexcept { return decim; }
    int getHop() const noexcept { return hop; }
    double getRate() const noexcept { return fsi; }
    std::int64_t frameCount() const noexcept { return frames; }

    /** False if there is nothing at the fundamental, the second and the third harmonic of note index p, in any window
        of the latest frame, down to 42 dB below the strongest peak: not this note. */
    bool audible (int p) const noexcept
    {
        const float floor = 0.00794f * reference();
        const float* now = at (0, p);
        for (int h : { 1, 3, 4 })
            for (int w = 0; w < kWin; ++w)
                if (now[h * kValues + w] > floor)
                    return true;
        return false;
    }

    /** Largest magnitude of the latest frame: the level the features are relative to. */
    float reference() const noexcept { return std::max ({ peak[0], peak[1], peak[2], 1.0e-4f }); }

    /** Values of note index p (0 = kLow), `age` frames ago (0 = latest): kHarm x kValues. */
    const float* at (int age, int p) const noexcept
    {
        const int slot = (int) ((frames - 1 - age + 4 * kHistory) % kHistory);
        return values.data() + ((size_t) slot * kPitches + (size_t) p) * kHarm * kValues;
    }

    /** Magnitude spectrum of window w of the latest frame (bin width rate / 4096). */
    const float* spectrum (int w) const noexcept { return mag[w].data(); }

    /** kFeatures numbers, 0..1, describing note index p in the latest frame. */
    void features (int p, float* out) const noexcept
    {
        const float ref = reference();
        const float inv = 1.0f / ref;
        auto level = [inv] (float a) // -60 dB .. 0 dB of the reference -> 0 .. 1
        {
            const float v = 1.0f + std::log10 (a * inv + 1.0e-9f) * (20.0f / 60.0f);
            return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
        };
        const float* now = at (0, p);
        const float* past[kWin] = { at (kPast[0], p), at (kPast[1], p), at (kPast[2], p) };
        int valid = 0;
        for (int h = 0; h < kHarm; ++h)
        {
            const float* n = now + h * kValues;
            float* o = out + h * kPerHarm;
            for (int w = 0; w < kWin; ++w)
            {
                o[2 * w] = level (n[w]);
                o[2 * w + 1] = level (past[w][h * kValues + w]);
            }
            // the latest frame only: what lies a semitone below and above, and where the peak really is
            const auto& l = lookups[(size_t) (p * kHarm + h)];
            if (! l.valid)
            {
                o[6] = o[7] = o[8] = o[9] = 0.0f;
                continue;
            }
            for (int w = 1; w < kWin; ++w)
            {
                o[5 + w] = level (std::max (maximum (mag[w].data(), l.belowLo, l.belowHi), maximum (mag[w].data(), l.aboveLo, l.aboveHi)));
                o[7 + w] = position (mag[w].data(), l);
            }
            ++valid;
        }
        out[kPerHarm * kHarm] = std::clamp ((float) (20.0 * std::log10 ((double) ref) + 70.0) / 70.0f, 0.0f, 1.0f);
        out[kPerHarm * kHarm + 1] = (float) p / (float) (kPitches - 1);
        out[kPerHarm * kHarm + 2] = (float) valid / (float) kHarm;
    }

private:
    struct Lookup
    {
        bool valid = false;
        float bin = 1.0f;
        int lo = 1, hi = 1, belowLo = 1, belowHi = 1, aboveLo = 1, aboveHi = 1;
    };

    float windowed (int w, int i, int start) const noexcept
    {
        int j = start + i;
        j = j >= ringLen ? j - ringLen : j;
        return (float) (ring[(size_t) j] * window[w][(size_t) i]);
    }

    /** Two real windows in one complex transform. */
    void transformPair (int a, int b) noexcept
    {
        float* re = both.real();
        float* im = both.imaginary();
        std::fill (re, re + kNfft, 0.0f);
        std::fill (im, im + kNfft, 0.0f);
        for (int w : { a, b })
        {
            const int n = (int) window[w].size(), start = (ringPos - n + ringLen) % ringLen;
            float* to = w == a ? re : im;
            for (int i = 0; i < n; ++i)
                to[i] = windowed (w, i, start);
        }
        both.forward();
        re = both.real();
        im = both.imaginary();
        float* ma = mag[a].data();
        float* mb = mag[b].data();
        float peakA = 0.0f, peakB = 0.0f;
        for (int k = 0; k < kBins; ++k)
        {
            const int m = (kNfft - k) & (kNfft - 1);
            const float ar = 0.5f * (re[k] + re[m]), ai = 0.5f * (im[k] - im[m]);
            const float br = 0.5f * (im[k] + im[m]), bi = 0.5f * (re[m] - re[k]);
            ma[k] = std::sqrt (ar * ar + ai * ai);
            mb[k] = std::sqrt (br * br + bi * bi);
            peakA = std::max (peakA, ma[k]);
            peakB = std::max (peakB, mb[k]);
        }
        peak[a] = peakA;
        peak[b] = peakB;
    }

    /** One real window through a transform of half the size (even samples real, odd ones imaginary). */
    void transformOne (int w) noexcept
    {
        constexpr int half = kNfft / 2;
        float* re = lone.real();
        float* im = lone.imaginary();
        std::fill (re, re + half, 0.0f);
        std::fill (im, im + half, 0.0f);
        const int n = (int) window[w].size(), start = (ringPos - n + ringLen) % ringLen;
        for (int i = 0; i < n; ++i)
            (i & 1 ? im : re)[i >> 1] = windowed (w, i, start);
        lone.forward();
        re = lone.real();
        im = lone.imaginary();
        float* out = mag[w].data();
        float most = 0.0f;
        for (int k = 0; k <= half; ++k)
        {
            const int i = k & (half - 1), m = (half - k) & (half - 1);
            const float evenRe = 0.5f * (re[i] + re[m]), evenIm = 0.5f * (im[i] - im[m]);
            const float oddRe = 0.5f * (im[i] + im[m]), oddIm = 0.5f * (re[m] - re[i]);
            const float c = (float) unfold[(size_t) k].re, d = (float) unfold[(size_t) k].im;
            const float xr = evenRe + c * oddRe - d * oddIm, xi = evenIm + c * oddIm + d * oddRe;
            out[k] = std::sqrt (xr * xr + xi * xi);
            most = std::max (most, out[k]);
        }
        peak[w] = most;
    }

    void analyse() noexcept
    {
        transformPair (0, 1);
        transformOne (2);
        ++frames;
        float* out = values.data() + (size_t) ((frames - 1) % kHistory) * kPitches * kHarm * kValues;
        for (int i = 0; i < kPitches * kHarm; ++i, out += kValues)
        {
            const auto& l = lookups[(size_t) i];
            if (! l.valid)
            {
                std::fill (out, out + kValues, 0.0f);
                continue;
            }
            for (int w = 0; w < kWin; ++w)
                out[w] = maximum (mag[w].data(), l.lo, l.hi);
        }
    }

    static float maximum (const float* m, int lo, int hi) noexcept
    {
        float v = m[lo];
        for (int k = lo + 1; k <= hi; ++k)
            v = std::max (v, m[k]);
        return v;
    }

    /** Where the peak near a note really is: 0.5 = on it, 0 and 1 = a quarter tone or more below and above. */
    static float position (const float* m, const Lookup& l) noexcept
    {
        int k = l.lo;
        for (int j = l.lo + 1; j <= l.hi; ++j)
            if (m[j] > m[k])
                k = j;
        const float a = m[k - 1], b = m[k], c = m[k + 1];
        const float den = a - 2.0f * b + c;
        float place = (float) k;
        if (b >= a && b >= c && den < 0.0f)
            place += 0.5f * (a - c) / den;
        else
            place += c > a ? 1.0f : -1.0f; // the peak lies outside
        const float cents = 1731.234f * (place - l.bin) / l.bin;
        return 0.5f + std::clamp (cents, -50.0f, 50.0f) * 0.01f;
    }

    double fs = 48000.0, fsi = 12000.0, a4 = 440.0, hpCoef = 0.99, hpX = 0.0, hpY = 0.0;
    int decim = 4, taps = 1, hop = 96, ringLen = 0, histPos = 0, decCount = 0, ringPos = 0, hopCount = 0;
    std::int64_t frames = 0;
    std::vector<double> kernel, hist, ring, window[kWin];
    std::vector<float> mag[kWin], values;
    std::vector<Lookup> lookups;
    std::vector<Cpx> unfold;
    FloatFft both, lone;
    float peak[kWin] = {};
};
} // namespace ofx::dsp::polyimpl
