// Officina EQ Match - the filter: a linear-phase engine and a minimum-phase engine, both always fed and cross-faded. GPLv3.
#pragma once

#include "EQMatchCurves.h"
#include "EQMatchIds.h"

#include <ofx/dsp/Fft.h>
// LinearPhaseEq.h (shared library) switches over its Quality enum with a default branch, which -Wswitch-enum reports
#if defined (__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wswitch-enum"
#endif
#include <ofx/dsp/LinearPhaseEq.h>
#if defined (__GNUC__)
 #pragma GCC diagnostic pop
#endif
#include <ofx/dsp/PartitionedConvolver.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::eqmatch
{
/** Two stereo FIR filters with the same number of taps:
      linear   LinearPhaseEq, latency partition + (taps - 1) / 2;
      minimum  PartitionedConvolver with a kernel built from the real cepstrum, latency = its partition.
    Both run on every block (so that switching is always ready); the output is cross-faded over 20 ms.
    design*() are for the worker thread only: they build a kernel and hand it over without locks (a kernel
    that has not been picked up yet makes the next design return false, to be retried later). */
class MatchEngine
{
public:
    static dsp::LinearPhaseEq::Quality qualityFor (double fs) noexcept
    {
        return fs <= 50000.0 ? dsp::LinearPhaseEq::Quality::High : dsp::LinearPhaseEq::Quality::Max;
    }
    static int minimumPartitionFor (double fs) noexcept { return fs <= 50000.0 ? 512 : 1024; }

    /** Allocates (not for the audio thread). */
    void prepare (double sampleRate, int maxBlock, int phase)
    {
        fs = sampleRate;
        const auto q = qualityFor (fs);
        taps = dsp::LinearPhaseEq::numTaps (q);
        linear.prepare (fs, 2, q);
        for (auto& c : minimum)
            c.prepare (minimumPartitionFor (fs), taps);
        scratchSize = std::max (maxBlock, 8192);
        for (int c = 0; c < 2; ++c)
        {
            linScratch[c].assign ((size_t) scratchSize, 0.0f);
            minScratch[c].assign ((size_t) scratchSize, 0.0f);
        }
        int order = 0;
        while ((1 << order) < 4 * taps)
            ++order;
        cepFft.setOrder (order);
        cep.assign ((size_t) cepFft.size(), dsp::Cpx {});
        kernel.assign ((size_t) taps, 0.0);
        fadeStep = 1.0 / std::max (1.0, 0.02 * fs);
        mix = phase == kMinimum ? 1.0 : 0.0;
    }

    int getLinearLatency() const noexcept { return linear.getLatencySamples(); }
    int getMinimumLatency() const noexcept { return minimum[0].getLatencySamples(); }
    int getLatency (int phase) const noexcept { return phase == kMinimum ? getMinimumLatency() : getLinearLatency(); }

    /** True when no kernel is waiting for the audio thread. */
    bool isIdle() const noexcept { return linear.isIdle() && minimum[0].isIdle() && minimum[1].isIdle(); }

    void reset() noexcept
    {
        linear.reset();
        minimum[0].reset();
        minimum[1].reset();
    }

    /** Audio thread. In place on two channels. */
    void process (float* left, float* right, int n, int phase) noexcept
    {
        float* io[2] = { left, right };
        const double target = phase == kMinimum ? 1.0 : 0.0;
        for (int pos = 0; pos < n;)
        {
            const int len = std::min (n - pos, scratchSize);
            for (int c = 0; c < 2; ++c)
            {
                std::copy (io[c] + pos, io[c] + pos + len, linScratch[c].begin());
                std::copy (io[c] + pos, io[c] + pos + len, minScratch[c].begin());
            }
            float* lin[2] = { linScratch[0].data(), linScratch[1].data() };
            linear.process (lin, len);
            for (int c = 0; c < 2; ++c)
                minimum[c].process (minScratch[c].data(), minScratch[c].data(), len);
            for (int i = 0; i < len; ++i)
            {
                if (mix < target)
                    mix = std::min (target, mix + fadeStep);
                else if (mix > target)
                    mix = std::max (target, mix - fadeStep);
                for (int c = 0; c < 2; ++c)
                {
                    const float a = linScratch[c][(size_t) i], b = minScratch[c][(size_t) i];
                    io[c][pos + i] = mix <= 0.0 ? a : mix >= 1.0 ? b : (float) ((double) a + ((double) b - (double) a) * mix);
                }
            }
            pos += len;
        }
    }

    // ---------------------------------------------------------------------------- worker thread
    bool designLinear (const Curve& db)
    {
        return linear.setMagnitudeResponse ([&db] (double hz) { return std::pow (10.0, curveAt (db, hz) / 20.0); });
    }

    bool designMinimum (const Curve& db)
    {
        if (! minimum[0].isIdle() || ! minimum[1].isIdle())
            return false;
        const int n = cepFft.size();
        constexpr double kLn10Over20 = 0.11512925464970229;
        for (int k = 0; k <= n / 2; ++k)
        {
            const double lg = curveAt (db, fs * k / n) * kLn10Over20;
            cep[(size_t) k] = { lg, 0.0 };
            if (k > 0 && k < n / 2)
                cep[(size_t) (n - k)] = { lg, 0.0 };
        }
        cepFft.inverse (cep.data()); // real cepstrum
        for (int i = 0; i < n; ++i)
        {
            const double v = i == 0 || i == n / 2 ? cep[(size_t) i].re : i < n / 2 ? 2.0 * cep[(size_t) i].re : 0.0;
            cep[(size_t) i] = { v, 0.0 };
        }
        cepFft.forward (cep.data());
        for (int k = 0; k < n; ++k)
        {
            const double e = std::exp (cep[(size_t) k].re), a = cep[(size_t) k].im;
            cep[(size_t) k] = { e * std::cos (a), e * std::sin (a) };
        }
        cepFft.inverse (cep.data());
        const int fadeStart = taps - taps / 10;
        for (int i = 0; i < taps; ++i)
        {
            double v = cep[(size_t) i].re;
            if (i >= fadeStart)
                v *= 0.5 * (1.0 + std::cos (juce::MathConstants<double>::pi * (i - fadeStart) / (double) (taps - fadeStart)));
            kernel[(size_t) i] = v;
        }
        for (auto& c : minimum)
            c.submitKernel (kernel.data(), taps);
        return true;
    }

private:
    double fs = 44100.0, mix = 0.0, fadeStep = 0.001;
    int taps = 4095, scratchSize = 8192;
    dsp::LinearPhaseEq linear;
    dsp::PartitionedConvolver minimum[2];
    std::vector<float> linScratch[2], minScratch[2];
    dsp::Fft cepFft;
    std::vector<dsp::Cpx> cep;
    std::vector<double> kernel;
};
} // namespace ofx::eqmatch
