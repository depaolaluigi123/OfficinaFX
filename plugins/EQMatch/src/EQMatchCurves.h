// Officina EQ Match - measured curves, the learner and the matching-curve maths. GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ofx::eqmatch
{
inline constexpr int kBands = 120;
inline constexpr double kBandLo = 20.0, kBandHi = 20000.0;
inline constexpr float kFloorDb = -160.0f;
inline constexpr double kGateRms = 0.001; // -60 dBFS
inline constexpr double kMaxFileSeconds = 600.0;

using Curve = std::array<float, kBands>;

inline double bandEdge (double i) noexcept { return kBandLo * std::pow (kBandHi / kBandLo, i / kBands); }
inline double bandCentre (int i) noexcept { return bandEdge (i + 0.5); }
inline double bandsPerOctave() noexcept { return kBands / std::log2 (kBandHi / kBandLo); }

/** Value (dB) of a curve at a frequency: linear in dB over log frequency, held beyond the first / last band. */
inline double curveAt (const Curve& c, double hz) noexcept
{
    const double x = std::log2 (std::max (hz, 1.0) / bandCentre (0)) * bandsPerOctave();
    if (x <= 0.0)
        return (double) c[0];
    if (x >= kBands - 1)
        return (double) c[kBands - 1];
    const int i = (int) x;
    const double f = x - i;
    return (double) c[(size_t) i] * (1.0 - f) + (double) c[(size_t) i + 1] * f;
}

// =============================================================================================== shared curve
/** One measured curve shared by the audio thread, the GUI, the loader and the state code. Values are
    atomics read through a sequence counter. Writers: the audio thread (publishAudio, never waits) and
    any other thread (write / invalidate, which waits for an audio publication in progress). */
class CurveSlot
{
public:
    CurveSlot() { fill (0.0f); }

    bool isValid() const noexcept { return valid.load(); }
    float getSeconds() const noexcept { return seconds.load(); }
    unsigned getVersion() const noexcept { return seq.load(); }

    /** Consistent copy of the values (dB). Returns false if the curve is empty. */
    bool read (Curve& out) const noexcept
    {
        for (int attempt = 0; attempt < 16; ++attempt)
        {
            const unsigned a = seq.load();
            if (a & 1u)
                continue;
            for (size_t i = 0; i < (size_t) kBands; ++i)
                out[i] = db[i].load (std::memory_order_relaxed);
            if (seq.load() == a)
                break;
        }
        return valid.load();
    }

    /** Any thread but the audio thread. */
    void write (const Curve& values, float secondsLearned)
    {
        const ExternalGuard guard (*this);
        store (values, secondsLearned, true);
    }

    void invalidate()
    {
        const ExternalGuard guard (*this);
        Curve zero;
        zero.fill (0.0f);
        store (zero, 0.0f, false);
    }

    /** Audio thread: skipped (returns false) while another thread is writing. */
    bool publishAudio (const Curve& values, float secondsLearned) noexcept
    {
        audioBusy.store (true);
        bool ok = false;
        if (! external.load())
        {
            store (values, secondsLearned, true);
            ok = true;
        }
        audioBusy.store (false);
        return ok;
    }

private:
    struct ExternalGuard
    {
        explicit ExternalGuard (CurveSlot& s) : slot (s)
        {
            slot.writerLock.enter();
            slot.external.store (true);
            while (slot.audioBusy.load())
                juce::Thread::yield();
        }
        ~ExternalGuard()
        {
            slot.external.store (false);
            slot.writerLock.exit();
        }
        CurveSlot& slot;
    };

    void fill (float v) noexcept
    {
        for (auto& d : db)
            d.store (v);
    }

    void store (const Curve& values, float secondsLearned, bool isValidNow) noexcept
    {
        seq.fetch_add (1);
        for (size_t i = 0; i < (size_t) kBands; ++i)
            db[i].store (values[i], std::memory_order_relaxed);
        seconds.store (secondsLearned);
        valid.store (isValidNow);
        seq.fetch_add (1);
    }

    std::array<std::atomic<float>, (size_t) kBands> db;
    std::atomic<bool> valid { false };
    std::atomic<float> seconds { 0.0f };
    std::atomic<unsigned> seq { 0 };
    std::atomic<bool> external { false }, audioBusy { false };
    juce::CriticalSection writerLock;
};

// =============================================================================================== learner
/** Average power spectrum of a stereo signal over the 120 bands (Hann STFT, hop = frame / 2, quiet frames
    ignored). The sums are independent of the frame size, so they survive a change of sample rate. */
class Learner
{
public:
    static int frameSizeFor (double fs) noexcept
    {
        int n = 4096;
        while (fs / (n / 4096) > 50000.0 && n < 65536)
            n *= 2;
        return n;
    }

    /** Allocates (not for the audio thread). Keeps the accumulated sums. */
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        N = frameSizeFor (fs);
        hop = N / 2;
        fft.setOrder ((int) std::lround (std::log2 ((double) N)));
        window.resize ((size_t) N);
        dsp::makeHannWindow (window.data(), N);
        double w2 = 0.0;
        for (double w : window)
            w2 += w * w;
        invW2 = 1.0 / w2;
        frame.assign ((size_t) N, dsp::Cpx {});
        power.assign ((size_t) N / 2 + 1, 0.0);
        ringL.assign ((size_t) N, 0.0f);
        ringR.assign ((size_t) N, 0.0f);

        const double binHz = fs / N;
        lastValid = 0;
        for (int b = 0; b < kBands; ++b)
        {
            auto& m = map[(size_t) b];
            const double k0 = bandEdge (b) / binHz, k1 = bandEdge (b + 1) / binHz, kc = bandCentre (b) / binHz;
            m.valid = bandCentre (b) < 0.97 * 0.5 * fs;
            if (m.valid)
                lastValid = b;
            if (k1 - k0 < 1.0)
            {
                m.interpolate = true;
                m.lo = std::max (1, (int) kc);
                m.frac = std::min (1.0, kc - m.lo);
                m.hi = m.lo + 1;
            }
            else
            {
                m.interpolate = false;
                m.lo = std::max (1, (int) std::ceil (k0));
                m.hi = std::max (m.lo, std::min (N / 2, (int) std::floor (k1 - 1.0e-9)));
            }
            m.hi = std::min (m.hi, N / 2);
            m.lo = std::min (m.lo, m.hi);
        }
        resetRings();
    }

    void resetRings() noexcept
    {
        std::fill (ringL.begin(), ringL.end(), 0.0f);
        std::fill (ringR.begin(), ringR.end(), 0.0f);
        pos = 0;
        filled = 0;
        sinceHop = 0;
    }

    /** Forgets everything measured so far. */
    void reset() noexcept
    {
        resetRings();
        sums.fill (0.0);
        numFrames = 0;
    }

    int getFrames() const noexcept { return numFrames; }
    float getSeconds() const noexcept { return (float) ((double) numFrames * hop / fs); }

    /** Audio thread (or a loader thread). */
    void push (float l, float r) noexcept
    {
        ringL[(size_t) pos] = l;
        ringR[(size_t) pos] = r;
        pos = (pos + 1) % N;
        if (filled < N)
            ++filled;
        if (++sinceHop >= hop && filled >= N)
        {
            sinceHop = 0;
            processFrame();
        }
    }

    /** Mean power of every band in dB. False if nothing has been measured. */
    bool getCurve (Curve& out) const noexcept
    {
        if (numFrames <= 0)
            return false;
        for (int b = 0; b < kBands; ++b)
        {
            const int src = std::min (b, lastValid);
            out[(size_t) b] = std::max (kFloorDb, (float) (10.0 * std::log10 (sums[(size_t) src] / numFrames + 1.0e-20)));
        }
        return true;
    }

private:
    struct BandMap
    {
        int lo = 1, hi = 1;
        double frac = 0.0;
        bool interpolate = false, valid = true;
    };

    void processFrame() noexcept
    {
        double energy = 0.0;
        for (int i = 0; i < N; ++i)
        {
            const size_t j = (size_t) ((pos + i) % N);
            const double a = ringL[j], b = ringR[j];
            energy += a * a + b * b;
            frame[(size_t) i] = { a * window[(size_t) i], b * window[(size_t) i] };
        }
        if (std::sqrt (energy / (2.0 * N)) < kGateRms)
            return;
        fft.forward (frame.data());
        for (int k = 0; k <= N / 2; ++k)
        {
            const dsp::Cpx z = frame[(size_t) k], zc = frame[(size_t) ((N - k) % N)];
            const double lr = 0.5 * (z.re + zc.re), li = 0.5 * (z.im - zc.im);
            const double rr = 0.5 * (z.im + zc.im), ri = -0.5 * (z.re - zc.re);
            power[(size_t) k] = 0.5 * (lr * lr + li * li + rr * rr + ri * ri) * invW2;
        }
        for (int b = 0; b < kBands; ++b)
        {
            const auto& m = map[(size_t) b];
            if (! m.valid)
                continue;
            double p;
            if (m.interpolate)
                p = power[(size_t) m.lo] * (1.0 - m.frac) + power[(size_t) m.hi] * m.frac;
            else
            {
                p = 0.0;
                for (int k = m.lo; k <= m.hi; ++k)
                    p += power[(size_t) k];
                p /= (m.hi - m.lo + 1);
            }
            sums[(size_t) b] += p;
        }
        ++numFrames;
    }

    double fs = 44100.0, invW2 = 1.0;
    int N = 4096, hop = 2048, pos = 0, filled = 0, sinceHop = 0, lastValid = kBands - 1, numFrames = 0;
    dsp::Fft fft;
    std::vector<double> window, power;
    std::vector<dsp::Cpx> frame;
    std::vector<float> ringL, ringR;
    std::array<BandMap, (size_t) kBands> map;
    std::array<double, (size_t) kBands> sums {};
};

