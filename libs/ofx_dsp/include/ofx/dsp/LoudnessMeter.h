// OfficinaFX - loudness meter after ITU-R BS.1770 / EBU R128 (K-weighting, gating, LRA). GPLv3.
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/TruePeakDetector.h>

#include <array>
#include <vector>

namespace ofx::dsp
{
/** Stereo loudness meter.
    - K-weighting: high shelf (+4 dB at 1.68 kHz) followed by a 38 Hz high-pass, designed for any rate.
    - Momentary (400 ms) and short-term (3 s) loudness in LUFS, updated every 100 ms.
    - Integrated loudness with the absolute (-70 LUFS) and relative (-10 LU) gates.
    - Loudness range (LRA) from the short-term values (relative gate -20 LU, 10th-95th percentile).
    - True peak (4x oversampled), maximum since reset().
    Gating statistics use fixed histograms (0.1 LU bins), so process() never allocates. */
class LoudnessMeter
{
public:
    static constexpr double kFloorLufs = -120.0;

    LoudnessMeter() : momentaryHist (kBins), shortHist (kBins) { reset(); }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        subBlockLength = std::max (1, (int) std::lround (0.1 * fs));
        const auto shelf = makeShelf (fs);
        const auto hp = makeHighPass (fs);
        for (int ch = 0; ch < 2; ++ch)
        {
            stage1[(size_t) ch].setCoeffs (shelf);
            stage2[(size_t) ch].setCoeffs (hp);
        }
        reset();
    }

    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            stage1[(size_t) ch].reset();
            stage2[(size_t) ch].reset();
            truePeak[(size_t) ch].reset();
        }
        subBlockPower.fill (0.0);
        accum = 0.0;
        accumCount = 0;
        numSubBlocks = 0;
        ringPos = 0;
        momentary = shortTerm = kFloorLufs;
        for (auto& h : momentaryHist)
            h = {};
        for (auto& h : shortHist)
            h = {};
        maxTruePeak = 0.0;
    }

    /** Process a block of stereo audio. */
    void process (const float* left, const float* right, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const double l = left[i], r = right[i];
            maxTruePeak = std::max ({ maxTruePeak, truePeak[0].process (l), truePeak[1].process (r) });
            const double kl = stage2[0].process (stage1[0].process (l));
            const double kr = stage2[1].process (stage1[1].process (r));
            accum += kl * kl + kr * kr;
            if (++accumCount >= subBlockLength)
            {
                finishSubBlock (accum / (double) accumCount);
                accum = 0.0;
                accumCount = 0;
            }
        }
    }

    double getMomentary() const noexcept { return momentary; }
    double getShortTerm() const noexcept { return shortTerm; }
    double getTruePeakDb() const noexcept { return gainToDb (maxTruePeak); }

    /** Gated integrated loudness over everything since reset() (kFloorLufs if nothing passed the gate). */
    double getIntegrated() const noexcept
    {
        double sumPower = 0.0;
        long count = 0;
        for (int b = 0; b < kBins; ++b)
        {
            sumPower += momentaryHist[(size_t) b].power;
            count += momentaryHist[(size_t) b].count;
        }
        if (count == 0)
            return kFloorLufs;
        const double relative = powerToLufs (sumPower / (double) count) - 10.0;
        sumPower = 0.0;
        count = 0;
        for (int b = binOf (relative); b < kBins; ++b)
        {
            sumPower += momentaryHist[(size_t) b].power;
            count += momentaryHist[(size_t) b].count;
        }
        return count == 0 ? kFloorLufs : powerToLufs (sumPower / (double) count);
    }

    /** Loudness range in LU (EBU 3342 style, from 3 s short-term values every 100 ms). */
    double getLoudnessRange() const noexcept
    {
        double sumPower = 0.0;
        long count = 0;
        for (int b = 0; b < kBins; ++b)
        {
            sumPower += shortHist[(size_t) b].power;
            count += shortHist[(size_t) b].count;
        }
        if (count == 0)
            return 0.0;
        const int first = binOf (powerToLufs (sumPower / (double) count) - 20.0);
        long total = 0;
        for (int b = first; b < kBins; ++b)
            total += shortHist[(size_t) b].count;
        if (total == 0)
            return 0.0;
        auto percentile = [&] (double fraction)
        {
            const long target = (long) std::ceil (fraction * (double) total);
            long running = 0;
            for (int b = first; b < kBins; ++b)
            {
                running += shortHist[(size_t) b].count;
                if (running >= std::max (1L, target))
                    return lufsOfBin (b);
            }
            return lufsOfBin (kBins - 1);
        };
        return std::max (0.0, percentile (0.95) - percentile (0.10));
    }

