// Officina Pitch Shifter - phase-vocoder pitch shifter with spectral-peak phase locking and optional
// formant (spectral envelope) control. Original implementation of public techniques:
// STFT analysis, instantaneous-frequency estimation from phase differences, per-peak "region of
// influence" translation with a common phase rotation (identity phase locking), cepstral envelope. GPLv3.
#pragma once

#include <ofx/dsp/Fft.h>
#include <ofx/dsp/Math.h>
#include <ofx/dsp/Stft.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ofx::pitchshifter
{
class PvShifter
{
public:
    void prepare (double sampleRate, int frameOrder)
    {
        stft.prepare (frameOrder, 4);
        N = stft.getFrameSize();
        numBins = stft.getNumBins();
        const auto nb = (size_t) numBins;
        lastPhase.assign (nb, 0.0);
        mag.assign (nb, 0.0);
        ph.assign (nb, 0.0);
        trueBin.assign (nb, 0.0);
        envelope.assign (nb, 1.0);
        out.assign (nb, ofx::dsp::Cpx {});
        peaks.assign (nb, 0);
        lo.assign (nb, 0);
        hi.assign (nb, 0);
        prevT.assign (nb, 0);
        prevPh.assign (nb, 0.0);
        curT.assign (nb, 0);
        curPh.assign (nb, 0.0);
        cepFft.setOrder (frameOrder);
        cep.assign ((size_t) N, ofx::dsp::Cpx {});
        lifter = std::max (8, (int) (sampleRate / 450.0));
        logMag.assign (nb, 0.0);
        logEnv.assign (nb, 0.0);
        work.assign (nb, 0.0);
        setParams (1.0, false, 0.0);
        reset();
    }

    /** pitchRatio: output/input frequency. preserve: keep the spectral envelope fixed. formantSemitones moves it. */
    void setParams (double pitchRatio, bool preserve, double formantSemitones) noexcept
    {
        ratio = std::clamp (pitchRatio, 0.2, 5.0);
        formantActive = preserve || std::abs (formantSemitones) > 1.0e-6;
        formantRatio = (preserve ? 1.0 : ratio) * std::pow (2.0, formantSemitones / 12.0);
    }

    int getLatencySamples() const noexcept { return stft.getLatencySamples(); }

    void reset() noexcept
    {
        stft.reset();
        std::fill (lastPhase.begin(), lastPhase.end(), 0.0);
        numPrev = 0;
    }

    float process (float x) noexcept
    {
        return stft.process (x, [this] (ofx::dsp::Cpx* bins, int count) { shiftFrame (bins, count); });
    }

private:
    using Cpx = ofx::dsp::Cpx;

    /** Low-quefrency smoothing of a log spectrum (count bins) -> `dst`. */
    void smoothLog (const double* src, double* dst, int count) noexcept
    {
        for (int k = 0; k < count; ++k)
            cep[(size_t) k] = { src[k], 0.0 };
        for (int k = 1; k < N / 2; ++k)
            cep[(size_t) (N - k)] = cep[(size_t) k];
        cepFft.inverse (cep.data());
        for (int q = 0; q < N; ++q)
        {
            const int dist = std::min (q, N - q);
            cep[(size_t) q] = { dist < lifter ? cep[(size_t) q].re : 0.0, 0.0 };
        }
        cepFft.forward (cep.data());
        for (int k = 0; k < count; ++k)
            dst[k] = cep[(size_t) k].re;
    }

    /** "True envelope": cepstral smoothing refined by a few iterations that keep the log spectrum above the estimate,
        so the envelope follows the harmonic peaks instead of the average of peaks and valleys. */
    void computeEnvelope (int count) noexcept
    {
        for (int k = 0; k < count; ++k)
            logMag[(size_t) k] = std::log (mag[(size_t) k] + 1.0e-9);
        smoothLog (logMag.data(), logEnv.data(), count);
        for (int it = 0; it < kEnvelopeIterations; ++it)
        {
            for (int k = 0; k < count; ++k)
                work[(size_t) k] = std::max (logMag[(size_t) k], logEnv[(size_t) k]);
            smoothLog (work.data(), logEnv.data(), count);
        }
        for (int k = 0; k < count; ++k)
            envelope[(size_t) k] = std::exp (std::min (logEnv[(size_t) k], 30.0));
    }

    double envelopeAt (double x, int count) const noexcept
    {
        if (x <= 0.0)
            return envelope[0];
        if (x >= count - 1)
            return envelope[(size_t) (count - 1)];
        const int i = (int) x;
        const double f = x - i;
        return envelope[(size_t) i] * (1.0 - f) + envelope[(size_t) i + 1] * f;
    }

    void shiftFrame (Cpx* bins, int count) noexcept
    {
        const int H = stft.getHopSize();
        const double expected = ofx::dsp::kTwoPi * H / N;
        for (int k = 0; k < count; ++k)
        {
            const double re = bins[k].re, im = bins[k].im;
            mag[(size_t) k] = std::hypot (re, im);
            const double p = std::atan2 (im, re);
            ph[(size_t) k] = p;
            double d = p - lastPhase[(size_t) k] - expected * k;
            lastPhase[(size_t) k] = p;
            d -= ofx::dsp::kTwoPi * std::round (d / ofx::dsp::kTwoPi);
            trueBin[(size_t) k] = k + d / expected;
        }
        if (std::abs (ratio - 1.0) < 1.0e-9 && ! formantActive)
        {
            numPrev = 0; // exact pass-through (frames are delayed by the latency)
            return;
        }
        if (formantActive)
            computeEnvelope (count);

        int nPk = 0;
        for (int k = 2; k < count - 2; ++k)
        {
            const double m = mag[(size_t) k];
            if (m > 1.0e-6 && m > mag[(size_t) k - 1] && m > mag[(size_t) k - 2] && m >= mag[(size_t) k + 1]
                && m >= mag[(size_t) k + 2])
                peaks[(size_t) nPk++] = k;
        }
        if (nPk == 0)
        {
            for (int k = 0; k < count; ++k)
                bins[k] = {};
            numPrev = 0;
            return;
        }
        // regions of influence: split at the magnitude valley between neighbouring peaks
        lo[0] = 0;
        for (int i = 1; i < nPk; ++i)
        {
            int best = peaks[(size_t) i - 1];
            for (int k = peaks[(size_t) i - 1]; k <= peaks[(size_t) i]; ++k)
                if (mag[(size_t) k] < mag[(size_t) best])
                    best = k;
            lo[(size_t) i] = best;
            hi[(size_t) i - 1] = best - 1;
        }
        hi[(size_t) nPk - 1] = count - 1;

        std::fill (out.begin(), out.begin() + count, Cpx {});
        for (int i = 0; i < nPk; ++i)
        {
            const int p = peaks[(size_t) i];
            const double synBin = trueBin[(size_t) p] * ratio;
            const int t = (int) std::lround (synBin);
            const int delta = t - p;
            double base = ph[(size_t) p];
            int bestDist = 3;
            for (int j = 0; j < numPrev; ++j)
            {
                const int dist = std::abs (prevT[(size_t) j] - t);
                if (dist < bestDist)
                {
                    bestDist = dist;
                    base = prevPh[(size_t) j] + expected * synBin;
                }
            }
            base -= ofx::dsp::kTwoPi * std::floor (base / ofx::dsp::kTwoPi);
            curT[(size_t) i] = t;
            curPh[(size_t) i] = base;
            const double rot = base - ph[(size_t) p];
            const double c = std::cos (rot), s = std::sin (rot);
            for (int k = lo[(size_t) i]; k <= hi[(size_t) i]; ++k)
            {
                const int tk = k + delta;
                if (tk < 0 || tk >= count)
                    continue;
                double g = 1.0;
                if (formantActive)
                    g = std::clamp (envelopeAt (tk / formantRatio, count) / envelope[(size_t) k], 0.03, 30.0);
                const Cpx x = bins[k];
                out[(size_t) tk].re += g * (x.re * c - x.im * s);
                out[(size_t) tk].im += g * (x.re * s + x.im * c);
            }
        }
        std::copy (out.begin(), out.begin() + count, bins);
        numPrev = nPk;
        std::swap (prevT, curT);
        std::swap (prevPh, curPh);
    }

    static constexpr int kEnvelopeIterations = 2;
    ofx::dsp::Stft stft;
    ofx::dsp::Fft cepFft;
    int N = 2048, numBins = 1025, lifter = 44, numPrev = 0;
    double ratio = 1.0, formantRatio = 1.0;
    bool formantActive = false;
    std::vector<double> logMag, logEnv, work, lastPhase, mag, ph, trueBin, envelope, prevPh, curPh;
    std::vector<int> peaks, lo, hi, prevT, curT;
    std::vector<Cpx> out, cep;
};
} // namespace ofx::pitchshifter