// =============================================================================================== matching curve
struct MatchSettings
{
    float amount = 100.0f;   ///< percent
    float smoothing = 40.0f; ///< percent
    float lowFreq = 40.0f, highFreq = 16000.0f;
    float maxGain = 12.0f;
    bool levelMatch = true;
};

/** Width (sigma, octaves) of the Gaussian for a smoothing value 0..100 %: 1/6 octave .. 2 octaves, logarithmic. */
inline double smoothingSigmaOctaves (double percent) noexcept { return (1.0 / 6.0) * std::pow (12.0, percent / 100.0); }

/** Linear up to 60 % of the limit, then a smooth saturation to the limit. */
inline double softLimit (double x, double limit) noexcept
{
    const double knee = 0.6 * limit, ax = std::abs (x);
    if (ax <= knee)
        return x;
    const double y = knee + (limit - knee) * std::tanh ((ax - knee) / (limit - knee));
    return x < 0.0 ? -y : y;
}

/** The EQ curve (dB per band) that moves `source` towards `reference`. All zero when either is missing. */
inline void computeCorrection (const Curve& source, bool haveSource, const Curve& reference, bool haveReference,
                               const MatchSettings& s, Curve& out) noexcept
{
    out.fill (0.0f);
    if (! haveSource || ! haveReference)
        return;

    int zoneLo = kBands, zoneHi = -1;
    for (int b = 0; b < kBands; ++b)
    {
        if (bandCentre (b) >= (double) s.lowFreq && zoneLo == kBands)
            zoneLo = b;
        if (bandCentre (b) <= (double) s.highFreq)
            zoneHi = b;
    }
    if (zoneHi < 0)
        zoneHi = 0;
    if (zoneLo > zoneHi)
        zoneLo = zoneHi;

    // difference, held flat outside the active zone so that the edges do not pull in far-away values
    std::array<double, (size_t) kBands> d {};
    double mean = 0.0;
    for (int b = zoneLo; b <= zoneHi; ++b)
    {
        d[(size_t) b] = (double) reference[(size_t) b] - (double) source[(size_t) b];
        mean += d[(size_t) b];
    }
    mean /= (zoneHi - zoneLo + 1);
    for (int b = 0; b < kBands; ++b)
    {
        const int c = std::max (zoneLo, std::min (zoneHi, b));
        d[(size_t) b] = d[(size_t) c] - (s.levelMatch ? mean : 0.0);
    }

    // Gaussian smoothing in octaves
    const double sigma = smoothingSigmaOctaves ((double) s.smoothing) * bandsPerOctave();
    const int radius = std::min (kBands - 1, (int) std::ceil (3.0 * sigma));
    std::array<double, 2 * (size_t) kBands> w {};
    for (int j = -radius; j <= radius; ++j)
        w[(size_t) (j + radius)] = std::exp (-0.5 * j * j / (sigma * sigma));
    std::array<double, (size_t) kBands> smooth {};
    for (int b = 0; b < kBands; ++b)
    {
        double acc = 0.0, wsum = 0.0;
        for (int j = std::max (-radius, -b); j <= std::min (radius, kBands - 1 - b); ++j)
        {
            const double wj = w[(size_t) (j + radius)];
            acc += wj * d[(size_t) (b + j)];
            wsum += wj;
        }
        smooth[(size_t) b] = acc / wsum;
    }

    // fade to zero outside the zone over 1/3 octave, scale, limit
    const double gain = (double) s.amount * 0.01;
    for (int b = 0; b < kBands; ++b)
    {
        const double f = bandCentre (b);
        double outside = 0.0;
        if (f < (double) s.lowFreq)
            outside = std::log2 ((double) s.lowFreq / f);
        else if (f > (double) s.highFreq)
            outside = std::log2 (f / (double) s.highFreq);
        const double t = outside * 3.0;
        const double fade = t <= 0.0 ? 1.0 : t >= 1.0 ? 0.0 : 0.5 * (1.0 + std::cos (juce::MathConstants<double>::pi * t));
        out[(size_t) b] = (float) softLimit (smooth[(size_t) b] * fade * gain, (double) s.maxGain);
    }
}