private:
    struct Bin
    {
        long count = 0;
        double power = 0.0;
    };

    /** Stage 1 of the K-weighting: analogue shelf (s^2 + s Vb/Q + Vh) / (s^2 + s/Q + 1) scaled to the
        corner frequency, mapped with the bilinear transform (valid for any sample rate). */
    static BiquadCoeffs makeShelf (double fs) noexcept
    {
        const double fc = 1681.974450955533, q = 0.7071752369554196, gainDb = 3.999843853973347;
        const double k = std::tan (kPi * fc / fs);
        const double vh = std::pow (10.0, gainDb / 20.0);
        const double vb = std::pow (vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        BiquadCoeffs c;
        c.b0 = (vh + vb * k / q + k * k) / a0;
        c.b1 = 2.0 * (k * k - vh) / a0;
        c.b2 = (vh - vb * k / q + k * k) / a0;
        c.a1 = 2.0 * (k * k - 1.0) / a0;
        c.a2 = (1.0 - k / q + k * k) / a0;
        return c;
    }

    /** Stage 2: second-order high-pass at 38.1 Hz (revised low-frequency B-weighting). */
    static BiquadCoeffs makeHighPass (double fs) noexcept
    {
        const double fc = 38.13547087602444, q = 0.5003270373238773;
        const double k = std::tan (kPi * fc / fs);
        const double a0 = 1.0 + k / q + k * k;
        BiquadCoeffs c;
        c.b0 = 1.0;
        c.b1 = -2.0;
        c.b2 = 1.0;
        c.a1 = 2.0 * (k * k - 1.0) / a0;
        c.a2 = (1.0 - k / q + k * k) / a0;
        return c;
    }

    static constexpr double kMinLufs = -70.0, kBinWidth = 0.1;
    static constexpr int kBins = 800; // -70 .. +10 LUFS

    static double powerToLufs (double p) noexcept { return p <= 1.0e-12 ? kFloorLufs : -0.691 + 10.0 * std::log10 (p); }
    static int binOf (double lufs) noexcept { return std::clamp ((int) std::floor ((lufs - kMinLufs) / kBinWidth), 0, kBins - 1); }
    static double lufsOfBin (int b) noexcept { return kMinLufs + (b + 0.5) * kBinWidth; }

    void addToHistogram (std::vector<Bin>& hist, double power) noexcept
    {
        const double lufs = powerToLufs (power);
        if (lufs < kMinLufs)
            return; // absolute gate
        auto& bin = hist[(size_t) binOf (lufs)];
        ++bin.count;
        bin.power += power;
    }

    void finishSubBlock (double power) noexcept
    {
        subBlockPower[(size_t) ringPos] = power;
        ringPos = (ringPos + 1) % kRing;
        numSubBlocks = std::min (numSubBlocks + 1, kRing);

        auto mean = [this] (int count)
        {
            double s = 0.0;
            for (int i = 1; i <= count; ++i)
                s += subBlockPower[(size_t) ((ringPos - i + kRing) % kRing)];
            return s / count;
        };

        if (numSubBlocks >= 4)
        {
            const double p = mean (4);
            momentary = powerToLufs (p);
            addToHistogram (momentaryHist, p);
        }
        if (numSubBlocks >= 30)
        {
            const double p = mean (30);
            shortTerm = powerToLufs (p);
            addToHistogram (shortHist, p);
        }
    }

    static constexpr int kRing = 32;
    double fs = 48000.0;
    int subBlockLength = 4800;
    std::array<Biquad, 2> stage1, stage2;
    std::array<TruePeakDetector, 2> truePeak;
    std::array<double, kRing> subBlockPower {};
    double accum = 0.0, maxTruePeak = 0.0, momentary = kFloorLufs, shortTerm = kFloorLufs;
    int accumCount = 0, numSubBlocks = 0, ringPos = 0;
    std::vector<Bin> momentaryHist, shortHist;
};
} // namespace ofx::dsp