// =============================================================================================== state encoding
/** Hundredths of dB, 16 bit little endian, Base64. */
inline juce::String encodeCurve (const Curve& c)
{
    juce::MemoryBlock block ((size_t) kBands * 2);
    auto* out = static_cast<juce::uint8*> (block.getData());
    for (int i = 0; i < kBands; ++i)
    {
        const auto v = (juce::uint16) (juce::int16) juce::roundToInt (juce::jlimit (-320.0f, 320.0f, c[(size_t) i]) * 100.0f);
        out[2 * i] = (juce::uint8) (v & 255);
        out[2 * i + 1] = (juce::uint8) (v >> 8);
    }
    return juce::Base64::toBase64 (block.getData(), block.getSize());
}

inline bool decodeCurve (const juce::String& text, Curve& c)
{
    juce::MemoryOutputStream stream;
    if (text.isEmpty() || ! juce::Base64::convertFromBase64 (stream, text) || stream.getDataSize() != (size_t) kBands * 2)
        return false;
    const auto* in = static_cast<const juce::uint8*> (stream.getData());
    for (int i = 0; i < kBands; ++i)
        c[(size_t) i] = 0.01f * (float) (juce::int16) (juce::uint16) (in[2 * i] | (in[2 * i + 1] << 8));
    return true;
}
} // namespace ofx::eqmatch
